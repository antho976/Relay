// A small spaceship for one: a body of plates with gaps between them, a cockpit under a canopy that lifts, wings and
// fins with their moving edges, two engines whose nozzles turn, legs to stand on that fold.
// The C of src/vehicle/space.rs.
#include <float.h>
#include "vehicle/parts.h"

typedef struct { double a; double b; double c; double d; double e; } Tup1;
LIST(Tup1, Tup1s);
typedef struct { const char *a; D2 b; double c; } Tup2;
typedef struct { const char *a; double b; double c; } Tup3;
typedef struct { const char *a; double b; } Tup4;
static const char *door_of(Mem *mem, const char *n) {
    size_t l = strlen(n), k = l;
    while (k >= 2 && !strncmp(n + k - 2, "_l", 2)) k -= 2;
    return craft_name(mem, "%.*s_door%s", (int)k, n, k < l ? "_l" : "");
}
/// The same at every making: a number from 0 to 1 for a place.
static double dice(size_t a, size_t b, size_t c) {
    uint64_t h = (((uint64_t)a * 0x9E3779B97F4A7C15u) ^ ((uint64_t)b * 0xC2B2AE3D27D4EB4Fu)) ^ ((uint64_t)c * 0x165667B19E3779F9u);
    h ^= h >> 31;
    h = h * 0x9FB21C651E98DF25u;
    h ^= h >> 28;
    return (double)(h >> 11) / (double)((uint64_t)1 << 53);
}

typedef struct { Wrap w; } Body;
static Body body_new(Mem *mem) {
    // (y, half its breadth, top, bottom, how square)
    Tup1s l = KEPT(mem, Tup1s, {-6.35, 0.02, 1.70, 1.66, 2.}, {-6.15, 0.10, 1.77, 1.60, 2.}, {-5.6, 0.27, 1.90, 1.49, 2.2},
        {-4.6, 0.52, 2.08, 1.35, 2.4}, {-3.4, 0.75, 2.26, 1.24, 2.7}, {-2.1, 0.92, 2.42, 1.17, 3.0}, {-0.6, 1.04, 2.58, 1.14, 3.2},
        {0.9, 1.08, 2.62, 1.14, 3.2}, {2.4, 1.02, 2.54, 1.20, 3.2}, {3.7, 0.88, 2.38, 1.32, 3.}, {4.6, 0.72, 2.22, 1.46, 3.},
        {4.9, 0.66, 2.17, 1.51, 3.});
    Rings rows = {0};
    EACH(Tup1, l2, l) {
        double y = l2.a, w = l2.b, zt = l2.c, zb = l2.d, n = l2.e, zm = mix(zb, zt, 0.40);
        D3s ring = {0};
        for (size_t i = 0; i <= 14; i++) {
            double a = PI * (double)i / 14., s = most(sin(a), 0.), c = cos(a), e = 2. / n;
            double z = c >= 0. ? zm + (zt - zm) * pow(c, e) : zm - (zm - zb) * pow(-c, e);
            PUSH(mem, ring, d3(i == 0 || i == 14 ? 0. : w * pow(s, e), y, z));
        }
        PUSH(mem, rows, ring);
    }
    return (Body){.w = wrap_new(mem, lattice_new(mem, rows, true, true), 7., 6.)};
}
static D3 body_at(const Body *k, D2 q) {
    double l = wrap_long(&k->w);
    D2 q2 = q.c[0] < 0. ? d2(-q.c[0], -1.) : q.c[0] > l ? d2(2. * l - q.c[0], -1.) : d2(q.c[0], 1.);
    double u = q2.c[0], k2 = q2.c[1];
    D3 p = wrap_at(&k->w, d2(u, q.c[1]));
    return d3(p.c[0] * k2, p.c[1], p.c[2]);
}
/// How far along it a place `y` is.
static double body_v(const Body *k, double y) {
    double a = 0., b = wrap_high(&k->w);
    for (size_t i = 0; i < 40; i++) {
        double m = (a + b) / 2.;
        if (wrap_at(&k->w, d2(wrap_long(&k->w) * 0.5, m)).c[1] < y) { a = m; } else { b = m; }
    }
    return (a + b) / 2.;
}

/// Plates over a surface between lines of it, some joined to the next, each of its own stuff; `keep` says where none is.
static void plates(Craft *b, const char *bone, Surf s, Reals us, Reals vs, Choice stuff, Lay l, size_t seed) {
    Mem *mem = b->mem;
    for (size_t i = 0; i < us.n - 1; i++) {
        size_t j = 0;
        while (j < vs.n - 1) {
            Stuff m = stuff.f(stuff.of, i, j);
            if (m == NO_STUFF) { j += 1; continue; }
            size_t e = j + 1;
            if (e < vs.n - 1 && dice(seed, i, j) > 0.62 && stuff.f(stuff.of, i, e) == m) e += 1;
            double u0 = AT(us, i), u1 = AT(us, i + 1), v0 = AT(vs, j), v1 = AT(vs, e);
            // Lines are not all in step: one side of a plate is notched now and then.
            D2s o = drawn_boxed(mem, u0, v0, u1, v1, 0.02);
            double w = u1 - u0, h = v1 - v0, d = dice(seed + 7, i, j);
            if (w > 0.32 && h > 0.40 && d < 0.42) {
                // A lid in it with its screws, or a vent.
                double cx = mix(u0, u1, 0.36 + 0.28 * dice(seed + 1, i, j)), cy = mix(v0, v1, 0.36 + 0.28 * dice(seed + 2, i, j));
                double a = least(w * 0.20, 0.13), c = least(h * 0.22, 0.16);
                D2s lid = drawn_boxed(mem, cx - a, cy - c, cx + a, cy + c, 0.025);
                shell_panel(craft_on(b, bone, m), s, o, THE(Outlines, lid), l);
                if (d < 0.22) {
                    shell_panel(craft_on(b, bone, m), s, lid, (Outlines){0}, (Lay){.step = l.step * 0.7, .gap = l.gap, .r = l.r, .deep = l.deep,
                        .out = l.out, .back = l.back, .flip = l.flip});
                    FOR(D2, q, {{-1., -1.}}, {{1., -1.}}, {{1., 1.}}, {{-1., 1.}}) {
                        double x = q.c[0], y = q.c[1];
                        D2 q2 = d2(cx + x * (a - 0.028), cy + y * (c - 0.028));
                        double k = l.flip ? -1. : 1.;
                        D3 n = dmul(surf_way(s, q2), k);
                        shell_stud(craft_on(b, bone, STEEL), dmad(surf_at(s, q2), n, -0.0015), n, 0.0075, 8);
                    }
                } else {
                    double k = l.flip ? -1. : 1.;
                    shell_panel(craft_on(b, bone, TRIM), s, lid, (Outlines){0}, (Lay){.step = l.step, .out = -0.03, .back = l.back, .flip = l.flip});
                    size_t i2 = place(c * 2. / 0.045), n = i2 > 3 ? i2 : 3;
                    for (size_t t = 0; t < n; t++) {
                        D2 q = d2(cx, cy - c + 2. * c * ((double)t + 0.5) / (double)n);
                        D3 w2 = dmul(surf_way(s, q), k), x = dunit(dsub(surf_at(s, d2(cx + 0.02, q.c[1])), surf_at(s, d2(cx - 0.02, q.c[1]))));
                        Stand f = stand_turn(stand_along(dmad(surf_at(s, q), w2, -0.008), w2, x), 0, 32.);
                        shell_block(craft_on(b, bone, m), f, d3(-a + 0.003, -0.016, -0.003), d3(a - 0.003, 0.016, 0.003), 0.001);
                    }
                }
            } else {
                shell_panel(craft_on(b, bone, m), s, o, (Outlines){0}, l);
            }
            j = e;
        }
    }
}

