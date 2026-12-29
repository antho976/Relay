// A rowing boat, clinker built: planks that lap over one another on steamed ribs, thwarts, oars in their rowlocks and a
// rudder with its tiller.
// The C of src/vehicle/boat.rs.
#include "vehicle/parts.h"
#include "vehicle/keel.h"

static Keel hull(Mem *mem) {
    return (Keel){.half = KEPT(mem, D2s, {{0., 0.020}}, {{0.10, 0.235}}, {{0.25, 0.485}}, {{0.42, 0.655}}, {{0.60, 0.705}}, {{0.80, 0.665}},
        {{1., 0.520}}), .keel = KEPT(mem, D2s, {{0., 0.135}}, {{0.12, 0.085}}, {{0.35, 0.058}}, {{0.70, 0.058}}, {{1., 0.095}}),
        .rail = KEPT(mem, D2s, {{0., 0.800}}, {{0.20, 0.645}}, {{0.45, 0.545}}, {{0.65, 0.530}}, {{0.85, 0.570}}, {{1., 0.635}}),
        .vee = KEPT(mem, D2s, {{0., 1.}}, {{0.12, 0.86}}, {{0.35, 0.42}}, {{0.60, 0.30}}, {{0.85, 0.36}}, {{1., 0.42}}),
        .bow = KEPT(mem, D2s, {{0.0, -1.60}}, {{0.13, -1.70}}, {{0.30, -1.835}}, {{0.55, -1.925}}, {{0.90, -1.965}}),
        .stern = KEPT(mem, D2s, {{0., 1.70}}, {{1., 1.90}}), .full = 2.35, .lean = 0.};
}

static const size_t STRAKES = 7;
static const double THICK = 0.009;

static double rowing_edge(size_t i, double t) { double v = (double)i / (double)STRAKES; return 0.015 + 0.985 * mix(v, pow(v, 0.92), t); }

typedef struct { size_t i; double lap; } RowingBy;
static double rowing_by(const void *of, double t) { const RowingBy *me = of; return rowing_edge(me->i, t) - me->lap; }

typedef struct { size_t i; } RowingBy2;
static double rowing_by2(const void *of, double t) { const RowingBy2 *me = of; return rowing_edge(me->i + 1, t); }

typedef struct { Mem *mem; size_t n; Keel h; } RowingRail;
static void rowing_rail(const RowingRail *me, Shell *s, double a, double z, double w, double tall) {
    Edgeds l = {0};
    for (size_t k = 0; k <= me->n; k++) {
        double t = mix(0.012, 0.995, (double)k / (double)me->n);
        D3 o = keel_out(&me->h, t, 1.);
        o = dunit(d3(o.c[0], o.c[1], 0.));
        PUSH(me->mem, l, (Edged){dadd(dmad(keel_at(&me->h, t, 1.), o, a), d3(0., 0., z)), o});
    }
    keel_ribbon(s, l, drawn_boxed(me->mem, -tall / 2., -w / 2., tall / 2., w / 2., 0.006), false);
}

static double rowing_by3(const void *of, double t) { (void)of; return 0.0085 - 0.0025 * fabs(2. * t - 1.); }

typedef struct { Stand f; } RowingOn;
static D2 rowing_on(const RowingOn *me, D3 p) { D3 d = dsub(p, me->f.o); return d2(ddot(d, me->f.x), ddot(d, me->f.y)); }

typedef struct { Keel h; } RowingW;
static D2 rowing_w(const RowingW *me, double t) { D3 p = keel_at(&me->h, t, 1.); return d2(p.c[0] - 0.012, p.c[1]); }

typedef struct { Keel h; double seat; } RowingE;
static double rowing_e(const RowingE *me, double y) { return keel_reach(&me->h, y, me->seat + 0.01) - 0.010; }

typedef struct { Keel h; double z; double x2; } RowingFits;
static bool rowing_fits(const RowingFits *me, double y) { return keel_reach(&me->h, y, me->z + 0.004) > fabs(me->x2) + 0.066; }

