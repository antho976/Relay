// What the files of this part share among themselves.
#pragma once
#include "dress/in.h"
#include "over/over.h"

/// Marks beside a list of points as a tree of points, for how near one of them is.
static inline Bvh spots_tree(Mem *m, V3s p, unsigned threads) {
    Tri3s t = {0};
    SIZED(m, t, p.n);
    for (size_t i = 0; i < p.n; i++) t.p[i] = (Tri3){{p.p[i], p.p[i], p.p[i]}};
    return bvh_new(m, t, threads);
}
static inline V3 middle3(const Tri3 *t) { return mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f); }
static inline bool begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
/// The Rust's `n.div_ceil(times).max(1)`: how far apart the frames are that are looked at, and how many that makes.
static inline size_t every_of(size_t n, size_t times) { size_t s = n / times + (n % times != 0); return s ? s : 1; }
static inline size_t looks_of(size_t n, size_t step) { return n / step + (n % step != 0); }
static inline Floats morphs_at(const Clip *c, size_t i) { return i < c->morphs.n ? c->morphs.p[i] : (Floats){0}; }
static inline float cm_round(float x) { return roundf(x * 100.f) / 100.f; }
static inline int32_t whole32(double x) { return x >= 2147483647. ? INT32_MAX : x > -2147483648. ? (int32_t)x : x < 0. ? INT32_MIN : 0; }     // `as i32`
/// The bone that holds a point most, the last of those alike.
static inline size_t most_of(const Hang *h) { size_t b = 0; for (size_t i = 1; i < HANGS; i++) if (rank(h->c[i].by) >= rank(h->c[b].by)) b = i; return h->c[b].bone; }
/// Whether one of these is in a name, whatever its letters' size.
bool name_has(const char *name, const char *const *all, size_t n);
