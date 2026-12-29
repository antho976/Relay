// What vehicles have in common: tyres and wheels, brakes and springs, seats, steering wheels, lamps, pipes.
// The C of src/vehicle/gear.rs.
#include "vehicle/parts.h"

typedef struct { double a; bool b; } Mark;
LIST(Mark, Marks);
typedef struct { Marks a; double b; double c; double d; } Tup2;
/// A tyre about a frame's z, which goes out of the vehicle. `flat`: how much of its height has gone out of it.
static void tyre(Shell *s, Stand f, Wheel w, size_t pitches, size_t n) {
    Mem *mem = s->mem;
    double r = w.r, h = w.wide / 2., rim = w.rim, bulge = h * (w.tread == TREAD_BIKE ? 1. : 1.04), tall = r - rim;
    if (w.tread == TREAD_BIKE) {
        // Round across, cut by slanting grooves.
        size_t m = 9;
        double deep = r * 0.016;
        FOR(double, side, -1., 1.) {
            size_t k = pitches, per = 4;
            Marks col = {0};
            for (size_t i = 0; i < k; i++) {
                Marks all = {0};
                Reals said = KEPT(mem, Reals, 0., 0.10, 0.16, 0.94);
                for (size_t i2 = 0; i2 < said.n; i2++) {
                    double c = AT(said, i2);
                    PUSH(mem, all, (Mark){((double)i + c) / (double)k * TAU, i2 < 2 && i2 + 1 < per});
                }
                EACH(Mark, l, all) PUSH(mem, col, l);
            }
            Rings rows = {0};
            for (size_t j = 0; j <= m; j++) {
                double t = (double)j / (double)m, a = t * 1.45;
                D3s ring = {0};
                EACH(Mark, l, col) {
                    double c = l.a;
                    bool cut = l.b, cutting = (cut && t > 0.12 && t < 0.86) || j == 0;
                    double q = r - tall * 0.92 * (1. - cos(a)) - (cutting ? deep : 0.), c2 = c - side * t * 0.16;
                    D3 a2 = d3(q * cos(c2), q * sin(c2), side * h * sin(a));
                    PUSH(mem, ring, stand_of(f, a2));
                }
                PUSH(mem, rows, ring);
            }
            Rings rows2;
            if (side > 0.) {
                rows2 = rows;
            } else {
                Rings rings = {0};
                for (size_t j2 = rows.n; j2--;) PUSH(mem, rings, AT(rows, j2));
                rows2 = rings;
            }
            shell_loft(s, rows2, true, false, false);
            D2s l = KEPT(mem, D2s, {{r - tall * 0.80, side * h * 0.985}}, {{r - tall * 0.92, side * h * 0.90}}, {{rim + 0.004, side * h * 0.66}},
                {{rim - 0.004, side * h * 0.58}});
            D2s l2;
            if (side > 0.) { l2 = AGAIN(mem, l); } else { D2s o = {0}; for (size_t j2 = l.n; j2--;) PUSH(mem, o, AT(l, j2)); l2 = o; }
            shell_hoop(s, f, l2, n);
        }
        return;
    }
    // Rows across the tread, from its middle out: how far out, whether that is a groove round it.
    Tup2 l = w.tread == TREAD_ROAD ? (Tup2){KEPT(mem, Marks, {0.02, false}, {0.13, false}, {0.15, true}, {0.21, true}, {0.23, false}, {0.50, false},
        {0.52, true}, {0.58, true}, {0.60, false}, {0.86, false}), 0.007, 0.35, 0.10} : w.tread == TREAD_ROUGH ? (Tup2){KEPT(mem, Marks, {0.03,
        false}, {0.22, false}, {0.26, true}, {0.34, true}, {0.38, false}, {0.60, false}, {0.64, true}, {0.70, true}, {0.74, false}, {0.96, false}),
        0.013, 0.22, 0.26} : (Tup2){KEPT(mem, Marks, {0.02, false}, {0.24, false}, {0.26, true}, {0.31, true}, {0.33, false}, {0.62, false},
        {0.64, true}, {0.69, true}, {0.71, false}, {0.95, false}), 0.014, 0.10, 0.12};
    Marks rows = l.a;
    double deep = l.b, skew = l.c, gap = l.d, crown = 0.012 * (r / 0.33);
    FOR(double, side, -1., 1.) {
        Marks col = {0};
        for (size_t i = 0; i < pitches; i++) {
            FOR(Mark, k, {0.02, true}, {gap - 0.02, true}, {gap + 0.02, false}, {0.98, false}) {
                double c = k.a;
                bool cut = k.b;
                PUSH(mem, col, (Mark){((double)i + c) / (double)pitches * TAU, cut});
            }
        }
        Rings line = {0};
        for (size_t i2 = 0; i2 < rows.n; i2++) {
            Mark l2 = AT(rows, i2);
            double x = l2.a;
            bool round_ = l2.b;
            // Every other row of blocks stands half a block on.
            double on = (i2 / 4 + (size_t)(side > 0.)) % 2 == 1 ? 0.5 / (double)pitches * TAU : 0.;
            bool inner = w.tread == TREAD_ROAD && i2 < 2;
            D3s ring = {0};
            EACH(Mark, l3, col) {
                double c = l3.a;
                bool cut = l3.b;
                double q = r - crown * x * x * x - (round_ || (cut && !inner) ? deep : 0.);
                double c2 = c + on - side * x * skew * TAU / (double)pitches * 2.;
                PUSH(mem, ring, stand_of(f, d3(q * cos(c2), q * sin(c2), side * x * h)));
            }
            if (!i2) {
                // Up out of the middle groove: without it one sees under the blocks from the other side.
                D3s low = {0};
                EACH(Mark, l3, col) {
                    double q = r - deep * 1.3, c2 = l3.a + on - side * x * skew * TAU / (double)pitches * 2.;
                    PUSH(mem, low, stand_of(f, d3(q * cos(c2), q * sin(c2), side * x * h)));
                }
                PUSH(mem, line, low);
            }
            PUSH(mem, line, ring);
        }
        // Down over the shoulder, the blocks' ends seen on it.
        size_t last = rows.n - 1;
        double on = (last / 4 + (size_t)(side > 0.)) % 2 == 1 ? 0.5 / (double)pitches * TAU : 0.;
        D3s ring = {0};
        EACH(Mark, l2, col) {
            double c = l2.a;
            bool cut = l2.b;
            double q = r - crown - deep * (cut ? 1.8 : 1.5);
            double c2 = c + on - side * AT(rows, last).a * skew * TAU / (double)pitches * 2.;
            PUSH(mem, ring, stand_of(f, d3(q * cos(c2), q * sin(c2), side * h * (cut ? 0.965 : 1.015))));
        }
        PUSH(mem, line, ring);
        D3s ring2 = {0};
        EACH(Mark, l3, col) {
            double c = l3.a, q = r - crown - deep * 2.6, c2 = c + on - side * AT(rows, last).a * skew * TAU / (double)pitches * 2.;
            PUSH(mem, ring2, stand_of(f, d3(q * cos(c2), q * sin(c2), side * h * 0.99)));   // out through the wall, whose edge is under it
        }
        PUSH(mem, line, ring2);
        if (side < 0.) TURNED_ROUND(line);
        shell_loft(s, line, true, false, false);
        D2s l4 = {0};
        FOR(D2, q, {{r - crown - deep * 1.9, 0.96 * h}}, {{r - tall * 0.24, bulge * 1.01}}, {{r - tall * 0.30, bulge * 1.035}},
            {{r - tall * 0.52, bulge * 1.045}}, {{r - tall * 0.56, bulge * 1.02}}, {{r - tall * 0.80, bulge * 0.965}},
            {{r - tall * 0.86, bulge * 0.99}}, {{rim + 0.010, bulge * 0.93}}, {{rim + 0.002, bulge * 0.86}}, {{rim - 0.006, h * 0.80}}) {
            double a = q.c[0], b = q.c[1];
            PUSH(mem, l4, d2(a, side * b));
        }
        D2s l5;
        if (side > 0.) { l5 = AGAIN(mem, l4); } else { D2s o = {0}; for (size_t j = l4.n; j--;) PUSH(mem, o, AT(l4, j)); l5 = o; }
        shell_hoop(s, f, l5, n);
    }
    // The band under its middle groove.
    shell_hoop(s, f, THE(D2s, {{r - deep, -h * 0.05}}, {{r - deep, h * 0.05}}), n);
}

