// What the files that work on a skin (c/hide, c/graft) have in common: chance, soft steps, and whole powers in the order the Rust's
// `powi` multiplies them.
#pragma once
#include <float.h>
#include "rig/rig.h"
#include "tex/vec.h"

#define PI_F 3.14159265358979323846264338327950288f
#define TAU_F 6.28318530717958647692528676655900577f

static inline float sq(float x) { return x * x; }
static inline float cube(float x) { return x * (x * x); }
static inline float pow4(float x) { float q = x * x; return q * q; }
static inline double dsq(double x) { return x * x; }

static inline float ease(float t) { t = withinf(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
/// A number from 0 to 1 for a seed and a turn.
static inline float chance(uint32_t seed, uint32_t k) {
    uint32_t h = seed * 0x9e3779b1u ^ k * 0x85ebca77u;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
    return (float)(h >> 8) / 16777216.f;
}
/// Smooth noise along a line, -1 to 1.
static inline float wave(float x, uint32_t seed) {
    float i = floorf(x), t = ease(x - i);
    uint32_t k = (uint32_t)to_i32(i);
    float a = chance(seed, k) * 2.f - 1.f, b = chance(seed, k + 1u) * 2.f - 1.f;
    return a + (b - a) * t;
}
/// A way along the surface nearest to `d`.
static inline V3 flat(V3 d, V3 n) { return unit(sub(d, mul(n, dot(d, n)))); }
/// `at` moved `by` along `way`.
static inline V3 on(V3 at, V3 way, float by) { return add(at, mul(way, by)); }
static inline float mixed(float a, float b, float t) { return a + (b - a) * t; }
static inline uint32_t rotl(uint32_t x, int by) { return x << by | x >> (32 - by); }
/// The box of side `side` a place is in.
typedef struct { int32_t c[3]; } BoxAt;
static inline BoxAt boxed(V3 p, float side) { return (BoxAt){{to_i32(floorf(p.c[0] / side)), to_i32(floorf(p.c[1] / side)), to_i32(floorf(p.c[2] / side))}}; }
