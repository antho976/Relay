// A helicopter for all work: a round glass nose, doors in front that swing and behind that slide, a cabin with seats, blades on a head that turns, skids.
#include "vehicle/fly.h"

static Stuff case_skin(size_t i, size_t j) { (void)i; return j == 0 ? TRIM : PAINT; }

static void head(Craft *b, const char *c, D3 at) {
    craft_bone(b, "rotor", c, at, d3(0., 0., 1.));
    shell_turned(craft_on(b, c, STEEL), stand_at(dadd(at, d3(0., 0., -0.62))), THE(D2s, {{0.24, 0.}}, {{0.20, 0.10}}, {{0.13, 0.16}}, {{0.11, 0.34}}, {{0.17, 0.36}}, {{0.17, 0.42}}, {{0.08, 0.44}}, {{0.08, 0.50}}), 20);
    shell_turned(craft_on(b, "rotor", METAL), stand_at(at), THE(D2s, {{0.06, -0.55}}, {{0.06, -0.16}}, {{0.19, -0.14}}, {{0.21, -0.09}}, {{0.21, 0.05}}, {{0.17, 0.09}}, {{0.10, 0.11}}, {{0.09, 0.17}}, {{0., 0.18}}), 20);
    shell_hoop(craft_on(b, "rotor", STEEL), stand_at(dadd(at, d3(0., 0., -0.25))), THE(D2s, {{0.09, 0.}}, {{0.20, -0.02}}, {{0.21, 0.01}}, {{0.09, 0.04}}), 20);
    for (int i = 0; i < 4; i++) {
        Stand f = stand_turn(stand_at(at), 2, 90. * i + 38.);
        shell_block(craft_on(b, "rotor", STEEL), f, d3(0.16, -0.055, -0.075), d3(0.52, 0.055, 0.035), 0.018);
        shell_turned(craft_on(b, "rotor", METAL), stand_along(stand_of(f, d3(0.34, 0., -0.02)), f.x, f.z), THE(D2s, {{0.070, 0.}}, {{0.078, 0.02}}, {{0.078, 0.13}}, {{0.060, 0.16}}), 14);
        FOR(double, y, -0.03, 0.03) shell_stud(craft_on(b, "rotor", METAL), stand_of(f, d3(0.58, y, 0.035)), f.z, 0.016, 6);
        shell_block(craft_on(b, "rotor", STEEL), f, d3(0.48, -0.062, -0.045), d3(0.74, 0.062, 0.030), 0.012);
        // The rod that tilts it, up from the plate below.
        shell_rod(craft_on(b, "rotor", METAL), stand_of(f, d3(0.19, 0.13, -0.24)), stand_of(f, d3(0.36, 0.13, -0.02)), 0.013, 8);
        shell_block(craft_on(b, "rotor", STEEL), f, d3(0.33, 0.04, -0.035), d3(0.39, 0.15, -0.005), 0.006);
        fly_rotor_blade(b, "rotor", f, 0.62, 5.25, 0.34, 0.24, TRIM, AMBER);
    }
}