/// A wing or a fin: its root's front and back, its tip's front and back, half its thickness at both.
typedef struct { D3s r, t; D2 thick; } Foil;
static D3 foil_mid(const Foil *k, double u, double v) { return dlerp(dlerp(AT(k->r, 0), AT(k->t, 0), u), dlerp(AT(k->r, 1), AT(k->t, 1), u), v); }
static D3 foil_up(const Foil *k) { return dunit(dcross(dsub(foil_mid(k, 1., 0.5), foil_mid(k, 0., 0.5)), dsub(AT(k->r, 1), AT(k->r, 0)))); }
static D3 foil_at(const Foil *k, double u, double v, double side) {
    double k2 = pow(most(v, 0.), 0.55) * pow(most(1. - v, 0.), 0.85) / 0.4176 * 0.93 + 0.07 * ease(0., 0.05, v);
    return dmad(foil_mid(k, u, v), foil_up(k), side * mix(k->thick.c[0], k->thick.c[1], u) * k2);
}
static double foil_span(const Foil *k) { return dlen(dsub(foil_mid(k, 1., 0.5), foil_mid(k, 0., 0.5))); }
static double foil_chord(const Foil *k) { return dlen(dsub(foil_mid(k, 0.5, 1.), foil_mid(k, 0.5, 0.))); }

typedef struct { const Foil *f; double w; double h; double side; } FoilS;
static D3 foil_s(const void *of, D2 q) { const FoilS *me = of; return foil_at(me->f, q.c[0] / me->w, q.c[1] / me->h, me->side); }

typedef struct { size_t stripe; } FoilFn;
static Stuff foil_fn(const void *of, size_t i, size_t j) { const FoilFn *me = of; return i == me->stripe && j < 3 ? SECOND : PAINT; }

typedef struct { Mem *mem; size_t n; const Foil *f; } FoilCore;
static Rings foil_core(const FoilCore *me, double a, double e, double v0, double v1) {
    Rings rings = {0};
    for (size_t k = 0; k <= 1; k++) {
        double u = mix(a, e, (double)k);
        D3s r = {0};
        for (size_t i = 0; i <= me->n; i++) PUSH(me->mem, r, foil_at(me->f, u, mix(v0, v1, (double)i / (double)me->n), 0.86));
        for (size_t i2 = me->n + 1; i2-- > 0;) PUSH(me->mem, r, foil_at(me->f, u, mix(v0, v1, (double)i2 / (double)me->n), -0.86));
        TURNED_ROUND(r);
        PUSH(me->mem, rings, r);
    }
    return rings;
}

static Rings foil_turn(Rings r) { return r; }

typedef struct { size_t m; } FoilV;
static double foil_v(const FoilV *me, size_t i) { return 0.052 * power(1. - (double)i / (double)me->m, 2); }

/// It with its plates on both sides, and an edge at its back on a bone of its own between two shares of its length.
static void foil(Craft *b, const char *bone, const Foil *f, Reals cuts, Tup2 flap, size_t stripe, size_t seed) {
    Mem *mem = b->mem;
    double w = foil_span(f), h = foil_chord(f), back = 0.80;
    Lay l = craft_lay(b, 0.24);
    Lay l2 = (Lay){.step = l.step, .gap = 0.0035, .r = 0.004, .deep = 0.014, .out = l.out, .back = l.back, .flip = l.flip, .shut = true};
    Reals us = {0};
    EACH(double, c, cuts) PUSH(mem, us, c * w);
    FOR(double, side, 1., -1.) {
        FoilS s = {f, w, h, side};
        Lay l3 = (Lay){.step = l2.step, .gap = l2.gap, .r = l2.r, .deep = l2.deep, .out = l2.out, .back = l2.back, .flip = side < 0., .shut = true};
        Reals vs = {0};
        FOR(double, v, 0.055, 0.27, 0.52, back) PUSH(mem, vs, v * h);
        FoilFn of_ = {stripe};
        plates(b, bone, (Surf){foil_s, &s}, us, vs, (Choice){foil_fn, &of_}, l3, seed + (size_t)(side > 0.));
        // What does not move beside the flap: one sees behind it when that is up.
        Lay beside = l3;
        beside.shut = false;
        FOR(D2, q, {{0., flap.b.c[0]}}, {{flap.b.c[1], 1.}}) {
            double a = q.c[0], e = q.c[1];
            if (e - a > 0.02) {
                shell_panel(craft_on(b, bone, PAINT), (Surf){foil_s, &s}, drawn_boxed(mem, a * w, back * h, e * w, h * 0.995, 0.005), (Outlines){0}, beside);
            }
        }
        shell_panel(craft_on(b, flap.a, PAINT), (Surf){foil_s, &s}, drawn_boxed(mem, flap.b.c[0] * w, (back + 0.012) * h, flap.b.c[1] * w, h * 0.995,
            0.01), (Outlines){0}, (Lay){.step = l3.step, .gap = 0.006, .r = l3.r, .deep = l3.deep, .out = l3.out, .flip = l3.flip});
    }
    size_t n = craft_sides(b, 10, 1);
    FoilCore core = {mem, n, f};
    shell_loft(craft_on(b, bone, TRIM), foil_turn(foil_core(&core, 0.004, 0.996, 0.04, back)), true, true, true);
    shell_loft(craft_on(b, flap.a, TRIM), foil_turn(foil_core(&core, flap.b.c[0] + 0.006, flap.b.c[1] - 0.006, back + 0.015, 0.992)), true, true, true);
    // The front edge, of one piece.
    size_t m = craft_sides(b, 8, 1);
    Rings rings = {0};
    for (size_t k = 0; k <= 6; k++) {
        double u = (double)k / 6.;
        FoilV v = {m};
        D3s r = {0};
        for (size_t i = 0; i <= m; i++) PUSH(mem, r, foil_at(f, u, foil_v(&v, i), 1.));
        for (size_t i2 = m; i2-- > 0;) PUSH(mem, r, foil_at(f, u, foil_v(&v, i2), -1.));
        PUSH(mem, rings, r);
    }
    shell_loft(craft_on(b, bone, METAL), rings, true, true, true);
}

typedef struct { Body k; } SpaceshipS;
static D3 spaceship_s(const void *of, D2 q) { const SpaceshipS *me = of; return body_at(&me->k, q); }

static Stuff spaceship_stuff(size_t i, size_t j) {
    return j == 0 || (i == 3 && (j >= 2 && j < 7)) ? SECOND : j == 13 || (i == 4 && j % 5 == 2) ? METAL : PAINT;
}

static Stuff spaceship_fn(const void *of, size_t i, size_t j) { (void)of; return spaceship_stuff(i + 1, j); }

