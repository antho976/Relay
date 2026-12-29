// What grows low: grass and reeds, ferns, ivy that climbs what it is given, roots, mushrooms, and crystals, which grow too. The C of
// src/world/plant.rs.
#include "mesh/bvh.h"
#include "world/tree.h"

/// One blade: a strip that narrows and falls over.
void plant_blade(Mem *m, Leaves *l, D3 foot, double a, double lean, double high, double wide_, double bow, size_t steps, float own) {
    D3 out = d3(cos(a), sin(a), 0.), side = d3(-sin(a), cos(a), 0.); uint32_t last[2] = {0, 0};
    for (size_t i = 0; i <= steps; i++) {
        double t = (double)i / (double)steps, w = wide_ * 0.5 * (1. - pow(t, 1.8)) * (0.72 + 0.28 * least(t * 5., 1.)), e = lean * t + bow * t * t; float wind = (float)(t * t), u0 = ((float)i - 1.f) / (float)steps, u1 = (float)t;
        D3 p = dadd(foot, dadd(dmul(out, high * e * 0.75), d3(0., 0., high * t * most(1. - 0.34 * square(e / 1.2), 0.1))));
        // It comes out of the ground and does not stand on it: no two feet of ground are level.
        if (!i) p = dadd(p, d3(0., 0., -0.008 - 0.05 * least(high, 0.4)));
        uint32_t now[2] = {0, 0}; bool tip = i == steps; double far = (lean + 2. * bow * t) * 0.75, rises = most(1. - 0.34 * square(e / 1.2), 0.1); D3 face = dway(dadd(dmul(out, -rises), d3(0., 0., far)));
        for (int k = 0; k < (tip ? 1 : 2); k++) {
            double s = tip ? 0. : k ? 1. : -1.;
            // Lit half as the ground it stands on is, so that a lawn has one tone, and half as the side that looks up. Away from that side it was
            // lit from behind up to where it bends over, a hard line across each blade, and seen from low down it was a mirror for the sky.
            PUSH(m, l->ways, small(dway(dadd(d3(0., 0., 0.6), dadd(dmul(face, 0.8), dmul(side, 0.35 * s))))));
            now[k] = skin_blown(m, &l->k, small(tip ? p : dadd(p, dmul(side, k ? w : -w))), wind);
        }
        if (i && tip) grove_tri(m, l, (uint32_t[]){last[1], last[0], now[0]}, (V2[]){uv2(u0, 1.f), uv2(u0, 0.f), uv2(u1, 0.5f)}, own);
        else if (i) { skin_quad(m, &l->k, (uint32_t[]){last[1], last[0], now[0], now[1]}, (V2[]){uv2(u0, 1.f), uv2(u0, 0.f), uv2(u1, 0.f), uv2(u1, 1.f)}); PUSH(m, l->own, own); PUSH(m, l->own, own); }
        memcpy(last, now, sizeof last);
    }
}

static Leaves grass(Mem *m, const RPlant *s, uint8_t level) {
    static const struct { double share, larger; size_t steps; } FEWER[4] = {{1., 1., 4}, {0.5, 1.7, 3}, {0.22, 2.8, 2}, {0.1, 4.5, 1}};
    Rolls d = rolls_new(s->seed, 0x6A); Leaves l = {0}; size_t lv = lower_n(level, 3); bool reed = IS(s->kind, "reed");
    for (uint32_t i = 0; i < s->n; i++) {
        // Thick in the middle, thin at the rim, each blade falling outward.
        double r = pow(NEXT(d), 0.62), a = FROM(d, 0., TAU64), h = s->high * FROM(d, 0.55, 1.) * (1. - 0.38 * r * r), face = a + FROM(d, -0.9, 0.9), b[5];
        for (int k = 0; k < 5; k++) b[k] = NEXT(d);
        if (b[4] > FEWER[lv].share) continue;
        plant_blade(m, &l, d3(cos(a) * r * s->wide / 2. * 0.62, sin(a) * r * s->wide / 2. * 0.62, 0.), face, 0.10 + 0.45 * r * b[0], h, s->high * (reed ? 0.016 : 0.026) * (0.7 + 0.6 * b[1]) * FEWER[lv].larger, reed ? 0.15 + 0.3 * b[2] : 0.25 + 0.75 * b[2], FEWER[lv].steps, (float)b[3]);
    }
    return l;
}

