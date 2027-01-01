// What happens when a part moves: two stiff bodies, one of them led past the other through many steps, and where on that way the one comes into the other, how deep,
// how near it comes where it does not, and whether it reaches what it is to reach. Parts that touch on purpose are no news: a place of the one that lies in the other counts
// only as far as it lies from where the moving one was at the start, for what was filled then is the pin in its hole, the slide in its groove.
//
// Only what shuts in something has an inside. A piece with an open edge, a straw, a leaf, a sheet of paper, has none: how deep another is in it is no number. It is left out
// of inside and outside, which it would spoil for the closed pieces beside it, and what of it comes into the closed ones of the other is told by itself, as crossing.
//
// Places all over both skins are led along, each by itself: one that is a hand away from everything leaps a hand on, so a way of a thousand steps costs few looks.
#pragma once
#include "mesh/bvh.h"
#include "mesh/mesh.h"
#include "mesh/winding.h"

/// A body made ready: its outer skin alone (what lies within another piece of it is nobody's wall), and places all over that.
/// `wind`, `solid`: of its closed pieces alone (`solid` is empty where there is nothing else: `tree` is that then); the first `firm` places are on those, the rest on sheets.
typedef struct { Bvh tree, solid; Winding wind; V3s at; size_t firm; float fine; } TurnsBody;
/// `fine`: how far apart its places lie, metres; farther where that were more than TURNS_MOST of them beside its own points.
enum { TURNS_MOST = 120000, TURNS_STEPS = 20000 };
TurnsBody turns_body(Mem *m, const Mesh *of, float fine, unsigned threads);

/// One moment of the way: `far` metres deep, or off; `a`, `b`: where on the one and on the other, each as it was made. Not `any`: there is none.
typedef struct { bool any; uint32_t step; float far; V3 a, b; } TurnsAt;
typedef struct {
    Flags in;                   // by step: 1 where the one is in the other deeper than a hair
    TurnsAt first, worst;       // the first step of those, and the deepest
    TurnsAt near;               // how near it comes to what it was not near to at the start; only where the one never is in the other, nor crosses it
    Flags over[2];              // by step: 1 where a sheet of a and a closed piece of b cross; and a sheet of b and a closed piece of a
    TurnsAt cross[2];           // where most of that sheet is through; `far` is how far the place lies in the closed piece, which is not how deep the two are in one another
    TurnsAt reach;              // where the two are nearest at all, 0 where they touch: the first such step
} TurnsPair;
/// `rel`, by step: where a place of `a`, as it was made, lies in `b`, as that was made. Stiff: turned and moved, nothing else. TURNS_HITS: all but `reach`; TURNS_REACH: that one.
/// `far`: one that stays farther off than that is not looked at for `near`; INFINITY: whatever it is.
enum { TURNS_HITS = 1, TURNS_REACH = 2 };
LIST(Xf, TurnsWay);
TurnsPair turns_pair(Mem *m, const TurnsBody *a, const TurnsBody *b, TurnsWay rel, float hair, float far, unsigned what, unsigned threads);