static D2s rowing_cut(const void *of, Mem *mem, double t) {
    (void)of;
    double r = mix(0.021, 0.013, ease(0.1, 0.8, t)) + 0.005 * ease(0.93, 0.97, t);
    return drawn_round(mem, THE(D3s, {{-r, -r, r * 0.7}}, {{r, -r, r * 0.7}}, {{r, r, r * 0.7}}, {{-r, r, r * 0.7}}), 2);
}

static void oar(Craft *b, const char *bone, Stand f);

void boat_rowing(Craft *b) {
    Mem *mem = b->mem;
    Keel h = hull(mem);
    const char *c = "hull";
    craft_bone(b, c, "root", d3(0., 0., 0.30), d3(0., 0., 1.));
    size_t n = craft_sides(b, 30, 1);
    Craft *half = craft_half(b);
    for (size_t i = 0; i < STRAKES; i++) {
        Shell skin = (Shell){.mem = mem};
        Shell inner = (Shell){.mem = mem};
        double lap = i == 0 ? 0. : 0.024;
        // The top one and what goes under water have colours of their own.
        RowingBy of_ = {i, lap};
        RowingBy2 of2 = {i};
        keel_plank(&h, &skin, &inner, (Along){rowing_by, &of_}, (Along){rowing_by2, &of2}, d2(0.004, 0.999), n, d2(i == 0 ? 0. : THICK, 0.),
            d2(2. * THICK, THICK), 0.0025);
        shell_add(craft_on(half, c, i + 1 == STRAKES ? SECOND : PAINT), &skin);
        shell_add(craft_on(half, c, WOOD), &inner);
    }
    // Ribs, and the copper that holds the planks to them.
    size_t k = craft_sides(half, 12, 1);
    for (size_t i2 = 0; i2 < 17; i2++) {
        double t = 0.10 + 0.86 * (double)i2 / 16.;
        keel_rib(&h, craft_on(half, c, WOOD), t, d2(0.05, 0.99), k, 0.022, 0.013, -0.0005);
        if (half->coarse < 1.5) {
            for (size_t j = 1; j < STRAKES; j++) {
                double v = rowing_edge(j, t) - 0.010;
                shell_stud(craft_on(half, c, METAL), keel_off(&h, t, v, THICK * 1.9), keel_out(&h, t, v), 0.0052, 7);
            }
        }
    }
    // Rails outside and in, along the top.
    RowingRail rail = {mem, n, h};
    rowing_rail(&rail, craft_on(half, c, WOOD), 0.023, -0.010, 0.026, 0.040);
    rowing_rail(&rail, craft_on(half, c, WOOD), -0.022, -0.006, 0.024, 0.032);
    // Stringers under the thwarts.
    Edgeds l = {0};
    for (size_t k2 = 0; k2 <= n; k2++) {
        double y = mix(-1.35, 1.62, (double)k2 / (double)n);
        D2 q = keel_seen(&h, y, 0.317);
        PUSH(mem, l, (Edged){keel_off(&h, q.c[0], q.c[1], -0.020), keel_out(&h, q.c[0], q.c[1])});
    }
    keel_ribbon(craft_on(half, c, WOOD), l, drawn_boxed(mem, -0.018, -0.008, 0.018, 0.007, 0.003), false);
    // The rowlock in its block, the oar through it.
    double y = 0.30;
    D2 q = keel_seen(&h, y, keel_through(h.rail, 0.59) - 0.002);
    D3 g = keel_at(&h, q.c[0], 1.);
    double top = g.c[2] + 0.044;
    shell_block(craft_on(half, c, WOOD), stand_at(d3(g.c[0] - 0.002, y, g.c[2] + 0.026)), d3(-0.034, -0.13, -0.018), d3(0.036, 0.13, 0.016), 0.008);
    shell_block(craft_on(half, c, METAL), stand_at(d3(g.c[0], y, top)), d3(-0.020, -0.045, -0.004), d3(0.020, 0.045, 0.004), 0.002);
    FOR(double, y2, y - 0.033, y + 0.033) shell_stud(craft_on(half, c, METAL), d3(g.c[0], y2, top + 0.0035), d3(0., 0., 1.), 0.0055, 8);
    D3 lock = d3(g.c[0], y, top + 0.052);
    craft_bone(half, "rowlock_l", c, d3(g.c[0], y, top), d3(0., 0., 1.));
    Shell *s = craft_on(half, "rowlock_l", METAL);
    shell_rod(s, d3(g.c[0], y, top - 0.02), d3(g.c[0], y, top + 0.022), 0.0085, 10);
    shell_hoop(s, stand_at(d3(g.c[0], y, top + 0.004)), THE(D2s, {{0.009, 0.}}, {{0.016, 0.001}}, {{0.016, 0.006}}, {{0.009, 0.007}}), 12);
    shell_tube_by(s, drawn_curve(mem, THE(D3s, {{g.c[0], y - 0.050, top + 0.092}}, {{g.c[0], y - 0.036, top + 0.078}},
        {{g.c[0], y - 0.030, top + 0.048}}, {{g.c[0], y, top + 0.020}}, {{g.c[0], y + 0.030, top + 0.048}}, {{g.c[0], y + 0.036, top + 0.078}},
        {{g.c[0], y + 0.050, top + 0.092}}), 4), (Along){rowing_by3, NULL}, 8);
    craft_bone(half, "oar_l", "rowlock_l", lock, d3(0., 1., 0.));
    oar(half, "oar_l", stand_along(lock, d3(0.955, 0.16, -0.235), d3(0., 1., 0.)));
    craft_point(half, "grip_l", "oar_l", d3(lock.c[0] - 0.60, y - 0.1, lock.c[2] + 0.15), d3(0., 0., 0.));
    craft_pair(b, half);
    // ---- keel and stem in one curve, the stern board, knees at both ends
    D3s l2 = {0};
    for (size_t k3 = 0; k3 <= n; k3++) { D3 p = keel_at(&h, 1. - (double)k3 / (double)n, 0.); PUSH(mem, l2, d3(0., p.c[1], p.c[2])); }
    double z0 = LAST(l2).c[2], top2 = keel_at(&h, 0., 1.).c[2] + 0.075;
    for (size_t k4 = 1; k4 <= 10; k4++) { double z = mix(z0, top2, (double)k4 / 10.); PUSH(mem, l2, d3(0., keel_through(h.bow, z), z)); }
    size_t m = l2.n;
    Edgeds way = {0};
    for (size_t i3 = 0; i3 < m; i3++) {
        size_t i4 = i3 + 1, i5 = m - 1;
        D3 w = dunit(dsub(AT(l2, i4 < i5 ? i4 : i5), AT(l2, i3 > 1 ? i3 - 1 : 0)));
        PUSH(mem, way, (Edged){AT(l2, i3), dcross(w, d3(-1., 0., 0.))});
    }
    keel_ribbon(craft_on(b, c, WOOD), way, drawn_boxed(mem, -0.024, -0.030, 0.024, 0.048, 0.007), false);
    keel_ribbon(craft_on(b, c, METAL), PART(way, m - 9, m - 1), drawn_boxed(mem, -0.010, 0.046, 0.010, 0.051, 0.001), false);
    double r = (keel_through(h.stern, 1.) - keel_through(h.stern, 0.)) / 1.;
    Stand f = (Stand){d3(0., keel_through(h.stern, 0.), 0.), d3(-1., 0., 0.), dunit(d3(0., r, 1.)), dunit(d3(0., 1., -r))};
    RowingOn on = {f};
    size_t k5 = 16;
    D2s side = {0};
    for (size_t i4 = 0; i4 <= k5; i4++) PUSH(mem, side, rowing_on(&on, keel_off(&h, 1., 0.015 + 0.985 * (double)i4 / (double)k5, 0.004)));
    D2s o = {0};
    for (size_t j = side.n; j--;) { D2 q2 = AT(side, j); PUSH(mem, o, d2(-q2.c[0], q2.c[1])); }
    APPEND(mem, o, PART(side, 1, side.n));
    D2 a = AT(side, k5), e = d2(-AT(side, k5).c[0], AT(side, k5).c[1]);
    for (size_t i5 = 1; i5 < 12; i5++) {
        double t = (double)i5 / 12., u = 2. * t - 1.;
        PUSH(mem, o, d2(mix(a.c[0], e.c[0], t), a.c[1] + 0.055 * (1. - u * u) - (fabs(u) < 0.22 ? 0.045 * (1. - power(u / 0.22, 4)) : 0.)));
    }
    shell_plate(craft_on(b, c, WOOD), stand_move(f, d3(0., 0., 0.012)), o, (Outlines){0}, 0.030, 0.004);
    Shell *st = craft_on(b, c, METAL);
    FOR(double, x, -0.30, 0.30) {
        shell_block(st, stand_move(f, d3(x, 0.47, 0.012)), d3(-0.05, -0.012, 0.), d3(0.05, 0.012, 0.004), 0.0015);
        D3s ring = {0};
        for (size_t i6 = 0; i6 <= 12; i6++) {
            double a2 = PI * (double)i6 / 12.;
            PUSH(mem, ring, stand_of(f, d3(x + 0.028 * cos(a2), 0.47 - 0.034 * sin(a2), 0.022)));
        }
        shell_tube(st, ring, 0.0055, 7);
    }
    // The breasthook in the bow with the ring in it.
    double z = keel_at(&h, 0.04, 1.).c[2] - 0.022;
    RowingW w = {h};
    D2s hook = KEPT(mem, D2s, rowing_w(&w, 0.02), rowing_w(&w, 0.055), rowing_w(&w, 0.10));
    o = AGAIN(mem, hook);
    PUSH(mem, o, d2(0., AT(hook, 2).c[1] - 0.06));
    for (size_t j2 = hook.n; j2--;) { D2 q2 = AT(hook, j2); PUSH(mem, o, d2(-q2.c[0], q2.c[1])); }
    shell_plate(craft_on(b, c, WOOD), stand_at(d3(0., 0., z + 0.022)), o, (Outlines){0}, 0.024, 0.003);
    // ---- thwarts, each with its knees, and the bench round the stern
    double seat = 0.336;
    FOR(D2, q2, {{-0.62, 0.21}}, {{0.02, 0.23}}, {{1.42, 0.36}}) {
        double y3 = q2.c[0], wide = q2.c[1];
        RowingE e2 = {h, seat};
        double y0 = y3 - wide / 2., y1 = y3 + wide / 2.;
        size_t planks = wide > 0.3 ? 2 : 1;
        for (size_t i6 = 0; i6 < planks; i6++) {
            double p = mix(y0, y1, (double)i6 / (double)planks) + 0.003, q3 = mix(y0, y1, (double)(i6 + 1) / (double)planks) - 0.003;
            shell_slab(craft_on(b, c, DECK), stand_at(d3(0., 0., seat)), THE(D2s, {{-rowing_e(&e2, p), p}}, {{rowing_e(&e2, p), p}}, {{rowing_e(&e2,
                q3), q3}}, {{-rowing_e(&e2, q3), q3}}), 0., 0.026, 0.005);
        }
        if (wide > 0.3) continue;
        Craft *half2 = craft_half(b);
        FOR(double, y4, y0 + 0.035, y1 - 0.035) {
            D2s line = {0};
            for (size_t i7 = 0; i7 <= 6; i7++) {
                double z2 = mix(seat + 0.026, keel_at(&h, keel_seen(&h, y4, 0.4).c[0], 1.).c[2] - 0.030, (double)i7 / 6.);
                PUSH(mem, line, d2(keel_reach(&h, y4, z2) - 0.012, z2));
            }
            D2 foot = AT(line, 0);
            D2s inner = {0};
            for (size_t i8 = 0; i8 <= 6; i8++) {
                double t = (double)i8 / 6.;
                D2 q3 = AT(line, 6 - i8);
                PUSH(mem, inner, d2(q3.c[0] - 0.024 - 0.115 * power(t, 3), mix(q3.c[1], foot.c[1], t)));
            }
            D2s o2 = AGAIN(mem, line);
            APPEND(mem, o2, inner);
            shell_plate(craft_on(half2, c, WOOD), (Stand){d3(0., y4 - 0.011, 0.), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)}, o2, (Outlines){0},
                0.022, 0.003);
        }
        craft_pair(b, half2);
        shell_block(craft_on(b, c, WOOD), stand_at(d3(0., y3, 0.)), d3(-0.02, -0.024, 0.11), d3(0.02, 0.024, seat + 0.002), 0.005);
    }
    // Boards to stand on, and one to set the feet against.
    z = 0.128;
    for (int32_t i6 = -2; i6 <= 2; i6++) {
        double x2 = (double)i6 * 0.118;
        RowingFits fits = {h, z, x2};
        Reals ys = {0};
        for (size_t k6 = 0; k6 <= 120; k6++) { double x3 = mix(-1.35, 1.35, (double)k6 / 120.); if (rowing_fits(&fits, x3)) PUSH(mem, ys, x3); }
        if (ys.n < 2) continue;
        shell_block(craft_on(b, c, DECK), stand_at(d3(x2, 0., z)), d3(-0.052, AT(ys, 0), 0.), d3(0.052, LAST(ys), 0.014), 0.003);
    }
    FOR(double, y3, -0.9, -0.3, 0.42, 1.0) {
        double w2 = keel_reach(&h, y3, z - 0.012) - 0.02;
        shell_block(craft_on(b, c, WOOD), stand_at(d3(0., y3, z - 0.018)), d3(-w2, -0.018, 0.), d3(w2, 0.018, 0.018), 0.003);
    }
    shell_block(craft_on(b, c, WOOD), stand_turn(stand_at(d3(0., 0.70, z + 0.075)), 0, 38.), d3(-0.27, -0.045, -0.010), d3(0.27, 0.045, 0.010), 0.004);
    FOR(double, x3, -0.2, 0.2) shell_block(craft_on(b, c, WOOD), stand_at(d3(x3, 0.70, z)), d3(-0.014, -0.022, 0.006), d3(0.014, 0.022, 0.078), 0.003);
    // ---- the rudder, hung on the stern
    D3 p = stand_of(f, d3(0., 0.10, 0.075));
    craft_bone(b, "rudder", c, p, f.y);
    Stand g2 = (Stand){stand_of(f, d3(0., 0., 0.050)), f.z, f.y, d3(1., 0., 0.)};
    D2s blade = drawn_round(mem, THE(D3s, {{0., 0.02, 0.02}}, {{0.20, 0.03, 0.06}}, {{0.235, 0.20, 0.08}}, {{0.10, 0.40, 0.10}},
        {{0.085, 0.64, 0.02}}, {{0., 0.64, 0.01}}), 4);
    shell_plate(craft_on(b, "rudder", WOOD), stand_move(g2, d3(0.012, 0., 0.013)), blade, (Outlines){0}, 0.026, 0.006);
    FOR(double, y4, 0.16, 0.46) {
        shell_block(craft_on(b, "rudder", METAL), stand_move(g2, d3(0.05, y4, 0.)), d3(-0.06, -0.013, -0.0165), d3(0.06, 0.013, 0.0165), 0.003);
        shell_block(craft_on(b, c, METAL), stand_move(g2, d3(-0.012, y4 - 0.030, 0.)), d3(-0.028, -0.011, -0.020), d3(0.012, 0.011, 0.020), 0.003);
        shell_rod(craft_on(b, "rudder", METAL), stand_of(g2, d3(-0.002, y4 - 0.055, 0.)), stand_of(g2, d3(-0.002, y4 + 0.02, 0.)), 0.007, 8);
    }
    D3 head = stand_of(g2, d3(0.04, 0.605, 0.)), up = d3(0., head.c[1] - 0.72, head.c[2] + 0.055);
    shell_swept_by(craft_on(b, "rudder", WOOD), drawn_curve(mem, THE(D3s, dadd(head, d3(0., 0.045, -0.002)), head, dadd(head, d3(0., -0.30, 0.030)),
        up), 5), (Outline){rowing_cut, NULL}, d3(0., 0., 1.), false);
    craft_point(b, "tiller", "rudder", up, d3(0., 0., 0.));
    // ---- a coil of rope forward, its end through the ring; a bucket aft
    keel_coil(craft_on(b, c, ROPE), d3(0.03, -1.03, 0.165), 0.115, 0.0085, 8, 1.);
    shell_tube(craft_on(b, c, ROPE), drawn_curve(mem, THE(D3s, {{0.10, -1.10, 0.20}}, {{0.10, -1.30, 0.24}}, {{0.02, -1.50, 0.42}},
        {{0., -1.70, 0.655}}, {{0., -1.795, 0.76}}, {{0., -1.80, 0.79}}), 7), 0.0085, 7);
    D3s ring = {0};
    for (size_t i7 = 0; i7 <= 16; i7++) {
        double a2 = TAU * (double)i7 / 16.;
        PUSH(mem, ring, d3(0.030 * cos(a2), -1.80 + 0.014 * sin(a2), 0.786 + 0.028 * sin(a2)));
    }
    shell_tube(craft_on(b, c, METAL), ring, 0.0055, 7);
    f = stand_at(d3(0.23, 1.02, 0.145));
    k5 = craft_sides(b, 24, 4);
    shell_turned(craft_on(b, c, STEEL), f, THE(D2s, {{0.088, 0.}}, {{0.090, 0.004}}, {{0.118, 0.210}}, {{0.124, 0.214}}, {{0.124, 0.222}},
        {{0.114, 0.222}}, {{0.112, 0.21}}, {{0.086, 0.012}}, {{0., 0.011}}), k5);
    D3s ring2 = {0};
    for (size_t i8 = 0; i8 <= 14; i8++) {
        double a2 = PI * (double)i8 / 14.;
        PUSH(mem, ring2, stand_of(f, d3(0.122 * cos(a2), -0.02 - 0.112 * sin(a2), 0.218 + 0.020 * sin(a2))));
    }
    shell_tube(craft_on(b, c, METAL), ring2, 0.0035, 6);
}

