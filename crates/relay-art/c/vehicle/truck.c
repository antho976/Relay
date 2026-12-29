// A lorry: a cab that tips forward over its engine, a frame of two beams, and a box behind it with doors.
// The C of src/vehicle/truck.rs.
#include "vehicle/parts.h"

typedef struct { double a; Stuff b; } Tup1;
typedef struct { const char *a; double b; double c; bool d; } Tup2;
typedef struct { const char *a; double b; } Tup3;
/// The cab's skin: walls standing on a rounded plan, leaning a little in over the windscreen.
typedef struct { Wrap w; } Cab;

static const double HALF = 1.16;
static const double NOSE = -3.62;
static const double BACK = -1.86;
static const double FRONT = -2.20;    // the front axle, under the seats: before it is room for the steps
static Cab cab_new(Mem *mem) {
    D2s plan = KEPT(mem, D2s, {{0., NOSE}}, {{0.45, NOSE + 0.005}}, {{0.85, NOSE + 0.045}}, {{1.06, NOSE + 0.15}}, {{HALF - 0.01, NOSE + 0.34}},
        {{HALF, NOSE + 0.62}}, {{HALF, NOSE + 0.95}}, {{HALF, NOSE + 1.30}}, {{HALF, BACK - 0.12}}, {{HALF, BACK}});
    // (up, back at the nose, in at the sides)
    D3s rows = KEPT(mem, D3s, {{0.62, 0.03, 0.02}}, {{0.90, 0.0, 0.}}, {{1.20, 0.0, 0.}}, {{1.50, 0.004, 0.}}, {{1.66, 0.015, 0.}},
        {{1.76, 0.035, 0.004}}, {{2.05, 0.105, 0.012}}, {{2.35, 0.185, 0.024}}, {{2.58, 0.250, 0.036}}, {{2.72, 0.300, 0.052}},
        {{2.82, 0.40, 0.095}}, {{2.87, 0.56, 0.20}}, {{2.895, 0.80, 0.50}}, {{2.905, 1.05, 1.16}});
    Rings net = {0};
    EACH(D3, p, rows) {
        double z = p.c[0], back = p.c[1], inn = p.c[2];
        D3s ring = {0};
        for (size_t i = 0; i < plan.n; i++) {
            D2 p2 = AT(plan, i);
            double front = 1. - ease(0., 5., (double)i), k = 1. - inn / HALF;
            double y = p2.c[1] + back * front + (inn > 0.09 ? inn / HALF * 0.75 * (1. - front) * (i < 9 ? 1. : 0.) * 0.4 : 0.);
            PUSH(mem, ring, d3(p2.c[0] * k, least(y, BACK - 0.03 * (double)(plan.n - 1 - i)), z));   // never past the back, which would fold it
        }
        PUSH(mem, net, ring);
    }
    return (Cab){.w = wrap_new(mem, lattice_new(mem, net, true, false), 6., 3.)};
}
static D3 cab_at(const Cab *k, D2 q) { D3 p = wrap_at(&k->w, d2(fabs(q.c[0]), q.c[1])); return q.c[0] < 0. ? d3(-p.c[0], p.c[1], p.c[2]) : p; }
static bool cab_side_on(const void *of, D3 p) { (void)of; return p.c[0] > 0.98 && p.c[2] < 2.85; }

static D2 cab_side(const Cab *k, double y, double z) { return wrap_seen(&k->w, 1, 2, d2(y, z), (Which){cab_side_on, NULL}); }
static bool cab_nose_on(const void *of, D3 p) { (void)of; return p.c[1] < NOSE + 0.75 && p.c[2] < 2.85; }

static D2 cab_nose(const Cab *k, double x, double z) {
    D2 q = wrap_seen(&k->w, 0, 2, d2(fabs(x), z), (Which){cab_nose_on, NULL});
    return d2(q.c[0] * (x < 0. ? -1. : 1.), q.c[1]);
}

static D2s mirrored(Mem *mem, D2s l) {
    D2s o2 = {0}, o = {0};
    for (size_t j = l.n; j--;) { D2 q = AT(l, j); if (fabs(q.c[0]) > 1e-6) PUSH(mem, o, d2(-q.c[0], q.c[1])); }
    EACH(D2, q, l) PUSH(mem, o2, q);
    EACH(D2, q2, o) PUSH(mem, o2, q2);
    return o2;
}

typedef struct { Cab k; } LorrySkin;
static D3 lorry_skin(const void *of, D2 q) { const LorrySkin *me = of; return cab_at(&me->k, q); }

typedef struct { Mem *mem; Cab k; } LorryDoor;
static D2s lorry_door(const LorryDoor *me, double z) {
    return KEPT(me->mem, D2s, cab_side(&me->k, NOSE + 0.60, z), cab_side(&me->k, NOSE + 1.50, z));
}

static D3 lorry_skin2(const void *of, D2 q) { (void)of; return d3(HALF + 0.004, q.c[0], q.c[1]); }

static D3 lorry_wind(const void *of, D2 at) {
    (void)of;
    double u = at.c[0], v = at.c[1], x = (2. * u - 1.) * (0.96 - 0.05 * v), bow = 1. - power(2. * u - 1., 6);
    return d3(x, NOSE + 0.95 + 0.82 * pow(v, 0.75) - 0.06 * bow, 2.86 + 0.56 * pow(v, 1.25) * (0.80 + 0.20 * bow));
}

/// The same from below, as thick as sheet but at its edges, where the two meet.
static D3 lorry_wind_in(const void *of, D2 at) {
    double u = at.c[0], v = at.c[1], in = within(least(least(u, 1. - u), least(v, 1. - v)) / 0.06, 0., 1.);
    return dadd(lorry_wind(of, d2(1. - u, v)), d3(0., 0.006 * in, -0.012 * in));
}

typedef struct { Cab k; } LorryS;
static D3 lorry_s(const void *of, D2 q) {
    const LorryS *me = of;
    D3 p = wrap_at(&me->k.w, d2(least(fabs(q.c[0]), wrap_long(&me->k.w)), wrap_row(&me->k.w, 1.)));
    double o = 0.035 + 0.02 * ease(0.36, 0.5, q.c[1]) - 0.02 * ease(0.80, 0.95, q.c[1]);
    D3 n = dunit(d3(p.c[0] * 0.25, -1.0 + ease(0.9, 1.15, p.c[0]), 0.));
    p = dmad(p, n, o);
    return d3(p.c[0] * sign_of(q.c[0]), p.c[1], q.c[1]);
}

typedef struct { Mem *mem; } LorryLamp;
static D2s lorry_lamp(const LorryLamp *me, double x) {
    return drawn_round(me->mem, THE(D3s, {{x - 0.20, 0.55, 0.03}}, {{x + 0.24, 0.55, 0.05}}, {{x + 0.24, 0.76, 0.05}}, {{x - 0.16, 0.76, 0.05}}), 3);
}

typedef struct { size_t i5; double h2; } LorryZ;
static double lorry_z(const LorryZ *me, double t) { return 0.605 - 0.013 * (double)me->i5 + 0.13 * power(t * me->h2 / 0.62, 2); }

static void inside(Craft *b);
static void cargo(Craft *b);

