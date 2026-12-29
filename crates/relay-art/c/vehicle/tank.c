// A battle tank: a low hull between two tracks of links that run, a flat turret that turns with a long gun that lifts, armour in blocks
// that can be told apart, skirts, an engine under gratings, and what a crew hangs on it.
#include "vehicle/roll.h"

static const double ROOF = 1.44, RING_Y = 0.10, TRACK_X = 1.42, WHEEL_R = 0.3492, PIN = 0.024;

/// A drawing from the left side, (y, z), laid across from `x0` to `x1`.
static void across(Craft *b, const char *bone, Stuff m, D2s o, double x0, double x1, double cut) { shell_slab(craft_on(b, bone, m), stand_axle(d3(0., 0., 0.)), o, x0, x1, cut); }
static Stand upright(D3 at, D3 out) { return stand_along(at, out, dcross(d3(0., 0., 1.), out)); }

// ---- what it runs on
static void running(Craft *b) {
    Mem *mem = b->mem;
    Craft *half = craft_half(b);
    const char *c = "chassis";
    double z = 0.040 + PIN + WHEEL_R;
    D3 idler = d3(-3.02, 0.76, 0.30), drive = d3(2.93, 0.76, 2.08 / TAU);
    D3s discs = KEPT(mem, D3s, {{-2.32, z, WHEEL_R + PIN}}, {{2.12, z, WHEEL_R + PIN}}, drive, {{1.85, 0.955, 0.124}}, {{0.70, 0.955, 0.124}}, {{-0.50, 0.955, 0.124}}, {{-1.75, 0.955, 0.124}},
        {{idler.c[0], idler.c[1], idler.c[2] + PIN}});
    Tracks t = track_new(mem, &discs, 7, 0.16, 0.58, TRACK_X, LINK_TANK, "running");
    track_lay(half, &t);
    idler.c[0] = AT(discs, 7).c[0];
    D3 at = d3(TRACK_X, drive.c[0], drive.c[1]);
    craft_bone(half, "wheel_drive_l", "running", at, d3(1., 0., 0.));
    // The first link's pin that lies on it says how its teeth stand.
    double pin = 0.;
    for (size_t i = 0; i < t.n; i++) { D2 p = bow_at(&t.way, t.pitch * (double)i); double y = p.c[0] - drive.c[0], h = p.c[1] - drive.c[1]; if (y > 0.2 && fabs(h) < 0.12) pin = atan2(h, y); }
    track_sprocket(half, "wheel_drive_l", at, drive.c[2], 13, 0.44, pin);
    at = d3(TRACK_X, idler.c[0], idler.c[1]);
    craft_bone(half, "wheel_idler_l", "running", at, d3(1., 0., 0.));
    track_wheel(half, "wheel_idler_l", at, idler.c[2], 0.42, 0.11, false, PAINT);
    shell_rod(craft_on(half, c, STEEL), d3(1.00, idler.c[0], idler.c[1]), d3(TRACK_X - 0.20, idler.c[0], idler.c[1]), 0.07, 16);
    shell_turned(craft_on(half, c, PAINT), stand_axle(d3(0., drive.c[0], drive.c[1])), THE(D2s, {{0.26, 1.00}}, {{0.26, 1.12}}, {{0.20, 1.15}}, {{0.10, 1.15}}), 24);
    for (size_t i = 0; i < 7; i++) {
        double y = mix(-2.32, 2.12, (double)i / 6.);
        const char *w = craft_name(mem, "wheel_%zu_l", i + 1), *arm = craft_name(mem, "arm_%zu_l", i + 1);
        D3 o = d3(TRACK_X, y, z), root = d3(1.10, y - 0.36, z + 0.115);
        craft_bone(half, arm, "running", root, d3(1., 0., 0.));
        craft_bone(half, w, arm, o, d3(1., 0., 0.));
        track_wheel(half, w, o, WHEEL_R, 0.44, 0.11, true, PAINT);
        Shell *s = craft_on(half, arm, STEEL);
        shell_swept(s, THE(D3s, {{1.135, root.c[1], root.c[2]}}, {{1.135, y, z}}), drawn_boxed(mem, -0.032, -0.055, 0.032, 0.055, 0.02), d3(0., 0., 1.), false);
        shell_rod(s, root, d3(1.175, root.c[1], root.c[2]), 0.085, 14);
        shell_rod(s, d3(1.105, y, z), d3(1.22, y, z), 0.062, 14);
        // Dampers at the first and the last two, a stop over each.
        if (i < 2 || i > 4) {
            Shell coil = {.mem = mem};
            gear_strut(craft_on(half, c, STEEL), &coil, d3(1.115, y - 0.02, z + 0.07), d3(1.115, y + 0.16, z + 0.44), 0.036, 0.004, 1.);
        }
        bow_box(half, c, RUBBER, d3(1.09, y - 0.42, z + 0.27), d3(1.18, y - 0.30, z + 0.33), 0.01);
    }
    FOR(D2, q, {{1.85, 0.}}, {{0.70, 0.}}, {{-0.50, 0.}}, {{-1.75, 0.}}) {
        const char *w = craft_name(mem, "wheel_top_%zu_l", q_i + 1);
        D3 o = d3(TRACK_X - 0.06, q.c[0], 0.955);
        craft_bone(half, w, "running", o, d3(1., 0., 0.));
        shell_turned(craft_on(half, w, RUBBER), stand_axle(o), THE(D2s, {{0.05, -0.13}}, {{0.094, -0.13}}, {{0.100, -0.12}}, {{0.100, 0.}}, {{0.092, 0.02}}, {{0.03, 0.025}}), 20);
        shell_turned(craft_on(half, w, PAINT), stand_axle(o), THE(D2s, {{0.070, 0.01}}, {{0.066, 0.034}}, {{0.03, 0.045}}, {{0., 0.046}}), 14);
        bow_rod(half, c, STEEL, d3(1.05, q.c[0], 0.955), d3(TRACK_X - 0.18, q.c[0], 0.955), 0.035);
    }
    bow_both(b, half);
}

