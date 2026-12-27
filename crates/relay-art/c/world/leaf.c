// Leaves that are looked at from near by: an outline of their own, veins that are its lowest lines with the blade raised between them,
// curled each in its own way, and lit by how they lie. The C of src/world/leaf.rs.
#include "world/tree.h"

typedef struct { uint32_t id; V2 uv; } Spot;
/// A leaf as it lies; `curl`: bent along itself, rolled across, twisted.
typedef struct { Mem *m; Leaves *l; const Laid *on; D3 side, up; D2 size; const double *curl; } Lies;
static Lies lies(Mem *m, Leaves *l, const Laid *on, D2 size, const double curl[3]) { D3 side = dway(dcross(on->dir, on->up)); return (Lies){m, l, on, side, dway(dcross(side, on->dir)), size, curl}; }
static float moved(const Laid *on, double t) { return on->wind.c[0] + (on->wind.c[1] - on->wind.c[0]) * (float)t; }
/// A place on it, `t` along and `x` across, `z` over its face, and how it looks there.
static Spot put(const Lies *q, double t, double x, double z) {
    const Laid *on = q->on; double long_ = q->size.c[0], wide_ = q->size.c[1], bow = q->curl[0], roll = q->curl[1], sn = sin(q->curl[2] * t), cs = cos(q->curl[2] * t);
    double h = z * long_ - bow * t * t * long_ + roll * x * x * wide_ * 1.6, y = x * wide_ * cs, up = h + x * wide_ * sn;
    D3 p = dadd(on->at, dadd(dmul(on->dir, long_ * t), dadd(dmul(q->side, y), dmul(q->up, up)))), n = dway(dadd(dadd(q->up, dmul(on->dir, 1.6 * bow * t)), dmul(q->side, -(2.6 * roll * x + sn))));
    uint32_t i = skin_blown(q->m, &q->l->k, small(p), moved(on, most(t, 0.)));
    PUSH(q->m, q->l->ways, small(dway(dadd(dmul(n, 1.), dmul(on->lit, 0.55)))));
    return (Spot){i, uv2((float)within(t, 0., 1.), (float)within(0.5 + x, 0., 1.))};
}
/// One number for the whole leaf: wind moves it by that, and a leaf of two numbers comes apart along its veins.
static void tri(const Lies *q, Spot a, Spot b, Spot c) { grove_tri(q->m, q->l, (uint32_t[]){a.id, b.id, c.id}, (V2[]){a.uv, b.uv, c.uv}, q->on->own); }

/// Half its outline from its stalk to its tip: how far along, how far out.
const D2 foliage_heart[7] = {{{0., 0.05}}, {{0.05, 0.34}}, {{0.20, 0.50}}, {{0.42, 0.47}}, {{0.66, 0.29}}, {{0.86, 0.11}}, {{1., 0.}}};
/// A leaf with one vein down its middle and the outline given.
void foliage_broad(Mem *m, Leaves *l, const Laid *on, D2 size, const double curl[3], const D2 *line, size_t n) {
    Lies q = lies(m, l, on, size, curl); Spot a[3], b[3];
    LIST(Spot, Spots);
    Spots all = {0};
    // All of its places first, then what lies between them.
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) { double t = line[i].c[0], w = line[i].c[1]; PUSH(m, all, put(&q, t, k == 1 ? 0. : k ? w : -w, k == 1 ? 0. : 0.10 * w)); }
    for (size_t i = 0; i + 1 < n; i++) {
        for (size_t k = 0; k < 3; k++) { a[k] = AT(all, i * 3 + k); b[k] = AT(all, i * 3 + 3 + k); }
        tri(&q, a[0], b[1], a[1]); tri(&q, a[0], b[0], b[1]); tri(&q, a[1], b[2], a[2]); tri(&q, a[1], b[1], b[2]);
    }
}

