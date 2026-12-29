// Aeroplanes with propellers: a biplane that teaches flying, a fighter, a transport with two engines and a ramp. Each is drawn level about its
// thrust line and then set on its wheels.
#include "vehicle/fly.h"

/// Set down on two wheels in front and one behind: turned until both touch the ground.
static void stands(Craft *b, const Craft *level, D3 main_, double r, D3 tail, double small) {
    double a = 0., e = 30.;
    Stand f = HERE;
    for (int i = 0; i < 40; i++) {
        double m = (a + e) / 2.;
        f = fly_about(d3(0., 0., 0.), d3(1., 0., 0.), -m);
        if (stand_of(f, tail).c[2] - small > stand_of(f, main_).c[2] - r) a = m; else e = m;
    }
    f.o = d3(0., 0., r - stand_of(f, main_).c[2]);
    fly_put(b, level, f);
}

// ---- the fighter: one engine in line, a bubble over the pilot, wheels that fold into the wings
static Stuff fighter_skin(size_t i, size_t j) { return i == 0 && j >= 4 && j < 6 ? NO_STUFF : j == 9 ? SECOND : PAINT; }
static Stuff fighter_wing(size_t i, size_t j) { (void)j; return i == 5 ? SECOND : PAINT; }
static void scoop(Craft *b, const char *c, D3 at, double w, double h, double l, double drop, Stuff of) {
    Mem *mem = b->mem;
    Rings out = {0}, in = {0};
    FOR(D4, q, {{0.015, 0.95, 0., 0.}}, {{0., 1., 0.02, 0.}}, {{0.25, 1.06, 0.10, 0.}}, {{0.6, 1.02, 0.06, 0.}}, {{0.92, 0.8, -0.25, 0.}}, {{1., 0.74, -0.42, 0.}}) {
        D3s r = {0};
        D2s o = drawn_boxed(mem, -w * q.c[1], -h * (1. + q.c[2]), w * q.c[1], h * 0.6, h * 0.55);
        EACH(D2, p, o) PUSH(mem, r, d3(at.c[0] + p.c[0], at.c[1] + l * q.c[0], at.c[2] + p.c[1] - drop));
        PUSH(mem, out, r);
    }
    EACH(D3s, r, out) TURNED_ROUND(r);
    shell_loft(craft_on(b, c, of), out, true, false, true);
    FOR(D2, q, {{0.015, 0.95}}, {{0.02, 0.84}}, {{0.16, 0.80}}) {
        D3s r = {0};
        D2s o = drawn_boxed(mem, -w * q.c[1], -h * (q.c[1] > 0.9 ? 1. : q.c[1]), w * q.c[1], h * (q.c[1] > 0.9 ? 0.6 : 0.6 * q.c[1]), h * (q.c[1] > 0.9 ? 0.55 : 0.45));
        EACH(D2, p, o) PUSH(mem, r, d3(at.c[0] + p.c[0], at.c[1] + l * q.c[0], at.c[2] + p.c[1] - drop));
        PUSH(mem, in, r);
    }
    shell_loft(craft_on(b, c, TRIM), in, true, false, true);
    for (size_t i = 1; i < 6; i++) { double x = at.c[0] + w * 0.8 * (-1. + (double)i / 3.); shell_block(craft_on(b, c, METAL), stand_at(d3(x, at.c[1] + l * 0.10, at.c[2] - drop)), d3(-0.004, -0.02, -h * 0.75), d3(0.004, 0.03, h * 0.46), 0.); }
}

