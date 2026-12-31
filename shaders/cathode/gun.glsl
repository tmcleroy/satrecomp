// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Jeffrey Wilbur. From Cathode, nativeshvc's CRT (https://github.com/jeff-strutb/nativeshvc, 6.43.1,
// commit 4bd8899, src/render/shaders/cathode/gun.frag). Changed 2026-12-30 by Tommy McLeroy: made a RetroArch slang preset
// (cathode.slangp says how). GNU Affero General Public License, version 3: LICENSE beside this file.

/* What the beam leaves along each line, straight from what the console sent: the light that landed, and in a second pass that
   light times how tall the spot was that brought it (in SPOT_LEASTs), so that both can be read between two samples.
   A line is worked out once here however many of the window's pixels it is tall (beam.glsl).

   Along the line two dots run together at their boundary by as much as their own light says (cathode.glsl melts).
   Across it the spot has to be tall enough for white to come near
   to filling the gap to the next line within the brightness the window has. */
mid3 edge(mid3 x)
{
    mid3 t = clamp(mid(0.5) + x * mid(1.0 / 4.472136), mid(0.0), mid(1.0));
    return t * t * (mid(3.0) - mid(2.0) * t);
}
/* what the glass (cathode.glsl NEAR, FAR) and the flare leave of it where the beam put it */
mid3 stays(mid3 e)
{
    mid c = clamp(max(e.r, max(e.g, e.b)), mid(0.0), mid(1.0));
    return e * (mid3(1.0 - NEAR - FAR) - mid(FLARE * 1.35) * c / (c + mid(0.35)));
}
/* how far two dots beside each other run together, in thousandths of the picture's height, by the brighter of them (cathode.glsl): with the focus there */
mid3 melts(mid3 most, mid focus) { return (mid(1.0) + mid(0.6) * most / (most + mid(0.10))) * focus; }
/* a spot's standard deviation for each gun driven to `drive`, in SPOT_LEASTs. Space charge widens it with current; the three share
   one supply and one focus voltage, so each also gives a little when the others are driven, and never less for it. The curve is
   current to the power 0.92 up to where it stops growing, soon after 0.5: c^0.92 / (1 + (2 c)^4)^(1/4), within a 260th of the spot */
mid3 spot(mid3 drive)
{
    mid3 c = clamp(drive + mid(0.22) * max(dot(drive, mid3(LUMA)) - drive, mid(0.0)), mid(0.0), mid(1.2));
    c *= mid(1.30875) + c * (mid(-1.01732) + c * (mid(1.70055) + c * (mid(-4.71034) + c * (mid(4.77312) - c * mid(1.56333)))));
    return mid3(1.02, 0.97, 1.03) * (mid(1.0) + mid(SPOT_GROWS / SPOT_LEAST) * c);
}

void gun(out vec3 landed, out vec3 tall)
{
    ivec2 p = ivec2(PLACE);
    int n = p.y;
    float shape = SHAPE, along = (float(p.x) + 0.5) / SIZE.x, off = 2.0 * along - 1.0;
    float focus = 1.0 + 0.10 * off * off;                /* a little wider toward the sides */
    float pixel = 1.0 / VIEW.y;                        /* the window's, in heights: the spread is over its own width too */
    float band = WIDE * WIDE + pixel * pixel / 12.0;
    landed = tall = vec3(0.0);           /* tall: in SPOT_LEASTs */
    /* a dot is a stretch of the line at one voltage, so what lands here of it is known exactly: from its boundary with the
       dot before it to the one with the dot after. The edges as smoothstep draws them are within a hundredth or two of the
       normal distribution's integral, and end */
    float dot_wide = shape / UNITS.x, x = along * UNITS.x, here = floor(x);
    int last = textureSize(dots, 0).x - 1;
    int reach = int(ceil(2.236 * sqrt(0.0016 * 0.0016 * focus * focus + band) / dot_wide));     /* as far as the widest goes */
    mid wider = mid(focus), band_ = mid(band * 1000000.0), apart = mid(dot_wide * 1000.0), at = mid(x - here);      /* lengths in thousandths of the height */
    mid3 e = mid3(texelFetch(dots, ivec2(clamp(int(here) - reach, 0, last), n), 0).rgb), passed = mid3(1.0), light = mid3(0.0), high = mid3(0.0);
    for (int j = -reach; j <= reach; j++) {
        mid3 next = mid3(texelFetch(dots, ivec2(clamp(int(here) + j + 1, 0, last), n), 0).rgb), wide = melts(max(e, next), wider);
        mid3 beyond = edge((at - mid(j + 1)) * apart * inversesqrt(wide * wide + band_));
        mid3 part = stays(e) * (passed - beyond);
        light += part;
        high += part * spot(e);
        passed = beyond;
        e = next;
    }
    landed = vec3(max(light, mid(0.0)));
    tall = vec3(max(high, mid(0.0)));
    /* A picture's light already holds the tail of its own glow. Only what is left of a brighter one before it is
       seen, so a still picture is steady however unevenly the pictures come. The tail ends below the least light
       the window can show. */
    if (push.FrameCount > 0u) {
        vec3 held = texelFetch(before, p, 0).rgb;
        vec3 glow = max(left_after(held, SECONDS) - left_after(landed, SECONDS) - 0.000004, 0.0);
        landed += glow;
        tall += glow * texelFetch(before_tall, p, 0).rgb / max(held, vec3(0.000001));
    }
}
