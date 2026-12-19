// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of satrecomp: https://github.com/tmcleroy/satrecomp
// Save-state compression: zlib at Z_BEST_SPEED behind an 8-byte magic + 8-byte uncompressed size,
// with transparent fallback to older uncompressed save states on load.
#pragma once

#include <cstdint>
#include <cstring>
#include <vector>
#include <zlib.h>

namespace satrecomp {

inline constexpr char kPackedStateMagic[8] = {'R', 'E', 'C', 'O', 'M', 'P', 'S', 'Z'};

inline bool PackState(const std::vector<uint8_t> &raw, std::vector<uint8_t> &out) {
    uLongf packed = compressBound(static_cast<uLong>(raw.size()));
    out.resize(16 + static_cast<size_t>(packed));
    std::memcpy(out.data(), kPackedStateMagic, 8);
    const uint64_t rawSize = raw.size();
    std::memcpy(out.data() + 8, &rawSize, sizeof(rawSize));
    if (compress2(out.data() + 16, &packed, raw.data(), static_cast<uLong>(raw.size()), Z_BEST_SPEED) != Z_OK) {
        out.clear();
        return false;
    }
    out.resize(16 + static_cast<size_t>(packed));
    return true;
}

inline bool UnpackState(std::vector<uint8_t> &data) {
    if (data.size() < 16 || std::memcmp(data.data(), kPackedStateMagic, 8) != 0) {
        return true; // older uncompressed state
    }
    uint64_t rawSize = 0;
    std::memcpy(&rawSize, data.data() + 8, sizeof(rawSize));
    if (rawSize > (256ull << 20)) {
        return false;
    }
    std::vector<uint8_t> raw(static_cast<size_t>(rawSize));
    uLongf size = static_cast<uLongf>(rawSize);
    if (uncompress(raw.data(), &size, data.data() + 16, static_cast<uLong>(data.size() - 16)) != Z_OK || size != rawSize) {
        return false;
    }
    data = std::move(raw);
    return true;
}

} // namespace satrecomp