void truck_lorry(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    craft_bone(b, c, "root", d3(0., 0., 0.85), d3(0., 0., 1.));
    Cab k = cab_new(mem);
    LorrySkin skin = {k};
    craft_bone(b, "cab", c, d3(0., NOSE + 0.12, 0.72), d3(1., 0., 0.));
    Lay l = craft_lay(b, 0.10);
    // ---- cab: a screen, a face under it, doors, corners, a roof
    double z0 = 1.74, z1 = 2.60, sx = 0.985;
    D2s screen = drawn_round(mem, THE(D3s, {{-cab_nose(&k, sx, z0).c[0], cab_nose(&k, 0., z0).c[1], 0.06}},
        {{cab_nose(&k, sx, z0).c[0], cab_nose(&k, 0., z0).c[1], 0.06}}, {{cab_nose(&k, sx - 0.05, z1).c[0], cab_nose(&k, 0., z1).c[1], 0.08}},
        {{-cab_nose(&k, sx - 0.05, z1).c[0], cab_nose(&k, 0., z1).c[1], 0.08}}), 4);
    LorryDoor door = {mem, k};
    double d0 = 1.055, d1 = 2.70, dl = cab_side(&k, NOSE + 1.0, d0).c[1], dh = cab_side(&k, NOSE + 1.0, d1).c[1];
    D2s l2 = lorry_door(&door, 1.2), l3 = lorry_door(&door, 1.2), l4 = lorry_door(&door, 1.2), l5 = lorry_door(&door, 1.2);
    D2s l6 = lorry_door(&door, 1.2);
    D2s dq = drawn_round(mem, THE(D3s, {{AT(l2, 0).c[0], dl, 0.05}}, {{AT(l3, 1).c[0], dl, 0.05}}, {{AT(l4, 1).c[0], dh, 0.07}},
        {{AT(l5, 0).c[0] + 0.13, dh, 0.07}}, {{AT(l6, 0).c[0], cab_side(&k, NOSE + 0.62, 1.86).c[1], 0.10}}), 4);
    double wl = cab_side(&k, NOSE + 1.0, 1.80).c[1], wh = cab_side(&k, NOSE + 1.0, 2.56).c[1];
    D2s l7 = lorry_door(&door, 1.2), l8 = lorry_door(&door, 1.2), l9 = lorry_door(&door, 1.2), l10 = lorry_door(&door, 1.2);
    D2s l11 = lorry_door(&door, 1.2), l12 = lorry_door(&door, 1.2), l13 = lorry_door(&door, 1.2);
    D2s win = drawn_round(mem, THE(D3s, {{AT(l7, 0).c[0] + 0.075, wl - 0.10, 0.05}}, {{AT(l8, 0).c[0] + 0.38, wl - 0.10, 0.10}},
        {{AT(l9, 0).c[0] + 0.50, wl, 0.08}}, {{AT(l10, 1).c[0] - 0.075, wl, 0.05}}, {{AT(l11, 1).c[0] - 0.075, wh, 0.06}},
        {{AT(l12, 0).c[0] + 0.21, wh, 0.07}}, {{AT(l13, 0).c[0] + 0.075, wl + 0.09, 0.09}}), 4);
    double bot = 0.012, top = wrap_row(&k.w, 10.4), end = wrap_long(&k.w) - 0.003, mask = cab_nose(&k, 0., 1.64).c[1];
    double bump = cab_nose(&k, 0., 0.95).c[1];
    D2s grille = drawn_round(mem, THE(D3s, {{-cab_nose(&k, 0.74, 1.2).c[0], cab_nose(&k, 0., 1.02).c[1], 0.03}},
        {{cab_nose(&k, 0.74, 1.2).c[0], cab_nose(&k, 0., 1.02).c[1], 0.03}}, {{cab_nose(&k, 0.80, 1.2).c[0], cab_nose(&k, 0., 1.46).c[1], 0.05}},
        {{-cab_nose(&k, 0.80, 1.2).c[0], cab_nose(&k, 0., 1.46).c[1], 0.05}}), 3);
    // Its face lifts as a flap; the frame round the screen is black.
    double face_x = cab_nose(&k, 0.93, 1.3).c[0];
    shell_panel(craft_on(b, "cab", PAINT), (Surf){lorry_skin, &skin}, drawn_boxed(mem, -face_x, bump, face_x, mask, 0.03), THE(Outlines, grille),
        (Lay){.step = l.step, .gap = l.gap, .r = l.r, .deep = 0.022, .out = l.out, .back = l.back, .flip = l.flip});
    shell_panel(craft_on(b, "cab", TRIM), (Surf){lorry_skin, &skin}, grille, (Outlines){0}, (Lay){.step = l.step, .out = -0.060, .back = l.back,
        .flip = l.flip});
    Reals rows = {0};
    for (size_t i = 0; i < 6; i++) PUSH(mem, rows, mix(cab_nose(&k, 0., 1.065).c[1], cab_nose(&k, 0., 1.42).c[1], (double)i / 5.));
    car_bars(b, "cab", (Surf){lorry_skin, &skin}, d2(-cab_nose(&k, 0.755, 1.2).c[0], cab_nose(&k, 0.755, 1.2).c[0]), rows, 0.012, 0.022, TRIM);
    car_bars(b, "cab", (Surf){lorry_skin, &skin}, d2(-cab_nose(&k, 0.755, 1.2).c[0], cab_nose(&k, 0.755, 1.2).c[0]), THE(Reals, AT(rows, 5) + 0.015),
        0.002, 0.012, METAL);
    shell_turned(craft_on(b, "cab", METAL), stand_along(cab_at(&k, d2(0., mix(AT(rows, 2), AT(rows, 3), 0.5))), d3(0., -1., 0.), d3(1., 0., 0.)),
        THE(D2s, {{0.085, -0.01}}, {{0.085, 0.006}}, {{0.075, 0.012}}, {{0.060, 0.012}}, {{0.058, 0.006}}, {{0., 0.008}}), 24);
    D2s corner_top = drawn_round(mem, THE(D3s, {{face_x, mask, 0.}}, {{cab_side(&k, NOSE + 0.60, 1.60).c[0], mask, 0.}},
        {{cab_side(&k, NOSE + 0.60, 1.60).c[0], bump, 0.}}, {{face_x, bump, 0.}}), 1);
    D2s l14 = lorry_door(&door, 1.2), l15 = lorry_door(&door, 1.2), l16 = lorry_door(&door, 1.2);
    D2s l17 = lorry_door(&door, 1.2), l18 = lorry_door(&door, 1.2), l19 = lorry_door(&door, 1.2);
    shell_panel(craft_on(b, "cab", TRIM), (Surf){lorry_skin, &skin}, THE(D2s, {{-AT(l14, 0).c[0], mask}}, {{AT(l15, 0).c[0], mask}}, {{AT(l16, 0).c[0],
        cab_side(&k, NOSE + 0.62, 1.86).c[1]}}, {{AT(l17, 0).c[0] + 0.13, dh}}, {{cab_nose(&k, sx, z1).c[0] + 0.02, dh}},
        {{-cab_nose(&k, sx, z1).c[0] - 0.02, dh}}, {{-AT(l18, 0).c[0] - 0.13, dh}}, {{-AT(l19, 0).c[0], cab_side(&k, NOSE + 0.62, 1.86).c[1]}}),
        THE(Outlines, screen), l);
    car_glaze(b, "cab", (Surf){lorry_skin, &skin}, screen, 0.022, 0.20);
    Craft *half = craft_half(b);
    const char *cab = "cab";
    shell_panel(craft_on(half, cab, PAINT), (Surf){lorry_skin, &skin}, corner_top, (Outlines){0}, l);
    // The wall behind the door and over it, with a rib.
    D2s y = lorry_door(&door, 1.2);
    // Under it goes round the wheel as far as that needs to steer.
    D2s wall = KEPT(mem, D2s, {{AT(y, 0).c[0], bot}});
    for (size_t i2 = 0; i2 <= 12; i2++) {
        double t = radians(mix(166., 53., (double)i2 / 12.)), at = FRONT + 0.55 * cos(t);
        PUSH(mem, wall, cab_side(&k, least(at, BACK - 0.012), most(0.50 + 0.55 * sin(t), 0.64)));
    }
    PUSH(mem, wall, d2(end, LAST(wall).c[1]));
    APPEND(mem, wall, THE(D2s, {{end, top}}, {{cab_nose(&k, sx, z1).c[0] + 0.02, top}}, {{cab_nose(&k, sx, z1).c[0] + 0.02, dh}}, {{AT(y, 0).c[0] + 0.13, dh}}, {{AT(y, 1).c[0], dh}},
        {{AT(y, 1).c[0], dl}}, {{AT(y, 0).c[0], dl}}));
    shell_panel(craft_on(half, cab, PAINT), (Surf){lorry_skin, &skin}, wall, (Outlines){0}, l);
    craft_bone(half, "door_l", cab, d3(HALF, NOSE + 0.60, 1.8), d3(0., 0., 1.));
    shell_panel(craft_on(half, "door_l", PAINT), (Surf){lorry_skin, &skin}, dq, THE(Outlines, win),
        (Lay){.step = l.step, .gap = l.gap, .r = l.r, .deep = 0.045, .out = l.out, .back = true, .flip = l.flip});
    car_glaze(half, "door_l", (Surf){lorry_skin, &skin}, win, 0.016, 0.22);
    D3 h = cab_at(&k, d2(AT(y, 1).c[0] - 0.10, wl - 0.10));
    shell_block(craft_on(half, "door_l", TRIM), stand_at(h), d3(-0.004, -0.11, -0.035), d3(0.006, 0.055, 0.035), 0.003);
    shell_tube(craft_on(half, "door_l", TRIM), drawn_curve(mem, THE(D3s, dadd(h, d3(0.002, -0.095, 0.)), dadd(h, d3(0.035, -0.08, 0.)),
        dadd(h, d3(0.035, 0.03, 0.)), dadd(h, d3(0.002, 0.045, 0.))), 3), 0.009, 8);
    FOR(double, z, 1.15, 2.35) {
        D3 by = cab_at(&k, cab_side(&k, NOSE + 0.60, z));   // the cab leans in as it goes up
        shell_rod(craft_on(half, cab, TRIM), dadd(by, d3(-0.002, 0., -0.05)), dadd(by, d3(-0.002, 0., 0.05)), 0.013, 8);
    }
    // Steps up to it, a rail to hold.
    FOR(D2, q, {{0.42, 0.06}}, {{0.70, 0.}}) {
        double z2 = q.c[0], x = q.c[1];
        Stand f = stand_at(d3(HALF - 0.17 + x * 0.5, NOSE + 0.725, z2));
        shell_block(craft_on(half, cab, STEEL), f, d3(-0.13, -0.105, -0.012), d3(0.13, 0.105, 0.012), 0.004);
        for (size_t i2 = 0; i2 < 4; i2++) {
            shell_block(craft_on(half, cab, STEEL), f, d3(-0.11, -0.085 + 0.05 * (double)i2, 0.01), d3(0.11, -0.065 + 0.05 * (double)i2, 0.020),
                0.002);
        }
    }
    shell_panel(craft_on(half, cab, TRIM), (Surf){lorry_skin2, NULL}, drawn_round(mem, THE(D3s, {{NOSE + 0.60, 0.36, 0.03}}, {{NOSE + 0.855, 0.36,
        0.03}}, {{NOSE + 0.885, 1.045, 0.02}}, {{NOSE + 0.60, 1.045, 0.02}}), 2), THE(Outlines, drawn_boxed(mem, NOSE + 0.635, 0.44, NOSE + 0.82, 0.60,
        0.03), drawn_boxed(mem, NOSE + 0.635, 0.715, NOSE + 0.82, 0.87, 0.03)), (Lay){.step = 0.3, .r = 0.006, .deep = 0.03, .out = l.out,
        .back = l.back, .flip = l.flip});
    shell_tube(craft_on(half, cab, TRIM), drawn_curve(mem, THE(D3s, {{HALF - 0.01, NOSE + 1.57, 1.15}}, {{HALF + 0.045, NOSE + 1.57, 1.20}},
        {{HALF + 0.045, NOSE + 1.57, 2.05}}, {{HALF - 0.01, NOSE + 1.57, 2.10}}), 4), 0.014, 8);
    // Mirrors on an arm before the door.
    D3 a = cab_at(&k, d2(AT(y, 0).c[0] - 0.05, cab_side(&k, NOSE + 0.55, 2.52).c[1]));
    shell_tube(craft_on(half, cab, TRIM), drawn_curve(mem, THE(D3s, a, dadd(a, d3(0.14, -0.08, 0.05)), dadd(a, d3(0.24, -0.10, -0.02)),
        dadd(a, d3(0.24, -0.10, -0.62))), 4), 0.013, 8);
    FOR(D2, q2, {{-0.22, 0.17}}, {{-0.51, 0.095}}) {
        double z2 = q2.c[0], h2 = q2.c[1];
        Stand f = stand_turn(stand_at(dadd(a, d3(0.25, -0.12, z2))), 2, -8.);
        shell_slab(craft_on(half, cab, TRIM), (Stand){f.o, f.x, f.z, dmul(f.y, -1.)}, drawn_boxed(mem, -0.105, -h2, 0.105, h2, 0.035), -0.035, 0.035,
            0.018);
        shell_slab(craft_on(half, cab, METAL), (Stand){f.o, f.x, f.z, dmul(f.y, -1.)}, drawn_boxed(mem, -0.092, -h2 + 0.014, 0.092, h2 - 0.014, 0.028),
            -0.0385, -0.030, 0.001);
    }
    // Bumper corner with lamps.
    craft_pair(b, half);
    // Its roof, and a deflector on it that leads the air over the box.
    shell_panel(craft_on(b, "cab", PAINT), (Surf){lorry_skin, &skin}, mirrored(mem, THE(D2s, {{0., top}}, {{wrap_col(&k.w, 3.), top}}, {{end, top}},
        {{end, wrap_high(&k.w) - 0.004}}, {{0., wrap_high(&k.w) - 0.004}})), (Outlines){0}, (Lay){.step = l.step * 1.3, .gap = l.gap, .r = l.r,
        .deep = l.deep, .out = l.out, .back = l.back, .flip = l.flip});
    // The brow between the screen and the roof.
    double brow = cab_nose(&k, sx, z1).c[0] + 0.02;
    shell_panel(craft_on(b, "cab", PAINT), (Surf){lorry_skin, &skin}, THE(D2s, {{-brow, dh}}, {{brow, dh}}, {{brow, top}}, {{-brow, top}}), (Outlines){0},
        l);
    // Its back wall ends over the wheels, which steer before it.
    shell_slab(craft_on(b, "cab", PAINT), (Stand){d3(0., BACK, 0.), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)},
        drawn_round(mem, THE(D3s, {{-0.60, 0.64, 0.02}}, {{0.60, 0.64, 0.02}}, {{0.60, 1.06, 0.02}}, {{HALF - 0.01, 1.06, 0.02}}, {{HALF - 0.04, 2.70, 0.10}}, {{0.7, 2.885, 0.3}},
        {{-0.7, 2.885, 0.3}}, {{-HALF + 0.04, 2.70, 0.10}}, {{-HALF + 0.01, 1.06, 0.02}}, {{-0.60, 1.06, 0.02}}), 3), -0.03, 0.006, 0.006);
    // A hatch before it, with a seal under its lid.
    Stand lid = stand_turn(stand_at(d3(0., NOSE + 0.84, 2.900)), 0, 2.);
    shell_block(craft_on(b, "cab", RUBBER), lid, d3(-0.335, -0.185, -0.03), d3(0.335, 0.185, 0.012), 0.010);
    shell_block(craft_on(b, "cab", PAINT), lid, d3(-0.35, -0.20, 0.012), d3(0.35, 0.20, 0.036), 0.011);
    shell_grid(craft_on(b, "cab", PAINT), (Surf){lorry_wind, NULL}, 16, 8, true);
    shell_grid(craft_on(b, "cab", PAINT), (Surf){lorry_wind_in, NULL}, 16, 8, true);
    FOR(double, s, -1., 1.) {
        Shell f = (Shell){.mem = mem};
        D2s o = {0};
        for (size_t i2 = 0; i2 <= 8; i2++) { D3 p = lorry_wind(NULL, d2(1., (double)i2 / 8.)); PUSH(mem, o, d2(p.c[1], p.c[2])); }
        D2 q4 = d2(NOSE + 1.77, 2.86);
        PUSH(mem, o, q4);
        shell_slab(&f, (Stand){d3(0.915, 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)}, o, 0., 0.03, 0.008);
        Shell k2 = shell_put(&f, HERE, d3(s, 1., 1.));
        shell_add(craft_on(b, "cab", PAINT), &k2);
    }
    FOR(double, x, -0.62, 0., 0.62) {
        D3 p = cab_at(&k, d2(wrap_col(&k.w, 0.0) + x * 0.9, wrap_row(&k.w, 10.9)));
        p = d3(x, p.c[1] + 0.05, 2.90);
        shell_block(craft_on(b, "cab", AMBER), stand_at(p), d3(-0.05, -0.03, -0.02), d3(0.05, 0.03, 0.022), 0.012);
    }
    // A sun visor over the screen, wipers.
    D3s vis = {0};
    for (size_t i2 = 0; i2 <= 14; i2++) {
        D2 q4 = d2(mix(-cab_nose(&k, 0.93, 2.62).c[0], cab_nose(&k, 0.93, 2.62).c[0], (double)i2 / 14.), cab_nose(&k, 0., 2.655).c[1]);
        PUSH(mem, vis, dadd(cab_at(&k, q4), d3(0., -0.13, -0.01)));
    }
    shell_swept(craft_on(b, "cab", TRIM), vis, THE(D2s, {{-0.10, -0.045}}, {{-0.09, -0.052}}, {{0.12, 0.028}}, {{0.12, 0.036}}, {{0.0, 0.004}}),
        d3(0., 0., 1.), false);
    truck_wipers(b, "cab", (Surf){lorry_skin, &skin}, THE(D2s, {{-0.50, 0.42}}, {{0.10, 0.42}}, {{0.68, 0.36}}), cab_nose(&k, 0., z0 - 0.045).c[1],
        0.62);
    // ---- bumper on the frame: a deep moulding with lamps let into it
    LorryS s2 = {k};
    LorryLamp lamp = {mem};
    D2s step = drawn_boxed(mem, -0.42, 0.40, 0.42, 0.50, 0.02);
    D2s h0 = lorry_lamp(&lamp, 0.86), h1 = truck_mirror_line(mem, lorry_lamp(&lamp, 0.86));
    double side_end = cab_side(&k, NOSE + 0.585, 1.2).c[0];
    shell_panel(craft_on(b, c, PAINT), (Surf){lorry_s, &s2}, drawn_round(mem, THE(D3s, {{-side_end, 0.36, 0.03}}, {{side_end, 0.36, 0.03}}, {{side_end,
        0.93, 0.02}}, {{-side_end, 0.93, 0.02}}), 3), THE(Outlines, AGAIN(mem, h0), AGAIN(mem, h1), AGAIN(mem, step)),
        (Lay){.step = l.step, .gap = l.gap, .r = 0.008, .deep = 0.05, .out = l.out, .back = l.back, .flip = l.flip});
    shell_panel(craft_on(b, c, TRIM), (Surf){lorry_s, &s2}, step, (Outlines){0}, (Lay){.step = l.step, .out = -0.05, .back = l.back, .flip = l.flip});
    car_plate(b, c, dadd(lorry_s(&s2, d2(0., 0.68)), d3(0., -0.004, 0.)), d3(0., -1., 0.), 1.);
    Craft *half2 = craft_half(b);
    shell_panel(craft_on(half2, c, TRIM), (Surf){lorry_s, &s2}, h0, (Outlines){0}, (Lay){.step = l.step, .out = -0.085, .back = l.back, .flip = l.flip});
    FOR(D2, q4, {{0.775, 0.072}}, {{0.955, 0.060}}) {
        double x2 = q4.c[0], r = q4.c[1];
        D3 p = lorry_s(&s2, d2(x2, 0.655)), n = dunit(dadd(surf_way((Surf){lorry_s, &s2}, d2(x2, 0.655)), d3(0., -0.8, 0.)));
        gear_bowl(half2, c, stand_along(dmad(p, n, -0.035), n, d3(1., 0., 0.)), r, LAMP);
    }
    shell_panel(craft_on(half2, c, GLASS), (Surf){lorry_s, &s2}, h0, (Outlines){0}, (Lay){.step = l.step, .gap = 0.002, .r = 0.003, .deep = 0.004,
        .out = 0.001, .back = l.back, .flip = l.flip});
    D3 q5 = lorry_s(&s2, d2(1.17, 0.655));
    shell_block(craft_on(half2, c, AMBER), stand_at(q5), d3(-0.03, -0.05, -0.05), d3(0.012, 0.05, 0.05), 0.008);
    craft_pair(b, half2);
    // ---- inside the cab
    inside(b);
    // ---- frame: two channels with cross beams, and what hangs from it
    double y0 = NOSE + 0.12, y1 = 3.72;
    Craft *half3 = craft_half(b);
    Shell *s3 = craft_on(half3, c, STEEL);
    D2s ch = KEPT(mem, D2s, {{-0.045, -0.13}}, {{0.045, -0.13}}, {{0.045, -0.12}}, {{-0.034, -0.12}}, {{-0.034, 0.12}}, {{0.045, 0.12}},
        {{0.045, 0.13}}, {{-0.045, 0.13}});
    Rings rings = {0};
    FOR(double, y2, y0, y1) {
        D3s ring = {0};
        for (size_t j = ch.n; j--;) { D2 q6 = AT(ch, j); PUSH(mem, ring, d3(0.42 + q6.c[0], y2, 0.86 + q6.c[1])); }
        PUSH(mem, rings, ring);
    }
    shell_loft(s3, rings, true, true, true);
    for (size_t i3 = 0; i3 < 22; i3++) {
        double y3 = mix(y0 + 0.2, y1 - 0.15, (double)i3 / 21.);
        FOR(double, z2, 0.79, 0.93) shell_stud(s3, d3(0.466 - 0.079, y3, z2), d3(1., 0., 0.), 0.012, 6);
    }
    craft_pair(b, half3);
    Shell *s4 = craft_on(b, c, STEEL);
    FOR(double, y3, -3.2, -2.1, -0.9, 0.3, 1.45, 2.75, 3.65) shell_block(s4, HERE, d3(-0.40, y3 - 0.05, 0.78), d3(0.40, y3 + 0.05, 0.94), 0.012);
    // Engine, gearbox, shaft, back axle.
    shell_block(s4, HERE, d3(-0.33, -3.05, 0.62), d3(0.33, -2.15, 1.18), 0.05);
    shell_block(s4, HERE, d3(-0.22, -2.95, 1.16), d3(0.22, -2.25, 1.30), 0.05);
    for (size_t i4 = 0; i4 < 6; i4++) shell_rod(s4, d3(0.33, -2.95 + 0.14 * (double)i4, 1.05), d3(0.42, -2.95 + 0.14 * (double)i4, 1.0), 0.035, 10);
    shell_block(s4, HERE, d3(-0.17, -2.15, 0.68), d3(0.17, -1.5, 1.02), 0.06);
    shell_rod(s4, d3(0., -1.5, 0.84), d3(0., 1.55, 0.66), 0.05, 14);
    FOR(D2, q6, {{-1.46, 0.838}}, {{0.02, 0.752}}, {{1.50, 0.665}}) {
        double y4 = q6.c[0], z2 = q6.c[1];
        shell_turned(s4, (Stand){d3(0., y4, z2), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)},
            THE(D2s, {{0.05, -0.08}}, {{0.085, -0.05}}, {{0.085, 0.05}}, {{0.05, 0.08}}), 12);
    }
    // Tank, battery box, air bottles, guards along the sides.
    shell_slab(craft_on(b, c, METAL), (Stand){d3(-0.90, 0., 0.68), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)},
        drawn_boxed(mem, -0.27, -0.27, 0.27, 0.27, 0.09), -0.55, 0.95, 0.015);
    FOR(double, y4, -0.68, 0.0, 0.40) {
        D2s o = drawn_round(mem, THE(D3s, {{-0.278, -0.278, 0.09}}, {{0.278, -0.278, 0.09}}, {{0.278, 0.278, 0.09}}, {{-0.278, 0.278, 0.09}}), 4);
        D3s ring = {0};
        EACH(D2, q7, o) PUSH(mem, ring, d3(-0.90 + q7.c[0], y4, 0.68 + q7.c[1]));
        shell_swept(craft_on(b, c, STEEL), ring, drawn_boxed(mem, -0.028, -0.004, 0.028, 0.004, 0.001), d3(0., 1., 0.), true);
    }
    shell_turned(craft_on(b, c, TRIM), (Stand){d3(-1.12, -0.80, 0.93), d3(1., 0., 0.), d3(0., 1., 0.), d3(-0.35, 0., 0.94)},
        THE(D2s, {{0.055, 0.}}, {{0.055, 0.03}}, {{0.045, 0.038}}, {{0., 0.04}}), 16);
    shell_block(craft_on(b, c, TRIM), HERE, d3(0.62, -1.05, 0.44), d3(1.12, -0.35, 0.92), 0.02);
    shell_block(craft_on(b, c, TRIM), HERE, d3(0.61, -1.06, 0.80), d3(1.13, -0.34, 0.94), 0.02);
    FOR(D2, q7, {{-0.02, 0.56}}, {{-0.02, 0.80}}) {
        double y5 = q7.c[0], z2 = q7.c[1];
        shell_turned(craft_on(b, c, SECOND), (Stand){d3(0.88, y5 + 0.35, z2), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)},
            THE(D2s, {{0.03, -0.38}}, {{0.085, -0.365}}, {{0.108, -0.33}}, {{0.108, 0.33}}, {{0.085, 0.365}}, {{0.03, 0.38}}), 18);
        // Two straps round each, and an arm to the frame.
        FOR(double, y6, y5 + 0.13, y5 + 0.57) {
            shell_turned(craft_on(b, c, STEEL), (Stand){d3(0.88, y6, z2), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)},
                THE(D2s, {{0.104, -0.018}}, {{0.1115, -0.016}}, {{0.1115, 0.016}}, {{0.104, 0.018}}), 18);
            shell_block(craft_on(b, c, STEEL), HERE, d3(0.36, y6 - 0.018, z2 - 0.03), d3(0.785, y6 + 0.018, z2 + 0.03), 0.004);
        }
    }
    Craft *half4 = craft_half(b);
    FOR(double, z2, 0.50, 0.74) {
        shell_swept(craft_on(half4, c, METAL), THE(D3s, {{1.20, 0.62, z2}}, {{1.20, 1.28, z2}}), drawn_boxed(mem, -0.012, -0.045, 0.012, 0.045, 0.005),
            d3(0., 0., 1.), false);
    }
    FOR(double, y5, 0.72, 1.18) shell_block(craft_on(half4, c, STEEL), HERE, d3(1.165, y5 - 0.025, 0.42), d3(1.192, y5 + 0.025, 1.05), 0.004);
    // Mudguards and flaps.
    FOR(D2, q8, {{FRONT, 0.60}}, {{2.02, 0.60}}) {
        double y6 = q8.c[0], a2 = q8.c[1];
        D2 x2 = y6 < 0. ? d2(0.80, 1.14) : d2(0.60, 1.20);
        D2s l20 = drawn_arc(mem, y6, 0.50, a2, y6 < 0. ? -8. : 8., y6 < 0. ? 188. : 172., 20);
        D3s ring = {0};
        EACH(D2, q9, l20) PUSH(mem, ring, d3(x2.c[0], q9.c[0], q9.c[1]));
        D3s ring2 = {0};
        EACH(D2, q10, l20) PUSH(mem, ring2, d3(x2.c[1], q10.c[0], q10.c[1]));
        D3s ring3 = {0};
        EACH(D2, q11, l20) PUSH(mem, ring3, d3(x2.c[1] + 0.012, y6 + (q11.c[0] - y6) * 0.985, 0.50 + (q11.c[1] - 0.50) * 0.985 - 0.02));
        shell_loft(craft_on(half4, y6 < 0. ? "cab" : c, TRIM), THE(Rings, ring, ring2, ring3), false, false, false);
        D3s ring4 = {0};
        for (size_t j = l20.n; j--;) {
            D2 q12 = AT(l20, j);
            PUSH(mem, ring4, d3(x2.c[0], y6 + (q12.c[0] - y6) * 0.99, 0.50 + (q12.c[1] - 0.50) * 0.99));
        }
        D3s ring5 = {0};
        for (size_t j2 = l20.n; j2--;) {
            D2 q12 = AT(l20, j2);
            PUSH(mem, ring5, d3(x2.c[1], y6 + (q12.c[0] - y6) * 0.99, 0.50 + (q12.c[1] - 0.50) * 0.99));
        }
        shell_loft(craft_on(half4, y6 < 0. ? "cab" : c, TRIM), THE(Rings, ring4, ring5), false, false, false);
    }
    shell_block(craft_on(half4, c, RUBBER), HERE, d3(0.62, 2.70, 0.24), d3(1.20, 2.715, 0.72), 0.004);
    shell_block(craft_on(half4, c, STEEL), HERE, d3(0.36, 2.672, 0.665), d3(1.20, 2.702, 0.725), 0.004);
    // Lamps at the back.
    Stand f = (Stand){d3(0.86, 3.80, 0.80), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)};
    shell_block(craft_on(half4, c, TRIM), f, d3(-0.24, -0.075, -0.05), d3(0.24, 0.075, 0.012), 0.010);
    FOR(Tup1, k2, {-0.155, RED}, {0., AMBER}, {0.155, RED}) {
        double x2 = k2.a;
        Stuff m = k2.b;
        shell_block(craft_on(half4, c, m), f, d3(x2 - 0.070, -0.058, 0.), d3(x2 + 0.070, 0.058, 0.026), 0.009);
    }
    craft_pair(b, half4);
    shell_block(craft_on(b, c, STEEL), HERE, d3(-1.15, 3.66, 0.44), d3(1.15, 3.76, 0.56), 0.015);
    FOR(double, x2, -0.7, 0.7) shell_block(craft_on(b, c, STEEL), HERE, d3(x2 - 0.03, 3.60, 0.50), d3(x2 + 0.03, 3.67, 0.90), 0.006);
    car_plate(b, c, d3(0., 3.775, 0.80), d3(0., 1., 0.), 1.);
    // Exhaust behind the cab.
    shell_turned(craft_on(b, c, METAL), stand_at(d3(-1.02, BACK + 0.17, 0.95)), THE(D2s, {{0.05, -0.3}}, {{0.05, 0.}}, {{0.095, 0.03}}, {{0.10, 0.06}},
        {{0.10, 1.05}}, {{0.095, 1.08}}, {{0.055, 1.12}}, {{0.055, 1.80}}), 20);
    gear_mouth(b, c, stand_along(d3(-1.02, BACK + 0.17, 2.90), d3(0., 0.35, 1.), d3(1., 0., 0.)), 0.056, 0.18);
    cargo(b);
    // ---- wheels
    Wheel w = (Wheel){.r = 0.50, .wide = 0.29, .rim = 0.292, .tread = TREAD_TRUCK, .kind = RIM_TRUCK, .disc = 0.20, .painted = true, .of = SECOND};
    Craft *half5 = craft_half(b);
    FOR(Tup2, k3, {"front_l", 1.00, FRONT, false}, {"rear_l", 1.03, 2.02, true}) {
        const char *n = k3.a;
        double x3 = k3.b, y6 = k3.c;
        bool twin = k3.d;
        const char *hub = craft_name(mem, "hub_%s", n);
        craft_bone(half5, hub, c, d3(x3, y6, 0.50), d3(0., 0., 1.));
        craft_bone(half5, craft_name(mem, "wheel_%s", n), hub, d3(x3, y6, 0.50), d3(1., 0., 0.));
        gear_wheel(half5, n, d3(x3, y6, 0.50), w, twin);
        // Leaves of a spring, bent, under the frame, and its clips.
        Shell *s5 = craft_on(half5, c, STEEL);
        for (size_t i5 = 0; i5 < 5; i5++) {
            double h2 = 0.62 - 0.105 * (double)i5;
            LorryZ z3 = {i5, h2};
            D3s ring = {0};
            for (size_t k4 = 0; k4 <= 8; k4++) { double t = (double)k4 / 4. - 1.; PUSH(mem, ring, d3(0.46, y6 + t * h2, lorry_z(&z3, t))); }
            shell_swept(s5, ring, drawn_boxed(mem, -0.036, -0.006, 0.036, 0.006, 0.002), d3(0., 0., 1.), false);
        }
        FOR(double, d, -0.62, 0.62) shell_block(s5, stand_at(d3(0.46, y6 + d, 0.76)), d3(-0.045, -0.035, -0.05), d3(0.045, 0.035, 0.08), 0.01);
        FOR(double, d2, -0.06, 0.06) {
            shell_tube(s5, THE(D3s, {{0.42, y6 + d2, 0.42}}, {{0.42, y6 + d2, 0.66}}), 0.011, 6);
            shell_tube(s5, THE(D3s, {{0.50, y6 + d2, 0.42}}, {{0.50, y6 + d2, 0.66}}), 0.011, 6);
        }
        double hub_x = twin ? 0.70 : 0.86;
        shell_rod(s5, d3(0., y6, 0.50), d3(hub_x, y6, 0.50), twin ? 0.075 : 0.055, 14);
    }
    craft_pair(b, half5);
    Shell *s5 = craft_on(b, c, STEEL);
    shell_turned(s5, (Stand){d3(0., 2.02, 0.50), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)},
        THE(D2s, {{0.05, -0.26}}, {{0.17, -0.21}}, {{0.23, -0.08}}, {{0.23, 0.06}}, {{0.14, 0.20}}, {{0.07, 0.36}}), 18);
}

