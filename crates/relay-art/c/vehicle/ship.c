// A square rigged ship with three masts: a planked hull with its wales and ports, decks, a stern with windows, yards that
// are braced round with their sails, shrouds with ratlines, a helm, a rudder, anchors.
// The C of src/vehicle/ship.rs.
#include "vehicle/parts.h"
#include "vehicle/keel.h"

typedef struct { Stuff a; double b; } Tup1;
typedef struct { D2 a; double b; size_t c; } Tup2;
typedef struct { D2 a; double b; } Tup3;
typedef struct { D2 a; D2 b; } Tup4;
typedef struct { double a; double b; Stuff c; } Tup5;
typedef struct { double a; double b; double c; bool d; } Tup6;
LIST(Reals, Realss);
LIST(const char *, Names);
Keel ship_hull(Mem *mem) {
    return (Keel){.half = KEPT(mem, D2s, {{0., 0.14}}, {{0.05, 1.45}}, {{0.13, 2.75}}, {{0.28, 3.72}}, {{0.5, 4.00}}, {{0.7, 3.86}}, {{0.86, 3.40}},
        {{1., 2.72}}), .keel = KEPT(mem, D2s, {{0., 1.75}}, {{0.06, 0.80}}, {{0.16, 0.42}}, {{0.35, 0.36}}, {{0.72, 0.36}}, {{0.86, 0.95}},
        {{0.95, 2.60}}, {{1., 3.55}}), .rail = KEPT(mem, D2s, {{0., 7.95}}, {{0.15, 7.25}}, {{0.32, 6.80}}, {{0.5, 6.62}}, {{0.7, 6.82}},
        {{0.85, 7.35}}, {{1., 8.05}}), .vee = KEPT(mem, D2s, {{0., 1.}}, {{0.08, 0.72}}, {{0.22, 0.26}}, {{0.45, 0.10}}, {{0.7, 0.16}},
        {{0.88, 0.45}}, {{1., 0.22}}), .bow = KEPT(mem, D2s, {{0., -10.6}}, {{1.2, -11.9}}, {{3., -13.05}}, {{5.5, -13.75}}, {{8., -14.05}},
        {{10., -14.2}}), .stern = KEPT(mem, D2s, {{0., 12.35}}, {{3.55, 12.90}}, {{10., 14.52}}), .full = 2.9, .lean = 0.13};
}

static const size_t STRAKES = 20;
/// Where the high decks begin and end, along it.
static const double AFT = 0.70;
static const double FORE = 0.165;
static const double UP = 1.20;

typedef struct { double y; D3 top; double r; const char *name; /** Each yard's height and half its length. */ D2s yards; double foot; bool course; } Mast;
LIST(Mast, Masts);

static Masts masts(Mem *mem) {
    return KEPT(mem, Masts, {.y = -7.9, .top = d3(17.2, 24.6, 30.2), .r = 0.33, .name = "fore",
        .yards = KEPT(mem, D2s, {{14.4, 6.7}}, {{21.6, 5.0}}, {{27.0, 3.3}}), .foot = 9.5, .course = true},
        {.y = 0.5, .top = d3(18.6, 27.0, 33.4), .r = 0.37, .name = "main", .yards = KEPT(mem, D2s, {{15.6, 7.5}}, {{23.6, 5.6}}, {{29.8, 3.7}}),
        .foot = 8.7, .course = true}, {.y = 8.4, .top = d3(16.4, 22.2, 26.4), .r = 0.27, .name = "mizzen",
        .yards = KEPT(mem, D2s, {{14.2, 5.0}}, {{19.6, 3.9}}, {{23.8, 2.6}}), .foot = 0., .course = false});
}

static double deck_z(double y) { return keel_through(THE(D2s, {{-13.5, 6.62}}, {{-8., 5.95}}, {{0., 5.50}}, {{6., 5.62}}, {{13., 6.2}}), y); }

static double deck_camber(double x) { return -0.007 * x * x; }

/// Boards side by side from y to y, as wide as the hull is there, and a broad one round their edge.
static void deck(Craft *b, const Keel *h, D2 y, Along z, double inn, Realss holes) {
    Mem *mem = b->mem;
    const char *c = "hull";
    double wide = 0.24;
    size_t n = craft_sides(b, 14, 1);
    for (int32_t i = -17; i <= 17; i++) {
        double x = (double)i * wide;
        Reals ys = {0};
        for (size_t k = 0; k <= 80; k++) {
            double x2 = mix(y.c[0], y.c[1], (double)k / 80.);
            if (keel_reach(h, x2, z.f(z.of, x2)) - inn > fabs(x) - 0.05) PUSH(mem, ys, x2);
        }
        if (ys.n < 3) continue;
        // Butted here and there, and stopped at what is let into the deck.
        D2s parts = KEPT(mem, D2s, {{AT(ys, 0), LAST(ys)}});
        EACH(Reals, o, holes) {
            if (fabs(x) < AT(o, 2)) {
                D2s o2 = {0};
                EACH(D2, p, parts) {
                    FOR(D2, p2, {{p.c[0], least(p.c[1], AT(o, 0))}}, {{most(p.c[0], AT(o, 1)), p.c[1]}}) {
                        if (p2.c[1] - p2.c[0] > 0.05) PUSH(mem, o2, p2);
                    }
                }
                parts = o2;
            }
        }
        double cut = 2.4 + (double)(((i * 7 + 3) % 5 + 5) % 5) * 0.8;
        EACH(D2, p, parts) {
            double a = p.c[0], e = y.c[0] + cut;
            while (e < a + 0.4) e += 4.6;
            while (a < p.c[1] - 1e-6) {
                double to = e + 0.4 > p.c[1] ? p.c[1] : e;
                size_t m = place(most(ceil((to - a) / (y.c[1] - y.c[0]) * (double)n), 1.));
                double w = wide / 2. - 0.006;
                Rings rings = {0};
                for (size_t k2 = 0; k2 <= m; k2++) {
                    double y2 = mix(a + 0.004, to - 0.004, (double)k2 / (double)m);
                    D3s ring = {0};
                    FOR(D2, q, {{-w, -0.03}}, {{-w, -0.008}}, {{-w + 0.010, 0.}}, {{w - 0.010, 0.}}, {{w, -0.008}}, {{w, -0.03}}) {
                        PUSH(mem, ring, d3(x + q.c[0], y2, z.f(z.of, y2) + deck_camber(x) + q.c[1]));
                    }
                    PUSH(mem, rings, ring);
                }
                shell_loft(craft_on(b, c, DECK), rings, false, true, true);
                a = to;
                e += 4.6;
            }
        }
    }
    n = craft_sides(b, 30, 1);
    Edgeds edge = {0};
    for (size_t k = 0; k <= n; k++) {
        double y2 = mix(y.c[0], y.c[1], (double)k / (double)n), r = keel_reach(h, y2, z.f(z.of, y2)) - inn;
        PUSH(mem, edge, (Edged){d3(r - 0.14, y2, z.f(z.of, y2) + deck_camber(r) + 0.02), d3(0., 0., 1.)});
    }
    Craft *half = craft_half(b);
    keel_ribbon(craft_on(half, c, WOOD), edge, drawn_boxed(mem, -0.20, -0.05, 0.20, 0.03, 0.012), false);
    craft_pair(b, half);
}

/// A rail on turned posts.
static void balusters(Craft *b, D3s l, double tall, double apart) {
    Mem *mem = b->mem;
    const char *c = "hull";
    l = carrier_walked3(mem, l, apart);
    size_t n = craft_sides(b, 8, 2);
    EACH(D3, p, l) {
        shell_turned(craft_on(b, c, WOOD), stand_at(p), THE(D2s, {{0.045, 0.}}, {{0.045, 0.08}}, {{0.022, 0.11}}, {{0.042, tall * 0.42}},
            {{0.020, tall * 0.70}}, {{0.036, tall * 0.82}}, {{0.036, tall}}), n);
    }
    D3s ring = {0};
    EACH(D3, p2, l) PUSH(mem, ring, dadd(p2, d3(0., 0., tall + 0.03)));
    shell_swept(craft_on(b, c, WOOD), ring, drawn_boxed(mem, -0.075, -0.04, 0.075, 0.045, 0.018), d3(0., 0., 1.), false);
}

static void rope(Craft *b, const char *bone, D3 a, D3 e, double r, double sag) {
    Mem *mem = b->mem;
    size_t n = sag > 0. ? 6 : 1;
    D3s l = {0};
    for (size_t i = 0; i <= n; i++) { double t = (double)i / (double)n; PUSH(mem, l, dadd(dlerp(a, e, t), d3(0., 0., -4. * sag * t * (1. - t)))); }
    size_t i2 = craft_sides(b, 5, 1), k = i2 > 3 ? i2 : 3;
    shell_tube(craft_on(b, bone, ROPE), l, r, k);
}

typedef struct { double v0; } SailingBy;
static double sailing_by(const void *of, double t) { const SailingBy *me = of; (void)t; return me->v0 + 0.0008; }

typedef struct { double v1; } SailingBy2;
static double sailing_by2(const void *of, double t) { const SailingBy2 *me = of; (void)t; return me->v1 - 0.0008; }

static double sailing_v(size_t i) { return 0.80 + 0.05 * (double)i; }

typedef struct { double top; size_t m; } SailingV2;
static double sailing_v2(const SailingV2 *me, size_t i) { return mix(1.002, me->top, (double)i / (double)me->m); }

typedef struct { const SailingV2 *v; size_t i3; } SailingBy3;
static double sailing_by3(const void *of, double t) { const SailingBy3 *me = of; (void)t; return sailing_v2(me->v, me->i3); }

typedef struct { const SailingV2 *v; size_t i3; } SailingBy4;
static double sailing_by4(const void *of, double t) { const SailingBy4 *me = of; (void)t; return sailing_v2(me->v, me->i3 + 1) - 0.0008; }

typedef struct { Keel h; } SailingStem;
static double sailing_stem(const SailingStem *me, double z) { return keel_through(me->h.bow, z); }

static double sailing_by5(const void *of, double t) { (void)of; return 0.115 - 0.045 * t; }

static double sailing_by6(const void *of, double t) { (void)of; return 0.055 + 0.035 * t; }

typedef struct { D3 sp0; D3 sp1; } SailingAt;
static D3 sailing_at(const SailingAt *me, double t) { return dlerp(me->sp0, me->sp1, t); }

static double sailing_by7(const void *of, double t) { (void)of; return 0.30 - 0.07 * t; }

static double sailing_by8(const void *of, double t) { (void)of; return 0.16 - 0.07 * t; }

