// Four numbers side by side, each by the same sums as one alone: for what is looked for in long rows.
#pragma once
#include "base/vec.h"

typedef float F4 __attribute__((vector_size(16)));
typedef int32_t I4 __attribute__((vector_size(16)));
static inline F4 four(const float *p) { F4 v; memcpy(&v, p, sizeof v); return v; }
static inline F4 all4(float x) { return (F4){x, x, x, x}; }
/// `a` where `is`, else `b`.
static inline F4 which(I4 is, F4 a, F4 b) { return (F4)((is & (I4)a) | (~is & (I4)b)); }
static inline F4 dot4(const F4 a[3], const F4 b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
/// `leastf`, `mostf` and `withinf` of each, for limits that are numbers.
static inline F4 within4(F4 x, float lo, float hi) { return which(x < all4(lo), all4(lo), which(x > all4(hi), all4(hi), x)); }

/// The pieces of a line, four together: where each begins, the way to its end, and that way's length squared (1e-12 or more).
typedef struct { float a[3][4], d[3][4], dd[4]; } LineFour;
LIST(LineFour, LineFours);
static inline void line_put(Mem *m, LineFours *l, size_t i, V3 a, V3 b) {
    if (i % 4 == 0) {
        // What a four has too little of is too far off to be the nearest to anything.
        LineFour none = {.dd = {1.f, 1.f, 1.f, 1.f}};
        for (int k = 0; k < 3; k++) for (int e = 0; e < 4; e++) none.a[k][e] = 3.40282347e+38f;
        PUSH(m, *l, none);
    }
    LineFour *f = &AT(*l, i / 4);
    V3 d = sub(b, a);
    for (int k = 0; k < 3; k++) { f->a[k][i % 4] = a.c[k]; f->d[k][i % 4] = d.c[k]; }
    f->dd[i % 4] = mostf(dot(d, d), 1e-12f);
}
/// The piece nearest to a place, the first of those as near, and how far along it. `off`: what is left of the way from its beginning is taken
/// (e - d u), not the way from the place on it (p - (a + d u)): the last bits are not the same.
static inline size_t line_nearest(LineFours l, V3 p, bool off, float *t) {
    size_t best = 0;
    float least_ = 3.40282347e+38f;
    *t = 0.f;
    const LineFour *f = SPAN(l, 0, l.n);
    const F4 x = all4(p.c[0]), y = all4(p.c[1]), z = all4(p.c[2]);
    for (size_t i = 0; i < l.n; i++) {
        F4 a[3] = {four(f[i].a[0]), four(f[i].a[1]), four(f[i].a[2])}, d[3] = {four(f[i].d[0]), four(f[i].d[1]), four(f[i].d[2])};
        F4 e[3] = {x - a[0], y - a[1], z - a[2]}, u = within4(dot4(e, d) / four(f[i].dd), 0.f, 1.f), o[3];
        if (off) for (int k = 0; k < 3; k++) o[k] = e[k] - d[k] * u;
        else { o[0] = x - (a[0] + d[0] * u); o[1] = y - (a[1] + d[1] * u); o[2] = z - (a[2] + d[2] * u); }
        F4 far = dot4(o, o);
        if (!__builtin_ia32_movmskps(far < all4(least_))) continue;
        for (size_t k = 0; k < 4; k++) if (far[k] < least_) { least_ = far[k]; best = i * 4 + k; *t = u[k]; }
    }
    return best;
}