void plane_fighter(Craft *whole_) {
    Craft *b = craft_half(whole_);
    Mem *mem = b->mem;
    const char *c = "hull";
    craft_bone(b, c, "root", d3(0., 0., 0.), d3(0., 0., 1.));
    FlyBody k = fly_body(mem, THE(FlyRows, {-3.62, 0.335, 0.335, -0.335, 2., 2., 0.5}, {-3.35, 0.385, 0.385, -0.42, 2., 2., 0.5}, {-2.7, 0.445, 0.465, -0.57, 2.1, 2.2, 0.5}, {-1.9, 0.485, 0.53, -0.66, 2.2, 2.4, 0.5},
        {-1.1, 0.505, 0.59, -0.70, 2.2, 2.5, 0.48}, {-0.3, 0.50, 0.63, -0.71, 2.2, 2.5, 0.48}, {0.6, 0.47, 0.67, -0.69, 2.1, 2.4, 0.48}, {1.5, 0.415, 0.67, -0.61, 2., 2.2, 0.48}, {2.5, 0.325, 0.565, -0.45, 2., 2.1, 0.5},
        {3.5, 0.225, 0.445, -0.265, 2., 2., 0.5}, {4.4, 0.135, 0.36, -0.10, 2., 2., 0.5}, {5.05, 0.055, 0.30, 0.03, 2., 2., 0.5}, {5.2, 0.02, 0.26, 0.10, 2., 2., 0.5}));
    double h = k.half, u0 = 0.27 * h;
    Reals ys = THE(Reals, -3.62, -3.05, -2.20, -1.45, -0.85, 0.35, 1.45, 2.05, 2.75, 3.35, 3.60, 4.30, 5.0), vs = {0};
    EACH(double, y, ys) PUSH(mem, vs, fly_along(&k, y));
    FlyMarks marks = {0};
    D2 left = d2(0.515 * h, fly_along(&k, 1.75));
    marks = fly_rings(mem, marks, left, 0.235, SECOND, PLATE, SECOND);
    marks = fly_rings(mem, marks, d2(-left.c[0], left.c[1]), 0.235, SECOND, PLATE, SECOND);
    marks = fly_number(mem, marks, d2(0.51 * h, fly_along(&k, 3.05)), 0.42, "27", true, PLATE);
    marks = fly_number(mem, marks, d2(0.51 * h, fly_along(&k, 3.05)), 0.42, "27", false, PLATE);
    fly_skin(b, c, &k, (FlyPlates){.u = THE(Reals, 0.27, 0.36, 0.66, 0.86), .v = vs, .of = FLY_CHOSEN(fighter_skin), .marks = marks, .step = 0.10, .gap = 0.0026, .deep = 0.012, .shut = true, .seed = 5}, 0.016, 0.);
    // ---- the nose: six short pipes a side, a mouth under it, plates' fasteners
    size_t n = craft_sides(b, 26, 2);
    shell_turned(craft_on(b, c, TRIM), FLY_BACK(d3(0., -3.60, 0.)), THE(D2s, {{0.325, -0.03}}, {{0.325, 0.012}}, {{0.05, 0.02}}), n);
    fly_propeller(b, "propeller", c, FLY_BACK(d3(0., -3.70, 0.)), 1.58, 4, FLY_METAL, d2(0.335, 0.66), SECOND);
    Craft *half = craft_half(b);
    for (size_t i = 0; i < 6; i++) {
        double y = -3.0 + 0.215 * (double)i;
        D2 q = fly_side(&k, y, 0.20);
        D3 p = surf_at(fly_on(&k), q), w = surf_way(fly_on(&k), q);
        D3s l = drawn_curve(mem, THE(D3s, dmad(p, w, -0.03), dmad(p, w, 0.03), dadd(dmad(p, w, 0.065), d3(0., 0.06, -0.012)), dadd(dmad(p, w, 0.075), d3(0., 0.135, -0.022))), 4);
        shell_swept(craft_on(half, c, STEEL), l, drawn_boxed(mem, -0.030, -0.045, 0.030, 0.045, 0.022), d3(0., 0., 1.), false);
        D3 e = LAST(l);
        shell_block(craft_on(half, c, TRIM), stand_at(e), d3(-0.019, -0.01, -0.033), d3(0.019, 0.0025, 0.033), 0.002);
        shell_panel(craft_on(half, c, STEEL), fly_on(&k), drawn_boxed(mem, q.c[0] - 0.066, q.c[1] - 0.078, q.c[0] + 0.066, q.c[1] + 0.078, 0.012), (Outlines){0}, (Lay){.step = 0.2, .r = 0.002, .deep = 0.002, .out = 0.003});
    }
    FOR(double, y, -2.95, -2.35, -1.75, -1.52) FOR(double, z, 0.42, -0.02, -0.40) {
        D2 q = fly_side(&k, y, z);
        shell_stud(craft_on(half, c, STEEL), surf_at(fly_on(&k), q), surf_way(fly_on(&k), q), 0.010, 8);
    }
    scoop(b, c, d3(0., 0.30, -0.66), 0.24, 0.17, 1.75, 0.06, PAINT);
    scoop(b, c, d3(0., -3.30, -0.40), 0.12, 0.085, 0.95, 0.035, PAINT);
    // ---- the wing
    double dihedral = 0.098;
    FlyCuts cuts = {0};
    FOR(D3, q, {{0.34, -1.30, 1.20}}, {{0.62, -1.27, 1.17}}, {{2.2, -1.12, 0.92}}, {{3.5, -0.98, 0.68}}, {{4.55, -0.84, 0.44}}, {{4.95, -0.74, 0.30}}) {
        double z = -0.47 + dihedral * q.c[0], tw = 0.015 * (1. - q.c[0] / 5.);
        PUSH(mem, cuts, ((FlyCut){d3(q.c[0], q.c[1], z + tw), d3(q.c[0], q.c[2], z - tw), mix(0.155, 0.10, q.c[0] / 5.), 0.018}));
    }
    FlyWing w = fly_wing(mem, cuts);
    double long_ = fly_wing_long(&w);
    FlyMarks up = fly_wing_rings(mem, &w, 3.36, 0.38, 0.23, SECOND, PLATE, SECOND);
    fly_wing_draw(half, c, &w, &(FlyHow){.u = THE(Reals, 0., 0.24, 1.74, 2.78, 3.94, long_ - 0.35, long_), .v = THE(Reals, 0.05, 0.20, 0.56, 0.74), .of = FLY_CHOSEN(fighter_wing), .up = up, .down = up,
        .flaps = THE(FlyFlaps, {"flap_l", 0.36, 2.30, PAINT}, {"aileron_l", 2.35, 4.20, PAINT}), .nose = PAINT, .trail = PAINT, .tip = SECOND, .round = 0.42, .well = {0.30, 1.69, 0.13, 0.46}, .step = 0.16, .seed = 21});
    fly_fillet(half, c, &k, &w, 0.10, 0.34, 0.24, PAINT);
    // Guns, a lamp for landing, the lamps on its tips, a pipe that measures the wind.
    FOR(double, u, 1.94, 2.16) {
        D3 p = fly_wing_at(&w, u, 0.0, 0.);
        Stand f = stand_along(dadd(p, d3(0., 0.12, 0.)), d3(0., -1., 0.), d3(1., 0., 0.));
        shell_turned(craft_on(half, c, PAINT), f, THE(D2s, {{0.052, 0.}}, {{0.044, 0.12}}, {{0.034, 0.24}}), 12);
        shell_turned(craft_on(half, c, STEEL), f, THE(D2s, {{0.021, 0.2}}, {{0.021, 0.52}}, {{0.027, 0.53}}, {{0.027, 0.60}}, {{0.014, 0.605}}, {{0.012, 0.56}}), 12);
    }
    fly_lamp(half, c, dadd(fly_wing_at(&w, long_, 0.22, 0.), d3(0.33, 0., 0.)), d3(0.8, -0.6, 0.), 0.026, RED);
    // ---- a leg that folds in, with the lid it carries
    D3 hinge = dadd(fly_wing_at(&w, 1.38, 0.25, -0.3), d3(0., 0., 0.)), axle = d3(hinge.c[0] + 0.10, hinge.c[1] - 0.16, -1.34);
    fly_leg(half, "l", c, &(FlyLeg){.top = hinge, .axle = axle, .about = d3(0., 1., 0.), .r = 0.046, .w = {.r = 0.335, .wide = 0.18, .rim = 0.19, .tread = TREAD_ROAD, .kind = RIM_STEEL, .disc = 0.15, .painted = true, .of = METAL}, .off = -0.145, .of = METAL});
    Stand lid = stand_along(dadd(axle, d3(0.115, 0., 0.)), d3(1., 0.0, 0.07), d3(0., 1., 0.));
    shell_slab(craft_on(half, "gear_l", PAINT), lid, drawn_round(mem, THE(D3s, {{-0.12, -0.02, 0.05}}, {{0.16, -0.02, 0.05}}, {{0.24, 0.34, 0.10}}, {{0.24, 0.92, 0.03}}, {{-0.05, 0.92, 0.03}}, {{-0.10, 0.34, 0.10}}), 3), 0., 0.016, 0.004);
    shell_slab(craft_on(half, "gear_l", STEEL), lid, THE(D2s, {{0.03, 0.05}}, {{0.13, 0.05}}, {{0.13, 0.88}}, {{0.03, 0.88}}), -0.035, 0.001, 0.006);
    // ---- the tail
    FlyWing tail = fly_wing(mem, KEPT(mem, FlyCuts, {{{0.02, 3.62, 0.30}}, {{0.02, 4.86, 0.30}}, 0.10, 0.}, {{{0.30, 3.70, 0.30}}, {{0.30, 4.85, 0.30}}, 0.10, 0.}, {{{1.45, 4.02, 0.30}}, {{1.45, 4.72, 0.30}}, 0.09, 0.}, {{{1.68, 4.14, 0.30}}, {{1.68, 4.66, 0.30}}, 0.08, 0.}));
    fly_wing_draw(half, c, &tail, &(FlyHow){.u = THE(Reals, 0., 0.75, 1.66), .v = THE(Reals, 0.06, 0.62), .of = FLY_CHOSEN(fly_paint), .flaps = THE(FlyFlaps, {"elevator_l", 0.24, 1.60, PAINT}), .nose = PAINT, .trail = PAINT, .tip = PAINT, .round = 0.18, .step = 0.16, .seed = 33});
    craft_pair(b, half);
    FlyWing fin = fly_wing(mem, KEPT(mem, FlyCuts, {{{0., 3.25, 0.30}}, {{0., 5.12, 0.10}}, 0.085, 0.}, {{{0., 3.95, 0.66}}, {{0., 5.16, 0.60}}, 0.085, 0.}, {{{0., 4.36, 1.40}}, {{0., 5.10, 1.40}}, 0.085, 0.}, {{{0., 4.50, 1.60}}, {{0., 5.02, 1.60}}, 0.08, 0.}));
    fly_wing_draw(b, c, &fin, &(FlyHow){.u = THE(Reals, 0., 0.60, fly_wing_long(&fin)), .v = THE(Reals, 0.06, 0.60), .of = FLY_CHOSEN(fly_paint), .flaps = THE(FlyFlaps, {"rudder", 0.10, fly_wing_long(&fin) - 0.03, SECOND}), .nose = PAINT, .trail = PAINT, .tip = PAINT, .round = 0.16, .step = 0.16, .seed = 34});
    D3 tail_axle = d3(0., 4.32, -0.36);
    fly_leg(b, "tail", c, &(FlyLeg){.top = d3(0., 4.18, 0.02), .axle = tail_axle, .about = d3(1., 0., 0.), .r = 0.028, .w = {.r = 0.15, .wide = 0.085, .rim = 0.08, .tread = TREAD_ROAD, .kind = RIM_CAST, .painted = true, .of = METAL}, .fork = true, .of = METAL});
    // ---- the cockpit
    double front = -0.85, back = 1.45;
    fly_tub(b, c, &k, drawn_boxed(mem, -u0, fly_along(&k, front), u0, fly_along(&k, back), 0.07), -0.24, TRIM, 0.018);
    fly_hood(b, c, &k, &(FlyHood){.u = u0, .front = front, .back = back, .rise = THE(D2s, {{0., 0.}}, {{0.10, 0.17}}, {{0.22, 0.34}}, {{0.36, 0.425}}, {{0.55, 0.41}}, {{0.78, 0.24}}, {{1., 0.}}), .round = 0.52, .frame = 0.032,
        .cuts = THE(Reals, front + 0.03, -0.30, back - 0.02), .bones = (const char *const[]){c, "canopy"}, .hinge = d3(0., 0.6, 0.9), .about = d3(0., 1., 0.), .of = PAINT});
    Stand seat = stand_turn(stand_at(d3(0., 0.28, -0.02)), 0, 4.);
    gear_seat(b, c, seat, 0.62, false);
    shell_block(craft_on(b, c, CABIN), HERE, d3(-0.20, 0.10, -0.26), d3(0.20, 0.44, -0.10), 0.02);
    shell_block(craft_on(b, c, CABIN), stand_turn(stand_at(d3(0., 0.66, 0.1)), 0, 6.), d3(-0.22, 0., -0.35), d3(0.22, 0.03, 0.74), 0.02);
    fly_belts(b, c, seat, ROPE);
    fly_board(b, c, fly_to_pilot(d3(0., -0.42, 0.42), 6.), 0.30, 0.21, false);
    fly_stick(b, "stick", c, d3(0., -0.10, -0.24), 0.32);
    fly_throttle(b, "throttle", c, d3(0.27, -0.10, 0.16));
    FOR(double, x, -0.12, 0.12) { shell_rod(craft_on(b, c, STEEL), d3(x, -0.62, -0.10), d3(x, -0.42, -0.16), 0.010, 8); shell_block(craft_on(b, c, STEEL), stand_turn(stand_at(d3(x, -0.44, -0.10)), 0, 60.), d3(-0.045, -0.06, 0.), d3(0.045, 0.06, 0.012), 0.004); }
    // A ring to aim by, on its glass.
    shell_block(craft_on(b, c, TRIM), stand_at(d3(0., -0.40, 0.65)), d3(-0.05, -0.05, 0.), d3(0.05, 0.06, 0.05), 0.01);
    shell_slab(craft_on(b, c, GLASS), stand_along(d3(0., -0.40, 0.745), d3(0., 0.8, 0.6), d3(-1., 0., 0.)), drawn_boxed(mem, -0.04, -0.05, 0.04, 0.05, 0.01), 0., 0.004, 0.);
    fly_wire(b, c, d3(0., 1.95, fly_ridge(&k, 1.95) - 0.01), d3(0., 1.99, fly_ridge(&k, 1.95) + 0.42), 0.008);
    fly_wire(b, c, d3(0., 1.985, fly_ridge(&k, 1.95) + 0.40), d3(0., 4.52, 1.70), 0.003);
    craft_point(b, "pilot", c, d3(0., 0.26, 0.06), d3(0., 0., 0.));
    craft_point(b, "smoke", c, d3(0.55, -1.7, 0.18), d3(0., 0., 180.));
    FOR(double, s, 1., -1.) craft_point(b, s > 0. ? "muzzle_l" : "muzzle_r", c, d3(s * 2.36, -1.95, -0.25), d3(0., 0., 0.));
    stands(whole_, b, axle, 0.335, tail_axle, 0.15);
    fly_sewn(whole_);
}