typedef struct { D3 tack; D3 head2; D3 clew; } SailingS;
static D3 sailing_s(const void *of, D2 at) {
    const SailingS *me = of;
    double u = at.c[0], v = at.c[1];
    D3 l = dlerp(me->tack, me->head2, v), r = dlerp(me->clew, me->head2, v), q = dlerp(l, r, u);
    double k = sin(PI * pow(u, 0.8)) * (1. - v) * (0.35 + 0.65 * ease(0., 0.25, v));
    return dadd(q, d3(k * 0.95, 0., -0.35 * sin(PI * u) * power(1. - v, 4)));
}

static double sailing_by9(const void *of, double t) { (void)of; return 0.12 - 0.05 * t; }

static double sailing_by10(const void *of, double t) { (void)of; return 0.14 - 0.05 * t; }

typedef struct { D3 b0; D3 b1; D3 g0; D3 g1; } SailingS2;
static D3 sailing_s2(const void *of, D2 at) {
    const SailingS2 *me = of;
    double u = at.c[0], v = at.c[1];
    D3 lo = dlerp(dadd(me->b0, d3(0., 0.05, 0.25)), dadd(me->b1, d3(0., -0.6, 0.2)), u);
    D3 hi = dlerp(dadd(me->g0, d3(0., 0.05, -0.12)), dadd(me->g1, d3(0., -0.35, -0.14)), u), q = dlerp(lo, hi, v);
    return dadd(q, d3(0.95 * sin(PI * pow(u, 0.75)) * sin(PI * mix(0.12, 0.94, v)), 0., 0.));
}

static void sail(Craft *b, const char *bone, Surf s, Spots n, Reals reefs);
static void flag(Craft *b, D3 at, double long_, double tall, double end, Stuff m);
static void anchor(Craft *b, const char *parent, D3 at);
static void stern(Craft *b, const Keel *h);
static void decks(Craft *b, const Keel *h);
static void mast(Craft *b, const Keel *h, const Mast *m);

