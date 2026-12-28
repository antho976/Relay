// Fire as a light: how much burns in each place of it, so that a path aims for where it burns and a wall right beside a flame is lit
// by that flame's own shape. The C of src/render/flame.rs.
//
// Its places are few (some thirty up its height, each with the mean of what burns there) and lie in FLAME_PARTS parts or so that give as much
// each. From a point a part is chosen by what it could give there, then a place in it by what it gives, then a point in the place. Near
// by, where one point of a fire is nearly all there is to see, that is a poor way; there what a path finds by itself along its line
// through the fire counts (volume.c), and the two share by the chance each had.
#pragma once
#include "render/aim.h"

/// Halved until there are FLAME_PARTS or more: seven that all can be halved once more are FLAME_MOST. Only the first FLAME_PARTS are aimed for.
enum { FLAME_PARTS = 8, FLAME_MOST = 14 };
typedef struct { V3 at; float r2, gives; size_t from, to; } FlamePart;      // what it gives each way; its places among all of them
typedef struct { V3 lo, glow; float sum; } FlamePlace;                      // what a metre of it gives; what its part gives up to here, of all it does
typedef struct { float odds; uint8_t part; } FlameOdds;
LIST(FlamePlace, FlamePlaces);
LIST(FlameOdds, FlameOddss);
typedef struct {
    V3 lo;
    float wide;                  // how wide a place is
    size_t n[3];
    FlamePlaces places;
    FlamePart part[FLAME_MOST];
    size_t parts;
    FlameOddss odds;             // of each place of its box, the chance of a point there once its part is chosen, and that part
    float deep;                  // how far through it a way goes, about
    V3 glow;
    /// Metres, squared, nearer than which it lights hardly more: 0 as it is. For a flame that is shown darker than it lights, or what
    /// stands in it would be white.
    float soft;
} Flame;
typedef struct { float c[FLAME_PARTS]; } FlamePicks;

/// `burns`: what a metre of each place of a box gives, `n` places of `wide` a side from `lo` on. NULL when nothing burns.
Flame *flame_new(Mem *mem, V3 lo, float wide, const size_t n[3], V3s burns);
size_t flame_bytes(const Flame *f);
/// All of it as numbers one after another, as the graphics card reads it (air.wgsl).
Ids flame_words(Mem *mem, const Flame *f);
float flame_worth(const Flame *f, V3 p, const V3 *n);        // how much light it can give a place that faces `n`, or every way
FlamePicks flame_picks(const Flame *f, V3 p);                // the chance of each of its parts being aimed for from a point
/// The chance of a point in it, by a cubic metre, from where its parts have those of `picks`.
float flame_chance(const Flame *f, const FlamePicks *picks, V3 q);
float flame_counts(const Flame *f, float far);               // how much of what a place so far off gives counts
bool flame_aim(const Flame *f, V3 p, const float u[2], Aim *out);
