// What the files of c/render have among themselves.
#pragma once
#include "render/sample.h"

/// The Rust's `x - x.floor()`, `rem_euclid(1.)` and the like for one number.
static inline float over_floor(float x) { return x - floorf(x); }
static inline float round_one(float x) { float r = fmodf(x, 1.f); return r < 0.f ? r + 1.f : r; }
static inline float ease(float a, float b, float x) { float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }
/// How many numbers from the start of a rising list are no more than `u`, looked for by halves as the Rust's `partition_point`.
static inline size_t part_at(const float *p, size_t n, float u) {
    if (!n) return 0;
    size_t base = 0;
    while (n > 1) { size_t half = n / 2; if (p[base + half] <= u) base += half; n -= half; }
    return base + (p[base] <= u);
}
/// A place `i` of `n` that go round, where `i` is one of them, or next to one.
static inline size_t round_at(int64_t i, int64_t n) { i %= n; return (size_t)(i < 0 ? i + n : i); }

/// Numbers given to things in the order they first come, by three whole numbers each.
typedef struct { int64_t k[3]; uint32_t id; } Seen3;
LIST(Seen3, Seen3s);
typedef struct { Seen3s table; size_t n; } Ids3;
Ids3 ids3_new(Mem *m, size_t most);
uint32_t ids3_of(Ids3 *t, const int64_t k[3]);