void ship_sailing(Craft *b) {
    Mem *mem = b->mem;
    Keel h = ship_hull(mem);
    const char *c = "hull";
    craft_bone(b, c, "root", d3(0., 0., 4.2), d3(0., 0., 1.));
    size_t n = craft_sides(b, 44, 1);
    double up_aft = UP, up_fore = 1.13;
    // ---- the skin, plank by plank: pale under water, dark wales, a band of colour with the ports in it
    Craft *half = craft_half(b);
    for (size_t i = 0; i < STRAKES; i++) {
        double v0 = (double)i / (double)STRAKES, v1 = (double)(i + 1) / (double)STRAKES;
        Tup1 l = i <= 10 ? (Tup1){SECOND, 0.045} : i == 11 || i == 12 || i == 18 ? (Tup1){TRIM, 0.115} : i == 13 || i == 17 || i == 19 ? (Tup1){WOOD,
            0.050} : (Tup1){PAINT, 0.050};
        Stuff m = l.a;
        double thick = l.b, a = 0.006, e = 0.10 + 0.055 * (double)(i * 3 % 5);
        while (a < 0.999) {
            double to = e > 0.93 ? 1. : e;
            size_t k = place(most(ceil((to - a) * (double)n), 2.));
            SailingBy of_ = {v0};
            SailingBy2 of2 = {v1};
            keel_plank(&h, craft_on(half, c, m), NULL, (Along){sailing_by, &of_}, (Along){sailing_by2, &of2}, d2(a, to), k, d2(0., 0.),
                d2(thick, thick), 0.012);
            a = to;
            e += 0.27;
        }
    }
    // Inside of the bulwark, and those that stand on it at both ends.
    size_t k = craft_sides(half, 24, 1);
    for (size_t i2 = 0; i2 < 4; i2++) {
        Rings rings = {0};
        for (size_t j = 0; j <= k; j++) {
            double t = mix(FORE - 0.02, AFT + 0.02, (double)j / (double)k);
            PUSH(mem, rings, KEPT(mem, D3s, keel_off(&h, t, sailing_v(i2), -0.12), keel_off(&h, t, sailing_v(i2 + 1), -0.12)));
        }
        shell_loft(craft_on(half, c, WOOD), rings, false, false, false);
    }
    FOR(Tup2, k2, {d2(AFT, 1.0), up_aft, 4}, {d2(0.012, FORE), up_fore, 3}) {
        D2 t = k2.a;
        double top = k2.b;
        size_t m = k2.c, n2 = craft_sides(half, 14, 1);
        for (size_t i3 = 0; i3 < m; i3++) {
            SailingV2 v = {top, m};
            Shell inner = (Shell){.mem = mem};
            SailingBy3 of_ = {&v, i3};
            SailingBy4 of2 = {&v, i3};
            keel_plank(&h, craft_on(half, c, i3 + 1 == m ? TRIM : i3 == 0 ? WOOD : PAINT), &inner, (Along){sailing_by3, &of_},
                (Along){sailing_by4, &of2}, t, n2, d2(-0.10, -0.10), d2(i3 + 1 == m ? 0.075 : 0.05, i3 + 1 == m ? 0.075 : 0.05), 0.012);
            shell_add(craft_on(half, c, WOOD), &inner);
        }
    }
    // Caps along the rails.
    FOR(Tup3, k3, {d2(FORE, AFT), 1.0}, {d2(AFT - 0.003, 1.002), up_aft}, {d2(0.008, FORE + 0.004), up_fore}) {
        D2 t = k3.a;
        double v = k3.b;
        Edgeds l2 = {0};
        Edgeds l = keel_line(mem, &h, v, t, craft_sides(half, 30, 1), -0.025);
        EACH(Edged, q, l) PUSH(mem, l2, ((Edged){q.at, d3(0., 0., 1.)}));
        keel_ribbon(craft_on(half, c, WOOD), l2, drawn_boxed(mem, -0.16, -0.02, 0.16, 0.075, 0.025), false);
    }
    FOR(double, t, AFT, FORE) {
        D2 q = t == AFT ? d2(up_aft, 1.) : d2(up_fore, -1.);
        double v = q.c[0], s = q.c[1];
        D3s p = KEPT(mem, D3s, keel_at(&h, t, 1.), keel_at(&h, t, v));
        shell_swept(craft_on(half, c, TRIM), THE(D3s, dadd(AT(p, 0), d3(0.02, s * 0.03, 0.)), dadd(AT(p, 1), d3(0.02, s * 0.03, 0.))),
            drawn_boxed(mem, -0.11, -0.10, 0.11, 0.10, 0.02), d3(1., 0., 0.), false);
    }
    // Timbers inside it.
    for (size_t i3 = 0; i3 < 22; i3++) {
        double t2 = mix(FORE + 0.01, AFT - 0.01, (double)i3 / 21.);
        keel_rib(&h, craft_on(half, c, WOOD), t2, d2(0.80, 1.0), 4, 0.15, 0.10, -0.12);
    }
    // ---- ports, each with a lid on hinges
    for (size_t i4 = 0; i4 < 7; i4++) {
        double t2 = 0.235 + 0.092 * (double)i4;
        D3 p = keel_off(&h, t2, 0.775, 0.);
        Stand f = stand_along(p, keel_out(&h, t2, 0.775), d3(0., 1., 0.));
        shell_slab(craft_on(half, c, CABIN), f, drawn_boxed(mem, -0.36, -0.33, 0.36, 0.33, 0.), 0.02, 0.056, 0.);
        FOR(Tup4, k4, {d2(-0.43, -0.40), d2(0.43, -0.33)}, {d2(-0.43, 0.33), d2(0.43, 0.40)}, {d2(-0.43, -0.33), d2(-0.36, 0.33)},
            {d2(0.36, -0.33), d2(0.43, 0.33)}) {
            D2 lo = k4.a, hi = k4.b;
            shell_block(craft_on(half, c, TRIM), f, d3(lo.c[0], lo.c[1], 0.02), d3(hi.c[0], hi.c[1], 0.095), 0.012);
        }
        const char *bone = craft_name(mem, "port_%zu_l", i4 + 1);
        craft_bone(half, bone, c, stand_of(f, d3(0., 0.345, 0.11)), f.x);
        shell_block(craft_on(half, bone, SECOND), f, d3(-0.35, -0.32, 0.060), d3(0.35, 0.32, 0.115), 0.014);
        Shell *s = craft_on(half, bone, STEEL);
        FOR(double, x, -0.19, 0.19) {
            shell_block(s, f, d3(x - 0.032, -0.26, 0.112), d3(x + 0.032, 0.36, 0.128), 0.004);
            shell_rod(s, stand_of(f, d3(x - 0.045, 0.362, 0.118)), stand_of(f, d3(x + 0.045, 0.362, 0.118)), 0.022, 8);
        }
        D3s ring = {0};
        for (size_t k5 = 0; k5 <= 8; k5++) {
            double a = PI * (double)k5 / 8.;
            PUSH(mem, ring, stand_of(f, d3(0.045 * cos(a), -0.23, 0.115 + 0.05 * sin(a))));
        }
        shell_tube(s, ring, 0.010, 6);
    }
    // ---- an anchor at the bow, hung from its beam
    D3 f = keel_off(&h, 0.055, up_fore, 0.), head = d3(f.c[0] + 1.15, f.c[1] - 0.50, f.c[2] + 0.02);
    shell_swept(craft_on(half, c, WOOD), THE(D3s, {{0.55, f.c[1] + 0.55, f.c[2] - 0.32}}, head), drawn_boxed(mem, -0.13, -0.14, 0.13, 0.14, 0.03),
        d3(0., 0., 1.), false);
    shell_block(craft_on(half, c, METAL), stand_along(dadd(head, d3(0.01, 0., 0.)), dsub(head, d3(0.55, f.c[1] + 0.55, f.c[2] - 0.32)),
        d3(0., 0., 1.)), d3(-0.10, -0.10, 0.), d3(0.10, 0.10, 0.03), 0.012);
    anchor(half, c, dadd(head, d3(0.02, 0.02, -0.16)));
    craft_pair(b, half);
    // ---- keel, stem, the fin before the rudder, the head with its scroll
    Stand wall = (Stand){d3(0., 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)};
    SailingStem stem = {h};
    D2s o = {0};
    for (size_t i5 = 0; i5 <= 10; i5++) { double z = mix(0.35, 9.0, (double)i5 / 10.); PUSH(mem, o, d2(sailing_stem(&stem, z) + 0.25, z)); }
    D2s front = KEPT(mem, D2s, {{-15.05, 9.25}}, {{-15.35, 8.75}}, {{-15.05, 8.20}}, {{-14.75, 7.2}}, {{-14.45, 5.6}}, {{-13.65, 3.0}},
        {{-12.35, 1.1}}, {{-11.3, 0.25}});
    APPEND(mem, o, front);
    shell_plate(craft_on(b, c, WOOD), stand_move(wall, d3(0., 0., 0.16)), o, (Outlines){0}, 0.32, 0.03);
    shell_block(craft_on(b, c, WOOD), HERE, d3(-0.18, -11.6, 0.), d3(0.18, 12.45, 0.46), 0.03);
    shell_plate(craft_on(b, c, WOOD), stand_move(wall, d3(0., 0., 0.15)), THE(D2s, {{8.0, 0.4}}, {{12.35, 0.4}}, {{12.95, 3.9}}, {{11.8, 3.6}}, {{10.4,
        1.5}}), (Outlines){0}, 0.30, 0.03);
    D3s scroll = {0};
    for (size_t i6 = 0; i6 <= 34; i6++) {
        double t2 = (double)i6 / 34., a = 2.2 + t2 * 2.1 * TAU, r = 0.44 * (1. - 0.82 * t2);
        PUSH(mem, scroll, d3(0., -15.22 - r * cos(a), 9.36 + r * sin(a)));
    }
    shell_tube_by(craft_on(b, c, METAL), scroll, (Along){sailing_by5, NULL}, 8);
    Craft *half2 = craft_half(b);
    // Rails of the head, from the scroll back to the bow.
    FOR(D2, q, {{8.55, 0.}}, {{7.75, 0.35}}) {
        double z = q.c[0], d = q.c[1];
        D3 e = keel_off(&h, 0.06, 1. - d * 0.25, 0.08);
        shell_tube_by(craft_on(half2, c, METAL), drawn_curve(mem, THE(D3s, {{0.14, -15.05 + d, z + 0.30}}, {{0.24, -14.7 + d * 0.5, z - 0.12}}, {{0.62,
            -13.9, z - 0.25}}, {{e.c[0] - 0.1, e.c[1] - 0.45, e.c[2] - 0.15}}, e), 5), (Along){sailing_by6, NULL}, 8);
    }
    shell_tube(craft_on(half2, c, METAL), drawn_curve(mem, THE(D3s, keel_off(&h, 0.13, 0.955, 0.12), keel_off(&h, 0.10, 0.955, 0.16),
        keel_off(&h, 0.075, 0.955, 0.12)), 4), 0.05, 6);
    craft_pair(b, half2);
    stern(b, &h);
    decks(b, &h);
    // ---- the rudder with the iron that hangs it
    D3 r0 = d3(0., 12.52, 0.10), r1 = d3(0., 13.12, 4.6), axis = dunit(dsub(r1, r0));
    craft_bone(b, "rudder", c, r1, axis);
    D3 p = dcross(axis, d3(1., 0., 0.));
    double v = p.c[0], v2 = p.c[1], v3 = p.c[2];
    Stand g = (Stand){r0, d3(-v, -v2, -v3), axis, d3(1., 0., 0.)}, g2;
    if (g.x.c[1] < 0.) { double v4 = g.x.c[0], v5 = g.x.c[1], v6 = g.x.c[2]; g2 = (Stand){g.o, d3(-v4, -v5, -v6), g.y, g.z}; } else { g2 = g; }
    g2 = (Stand){g2.o, g2.x, g2.y, dcross(g2.x, g2.y)};
    shell_plate(craft_on(b, "rudder", WOOD), stand_move(g2, d3(0., 0., 0.13)), THE(D2s, {{0.06, 0.10}}, {{1.35, 0.14}}, {{1.28, 1.3}}, {{0.86, 2.6}},
        {{0.62, 3.3}}, {{0.52, 4.75}}, {{0.06, 4.75}}), (Outlines){0}, 0.26, 0.03);
    FOR(double, y, 0.7, 1.8, 2.9, 3.9) {
        shell_block(craft_on(b, "rudder", STEEL), stand_move(g2, d3(0., y, 0.)), d3(0.02, -0.055, -0.155), d3(1.15 - y * 0.13, 0.055, 0.155), 0.012);
        shell_block(craft_on(b, c, STEEL), stand_move(g2, d3(0., y - 0.13, 0.)), d3(-0.75, -0.05, -0.18), d3(0.0, 0.05, 0.18), 0.012);
    }
    // ---- masts, sails and what holds them
    Masts l = masts(mem);
    EACH(Mast, m, l) mast(b, &h, &m);
    D3 sp0 = d3(0., -12.6, 8.35), sp1 = d3(0., -21.6, 12.1);
    SailingAt at = {sp0, sp1};
    size_t k4 = craft_sides(b, 12, 2);
    shell_tube_by(craft_on(b, c, WOOD), THE(D3s, sailing_at(&at, 0.), sailing_at(&at, 0.45), sailing_at(&at, 0.62)), (Along){sailing_by7, NULL}, k4);
    shell_tube_by(craft_on(b, c, WOOD), THE(D3s, dadd(sailing_at(&at, 0.42), d3(0., 0., 0.30)), dadd(sailing_at(&at, 1.0), d3(0., 0., 0.30))),
        (Along){sailing_by8, NULL}, k4);
    FOR(double, t2, 0.44, 0.60) {
        shell_block(craft_on(b, c, STEEL), stand_along(dadd(sailing_at(&at, t2), d3(0., 0., 0.14)), dsub(sp1, sp0), d3(1., 0., 0.)),
            d3(-0.30, -0.30, -0.05), d3(0.30, 0.42, 0.05), 0.03);
    }
    Masts l2 = masts(mem);
    Mast fm = AT(l2, 0);
    rope(b, c, dadd(sailing_at(&at, 0.58), d3(0., 0., -0.2)), d3(0., sailing_stem(&stem, 3.6) - 0.35, 3.6), 0.035, 0.);
    FOR(double, s, -1., 1.) {
        D3 p2 = keel_off(&h, 0.07, 0.86, 0.05);
        rope(b, c, dadd(sailing_at(&at, 0.58), d3(0., 0., 0.)), d3(s * p2.c[0], p2.c[1], p2.c[2]), 0.03, 0.);
    }
    // Sails on the stays before the foremast.
    D2s said = KEPT(mem, D2s, {{0.60, fm.top.c[0] - 1.2}}, {{0.82, fm.top.c[1] - 1.0}}, {{1.0, fm.top.c[2] - 1.2}});
    for (size_t i7 = 0; i7 < said.n; i7++) {
        D2 q2 = AT(said, i7);
        double t3 = q2.c[0], z = q2.c[1];
        D3 a = dadd(sailing_at(&at, t3), d3(0., 0., i7 > 0 ? 0.36 : 0.25)), e = d3(0., fm.y - 0.45, z);
        rope(b, c, a, e, 0.028, 0.);
        D3 tack = dlerp(a, e, 0.05), head2 = dlerp(a, e, PICK(double, i7, 0.80, 0.74, 0.70));
        D3 clew = d3(0.75, fm.y - PICK(double, i7, 1.3, 3.1, 5.6), PICK(double, i7, 9.6, 10.6, 12.0));
        const char *bone = craft_name(mem, "jib_%zu", i7 + 1);
        craft_bone(b, bone, c, tack, dunit(dsub(head2, tack)));
        SailingS s2 = {tack, head2, clew};
        sail(b, bone, (Surf){sailing_s, &s2}, THE(Spots, 10, 14), (Reals){0});
        D3 p2 = keel_at(&h, 0.20, 1.);
        rope(b, bone, clew, d3(p2.c[0] - 0.2, p2.c[1], p2.c[2] + 0.2), 0.018, 0.1);
    }
    // The spanker behind the last mast, between its gaff and its boom.
    Masts l3 = masts(mem);
    Mast mz = AT(l3, 2);
    craft_bone(b, "spanker", c, d3(0., mz.y, 11.), d3(0., 0., 1.));
    D3 g0 = d3(0., mz.y + 0.30, 13.9), g1 = d3(0., 14.1, 16.9), b0 = d3(0., mz.y + 0.32, 10.35), b1 = d3(0., 16.2, 10.95);
    shell_tube_by(craft_on(b, "spanker", WOOD), THE(D3s, g0, dlerp(g0, g1, 0.4), g1), (Along){sailing_by9, NULL}, k4);
    shell_tube_by(craft_on(b, "spanker", WOOD), THE(D3s, b0, dlerp(b0, b1, 0.4), b1), (Along){sailing_by10, NULL}, k4);
    FOR(D3, p2, g0, b0) {
        shell_hoop(craft_on(b, "spanker", STEEL), stand_at(d3(0., mz.y, p2.c[2])), THE(D2s, {{0.27, -0.06}}, {{0.33, -0.05}}, {{0.33, 0.05}}, {{0.27,
            0.06}}), 16);
    }
    SailingS2 s2 = {b0, b1, g0, g1};
    sail(b, "spanker", (Surf){sailing_s2, &s2}, THE(Spots, 14, 12), THE(Reals, 0.18, 0.36));
    // Flags.
    Masts l4 = masts(mem);
    flag(b, d3(0., 0.5, AT(l4, 1).top.c[2] + 0.05), 3.4, 0.55, 0.12, PAINT);
    flag(b, d3(0., 14.22, 16.75), 2.3, 1.35, 1.0, PAINT);
    shell_tube(craft_on(b, c, ROPE), THE(D3s, {{0., 14.12, 16.92}}, {{0., 14.26, 16.72}}, {{0., 14.27, 15.38}}, {{0., 16.05, 11.05}}), 0.016, 5);
    craft_point(b, "waterline", c, d3(0., 0., 3.55), d3(0., 0., 0.));
}

typedef struct { Surf s; } SailE;
static D3 sail_e(const SailE *me, double u, double v) {
    double d = 1e-3, a = most(u - d, 0.), c = least(u + d, 1.), f = most(v - d, 0.), g = least(v + d, 1.);
    D3 n = dcross(dsub(surf_at(me->s, d2(c, v)), surf_at(me->s, d2(a, v))), dsub(surf_at(me->s, d2(u, g)), surf_at(me->s, d2(u, f))));
    return dlen(n) > 1e-12 ? dunit(n) : d3(0., 0., 0.);
}

typedef struct { Surf s; const SailE *e; } SailSkin;
static D3 sail_skin(const void *of, D2 at) {
    const SailSkin *me = of;
    double u = at.c[0], v = at.c[1];
    return dmad(surf_at(me->s, d2(u, v)), sail_e(me->e, u, v), 0.006);
}

typedef struct { Surf s; const SailE *e; } SailSkin2;
static D3 sail_skin2(const void *of, D2 at) {
    const SailSkin2 *me = of;
    double u = at.c[0], v = at.c[1];
    return dmad(surf_at(me->s, d2(1. - u, v)), sail_e(me->e, 1. - u, v), -0.006);
}