static Leaves fern(Mem *m, const RPlant *s, uint8_t level) {
    Rolls d = rolls_new(s->seed, 0xFE); Leaves l = {0}; size_t lv = lower_n(level, 3); enum { N = 25 };
    for (uint32_t i = 0; i < s->n; i++) {
        double t = ((double)i + 0.5) / (double)s->n, a = (double)i * 2.399963 + FROM(d, -0.35, 0.35), long_ = (s->high * 1.05 + s->wide * 0.32) * FROM(d, 0.62, 1.08) * (1. - 0.18 * t), old = 0.;
        // The young stand, the old lie down; now and then one has been trodden.
        if (NEXT(d) < 0.14) old = FROM(d, 0.35, 0.6);
        double rise = most(1.36 - 0.72 * t + FROM(d, -0.14, 0.14) - old, 0.16), falls = 0.62 + 0.46 * NEXT(d), phase = NEXT(d);
        grove_frond(m, &l, d3(0.012 * cos(a) * s->high, 0.012 * sin(a) * s->high, 0.), a, rise, long_, falls, (size_t[]){24, 13, 8, 5}[lv], 0.36, phase, (size_t[]){15, 6, 0, 0}[lv]);
    }
    // Those still rolled up, in the middle.
    size_t rolled = level < 2 ? many_of(NEXT(d) * 3.6) : 0;
    for (size_t q = 0; q < rolled; q++) {
        double a = FROM(d, 0., TAU64), high = s->high * FROM(d, 0.28, 0.6), r = s->high * FROM(d, 0.035, 0.055), lean = FROM(d, 0.05, 0.22); float own = (float)NEXT(d); D3 out = d3(cos(a), sin(a), 0.), side = d3(-sin(a), cos(a), 0.), p[N]; Bar f[N]; double rs[N]; Floats us = {0};
        for (int i = 0; i <= 6; i++) { double t = i / 6.; p[i] = dadd(dmul(out, 0.02 * s->high + high * lean * t * t), d3(0., 0., high * t)); }
        D3 top = dadd(p[6], dmul(out, r));
        for (int i = 1; i <= 18; i++) { double t = i / 18., e = PI64 - t * 2.1 * TAU64, w = r * (1. - 0.82 * t); p[6 + i] = dadd(top, dadd(dmul(out, cos(e) * w), d3(0., 0., sin(e) * w))); }
        for (int i = 0; i < N; i++) { D3 way = dway(dsub(p[i + 1 < N ? i + 1 : i], p[i ? i - 1 : 0])); f[i] = (Bar){p[i], side, dway(dcross(way, side))}; rs[i] = s->high * 0.011 * (i > 6 ? 1.25 - 0.55 * (i - 6) / 18. : 1.); PUSH(m, us, 0.5f + 0.001f * (float)i); }
        size_t was = l.k.tris.n;
        curve_bar(m, &l.k, f, rs, N, 5, us, 0.49f, false, false);
        for (int i = 0; i < N; i++) for (int k = 0; k < 5; k++) { double e = TAU64 * k / 5.; PUSH(m, l.k.wind, 0.25f * (float)i / (float)N); PUSH(m, l.ways, small(dway(dadd(dadd(dmul(f[i].x, cos(e)), dmul(f[i].y, sin(e))), d3(0., 0., 0.4))))); }
        floats_to(m, &l.own, l.own.n + (l.k.tris.n - was), own);
    }
    return l;
}