// ---- the biplane: cloth over ribs and stringers, two open cockpits, nine cylinders in the wind
static Stuff biplane_skin(size_t i, size_t j) { return j < 2 ? METAL : i == 3 || i == 0 ? PAINT : j == 5 ? NO_STUFF : PAINT; }

/// Air cooled cylinders about a frame's z, which goes to the back: fins, heads, pipes for the rods, wires.
static void radial(Craft *b, const char *c, Stand f, double r, size_t many) {
    Mem *mem = b->mem;
    double core = r * 0.42;
    shell_turned(craft_on(b, c, STEEL), f, THE(D2s, {{core * 0.35, -r * 0.62}}, {{core * 0.62, -r * 0.56}}, {{core * 0.75, -r * 0.40}}, {{core, -r * 0.32}}, {{core * 1.02, r * 0.26}}, {{core * 0.8, r * 0.34}}), 24);
    for (size_t i = 0; i < many; i++) {
        double a = 90. + 360. * (double)i / (double)many;
        D3 d = dadd(dmul(f.x, cos(radians(a))), dmul(f.y, sin(radians(a))));
        Stand g = stand_along(dmad(f.o, d, core * 0.92), d, f.z);
        double w = r * 0.155, l = r - core * 0.92;
        D2s o = {0};
        // Seven fins on the barrel, broader ones on the head.
        PUSH(mem, o, d2(w * 0.78, 0.));
        size_t fins = b->coarse > 1.5 ? 4 : 8;
        for (size_t j = 0; j < fins; j++) {
            double z0 = l * (0.12 + 0.72 * (double)j / (double)fins), e = l * 0.72 / (double)fins, k = w * (j * 8 / fins > 4 ? 1.12 : 1.);
            FOR(D2, q, {{0.74, 0.}}, {{0.74, 0.42}}, {{1., 0.50}}, {{1., 0.72}}, {{0.74, 0.80}}) PUSH(mem, o, d2(k * q.c[0], z0 + e * q.c[1]));
        }
        PUSH(mem, o, d2(w * 0.95, l * 0.88));
        PUSH(mem, o, d2(w * 0.72, l * 0.97));
        PUSH(mem, o, d2(0., l));
        shell_turned(craft_on(b, c, STEEL), g, o, craft_sides(b, 14, 2));
        // Two boxes for the valves, two rods up to them in front, a pipe back to the ring.
        FOR(double, s, -1., 1.) {
            shell_block(craft_on(b, c, METAL), g, d3(-w * 0.25, s * w * 0.62 - w * 0.26, l * 0.86), d3(w * 0.45, s * w * 0.62 + w * 0.26, l * 1.03), w * 0.12);
            shell_rod(craft_on(b, c, METAL), stand_of(g, d3(-w * 1.02, s * w * 0.34, -l * 0.02)), stand_of(g, d3(-w * 0.42, s * w * 0.58, l * 0.93)), w * 0.10, 6);
        }
        shell_tube(craft_on(b, c, METAL), drawn_curve(mem, THE(D3s, stand_of(g, d3(w * 0.5, w * 0.3, l * 0.86)), stand_of(g, d3(w * 1.5, w * 0.3, l * 0.80)), stand_of(g, d3(w * 1.9, w * 0.3, l * 0.55))), 4), w * 0.27, 8);
    }
    D3s ring = {0};
    for (size_t i = 0; i < 36; i++) { double a = TAU * (double)i / 36.; PUSH(mem, ring, stand_of(f, d3(r * 0.74 * cos(a), r * 0.74 * sin(a), r * 0.30))); }
    shell_swept(craft_on(b, c, STEEL), ring, drawn_disc(mem, 0., 0., r * 0.062, 8), f.z, true);
    D3s wires = {0};
    for (size_t i = 0; i < 36; i++) { double a = TAU * (double)i / 36.; PUSH(mem, wires, stand_of(f, d3(core * 1.05 * cos(a), core * 1.05 * sin(a), -r * 0.24))); }
    shell_swept(craft_on(b, c, TRIM), wires, drawn_disc(mem, 0., 0., r * 0.022, 6), f.z, true);
}

