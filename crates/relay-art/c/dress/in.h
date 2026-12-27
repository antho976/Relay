// What the files of this part share among themselves.
#pragma once
#include <float.h>
#include "base/sort.h"
#include "cloth/in.h"
#include "dress/dress.h"

static inline V3 side_out(const Tri3 *t) { return cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])); }
/// What of a triangle's corners a place in it has, not yet as shares of one.
static inline V3 corner_parts(const Tri3 *t, V3 q) {
    const V3 *p = t->p;
    return v3(len(cross(sub(p[1], q), sub(p[2], q))), len(cross(sub(p[2], q), sub(p[0], q))), len(cross(sub(p[0], q), sub(p[1], q))));
}
static inline float sum3(V3 v) { return v.c[0] + v.c[1] + v.c[2]; }
static inline Tri3 tri_at(V3s at, Tri t) { return (Tri3){{AT(at, t.v[0]), AT(at, t.v[1]), AT(at, t.v[2])}}; }
static inline uint64_t rank_key(float x) { return (uint32_t)rank(x) ^ 0x80000000u; }
static inline float ease01(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static inline Bvh tree_of(Mem *m, V3s at, Tris tris, unsigned threads) {
    Tri3s t = {0};
    SIZED(m, t, tris.n);
    for (size_t i = 0; i < tris.n; i++) t.p[i] = tri_at(at, tris.p[i]);
    return bvh_new(m, t, threads);
}
/// One more share of a bone, with what is there of it already.
static inline void share_more(Mem *m, Shares *to, uint16_t bone, float by) {
    for (size_t i = 0; i < to->n; i++) if (to->p[i].bone == bone) { to->p[i].by += by; return; }
    PUSH(m, *to, (Share){bone, by});
}
static inline float shares_sum(const Shares *w) { float s = -0.f; for (size_t i = 0; i < w->n; i++) s += w->p[i].by; return s; }
/// `powi`: a power by squares, the lowest first.
static inline float raised_to(float a, unsigned n) { float r = 1.f; for (;; a *= a) { if (n & 1) r *= a; if (!(n >>= 1)) return r; } }
static inline bool is_zero(V3 v) { return v.c[0] == 0.f && v.c[1] == 0.f && v.c[2] == 0.f; }
/// The normal between a triangle's points at a place in it, each `up` by its part, not yet of length one.
static inline V3 way_at(V3s up, Tri t, V3 part) { V3 s = v3(0.f, 0.f, 0.f); for (int k = 0; k < 3; k++) s = add(s, mul(AT(up, t.v[k]), part.c[k])); return s; }
/// The edges one triangle has, as that triangle goes along them, in order (wear.rs `hems`), and the points on them, in order, each once.
Edges dress_hems(Mem *m, Tris tris);
Ids dress_rim(Mem *m, Tris tris);
#define ZEROES(m, list, want) do { SIZED(m, list, want); if ((list).n) memset((list).p, 0, (list).n * sizeof *(list).p); } while (0)
#define SAME_OF(m, list) ({ __auto_type c_ = (list); __typeof__(c_) o_ = {0}; SIZED(m, o_, c_.n); copy(o_.p, c_.p, c_.n * sizeof *c_.p); o_; })
#define NO_POINT UINT32_MAX
/// Threes as one number each, the same for the same three, in the order they are first met: 0, 1, ..
typedef struct { Book two, three; uint32_t n; } Threes;
static inline Threes threes_of(Mem *m, size_t about) { return (Threes){book_of(m, about), book_of(m, about), 0}; }
static inline uint32_t threes_at(Threes *t, uint32_t a, uint32_t b, uint32_t c, bool *is_new) {
    uint32_t *two = book_at(&t->two, way_key(a, b));
    if (*two == NO_POINT) *two = (uint32_t)t->two.n - 1;
    uint32_t *three = book_at(&t->three, way_key(*two, c));
    *is_new = *three == NO_POINT;
    if (*is_new) *three = t->n++;
    return *three;
}
static inline bool threes_have(const Threes *t, Tri v) { uint32_t two = book_has(&t->two, way_key(v.v[0], v.v[1])); return two != NO_POINT && book_has(&t->three, way_key(two, v.v[2])) != NO_POINT; }
static inline Threes threes_among(Mem *m, Tris tris) { Threes t = threes_of(m, tris.n); bool is; for (size_t i = 0; i < tris.n; i++) threes_at(&t, tris.p[i].v[0], tris.p[i].v[1], tris.p[i].v[2], &is); return t; }
/// Whether a word begins so.
static inline bool begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static inline V3s v3s_scaled(Mem *m, V3s at, float k) { V3s o = {0}; SIZED(m, o, at.n); for (size_t i = 0; i < at.n; i++) o.p[i] = mul(at.p[i], k); return o; }
