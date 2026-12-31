// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Jeffrey Wilbur. From Cathode, nativeshvc's CRT (https://github.com/jeff-strutb/nativeshvc, 6.43.1,
// commit 4bd8899, src/render/shaders/cathode/mask.glsl). Changed 2026-12-30 by Tommy McLeroy: made a RetroArch slang preset
// (cathode.slangp says how). GNU Affero General Public License, version 3: LICENSE beside this file.
/* mask.glsl: what the lines and the slots share, for beam.frag and tube.glsl */
/* how much of a pattern of `freq` cycles a pixel these pixels can show: all of it to about four pixels a
   cycle, none by two and a half, so it is gone before it could beat with them */
float shows(float freq) { return 1.0 - smoothstep(0.24, 0.42, freq); }
const float TRIADS = 430.0;         /* the mask's, to a picture height: 0.95 mm on a 27 inch set, 1.1 on a 32 */

/* the place along gun.frag's rows of a pixel's on the raster */
float along_line(float x, float wide, float samples) { return clamp(x / wide, 0.5 / samples, 1.0 - 0.5 / samples); }

/* What the gaps, the lines' and the slots', cost a gun is near enough this share of its light, by how hard it is driven. A pale
   colour's strongest gun alone would lose it, and the colour some of its strength: so all three give up the strongest one's share, and it keeps it.
   For a gun near its most, by what of either the pixels can show */
mid3 one_share(mid3 e, mid3 above)
{
    mid cost = mid(0.58 * shows(UNITS.y / VIEW.y) + 0.30 * shows(TRIADS / VIEW.y));
    mid3 near = max(e / above - mid(0.74), mid(0.0)), left_ = mid(1.0) - cost * near * near;
    return e * min(left_.r, min(left_.g, left_.b)) / left_;
}