/// A small windscreen of three panes before an open cockpit.
static void screen(Craft *b, const char *c, const FlyBody *k, double y, double wide, double high) {
    Mem *mem = b->mem;
    FOR(double, s, -1., 0., 1.) {
        double x0 = s == 0. ? -wide * 0.45 : s > 0. ? wide * 0.45 : -wide, x1 = s == 0. ? wide * 0.45 : s > 0. ? wide : -wide * 0.45, y0 = s < 0. ? y + wide * 0.55 : y, y1 = s > 0. ? y + wide * 0.55 : y;
        D3 p = surf_at(fly_on(k), fly_top(k, x0, y0)), q = surf_at(fly_on(k), fly_top(k, x1, y1));
        double lift = -0.004;
        p.c[2] += lift; q.c[2] += lift;
        D3 up = d3(0., 0.42 * high, high), a = dadd(p, up), e = dadd(q, up);
        if (s != 0.) { D3 *out = s > 0. ? &e : &a; *out = dadd(*out, d3(-s * wide * 0.12, 0., -high * 0.30)); }
        else { a.c[2] = e.c[2] = most(a.c[2], e.c[2]); }
        D3 w = dunit(dcross(dsub(q, p), dsub(a, p)));
        shell_loft(craft_on(b, c, GLASS), THE(Rings, KEPT(mem, D3s, dmad(p, w, -0.002), dmad(q, w, -0.002), dmad(e, w, -0.002), dmad(a, w, -0.002)), KEPT(mem, D3s, dmad(p, w, 0.002), dmad(q, w, 0.002), dmad(e, w, 0.002), dmad(a, w, 0.002))), true, true, true);
        shell_tube(craft_on(b, c, METAL), THE(D3s, p, a, e, q), 0.007, 6);
        shell_tube(craft_on(b, c, METAL), THE(D3s, p, q), 0.007, 6);
    }
}

