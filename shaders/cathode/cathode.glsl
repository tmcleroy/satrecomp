// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Jeffrey Wilbur. From Cathode, nativeshvc's CRT (https://github.com/jeff-strutb/nativeshvc, 6.43.1,
// commit 4bd8899, src/render/shaders/cathode/cathode.glsl). Changed 2026-12-30 by Tommy McLeroy: made a RetroArch slang preset
// (cathode.slangp says how). GNU Affero General Public License, version 3: LICENSE beside this file.
// What the passes share. A picture's lines are its rows, a texel a dot; VIEW is the picture on the screen, in pixels.
layout(std140, set = 0, binding = 0) uniform UBO { mat4 MVP; } global;
layout(push_constant) uniform Push { vec4 OutputSize; vec4 OriginalSize; vec4 FinalViewportSize; uint FrameCount; } push;
#define SIZE push.OutputSize.xy
#define UNITS push.OriginalSize.xy
#define VIEW push.FinalViewportSize.xy
#define SHAPE (VIEW.x / VIEW.y)
#define PLACE (vTexCoord * SIZE)    /* this pixel's middle: gl_FragCoord is upside down in some drivers' last pass */
#define SECONDS (1.0 / 60.0)        /* since the picture before */
#define mid float
#define mid3 vec3
#define FromVertex(what) layout(location = 0) what vec2 vTexCoord

const float PI = 3.14159265;
const float VIDEO_GAMMA = 2.2;      /* the guns' and the window's alike: a flat colour comes out as it went in */
const vec3 LUMA = vec3(0.299, 0.587, 0.114);

float luminance(vec3 c) { return dot(c, LUMA); }
vec3 to_light(vec3 v) { return pow(max(v, 0.0), vec3(VIDEO_GAMMA)); }
vec3 to_voltage(vec3 l) { return pow(max(l, 0.0), vec3(1.0 / VIDEO_GAMMA)); }

/* A spot's standard deviation, not driven, and how much more it has at the most (gun.frag). A well kept
   set's focus holds at its brightest: past the middle tones the spot hardly
   opens further, so white, too, has a gap between its lines, with four fifths
   of their light. It could not be deeper in a window with no light above its
   white, which has none to give a line back what its gap takes: white and the
   full colours would lose more than the fiftieth or so they do. */
const float SPOT_LEAST = 0.00085;   /* 0.19 of a line of 224 */
const float SPOT_GROWS = 0.00118;

/* The phosphor. Its glow, n, falls as dn/dt = -n/t - k n n: europium's
   red by the first term alone, the sulphide green and blue also by the second,
   so they lose a highlight fast and its last glow slowly. This is the exact
   answer after any time, so the refresh rate does not matter. */
const vec3 HOLDS = vec3(0.0042, 0.0044, 0.0039);    /* t, seconds */
const vec3 PAIRS = vec3(0.0, 2.0, 2.0);             /* k t */
vec3 left_after(vec3 n, float seconds)
{
    vec3 r = exp(-seconds / HOLDS);
    return n * r / (1.0 + n * PAIRS * (1.0 - r));
}

const float WIDE = 0.00048;             /* the video amplifiers' band, as a standard deviation along the line */
/* How far two dots beside each other run together (gun.frag), a standard deviation along the line for each gun: 0.0010 and up to
   0.0006 more. The brighter the
   brighter of the two, the larger the spot and the further it reaches; it grows gently, and by nothing else, so that no edge
   looks unlike the one beside it. The light of the two is only moved, evenly, across their boundary. */

/* The tube's high voltage. Its supply is regulated, but not at once: a picture suddenly brighter draws more current than it is
   ready for, and until it has made up for that the beam is slower: it bends further, so the raster grows, and it focuses worse,
   so the spot does. Suddenly darker, the other way. glass.frag keeps how far the supply is out, in parts of a white screen's
   whole load, in the alpha of its first texel, and the load itself in the next one's. What a set that was well kept leaves of
   a small change is nothing. */
const float RECOVERS = 0.16;            /* seconds */
const float RASTER_GROWS = 0.009;      /* of its size, at a white screen's load from nothing */
const float SPOT_SWELLS = 0.5;         /* of its width */
float supply_out(float kept) { return kept * smoothstep(0.02, 0.12, abs(kept)); }