typedef struct { double r; } RimBead;
static D2 rim_bead(const RimBead *me, double z, double s) { return d2(me->r + 0.006, z * s); }

typedef struct { double r; Stand f; } RimAt;
static D3 rim_at(const RimAt *me, double t, double a, double z) {
    double q = mix(me->r * 0.20, me->r - 0.022, t);
    return stand_of(me->f, d3(q * cos(a), q * sin(a), z));
}

typedef struct { double r; bool truck; double h; } RimZ;
static double rim_z(const RimZ *me, double q) {
    double t = q / me->r;
    return me->truck ? mix(me->h * 0.30, -me->h * 0.10, ease(0.45, 0.95, t)) + me->h * 0.12 * ease(0.52, 0.44,
        t) : me->h * (0.36 + 0.22 * ease(0.30, 0.46, t) - 0.42 * ease(0.62, 0.98, t));
}

typedef struct { Mem *mem; size_t holes; double r; bool truck, parted; } RimHole;
static D2s rim_hole(const RimHole *me, size_t i) {
    double a = TAU * ((double)i + 0.5) / (double)me->holes, q = me->r * 0.745, k = me->truck ? me->r * 0.115 : me->r * 0.072;
    // A truck's holes go over the disc's own edge, and what is cut there lies on itself.
    if (me->parted) { q = me->r * 0.735; k = me->r * 0.095; }
    D2s o = {0};
    for (size_t j = 0; j < 10; j++) {
        double t = TAU * (double)j / 10., x = q + k * cos(t), y = k * 1.05 * sin(t);
        PUSH(me->mem, o, d2(x * cos(a) - y * sin(a), x * sin(a) + y * cos(a)));
    }
    return o;
}

