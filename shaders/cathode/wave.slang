#version 450
// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Jeffrey Wilbur. From Cathode, nativeshvc's CRT (https://github.com/jeff-strutb/nativeshvc, 6.43.1,
// commit 4bd8899, src/render/shaders/cathode/wave.frag). Changed 2026-12-30 by Tommy McLeroy: made a RetroArch slang preset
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

int dot_;
GRID_OF(dots, dot_)

/* The wave of every other dot about each, as it stands there: what of the line alternates from dot to dot, as far to both sides
   as the trap looks (cathode.glsl RINGS), less what its light as a whole would make of it.
   In alpha, for a dot of a dither's grid, how many of the same grid there are on the line, to eight dots away. */
void main()
{
    ivec2 p = ivec2(PLACE);
    dot_ = 1;
    vec4 here = texelFetch(dots, p, 0);
    /* the same weight to both sides, alternating: less as much of the mean as the weights leave of it */
    float weight[10], sum = 1.0, skew = 1.0, apart = SHAPE / (UNITS.x) / (RINGS * trap_stretch());
    int k;
    weight[0] = 1.0;
    for (k = 1; k <= 9; k++) {
        weight[k] = exp(-0.5 * float(k * k) * apart * apart);
        sum += 2.0 * weight[k];
        skew += (k & 1) == 0 ? 2.0 * weight[k] : -2.0 * weight[k];
    }
    vec3 band = here.rgb * (1.0 - skew / sum);
    if (here.a < 0.5) {
        for (k = 1; k <= 9; k++)
            band += weight[k] * (((k & 1) == 0 ? 1.0 : -1.0) - skew / sum) * (at_dot(p, ivec2(-k, 0)).rgb + at_dot(p, ivec2(k, 0)).rgb);
        result = vec4(band / sum, 0.0);
        return;
    }
    vec3 other = partner(p, ivec2(0), here.a), across = here.rgb - other;
    float step_ = dot(across, across), grid = 1.0;
    for (k = 1; k <= 9; k++) {
        vec4 a = at_dot(p, ivec2(-k, 0)), b = at_dot(p, ivec2(k, 0));
        band += weight[k] * (((k & 1) == 0 ? 1.0 : -1.0) - skew / sum) * (a.rgb + b.rgb);
        if (k < 9)
            grid += (of_pair(p, ivec2(-k, 0), a, here.rgb, other, step_) ? 1.0 : 0.0) + (of_pair(p, ivec2(k, 0), b, here.rgb, other, step_) ? 1.0 : 0.0);
    }
    result = vec4(band / sum, grid);
}