// ---- hull
static void skirts(Craft *half) {
    Mem *mem = half->mem;
    const char *c = "chassis";
    double y0 = -2.86, foot = 0.60, top = 1.30, x = 1.735;
    Reals cut = KEPT(mem, Reals, -2.86, -2.02, -1.18, -0.36, 0.46, 1.28, 2.10, 2.88);
    for (size_t i = 0; i + 1 < cut.n; i++) {
        double a = AT(cut, i) + 0.008, e = AT(cut, i + 1) - 0.008;
        bool thick = i < 3;
        double t = thick ? 0.075 : 0.022, low = i ? foot : foot + 0.10;
        D2s o = i ? KEPT(mem, D2s, {{a, low}}, {{e, low}}, {{e, top}}, {{a, top}}) : KEPT(mem, D2s, {{a + 0.16, low}}, {{e, foot}}, {{e, top}}, {{a, top}}, {{a, low + 0.22}});
        shell_slab(craft_on(half, c, thick ? PAINT : PAINT), stand_axle(d3(x, 0., 0.)), o, 0., t, thick ? 0.012 : 0.005);
        double m = (a + e) / 2.;
        if (thick) {
            FOR(D2, q, {{a + 0.10, top - 0.09}}, {{e - 0.10, top - 0.09}}, {{a + 0.10, foot + 0.20}}, {{e - 0.10, foot + 0.10}}) shell_stud(craft_on(half, c, PAINT), d3(x + t, q.c[0], q.c[1]), d3(1., 0., 0.), 0.020, 6);
            bow_pipe(half, c, STEEL, THE(D3s, {{x + t - 0.004, m - 0.09, top - 0.13}}, {{x + t + 0.035, m - 0.075, top - 0.13}}, {{x + t + 0.035, m + 0.075, top - 0.13}}, {{x + t - 0.004, m + 0.09, top - 0.13}}), 0.009, true);
        } else {
            // Pressed ribs, and a strip of rubber hung under it.
            FOR(double, z, foot + 0.17, foot + 0.34, foot + 0.51) bow_box(half, c, PAINT, d3(x + t - 0.002, a + 0.05, z - 0.028), d3(x + t + 0.013, e - 0.05, z + 0.028), 0.011);
            FOR(double, y, a + 0.10, e - 0.10) shell_stud(craft_on(half, c, STEEL), d3(x + t, y, top - 0.05), d3(1., 0., 0.), 0.014, 6);
        }
        if (!thick) bow_box(half, c, RUBBER, d3(x + 0.004, a, foot - 0.13), d3(x + 0.016, e, foot + 0.02), 0.002);
        FOR(double, y, a + 0.16, e - 0.16) bow_box(half, c, STEEL, d3(x - 0.05, y - 0.03, top - 0.03), d3(x + t * 0.6, y + 0.03, top + 0.022), 0.006);
    }
    (void)y0;
}
/// Bars across a sunk opening in a flat place, its frame's x along them.
static void grating(Craft *b, const char *bone, Stand f, double w, double h, size_t bars, double tilt) {
    shell_plate(craft_on(b, bone, PAINT), stand_move(f, d3(0., 0., 0.030)), drawn_boxed(b->mem, -w - 0.045, -h - 0.045, w + 0.045, h + 0.045, 0.02), THE(Outlines, drawn_boxed(b->mem, -w, -h, w, h, 0.012)), 0.034, 0.004);
    shell_block(craft_on(b, bone, TRIM), f, d3(-w - 0.01, -h - 0.01, -0.002), d3(w + 0.01, h + 0.01, 0.003), 0.);
    for (size_t i = 0; i < bars; i++) {
        Stand g = stand_turn(stand_move(f, d3(0., mix(-h, h, ((double)i + 0.5) / (double)bars), 0.016)), 0, tilt);
        shell_block(craft_on(b, bone, STEEL), g, d3(-w - 0.004, -h / (double)bars * 0.80, -0.003), d3(w + 0.004, h / (double)bars * 0.80, 0.003), 0.);
    }
    FOR(double, x, -0.34, 0.34) shell_block(craft_on(b, bone, STEEL), f, d3(x * w * 1.0 - 0.006, -h, 0.020), d3(x * w + 0.006, h, 0.028), 0.);
}
/// A bow shackle hung in an eye.
static void shackle(Craft *b, const char *bone, D3 at, double to) {
    Mem *mem = b->mem;
    FOR(double, x, -0.055, 0.055) shell_slab(craft_on(b, bone, STEEL), stand_axle(d3(at.c[0] + x, at.c[1], at.c[2])), drawn_round(mem, THE(D3s, {{-0.01 * to, -0.075, 0.}}, {{0.10 * to, -0.05, 0.04}}, {{0.10 * to, 0.05, 0.04}}, {{-0.01 * to, 0.075, 0.}}), 4), -0.014, 0.014, 0.004);
    bow_rod(b, bone, STEEL, dadd(at, d3(-0.10, 0.06 * to, 0.)), dadd(at, d3(0.10, 0.06 * to, 0.)), 0.022);
    bow_pipe(b, bone, STEEL, THE(D3s, dadd(at, d3(-0.034, 0.06 * to, 0.)), dadd(at, d3(-0.052, 0.10 * to, -0.07)), dadd(at, d3(-0.035, 0.115 * to, -0.135)), dadd(at, d3(0., 0.12 * to, -0.155)), dadd(at, d3(0.035, 0.115 * to, -0.135)),
        dadd(at, d3(0.052, 0.10 * to, -0.07)), dadd(at, d3(0.034, 0.06 * to, 0.))), 0.016, true);
}
static double strand(const void *of, double t) { (void)of; return 0.0135 + 0.002 * sin(t * 1100.); }

