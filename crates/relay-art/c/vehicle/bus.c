// A bus of a town: one low floor from end to end, doors on the right that swing out in pairs, a place for who drives, seats and poles.
#include "vehicle/roll.h"

static const char *const C = "chassis";
static const double FLOOR_Z = 0.36, FOOT = 0.30, BELT = 1.16, W = 1.26, FRONT = -5.75, REAR = 5.75, AXLE0 = -3.05, AXLE1 = 2.95, R = 0.48;
static const double DOOR[2][2] = {{-5.10, -3.92}, {-0.60, 0.72}};

static double lean(double z) { return 0.04 + 0.17 * power(within((z - 1.0) / 2.0, 0., 1.), 2); }
static D2s place_of(Mem *mem, const Walls *k, double s, double y0, double y1, double z0, double z1, double r) {
    double a = s * bow_side(k, y0), e = s * bow_side(k, y1);
    return bow_pane(mem, k, d2(least(a, e), most(a, e)), d2(z0, z1), r);
}
/// A piece of a side below the belt with half a wheel's arch cut out of its foot.
static D2s arched(Mem *mem, const Walls *k, double s, double y0, double y1, double z1, double at, double r) {
    D2s o = {0};
    double low = bow_up(k, FOOT);
    PUSH(mem, o, d2(s * bow_side(k, y0), low));
    for (int i = 0; i <= 18; i++) {
        double a = PI * (1. - i / 18.), y = at + r * cos(a), z = R + 0.02 + r * sin(a);
        if (!i) PUSH(mem, o, d2(s * bow_side(k, y), low));
        PUSH(mem, o, d2(s * bow_side(k, y), bow_up(k, z)));
        if (i == 18) PUSH(mem, o, d2(s * bow_side(k, y), low));
    }
    PUSH(mem, o, d2(s * bow_side(k, y1), low));
    PUSH(mem, o, d2(s * bow_side(k, y1), bow_up(k, z1)));
    PUSH(mem, o, d2(s * bow_side(k, y0), bow_up(k, z1)));
    return s > 0. ? o : drawn_reversed(mem, o);
}

void bus_sign(Craft *b, const char *bone, Surf s, D2 mid, const uint8_t (*letters)[7], size_t n, double dot) {
    for (size_t c = 0; c < n; c++) for (int r = 0; r < 7; r++) for (int i = 0; i < 5; i++) if (letters[c][r] >> (4 - i) & 1) {
        D2 q = d2(mid.c[0] + dot * (6.3 * ((double)c - (double)(n - 1) / 2.) + i - 2), mid.c[1] + dot * 1.04 * (3 - r));
        D3 way = surf_way(s, q);
        shell_turned(craft_on(b, bone, AMBER), stand_along(dmad(s.f(s.of, q), way, -0.010), way, d3(1., 0., 0.)), THE(D2s, {{dot * 0.39, 0.}}, {{dot * 0.39, 0.003}}, {{0., 0.0035}}), 6);
    }
}