/// Its disc unrolled: how far round it, the other way about, at `at` from its middle; how far out, drawn longer, for there it bends most.
#define RIM_LONG 2.
typedef struct { Stand f; const RimZ *z; double at; } RimS;
static D3 rim_s(const void *of, D2 q) {
    const RimS *me = of;
    double a = -q.c[0] / me->at, out = q.c[1] / RIM_LONG;
    return stand_of(me->f, d3(out * cos(a), out * sin(a), rim_z(me->z, out)));
}

/// The wheel alone, about a frame's z.
static void rim(Craft *b, const char *bone, Stand f, Wheel w) {
    Mem *mem = b->mem;
    double r = w.rim, h = w.wide / 2.;
    size_t n = craft_sides(b, 44, 4);
    RimBead bead = {r};
    if (w.kind == RIM_ALLOY || w.kind == RIM_CAST) {
        bool bike = w.kind == RIM_CAST;
        double face = bike ? h * 0.25 : h * 0.62;
        // The well, seen from both sides, and its bright lip.
        D2s lip = KEPT(mem, D2s, rim_bead(&bead, h * 0.70, 1.), {{r + 0.008, h * 0.84}}, {{r + 0.002, h * 0.885}}, {{r - 0.010, h * 0.88}},
            {{r - 0.018, h * 0.80}}, {{r - 0.026, h * 0.55}}, {{r - 0.034, 0.}}, {{r - 0.030, -h * 0.6}}, {{r - 0.014, -h * 0.84}},
            {{r + 0.004, -h * 0.86}}, {{r + 0.008, -h * 0.80}}, rim_bead(&bead, -h * 0.7, 1.));
        shell_hoop(craft_on(b, bone, METAL), f, lip, n);
        size_t spokes = 5;
        for (size_t i = 0; i < spokes; i++) {
            double a = TAU * (double)i / (double)spokes;
            D2s l = bike ? KEPT(mem, D2s, {{-1., 0.10}}, {{1., 0.10}}) : KEPT(mem, D2s, {{-1., 0.17}}, {{1., 0.17}});
            EACH(D2, q, l) {
                double half = q.c[0], o = q.c[1];
                size_t m = 6;
                RimAt at = {r, f};
                Rings rings = {0};
                for (size_t k = 0; k <= m; k++) {
                    double t = (double)k / (double)m, mid = a + half * o * (0.35 + 0.65 * t) * (bike ? 0.9 : 1.);
                    double q2 = mix(r * 0.20, r - 0.022, t), wide = (bike ? 0.013 : mix(0.024, 0.0165, t)) / q2;
                    double top = face - (bike ? 0. : h * 0.16 * power(1. - t, 2)) + (bike ? 0. : h * 0.10 * most(sin(t * 3.0), 0.));
                    double deep = bike ? h * 0.5 : mix(0.050, 0.034, t);
                    PUSH(mem, rings, KEPT(mem, D3s, rim_at(&at, t, mid - wide, top - deep), rim_at(&at, t, mid + wide * 0.8, top - deep),
                        rim_at(&at, t, mid + wide, top - 0.008), rim_at(&at, t, mid + wide * 0.66, top), rim_at(&at, t, mid - wide * 0.66, top),
                        rim_at(&at, t, mid - wide, top - 0.008)));
                }
                shell_loft(craft_on(b, bone, METAL), rings, true, false, false);
            }
        }
        double c = bike ? h * 0.72 : face - h * 0.10;
        shell_turned(craft_on(b, bone, METAL), f, THE(D2s, {{r * 0.30, c - 0.055}}, {{r * 0.30, c - 0.012}}, {{r * 0.27, c - 0.002}}, {{r * 0.16, c}},
            {{r * 0.15, c - 0.008}}), n / 2);
        shell_turned(craft_on(b, bone, TRIM), f, THE(D2s, {{r * 0.148, c - 0.012}}, {{r * 0.148, c - 0.002}}, {{r * 0.10, c + 0.002}},
            {{0., c + 0.003}}), n / 2);
        if (!bike) {
            for (size_t i2 = 0; i2 < 5; i2++) {
                double a = TAU * ((double)i2 + 0.5) / 5.;
                Stand o = stand_move(f, d3(r * 0.225 * cos(a), r * 0.225 * sin(a), c - 0.004));
                shell_turned(craft_on(b, bone, STEEL), o, THE(D2s, {{0.0135, -0.006}}, {{0.0135, 0.001}}, {{0.0115, 0.0035}}, {{0.0085, 0.0035}},
                    {{0.0085, 0.010}}, {{0.007, 0.012}}), 6);
            }
        }
        // Its valve.
        Stand v = stand_move(f, d3(r - 0.026, 0., face * 0.6));
        shell_rod(craft_on(b, bone, RUBBER), v.o, stand_of(v, d3(-0.012, 0., 0.030)), 0.0035, 6);
    } else if (w.kind == RIM_STEEL || w.kind == RIM_TRUCK) {
        bool truck = w.kind == RIM_TRUCK;
        Stuff of = w.painted ? w.of : METAL;
        D2s lip = KEPT(mem, D2s, rim_bead(&bead, h * 0.70, 1.), {{r + 0.010, h * 0.86}}, {{r + 0.002, h * 0.90}}, {{r - 0.010, h * 0.88}},
            {{r - 0.020, h * 0.72}}, {{r - 0.040, h * 0.45}}, {{r - 0.050, 0.}}, {{r - 0.030, -h * 0.72}}, {{r + 0.004, -h * 0.88}},
            rim_bead(&bead, -h * 0.7, 1.));
        shell_hoop(craft_on(b, bone, of), f, lip, n);
        // A dished disc with holes to lift it by: a sector for each, unrolled, so that its rows go round it as a pressed one's do.
        RimZ z = {r, truck, h};
        size_t holes = truck ? 8 : 10;
        RimHole hole = {mem, holes, r, truck, w.parted};
        RimS s = {f, &z, r * 0.6};
        double from = r * 0.23, to = r - (truck ? 0.044 : 0.032), half = w.parted ? PI * s.at - 8e-4 : PI / (double)holes * s.at;
        // Sectors share their seams, which thinning turns over: `parted`, it is one piece with all its holes and a hair's gap where it meets.
        Outlines all = {0};
        for (size_t i = 0; i < holes; i++) {
            double mid = -TAU * ((double)i + 0.5) / (double)holes * s.at;
            D2s o = {0}, l = rim_hole(&hole, i);
            EACH(D2, q, l) {
                double a = -atan2(q.c[1], q.c[0]) * s.at;
                while (a < mid - PI * s.at) a += TAU * s.at;
                while (a > mid + PI * s.at) a -= TAU * s.at;
                PUSH(mem, o, d2(a, hypot(q.c[0], q.c[1]) * RIM_LONG));
            }
            PUSH(mem, all, o);
            if (w.parted && i + 1 < holes) continue;
            if (w.parted) mid = -PI * s.at;
            shell_panel(craft_on(b, bone, of), (Surf){rim_s, &s}, THE(D2s, {{mid - half, from * RIM_LONG}}, {{mid + half, from * RIM_LONG}}, {{mid + half, to * RIM_LONG}},
                {{mid - half, to * RIM_LONG}}), all, (Lay){.step = r * 0.15 * b->coarse, .deep = 0.007});
            all = (Outlines){0};
        }
        double c = rim_z(&z, 0.), hub = truck ? 0.075 * r / 0.28 : 0.03;
        shell_turned(craft_on(b, bone, truck ? STEEL : TRIM), f, THE(D2s, {{r * 0.25, c - 0.05}}, {{r * 0.25, c + 0.004}}, {{r * 0.225,
            c + hub * 0.75}}, {{r * 0.20, c + hub * 0.95}}, {{r * 0.12, c + hub}}, {{0., c + hub * 1.02}}), n / 2);
        size_t k = truck ? 10 : 5;
        for (size_t i2 = 0; i2 < k; i2++) {
            double a = TAU * (double)i2 / (double)k, q = r * (truck ? 0.36 : 0.31);
            Stand o = stand_move(f, d3(q * cos(a), q * sin(a), rim_z(&z, q)));
            double s2 = truck ? 1.35 : 1.;
            shell_turned(craft_on(b, bone, STEEL), o, THE(D2s, {{0.0155 * s2, -0.004}}, {{0.0155 * s2, 0.002}}, {{0.012 * s2, 0.004}},
                {{0.012 * s2, 0.018}}, {{0.009 * s2, 0.021}}), 6);
        }
    } else {
    }
}

