// Cord: laid over a form as a strap is, or through places in the air, with an end that is one (a stopper knot, thread whipped round it, a melted or a
// frayed end) and true knots where it is tied: each strand of them goes over and under the others as it does in the hand.
#include "forge/belay.h"

static V3 flat_to(V3 v, V3 way) { return unit(sub(v, mul(way, dot(v, way)))); }
static float long_of(V3s l) { float s = 0.f; for (size_t i = 1; i < l.n; i++) s += len(sub(l.p[i], l.p[i - 1])); return s; }

size_t hitch_sides(float r) { return few(spot(ceilf(FPI / acosf(1.f - leastf(0.00008f / mostf(r, 1e-6f), 0.2f)))), 8, 32); }

/// A round thing along a line: its seam on the side that lies down, metres along and round it on its skin, one size all its way.
static void drawn(Loft *k, V3s line, V3s out, float r, bool shut) {
    Mem *m = k->m; const size_t n = line.n, sides = hitch_sides(r); Rows rings = {0}; if (n < 2) return;
    #define GOES(i) unit(sub(line.p[(i) + 1 < n ? (i) + 1 : shut ? 1 : n - 1], line.p[(i) ? (i) - 1 : shut ? n - 2 : 0]))
    #define RING(c, w, u, q) ({ const V3 u_ = flat_to(u, w), s_ = cross(u_, w), c_ = (c); const float q_ = (q); LINE(sides, j_, ({ const float a_ = ((float)j_ / (float)sides - 0.25f) * FTAU; add(c_, add(mul(s_, cosf(a_) * q_), mul(u_, sinf(a_) * q_))); })); })
    for (size_t i = 0; i < n; i++) {
        const V3 w = GOES(i);
        if (!i && !shut) PUSH(m, rings, RING(mad(line.p[0], w, -r * 0.22f), w, out.p[0], r * 0.72f));
        PUSH(m, rings, RING(line.p[i], w, AT(out, i), r));
        if (i + 1 == n && !shut) PUSH(m, rings, RING(mad(line.p[i], w, r * 0.22f), w, out.p[i], r * 0.72f));
    }
    loft_rings(k, rings, true, false, SMOOTH);
    if (!shut) { loft_cap(k, AT(rings, 0), unit(sub(line.p[0], line.p[1])), PLAIN); loft_cap(k, LAST(rings), unit(sub(line.p[n - 1], line.p[n - 2])), PLAIN); }
    #undef RING
    #undef GOES
}

/// Only the places a bend needs.
static void fewer(Mem *m, V3s *line, V3s *out, float r) {
    V3s p = {0}, u = {0}; const V3s l = *line; if (l.n < 3) return;
    PUSH(m, p, l.p[0]); PUSH(m, u, out->p[0]);
    for (size_t i = 0; i + 1 < l.n;) {
        size_t best = i + 1;
        for (size_t j = i + 2; j < l.n; j++) {
            const V3 d = sub(l.p[j], l.p[i]); const float far = len(d); bool fits = far < 0.08f && dot(out->p[i], out->p[j]) > 0.8f;
            for (size_t k = i + 1; fits && k < j; k++) { const V3 q = sub(l.p[k], l.p[i]); const float x = withinf(dot(q, d) / mostf(far * far, 1e-12f), 0.f, 1.f); fits = len(sub(q, mul(d, x))) < mostf(r * 0.022f, 0.00006f); }
            if (!fits) break;
            best = j;
        }
        PUSH(m, p, l.p[best]); PUSH(m, u, AT(*out, best)); i = best;
    }
    *line = p; *out = u;
}
void hitch_bar(Loft *k, Laid l, float r, float lift) { Mem *m = k->m; V3s p = LINE(l.p.n, i, mad(l.p.p[i], l.n.p[i], lift)), u = AGAIN(l.n); if (l.closed) { PUSH(m, p, p.p[0]); PUSH(m, u, u.p[0]); } fewer(m, &p, &u, r); drawn(k, p, u, r, l.closed); }