static void body(Craft *b) {
    Mem *mem = b->mem;
    Walls k = {.plan = bow_new(mem, THE(D3s, {{0., FRONT, 0.}}, {{0.55, FRONT, 2.2}}, {{1.02, FRONT + 0.09, 0.6}}, {{W, FRONT + 0.45, 0.55}}, {{W, REAR, 0.30}}, {{0., REAR, 0.}}), false),
        .wall = bow_new(mem, THE(D3s, {{0.03, FOOT, 0.}}, {{0., 0.70, 0.8}}, {{0., 1.6, 3.}}, {{0.04, 2.88, 0.20}}, {{0.19, 3.02, 0.}}), false), .front = lean, .deep = 0.55};
    Surf s = bow_walls(&k);
    Lay l = craft_lay(b, 0.16);
    l.gap = 0.0008;
    double top = bow_wall_at(&k, d2(0., k.wall.all)).c[2] - 0.001, z0 = 1.24, z1 = 2.46, a0 = FRONT + 0.62, a1 = REAR - 0.32;
    Lay dark = l;
    dark.out = -0.003; dark.deep = 0.03;
    FOR(double, m, 1., -1.) {
        // The lengths of a side between its doors.
        Reals cuts = {0};
        PUSH(mem, cuts, a0);
        if (m < 0.) for (int i = 0; i < 2; i++) { PUSH(mem, cuts, DOOR[i][0]); PUSH(mem, cuts, DOOR[i][1]); }
        PUSH(mem, cuts, a1);
        for (size_t i = 0; i + 1 < cuts.n; i += 2) {
            double a = AT(cuts, i), e = AT(cuts, i + 1);
            if (e - a < 0.4) { shell_panel(craft_on(b, C, PAINT), s, place_of(mem, &k, m, a, e, FOOT, top, 0.), (Outlines){0}, l); continue; }
            double w0 = a + 0.10, w1 = e - (i + 2 < cuts.n ? 0.10 : 0.34);
            D2s hole = place_of(mem, &k, m, w0, w1, z0, z1, 0.10);
            shell_panel(craft_on(b, C, PAINT), s, place_of(mem, &k, m, a, e, BELT, top, 0.), THE(Outlines, hole), l);
            size_t n = place(most(round((w1 - w0) / 1.45), 1.));
            Outlines eyes = {0};
            for (size_t j = 0; j < n; j++) PUSH(mem, eyes, place_of(mem, &k, m, mix(w0, w1, (double)j / (double)n) + 0.030, mix(w0, w1, (double)(j + 1) / (double)n) - 0.030, z0 + 0.03, z1 - 0.03, 0.08));
            shell_panel(craft_on(b, C, TRIM), s, hole, eyes, dark);
            for (size_t j = 0; j < n; j++) {
                shell_panel(craft_on(b, C, GLASS), s, car_drawn_in(mem, s, AT(eyes, j), -0.004), (Outlines){0}, (Lay){.step = craft_step(b, 0.4), .out = -0.009});
                // A flap to open over each second one.
                if (j % 2 == 0) { double y = mix(w0, w1, ((double)j + 0.5) / (double)n); FOR(double, z, 2.06) bow_box(b, C, TRIM, d3(m * (W - 0.018) - 0.012, y - 0.62, z), d3(m * (W - 0.018) + 0.012, y + 0.62, z + 0.028), 0.004); bow_box(b, C, TRIM, d3(m * (W - 0.03) - 0.02, y - 0.05, 2.03), d3(m * (W - 0.03) + 0.02, y + 0.05, 2.055), 0.004); }
            }
            // Below, cut round a wheel where there is one.
            double from = a;
            FOR(double, w, AXLE0, AXLE1) {
                if (w < a || w > e) continue;
                double to = w + 0.95;
                shell_panel(craft_on(b, C, SECOND), s, arched(mem, &k, m, most(from, w - 0.95), least(to, e), BELT, w, 0.60), (Outlines){0}, l);
                if (w - 0.95 - from > 0.05) shell_panel(craft_on(b, C, SECOND), s, place_of(mem, &k, m, from, w - 0.95, FOOT, BELT, 0.), (Outlines){0}, l);
                from = least(to, e);
                // Its rim of rubber, a box behind it.
                D3s arch = {0};
                for (int j = 0; j <= 20; j++) { double t = PI * j / 20.; PUSH(mem, arch, d3(m * (W + 0.004), w - 0.59 * cos(t), R + 0.02 + 0.59 * sin(t))); }
                shell_swept(craft_on(b, C, TRIM), arch, drawn_boxed(mem, -0.03, -0.014, 0.03, 0.014, 0.006), d3(1., 0., 0.), false);
            }
            if (e - from > 0.05) {
                // Between the wheels in lids that open.
                size_t many = place(most(round((e - from) / 1.3), 1.));
                for (size_t j = 0; j < many; j++) shell_panel(craft_on(b, C, SECOND), s, place_of(mem, &k, m, mix(from, e, (double)j / (double)many), mix(from, e, (double)(j + 1) / (double)many), FOOT, BELT, 0.), (Outlines){0}, l);
            }
        }
        if (m > 0.) continue;
        for (int i = 0; i < 2; i++) {
            double y0 = DOOR[i][0], y1 = DOOR[i][1], mid = (y0 + y1) / 2.;
            shell_panel(craft_on(b, C, PAINT), s, place_of(mem, &k, m, y0, y1, 2.50, top, 0.), (Outlines){0}, l);
            bow_box(b, C, STEEL, d3(-W + 0.004, y0 + 0.01, FLOOR_Z - 0.06), d3(-W + 0.12, y1 - 0.01, FLOOR_Z - 0.004), 0.006);
            bow_box(b, C, AMBER, d3(-W - 0.002, y0 + 0.01, FLOOR_Z - 0.030), d3(-W + 0.010, y1 - 0.01, FLOOR_Z - 0.012), 0.);
            FOR(double, e, -1., 1.) {
                double a = e < 0. ? y0 + 0.010 : mid + 0.006, z = e < 0. ? mid - 0.006 : y1 - 0.010;
                const char *leaf = craft_name(mem, "door_%s_%d", i ? "middle" : "front", e < 0. ? 1 : 2);
                craft_bone(b, leaf, C, d3(-W, e < 0. ? a : z, 1.4), d3(0., 0., 1.));
                Lay d = l;
                d.back = true; d.deep = 0.030; d.out = -0.006;
                D2s o = place_of(mem, &k, m, a, z, FOOT + 0.02, 2.49, 0.03), eye = place_of(mem, &k, m, a + 0.045, z - 0.045, FOOT + 0.14, 2.42, 0.05);
                shell_panel(craft_on(b, leaf, TRIM), s, o, THE(Outlines, eye), d);
                shell_panel(craft_on(b, leaf, GLASS), s, car_drawn_in(mem, s, eye, -0.004), (Outlines){0}, (Lay){.step = craft_step(b, 0.4), .out = -0.015});
                double q = e < 0. ? z - 0.07 : a + 0.07;
                bow_pipe(b, leaf, AMBER, THE(D3s, {{-W + 0.04, q, 1.0}}, {{-W + 0.085, q, 1.02}}, {{-W + 0.085, q, 1.60}}, {{-W + 0.04, q, 1.62}}), 0.014, true);
            }
        }
    }
    // The face: a deep screen, a mask with lamps, what it says over them.
    double u = bow_side(&k, a0);
    D2s screen = drawn_round(mem, THE(D3s, {{-bow_face(&k, 1.10), bow_up(&k, 1.10), 0.12}}, {{bow_face(&k, 1.10), bow_up(&k, 1.10), 0.12}}, {{bow_face(&k, 1.10), bow_up(&k, 2.50), 0.12}}, {{-bow_face(&k, 1.10), bow_up(&k, 2.50), 0.12}}), 5);
    D2s sign = bow_pane(mem, &k, d2(-bow_face(&k, 0.86), bow_face(&k, 0.86)), d2(2.56, 2.84), 0.05), low = bow_pane(mem, &k, d2(-u, u), d2(FOOT, 0.62), 0.);
    Outlines lit = {0};
    FOR(double, m, -1., 1.) { double p = m * bow_face(&k, 0.66), q = m * bow_face(&k, 1.16); PUSH(mem, lit, bow_pane(mem, &k, d2(least(p, q), most(p, q)), d2(0.72, 0.92), 0.08)); }
    Lay fine = l;
    fine.step = craft_step(b, 0.10);
    shell_panel(craft_on(b, C, PAINT), s, bow_pane(mem, &k, d2(-u, u), d2(0.62, top), 0.), THE(Outlines, screen, sign, AT(lit, 0), AT(lit, 1)), fine);
    shell_panel(craft_on(b, C, SECOND), s, low, (Outlines){0}, fine);
    car_glaze(b, C, s, screen, 0.035, 0.16);
    Lay deep = fine;
    deep.out = -0.012;
    shell_panel(craft_on(b, C, TRIM), s, sign, (Outlines){0}, deep);
    static const uint8_t PARK[6][7] = {{31, 1, 2, 4, 8, 8, 8}, {0}, {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 20, 18, 17}, {17, 18, 20, 24, 20, 18, 17}};
    bus_sign(b, C, s, d2(0., bow_up(&k, 2.704)), PARK, 6, 0.026);
    EACH(D2s, o, lit) {
        double m = o_i ? 1. : -1.;
        shell_panel(craft_on(b, C, TRIM), s, o, (Outlines){0}, (Lay){.step = craft_step(b, 0.08), .out = -0.055, .r = 0.001, .deep = 0.004});
        shell_panel(craft_on(b, C, GLASS), s, o, (Outlines){0}, (Lay){.step = craft_step(b, 0.1), .out = -0.003});
        FOR(double, x, 0.77, 0.93, 1.07) {
            D2 q = d2(m * bow_face(&k, x), bow_up(&k, 0.82));
            D3 p = bow_wall_at(&k, q), n = surf_way(s, q);
            bow_lamp(b, C, stand_along(dmad(p, n, -0.050), dadd(n, d3(0., -1.2, 0.)), d3(1., 0., 0.)), x_i == 2 ? 0.045 : 0.066, x_i == 2 ? AMBER : LAMP);
        }
    }
    truck_wipers(b, C, s, THE(D2s, {{-0.06, 0.52}}, {{0.98, 0.52}}), bow_up(&k, 1.05), 0.95);
    car_plate(b, C, d3(0., bow_wall_at(&k, d2(0., bow_up(&k, 0.45))).c[1] - 0.004, 0.45), d3(0., -1., 0.), 1.);
    // Behind: a pane high up, a lid with slits over the engine, lamps one over the other.
    double all = bow_far(&k), r0 = bow_side(&k, a1), half = 2. * all - r0;
    D2s back = bow_pane(mem, &k, d2(all - 0.86, all + 0.86), d2(1.72, 2.48), 0.10), hatch = bow_pane(mem, &k, d2(all - 0.92, all + 0.92), d2(0.52, 1.50), 0.05);
    shell_panel(craft_on(b, C, PAINT), s, bow_pane(mem, &k, d2(r0, half), d2(FOOT, top), 0.), THE(Outlines, back, hatch), l);
    car_glaze(b, C, s, back, 0.035, 0.3);
    craft_bone(b, "hatch", C, d3(0., REAR - 0.02, 1.50), d3(1., 0., 0.));
    Lay lid = l;
    lid.back = true;
    shell_panel(craft_on(b, "hatch", SECOND), s, car_drawn_in(mem, s, hatch, 0.004), (Outlines){0}, lid);
    for (int i = 0; i < 10; i++) bow_box(b, "hatch", TRIM, d3(-0.78, REAR - 0.006, 0.62 + 0.055 * i), d3(0.78, REAR + 0.010, 0.645 + 0.055 * i), 0.003);
    bow_box(b, "hatch", TRIM, d3(-0.10, REAR - 0.004, 1.38), d3(0.10, REAR + 0.020, 1.41), 0.006);
    FOR(double, x, -1.06, 1.06) FOR(D2, q, {{0.98, 0.}}, {{1.17, 1.}}, {{1.36, 2.}}) {
        Stand f = stand_along(d3(x, REAR - 0.004, q.c[0]), d3(0., 1., 0.), d3(1., 0., 0.));
        shell_turned(craft_on(b, C, TRIM), f, THE(D2s, {{0.085, 0.}}, {{0.085, 0.008}}, {{0.072, 0.010}}), 22);
        shell_turned(craft_on(b, C, PICK(Stuff, q_i, RED, AMBER, RED)), f, THE(D2s, {{0.073, 0.004}}, {{0.070, 0.016}}, {{0.045, 0.023}}, {{0., 0.026}}), 22);
    }
    bow_box(b, C, TRIM, d3(-1.18, REAR - 0.02, 0.32), d3(1.18, REAR + 0.045, 0.46), 0.02);
    FOR(double, x, -0.7, 0.7) bow_box(b, C, RED, d3(x - 0.20, REAR + 0.03, 2.72), d3(x + 0.20, REAR - 0.05, 2.74), 0.);
    car_plate(b, C, d3(0., REAR + 0.050, 0.39), d3(0., 1., 0.), 0.9);
    bow_roof(b, C, PAINT, &k, 0.055, 0.5, (Outlines){0});
    // On the roof: what cools it, hatches.
    double z = 3.06;
    bow_box(b, C, SECOND, d3(-0.92, -2.6, z - 0.02), d3(0.92, 0.2, z + 0.22), 0.09);
    FOR(double, y, -2.05, -1.2, -0.35) FOR(double, x, -0.42, 0.42) {
        Stand f = stand_at(d3(x, y, z + 0.22));
        shell_hoop(craft_on(b, C, STEEL), f, THE(D2s, {{0.27, -0.01}}, {{0.27, 0.02}}, {{0.25, 0.024}}, {{0.245, 0.}}, {{0.27, -0.01}}), 28);
        shell_turned(craft_on(b, C, TRIM), f, THE(D2s, {{0.246, 0.001}}, {{0.246, 0.004}}, {{0., 0.005}}), 24);
        for (int i = 0; i < 4; i++) shell_block(craft_on(b, C, STEEL), stand_turn(f, 2, 45. * i), d3(-0.25, -0.007, 0.009), d3(0.25, 0.007, 0.018), 0.);
    }
    FOR(double, y, 1.6, 4.2) { bow_box(b, C, SECOND, d3(-0.42, y - 0.42, z - 0.02), d3(0.42, y + 0.42, z + 0.045), 0.02); }
    // Mirrors on arms before its corners.
    FOR(double, m, -1., 1.) {
        bow_pipe(b, C, TRIM, THE(D3s, {{m * 1.02, FRONT + 0.36, 2.62}}, {{m * 1.12, FRONT - 0.02, 2.66}}, {{m * 1.26, FRONT - 0.17, 2.60}}, {{m * 1.30, FRONT - 0.18, 2.42}}), 0.022, true);
        bow_box(b, C, TRIM, d3(m * 1.30 - 0.12, FRONT - 0.23, 1.98), d3(m * 1.30 + 0.12, FRONT - 0.13, 2.44), 0.035);
        bow_box(b, C, METAL, d3(m * 1.30 - 0.095, FRONT - 0.135, 2.02), d3(m * 1.30 + 0.095, FRONT - 0.1265, 2.40), 0.002);
    }
    FOR(double, m, -1., 1.) FOR(double, y, -1.8, 0.9, 4.6) if (m > 0. || y > -2.) bow_box(b, C, AMBER, d3(m * W - 0.008, y - 0.045, 1.085), d3(m * W + 0.010, y + 0.045, 1.115), 0.004);
}