/// What ivy climbs, and the place on it nearest to one, with the way it faces there.
typedef struct { const RPlant *s; Bvh tree; double step; } Climbed;
typedef struct { D3 at, n; } Hold;
static bool nearest(const Climbed *c, D3 p, Hold *out) {
    Near e;
    if (!bvh_nearest(&c->tree, small(p), 3.40282347e38f, &e)) return false;
    const Tri3 *t = &AT(c->tree.tris, e.tri); D3 a = wide(t->p[0]);
    *out = (Hold){wide(e.at), dway(dcross(dsub(wide(t->p[1]), a), dsub(wide(t->p[2]), a)))};
    return true;
}
/// It holds on where a wall or a top is; under a thing it looks a little higher first.
static bool hold(const Climbed *c, D3 p, Hold *out) {
    Hold up;
    if (!nearest(c, p, out)) return false;
    if (out->n.c[2] < -0.6 && nearest(c, dadd(p, d3(0., 0., c->step * 1.5)), &up)) *out = up;
    return true;
}
static bool front(const Climbed *c, V3 lo, V3 hi, double x, double z, double *y) {
    Hit h;
    if (!bvh_ray(&c->tree, small(d3(x, (double)lo.c[1] - 1., z)), v3(0.f, 1.f, 0.f), hi.c[1] - lo.c[1] + 2.f, &h)) return false;
    *y = (double)lo.c[1] - 1. + (double)h.t;
    return true;
}
/// Where nobody said, it comes up the front of it (to -y) at a place that is wall as high as it goes, not in a doorway: by one side for choice.
static D3 foot_of(const Climbed *c, V3 lo, V3 hi) {
    double ground = least(most((double)lo.c[2], 0.), (double)hi.c[2]), up = most(least(c->s->high, (double)hi.c[2] - ground), c->step), best = 0.; D3 at = {{0., 0., 0.}};
    for (int i = 0; i < 15; i++) {
        double x = (double)lo.c[0] + (double)(hi.c[0] - lo.c[0]) * (0.06 + 0.88 * i / 14.), y[10], from, holds = 0.; bool is[10];
        for (int k = 0; k < 10; k++) is[k] = front(c, lo, hi, x, ground + up * (0.04 + 0.92 * k / 9.), &y[k]);
        from = is[0] ? y[0] : is[1] ? y[1] : (double)lo.c[1];
        // What stands before it hides it, and what steps back lets it go.
        for (int k = 0; k < 10; k++) if (is[k] && fabs(y[k] - from) < (double)(hi.c[1] - lo.c[1]) * 0.2 + c->step) holds += 1.;
        holds -= 1.5 * fabs(i / 14. - 0.2);
        if (!i || !before64(holds, best)) { best = holds; at = d3(x, from, ground); }
    }
    return at;
}
/// A runner: where it starts, which way it goes, how far it has yet to go and how thick it is.
typedef struct { D3 at, dir; double left, r; } Runner;
LIST(Runner, Runners);
LIST(Hold, Holds);
static D3 flat(D3 v, D3 n) { return dway(dsub(v, dmul(n, ddot(v, n)))); }
/// Runners over a surface, which keep to it, turn where it turns and lean toward up; leaves all along them.
static void ivy(Mem *m, const RPlant *s, const Mesh *given, uint8_t level, unsigned threads, Skin *k, Leaves *l) {
    static const double FEWER[4][2] = {{1., 1.}, {0.45, 1.45}, {0.18, 2.2}, {0.07, 3.5}}, SIDES[8] = {1., -1., 0.8, -0.8, 0.5, -0.5, 0.2, -0.2};
    Rolls d = rolls_new(s->seed, 0x1F1); Mesh on = mesh_weld(m, given, 1e-6f, threads); Box3 box = {0}; double share = FEWER[lower_n(level, 3)][0], larger = FEWER[lower_n(level, 3)][1], high = s->high;
    on = mesh_triangulate(m, &on);
    Climbed c = {.s = s, .tree = bvh_new(m, mesh_tri3s(m, on.at, on.corners), threads)};
    if (!mesh_box(&on, &box)) box = (Box3){0};
    V3 lo = box.lo, hi = box.hi;
    c.step = most(high * 0.03, dlen(d3((double)(hi.c[0] - lo.c[0]), (double)(hi.c[1] - lo.c[1]), (double)(hi.c[2] - lo.c[2]))) * 1e-4);
    double step = c.step; D3 foot = s->at.is ? s->at.v : foot_of(&c, lo, hi), side = d3(1., 0., 0.); Hold h; Runners todo = {0};
    k->soft = true;
    if (nearest(&c, dadd(foot, d3(0., 0., step * 2.)), &h)) { D3 x = dcross(d3(0., 0., 1.), h.n); if (dlen(x) > 0.1) side = dway(x); }
    for (uint32_t i = 0; i < s->n; i++) {
        double x = ((double)i + 0.5) / (double)s->n - 0.5, up = step * FROM(d, 1.5, 3.), aside = x * 1.1 + FROM(d, -0.35, 0.35), left = high * FROM(d, 0.75, 1.2), r = high * FROM(d, 0.004, 0.0085);
        PUSH(m, todo, ((Runner){dadd(foot, dadd(dmul(side, x * s->wide * 0.6), d3(0., 0., up))), dway(dadd(dmul(side, aside), d3(0., 0., 1.))), left, r}));
    }
    for (int made = 1; todo.n && made <= 600; made++) {
        Runner q = todo.p[--todo.n]; double whole_ = q.left, left = q.left, kinks = FROM(d, 0., 100.); D3 p = q.at, dir = q.dir; Holds line = {0};
        while (left > 0. && hold(&c, p, &h)) {
            D3 n = h.n;
            PUSH(m, line, h);
            // Along the surface, up when it can, and never straight.
            double t = whole_ - left, wild = (double)noise_smooth(v3((float)(t / (high * 0.12)) + (float)kinks, 0.4f, 0.f), (uint32_t)s->seed, (Wrap){0});
            dir = flat(dadd(dadd(flat(dir, n), d3(0., 0., 0.10)), dmul(dcross(n, flat(dir, n)), wild * 0.55)), n);
            if (dlen(dir) < 0.5) break;
            p = dadd(dadd(h.at, dmul(dir, step)), dmul(n, step * 0.15));
            left -= step;
            // Off its end: it goes no farther than there is to hold.
            Hold next;
            if (!hold(&c, p, &next) || dlen(dsub(next.at, p)) > step * 2.) break;
            if (q.r > high * 0.0016 && left > whole_ * 0.15 && NEXT(d) < 0.17) {
                double to = NEXT(d) < 0.5 ? 1. : -1., turn = to * FROM(d, 0.5, 1.1), more = left * FROM(d, 0.45, 0.95);
                PUSH(m, todo, ((Runner){p, frame_turned(dir, n, turn), more, q.r * 0.72}));
            }
        }
        if (line.n < 3) continue;
        double many = (double)line.n;
        if (level < 2) {
            D3s pts = {0}; Reals rs = {0}; Bars own = {0}; Floats us = {0};
            for (size_t i = 0; i < line.n; i++) { double r = q.r * (1. - 0.75 * (double)i / many); PUSH(m, rs, r); PUSH(m, pts, dadd(line.p[i].at, dmul(line.p[i].n, r * 0.7))); }
            Frames f = curve_frames(m, pts, false, NULL);
            for (size_t i = 0; i < f.n; i++) { PUSH(m, own, ((Bar){f.p[i].at, f.p[i].x, f.p[i].y})); PUSH(m, us, (float)f.p[i].run); }
            if (f.n == pts.n) curve_bar(m, k, own.p, rs.p, f.n, level == 0 ? 5 : 3, us, 0.f, false, false);
        }
        for (size_t i = 0; i < line.n; i++) {
            D3 at = line.p[i].at, n = line.p[i].n; double young = (double)i / many, b[5];
            // Bushy in some places, close to the wall in others, thin at its young end.
            double bush = within(0.55 + 0.9 * noise3(at.c[0] / high * 5., (at.c[1] + at.c[2]) / high * 5., 0.7, (uint32_t)s->seed ^ 21), 0.1, 1.2);
            for (int j = 0; j < 8; j++) {
                double sd = SIDES[j];
                for (int x = 0; x < 5; x++) b[x] = NEXT(d);
                if (b[0] > (0.40 + 0.42 * bush) * (1. - 0.4 * young) || b[4] > share) continue;
                D3 along = i + 1 < line.n ? dway(dsub(line.p[i + 1].at, at)) : dir, out = dcross(n, along);
                // Hung from its stalk with its face out, tip down.
                Laid leaf = {.at = dadd(at, dadd(dmul(n, sqrt(high) * (0.012 + 0.075 * b[1] * bush)), dadd(dmul(out, sd * sqrt(high) * 0.05 * b[3]), dmul(along, high * 0.03 * b[2])))), .dir = dway(dadd(dadd(dmul(out, sd * (0.4 + 0.6 * b[2])), d3(0., 0., -0.75)), dmul(n, 0.18 + 0.3 * b[3]))), .lit = dway(dadd(n, d3(0., 0., 0.3))), .wind = uv2(0.05f, 0.3f), .own = (float)(0.05 + 0.45 * b[0] + 0.5 * young)};
                leaf.up = dway(dadd(n, dadd(d3(0., 0., 0.35), dmul(out, (b[2] - 0.5) * 0.7))));
                if (fabs(ddot(leaf.up, leaf.dir)) > 0.95) leaf.up = frame_upright(leaf.dir);
                double z = pow(high, 0.35) * 0.056 * (1.15 - 0.6 * young) * (0.45 + 1.1 * b[3] * b[3] + 0.35 * b[1]) * larger;
                if (level > 0) { grove_leaf(m, l, &leaf, d2(z, z * 0.92), 0.14, false, true); continue; }
                // On its stalk.
                D3 stalk = dsub(leaf.at, at), to = dway(stalk); double far = dlen(stalk);
                if (far > z * 0.05) { Laid stem = {.at = at, .dir = to, .up = fabs(ddot(to, leaf.up)) > 0.95 ? frame_upright(to) : leaf.up, .lit = leaf.lit, .wind = uv2(0.f, 0.05f), .own = leaf.own}; grove_leaf(m, l, &stem, d2(far * 1.02, z * 0.035), 0., false, true); }
                foliage_ivy(m, l, &leaf, d2(z, z), (double[]){0.45 * b[2] - 0.05, 0.55 * (b[1] - 0.4), 0.7 * (b[0] - 0.35)});
            }
        }
    }
}