typedef struct { double side; double r; Surf s; const SailE *e; } SailAt;
static D3 sail_at(const void *of, D2 at) {
    const SailAt *me = of;
    double u = at.c[0], v = at.c[1];
    u = me->side > 0. ? u : 1. - u;
    v = me->r + (v - 0.5) * 0.024;
    return dmad(surf_at(me->s, d2(u, v)), sail_e(me->e, u, v), 0.012 * me->side);
}

/// Cloth over a surface, seen from both sides, with a rope sewn round it and bands to reef it by at heights of it.
static void sail(Craft *b, const char *bone, Surf s, Spots n, Reals reefs) {
    Mem *mem = b->mem;
    n = KEPT(mem, Spots, craft_sides(b, AT(n, 0), 1), craft_sides(b, AT(n, 1), 1));
    Shell *k = craft_on(b, bone, SAIL);
    SailE e = {s};
    SailSkin of_ = {s, &e};
    // Its other side is cut into the very same triangles: two that were cut otherwise would go through each other where it bellies.
    SailSkin2 of2 = {s, &e};
    Shell front = {.mem = mem}, back = {.mem = mem};
    shell_grid(&front, (Surf){sail_skin, &of_}, AT(n, 0), AT(n, 1), true);
    shell_grid(&back, (Surf){sail_skin2, &of2}, AT(n, 0), AT(n, 1), true);
    uint32_t w = (uint32_t)AT(n, 0);
#define ACROSS(x) ((x) / (w + 1) * (w + 1) + w - (x) % (w + 1))
    back.t.n = back.soft.n = 0;
    for (size_t i = 0; i < front.t.n; i++) { Tri t = AT(front.t, i); PUSH(mem, back.t, ((Tri){{ACROSS(t.v[0]), ACROSS(t.v[2]), ACROSS(t.v[1])}})); PUSH(mem, back.soft, true); }
#undef ACROSS
    shell_add(k, &front);
    shell_add(k, &back);
    D3s l = (D3s){0};
    for (size_t i = 0; i < AT(n, 0); i++) PUSH(mem, l, surf_at(s, d2((double)i / (double)AT(n, 0), 0.)));
    for (size_t i2 = 0; i2 < AT(n, 1); i2++) PUSH(mem, l, surf_at(s, d2(1., (double)i2 / (double)AT(n, 1))));
    for (size_t i3 = 0; i3 < AT(n, 0); i3++) PUSH(mem, l, surf_at(s, d2(1. - (double)i3 / (double)AT(n, 0), 1.)));
    for (size_t i4 = 0; i4 < AT(n, 1); i4++) PUSH(mem, l, surf_at(s, d2(0., 1. - (double)i4 / (double)AT(n, 1))));
    D3s d = (D3s){0};
    EACH(D3, p, l) { if (d.n == 0 || !(dlen(dsub(p, LAST(d))) < 1e-3)) PUSH(mem, d, p); }
    l = d;
    if (dlen(dsub(AT(l, 0), LAST(l))) < 1e-3) l.n--;
    shell_swept(craft_on(b, bone, ROPE), l, drawn_disc(mem, 0., 0., 0.028, 4), d3(0., 1., 0.), true);
    EACH(double, r, reefs) {
        FOR(double, side, 1., -1.) {
            SailAt at = {side, r, s, &e};
            shell_grid(craft_on(b, bone, SAIL), (Surf){sail_at, &at}, AT(n, 0), 1, true);
            for (size_t i5 = 1; i5 < 14; i5++) {
                D3 p2 = dmad(surf_at(s, d2((double)i5 / 14., r)), sail_e(&e, (double)i5 / 14., r), 0.022 * side);
                shell_tube(craft_on(b, bone, ROPE), THE(D3s, p2, dadd(p2, d3(0.01, -0.01 * side, -0.22)), dadd(p2, d3(0.03, -0.02 * side, -0.42))),
                    0.011, 3);
            }
        }
    }
}

typedef struct { D3 at; double long_; double tall; double end; } FlagS;
static D3 flag_s(const void *of, D2 at) {
    const FlagS *me = of;
    double u = at.c[0], v = at.c[1], w = 0.16 * sqrt(u);
    return dadd(me->at, d3(w * sin(u * 7.5 + v * 0.8), 0.05 + u * me->long_, (v - 1.) * me->tall * mix(1., me->end,
        u) - (1. - me->end) * me->tall * 0.5 * u - 0.10 * u * u * me->long_ * 0.5));
}

typedef struct { const FlagS *s; } FlagSkin;
static D3 flag_skin(const void *of, D2 at) {
    const FlagSkin *me = of;
    double u = at.c[0], v = at.c[1];
    return dadd(flag_s(me->s, d2(1. - u, v)), d3(-0.008, 0., 0.));
}

static void flag(Craft *b, D3 at, double long_, double tall, double end, Stuff m) {
    FlagS s = {at, long_, tall, end};
    size_t n = craft_sides(b, 18, 1);
    shell_grid(craft_on(b, "hull", m), (Surf){flag_s, &s}, n, 4, true);
    FlagSkin of_ = {&s};
    shell_grid(craft_on(b, "hull", m), (Surf){flag_skin, &of_}, n, 4, true);
}

static double anchor_by(const void *of, double t) { (void)of; return 0.062 + 0.03 * t; }

static D2s anchor_cut(const void *of, Mem *mem, double t) {
    (void)of;
    double r = 0.11 - 0.10 * fabs(t - 0.5);
    return drawn_boxed(mem, -r, -r, r, r, 0.02);
}

typedef struct { Mem *mem; D3 at; double low; } AnchorArm;
static D3s anchor_arm(const AnchorArm *me, double s) {
    D3s ring = {0};
    for (size_t i = 0; i <= 8; i++) {
        double a = (double)i / 8. * 1.12;
        PUSH(me->mem, ring, d3(me->at.c[0], me->at.c[1] + s * 1.02 * sin(a), me->low + 1.02 - 1.02 * cos(a)));
    }
    return ring;
}

static double anchor_by2(const void *of, double t) { (void)of; return 0.092 - 0.045 * t; }

static void anchor(Craft *b, const char *parent, D3 at) {
    Mem *mem = b->mem;
    const char *n = "anchor_l";
    craft_bone(b, n, parent, at, d3(0., 1., 0.));
    size_t k = craft_sides(b, 10, 2);
    double low = at.c[2] - 2.55;
    shell_tube_by(craft_on(b, n, STEEL), THE(D3s, {{at.c[0], at.c[1], at.c[2] - 0.12}}, {{at.c[0], at.c[1], low}}), (Along){anchor_by, NULL}, k);
    D3s ring = {0};
    for (size_t i = 0; i <= 16; i++) {
        double a = TAU * (double)i / 16.;
        PUSH(mem, ring, d3(at.c[0], at.c[1] + 0.13 * sin(a), at.c[2] - 0.02 + 0.13 * cos(a)));
    }
    shell_tube(craft_on(b, n, STEEL), ring, 0.030, 8);
    shell_swept_by(craft_on(b, n, WOOD), THE(D3s, {{at.c[0] - 0.95, at.c[1], at.c[2] - 0.40}}, {{at.c[0], at.c[1], at.c[2] - 0.36}},
        {{at.c[0] + 0.95, at.c[1], at.c[2] - 0.40}}), (Outline){anchor_cut, NULL}, d3(0., 0., 1.), false);
    AnchorArm arm = {mem, at, low};
    FOR(double, s, -1., 1.) {
        D3s l = anchor_arm(&arm, s);
        shell_tube_by(craft_on(b, n, STEEL), l, (Along){anchor_by2, NULL}, k);
        D3 p = AT(l, 7), q = AT(l, 8);
        Stand f = stand_along(p, dcross(d3(1., 0., 0.), dmul(dsub(q, AT(l, 5)), s)), d3(1., 0., 0.));
        shell_slab(craft_on(b, n, STEEL), f, THE(D2s, {{-0.20, -0.17 * s}}, {{0.20, -0.17 * s}}, {{0., 0.24 * s}}), -0.02, 0.02, 0.008);
    }
    shell_tube(craft_on(b, n, ROPE), drawn_curve(mem, THE(D3s, {{at.c[0], at.c[1], at.c[2] + 0.05}},
        {{at.c[0] - 0.10, at.c[1] + 0.35, at.c[2] - 0.55}}, {{at.c[0] - 0.45, at.c[1] + 0.85, at.c[2] - 1.15}},
        {{at.c[0] - 0.95, at.c[1] + 1.45, at.c[2] - 1.22}}), 5), 0.05, 7);
}

typedef struct { Stand f; } SternOn;
static D2 stern_on(const SternOn *me, D3 p) { D3 d = dsub(p, me->f.o); return d2(ddot(d, me->f.x), ddot(d, me->f.y)); }

typedef struct { Stand f; } SternRow;
static double stern_row(const SternRow *me, double z) { return (z - me->f.o.c[2]) / me->f.y.c[2]; }

static double stern_lean(double x) { return x * 0.965; }

typedef struct { D2s half; D2 top; } SternWide;
static double stern_wide(const SternWide *me, double y) {
    for (size_t i = 0; i < me->half.n - 1; i++) {
        D2 p = AT(me->half, i), q = AT(me->half, i + 1);
        if (p.c[1] <= y && q.c[1] > y) return fabs(mix(p.c[0], q.c[0], (y - p.c[1]) / (q.c[1] - p.c[1])));
    }
    return fabs(me->top.c[0]);
}

static double stern_by(const void *of, double t) { (void)of; return 0.05 - 0.02 * t; }

static void lantern(Craft *b, D3 at);