static void seat(Craft *b, D3 at, double way) {
    Stand f = {at, d3(way, 0., 0.), d3(0., way, 0.), d3(0., 0., 1.)};
    gear_cushion(craft_on(b, C, CLOTH), stand_turn(stand_move(f, d3(0., 0., 0.43)), 0, 4.), d3(0.43, 0.42, 0.075), 5., craft_sides(b, 16, 8));
    Stand back = stand_turn(stand_move(f, d3(0., 0.235, 0.72)), 0, -11.);
    gear_cushion(craft_on(b, C, CLOTH), back, d3(0.42, 0.065, 0.56), 5., craft_sides(b, 16, 8));
    shell_block(craft_on(b, C, CABIN), stand_move(back, d3(0., 0.034, 0.)), d3(-0.205, -0.008, -0.31), d3(0.205, 0.016, 0.285), 0.008);
    bow_pipe(b, C, AMBER, KEPT(b->mem, D3s, stand_of(back, d3(-0.12, 0.02, 0.27)), stand_of(back, d3(-0.12, 0.03, 0.325)), stand_of(back, d3(0.12, 0.03, 0.325)), stand_of(back, d3(0.12, 0.02, 0.27))), 0.012, false);
}

static void within_it(Craft *b) {
    double h = 2.52;
    // The floor goes round the wheels.
    bow_box(b, C, CABIN, d3(-0.62, FRONT + 0.42, FLOOR_Z - 0.07), d3(0.62, REAR - 0.30, FLOOR_Z), 0.004);
    FOR(double, x, -1., 1.) FOR(D2, q, {{FRONT + 0.42, AXLE0 - 0.64}}, {{AXLE0 + 0.64, AXLE1 - 0.64}}, {{AXLE1 + 0.64, REAR - 0.30}}) bow_box(b, C, CABIN, d3(x > 0. ? 0.62 : -W + 0.05, q.c[0], FLOOR_Z - 0.07), d3(x > 0. ? W - 0.05 : -0.62, q.c[1], FLOOR_Z), 0.004);
    bow_box(b, C, SECOND, d3(-W + 0.12, FRONT + 0.85, h), d3(W - 0.12, REAR - 0.16, h + 0.03), 0.01);
    FOR(double, x, -0.62, 0.62) bow_box(b, C, LAMP, d3(x - 0.05, FRONT + 1.4, h - 0.014), d3(x + 0.05, REAR - 0.8, h + 0.002), 0.004);
    // Boxes over the wheels, a step up behind over the engine.
    FOR(double, x, -1., 1.) FOR(double, y, AXLE0, AXLE1) {
        double x0 = x > 0. ? 0.62 : -W + 0.045, x1 = x > 0. ? W - 0.045 : -0.62;
        bow_box(b, C, CABIN, d3(x0, y - 0.66, 1.105), d3(x1, y + 0.66, 1.135), 0.012);
        bow_box(b, C, CABIN, d3(x > 0. ? 0.62 : -0.64, y - 0.66, FLOOR_Z - 0.08), d3(x > 0. ? 0.64 : -0.62, y + 0.66, 1.106), 0.);
        FOR(double, e, y - 0.66, y + 0.64) bow_box(b, C, CABIN, d3(x0, e, FLOOR_Z - 0.08), d3(x1, e + 0.02, 1.106), 0.);
    }
    bow_box(b, C, CABIN, d3(-W + 0.06, 3.65, FLOOR_Z), d3(W - 0.06, REAR - 0.05, 0.78), 0.02);
    bow_box(b, C, AMBER, d3(-0.5, 3.645, 0.755), d3(0.5, 3.662, 0.783), 0.);
    size_t n = 0;
    FOR(double, y, -1.95, -1.20, -0.45, 0.30, 1.05, 1.80) FOR(double, x, 1.0, 0.56) { seat(b, d3(x, y, FLOOR_Z), 1.); if (x > 0.8 && n < 8) craft_point(b, craft_name(b->mem, "seat_%zu", ++n), C, d3(x, y, FLOOR_Z + 0.48), d3(0., 0., 0.)); }
    FOR(double, y, -1.95, -1.20, 1.25, 1.95) seat(b, d3(-1.0, y, FLOOR_Z), 1.);
    FOR(double, y, 4.05, 4.80) FOR(double, x, -1.0, -0.56, 0.56, 1.0) seat(b, d3(x, y, 0.78), 1.);
    FOR(double, x, -1., 1.) FOR(double, y, AXLE1 - 0.36, AXLE1 + 0.36) seat(b, d3(x * 0.90, y, 0.83), y < AXLE1 ? -1. : 1.);
    // Poles, straps from a bar.
    FOR(double, x, -0.36, 0.36) {
        bow_rod(b, C, AMBER, d3(x, FRONT + 1.7, 2.18), d3(x, REAR - 0.9, 2.18), 0.016);
        FOR(double, y, -4.0, -2.3, -0.75, 0.85, 2.3, 3.75) bow_rod(b, C, AMBER, d3(x, y, y > 3.7 ? 0.78 : FLOOR_Z), d3(x, y, h), 0.0165);
        for (int i = 0; i < 9; i++) { double y = -3.4 + 0.72 * i; bow_box(b, C, TRIM, d3(x - 0.004, y - 0.016, 2.02), d3(x + 0.004, y + 0.016, 2.185), 0.); bow_pipe(b, C, TRIM, THE(D3s, {{x, y, 2.03}}, {{x, y - 0.05, 1.93}}, {{x, y + 0.05, 1.93}}, {{x, y, 2.03}}), 0.008, false); }
    }
    FOR(double, y, -3.8, 0.85) { shell_block(craft_on(b, C, AMBER), stand_at(d3(-0.36, y - 0.2 * (y_i == 0), 1.42)), d3(-0.035, -0.028, -0.06), d3(0.035, 0.028, 0.06), 0.012); shell_stud(craft_on(b, C, RED), d3(-0.36, y - 0.2 * (y_i == 0) - 0.028, 1.44), d3(0., -1., 0.), 0.016, 12); }
    // Who drives sits on the left behind a low door, a desk that curves before.
    double dx = 0.62, y = FRONT + 1.52;
    bow_box(b, C, CABIN, d3(0.14, FRONT + 0.42, FLOOR_Z), d3(W - 0.06, y + 0.55, FLOOR_Z + 0.16), 0.01);
    Rings desk = {0};
    FOR(D3, q, {{0.02, 0.10, 0.}}, {{0.22, 0., 0.}}, {{1.02, 0., 0.}}, {{1.17, 0.12, 0.}}) {
        double v = FRONT + 0.60 + q.c[1], f = FLOOR_Z + 0.16;
        PUSH(b->mem, desk, KEPT(b->mem, D3s, {{q.c[0], v - 0.22, f}}, {{q.c[0], v + 0.08, f}}, {{q.c[0], v + 0.13, f + 0.46}}, {{q.c[0], v + 0.24, f + 0.56}}, {{q.c[0], v + 0.10, f + 0.70}}, {{q.c[0], v - 0.18, f + 0.66}}));
    }
    shell_loft(craft_on(b, C, CABIN), desk, true, true, true);
    Stand face = stand_turn((Stand){d3(dx, FRONT + 0.775, FLOOR_Z + 0.795), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)}, 0, -44.);
    gear_dial(b, C, stand_move(face, d3(-0.12, 0., 0.005)), 0.060, 0.2);
    gear_dial(b, C, stand_move(face, d3(0.12, 0., 0.005)), 0.060, 0.5);
    gear_screen(b, C, stand_move(face, d3(0., 0., 0.004)), 0.045, 0.045);
    gear_steering(b, C, stand_along(d3(dx, FRONT + 0.97, FLOOR_Z + 0.93), d3(0., 0.36, 0.93), d3(1., 0., 0.)), 0.235);
    bow_rod(b, C, CABIN, d3(dx, FRONT + 0.72, FLOOR_Z + 0.18), d3(dx, FRONT + 0.955, FLOOR_Z + 0.88), 0.040);
    gear_seat(b, C, stand_at(d3(dx, y, FLOOR_Z + 0.60)), 0.56, true);
    bow_box(b, C, RUBBER, d3(dx - 0.18, y - 0.18, FLOOR_Z + 0.16), d3(dx + 0.18, y + 0.20, FLOOR_Z + 0.46), 0.04);
    FOR(double, x, 0.46, 0.60, 0.78) bow_box(b, C, RUBBER, d3(x - 0.04, FRONT + 0.735, FLOOR_Z + 0.22), d3(x + 0.04, FRONT + 0.76, FLOOR_Z + 0.34), 0.005);
    craft_point(b, "seat_driver", C, d3(dx, y, FLOOR_Z + 0.66), d3(0., 0., 0.));
    craft_bone(b, "gate", C, d3(0.12, y + 0.42, 1.0), d3(0., 0., 1.));
    bow_box(b, "gate", CABIN, d3(0.105, y - 0.30, FLOOR_Z + 0.20), d3(0.135, y + 0.41, FLOOR_Z + 0.98), 0.010);
    FOR(double, z, 0.30, 0.80) bow_box(b, C, STEEL, d3(0.108, y + 0.40, FLOOR_Z + z), d3(0.132, y + 0.53, FLOOR_Z + z + 0.035), 0.004);
    bow_box(b, C, CABIN, d3(0.105, y + 0.52, FLOOR_Z), d3(W - 0.08, y + 0.56, 1.42), 0.006);
    bow_box(b, C, GLASS, d3(0.115, y + 0.535, 1.42), d3(W - 0.10, y + 0.543, 2.46), 0.);
    bow_rod(b, C, AMBER, d3(0.12, y + 0.54, FLOOR_Z), d3(0.12, y + 0.54, h), 0.0165);
    bow_box(b, C, STEEL, d3(-0.02, FRONT + 0.92, FLOOR_Z), d3(0.10, FRONT + 1.08, 1.28), 0.02);
    bow_box(b, C, GLOW, d3(-0.012, FRONT + 1.076, 1.12), d3(0.092, FRONT + 1.085, 1.24), 0.);
}