static V3 at_of(V3s l, float far, V3 *way) {
    for (size_t i = 1; i < l.n; i++) { const V3 d = sub(l.p[i], l.p[i - 1]); const float q = len(d); if (far <= q || i + 1 == l.n) { *way = unit(d); return mad(l.p[i - 1], *way, leastf(far, q)); } far -= q; }
    *way = AXIS_X; return AT(l, 0);
}
void hitch_whip(Loft *k, V3s mid, float from, float to, float r, float thread) {
    Mem *m = k->m; const int turns = (int)few(spot(roundf(fabsf(to - from) / (thread * 1.9f))), 3, 60), each = 12; V3s l = {0}, u = {0}; V3 w, side = NO_AXIS;
    for (int i = 0; i <= turns * each; i++) {
        const float t = (float)i / (float)(turns * each), a = t * (float)turns * FTAU; const V3 c = at_of(mid, from + (to - from) * t, &w);
        side = len(side) < 0.5f ? unit(cross(w, fabsf(Z(w)) < 0.9f ? AXIS_Z : AXIS_X)) : flat_to(side, w); const V3 o = add(mul(side, cosf(a)), mul(cross(w, side), sinf(a)));
        PUSH(m, l, mad(c, o, r + thread * 0.7f)); PUSH(m, u, o);
    }
    const size_t sides = 6; loft_rings(k, ({ Rows g = ROWS(l.n, i, ({ const V3 a = unit(sub(l.p[least_of(i + 1, l.n - 1)], l.p[i ? i - 1 : 0])), o = u.p[i], s = cross(a, o); LINE(sides, j, ({ const float q = (float)j / (float)sides * FTAU; add(l.p[i], add(mul(o, cosf(q) * thread), mul(s, sinf(q) * thread))); })); })); g; }), true, false, SMOOTH);
}

// ---- knots, in units of half the cord's thickness: x along the cord, y across, z out of what it lies on
typedef struct { V3 at, x, y, z; float r; } Knot;
static V3 in_knot(const Knot *k, V3 p) { return add(k->at, add(mul(k->x, X(p) * k->r), add(mul(k->y, Y(p) * k->r), mul(k->z, Z(p) * k->r)))); }

/// An overhand knot: a trefoil opened at the outer end of one of its leaves, its two ends going on along x.
static V3s overhand(Mem *m) {
    V3s l = {0}; const float s = 1.16f, h = 1.04f;
    // Its outermost place is at t = 1/2 of a leaf: from there all the way round but a little.
    for (int i = 0; i <= 44; i++) {
        const float t = FPI + 0.42f + (FTAU - 0.84f) * (float)i / 44.f, x = sinf(t) + 2.f * sinf(2.f * t), y = cosf(t) - 2.f * cosf(2.f * t);
        PUSH(m, l, v3(-x * s, (y + 1.2f) * s, -sinf(3.f * t) * h));
    }
    return l;
}
/// One half of a square knot: a bight that goes into the other's from its left, its own two ends at x = -9. The other half is this one turned about y and
/// across.
static V3s bight(Mem *m, bool other) {
    static const float HALF[9][3] = {{-8.f, 1.15f, -0.2f}, {-5.6f, 1.12f, -0.75f}, {-3.7f, 1.08f, -1.05f}, {-2.2f, 1.2f, -0.75f}, {-0.9f, 1.85f, 0.35f}, {0.4f, 2.55f, 1.0f}, {1.8f, 2.95f, 1.08f}, {3.2f, 2.3f, 1.06f}, {4.0f, 0.f, 1.05f}};
    static const float OTHER[9][3] = {{8.f, 1.15f, -0.2f}, {5.6f, 1.12f, -0.8f}, {3.7f, 1.08f, -1.05f}, {2.2f, 1.2f, -1.05f}, {0.9f, 1.85f, -1.05f}, {-0.4f, 2.6f, -0.85f}, {-1.8f, 3.0f, 0.1f}, {-3.2f, 2.35f, 0.95f}, {-4.0f, 0.f, 1.05f}};
    const float (*q)[3] = other ? OTHER : HALF; V3s l = {0};
    for (int i = 0; i < 9; i++) PUSH(m, l, v3(q[i][0], q[i][1], q[i][2]));
    for (int i = 7; i >= 0; i--) PUSH(m, l, v3(q[i][0], -q[i][1], q[i][2]));
    return loft_curve(m, l, 4);
}

