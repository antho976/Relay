// A digger: two tracks under a house that turns, a cab at its left, an arm of three pieces that rams push about, a bucket with teeth.
// All of the arm turns about x; what the rams do is worked out in roll_moves.c from where their bones are.
#include "vehicle/roll.h"

static const double FLOOR = 1.06;
static void side(Craft *b, const char *bone, Stuff m, D2s o, double x0, double x1, double cut) { shell_slab(craft_on(b, bone, m), stand_axle(d3(0., 0., 0.)), o, x0, x1, cut); }

static void tracks(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    Craft *half = craft_half(b);
    double x = 1.10, pin = 0.066, r = 12. * 0.19 / TAU, z = pin + r;
    D3s discs = KEPT(mem, D3s, {{-1.70, z, r}}, {{1.70, z, r}}, {{0.62, 2. * r + pin - 0.092, 0.092}}, {{-0.62, 2. * r + pin - 0.092, 0.092}});
    Tracks t = track_new(mem, &discs, 0, 0.19, 0.60, x, LINK_PLATE, c);
    track_lay(half, &t);
    double front = AT(discs, 0).c[0], phase = 0.;
    for (size_t i = 0; i < t.n; i++) { D2 p = bow_at(&t.way, t.pitch * (double)i); double y = p.c[0] - 1.70, h = p.c[1] - z; if (y > 0.2 && fabs(h) < 0.14) phase = atan2(h, y); }
    D3 at = d3(x, 1.70, z);
    craft_bone(half, "wheel_drive_l", c, at, d3(1., 0., 0.));
    track_sprocket(half, "wheel_drive_l", at, r, 12, 0.026, phase);
    at = d3(x, front, z);
    craft_bone(half, "wheel_idler_l", c, at, d3(1., 0., 0.));
    double run = r - 0.043;
    shell_turned(craft_on(half, "wheel_idler_l", STEEL), stand_axle(at), THE(D2s, {{0.10, -0.12}}, {{run - 0.05, -0.115}}, {{run, -0.112}}, {{run, -0.050}}, {{run + 0.025, -0.045}}, {{run + 0.025, 0.045}}, {{run, 0.050}}, {{run, 0.112}}, {{run - 0.05, 0.115}},
        {{run - 0.09, 0.06}}, {{0.12, 0.06}}, {{0.10, 0.12}}, {{0., 0.125}}), craft_sides(b, 36, 4));
    // Rollers under the frame and two over it.
    for (size_t i = 0; i < 8; i++) {
        double y = mix(-1.18, 1.18, (double)i / 7.), q = 0.085;
        const char *w = craft_name(mem, "wheel_%zu_l", i + 1);
        D3 o = d3(x, y, pin + 0.043 + q);
        craft_bone(half, w, c, o, d3(1., 0., 0.));
        shell_turned(craft_on(half, w, STEEL), stand_axle(o), THE(D2s, {{0.05, -0.15}}, {{q + 0.02, -0.135}}, {{q + 0.02, -0.112}}, {{q, -0.108}}, {{q, -0.05}}, {{q - 0.02, -0.04}}, {{q - 0.02, 0.04}}, {{q, 0.05}}, {{q, 0.108}}, {{q + 0.02, 0.112}}, {{q + 0.02, 0.135}}, {{0.05, 0.15}}), 20);
    }
    FOR(double, y, 0.62, -0.62) {
        const char *w = craft_name(mem, "wheel_top_%d_l", y > 0. ? 1 : 2);
        D3 o = d3(x, y, 2. * r + pin - 0.092 - 0.020);
        craft_bone(half, w, c, o, d3(1., 0., 0.));
        shell_turned(craft_on(half, w, STEEL), stand_axle(o), THE(D2s, {{0.04, -0.12}}, {{0.07, -0.115}}, {{0.07, 0.115}}, {{0.04, 0.12}}), 18);
    }
    // The frame between them, a guard over the idler's yoke, the motor in the sprocket.
    side(half, c, PAINT, drawn_round(mem, THE(D3s, {{-1.34, 0.24, 0.05}}, {{1.28, 0.24, 0.05}}, {{1.36, 0.40, 0.05}}, {{1.28, 0.585, 0.05}}, {{-1.10, 0.585, 0.05}}, {{-1.40, 0.50, 0.05}}), 3), x - 0.17, x + 0.17, 0.02);
    FOR(double, s, -0.155, 0.155) side(half, c, PAINT, drawn_round(mem, THE(D3s, {{front - 0.05, z - 0.07, 0.05}}, {{-1.30, z - 0.10, 0.02}}, {{-1.30, z + 0.10, 0.02}}, {{front - 0.05, z + 0.07, 0.05}}), 3), x + s - 0.018, x + s + 0.018, 0.004);
    side(half, c, STEEL, drawn_boxed(mem, -1.36, 0.27, 1.20, 0.33, 0.02), x + 0.165, x + 0.19, 0.004);
    shell_turned(craft_on(half, c, PAINT), stand_axle(d3(x, 1.70, z)), THE(D2s, {{0.17, 0.08}}, {{0.20, 0.10}}, {{0.20, 0.20}}, {{0.16, 0.225}}, {{0., 0.23}}), 24);
    for (int i = 0; i < 6; i++) { double a = TAU * i / 6.; shell_stud(craft_on(half, c, STEEL), d3(x + 0.215, 1.70 + 0.17 * cos(a), z + 0.17 * sin(a)), d3(1., 0., 0.), 0.014, 6); }
    side(half, c, PAINT, drawn_round(mem, THE(D3s, {{1.25, 0.30, 0.03}}, {{1.72, 0.32, 0.12}}, {{1.72, 0.54, 0.12}}, {{1.25, 0.55, 0.03}}), 4), x + 0.10, x + 0.165, 0.01);
    // Legs of the frame between.
    FOR(double, y, -0.62, 0.62) shell_loft(craft_on(half, c, PAINT), THE(Rings, KEPT(mem, D3s, {{0., y * 0.35 - 0.30, 0.42}}, {{0., y * 0.35 + 0.30, 0.42}}, {{0., y * 0.35 + 0.30, 0.86}}, {{0., y * 0.35 - 0.30, 0.86}}),
        KEPT(mem, D3s, {{0.55, y * 0.7 - 0.24, 0.42}}, {{0.55, y * 0.7 + 0.24, 0.42}}, {{0.55, y * 0.7 + 0.24, 0.84}}, {{0.55, y * 0.7 - 0.24, 0.84}}), KEPT(mem, D3s, {{0.98, y - 0.20, 0.30}}, {{0.98, y + 0.20, 0.30}}, {{0.98, y + 0.20, 0.56}}, {{0.98, y - 0.20, 0.56}})), true, true, true);
    bow_both(b, half);
    shell_turned(craft_on(b, c, PAINT), stand_at(d3(0., 0., 0.)), THE(D2s, {{0.50, 0.36}}, {{0.62, 0.40}}, {{0.62, 0.86}}, {{0.58, 0.90}}), craft_sides(b, 36, 4));
    shell_turned(craft_on(b, c, STEEL), stand_at(d3(0., 0., 0.)), THE(D2s, {{0.54, 0.88}}, {{0.62, 0.90}}, {{0.62, 0.945}}, {{0.56, 0.95}}), craft_sides(b, 48, 4));
    // Steps on the left frame.
    bow_box(b, c, STEEL, d3(x + 0.18, -0.55, 0.44), d3(x + 0.30, -0.15, 0.47), 0.006);
}