void bus_whole(Craft *b) {
    craft_bone(b, C, "root", d3(0., 0., 0.5), d3(0., 0., 1.));
    body(b);
    within_it(b);
    // Below: a floor, beams, axles, an engine under the lid.
    bow_box(b, C, STEEL, d3(-1.02, AXLE0 + 0.66, 0.24), d3(1.02, AXLE1 - 0.66, 0.289), 0.006);
    FOR(double, x, -0.55, 0.55) bow_box(b, C, STEEL, d3(x - 0.05, FRONT + 0.6, 0.20), d3(x + 0.05, REAR - 0.3, 0.29), 0.006);
    // Axles hung low, so that the floor goes over them.
    FOR(double, y, AXLE0, AXLE1) {
        bow_box(b, C, STEEL, d3(-0.80, y - 0.06, 0.17), d3(0.80, y + 0.06, 0.27), 0.02);
        FOR(double, x, -0.80, 0.80) bow_box(b, C, STEEL, d3(x - 0.07, y - 0.09, 0.18), d3(x + 0.07, y + 0.09, 0.62), 0.03);
    }
    shell_turned(craft_on(b, C, STEEL), stand_along(d3(0.40, AXLE1, 0.215), d3(-1., 0., 0.), d3(0., 1., 0.)), THE(D2s, {{0., -0.12}}, {{0.05, -0.10}}, {{0.10, 0.}}, {{0.11, 0.06}}, {{0.10, 0.14}}, {{0.05, 0.24}}, {{0., 0.26}}), 20);
    bow_box(b, C, STEEL, d3(-0.80, 4.55, 0.34), d3(0.80, 5.45, 0.76), 0.05);
    for (int i = 0; i < 6; i++) bow_box(b, C, METAL, d3(-0.62 + 0.21 * i, 5.40, 0.66), d3(-0.47 + 0.21 * i, 5.56, 0.96), 0.02);
    bow_pipe(b, C, STEEL, THE(D3s, {{0.72, 4.6, 0.36}}, {{0.80, 5.3, 0.30}}, {{0.80, 5.80, 0.29}}), 0.045, true);
    gear_mouth(b, C, stand_along(d3(0.80, 5.80, 0.29), d3(0., 1., 0.), d3(1., 0., 0.)), 0.050, 0.08);
    craft_point(b, "exhaust", C, d3(0.80, 5.90, 0.29), d3(0., 0., 0.));
    Craft *h = craft_half(b);
    Wheel w = {.r = R, .wide = 0.28, .rim = 0.29, .tread = TREAD_TRUCK, .kind = RIM_TRUCK, .parted = true, .disc = 0., .painted = true, .of = SECOND};
    FOR(double, y, AXLE0, AXLE1) {
        const char *n = y_i ? "rear_l" : "front_l";
        craft_bone(h, craft_name(b->mem, "hub_%s", n), C, d3(1.085, y, R), d3(0., 0., 1.));
        craft_bone(h, craft_name(b->mem, "wheel_%s", n), craft_name(b->mem, "hub_%s", n), d3(1.085, y, R), d3(1., 0., 0.));
    }
    gear_wheel(h, "front_l", d3(1.085, AXLE0, R), w, false);
    gear_wheel(h, "rear_l", d3(1.085, AXLE1, R), w, true);
    bow_both(b, h);
}