/// A line of a knot goes on by its own weight.
static void on_down(const Taut *t, V3s *l, V3 way, float long_, float stiff, float r) {
    Mem *m = t->m; const V3 at = LAST(*l); V3 u; { const V3 back = l->p[l->n - 2]; u = unit(add(unit(sub(at, back)), mul(way, 0.6f))); }
    Taut air = *t; air.gap = r * 1.05f; const V3 side = unit(cross(u, fabsf(Z(u)) < 0.9f ? AXIS_Z : AXIS_X)); const Laid o = belay_hung(&air, at, u, side, long_, stiff);
    for (size_t i = 1; i < o.p.n; i++) PUSH(m, *l, o.p.p[i]);
}
static V3s fair(Mem *m, V3s l, size_t n) {
    // Evened, or the corners where one thing goes on into the next would show.
    V3s o = loft_even(m, l, n);
    for (int k = 0; k < 5; k++) { const V3s was = AGAIN(o); for (size_t i = 1; i + 1 < o.n; i++) o.p[i] = add(mul(was.p[i], 0.5f), mul(add(was.p[i - 1], was.p[i + 1]), 0.25f)); }
    return o;
}
/// Ways out for a line that has none: each the one before it, carried on.
static V3s carried(Mem *m, V3s l, V3 first) { V3s u = {0}; V3 now = first; for (size_t i = 0; i < l.n; i++) { now = flat_to(now, unit(sub(l.p[least_of(i + 1, l.n - 1)], l.p[i ? i - 1 : 0]))); PUSH(m, u, now); } return u; }

/// What the end of a cord is: `l` goes on from its last place.
static void ended(Loft o[4], const RBelay *b, const Taut *t, V3s *l, const RBelayEnd *e, float r) {
    Mem *m = o->m; const float stiff = r * 9.f; const V3 last = LAST(*l), way = unit(sub(last, l->p[l->n - 2]));
    if (IS(e->how, "knot")) {
        // The stopper, then what was left beyond it.
        const V3 y = unit(cross(fabsf(Z(way)) < 0.9f ? AXIS_Z : AXIS_X, way)); const Knot k = {mad(last, way, r * 5.f), way, y, cross(way, y), r};
        const V3s in = overhand(m); V3s on = MOVED(p, in, in_knot(&k, p)); const float shift = Y(in.p[0]);
        for (size_t i = 0; i < on.n; i++) { const float c = (float)i / (float)(on.n - 1), at = fabsf(c - 0.5f) * 2.f; on.p[i] = mad(on.p[i], y, -shift * r * at * at * at); }
        APPEND(*l, on); PUSH(m, *l, mad(LAST(on), way, r * 1.6f));
        on_down(t, l, way, mostf((float)e->tail, r * 5.f), stiff, r);
    } else if (e->tail > 0. && !IS(e->how, "in")) on_down(t, l, way, (float)e->tail, stiff, r);
    const V3 end = LAST(*l), w = unit(sub(end, l->p[l->n - 2]));
    if (IS(e->how, "whipped")) {
        V3s back = AGAIN(*l); ROUND_AGAIN(back); hitch_whip(&o[2], back, r * 1.2f, r * 6.2f, r * 0.97f, withinf(r * 0.16f, 0.00025f, 0.0008f));
    } else if (IS(e->how, "frayed")) {
        // Its yarns, sprung apart.
        const int many = (int)few(spot(r * 9000.f), 12, 26); const V3 x = unit(cross(w, fabsf(Z(w)) < 0.9f ? AXIS_Z : AXIS_X)), y = cross(w, x);
        for (int i = 0; i < many; i++) {
            const float a = (float)i * 2.39996f, q = sqrtf(((float)i + 0.5f) / (float)many), far = r * (5.5f + 4.f * lucky(i, 1, 0, 7)), out = q * r * (0.9f + 1.5f * lucky(i, 2, 0, 7)); const V3 d = add(mul(x, cosf(a)), mul(y, sinf(a)));
            const V3s line = loft_curve(m, V3S(add(mad(end, w, -r * 1.2f), mul(d, q * r * 0.72f)), add(mad(end, w, r * 0.8f), mul(d, q * r * 0.82f)), add(mad(end, w, far * 0.55f), mul(d, q * r * 0.85f + out * 0.6f)), add(add(mad(end, w, far), mul(d, q * r * 0.8f + out * 1.3f)), v3(0.f, 0.f, -r * lucky(i, 3, 0, 7)))), 3);
            BAR(&o[0], line, 5, t_, r * 0.17f * (1.f - 0.6f * t_));
        }
    } else if (IS(e->how, "melted")) {
        const V3 x = unit(cross(w, fabsf(Z(w)) < 0.9f ? AXIS_Z : AXIS_X));
        loft_turned(&o[0], mad(end, w, -r * 0.7f), w, x, THE(V2s, v2(r * 0.98f, 0.f), v2(r * 1.12f, r * 0.35f), v2(r * 1.16f, r * 0.8f), v2(r * 1.05f, r * 1.2f), v2(r * 0.72f, r * 1.45f), v2(r * 0.3f, r * 1.52f)), hitch_sides(r), 1.f, SMOOTH);
    }
    (void)b;
}