/// The flat stern: windows in gilded frames, a rail with lanterns over it.
static void stern(Craft *b, const Keel *h) {
    Mem *mem = b->mem;
    const char *c = "hull";
    D3 up = dunit(d3(0., (14.52 - 12.90) / (10. - 3.55), 1.));
    Stand f = (Stand){keel_at(h, 1., 0.), d3(-1., 0., 0.), up, dcross(d3(-1., 0., 0.), up)};
    f = (Stand){d3(0., f.o.c[1], f.o.c[2]), f.x, f.y, f.z};
    SternOn on = {f};
    size_t k = 22;
    D2s half = {0};
    for (size_t i = 0; i <= k; i++) PUSH(mem, half, stern_on(&on, keel_off(h, 1., UP * (double)i / (double)k, 0.05)));
    D2 top = AT(half, k);
    D2s o = {0};
    EACH(D2, q, half) PUSH(mem, o, d2(-q.c[0], q.c[1]));
    AT(o, 0) = d2(0., AT(half, 0).c[1] - 0.05);
    // The crown over it.
    for (size_t i2 = 1; i2 < 16; i2++) {
        double u = 1. - 2. * (double)i2 / 16.;
        PUSH(mem, o, d2(fabs(top.c[0]) * u, top.c[1] + 0.62 * pow(1. - u * u, 0.8)));
    }
    D2s l = PART(half, 1, half.n);
    for (size_t j = l.n; j--;) PUSH(mem, o, AT(l, j));
    o = car_dedup(mem, o);
    SternRow row = {f};
    double w0 = stern_row(&row, 6.72), w1 = stern_row(&row, 7.92);
    Outlines wins = (Outlines){0};
    for (int32_t i3 = -2; i3 <= 2; i3++) {
        double x = (double)i3 * 0.92;
        PUSH(mem, wins, (drawn_round(mem, THE(D3s, {{x - 0.33, w0, 0.02}}, {{x + 0.33, w0, 0.02}}, {{stern_lean(x + 0.33), w1, 0.16}},
            {{stern_lean(x - 0.33), w1, 0.16}}), 4)));
    }
    shell_plate(craft_on(b, c, PAINT), stand_move(f, d3(0., 0., 0.05)), o, wins, 0.14, 0.015);
    EACH(D2s, w, wins) {
        double m = -0.;
        EACH(D2, q2, w) m += q2.c[0];
        double sum = -0.;
        EACH(D2, q3, w) sum += q3.c[1];
        D2 m2 = d2(m / (double)w.n, sum / (double)w.n);
        D3s l3 = {0};
        D2s l2 = drawn_walked(mem, w, 0.2);
        EACH(D2, q4, l2) PUSH(mem, l3, stand_of(f, d3(m2.c[0] + (q4.c[0] - m2.c[0]) * 1.07, m2.c[1] + (q4.c[1] - m2.c[1]) * 1.05, 0.07)));
        shell_swept(craft_on(b, c, METAL), l3, drawn_boxed(mem, -0.035, -0.04, 0.035, 0.05, 0.015), f.z, true);
        shell_slab(craft_on(b, c, GLASS), f, w, 0.005, 0.015, 0.);
        FOR(double, x, -0.11, 0.11) {
            shell_block(craft_on(b, c, METAL), f, d3(m2.c[0] * 0.985 + x - 0.012, w0, 0.), d3(m2.c[0] * 0.985 + x + 0.012, w1, 0.035), 0.004);
        }
        FOR(double, t, 0.25, 0.5, 0.75) {
            shell_block(craft_on(b, c, METAL), f, d3(m2.c[0] - 0.33, mix(w0, w1, t) - 0.012, 0.), d3(m2.c[0] + 0.33, mix(w0, w1, t) + 0.012, 0.035),
                0.004);
        }
    }
    shell_slab(craft_on(b, c, CABIN), f, drawn_boxed(mem, -2.35, w0 - 0.1, 2.35, w1 + 0.1, 0.), -0.62, -0.60, 0.);
    // Mouldings across, following the crown, and turned pillars between the windows.
    SternWide wide = {half, top};
    FOR(Tup5, k2, {w0 - 0.22, 0.075, METAL}, {w1 + 0.20, 0.085, METAL}, {w0 - 0.95, 0.06, TRIM}) {
        double z = k2.a, r = k2.b;
        Stuff m = k2.c;
        double w2 = stern_wide(&wide, z) + 0.02;
        D3s ring = {0};
        for (size_t i4 = 0; i4 <= 12; i4++) {
            double u = (double)i4 / 6. - 1.;
            PUSH(mem, ring, stand_of(f, d3(u * w2, z + 0.05 * (1. - u * u), 0.06)));
        }
        shell_swept(craft_on(b, c, m), ring, drawn_boxed(mem, -r, -0.02, r, r, r * 0.4), f.z, false);
    }
    D3s crown = {0};
    for (size_t i4 = 0; i4 <= 20; i4++) {
        double u = (double)i4 / 10. - 1.;
        PUSH(mem, crown, stand_of(f, d3(u * (fabs(top.c[0]) + 0.02), top.c[1] + 0.62 * pow(most(1. - u * u, 0.), 0.8), 0.0)));
    }
    shell_swept(craft_on(b, c, METAL), crown, drawn_boxed(mem, -0.13, -0.05, 0.13, 0.07, 0.03), d3(0., 0., 1.), false);
    size_t n = craft_sides(b, 10, 2);
    for (size_t i5 = 0; i5 < 6; i5++) {
        double x = ((double)i5 - 2.5) * 0.92, v = f.z.c[0], v2 = f.z.c[1], v3 = f.z.c[2];
        shell_turned(craft_on(b, c, METAL), (Stand){stand_of(f, d3(x * 0.985, w0 - 0.14, 0.07)), f.x, d3(-v, -v2, -v3), f.y},
            THE(D2s, {{0.06, 0.}}, {{0.06, 0.08}}, {{0.030, 0.13}}, {{0.045, 0.55}}, {{0.028, 1.05}}, {{0.055, 1.14}}, {{0.055, 1.24}}), n);
    }
    // A name board without a name, and scrolls beside it.
    double y = top.c[1] - 0.22;
    shell_slab(craft_on(b, c, TRIM), f, drawn_round(mem, THE(D3s, {{-1.25, y - 0.17, 0.10}}, {{1.25, y - 0.17, 0.10}}, {{1.25, y + 0.17, 0.10}},
        {{-1.25, y + 0.17, 0.10}}), 3), 0.05, 0.10, 0.015);
    FOR(double, s, -1., 1.) {
        D3s ring = {0};
        for (size_t i6 = 0; i6 <= 26; i6++) {
            double t = (double)i6 / 26., a = t * 1.7 * TAU, r = 0.30 * (1. - 0.85 * t);
            PUSH(mem, ring, stand_of(f, d3(s * (1.75 - r * cos(a)), y + r * sin(a), 0.075)));
        }
        shell_tube_by(craft_on(b, c, METAL), ring, (Along){stern_by, NULL}, 6);
    }
    // Lanterns.
    FOR(double, x, -1.35, 0., 1.35) {
        double u = x / (fabs(top.c[0]) + 0.02);
        D3 p = stand_of(f, d3(x, top.c[1] + 0.62 * pow(1. - u * u, 0.8), 0.05));
        lantern(b, dadd(p, d3(0., 0.22, 0.42)));
        shell_tube(craft_on(b, c, METAL), drawn_curve(mem, THE(D3s, p, dadd(p, d3(0., 0.18, 0.05)), dadd(p, d3(0., 0.22, 0.42))), 4), 0.026, 7);
    }
}

static void lantern(Craft *b, D3 at) {
    Stand f = stand_at(at);
    size_t k = craft_sides(b, 12, 6);
    Shell *s = craft_on(b, "hull", METAL);
    shell_turned(s, f, THE(D2s, {{0.05, -0.04}}, {{0.15, 0.02}}, {{0.17, 0.05}}, {{0.12, 0.06}}), k);
    shell_turned(s, f, THE(D2s, {{0.12, 0.49}}, {{0.23, 0.50}}, {{0.23, 0.53}}, {{0.12, 0.62}}, {{0.09, 0.68}}, {{0.035, 0.72}}, {{0.05, 0.77}},
        {{0., 0.82}}), k);
    for (size_t i = 0; i < 6; i++) {
        double a = TAU * (double)i / 6.;
        shell_rod(s, stand_of(f, d3(0.142 * cos(a), 0.142 * sin(a), 0.05)), stand_of(f, d3(0.200 * cos(a), 0.200 * sin(a), 0.50)), 0.012, 5);
    }
    shell_hoop(craft_on(b, "hull", GLASS), f, THE(D2s, {{0.136, 0.055}}, {{0.194, 0.495}}), k);
    shell_turned(craft_on(b, "hull", LAMP), f, THE(D2s, {{0.05, 0.06}}, {{0.05, 0.20}}, {{0.03, 0.27}}, {{0., 0.32}}), 8);
}

static double decks_by(const void *of, double y) { (void)of; return deck_z(y); }

typedef struct { double ya; } DecksAft;
static double decks_aft(const void *of, double y) { const DecksAft *me = of; return keel_through(THE(D2s, {{me->ya, 7.42}}, {{14.2, 8.45}}), y); }

typedef struct { double yf; } DecksFore;
static double decks_fore(const void *of, double y) { const DecksFore *me = of; return keel_through(THE(D2s, {{-13.8, 8.18}}, {{me->yf, 7.62}}), y); }

typedef struct { const Keel *h; double y; } DecksW;
static double decks_w(const DecksW *me, double z) { return keel_reach(me->h, me->y, least(z, 6.8)) - 0.05; }

static D3 decks_skin(const void *of, D2 q) { (void)of; return d3(q.c[0], q.c[1], 0.); }

static void cask(Craft *b, D3 at, double r);
static void wheel(Craft *b, Stand f);

