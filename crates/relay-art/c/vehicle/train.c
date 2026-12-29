// A modern train: an end with a cab under a sloping nose and a middle to put behind it, smooth sided, on two bogies with air springs,
// doors that slide in pairs, seats and rails within. Both are 20 m over their couplers, so that one hangs on the next.
#include "vehicle/roll.h"

static const double FLOOR_Z = 1.15, FOOT = 0.42, EAVE = 3.52, HALF_W = 1.42, END = 9.72, DOOR = 0.70, PIVOT = 6.9;
static double door_at(bool cab, int i) { return i ? 3.6 : cab ? -2.6 : -3.6; }
static double pivot_at(bool cab, int i) { return i ? PIVOT : cab ? -5.2 : -PIVOT; }

static double nose(double z) { return 1.30 * power(within((z - 1.35) / 2.45, 0., 1.), 2) * 1.05 + 0.10 * power(within((1.35 - z) / 0.95, 0., 1.), 2); }
static Walls shell_of(Mem *mem, bool cab) {
    return (Walls){.plan = cab ? bow_new(mem, THE(D3s, {{0., -END - 0.10, 0.}}, {{0.32, -END - 0.10, 1.4}}, {{0.64, -END - 0.03, 1.2}}, {{0.98, -END + 0.16, 1.1}}, {{1.25, -END + 0.56, 1.1}}, {{1.385, -END + 1.2, 2.0}}, {{HALF_W, -END + 2.1, 4.0}}, {{HALF_W, END, 0.50}}, {{0., END, 0.}}), false)
            : bow_new(mem, THE(D3s, {{0., -END, 0.}}, {{HALF_W, -END, 0.50}}, {{HALF_W, END, 0.50}}, {{0., END, 0.}}), false),
        .wall = bow_new(mem, THE(D3s, {{0.06, FOOT, 0.}}, {{0., 1.25, 1.2}}, {{0.02, 2.60, 1.5}}, {{0.10, EAVE - 0.12, 0.32}}, {{0.46, EAVE + 0.16, 0.}}), false), .front = cab ? nose : NULL, .deep = 2.2};
}

/// A pane of the side between two places along it and two heights.
static D2s pane(Mem *mem, const Walls *k, double y0, double y1, double z0, double z1, double r) { return bow_pane(mem, k, d2(bow_side(k, y0), bow_side(k, y1)), d2(z0, z1), r); }

static void seat_pair(Craft *b, D3 at, double way) {
    // Two seats on one foot by the wall.
    FOR(double, x, -0.23, 0.23) {
        Stand f = {dadd(at, d3(x, 0., 0.)), d3(way, 0., 0.), d3(0., way, 0.), d3(0., 0., 1.)};
        gear_cushion(craft_on(b, "chassis", CLOTH), stand_turn(stand_move(f, d3(0., 0., 0.44)), 0, 4.), d3(0.44, 0.46, 0.11), 4.5, craft_sides(b, 16, 8));
        Stand back = stand_turn(stand_move(f, d3(0., 0.25, 0.80)), 0, -10.);
        gear_cushion(craft_on(b, "chassis", CLOTH), back, d3(0.43, 0.10, 0.74), 4.5, craft_sides(b, 16, 8));
        shell_block(craft_on(b, "chassis", CABIN), stand_move(back, d3(0., 0.055, 0.)), d3(-0.20, -0.01, -0.34), d3(0.20, 0.022, 0.33), 0.01);
    }
    bow_box(b, "chassis", CABIN, dadd(at, d3(-0.44, -0.20, 0.33)), dadd(at, d3(0.46, 0.20, 0.39)), 0.012);
    bow_box(b, "chassis", STEEL, dadd(at, d3(-0.05, -0.10, 0.)), dadd(at, d3(0.03, 0.10, 0.34)), 0.012);
}

/// Just before the walls, where a sign is.
static D3 lifted(const void *of, D2 q) { Surf s = bow_walls(of); return dmad(bow_wall_at(of, q), surf_way(s, q), 0.017); }