D2s truck_mirror_line(Mem *mem, D2s l) { D2s o = {0}; for (size_t j = l.n; j--;) { D2 q = AT(l, j); PUSH(mem, o, d2(-q.c[0], q.c[1])); } return o; }

typedef struct { Surf s; } WipersOn;
static D3 wipers_on(const WipersOn *me, double a, double c, double o) { D2 q = d2(a, c); return dmad(surf_at(me->s, q), surf_way(me->s, q), o); }

static D2s wipers_cut(const void *of, Mem *mem, double t) {
    (void)of;
    return drawn_boxed(mem, -0.012 + 0.006 * t, -0.004, 0.012 - 0.006 * t, 0.004, 0.002);
}

/// Wipers lying at the foot of a screen: where each turns, along the screen, and how long it is.
void truck_wipers(Craft *b, const char *bone, Surf s, D2s at, double foot, double blade) {
    Mem *mem = b->mem;
    EACH(D2, q, at) {
        double x = q.c[0], long_ = q.c[1];
        WipersOn on = {s};
        Stand f = stand_along(wipers_on(&on, x, foot, 0.), surf_way(s, d2(x, foot)), d3(1., 0., 0.));
        shell_turned(craft_on(b, bone, TRIM), f, THE(D2s, {{0.020, -0.01}}, {{0.020, 0.012}}, {{0.012, 0.024}}, {{0., 0.026}}), 10);
        shell_swept_by(craft_on(b, bone, TRIM), THE(D3s, wipers_on(&on, x, foot, 0.020), wipers_on(&on, x - long_ * 0.5, foot + 0.045, 0.024),
            wipers_on(&on, x - long_, foot + 0.075, 0.018)), (Outline){wipers_cut, NULL}, surf_way(s, d2(x, foot)), false);
        size_t n = 8;
        D3s ring = {0};
        for (size_t i = 0; i <= n; i++) {
            PUSH(mem, ring, wipers_on(&on, x - long_ + mix(-0.5, 0.5, (double)i / (double)n) * blade,
                foot + 0.075 + 0.012 * ((double)i / (double)n - 0.5), 0.009));
        }
        shell_swept(craft_on(b, bone, RUBBER), ring, THE(D2s, {{-0.006, 0.005}}, {{-0.002, -0.009}}, {{0.002, -0.009}}, {{0.006, 0.005}},
            {{0., 0.010}}), surf_way(s, d2(x, foot)), false);
    }
}