/// A road wheel on `wheel_<name>`, which turns, on `hub_<name>`, which steers and springs. Its left: out is +x.
void gear_wheel(Craft *b, const char *name, D3 at, Wheel w, bool twin) {
    Mem *mem = b->mem;
    const char *hub = craft_name(mem, "hub_%s", name);
    const char *bone = craft_name(mem, "wheel_%s", name);
    Stand f = stand_axle(at);
    size_t pitches = craft_sides(b, w.tread == TREAD_ROAD ? 46 : w.tread == TREAD_ROUGH ? 26 : w.tread == TREAD_BIKE ? 26 : 40, 2);
    size_t n = craft_sides(b, 40, 4);
    tyre(craft_on(b, bone, RUBBER), f, w, pitches, n);
    rim(b, bone, f, w);
    if (twin) {
        // The one behind it, of a pair.
        Stand g = stand_axle(d3(at.c[0] - w.wide * 1.12, at.c[1], at.c[2]));
        tyre(craft_on(b, bone, RUBBER), g, w, pitches, n);
        shell_hoop(craft_on(b, bone, w.painted ? w.of : METAL), g, THE(D2s, {{w.rim + 0.004, w.wide * 0.42}}, {{w.rim - 0.012, w.wide * 0.40}}, {{w.rim - 0.05, 0.}},
            {{w.rim - 0.012, -w.wide * 0.40}}, {{w.rim + 0.004, -w.wide * 0.42}}), n);
    }
    // Brake: a vented disc that turns with it, a caliper that does not.
    double d = w.disc;
    if (d > 0.) {
        double z = -w.wide * 0.10;
        Stand g = stand_move(f, d3(0., 0., z));
        Shell *steel = craft_on(b, bone, STEEL);
        shell_hoop(steel, g, THE(D2s, {{d * 0.42, 0.013}}, {{d * 0.42, -0.013}}), n / 2);
        FOR(D2, q, {{0.004, 0.013}}, {{-0.013, -0.004}}) {
            double a = q.c[0], c = q.c[1];
            shell_hoop(steel, g, THE(D2s, {{d * 0.55, a}}, {{d * 0.985, a}}, {{d, a + 0.002}}, {{d, c - 0.002}}, {{d * 0.985, c}}, {{d * 0.55, c}},
                {{d * 0.55, a}}), n);
        }
        shell_turned(steel, g, THE(D2s, {{d * 0.55, -0.02}}, {{d * 0.55, 0.030}}, {{d * 0.50, 0.040}}, {{d * 0.2, 0.040}}), n / 2);
        Shell *cal = craft_on(b, hub, SECOND);
        D2s o = {0}, l = drawn_arc(mem, 0., 0., d * 1.06, 148., 212., 7), l2 = drawn_arc(mem, 0., 0., d * 0.60, 208., 152., 6);
        EACH(D2, q2, l) PUSH(mem, o, q2);
        EACH(D2, q3, l2) PUSH(mem, o, q3);
        shell_slab(cal, g, o, -0.050, -0.018, 0.006);
        shell_slab(cal, g, o, 0.018, 0.044, 0.006);
        D2s o2 = {0}, l3 = drawn_arc(mem, 0., 0., d * 1.10, 150., 210., 6), l4 = drawn_arc(mem, 0., 0., d * 1.02, 210., 150., 6);
        EACH(D2, q4, l3) PUSH(mem, o2, q4);
        EACH(D2, q5, l4) PUSH(mem, o2, q5);
        shell_slab(cal, g, o2, -0.045, 0.040, 0.004);
        shell_turned(craft_on(b, hub, STEEL), g, THE(D2s, {{d * 0.34, -0.11}}, {{d * 0.34, -0.03}}, {{d * 0.24, -0.02}}, {{d * 0.24, 0.}}), 12);
    }
}

