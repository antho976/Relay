// How a garment is cut, in one word: src/cloth/fit.rs in C, where it is told why.
#include <stdlib.h>
#include "cloth/in.h"

const struct ClothFitNamed cloth_FITS[6] = {
    {"skin", {.ease = 0.0035, .straight = 0., .cuff = 0., .hem = 0., .wide = 1., .long_ = 1., .spare = 0.}},
    {"tight", {.ease = 0.004, .straight = 0., .cuff = 0.002, .hem = 0.002, .wide = 1., .long_ = 1., .spare = 0.2}},
    {"slim", {.ease = 0.007, .straight = 0.45, .cuff = 0.008, .hem = 0.013, .wide = 1.03, .long_ = 1.05, .spare = 0.65}},
    {"regular", {.ease = 0.011, .straight = 0.85, .cuff = 0.012, .hem = 0.027, .wide = 1.04, .long_ = 1.075, .spare = 1.0}},
    {"loose", {.ease = 0.020, .straight = 1., .cuff = 0.021, .hem = 0.052, .wide = 1.05, .long_ = 1.10, .spare = 1.1}},
    {"baggy", {.ease = 0.030, .straight = 1., .cuff = 0.034, .hem = 0.074, .wide = 1.06, .long_ = 1.14, .spare = 1.25}},
};
/// Over the shoulders and at the neck cloth lies on what is under it.
static const double TOP = 0.007;
/// Half of what is kept free between two legs in trousers. Thighs touch, and a cloth round each has to go between them.
static const double FREE = 0.010;
enum { STEPS = 24 };

/// How far `p` is from a loop, below zero inside it.
double cloth_from_loop(D2 p, D2s l) {
    double d = MOST;
    bool inside = true;
    for (size_t i = 0; i < l.n; i++) {
        D2 a = AT(l, i), b = AT(l, i + 1 == l.n ? 0 : i + 1);
        double ex = b.c[0] - a.c[0], ey = b.c[1] - a.c[1], qx = p.c[0] - a.c[0], qy = p.c[1] - a.c[1];
        double t = within((qx * ex + qy * ey) / most(ex * ex + ey * ey, 1e-18), 0., 1.);
        d = least(d, hypot(qx - ex * t, qy - ey * t));
        inside &= ex * qy - ey * qx >= 0.;
    }
    return inside ? -d : d;
}