static void hull(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    across(b, c, PAINT, THE(D2s, {{-3.50, 0.99}}, {{-2.96, 0.47}}, {{2.98, 0.47}}, {{3.38, 0.70}}, {{3.46, 1.40}}, {{3.42, ROOF}}, {{-1.92, ROOF}}, {{-3.46, 1.045}}), -1.07, 1.07, 0.016);
    Craft *half = craft_half(b);
    across(half, c, PAINT, THE(D2s, {{-2.90, 1.145}}, {{3.40, 1.145}}, {{3.46, 1.40}}, {{3.42, ROOF}}, {{-1.92, ROOF}}, {{-2.90, 1.190}}), 1.05, 1.73, 0.016);
    // Mudguards: a bent sheet over each end of the track.
    across(half, c, PAINT, THE(D2s, {{-2.92, 1.150}}, {{-3.20, 1.135}}, {{-3.40, 1.06}}, {{-3.52, 0.90}}, {{-3.55, 0.90}}, {{-3.43, 1.085}}, {{-3.21, 1.162}}, {{-2.92, 1.180}}), 1.09, 1.76, 0.);
    across(half, c, RUBBER, THE(D2s, {{-3.545, 0.92}}, {{-3.56, 0.62}}, {{-3.545, 0.62}}, {{-3.53, 0.92}}), 1.10, 1.75, 0.);
    across(half, c, PAINT, THE(D2s, {{3.38, 1.150}}, {{3.44, 1.12}}, {{3.50, 0.98}}, {{3.53, 0.98}}, {{3.48, 1.14}}, {{3.38, 1.185}}), 1.09, 1.76, 0.);
    across(half, c, RUBBER, THE(D2s, {{3.505, 1.0}}, {{3.515, 0.62}}, {{3.53, 0.62}}, {{3.522, 1.0}}), 1.10, 1.75, 0.);
    skirts(half);
    // Blocks of armour on the glacis and the nose.
    D3 up = dunit(d3(0., -0.395, 1.54));
    Stand g = stand_along(d3(0., -2.70, 1.2425), up, d3(1., 0., 0.));
    carrier_plate(half, c, stand_move(g, d3(0.36, -0.25, 0.)), drawn_boxed(mem, -0.335, -0.40, 0.335, 0.32, 0.03), 0.050, 0.20);
    // Lamps in guards, one lit and one amber; an eye to tow by on the nose and at the back.
    Stand lamp = upright(d3(0.84, -3.02, 1.235), d3(0., -1., 0.));
    bow_box(half, c, PAINT, d3(0.72, -3.00, 1.13), d3(0.97, -2.87, 1.32), 0.012);
    gear_bowl(half, c, stand_move(lamp, d3(-0.04, 0., 0.)), 0.062, LAMP);
    gear_bowl(half, c, stand_move(lamp, d3(0.075, -0.015, 0.)), 0.034, AMBER);
    FOR(double, x, 0.70, 0.845, 0.99) bow_pipe(half, c, STEEL, THE(D3s, {{x, -3.06, 1.10}}, {{x, -3.12, 1.13}}, {{x, -3.12, 1.32}}, {{x, -3.04, 1.36}}, {{x, -2.86, 1.335}}, {{x, -2.72, 1.235}}), 0.011, true);
    bow_pipe(half, c, STEEL, THE(D3s, {{0.70, -3.12, 1.25}}, {{0.99, -3.12, 1.25}}), 0.011, false);
    shackle(half, c, d3(0.68, -3.36, 0.84), -1.);
    shackle(half, c, d3(0.72, 3.40, 0.82), 1.);
    // Bins on the shelf over the track, a rope along it, a bracket for tools.
    FOR(D2, q, {{-1.55, -0.62}}, {{0.62, 1.52}}) {
        bow_box(half, c, PAINT, d3(1.40, q.c[0], ROOF - 0.01), d3(1.71, q.c[1], ROOF + 0.15), 0.014);
        bow_box(half, c, PAINT, d3(1.39, q.c[0] - 0.01, ROOF + 0.14), d3(1.72, q.c[1] + 0.01, ROOF + 0.165), 0.008);
        FOR(double, t, 0.25, 0.75) bow_box(half, c, STEEL, d3(1.712, mix(q.c[0], q.c[1], t) - 0.025, ROOF + 0.09), d3(1.728, mix(q.c[0], q.c[1], t) + 0.025, ROOF + 0.155), 0.004);
    }
    // Red lamps behind.
    bow_box(half, c, PAINT, d3(1.16, 3.42, 1.21), d3(1.40, 3.53, 1.38), 0.012);
    FOR(D2, q, {{1.225, 0.}}, {{1.335, 1.}}) shell_turned(craft_on(half, c, q.c[1] > 0. ? AMBER : RED), upright(d3(q.c[0], 3.53, 1.295), d3(0., 1., 0.)), THE(D2s, {{0.044, 0.}}, {{0.044, 0.016}}, {{0.03, 0.024}}, {{0., 0.026}}), 16);
    bow_both(b, half);
    // A ridge that keeps water off the driver.
    FOR(double, s, -1., 1.) shell_swept(craft_on(b, c, PAINT), THE(D3s, stand_of(g, d3(0., 0.16, 0.03)), stand_of(g, d3(s * 0.98, 0.40, 0.03))), drawn_boxed(mem, -0.008, -0.035, 0.008, 0.045, 0.003), up, false);
    // The driver's lid with three blocks of glass before it.
    Stand d = stand_at(d3(0.46, -1.52, ROOF));
    craft_bone(b, "hatch_driver", c, d3(0.46, -1.24, ROOF + 0.05), d3(1., 0., 0.));
    shell_hoop(craft_on(b, c, STEEL), d, THE(D2s, {{0.335, 0.}}, {{0.335, 0.026}}, {{0.30, 0.030}}, {{0.295, 0.}}), 32);
    shell_turned(craft_on(b, c, TRIM), d, THE(D2s, {{0.297, 0.002}}, {{0.297, 0.006}}, {{0., 0.007}}), 32);
    carrier_hatch(b, "hatch_driver", stand_move(d, d3(0., 0., 0.020)), 0.295, true);
    for (int i = -1; i <= 1; i++) {
        Stand p = stand_move(stand_turn(d, 2, i * 30.), d3(0., -0.39, 0.));
        shell_block(craft_on(b, c, PAINT), p, d3(-0.095, -0.05, -0.02), d3(0.095, 0.05, 0.085), 0.012);
        shell_block(craft_on(b, c, GLASS), p, d3(-0.072, -0.056, 0.022), d3(0.072, -0.044, 0.070), 0.003);
    }
    craft_point(b, "seat_driver", c, d3(0.46, -1.45, 0.75), d3(0., 0., 0.));
    // The engine's deck: two fans under rings of bars, long gratings, lids with handles.
    FOR(double, x, -0.56, 0.56) {
        Stand f = stand_at(d3(x, 2.86, ROOF));
        shell_hoop(craft_on(b, c, PAINT), f, THE(D2s, {{0.43, -0.01}}, {{0.43, 0.035}}, {{0.415, 0.045}}, {{0.375, 0.045}}, {{0.37, 0.}}), 40);
        shell_turned(craft_on(b, c, TRIM), f, THE(D2s, {{0.374, 0.001}}, {{0.374, 0.005}}, {{0., 0.006}}), 32);
        FOR(double, r, 0.08, 0.145, 0.21, 0.275, 0.335) shell_hoop(craft_on(b, c, STEEL), f, THE(D2s, {{r + 0.010, 0.022}}, {{r + 0.010, 0.036}}, {{r - 0.010, 0.036}}, {{r - 0.010, 0.022}}, {{r + 0.010, 0.022}}), 32);
        for (int i = 0; i < 3; i++) shell_block(craft_on(b, c, STEEL), stand_turn(f, 2, 60. * i + 30.), d3(-0.375, -0.012, 0.016), d3(0.375, 0.012, 0.030), 0.);
        for (int i = 0; i < 7; i++) shell_block(craft_on(b, c, STEEL), stand_turn(stand_move(stand_turn(f, 2, 360. / 7. * i), d3(0.20, 0., 0.011)), 0, 14.), d3(-0.14, -0.05, -0.0015), d3(0.15, 0.05, 0.0015), 0.);
        bow_box(b, c, PAINT, d3(x - 0.42, 1.60, ROOF - 0.01), d3(x + 0.42, 2.36, ROOF + 0.030), 0.012);
        bow_pipe(b, c, STEEL, THE(D3s, {{x - 0.08, 1.70, ROOF + 0.02}}, {{x - 0.07, 1.70, ROOF + 0.07}}, {{x + 0.07, 1.70, ROOF + 0.07}}, {{x + 0.08, 1.70, ROOF + 0.02}}), 0.010, true);
        FOR(double, y, 1.68, 2.28) FOR(double, e, -0.36, 0.36) shell_stud(craft_on(b, c, PAINT), d3(x + e, y, ROOF + 0.030), d3(0., 0., 1.), 0.016, 6);
    }
    FOR(double, x, -1.24, 1.24) grating(b, c, (Stand){d3(x, 2.36, ROOF), d3(0., 1., 0.), d3(-1., 0., 0.), d3(0., 0., 1.)}, 0.72, 0.13, 7, 35.);
    // Its back: hot air through slats, a box with a telephone, a coupling.
    Stand back = stand_along(d3(0., 3.425, 1.08), d3(0., 0.993, -0.114), d3(-1., 0., 0.));
    FOR(double, x, -0.66, 0.66) grating(b, c, stand_move(back, d3(x, 0.10, 0.)), 0.34, 0.15, 8, -40.);
    bow_box(b, c, PAINT, d3(-0.16, 3.38, 1.02), d3(0.16, 3.53, 1.34), 0.015);
    bow_box(b, c, STEEL, d3(-0.12, 3.525, 1.29), d3(-0.06, 3.545, 1.31), 0.004);
    shell_slab(craft_on(b, c, STEEL), stand_axle(d3(0., 3.36, 0.80)), drawn_round(mem, THE(D3s, {{0., -0.10, 0.02}}, {{0.20, -0.07, 0.05}}, {{0.20, 0.03, 0.05}}, {{0.0, 0.10, 0.02}}), 4), -0.07, 0.07, 0.012);
    // A steel rope along its right side, tools along the left.
    D3s rope = drawn_curve(mem, THE(D3s, {{-1.24, -1.80, ROOF + 0.02}}, {{-1.22, -1.0, ROOF + 0.02}}, {{-1.25, 0.2, ROOF + 0.02}}, {{-1.23, 1.3, ROOF + 0.02}}, {{-1.12, 1.45, ROOF + 0.02}}, {{-1.05, 1.32, ROOF + 0.02}}, {{-1.10, 0.9, ROOF + 0.02}}), 14);
    shell_tube_by(craft_on(b, c, STEEL), carrier_walked3(mem, rope, 0.03), (Along){strand, NULL}, 7);
    FOR(double, y, -1.55, -0.2, 1.05) bow_box(b, c, STEEL, d3(-1.275, y - 0.025, ROOF - 0.005), d3(-1.195, y + 0.025, ROOF + 0.045), 0.006);
    shell_tube(craft_on(b, c, WOOD), THE(D3s, {{1.18, 0.55, ROOF + 0.04}}, {{1.18, 1.60, ROOF + 0.04}}), 0.018, 8);
    shell_slab(craft_on(b, c, STEEL), (Stand){d3(1.18, 0.42, ROOF + 0.04), d3(0., 1., 0.), d3(-1., 0., 0.), d3(0., 0., 1.)}, drawn_round(mem, THE(D3s, {{-0.24, -0.10, 0.07}}, {{0.10, -0.11, 0.03}}, {{0.15, 0., 0.}}, {{0.10, 0.11, 0.03}}, {{-0.24, 0.10, 0.07}}), 3), -0.004, 0.004, 0.);
    FOR(double, y, 0.70, 1.45) bow_box(b, c, STEEL, d3(1.15, y - 0.02, ROOF - 0.005), d3(1.21, y + 0.02, ROOF + 0.062), 0.006);
    // Spare links on the nose.
    Stand nose = stand_along(d3(0., -3.23, 0.73), d3(0., -0.694, -0.72), d3(1., 0., 0.));
    for (int i = -1; i <= 1; i++) {
        shell_block(craft_on(b, c, STEEL), stand_move(nose, d3(0.19 * i, 0., 0.045)), d3(-0.075, -0.25, -0.03), d3(0.075, 0.25, 0.018), 0.010);
        FOR(double, y, -0.13, 0.13) shell_block(craft_on(b, c, RUBBER), stand_move(nose, d3(0.19 * i, y, 0.06)), d3(-0.062, -0.10, 0.), d3(0.062, 0.10, 0.022), 0.006);
    }
    shell_block(craft_on(b, c, STEEL), stand_move(nose, d3(0., 0., 0.072)), d3(-0.34, -0.018, -0.07), d3(0.34, 0.018, 0.016), 0.004);
}