/// A coil spring round a damper, from its foot to its head.
void gear_strut(Shell *s, Shell *coil, D3 a, D3 b, double r, double wire, double turns) {
    Mem *mem = s->mem;
    Stand f = stand_along(a, dsub(b, a), d3(1., 0., 0.));
    double l = dlen(dsub(b, a));
    shell_turned(s, f, THE(D2s, {{r * 0.42, 0.}}, {{r * 0.42, l * 0.46}}, {{r * 0.36, l * 0.48}}, {{r * 0.16, l * 0.48}}, {{r * 0.16, l}}), 12);
    shell_turned(s, f, THE(D2s, {{r * 1.12, l * 0.20}}, {{r * 1.16, l * 0.215}}, {{r * 0.4, l * 0.23}}), 14);
    shell_turned(s, f, THE(D2s, {{r * 0.4, l * 0.92}}, {{r * 1.15, l * 0.935}}, {{r * 1.12, l * 0.955}}, {{r * 0.3, l * 0.99}}), 14);
    size_t n = place(turns * 12.);
    D3s line = {0};
    for (size_t i = 0; i <= n; i++) {
        double t = (double)i / (double)n, a2 = t * turns * TAU;
        PUSH(mem, line, stand_of(f, d3(r * cos(a2), r * sin(a2), l * mix(0.225 + wire / l, 0.93 - wire / l, t))));
    }
    shell_tube(coil, line, wire, 6);
}

static double cushion_p(double x, double e) { return sign_of(x) * pow(fabs(x), e); }

typedef struct { Stand f; D3 size; double e; } CushionAt;
static D3 cushion_at(const CushionAt *me, double u, double v) {
    double a = u * TAU, c = (v - 0.5) * PI;
    return stand_of(me->f, d3(me->size.c[0] / 2. * cushion_p(cos(c), me->e) * cushion_p(cos(a), me->e),
        me->size.c[1] / 2. * cushion_p(cos(c), me->e) * cushion_p(sin(a), me->e), me->size.c[2] / 2. * cushion_p(sin(c), me->e)));
}

static double cushion_even(double t, double m) {
    double x = t * m, i = floor(x), r = x - trunc(x);
    return (i + 0.5 + 0.5 * sign_of(2. * r - 1.) * pow(fabs(2. * r - 1.), 0.75)) / m;
}

typedef struct { const CushionAt *at; } CushionSkin;
static D3 cushion_skin(const void *of, D2 at) {
    const CushionSkin *me = of;
    double u = at.c[0], v = at.c[1];
    return cushion_at(me->at, cushion_even(u, 4.), v);
}