/// The foot itself, drawn out toward each root.
typedef struct { const RPlant *s; double r0, turn; Reals own; } Foot;
static double foot_out(const Foot *q, double a, double z) {
    double t = z / q->r0, lobe = 0., n = (double)q->s->n;
    for (size_t i = 0; i < q->own.n; i++) { double b = q->turn + TAU64 * (double)i / n; lobe = most(lobe, pow(most(cos(a - b), 0.), n * 2.2) * q->own.p[i]); }
    return q->r0 * 0.5 * (1. + exp(-t * 2.6) * (0.25 + 0.9 * lobe) + 0.16 * lobe * exp(-t * 0.9) + 0.06 * noise3(cos(a) * 1.7, sin(a) * 1.7, t * 0.8, (uint32_t)q->s->seed ^ 5));
}
typedef struct { D3 at; double a, l, r; bool first; } Root;
LIST(Root, Roots);
/// Roots that run out from a foot over the ground, fork, dip in and come up; a stump's are round what was cut.
static Skin roots(Mem *m, const RPlant *s, uint8_t level) {
    static const double CUT_[] = {0., 0.12, 0.26, 0.45, 0.7, 1.}, MOUND[] = {0., 0.2, 0.45, 0.7, 0.9}; enum { N = 26 };
    // How thick the foot is: a stump is half as high again as wide.
    Rolls d = rolls_new(s->seed, 0x5007); Skin k = {.soft = true}; size_t lv = lower_n(level, 3); bool stump = IS(s->kind, "stump"); uint32_t seed = (uint32_t)s->seed;
    double r0 = stump ? s->high * 0.62 : s->high, few = (double[]){1., 0.7, 0.5, 0.35}[lv], top = stump ? s->high : r0 * 0.62; Foot q = {.s = s, .r0 = r0, .turn = FROM(d, 0., TAU64)};
    size_t seg = many_of(44. * few), rows = stump ? COUNT(CUT_) : COUNT(MOUND); V3Rows rings = {0}; Floats us = {0}, vs = {0}; Roots todo = {0};
    for (uint32_t i = 0; i < s->n; i++) PUSH(m, q.own, FROM(d, 0.8, 1.2));
    for (size_t i = 0; i < rows; i++) {
        double t = stump ? CUT_[i] : MOUND[i]; V3s ring = v3s_of(m, seg);
        // A saw goes through askew; without one it is a mound its tree stands on.
        for (size_t j = 0; j < seg; j++) { double a = TAU64 * (double)j / (double)seg, z = top * t * (stump ? 1. + 0.05 * cos(a - q.turn) : 1.), r = foot_out(&q, a, z) * (stump ? 1. : sqrt(most(1. - raised(t / 0.95, 3), 0.05))); ring.p[j] = small(d3(cos(a) * r, sin(a) * r, z)); }
        PUSH(m, rings, ring);
        PUSH(m, us, (float)(top * t));
    }
    for (size_t j = 0; j <= seg; j++) PUSH(m, vs, (float)(TAU64 * r0 * 0.6 * (double)j / (double)seg));
    if (stump) {
        V3s rim = LAST(rings); D2s flat_ = {0};
        skin_rings(m, &k, rings.p, rings.n, us, vs, false);
        for (size_t i = 0; i < rim.n; i++) PUSH(m, flat_, d2((double)rim.p[i].c[0], (double)rim.p[i].c[1]));
        k.soft = false;
        skin_cap(m, &k, rim, flat_, true);
        k.soft = true;
    } else {
        V3s tip = v3s_of(m, 1);
        tip.p[0] = small(d3(0., 0., top * 0.93));
        PUSH(m, rings, tip);
        PUSH(m, us, (float)top);
        skin_rings(m, &k, rings.p, rings.n, us, vs, false);
    }
    for (uint32_t i = 0; i < s->n; i++) { double a = q.turn + TAU64 * (double)i / (double)s->n, l = s->wide / 2. * FROM(d, 0.7, 1.1); PUSH(m, todo, ((Root){d3(cos(a) * r0 * 0.42, sin(a) * r0 * 0.42, r0 * 0.30), a, l, r0 * 0.24 * q.own.p[i], true})); }
    while (todo.n) {
        Root o = todo.p[--todo.n]; double a = o.a, l = o.l, r = o.r, wild = FROM(d, 0., 100.); D3s p = {0}; int last = 0;
        PUSH(m, p, o.at);
        for (int i = 0; i < N; i++) {
            double t = (double)(i + 1) / 26.; D3 at = p.p[i];
            a += noise3(t * 3.2 + wild, 0.3, 0., seed) * 0.30;
            // Down from the foot, then along: half out of the ground, wandering in and out of it.
            double own = r * pow(1. - t, 0.7), ground = own * 0.25 + own * 0.9 * noise3(t * 4. + wild, 0.9, 0., seed ^ 9) - r0 * 0.10 * raised(t, 3), z = o.first ? ground + (o.at.c[2] - ground) * pow(1. - least(t * 4., 1.), 1.6) : at.c[2] + (ground - at.c[2]) * 0.5;
            PUSH(m, p, d3(at.c[0] + cos(a) * l / 26., at.c[1] + sin(a) * l / 26., z));
            if (r > r0 * 0.07 && i >= 4 && i < 17 && i > last + 4 && NEXT(d) < 0.22) {
                double to = NEXT(d) < 0.5 ? 1. : -1., turn = a + to * FROM(d, 0.35, 0.65), more = l * (1. - t) * FROM(d, 0.8, 1.15);
                last = i;
                PUSH(m, todo, ((Root){p.p[i + 1], turn, more, own * 0.72, false}));
                a -= to * 0.14;
            }
        }
        Frames f = curve_frames(m, p, false, NULL); Bars own = {0}; Reals rad = {0}; Floats along = {0}; size_t every = (size_t[]){1, 2, 3, 5}[lv];
        if (f.n != p.n) continue;
        for (size_t i = 0; i < p.n; i++) {
            double t = (double)i / 26.;
            if (i % every && i != p.n - 1) continue;
            PUSH(m, own, ((Bar){f.p[i].at, f.p[i].x, f.p[i].y}));
            PUSH(m, rad, r * (pow(1. - t, 0.7) * (1. + 0.14 * noise3(t * 9. + wild, 0.1, 0., 7)) + 0.03));
            PUSH(m, along, (float)f.p[i].run);
        }
        curve_bar(m, &k, own.p, rad.p, own.n, many_of(most(round(12. * few * (0.5 + 0.5 * least(r / r0 / 0.24, 1.))), 3.)), along, 0.f, true, false);
    }
    return k;
}