static Stuff spaceship_fn2(const void *of, size_t x, size_t j) {
    (void)of;
    (void)x;
    return j >= 3 && j < 7 ? NO_STUFF : j > 7 && j < 12 ? SECOND : spaceship_stuff(0, j);
}

static void cockpit(Craft *b, const Body *k, double cu, D2 v, double split);
static void spine(Craft *b, const Body *k);
static void engine(Craft *b);
static void leg(Craft *b, const char *n, D3 at, double out, const char *c);

void starship_whole(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "hull";
    craft_bone(b, c, "root", d3(0., 0., 1.85), d3(0., 0., 1.));
    Body k = body_new(mem);
    SpaceshipS s = {k};
    double long_ = wrap_long(&k.w);
    Lay l = craft_lay(b, 0.16);
    Lay l2 = (Lay){.step = l.step, .gap = 0.004, .r = 0.005, .deep = 0.022, .out = l.out, .flip = l.flip, .shut = true};
    // ---- the body's plates; the canopy's place is left open
    Reals us = {0};
    FOR(double, u, 0., 0.235, 0.46, 0.66, 0.83, 1.) PUSH(mem, us, u * long_);
    Reals vs = {0};
    FOR(double, y, -5.95, -5.25, -4.55, -3.85, -3.05, -2.25, -1.45, -0.75, 0.05, 0.85, 1.65, 2.45, 3.25, 4.05, 4.80) PUSH(mem, vs, body_v(&k, y));
    double cu = AT(us, 1), c0 = AT(vs, 3), c1 = AT(vs, 7);
    Craft *half = craft_half(b);
    plates(half, c, (Surf){spaceship_s, &s}, PART(us, 1, us.n), vs, (Choice){spaceship_fn, NULL}, l2, 11);
    // Nose thrusters: two small mouths let into a dark plate.
    FOR(D2, q, {{0.40, -4.95}}, {{0.40, -4.72}}) {
        double u2 = q.c[0], y2 = q.c[1];
        D2 q2 = d2(u2 * long_, body_v(&k, y2));
        D3 n = surf_way((Surf){spaceship_s, &s}, q2);
        gear_mouth(half, c, stand_along(dmad(spaceship_s(&s, q2), n, 0.012), n, d3(0., 1., 0.)), 0.055, 0.09);
    }
    // A step to climb by, hung from the rim.
    FOR(double, y2, -2.0, -1.72) {
        D2 q2 = d2(0.45 * long_, body_v(&k, y2));
        D3 n = surf_way((Surf){spaceship_s, &s}, q2);
        Stand f = stand_along(spaceship_s(&s, q2), n, d3(0., 1., 0.));
        shell_block(craft_on(half, c, TRIM), f, d3(-0.085, -0.035, 0.001), d3(0.085, 0.035, 0.004), 0.001);
        shell_tube(craft_on(half, c, STEEL), drawn_curve(mem, THE(D3s, stand_of(f, d3(-0.07, 0., 0.)), stand_of(f, d3(-0.065, 0., 0.035)),
            stand_of(f, d3(0.065, 0., 0.035)), stand_of(f, d3(0.07, 0., 0.))), 3), 0.008, 6);
    }
    craft_pair(b, half);
    // Those on the middle line, above and below.
    Reals mid = KEPT(mem, Reals, -AT(us, 1), AT(us, 1));
    plates(b, c, (Surf){spaceship_s, &s}, mid, vs, (Choice){spaceship_fn2, NULL}, l2, 31);
    D2s tip = {0};
    APPEND(mem, tip, THE(D2s, {{-long_, 0.004}}));
    APPEND(mem, tip, THE(D2s, {{long_, 0.004}}, {{long_, AT(vs, 0)}}, {{-long_, AT(vs, 0)}}));
    shell_panel(craft_on(b, c, METAL), (Surf){spaceship_s, &s}, tip, (Outlines){0}, (Lay){.step = l2.step, .gap = 0.002, .r = l2.r, .deep = l2.deep,
        .out = l2.out, .back = l2.back, .flip = l2.flip});
    shell_turned(craft_on(b, c, METAL), stand_along(spaceship_s(&s, d2(0., 0.002)), d3(0., -1., -0.02), d3(1., 0., 0.)),
        THE(D2s, {{0.030, -0.05}}, {{0.020, 0.10}}, {{0.010, 0.30}}, {{0.007, 0.62}}, {{0., 0.64}}), 10);
    // Dark under the plates, so that a gap reads as one.
    D2s hole = drawn_boxed(mem, -cu, c0, cu, c1, 0.02);
    D2s whole_ = KEPT(mem, D2s, {{-long_ + 0.0, AT(vs, 0) - 0.05}}, {{long_, AT(vs, 0) - 0.05}}, {{long_, AT(vs, 14)}}, {{-long_, AT(vs, 14)}});
    Lay l3 = craft_lay(b, 0.30);
    Lay under = (Lay){.step = l3.step, .out = -0.020, .back = l3.back, .flip = l3.flip};
    shell_panel(craft_on(b, c, TRIM), (Surf){spaceship_s, &s}, whole_, THE(Outlines, hole), under);
    cockpit(b, &k, cu, d2(c0, c1), AT(vs, 4));
    // ---- the back of the body: a dark wall with pipes
    D3s ring = {0};
    for (size_t i = 0; i < 40; i++) {
        // As far out as the dark sheet under the plates, and a little more, so that they meet.
        D2 q = d2(2. * long_ * (double)i / 40. - long_, AT(vs, 14) - 0.02);
        PUSH(mem, ring, dmad(spaceship_s(&s, q), surf_way((Surf){spaceship_s, &s}, q), -0.014));
    }
    D2s o = {0};
    EACH(D3, p, ring) PUSH(mem, o, d2(-p.c[0], p.c[2] - 1.84));
    double y3 = AT(ring, 0).c[1];
    Stand f = (Stand){d3(0., y3 - 0.06, 1.84), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)};
    shell_slab(craft_on(b, c, TRIM), f, o, -0.05, 0., 0.01);
    for (size_t i2 = 0; i2 < 3; i2++) {
        double z = -0.17 + 0.16 * (double)i2;
        shell_tube(craft_on(b, c, STEEL), drawn_curve(mem, THE(D3s, stand_of(f, d3(-0.42, z, 0.0)), stand_of(f, d3(-0.36, z, 0.06)),
            stand_of(f, d3(0.36, z, 0.06)), stand_of(f, d3(0.42, z, 0.0))), 4), 0.028, 8);
    }
    shell_turned(craft_on(b, c, METAL), stand_move(f, d3(0., 0.02, 0.)), THE(D2s, {{0.20, 0.}}, {{0.20, 0.09}}, {{0.17, 0.11}}, {{0.12, 0.06}}, {{0.,
        0.05}}), 20);
    // ---- the spine behind the canopy
    spine(b, &k);
    // ---- wings, fins, engines, legs
    Craft *half2 = craft_half(b);
    engine(half2);
    Foil w = (Foil){.r = KEPT(mem, D3s, {{1.98, -0.95, 1.88}}, {{1.98, 3.55, 1.88}}), .t = KEPT(mem, D3s, {{5.05, 2.55, 1.60}}, {{5.05, 3.95,
        1.60}}), .thick = d2(0.135, 0.040)};
    craft_bone(half2, "flap_l", c, foil_mid(&w, 0.45, 0.80), dunit(dsub(foil_mid(&w, 0.86, 0.80), foil_mid(&w, 0.08, 0.80))));
    foil(half2, c, &w, THE(Reals, 0., 0.22, 0.46, 0.72, 1.), (Tup2){"flap_l", d2(0.08, 0.84), 0.}, 2, 51);
    // The tip: a rod with a lamp, and a pod.
    D3 t = foil_mid(&w, 1.0, 0.5);
    Stand f2 = stand_along(d3(t.c[0] + 0.035, 1.9, t.c[2]), d3(0., 1., 0.), d3(1., 0., 0.));
    size_t n = craft_sides(half2, 18, 2);
    shell_turned(craft_on(half2, c, METAL), f2, THE(D2s, {{0., -0.72}}, {{0.012, -0.70}}, {{0.014, -0.10}}, {{0.050, 0.}}, {{0.082, 0.16}},
        {{0.085, 0.62}}, {{0.092, 0.63}}, {{0.092, 0.75}}, {{0.085, 0.76}}, {{0.085, 1.75}}, {{0.060, 2.05}}, {{0.045, 2.10}}), n);
    shell_turned(craft_on(half2, c, RED), stand_move(f2, d3(0.075, 0., 0.45)), THE(D2s, {{0.030, -0.09}}, {{0.034, -0.05}}, {{0.034, 0.05}}, {{0.030,
        0.09}}), 10);
    // A rail under it with something slung: a long tank.
    D3 p2 = foil_at(&w, 0.30, 0.42, -1.);
    shell_slab(craft_on(half2, c, TRIM), (Stand){p2, d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)},
        THE(D2s, {{-0.55, 0.03}}, {{-0.40, -0.20}}, {{0.55, -0.20}}, {{0.75, 0.03}}), -0.03, 0.03, 0.01);
    f2 = stand_along(d3(p2.c[0], p2.c[1] + 0.1, p2.c[2] - 0.34), d3(0., 1., 0.), d3(1., 0., 0.));
    n = craft_sides(half2, 22, 2);
    shell_turned(craft_on(half2, c, SECOND), f2, THE(D2s, {{0., -1.32}}, {{0.045, -1.27}}, {{0.105, -1.08}}, {{0.150, -0.80}}, {{0.162, -0.50}},
        {{0.162, 0.50}}, {{0.145, 0.85}}, {{0.085, 1.18}}, {{0.035, 1.30}}, {{0., 1.31}}), n);
    FOR(double, z, -0.52, 0.48) {
        shell_hoop(craft_on(half2, c, METAL), f2, THE(D2s, {{0.160, z}}, {{0.167, z + 0.004}}, {{0.167, z + 0.046}}, {{0.160, z + 0.05}}), n);
    }
    FOR(double, a, 45., 135., 225., 315.) {
        double a2 = radians(a), s2 = sin(a2), q2 = cos(a2);
        shell_slab(craft_on(half2, c, PAINT), (Stand){f2.o, f2.z, dadd(dmul(f2.x, q2), dmul(f2.y, s2)), dadd(dmul(f2.x, -s2), dmul(f2.y, q2))},
            THE(D2s, {{0.80, 0.10}}, {{1.22, 0.05}}, {{1.30, 0.24}}, {{1.10, 0.24}}), -0.006, 0.006, 0.002);
    }
    w = (Foil){.r = KEPT(mem, D3s, {{0.80, 2.35, 2.36}}, {{0.80, 4.70, 2.22}}), .t = KEPT(mem, D3s, {{1.62, 4.25, 4.02}}, {{1.62, 5.25, 4.02}}),
        .thick = d2(0.085, 0.028)};
    w = (Foil){.r = w.r, .t = w.t, .thick = w.thick};
    craft_bone(half2, "rudder_l", c, foil_mid(&w, 0.45, 0.80), dunit(dsub(foil_mid(&w, 0.86, 0.80), foil_mid(&w, 0.12, 0.80))));
    foil(half2, c, &w, THE(Reals, 0., 0.30, 0.58, 0.82, 1.), (Tup2){"rudder_l", d2(0.12, 0.86), 0.}, 2, 71);
    shell_swept(craft_on(half2, c, TRIM), THE(D3s, foil_mid(&w, 1.0, -0.02), foil_mid(&w, 1.0, 0.5), foil_mid(&w, 1.0, 1.03)),
        drawn_boxed(mem, -0.035, -0.03, 0.035, 0.05, 0.015), foil_up(&w), false);
    leg(half2, "gear_l", d3(1.55, 1.95, 1.42), 0.10, c);
    craft_pair(b, half2);
    leg(b, "gear_front", d3(0., -3.35, 1.34), 0.0, c);
    craft_point(b, "pilot", c, d3(0., -2.35, 1.75), d3(0., 0., 0.));
}

