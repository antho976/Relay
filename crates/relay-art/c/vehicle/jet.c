// A fighter with two jets: a drawn out body between two cases for the engines, wings that run on forward along it, two fins, tails that turn whole.
#include "vehicle/fly.h"

static Stuff body_skin(size_t i, size_t j) { return j == 0 ? TRIM : i == 0 && j >= 3 && j < 5 ? NO_STUFF : j == 8 && i < 3 ? SECOND : PAINT; }
static Stuff case_skin(size_t i, size_t j) { return j == 5 ? METAL : j == 1 && i == 2 ? SECOND : PAINT; }
static Stuff wing_skin(size_t i, size_t j) { (void)j; return i == 5 ? SECOND : PAINT; }

/// Something slung under a wing: a rail, and on it, on a bone of its own so that a game can let it go, a missile or a tank.
static void slung(Craft *b, const char *c, const char *name, D3 at, double drop, double r, double long_, size_t fins) {
    if (drop > 0.) shell_slab(craft_on(b, c, PAINT), (Stand){at, d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)}, drawn_round(b->mem, THE(D3s, {{-0.75, 0.05, 0.}}, {{-0.95, -drop * 0.7, 0.05}}, {{-0.80, -drop, 0.03}}, {{0.55, -drop, 0.03}}, {{0.75, 0.05, 0.}}), 3), -0.045, 0.045, 0.02);
    D3 o = dadd(at, d3(0., -0.15, -drop - r * 1.02));
    craft_bone(b, name, c, o, d3(0., 0., 1.));
    Stand f = FLY_BACK(o);
    fly_store(b, name, f, r, long_, fins, fins ? PLATE : PAINT, SECOND);
    if (fins) for (size_t i = 0; i < 4; i++) {
        double a = TAU * ((double)i + 0.5) / 4., s = sin(a), k = cos(a);
        shell_slab(craft_on(b, name, PLATE), (Stand){f.o, f.z, dadd(dmul(f.x, k), dmul(f.y, s)), dadd(dmul(f.x, -s), dmul(f.y, k))}, THE(D2s, {{-long_ * 0.34, r * 0.8}}, {{-long_ * 0.26, r * 0.8}}, {{-long_ * 0.27, r * 2.5}}, {{-long_ * 0.30, r * 2.5}}), -0.004, 0.004, 0.001);
        shell_hoop(craft_on(b, name, AMBER), f, THE(D2s, {{r * 0.99, long_ * 0.06}}, {{r * 1.015, long_ * 0.062}}, {{r * 1.015, long_ * 0.075}}, {{r * 0.99, long_ * 0.077}}), 14);
    }
}