static void turned_back(V3s l) { for (size_t i = 0; i < l.n / 2; i++) { const V3 a = l.p[i]; l.p[i] = l.p[l.n - 1 - i]; l.p[l.n - 1 - i] = a; } }

/// A bow of the loop that goes out from a knot, hangs and comes back under it, then the end that is left.
static void looped(const Taut *t, V3s *l, const Knot *k, float side, float big, float r) {
    Mem *m = t->m; V3s l2 = {0}; const V3 from = LAST(*l);
    // As a hand leaves it: out to its side, round, and back below where it came out; heavier the further out, and never into what it lies on.
    static const float WAY_[8][3] = {{0.20f, 0.03f, 0.04f}, {0.48f, 0.13f, 0.11f}, {0.78f, 0.13f, 0.16f}, {0.97f, -0.02f, 0.15f}, {0.92f, -0.20f, 0.10f}, {0.66f, -0.28f, 0.05f}, {0.36f, -0.24f, 0.01f}, {0.14f, -0.17f, -0.01f}};
    const V3 down = v3(0.f, 0.f, -1.f), sinks = sub(down, mul(k->z, leastf(dot(down, k->z), 0.f)));
    PUSH(m, l2, from);
    for (int i = 0; i < 8; i++) {
        const float x = WAY_[i][0], y = WAY_[i][1] - 0.30f * x; V3 at = add(from, add(mul(k->x, side * x * big), add(mul(k->y, y * big), mul(k->z, WAY_[i][2] * big)))), on, out; float off;
        at = mad(at, sinks, big * 0.30f * x * x);
        if (belay_foot(t->g, at, r * 1.2f + big * 0.3f, r, &on, &out, &off) && dot(sub(at, on), out) < r * 1.1f) at = mad(on, out, r * 1.1f);
        PUSH(m, l2, at);
    }
    PUSH(m, l2, in_knot(k, v3(side * 5.f, -4.4f, -1.9f)));
    l2 = loft_even(m, loft_curve(m, l2, 6), few(spot(big * 2.3f / (r * 1.4f)), 18, 64));
    for (size_t i = 1; i < l2.n; i++) PUSH(m, *l, l2.p[i]);
    // Under the knot, and out on its own side below the bow.
    const float low = side < 0.f ? -3.1f : -2.2f;
    PUSH(m, *l, in_knot(k, v3(side * 2.8f, -2.6f, low))); PUSH(m, *l, in_knot(k, v3(side * 0.6f, -1.6f, low - 0.2f))); PUSH(m, *l, in_knot(k, v3(-side * 1.2f, -2.8f, low - 0.1f))); PUSH(m, *l, in_knot(k, v3(-side * 2.2f, -5.4f, low + 0.2f))); PUSH(m, *l, in_knot(k, v3(-side * 3.0f, -8.4f, low + 0.2f)));
}

