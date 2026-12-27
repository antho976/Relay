// Points, turns and 3 by 3 matrices in doubles: a simulation adds up thousands of small steps. src/physics/m.rs in C; every sum in its order.
#pragma once
#include "base/vec.h"

typedef struct { double c[4]; } Dq;            // a turn: x, y, z, w
typedef struct { D3 r[3]; } D33;               // rows
typedef struct { D3 x; Dq q; } DPose;          // where a thing is and how it is turned
LIST(DPose, DPoses);
LIST(DPoses, DPosesList);

#define PI_ 3.14159265358979323846264338327950288
#define TAU_ 6.28318530717958647692528676655900577
#define D0 ((D3){{0., 0., 0.}})
#define DUP(z) ((D3){{0., 0., (z)}})
#define DQ_STILL ((Dq){{0., 0., 0., 1.}})
#define D33_ONE ((D33){{{{1., 0., 0.}}, {{0., 1., 0.}}, {{0., 0., 1.}}}})
#define D33_NONE ((D33){{{{0., 0., 0.}}, {{0., 0., 0.}}, {{0., 0., 0.}}}})
#define DPOSE_HERE ((DPose){D0, DQ_STILL})
#define MOST_D 1.7976931348623157e308          // f64::MAX; f64::MIN is the same below nothing

/// The order of the Rust's `total_cmp`, as a number: -NaN, -inf .. -0, 0 .. inf, NaN.
static inline int64_t drank(double x) { int64_t b; memcpy(&b, &x, 8); return b ^ (int64_t)((uint64_t)(b >> 63) >> 1); }
static inline uint64_t dkey(double x) { return (uint64_t)drank(x) ^ (1ull << 63); }     // the same for sort_keyed
static inline double in_degrees(double r) { return r * (180. / PI_); }
static inline double in_radians(double d) { return d * (PI_ / 180.); }
static inline double dsign(double x) { return x != x ? x : copysign(1., x); }
static inline double square(double x) { return x * x; }

/// `a + b * k`.
static inline D3 dmad(D3 a, D3 b, double k) { return d3(a.c[0] + b.c[0] * k, a.c[1] + b.c[1] * k, a.c[2] + b.c[2] * k); }
static inline D3 dunit(D3 a) { double l = dlen(a); return l > 1e-300 ? dmul(a, 1. / l) : d3(0., 0., 1.); }
/// Any direction square to a unit one.
static inline D3 daside(D3 n) { D3 a = fabs(n.c[0]) < 0.57 ? d3(1., 0., 0.) : d3(0., 1., 0.); return dunit(dsub(a, dmul(n, ddot(a, n)))); }
static inline D3 dlerp(D3 a, D3 b, double t) { return dmad(a, dsub(b, a), t); }
static inline V3 thin(D3 p) { return v3((float)p.c[0], (float)p.c[1], (float)p.c[2]); }
static inline D3 dlower(D3 a, D3 b) { return d3(least(a.c[0], b.c[0]), least(a.c[1], b.c[1]), least(a.c[2], b.c[2])); }
static inline D3 dupper(D3 a, D3 b) { return d3(most(a.c[0], b.c[0]), most(a.c[1], b.c[1]), most(a.c[2], b.c[2])); }
static inline bool dfinite(D3 a) { return isfinite(a.c[0]) && isfinite(a.c[1]) && isfinite(a.c[2]); }

static inline D3 d33_on(const D33 *m, D3 v) { return d3(ddot(m->r[0], v), ddot(m->r[1], v), ddot(m->r[2], v)); }
/// `m` turned over, on `v`.
static inline D3 d33_back(const D33 *m, D3 v) {
    const D3 *r = m->r;
    return d3(r[0].c[0] * v.c[0] + r[1].c[0] * v.c[1] + r[2].c[0] * v.c[2], r[0].c[1] * v.c[0] + r[1].c[1] * v.c[1] + r[2].c[1] * v.c[2], r[0].c[2] * v.c[0] + r[1].c[2] * v.c[1] + r[2].c[2] * v.c[2]);
}
static inline D33 d33_mul(const D33 *a, const D33 *b) { return (D33){{d33_back(b, a->r[0]), d33_back(b, a->r[1]), d33_back(b, a->r[2])}}; }
static inline D33 d33_flip(const D33 *m) {
    const D3 *r = m->r;
    return (D33){{{{r[0].c[0], r[1].c[0], r[2].c[0]}}, {{r[0].c[1], r[1].c[1], r[2].c[1]}}, {{r[0].c[2], r[1].c[2], r[2].c[2]}}}};
}
static inline D33 d33_add(const D33 *a, const D33 *b) { return (D33){{dadd(a->r[0], b->r[0]), dadd(a->r[1], b->r[1]), dadd(a->r[2], b->r[2])}}; }
static inline D33 d33_skew(D3 v) { return (D33){{{{0., -v.c[2], v.c[1]}}, {{v.c[2], 0., -v.c[0]}}, {{-v.c[1], v.c[0], 0.}}}}; }
/// `r m r` turned back: what is said in a body's own space, in the world's.
static inline D33 d33_seen(const D33 *r, const D33 *m) { D33 a = d33_mul(r, m), b = d33_flip(r); return d33_mul(&a, &b); }
D33 d33_inverse(const D33 *m);
/// `m x = b`.
static inline D3 d33_solve(const D33 *m, D3 b) {
    D3 r0 = m->r[0], r1 = m->r[1], r2 = m->r[2];
    double d = ddot(r0, dcross(r1, r2));
    if (fabs(d) < 1e-300) return D0;
    return dmul(dadd(dadd(dmul(dcross(r1, r2), b.c[0]), dmul(dcross(r2, r0), b.c[1])), dmul(dcross(r0, r1), b.c[2])), 1. / d);
}