typedef struct { const Body *k; } CockpitS;
static D3 cockpit_s(const void *of, D2 q) { const CockpitS *me = of; return body_at(me->k, q); }

typedef struct { Mem *mem; const CockpitS *s; D2s o; size_t n; } CockpitRim;
static D3s cockpit_rim(const CockpitRim *me, double inn, double z) {
    D2s i = car_drawn_in(me->mem, (Surf){cockpit_s, me->s}, me->o, inn);
    D3s ring = {0};
    for (size_t j = 0; j < me->n; j++) PUSH(me->mem, ring, dadd(cockpit_s(me->s, AT(i, j)), d3(0., 0., z)));
    return ring;
}

typedef struct { D2 v; double cu; const CockpitS *s; } CockpitBulge;
static D3 cockpit_bulge(const void *of, D2 q) {
    const CockpitBulge *me = of;
    double t = within((q.c[1] - me->v.c[0]) / (me->v.c[1] - me->v.c[0]), 0., 1.), u = within(q.c[0] / me->cu, -1., 1.);
    double h = 0.56 * (pow(t, 0.80) * pow(1. - t, 0.62)) / 0.4135 * pow(most(1. - u * u, 0.), 0.60);
    D3 p = cockpit_s(me->s, q);
    return d3(p.c[0] * (1. + 0.10 * h * (1. - fabs(u))), p.c[1], p.c[2] + 0.026 + h);
}

typedef struct { double a; double z; double side; double inn; const CockpitS *s; double e; const CockpitBulge *bulge; } CockpitFoot;
static D3 cockpit_foot(const void *of, D2 at) {
    const CockpitFoot *me = of;
    double u = at.c[0], v = at.c[1], y = mix(me->a + 0.003, me->z - 0.003, (me->side > 0.) == (me->inn == 0.) ? u : 1. - u);
    D3 p = cockpit_s(me->s, d2(me->side * me->e, y)), q = cockpit_bulge(me->bulge, d2(me->side * me->e, y));
    D3 k = dlerp(d3(p.c[0], p.c[1], p.c[2] + 0.024), d3(q.c[0], q.c[1], q.c[2] - 0.004), v);
    return d3(k.c[0] - me->side * (0.004 + me->inn), k.c[1], k.c[2]);
}

