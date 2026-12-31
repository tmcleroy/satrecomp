#version 450
// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Jeffrey Wilbur. From Cathode, nativeshvc's CRT (https://github.com/jeff-strutb/nativeshvc, 6.43.1,
// commit 4bd8899, src/render/shaders/cathode/gun.frag). Changed 2026-12-30 by Tommy McLeroy: made a RetroArch slang preset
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
layout(set = 0, binding = 2) uniform sampler2D CathodeDrive;
#define dots CathodeDrive
layout(set = 0, binding = 3) uniform sampler2D CathodeLandedFeedback;
#define before CathodeLandedFeedback
layout(set = 0, binding = 4) uniform sampler2D CathodeTallFeedback;
#define before_tall CathodeTallFeedback
#include "gun.glsl"
void main() { vec3 landed, tall; gun(landed, tall); result = vec4(landed, 1.0); }