static void inside(Craft *b) {
    Mem *mem = b->mem;
    Shell *s = craft_on(b, "cab", CABIN);
    shell_block(s, HERE, d3(-1.10, NOSE + 0.20, 1.02), d3(1.10, BACK - 0.03, 1.08), 0.01);
    shell_block(s, HERE, d3(-0.36, NOSE + 0.55, 1.08), d3(0.36, BACK - 0.05, 1.36), 0.05);
    D2s o = drawn_round(mem, THE(D3s, {{0.10, 1.66, 0.02}}, {{0.42, 1.68, 0.06}}, {{0.56, 1.60, 0.05}}, {{0.48, 1.42, 0.05}}, {{0.34, 1.20, 0.05}},
        {{0.10, 1.18, 0.02}}), 3);
    Rings rings = {0};
    FOR(double, x, -1.09, -0.86, 0.86, 1.09) {
        D3s ring = {0};
        EACH(D2, q, o) PUSH(mem, ring, d3(-x, NOSE + q.c[0] + (fabs(x) > 1. ? -0.02 : 0.), q.c[1]));
        PUSH(mem, rings, ring);
    }
    shell_loft(s, rings, true, true, true);
    shell_block(s, stand_turn(stand_at(d3(0.52, NOSE + 0.47, 1.73)), 0, -12.), d3(-0.23, -0.05, -0.04), d3(0.23, 0.05, 0.06), 0.03);
    Stand g = stand_turn(stand_at(d3(0.52, NOSE + 0.525, 1.735)), 0, -12.);
    g = (Stand){g.o, dmul(g.x, -1.), g.z, g.y};
    shell_block(craft_on(b, "cab", TRIM), g, d3(-0.20, -0.040, -0.01), d3(0.20, 0.052, 0.002), 0.004);
    FOR(D2, q, {{-0.135, 0.}}, {{0.135, 0.3}}) {
        double x2 = q.c[0], says = q.c[1];
        gear_dial(b, "cab", stand_move(g, d3(x2, 0.005, 0.002)), 0.043, says);
    }
    gear_screen(b, "cab", stand_move(g, d3(0., 0.005, 0.003)), 0.078, 0.040);
    Stand f = stand_along(d3(0.52, NOSE + 0.72, 1.60), d3(0., 0.50, 0.86), d3(1., 0., 0.));
    craft_bone(b, "steering", "cab", f.o, f.z);
    shell_turned(craft_on(b, "cab", CABIN), f, THE(D2s, {{0.05, -0.36}}, {{0.05, -0.05}}, {{0.04, -0.035}}), 12);
    gear_steering(b, "steering", f, 0.235);
    FOR(Tup3, k, {"seat_l", 0.52}, {"seat_r", -0.52}) {
        const char *n = k.a;
        double x2 = k.b;
        gear_seat(b, "cab", stand_at(d3(x2, NOSE + 1.22, 1.44)), 0.64, true);
        shell_turned(craft_on(b, "cab", CABIN), stand_at(d3(x2, NOSE + 1.24, 1.08)), THE(D2s, {{0.20, 0.}}, {{0.18, 0.05}}, {{0.13, 0.10}}, {{0.16,
            0.24}}), 16);
        craft_point(b, n, "cab", d3(x2, NOSE + 1.26, 1.52), d3(0., 0., 0.));
    }
    FOR(Tup3, k2, {"hand_l", 1.}, {"hand_r", -1.}) {
        const char *n = k2.a;
        double s2 = k2.b;
        craft_point(b, n, "steering", stand_of(f, d3(s2 * 0.235, 0., 0.)), d3(0., 0., 0.));
    }
}