static void cockpit(Craft *b, const Body *k, double cu, D2 v, double split) {
    Mem *mem = b->mem;
    const char *c = "hull";
    CockpitS s = {k};
    // The rim, and the tub that hangs from it.
    D2s o = drawn_boxed(mem, -cu, v.c[0], cu, v.c[1], 0.05);
    o = drawn_walked(mem, o, 0.12);
    size_t n = o.n;
    CockpitRim rim = {mem, &s, o, n};
    shell_loft(craft_on(b, c, SECOND), THE(Rings, cockpit_rim(&rim, 0.0, -0.010), cockpit_rim(&rim, 0.0, 0.022), cockpit_rim(&rim, 0.022, 0.026),
        cockpit_rim(&rim, 0.030, 0.020), cockpit_rim(&rim, 0.034, -0.05)), true, false, false);
    D3s top = cockpit_rim(&rim, 0.034, -0.05), floor_ = {0};
    EACH(D3, p, top) PUSH(mem, floor_, d3(p.c[0] * 0.86, mix(p.c[1], -2.35, 0.10), 1.42));
    shell_loft(craft_on(b, c, CABIN), THE(Rings, top, AGAIN(mem, floor_)), true, false, false);
    D2 y = d2(DBL_MAX, -DBL_MAX);
    EACH(D3, p2, floor_) y = d2(least(y.c[0], p2.c[1]), most(y.c[1], p2.c[1]));
    shell_block(craft_on(b, c, CABIN), HERE, d3(-0.52, y.c[0] - 0.02, 1.38), d3(0.52, y.c[1] + 0.02, 1.425), 0.);
    // A bubble over it: the screen before stays, what is behind lifts with its frame.
    CockpitBulge bulge = {v, cu, &s};
    double cut = split + 0.04;
    craft_bone(b, "canopy", c, d3(0., cockpit_s(&s, d2(0., v.c[1])).c[1] - 0.02, cockpit_s(&s, d2(0., v.c[1])).c[2] + 0.03), d3(1., 0., 0.));
    Lay l = craft_lay(b, 0.075);
    Lay fine = (Lay){.step = l.step, .gap = 0.002, .r = 0.004, .deep = 0.022, .out = l.out, .back = true, .flip = l.flip};
    Lay l2 = craft_lay(b, 0.075);
    Lay glass = (Lay){.step = l2.step, .r = 0.002, .deep = 0.004, .out = -0.007, .back = l2.back, .flip = l2.flip};
    double e = 0.975 * cu;
    FOR(Tup3, k2, {c, v.c[0] + 0.02, cut}, {"canopy", cut, v.c[1] - 0.02}) {
        const char *bone = k2.a;
        double a = k2.b, z = k2.c;
        D2s o2 = KEPT(mem, D2s, {{-e, a}}, {{e, a}}, {{e, z}}, {{-e, z}});
        double from = a;
        Outlines holes = (Outlines){0};
        Reals bars = (Reals){0};
        if (a == cut) PUSH(mem, bars, mix(cut, v.c[1], 0.56));
        PUSH(mem, bars, z);
        EACH(double, y2, bars) {
            PUSH(mem, holes, drawn_boxed(mem, -e + 0.05, from + (from == a ? 0.045 : 0.025), e - 0.05, y2 - (y2 == z ? 0.045 : 0.025), 0.05));
            from = y2;
        }
        shell_panel(craft_on(b, bone, SECOND), (Surf){cockpit_bulge, &bulge}, o2, holes, fine);
        // Its foot, down to the rim it shuts on.
        size_t n2 = craft_sides(b, 14, 4);
        FOR(double, side, -1., 1.) {
            FOR(double, inn, 0., 0.014) {
                CockpitFoot foot = {a, z, side, inn, &s, e, &bulge};
                shell_grid(craft_on(b, bone, SECOND), (Surf){cockpit_foot, &foot}, n2, 2, true);
            }
        }
        EACH(D2s, h, holes) {
            shell_panel(craft_on(b, bone, GLASS), (Surf){cockpit_bulge, &bulge}, car_drawn_in(mem, (Surf){cockpit_bulge, &bulge}, h, -0.012),
                (Outlines){0}, glass);
        }
    }
    FOR(double, y2, 0.25, 0.75) {
        FOR(double, x, -1., 1.) {
            D3 p3 = cockpit_bulge(&bulge, d2(x * e * 0.985, mix(cut, v.c[1], y2)));
            shell_block(craft_on(b, "canopy", STEEL), stand_at(dadd(p3, d3(0., 0., 0.005))), d3(-0.018, -0.05, -0.03), d3(0.018, 0.05, 0.012), 0.005);
        }
    }
    // ---- in it
    gear_seat(b, c, stand_turn(stand_at(d3(0., -2.12, 1.66)), 0, 8.), 0.74, true);
    shell_block(craft_on(b, c, CABIN), HERE, d3(-0.24, -2.34, 1.42), d3(0.24, -1.46, 1.58), 0.03);
    shell_block(craft_on(b, c, CABIN), stand_turn(stand_at(d3(0., -1.62, 1.98)), 0, 12.), d3(-0.24, -0.02, -0.55), d3(0.24, 0.08, 0.42), 0.03);
    FOR(double, x, -0.17, 0.17) shell_rod(craft_on(b, c, METAL), d3(x, -1.58, 1.5), d3(x, -1.50, 2.42), 0.018, 8);
    FOR(double, x2, -0.055, 0.055) {
        shell_swept(craft_on(b, c, SECOND), drawn_curve(mem, THE(D3s, {{x2 * 1.4, -1.73, 2.18}}, {{x2 * 1.9, -1.92, 2.06}}, {{x2 * 1.8, -2.00, 1.86}},
            {{x2, -2.05, 1.74}}), 4), drawn_boxed(mem, -0.018, -0.003, 0.018, 0.003, 0.001), d3(0., -1., 0.2), false);
    }
    D3 g = cockpit_s(&s, d2(0., mix(v.c[0], split, 0.55)));
    Stand desk = (Stand){d3(0., g.c[1] + 0.05, g.c[2] - 0.07), d3(-1., 0., 0.), dunit(d3(0., -0.42, 0.90)), dunit(d3(0., 0.90, 0.42))};
    shell_slab(craft_on(b, c, CABIN), desk, drawn_round(mem, THE(D3s, {{-0.40, -0.34, 0.05}}, {{0.40, -0.34, 0.05}}, {{0.36, 0.05, 0.08}},
        {{0.14, 0.11, 0.08}}, {{-0.14, 0.11, 0.08}}, {{-0.36, 0.05, 0.08}}), 3), -0.16, 0., 0.012);
    FOR(D4, k3, {{-0.215, -0.10, 0.105, 0.080}}, {{0.215, -0.10, 0.105, 0.080}}, {{0., -0.05, 0.085, 0.100}}, {{0., -0.24, 0.150, 0.055}}) {
        double x3 = k3.c[0], y3 = k3.c[1], w = k3.c[2], h = k3.c[3];
        shell_block(craft_on(b, c, TRIM), desk, d3(x3 - w - 0.01, y3 - h - 0.01, 0.), d3(x3 + w + 0.01, y3 + h + 0.01, 0.010), 0.004);
        gear_screen(b, c, (Stand){stand_of(desk, d3(x3, y3, 0.011)), d3(-1., 0., 0.), desk.y, desk.z}, w, h);
    }
    shell_slab(craft_on(b, c, GLASS), (Stand){dadd(stand_of(desk, d3(0., 0.18, -0.02)), d3(0., 0., 0.)), d3(-1., 0., 0.), dunit(d3(0., -0.55, 0.84)),
        dunit(d3(0., 0.84, 0.55))}, drawn_round(mem, THE(D3s, {{-0.10, -0.07, 0.02}}, {{0.10, -0.07, 0.02}}, {{0.10, 0.10, 0.02}},
        {{-0.10, 0.10, 0.02}}), 3), 0., 0.005, 0.);
    FOR(double, x3, -1., 1.) {
        shell_slab(craft_on(b, c, CABIN), (Stand){d3(x3 * 0.375, 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)},
            THE(D2s, {{-2.75, 1.42}}, {{-1.80, 1.42}}, {{-1.80, 1.80}}, {{-2.40, 1.80}}, {{-2.75, 1.86}}), -0.085, 0.085, 0.015);
        for (size_t i = 0; i < 5; i++) {
            double y3 = -2.52 + 0.12 * (double)i;
            Stuff m = PICK(Stuff, i, AMBER, GLOW, RED, GLOW, AMBER);
            shell_block(craft_on(b, c, m), stand_at(d3(x3 * 0.40, y3, 1.803)), d3(-0.018, -0.016, 0.), d3(0.018, 0.016, 0.010), 0.003);
            shell_rod(craft_on(b, c, METAL), d3(x3 * 0.345, y3, 1.80), d3(x3 * 0.345, y3 - 0.006, 1.826), 0.005, 6);
        }
    }
    FOR(Tup4, k4, {"stick", 0.34}, {"throttle", -0.34}) {
        const char *n2 = k4.a;
        double x4 = k4.b;
        D3 p3 = d3(x4, -2.30, 1.80);
        craft_bone(b, n2, c, p3, d3(1., 0., 0.));
        shell_rod(craft_on(b, n2, STEEL), p3, dadd(p3, d3(0., -0.01, 0.06)), 0.010, 8);
        shell_turned(craft_on(b, n2, TRIM), stand_along(dadd(p3, d3(0., -0.01, 0.05)), d3(0., -0.18, 1.), d3(1., 0., 0.)),
            THE(D2s, {{0.018, 0.}}, {{0.023, 0.02}}, {{0.019, 0.05}}, {{0.024, 0.09}}, {{0.026, 0.115}}, {{0.015, 0.128}}, {{0., 0.13}}), 12);
        shell_stud(craft_on(b, n2, RED), dadd(p3, d3(0., -0.050, 0.155)), d3(0., -0.9, 0.4), 0.008, 8);
    }
}