/// An oar along a frame's z from its lock: grip and loom inboard, blade out; `x` of the frame is the blade's breadth.
static void oar(Craft *b, const char *bone, Stand f) {
    Mem *mem = b->mem;
    size_t n = craft_sides(b, 12, 2);
    Shell *s = craft_on(b, bone, WOOD);
    shell_turned(s, f, THE(D2s, {{0.010, -0.700}}, {{0.0165, -0.694}}, {{0.0165, -0.585}}, {{0.015, -0.575}}, {{0.0235, -0.545}}, {{0.0245, -0.15}},
        {{0.0245, 0.20}}, {{0.0205, 0.90}}, {{0.0185, 1.22}}, {{0.012, 1.36}}), n);
    // The blade: an eye-shaped cut, thin, a little hollow, its loom running out along the middle.
    size_t m = 14;
    Rings rings = {0};
    for (size_t i = 0; i <= m; i++) {
        double t = (double)i / (double)m, w = 0.018 + 0.052 * ease(0.03, 0.55, t) * (1. - 0.75 * ease(0.955, 1.0, t));
        double h = mix(0.0175, 0.0055, ease(0., 0.55, t)) * (1. - 0.5 * ease(0.95, 1., t)), spoon = 0.020 * ease(0.2, 1., t);
        D3s ring = {0};
        for (size_t k = 0; k < 12; k++) {
            double a = TAU * (double)k / 12., x = cos(a), y = sin(a), e = power(fabs(x), 2);
            PUSH(mem, ring, stand_of(f, d3(x * w, y * h * mix(1., 0.55, e) + spoon * e * 0.6, 1.18 + 0.56 * t)));
        }
        PUSH(mem, rings, ring);
    }
    shell_loft(s, rings, true, true, true);
    Rings rings2 = {0}, l = PART(rings, m - 4, m + 1);
    EACH(D3s, r, l) {
        D3 c = d3(0., 0., 0.);
        EACH(D3, p, r) c = dadd(c, p);
        D3 c2 = dmul(c, 1. / 12.);
        D3s ring = {0};
        EACH(D3, p2, r) { D3 d = dsub(p2, c2); PUSH(mem, ring, dmad(p2, dunit(d), 0.0012)); }
        PUSH(mem, rings2, ring);
    }
    shell_loft(craft_on(b, bone, SECOND), rings2, true, true, true);
    Shell *l2 = craft_on(b, bone, SEAT);
    shell_hoop(l2, f, THE(D2s, {{0.0240, -0.095}}, {{0.0285, -0.090}}, {{0.0290, 0.090}}, {{0.0240, 0.095}}), n);
    shell_hoop(l2, f, THE(D2s, {{0.028, -0.085}}, {{0.040, -0.082}}, {{0.041, -0.068}}, {{0.028, -0.064}}), n);
}