typedef struct { Mem *mem; } CargoRibs;
static D2s cargo_ribs(const CargoRibs *me, size_t n, double long_) {
    double w = long_ / (double)n;
    D2s v = KEPT(me->mem, D2s, {{0., 0.}});
    for (size_t i = 0; i < n; i++) {
        double a = w * (double)i;
        APPEND(me->mem, v, THE(D2s, {{a + w * 0.30, 0.}}, {{a + w * 0.38, 0.018}}, {{a + w * 0.72, 0.018}}, {{a + w * 0.80, 0.}}));
    }
    PUSH(me->mem, v, d2(long_, 0.));
    return v;
}

typedef struct { Mem *mem; D2s l; double s; double x; double y0; } CargoRow;
static D3s cargo_row(const CargoRow *me, double z) {
    D3s v = {0};
    EACH(D2, q, me->l) PUSH(me->mem, v, d3(me->s * (me->x - 0.022 + q.c[1]), me->y0 + 0.08 + q.c[0], z));
    D3s x;
    if (me->s > 0.) { x = v; } else { D3s ring = {0}; for (size_t j = v.n; j--;) PUSH(me->mem, ring, AT(v, j)); x = ring; }
    return x;
}

typedef struct { Mem *mem; D2s l; double x; double y0; } CargoRow2;
static D3s cargo_row2(const CargoRow2 *me, double z) {
    D3s ring = {0};
    EACH(D2, q, me->l) PUSH(me->mem, ring, d3(-me->x + 0.08 + q.c[0], me->y0 + 0.022 - q.c[1], z));
    return ring;
}