typedef struct { const Body *k; } SpineZ;
static double spine_z(const SpineZ *me, double y) { return body_at(me->k, d2(0., body_v(me->k, y))).c[2]; }

static double spine_l(double y) { return ease(-0.72, 0.1, y) * ease(4.3, 2.6, y); }

typedef struct { const SpineZ *z; } SpineTop;
static double spine_top(const SpineTop *me, double y) { return spine_z(me->z, y) + 0.03 + 0.15 * spine_l(y); }

/// A raised back with vents, pipes, an antenna.
static void spine(Craft *b, const Body *k) {
    Mem *mem = b->mem;
    const char *c = "hull";
    SpineZ z = {k};
    size_t m = 10;
    Rings rings = {0};
    for (size_t i = 0; i <= m; i++) {
        double y = mix(-0.70, 4.25, (double)i / (double)m), h = 0.03 + 0.15 * spine_l(y), w = 0.19 + 0.05 * spine_l(y);
        D3s ring = {0};
        FOR(D2, q, {{-w, h * 0.7}}, {{-w * 0.7, h}}, {{w * 0.7, h}}, {{w, h * 0.7}}, {{w + 0.05, -0.06}}, {{-w - 0.05, -0.06}}) {
            PUSH(mem, ring, d3(q.c[0], y, spine_z(&z, y) + q.c[1]));
        }
        PUSH(mem, rings, ring);
    }
    shell_loft(craft_on(b, c, PAINT), rings, true, true, true);
    SpineTop top = {&z};
    for (size_t j = 0; j < 3; j++) {
        double y = 0.25 + 0.85 * (double)j;
        shell_block(craft_on(b, c, TRIM), stand_at(d3(0., y, spine_top(&top, y))), d3(-0.125, -0.26, -0.01), d3(0.125, 0.26, 0.006), 0.003);
        for (size_t i2 = 0; i2 < 6; i2++) {
            double yy = y - 0.20 + 0.08 * (double)i2;
            shell_block(craft_on(b, c, METAL), stand_turn(stand_at(d3(0., yy, spine_top(&top, yy) + 0.012)), 0, -35.), d3(-0.115, -0.026, -0.003),
                d3(0.115, 0.026, 0.004), 0.0015);
        }
    }
    FOR(double, x, -1., 1.) {
        FOR(D2, q, {{0.285, 0.020}}, {{0.335, 0.014}}) {
            double o = q.c[0], r = q.c[1];
            D3s line = {0};
            for (size_t i2 = 0; i2 <= 16; i2++) {
                double y = mix(-0.25, 3.7, (double)i2 / 16.);
                D3 p = body_at(k, d2(x * (o + 0.02 * most(sin(y * 1.7), 0.)), body_v(k, y)));
                PUSH(mem, line, dadd(p, d3(0., 0., r * 0.9)));
            }
            shell_tube(craft_on(b, c, STEEL), line, r, 8);
        }
        for (size_t i2 = 0; i2 < 5; i2++) {
            double y = 0.1 + 0.8 * (double)i2;
            D3 p = body_at(k, d2(x * 0.31, body_v(k, y)));
            shell_block(craft_on(b, c, METAL), stand_at(p), d3(-0.065, -0.022, -0.01), d3(0.065, 0.022, 0.044), 0.006);
        }
    }
    double y = 3.05;
    shell_slab(craft_on(b, c, TRIM), (Stand){d3(0., y, spine_top(&top, y)), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)},
        THE(D2s, {{-0.10, -0.02}}, {{0.24, -0.02}}, {{0.27, 0.36}}, {{0.19, 0.36}}), -0.012, 0.012, 0.004);
    shell_turned(craft_on(b, c, RED), stand_at(d3(0., -0.35, spine_top(&top, -0.35) - 0.01)),
        THE(D2s, {{0.04, 0.}}, {{0.042, 0.02}}, {{0.03, 0.045}}, {{0., 0.055}}), 14);
}

typedef struct { D3 o2; D3 d; D3 t; } EngineQ;
static D3 engine_q(const EngineQ *me, double r, double w, double z) { return dadd(dmad(dmad(me->o2, me->d, r), me->t, w), d3(0., z, 0.)); }

typedef struct { Stand f; double a2; } EngineQ2;
static D3 engine_q2(const EngineQ2 *me, double y, double o) {
    D3 d = dadd(dmul(me->f.x, cos(me->a2)), dmul(me->f.y, sin(me->a2)));
    return dmad(stand_of(me->f, d3(0., 0., y)), d, o);
}

typedef struct { Stand g; } EngineQ3;
static D3 engine_q3(const EngineQ3 *me, double a, double r, double z) { return stand_of(me->g, d3(r * cos(a), r * sin(a), z)); }

