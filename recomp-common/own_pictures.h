// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of recomp-common: https://github.com/tmcleroy/recomp-common
//
// The player's own pictures beside the game's (a port's Side art): left, right and split, each a PNG, JPEG, BMP or GIF, in a
// folder of the game's. Found whatever the case of the name, read whatever the folder is called (SDL takes UTF-8, which
// path::string() is not on Windows), and, where one is there but not shown, said why. A port with SDL 3:
//
//   include(recomp-common/own_pictures.cmake)
//   recomp_own_pictures(<target>)      (every program that compiles recomp-common/own_pictures.cpp)
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>

namespace recomp::pictures {

// Notices, as a port's catalogs have them (Trouble's three, and the one for a game with no cover and nothing else to show)
constexpr const char *kNoCover = "NO COVER: LAUNCHER, TOOLS > COVERS, OR ADD YOUR OWN PICTURE";
constexpr const char *kNotRead = "SIDE ART: YOUR PICTURE MUST BE A PNG, JPG, GIF OR BMP";
constexpr const char *kWrongName = "SIDE ART: NAME YOUR PICTURE LEFT, RIGHT OR SPLIT";
constexpr const char *kOtherMode = "SIDE ART: ON SHOWS LEFT AND RIGHT, SPLIT SHOWS SPLIT";

// A PNG, JPEG, BMP or GIF (its first frame), told by what is in it and not by its name, red in the low byte (SDL_PIXELFORMAT_ABGR8888), to be freed
// with SDL_DestroySurface; nullptr: not there, or none of them
SDL_Surface *Load(const std::filesystem::path &file);

// The player's picture of that name ("left", "right", "split") in the folder: .png first, then .jpg, .jpeg, .bmp and .gif; "left.png.png"
// too, as Windows leaves a file named with its endings hidden. Empty: none
std::filesystem::path Own(const std::filesystem::path &folder, const std::string &name);

// The pictures in the folder as they are now (names, sizes and times), to see one put there or changed
std::string Stamp(const std::filesystem::path &folder);

// Why a picture the player put in the folder is not shown with Side art On (or Split): one of the notices above, or
// nullptr for no trouble. `shown`: something is at the sides already; then only a picture that cannot be read is said.
// The pictures the port made itself (side-art.txt's) are not the player's.
const char *Trouble(const std::filesystem::path &folder, bool split, bool shown);

} // namespace recomp::pictures