static void body(Craft *b, bool cab) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    Walls k = shell_of(mem, cab);
    Surf s = bow_walls(&k);
    Lay l = craft_lay(b, 0.16);
    l.gap = 0.0015;
    double top = bow_wall_at(&k, d2(0., k.wall.all)).c[2] - 0.001, z0 = 1.72, z1 = 2.78, band = 1.42;
    double head = 3.24, front = cab ? -END + 2.75 : -END + 0.52;
    // The sides, in lengths between the doors, windows let in behind one dark band of glass.
    Reals cuts = {0};
    PUSH(mem, cuts, front);
    for (int i = 0; i < 2; i++) { PUSH(mem, cuts, door_at(cab, i) - DOOR); PUSH(mem, cuts, door_at(cab, i) + DOOR); }
    PUSH(mem, cuts, END - 0.52);
    Craft *half = craft_half(b);
    for (size_t i = 0; i + 1 < cuts.n; i += 2) {
        double a = AT(cuts, i), e = AT(cuts, i + 1);
        double m0 = a + (i ? 0.16 : cab ? 0.35 : 0.10), m1 = e - (i + 2 < cuts.n ? 0.16 : 0.10);
        D2s hole = pane(mem, &k, m0, m1, z0, z1, 0.14);
        shell_panel(craft_on(half, c, PAINT), s, pane(mem, &k, a, e, band, top, 0.), THE(Outlines, hole), l);
        // Below, open over a bogie.
        double at = pivot_at(cab, (int)i), reach = 1.46;
        D2s skirt = pane(mem, &k, a, e, FOOT, band, 0.);
        if (at > a && at < e) {
            double u0 = bow_side(&k, a), u1 = bow_side(&k, e), low = bow_up(&k, FOOT), over = bow_up(&k, 0.99);
            skirt = drawn_round(mem, THE(D3s, {{u0, low, 0.}}, {{bow_side(&k, at - reach - 0.25), low, 0.05}}, {{bow_side(&k, at - reach), over, 0.14}}, {{bow_side(&k, at + reach), over, 0.14}}, {{bow_side(&k, at + reach + 0.25), low, 0.05}}, {{u1, low, 0.}}, {{u1, bow_up(&k, band), 0.}}, {{u0, bow_up(&k, band), 0.}}), 5);
        }
        shell_panel(craft_on(half, c, SECOND), s, skirt, (Outlines){0}, l);
        // Panes in it, side by side, with black between.
        size_t n = place(most(round((m1 - m0) / 1.65), 1.));
        Outlines eyes = {0};
        for (size_t j = 0; j < n; j++) PUSH(mem, eyes, pane(mem, &k, mix(m0, m1, (double)j / (double)n) + 0.055, mix(m0, m1, (double)(j + 1) / (double)n) - 0.055, z0 + 0.06, z1 - 0.06, 0.09));
        Lay d = l;
        d.gap = 0.001; d.out = -0.003; d.deep = 0.03;
        shell_panel(craft_on(half, c, TRIM), s, hole, eyes, d);
        for (size_t j = 0; j < n; j++) shell_panel(craft_on(half, c, GLASS), s, car_drawn_in(mem, s, AT(eyes, j), -0.004), (Outlines){0}, (Lay){.step = craft_step(b, 0.4), .out = -0.009});
    }
    // Over and beside each door: a lintel, a step, a light that says it opens.
    for (int i = 0; i < 2; i++) {
        double y = door_at(cab, i);
        shell_panel(craft_on(half, c, PAINT), s, pane(mem, &k, y - DOOR, y + DOOR, head, top, 0.), (Outlines){0}, l);
        shell_panel(craft_on(half, c, SECOND), s, pane(mem, &k, y - DOOR, y + DOOR, FOOT, FLOOR_Z - 0.04, 0.), (Outlines){0}, l);
        bow_box(half, c, STEEL, d3(HALF_W - 0.16, y - DOOR + 0.01, FLOOR_Z - 0.045), d3(HALF_W + 0.035, y + DOOR - 0.01, FLOOR_Z - 0.005), 0.006);
        FOR(double, e, -1., 1.) {
            // Its frame, dark, as deep as a leaf that has slid out.
            bow_box(half, c, TRIM, d3(HALF_W - 0.11, y + e * (DOOR - 0.008) - 0.012, FLOOR_Z), d3(HALF_W - 0.022, y + e * (DOOR - 0.008) + 0.012, head), 0.);
            const char *leaf = craft_name(mem, "door_%s_%d_l", i ? "rear" : "front", e < 0. ? 1 : 2);
            craft_bone(half, leaf, c, d3(HALF_W, y + e * DOOR / 2., FLOOR_Z + 1.0), d3(0., 0., 1.));
            double a = e < 0. ? y - DOOR + 0.006 : y + 0.004, z = e < 0. ? y - 0.004 : y + DOOR - 0.006;
            D2s o = pane(mem, &k, a, z, FLOOR_Z - 0.03, head - 0.01, 0.), eye = pane(mem, &k, a + 0.12, z - 0.10, 1.72, 2.88, 0.09);
            Lay d = l;
            d.back = true; d.deep = 0.035; d.out = 0.012;
            shell_panel(craft_on(half, leaf, SECOND), s, o, THE(Outlines, eye), d);
            Lay g = d;
            g.gap = 0.0004; g.r = 0.002; g.out = 0.009; g.deep = 0.010;
            D2s in = car_drawn_in(mem, s, eye, 0.022);
            shell_panel(craft_on(half, leaf, TRIM), s, eye, THE(Outlines, in), g);
            shell_panel(craft_on(half, leaf, GLASS), s, car_drawn_in(mem, s, eye, 0.016), (Outlines){0}, (Lay){.step = craft_step(b, 0.4), .out = 0.004});
            bow_box(half, leaf, RUBBER, d3(HALF_W - 0.030, y + e * 0.006 - 0.008, FLOOR_Z - 0.02), d3(HALF_W + 0.012, y + e * 0.006 + 0.008, head - 0.02), 0.);
        }
        bow_box(half, c, AMBER, d3(HALF_W - 0.03, y - 0.10, head + 0.05), d3(HALF_W + 0.012, y + 0.10, head + 0.08), 0.006);
        shell_block(craft_on(half, c, GLOW), stand_at(d3(HALF_W - 0.005, y + DOOR + 0.09, 1.98)), d3(-0.02, -0.03, -0.045), d3(0.010, 0.03, 0.045), 0.008);
    }
    bow_both(b, half);
    // Ends.
    double all = bow_far(&k), rear = bow_side(&k, END - 0.52);
    FOR(int, at, 0, 1) {
        if (!at && cab) continue;
        // A way through in a bellows; round it the end's wall.
        double u0 = at ? rear : -bow_side(&k, front), u1 = at ? 2. * all - rear : bow_side(&k, front), m = at ? all : 0.;
        D2s way = bow_pane(mem, &k, d2(m - 0.42, m + 0.42), d2(FLOOR_Z, 3.12), 0.05);
        shell_panel(craft_on(b, c, PAINT), s, bow_pane(mem, &k, d2(u0, u1), d2(FOOT, top), 0.), THE(Outlines, way), l);
        double y = at ? END : -END, to = at ? 1. : -1.;
        rail_bellows(b, c, y, to, 0.66, FLOOR_Z - 0.16, 3.30, 5);
        bow_box(b, c, STEEL, d3(-0.44, least(y - to * 0.08, y + to * 0.27), FLOOR_Z - 0.03), d3(0.44, most(y - to * 0.08, y + to * 0.27), FLOOR_Z + 0.004), 0.);
    }
    if (cab) {
        // The nose: a screen, a dark mask with lamps, a skirt, a wiper.
        double u = bow_side(&k, front);
        D2s screen = drawn_round(mem, THE(D3s, {{-bow_face(&k, 1.06), bow_up(&k, 1.98), 0.16}}, {{bow_face(&k, 1.06), bow_up(&k, 1.98), 0.16}}, {{bow_face(&k, 1.02), bow_up(&k, 3.16), 0.22}}, {{-bow_face(&k, 1.02), bow_up(&k, 3.16), 0.22}}), 5);
        double ua = bow_face(&k, 1.12), ub = u - 0.55;
        D2s eye = drawn_round(mem, THE(D3s, {{ua + 0.12, bow_up(&k, 2.06), 0.10}}, {{ub, bow_up(&k, 2.06), 0.12}}, {{ub, bow_up(&k, 2.74), 0.12}}, {{ua + 0.22, bow_up(&k, 2.74), 0.12}}), 4);
        D2s eye2 = truck_mirror_line(mem, eye);
        D2s mask = drawn_round(mem, THE(D3s, {{-ua - 0.05, bow_up(&k, 1.30), 0.10}}, {{ua + 0.05, bow_up(&k, 1.30), 0.10}}, {{ua - 0.02, bow_up(&k, 1.82), 0.18}}, {{-ua + 0.02, bow_up(&k, 1.82), 0.18}}), 5);
        Lay fine = l;
        fine.step = craft_step(b, 0.10);
        shell_panel(craft_on(b, c, PAINT), s, bow_pane(mem, &k, d2(-u, u), d2(1.02, top), 0.), THE(Outlines, screen, eye, eye2, mask), fine);
        shell_panel(craft_on(b, c, SECOND), s, bow_pane(mem, &k, d2(-u, u), d2(FOOT, 1.02), 0.), THE(Outlines, drawn_boxed(mem, -0.30, bow_up(&k, 0.70), 0.30, bow_up(&k, 0.98), 0.05)), fine);
        FOR(int, i, 0, 1, 2) car_glaze(b, c, s, PICK(D2s, i, screen, eye, eye2), 0.030, 0.16);
        Outlines wells = {0};
        FOR(double, x, -0.92, -0.68, 0.68, 0.92) PUSH(mem, wells, drawn_disc(mem, x < 0. ? -bow_face(&k, -x) : bow_face(&k, x), bow_up(&k, 1.55), 0.085, 20));
        Lay dark = fine;
        dark.out = -0.004; dark.deep = 0.05;
        shell_panel(craft_on(b, c, TRIM), s, mask, wells, dark);
        FOR(double, x, -0.92, -0.68, 0.68, 0.92) {
            D2 q = d2(bow_face(&k, x), bow_up(&k, 1.55));
            D3 p = bow_wall_at(&k, q), n = surf_way(s, q);
            gear_bowl(b, c, stand_along(dmad(p, n, -0.035), dadd(n, d3(0., -0.8, 0.)), d3(1., 0., 0.)), 0.074, LAMP);
        }
        FOR(double, x, -0.80, 0.80) { D2 q = d2(bow_face(&k, x), bow_up(&k, 1.375)); D3 p = bow_wall_at(&k, q), n = surf_way(s, q); shell_block(craft_on(b, c, RED), stand_along(p, n, d3(1., 0., 0.)), d3(-0.15, -0.020, -0.02), d3(0.15, 0.020, 0.004), 0.006); }
        truck_wipers(b, c, s, THE(D2s, {{0.10, 0.40}}), bow_up(&k, 1.93), 0.95);
        // Where it says where it goes.
        shell_panel(craft_on(b, c, TRIM), s, drawn_round(mem, THE(D3s, {{-0.62, bow_up(&k, 3.24), 0.04}}, {{0.62, bow_up(&k, 3.24), 0.04}}, {{0.60, bow_up(&k, 3.46), 0.04}}, {{-0.60, bow_up(&k, 3.46), 0.04}}), 3), (Outlines){0}, (Lay){.step = craft_step(b, 0.08), .r = 0.003, .deep = 0.012, .out = 0.006});
        static const uint8_t CITY[6][7] = {{14, 17, 1, 2, 4, 8, 31}, {0}, {14, 17, 16, 16, 16, 17, 14}, {14, 4, 4, 4, 4, 4, 14}, {31, 4, 4, 4, 4, 4, 4}, {17, 17, 10, 4, 4, 4, 4}};
        bus_sign(b, c, (Surf){lifted, &k}, d2(0., bow_up(&k, 3.35)), CITY, 6, 0.0245);
    }
    double crown = 0.13;
    bow_roof(b, c, PAINT, &k, crown, 0.4, (Outlines){0});
    // On the roof: machines for the air under grilles, a wire's walk, aerials.
    FOR(double, y, -5.0, 5.0) {
        double yy = cab && y < 0. ? y + 1.3 : y;
        bow_box(b, c, SECOND, d3(-0.80, yy - 1.25, EAVE + 0.20), d3(0.80, yy + 1.25, EAVE + 0.47), 0.09);
        FOR(double, x, -0.42, 0.42) FOR(double, d, -0.72, 0., 0.72) {
            Stand f = stand_at(d3(x, yy + d, EAVE + 0.47));
            shell_hoop(craft_on(b, c, STEEL), f, THE(D2s, {{0.29, -0.01}}, {{0.29, 0.025}}, {{0.265, 0.03}}, {{0.26, 0.}}), 28);
            shell_turned(craft_on(b, c, TRIM), f, THE(D2s, {{0.262, 0.001}}, {{0.262, 0.004}}, {{0., 0.005}}), 24);
            for (int i = 0; i < 4; i++) shell_block(craft_on(b, c, STEEL), stand_turn(f, 2, 45. * i), d3(-0.265, -0.008, 0.012), d3(0.265, 0.008, 0.022), 0.);
            FOR(double, r, 0.11, 0.19) shell_hoop(craft_on(b, c, STEEL), f, THE(D2s, {{r + 0.007, 0.010}}, {{r + 0.007, 0.024}}, {{r - 0.007, 0.024}}, {{r - 0.007, 0.010}}, {{r + 0.007, 0.010}}), 24);
        }
    }
    bow_pipe(b, c, STEEL, THE(D3s, {{1.0, -3.2, EAVE + 0.20}}, {{1.0, 8.9, EAVE + 0.20}}), 0.022, false);
}

