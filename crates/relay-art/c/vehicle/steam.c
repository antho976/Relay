// A steam engine with its tender: a boiler on frames, six coupled wheels driven from two cylinders, four small ones on a pivot before
// them, a cab open behind, a tender with coal and water on a joint of its own. Rods, crossheads and valve gear each have a bone; how they
// go when the wheels turn is worked out in roll_moves.c from where those stand.
#include "vehicle/roll.h"

static const double AXIS = 2.62, BOARD = 1.66, DRIVE_R = 0.90, CRANK = STEAM_CRANK, ROD = 3.25, LEVEL = 0.96, REACH = 1.10;   // the boiler's middle, the footboard, wheels, crank, rod, the cylinders' height and how far out they are
static const double DRIVE[3] = {-0.70, 1.45, 3.60};

static void side(Craft *b, const char *bone, Stuff m, D2s o, double x0, double x1, double cut) { shell_slab(craft_on(b, bone, m), stand_axle(d3(0., 0., 0.)), o, x0, x1, cut); }
/// Turned about a line along y at a height: (out, y).
static Stand along(double x, double z) { return (Stand){d3(x, 0., z), d3(1., 0., 0.), d3(0., 0., -1.), d3(0., 1., 0.)}; }
static void turned(Craft *b, const char *bone, Stuff m, double x, double z, D2s prof, size_t n) { shell_turned(craft_on(b, bone, m), along(x, z), prof, craft_sides(b, n, 4)); }
/// A flat ring round the boiler.
static void band(Craft *b, Stuff m, double y, double r, double w) { shell_hoop(craft_on(b, "chassis", m), along(0., AXIS), THE(D2s, {{r - 0.004, y - w}}, {{r + 0.007, y - w}}, {{r + 0.009, y - w * 0.6}}, {{r + 0.009, y + w * 0.6}}, {{r + 0.007, y + w}}, {{r - 0.004, y + w}}), craft_sides(b, 56, 4)); }