/// Something stuffed: a block of a frame, `size` whole, rounder the more `k` (2 an egg, 6 a box).
void gear_cushion(Shell *s, Stand f, D3 size, double k, size_t n) {
    double e = 2. / k;
    CushionAt at = {f, size, e};
    // Angles closer where it is bent more.
    CushionSkin of_ = {&at};
    shell_grid(s, (Surf){cushion_skin, &of_}, n, n * 3 / 4, true);
}

/// A seat that looks to -y, its cushion's middle at a frame's origin.
void gear_seat(Craft *b, const char *bone, Stand f, double w, bool bucket) {
    size_t n = craft_sides(b, 24, 8), k = craft_sides(b, 12, 8);
    Shell *s = craft_on(b, bone, SEAT);
    Stand low = stand_turn(stand_move(f, d3(0., 0.02, 0.)), 0, -6.);
    gear_cushion(s, low, d3(w * 0.72, 0.50, 0.15), 4., n);
    Stand back = stand_turn(stand_move(f, d3(0., 0.27, 0.34)), 0, 14.);
    gear_cushion(s, back, d3(w * 0.70, 0.13, 0.62), 4., n);
    // Sewn across in channels.
    for (size_t i = 0; i < 5; i++) gear_cushion(s, stand_move(low, d3(0., -0.185 + 0.082 * (double)i, 0.058)), d3(w * 0.54, 0.088, 0.060), 3.2, k);
    for (size_t i2 = 0; i2 < 6; i2++) {
        gear_cushion(s, stand_move(back, d3(0., -0.050, -0.215 + 0.086 * (double)i2)), d3(w * 0.52, 0.056, 0.092), 3.2, k);
    }
    if (bucket) {
        FOR(double, x, -1., 1.) {
            gear_cushion(s, stand_turn(stand_turn(stand_move(f, d3(x * w * 0.40, 0.02, 0.025)), 0, -6.), 1, x * 14.), d3(w * 0.19, 0.50, 0.17), 3.,
                n);
            gear_cushion(s, stand_turn(stand_move(back, d3(x * w * 0.38, -0.035, -0.04)), 2, x * 16.), d3(w * 0.17, 0.16, 0.50), 3., n);
        }
    }
    gear_cushion(s, stand_move(back, d3(0., 0., 0.42)), d3(w * 0.50, 0.10, 0.17), 3., n);
    Shell *m = craft_on(b, bone, METAL);
    FOR(double, x, -1., 1.) shell_rod(m, stand_of(back, d3(x * w * 0.13, 0., 0.28)), stand_of(back, d3(x * w * 0.13, 0., 0.37)), 0.006, 6);
    Shell *t = craft_on(b, bone, CABIN);
    shell_block(t, f, d3(-w * 0.36, -0.20, -0.15), d3(w * 0.36, 0.24, -0.06), 0.02);
    shell_block(t, stand_move(back, d3(0., 0.055, 0.)), d3(-w * 0.31, 0., -0.27), d3(w * 0.31, 0.03, 0.27), 0.02);
}

typedef struct { Stand f; } DialRay;
static Stand dial_ray(const DialRay *me, double a) {
    double a2 = radians(a), s = sin(a2), c = cos(a2);
    return (Stand){me->f.o, dadd(dmul(me->f.x, c), dmul(me->f.y, s)), dsub(dmul(me->f.y, c), dmul(me->f.x, s)), me->f.z};
}

/// The face of a clock, seen from where its frame's z points, x to its right: marks round it, a needle, a small counter that is lit.
void gear_dial(Craft *b, const char *bone, Stand f, double r, double says) {
    size_t n = craft_sides(b, 28, 8);
    shell_turned(craft_on(b, bone, TRIM), f, THE(D2s, {{r, 0.}}, {{r * 0.97, 0.0012}}, {{0., 0.0014}}), n);
    DialRay ray = {f};
    for (size_t i = 0; i < 21; i++) {
        double long_ = i % 2 == 0 ? 0.22 : 0.11;
        Stuff m = i > 17 ? RED : PLATE;
        shell_block(craft_on(b, bone, m), dial_ray(&ray, 222. - 13.2 * (double)i), d3(r * (0.91 - long_), -r * 0.016, 0.0010),
            d3(r * 0.91, r * 0.016, 0.0021), 0.);
    }
    shell_block(craft_on(b, bone, RED), dial_ray(&ray, 222. - 264. * says), d3(-r * 0.14, -r * 0.022, 0.0025), d3(r * 0.80, r * 0.022, 0.0036), 0.);
    shell_turned(craft_on(b, bone, CABIN), f, THE(D2s, {{r * 0.11, 0.001}}, {{r * 0.10, 0.0050}}, {{0., 0.0054}}), 12);
    shell_block(craft_on(b, bone, GLOW), f, d3(-r * 0.24, -r * 0.62, 0.0008), d3(r * 0.24, -r * 0.44, 0.0019), 0.);
}

typedef struct { Shell *s; Stand f; double up; } ScreenBar;
static void screen_bar(const ScreenBar *me, double x, double y, double x1, double y1) {
    shell_block(me->s, me->f, d3(x, y, 0.0015), d3(x1, y1, me->up), 0.);
}