void jet_whole(Craft *whole_) {
    Craft *b = craft_half(whole_);
    Mem *mem = b->mem;
    const char *c = "hull";
    craft_bone(b, c, "root", d3(0., 0., 0.), d3(0., 0., 1.));
    FlyBody k = fly_body(mem, THE(FlyRows, {-7.75, 0.015, -0.10, -0.13, 2., 2., 0.5}, {-7.5, 0.085, -0.03, -0.21, 2., 2., 0.5}, {-6.8, 0.25, 0.14, -0.35, 2., 2., 0.5}, {-5.9, 0.40, 0.33, -0.48, 2.1, 2.1, 0.48}, {-5.0, 0.49, 0.54, -0.57, 2.1, 2.2, 0.46},
        {-4.0, 0.545, 0.70, -0.62, 2.1, 2.4, 0.45}, {-3.0, 0.58, 0.79, -0.64, 2.2, 2.6, 0.45}, {-1.8, 0.62, 0.80, -0.62, 2.4, 3., 0.45}, {-0.4, 0.74, 0.74, -0.60, 2.7, 3.2, 0.45}, {1.2, 0.92, 0.64, -0.55, 3., 3.4, 0.45}, {3., 1.02, 0.52, -0.48, 3.2, 3.6, 0.45},
        {4.8, 1.0, 0.41, -0.42, 3.4, 3.6, 0.46}, {5.4, 0.72, 0.35, -0.38, 3.2, 3.4, 0.48}, {5.85, 0.34, 0.30, -0.33, 2.6, 2.6, 0.5}, {6.4, 0.16, 0.22, -0.23, 2.2, 2.2, 0.5}, {7.0, 0.10, 0.12, -0.12, 2., 2., 0.5}, {7.25, 0.03, 0.05, -0.04, 2., 2., 0.5}));
    double h = k.half, u0 = 0.245;
    Surf s = fly_on(&k);
    double front = -5.45, back = -2.35;
    D2s bay = drawn_boxed(mem, h - 0.24, fly_along(&k, -5.35), h + 0.24, fly_along(&k, -3.75), 0.05);
    FlyMarks marks = {0};
    FOR(double, side, 1., -1.) {
        marks = fly_number(mem, marks, d2(0.50 * h, fly_along(&k, -4.60)), 0.40, "15", side > 0., SECOND);
        marks = fly_rings(mem, marks, d2(side * 0.52 * h, fly_along(&k, -2.95)), 0.20, SECOND, PLATE, SECOND);
    }
    fly_skin(b, c, &k, (FlyPlates){.u = THE(Reals, u0, 0.36, 0.66, 0.84), .v = fly_lines(mem, &k, THE(Reals, -7.70, -6.55, -5.75, front, -3.70, back, -1.4, -0.3, 0.9, 1.6, 2.9, 4.1, 5.4, 7.22)), .of = FLY_CHOSEN(body_skin), .holes = THE(Outlines, bay), .marks = marks, .step = 0.15, .gap = 0.003, .deep = 0.012, .shut = true, .seed = 12}, 0.018, 0.);
    shell_turned(craft_on(b, c, METAL), stand_along(d3(0., -7.72, -0.115), d3(0., -1., 0.), d3(1., 0., 0.)), THE(D2s, {{0.022, -0.05}}, {{0.016, 0.15}}, {{0.009, 0.32}}, {{0.006, 0.72}}, {{0., 0.73}}), 10);
    fly_bay(b, c, s, bay, d3(0., 0., 1.), 0.42, CABIN);
    // ---- the cockpit
    double u = u0 * h;
    fly_tub(b, c, &k, drawn_boxed(mem, -u, fly_along(&k, front), u, fly_along(&k, back), 0.07), -0.16, TRIM, 0.018);
    fly_hood(b, c, &k, &(FlyHood){.u = u, .front = front, .back = back, .rise = THE(D2s, {{0., 0.}}, {{0.10, 0.17}}, {{0.24, 0.35}}, {{0.40, 0.46}}, {{0.58, 0.44}}, {{0.80, 0.25}}, {{1., 0.}}), .round = 0.52, .frame = 0.034,
        .cuts = THE(Reals, front + 0.03, -4.55, back - 0.02), .bones = (const char *const[]){c, "canopy"}, .hinge = d3(0., back - 0.05, fly_ridge(&k, back) - 0.03), .about = d3(1., 0., 0.), .of = TRIM});
    Stand seat = stand_turn(stand_at(d3(0., -3.82, 0.14)), 0, 9.);
    gear_seat(b, c, seat, 0.62, true);
    fly_belts(b, c, seat, SECOND);
    shell_block(craft_on(b, c, CABIN), stand_turn(stand_at(d3(0., -3.40, 0.3)), 0, 9.), d3(-0.20, 0., -0.42), d3(0.20, 0.10, 0.74), 0.03);
    FOR(double, x, -0.13, 0.13) shell_hoop(craft_on(b, c, AMBER), stand_along(d3(x, -3.42, 1.02), d3(0., -1., 0.2), d3(1., 0., 0.)), THE(D2s, {{0.030, -0.006}}, {{0.042, -0.006}}, {{0.042, 0.006}}, {{0.030, 0.006}}, {{0.030, -0.006}}), 14);
    fly_board(b, c, fly_to_pilot(d3(0., -4.74, 0.45), 10.), 0.33, 0.20, true);
    shell_block(craft_on(b, c, TRIM), stand_at(d3(0., -4.74, 0.68)), d3(-0.09, -0.14, 0.), d3(0.09, 0.05, 0.05), 0.015);
    shell_slab(craft_on(b, c, GLASS), stand_along(d3(0., -4.72, 0.85), d3(0., 0.85, 0.45), d3(-1., 0., 0.)), drawn_boxed(mem, -0.075, -0.10, 0.075, 0.10, 0.02), 0., 0.005, 0.);
    shell_tube(craft_on(b, c, TRIM), THE(D3s, {{-0.08, -4.74, 0.72}}, {{-0.08, -4.68, 0.90}}), 0.006, 6);
    shell_tube(craft_on(b, c, TRIM), THE(D3s, {{0.08, -4.74, 0.72}}, {{0.08, -4.68, 0.90}}), 0.006, 6);
    fly_stick(b, "stick", c, d3(0., -4.24, -0.14), 0.30);
    fly_throttle(b, "throttle", c, d3(0.29, -4.15, 0.18));
    fly_pedals(b, c, d3(0., -4.70, -0.10));
    // ---- a case each side: its mouth, its fan, its nozzle
    Craft *half = craft_half(b);
    Craft *t = craft_half(b);
    FlyBody e = fly_body(mem, THE(FlyRows, {-2.30, 0.315, 0.43, -0.50, 5., 5., 0.5}, {-2.15, 0.325, 0.44, -0.51, 5., 5., 0.5}, {-1.2, 0.40, 0.46, -0.54, 4.6, 4.6, 0.5}, {0.4, 0.49, 0.48, -0.56, 4.2, 4.2, 0.5}, {2.4, 0.555, 0.49, -0.55, 3.6, 3.4, 0.5},
        {4.2, 0.565, 0.50, -0.53, 2.8, 2.7, 0.5}, {5.6, 0.525, 0.495, -0.505, 2.2, 2.2, 0.5}, {6.35, 0.48, 0.475, -0.475, 2., 2., 0.5}, {6.55, 0.465, 0.465, -0.465, 2., 2., 0.5}));
    // A main leg goes back into it, behind a lid.
    double eh = e.half, b0 = fly_along(&e, 1.28), b1 = fly_along(&e, 3.22);
    D2s well = drawn_boxed(mem, eh - 0.47, b0, eh - 0.05, b1, 0.06);
    fly_skin(t, c, &e, (FlyPlates){.u = THE(Reals, 0.2, 0.44, 0.63), .v = fly_lines(mem, &e, THE(Reals, -2.29, -1.35, -0.2, 0.45, 2.75, 4.2, 5.55, 6.54)), .of = FLY_CHOSEN(case_skin), .holes = THE(Outlines, well), .step = 0.15, .gap = 0.003, .deep = 0.012, .shut = true, .seed = 14}, 0.016, 0.);
    fly_bay(t, c, fly_on(&e), well, d3(0., 0., 1.), 0.80, CABIN);
    fly_lid(t, "gear_door_l", c, fly_on(&e), drawn_boxed(mem, eh - 0.466, b0 + 0.004, eh - 0.054, b1 - 0.004, 0.06), (Outlines){0}, surf_at(fly_on(&e), d2(eh - 0.47, b0)), surf_at(fly_on(&e), d2(eh - 0.47, b1)), 94., PAINT, false);
    fly_mouth(t, c, &e, 0.022, 1.5, 0.86, PAINT);
    fly_fan(t, c, FLY_BACK(d3(0., -0.92, -0.04)), 0.36, 18);
    double yaw = 3.;
    Stand lay = fly_about(d3(0., 6.5, 0.), d3(0., 0., 1.), yaw);
    lay.o = dadd(lay.o, d3(0.555, 0., -0.02));
    fly_put(half, t, lay);
    fly_nozzle(half, "nozzle_l", c, FLY_BACK(d3(0.555, 6.60, -0.02)), 0.465, d3(1., 0., 0.));
    // The plate that keeps slow air out, before the mouth.
    shell_slab(craft_on(half, c, PAINT), (Stand){d3(0.645, 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)}, drawn_round(mem, THE(D3s, {{-2.62, -0.40, 0.03}}, {{-1.3, -0.46, 0.}}, {{-1.3, 0.40, 0.}}, {{-2.75, 0.36, 0.03}}), 3), -0.012, 0.012, 0.004);
    // ---- wings
    FlyWing lex = fly_wing(mem, KEPT(mem, FlyCuts, {{{0.42, -4.35, 0.36}}, {{0.42, 3.3, 0.36}}, 0.022, 0.}, {{{0.78, -3.55, 0.36}}, {{0.78, 3.3, 0.36}}, 0.022, 0.}, {{{1.14, -2.1, 0.35}}, {{1.14, 3.3, 0.35}}, 0.026, 0.}, {{{1.42, -0.75, 0.34}}, {{1.42, 3.3, 0.34}}, 0.034, 0.}, {{{1.58, -0.12, 0.33}}, {{1.58, 3.3, 0.33}}, 0.042, 0.}));
    fly_wing_draw(half, c, &lex, &(FlyHow){.u = THE(Reals, 0., 0.55, fly_wing_long(&lex)), .v = THE(Reals, 0.02, 0.35, 0.66, 0.90), .of = FLY_CHOSEN(fly_paint), .nose = PAINT, .trail = PAINT, .tip = PAINT, .step = 0.2, .seed = 15});
    FlyWing w = fly_wing(mem, KEPT(mem, FlyCuts, {{{1.572, -0.13, 0.33}}, {{1.572, 3.52, 0.33}}, 0.046, 0.004}, {{{5.35, 1.92, 0.17}}, {{5.35, 3.42, 0.17}}, 0.042, 0.004}));
    double l = fly_wing_long(&w);
    fly_wing_draw(half, c, &w, &(FlyHow){.u = THE(Reals, 0., 0.7, 1.5, 2.3, 3.05, 3.40, l), .v = THE(Reals, 0.04, 0.14, 0.45, 0.76), .of = FLY_CHOSEN(wing_skin), .up = fly_wing_rings(mem, &w, 1.9, 0.30, 0.26, SECOND, PLATE, SECOND), .down = {0},
        .flaps = THE(FlyFlaps, {"flap_l", 0.10, 1.75, PAINT}, {"aileron_l", 1.80, 3.55, PAINT}), .nose = PAINT, .trail = PAINT, .tip = PAINT, .round = 0.03, .step = 0.18, .seed = 16});
    // Rails at the tips and under them.
    D3 tip = fly_wing_at(&w, l, 0.5, 0.);
    shell_slab(craft_on(half, c, TRIM), (Stand){d3(tip.c[0] + 0.03, tip.c[1], tip.c[2]), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)}, drawn_round(mem, THE(D3s, {{-1.15, -0.05, 0.03}}, {{1.0, -0.05, 0.03}}, {{0.9, 0.05, 0.03}}, {{-0.95, 0.05, 0.03}}), 3), -0.04, 0.04, 0.015);
    slung(half, c, "missile_tip_l", dadd(tip, d3(0.14, -0.05, 0.10)), 0., 0.064, 2.9, 4);
    slung(half, c, "missile_l", dadd(fly_wing_at(&w, 2.35, 0.42, -1.), d3(0., 0., 0.02)), 0.24, 0.085, 3.3, 4);
    slung(half, c, "tank_l", dadd(fly_wing_at(&w, 1.0, 0.36, -1.), d3(0., 0., 0.02)), 0.24, 0.27, 4.4, 0);
    fly_lamp(half, c, dadd(tip, d3(0.05, -1.12, 0.03)), d3(0.6, -0.8, 0.), 0.022, RED);
    // ---- tails: two fins, two that turn whole
    FlyWing fin = fly_wing(mem, KEPT(mem, FlyCuts, {{{0.98, 3.05, 0.30}}, {{0.98, 5.95, 0.24}}, 0.045, 0.}, {{{1.74, 5.05, 2.52}}, {{1.74, 6.35, 2.52}}, 0.04, 0.}));
    double fl = fly_wing_long(&fin);
    fly_wing_draw(half, c, &fin, &(FlyHow){.u = THE(Reals, 0., 0.85, 1.65, fl), .v = THE(Reals, 0.05, 0.36, 0.72), .of = FLY_CHOSEN(fly_paint), .flaps = THE(FlyFlaps, {"rudder_l", 0.35, 1.55, PAINT}), .nose = PAINT, .trail = SECOND, .tip = SECOND, .round = 0.05, .step = 0.18, .seed = 17});
    FlyWing tail = fly_wing(mem, KEPT(mem, FlyCuts, {{{1.10, 4.75, 0.02}}, {{1.10, 7.15, 0.02}}, 0.045, 0.}, {{{2.95, 6.55, -0.02}}, {{2.95, 7.60, -0.02}}, 0.04, 0.}));
    D3 pivot = fly_wing_at(&tail, 0., 0.52, 0.);
    craft_bone(half, "tail_l", c, pivot, d3(1., 0., 0.));
    fly_wing_draw(half, "tail_l", &tail, &(FlyHow){.u = THE(Reals, 0., 0.9, fly_wing_long(&tail)), .v = THE(Reals, 0.05, 0.45, 0.80), .of = FLY_CHOSEN(fly_paint), .nose = PAINT, .trail = PAINT, .tip = PAINT, .round = 0.04, .step = 0.18, .seed = 18});
    shell_rod(craft_on(half, "tail_l", STEEL), dadd(pivot, d3(-0.35, 0., 0.)), dadd(pivot, d3(0.25, 0., 0.)), 0.07, 14);
    // ---- legs and their lids
    D3 g0 = surf_at(s, d2(h - 0.24, fly_along(&k, -5.35))), g1 = surf_at(s, d2(h - 0.24, fly_along(&k, -3.75)));
    fly_lid(half, "gear_door_front_l", c, s, drawn_boxed(mem, h - 0.236, fly_along(&k, -5.34), h - 0.003, fly_along(&k, -3.76), 0.03), (Outlines){0}, g0, g1, 92., PAINT, false);
    D3 top = d3(1.00, 1.55, -0.32), axle = d3(1.14, 1.93, -1.42);
    fly_leg(half, "l", c, &(FlyLeg){.top = top, .axle = axle, .about = d3(1., 0., 0.), .r = 0.058, .w = {.r = 0.36, .wide = 0.21, .rim = 0.21, .tread = TREAD_ROAD, .kind = RIM_STEEL, .disc = 0.16, .painted = true, .of = PLATE}, .off = 0.14, .of = PLATE});
    // Small things along it.
    FOR(double, y, -6.35, -5.95) { D2 q = fly_side(&k, y, -0.10); D3 p = surf_at(s, q); shell_tube(craft_on(half, c, STEEL), drawn_curve(mem, THE(D3s, p, dadd(p, d3(0.05, -0.02, 0.)), dadd(p, d3(0.07, -0.12, 0.))), 3), 0.008, 6); }
    fly_strut(half, c, d3(0.0, -0.6, fly_ridge(&k, -0.6) - 0.02), d3(0.0, -0.45, fly_ridge(&k, -0.6) + 0.20), 0.16, 0.02, d3(0., 1., 0.), TRIM);
    craft_pair(b, half);
    fly_leg(b, "front", c, &(FlyLeg){.top = d3(0., -5.10, -0.30), .axle = d3(0.12, -4.92, -1.48), .about = d3(1., 0., 0.), .r = 0.046, .w = {.r = 0.27, .wide = 0.13, .rim = 0.145, .tread = TREAD_ROAD, .kind = RIM_CAST, .painted = true, .of = PLATE}, .off = 0.12, .twin = true, .of = PLATE});
    fly_headlamp(b, "gear_front", stand_along(d3(0., -5.16, -0.86), d3(0., -1., 0.), d3(1., 0., 0.)), 0.07);
    craft_point(b, "pilot", c, d3(0., -3.84, 0.24), d3(0., 0., 0.));
    FOR(double, x, 0.555, -0.555) craft_point(b, x > 0. ? "flame_l" : "flame_r", x > 0. ? "nozzle_l" : "nozzle_r", d3(x, 7.2, -0.02), d3(0., 0., 180.));
    fly_down(whole_, b, stand_at(d3(0., 0., 1.77)));
    fly_sewn(whole_);
}