static void boiler(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    turned(b, c, STEEL, 0., AXIS, THE(D2s, {{0.30, -5.62}}, {{0.62, -5.60}}, {{0.72, -5.55}}, {{0.735, -5.50}}, {{0.735, -3.98}}), 56);
    turned(b, c, PAINT, 0., AXIS, THE(D2s, {{0.70, -4.02}}, {{0.765, -3.99}}, {{0.775, -3.96}}, {{0.80, 1.30}}, {{0.80, 1.32}}), 56);
    FOR(D2, q, {{-3.90, 0.776}}, {{-2.60, 0.7825}}, {{-1.30, 0.789}}, {{0., 0.795}}, {{1.22, 0.801}}) band(b, BRASS, q.c[0], q.c[1], 0.030);
    shell_hoop(craft_on(b, c, STEEL), along(0., AXIS), THE(D2s, {{0.730, -5.52}}, {{0.752, -5.51}}, {{0.752, -5.44}}, {{0.730, -5.43}}), 56);
    for (int i = 0; i < 36; i++) { double a = TAU * i / 36.; FOR(double, y, -5.475, -4.08) shell_stud(craft_on(b, c, STEEL), d3(0.75 * cos(a) * (y < -5. ? 1. : 0.982), y, AXIS + 0.75 * sin(a) * (y < -5. ? 1. : 0.982)), d3(cos(a), 0., sin(a)), 0.013, 8); }
    // The door in front, with its straps, a wheel to shut it and a lamp's bracket; hinged at its right.
    craft_bone(b, "smoke_door", c, d3(-0.60, -5.62, AXIS), d3(0., 0., 1.));
    Stand f = {d3(0., -5.60, AXIS), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)};
    shell_turned(craft_on(b, "smoke_door", STEEL), f, THE(D2s, {{0.56, 0.}}, {{0.575, 0.012}}, {{0.565, 0.035}}, {{0.45, 0.075}}, {{0.25, 0.105}}, {{0., 0.115}}), craft_sides(b, 44, 4));
    FOR(double, z, -0.24, 0.24) shell_swept(craft_on(b, "smoke_door", STEEL), THE(D3s, {{-0.62, -5.625, AXIS + z}}, {{-0.45, -5.66, AXIS + z}}, {{-0.20, -5.70, AXIS + z}}, {{0.12, -5.708, AXIS + z}}), drawn_boxed(mem, -0.008, -0.030, 0.008, 0.030, 0.004), d3(0., 0., 1.), false);
    FOR(double, z, -0.24, 0.24) bow_rod(b, c, STEEL, d3(-0.61, -5.625, AXIS + z - 0.06), d3(-0.61, -5.625, AXIS + z + 0.06), 0.022);
    shell_turned(craft_on(b, "smoke_door", BRASS), stand_move(f, d3(0., 0., 0.11)), THE(D2s, {{0.05, 0.}}, {{0.05, 0.02}}, {{0.025, 0.03}}, {{0.022, 0.09}}, {{0., 0.092}}), 16);
    FOR(double, a, 35., 80.) shell_block(craft_on(b, "smoke_door", METAL), stand_turn(stand_move(f, d3(0., 0., a > 60. ? 0.165 : 0.188)), 2, -a), d3(-0.012, -0.21, -0.008), d3(0.012, 0.03, 0.008), 0.005);
    // Chimney, dome, valves, a whistle.
    shell_turned(craft_on(b, c, STEEL), stand_at(d3(0., -4.75, AXIS)), THE(D2s, {{0.40, 0.60}}, {{0.36, 0.70}}, {{0.255, 0.80}}, {{0.215, 0.92}}, {{0.205, 1.05}}, {{0.225, 1.34}}), craft_sides(b, 36, 4));
    shell_hoop(craft_on(b, c, BRASS), stand_at(d3(0., -4.75, AXIS)), THE(D2s, {{0.223, 1.32}}, {{0.262, 1.35}}, {{0.268, 1.39}}, {{0.245, 1.44}}, {{0.205, 1.45}}, {{0.198, 1.42}}, {{0.19, 1.10}}), craft_sides(b, 36, 4));
    shell_turned(craft_on(b, c, TRIM), stand_at(d3(0., -4.75, AXIS)), THE(D2s, {{0.192, 1.15}}, {{0.192, 1.155}}, {{0., 1.156}}), 24);
    craft_point(b, "chimney", c, d3(0., -4.75, AXIS + 1.46), d3(0., 0., 0.));
    shell_turned(craft_on(b, c, BRASS), stand_at(d3(0., -1.55, AXIS)), THE(D2s, {{0.46, 0.66}}, {{0.42, 0.74}}, {{0.335, 0.83}}, {{0.30, 0.95}}, {{0.30, 1.12}}, {{0.285, 1.22}}, {{0.235, 1.31}}, {{0.14, 1.365}}, {{0., 1.38}}), craft_sides(b, 40, 4));
    shell_turned(craft_on(b, c, PAINT), stand_at(d3(0., -3.0, AXIS)), THE(D2s, {{0.34, 0.68}}, {{0.30, 0.76}}, {{0.27, 0.84}}, {{0.27, 1.00}}, {{0.24, 1.09}}, {{0.15, 1.13}}, {{0.12, 1.16}}, {{0., 1.17}}), craft_sides(b, 32, 4));
    FOR(double, x, -0.12, 0.12) shell_turned(craft_on(b, c, BRASS), stand_at(d3(x, 2.55, AXIS + 0.80)), THE(D2s, {{0.075, 0.}}, {{0.075, 0.05}}, {{0.05, 0.07}}, {{0.05, 0.22}}, {{0.065, 0.235}}, {{0.065, 0.26}}, {{0.03, 0.28}}, {{0.02, 0.34}}, {{0., 0.342}}), 16);
    shell_turned(craft_on(b, c, BRASS), stand_at(d3(0.30, 3.45, AXIS + 0.78)), THE(D2s, {{0.02, 0.}}, {{0.02, 0.14}}, {{0.05, 0.15}}, {{0.05, 0.165}}, {{0.02, 0.17}}, {{0.02, 0.20}}, {{0.045, 0.205}}, {{0.045, 0.33}}, {{0.03, 0.35}}, {{0., 0.355}}), 14);
    craft_point(b, "whistle", c, d3(0.30, 3.45, AXIS + 1.14), d3(0., 0., 0.));
    // The fire's box: square shouldered, down between the frames.
    D2s o = drawn_round(mem, THE(D3s, {{-0.88, 1.40, 0.}}, {{0.88, 1.40, 0.}}, {{0.90, AXIS + 0.84, 0.36}}, {{-0.90, AXIS + 0.84, 0.36}}), 8);
    shell_slab(craft_on(b, c, PAINT), (Stand){d3(0., 0., 0.), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)}, o, 1.30, 4.15, 0.03);
    FOR(double, y, 1.38, 2.75, 4.06) {
        D3s line = {0};
        EACH(D2, q, o) PUSH(mem, line, d3(q.c[0], y, q.c[1]));
        shell_swept(craft_on(b, c, BRASS), line, drawn_boxed(mem, -0.028, -0.010, 0.028, 0.010, 0.), d3(0., 1., 0.), true);
    }
    Craft *half = craft_half(b);
    for (int i = 0; i < 4; i++) shell_turned(craft_on(half, c, BRASS), stand_axle(d3(0.888, 1.75 + 0.62 * i, AXIS + 0.22)), THE(D2s, {{0.045, 0.}}, {{0.045, 0.012}}, {{0.028, 0.018}}, {{0., 0.019}}), 12);
    // A rail along the boiler on stalks, a pipe down to a feed cock, sand pipes.
    D3s rail = KEPT(mem, D3s, {{0.76, -5.52, AXIS + 0.36}}, {{0.84, -4.6, AXIS + 0.36}}, {{0.86, -1., AXIS + 0.36}}, {{0.90, 1.2, AXIS + 0.36}}, {{0.955, 1.9, AXIS + 0.36}}, {{0.955, 4.10, AXIS + 0.36}});
    bow_pipe(half, c, BRASS, rail, 0.018, true);
    FOR(double, y, -5.0, -3.4, -1.8, -0.2, 1.1) { double r = y < -4. ? 0.735 : 0.785; bow_rod(half, c, BRASS, d3(sqrt(r * r - 0.13) - 0.01, y, AXIS + 0.355), d3(0.845 + 0.005 * (y + 5.) * 0.8, y, AXIS + 0.36), 0.016); }
    bow_pipe(half, c, BRASS, THE(D3s, {{0.70, -2.1, AXIS + 0.12}}, {{0.83, -2.1, AXIS + 0.05}}, {{0.86, -2.08, AXIS - 0.18}}, {{0.80, -1.6, AXIS - 0.62}}, {{0.86, 0.6, AXIS - 0.66}}, {{0.95, 3.9, AXIS - 0.62}}), 0.030, true);
    shell_turned(craft_on(half, c, BRASS), stand_axle(d3(0.74, -2.1, AXIS + 0.11)), THE(D2s, {{0.09, 0.}}, {{0.09, 0.05}}, {{0.06, 0.07}}, {{0.05, 0.12}}, {{0., 0.13}}), 14);
    bow_pipe(half, c, STEEL, THE(D3s, {{0.24, -3.0, AXIS + 0.80}}, {{0.62, -2.9, AXIS + 0.62}}, {{0.86, -2.6, AXIS + 0.1}}, {{0.86, -2.0, 1.75}}, {{0.80, -1.75, 1.2}}, {{0.76, -1.62, 0.25}}), 0.020, true);
    bow_both(b, half);
}