#define BEHIND 0.12                         // how far behind its stalk an ivy leaf's lobes go, as a part of its length
/// Its lobes go back past its stalk, and its picture with them.
static Spot ivy_put(const Lies *q, double t, double x, double z) { Spot o = put(q, t, x, z); o.uv.c[0] = (float)((t + BEHIND) / (1. + BEHIND)); return o; }
/// An ivy's: five lobes with a round hollow between each two, a vein to the tip of each, the blade raised where two of them meet.
void foliage_ivy(Mem *m, Leaves *l, const Laid *on, D2 size, const double curl[3]) {
    static const double MID[4][2] = {{0., 0.}, {0.25, 0.012}, {0.50, 0.010}, {0.75, 0.}}, EDGE[15][3] = {{-0.09, 0.08, 0.02}, {-0.12, 0.20, 0.03}, {-0.08, 0.32, 0.01}, {0.00, 0.425, -0.04}, {0.085, 0.365, 0.01}, {0.155, 0.305, 0.045}, {0.245, 0.325, 0.04}, {0.36, 0.425, 0.0}, {0.475, 0.505, -0.045}, {0.500, 0.405, 0.0}, {0.480, 0.29, 0.04}, {0.500, 0.205, 0.055}, {0.60, 0.185, 0.04}, {0.75, 0.145, 0.015}, {0.89, 0.072, -0.005}};
    // Its places in one row: the edge's 15, four of its middle, its tip, and two inside each half.
    enum { B = 15, M1, M2, M3, TIP, LOW, OUT };
    static const uint8_t FACES[22][3] = {{B, 0, 1}, {B, 1, LOW}, {LOW, 1, 2}, {LOW, 2, 3}, {LOW, 3, 4}, {LOW, 4, 5}, {LOW, 5, OUT}, {B, LOW, OUT}, {OUT, 5, 6}, {OUT, 6, 7}, {OUT, 7, 8}, {OUT, 8, 9}, {OUT, 9, 10}, {OUT, 10, 11}, {B, OUT, M1}, {M1, OUT, 11}, {M1, 11, M2}, {M2, 11, 12}, {M2, 12, M3}, {M3, 12, 13}, {M3, 13, 14}, {M3, 14, TIP}};
    Lies q = lies(m, l, on, size, curl); Spot at[22];
    for (int i = 0; i < 4; i++) at[B + i] = ivy_put(&q, MID[i][0], 0., MID[i][1]);
    at[TIP] = ivy_put(&q, 1., 0., -0.02);
    for (int two = 0; two < 2; two++) {
        double s = two ? -1. : 1.;
        // No two have the same edge, nor the two halves of one.
#define ODD(k) (fract(((double)on->own * 53.1 + (double)(k) * 2.7 + s) * 0.618034) - 0.5)
        for (int i = 0; i < 15; i++) at[i] = ivy_put(&q, EDGE[i][0] + 0.022 * ODD(i), (EDGE[i][1] + 0.026 * ODD(i + 20)) * s, EDGE[i][2] + 0.022 * ODD(i + 40));
        at[LOW] = ivy_put(&q, 0., 0.21 * s, -0.005);
        at[OUT] = ivy_put(&q, 0.24, 0.25 * s, 0.);
        for (size_t f = 0; f < COUNT(FACES); f++) { const uint8_t *v = FACES[f]; tri(&q, at[v[0]], at[v[two ? 2 : 1]], at[v[two ? 1 : 2]]); }
    }
}

typedef struct { Mem *m; Leaves *l; const Laid *on; D3 side; double long_, wide_, droop; } Pinna;
static Spot pinna_put(const Pinna *q, double t, D3 out, V2 uv, double tilt) {
    const Laid *on = q->on; D3 p = dadd(dadd(on->at, dadd(dmul(on->dir, q->long_ * t), dmul(on->up, -q->droop * q->long_ * t * t))), out);
    uint32_t i = skin_blown(q->m, &q->l->k, small(p), moved(on, within(t, 0., 1.)));
    PUSH(q->m, q->l->ways, small(dway(dadd(dadd(dadd(on->up, dmul(on->dir, 2. * q->droop * t + tilt)), dmul(on->lit, 0.6)), dmul(out, 0.35 / q->wide_)))));
    return (Spot){i, uv};
}
/// A fern's leaf as it is: a rib with a blade along it cut into rounded lobes nearly down to the rib, each joined to the next, that grow
/// shorter to its end, all of it hanging a little.
void foliage_pinna(Mem *m, Leaves *l, const Laid *on, D2 size, size_t n, double luck) {
    Pinna q = {m, l, on, dway(dcross(on->dir, on->up)), size.c[0], size.c[1], 0.22 + 0.30 * luck}; const D3 NONE = d3(0., 0., 0.); double pitch = size.c[0] / (double)n; Spot end = pinna_put(&q, 1.02, NONE, uv2(1.f, 0.5f), 0.);
    for (int two = 0; two < 2; two++) {
        double s = two ? -1. : 1.; Spot next = end;
        for (size_t i = n; i-- > 0;) {
            double t = ((double)i + 0.35) / (double)n, k = fract(((double)i * 7.3 + s * 2.1 + luck * 31.) * 0.618034), w = size.c[1] * (1. - 0.80 * pow(t, 1.5)) * (i == 0 ? 0.8 : 1.) * (0.90 + 0.20 * k);
            // Out from the rib and forward, the end of each bent down, some more than others.
            D3 go = dway(dadd(dmul(q.side, s), dmul(on->dir, 0.30 + 0.40 * t))); Spot c = pinna_put(&q, t, NONE, uv2(0.f, 0.5f), 0.), row[6];
            const double E[5][3] = {{0.26, -0.46, 0.05}, {0.70, -0.40, 0.05}, {1., 0.12, -0.10 - 0.18 * k}, {0.74, 0.42, 0.03}, {0.28, 0.52, 0.03}}; static const float V[5] = {0.10f, 0.08f, 0.5f, 0.92f, 0.90f};
            for (int j = 0; j < 5; j++) row[j] = pinna_put(&q, t, dadd(dadd(dmul(go, w * E[j][0]), dmul(on->dir, pitch * E[j][1])), dmul(on->up, w * E[j][2])), uv2((float)E[j][0], V[j]), ((double)V[j] - 0.5) * 0.9);
            row[5] = next;
            for (int j = 0; j < 5; j++) { Spot x = row[two ? j + 1 : j], y = row[two ? j : j + 1]; grove_tri(m, l, (uint32_t[]){c.id, x.id, y.id}, (V2[]){c.uv, x.uv, y.uv}, on->own); }
            next = c;
        }
    }
}
