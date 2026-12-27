// Light with a shape, as the plain lists the graphics card is told of it (gpu.h): fx/glow.c makes them.
#pragma once
#include "fluid/four.h"

// ---- light with a shape
typedef struct { V3 at[2]; float r[2]; V3 c[2]; bool dot; float hides; } GpuLine;
typedef struct { V3 lo, hi; uint32_t from, many; } GpuNode;
typedef struct { size_t n; const Cell4 *v; size_t many; } GpuSkin;
typedef struct { uint32_t seed; const V3 *slopes; size_t many; } GpuNoise;
typedef enum { GPU_ORB, GPU_SHIELD, GPU_FLAME, GPU_SMOKE, GPU_BED } GpuBallKind;
/// A ball and what it is painted with. `goes`: how far while the lens is open.
typedef struct {
    V3 at, goes;
    float r, reach;
    GpuBallKind kind;
    V3 ramp[3];
    float px, wild, rise, by, licks[2];
    uint32_t rims;
    GpuSkin skins[3];
    GpuNoise noises[2];
    bool celled;               // a shield's cells: the nearest three of each of `side` * `side` places, .. and each one
    size_t side, nears, cells;
    const uint32_t (*near)[3];
    const Cell4 *cell;
    // A flame or its smoke; `n` of none: it is worked out as it is.
    struct { V3 lo, hi, mid, blue; float round, much, r, much_blue; V3 axis[33]; float wide; size_t n[3]; const V3 *v; size_t many; } fire;
} GpuBall;
typedef struct { V3 lo; float step; size_t n[3]; const float *heat; size_t many; V3 ramp[3]; float glow; } GpuMist;
/// A box of it that is aimed for: which of the lights it is, that as numbers, and what burns in each place.
typedef struct { size_t light; const uint32_t *flame; size_t flames; V3 lo; float wide; size_t n[3]; const V3 *burns; size_t many; } GpuCast;
typedef struct { V3 foot; float round, high, block; uint32_t seed; float breath; V3 ramp[3]; float by; } GpuChar;
/// All effects of a picture. `lines`: `many` at each of `moments`; `nodes`, `order`: the tree over them; `tiles`: what the fine tiles are to
/// a fire, a bit each by number.
typedef struct {
    const GpuLine *lines; size_t many, moments;
    const GpuNode *nodes; size_t n_nodes;
    const uint32_t *order; size_t n_order;
    const GpuBall *balls; size_t n_balls;
    const GpuMist *mists; size_t n_mists;
    const GpuCast *casts; size_t n_casts;
    const GpuChar *chars; size_t n_chars;
    uint64_t tiles[4];
    V3 lo, hi;
} GpuGlows;
