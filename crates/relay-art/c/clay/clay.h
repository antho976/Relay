// Clay: a body put together of balls, limbs, flaps and other bodies that run into one another, then drawn on, stroke by stroke, as a sculptor
// does. All of it is one distance, worked out only near the skin: a third of a millimetre over a thing half a metre large, tens of thousands of
// strokes, in seconds. What comes out is a fine closed skin with its marks, which is thinned and baked like any sculpted body.
//
// Steps go in their order. A stroke lies on the forms that were there before it, not on other strokes. What stands between CLAY_OPEN and CLAY_CLOSE is a body of its own, which the
// closing one joins to the rest, or cuts out of it. Metres; what cannot be made is answered with why.
#pragma once
#include "solid/solid.h"
#include "solid/sculpt.h"

typedef enum {
    CLAY_BALL,                              // at[0] its middle, by[0] its three radii, along `ways`
    CLAY_LIMB,                              // a round bar through `at`, by[i]: how far out it goes across, and along `ways[2]`, and degrees it is turned
    CLAY_FLAP,                              // a leaf `thick` thick with the outline `at` as seen along ways[2], as deep as the outline and `more` lie
    CLAY_BODY,                              // `body`
    CLAY_OPEN, CLAY_CLOSE,
    CLAY_LINE,                              // drawn on the skin through `at`, `wide.lo` to each side at its start and `wide.hi` at its end, standing out by `high` (below 0: in)
    CLAY_STROKES,                           // `n` strokes strewn on the skin, the way `by` goes round the places `at`
    CLAY_LOCKS,                             // the same as `n` tufts that stand on it
    CLAY_SOFTEN,                            // at[i], by[i]: how large a place, over how wide it is evened out; `cast` as a pull has it
    CLAY_PULL,                              // what is at `at` goes to `by`, all else with it, by how near it is
    CLAY_SWELL,                             // a soft form laid on along `at` as a line is: `high` at its middle, gone `wide.lo` from it; with a place in `more` a step, the side of that place `high` above the other
    CLAY_LAY                                // the `n` steps after it are a part in ways of its own: x towards `more[0]`, y the way of more[1] or as `by[0]` points, z off the skin, (0, 0, 0) at the skin at `at[0]`; `thick` large, or 0: `reach` of the way to more[0].
                                            // `spread`: how much of that the skin's way is taken over; `strands`: 1, more[0] says no depth; `seed`: 1, it stands off the skin, straight at more[0]. A CLAY_CLOSE with a `spread` above 0 closes a part too: all of it is felt as wide as it joins
} ClayIs;
typedef enum { CLAY_JOIN, CLAY_CUT, CLAY_KEEP } ClayHow;
typedef struct { float lo, hi; } ClaySpan;
/// What a kind does not name is not read.
typedef struct {
    ClayIs is;
    ClayHow how;
    float join;                             // over how wide it runs into what is there; below 0: as suits it
    V3s at, by, more;
    V3 ways[3];                             // right, up, and towards who looks at it, each one long
    bool cast;                              // a line: its places are seen along ways[2], and lie on the first skin there; else on the nearest. A pull: those pairs whose `more` begins above 0
    bool near; V3 eye;                      // with `cast`: seen from a lens at `eye`, not from far off
    float thick, reach;                     // `reach`, a pull: nothing farther off than this moves (0: all does)
    uint32_t n, seed, strands;              // `n` 0: as many as cover it; a line or a swelling: which it is of its call, from 1 on, for what is told of it; `strands`: cords a limb or a tuft is laid of, `deep` between them
    float deep, patchy, spread, lift, curl; // strokes: how much of it is left bare 0 to 1, degrees they stray; tufts: how far up their ends stand, S-bends
    ClaySpan wide, high, length;
    float taper;                            // a line: which share of it each end takes to run out
    bool boxed;                             // only in `within`. A pull or a softening with `cast`: places whose `more` begins with 2 are seen in a mirror, which stands at `within.lo` and faces along `within.hi`
    Box3 within;
    const struct Field *where;              // strokes only where this is, 0 to 1; NULL: everywhere
    const char *const *spare; uint32_t spares;  // strokes, tufts: forms with one of these marks they run out before
    float fine;                             // the narrowest there is in it, for how near its points lie; 0: as the rest
    const char *mark;                       // the paint finds what this step made under this name; NULL: none
    const Mesh *body, *part;            // part: of a close look what its frames see of the body, finer; NULL: none
} ClayStep;
LIST(ClayStep, ClaySteps);
typedef struct { float fine; ClaySteps steps; } Clay;      // `fine`: metres between points, 0 for what suits it
enum { CLAY_MARKS = 12 };                   // the most names a body's marks have

/// The body, closed, in triangles, with its marks. `by` is asked for `where`'s fields.
Why clay_made(Mem *mem, const Clay *c, const Makers *by, Mesh *out);