/// The head of a mushroom: rings out by r and up by z, waved at the rim.
typedef struct { D3 top, tilt, x, y; double h, cap; uint32_t seed; size_t seg; } Head;
static D3 head_at(const Head *q, double a, double r, double z) { return dadd(q->top, dadd(dmul(q->tilt, z * q->h), dadd(dmul(q->x, cos(a) * r * q->cap), dmul(q->y, sin(a) * r * q->cap)))); }
static V3s head_ring(Mem *m, const Head *q, double r, double z, double wave) {
    V3s o = v3s_of(m, q->seg);
    for (size_t j = 0; j < q->seg; j++) { double a = TAU64 * (double)j / (double)q->seg, w = 1. + wave * noise3(cos(a) * 1.4, sin(a) * 1.4, 0.5, q->seed); o.p[j] = small(dadd(q->top, dadd(dmul(q->tilt, z * q->h), dadd(dmul(q->x, cos(a) * r * q->cap * w), dmul(q->y, sin(a) * r * q->cap * w))))); }
    return o;
}
/// Mushrooms in a troop: their caps (0), and their stems with the gills (1).
static Skin mushroom(Mem *m, const RPlant *s, uint8_t part, uint8_t level) {
    Rolls d = rolls_new(s->seed, 0x3003); Skin k = {.soft = true}; size_t seg = (size_t[]){28, 16, 10, 6}[lower_n(level, 3)];
    typedef struct { D3 at; double cap; } One;
    LIST(One, Ones);
    Ones stood = {0};
    for (uint32_t i = 0; i < s->n; i++) {
        double h = i ? s->high * FROM(d, 0.35, 0.8) : s->high * 1., cap = h * FROM(d, 0.36, 0.52), open = FROM(d, 0.55, 1.), squash = FROM(d, 0.9, 1.1); D3 foot = d3(0., 0., 0.);
        for (int t = 0; t < 40 && i; t++) {
            double r = s->wide / 2. * sqrt(NEXT(d)), a = FROM(d, 0., TAU64); bool free_ = true;
            foot = d3(r * cos(a), r * sin(a), 0.);
            for (size_t j = 0; j < stood.n && free_; j++) free_ = dlen(dsub(stood.p[j].at, foot)) > (stood.p[j].cap + cap) * 0.8;
            if (free_) break;
        }
        PUSH(m, stood, ((One){foot, cap}));
        // Leaning away from the middle of the troop, its head upright again.
        double a = FROM(d, 0., TAU64), lean = h * FROM(d, 0.05, 0.22), dome = 0.16 + 0.16 * open;
#define STEM(t) dadd(foot, d3(cos(a) * lean * sin((t) * PI64 / 2.), sin(a) * lean * sin((t) * PI64 / 2.), h * 0.86 * (t)))
        Head q = {.top = STEM(1.), .tilt = dway(d3(cos(a) * 0.18, sin(a) * 0.18, 1.)), .h = h, .cap = cap, .seed = (uint32_t)s->seed ^ (i * 31), .seg = seg}; V3Rows rings = {0}; Floats us = {0}, vs = {0};
        q.x = dway(dcross(d3(0., 1., 0.2), q.tilt));
        q.y = dcross(q.tilt, q.x);
        if (part == 0) {
            int n = level == 0 ? 7 : 4; V3s tip = v3s_of(m, 1);
            // Round its rim and a little under, and up over its dome.
            PUSH(m, rings, head_ring(m, &q, 0.86, -0.004, 0.12));
            PUSH(m, rings, head_ring(m, &q, 0.965, -0.016, 0.14));
            for (int j = n; j >= 1; j--) { double t = (double)j / n; PUSH(m, rings, head_ring(m, &q, sin(t * PI64 / 2.), dome * squash * pow(cos(t * PI64 / 2.), 0.8), 0.14 * t)); }
            tip.p[0] = small(dadd(q.top, dmul(q.tilt, h * dome * squash)));
            PUSH(m, rings, tip);
            for (size_t j = 0; j < rings.n; j++) PUSH(m, us, (float)j / (float)rings.n * (float)cap * 1.4f);
            for (size_t j = 0; j <= seg; j++) PUSH(m, vs, (float)(TAU64 * cap * 0.7 * (double)j / (double)seg));
            skin_rings(m, &k, rings.p, rings.n, us, vs, false);
            continue;
        }
        double r = cap * 0.20; size_t few = lower_n(seg, 16);
        for (int j = 0; j <= 7; j++) {
            double t = j / 7., by = r * (1.45 - 0.75 * least(t * 1.5, 1.) + 0.25 * raised(t, 6)); D3 c = STEM(t); V3s ring = v3s_of(m, few);
            for (size_t e = 0; e < few; e++) { double w = TAU64 * (double)e / (double)few; ring.p[e] = small(dadd(c, d3(cos(w) * by, sin(w) * by, j ? 0. : -h * 0.03))); }
            PUSH(m, rings, ring);
            PUSH(m, us, (float)(h * j / 7.));
        }
        for (size_t j = 0; j <= few; j++) PUSH(m, vs, (float)(TAU64 * r * (double)j / (double)few));
        skin_rings(m, &k, rings.p, rings.n, us, vs, false);
        // Gills: folds from the stem to the rim.
        int g = level == 0 ? 44 : level < 2 ? 20 : 0;
        for (int j = 0; j < g; j++) {
            const double at[3] = {TAU64 * j / g, TAU64 * (j + 0.5) / g, TAU64 * (j + 1.) / g}, P[6][2] = {{0.18, 0.03}, {0.18, -0.005}, {0.18, 0.03}, {0.90, 0.004}, {0.90, -0.022}, {0.90, 0.004}}; uint32_t v[6];
            for (int e = 0; e < 6; e++) v[e] = skin_point(m, &k, small(head_at(&q, at[e % 3], P[e][0], P[e][1])));
            float w = (float)(TAU64 * cap * 0.5 / g / 2.), u = (float)(cap * 0.72);
            for (uint32_t e = 0; e < 2; e++) { float y = (float)j * w * 2.f; if (e) y += w; skin_quad(m, &k, (uint32_t[]){v[e], v[e + 1], v[e + 4], v[e + 3]}, (V2[]){uv2(0.f, y), uv2(0.f, y + w), uv2(u, y + w), uv2(u, y)}); }
        }
    }
    return k;
}

