// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Jeffrey Wilbur. From Cathode, nativeshvc's CRT (https://github.com/jeff-strutb/nativeshvc, 6.43.1,
// commit 4bd8899, src/render/shaders/cathode/beam.frag). Changed 2026-12-30 by Tommy McLeroy: made a RetroArch slang preset
// (cathode.slangp says how). GNU Affero General Public License, version 3: LICENSE beside this file.

/* The light each line gives the window's pixels, for tube.glsl: a row for each line and a texel for each of the window's columns.
   Across a line, d lines from its middle, a gun's light is a normal distribution cut off at the most the window can show,
   min(high * exp(-d d sides), top): all of what makes it so is the same down the whole of a line's pixels there, so it is worked
   out once here and not at each of them. Three passes, BEAM 0 to 2, for the three; in alpha, a gun in each, what the glass
   brings to the line's middle.

   A bright line's middle would be brighter than the window can show. Cut off there it would be a duller line than the same one
   between two rows of dots, and white would pulse as it scrolls. So what is over goes to its shoulders: the middle is flat and the
   sides are steeper, and there is still a gap to the next line. Where the lines meet that costs white and the full colours a
   little: with the matrix (tube.glsl slots) they have about 250 of 255 left. */
const float STEEPER = 0.9;          /* how much, for each part of the window's most that the middle is over it */

/* the glass between its texels, smooth: a cubic B-spline, in four filtered reads */
vec3 through_glass(vec2 uv)
{
    vec2 size = vec2(textureSize(round_, 0)), at = uv * size - 0.5, i = floor(at), f = at - i;
    vec2 w0 = (1.0 - f) * (1.0 - f) * (1.0 - f) / 6.0, w1 = 2.0 / 3.0 - 0.5 * f * f * (2.0 - f);
    vec2 w3 = f * f * f / 6.0, w2 = 1.0 - w0 - w1 - w3;
    vec2 a = w0 + w1, b = w2 + w3, low = 0.5 / size;
    vec2 p = clamp((i - 0.5 + w1 / a) / size, low, 1.0 - low), q = clamp((i + 1.5 + w3 / b) / size, low, 1.0 - low);
    return a.y * (a.x * textureLod(round_, p, 0.0).rgb + b.x * textureLod(round_, vec2(q.x, p.y), 0.0).rgb)
         + b.y * (a.x * textureLod(round_, vec2(p.x, q.y), 0.0).rgb + b.x * textureLod(round_, q, 0.0).rgb);
}

void main()
{
    vec4 view = vec4(0.0, 0.0, VIEW);
    float above = 1.0, count = UNITS.y, pitch = view.w / count, half_pixel = 0.5 / pitch;
    float out_ = supply_out(texelFetch(glass, ivec2(0, 0), 0).a), grown = 1.0 + RASTER_GROWS * out_;
    float n = floor(PLACE.y);
    /* the place on the raster, as large as the supply has it now, and the window's that is */
    vec2 at = vec2((PLACE.x - 0.5 * view.z) / grown + 0.5 * view.z, (n + 0.5) * pitch);
    mid3 glow = mid3(through_glass(vec2(PLACE.x, (at.y - 0.5 * view.w) * grown + 0.5 * view.w) / view.zw));
    /* the raster runs on past the picture's edge, as a set's does behind its frame */
    vec2 read = vec2(along_line(at.x, view.z, float(textureSize(landed, 0).x)), (clamp(n, 0.0, count - 1.0) + 0.5) / float(textureSize(landed, 0).y)), off = 2.0 * at / view.zw - 1.0;
    float focus = (1.0 + 0.07 * dot(off, off)) * (1.0 + SPOT_SWELLS * max(out_, -0.3));
    float tight = 1.0 - 0.15 * clamp(above - 1.0, 0.0, 1.0);    /* light above white lets white itself have its lines */
    mid3 e = mid3(textureLod(landed, read, 0.0).rgb), tall = mid3(textureLod(tall_, read, 0.0).rgb) / max(e, mid3(0.0001));
    /* the spot over a pixel's own height too, its area kept: half the width is half the line and twice the peak */
    tall = clamp(tall, mid(0.9), mid(3.0)) * mid(focus * tight * SPOT_LEAST * count);
    mid3 narrow = inversesqrt(tall * tall + mid(half_pixel * half_pixel / 3.0));
    /* the brightest a line can be: what the glass brings lies on it, and has to fit under the window's most as well */
    mid3 room = mid(above) - glow;
    mid3 peak = mid(0.39894228) * e * narrow / room, over = max(peak - mid(1.0), mid(0.0));
    mid3 steep = mid(1.0) + mid(STEEPER) * over, x = clamp(peak * steep - mid(1.0), mid(0.0), mid(0.7));
    /* so much higher the distribution has to be for what is left of it under the window's most to be all of the light */
    mid3 up = mid(1.0) + x * (mid(0.243) + x * (mid(1.089) + x * mid(1.638)));
    narrow *= steep;
    mid3 share = one_share(e, room);
    vec3 high = vec3(mid(0.39894228) * share * narrow * up), sides = vec3(mid(0.5) * narrow * narrow), top = vec3(share / max(e, mid3(0.0001)) * room);
    result = BEAM == 0 ? vec4(high, glow.r) : BEAM == 1 ? vec4(sides, glow.g) : vec4(top, glow.b);
}
