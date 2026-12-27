// Four numbers worked on at once, for what is looked up a hundred million times: the C of src/fluid/four.rs, and of the two that look
// air up between its cells.
#pragma once
#include <emmintrin.h>
#include "base/vec.h"

typedef struct { float c[4]; } Cell4;
LIST(Cell4, Cell4s);
typedef __m128 F4;
#define EVER static inline __attribute__((always_inline))
EVER F4 f4_of(const Cell4 *a) { return _mm_loadu_ps(a->c); }
EVER F4 f4_all(float x) { return _mm_set1_ps(x); }
EVER F4 f4_at(V3 p) { return _mm_setr_ps(p.c[0], p.c[1], p.c[2], 0.f); }
EVER Cell4 f4_to(F4 a) { Cell4 o; _mm_storeu_ps(o.c, a); return o; }
EVER F4 f4_mix(F4 a, F4 b, F4 t) { return a + (b - a) * t; }

/// Looks up places between cells (in cells; a cell's middle is at a half).
typedef struct { const Cell4 *v; size_t n[3], sy, sz; F4 top; } AirLook;
static inline AirLook air_look(Cell4s v, const size_t n[3]) {
    if (n[0] < 2 || n[1] < 2 || n[2] < 2 || v.n != n[0] * n[1] * n[2]) give_up("air that is no box of cells");
    return (AirLook){v.p, {n[0], n[1], n[2]}, n[0], n[0] * n[1], _mm_setr_ps((float)n[0] - 1.001f, (float)n[1] - 1.001f, (float)n[2] - 1.001f, 0.f)};
}
/// The first of the eight cells round a place, and how far it is on from that one. All eight are in the box, whatever the place is:
/// what is no number is 0 after the first `max`, and nothing goes past `top`.
EVER size_t air_place(const AirLook *l, F4 p, Cell4 *f) {
    F4 q = _mm_min_ps(_mm_max_ps(p - f4_all(0.5f), _mm_setzero_ps()), l->top);
    __m128i i = _mm_cvttps_epi32(q);
    int32_t o[4];
    memcpy(o, &i, sizeof o);
    *f = f4_to(q - _mm_cvtepi32_ps(i));
    return (size_t)o[0] + l->sy * (size_t)o[1] + l->sz * (size_t)o[2];
}
EVER F4 air_at(const AirLook *l, F4 p) {
    Cell4 f;
    const Cell4 *v = l->v + air_place(l, p, &f);
    F4 fx = f4_all(f.c[0]), fy = f4_all(f.c[1]);
#define ROW(o) f4_mix(f4_of(v + (o)), f4_of(v + (o) + 1), fx)
    F4 near = f4_mix(ROW(0), ROW(l->sy), fy), far = f4_mix(ROW(l->sz), ROW(l->sz + l->sy), fy);
#undef ROW
    return f4_mix(near, far, f4_all(f.c[2]));
}
/// The least and the most of the eight.
EVER void air_range(const AirLook *l, F4 p, F4 *lo, F4 *hi) {
    Cell4 f;
    const Cell4 *v = l->v + air_place(l, p, &f);
    F4 x = f4_of(v), y = f4_of(v + 1), a = _mm_min_ps(x, y), b = _mm_max_ps(x, y);
    size_t next[3] = {l->sy, l->sz, l->sz + l->sy};
    for (int k = 0; k < 3; k++) {
        x = f4_of(v + next[k]);
        y = f4_of(v + next[k] + 1);
        a = _mm_min_ps(_mm_min_ps(a, x), y);
        b = _mm_max_ps(_mm_max_ps(b, x), y);
    }
    *lo = a;
    *hi = b;
}

/// A small box of whirling air that meets itself on all sides, of speed 1 on average: what stirs a flow finer than its cells.
enum { STIR_SIDE = 32, STIR_ALL = STIR_SIDE * STIR_SIDE * STIR_SIDE };
typedef struct { Cell4 v[STIR_ALL]; } Stir;
const Stir *stir_new(Mem *mem, uint32_t seed);
/// It repeats by the last bits of a place; first moved up, so that there is no less than 0.
EVER V3 stir_at(const Stir *s, V3 p) {
    F4 q = _mm_max_ps(_mm_setr_ps(p.c[0] + 4096.f, p.c[1] + 4096.f, p.c[2] + 4096.f, 0.f), _mm_setzero_ps());
    __m128i w = _mm_cvttps_epi32(q);
    uint32_t i[4];
    memcpy(i, &w, sizeof i);
    Cell4 f = f4_to(q - _mm_cvtepi32_ps(w));
    enum { M = STIR_SIDE - 1 };
    size_t a[3], b[3];
    for (int k = 0; k < 3; k++) { a[k] = i[k] & M; b[k] = (i[k] + 1) & M; }
    F4 fx = f4_all(f.c[0]), fy = f4_all(f.c[1]);
#define C(x, y, z) f4_of(&s->v[(x) + STIR_SIDE * ((y) + STIR_SIDE * (z))])
#define FACE(z) f4_mix(f4_mix(C(a[0], a[1], z), C(b[0], a[1], z), fx), f4_mix(C(a[0], b[1], z), C(b[0], b[1], z), fx), fy)
    Cell4 r = f4_to(f4_mix(FACE(a[2]), FACE(b[2]), f4_all(f.c[2])));
#undef FACE
#undef C
    return v3(r.c[0], r.c[1], r.c[2]);
}

/// The Rust's render/sample.rs `hash`.
static inline uint32_t strewn(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ x >> 16;
}
/// From 0 to 1, by a number, a kind of number and a seed.
static inline float strewn_at(uint32_t i, uint32_t k, uint32_t seed) { return (float)strewn(i ^ strewn(seed ^ k * 0x9e3779b9u)) / 4294967296.f; }
/// The Rust's `as usize` of a float.
static inline size_t whole_of(float x) { return place((double)x); }
