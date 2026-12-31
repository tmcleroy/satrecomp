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
layout(set = 0, binding = 2) uniform sampler2D CathodeSpread;
#define from CathodeSpread
layout(set = 0, binding = 3) uniform sampler2D CathodeDrive;
#define near CathodeDrive
layout(set = 0, binding = 4) uniform sampler2D CathodeGlassFeedback;
#define before CathodeGlassFeedback
#define round_ from     /* the same, filtered */

/* Light spread in the glass. Its Gaussian is across.slang and spread.slang; this is the sum, for beam.glsl to read with a cubic spline.
   Near: light scattered in the phosphor powder and its aluminium backing, a dot or so: the spline is as wide as that.
   Far: light the faceplate's front reflects back at the phosphor. What meets it steeply mostly leaves; some is scattered on its
   way, and is the Gaussian. What meets it flatter than the critical angle, 41 degrees for glass, all comes back, and lands no
   nearer than 1.75 thicknesses of the glass from where it left: a faint ring round a bright spot, sharp inside and
   fading outward as the way gets longer and the tinted glass takes more. */
const float RING = 0.10;             /* of the far light: no more, or the black round a page of writing turns grey, and what is coloured beside white pales */
const int TAPS = 48;
/* where the light that comes back lands, in picture heights, as often as it does: Lambert's law, the square of the way, and glass that
   passes 0.55 of what goes straight through. For k of TAPS, with a face 12 mm thick on a 480 mm picture (0.025):
   some = -log(1 - (k + 0.5) / TAPS), far = 2 x 0.025 x (0.873 + 0.475 some), the way it goes 2.39996323 k */
const vec2 RETURNS[TAPS] = vec2[](
    vec2(0.0438987, 0.0000000), vec2(-0.0327422, 0.0299945), vec2(0.0039272, -0.0447484), vec2(0.0276524, 0.0360677),
    vec2(-0.0452850, -0.0080103), vec2(0.0392686, -0.0249795), vec2(-0.0122289, 0.0454908), vec2(-0.0219784, -0.0423181),
    vec2(0.0453494, 0.0165615), vec2(-0.0451893, 0.0186535), vec2(0.0209859, -0.0448456), vec2(0.0150105, 0.0478560),
    vec2(-0.0439654, -0.0254788), vec2(0.0502922, -0.0110566), vec2(-0.0300171, 0.0426962), vec2(-0.0067997, -0.0524728),
    vec2(0.0410263, 0.0345770), vec2(-0.0543735, 0.0022485), vec2(0.0391357, -0.0389453), vec2(-0.0025881, 0.0559710),
    vec2(-0.0364430, -0.0436709), vec2(0.0572430, 0.0077020), vec2(-0.0481617, 0.0335097), vec2(0.0130860, -0.0581687),
    vec2(0.0301353, 0.0525900), vec2(-0.0587288, -0.0187361), vec2(0.0569410, -0.0263082), vec2(-0.0246523, 0.0589054),
    vec2(-0.0220142, -0.0612050), vec2(0.0586827, 0.0308420), vec2(-0.0653805, 0.0172341), vec2(0.0373239, -0.0580472),
    vec2(0.0119404, 0.0694775), vec2(-0.0569881, -0.0441348), vec2(0.0735252, -0.0060914), vec2(-0.0513418, 0.0554990),
    vec2(0.0003785, -0.0775844), vec2(0.0535801, 0.0590642), vec2(-0.0817724, -0.0075786), vec2(0.0675199, -0.0512452),
    vec2(-0.0157035, 0.0863203), vec2(-0.0485394, -0.0771340), vec2(0.0917211, 0.0251370), vec2(-0.0888522, 0.0455975),
    vec2(0.0367910, -0.0992375), vec2(0.0429184, 0.1054281), vec2(-0.1138256, -0.0539441), vec2(0.1453040, -0.0447988));

/* the supply's two numbers (cathode.glsl) for texels 0 and 1 of the first row. The load is kept as less than nothing, which no
   target that was never drawn holds: what came before is then not known, and is taken to have been the same */
float supply(int which)
{
    float load = 0.0;
    int wide = textureSize(round_, 0).x, reads = (wide + 1) / 2;
    for (int x = 0; x < reads; x++)     /* two columns a read */
        load += textureLod(round_, vec2((2.0 * float(x) + 1.0) / float(wide), 0.5 / float(textureSize(round_, 0).y)), 0.0).a;
    load /= float(reads);
    if (which == 1)
        return -load - 0.0625;
    if (push.FrameCount == 0u)
        return 0.0;
    float was = -texelFetch(before, ivec2(1, 0), 0).a - 0.0625;
    if (was < -0.03)
        return 0.0;
    float out_ = texelFetch(before, ivec2(0, 0), 0).a * exp(-SECONDS / RECOVERS) + load - was;
    return abs(out_) < 0.002 ? 0.0 : clamp(out_, -1.0, 1.0);
}

void main()
{
    ivec2 size = textureSize(from, 0), p = ivec2(PLACE);
    float shape = SHAPE;
    vec3 sum = vec3(0.0);
    vec2 low = 0.5 / vec2(size), here = PLACE / SIZE;
    for (int k = 0; k < TAPS; k++) {
        sum += textureLod(round_, clamp(here + RETURNS[k] * vec2(1.0 / shape, 1.0), low, 1.0 - low), 0.0).rgb;
    }
    sum = mix(texelFetch(from, p, 0).rgb, sum / float(TAPS), RING);
    result = vec4(sum + NEAR * texelFetch(near, p, 0).rgb, p.y == 0 && p.x < 2 ? supply(p.x) : 1.0);
}