/// Slits in a door, dark behind.
static void slits(Craft *b, const char *bone, Stand f, double w, double h, size_t n) {
    shell_block(craft_on(b, bone, TRIM), f, d3(-w, -h, -0.006), d3(w, h, 0.003), 0.);
    for (size_t i = 0; i < n; i++) shell_block(craft_on(b, bone, PAINT), stand_turn(stand_move(f, d3(0., mix(-h, h, ((double)i + 0.5) / (double)n), 0.008)), 0, 28.), d3(-w, -h / (double)n * 0.80, -0.003), d3(w, h / (double)n * 0.80, 0.003), 0.);
}

static void house(Craft *b) {
    Mem *mem = b->mem;
    const char *h = "house";
    craft_bone(b, h, "chassis", d3(0., 0., 0.95), d3(0., 0., 1.));
    shell_turned(craft_on(b, h, STEEL), stand_at(d3(0., 0., 0.)), THE(D2s, {{0.55, 0.952}}, {{0.60, 0.955}}, {{0.60, 0.99}}, {{0.50, 1.0}}), craft_sides(b, 36, 4));
    // Its deck, round behind.
    D2s plan = {0};
    APPEND(mem, plan, THE(D2s, {{-1.32, -1.18}}, {{0.36, -1.18}}, {{1.32, -1.18}}, {{1.32, 1.35}}));
    APPEND(mem, plan, drawn_arc(mem, 0., -0.15, 2.0, 48.7, 131.3, 14));
    PUSH(mem, plan, d2(-1.32, 1.35));
    shell_slab(craft_on(b, h, PAINT), stand_at(d3(0., 0., 0.)), plan, 0.985, FLOOR, 0.012);
    // The weight behind, in one casting with a groove round it.
    D2s w = {0};
    APPEND(mem, w, THE(D2s, {{-1.33, 1.18}}, {{1.33, 1.18}}, {{1.36, 1.36}}));
    APPEND(mem, w, drawn_arc(mem, 0., -0.15, 2.06, 48., 132., 20));
    PUSH(mem, w, d2(-1.36, 1.36));
    shell_slab(craft_on(b, h, SECOND), stand_at(d3(0., 0., 0.)), w, 0.93, 1.93, 0.07);
    D3s rim = {0};
    D2s at = drawn_arc(mem, 0., -0.15, 2.062, 50., 130., 20);
    EACH(D2, q, at) PUSH(mem, rim, d3(q.c[0], q.c[1], 1.42));
    shell_swept(craft_on(b, h, PAINT), rim, drawn_boxed(mem, -0.006, -0.10, 0.006, 0.10, 0.004), d3(0., 0., 1.), false);
    FOR(double, x, -0.55, 0.55) bow_pipe(b, h, STEEL, THE(D3s, {{x - 0.09, 1.62, 1.92}}, {{x - 0.08, 1.62, 2.0}}, {{x + 0.08, 1.62, 2.0}}, {{x + 0.09, 1.62, 1.92}}), 0.016, true);
    FOR(double, x, -1.02, 1.02) shell_block(craft_on(b, h, RED), stand_along(d3(x, 1.635, 1.72), d3(x * 0.5, 0.87, 0.), d3(0., 0., 1.)), d3(-0.05, -0.09, -0.02), d3(0.05, 0.09, 0.022), 0.008);
    // The engine's house: a hood over it with rounded edges, doors at both sides, a silencer.
    side(b, h, PAINT, drawn_round(mem, THE(D3s, {{0.28, FLOOR, 0.}}, {{1.20, FLOOR, 0.}}, {{1.20, 1.95, 0.04}}, {{0.28, 1.98, 0.16}}), 5), -1.31, 1.31, 0.03);
    side(b, h, PAINT, drawn_round(mem, THE(D3s, {{0.46, 1.90, 0.}}, {{1.14, 1.90, 0.}}, {{1.12, 2.13, 0.10}}, {{0.52, 2.15, 0.12}}), 5), -0.82, 0.62, 0.03);
    bow_box(b, h, TRIM, d3(-0.60, 1.10, 1.965), d3(0.40, 1.150, 2.07), 0.01);
    FOR(double, x, -0.5, -0.1, 0.3) bow_box(b, h, STEEL, d3(x - 0.05, 0.50, 2.13), d3(x + 0.05, 0.58, 2.165), 0.008);
    shell_turned(craft_on(b, h, STEEL), stand_at(d3(-1.02, 0.86, 1.95)), THE(D2s, {{0.075, -0.02}}, {{0.075, 0.03}}, {{0.055, 0.04}}, {{0.055, 0.34}}), 18);
    gear_mouth(b, h, stand_along(d3(-1.02, 0.92, 2.36), d3(0., 0.55, 0.83), d3(1., 0., 0.)), 0.056, 0.13);
    Craft *half = craft_half(b);
    Stand f = {d3(1.312, 0.75, 1.50), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)};
    shell_slab(craft_on(half, h, PAINT), f, drawn_boxed(mem, -0.41, -0.38, 0.40, 0.33, 0.05), 0., 0.022, 0.008);
    slits(half, h, stand_move(f, d3(-0.02, 0.13, 0.024)), 0.28, 0.13, 7);
    FOR(double, z, -0.22, 0.24) bow_rod(half, h, STEEL, stand_of(f, d3(0.41, z - 0.05, 0.02)), stand_of(f, d3(0.41, z + 0.05, 0.02)), 0.014);
    shell_block(craft_on(half, h, TRIM), stand_move(f, d3(-0.33, -0.18, 0.022)), d3(-0.035, -0.055, -0.002), d3(0.035, 0.055, 0.012), 0.005);
    bow_both(b, half);
    // At the right front a tank with steps let into it, a rail round it, a grab for whoever climbs.
    side(b, h, PAINT, drawn_round(mem, THE(D3s, {{-1.16, FLOOR, 0.}}, {{0.24, FLOOR, 0.}}, {{0.24, 1.80, 0.03}}, {{-0.52, 1.80, 0.06}}, {{-0.56, 1.45, 0.05}}, {{-1.14, 1.42, 0.08}}), 4), -1.31, -0.50, 0.025);
    shell_turned(craft_on(b, h, TRIM), stand_at(d3(-0.90, -0.05, 1.795)), THE(D2s, {{0.07, 0.}}, {{0.07, 0.03}}, {{0.055, 0.042}}, {{0., 0.043}}), 18);
    for (int i = 0; i < 9; i++) bow_box(b, h, STEEL, d3(-1.24, -1.08 + 0.055 * i, 1.415), d3(-0.60, -1.055 + 0.055 * i, 1.432), 0.);
    bow_pipe(b, h, STEEL, THE(D3s, {{-1.27, -1.10, 1.40}}, {{-1.27, -1.08, 2.10}}, {{-1.27, -0.45, 2.42}}, {{-1.27, 0.10, 2.42}}, {{-1.27, 0.16, 1.80}}), 0.017, true);
    bow_pipe(b, h, STEEL, THE(D3s, {{-1.27, -0.42, 2.10}}, {{-1.27, 0.14, 2.10}}), 0.013, false);
    shell_block(craft_on(b, h, TRIM), stand_turn(stand_at(d3(-1.30, -1.16, 2.0)), 2, 10.), d3(-0.09, -0.02, -0.14), d3(0.09, 0.025, 0.14), 0.02);
    shell_block(craft_on(b, h, METAL), stand_turn(stand_at(d3(-1.30, -1.16, 2.0)), 2, 10.), d3(-0.077, 0.02, -0.127), d3(0.077, 0.029, 0.127), 0.003);
    // What holds the arm: two cheeks with a pin through them.
    FOR(double, x, -0.36, 0.14) side(b, h, PAINT, drawn_round(mem, THE(D3s, {{-1.10, FLOOR - 0.02, 0.}}, {{0.30, FLOOR - 0.02, 0.}}, {{0.20, 1.40, 0.1}}, {{-0.16, 1.78, 0.13}}, {{-0.44, 1.78, 0.13}}, {{-0.60, 1.42, 0.10}}, {{-1.02, 1.36, 0.10}}), 5), x - 0.022, x + 0.022, 0.006);
    bow_rod(b, h, STEEL, d3(-0.41, -0.30, 1.62), d3(0.19, -0.30, 1.62), 0.055);
    craft_point(b, "exhaust", h, d3(-1.02, 0.96, 2.40), d3(-35., 0., 0.));
}