static void decks(Craft *b, const Keel *h) {
    Mem *mem = b->mem;
    const char *c = "hull";
    Reals hatch = KEPT(mem, Reals, -3.9, -1.7, 1.15, 0.);
    Reals small = KEPT(mem, Reals, 3.0, 4.2, 0.72, 0.);
    deck(b, h, d2(-11.6, 7.0), (Along){decks_by, NULL}, 0.12, THE(Realss, hatch, small));
    double ya = keel_at(h, AFT, 1.).c[1], yf = keel_at(h, FORE, 1.).c[1];
    DecksAft aft = {ya};
    DecksFore fore = {yf};
    deck(b, h, d2(ya, 13.95), (Along){decks_aft, &aft}, 0.02, (Realss){0});
    deck(b, h, d2(-13.45, yf), (Along){decks_fore, &fore}, 0.02, (Realss){0});
    // Gratings over the holds.
    FOR(Reals, o, hatch, small) {
        double z = deck_z((AT(o, 0) + AT(o, 1)) / 2.);
        FOR(Tup4, k, {d2(-AT(o, 2) - 0.12, AT(o, 0) - 0.12), d2(AT(o, 2) + 0.12, AT(o, 0))},
            {d2(-AT(o, 2) - 0.12, AT(o, 1)), d2(AT(o, 2) + 0.12, AT(o, 1) + 0.12)}, {d2(-AT(o, 2) - 0.12, AT(o, 0)), d2(-AT(o, 2), AT(o, 1))},
            {d2(AT(o, 2), AT(o, 0)), d2(AT(o, 2) + 0.12, AT(o, 1))}) {
            D2 lo = k.a, hi = k.b;
            shell_block(craft_on(b, c, WOOD), HERE, d3(lo.c[0], lo.c[1], z - 0.10), d3(hi.c[0], hi.c[1], z + 0.26), 0.02);
        }
        shell_block(craft_on(b, c, CABIN), HERE, d3(-AT(o, 2), AT(o, 0), z - 0.12), d3(AT(o, 2), AT(o, 1), z - 0.05), 0.);
        size_t m = place(round(AT(o, 2) * 2. / 0.17));
        for (size_t i = 1; i < m; i++) {
            double x = mix(-AT(o, 2), AT(o, 2), (double)i / (double)m);
            shell_block(craft_on(b, c, WOOD), HERE, d3(x - 0.03, AT(o, 0), z + 0.155), d3(x + 0.03, AT(o, 1), z + 0.225), 0.006);
        }
        m = place(round((AT(o, 1) - AT(o, 0)) / 0.17));
        for (size_t i2 = 1; i2 < m; i2++) {
            double y = mix(AT(o, 0), AT(o, 1), (double)i2 / (double)m);
            shell_block(craft_on(b, c, WOOD), HERE, d3(-AT(o, 2), y - 0.03, z + 0.15), d3(AT(o, 2), y + 0.03, z + 0.215), 0.006);
        }
    }
    // The walls under the high decks: doors in the after one that open.
    FOR(Tup6, k, {ya, decks_aft(&aft, ya), -1., true}, {yf, decks_fore(&fore, yf), 1., false}) {
        double y = k.a, top = k.b, face = k.c;
        bool holes = k.d;
        double z0 = deck_z(y);
        Stand f = (Stand){d3(0., y, 0.), d3(-face, 0., 0.), d3(0., 0., 1.), d3(0., face, 0.)};
        DecksW w = {h, y};
        D2s o2 = KEPT(mem, D2s, {{-decks_w(&w, z0), z0 - 0.05}}, {{decks_w(&w, z0), z0 - 0.05}}, {{decks_w(&w, 6.8), top - 0.03}},
            {{-decks_w(&w, 6.8), top - 0.03}});
        Outlines doors = {0};
        FOR(double, x, -1.15, 1.15) PUSH(mem, doors, drawn_boxed(mem, x - 0.42, z0 + 0.10, x + 0.42, z0 + 1.58, 0.02));
        shell_plate(craft_on(b, c, WOOD), f, o2, doors, 0.08, 0.012);
        shell_slab(craft_on(b, c, CABIN), f, drawn_boxed(mem, -2., z0, 2., top - 0.1, 0.), -0.72, -0.70, 0.);
        D3s ring = {0};
        for (size_t i = 0; i <= 10; i++) {
            double x2 = mix(-decks_w(&w, 6.8) - 0.1, decks_w(&w, 6.8) + 0.1, (double)i / 10.);
            PUSH(mem, ring, d3(x2, y + face * 0.05, top - 0.007 * x2 * x2 + 0.02));
        }
        shell_swept(craft_on(b, c, WOOD), ring, drawn_boxed(mem, -0.10, -0.13, 0.10, 0.05, 0.02), d3(0., 0., 1.), false);
        FOR(double, x2, -2.5, -0.55, 0.55, 2.5) shell_block(craft_on(b, c, TRIM), f, d3(x2 - 0.07, z0, 0.), d3(x2 + 0.07, top - 0.05, 0.05), 0.015);
        Reals said = KEPT(mem, Reals, -1.15, 1.15);
        for (size_t i2 = 0; i2 < said.n; i2++) {
            double x3 = AT(said, i2);
            bool left = stand_of(f, d3(x3, 0., 0.)).c[0] > 0.;
            const char *n = craft_name(mem, "%s_%s", holes ? "cabin_door" : "fore_door", left ? "l" : "r");
            double edge = x3 > 0. ? x3 + 0.41 : x3 - 0.41;
            craft_bone(b, n, c, stand_of(f, d3(edge, z0 + 0.1, 0.)), d3(0., 0., 1.));
            D2s o3 = AT(doors, i2);
            shell_plate(craft_on(b, n, PAINT), stand_move(f, d3(0., 0., -0.004)), car_drawn_in(mem, (Surf){decks_skin, NULL}, o3, 0.008), (Outlines){0},
                0.05, 0.006);
            FOR(D2, q, {{0.18, 0.72}}, {{0.82, 1.44}}) {
                double a = q.c[0], e = q.c[1];
                shell_plate(craft_on(b, n, TRIM), stand_move(f, d3(0., 0., 0.008)), drawn_boxed(mem, x3 - 0.28, z0 + a, x3 + 0.28, z0 + e, 0.02),
                    THE(Outlines, drawn_boxed(mem, x3 - 0.24, z0 + a + 0.04, x3 + 0.24, z0 + e - 0.04, 0.02)), 0.012, 0.004);
            }
            shell_stud(craft_on(b, n, METAL), stand_of(f, d3(x3 - sign_of(edge - x3) * 0.33, z0 + 0.80, 0.004)), f.z, 0.035, 10);
        }
        // A stair on each side of the after wall, one amidships forward.
        Reals l = holes ? KEPT(mem, Reals, -2.75, 2.75) : KEPT(mem, Reals, 0.);
        EACH(double, x3, l) {
            double wide = 0.36;
            D3 foot = d3(x3, y + face * 1.05, z0), head = d3(x3, y + face * 0.08, top);
            FOR(double, s, -1., 1.) {
                shell_swept(craft_on(b, c, WOOD), THE(D3s, dadd(foot, d3(s * wide, 0., 0.02)), dadd(head, d3(s * wide, 0., 0.))),
                    drawn_boxed(mem, -0.03, -0.11, 0.03, 0.11, 0.008), d3(0., 0., 1.), false);
            }
            for (size_t i3 = 1; i3 <= 6; i3++) {
                D3 p = dlerp(foot, head, (double)i3 / 7.);
                shell_block(craft_on(b, c, WOOD), stand_at(p), d3(-wide, -0.13, -0.02), d3(wide, 0.13, 0.02), 0.006);
            }
        }
        double w2 = decks_w(&w, 6.8);
        D2s gaps = holes ? KEPT(mem, D2s, {{-2.30, 2.30}}) : KEPT(mem, D2s, {{-w2 + 0.1, -0.45}}, {{0.45, w2 - 0.1}});
        EACH(D2, g, gaps) balusters(b, THE(D3s, {{g.c[0], y - face * 0.12, top + 0.02}}, {{g.c[1], y - face * 0.12, top + 0.02}}), 0.78, 0.30);
    }
    // ---- the helm: a wheel on its bone, a stand for the compass, a bell
    double y = 9.9, z = decks_aft(&aft, y);
    craft_bone(b, "helm", c, d3(0., y, z + 1.02), d3(0., 1., 0.));
    FOR(double, d, -0.34, 0.34) {
        shell_slab(craft_on(b, c, WOOD), (Stand){d3(0., y + d - 0.05, 0.), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)},
            drawn_round(mem, THE(D3s, {{-0.30, z, 0.02}}, {{0.30, z, 0.02}}, {{0.14, z + 1.12, 0.08}}, {{-0.14, z + 1.12, 0.08}}), 3), -0.10, 0.,
            0.02);
    }
    wheel(b, (Stand){d3(0., y - 0.52, z + 1.02), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)});
    shell_rod(craft_on(b, "helm", WOOD), d3(0., y - 0.56, z + 1.02), d3(0., y + 0.40, z + 1.02), 0.12, 14);
    D2s o2 = {0};
    for (size_t i = 0; i <= 20; i++) PUSH(mem, o2, d2(0.135 + 0.018 * fabs(sin((double)i * PI / 2.)), (double)i * 0.018));
    shell_hoop(craft_on(b, "helm", ROPE), stand_along(d3(0., y - 0.2, z + 1.02), d3(0., 1., 0.), d3(1., 0., 0.)), o2, 14);
    size_t n = craft_sides(b, 18, 2);
    shell_block(craft_on(b, c, WOOD), stand_at(d3(0., y - 1.75, z - 0.02)), d3(-0.30, -0.22, 0.), d3(0.30, 0.22, 0.92), 0.03);
    shell_turned(craft_on(b, c, METAL), stand_at(d3(0., y - 1.75, z + 0.90)), THE(D2s, {{0.17, -0.02}}, {{0.17, 0.05}}, {{0.15, 0.13}}, {{0.08, 0.20}},
        {{0., 0.22}}), n);
    D3 by = d3(0., yf + 0.25, decks_fore(&fore, yf) + 0.80);
    shell_turned(craft_on(b, c, METAL), stand_at(by), THE(D2s, {{0.20, -0.02}}, {{0.205, 0.}}, {{0.15, 0.06}}, {{0.115, 0.18}}, {{0.10, 0.28}},
        {{0.05, 0.33}}, {{0., 0.34}}), n);
    shell_rod(craft_on(b, c, METAL), dadd(by, d3(0., 0., 0.31)), dadd(by, d3(0., 0., 0.50)), 0.022, 8);   // what it hangs by
    FOR(double, s, -1., 1.) {
        shell_tube(craft_on(b, c, WOOD), drawn_curve(mem, THE(D3s, {{s * 0.34, by.c[1], decks_fore(&fore, yf)}}, {{s * 0.34, by.c[1], by.c[2] + 0.15}},
            {{s * 0.20, by.c[1], by.c[2] + 0.42}}, {{0., by.c[1], by.c[2] + 0.50}}), 4), 0.045, 8);
    }
    // The capstan with its bars, casks and coils.
    D3 p = d3(0., 5.05, deck_z(5.05));
    craft_bone(b, "capstan", c, p, d3(0., 0., 1.));
    size_t k2 = craft_sides(b, 16, 8);
    shell_turned(craft_on(b, "capstan", WOOD), stand_at(p), THE(D2s, {{0.52, 0.}}, {{0.52, 0.10}}, {{0.26, 0.18}}, {{0.22, 0.45}}, {{0.30, 0.72}},
        {{0.46, 0.78}}, {{0.46, 1.00}}, {{0.40, 1.05}}, {{0., 1.07}}), k2);
    for (size_t i2 = 0; i2 < 8; i2++) {
        double a = TAU * (double)i2 / 8., s2 = sin(a), q = cos(a);
        shell_swept(craft_on(b, "capstan", WOOD), THE(D3s, dadd(p, d3(q * 0.24, s2 * 0.24, 0.10)), dadd(p, d3(q * 0.29, s2 * 0.29, 0.74))),
            drawn_boxed(mem, -0.03, -0.05, 0.03, 0.05, 0.01), d3(q, s2, 0.), false);
        shell_block(craft_on(b, "capstan", TRIM), stand_along(dadd(p, d3(q * 0.44, s2 * 0.44, 0.89)), d3(q, s2, 0.), d3(0., 0., 1.)),
            d3(-0.045, -0.045, 0.), d3(0.045, 0.045, 0.024), 0.);
    }
    FOR(D3, p2, {{2.55, -5.2, 0.36}}, {{2.60, -4.38, 0.33}}, {{-2.70, 4.2, 0.36}}) {
        double x = p2.c[0], y2 = p2.c[1], r = p2.c[2];
        cask(b, d3(x, y2, deck_z(y2) - 0.04), r);
    }
    D2s said = KEPT(mem, D2s, {{1.2, 1.0}}, {{-1.2, 1.1}}, {{1.3, -7.3}}, {{-1.3, -7.2}}, {{-2.9, -2.6}}, {{3.0, 2.2}});
    for (size_t i3 = 0; i3 < said.n; i3++) {
        D2 q = AT(said, i3);
        double x = q.c[0], y2 = q.c[1];
        keel_coil(craft_on(b, c, ROPE), d3(x, y2, (y2 < yf ? decks_fore(&fore, y2) : deck_z(y2)) - 0.01), 0.34, 0.027, 6, (double)i3);
    }
}