/// The box: ribbed walls in a frame of rails, a door in two halves with their locking bars.
static void cargo(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    double x = 1.22, y0 = -1.52, y1 = 3.74, z0 = 1.10, z1 = 3.42;
    Stuff m = SECOND;
    // Floor on its bearers.
    shell_block(craft_on(b, c, STEEL), HERE, d3(-x, y0, z0), d3(x, y1, z0 + 0.05), 0.006);
    for (size_t i = 0; i < 12; i++) {
        double y = mix(y0 + 0.12, y1 - 0.12, (double)i / 11.);
        shell_block(craft_on(b, c, STEEL), HERE, d3(-x + 0.02, y - 0.025, z0 - 0.095), d3(x - 0.02, y + 0.025, z0 + 0.002), 0.006);
    }
    // Walls of pressed sheet: ribs stand out all along.
    CargoRibs ribs = {mem};
    FOR(double, s, 1., -1.) {
        D2s l = cargo_ribs(&ribs, 24, y1 - y0 - 0.16);
        CargoRow row = {mem, l, s, x, y0};
        shell_loft(craft_on(b, c, m), THE(Rings, cargo_row(&row, z0 + 0.08), cargo_row(&row, z1 - 0.08)), false, false, false);
        FOR(double, z, z0 + 0.03, z1 - 0.04) {
            shell_block(craft_on(b, c, METAL), HERE, d3(s > 0. ? x - 0.06 : -x - 0.012, y0 + 0.05, z - 0.055),
                d3(s > 0. ? x + 0.012 : -x + 0.06, y1 - 0.02, z + 0.055), 0.008);
        }
        // Reflectors along it.
        for (size_t i2 = 0; i2 < 4; i2++) {
            double y = mix(y0 + 0.5, y1 - 0.4, (double)i2 / 3.);
            shell_block(craft_on(b, c, AMBER), HERE, d3(s > 0. ? x + 0.008 : -x - 0.018, y - 0.045, z0 + 0.015),
                d3(s > 0. ? x + 0.018 : -x - 0.008, y + 0.045, z0 + 0.045), 0.003);
        }
    }
    D2s l = cargo_ribs(&ribs, 10, 2. * x - 0.16);
    CargoRow2 row = {mem, l, x, y0};
    shell_loft(craft_on(b, c, m), THE(Rings, cargo_row2(&row, z0 + 0.08), cargo_row2(&row, z1 - 0.08)), false, false, false);
    // Boards within, up its sides and its front, and the roof over them: seen when a door is open, or through a hole.
    double in = x - 0.035, at_front = y0 + 0.035;
    shell_loft(craft_on(b, c, WOOD), THE(Rings, KEPT(mem, D3s, {{in, y1 - 0.05, z0 + 0.04}}, {{in, at_front, z0 + 0.04}}, {{-in, at_front, z0 + 0.04}}, {{-in, y1 - 0.05, z0 + 0.04}}),
        KEPT(mem, D3s, {{in, y1 - 0.05, z1 - 0.01}}, {{in, at_front, z1 - 0.01}}, {{-in, at_front, z1 - 0.01}}, {{-in, y1 - 0.05, z1 - 0.01}})), false, false, false);
    FOR(D2, q, {{-x + 0.04, y0 + 0.04}}, {{x - 0.04, y0 + 0.04}}, {{-x + 0.04, y1 - 0.04}}, {{x - 0.04, y1 - 0.04}}) {
        double px = q.c[0], py = q.c[1];
        shell_block(craft_on(b, c, METAL), HERE, d3(px - 0.055, py - 0.055, z0 - 0.03), d3(px + 0.055, py + 0.055, z1 + 0.02), 0.012);
        FOR(double, z, z0, z1 - 0.03) {
            shell_block(craft_on(b, c, STEEL), stand_at(d3(px, py, z)), d3(-0.064, -0.064, -0.05), d3(0.064, 0.064, 0.05), 0.012);
        }
    }
    shell_block(craft_on(b, c, m), HERE, d3(-x + 0.01, y0 + 0.02, z1 - 0.02), d3(x - 0.01, y1 - 0.02, z1 + 0.012), 0.01);
    for (size_t i2 = 0; i2 < 9; i2++) {
        double y = mix(y0 + 0.3, y1 - 0.3, (double)i2 / 8.);
        shell_block(craft_on(b, c, m), HERE, d3(-x + 0.1, y - 0.03, z1 + 0.005), d3(x - 0.1, y + 0.03, z1 + 0.024), 0.008);
    }
    FOR(double, z, z0 + 0.03, z1 - 0.04) {
        shell_block(craft_on(b, c, METAL), HERE, d3(-x + 0.09, y1 - 0.09, z - 0.06), d3(x - 0.09, y1, z + 0.06), 0.008);
    }
    FOR(double, px, -x + 0.14, x - 0.14) {
        shell_block(craft_on(b, c, RED), HERE, d3(px - 0.05, y1, z1 - 0.055), d3(px + 0.05, y1 + 0.014, z1 - 0.025), 0.003);
    }
    Craft *half = craft_half(b);
    const char *d = "cargo_door_l";
    craft_bone(half, d, c, d3(x - 0.085, y1 + 0.02, 2.2), d3(0., 0., 1.));
    Stand f = (Stand){d3(0., y1 - 0.02, 0.), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)};
    double a0 = -x + 0.10, a1 = -0.006, h0 = z0 + 0.10, h1 = z1 - 0.11;
    shell_slab(craft_on(half, d, m), f, drawn_boxed(mem, a0, h0, a1, h1, 0.01), -0.02, 0.012, 0.005);
    for (size_t i3 = 0; i3 < 3; i3++) {
        double u = mix(h0, h1, (double)i3 / 3.) + 0.06, v = mix(h0, h1, (double)(i3 + 1) / 3.) - 0.06;
        shell_slab(craft_on(half, d, m), f, drawn_boxed(mem, a0 + 0.07, u, a1 - 0.07, v, 0.03), 0.010, 0.024, 0.008);
    }
    D3s ring = {0};
    D2s l2 = drawn_boxed(mem, a0, h0, a1, h1, 0.01);
    EACH(D2, q2, l2) PUSH(mem, ring, stand_of(f, d3(q2.c[0], q2.c[1], 0.008)));
    shell_swept(craft_on(half, d, RUBBER), ring, drawn_boxed(mem, -0.012, -0.010, 0.012, 0.010, 0.004), f.z, true);
    FOR(double, u, a1 - 0.20, a1 - 0.72) {
        shell_rod(craft_on(half, d, METAL), stand_of(f, d3(u, h0 - 0.05, 0.050)), stand_of(f, d3(u, h1 + 0.05, 0.050)), 0.017, 10);
        FOR(double, v, h0 + 0.02, h0 + 0.75, h1 - 0.75, h1 - 0.02) {
            shell_block(craft_on(half, d, STEEL), f, d3(u - 0.045, v - 0.030, 0.012), d3(u + 0.045, v + 0.030, 0.070), 0.008);
        }
        shell_swept(craft_on(half, d, STEEL), THE(D3s, stand_of(f, d3(u, h0 + 0.62, 0.075)), stand_of(f, d3(u + 0.20, h0 + 0.615, 0.082)),
            stand_of(f, d3(u + 0.42, h0 + 0.60, 0.075))), drawn_boxed(mem, -0.017, -0.006, 0.017, 0.006, 0.004), f.z, false);
        shell_block(craft_on(half, d, STEEL), f, d3(u + 0.32, h0 + 0.565, 0.010), d3(u + 0.40, h0 + 0.65, 0.066), 0.006);
    }
    for (size_t i4 = 0; i4 < 4; i4++) {
        double v = mix(h0 + 0.15, h1 - 0.15, (double)i4 / 3.);
        shell_block(craft_on(half, d, STEEL), f, d3(a0 - 0.02, v - 0.035, 0.012), d3(a0 + 0.20, v + 0.035, 0.022), 0.003);
        shell_rod(craft_on(half, d, STEEL), stand_of(f, d3(a0 - 0.012, v - 0.045, 0.022)), stand_of(f, d3(a0 - 0.012, v + 0.045, 0.022)), 0.016, 8);
    }
    craft_pair(b, half);
}