static void frames(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    Craft *half = craft_half(b);
    // Two plates the length of it, lower between the wheels; a saddle under the smokebox.
    side(half, c, STEEL, drawn_round(mem, THE(D3s, {{-6.05, 1.02, 0.05}}, {{-5.35, 1.02, 0.1}}, {{-5.20, 1.18, 0.1}}, {{-2.75, 1.18, 0.1}}, {{-2.55, 0.80, 0.1}}, {{4.55, 0.80, 0.1}}, {{5.55, 1.05, 0.05}}, {{5.55, 1.45, 0.02}}, {{-6.05, 1.45, 0.02}}), 4), 0.555, 0.59, 0.004);
    bow_box(half, c, STEEL, d3(0., -5.35, 1.40), d3(0.50, -4.15, AXIS - 0.52), 0.05);
    // Footboards: high over the wheels, dropped before the cylinders.
    side(half, c, PAINT, THE(D2s, {{-6.08, 1.42}}, {{-5.62, 1.42}}, {{-5.05, BOARD}}, {{5.60, BOARD}}, {{5.60, BOARD + 0.03}}, {{-5.06, BOARD + 0.03}}, {{-5.64, 1.45}}, {{-6.08, 1.45}}), 0.56, 1.32, 0.);
    side(half, c, SECOND, THE(D2s, {{-6.08, 1.36}}, {{-5.60, 1.36}}, {{-5.02, BOARD - 0.06}}, {{5.60, BOARD - 0.06}}, {{5.60, BOARD + 0.034}}, {{-5.06, BOARD + 0.034}}, {{-5.64, 1.454}}, {{-6.08, 1.454}}), 1.305, 1.335, 0.);
    FOR(double, y, -4.9, -2.7, -0.5, 1.9, 4.2) bow_box(half, c, STEEL, d3(0.58, y - 0.02, BOARD - 0.12), d3(1.30, y + 0.02, BOARD), 0.004);
    // Splashers over the drivers.
    for (int i = 0; i < 3; i++) {
        D2s o = {0}, l = drawn_arc(mem, DRIVE[i], DRIVE_R, 1.01, 40.5, 139.5, 14);
        APPEND(mem, o, l);
        side(half, c, PAINT, o, 0.62, 0.90, 0.006);
        D3s rim = {0};
        EACH(D2, q, l) PUSH(mem, rim, d3(0.90, q.c[0], q.c[1]));
        bow_pipe(half, c, BRASS, rim, 0.014, false);
    }
    bow_both(b, half);
    // The beam in front with its buffers, lamps, steps.
    bow_box(b, c, SECOND, d3(-1.30, -6.10, 0.88), d3(1.30, -6.04, 1.40), 0.008);
    rail_buffers(b, c, -6.10, 1.06, -1.);
    FOR(D3, q, {{-0.92, -5.98, 1.45}}, {{0.92, -5.98, 1.45}}) {
        Stand f = {d3(q.c[0], q.c[1], q.c[2] + 0.16), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)};
        shell_turned(craft_on(b, c, BRASS), stand_at(q), THE(D2s, {{0.09, 0.}}, {{0.10, 0.02}}, {{0.085, 0.04}}, {{0.085, 0.27}}, {{0.10, 0.29}}, {{0.05, 0.34}}, {{0.05, 0.38}}, {{0.02, 0.40}}, {{0., 0.402}}), 18);
        shell_hoop(craft_on(b, c, BRASS), f, THE(D2s, {{0.085, 0.02}}, {{0.085, 0.13}}, {{0.078, 0.135}}, {{0.074, 0.13}}, {{0.070, 0.08}}), 20);
        shell_turned(craft_on(b, c, LAMP), f, THE(D2s, {{0.072, 0.10}}, {{0.055, 0.118}}, {{0., 0.125}}), 18);
    }
    FOR(double, s, -1., 1.) FOR(double, z, 0.55, 0.95) {
        bow_box(b, c, STEEL, d3(s > 0. ? 0.95 : -1.28, 4.78, z), d3(s > 0. ? 1.28 : -0.95, 5.04, z + 0.022), 0.004);
        bow_box(b, c, STEEL, d3(s > 0. ? 1.08 : -1.12, 5.02, 0.55), d3(s > 0. ? 1.12 : -1.08, 5.04, BOARD), 0.004);
    }
}