/// An engine on the left: a round mouth with its fan, a long case in rings, a nozzle of leaves with fire in it.
static void engine(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "hull";
    Stand f = stand_along(d3(1.55, 1.9, 1.86), d3(0., 1., 0.), d3(1., 0., 0.));
    size_t n = craft_sides(b, 40, 8);
    Shell *case_ = craft_on(b, c, PAINT);
    // Case: rings of it with grooves between, begun at the lip.
    shell_hoop(case_, f, THE(D2s, {{0.445, -2.12}}, {{0.460, -2.28}}, {{0.495, -2.335}}, {{0.530, -2.31}}, {{0.555, -2.20}}, {{0.580, -1.78}}), n);
    shell_hoop(case_, f, THE(D2s, {{0.570, -1.775}}, {{0.583, -1.765}}, {{0.600, -0.72}}, {{0.590, -0.71}}), n);
    shell_hoop(craft_on(b, c, SECOND), f, THE(D2s, {{0.590, -0.70}}, {{0.604, -0.69}}, {{0.605, -0.42}}, {{0.592, -0.41}}), n);
    shell_hoop(craft_on(b, c, PAINT), f, THE(D2s, {{0.590, -0.40}}, {{0.604, -0.39}}, {{0.590, 0.90}}, {{0.578, 0.91}}), n);
    shell_hoop(craft_on(b, c, METAL), f, THE(D2s, {{0.575, 0.92}}, {{0.588, 0.93}}, {{0.560, 1.62}}, {{0.548, 1.63}}), n);
    shell_hoop(craft_on(b, c, TRIM), f, THE(D2s, {{0.565, -1.9}}, {{0.572, -1.7}}, {{0.588, -0.7}}, {{0.588, -0.4}}, {{0.574, 0.95}}, {{0.535, 1.66}},
        {{0.50, 1.74}}), n);
    // Its mouth: hollow, a cone and blades far in.
    D2s o = {0};
    FOR(D2, q, {{0.446, -2.13}}, {{0.435, -1.9}}, {{0.42, -1.45}}) PUSH(mem, o, q);
    shell_hoop(craft_on(b, c, TRIM), f, o, n);
    shell_turned(craft_on(b, c, METAL), f, THE(D2s, {{0., -2.02}}, {{0.05, -1.96}}, {{0.115, -1.78}}, {{0.14, -1.60}}, {{0.14, -1.45}}), 20);
    shell_turned(craft_on(b, c, TRIM), (Stand){f.o, dmul(f.x, -1.), f.y, dmul(f.z, -1.)}, THE(D2s, {{0.43, 1.44}}, {{0.43, 1.45}}, {{0., 1.455}}), n);
    for (size_t i = 0; i < 18; i++) {
        double a = TAU * (double)i / 18.;
        D3 d = dadd(dmul(f.x, cos(a)), dmul(f.y, sin(a))), t = dcross(f.z, d), o2 = stand_of(f, d3(0., 0., -1.66));
        EngineQ q2 = {o2, d, t};
        Rings rings = {0};
        FOR(D3, p, {{0.13, 0.030, 0.05}}, {{0.425, 0.062, 0.035}}) {
            double r = p.c[0], w = p.c[1], z = p.c[2];
            PUSH(mem, rings, KEPT(mem, D3s, engine_q(&q2, r, -w, -z), engine_q(&q2, r, -w + 0.006, -z - 0.002), engine_q(&q2, r, w, z),
                engine_q(&q2, r, w - 0.006, z + 0.002)));
        }
        shell_loft(craft_on(b, c, STEEL), rings, true, false, false);
    }
    // Boxes, pipes and bands on it, outboard and below.
    FOR(Tup1, k, {205., -1.2, 0.13, 0.30, 0.05}, {232., -0.05, 0.10, 0.42, 0.045}, {150., 0.35, 0.12, 0.26, 0.05}, {178., -1.25, 0.05, 0.36, 0.03},
        {258., -1.15, 0.12, 0.34, 0.04}) {
        double a = k.a, y = k.b, w = k.c, h = k.d, t = k.e, a2 = radians(180. - a);
        D3 d = dadd(dmul(f.x, cos(a2)), dmul(f.y, sin(a2)));
        Stand g = stand_along(dmad(stand_of(f, d3(0., 0., y)), d, 0.585), d, dcross(f.z, d));
        shell_block(craft_on(b, c, METAL), g, d3(-w, -h, -0.03), d3(w, h, t), 0.016);
        shell_block(craft_on(b, c, TRIM), g, d3(-w * 0.6, -h * 0.75, t - 0.002), d3(w * 0.6, -h * 0.1, t + 0.008), 0.003);
        FOR(D2, q2, {{-1., -1.}}, {{1., -1.}}, {{1., 1.}}, {{-1., 1.}}) {
            double x = q2.c[0], y2 = q2.c[1];
            shell_stud(craft_on(b, c, STEEL), stand_of(g, d3(x * (w - 0.025), y2 * (h - 0.03), t)), g.z, 0.008, 6);
        }
    }
    FOR(D2, q2, {{118., 0.020}}, {{108., 0.014}}, {{246., 0.018}}) {
        double a = q2.c[0], r = q2.c[1], a2 = radians(a);
        EngineQ2 q3 = {f, a2};
        shell_tube(craft_on(b, c, STEEL), drawn_curve(mem, THE(D3s, engine_q2(&q3, -1.65, 0.57), engine_q2(&q3, -1.55, 0.605 + r),
            engine_q2(&q3, 0.8, 0.600 + r), engine_q2(&q3, 0.95, 0.56)), 5), r, 8);
    }
    // What ties it to the body and carries the wing.
    shell_block(craft_on(b, c, PAINT), stand_at(d3(1.0, 1.25, 1.86)), d3(-0.32, -1.55, -0.17), d3(0.20, 1.75, 0.17), 0.06);
    shell_block(craft_on(b, c, PAINT), stand_at(d3(2.02, 1.35, 1.88)), d3(-0.14, -2.0, -0.115), d3(0.06, 2.0, 0.115), 0.05);
    // ---- the nozzle
    const char *p = "nozzle_l";
    D3 at = stand_of(f, d3(0., 0., 1.66));
    craft_bone(b, p, c, at, d3(1., 0., 0.));
    Stand g = (Stand){at, f.x, f.y, f.z};
    shell_hoop(craft_on(b, p, STEEL), g, THE(D2s, {{0.50, -0.04}}, {{0.545, -0.03}}, {{0.548, 0.05}}, {{0.51, 0.07}}), n);
    size_t leaves = 16;
    for (size_t i2 = 0; i2 < leaves; i2++) {
        double a0 = TAU * ((double)i2 + 0.04) / (double)leaves, a1 = TAU * ((double)i2 + 0.96) / (double)leaves;
        EngineQ3 q3 = {g};
        double am = (a0 + a1) / 2.;
        Rings rings = {0};
        FOR(D3, p2, {{0.535, 0.05, 0.028}}, {{0.525, 0.30, 0.030}}, {{0.470, 0.62, 0.024}}, {{0.445, 0.74, 0.012}}) {
            double r = p2.c[0], z = p2.c[1], t = p2.c[2];
            PUSH(mem, rings, KEPT(mem, D3s, engine_q3(&q3, a0, r, z), engine_q3(&q3, am, r + 0.012, z), engine_q3(&q3, a1, r, z),
                engine_q3(&q3, a1, r - t, z), engine_q3(&q3, am, r - t - 0.004, z), engine_q3(&q3, a0, r - t, z)));
        }
        shell_loft(craft_on(b, p, METAL), rings, true, true, true);
        shell_swept(craft_on(b, p, STEEL), THE(D3s, engine_q3(&q3, am, 0.548, 0.08), engine_q3(&q3, am, 0.542, 0.30), engine_q3(&q3, am, 0.492, 0.58)),
            drawn_boxed(mem, -0.014, -0.008, 0.014, 0.012, 0.004), dadd(dmul(g.x, cos(am)), dmul(g.y, sin(am))), false);
    }
    shell_hoop(craft_on(b, p, TRIM), g, THE(D2s, {{0.425, 0.70}}, {{0.473, 0.32}}, {{0.483, 0.05}}, {{0.44, -0.10}}), n);
    shell_turned(craft_on(b, p, GLOW), g, THE(D2s, {{0.44, -0.11}}, {{0.44, -0.10}}, {{0.30, -0.02}}, {{0.16, 0.0}}, {{0., 0.01}}), n / 2);
    shell_turned(craft_on(b, p, STEEL), g, THE(D2s, {{0.12, -0.05}}, {{0.13, 0.04}}, {{0.09, 0.20}}, {{0.03, 0.34}}, {{0., 0.36}}), 18);
    FOR(double, r, 0.22, 0.32, 0.41) {
        shell_hoop(craft_on(b, p, STEEL), g, THE(D2s, {{r - 0.012, 0.02}}, {{r, 0.0}}, {{r + 0.012, 0.02}}, {{r, 0.05}}, {{r - 0.012, 0.02}}), n / 2);
    }
    // Four arms hold the rings.
    for (int i = 0; i < 4; i++) {
        EngineQ3 q3 = {g};
        shell_rod(craft_on(b, p, STEEL), engine_q3(&q3, TAU * i / 4., 0.10, 0.022), engine_q3(&q3, TAU * i / 4., 0.455, 0.022), 0.007, 6);
    }
}