static void cab(Craft *b) {
    Mem *mem = b->mem;
    Craft k = craft_new(mem, b->coarse);
    Cab c = {.half = 0.47, .y0 = -0.84, .y1 = 0.80, .foot = 0.08, .head = 1.70, .belt = 0.78, .sill = 0.42, .round = 0.13, .doors = {true, false}, .behind = true, .bone = "house", .of = PAINT};
    Walls w = bow_cab(&k, &c);
    const char *h = "house";
    bow_box(&k, h, PAINT, d3(-0.40, -0.76, 0.), d3(0.40, 0.72, 0.09), 0.01);
    gear_seat(&k, h, stand_at(d3(0.02, 0.22, 0.52)), 0.62, false);
    bow_box(&k, h, CABIN, d3(-0.18, 0.02, 0.10), d3(0.22, 0.46, 0.40), 0.03);
    craft_point(&k, "seat_driver", h, d3(0.02, 0.27, 0.60), d3(0., 0., 0.));
    FOR(double, x, -0.29, 0.33) {
        bow_box(&k, h, CABIN, d3(x - 0.075, -0.16, 0.44), d3(x + 0.075, 0.42, 0.68), 0.03);
        const char *stick = x > 0. ? "stick_l" : "stick_r";
        D3 at = d3(x, -0.08, 0.68);
        craft_bone(&k, stick, h, at, d3(1., 0., 0.));
        shell_turned(craft_on(&k, stick, RUBBER), stand_at(at), THE(D2s, {{0.045, -0.005}}, {{0.034, 0.03}}, {{0.014, 0.06}}, {{0.012, 0.12}}, {{0.024, 0.135}}, {{0.026, 0.20}}, {{0.018, 0.225}}, {{0., 0.228}}), 12);
        craft_point(&k, x > 0. ? "hand_l" : "hand_r", stick, dadd(at, d3(0., 0., 0.17)), d3(0., 0., 0.));
    }
    FOR(double, x, -0.09, 0.09) {
        shell_block(craft_on(&k, h, STEEL), stand_turn(stand_at(d3(x, -0.46, 0.17)), 0, 24.), d3(-0.055, -0.13, -0.006), d3(0.055, 0.10, 0.008), 0.003);
        bow_rod(&k, h, STEEL, d3(x, -0.48, 0.18), d3(x, -0.50, 0.62), 0.010);
        shell_rod(craft_on(&k, h, RUBBER), d3(x, -0.50, 0.60), d3(x, -0.505, 0.72), 0.020, 10);
    }
    gear_screen(&k, h, stand_turn((Stand){d3(-0.33, -0.55, 0.98), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)}, 1, -28.), 0.085, 0.062);
    bow_rod(&k, h, CABIN, d3(-0.36, -0.60, 0.96), d3(-0.38, -0.66, 0.52), 0.014);
    // Lamps and a wiper outside, a hatch over, a rail to climb by.
    FOR(double, x, -0.30, 0.30) {
        Stand f = stand_along(d3(x, -0.77, 1.74), d3(0., -1., -0.10), d3(1., 0., 0.));
        shell_block(craft_on(&k, h, TRIM), f, d3(-0.07, -0.05, -0.09), d3(0.07, 0.05, -0.01), 0.014);
        gear_bowl(&k, h, f, 0.044, LAMP);
    }
    truck_wipers(&k, h, bow_walls(&w), THE(D2s, {{0.20, 0.34}}), bow_up(&w, 0.375), 0.55);
    bow_box(&k, h, TRIM, d3(-0.24, -0.20, 1.725), d3(0.24, 0.26, 1.755), 0.012);
    bow_pipe(&k, h, STEEL, THE(D3s, {{0.485, -0.76, 0.55}}, {{0.53, -0.77, 0.60}}, {{0.52, -0.77, 1.35}}, {{0.46, -0.76, 1.40}}), 0.013, true);
    shell_block(craft_on(&k, h, TRIM), stand_turn(stand_at(d3(0.60, -0.82, 1.30)), 2, -10.), d3(-0.08, -0.02, -0.15), d3(0.08, 0.02, 0.15), 0.02);
    shell_block(craft_on(&k, h, METAL), stand_turn(stand_at(d3(0.60, -0.82, 1.30)), 2, -10.), d3(-0.068, 0.015, -0.137), d3(0.068, 0.024, 0.137), 0.003);
    bow_pipe(&k, h, STEEL, THE(D3s, {{0.45, -0.76, 1.45}}, {{0.55, -0.80, 1.48}}, {{0.60, -0.82, 1.44}}), 0.011, true);
    craft_put(b, &k, stand_at(d3(0.84, -0.62, FLOOR)), d3(1., 1., 1.));
}