/// Six-sided crystals out of one root, the largest near upright.
static Skin crystal(Mem *m, const RPlant *s, uint8_t level) {
    Rolls d = rolls_new(s->seed, 0xC5); Skin k = {.hard = true};
    for (uint32_t i = 0; i < s->n; i++) {
        double f = (double)i / (double)s->n, l = s->high * 1.;
        if (i) { l = FROM(d, 0.25, 0.85) * (1. - 0.45 * f); l = s->high * l; }
        double r = l * FROM(d, 0.09, 0.15), a = (double)i * 2.399963 + FROM(d, -0.4, 0.4), e = 0.06, sides[6], ends[6];
        if (i) e = 0.25 + 0.85 * sqrt(f) + FROM(d, -0.12, 0.12);
        D3 dir = d3(cos(a) * sin(e), sin(a) * sin(e), cos(e)), foot = d3(cos(a) * s->wide / 2. * 0.45 * sqrt(f), sin(a) * s->wide / 2. * 0.45 * sqrt(f), 0.);
        if (level > 1 && l < s->high * 0.4) continue;
        D3 y = frame_upright(dir), x = dcross(dir, y); double turn = FROM(d, 0., TAU64);
        // No two of its sides are alike, and its point sits off its middle.
        for (int j = 0; j < 6; j++) sides[j] = FROM(d, 0.82, 1.12);
        double px = r * FROM(d, -0.3, 0.3), py = r * FROM(d, -0.3, 0.3); D3 point = dadd(foot, dadd(dmul(dir, l), dadd(dmul(x, px), dmul(y, py))));
        for (int j = 0; j < 6; j++) ends[j] = FROM(d, 0.70, 0.80);
        static const double RING[3][2] = {{-0.12, 0.8}, {0.25, 0.97}, {0., 1.}}; V3s rings[4] = {v3s_of(m, 6), v3s_of(m, 6), v3s_of(m, 6), v3s_of(m, 1)}; D2s flat_ = {0}; Floats vs = {0};
        for (int q = 0; q < 3; q++) for (int j = 0; j < 6; j++) { double w = turn + TAU64 * j / 6., up = q == 2 ? l * ends[j] : l * RING[q][0]; rings[q].p[j] = small(dadd(foot, dadd(dmul(dir, up), dadd(dmul(x, cos(w) * r * RING[q][1] * sides[j]), dmul(y, sin(w) * r * RING[q][1] * sides[j]))))); }
        rings[3].p[0] = small(point);
        for (int j = 0; j <= 6; j++) PUSH(m, vs, (float)(j * r));
        skin_rings(m, &k, rings, 4, (Floats){(float[]){0.f, (float)(l * 0.37), (float)(l * 0.87), (float)(l * 1.12)}, 4, 0}, vs, false);
        for (int j = 0; j < 6; j++) { double w = turn + TAU64 * j / 6.; PUSH(m, flat_, d2(cos(w) * sides[j] * r, sin(w) * sides[j] * r)); }
        skin_cap(m, &k, rings[0], flat_, false);
    }
    return k;
}