void plane_biplane(Craft *whole_) {
    Craft *b = craft_half(whole_);
    Mem *mem = b->mem;
    const char *c = "hull";
    craft_bone(b, c, "root", d3(0., 0., 0.), d3(0., 0., 1.));
    FlyBody k = fly_body(mem, THE(FlyRows, {-2.28, 0.33, 0.33, -0.33, 2., 2., 0.5}, {-2.10, 0.375, 0.37, -0.39, 2., 2., 0.5}, {-1.6, 0.40, 0.42, -0.47, 2.2, 2.4, 0.5}, {-0.9, 0.40, 0.47, -0.52, 2.3, 2.9, 0.48},
        {0., 0.395, 0.52, -0.53, 2.2, 3.1, 0.46}, {0.8, 0.38, 0.53, -0.51, 2.1, 3.1, 0.46}, {1.5, 0.34, 0.47, -0.45, 2.1, 3., 0.47}, {2.4, 0.255, 0.35, -0.32, 2.1, 2.8, 0.5}, {3.3, 0.16, 0.25, -0.17, 2., 2.4, 0.5},
        {4.05, 0.06, 0.19, -0.04, 2., 2., 0.5}, {4.2, 0.02, 0.16, 0.02, 2., 2., 0.5}));
    double h = k.half;
    Reals vs = {0};
    FOR(double, y, -2.28, -1.72, -1.10) PUSH(mem, vs, fly_along(&k, y));
    fly_skin(b, c, &k, (FlyPlates){.u = THE(Reals, 0.26, 0.52, 0.82), .v = vs, .of = FLY_CHOSEN(biplane_skin), .step = 0.10, .gap = 0.003, .deep = 0.010, .shut = true, .seed = 4}, 0.012, 0.);
    // Behind the metal it is cloth over laths, with leather round two holes in it.
    FlyStrung cloth = {&k, 26., 0.45, 0.0075};
    Surf s = {fly_strung, &cloth};
    double v0 = fly_along(&k, -1.10), v1 = fly_along(&k, 4.16);
    D2s holes[2];
    static const double SEATS[2] = {-0.28, 0.98};
    for (int i = 0; i < 2; i++) {
        D2s o = {0};
        for (size_t j = 0; j < 28; j++) { double a = TAU * (double)j / 28., x = 0.265 * sign_of(cos(a)) * pow(fabs(cos(a)), 0.75), y = SEATS[i] + 0.36 * sign_of(sin(a)) * pow(fabs(sin(a)), 0.85); PUSH(mem, o, fly_top(&k, x, y)); }
        if (drawn_area(o) < 0.) TURNED_ROUND(o);
        holes[i] = o;
    }
    double top = 0.42 * h;
    shell_panel(craft_on(b, c, PAINT), s, KEPT(mem, D2s, {{-top, v0}}, {{top, v0}}, {{top, v1}}, {{-top, v1}}), THE(Outlines, AGAIN(mem, holes[0]), AGAIN(mem, holes[1])), (Lay){.step = craft_step(b, 0.055)});
    size_t nu = b->coarse > 1.5 ? 16 : 30, nv = b->coarse > 1.5 ? 18 : 40;
    fly_cloth(b, c, s, d2(top, v0), d2(h, v1), nu, nv, PAINT);
    fly_cloth(b, c, s, d2(h, v0), d2(2. * h - top, v1), nu, nv, PAINT);
    shell_turned(craft_on(b, c, TRIM), FLY_BACK(d3(0., -2.262, 0.)), THE(D2s, {{0.324, -0.02}}, {{0.324, 0.}}, {{0., 0.004}}), 28);
    fly_wall(b, c, &k, 4.15, -0.0085, -0.01, (D2s){0}, PAINT);
    // ---- the engine
    radial(b, c, FLY_BACK(d3(0., -2.47, 0.)), 0.60, 9);
    fly_propeller(b, "propeller", c, FLY_BACK(d3(0., -2.92, 0.)), 1.28, 2, FLY_WOOD, d2(0., 0.), STEEL);
    shell_rod(craft_on(b, "propeller", STEEL), d3(0., -2.90, 0.), d3(0., -2.74, 0.), 0.05, 12);
    Craft *half = craft_half(b);
    shell_tube(craft_on(half, c, STEEL), drawn_curve(mem, THE(D3s, {{0.30, -2.30, -0.36}}, {{0.36, -2.05, -0.42}}, {{0.40, -1.7, -0.46}}, {{0.435, -1.30, -0.47}}), 5), 0.045, 12);
    gear_mouth(half, c, stand_along(d3(0.438, -1.27, -0.47), d3(0.10, 1., -0.02), d3(1., 0., 0.)), 0.047, 0.06);
    // ---- four wings, struts, wires
    double zu = 1.13, zl = -0.50, chord = 1.28;
    static const double RIB = 0.30;
    FlyWing up = fly_wing(mem, KEPT(mem, FlyCuts, {{{0., -1.02, zu}}, {{0., -1.02 + chord, zu}}, 0.105, 0.035}, {{{3.75, -1.02, zu + 0.10}}, {{3.75, -1.02 + chord, zu + 0.10}}, 0.105, 0.035}));
    FlyWing low = fly_wing(mem, KEPT(mem, FlyCuts, {{{0., -0.52, zl - 0.018}}, {{0., -0.52 + chord, zl - 0.018}}, 0.105, 0.035}, {{{3.60, -0.52, zl + 0.20}}, {{3.60, -0.52 + chord, zl + 0.20}}, 0.105, 0.035}));
    up.sag = low.sag = 0.009; up.rib = low.rib = RIB;
    FlyHow how = {.u = THE(Reals, 0., 3.0, 3.6, fly_wing_long(&up)), .v = THE(Reals, 0.05, 0.76), .of = FLY_CHOSEN(fighter_wing), .flaps = THE(FlyFlaps, {"aileron_l", 2.1, 3.62, PAINT}), .nose = PAINT, .trail = PAINT, .tip = SECOND, .round = 0.42, .step = 0.2, .cloth = true};
    fly_wing_draw(half, c, &up, &how);
    how.u = THE(Reals, 0., 3.0, 3.3, fly_wing_long(&low));
    how.flaps = THE(FlyFlaps, {"aileron_low_l", 2.1, 3.42, PAINT});
    fly_wing_draw(half, c, &low, &how);
    double x = 2.72;
    D3 a0 = fly_wing_at(&up, x, 0.13, -1.), a1 = fly_wing_at(&up, x, 0.66, -1.), e0 = fly_wing_at(&low, x - 0.12, 0.13, 1.), e1 = fly_wing_at(&low, x - 0.12, 0.66, 1.);
    fly_strut(half, c, e0, a0, 0.085, 0.032, d3(0., 1., 0.), WOOD);
    fly_strut(half, c, e1, a1, 0.085, 0.032, d3(0., 1., 0.), WOOD);
    fly_strut(half, c, e0, dmad(a1, d3(0., 0., 1.), -0.02), 0.06, 0.026, d3(0., 1., 0.), WOOD);
    const D3s feet = KEPT(mem, D3s, e0, e1), heads = KEPT(mem, D3s, a0, a1);
    EACH(D3, p, feet) shell_block(craft_on(half, c, METAL), stand_at(p), d3(-0.022, -0.055, -0.012), d3(0.022, 0.055, 0.05), 0.006);
    EACH(D3, p, heads) shell_block(craft_on(half, c, METAL), stand_at(p), d3(-0.022, -0.055, -0.05), d3(0.022, 0.055, 0.012), 0.006);
    D3 c0 = fly_wing_at(&up, 0.46, 0.13, -1.), c1 = fly_wing_at(&up, 0.46, 0.66, -1.), f0 = surf_at(fly_on(&k), fly_side(&k, -1.05, 0.32)), f1 = surf_at(fly_on(&k), fly_side(&k, -0.62, 0.34));
    fly_strut(half, c, f0, c0, 0.075, 0.030, d3(0., 1., 0.), WOOD);
    fly_strut(half, c, f1, c1, 0.075, 0.030, d3(0., 1., 0.), WOOD);
    fly_strut(half, c, f0, dadd(c1, d3(0., -0.02, -0.01)), 0.050, 0.024, d3(0., 1., 0.), WOOD);
    D3 l0 = fly_wing_at(&low, 0.40, 0.15, 1.), l1 = fly_wing_at(&low, 0.40, 0.66, 1.);
    FOR(double, d, -0.018, 0.018) {
        fly_wire(half, c, dadd(l0, d3(0., d, 0.)), dadd(a0, d3(0., d, 0.02)), 0.004);
        fly_wire(half, c, dadd(l1, d3(0., d, 0.)), dadd(a1, d3(0., d, 0.02)), 0.004);
    }
    fly_wire(half, c, dadd(c0, d3(0.02, 0., 0.01)), dadd(e0, d3(0., 0., 0.02)), 0.004);
    fly_wire(half, c, dadd(c1, d3(0.02, 0., 0.01)), dadd(e1, d3(0., 0., 0.02)), 0.004);
    fly_wire(half, c, dadd(a0, d3(0., 0., 0.)), dadd(e1, d3(0., 0., 0.02)), 0.003);
    // The rod that ties the two ailerons.
    fly_strut(half, c, fly_wing_at(&low, 2.7, 0.74, 1.), fly_wing_at(&up, 2.8, 0.74, -1.), 0.028, 0.012, d3(0., 1., 0.), METAL);
    // ---- wheels on a frame of tubes, sprung with cord
    D3 axle = d3(0.86, -1.18, -1.18);
    craft_bone(half, "hub_l", c, d3(0.72, axle.c[1], axle.c[2]), d3(0., 0., 1.));
    craft_bone(half, "wheel_l", "hub_l", axle, d3(1., 0., 0.));
    gear_wheel(half, "l", axle, (Wheel){.r = 0.33, .wide = 0.125, .rim = 0.235, .tread = TREAD_ROAD, .kind = RIM_SPOKES, .painted = false, .of = METAL}, false);
    // A cover of cloth over the spokes on both sides.
    FOR(double, side, 1., -1.) shell_turned(craft_on(half, "wheel_l", PAINT), stand_along(dadd(axle, d3(side * 0.045, 0., 0.)), d3(side, 0., 0.), d3(0., 1., 0.)), THE(D2s, {{0.236, 0.}}, {{0.232, 0.012}}, {{0.11, 0.040}}, {{0.05, 0.045}}, {{0.046, 0.075}}, {{0., 0.080}}), craft_sides(half, 28, 4));
    shell_rod(craft_on(half, "hub_l", STEEL), d3(0.02, axle.c[1], axle.c[2]), d3(axle.c[0] + 0.05, axle.c[1], axle.c[2]), 0.026, 10);
    D3 foot = d3(0.70, axle.c[1], axle.c[2] + 0.02);
    FOR(double, y, -1.42, -0.42) fly_strut(half, c, surf_at(fly_on(&k), fly_side(&k, y, -0.42)), foot, 0.075, 0.034, d3(0., 1., 0.), PAINT);
    fly_strut(half, c, d3(0.02, axle.c[1] + 0.03, axle.c[2] + 0.06), dadd(foot, d3(0., 0.03, 0.06)), 0.06, 0.028, d3(0., 1., 0.), PAINT);
    for (size_t i = 0; i < 6; i++) { double z = axle.c[2] - 0.045 + 0.018 * (double)i; shell_hoop(craft_on(half, c, ROPE), stand_at(d3(0.70, axle.c[1], z)), THE(D2s, {{0.040, -0.008}}, {{0.052, 0.}}, {{0.040, 0.008}}), 12); }
    // ---- the tail
    FlyWing tail = fly_wing(mem, KEPT(mem, FlyCuts, {{{0.02, 3.02, 0.17}}, {{0.02, 4.08, 0.17}}, 0.07, 0.}, {{{0.9, 3.18, 0.17}}, {{0.9, 4.08, 0.17}}, 0.07, 0.}, {{{1.30, 3.34, 0.17}}, {{1.30, 4.04, 0.17}}, 0.07, 0.}));
    tail.sag = 0.005; tail.rib = 0.26;
    fly_wing_draw(half, c, &tail, &(FlyHow){.u = THE(Reals, 0., fly_wing_long(&tail)), .v = THE(Reals, 0.06, 0.56), .of = FLY_CHOSEN(fly_paint), .flaps = THE(FlyFlaps, {"elevator_l", 0.12, 1.26, PAINT}), .nose = PAINT, .trail = PAINT, .tip = PAINT, .round = 0.22, .step = 0.2, .cloth = true});
    fly_strut(half, c, d3(0.10, 3.45, -0.08), fly_wing_at(&tail, 0.75, 0.30, -1.), 0.035, 0.016, d3(0., 1., 0.), METAL);
    fly_wire(half, c, d3(0.03, 3.55, 0.88), fly_wing_at(&tail, 0.80, 0.30, 1.), 0.0035);
    craft_pair(b, half);
    FlyWing fin = fly_wing(mem, KEPT(mem, FlyCuts, {{{0., 3.05, 0.12}}, {{0., 4.42, -0.02}}, 0.05, 0.}, {{{0., 3.35, 0.60}}, {{0., 4.56, 0.60}}, 0.05, 0.}, {{{0., 3.58, 0.92}}, {{0., 4.50, 0.92}}, 0.05, 0.}));
    fin.sag = 0.005; fin.rib = 0.24;
    fly_wing_draw(b, c, &fin, &(FlyHow){.u = THE(Reals, 0., fly_wing_long(&fin)), .v = THE(Reals, 0.06, 0.60), .of = FLY_CHOSEN(fly_paint), .flaps = THE(FlyFlaps, {"rudder", 0.03, fly_wing_long(&fin) - 0.03, SECOND}), .nose = PAINT, .trail = PAINT, .tip = PAINT, .round = 0.24, .step = 0.2, .cloth = true});
    D3 skid = d3(0., 3.86, -0.36);
    fly_leg(b, "tail", c, &(FlyLeg){.top = d3(0., 3.58, -0.08), .axle = skid, .about = d3(1., 0., 0.), .r = 0.020, .w = {.r = 0.115, .wide = 0.06, .rim = 0.06, .tread = TREAD_ROAD, .kind = RIM_CAST, .painted = true, .of = METAL}, .fork = true, .of = STEEL});
    // ---- two to sit in
    for (int i = 0; i < 2; i++) {
        double y = SEATS[i];
        fly_tub(b, c, &k, holes[i], -0.42, SEAT, 0.036);
        Stand seat = stand_turn(stand_at(d3(0., y + 0.06, -0.18)), 0, 6.);
        gear_seat(b, c, seat, 0.56, false);
        shell_block(craft_on(b, c, WOOD), HERE, d3(-0.18, y - 0.08, -0.43), d3(0.18, y + 0.22, -0.28), 0.01);
        fly_belts(b, c, seat, ROPE);
        fly_board(b, c, fly_to_pilot(d3(0., y - 0.335, 0.24), 0.), 0.25, 0.15, false);
        fly_stick(b, i ? "stick" : "stick_front", c, d3(0., y - 0.14, -0.42), 0.46);
        screen(b, c, &k, y - 0.52, 0.22, 0.20);
        craft_point(b, i ? "pilot" : "passenger", c, d3(0., y + 0.04, -0.10), d3(0., 0., 0.));
    }
    craft_point(b, "smoke", c, d3(0.44, -1.25, -0.47), d3(0., 0., 180.));
    stands(whole_, b, axle, 0.33, skid, 0.115);
    fly_sewn(whole_);
}