// ---- what turns and what pushes it
static void eye(Craft *b, const char *bone, D3 at, double r, double half, Stuff m) {
    shell_turned(craft_on(b, bone, m), stand_axle(at), THE(D2s, {{r * 0.9, -half}}, {{r, -half * 0.8}}, {{r, half * 0.8}}, {{r * 0.9, half}}), craft_sides(b, 20, 4));
    shell_turned(craft_on(b, bone, BRASS), stand_axle(at), THE(D2s, {{r * 0.62, -half - 0.005}}, {{r * 0.62, half + 0.005}}), craft_sides(b, 16, 4));
}
/// A bar with a hollow along both its faces.
static void bar(Craft *b, const char *bone, D3 from, D3 to, double h, double w) {
    shell_swept(craft_on(b, bone, METAL), THE(D3s, from, to), THE(D2s, {{-w, -h}}, {{w, -h}}, {{w, -h * 0.62}}, {{w * 0.45, -h * 0.50}}, {{w * 0.45, h * 0.50}}, {{w, h * 0.62}}, {{w, h}}, {{-w, h}}, {{-w, h * 0.62}}, {{-w * 0.45, h * 0.50}}, {{-w * 0.45, -h * 0.50}}, {{-w, -h * 0.62}}), d3(0., 0., 1.), false);
}
static void motion(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    RailWheel big = {DRIVE_R, RAIL_GAUGE, 16, 1.}, small = {0.45, RAIL_GAUGE, 10, 0.95};
    double turn[2] = {radians(205.), radians(295.)};
    for (int i = 0; i < 3; i++) {
        const char *w = craft_name(mem, "wheel_drive_%d", i + 1);
        D3 at = d3(0., DRIVE[i], DRIVE_R);
        craft_bone(b, w, c, at, d3(1., 0., 0.));
        double in = RAIL_GAUGE / 2. - 0.036;
        rail_wheel(b, w, stand_axle(d3(in, at.c[1], at.c[2])), big, SECOND, CRANK, turn[0]);
        rail_wheel(b, w, (Stand){d3(-in, at.c[1], at.c[2]), d3(0., 1., 0.), d3(0., 0., -1.), d3(-1., 0., 0.)}, big, SECOND, CRANK, -turn[1]);
        shell_rod(craft_on(b, w, STEEL), d3(-in, at.c[1], at.c[2]), d3(in, at.c[1], at.c[2]), 0.10, 18);
        FOR(double, x, -0.66, 0.66) shell_block(craft_on(b, c, STEEL), stand_at(d3(x * 0.80, at.c[1], at.c[2])), d3(-0.09, -0.17, -0.14), d3(0.09, 0.17, 0.20), 0.02);
        // Shoes that press on it from before.
        FOR(double, x, -0.765, 0.765) shell_slab(craft_on(b, c, STEEL), stand_axle(d3(x, at.c[1], at.c[2])), ({ D2s o = {0}; APPEND(mem, o, drawn_arc(mem, 0., 0., 0.935, 158., 188., 6)); APPEND(mem, o, drawn_arc(mem, 0., 0., 1.0, 188., 158., 6)); o; }), -0.045, 0.045, 0.006);
    }
    craft_bone(b, "bogie_front", c, d3(0., -4.05, 0.60), d3(0., 0., 1.));
    FOR(double, y, -5.05, -3.05) rail_pair(b, craft_name(mem, "wheel_front_%d", y < -4. ? 1 : 2), "bogie_front", d3(0., y, 0.45), small, SECOND);
    FOR(double, x, -0.50, 0.50) {
        side(b, "bogie_front", STEEL, drawn_round(mem, THE(D3s, {{-5.38, 0.36, 0.05}}, {{-4.6, 0.30, 0.1}}, {{-3.5, 0.30, 0.1}}, {{-2.72, 0.36, 0.05}}, {{-2.72, 0.62, 0.05}}, {{-3.6, 0.72, 0.2}}, {{-4.5, 0.72, 0.2}}, {{-5.38, 0.62, 0.05}}), 4), x - 0.016, x + 0.016, 0.003);
        FOR(double, y, -5.05, -3.05) shell_block(craft_on(b, "bogie_front", STEEL), stand_at(d3(x, y, 0.45)), d3(-0.06, -0.12, -0.11), d3(0.06, 0.12, 0.13), 0.015);
    }
    bow_box(b, "bogie_front", STEEL, d3(-0.50, -4.30, 0.40), d3(0.50, -3.80, 0.62), 0.02);
    shell_turned(craft_on(b, "bogie_front", STEEL), stand_at(d3(0., -4.05, 0.)), THE(D2s, {{0.16, 0.60}}, {{0.16, 0.95}}, {{0.13, 0.97}}), 18);
    for (int k = 0; k < 2; k++) {
        double s = k ? -1. : 1., a = SPOT(turn, k);
        const char *n = k ? "r" : "l";
        D3 off = d3(0., CRANK * cos(a), CRANK * sin(a));
        // The rod that couples the wheels: it stays level and goes round with their pins.
        const char *cr = craft_name(mem, "coupling_rod_%s", n), *mr = craft_name(mem, "main_rod_%s", n), *ch = craft_name(mem, "crosshead_%s", n), *er = craft_name(mem, "valve_rod_%s", n), *ln = craft_name(mem, "valve_link_%s", n), *vs = craft_name(mem, "valve_%s", n);
        double x = s * 0.905;
        craft_bone(b, cr, c, dadd(d3(x, DRIVE[1], DRIVE_R), off), d3(1., 0., 0.));
        for (int i = 0; i < 2; i++) bar(b, cr, dadd(d3(x, DRIVE[i], DRIVE_R), off), dadd(d3(x, DRIVE[i + 1], DRIVE_R), off), 0.062, 0.024);
        for (int i = 0; i < 3; i++) eye(b, cr, dadd(d3(x, DRIVE[i], DRIVE_R), off), 0.115, 0.036, METAL);
        // The rod that drives them, from the crosshead.
        x = s * 0.985;
        D3 pin = dadd(d3(x, DRIVE[1], DRIVE_R), off);
        double run = sqrt(ROD * ROD - power(pin.c[2] - LEVEL, 2));
        D3 head = d3(x, pin.c[1] - run, LEVEL);
        craft_bone(b, mr, c, pin, d3(1., 0., 0.));
        bar(b, mr, pin, head, 0.075, 0.026);
        eye(b, mr, pin, 0.135, 0.036, METAL);
        eye(b, mr, head, 0.085, 0.036, METAL);
        craft_bone(b, ch, c, head, d3(1., 0., 0.));
        double out = s * REACH;
        bow_box(b, ch, METAL, d3(least(x + s * 0.045, out + s * 0.09), head.c[1] - 0.20, LEVEL - 0.12), d3(most(x + s * 0.045, out + s * 0.09), head.c[1] + 0.14, LEVEL + 0.12), 0.012);
        FOR(double, z, -0.135, 0.135) bow_box(b, ch, BRASS, d3(out - 0.075, head.c[1] - 0.18, LEVEL + z - 0.02), d3(out + 0.075, head.c[1] + 0.12, LEVEL + z + 0.02), 0.004);
        shell_rod(craft_on(b, ch, STEEL), d3(least(x - s * 0.04, out + s * 0.10), head.c[1], LEVEL), d3(most(x - s * 0.04, out + s * 0.10), head.c[1], LEVEL), 0.045, 14);
        shell_rod(craft_on(b, ch, METAL), d3(out, head.c[1] - 0.18, LEVEL), d3(out, head.c[1] - 1.75, LEVEL), 0.036, 14);
        // Bars it slides between, the cylinder, the chest over it with its valve.
        FOR(double, z, -0.18, 0.18) bow_box(b, c, METAL, d3(out - 0.055, -3.42, LEVEL + z - 0.025), d3(out + 0.055, -0.98, LEVEL + z + 0.025), 0.006);
        side(b, c, STEEL, drawn_round(mem, THE(D3s, {{-1.02, LEVEL - 0.24, 0.02}}, {{-0.94, LEVEL - 0.24, 0.02}}, {{-0.94, BOARD, 0.}}, {{-1.02, BOARD, 0.}}), 2), least(s * 0.59, s * 1.18), most(s * 0.59, s * 1.18), 0.);
        turned(b, c, PAINT, out, LEVEL, THE(D2s, {{0.27, -4.58}}, {{0.31, -4.56}}, {{0.315, -4.50}}, {{0.315, -3.56}}, {{0.31, -3.50}}, {{0.27, -3.48}}), 36);
        FOR(D2, q, {{-4.66, -4.56}}, {{-3.50, -3.40}}) turned(b, c, METAL, out, LEVEL, q.c[0] < -4. ? THE(D2s, {{0.10, -4.70}}, {{0.20, -4.665}}, {{0.285, -4.62}}, {{0.33, -4.60}}, {{0.33, -4.555}}) : THE(D2s, {{0.33, -3.505}}, {{0.33, -3.46}}, {{0.25, -3.45}}, {{0.12, -3.42}}, {{0.08, -3.34}}), 36);
        for (int i = 0; i < 12; i++) { double t = TAU * i / 12.; shell_stud(craft_on(b, c, STEEL), d3(out + 0.302 * cos(t), -4.605, LEVEL + 0.302 * sin(t)), d3(0., -1., 0.), 0.014, 6); }
        turned(b, c, PAINT, s * 0.98, LEVEL + 0.44, THE(D2s, {{0.13, -4.66}}, {{0.16, -4.64}}, {{0.16, -3.42}}, {{0.13, -3.40}}), 28);
        bow_box(b, c, PAINT, d3(least(s * 0.50, s * 1.12), -4.42, LEVEL + 0.10), d3(most(s * 0.50, s * 1.12), -3.64, LEVEL + 0.52), 0.04);
        FOR(double, y, -4.45, -3.60) bow_rod(b, c, BRASS, d3(out, y, LEVEL - 0.30), d3(out, y, LEVEL - 0.42), 0.020);
        // Valve gear: a crank set back from the pin, a rod to a link that rocks, a spindle pushed by it.
        double small_r = 0.16, ta = a + PI / 2.;
        x = s * 1.075;
        D3 lead = d3(x, DRIVE[1] + small_r * cos(ta), DRIVE_R + small_r * sin(ta)), foot = d3(x, -0.72, 1.00), pivot = d3(x, -0.72, 1.46);
        const char *w = "wheel_drive_2";
        shell_swept(craft_on(b, w, METAL), THE(D3s, dadd(d3(x - s * 0.04, DRIVE[1], DRIVE_R), off), d3(x - s * 0.04, lead.c[1], lead.c[2])), drawn_boxed(mem, -0.018, -0.045, 0.018, 0.045, 0.01), d3(0., 0.2, 1.), false);
        craft_bone(b, er, c, lead, d3(1., 0., 0.));
        bar(b, er, lead, foot, 0.038, 0.014);
        eye(b, er, lead, 0.065, 0.024, METAL);
        eye(b, er, foot, 0.045, 0.024, METAL);
        craft_bone(b, ln, c, pivot, d3(1., 0., 0.));
        side(b, ln, METAL, ({ D2s o = {0}; APPEND(mem, o, drawn_arc(mem, -2.22, 1.46, 1.55, -9., 9., 8)); APPEND(mem, o, drawn_arc(mem, -2.22, 1.46, 1.45, 9., -9., 8)); o; }), least(x - s * 0.055, x - s * 0.02), most(x - s * 0.055, x - s * 0.02), 0.004);
        bow_box(b, ln, METAL, d3(least(x - s * 0.055, x + s * 0.0), -0.75, 0.97), d3(most(x - s * 0.055, x + s * 0.0), -0.66, 1.26), 0.008);
        bow_rod(b, c, STEEL, d3(least(s * 0.60, s * 1.14), pivot.c[1], pivot.c[2]), d3(most(s * 0.60, s * 1.14), pivot.c[1], pivot.c[2]), 0.035);
        craft_bone(b, vs, c, d3(s * 0.98, -3.0, LEVEL + 0.44), d3(1., 0., 0.));
        bow_rod(b, vs, METAL, d3(s * 0.98, -3.75, LEVEL + 0.44), d3(s * 0.98, -2.30, LEVEL + 0.44), 0.024);
        bar(b, vs, d3(s * 0.98, -2.32, LEVEL + 0.44), d3(s * 0.98, -0.86, LEVEL + 0.47), 0.032, 0.014);
        eye(b, vs, d3(s * 0.98, -2.30, LEVEL + 0.44), 0.05, 0.026, METAL);
        bow_box(b, c, STEEL, d3(least(s * 0.92, s * 1.04), -2.72, LEVEL + 0.33), d3(most(s * 0.92, s * 1.04), -2.62, BOARD), 0.01);
    }
}