// ---- turret
typedef struct { D2 at; double side, front; } Corner;
LIST(Corner, Corners);
/// Its outline on the left from the gun back, at a height; how far each corner comes in up there.
static Corners corners(Mem *mem) {
    return KEPT(mem, Corners, {{{0.30, -1.20}}, 0., 0.55}, {{{0.46, -1.22}}, 0.02, 0.62}, {{{1.36, -0.62}}, 0.24, 0.44}, {{{1.46, -0.25}}, 0.22, 0.12}, {{{1.46, 0.80}}, 0.18, 0.}, {{{1.26, 1.55}}, 0.12, -0.08}, {{{1.20, 2.12}}, 0.08, -0.10});
}
static D3s turret_ring(Mem *mem, Corners c, double z, double k) {
    D3s o = {0};
    EACH(Corner, q, c) PUSH(mem, o, d3(q.at.c[0] - q.side * k, RING_Y + q.at.c[1] + q.front * k, ROOF + z));
    for (size_t j = c.n; j--;) { D3 p = AT(o, j); PUSH(mem, o, d3(-p.c[0], p.c[1], p.c[2])); }
    return o;
}
static void turret(Craft *b) {
    Mem *mem = b->mem;
    const char *t = "turret";
    D3 o = d3(0., RING_Y, ROOF);
    craft_bone(b, t, "chassis", o, d3(0., 0., 1.));
    shell_turned(craft_on(b, "chassis", STEEL), stand_at(o), THE(D2s, {{1.06, -0.01}}, {{1.06, 0.035}}, {{1.0, 0.045}}, {{0., 0.045}}), 48);
    Corners c = corners(mem);
    shell_loft(craft_on(b, t, PAINT), THE(Rings, turret_ring(mem, c, 0.055, 0.10), turret_ring(mem, c, 0.075, 0.03), turret_ring(mem, c, 0.24, 0.), turret_ring(mem, c, 0.60, 0.92), turret_ring(mem, c, 0.625, 1.02)), true, true, true);
    double top = ROOF + 0.625;
    // Blocks on the cheeks and flanks, each a plate on the slope between two rings.
    Craft *half = craft_half(b);
    D3s lo = turret_ring(mem, c, 0.25, 0.028), hi = turret_ring(mem, c, 0.59, 0.89);
    FOR(size_t, i, 1, 2, 3, 4) {
        size_t parts = i == 1 ? 2 : i == 3 ? 2 : 1;
        for (size_t k = 0; k < parts; k++) {
            double t0 = (double)k / (double)parts, t1 = (double)(k + 1) / (double)parts;
            D3 a = dlerp(AT(lo, i), AT(lo, i + 1), t0), e = dlerp(AT(lo, i), AT(lo, i + 1), t1), f = dlerp(AT(hi, i), AT(hi, i + 1), t1), g = dlerp(AT(hi, i), AT(hi, i + 1), t0);
            D3 mid = dmul(dadd(dadd(a, e), dadd(f, g)), 0.25), n = dunit(dcross(dsub(f, a), dsub(g, e)));
            Stand s = stand_along(mid, n, dsub(e, a));
            D2s l = {0};
            FOR(D3, p, a, e, f, g) { D3 d = dsub(p, mid); PUSH(mem, l, d2(ddot(d, s.x), ddot(d, s.y))); }
            D2s in = {0};
            EACH(D2, q, l) { double far = hypot(q.c[0], q.c[1]); PUSH(mem, in, d2(q.c[0] * (1. - 0.028 / far), q.c[1] * (1. - 0.028 / far))); }
            carrier_plate(half, t, s, in, i < 3 ? 0.085 : 0.045, 0.24);
        }
    }
    // Pots for smoke, two rows of four.
    for (size_t r = 0; r < 2; r++) for (size_t i = 0; i < 4; i++) {
        double a = radians(18. + 17. * (double)i);
        Stand s = stand_along(d3(1.46 + 0.020 * (double)i, RING_Y + 0.16 + 0.125 * (double)i, ROOF + 0.22 + 0.13 * (double)r), d3(sin(a) * 0.9, -cos(a) * 0.9, 0.50), d3(0., 0., 1.));
        shell_hoop(craft_on(half, t, STEEL), s, THE(D2s, {{0.047, -0.02}}, {{0.047, 0.19}}, {{0.040, 0.195}}, {{0.038, 0.05}}), 14);
        shell_turned(craft_on(half, t, TRIM), s, THE(D2s, {{0.040, 0.15}}, {{0.040, 0.158}}, {{0., 0.162}}), 14);
        shell_turned(craft_on(half, t, STEEL), s, THE(D2s, {{0.030, -0.05}}, {{0.030, -0.021}}, {{0.044, -0.020}}, {{0.044, -0.012}}, {{0., -0.010}}), 14);
    }
    shell_block(craft_on(half, t, PAINT), stand_turn(stand_at(d3(1.43, RING_Y + 0.33, ROOF + 0.24)), 2, -8.), d3(-0.09, -0.24, -0.06), d3(0.035, 0.24, 0.20), 0.012);
    // A bin along the back of its side, rails to hold and tie to.
    Stand bin = stand_turn(stand_at(d3(1.27, RING_Y + 1.72, ROOF + 0.32)), 2, 7.);
    shell_block(craft_on(half, t, PAINT), bin, d3(-0.06, -0.36, -0.19), d3(0.16, 0.36, 0.19), 0.016);
    shell_block(craft_on(half, t, PAINT), bin, d3(-0.06, -0.375, 0.17), d3(0.175, 0.375, 0.205), 0.010);
    FOR(double, y, -0.22, 0.22) shell_block(craft_on(half, t, STEEL), stand_move(bin, d3(0.16, y, 0.13)), d3(-0.004, -0.03, -0.05), d3(0.018, 0.03, 0.07), 0.005);
    FOR(double, y, -0.35, 0.45) bow_pipe(half, t, STEEL, THE(D3s, {{1.22, RING_Y + y, top - 0.02}}, {{1.235, RING_Y + y + 0.02, top + 0.06}}, {{1.235, RING_Y + y + 0.38, top + 0.06}}, {{1.22, RING_Y + y + 0.40, top - 0.02}}), 0.011, true);
    bow_both(b, half);
    // ---- the gun: a mantlet, a barrel in its sleeve, what clears it of smoke, a mirror at its mouth
    D3 pin = d3(0., RING_Y - 0.86, ROOF + 0.33);
    craft_bone(b, "gun", t, pin, d3(1., 0., 0.));
    Stand g = {pin, d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)};
    across(b, "gun", PAINT, THE(D2s, {{pin.c[1] - 0.62, pin.c[2] - 0.13}}, {{pin.c[1] - 0.05, pin.c[2] - 0.235}}, {{pin.c[1] + 0.12, pin.c[2] - 0.20}}, {{pin.c[1] + 0.12, pin.c[2] + 0.18}}, {{pin.c[1] - 0.10, pin.c[2] + 0.225}}, {{pin.c[1] - 0.62, pin.c[2] + 0.13}}), -0.275, 0.275, 0.022);
    size_t n = craft_sides(b, 28, 4);
    shell_turned(craft_on(b, "gun", RUBBER), g, THE(D2s, {{0.155, 0.58}}, {{0.155, 0.66}}, {{0.145, 0.70}}, {{0.150, 0.72}}, {{0.138, 0.77}}, {{0.142, 0.79}}, {{0.120, 0.85}}), n);
    shell_turned(craft_on(b, "gun", PAINT), g, THE(D2s, {{0.108, 0.80}}, {{0.104, 1.55}}, {{0.110, 1.555}}, {{0.110, 1.60}}, {{0.104, 1.605}}, {{0.102, 2.10}}, {{0.118, 2.13}}, {{0.132, 2.20}}, {{0.134, 2.72}}, {{0.118, 2.80}}, {{0.098, 2.83}},
        {{0.095, 3.55}}, {{0.101, 3.555}}, {{0.101, 3.60}}, {{0.095, 3.605}}, {{0.091, 4.40}}, {{0.084, 4.42}}), n);
    shell_hoop(craft_on(b, "gun", STEEL), g, THE(D2s, {{0.080, 4.40}}, {{0.080, 4.80}}, {{0.088, 4.81}}, {{0.088, 4.90}}, {{0.083, 4.915}}, {{0.064, 4.915}}, {{0.060, 4.905}}, {{0.060, 4.62}}), n);
    shell_turned(craft_on(b, "gun", TRIM), g, THE(D2s, {{0.0605, 4.62}}, {{0.0605, 4.625}}, {{0., 4.626}}), n);
    shell_block(craft_on(b, "gun", STEEL), stand_move(g, d3(0., 0.088, 4.84)), d3(-0.022, -0.004, -0.03), d3(0.022, 0.040, 0.03), 0.006);
    craft_point(b, "muzzle", "gun", stand_of(g, d3(0., 0., 4.92)), d3(90., 0., 0.));
    // Beside it a machine gun's mouth, over it a hole to look through.
    shell_hoop(craft_on(b, "gun", STEEL), stand_move(g, d3(0.205, 0.02, 0.)), THE(D2s, {{0.030, 0.56}}, {{0.030, 0.72}}, {{0.024, 0.725}}, {{0.018, 0.72}}, {{0.018, 0.60}}), 14);
    shell_turned(craft_on(b, "gun", TRIM), stand_move(g, d3(0.205, 0.02, 0.)), THE(D2s, {{0.0185, 0.66}}, {{0.0185, 0.664}}, {{0., 0.665}}), 12);
    craft_point(b, "muzzle_2", "gun", stand_of(g, d3(0.205, 0.02, 0.73)), d3(90., 0., 0.));
    // ---- its roof: the gunner's sight behind a door, a sight that turns, two lids, a machine gun on a ring, a mast
    Stand s = stand_at(d3(-0.66, RING_Y - 0.16, top));
    shell_block(craft_on(b, t, PAINT), s, d3(-0.20, -0.26, -0.02), d3(0.20, 0.28, 0.22), 0.028);
    shell_block(craft_on(b, t, TRIM), s, d3(-0.16, -0.266, 0.03), d3(0.16, -0.255, 0.185), 0.004);
    shell_block(craft_on(b, t, GLASS), s, d3(-0.145, -0.275, 0.045), d3(-0.01, -0.262, 0.170), 0.003);
    shell_block(craft_on(b, t, GLASS), s, d3(0.01, -0.275, 0.045), d3(0.145, -0.262, 0.170), 0.003);
    Stand h = stand_at(d3(0.02, RING_Y + 0.42, top));
    craft_bone(b, "sight", t, h.o, d3(0., 0., 1.));
    shell_turned(craft_on(b, t, PAINT), h, THE(D2s, {{0.16, -0.02}}, {{0.16, 0.035}}, {{0.13, 0.05}}, {{0.13, 0.095}}, {{0., 0.096}}), 24);
    shell_slab(craft_on(b, "sight", PAINT), stand_move(h, d3(0., 0., 0.10)), drawn_round(mem, THE(D3s, {{-0.12, -0.13, 0.03}}, {{0.12, -0.13, 0.03}}, {{0.13, 0.12, 0.06}}, {{-0.13, 0.12, 0.06}}), 4), 0., 0.29, 0.02);
    shell_block(craft_on(b, "sight", TRIM), stand_move(h, d3(0., -0.13, 0.10)), d3(-0.095, -0.004, 0.09), d3(0.095, 0.006, 0.25), 0.003);
    shell_block(craft_on(b, "sight", GLASS), stand_move(h, d3(0., -0.13, 0.10)), d3(-0.082, -0.011, 0.103), d3(0.082, -0.002, 0.237), 0.003);
    FOR(double, x, -0.56, 0.56) {
        bool boss = x < 0.;
        Stand f = stand_at(d3(x, RING_Y + (boss ? 0.70 : 0.62), top));
        const char *lid = boss ? "hatch_commander" : "hatch_loader";
        shell_turned(craft_on(b, t, PAINT), f, THE(D2s, {{0.40, -0.02}}, {{0.40, 0.05}}, {{0.375, 0.075}}, {{0.335, 0.08}}, {{0.325, 0.02}}), 36);
        shell_turned(craft_on(b, t, TRIM), f, THE(D2s, {{0.328, 0.018}}, {{0.328, 0.022}}, {{0., 0.023}}), 32);
        craft_bone(b, lid, t, d3(x, f.o.c[1] + 0.30, top + 0.115), d3(1., 0., 0.));
        carrier_hatch(b, lid, stand_move(f, d3(0., 0., 0.072)), 0.31, true);
        for (int i = 0; i < (boss ? 6 : 1); i++) {
            Stand p = stand_move(stand_turn(f, 2, boss ? 52. * i - 130. : 0.), d3(0., -0.385, 0.06));
            shell_block(craft_on(b, t, PAINT), p, d3(-0.085, -0.045, -0.06), d3(0.085, 0.05, 0.060), 0.012);
            shell_block(craft_on(b, t, GLASS), p, d3(-0.064, -0.051, 0.002), d3(0.064, -0.040, 0.046), 0.003);
        }
    }
    craft_point(b, "seat_commander", t, d3(-0.56, RING_Y + 0.70, ROOF + 0.05), d3(0., 0., 0.));
    craft_point(b, "seat_loader", t, d3(0.56, RING_Y + 0.62, ROOF + 0.05), d3(0., 0., 0.));
    Stand m = stand_at(d3(0.56, RING_Y + 0.16, top + 0.08));
    craft_bone(b, "machine_gun", t, m.o, d3(0., 0., 1.));
    shell_turned(craft_on(b, t, STEEL), stand_at(d3(0.56, RING_Y + 0.16, top)), THE(D2s, {{0.05, -0.01}}, {{0.05, 0.02}}, {{0.026, 0.04}}, {{0.026, 0.085}}, {{0., 0.086}}), 14);
    const char *mg = "machine_gun";
    shell_turned(craft_on(b, mg, STEEL), m, THE(D2s, {{0.020, 0.}}, {{0.020, 0.10}}, {{0.034, 0.105}}, {{0.034, 0.13}}, {{0., 0.131}}), 12);
    Stand r = {dadd(m.o, d3(0., 0., 0.17)), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)};
    shell_block(craft_on(b, mg, STEEL), r, d3(-0.036, -0.055, -0.36), d3(0.036, 0.055, 0.16), 0.008);
    shell_block(craft_on(b, mg, STEEL), r, d3(-0.026, 0.05, -0.20), d3(0.026, 0.074, 0.10), 0.006);
    shell_turned(craft_on(b, mg, STEEL), r, THE(D2s, {{0.028, 0.14}}, {{0.028, 0.50}}, {{0.016, 0.52}}, {{0.014, 1.02}}, {{0.021, 1.03}}, {{0.021, 1.12}}, {{0.008, 1.125}}), 12);
    FOR(double, x, -0.055, 0.055) bow_pipe(b, mg, STEEL, THE(D3s, stand_of(r, d3(x * 0.5, 0.0, -0.36)), stand_of(r, d3(x, 0.01, -0.42)), stand_of(r, d3(x, 0.05, -0.43)), stand_of(r, d3(x, -0.06, -0.44))), 0.010, true);
    shell_block(craft_on(b, mg, SECOND), r, d3(0.05, -0.10, -0.12), d3(0.17, 0.06, 0.09), 0.010);
    for (int i = 0; i < 6; i++) shell_rod(craft_on(b, mg, METAL), stand_of(r, d3(0.030 + 0.012 * i, 0.064 - 0.002 * i * i, -0.05)), stand_of(r, d3(0.030 + 0.012 * i, 0.064 - 0.002 * i * i, 0.05)), 0.0055, 6);
    craft_point(b, "muzzle_3", mg, stand_of(r, d3(0., 0., 1.13)), d3(90., 0., 0.));
    FOR(D3, p, {{-0.98, 1.86, 1.5}}, {{0.98, 1.86, 1.1}}) {
        shell_turned(craft_on(b, t, TRIM), stand_at(d3(p.c[0], RING_Y + p.c[1], top)), THE(D2s, {{0.050, -0.01}}, {{0.050, 0.05}}, {{0.026, 0.09}}, {{0.022, 0.18}}, {{0.012, 0.19}}), 12);
        shell_tube(craft_on(b, t, TRIM), THE(D3s, {{p.c[0], RING_Y + p.c[1], top + 0.18}}, {{p.c[0], RING_Y + p.c[1] + 0.02, top + 0.18 + p.c[2] * 0.5}}, {{p.c[0], RING_Y + p.c[1] + 0.09, top + 0.18 + p.c[2]}}), 0.0065, 6);
    }
    Stand w = stand_at(d3(0.0, RING_Y + 1.90, top));
    shell_turned(craft_on(b, t, STEEL), w, THE(D2s, {{0.035, -0.01}}, {{0.035, 0.03}}, {{0.014, 0.05}}, {{0.012, 0.42}}, {{0.030, 0.43}}, {{0.030, 0.50}}, {{0.018, 0.515}}, {{0., 0.516}}), 12);
    // Doors over the shells in its back, and a rack behind it.
    FOR(double, x, -0.40, 0.40) bow_box(b, t, PAINT, d3(x - 0.36, RING_Y + 1.18, top - 0.01), d3(x + 0.36, RING_Y + 1.74, top + 0.022), 0.010);
    FOR(double, x, -0.40, 0.40) FOR(double, y, 1.26, 1.66) FOR(double, e, -0.30, 0.30) shell_stud(craft_on(b, t, PAINT), d3(x + e, RING_Y + y, top + 0.022), d3(0., 0., 1.), 0.014, 6);
    carrier_basket(b, t, d3(0., RING_Y + 2.38, ROOF + 0.20), d3(1.08, 0.26, 0.34));
    FOR(double, x, -0.8, 0., 0.8) bow_pipe(b, t, STEEL, THE(D3s, {{x, RING_Y + 2.02, ROOF + 0.16}}, {{x, RING_Y + 2.62, ROOF + 0.20}}), 0.014, false);
    carrier_jerry(b, t, stand_at(d3(0.62, RING_Y + 2.46, ROOF + 0.21)));
    craft_point(b, "exhaust", "chassis", d3(0., 3.60, 1.15), d3(-90., 0., 0.));
}

void tank_whole(Craft *b) {
    craft_bone(b, "chassis", "root", d3(0., 0., 0.85), d3(0., 0., 1.));
    // Wheels and tracks do not hang on the hull, which rocks on them.
    craft_bone(b, "running", "root", d3(0., 0., 0.), d3(0., 0., 1.));
    hull(b);
    running(b);
    turret(b);
}
