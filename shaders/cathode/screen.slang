#version 450
// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Jeffrey Wilbur. From Cathode, nativeshvc's CRT (https://github.com/jeff-strutb/nativeshvc, 6.43.1,
// commit 4bd8899, src/render/shaders/cathode/screen.frag). Changed 2026-12-30 by Tommy McLeroy: made a RetroArch slang preset
// (cathode.slangp says how). GNU Affero General Public License, version 3: LICENSE beside this file.
#include "cathode.glsl"

#pragma stage vertex
layout(location = 0) in vec4 Position;
layout(location = 1) in vec2 TexCoord;
FromVertex(out);
void main() { gl_Position = global.MVP * Position; vTexCoord = TexCoord; }

#pragma stage fragment
FromVertex(in);
layout(location = 0) out vec4 result;
layout(set = 0, binding = 2) uniform sampler2D CathodeBeam0;
#define high CathodeBeam0
layout(set = 0, binding = 3) uniform sampler2D CathodeBeam1;
#define across CathodeBeam1
layout(set = 0, binding = 4) uniform sampler2D CathodeBeam2;
#define most CathodeBeam2
layout(set = 0, binding = 5) uniform sampler2D CathodeLanded;
#define phosphor CathodeLanded
layout(set = 0, binding = 6) uniform sampler2D CathodeGlass;
#define glass CathodeGlass
#include "mask.glsl"
#include "tube.glsl"

/* the window's 256 steps, blended by half of one so a slow glow has no edges; black is left black */
void show(vec2 window, mid3 shown)
{
    float grain = fract(52.9829189 * fract(dot(floor(window), vec2(0.06711056, 0.00583715)))) - 0.5;
    result = vec4(vec3((shown + mid(grain / 255.0) * clamp(shown * mid(62.5) - mid(0.25), mid(0.0), mid(1.0)))), 1.0);
}

/* The tube's light on the screen, held for as long as the display holds a picture */
void main() { vec2 at = PLACE; show(at, pow(tube(at, vec4(0.0, 0.0, VIEW), 1.0), vec3(1.0 / VIDEO_GAMMA))); }