static D2s arch(Mem *mem, double w, double rise, double thick, double z) {
    D2s o = {0};
    for (int i = 0; i <= 14; i++) { double t = i / 7. - 1.; PUSH(mem, o, d2(-w * t, z + rise * (1. - t * t))); }
    for (int i = 0; i <= 14; i++) { double t = 1. - i / 7.; PUSH(mem, o, d2(-w * t, z + rise * (1. - t * t) - thick)); }
    return o;
}
static void cab(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    double y0 = 3.95, y1 = 5.62, eave = 3.62;
    Craft *half = craft_half(b);
    Stand f = stand_axle(d3(1.30, 0., 0.));
    D2s wall = drawn_round(mem, THE(D3s, {{y0, BOARD, 0.}}, {{y1 - 0.32, BOARD, 0.02}}, {{y1 - 0.32, 2.42, 0.18}}, {{y1 - 0.02, 2.62, 0.18}}, {{y1 - 0.02, eave, 0.}}, {{y0, eave, 0.}}), 5), pane = drawn_boxed(mem, y0 + 0.30, 2.62, y0 + 0.98, 3.34, 0.07);
    shell_plate(craft_on(half, c, PAINT), stand_move(f, d3(0., 0., 0.015)), wall, THE(Outlines, pane), 0.03, 0.004);
    D3s rim = {0};
    EACH(D2, q, pane) PUSH(mem, rim, d3(1.318, q.c[0], q.c[1]));
    shell_swept(craft_on(half, c, BRASS), rim, drawn_boxed(mem, -0.016, -0.010, 0.016, 0.010, 0.), d3(1., 0., 0.), true);
    // A ledge to lean on, a rail at the way in.
    bow_box(half, c, WOOD, d3(1.27, y0 + 0.26, 2.585), d3(1.39, y0 + 1.02, 2.62), 0.01);
    bow_pipe(half, c, BRASS, THE(D3s, {{1.33, y1 - 0.30, 1.78}}, {{1.38, y1 - 0.27, 1.84}}, {{1.38, y1 - 0.27, 2.30}}, {{1.33, y1 - 0.29, 2.38}}), 0.016, true);
    bow_box(half, c, PAINT, d3(0.92, y1 - 0.06, BOARD), d3(1.31, y1 - 0.03, 2.30), 0.006);
    bow_box(half, c, WOOD, d3(0.88, y0 + 0.60, 2.16), d3(1.26, y0 + 1.05, 2.21), 0.012);
    bow_box(half, c, WOOD, d3(1.0, y0 + 0.75, BOARD), d3(1.20, y0 + 0.90, 2.17), 0.01);
    craft_point(half, "seat_l", c, d3(1.06, y0 + 0.82, 2.22), d3(0., 0., 0.));
    // The plate in front with a round window each side of the boiler.
    bow_both(b, half);
    Stand g = {d3(0., y0 + 0.018, 0.), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)};
    D2s face = {0};
    APPEND(mem, face, THE(D2s, {{-1.29, BOARD}}, {{1.29, BOARD}}, {{1.29, eave}}));
    for (int i = 1; i < 14; i++) { double t = 1. - i / 7.; PUSH(mem, face, d2(1.29 * t, eave + 0.30 * (1. - t * t))); }
    PUSH(mem, face, d2(-1.29, eave));
    D2s e0 = drawn_disc(mem, 0.66, 3.52, 0.17, 24), e1 = drawn_disc(mem, -0.66, 3.52, 0.17, 24);
    shell_plate(craft_on(b, c, PAINT), stand_move(g, d3(0., 0., 0.018)), face, THE(Outlines, e0, e1), 0.03, 0.004);
    FOR(double, x, -0.66, 0.66) {
        shell_hoop(craft_on(b, c, BRASS), stand_move(g, d3(x, 3.52, 0.018)), THE(D2s, {{0.195, 0.}}, {{0.195, 0.010}}, {{0.165, 0.014}}, {{0.160, -0.02}}), 28);
        shell_turned(craft_on(b, c, GLASS), stand_move(g, d3(x, 3.52, 0.)), THE(D2s, {{0.166, 0.}}, {{0.166, 0.004}}, {{0., 0.0045}}), 24);
    }
    // Roof, with a lid to let the heat out.
    shell_slab(craft_on(b, c, STEEL), (Stand){d3(0., 0., 0.), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)}, arch(mem, 1.42, 0.33, 0.035, eave), y0 - 0.10, y1 + 0.35, 0.);
    bow_box(b, c, STEEL, d3(-0.40, y0 + 0.35, eave + 0.30), d3(0.40, y0 + 1.0, eave + 0.36), 0.012);
    FOR(double, y, y0 + 0.05, y1 + 0.18) shell_slab(craft_on(b, c, STEEL), (Stand){d3(0., 0., 0.), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)}, arch(mem, 1.40, 0.33, 0.05, eave + 0.024), y - 0.02, y + 0.02, 0.);
    bow_box(b, c, DECK, d3(-1.28, y0 + 0.02, BOARD - 0.02), d3(1.28, y1, BOARD + 0.05), 0.006);
    // The back of the fire's box: its door on a hinge, gauges, glasses, handles, pipes.
    double y = 4.15;
    Stand h = {d3(0., y, 0.), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)};
    shell_slab(craft_on(b, c, STEEL), h, drawn_round(mem, THE(D3s, {{-0.80, 1.72, 0.03}}, {{0.80, 1.72, 0.03}}, {{0.82, AXIS + 0.74, 0.32}}, {{-0.82, AXIS + 0.74, 0.32}}), 6), -0.01, 0.05, 0.02);
    craft_bone(b, "fire_door", c, d3(0.24, y + 0.06, 2.12), d3(0., 0., 1.));
    shell_turned(craft_on(b, c, GLOW), stand_move(h, d3(0., 2.12, 0.05)), THE(D2s, {{0.19, 0.}}, {{0.19, 0.004}}, {{0., 0.005}}), 24);
    shell_hoop(craft_on(b, c, STEEL), stand_move(h, d3(0., 2.12, 0.05)), THE(D2s, {{0.25, 0.}}, {{0.25, 0.02}}, {{0.20, 0.03}}, {{0.19, 0.}}), 28);
    shell_turned(craft_on(b, "fire_door", STEEL), stand_move(h, d3(0., 2.12, 0.075)), THE(D2s, {{0.225, 0.}}, {{0.225, 0.02}}, {{0.15, 0.035}}, {{0., 0.045}}), 28);
    shell_block(craft_on(b, "fire_door", METAL), stand_move(h, d3(0.14, 2.12, 0.12)), d3(-0.012, -0.10, -0.012), d3(0.012, 0.05, 0.012), 0.004);
    craft_point(b, "fire", c, d3(0., y + 0.06, 2.12), d3(-90., 0., 0.));
    FOR(D3, q, {{0., 3.22, 0.085}}, {{0.28, 3.14, 0.065}}, {{-0.28, 3.14, 0.065}}) {
        Stand t = stand_move(h, d3(q.c[0], q.c[1], 0.09));
        shell_turned(craft_on(b, c, BRASS), t, THE(D2s, {{q.c[2] + 0.004, -0.045}}, {{q.c[2] + 0.014, -0.01}}, {{q.c[2] + 0.014, 0.004}}, {{q.c[2] + 0.002, 0.008}}), 24);
        gear_dial(b, c, stand_move(t, d3(0., 0., 0.006)), q.c[2], 0.6);
    }
    FOR(double, x, -0.30, 0.30) {
        bow_rod(b, c, GLASS, d3(x, y + 0.12, 2.62), d3(x, y + 0.12, 2.90), 0.013);
        FOR(double, z, 2.60, 2.90) { bow_box(b, c, BRASS, d3(x - 0.022, y + 0.04, z), d3(x + 0.022, y + 0.145, z + 0.035), 0.006); bow_rod(b, c, BRASS, d3(x, y + 0.14, z + 0.017), d3(x, y + 0.20, z + 0.017), 0.010); }
    }
    craft_bone(b, "throttle", c, d3(0., y + 0.10, 2.86), d3(0., 1., 0.));
    shell_turned(craft_on(b, "throttle", BRASS), stand_move(h, d3(0., 2.86, 0.05)), THE(D2s, {{0.05, 0.}}, {{0.05, 0.05}}, {{0.03, 0.07}}, {{0., 0.072}}), 16);
    shell_block(craft_on(b, "throttle", METAL), stand_turn(stand_move(h, d3(0., 2.86, 0.11)), 2, 18.), d3(-0.30, -0.014, -0.010), d3(0.04, 0.014, 0.010), 0.005);
    shell_rod(craft_on(b, "throttle", RUBBER), stand_of(stand_turn(stand_move(h, d3(0., 2.86, 0.11)), 2, 18.), d3(-0.29, 0., -0.01)), stand_of(stand_turn(stand_move(h, d3(0., 2.86, 0.11)), 2, 18.), d3(-0.29, 0., 0.09)), 0.016, 10);
    craft_bone(b, "reverser", c, d3(0.72, y + 0.42, BOARD + 0.06), d3(1., 0., 0.));
    bow_box(b, "reverser", METAL, d3(0.705, y + 0.40, BOARD + 0.04), d3(0.735, y + 0.44, 2.72), 0.008);
    shell_rod(craft_on(b, "reverser", RUBBER), d3(0.72, y + 0.42, 2.70), d3(0.72, y + 0.42, 2.84), 0.018, 10);
    side(b, c, STEEL, drawn_arc(mem, y + 0.42, BOARD + 0.06, 0.52, 55., 125., 10), 0.745, 0.765, 0.);
    FOR(double, x, -0.55, -0.42, 0.45, 0.58) {
        bow_pipe(b, c, BRASS, THE(D3s, {{x, y + 0.04, 3.05}}, {{x, y + 0.13, 3.02}}, {{x * 1.06, y + 0.13, 2.4}}, {{x * 1.12, y + 0.08, 1.75}}), 0.014, true);
        shell_hoop(craft_on(b, c, SECOND), stand_along(d3(x * 1.04, y + 0.18, 2.66), d3(0., 1., 0.), d3(1., 0., 0.)), THE(D2s, {{0.045, -0.006}}, {{0.052, 0.}}, {{0.045, 0.006}}, {{0.038, 0.}}, {{0.045, -0.006}}), 16);
        shell_rod(craft_on(b, c, BRASS), d3(x * 1.04, y + 0.12, 2.66), d3(x * 1.04, y + 0.185, 2.66), 0.009, 8);
    }
}

