// What the files of comb/ share: luck, a place on the skin, the locks that grew.
#pragma once
#include "comb/comb.h"

/// A hair's luck, 0 to 1, by its number and by what it is for: the same whoever asks and in whatever order.
static inline float comb_luck(uint32_t seed, uint32_t i, uint32_t k) {
    uint64_t x = ((uint64_t)seed << 32 | i) + (uint64_t)k * 0x9e3779b97f4a7c15u + 0x632be59bd9b4e019u;
    x = (x ^ x >> 30) * 0xbf58476d1ce4e5b9u;
    x = (x ^ x >> 27) * 0x94d049bb133111ebu;
    x ^= x >> 31;
    return (float)(x >> 40) * 0x1p-24f;
}
static inline float comb_side(uint32_t seed, uint32_t i, uint32_t k) { return comb_luck(seed, i, k) * 2.f - 1.f; }
static inline float comb_ease(float a, float b, float x) {
    float t = b > a ? withinf((x - a) / (b - a), 0.f, 1.f) : x < a ? 0.f : 1.f;
    return t * t * (3.f - 2.f * t);
}
static inline float comb_mix(float a, float b, float t) { return a + (b - a) * t; }
#define COMB_TURN 6.2831853f
static inline V3 comb_flat(V3 a, V3 up) { return sub(a, mul(up, dot(a, up))); }       // what of it lies in the skin
static inline V3 comb_across(V3 up) { return unit(fabsf(up.c[2]) < 0.9f ? cross(v3(0.f, 0.f, 1.f), up) : cross(v3(0.f, 1.f, 0.f), up)); }
/// `a` turned round `axis`, which is one long.
static inline V3 comb_turned(V3 a, V3 axis, float by) {
    float c = cosf(by), s = sinf(by);
    return add(add(mul(a, c), mul(cross(axis, a), s)), mul(axis, dot(axis, a) * (1.f - c)));
}

// ---- lie.c
/// A place on the skin with all that is said there.
typedef struct { V3 at, up, flow; float grows, length, lift, curl, mix; uint32_t tri; } CombSpot;
LIST(CombSpot, CombSpots);
CombSpot comb_spot(const CombGround *g, uint32_t tri, const float share[3]);
/// The nearest of the skin, no farther than `far`; how far in `d`.
bool comb_nearest(const CombGround *g, V3 p, float far, CombSpot *out, float *d);
/// Which way hair lies there, partings and swirls too.
V3 comb_lies(const CombAsk *a, const CombGround *g, const CombSpot *s);
typedef struct { float d, along; V3 at, way; } CombBeside;      // along: 0 at the line's beginning to 1 at its end
CombBeside comb_beside(V3s line, V3 p);
/// About `n` places, evenly apart in the large, more where more grows. by: how much of them each point of the ground asks for, NULL as much as grows there.
CombSpots comb_sown(Mem *m, const CombGround *g, const Floats *by, size_t n, uint32_t seed, bool loose);
double comb_area(Mem *m, const CombGround *g, const Floats *by, Reals *sums);     // of what grows, each piece as often as `by` has it; `sums` for a pick by luck

// ---- grow.c
/// A lock's middle, `n` points of the list: from `first` on. own: its number for all luck; wide: at its widest; tone: 0 to 1, of the second colour.
typedef struct { uint32_t first, n, own; float length, wide, tone, curl; CombSpot root; } CombLock;
LIST(CombLock, CombLocks);
typedef struct { V3s at, up; CombLocks locks; } CombGrown;       // up: out of the skin at each point

// ---- a mesh of hair as it is made
typedef struct { V3s at, up; Floats sway; Tris tris; V2s uv; Floats own; } CombMesh;
static inline uint32_t comb_point(Mem *m, CombMesh *k, V3 at, V3 up, float sway) {
    PUSH(m, k->at, at);
    PUSH(m, k->up, up);
    PUSH(m, k->sway, sway);
    return (uint32_t)k->at.n - 1;
}
static inline void comb_tri(Mem *m, CombMesh *k, const uint32_t v[3], const V2 uv[3], float own) {
    // Where a strip turns on the spot one of it may have no area, which `check` counts as a fault.
    if (len(cross(sub(AT(k->at, v[1]), AT(k->at, v[0])), sub(AT(k->at, v[2]), AT(k->at, v[0])))) < 1.5e-10f) return;
    PUSH(m, k->tris, (Tri){{v[0], v[1], v[2]}});
    for (int i = 0; i < 3; i++) PUSH(m, k->uv, uv[i]);
    PUSH(m, k->own, own);
}

// ---- lay.c
/// A hair by itself, as a rod of `sides` or a folded blade; a strip of a lock.
void comb_rod(Mem *m, CombMesh *k, const V3 *at, size_t n, float wide, float blunt, uint32_t sides, CombTile tile, float own);
void comb_blade(Mem *m, CombMesh *k, const V3 *at, const V3 *up, size_t n, float wide, float fold, bool shaped, CombTile tile, float own);
void comb_strip(Mem *m, CombMesh *k, const V3 *at, const V3 *up, size_t n, float wide, float bulge, float roll, bool flip, CombTile tile, float own);
Why comb_shells(Mem *m, const CombAsk *a, const CombGround *g, uint32_t slices, float tile, CombMesh *k);
// ---- braid.c
void comb_tails(Mem *m, const CombAsk *a, const CombGround *g, uint32_t tris, unsigned threads, CombMesh *k, CombCost *cost);