/// A screen, half as wide and high as said: a dark pane, and on it lit lines, a ring, bars, a row of keys.
void gear_screen(Craft *b, const char *bone, Stand f, double w, double h) {
    shell_block(craft_on(b, bone, TRIM), f, d3(-w, -h, -0.004), d3(w, h, 0.0022), 0.0015);
    double u = least(w, h), up = 0.0032;
    Shell *s = craft_on(b, bone, GLOW);
    ScreenBar bar = {s, f, up};
    double t = u * 0.035;
    screen_bar(&bar, -w * 0.90, h * 0.70, w * 0.90, h * 0.70 + t);
    screen_bar(&bar, -w * 0.90, h * 0.79, -w * 0.50, h * 0.88);
    screen_bar(&bar, w * 0.66, h * 0.79, w * 0.90, h * 0.88);
    for (size_t i = 0; i < 5; i++) { double x = w * (-0.84 + 0.36 * (double)i); screen_bar(&bar, x, -h * 0.90, x + w * 0.24, -h * 0.78); }
    // Bars at one side, a list at the other when it is a wide one.
    for (size_t i2 = 0; i2 < 6; i2++) {
        double x = w * 0.42 + w * 0.085 * (double)i2;
        screen_bar(&bar, x, -h * 0.58, x + w * 0.05, -h * 0.58 + h * PICK(double, i2, 0.35, 0.62, 0.50, 0.95, 0.74, 0.44));
    }
    if (w > h * 1.3) {
        for (size_t i3 = 0; i3 < 4; i3++) {
            double y = h * (0.42 - 0.26 * (double)i3);
            screen_bar(&bar, -w * 0.90, y, -w * PICK(double, i3, 0.52, 0.60, 0.46, 0.64), y + h * 0.09);
        }
    }
    D3 o = stand_of(f, d3(w * (w > h * 1.3 ? 0. : -0.30), h * 0.04, 0.));
    Stand ring = (Stand){o, f.x, f.y, f.z};
    FOR(D3, p, {{0.50, -30., 250.}}, {{0.36, 60., 330.}}) {
        double r = p.c[0], a = p.c[1], e = p.c[2];
        shell_part_turned(s, ring, THE(D2s, {{u * r, 0.0015}}, {{u * r, up}}, {{u * (r - 0.05), up}}), 20, a, e);
    }
}

/// A steering wheel on a bone of its own that it turns about: its face looks along a frame's z.
void gear_steering(Craft *b, const char *bone, Stand f, double r) {
    Mem *mem = b->mem;
    size_t n = craft_sides(b, 56, 8), k = craft_sides(b, 10, 2);
    Shell *s = craft_on(b, bone, SEAT);
    D2s o = {0};
    for (size_t i = 0; i <= k; i++) { double a = TAU * (double)i / (double)k - 1.; PUSH(mem, o, d2(r + 0.0145 * cos(a), 0.0165 * sin(a))); }
    shell_hoop(s, f, o, n);
    Shell *c = craft_on(b, bone, CABIN);
    gear_cushion(c, stand_move(f, d3(0., 0., -0.012)), d3(r * 0.72, r * 0.62, 0.055), 3.2, 16);
    FOR(double, a, 180., 0., 270.) {
        double a2 = radians(a), sn = sin(a2), cs = cos(a2);
        Stand g = (Stand){f.o, dadd(dmul(f.x, cs), dmul(f.y, sn)), dsub(dmul(f.y, cs), dmul(f.x, sn)), f.z};
        double wide = a == 270. ? 0.026 : 0.021;
        Rings rings = {0};
        FOR(D3, p, {{0.24, -0.022, 1.2}}, {{0.6, -0.016, 1.}}, {{0.95, -0.002, 0.8}}) {
            double t = p.c[0], z = p.c[1], w = p.c[2];
            D3s ring = {0};
            FOR(D2, q, {{-wide * w, -0.007}}, {{wide * w, -0.007}}, {{wide * w, 0.005}}, {{wide * w * 0.7, 0.008}}, {{-wide * w * 0.7, 0.008}},
                {{-wide * w, 0.005}}) {
                PUSH(mem, ring, stand_of(g, d3(r * t, q.c[0], z + q.c[1])));
            }
            PUSH(mem, rings, AGAIN(mem, ring));
        }
        Rings rings3 = {0}, rings2 = {0};
        EACH(D3s, r2, rings) { D3s ring = {0}; for (size_t j = r2.n; j--;) PUSH(mem, ring, AT(r2, j)); PUSH(mem, rings2, ring); }
        for (size_t j = rings2.n; j--;) PUSH(mem, rings3, AT(rings2, j));
        shell_loft(c, rings3, true, false, false);
    }
    shell_turned(craft_on(b, bone, METAL), stand_move(f, d3(0., 0., 0.0145)), THE(D2s, {{0.026, 0.}}, {{0.026, 0.002}}, {{0.022, 0.0035}}, {{0.,
        0.004}}), 16);
}