typedef struct { double r; } CaskBulge;
static double cask_bulge(const CaskBulge *me, double t) { return me->r * (1. - 0.18 * power(2. * t - 1., 2)); }

static void cask(Craft *b, D3 at, double r) {
    Mem *mem = b->mem;
    Stand f = stand_at(at);
    size_t k = craft_sides(b, 18, 6);
    CaskBulge bulge = {r};
    double tall = r * 2.5;
    D2s o = {0};
    for (size_t i = 0; i <= 8; i++) PUSH(mem, o, d2(cask_bulge(&bulge, (double)i / 8.), tall * (double)i / 8.));
    APPEND(mem, o, THE(D2s, {{cask_bulge(&bulge, 1.) - 0.03, tall}}, {{cask_bulge(&bulge, 1.) - 0.035, tall - 0.04}}, {{0., tall - 0.04}}));
    shell_turned(craft_on(b, "hull", WOOD), f, o, k);
    FOR(double, t, 0.06, 0.28, 0.72, 0.94) {
        shell_hoop(craft_on(b, "hull", STEEL), f, THE(D2s, {{cask_bulge(&bulge, t - 0.035) + 0.001, tall * (t - 0.035)}},
            {{cask_bulge(&bulge, t - 0.035) + 0.008, tall * (t - 0.033)}}, {{cask_bulge(&bulge, t + 0.035) + 0.008, tall * (t + 0.033)}},
            {{cask_bulge(&bulge, t + 0.035) + 0.001, tall * (t + 0.035)}}), k);
    }
}

/// The wheel she is steered by, looking along a frame's z.
static void wheel(Craft *b, Stand f) {
    Mem *mem = b->mem;
    size_t n = craft_sides(b, 32, 8);
    Shell *w = craft_on(b, "helm", WOOD);
    shell_hoop(w, f, THE(D2s, {{0.52, -0.045}}, {{0.64, -0.045}}, {{0.66, -0.03}}, {{0.66, 0.03}}, {{0.64, 0.045}}, {{0.52, 0.045}}, {{0.505, 0.03}},
        {{0.505, -0.03}}, {{0.52, -0.045}}), n);
    shell_turned(w, f, THE(D2s, {{0.17, -0.08}}, {{0.18, -0.06}}, {{0.18, 0.06}}, {{0.15, 0.08}}), 16);
    for (size_t i = 0; i < 8; i++) {
        double a = TAU * (double)i / 8. + 0.2;
        D3 d = dadd(dmul(f.x, cos(a)), dmul(f.y, sin(a)));
        shell_turned(w, stand_along(f.o, d, f.z), THE(D2s, {{0.032, 0.15}}, {{0.032, 0.19}}, {{0.020, 0.22}}, {{0.030, 0.34}}, {{0.020, 0.46}},
            {{0.030, 0.50}}, {{0.030, 0.68}}, {{0.018, 0.70}}, {{0.030, 0.79}}, {{0.024, 0.88}}, {{0.010, 0.91}}), 8);
    }
    Shell *m = craft_on(b, "helm", METAL);
    D2s o = {0};
    FOR(D2, q, {{0.605, 0.045}}, {{0.604, 0.052}}, {{0.556, 0.052}}, {{0.555, 0.045}}) PUSH(mem, o, q);
    shell_hoop(m, f, o, n);
    shell_turned(m, f, THE(D2s, {{0.11, 0.08}}, {{0.105, 0.10}}, {{0.05, 0.12}}, {{0., 0.125}}), 16);
}

typedef struct { double ty; } MastAt;
static D2 mast_at(const MastAt *me, size_t i) {
    double t = me->ty + 0.012 + (double)i * 0.0265, v = t > AFT ? 1.02 : t < FORE ? 0.99 : 0.965;
    return d2(t, v);
}

typedef struct { double thick; } MastBy;
static double mast_by(const void *of, double t) { const MastBy *me = of; return me->thick * (1. - 0.55 * pow(fabs(2. * t - 1.), 1.6)); }

typedef struct { double wide; double head2; double foot_y; D3 at2; double thick; double belly; double low; double tall; } MastCloth;
static D3 mast_cloth(const MastCloth *me, double u, double v) {
    double x = 2. * u - 1., w = mix(me->wide, me->head2, v) * (1. - 0.055 * sin(PI * v)), round_ = most(1. - x * x, 0.);
    double fill = pow(round_, 0.62) * pow(most(sin(pow(v, 0.9) * PI * 0.985 + 0.05), 0.), 0.62) * mix(1.12, 0.86, v);
    // Drawn into folds toward its lower corners.
    double pull = 0.055 * power(1. - v, 2) * sin(fabs(x) * 9. + v * 7.) * power(fabs(x), 2) * sqrt(round_);
    return d3(x * w, mix(me->foot_y, me->at2.c[1] - me->thick * 0.6, v) - me->belly * fill + pull,
        me->low + me->tall * v + 0.13 * me->tall * round_ * power(1. - v, 5));
}

typedef struct { const MastCloth *cloth; } MastSkin;
static D3 mast_skin(const void *of, D2 at) { const MastSkin *me = of; double u = at.c[0], v = at.c[1]; return mast_cloth(me->cloth, u, v); }

static void rungs(Craft *b, Edgeds l, double from, double to, double apart);