// ---- the transport: high wing, two engines that turn broad propellers, a hold one drives into from behind
static Stuff transport_skin(size_t i, size_t j) { return j == 0 ? TRIM : i == 2 && j >= 2 && j < 9 ? SECOND : PAINT; }
static Stuff transport_wing(size_t i, size_t j) { (void)j; return i == 7 ? SECOND : PAINT; }
static Stuff pod_skin(size_t i, size_t j) { (void)i; return j == 0 ? SECOND : j == 4 ? METAL : PAINT; }

/// An engine in its case with the propeller before it, about the place where that turns.
static void nacelle(Craft *half, const char *c, D3 at) {
    Mem *mem = half->mem;
    Craft *k = craft_half(half);
    FlyBody n = fly_body(mem, THE(FlyRows, {-0.10, 0.36, 0.36, -0.38, 2., 2., 0.5}, {0.12, 0.42, 0.42, -0.50, 2., 2.2, 0.5}, {0.7, 0.52, 0.52, -0.66, 2.2, 2.4, 0.5}, {1.8, 0.56, 0.58, -0.68, 2.3, 2.6, 0.5}, {3.0, 0.54, 0.58, -0.60, 2.3, 2.6, 0.5},
        {4.4, 0.42, 0.46, -0.36, 2.2, 2.3, 0.5}, {5.5, 0.22, 0.30, -0.10, 2., 2., 0.5}, {6.1, 0.04, 0.16, 0.06, 2., 2., 0.5}));
    fly_skin(k, c, &n, (FlyPlates){.u = THE(Reals, 0.22, 0.5, 0.80), .v = fly_lines(mem, &n, THE(Reals, -0.10, 0.18, 1.2, 2.2, 3.3, 4.5, 5.95)), .of = FLY_CHOSEN(pod_skin), .step = 0.24, .gap = 0.0035, .deep = 0.014, .shut = true, .seed = 8}, 0.018, 0.);
    shell_turned(craft_on(k, c, TRIM), FLY_BACK(d3(0., -0.08, -0.01)), THE(D2s, {{0.355, -0.03}}, {{0.355, 0.}}, {{0., 0.01}}), 28);
    scoop(k, c, d3(0., 0.08, -0.475), 0.24, 0.14, 1.5, 0.03, PAINT);
    // Fire goes out at its side, louvres above.
    D2 q = fly_side(&n, 3.0, 0.05);
    D3 p = surf_at(fly_on(&n), q);
    shell_tube(craft_on(k, c, STEEL), drawn_curve(mem, THE(D3s, dadd(p, d3(-0.12, -0.35, 0.)), dadd(p, d3(0.02, -0.08, 0.)), dadd(p, d3(0.13, 0.20, 0.)), dadd(p, d3(0.17, 0.42, 0.))), 5), 0.14, 18);
    gear_mouth(k, c, stand_along(dadd(p, d3(0.178, 0.47, 0.)), d3(0.12, 1., 0.), d3(1., 0., 0.)), 0.145, 0.12);
    for (size_t i = 0; i < 6; i++) shell_block(craft_on(k, c, TRIM), stand_turn(stand_at(d3(0., 1.35 + 0.11 * (double)i, fly_ridge(&n, 1.35 + 0.11 * (double)i))), 0, 24.), d3(-0.13, -0.035, 0.), d3(0.13, 0.035, 0.008), 0.002);
    fly_put(half, k, stand_at(at));
    fly_propeller(half, "propeller_l", c, FLY_BACK(dadd(at, d3(0., -0.18, 0.))), 1.92, 6, FLY_BROAD, d2(0.36, 0.74), SECOND);
}