typedef struct { D3 at; D3 d; double x; } LegO;
static D3 leg_o(const LegO *me, double t, double y) { return dadd(dmad(me->at, me->d, t), d3(me->x, y, 0.)); }

/// A leg with a foot of three toes, its door beside it.
static void leg(Craft *b, const char *n, D3 at, double out, const char *c) {
    Mem *mem = b->mem;
    craft_bone(b, n, c, at, d3(1., 0., 0.));
    D3 foot = d3(at.c[0] + out, at.c[1] - 0.10, 0.10), d = dsub(foot, at);
    size_t k = craft_sides(b, 16, 2);
    shell_block(craft_on(b, c, TRIM), stand_at(d3(at.c[0], at.c[1] + 0.25, at.c[2] - (craft_is(n, "gear_front") ? 0.10 : 0.115))),
        d3(-0.17, -0.42, -0.03), d3(0.17, 0.42, 0.02), 0.01);
    shell_rod(craft_on(b, n, STEEL), d3(at.c[0] - 0.14, at.c[1], at.c[2]), d3(at.c[0] + 0.14, at.c[1], at.c[2]), 0.045, 12);
    shell_rod(craft_on(b, n, SECOND), at, dmad(at, d, 0.56), 0.062, k);
    shell_rod(craft_on(b, n, STEEL), dmad(at, d, 0.50), dmad(at, d, 0.60), 0.074, k);
    shell_rod(craft_on(b, n, METAL), dmad(at, d, 0.55), dmad(at, d, 0.97), 0.040, k);
    // A drag stay, a pair of links before, a hose.
    D3 p = dmad(at, d, 0.52), q = d3(at.c[0], at.c[1] + 0.52, at.c[2] - 0.05);
    shell_rod(craft_on(b, n, STEEL), p, q, 0.026, 10);
    FOR(double, x, -0.030, 0.030) {
        LegO o = {at, d, x};
        shell_tube(craft_on(b, n, STEEL), THE(D3s, leg_o(&o, 0.58, -0.07), leg_o(&o, 0.735, -0.20), leg_o(&o, 0.90, -0.05)), 0.013, 7);
    }
    shell_tube(craft_on(b, n, TRIM), drawn_curve(mem, THE(D3s, dadd(dmad(at, d, 0.05), d3(0.07, 0., 0.)), dadd(dmad(at, d, 0.35), d3(0.085, 0.02, 0.)),
        dadd(dmad(at, d, 0.60), d3(0.10, 0.05, 0.)), dadd(dmad(at, d, 0.92), d3(0.05, 0.03, 0.))), 5), 0.011, 7);
    // The foot.
    shell_turned(craft_on(b, n, STEEL), stand_at(d3(foot.c[0], foot.c[1], 0.045)), THE(D2s, {{0.13, 0.}}, {{0.13, 0.03}}, {{0.085, 0.07}}, {{0.06,
        0.12}}, {{0., 0.125}}), k);
    FOR(double, a, -90., 38., 142.) {
        double a2 = radians(a), s = sin(a2), q2 = cos(a2);
        Stand f = (Stand){d3(foot.c[0], foot.c[1], 0.), d3(q2, s, 0.), d3(-s, q2, 0.), d3(0., 0., 1.)};
        shell_slab(craft_on(b, n, METAL), (Stand){f.o, f.x, f.z, dmul(f.y, -1.)}, THE(D2s, {{0.04, 0.03}}, {{0.36, 0.012}}, {{0.40, 0.035}}, {{0.34,
            0.060}}, {{0.10, 0.115}}, {{0.04, 0.115}}), -0.055, 0.055, 0.012);
        shell_block(craft_on(b, n, RUBBER), f, d3(0.13, -0.068, 0.), d3(0.39, 0.068, 0.022), 0.008);
    }
    // The door hangs open on its own hinge.
    const char *door = door_of(mem, n);
    double x2 = at.c[0] + 0.185, z = at.c[2] - 0.12;
    craft_bone(b, door, c, d3(x2, at.c[1] + 0.2, z), d3(0., 1., 0.));
    Stand f = (Stand){d3(x2, 0., z), d3(0., 1., 0.), dunit(d3(0.30, 0., -1.)), dunit(d3(-1., 0., -0.30))};
    shell_slab(craft_on(b, door, PAINT), f, drawn_round(mem, THE(D3s, {{at.c[1] - 0.20, 0., 0.01}}, {{at.c[1] + 0.68, 0., 0.01}},
        {{at.c[1] + 0.60, 0.34, 0.06}}, {{at.c[1] - 0.10, 0.34, 0.06}}), 3), -0.022, 0., 0.006);
    shell_slab(craft_on(b, door, TRIM), f, drawn_round(mem, THE(D3s, {{at.c[1] - 0.12, 0.05, 0.01}}, {{at.c[1] + 0.58, 0.05, 0.01}},
        {{at.c[1] + 0.53, 0.29, 0.05}}, {{at.c[1] - 0.05, 0.29, 0.05}}), 3), -0.004, 0.012, 0.004);
    shell_rod(craft_on(b, door, STEEL), stand_of(f, d3(at.c[1] + 0.1, 0.16, 0.01)), d3(at.c[0] + 0.05, at.c[1] + 0.12, at.c[2] - 0.06), 0.012, 7);
}
