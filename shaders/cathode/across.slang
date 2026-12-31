#version 450
// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Jeffrey Wilbur. From Cathode, nativeshvc's CRT (https://github.com/jeff-strutb/nativeshvc, 6.43.1,
// commit 4bd8899, src/render/shaders/cathode/glass.frag). Changed 2026-12-30 by Tommy McLeroy: made a RetroArch slang preset
// (cathode.slangp says how). GNU Affero General Public License, version 3: LICENSE beside this file.
#pragma format R16G16B16A16_SFLOAT
#include "cathode.glsl"

#pragma stage vertex
layout(location = 0) in vec4 Position;
layout(location = 1) in vec2 TexCoord;
FromVertex(out);
void main() { gl_Position = global.MVP * Position; vTexCoord = TexCoord; }

#pragma stage fragment
FromVertex(in);
layout(location = 0) out vec4 result;
layout(set = 0, binding = 2) uniform sampler2D Source;
#define from Source

/* Light spread in the glass (glass.slang), one axis of its Gaussian: along them */
const float SPREADS = 0.0095;
void main()
{
    ivec2 size = textureSize(from, 0), p = ivec2(PLACE);
    vec3 sum = vec3(0.0);
    float weight = 0.0, load = 0.0;
    float texel = SHAPE / float(size.x);
    float wide = SPREADS / texel, stride = max(1.0, ceil(wide * 3.0 / 12.0));
    int across = p.y, end = size.x - 1, first = p.x;
    /* each of a Gaussian's steps is the one before it times what is itself a step of one. Past four of its widths nothing is left */
    float step_ = stride / wide, falls = exp(-0.5 * step_ * step_), faster = falls * falls, w = 1.0;
    for (int k = 0; k <= 12 && float(k) * step_ < 4.0; k++) {
        for (int side = k == 0 ? 1 : -1; side <= 1; side += 2) {
            int n = clamp(first + side * k * int(stride), 0, end);
            vec4 c = texelFetch(from, ivec2(n, across), 0);
            c = vec4(c.rgb * (FAR + flares(c.rgb)), luminance(c.rgb));
            sum += w * c.rgb;
            load += w * c.a;
            weight += w;
        }
        w *= falls;
        falls *= faster;
    }
    result = vec4(sum, load) / weight;
}
