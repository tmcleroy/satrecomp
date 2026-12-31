#version 450
// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Jeffrey Wilbur. From Cathode, nativeshvc's CRT (https://github.com/jeff-strutb/nativeshvc, 6.43.1,
// commit 4bd8899, src/render/shaders/cathode/woven.frag). Changed 2026-12-30 by Tommy McLeroy: made a RetroArch slang preset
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
layout(set = 0, binding = 2) uniform sampler2D CathodeWeave;
#define dots CathodeWeave
layout(set = 0, binding = 3) uniform sampler2D CathodeWave;
#define waves CathodeWave
int dot_;
GRID_OF(dots, dot_)

/* How surely each dot of a grid is of a dither: by how many of the same grid there are about it, on its own line and on six above
   and six below. A section is followed from line to line, however it leans, from a dot of it to one two along at most. Alpha: 0 none, 1 surely. */
void main()
{
    ivec2 p = ivec2(PLACE);
    dot_ = 1;
    vec4 here = texelFetch(dots, p, 0);
    result = vec4(0.0);
    if (here.a < 0.5)
        return;
    vec3 other = partner(p, ivec2(0), here.a), across = here.rgb - other;
    float step_ = dot(across, across), many = texelFetch(waves, p, 0).a;
    for (int way = -1; way <= 1 && many < 10.0; way += 2) {
        int along = 0, missed = 0;
        for (int k = 1; k <= 6 && missed < 3 && many < 10.0; k++) {
            /* the five of this line that may go on with it, the straightest first: whether each is of any grid, all looked up at once, as nearly
               everywhere none is */
            vec4 e[5];
            missed++;
            for (int j = 0; j < 5; j++)
                e[j] = at_dot(p, ivec2(along + ((j & 1) == 0 ? j / 2 : -(j + 1) / 2), k * way));
            if (max(max(e[0].a, e[1].a), max(e[2].a, max(e[3].a, e[4].a))) < 0.5)
                continue;
            for (int j = 0; j < 5; j++) {
                ivec2 by = ivec2(along + ((j & 1) == 0 ? j / 2 : -(j + 1) / 2), k * way);
                if (e[j].a > 0.5 && of_pair(p, by, e[j], here.rgb, other, step_)) {
                    ivec2 at = clamp(p + by * ivec2(dot_, 1), ivec2(0), textureSize(waves, 0) - 1);
                    many += texelFetch(waves, at, 0).a;
                    along = by.x;
                    missed = 0;
                    break;
                }
            }
        }
    }
    result = vec4(0.0, 0.0, 0.0, smoothstep(5.0, 10.0, many));
}
