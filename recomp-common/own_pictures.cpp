// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of recomp-common: https://github.com/tmcleroy/recomp-common
#include "own_pictures.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>
#include <vector>

// (stb_image's JPEG, BMP and GIF readers alone, other people's code compiled as it is; the PNGs are SDL's)
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#endif
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace recomp::pictures {
namespace {

std::string Text(const std::filesystem::path &path) {
    const auto text = path.u8string(); // (of char8_t in C++20)
    return std::string(text.begin(), text.end());
}

std::string Lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

// A file's name without its picture endings, in small letters, and the last ending; an ending of no picture: empty
struct Named {
    std::filesystem::path file;
    std::string name, ending;
};

Named NameOf(const std::filesystem::path &file) {
    static const char *const kEndings[] = {".png", ".jpg", ".jpeg", ".webp", ".bmp", ".gif", ".avif", ".heic", ".tif", ".tiff"};
    Named named{file, Lower(Text(file.filename())), {}};
    for (bool again = true; again;) {
        again = false;
        for (const char *ending : kEndings) {
            const size_t length = std::strlen(ending);
            if (named.name.size() > length && named.name.compare(named.name.size() - length, length, ending) == 0) {
                named.name.resize(named.name.size() - length);
                if (named.ending.empty()) {
                    named.ending = ending;
                }
                again = true;
            }
        }
    }
    return named;
}

// The pictures in the folder, in the order of their names (hidden files, as macOS leaves on some drives, are not)
std::vector<Named> PicturesIn(const std::filesystem::path &folder) {
    std::vector<Named> all;
    std::error_code error;
    for (std::filesystem::directory_iterator at(folder, error), end; !error && at != end; at.increment(error)) {
        std::error_code not_file;
        Named named = NameOf(at->path());
        if (!named.ending.empty() && named.name[0] != '.' && at->is_regular_file(not_file)) {
            all.push_back(std::move(named));
        }
    }
    std::sort(all.begin(), all.end(), [](const Named &a, const Named &b) { return a.file < b.file; });
    return all;
}

bool IsPng(const unsigned char *bytes, size_t size) {
    return size >= 8 && std::memcmp(bytes, "\x89PNG\r\n\x1a\n", 8) == 0;
}
// (what stb_image reads here)
bool IsOther(const unsigned char *bytes, size_t size) {
    return size >= 4 && (!std::memcmp(bytes, "\xFF\xD8\xFF", 3) || !std::memcmp(bytes, "BM", 2) || !std::memcmp(bytes, "GIF8", 4));
}

} // namespace

SDL_Surface *Load(const std::filesystem::path &file) {
    std::error_code error;
    if (file.empty() || !std::filesystem::is_regular_file(file, error)) {
        return nullptr;
    }
    std::ifstream in(file, std::ios::binary);
    const std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    SDL_Surface *loaded = nullptr;
    if (IsPng(bytes.data(), bytes.size())) {
        loaded = SDL_LoadPNG_IO(SDL_IOFromConstMem(bytes.data(), bytes.size()), true);
    } else if (IsOther(bytes.data(), bytes.size())) {
        int w = 0, h = 0, channels = 0;
        if (stbi_uc *pixels = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &w, &h, &channels, 4)) {
            if (SDL_Surface *lent = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, pixels, w * 4)) {
                loaded = SDL_DuplicateSurface(lent); // (its own pixels, not stb_image's)
                SDL_DestroySurface(lent);
            }
            stbi_image_free(pixels);
        }
    }
    if (!loaded) {
        return nullptr;
    }
    SDL_Surface *made = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_ABGR8888);
    SDL_DestroySurface(loaded);
    return made;
}

std::filesystem::path Own(const std::filesystem::path &folder, const std::string &name) {
    const std::vector<Named> all = PicturesIn(folder);
    for (const char *ending : {".png", ".jpg", ".jpeg", ".bmp", ".gif"}) {
        for (const Named &one : all) {
            if (one.name == name && one.ending == ending) {
                return one.file;
            }
        }
    }
    return {};
}

std::string Stamp(const std::filesystem::path &folder) {
    std::string stamp;
    for (const Named &one : PicturesIn(folder)) {
        std::error_code error;
        const auto size = std::filesystem::file_size(one.file, error);
        const auto when = std::filesystem::last_write_time(one.file, error);
        stamp += Text(one.file.filename()) + ' ' + std::to_string(size) + ' ' +
                 std::to_string(static_cast<long long>(when.time_since_epoch().count())) + '\n';
    }
    return stamp;
}

const char *Trouble(const std::filesystem::path &folder, bool split, bool shown) {
    std::set<std::string> made; // (side-art.txt: a line of the port's, then each picture's file and its pixels' shape)
    {
        std::ifstream in(folder / "side-art.txt");
        std::string line;
        std::getline(in, line);
        while (std::getline(in, line)) {
            made.insert(Lower(line.substr(0, line.find(' '))));
        }
    }
    bool other = false, stray = false;
    for (const Named &one : PicturesIn(folder)) {
        const bool side = one.name == "left" || one.name == "right", whole = one.name == "split";
        if (split ? whole : side) {
            unsigned char head[8] = {};
            std::ifstream in(one.file, std::ios::binary);
            in.read(reinterpret_cast<char *>(head), sizeof head);
            const size_t got = static_cast<size_t>(in.gcount());
            if ((!IsPng(head, got) && !IsOther(head, got)) || Own(folder, one.name).empty()) {
                return kNotRead;
            }
        } else if (side || whole) {
            other = true;
        } else if (!made.count(Lower(Text(one.file.filename())))) {
            stray = true;
        }
    }
    return shown ? nullptr : other ? kOtherMode : stray ? kWrongName : nullptr;
}

} // namespace recomp::pictures