static int by_place(const void *a, const void *b) {
    const D2 *p = a, *q = b;
    int o = order64(p->c[0], q->c[0]);
    return o ? o : order64(p->c[1], q->c[1]);
}
D2s cloth_hull(Mem *m, D2s of) {
    D2s p = COPY_OF(m, of), out = {0};
    if (p.n > 1) qsort(p.p, p.n, sizeof *p.p, by_place);
    size_t n = 0;
    for (size_t i = 0; i < p.n; i++) if (!n || AT(p, i).c[0] != AT(p, n - 1).c[0] || AT(p, i).c[1] != AT(p, n - 1).c[1]) AT(p, n++) = AT(p, i);
    p.n = n;
    if (n < 3) return p;
    for (int pass = 0; pass < 2; pass++) {
        size_t from = out.n;
        for (size_t i = 0; i < n; i++) {
            D2 q = AT(p, pass ? n - 1 - i : i);
            while (out.n >= from + 2) {
                D2 a = AT(out, out.n - 2), b = AT(out, out.n - 1);
                if ((b.c[0] - a.c[0]) * (q.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (q.c[0] - a.c[0]) > 0.) break;
                out.n--;
            }
            PUSH(m, out, q);
        }
        out.n--;
    }
    return out;
}

/// How far along a limb the nearest of it to `p` is, a share of its length, and that place.
double cloth_along(const D3 l[3], D3 p, D3 *at) {
    double long_[2] = {dlen(dsub(l[1], l[0])), dlen(dsub(l[2], l[1]))}, all = most(long_[0] + long_[1], 1e-9), off[2], t[2];
    D3 q[2];
    for (int i = 0; i < 2; i++) {
        D3 d = dsub(l[i + 1], l[i]);
        double s = within(ddot(dsub(p, l[i]), d) / most(ddot(d, d), 1e-12), 0., 1.);
        q[i] = dadd(l[i], dmul(d, s));
        off[i] = dlen(dsub(p, q[i]));
        t[i] = ((i ? long_[0] : 0.) + s * long_[i]) / all;
    }
    int i = off[0] <= off[1] ? 0 : 1;
    *at = q[i];
    return t[i];
}

typedef struct { D3 mid; double r; bool is; } Round;

static int by_size(const void *a, const void *b) { return order64(*(const double *)a, *(const double *)b); }

/// `end`: metres more than the skin where it ends. None of a limb no skin is found round. `taper`: how much sooner than evenly it narrows,
/// 1 evenly.
static bool limb_new(Mem *m, const D3 line[3], double from, double to, double end, int taper, D3s skin, bool parted, double apart, FitLimb *out) {
    if (to <= from + 0.02) return false;
    double long_ = dlen(dsub(line[1], line[0])) + dlen(dsub(line[2], line[1]));
    D3s of[STEPS + 1] = {0};
    for (size_t i = 0; i < skin.n; i++) {
        D3 p = AT(skin, i), q;
        if (parted && (p.c[0] - apart) * (line[1].c[0] - apart) <= 0.) continue;
        double t = cloth_along(line, p, &q);
        if (t < from - 0.02 || t > to + 0.02 || dlen(dsub(p, q)) > long_ * 0.24) continue;
        PUSH(m, SPOT(of, place(round(within((t - from) / (to - from), 0., 1.) * (double)STEPS))), dsub(p, q));
    }
    // The middle of what is there and how far out it goes, but for the few furthest: a pocket, a thumb.
    Round own[STEPS + 1] = {0}, was;
    Reals r = {0};
    bool any = false;
    for (int s = 0; s <= STEPS; s++) {
        D3s o = of[s];
        if (o.n < 6) continue;
        D3 lo = d3(MOST, MOST, MOST), hi = d3(-MOST, -MOST, -MOST);
        for (size_t i = 0; i < o.n; i++) { lo = dleast(lo, AT(o, i)); hi = dmost(hi, AT(o, i)); }
        D3 mid = dmul(dadd(lo, hi), 0.5);
        SIZED(m, r, o.n);
        for (size_t i = 0; i < o.n; i++) AT(r, i) = dlen(dsub(AT(o, i), mid));
        qsort(r.p, r.n, sizeof *r.p, by_size);
        own[s] = (Round){mid, AT(r, r.n * 9 / 10), true};
        if (!any) was = own[s];
        any = true;
    }
    if (!any) return false;
    for (int s = 0; s <= STEPS; s++) { if (!own[s].is) own[s] = was; was = own[s]; }
    double shod = own[STEPS].r;
    // By the ankle it is the foot that is found, and its shoe: a leg as wide as that is long is a bell. It goes on as the shin does.
    if (parted && to > 0.88) {
        size_t last = place((0.86 - from) / (to - from) * (double)STEPS);
        double slim = MOST;
        for (size_t i = 0; i < 4 && i <= last; i++) slim = least(slim, SPOT(own, last - i).r);
        D3 mid = SPOT(own, last).mid;
        for (size_t i = last + 1; i <= STEPS; i++) { own[i].mid = mid; own[i].r = least(own[i].r, slim); }
    }
    // By the armpit it is the side of the chest that is found, and a sleeve as wide as that is a wing: no wider than an arm gets there.
    if (!parted && to > 0.45 && from < 0.4) {
        size_t k = place((0.42 - from) / (to - from) * (double)STEPS);
        Round at = SPOT(own, k);
        for (size_t i = 0; i < k; i++) if (own[i].r > at.r * 1.25) { own[i].mid = at.mid; own[i].r = at.r * 1.25; }
    }
    for (int turn = 0; turn < 4; turn++) {
        Round old[STEPS + 1];
        memcpy(old, own, sizeof own);
        for (int i = 1; i < STEPS; i++) {
            own[i].mid = dmul(dadd(dadd(old[i - 1].mid, old[i + 1].mid), dmul(old[i].mid, 2.)), 0.25);
            own[i].r = (old[i - 1].r + old[i + 1].r + old[i].r * 2.) / 4.;
        }
    }
    *out = (FitLimb){.from = from, .to = to, .parted = parted, .apart = apart};
    memcpy(out->line, line, sizeof out->line);
    double top = own[0].r, foot0 = own[STEPS].r + end;
    for (int i = 0; i <= STEPS; i++) {
        double u = (double)i / (double)STEPS, v = within((u - 0.5) / 0.4, 0., 1.);
        // Over the thigh there is cloth to step out in, however narrow it ends: with less it tears at the fork in a kneel.
        double foot = foot0 + most(shod + end - foot0, 0.) * (1. - v * v * (3. - 2. * v)), less = taper == 2 ? (1. - u) * (1. - u) : parted ? (1. - u) * sqrt(1. - u) : 1. - u;
        PUSH(m, out->wide, most(foot + (top - foot) * less, own[i].r + (!parted ? end * 0.5 * least(4. * u, 1.) : 0.)));
        PUSH(m, out->mid, own[i].mid);
    }
    return true;
}

/// How far `p` is out of it, less than 0 inside.
static double limb_off(const FitLimb *l, D3 p) {
    D3 q;
    double t = cloth_along(l->line, p, &q);
    if (t <= l->from * 0.8) return MOST;
    double x = within((t - l->from) / (l->to - l->from), 0., 1.) * (double)STEPS;
    size_t i = place(x);
    if (i > STEPS - 1) i = STEPS - 1;
    double k = x - (double)i, head = 0.;
    D3 mid = dadd(dmul(AT(l->mid, i), 1. - k), dmul(AT(l->mid, i + 1), k));
    // A sleeve comes out of the shoulder: begun at once as wide as it is, it stands over it in a peak.
    if (!l->parted) { double y = within((t - l->from * 0.8) / 0.16, 0., 1.); head = 0.3 * (1. - y * y * (3. - 2. * y)); }
    return dlen(dsub(dsub(p, q), mid)) - (AT(l->wide, i) * (1. - k) + AT(l->wide, i + 1) * k) * (1. - head);
}

// ---- between two legs: the plane, and how high it goes, to where the body itself starts
/// How low the body comes in the plane between its legs: straight down from the hips, where one first comes out of it, at the lowest of some places
/// from front to back. Told by its surface and not by its faces, of which a body made with few has any there.
static double under_side(D3 mid, double half, Tri3s faces) {
    enum { ROWS = 41 };
    double low = MOST;
    for (int side = 0; side < 2; side++) {
        const double x = mid.c[0] + (side ? 0.0001 : -0.0001);       // a body has a row of edges in the plane itself
        double first[ROWS];
        bool out[ROWS] = {false};
        for (int k = 0; k < ROWS; k++) first[k] = -MOST;
        for (size_t i = 0; i < faces.n; i++) {
            const Tri3 *t = &AT(faces, i);
            D3 p[3], a = {{0., 0., 0.}}, b = a;
            int over = 0, n = 0;
            for (int k = 0; k < 3; k++) { p[k] = wide(t->p[k]); over += p[k].c[0] > x; }
            if (over % 3 == 0) continue;
            for (int k = 0; k < 3; k++) {
                const D3 q = p[k], r = p[(k + 1) % 3];
                if ((q.c[0] > x) != (r.c[0] > x)) { const D3 on = dadd(q, dmul(dsub(r, q), (x - q.c[0]) / (r.c[0] - q.c[0]))); if (n++) b = on; else a = on; }
            }
            const double wide_ = b.c[1] - a.c[1];
            for (int k = 0; k < ROWS; k++) {
                const double y = mid.c[1] + half * ((double)k / (ROWS / 2) - 1.);
                if (!((a.c[1] <= y) != (b.c[1] <= y))) continue;
                const double z = a.c[2] + (b.c[2] - a.c[2]) * (y - a.c[1]) / wide_;
                if (z < mid.c[2] && z > first[k]) { first[k] = z; out[k] = dcross(dsub(p[1], p[0]), dsub(p[2], p[0])).c[2] < 0.; }
            }
        }
        for (int k = 0; k < ROWS; k++) if (out[k]) low = least(low, first[k]);
    }
    return low;
}
bool cloth_between(const D3 hips[2], Tri3s faces, LegsBetween *out) {
    D3 mid = dmul(dadd(hips[0], hips[1]), 0.5);
    double half = fabs(hips[0].c[0] - hips[1].c[0]) / 2., top = MOST;
    if (half < 0.02) return false;
    // The underside of the body between them: the lowest there is of what looks down.
    for (size_t i = 0; i < faces.n; i++) {
        D3 a = wide(AT(faces, i).p[0]), b = wide(AT(faces, i).p[1]), c = wide(AT(faces, i).p[2]), q = dmul(dadd(dadd(a, b), c), 1. / 3.);
        if (!(fabs(q.c[0] - mid.c[0]) < half * 0.35 && fabs(q.c[1] - mid.c[1]) < half * 0.7 && q.c[2] < mid.c[2] && q.c[2] > mid.c[2] - half * 2.6)) continue;
        if (dunit(dcross(dsub(b, a), dsub(c, a))).c[2] < -0.6) top = least(top, q.c[2]);
    }
    // Never up into it: what goes from leg to leg below there is cut away, and through a hole in its underside all within a body was its outside.
    *out = (LegsBetween){mid.c[0], least(top < MOST ? top : mid.c[2] - half * 1.1, under_side(mid, half, faces))};
    return true;
}
/// How far a place is within what is kept free, metres; `from` where the cloth's fork is under the body.
static double in_gap(const LegsBetween *b, D3 p, double from, double half) {
    double down = (b->top - from - p.c[2]) / 0.02;
    return down <= 0. ? -MOST : half * least(down, 1.) - fabs(p.c[0] - b->x);
}
/// How far a place is within what is taken off a body between its legs: thighs that press on each other have one skin round both.
double cloth_slot(const LegsBetween *b, D3 p) { return in_gap(b, p, 0., FREE); }
/// What lies on a body moved off the middle between its legs by a little, for cloth to go between.
void cloth_clear(const LegsBetween *b, V3s at) {
    for (size_t i = 0; i < at.n; i++) {
        V3 *p = &AT(at, i);
        double k = in_gap(b, wide(*p), 0., FREE);
        if (k > 0.) p->c[0] += (float)(k * signum((double)p->c[0] - b->x));
    }
}
/// Whether a face goes from the one leg to the other under the body: the tail of a shirt, which goes with each of them in trousers.
bool cloth_across(const LegsBetween *b, const Tri3 *t) {
    bool side[3], under = true;
    for (int k = 0; k < 3; k++) { side[k] = (double)t->p[k].c[0] > b->x; under &= (double)t->p[k].c[2] < b->top - 0.004; }
    return (side[0] != side[1] || side[1] != side[2]) && under;
}
/// Such a tail slit up to the body, as wide as the two legs of what goes over it take there with their seam: `worn` tells the faces of it
/// from the body's own.
Mesh cloth_slit(Mem *m, const LegsBetween *b, const Mesh *mesh, Ids worn) {
    const double wide_ = FREE * 1.6;
    V3s at = COPY_OF(m, mesh->at);
    Tris tris = {0}, left = {0};
    for (size_t t = 0; t < mesh->corners.n / 3; t++) {
        Tri v = {{AT(mesh->corners, t * 3), AT(mesh->corners, t * 3 + 1), AT(mesh->corners, t * 3 + 2)}};
        if (t < worn.n && AT(worn, t) > 0) PUSH(m, left, v); else PUSH(m, tris, v);
    }
    while (left.n) {
        Tri v = AT(left, left.n - 1);
        left.n--;
        D3 p[3], lo = d3(MOST, MOST, MOST), hi = d3(-MOST, -MOST, -MOST);
        for (int i = 0; i < 3; i++) { p[i] = wide(AT(at, v.v[i])); lo = dleast(lo, p[i]); hi = dmost(hi, p[i]); }
        if (lo.c[0] - b->x >= wide_ || hi.c[0] - b->x <= -wide_ || lo.c[2] >= b->top - 0.004) { PUSH(m, tris, v); continue; }
        int k = 0;
        double best = dlen(dsub(p[1], p[0]));
        for (int i = 1; i < 3; i++) { double l = dlen(dsub(p[(i + 1) % 3], p[i])); if (order64(l, best) >= 0) { best = l; k = i; } }
        if (best < 0.006) continue;
        // Cut in two until it is small enough to tell.
        uint32_t mid = (uint32_t)at.n;
        PUSH(m, at, narrow(dmul(dadd(p[k], p[(k + 1) % 3]), 0.5)));
        PUSH(m, left, (Tri){{v.v[k], mid, v.v[(k + 2) % 3]}});
        PUSH(m, left, (Tri){{mid, v.v[(k + 1) % 3], v.v[(k + 2) % 3]}});
    }
    return mesh_of_tris(m, at, tris);
}
/// Kept on the side it is on.
void cloth_side(const LegsBetween *b, D3 *p, double was, double least_) {
    if (in_gap(b, *p, 0., 1.) > 0. && (p->c[0] - b->x) * signum(was) < least_) p->c[0] = b->x + least_ * signum(was);
}

// ---- an armhole: where a sleeve and the side of a body part, below the armpit
/// `arm`: the shoulder, the elbow and the wrist; `off`: how far a place is off the body; `low`: how much lower than the armpit.
bool cloth_armhole(const D3 arm[3], double (*off)(void *of, D3 p), void *of, double low, Armhole *out) {
    D3 way = dunit(dsub(arm[1], arm[0]));
    // An arm that hangs straight down has no room for one, and one held up needs none.
    if (!(way.c[2] >= -0.93 && way.c[2] <= 0.5)) return false;
    D3 down = dunit(dadd(way, d3(0., 0., -1.))), over = dunit(dsub(way, d3(0., 0., -1.)));
    double long_ = dlen(dsub(arm[1], arm[0]));
    for (size_t i = 5, n = place(long_ / 0.004); i < n; i++) {
        D3 at = dadd(arm[0], dmul(down, (double)i * 0.004));
        if (off(of, at) > low) { *out = (Armhole){at, down, over, long_}; return true; }
    }
    return false;
}
static double in_armhole(const Armhole *a, D3 p, double half) {
    D3 d = dsub(p, a->at);
    double s = ddot(d, a->down);
    return s <= 0. || s > a->long_ || hypot(d.c[0], d.c[1]) > a->long_ ? -MOST : half * least(s / 0.02, 1.) - fabs(ddot(d, a->over));
}
/// The shell of a garment cut open between them; `d`: how far `p` is out of it.
double cloth_gaps_open(const ClothGaps *g, D3 p, double d, double ease, double step) {
    if (g->has_legs) d = most(d, in_gap(&g->legs, p, ease * 0.6, step * 0.4));
    for (size_t i = 0; i < g->arms.n; i++) d = most(d, in_armhole(&AT(g->arms, i), p, step * 0.4));
    return d;
}
/// How much a point of the shell is smoothed: hardly in an armhole, which would sink.
double cloth_gaps_loose(const ClothGaps *g, D3 p) {
    double much = 1.;
    for (size_t i = 0; i < g->arms.n; i++) much = least(much, within(dlen(dsub(p, AT(g->arms, i).at)) / 0.09, 0.12, 1.));
    return much;
}

// ---- the room a garment has round each place of a body
static double limb_long(const Limb3 *l) { return dlen(dsub(l->p[1], l->p[0])) + dlen(dsub(l->p[2], l->p[1])); }

ClothCutting cloth_cutting(Mem *m, const RClothFit *fit, const FitMeasure *of, double step) {
    ClothCutting c = {.fit = *fit, .has_top = of->has_top, .top = of->top, .step = step, .ends = {of->sleeve, of->leg}};
    FitLimb l;
    int taper = fit->straight < 1. ? 2 : 1;
    // A sleeve is wide at its armhole and comes in to the elbow; of a loose shirt it goes down evenly to its cuff.
    for (size_t i = 0; i < of->arms.n; i++) {
        const Limb3 *a = &AT(of->arms, i);
        if (limb_new(m, a->p, 0.22, of->sleeve, fit->cuff * (1. + 1.5 * most(1. - of->sleeve, 0.)) * limb_long(a) / 0.51, taper, of->skin, false, 0., &l)) PUSH(m, c.limbs, l);
    }
    double x = -0.;
    for (size_t i = 0; i < of->legs.n; i++) x += AT(of->legs, i).p[0].c[0];
    x /= (double)(of->legs.n ? of->legs.n : 1);
    // A trouser leg is in to the knee and goes down from there nearly as wide; of a loose one it stays wide.
    for (size_t i = 0; i < of->legs.n; i++) {
        const Limb3 *a = &AT(of->legs, i);
        if (limb_new(m, a->p, 0.14, of->leg, fit->hem * limb_long(a) / 0.835, taper, of->skin, true, x, &l)) PUSH(m, c.limbs, l);
    }
    if (!of->has_top || !(fit->straight > 0.)) return c;
    double scale = of->arms.n ? limb_long(&AT(of->arms, 0)) / 0.51 : 1., chest = of->top - 0.115 * scale;
    size_t n = place(most(ceil((chest - of->low) / step), 0.)) + 3;
    if (n > 1u << 24) give_up("a garment of more rows than there is room for");
    ClothLoops rows = {0};
    ZEROED(m, rows, n);
    for (size_t i = 0; i < of->trunk.n; i++) {
        D3 p = AT(of->trunk, i);
        double r = floor((chest - p.c[2]) / step);
        if (r >= 0. && place(r) < n) PUSH(m, AT(rows, place(r)), d2(p.c[0], p.c[1]));
    }
    D2s have = {0};
    for (size_t r = 0; r < n; r++) {
        // Drawn in a little with each row down where it is to follow the waist.
        if (have.n) {
            double cx = 0., cy = 0., k = 1. - (1. - fit->straight) * 1.7 * step / scale;
            for (size_t i = 0; i < have.n; i++) { cx += AT(have, i).c[0]; cy += AT(have, i).c[1]; }
            cx /= (double)have.n; cy /= (double)have.n;
            for (size_t i = 0; i < have.n; i++) AT(have, i) = d2(cx + (AT(have, i).c[0] - cx) * k, cy + (AT(have, i).c[1] - cy) * k);
        }
        D2s all = COPY_OF(m, have);
        APPEND(m, all, AT(rows, r));
        have = cloth_hull(m, all);
        AT(rows, r) = COPY_OF(m, have);
    }
    c.rows = rows;
    c.low = chest;
    return c;
}

/// Where the sleeves part from the sides.
Armholes cloth_armholes(Mem *m, const ClothCutting *c, Limb3s arms, double (*off)(void *of, D3 p), void *of) {
    Armholes o = {0};
    Armhole a;
    if (c->has_top) for (size_t i = 0; i < arms.n; i++) if (cloth_armhole(AT(arms, i).p, off, of, c->fit.ease * 0.25 + 0.007, &a)) PUSH(m, o, a);
    return o;
}

/// The cloth there is to spare in it.
ClothSlack *cloth_cutting_slack(Mem *m, const ClothCutting *c, double folds) {
    SlackLimbs l = {0};
    for (int leg = 0; leg < 2; leg++) for (size_t i = 0; i < c->limbs.n; i++) {
        const FitLimb *f = &AT(c->limbs, i);
        if (f->parted == (leg == 1)) PUSH(m, l, (SlackLimb){{f->line[0], f->line[1], f->line[2]}, leg == 1});
    }
    double trunk[2] = {c->top - 0.42 * (c->top / 1.45), c->top};
    return cloth_slack(m, &l, c->ends, c->has_top ? trunk : NULL, folds * c->fit.spare, 5);
}

/// Room off the body itself at a place.
double cloth_room(const ClothCutting *c, D3 p) {
    if (!c->has_top) return c->fit.ease;
    double x = within((c->top + 0.02 - p.c[2]) / 0.15, 0., 1.);
    // Over a collar no less than the grid can tell from the gap behind it.
    double low = least(c->fit.ease, most(TOP, c->step * 0.95));
    return low + (c->fit.ease - low) * x * x * (3. - 2. * x);
}

static double row_off(const ClothCutting *c, size_t i, D3 p) { return AT(c->rows, i).n < 3 ? MOST : cloth_from_loop(d2(p.c[0], p.c[1]), AT(c->rows, i)); }
/// How far a place is out of what the cut adds to the body.
double cloth_off(const ClothCutting *c, D3 p) {
    double d = MOST;
    for (size_t i = 0; i < c->limbs.n; i++) d = least(d, limb_off(&AT(c->limbs, i), p));
    d -= c->fit.ease * 0.6;
    double y = (c->low - p.c[2]) / c->step;
    if (c->rows.n && y >= 0.) {
        size_t i = place(y);
        if (i > c->rows.n - 1) i = c->rows.n - 1;
        size_t j = i + 1 < c->rows.n ? i + 1 : c->rows.n - 1;
        double k = within(y - (double)i, 0., 1.), a = row_off(c, i, p), b = row_off(c, j, p);
        if (a < MOST && b < MOST) d = least(d, a * (1. - k) + b * k - cloth_room(c, p));
    }
    return d;
}