static void within_it(Craft *b, bool cab) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    double y0 = cab ? -END + 2.95 : -END + 0.05, y1 = END - 0.05;
    bow_box(b, c, CABIN, d3(-HALF_W + 0.05, cab ? y0 : y0 + 0.35, FLOOR_Z - 0.12), d3(HALF_W - 0.05, y1 - 0.35, FLOOR_Z), 0.004);
    if (cab) bow_box(b, c, CABIN, d3(-1.10, -END + 1.05, FLOOR_Z - 0.12), d3(1.10, y0, FLOOR_Z), 0.004);
    // Lining over one's head with two rows of light.
    bow_box(b, c, SECOND, d3(-1.10, cab ? y0 : y0 + 0.4, 3.36), d3(1.10, y1 - 0.4, 3.42), 0.02);
    FOR(double, x, -0.62, 0.62) bow_box(b, c, LAMP, d3(x - 0.06, y0 + 0.4, 3.345), d3(x + 0.06, y1 - 0.4, 3.365), 0.004);
    size_t n = 0;
    Reals rows = {0};
    for (double y = cab ? -6.05 : -8.75; y < 9.2; y += 0.92) { bool door = false; for (int i = 0; i < 2; i++) door |= fabs(y - door_at(cab, i)) < DOOR + 0.52; if (!door) PUSH(mem, rows, y); }
    EACH(double, y, rows) FOR(double, x, -0.90, 0.90) {
        seat_pair(b, d3(x, y, FLOOR_Z), y > 0. ? -1. : 1.);
        if (n < 8) craft_point(b, craft_name(mem, "seat_%zu", ++n), c, d3(x, y, FLOOR_Z + 0.52), d3(0., 0., y > 0. ? 180. : 0.));
    }
    for (int i = 0; i < 2; i++) FOR(double, x, -0.55, 0.55) FOR(double, e, -1., 1.) bow_rod(b, c, AMBER, d3(x, door_at(cab, i) + e * 0.62, FLOOR_Z), d3(x, door_at(cab, i) + e * 0.62, 3.36), 0.017);
    FOR(double, x, -0.62, 0.62) bow_rod(b, c, AMBER, d3(x, y0 + 0.5, 3.12), d3(x, y1 - 0.5, 3.12), 0.015);
    if (!cab) return;
    // A wall behind who drives, a desk, a seat.
    bow_box(b, c, CABIN, d3(-1.34, y0 - 0.03, FLOOR_Z), d3(-0.36, y0 + 0.02, 3.36), 0.004);
    bow_box(b, c, CABIN, d3(0.36, y0 - 0.03, FLOOR_Z), d3(1.34, y0 + 0.02, 3.36), 0.004);
    bow_box(b, c, SECOND, d3(-0.36, y0 - 0.02, FLOOR_Z), d3(0.36, y0 + 0.01, 3.36), 0.004);
    double d = -END + 1.55;
    Rings rings = {0};
    FOR(D3, q, {{-1.08, 0.24, 0.}}, {{-0.55, 0., 0.}}, {{0.55, 0., 0.}}, {{1.08, 0.24, 0.}}) {
        double y = d + q.c[1];
        PUSH(mem, rings, KEPT(mem, D3s, {{q.c[0], y - 0.55, FLOOR_Z}}, {{q.c[0], y + 0.10, FLOOR_Z}}, {{q.c[0], y + 0.14, FLOOR_Z + 0.70}}, {{q.c[0], y + 0.18, FLOOR_Z + 0.76}}, {{q.c[0], y - 0.10, FLOOR_Z + 0.88}}, {{q.c[0], y - 0.45, FLOOR_Z + 0.86}}));
    }
    shell_loft(craft_on(b, c, CABIN), rings, true, true, true);
    FOR(double, x, -0.48, 0., 0.48) gear_screen(b, c, stand_turn((Stand){d3(x, d - 0.02, FLOOR_Z + 0.94), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)}, 0, -28.), 0.19, 0.115);
    craft_bone(b, "throttle", c, d3(0.34, d + 0.10, FLOOR_Z + 0.79), d3(1., 0., 0.));
    shell_turned(craft_on(b, "throttle", RUBBER), stand_at(d3(0.34, d + 0.10, FLOOR_Z + 0.77)), THE(D2s, {{0.03, 0.}}, {{0.016, 0.03}}, {{0.014, 0.09}}, {{0.032, 0.11}}, {{0.032, 0.14}}, {{0., 0.15}}), 14);
    gear_seat(b, c, stand_at(d3(0., d + 0.72, FLOOR_Z + 0.46)), 0.66, true);
    bow_rod(b, c, STEEL, d3(0., d + 0.74, FLOOR_Z), d3(0., d + 0.74, FLOOR_Z + 0.34), 0.05);
    craft_point(b, "seat_driver", c, d3(0., d + 0.77, FLOOR_Z + 0.54), d3(0., 0., 0.));
}