void copter_whole(Craft *whole_) {
    Craft *b = craft_half(whole_);
    Mem *mem = b->mem;
    const char *c = "hull";
    craft_bone(b, c, "root", d3(0., 0., 0.), d3(0., 0., 1.));
    FlyBody k = fly_body(mem, THE(FlyRows, {-3.42, 0.04, -0.52, -0.60, 2., 2., 0.5}, {-3.34, 0.36, -0.26, -0.80, 2., 2., 0.5}, {-3.05, 0.68, 0.10, -0.93, 2.1, 2.2, 0.46}, {-2.5, 0.92, 0.58, -1.0, 2.2, 2.6, 0.42}, {-1.85, 1.03, 0.92, -1.02, 2.4, 3., 0.40}, {-1.0, 1.07, 1.04, -1.02, 2.7, 3.4, 0.40},
        {0.4, 1.07, 1.05, -1.02, 2.8, 3.4, 0.40}, {1.4, 1.0, 1.02, -0.96, 2.7, 3.2, 0.42}, {2.3, 0.78, 0.96, -0.62, 2.4, 2.6, 0.48}, {3.2, 0.46, 0.86, -0.10, 2.2, 2.2, 0.5}, {4.2, 0.29, 0.76, 0.16, 2., 2., 0.5}, {6.2, 0.205, 0.68, 0.27, 2., 2., 0.5}, {8.0, 0.15, 0.62, 0.32, 2., 2., 0.5}, {8.35, 0.06, 0.56, 0.38, 2., 2., 0.5}));
    double h = k.half;
    Surf s = fly_on(&k);
    // ---- what is open: two panes before the pilots, two by their feet, doors, panes behind
    Outlines panes = {0}, all = {0};
    PUSH(mem, panes, drawn_boxed(mem, 0.018 * h, fly_along(&k, -3.12), 0.285 * h, fly_along(&k, -1.98), 0.14));
    PUSH(mem, panes, drawn_boxed(mem, 0.60 * h, fly_along(&k, -3.16), 0.80 * h, fly_along(&k, -2.62), 0.09));
    PUSH(mem, panes, drawn_boxed(mem, 0.075 * h, fly_along(&k, -1.62), 0.20 * h, fly_along(&k, -1.05), 0.08));
    APPEND(mem, all, panes);
    D2 f0 = fly_side(&k, -2.18, 0.60), f1 = fly_side(&k, -1.02, -0.80), r0 = fly_side(&k, -0.94, 0.72), r1 = fly_side(&k, 1.02, -0.80);
    f0.c[0] = 0.315 * h; r0.c[0] = 0.315 * h; f1.c[0] = r1.c[0] = 0.748 * h;
    D2s front = drawn_round(mem, THE(D3s, {{f0.c[0], f0.c[1] + 0.10, 0.10}}, {{f1.c[0], fly_along(&k, -2.40), 0.16}}, {{f1.c[0], f1.c[1], 0.10}}, {{f0.c[0], f1.c[1], 0.10}}), 5);
    D2s rear = drawn_boxed(mem, r0.c[0], r0.c[1], r1.c[0], r1.c[1], 0.10);
    if (drawn_area(front) < 0.) TURNED_ROUND(front);
    PUSH(mem, all, front);
    PUSH(mem, all, rear);
    FlyMarks marks = {0};
    FOR(double, side, 1., -1.) marks = fly_number(mem, marks, d2(0.52 * h, fly_along(&k, 1.85)), 0.62, "27", side > 0., SECOND);
    fly_skin(b, c, &k, (FlyPlates){.u = THE(Reals, 0.300, 0.815), .v = fly_lines(mem, &k, THE(Reals, -3.40, -3.22, 1.12, 2.4, 3.3, 4.2, 5.2, 6.2, 7.1, 7.5, 8.3)), .of = FLY_CHOSEN(fly_paint), .holes = all, .marks = marks, .step = 0.13, .gap = 0.003, .deep = 0.014, .shut = true, .seed = 4}, 0.022, 0.03);
    EACH(D2s, o, panes) fly_glaze(b, c, &k, o, 0.028, true);
    Craft *half = craft_half(b);
    // The front door swings on its front edge, the hind one slides back on a rail.
    D2s wf = car_drawn_in(mem, s, front, 0.085), cut = {0};
    Outlines wr = {0};
    double waist = 0.545 * h;
    EACH(D2, q, wf) PUSH(mem, cut, d2(least(q.c[0], waist), q.c[1]));
    wf = car_dedup(mem, cut);
    D3 a = surf_at(s, d2(0.36 * h, fly_along(&k, -2.12))), e = surf_at(s, d2(0.72 * h, fly_along(&k, -2.30)));
    fly_lid(half, "door_front_l", c, s, car_drawn_in(mem, s, front, 0.002), THE(Outlines, wf), a, e, 0., PAINT, false);
    FOR(double, x, 0.03, 0.53) PUSH(mem, wr, drawn_boxed(mem, r0.c[0] + 0.09, mix(r0.c[1], r1.c[1], x) + 0.05, waist, mix(r0.c[1], r1.c[1], x + 0.44) - 0.02, 0.09));
    D3 o = surf_at(s, d2((r0.c[0] + r1.c[0]) / 2., (r0.c[1] + r1.c[1]) / 2.));
    fly_lid(half, "door_l", c, s, car_drawn_in(mem, s, rear, 0.002), wr, dadd(o, d3(0., 0., 0.3)), dadd(o, d3(0., 0., -0.3)), 0., PAINT, false);
    FOR(D2, q, {{0.60, -1.12}}, {{0.60, -0.80}}) { D3 p = surf_at(s, d2(q.c[0] * h, fly_along(&k, q.c[1]))); shell_block(craft_on(half, q.c[1] < -1. ? "door_front_l" : "door_l", TRIM), stand_at(p), d3(-0.004, -0.07, -0.02), d3(0.03, 0.07, 0.02), 0.008); }
    FOR(double, u, 0.302, 0.757) {
        D3s rail = {0};
        for (size_t i = 0; i <= 8; i++) { D2 q = d2(u * h, fly_along(&k, mix(-0.9, 2.35, (double)i / 8.))); PUSH(mem, rail, dmad(surf_at(s, q), surf_way(s, q), 0.012)); }
        shell_tube(craft_on(half, c, STEEL), rail, 0.014, 6);
    }
    // ---- above: a case over the engines with two mouths, pipes out behind, the head
    Craft *t = craft_half(b);
    FlyBody w = fly_body(mem, THE(FlyRows, {-1.55, 0.03, 0.00, -0.12, 2.4, 2., 0.3}, {-1.5, 0.16, 0.08, -0.13, 2.4, 2., 0.3}, {-1.3, 0.40, 0.20, -0.14, 2.6, 2., 0.3}, {-0.6, 0.60, 0.42, -0.16, 2.8, 2., 0.3}, {0.3, 0.64, 0.50, -0.16, 2.8, 2., 0.3}, {1.5, 0.60, 0.46, -0.16, 2.6, 2., 0.3}, {2.6, 0.40, 0.28, -0.18, 2.4, 2., 0.3}, {3.4, 0.12, 0.06, -0.16, 2., 2., 0.3}, {3.6, 0.03, -0.04, -0.12, 2., 2., 0.3}));
    fly_skin(t, c, &w, (FlyPlates){.u = THE(Reals, 0.24, 0.50), .v = fly_lines(mem, &w, THE(Reals, -1.548, -0.95, -0.2, 0.55, 1.3, 2.1, 3.45)), .of = FLY_CHOSEN(fly_paint), .step = 0.14, .gap = 0.003, .deep = 0.012, .shut = true, .seed = 7}, 0.016, 0.);
    FOR(double, side, 1., -1.) {
        D3 p = d3(side * 0.585, -1.02, 0.20);
        Craft *m = craft_half(t);
        FlyBody d = fly_body(mem, THE(FlyRows, {-0.10, 0.150, 0.150, -0.150, 2.2, 2.2, 0.5}, {0.05, 0.175, 0.170, -0.170, 2.2, 2.2, 0.5}, {0.45, 0.185, 0.160, -0.180, 2.2, 2.2, 0.5}, {1.1, 0.140, 0.080, -0.180, 2., 2., 0.5}, {1.7, 0.03, -0.02, -0.12, 2., 2., 0.5}));
        fly_skin(m, c, &d, (FlyPlates){.u = THE(Reals, 0.5), .v = fly_lines(mem, &d, THE(Reals, -0.10, 0.10, 1.65)), .of = FLY_CHOSEN(fly_paint), .step = 0.10, .gap = 0.003, .deep = 0.010, .shut = true, .seed = 9}, 0.014, 0.);
        fly_mouth(m, c, &d, 0.016, 0.45, 0.8, METAL);
        fly_put(t, m, stand_turn(stand_at(p), 2, side * 7.));
        D3 q = d3(side * 0.40, 1.65, 0.30);
        shell_tube(craft_on(t, c, STEEL), drawn_curve(mem, THE(D3s, q, dadd(q, d3(side * 0.12, 0.28, 0.04)), dadd(q, d3(side * 0.24, 0.52, 0.06))), 5), 0.125, 18);
        gear_mouth(t, c, stand_along(dadd(q, d3(side * 0.258, 0.555, 0.062)), d3(side * 0.45, 0.88, 0.06), d3(1., 0., 0.)), 0.130, 0.12);
        for (size_t i = 0; i < 5; i++) { D2 at = fly_side(&w, 0.62 + 0.13 * (double)i, 0.22); D3 x = surf_at(fly_on(&w), side > 0. ? at : d2(-at.c[0], at.c[1])); shell_block(craft_on(t, c, TRIM), stand_turn(stand_at(x), 2, side * 18.), d3(-0.015, -0.03, -0.12), d3(0.018, 0.03, 0.12), 0.004); }
    }
    fly_put(b, t, stand_at(d3(0., 0., 1.02)));
    head(b, c, d3(0., 0.15, 2.05));
    // ---- the tail: a fin that leans back, a small one below, a wheel of two blades at its left, planes
    FlyWing fin = fly_wing(mem, KEPT(mem, FlyCuts, {{{0., 7.25, 0.42}}, {{0., 8.45, 0.42}}, 0.12, 0.}, {{{0., 8.35, 1.95}}, {{0., 9.15, 1.95}}, 0.12, 0.}));
    fly_wing_draw(b, c, &fin, &(FlyHow){.u = THE(Reals, 0., 0.9, fly_wing_long(&fin)), .v = THE(Reals, 0.06, 0.40, 0.72), .of = FLY_CHOSEN(fly_paint), .nose = PAINT, .trail = SECOND, .tip = SECOND, .round = 0.10, .step = 0.16, .seed = 23});
    FlyWing keel = fly_wing(mem, KEPT(mem, FlyCuts, {{{0., 7.35, 0.42}}, {{0., 8.35, 0.42}}, 0.10, 0.}, {{{0., 8.0, -0.38}}, {{0., 8.50, -0.38}}, 0.10, 0.}));
    fly_wing_draw(b, c, &keel, &(FlyHow){.u = THE(Reals, 0., fly_wing_long(&keel)), .v = THE(Reals, 0.06, 0.72), .of = FLY_CHOSEN(fly_paint), .nose = PAINT, .trail = PAINT, .tip = PAINT, .round = 0.06, .step = 0.16, .seed = 24});
    shell_tube(craft_on(b, c, STEEL), drawn_curve(mem, THE(D3s, {{0., 7.9, -0.30}}, {{0., 8.2, -0.55}}, {{0., 8.75, -0.62}}), 5), 0.018, 8);
    D3 hub = d3(0.33, 8.42, 1.42);
    shell_turned(craft_on(b, c, METAL), stand_along(d3(0.02, 8.42, 1.42), d3(1., 0., 0.), d3(0., 1., 0.)), THE(D2s, {{0.13, 0.}}, {{0.12, 0.07}}, {{0.06, 0.12}}, {{0.05, 0.26}}), 18);
    craft_bone(b, "tail_rotor", c, hub, d3(1., 0., 0.));
    shell_turned(craft_on(b, "tail_rotor", STEEL), stand_along(d3(0.26, 8.42, 1.42), d3(1., 0., 0.), d3(0., 1., 0.)), THE(D2s, {{0.05, 0.}}, {{0.085, 0.02}}, {{0.085, 0.12}}, {{0.04, 0.15}}, {{0., 0.155}}), 16);
    for (int i = 0; i < 4; i++) fly_rotor_blade(b, "tail_rotor", stand_turn((Stand){hub, d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)}, 2, 90. * i + 20.), 0.06, 0.92, 0.17, 0., TRIM, AMBER);
    FlyWing plane = fly_wing(mem, KEPT(mem, FlyCuts, {{{0.10, 6.35, 0.50}}, {{0.10, 7.05, 0.50}}, 0.12, 0.}, {{{1.30, 6.45, 0.50}}, {{1.30, 7.05, 0.50}}, 0.12, 0.}));
    fly_wing_draw(half, c, &plane, &(FlyHow){.u = THE(Reals, 0., fly_wing_long(&plane)), .v = THE(Reals, 0.06, 0.74), .of = FLY_CHOSEN(fly_paint), .nose = PAINT, .trail = SECOND, .tip = PAINT, .round = 0.04, .step = 0.16, .seed = 25});
    // ---- skids
    double ground = -1.72, x = 1.24;
    shell_tube(craft_on(half, c, STEEL), drawn_curve(mem, THE(D3s, {{x, -2.95, ground + 0.38}}, {{x, -2.72, ground + 0.12}}, {{x, -2.35, ground + 0.045}}, {{x, -1.0, ground + 0.045}}, {{x, 0.4, ground + 0.045}}, {{x, 1.45, ground + 0.045}}), 5), 0.045, 12);
    shell_block(craft_on(half, c, RUBBER), stand_at(d3(x, -0.4, ground)), d3(-0.03, -1.7, 0.), d3(0.03, 1.75, 0.02), 0.004);
    FOR(double, y, -1.55, 0.75) {
        shell_tube(craft_on(half, c, STEEL), drawn_curve(mem, THE(D3s, {{0.02, y, -0.98}}, {{0.55, y, -1.02}}, {{0.98, y, -1.20}}, {{x, y, ground + 0.05}}), 5), 0.042, 12);
        shell_turned(craft_on(half, c, STEEL), stand_along(d3(x, y - 0.10, ground + 0.045), d3(0., 1., 0.), d3(1., 0., 0.)), THE(D2s, {{0.045, 0.}}, {{0.062, 0.015}}, {{0.062, 0.185}}, {{0.045, 0.20}}), 12);
    }
    shell_block(craft_on(half, c, TRIM), HERE, d3(1.10, -1.9, -1.30), d3(1.27, 0.95, -1.265), 0.01);
    FOR(double, y, -1.55, 0.75) shell_rod(craft_on(half, c, STEEL), d3(1.10, y, -1.283), d3(0.93, y, -1.17), 0.02, 8);
    // ---- within
    Stand seat = stand_at(d3(0.46, -1.52, -0.36));
    gear_seat(half, c, seat, 0.60, true);
    fly_belts(half, c, seat, ROPE);
    shell_block(craft_on(half, c, CABIN), HERE, d3(0.28, -1.72, -0.90), d3(0.64, -1.30, -0.48), 0.02);
    fly_stick(half, "stick_l", c, d3(0.46, -1.98, -0.86), 0.44);
    fly_pedals(half, c, d3(0.46, -2.42, -0.80));
    FOR(double, q, 0.24, 0.70) {
        shell_block(craft_on(half, c, SEAT), HERE, d3(q - 0.215, 0.42, -0.52), d3(q + 0.215, 0.90, -0.42), 0.03);
        shell_block(craft_on(half, c, SEAT), stand_turn(stand_at(d3(q, 0.90, -0.43)), 0, -8.), d3(-0.21, -0.02, 0.), d3(0.21, 0.06, 0.66), 0.025);
        shell_block(craft_on(half, c, SEAT), HERE, d3(q - 0.215, -0.92, -0.52), d3(q + 0.215, -0.48, -0.42), 0.03);
    }
    shell_rod(craft_on(half, c, STEEL), d3(0.02, 0.44, -0.54), d3(0.92, 0.44, -0.54), 0.016, 8);
    FOR(double, q, 0.04, 0.90) { shell_rod(craft_on(half, c, STEEL), d3(least(q, 0.62), 0.45, -0.90), d3(q, 0.45, -0.54), 0.014, 6); shell_rod(craft_on(half, c, STEEL), d3(least(q, 0.62), -0.52, -0.90), d3(q, -0.52, -0.54), 0.014, 6); }
    fly_lamp(half, c, dmad(surf_at(s, fly_side(&k, -0.5, -0.83)), d3(1., 0., 0.), -0.004), d3(0.9, 0., -0.3), 0.03, RED);
    craft_point(half, "seat_l", c, d3(0.46, -1.52, -0.26), d3(0., 0., 0.));
    craft_point(half, "bench_l", c, d3(0.46, 0.62, -0.40), d3(0., 0., 0.));
    craft_pair(b, half);
    fly_wall(b, c, &k, 1.14, 0.045, 0.03, (D2s){0}, CABIN);
    fly_board(b, c, fly_to_pilot(d3(0., -2.46, -0.12), 18.), 0.56, 0.20, true);
    shell_block(craft_on(b, c, CABIN), HERE, d3(-0.13, -2.52, -0.90), d3(0.13, -1.45, -0.42), 0.03);
    fly_throttle(b, "throttle", c, d3(0., -1.75, -0.38));
    fly_wire(b, c, d3(0., 3.0, 0.86), d3(0., 3.35, 1.45), 0.006);
    fly_headlamp(b, c, stand_along(d3(0., -2.55, -1.045), d3(0., -0.6, -0.8), d3(1., 0., 0.)), 0.10);
    fly_lamp(b, c, d3(0., 7.0, 0.655), d3(0., 0., 1.), 0.045, RED);
    fly_down(whole_, b, stand_at(d3(0., 0., 1.72)));
}