/// Round lamps behind a cover: a bright bowl with its lens, looking along a frame's z.
void gear_bowl(Craft *b, const char *bone, Stand f, double r, Stuff lit) {
    Mem *mem = b->mem;
    size_t n = craft_sides(b, 24, 4);
    // Hollow: seen from in front.
    D2s prof = {0};
    for (size_t i = 0; i <= 6; i++) { double t = (double)i / 6.; PUSH(mem, prof, d2(mix(r * 0.18, r, sqrt(t)), r * (-0.75 + 0.75 * t))); }
    D2s o = {0};
    for (size_t j = prof.n; j--;) PUSH(mem, o, AT(prof, j));
    shell_hoop(craft_on(b, bone, METAL), f, o, n);
    shell_turned(craft_on(b, bone, lit), f, THE(D2s, {{r * 0.42, -r * 0.62}}, {{r * 0.42, -r * 0.40}}, {{r * 0.34, -r * 0.24}},
        {{r * 0.18, -r * 0.14}}, {{0., -r * 0.11}}), n / 2);
    shell_hoop(craft_on(b, bone, TRIM), f, THE(D2s, {{r * 1.00, -0.012}}, {{r * 1.09, -0.012}}, {{r * 1.10, 0.002}}, {{r * 1.04, 0.006}},
        {{r * 0.99, 0.001}}, {{r * 0.985, -0.012}}), n);
}

/// A pipe's mouth: hollow, dark inside.
void gear_mouth(Craft *b, const char *bone, Stand f, double r, double long_) {
    size_t n = craft_sides(b, 20, 4);
    shell_hoop(craft_on(b, bone, METAL), f, THE(D2s, {{r, -long_}}, {{r, -0.004}}, {{r * 0.985, 0.}}, {{r * 0.93, 0.}}, {{r * 0.915, -0.004}},
        {{r * 0.90, -long_ * 0.8}}), n);
    shell_turned(craft_on(b, bone, TRIM), f, THE(D2s, {{r * 0.905, -long_ * 0.8 - 0.004}}, {{r * 0.905, -long_ * 0.8}}, {{0., -long_ * 0.8 + 0.0005}}),
        n);
}

typedef struct { double s; } MirrorCut;
static D2s mirror_cut(const void *of, Mem *mem, double t) {
    const MirrorCut *me = of;
    return drawn_boxed(mem, -0.030 * me->s * (1. - 0.3 * t), -0.011 * me->s, 0.030 * me->s * (1. - 0.3 * t), 0.011 * me->s, 0.006 * me->s);
}

static double mirror_e(double x, double p) { return sign_of(x) * pow(fabs(x), p); }

typedef struct { Stand f; double s; } MirrorSkin;
static D3 mirror_skin(const void *of, D2 at) {
    const MirrorSkin *me = of;
    double u = at.c[0], v = at.c[1], a = u * TAU, t = v, q = sqrt(1. - power(1. - t, 2));
    return stand_of(me->f, d3(0.115 * me->s * q * mirror_e(cos(a), 0.62), -0.075 * me->s * (1. - t) + 0.018 * me->s,
        -0.080 * me->s * q * mirror_e(sin(a), 0.66)));
}

typedef struct { Mem *mem; size_t n; Stand f; double s; } MirrorRing;
static D3s mirror_ring(const MirrorRing *me, double r, double y) {
    D3s ring = {0};
    for (size_t i = 0; i < me->n; i++) {
        double a = TAU * (double)i / (double)me->n;
        PUSH(me->mem, ring, stand_of(me->f, d3(0.115 * me->s * r * mirror_e(cos(a), 0.62), y * me->s, -0.080 * me->s * r * mirror_e(sin(a), 0.66))));
    }
    return ring;
}

/// A door mirror to the left: its housing on a stalk from `at` out.
void gear_mirror(Craft *b, const char *bone, D3 at, double s, Stuff m) {
    Mem *mem = b->mem;
    size_t n = craft_sides(b, 20, 4);
    MirrorCut of_ = {s};
    shell_swept_by(craft_on(b, bone, TRIM), drawn_curve(mem, THE(D3s, at, dadd(at, d3(0.05 * s, -0.005, 0.012 * s)),
        dadd(at, d3(0.10 * s, 0., 0.035 * s))), 3), (Outline){mirror_cut, &of_}, d3(0., 0., 1.), false);
    Stand f = stand_turn(stand_at(dadd(at, d3(0.165 * s, -0.012, 0.075 * s))), 2, -8.);
    Shell *k = craft_on(b, bone, m);
    // Its front round, its back open round the glass.
    MirrorSkin of2 = {f, s};
    shell_grid(k, (Surf){mirror_skin, &of2}, n, 6, true);
    MirrorRing ring = {mem, n, f, s};
    shell_loft(k, THE(Rings, mirror_ring(&ring, 1., 0.018), mirror_ring(&ring, 1., 0.028), mirror_ring(&ring, 0.955, 0.033),
        mirror_ring(&ring, 0.93, 0.031), mirror_ring(&ring, 0.90, 0.020)), true, false, false);
    shell_loft(craft_on(b, bone, METAL), THE(Rings, mirror_ring(&ring, 0.91, 0.0195), mirror_ring(&ring, 0.90, 0.0205)), true, false, true);
}