static void under(Craft *b, bool cab) {
    const char *c = "chassis";
    RailWheel w = {0.46, RAIL_GAUGE, 0, 1.};
    double front = pivot_at(cab, 0);
    rail_bogie(b, "front", c, front, 2.3, 0.60, w, BOGIE_NEW);
    rail_bogie(b, "rear", c, PIVOT, 2.3, 0.60, w, BOGIE_NEW);
    bow_box(b, c, STEEL, d3(-1.30, cab ? -END + 1.3 : -END + 0.45, FLOOR_Z - 0.24), d3(1.30, END - 0.45, FLOOR_Z - 0.121), 0.02);
    FOR(D3, q, {{-3.8, -2.0, 0.}}, {{-1.7, 0.6, 1.}}, {{0.9, 2.1, 0.}}, {{2.4, 4.3, 1.}}) {
        bow_box(b, c, STEEL, d3(-1.22, q.c[0] + (cab ? 0.9 : 0.) * (q_i == 0), 0.40), d3(1.22, q.c[1], FLOOR_Z - 0.2), 0.05);
        FOR(double, s, -1., 1.) for (int i = 0; i < 7; i++) bow_box(b, c, TRIM, d3(s > 0. ? 1.212 : -1.23, q.c[1] - 0.95 + 0.10 * i, 0.52), d3(s > 0. ? 1.23 : -1.212, q.c[1] - 0.89 + 0.10 * i, 0.82), 0.004);
    }
    // Couplers that lock by themselves: a face with a cone and a cup.
    FOR(double, to, -1., 1.) {
        double y = to * END + (cab && to < 0. ? 0.35 : 0.);
        const char *k = to < 0. ? "coupler_front" : "coupler_rear";
        craft_bone(b, k, c, d3(0., y - to * 0.5, 0.84), d3(0., 0., 1.));
        shell_rod(craft_on(b, k, STEEL), d3(0., y - to * 0.5, 0.84), d3(0., y + to * 0.16, 0.84), 0.07, 16);
        double f = to * 10. ;
        if (cab && to < 0.) f = -END - 0.28;
        Stand g = stand_along(d3(0., f, 0.84), d3(0., to, 0.), d3(1., 0., 0.));
        shell_block(craft_on(b, k, STEEL), g, d3(-0.19, -0.15, -0.22), d3(0.19, 0.15, -0.004), 0.02);
        shell_turned(craft_on(b, k, METAL), stand_move(g, d3(0.09, 0.03, 0.)), THE(D2s, {{0.065, -0.01}}, {{0.06, 0.02}}, {{0.02, 0.10}}, {{0., 0.105}}), 16);
        shell_turned(craft_on(b, k, TRIM), stand_move(g, d3(-0.09, 0.03, 0.)), THE(D2s, {{0.07, -0.004}}, {{0.07, 0.}}, {{0., 0.001}}), 16);
        shell_block(craft_on(b, k, TRIM), stand_move(g, d3(0., -0.21, 0.)), d3(-0.15, -0.05, -0.16), d3(0.15, 0.05, -0.01), 0.012);
        craft_point(b, to < 0. ? "couple_front" : "couple_rear", "chassis", d3(0., f, 0.84), d3(0., 0., 0.));
    }
}

void train_front(Craft *b) {
    craft_bone(b, "chassis", "root", d3(0., 0., 1.15), d3(0., 0., 1.));
    body(b, true);
    within_it(b, true);
    under(b, true);
}
void train_middle(Craft *b) {
    craft_bone(b, "chassis", "root", d3(0., 0., 1.15), d3(0., 0., 1.));
    body(b, false);
    within_it(b, false);
    under(b, false);
}