// ---- the arm
static const D2 FOOT = {{-0.30, 1.62}}, ELBOW = {{-4.90, 3.05}}, WRIST = {{-4.35, 0.95}}, KNEE = {{-4.455, 1.357}}, HEEL = {{-4.65, 1.05}}, KNUCKLE = {{-4.88, 1.40}};
static D3 mid(D2 p) { return d3(-0.11, p.c[0], p.c[1]); }
/// A bar of sheet welded into a box along a line drawn from the side, so thick at each place, `w` wide.
static void beam(Craft *b, const char *bone, D3s line, double w) {
    Mem *mem = b->mem;
    D3s l = drawn_curve(mem, line, craft_sides(b, 7, 1));
    D2s up = {0}, low = {0};
    for (size_t i = 0; i < l.n; i++) {
        D3 a = AT(l, i ? i - 1 : 0), c = AT(l, i + 1 < l.n ? i + 1 : i), p = AT(l, i);
        double y = c.c[0] - a.c[0], z = c.c[1] - a.c[1], n = hypot(y, z);
        PUSH(mem, up, d2(p.c[0] + z / n * p.c[2], p.c[1] - y / n * p.c[2]));
        PUSH(mem, low, d2(p.c[0] - z / n * p.c[2], p.c[1] + y / n * p.c[2]));
    }
    D2s o = {0};
    APPEND(mem, o, low);
    for (size_t j = up.n; j--;) PUSH(mem, o, AT(up, j));
    side(b, bone, PAINT, o, -0.11 - w / 2. + 0.02, -0.11 + w / 2. - 0.02, 0.006);
    // Its upper and lower sheet stand out over its sides.
    for (int i = 0; i < 2; i++) {
        D2s q = i ? up : low;
        D3s way = {0};
        EACH(D2, p, q) PUSH(mem, way, mid(p));
        shell_swept(craft_on(b, bone, PAINT), way, drawn_boxed(mem, -w / 2., -0.012, w / 2., 0.012, 0.004), d3(0., 0., 1.), false);
    }
}
/// An eye welded on for a pin: cheeks on both sides of it.
static void eye(Craft *b, const char *bone, D2 at, D2 to, double r, double apart, double t) {
    Mem *mem = b->mem;
    D2 w = d2(to.c[0] - at.c[0], to.c[1] - at.c[1]);
    double a = degrees(atan2(w.c[1], w.c[0]));
    D2s o = drawn_arc(mem, at.c[0], at.c[1], r, a + 80., a + 280., 10);
    double n = hypot(w.c[0], w.c[1]);
    PUSH(mem, o, d2(to.c[0] + w.c[1] / n * r * 1.5, to.c[1] - w.c[0] / n * r * 1.5));
    PUSH(mem, o, d2(to.c[0] - w.c[1] / n * r * 1.5, to.c[1] + w.c[0] / n * r * 1.5));
    FOR(double, x, -apart / 2., apart / 2.) side(b, bone, PAINT, o, -0.11 + x - t / 2., -0.11 + x + t / 2., 0.004);
    bow_rod(b, bone, STEEL, d3(-0.11 - apart / 2. - t - 0.01, at.c[0], at.c[1]), d3(-0.11 + apart / 2. + t + 0.01, at.c[0], at.c[1]), r * 0.42);
}
static void arm(Craft *b) {
    Mem *mem = b->mem;
    craft_bone(b, "boom", "house", mid(FOOT), d3(1., 0., 0.));
    beam(b, "boom", THE(D3s, {{-0.30, 1.62, 0.15}}, {{-0.95, 2.35, 0.22}}, {{-1.75, 3.14, 0.30}}, {{-2.70, 3.56, 0.29}}, {{-3.80, 3.40, 0.22}}, {{-4.70, 3.10, 0.16}}), 0.42);
    shell_turned(craft_on(b, "boom", PAINT), stand_axle(d3(-0.11, FOOT.c[0], FOOT.c[1])), THE(D2s, {{0.13, -0.22}}, {{0.15, -0.215}}, {{0.15, 0.215}}, {{0.13, 0.22}}), 24);
    eye(b, "boom", ELBOW, d2(-4.55, 3.15), 0.13, 0.36, 0.05);
    eye(b, "boom", d2(-2.62, 4.03), d2(-2.55, 3.80), 0.085, 0.24, 0.035);
    D2 lift = d2(-2.02, 3.02);
    bow_rod(b, "boom", STEEL, d3(-0.11 - 0.40, lift.c[0], lift.c[1]), d3(-0.11 + 0.40, lift.c[0], lift.c[1]), 0.05);
    shell_turned(craft_on(b, "boom", PAINT), stand_axle(d3(-0.11, lift.c[0], lift.c[1])), THE(D2s, {{0.10, -0.25}}, {{0.11, -0.24}}, {{0.11, 0.24}}, {{0.10, 0.25}}), 20);
    // The stick on it: a lever behind its elbow, a box that thins to the wrist.
    craft_bone(b, "stick", "boom", mid(ELBOW), d3(1., 0., 0.));
    beam(b, "stick", THE(D3s, {{-5.06, 3.62, 0.10}}, {{-4.98, 3.34, 0.19}}, {{-4.88, 2.95, 0.25}}, {{-4.72, 2.35, 0.19}}, {{-4.52, 1.60, 0.125}}, {{-4.36, 1.0, 0.085}}), 0.28);
    D2 lever = d2(-5.10, 3.72);
    eye(b, "stick", lever, d2(-5.02, 3.45), 0.085, 0.22, 0.04);
    eye(b, "stick", d2(-5.30, 2.92), d2(-5.02, 2.86), 0.07, 0.17, 0.035);
    shell_turned(craft_on(b, "stick", PAINT), stand_axle(mid(ELBOW)), THE(D2s, {{0.10, -0.15}}, {{0.115, -0.148}}, {{0.115, 0.148}}, {{0.10, 0.15}}), 20);
    shell_turned(craft_on(b, "stick", PAINT), stand_axle(mid(WRIST)), THE(D2s, {{0.075, -0.15}}, {{0.085, -0.148}}, {{0.085, 0.148}}, {{0.075, 0.15}}), 20);
    // Rams: a pair under the boom, one over it, one along the stick to the rocker.
    FOR(double, s, 1., -1.) {
        const char *n = s > 0. ? "l" : "r";
        double x = -0.11 + s * 0.33;
        bow_ram(b, craft_name(mem, "boom_barrel_%s", n), "house", d3(x, -0.98, 1.27), craft_name(mem, "boom_rod_%s", n), "boom", d3(x, lift.c[0], lift.c[1]), 0.072);
        FOR(double, e, -0.10, 0.10) side(b, "house", PAINT, drawn_round(mem, THE(D3s, {{-1.12, FLOOR - 0.03, 0.}}, {{-0.82, FLOOR - 0.03, 0.}}, {{-0.88, 1.36, 0.08}}, {{-1.08, 1.36, 0.08}}), 4), x + e - 0.016, x + e + 0.016, 0.004);
    }
    bow_ram(b, "stick_barrel", "boom", mid(d2(-2.62, 4.03)), "stick_rod", "stick", mid(lever), 0.075);
    craft_bone(b, "rocker", "stick", mid(KNEE), d3(1., 0., 0.));
    craft_bone(b, "link", "rocker", mid(KNUCKLE), d3(1., 0., 0.));
    bow_ram(b, "bucket_barrel", "stick", mid(d2(-5.30, 2.92)), "bucket_rod", "rocker", mid(KNUCKLE), 0.062);
    FOR(double, x, -0.185, 0.185) {
        D2 a = KNEE, c = KNUCKLE;
        Shell *s = craft_on(b, "rocker", PAINT);
        shell_swept(s, THE(D3s, {{-0.11 + x, a.c[0], a.c[1]}}, {{-0.11 + x, c.c[0], c.c[1]}}), drawn_boxed(mem, -0.018, -0.055, 0.018, 0.055, 0.012), d3(0., 0.3, 1.), false);
        shell_turned(craft_on(b, "rocker", PAINT), stand_axle(d3(-0.11 + x, a.c[0], a.c[1])), THE(D2s, {{0.07, -0.022}}, {{0.07, 0.022}}), 16);
        shell_turned(craft_on(b, "rocker", PAINT), stand_axle(d3(-0.11 + x, c.c[0], c.c[1])), THE(D2s, {{0.07, -0.022}}, {{0.07, 0.022}}), 16);
    }
    bow_rod(b, "rocker", STEEL, d3(-0.33, KNEE.c[0], KNEE.c[1]), d3(0.11, KNEE.c[0], KNEE.c[1]), 0.034);
    bow_rod(b, "rocker", STEEL, d3(-0.33, KNUCKLE.c[0], KNUCKLE.c[1]), d3(0.11, KNUCKLE.c[0], KNUCKLE.c[1]), 0.034);
    FOR(double, x, -0.125, 0.125) {
        shell_swept(craft_on(b, "link", PAINT), THE(D3s, {{-0.11 + x, KNUCKLE.c[0], KNUCKLE.c[1]}}, {{-0.11 + x, HEEL.c[0], HEEL.c[1]}}), drawn_boxed(mem, -0.022, -0.055, 0.022, 0.055, 0.012), d3(0., 0.3, 1.), false);
        FOR(D2, q, KNUCKLE, HEEL) shell_turned(craft_on(b, "link", PAINT), stand_axle(d3(-0.11 + x, q.c[0], q.c[1])), THE(D2s, {{0.068, -0.026}}, {{0.068, 0.026}}), 16);
    }
    // ---- the bucket, open to the machine
    const char *k = "bucket";
    craft_bone(b, k, "stick", mid(WRIST), d3(1., 0., 0.));
    double y = WRIST.c[0], z = WRIST.c[1], w = 0.56;
    D3s back = drawn_curve(mem, THE(D3s, {{0., y - 0.02, z - 0.03}}, {{0., y - 0.36, z - 0.05}}, {{0., y - 0.62, z - 0.27}}, {{0., y - 0.66, z - 0.58}}, {{0., y - 0.40, z - 0.82}}, {{0., y - 0.02, z - 0.83}}, {{0., y + 0.44, z - 0.71}}), 5);
    D3s way = {0};
    EACH(D3, p, back) PUSH(mem, way, d3(-0.11, p.c[1], p.c[2]));
    shell_swept(craft_on(b, k, PAINT), way, drawn_boxed(mem, -w, -0.016, w, 0.016, 0.005), d3(0., 0., 1.), false);
    // Bands that wear, outside.
    FOR(double, x, -0.36, -0.12, 0.12, 0.36) {
        D3s l = {0};
        for (size_t i = 14; i < back.n; i++) { D3 p = AT(back, i), a = AT(back, i - 1); D3 n = dunit(d3(0., -(p.c[2] - a.c[2]), p.c[1] - a.c[1])); PUSH(mem, l, dadd(d3(-0.11 + x, p.c[1], p.c[2]), dmul(n, -0.024))); }
        shell_swept(craft_on(b, k, STEEL), l, drawn_boxed(mem, -0.045, -0.010, 0.045, 0.010, 0.004), d3(0., 0., 1.), false);
    }
    D2s cheek = {0};
    EACH(D3, p, back) PUSH(mem, cheek, d2(p.c[1], p.c[2]));
    PUSH(mem, cheek, d2(y + 0.38, z - 0.60));
    PUSH(mem, cheek, d2(y + 0.06, z - 0.02));
    FOR(double, s, -1., 1.) {
        side(b, k, PAINT, cheek, -0.11 + s * w - 0.014, -0.11 + s * w + 0.014, 0.004);
        // A blade up its side, bolted.
        side(b, k, STEEL, THE(D2s, {{y + 0.47, z - 0.70}}, {{y + 0.40, z - 0.56}}, {{y + 0.16, z - 0.16}}, {{y + 0.07, z - 0.18}}, {{y + 0.28, z - 0.62}}, {{y + 0.30, z - 0.74}}), -0.11 + s * (w + 0.026) - 0.014, -0.11 + s * (w + 0.026) + 0.014, 0.005);
        FOR(D2, q, {{0.20, -0.30}}, {{0.30, -0.50}}) shell_stud(craft_on(b, k, STEEL), d3(-0.11 + s * (w + 0.040), y + q.c[0] - 0.02, z + q.c[1]), d3(s, 0., 0.), 0.016, 6);
    }
    bow_box(b, k, STEEL, d3(-0.11 - w - 0.012, y + 0.30, z - 0.765), d3(-0.11 + w + 0.012, y + 0.50, z - 0.685), 0.018);
    // Its ears, on both sides of the stick and the link.
    FOR(double, x, -0.205, 0.205) side(b, k, PAINT, drawn_round(mem, THE(D3s, {{y - 0.40, z - 0.12, 0.02}}, {{y + 0.07, z - 0.12, 0.02}}, {{y + 0.09, z + 0.07, 0.08}}, {{y - 0.02, z + 0.09, 0.05}}, {{y - 0.26, z + 0.19, 0.08}}, {{y - 0.40, z + 0.16, 0.08}}), 4), -0.11 + x - 0.024, -0.11 + x + 0.024, 0.006);
    bow_rod(b, k, STEEL, d3(-0.36, y, z), d3(0.14, y, z), 0.042);
    bow_rod(b, k, STEEL, d3(-0.36, HEEL.c[0], HEEL.c[1]), d3(0.14, HEEL.c[0], HEEL.c[1]), 0.036);
    for (int i = 0; i < 5; i++) {
        double x = -0.11 + mix(-0.48, 0.48, i / 4.);
        Rings rings = {0};
        FOR(D4, q, {{0.36, 0.058, 0.058, -0.725}}, {{0.52, 0.058, 0.055, -0.715}}, {{0.60, 0.046, 0.036, -0.70}}, {{0.72, 0.034, 0.010, -0.675}})
            PUSH(mem, rings, KEPT(mem, D3s, {{x - q.c[1], y + q.c[0], z + q.c[3] - q.c[2]}}, {{x - q.c[1], y + q.c[0], z + q.c[3] + q.c[2]}}, {{x + q.c[1], y + q.c[0], z + q.c[3] + q.c[2]}}, {{x + q.c[1], y + q.c[0], z + q.c[3] - q.c[2]}}));
        shell_loft(craft_on(b, k, STEEL), rings, true, true, true);
    }
    craft_point(b, "bucket_in", k, d3(-0.11, y - 0.10, z - 0.45), d3(0., 0., 0.));
    // Hoses over the boom to the elbow.
    FOR(double, x, -0.05, 0.05) bow_pipe(b, "boom", RUBBER, THE(D3s, {{-0.11 + x, -0.85, 2.52}}, {{-0.11 + x, -1.62, 3.42}}, {{-0.11 + x, -2.45, 3.88}}, {{-0.11 + x, -3.40, 3.76}}, {{-0.11 + x, -4.30, 3.44}}, {{-0.11 + x, -4.62, 3.32}}), 0.020, true);
    FOR(double, x, -0.30, 0.08) bow_pipe(b, "boom", STEEL, THE(D3s, {{x, -2.40, 3.84}}, {{x, -3.10, 3.78}}, {{x, -3.90, 3.58}}, {{x, -4.45, 3.36}}), 0.013, true);
    Stand f = stand_along(d3(0.16, -1.86, 3.36), d3(0., -1., -0.35), d3(1., 0., 0.));
    shell_block(craft_on(b, "boom", TRIM), f, d3(-0.07, -0.05, -0.08), d3(0.05, 0.05, -0.01), 0.012);
    gear_bowl(b, "boom", f, 0.042, LAMP);
}

void digger_whole(Craft *b) {
    craft_bone(b, "chassis", "root", d3(0., 0., 0.60), d3(0., 0., 1.));
    tracks(b);
    house(b);
    cab(b);
    arm(b);
}
D2 digger_heel(void) { return HEEL; }