/// `a` after `b`.
static inline Dq dq_mul(Dq p, Dq q) {
    const double *a = p.c, *b = q.c;
    return (Dq){{a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
                 a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]}};
}
static inline Dq dq_inv(Dq q) { return (Dq){{-q.c[0], -q.c[1], -q.c[2], q.c[3]}}; }
static inline Dq dq_norm(Dq q) {
    double l = sqrt(q.c[0] * q.c[0] + q.c[1] * q.c[1] + q.c[2] * q.c[2] + q.c[3] * q.c[3]);
    return l > 1e-300 ? (Dq){{q.c[0] / l, q.c[1] / l, q.c[2] / l, q.c[3] / l}} : DQ_STILL;
}
static inline D33 dq_mat(Dq q) {
    double x = q.c[0], y = q.c[1], z = q.c[2], w = q.c[3];
    return (D33){{{{1. - 2. * (y * y + z * z), 2. * (x * y - z * w), 2. * (x * z + y * w)}},
                  {{2. * (x * y + z * w), 1. - 2. * (x * x + z * z), 2. * (y * z - x * w)}},
                  {{2. * (x * z - y * w), 2. * (y * z + x * w), 1. - 2. * (x * x + y * y)}}}};
}
static inline D3 dq_turn(Dq q, D3 v) {
    D3 u = d3(q.c[0], q.c[1], q.c[2]), t = dmul(dcross(u, v), 2.);
    return dadd(dmad(v, t, q.c[3]), dcross(u, t));
}
Dq dq_exp(D3 v);                               // the turn a vector stands for: about it, by its length
D3 dq_log(Dq q);                               // the vector that stands for a turn, no longer than half a round
Dq dq_slerp(Dq a, Dq b, double t);
Dq dq_of(const D33 *r);                        // the turn of a matrix whose columns are square to each other and one long
Dq dq_between(D3 a, D3 b);                     // the shortest turn from one direction to another
Dq dq_euler(D3 rot);                           // a recipe's `rot`: degrees about X, then Y, then Z
D3 dq_degrees(Dq q);                           // the `rot` that is a turn

static inline D3 dpose_point(const DPose *a, D3 p) { return dadd(a->x, dq_turn(a->q, p)); }
/// `a`, then `inner` inside it.
static inline DPose dpose_then(const DPose *a, const DPose *inner) { return (DPose){dpose_point(a, inner->x), dq_norm(dq_mul(a->q, inner->q))}; }
static inline DPose dpose_undo(const DPose *a) { Dq q = dq_inv(a->q); return (DPose){dq_turn(q, dmul(a->x, -1.)), q}; }
Xf dpose_xf(const DPose *a);
static inline DPose dpose_mix(const DPose *a, const DPose *b, double t) { return (DPose){dlerp(a->x, b->x, t), dq_slerp(a->q, b->q, t)}; }

/// A small steady source of chance: the same seed, the same numbers (SplitMix64).
typedef struct { uint64_t at; } PhDice;
static inline uint64_t phdice_roll(PhDice *d) {
    d->at += 0x9E3779B97F4A7C15ull;
    uint64_t z = d->at;
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ z >> 27) * 0x94D049BB133111EBull;
    return z ^ z >> 31;
}
static inline double phdice_one(PhDice *d) { return (double)(phdice_roll(d) >> 11) / 9007199254740992.; }      // 0 to 1
static inline double phdice_from(PhDice *d, double a, double b) { return a + (b - a) * phdice_one(d); }
Dq phdice_turn(PhDice *d);                     // any turn, none likelier than another