static void mast(Craft *b, const Keel *h, const Mast *m) {
    Mem *mem = b->mem;
    const char *c = "hull";
    size_t k = craft_sides(b, 14, 2);
    double y = m->y, foot = 5.4, t0 = m->top.c[0], t1 = m->top.c[1], t2 = m->top.c[2], r = m->r;
    shell_turned(craft_on(b, c, WOOD), stand_at(d3(0., y, 0.)), THE(D2s, {{r * 1.05, foot}}, {{r, mix(foot, t0, 0.4)}}, {{r * 0.80, t0}}), k);
    for (size_t i = 0; i < 5; i++) {
        double z = mix(9.6, t0 - 2.4, (double)i / 4.), q = r * mix(1., 0.82, (z - foot) / (t0 - foot));
        shell_hoop(craft_on(b, c, TRIM), stand_at(d3(0., y, z)), THE(D2s, {{q - 0.01, -0.09}}, {{q + 0.022, -0.08}}, {{q + 0.022, 0.08}}, {{q - 0.01,
            0.09}}), k);
    }
    D3 up = d3(0., y - r * 1.9, 0.);
    shell_turned(craft_on(b, c, WOOD), stand_at(up), THE(D2s, {{r * 0.55, t0 - 2.1}}, {{r * 0.62, t0 - 1.9}}, {{r * 0.58, t0}}, {{r * 0.42, t1}}), k);
    shell_turned(craft_on(b, c, WOOD), stand_at(d3(0., y - r * 1.0, 0.)), THE(D2s, {{r * 0.36, t1 - 1.1}}, {{r * 0.36, t1}}, {{r * 0.18, t2 - 0.1}},
        {{r * 0.30, t2 - 0.06}}, {{r * 0.30, t2 + 0.02}}, {{0., t2 + 0.08}}), k);
    FOR(D3, p, {{t0 - 0.06, y + r, y - r * 2.7}}, {{t1 - 0.05, y - r * 2.5, y - r * 0.5}}) {
        double z = p.c[0], a = p.c[1], e = p.c[2];
        shell_block(craft_on(b, c, TRIM), HERE, d3(-r * 1.05, least(a, e), z - 0.12), d3(r * 1.05, most(a, e), z + 0.10), 0.03);
    }
    // The platform round its head.
    double z = t0 - 2.05, w = r * 5.2;
    D2s o = drawn_round(mem, THE(D3s, {{-w, y + w * 0.62, 0.06}}, {{-w, y - w * 0.35, w * 0.5}}, {{-w * 0.45, y - w * 0.92, w * 0.5}},
        {{w * 0.45, y - w * 0.92, w * 0.5}}, {{w, y - w * 0.35, w * 0.5}}, {{w, y + w * 0.62, 0.06}}), 5);
    shell_slab(craft_on(b, c, WOOD), stand_at(d3(0., 0., z)), o, 0., 0.09, 0.015);
    D3s ring = {0};
    D2s l = drawn_walked(mem, o, 0.5);
    EACH(D2, q, l) PUSH(mem, ring, d3(q.c[0], q.c[1], z + 0.10));
    shell_swept(craft_on(b, c, TRIM), ring, drawn_boxed(mem, -0.03, -0.05, 0.03, 0.07, 0.01), d3(0., 0., 1.), true);
    FOR(double, x, -r * 1.4, r * 1.4) {
        shell_block(craft_on(b, c, WOOD), HERE, d3(x - 0.06, y - w * 0.85, z - 0.16), d3(x + 0.06, y + w * 0.55, z), 0.015);
    }
    // Rope ladders to both platforms from boards on the hull's side.
    double ty = keel_seen(h, y, 6.6).c[0];
    size_t count = craft_is(m->name, "mizzen") ? 4 : 6;
    Craft *half = craft_half(b);
    MastAt at = {ty};
    D2 a = mast_at(&at, 0), e = mast_at(&at, count - 1);
    Edgeds l2 = {0};
    for (size_t i2 = 0; i2 <= 8; i2++) {
        double t = mix(a.c[0] - 0.012, e.c[0] + 0.012, (double)i2 / 8.);
        D3 o2 = keel_out(h, t, 0.95);
        PUSH(mem, l2, (Edged){keel_off(h, t, a.c[1], 0.), dunit(d3(o2.c[0], o2.c[1], 0.))});
    }
    keel_ribbon(craft_on(half, c, TRIM), l2, drawn_boxed(mem, -0.05, 0., 0.05, 0.52, 0.015), false);
    D3 head = d3(r * 0.6, y, t0 - 2.0);
    Edgeds lines = {0};
    for (size_t i3 = 0; i3 < count; i3++) {
        D2 q2 = mast_at(&at, i3);
        double t = q2.c[0];
        D3 o2 = keel_out(h, t, 0.95);
        PUSH(mem, lines, (Edged){dadd(dmad(keel_at(h, t, a.c[1]), dunit(d3(o2.c[0], o2.c[1], 0.)), 0.44), d3(0., 0., 0.10)),
            dadd(head, d3(0., -0.1 + 0.05 * (double)i3, 0.))});
    }
    EACH(Edged, l3, lines) {
        D3 p2 = l3.at, q2 = l3.out, d = dunit(dsub(q2, p2));
        FOR(double, s, 0.10, 0.62) {
            shell_turned(craft_on(half, c, TRIM), stand_along(dadd(dmad(p2, d, s), d3(-0.045, 0., 0.)), d3(1., 0., 0.), d3(0., 1., 0.)),
                THE(D2s, {{0.05, 0.}}, {{0.105, 0.02}}, {{0.115, 0.045}}, {{0.105, 0.07}}, {{0.05, 0.09}}), 8);
        }
        FOR(double, x2, -0.05, 0., 0.05) {
            D3 s2 = d3(0., x2, 0.);
            rope(half, c, dadd(dmad(p2, d, 0.12), s2), dadd(dmad(p2, d, 0.60), s2), 0.012, 0.);
        }
        D2 q3 = keel_seen(h, p2.c[1], p2.c[2] - 0.95);
        shell_tube(craft_on(half, c, STEEL), THE(D3s, dmad(p2, d, 0.05), keel_off(h, q3.c[0], q3.c[1], 0.10)), 0.022, 5);
        rope(half, c, dmad(p2, d, 0.66), q2, 0.026, 0.);
    }
    rungs(half, lines, 0.09, 0.95, 0.42);
    // From the platform's edge to the next head.
    Edgeds lines2 = {0};
    for (size_t i4 = 0; i4 < 3; i4++) {
        PUSH(mem, lines2, (Edged){d3(w * 0.97, y - w * 0.10 + w * 0.30 * (double)i4, z + 0.12), d3(r * 0.4, up.c[1], t1 - 0.9)});
    }
    EACH(Edged, l4, lines2) {
        D3 p2 = l4.at, q2 = l4.out;
        rope(half, c, p2, q2, 0.018, 0.);
        rope(half, c, dadd(p2, d3(0., 0., -0.1)), d3(r * 0.9, y, z - 1.5), 0.018, 0.);
    }
    rungs(half, lines2, 0.06, 0.93, 0.42);
    // Stays aft.
    D3 p2 = keel_at(h, least(ty + 0.03 + (double)count * 0.0275, 0.99), 1.0);
    rope(half, c, dadd(p2, d3(0.1, 0., 0.1)), d3(0.05, up.c[1], t1 - 0.7), 0.024, 0.);
    rope(half, c, dadd(p2, d3(0.1, 0.25, 0.1)), d3(0.05, y - r, t2 - 0.7), 0.018, 0.);
    craft_pair(b, half);
    // Stays forward.
    if (!craft_is(m->name, "fore")) {
        Masts all = masts(mem);
        Mast fwd = AT(all, craft_is(m->name, "main") ? 0 : 1);
        rope(b, c, d3(0., y - r, t0 - 1.9), d3(0., fwd.y + 0.6, craft_is(m->name, "main") ? 6.2 : 6.0), 0.040, 0.);
        rope(b, c, d3(0., y - r * 2., t1 - 0.8), d3(0., fwd.y, fwd.top.c[0] - 1.9), 0.028, 0.);
        rope(b, c, d3(0., y - r, t2 - 0.7), d3(0., fwd.y, fwd.top.c[1] - 0.8), 0.020, 0.);
    }
    // ---- yards, each with its sail on one bone
    Names names = KEPT(mem, Names, "lower", "top", "topgallant");
    for (size_t i5 = 0; i5 < m->yards.n; i5++) {
        D2 q2 = AT(m->yards, i5);
        const char *bone = craft_name(mem, "yard_%s_%s", m->name, AT(names, i5));
        D3 at2 = d3(0., y - r * PICK(double, i5, 1.0, 1.9, 1.0) - PICK(double, i5, 0.52, 0.42, 0.30), q2.c[0]);
        craft_bone(b, bone, c, d3(0., y, q2.c[0]), d3(0., 0., 1.));
        size_t n = craft_sides(b, 12, 2);
        double thick = q2.c[1] * 0.031;
        D3s ring2 = {0};
        for (size_t k2 = 0; k2 <= 8; k2++) PUSH(mem, ring2, dadd(at2, d3(mix(-q2.c[1], q2.c[1], (double)k2 / 8.), 0., 0.)));
        MastBy of_ = {thick};
        shell_tube_by(craft_on(b, bone, WOOD), ring2, (Along){mast_by, &of_}, n);
        FOR(double, x2, -0.30, 0.30) {
            shell_hoop(craft_on(b, bone, TRIM), stand_axle(dadd(at2, d3(x2 * q2.c[1] - 0.05, 0., 0.))),
                THE(D2s, {{thick * 0.8, 0.}}, {{thick * 1.02, 0.01}}, {{thick * 1.02, 0.09}}, {{thick * 0.8, 0.10}}), n);
        }
        // What holds it to the mast, the ropes that hold its ends up, and one to stand on under it.
        shell_tube(craft_on(b, bone, STEEL), THE(D3s, dadd(at2, d3(0., 0., 0.)), {{0., y - r * PICK(double, i5, 0.6, 1.9, 1.0), q2.c[0] + 0.05}}),
            0.05, 6);
        double hold = PICK(double, i5, m->top.c[0] - 0.2, m->top.c[1] - 0.2, m->top.c[2] - 0.3);
        FOR(double, s, -1., 1.) {
            rope(b, bone, dadd(at2, d3(s * q2.c[1] * 0.96, 0., thick * 0.4)), d3(0., at2.c[1] + 0.2, hold), 0.016, 0.);
            for (size_t k3 = 0; k3 < 3; k3++) {
                double a2 = mix(0.06, 0.94, (double)k3 / 3.), e2 = mix(0.06, 0.94, (double)(k3 + 1) / 3.);
                rope(b, bone, dadd(at2, d3(s * q2.c[1] * a2, 0.10, -thick)), dadd(at2, d3(s * q2.c[1] * e2, 0.10, -thick)), 0.013, 0.42);
            }
        }
        if (i5 == 0 && !m->course) continue;
        // Its cloth: bellied forward, its foot drawn out to the yard under it.
        D2 q3 = i5 == 0 ? d2(m->foot, q2.c[1] * 0.93) : d2(AT(m->yards, i5 - 1).c[0] + 0.42, AT(m->yards, i5 - 1).c[1] * 0.90);
        double low = q3.c[0], wide = q3.c[1], head2 = q2.c[1] * 0.90, foot_y = i5 == 0 ? at2.c[1] - 0.55 : at2.c[1] - 0.12;
        double top = q2.c[0] - thick * 1.1, tall = top - low, belly = 0.24 * least(tall, 6.5);
        MastCloth cloth = {wide, head2, foot_y, at2, thick, belly, low, tall};
        // Outward is forward: seen from ahead its left is the picture's right.
        MastSkin of2 = {&cloth};
        sail(b, bone, (Surf){mast_skin, &of2}, THE(Spots, 20, 16), i5 == 1 ? KEPT(mem, Reals, 0.62, 0.76, 0.88) : i5 == 0 ? KEPT(mem, Reals,
            0.86) : (Reals){0});
        FOR(double, s2, -1., 1.) {
            D3 p3 = mast_cloth(&cloth, s2 > 0. ? 1. : 0., 0.);
            if (i5 == 0) {
                rope(b, bone, p3, d3(s2 * (wide * 0.62), y + 4.2, 7.2), 0.022, 0.1);
            } else {
                rope(b, bone, p3, d3(s2 * AT(m->yards, i5 - 1).c[1] * 0.95, at2.c[1], AT(m->yards, i5 - 1).c[0] + 0.12), 0.018, 0.);
            }
        }
        // Lashed to it all along.
        for (size_t k3 = 0; k3 <= 16; k3++) {
            double u = (double)k3 / 16.;
            D3 p3 = mast_cloth(&cloth, u, 1.);
            double t = thick * (1. - 0.55 * pow(fabs(2. * u - 1.), 1.6));
            shell_hoop(craft_on(b, bone, ROPE), stand_axle(d3(p3.c[0], at2.c[1], q2.c[0])), KEPT(mem, D2s, {{t, 0.}}, {{t + 0.016, 0.012}}, {{t,
                0.030}}), 8);
        }
    }
}

/// The steps of a rope ladder across its lines.
static void rungs(Craft *b, Edgeds l, double from, double to, double apart) {
    double long_ = dlen(dsub(AT(l, 0).out, AT(l, 0).at));
    size_t n = place((to - from) * long_ / apart / sqrt(b->coarse));
    for (size_t i = 0; i <= n; i++) {
        double t = mix(from, to, (double)i / (double)n);
        for (size_t w = 0; w < l.n - 1; w++) {
            shell_tube(craft_on(b, "hull", ROPE), THE(D3s, dlerp(AT(l, w).at, AT(l, w).out, t), dlerp(AT(l, w + 1).at, AT(l, w + 1).out, t)), 0.011, 3);
        }
    }
}

/// Its inside where planks are gone: dark boards behind ribs.
void ship_liner(Craft *b) {
    Mem *mem = b->mem;
    Keel h = ship_hull(mem);
    size_t n = craft_sides(b, 30, 1);
    Craft *half = craft_half(b);
    Rings rings = {0};
    for (size_t i = 0; i <= n; i++) {
        double t = mix(0.03, 0.985, (double)i / (double)n);
        D3s ring = {0};
        for (size_t k = 14 + 1; k-- > 0;) PUSH(mem, ring, keel_off(&h, t, 0.02 + 0.96 * (double)k / 14., -0.44));
        PUSH(mem, rings, ring);
    }
    shell_loft(craft_on(half, "hull", CABIN), rings, false, false, false);
    for (size_t i2 = 0; i2 < 40; i2++) {
        keel_rib(&h, craft_on(half, "hull", DECK), 0.05 + 0.92 * (double)i2 / 39., d2(0.05, 0.98), 12, 0.16, 0.20, -0.02);
    }
    craft_pair(b, half);
}