/// The two ends of a cord that goes round something, tied where they meet.
static Why tied(Loft o[4], const RBelay *b, const Taut *t, const Laid *ring, float r) {
    Mem *m = o->m; const size_t n = ring->p.n; const V3 at = ring->p.p[0], z = ring->n.p[0], x = flat_to(sub(ring->p.p[1], ring->p.p[n - 1]), z);
    // Its ends hang down where it is on a wall.
    V3 y = cross(z, x); const bool turned = Z(y) < -0.2f; const V3 x_ = turned ? neg(x) : x; if (turned) y = neg(y);
    const bool bow = IS(b->tie, "bow"), reef = bow || IS(b->tie, "reef"); const float tail = b->tail > 0. ? (float)b->tail : r * (bow ? 26.f : 15.f), stiff = r * 9.f, room = r * (reef ? 12.f : 9.f);
    const Knot k = {mad(at, z, r * (bow ? 4.1f : 2.2f)), x_, y, z, r}; float all = 0.f, far = 0.f;
    for (size_t i = 0; i < n; i++) all += len(sub(ring->p.p[(i + 1) % n], ring->p.p[i]));
    if (all < room * 3.f) return solid_why(m, "a cord %.1f mm thick needs %.0f mm of way round to be tied, and this is %.0f", (double)(r * 2000.f), (double)(room * 3000.f), (double)(all * 1000.f));
    V3s cord = {0};
    for (size_t i = 0; i < n; i++) { if (far > room && far < all - room) PUSH(m, cord, mad(ring->p.p[i], ring->n.p[i], r)); far += len(sub(ring->p.p[(i + 1) % n], ring->p.p[i])); }
    if (cord.n < 4) return "too short a way round to be tied";
    if (turned) turned_back(cord);
    // It leaves the knot on its right, goes round and comes in on its left.
    V3s half[2] = {{0}, {0}};
    for (int e = 0; e < 2; e++) {
        const float side = e ? 1.f : -1.f;
        if (reef) half[e] = MOVED(p, bight(m, e), in_knot(&k, p));
        else {
            // Once round one another, then up and apart.
            V3s h = {0}; PUSH(m, h, v3(side * 6.f, 0.f, -0.9f));
            for (int i = 0; i <= 20; i++) { const float q = (float)i / 20.f, a = FTAU * 1.0f * q + (e ? 0.f : FPI) + FPI * 0.5f; PUSH(m, h, v3(side * (2.6f - 5.2f * q), side * cosf(a) * 1.04f, 0.35f + (e ? 1.f : 1.f) * sinf(a) * 1.04f)); }
            PUSH(m, h, v3(-side * 5.2f, -2.4f, 0.6f)); half[e] = MOVED(p, loft_curve(m, h, 2), in_knot(&k, p));
        }
        const V3s in = half[e]; const V3 to = unit(sub(LAST(in), in.p[in.n - 2]));
        if (bow) looped(t, &half[e], &k, side, b->bow > 0. ? (float)b->bow : r * 22.f, r);
        // On a wall, in a cord that goes up it, they leave the knot sideways, and fall.
        const V3 out = add(add(mul(bow ? mul(y, -1.f) : to, 0.6f), mul(y, -0.5f)), v3(0.f, 0.f, -2.6f * fabsf(Z(x_)) * (1.f - fabsf(Z(z)))));
        on_down(t, &half[e], out, tail, stiff, r);
        ended(o, b, t, &half[e], e ? &b->first : &b->last, r);
    }
    turned_back(half[1]);
    V3s line = half[1]; APPEND(line, cord); APPEND(line, half[0]);
    line = fair(m, line, few(spot(long_of(line) / (r * 0.7f)), 40, 1600)); V3s up = carried(m, line, z);
    fewer(m, &line, &up, r); drawn(&o[0], line, up, r, false);
    return NULL;
}

Why hitch_cord(Loft o[4], const RBelay *b, const Bvh *g) {
    Mem *m = o->m; const float r = (float)b->thick / 2.f; const V3s places = EACH_OF(V3s, p, b->pts, v3((float)p.c[0], (float)p.c[1], (float)p.c[2]));
    Taut t = {.m = m, .g = g, .gap = r * 0.02f}; const V3 out = v3((float)b->out.v.c[0], (float)b->out.v.c[1], (float)b->out.v.c[2]), way = unit(out);
    Laid l; Why why = belay_first(&t, places, b->out.is ? &way : NULL, b->closed, &l);
    if (why) return why;
    belay_drawn(&t, &l, withinf(r * 1.5f, 0.0012f, 0.008f));
    if (b->closed) { if (IS(b->tie, "none")) { hitch_bar(&o[0], l, r, r); return NULL; } return tied(o, b, &t, &l, r); }
    V3s line = LINE(l.p.n, i, mad(l.p.p[i], l.n.p[i], g ? r : 0.f));
    for (int e = 0; e < 2; e++) { turned_back(line); ended(o, b, &t, &line, e ? &b->last : &b->first, r); }
    line = fair(m, line, few(spot(long_of(line) / (r * 0.7f)), 8, 1600)); V3s up = carried(m, line, l.n.p[0]);
    fewer(m, &line, &up, r); drawn(&o[0], line, up, r, false);
    return NULL;
}
