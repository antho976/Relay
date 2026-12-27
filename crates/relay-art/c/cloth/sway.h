// Cloth on something that moves, and points kept out of a wall that goes along with a clip: src/cloth/sway.rs in C.
#pragma once
#include "cloth/cut.h"

/// Where everything but the cloth is at one moment: its points if they were stiff, and the points of what it lies on.
typedef struct { V3s stiff, wall; D3 down; } ClothMoment;                          // down: what it weighs, and which way
typedef struct {
    const ClothSewn *body;    // its lengths are as it lies in `at`, and so are its folds: they are what it goes back to
    Reals free;               // how far each point may go from where it would be if it were stiff; 0 for what is held
    Ids over;                 // the point of the wall each hangs over, UINT32_MAX for what hangs over nothing
    double back, spring;      // how fast it is drawn back there, a second; and how it springs back, a second squared, for hair
    Reals gap;                // how near each point's middle comes to what it lies on
    Tris wall;
    Tri3s stands;             // what stands round it and does not move: a seat
    D3 wind;
    double air, blow;
    bool floored, care;       // care: looked at between its points too, and brought back the way it came
    double floor, rate;       // moments a second
    size_t steps;             // between two of them
    unsigned threads;
} ClothLoose;
/// Lets the cloth `x`, going at `v`, go through the moments, and gives where it is at each. Both are changed.
Why cloth_sway(Mem *m, const ClothLoose *l, D3s x, D3s v, const ClothMoment *const *moments, size_t many, ClothRings *out);

/// A wall that goes along with a clip. It reads `tris` and the points it was last told of for as long as it is used.
typedef struct ClothSwept ClothSwept;
ClothSwept *cloth_swept(Mem *m, V3s at, Tris tris, unsigned threads);
void cloth_swept_goes(ClothSwept *w, V3s at);
bool cloth_swept_far(const ClothSwept *w, V3 p, float most_, float *out);
/// How far off it points are, less than 0 inside; as far as it is looked at for one that is nowhere near.
Reals cloth_swept_off(Mem *m, const ClothSwept *w, D3s x);
/// Whether a place is between two parts of it that close on it.
bool cloth_swept_pinched(const ClothSwept *w, V3 p);
/// Moves points out of it, `gap` clear of it; one with a gap below zero stays. The same points each time.
void cloth_swept_clear(ClothSwept *w, D3s x, Reals gap);