/* A gun driven hard has more electrons in its beam than the lens can bring to one spot: some land close round it, in a flare that
   grows with the current. So a highlight blooms and a middle tone hardly does. The share of a dot's light that does, by the
   most any of its guns is driven to: its hue goes with it. */
const float FLARE = 0.09;
float flares(vec3 e) { float c = clamp(max(e.r, max(e.g, e.b)), 0.0, 1.0); return FLARE * 1.35 * c / (c + 0.35); }

/* What of a point's light the glass puts elsewhere (glass.frag) */
const vec3 NEAR = vec3(0.028, 0.0264, 0.0296), FAR = vec3(0.012, 0.0111, 0.0129);     /* no more, or the black in and round small writing turns grey */

/* The trap (wave.frag, dots.frag, veil.frag): how far along the line it looks, a standard deviation: longer is narrower.
   A picture stretched wider is the same signal: it is as much wider on the screen. */
const float RINGS = 0.016;
const float DOT = 0.00521;              /* the widest dot a set is sent, a 256-dot line's at 4:3 */
/* What the trap may take of dots that alternate. A trap by itself takes every other dot wherever it is, and small writing with
   its strokes that close is run together. A good set has a comb as well, which holds each line against those beside it: what
   changes places from line to line, as a dither's dots do, is taken, however small it is; what stands in columns stays.
   opposed: how much of the wave of every other dot has turned over on a line one or two away, of this line's own. Of two rows
   of small letters it can be half.
   tall: how many lines the column goes on for. A set with a comb shows a waterfall or lamplight drawn in columns as columns;
   here those run together, as they were meant to, being taller than a letter's strokes. */
float combed(float opposed, float tall) { return max(smoothstep(0.55, 0.85, opposed), smoothstep(8.0, 16.0, tall)); }
const int TALLEST_LOOKED = 15;
float trap_stretch() { return clamp(SHAPE / (UNITS.x * DOT), 1.0, 1.5); }


/* A dither as it is drawn: a section of the dots where two colours change places from dot to dot, along the line and from line to
   line. The trap above looks along a line, and at a section's edge, or where it is narrow, what it looks at is mostly not the
   section. But the dots themselves say where it is, to the dot, whatever its shape and however narrow it gets.

   A dot of the grid is alone, unlike all four beside it, with its own colour again across a corner and next but one. Many of
   them near each other, of the same two colours, are a dither, and every dot that belongs to it runs together to the full.
   Writing is not one: its strokes go on from dot to dot, and a slanted one, whose dots are alone, has no next but one.
   weave.frag marks the grid's dots, wave.frag and woven.frag count them, along the line and then from line to line, and dots.frag
   gives a section the dots at its edges; veil.frag does all of it for a layer's cover. */
const ivec2 BESIDE[4] = ivec2[4](ivec2(-1, 0), ivec2(1, 0), ivec2(0, -1), ivec2(0, 1));
/* whether two colours are one, against the step to the other of a dither's two */
bool alike(vec3 a, vec3 b, float step_) { a -= b; return dot(a, a) < 0.25 * step_; }
/* The scene's dots as the passes that look for dithers read them: f[3].x texels to a dot (one, or three where edges lie between
   dots, so that whatever is a third of a dot wide has one), each a whole number of dots from the next one's */
/* what the passes after weave.frag read of a dot: its light, and in alpha 0 or which beside it is the grid's other colour */
#define GRID_OF(dots, dot_) \
    vec4 at_dot(ivec2 p, ivec2 by) { return texelFetch(dots, clamp(p + by * ivec2(dot_, 1), ivec2(0), textureSize(dots, 0) - 1), 0); } \
    vec3 partner(ivec2 p, ivec2 by, float which) { return at_dot(p, by + ivec2(which < 1.5 ? -1 : which < 2.5 ? 1 : 0, which < 2.5 ? 0 : which < 3.5 ? -1 : 1)).rgb; } \
    /* whether dot e, so many along and lines down, is one of the grid of these two colours, either of them */ \
    bool of_pair(ivec2 p, ivec2 by, vec4 e, vec3 one, vec3 other, float step_) \
    { \
        if (e.a < 0.5) \
            return false; \
        bool first = alike(e.rgb, one, step_); \
        return (first || alike(e.rgb, other, step_)) && alike(partner(p, by, e.a), first ? other : one, step_); \
    }
