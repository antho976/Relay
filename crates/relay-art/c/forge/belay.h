// What is laid over a finished thing and drawn taut: the way it takes there, its ends, what holds it. belay.c finds the way and lays a strap,
// latch.c makes the hardware a strap runs through, hitch.c cord and its knots, swathe.c what is wound.
#pragma once
#include "forge/in.h"
#include "mesh/bvh.h"

/// A line that lies on something: the places of its underside, the way out there, and which of them stay where they were put.
typedef struct { V3s p, n; Flags held; bool closed; } Laid;       // held: how, belay.c
typedef struct {
    Mem *m;
    const Bvh *g;                                                           // what it lies on; NULL: the air
    float wide, gap;                                                        // how broad it rests, and how far over the skin
    float twice[2], over;                                                   // that far from either end it lies `over` higher: on its own end, folded under it
} Taut;
/// From one place to the next the way a string pulled taut takes over what is there: never through it, straight over hollows.
Why belay_first(const Taut *t, V3s places, const V3 *out, bool closed, Laid *to);
/// Drawn taut again, its held places as they are; `step`: how far apart its places are at last.
void belay_drawn(const Taut *t, Laid *l, float step);
/// A free end that hangs from `at`, where it still goes along `way`: `stiff` metres is how long a piece of it stands out by itself.
Laid belay_hung(const Taut *t, V3 at, V3 way, V3 out, float long_, float stiff);
/// A stretch with both ends held that sinks by its weight and lies on what is under it.
void belay_sunk(const Taut *t, V3s p, float stiff);
/// How far over the line from `a` to `b` the thing under it stands up, over so much width.
float belay_high(const Taut *t, V3 a, V3 b, V3 out, float wide);
/// Where the surface nearest to a place is, and the way out there, evened over `about`; false when none is within `far`.
bool belay_foot(const Bvh *g, V3 at, float far, float about, V3 *on, V3 *out, float *off);

// ---- latch.c: with its middle at the origin of `at`, the strap along x, its back at height 0
typedef struct {
    float left, right;                                                      // where the two bars are along x
    float high, r;                                                          // how high their middles are, and how thick they are, a radius
    float right_r;                                                          // the right one's, where it is another
    float half, broad;                                                      // half its length; its whole breadth
    bool plastic, whole, loose;                                             // `whole`: the strap goes through uncut; `loose`: the right half is drawn through, its end free
    bool belt;                                                              // the right half goes under the far side, over the bar and on over the left half, a tongue through it
} Latch;
bool latch_of(Text kind, float wide, float thick, Latch *out);              // false: there is none of that name
void latch_make(Loft *k, Text kind, const Lie *at, float wide, float thick);

// ---- the parts of one, by number: what it is of, metal, thread, plastic; NULL where there is nothing of it
void belay_names(const RBelay *b, const char *out[4]);
Why belay_strap(Loft o[4], const RBelay *b, const Bvh *g);
Why hitch_cord(Loft o[4], const RBelay *b, const Bvh *g);
void swathe_names(const RSwathe *w, const char *out[4]);
Why swathe_round(Loft o[4], const RSwathe *w, const Bvh *g);
void swathe_roll(Loft *k, const RRolled *r);
void hitch_bar(Loft *k, Laid l, float r, float lift);                       // a round thing along a line, laid out along and round it
size_t hitch_sides(float r);                                                // as many sides as an eye a foot away takes for round
void hitch_whip(Loft *k, V3s mid, float from, float to, float r, float thread);     // thread wound close round it from one place along it to another