void plane_transport(Craft *whole_) {
    Craft *b = craft_half(whole_);
    Mem *mem = b->mem;
    const char *c = "hull";
    craft_bone(b, c, "root", d3(0., 0., 0.), d3(0., 0., 1.));
    FlyBody k = fly_body(mem, THE(FlyRows, {-9.15, 0.05, -0.62, -0.72, 2., 2., 0.5}, {-9.02, 0.34, -0.33, -0.98, 2., 2., 0.5}, {-8.55, 0.80, 0.10, -1.32, 2., 2., 0.48}, {-7.9, 1.16, 0.66, -1.54, 2., 2.1, 0.46}, {-7.1, 1.44, 1.32, -1.68, 2.1, 2.2, 0.46},
        {-6.2, 1.60, 1.62, -1.74, 2.1, 2.4, 0.47}, {-5., 1.66, 1.70, -1.76, 2.1, 2.5, 0.48}, {-2.5, 1.66, 1.70, -1.76, 2.1, 2.5, 0.48}, {0.5, 1.66, 1.70, -1.76, 2.1, 2.5, 0.48}, {3.6, 1.66, 1.70, -1.76, 2.1, 2.5, 0.48}, {5.4, 1.62, 1.69, -1.62, 2.1, 2.5, 0.48},
        {7.2, 1.45, 1.65, -1.05, 2.1, 2.5, 0.48}, {9., 1.14, 1.56, -0.36, 2.1, 2.4, 0.5}, {10.8, 0.74, 1.46, 0.32, 2., 2.2, 0.5}, {12.4, 0.32, 1.34, 0.86, 2., 2., 0.5}, {12.9, 0.06, 1.24, 1.04, 2., 2., 0.5}));
    double h = k.half;
    Surf s = fly_on(&k);
    Reals vs = fly_lines(mem, &k, THE(Reals, -8.98, -8.42, -7.25, -5.45, -3.6, -1.8, 0., 1.8, 3.6, 5.05, 9.75, 11.4, 12.7));
    // ---- openings: panes round the front, round ones along it, doors, bays, the ramp
    Outlines panes = {0}, all = {0}, doors = {0};
    FOR(D4, q, {{0.012, 0.115, -8.13, -7.60}}, {{0.130, 0.225, -8.10, -7.58}}, {{0.240, 0.318, -8.04, -7.46}}) PUSH(mem, panes, drawn_boxed(mem, q.c[0] * h, fly_along(&k, q.c[2]), q.c[1] * h, fly_along(&k, q.c[3]), 0.07));
    FOR(double, y, -4.5, -2.7, -0.9, 0.9, 2.7) { D2 q = fly_side(&k, y, 0.48); PUSH(mem, panes, drawn_disc(mem, q.c[0], q.c[1], 0.19, 24)); }
    D2 d0 = fly_side(&k, -6.95, 0.72), d1 = fly_side(&k, -6.05, -0.92);
    D2s door = drawn_boxed(mem, d0.c[0], d0.c[1], d1.c[0], d1.c[1], 0.14);
    double w = 1.24, v0 = fly_along(&k, 5.25), v1 = fly_along(&k, 7.65), v2 = fly_along(&k, 9.55);
    D2s ramp = drawn_boxed(mem, h - w, v0, h + w, v1, 0.02), upper = drawn_boxed(mem, h - w, v1, h + w, v2, 0.02);
    D2s bay = drawn_boxed(mem, h - 0.36, fly_along(&k, -7.12), h + 0.36, fly_along(&k, -5.62), 0.08);
    APPEND(mem, all, panes);
    PUSH(mem, all, door);
    PUSH(mem, all, drawn_boxed(mem, h - w, v0, h + w, v2, 0.02));
    PUSH(mem, all, bay);
    (void)doors;
    FlyMarks marks = {0};
    FOR(double, side, 1., -1.) marks = fly_number(mem, marks, d2(0.42 * h, fly_along(&k, 7.4)), 0.95, "57", side > 0., SECOND);
    fly_skin(b, c, &k, (FlyPlates){.u = THE(Reals, 0.335, 0.665, 0.715, 0.757), .v = vs, .of = FLY_CHOSEN(transport_skin), .holes = all, .marks = marks, .step = 0.36, .gap = 0.0045, .deep = 0.02, .shut = true, .seed = 3}, 0.034, 0.05);
    EACH(D2s, o, panes) fly_glaze(b, c, &k, o, 0.03, true);
    D3 r0 = surf_at(s, d2(h + w * 0.96, v0)), r1 = surf_at(s, d2(h - w * 0.96, v0)), t0 = surf_at(s, d2(h - w * 0.96, v2)), t1 = surf_at(s, d2(h + w * 0.96, v2));
    fly_lid(b, "ramp", c, s, ramp, (Outlines){0}, r1, r0, 0., PAINT, false);
    fly_lid(b, "ramp_door", c, s, upper, (Outlines){0}, t0, t1, 0., PAINT, false);
    // What the ramp has to drive on.
    for (size_t i = 0; i < 9; i++) { double t = ((double)i + 0.6) / 9.6; D3 p = surf_at(s, d2(h, mix(v0, v1, t))); shell_block(craft_on(b, "ramp", STEEL), stand_at(dadd(p, d3(0., 0., 0.05))), d3(-0.66, -0.025, 0.), d3(0.66, 0.025, 0.03), 0.004); }
    fly_bay(b, c, s, bay, d3(0., 0., 1.), 0.62, CABIN);
    Craft *half = craft_half(b);
    D3 e0 = surf_at(s, d2(d0.c[0], d0.c[1])), e1 = surf_at(s, d2(d1.c[0], d0.c[1]));
    D2 pane = fly_side(&k, -6.5, 0.32);
    fly_lid(half, "door_l", c, s, door, THE(Outlines, drawn_disc(mem, pane.c[0], pane.c[1], 0.15, 20)), e1, e0, 0., PAINT, false);
    D3 hand = surf_at(s, fly_side(&k, -6.22, -0.15));
    shell_block(craft_on(half, "door_l", STEEL), stand_at(hand), d3(-0.004, -0.09, -0.02), d3(0.025, 0.09, 0.02), 0.006);
    D3 g0 = surf_at(s, d2(h - 0.36, fly_along(&k, -7.12))), g1 = surf_at(s, d2(h - 0.36, fly_along(&k, -5.62)));
    fly_lid(half, "gear_door_front_l", c, s, drawn_boxed(mem, h - 0.355, fly_along(&k, -7.12), h - 0.004, fly_along(&k, -5.62), 0.03), (Outlines){0}, g0, g1, 88., PAINT, false);
    // ---- the wing across its back
    double z = 1.80;
    FlyWing wing = fly_wing(mem, KEPT(mem, FlyCuts, {{{0., -2.05, z}}, {{0., 1.35, z}}, 0.165, 0.02}, {{{5.2, -2.05, z + 0.05}}, {{5.2, 1.35, z + 0.05}}, 0.155, 0.02}, {{{13.4, -1.05, z + 0.30}}, {{13.4, 0.70, z + 0.30}}, 0.115, 0.015}));
    double l = fly_wing_long(&wing);
    FlyMarks up = fly_number(mem, (FlyMarks){0}, d2(-10.2, 0.30 * wing.chord), 1.0, "57", false, SECOND);
    fly_wing_draw(half, c, &wing, &(FlyHow){.u = THE(Reals, 0., 1.6, 3.2, 4.3, 5.9, 7.6, 9.2, 11.4, 12.4, l), .v = THE(Reals, 0.045, 0.17, 0.42, 0.72), .of = FLY_CHOSEN(transport_wing),
        .flaps = THE(FlyFlaps, {"flap_l", 1.75, 4.1, PAINT}, {"flap_out_l", 6.1, 8.9, PAINT}, {"aileron_l", 9.0, 13.0, PAINT}), .nose = METAL, .trail = PAINT, .tip = SECOND, .round = 0.45, .step = 0.5, .seed = 41});
    (void)up;
    nacelle(half, c, d3(5.1, -4.55, z - 0.12));
    fly_lamp(half, c, dadd(fly_wing_at(&wing, l, 0.2, 0.), d3(0.36, 0., 0.)), d3(0.8, -0.6, 0.), 0.045, RED);
    // A fairing where it crosses the body.
    Craft *hump = craft_half(b);
    FlyBody f = fly_body(mem, THE(FlyRows, {-3.6, 0.04, 0.0, -0.3, 2., 2., 0.5}, {-3.2, 0.55, 0.12, -0.4, 2.2, 2., 0.5}, {-2.4, 0.98, 0.34, -0.45, 2.6, 2., 0.4}, {-0.6, 1.06, 0.44, -0.45, 2.8, 2., 0.4}, {1.1, 0.96, 0.30, -0.45, 2.6, 2., 0.4}, {2.5, 0.5, 0.10, -0.4, 2.2, 2., 0.5}, {3.2, 0.04, -0.02, -0.3, 2., 2., 0.5}));
    fly_skin(hump, c, &f, (FlyPlates){.u = THE(Reals, 0.22, 0.52, 0.9), .v = fly_lines(mem, &f, THE(Reals, -3.52, -2.3, -0.9, 0.5, 1.8, 3.1)), .of = FLY_CHOSEN(fly_paint), .step = 0.25, .gap = 0.004, .deep = 0.01, .shut = true, .seed = 6}, 0.02, 0.);
    fly_put(b, hump, stand_at(d3(0., 0., z - 0.08)));
    // ---- legs: a case at each side with two wheels in it, two wheels in front
    Craft *pod = craft_half(b);
    FlyBody o = fly_body(mem, THE(FlyRows, {-2.9, 0.04, 0.02, -0.12, 2., 2., 0.5}, {-2.5, 0.32, 0.28, -0.42, 2., 2.2, 0.5}, {-1.6, 0.52, 0.50, -0.66, 2.2, 2.6, 0.5}, {0., 0.56, 0.56, -0.70, 2.4, 3., 0.5}, {1.8, 0.56, 0.56, -0.70, 2.4, 3., 0.5}, {3., 0.44, 0.44, -0.52, 2.2, 2.4, 0.5}, {4., 0.16, 0.22, -0.18, 2., 2., 0.5}, {4.4, 0.03, 0.08, -0.02, 2., 2., 0.5}));
    double oh = o.half, b0 = fly_along(&o, -0.80), b1 = fly_along(&o, 2.05);
    D2s well = drawn_boxed(mem, oh - 0.36, b0, oh + 0.36, b1, 0.08);
    fly_skin(pod, c, &o, (FlyPlates){.u = THE(Reals, 0.2, 0.5, 0.74), .v = fly_lines(mem, &o, THE(Reals, -2.8, -1.9, -1.0, 2.25, 3.2, 4.3)), .of = FLY_CHOSEN(fly_paint), .holes = THE(Outlines, well), .step = 0.20, .gap = 0.004, .deep = 0.012, .shut = true, .seed = 9}, 0.02, 0.);
    fly_bay(pod, c, fly_on(&o), well, d3(0., 0., 1.), 0.98, CABIN);
    fly_lid(pod, "gear_door_l", c, fly_on(&o), drawn_boxed(mem, oh - 0.355, b0 + 0.004, oh + 0.355, b1 - 0.004, 0.08), (Outlines){0}, surf_at(fly_on(&o), d2(oh - 0.36, b0)), surf_at(fly_on(&o), d2(oh - 0.36, b1)), 96., PAINT, false);
    D3 at = d3(1.86, 0.4, -1.12);
    fly_put(half, pod, stand_at(at));
    D3 axle = d3(at.c[0] + 0.17, -0.10, -2.12);
    fly_leg(half, "l", c, &(FlyLeg){.top = d3(at.c[0], 0.0, -1.10), .axle = axle, .about = d3(1., 0., 0.), .r = 0.075, .w = {.r = 0.47, .wide = 0.24, .rim = 0.24, .tread = TREAD_ROAD, .kind = RIM_STEEL, .disc = 0.2, .painted = true, .of = METAL}, .off = 0.17, .of = METAL, .twin = false});
    // Its twin on the other side of the strut.
    { Craft *t = craft_half(b); t->coarse *= 1.9; gear_wheel(t, "l", d3(0.17, 0., 0.), (Wheel){.r = 0.47, .wide = 0.24, .rim = 0.24, .tread = TREAD_ROAD, .kind = RIM_STEEL, .painted = true, .of = METAL}, false);
      craft_put(half, t, (Stand){d3(at.c[0], axle.c[1], axle.c[2]), d3(-1., 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.)}, d3(1., 1., 1.));
      shell_rod(craft_on(half, "hub_l", STEEL), d3(at.c[0] - 0.17, axle.c[1], axle.c[2]), d3(at.c[0], axle.c[1], axle.c[2]), 0.06, 12); }
    // ---- the tail
    FlyWing tail = fly_wing(mem, KEPT(mem, FlyCuts, {{{0.1, 9.9, 1.30}}, {{0.1, 12.7, 1.30}}, 0.11, 0.}, {{{5.0, 10.9, 1.36}}, {{5.0, 12.5, 1.36}}, 0.10, 0.}));
    fly_wing_draw(half, c, &tail, &(FlyHow){.u = THE(Reals, 0., 1.4, 3.1, fly_wing_long(&tail)), .v = THE(Reals, 0.05, 0.30, 0.64), .of = FLY_CHOSEN(fly_paint), .flaps = THE(FlyFlaps, {"elevator_l", 0.65, 4.6, PAINT}), .nose = METAL, .trail = PAINT, .tip = PAINT, .round = 0.32, .step = 0.5, .seed = 43});
    // ---- inside: benches along the walls, frames, two seats in front
    for (size_t i = 0; i < 11; i++) {
        double y = -4.9 + 0.98 * (double)i, v = fly_along(&k, y);
        D3s ring = {0};
        for (size_t j = 0; j <= 14; j++) { D2 q = d2(h * mix(0.02, 0.80, (double)j / 14.), v); PUSH(mem, ring, dmad(surf_at(s, q), surf_way(s, q), -0.105)); }
        shell_swept(craft_on(half, c, CABIN), ring, drawn_boxed(mem, -0.03, -0.03, 0.03, 0.03, 0.004), d3(0., 1., 0.), false);
    }
    for (size_t i = 0; i < 9; i++) {
        double y = -4.35 + 0.98 * (double)i;
        shell_block(craft_on(half, c, RED), HERE, d3(0.88, y - 0.44, -0.72), d3(1.38, y + 0.44, -0.66), 0.02);
        shell_block(craft_on(half, c, RED), stand_turn(stand_at(d3(1.43, y, -0.30)), 1, -4.), d3(-0.01, -0.42, -0.25), d3(0.01, 0.42, 0.42), 0.006);
        shell_rod(craft_on(half, c, STEEL), d3(0.90, y - 0.45, -1.02), d3(0.90, y - 0.45, -0.70), 0.014, 6);
    }
    shell_rod(craft_on(half, c, STEEL), d3(0.89, -4.85, -0.70), d3(0.89, 4.0, -0.70), 0.016, 8);
    shell_rod(craft_on(half, c, STEEL), d3(1.41, -4.85, 0.14), d3(1.41, 4.0, 0.14), 0.014, 8);
    Stand seat = stand_at(d3(0.52, -7.05, 0.04));
    gear_seat(half, c, seat, 0.60, false);
    shell_block(craft_on(half, c, CABIN), HERE, d3(0.36, -7.2, -0.55), d3(0.68, -6.9, -0.08), 0.02);
    fly_belts(half, c, seat, ROPE);
    fly_board(half, c, fly_to_pilot(d3(0.50, -7.86, 0.18), 12.), 0.42, 0.24, true);
    fly_stick(half, "yoke_l", c, d3(0.52, -7.52, -0.50), 0.56);
    fly_pedals(half, c, d3(0.52, -7.72, -0.44));
    craft_point(half, "seat_l", c, d3(0.52, -7.05, 0.12), d3(0., 0., 0.));
    craft_pair(b, half);
    fly_throttle(b, "throttle", c, d3(0., -7.45, 0.02));
    shell_block(craft_on(b, c, CABIN), HERE, d3(-0.12, -7.7, -0.55), d3(0.12, -7.05, -0.06), 0.03);
    // The pilots sit half a metre up; one steps in beside that from the doors.
    fly_floor(b, c, &k, -8.2, -7.02, -0.55, 0.10, 0.05, CABIN);
    shell_block(craft_on(b, c, CABIN), HERE, d3(-0.80, -7.03, -1.05), d3(0.80, -5.32, -0.55), 0.01);
    shell_block(craft_on(b, c, CABIN), HERE, d3(-1.14, -7.06, -1.05), d3(1.14, -7.00, -0.55), 0.);
    fly_floor(b, c, &k, -7.05, -5.30, -1.03, 0.10, 0.05, STEEL);
    shell_block(craft_on(b, c, STEEL), HERE, d3(-1.34, -5.32, -1.08), d3(1.34, 4.7, -1.03), 0.);
    fly_wall(b, c, &k, -5.34, 0.09, 0.05, drawn_boxed(mem, -0.42, -1.02, 0.42, 0.95, 0.12), CABIN);
    for (size_t i = 0; i < 10; i++) FOR(double, x, -0.6, 0.6) shell_stud(craft_on(b, c, METAL), d3(x, -4.7 + (double)i, -1.03), d3(0., 0., 1.), 0.035, 8);
    FlyWing fin = fly_wing(mem, KEPT(mem, FlyCuts, {{{0., 7.4, 1.50}}, {{0., 13.2, 1.10}}, 0.055, 0.}, {{{0., 9.0, 2.10}}, {{0., 13.25, 2.0}}, 0.07, 0.}, {{{0., 11.0, 5.5}}, {{0., 13.1, 5.5}}, 0.10, 0.}));
    double fl = fly_wing_long(&fin);
    fly_wing_draw(b, c, &fin, &(FlyHow){.u = THE(Reals, 0., 1.1, 2.4, 3.5, fl), .v = THE(Reals, 0.05, 0.34, 0.68), .of = FLY_CHOSEN(fly_paint), .flaps = THE(FlyFlaps, {"rudder", 0.75, fl - 0.05, SECOND}), .nose = METAL, .trail = PAINT, .tip = SECOND, .round = 0.35, .step = 0.5, .seed = 44});
    fly_lamp(b, c, d3(0., 2.9, fly_ridge(&k, 2.9)), d3(0., 0., 1.), 0.06, RED);
    fly_strut(b, c, d3(0., -4.6, fly_ridge(&k, -4.6) - 0.02), d3(0., -4.45, fly_ridge(&k, -4.6) + 0.38), 0.20, 0.035, d3(0., 1., 0.), SECOND);
    D3 nose = d3(0.17, -6.62, -2.18);
    fly_leg(b, "front", c, &(FlyLeg){.top = d3(0., -6.80, -1.28), .axle = nose, .about = d3(1., 0., 0.), .r = 0.060, .w = {.r = 0.41, .wide = 0.19, .rim = 0.20, .tread = TREAD_ROAD, .kind = RIM_STEEL, .painted = true, .of = METAL}, .off = 0.17, .twin = true, .of = METAL});
    craft_point(b, "cargo", c, d3(0., 0.5, -1.03), d3(0., 0., 0.));
    craft_point(b, "ramp_foot", "ramp", surf_at(s, d2(h, v1)), d3(0., 0., 0.));
    fly_down(whole_, b, stand_at(d3(0., 0., 2.59)));
    fly_sewn(whole_);
}