Mesh plant_mesh(Mem *m, const RPlant *s, uint8_t part, uint8_t level, const WorldNeeds *needs, Why *why) {
    Text kind = s->kind; Skin k = {0}; Leaves l = {0}; bool leaves = true; Mesh o;
    if (IS(kind, "grass") || IS(kind, "reed")) l = grass(m, s, level);
    else if (IS(kind, "fern")) l = fern(m, s, level);
    else if (IS(kind, "ivy")) {
        Mesh on;
        if (!s->on) { *why = "ivy needs something to climb"; return (Mesh){0}; }
        if ((*why = needs->thinned(needs->of, m, s->on, 60000, &on))) return (Mesh){0};
        ivy(m, s, &on, level, needs->threads, &k, &l);
        leaves = part != 0 || !k.tris.n;
    }
    else if (bed_is(kind)) leaves = true;
    else if (IS(kind, "meadow")) l = meadow_leaves(m, s, part, level);
    else {
        leaves = false;
        k = IS(kind, "roots") || IS(kind, "stump") ? roots(m, s, level) : IS(kind, "mushroom") ? mushroom(m, s, part, level) : crystal(m, s, level);
    }
    if (bed_is(kind)) o = bed_mesh(m, s, part, level);
    else o = leaves ? grove_leaves_mesh(m, &l) : skin_mesh(m, &k);
    if (!faces_of(&o)) *why = wild_why(m, "the %.*s came to nothing; make it larger", WHY_TEXT(kind));
    return o;
}
