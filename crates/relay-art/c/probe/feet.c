// What stands on several feet, and one of them not where the others do.
#include <float.h>
#include <stdlib.h>
#include "base/sort.h"
#include "probe/in.h"

/// Whether the points something stands on lie on all sides of a place: no way from it has all of them on one side.
static bool stands_round(const V3s *l, V3 p) {
    enum { WAYS = 48 };
    for (int i = 0; i < WAYS; i++) {
        const float a = (float)i * (6.2831853f / (float)WAYS), x = cosf(a), y = sinf(a);
        bool beyond = false;
        for (size_t k = 0; k < l->n && !beyond; k++) beyond = (l->p[k].c[0] - p.c[0]) * x + (l->p[k].c[1] - p.c[1]) * y > 0.f;
        if (!beyond) return false;
    }
    return true;
}
/// What nearly stands: a foot like those it stands on, a little higher than they are and with nothing under it. A foot has a sole, which lies level and looks
/// down, and it stands apart: all that hangs together near the ground is one foot, so a rim, a wall's lowest course or a rolled blanket has none that is short.
typedef struct { V3 at; double area; float low, sole; V3 lo, hi; uint32_t tri; } Foot;
LIST(Foot, Feet);
static int by_area(const void *a, const void *b) { const double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }
/// How far apart two stand, seen from above.
static float between(const Foot *a, const Foot *b) { float d2 = 0.f; for (int k = 0; k < 2; k++) { const float d = mostf(mostf(a->lo.c[k] - b->hi.c[k], b->lo.c[k] - a->hi.c[k]), 0.f); d2 += d * d; } return sqrtf(d2); }
ProbeFeet probe_feet(Mem *m, const Mesh *s, V3 low_, V3 high_, const Bvh *tree) {
    enum { MOST = 400 };
    ProbeFeet o = {0};
    const float floor_ = low_.c[2], high = high_.c[2] - floor_, big = mostf(mostf(high_.c[0] - low_.c[0], high_.c[1] - low_.c[1]), mostf(high, 1e-9f)), tol = mostf(0.001f, 0.002f * high), upto = 0.03f * high, band = floor_ + 2.f * upto;
    if (!(upto > tol)) return o;
    Ids up = alone(m, s->at.n), of = {0};
    Feet all = {0};
    V3s stands = {0};
    Reals area = {0};
    ProbeSpots at = {0};
    SIZED(m, of, s->at.n);
    FILL(of, PROBE_NONE);
    for (size_t c = 0; c < s->corners.n; c++) {
        const uint32_t a = s->corners.p[c], b = AT(s->corners, c % 3 == 2 ? c - 2 : c + 1);
        if (AT(s->at, a).c[2] <= band && AT(s->at, b).c[2] <= band) tied(up, a, b);
    }
    for (uint32_t v = 0; v < s->at.n; v++) {
        const V3 p = s->at.p[v];
        if (!(p.c[2] <= band)) continue;
        const uint32_t r = top(up, v);
        if (of.p[r] == PROBE_NONE) { of.p[r] = (uint32_t)all.n; PUSH(m, all, ((Foot){.low = FLT_MAX, .sole = FLT_MAX, .lo = p, .hi = p})); }
        Foot *y = &AT(all, of.p[r]);
        y->lo = lower(y->lo, p);
        y->hi = upper(y->hi, p);
        y->low = leastf(y->low, p.c[2]);
    }
    for (size_t t = 0; t < faces_of(s); t++) {
        const Tri3 x = tri_of(s, t);
        const float lo = leastf(x.p[0].c[2], leastf(x.p[1].c[2], x.p[2].c[2]));
        if (lo > floor_ + upto) continue;
        const V3 n = face_way(s, t);
        const float a = len(n);
        if (!(n.c[2] < -.99f * a) || !(a > 0.f)) continue;
        // By its lowest corner, for the others may be over what is looked at.
        size_t first = t * 3;
        for (size_t c = first; c < t * 3 + 3; c++) if (AT(s->at, AT(s->corners, c)).c[2] < AT(s->at, AT(s->corners, first)).c[2]) first = c;
        Foot *y = &AT(all, AT(of, top(up, AT(s->corners, first))));
        if (!(y->area > 0.)) y->tri = (uint32_t)t;
        y->at = add(y->at, mul(mid_of(&x), a));
        y->area += (double)a;
        y->sole = leastf(y->sole, lo);
    }
    if (all.n > MOST) return o;
    for (size_t i = 0; i < all.n; i++) {
        Foot *y = &all.p[i];
        if (!(y->area > 0.)) continue;
        y->at = mul(y->at, (float)(1. / y->area));
        if (y->low > floor_ + tol) continue;
        PUSH(m, stands, y->at);
        PUSH(m, area, y->area);
    }
    // One that stands on a single foot has none that is short. But where three and more others are level to a hair and that one alone is a little lower, it goes under.
    if (area.n == 1) {
        const Foot *deep = NULL;
        ProbeSpots under = {0};
        float lo = FLT_MAX, hi = -FLT_MAX;
        size_t level = 0;
        for (size_t i = 0; i < all.n; i++) {
            const Foot *y = &all.p[i];
            if (!(y->area > 0.)) continue;
            if (y->low <= floor_ + tol) { deep = y; continue; }
            if (y->low > floor_ + upto || y->area < .5 * area.p[0] || y->area > 2. * area.p[0]) return o;
            lo = leastf(lo, y->low); hi = mostf(hi, y->low); level++;
        }
        if (!deep || level < 3 || hi - lo > tol || lo - floor_ < 2.f * tol || area.p[0] < 2e-5 * (double)big * (double)big) return o;
        PUSH(m, under, ((ProbeSpot){v3(deep->at.c[0], deep->at.c[1], deep->low), lo - deep->low, 1, deep->tri, NULL}));
        o.at = under;
        o.level = level;
        return o;
    }
    // What goes into the ground stands in it, however little: a post, roots, stones.
    if (area.n < 2 || floor_ < -tol) return o;
    qsort(area.p, area.n, sizeof *area.p, by_area);
    const double usual = area.p[(area.n - 1) / 2];
    for (size_t i = 0; i < all.n; i++) {
        const Foot *y = &all.p[i];
        Hit h;
        if (y->low <= floor_ + tol || y->sole > floor_ + upto || y->area < .5 * usual || y->area > 2. * usual) continue;
        // Bricks of one course, toes of one paw: what stands beside it nearer than it is wide is one foot with it.
        const float wide_ = leastf(y->hi.c[0] - y->lo.c[0], y->hi.c[1] - y->lo.c[1]);
        bool apart = true;
        for (size_t k = 0; k < all.n && apart; k++) apart = k == i || between(y, &all.p[k]) > .5f * wide_;
        // Something of the thing itself under it, and it is no foot; what is higher between the feet is none either.
        if (!apart || bvh_ray(tree, v3(y->at.c[0], y->at.c[1], leastf(y->low, y->at.c[2]) - 1e-4f * big), v3(0.f, 0.f, -1.f), big, &h) || stands_round(&stands, y->at)) continue;
        PUSH(m, at, ((ProbeSpot){v3(y->at.c[0], y->at.c[1], y->sole), y->sole - floor_, 1, y->tri, NULL}));
    }
    // Few of many: where more are short than stand it is made so, and so are the claws of a bee.
    size_t like = 0;
    for (size_t i = 0; i < area.n; i++) like += area.p[i] > .5 * usual && area.p[i] < 2. * usual;
    if (!at.n || at.n >= like || usual < 2e-5 * (double)big * (double)big) return o;
    o.at = at;
    return o;
}