// ---- the tender
static void tender(Craft *b) {
    Mem *mem = b->mem;
    const char *t = "tender";
    double y0 = 6.05, y1 = 11.55, w = 1.30, r = 0.60, deck = 1.42, top = 2.92;
    craft_bone(b, t, "chassis", d3(0., 5.72, 1.05), d3(0., 0., 1.));
    // The bar that pulls it, a plate over the gap.
    bow_box(b, t, STEEL, d3(-0.07, 5.40, 0.98), d3(0.07, y0 + 0.1, 1.10), 0.02);
    bow_box(b, t, STEEL, d3(-0.85, 5.58, BOARD + 0.052), d3(0.85, y0 + 0.15, BOARD + 0.068), 0.004);
    Reals axle = KEPT(mem, Reals, 7.10, 8.95, 10.80);
    for (size_t i = 0; i < axle.n; i++) rail_pair(b, craft_name(mem, "wheel_tender_%zu", i + 1), t, d3(0., AT(axle, i), r), (RailWheel){r, RAIL_GAUGE, 12, 1.}, SECOND);
    Craft *half = craft_half(b);
    D2s low = {0};
    PUSH(mem, low, d2(y0, deck));
    PUSH(mem, low, d2(y0, 0.80));
    for (size_t i = 0; i < axle.n; i++) {
        double y = AT(axle, i);
        FOR(D2, q, {{-0.62, 0.80}}, {{-0.34, 0.46}}, {{-0.17, 0.46}}, {{-0.17, 0.80}}, {{0.17, 0.80}}, {{0.17, 0.46}}, {{0.34, 0.46}}, {{0.62, 0.80}}) PUSH(mem, low, d2(y + q.c[0], q.c[1]));
    }
    PUSH(mem, low, d2(y1, 0.80));
    PUSH(mem, low, d2(y1, deck));
    side(half, t, PAINT, low, 1.02, 1.05, 0.);
    EACH(double, y, axle) { rail_box(half, t, d3(1.04, y, r)); }
    bow_box(half, t, STEEL, d3(0., y0, deck - 0.06), d3(w, y1, deck), 0.01);
    bow_box(half, t, SECOND, d3(w - 0.02, y0, deck - 0.09), d3(w + 0.012, y1, deck + 0.004), 0.004);
    // The tank's side, its flare, rivets, lines round a panel.
    D2s wall = drawn_round(mem, THE(D3s, {{w - 0.05, deck, 0.}}, {{w - 0.02, deck, 0.}}, {{w - 0.02, top - 0.22, 0.25}}, {{w + 0.13, top, 0.}}, {{w + 0.10, top + 0.012, 0.}}, {{w - 0.05, top - 0.20, 0.25}}), 5);
    shell_slab(craft_on(half, t, PAINT), (Stand){d3(0., 0., 0.), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)}, ({ D2s o = {0}; EACH(D2, q, wall) PUSH(mem, o, d2(-q.c[0], q.c[1])); o; }), y0 + 0.02, y1 - 0.02, 0.);
    FOR(double, z, deck + 0.05, top - 0.42) for (int i = 0; i < 44; i++) shell_stud(craft_on(half, t, PAINT), d3(w - 0.021, mix(y0 + 0.08, y1 - 0.08, i / 43.), z), d3(1., 0., 0.), 0.010, 8);
    D3s line = {0};
    D2s frame = drawn_boxed(mem, y0 + 0.28, deck + 0.16, y1 - 0.28, top - 0.52, 0.12);
    EACH(D2, q, frame) PUSH(mem, line, d3(w - 0.019, q.c[0], q.c[1]));
    shell_swept(craft_on(half, t, BRASS), line, drawn_boxed(mem, -0.011, -0.003, 0.011, 0.003, 0.), d3(1., 0., 0.), true);
    FOR(double, z, 0.50, 0.95) bow_box(half, t, STEEL, d3(1.06, y0 + 0.02, z), d3(1.30, y0 + 0.28, z + 0.022), 0.004);
    bow_box(half, t, STEEL, d3(1.16, y0 + 0.02, 0.50), d3(1.20, y0 + 0.04, deck), 0.004);
    bow_pipe(half, t, BRASS, THE(D3s, {{w - 0.02, y0 + 0.03, 1.55}}, {{w + 0.04, y0 - 0.01, 1.62}}, {{w + 0.04, y0 - 0.01, 2.35}}, {{w - 0.02, y0 + 0.03, 2.42}}), 0.016, true);
    bow_both(b, half);
    // Its ends, the tank's roof behind, a slope for the coal, a wall before it with a gate.
    bow_box(b, t, PAINT, d3(-w + 0.03, y1 - 0.05, deck), d3(w - 0.03, y1 - 0.02, top - 0.02), 0.004);
    bow_box(b, t, PAINT, d3(-w + 0.03, 9.55, deck), d3(w - 0.03, y1 - 0.03, 2.55), 0.01);
    bow_box(b, t, PAINT, d3(-w + 0.03, 9.50, 2.40), d3(w - 0.03, 9.55, top + 0.06), 0.008);
    FOR(double, s, -1., 1.) bow_box(b, t, PAINT, d3(s > 0. ? 0.42 : -w + 0.03, y0 + 0.06, deck), d3(s > 0. ? w - 0.03 : -0.42, y0 + 0.10, top - 0.10), 0.006);
    for (int i = 0; i < 5; i++) bow_box(b, t, WOOD, d3(-0.46, y0 + 0.11, deck + 0.02 + 0.21 * i), d3(0.46, y0 + 0.15, deck + 0.215 + 0.21 * i), 0.008);
    rail_heap(b, t, COAL, d3(-w + 0.04, y0 + 0.17, deck + 0.02), d3(w - 0.04, 9.49, 2.52), 0.62, 0.13, 7);
    shell_turned(craft_on(b, t, STEEL), stand_at(d3(0., 10.45, 2.54)), THE(D2s, {{0.30, 0.}}, {{0.30, 0.14}}, {{0.33, 0.15}}, {{0.33, 0.18}}, {{0.20, 0.205}}, {{0., 0.21}}), 28);
    bow_box(b, t, STEEL, d3(-0.02, 10.10, 2.70), d3(0.02, 10.80, 2.735), 0.006);
    FOR(double, x, -0.95, 0.95) shell_turned(craft_on(b, t, STEEL), stand_at(d3(x, 9.95, 2.54)), THE(D2s, {{0.05, 0.}}, {{0.05, 0.25}}, {{0.075, 0.27}}, {{0.04, 0.32}}, {{0., 0.325}}), 14);
    // Behind: a beam, buffers, a lamp, a ladder.
    bow_box(b, t, SECOND, d3(-w, y1 - 0.01, 0.86), d3(w, y1 + 0.05, deck), 0.008);
    rail_buffers(b, t, y1 + 0.05, 1.06, 1.);
    FOR(double, x, -0.22, 0.22) bow_pipe(b, t, STEEL, THE(D3s, {{0.62 + x, y1, deck + 0.05}}, {{0.62 + x, y1 + 0.10, deck + 0.12}}, {{0.62 + x, y1 + 0.10, top - 0.05}}, {{0.62 + x, y1 - 0.02, top + 0.10}}, {{0.62 + x, y1 - 0.20, top - 0.02}}), 0.016, true);
    for (int i = 0; i < 5; i++) bow_rod(b, t, STEEL, d3(0.40, y1 + 0.10, deck + 0.24 + 0.27 * i), d3(0.84, y1 + 0.10, deck + 0.24 + 0.27 * i), 0.013);
    shell_turned(craft_on(b, t, BRASS), stand_at(d3(-0.75, y1 + 0.06, deck)), THE(D2s, {{0.09, 0.}}, {{0.085, 0.04}}, {{0.085, 0.27}}, {{0.10, 0.29}}, {{0.05, 0.34}}, {{0., 0.36}}), 18);
    shell_turned(craft_on(b, t, RED), stand_along(d3(-0.75, y1 + 0.13, deck + 0.16), d3(0., 1., 0.), d3(1., 0., 0.)), THE(D2s, {{0.065, 0.}}, {{0.065, 0.02}}, {{0.04, 0.035}}, {{0., 0.04}}), 18);
}

void steam_engine(Craft *b) {
    craft_bone(b, "chassis", "root", d3(0., 0., 1.20), d3(0., 0., 1.));
    boiler(b);
    frames(b);
    motion(b);
    cab(b);
    tender(b);
}
