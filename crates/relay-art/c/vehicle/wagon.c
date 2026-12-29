// What an engine pulls: a coach of wood and brass, a van for goods, and a mine's cart. As in rail.c z = 0 at the top of the rails.
#include "vehicle/roll.h"

static const char *const C = "chassis";
/// A frame for what runs along the whole: x as the vehicle's, y up, so a slab in it goes from -y1 to -y0.
static Stand along(void) { return (Stand){d3(0., 0., 0.), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)}; }
static void bar(Craft *b, const char *bone, Stuff m, D2s o, double y0, double y1, double cut) { shell_slab(craft_on(b, bone, m), along(), o, -y1, -y0, cut); }
/// Bowed over from one eave to the other.
static D2s vault(Mem *mem, double half, double eave, double top, double thick, size_t n) {
    D2s o = {0};
    PUSH(mem, o, d2(-half, eave)); PUSH(mem, o, d2(half, eave));
    for (size_t i = 0; i <= n; i++) { double a = PI * (double)i / (double)n, c = cos(a); PUSH(mem, o, d2(half * (c < 0. ? -1. : 1.) * pow(fabs(c), 0.8), eave + thick + (top - eave - thick) * sin(a))); }
    return o;
}
/// A flat piece of a side, `x` its outer face, with holes.
static void sheet(Craft *half, const char *bone, Stuff m, double x, D2s o, Outlines holes, double t) { shell_plate(craft_on(half, bone, m), stand_axle(d3(x, 0., 0.)), o, holes, t, 0.004); }
static D2s square(Mem *mem, double y0, double y1, double z0, double z1, double r) { return drawn_boxed(mem, y0, z0, y1, z1, r); }
/// A thin line drawn round a panel, standing a little proud of it.
static void lined(Craft *half, const char *bone, Stuff m, double x, D2s o, double w) {
    D3s l = {0};
    EACH(D2, q, o) PUSH(half->mem, l, d3(x, q.c[0], q.c[1]));
    shell_swept(craft_on(half, bone, m), l, THE(D2s, {{-w, -0.004}}, {{w, -0.004}}, {{w * 0.6, 0.005}}, {{-w * 0.6, 0.005}}), d3(1., 0., 0.), true);
}

// ---- the coach
static const double L = 8.60, W = 1.38, SOLE = 1.04, FLOOR_AT = 1.24, WAIST = 1.92, TOP = 3.10, DOOR0 = 7.34, DOOR1 = 8.06;

static void sash(Craft *half, const char *bone, double x, D2s o, double w) {
    // A frame of wood let into its hole, a pane in it, a brass catch.
    Mem *mem = half->mem;
    D2s in = {0};
    D2 mid = d2(0., 0.);
    EACH(D2, q, o) mid = d2(mid.c[0] + q.c[0] / (double)o.n, mid.c[1] + q.c[1] / (double)o.n);
    EACH(D2, q, o) PUSH(mem, in, d2(q.c[0] + (q.c[0] < mid.c[0] ? w : -w), q.c[1] + (q.c[1] < mid.c[1] ? w : -w)));
    sheet(half, bone, WOOD, x, o, THE(Outlines, in), 0.03);
    shell_slab(craft_on(half, bone, GLASS), stand_axle(d3(x - 0.02, 0., 0.)), in, -0.003, 0.003, 0.);
}

static void sides(Craft *b) {
    Mem *mem = b->mem;
    Craft *h = craft_half(b);
    double pitch = 1.80;
    Outlines eyes = {0};
    for (int i = 0; i < 8; i++) { double y = (i - 3.5) * pitch; PUSH(mem, eyes, square(mem, y - 0.60, y + 0.60, 2.02, 2.86, 0.10)); }
    sheet(h, C, PAINT, W, square(mem, -DOOR0, DOOR0, SOLE, WAIST, 0.), (Outlines){0}, 0.05);
    sheet(h, C, SECOND, W, square(mem, -DOOR0, DOOR0, WAIST, TOP, 0.), eyes, 0.05);
    EACH(D2s, o, eyes) sash(h, C, W - 0.008, o, 0.045);
    for (int i = 0; i < 8; i++) {
        double y = (i - 3.5) * pitch;
        lined(h, C, BRASS, W, square(mem, y - 0.82, y + 0.82, SOLE + 0.10, WAIST - 0.09, 0.05), 0.008);
        bow_box(h, C, SECOND, d3(W - 0.01, y - 0.68, 2.885), d3(W + 0.035, y + 0.68, 2.910), 0.008);
        if (i) bow_box(h, C, PAINT, d3(W - 0.01, y - pitch / 2. - 0.022, WAIST), d3(W + 0.014, y - pitch / 2. + 0.022, TOP - 0.02), 0.005);
    }
    FOR(double, z, WAIST, TOP - 0.045) bow_box(h, C, BRASS, d3(W - 0.01, -DOOR0, z - 0.014), d3(W + 0.018, DOOR0, z + 0.014), 0.007);
    FOR(double, s, -1., 1.) {
        // A corner with its post, a door between, a lamp's glow over it, a step below.
        double a = s < 0. ? -L : DOOR1, e = s < 0. ? -DOOR1 : L, y0 = s < 0. ? -DOOR1 : DOOR0, y1 = s < 0. ? -DOOR0 : DOOR1;
        sheet(h, C, PAINT, W, square(mem, a, e, SOLE, WAIST, 0.), (Outlines){0}, 0.05);
        sheet(h, C, SECOND, W, square(mem, a, e, WAIST, TOP, 0.), (Outlines){0}, 0.05);
        sheet(h, C, SECOND, W, square(mem, y0, y1, 3.02, TOP, 0.), (Outlines){0}, 0.05);
        sheet(h, C, PAINT, W, square(mem, y0, y1, SOLE, FLOOR_AT, 0.), (Outlines){0}, 0.05);
        bow_box(h, C, BRASS, d3(W - 0.01, a, WAIST - 0.014), d3(W + 0.018, e, WAIST + 0.014), 0.007);
        lined(h, C, BRASS, W, square(mem, a + 0.08, e - 0.08, SOLE + 0.10, WAIST - 0.09, 0.05), 0.008);
        const char *d = s < 0. ? "door_front_l" : "door_rear_l";
        craft_bone(h, d, C, d3(W, y0, 2.1), d3(0., 0., 1.));
        double p = y0 + 0.008, q = y1 - 0.008;
        D2s eye = square(mem, p + 0.12, q - 0.12, 2.02, 2.84, 0.08);
        sheet(h, d, PAINT, W - 0.004, square(mem, p, q, FLOOR_AT + 0.008, WAIST, 0.), (Outlines){0}, 0.045);
        sheet(h, d, SECOND, W - 0.004, square(mem, p, q, WAIST, 3.012, 0.), THE(Outlines, eye), 0.045);
        sash(h, d, W - 0.012, eye, 0.04);
        lined(h, d, BRASS, W - 0.004, square(mem, p + 0.09, q - 0.09, FLOOR_AT + 0.10, WAIST - 0.09, 0.05), 0.008);
        bow_box(h, d, BRASS, d3(W - 0.012, p, WAIST - 0.014), d3(W + 0.016, q, WAIST + 0.014), 0.007);
        FOR(double, z, 1.45, 2.65) shell_rod(craft_on(h, d, BRASS), d3(W + 0.008, y0 + 0.004, z - 0.06), d3(W + 0.008, y0 + 0.004, z + 0.06), 0.014, 8);
        shell_turned(craft_on(h, d, BRASS), stand_axle(d3(W - 0.006, q - 0.075, 1.80)), THE(D2s, {{0.035, 0.}}, {{0.035, 0.008}}, {{0.012, 0.012}}, {{0.012, 0.05}}, {{0., 0.052}}), 14);
        bow_box(h, d, BRASS, d3(W + 0.030, q - 0.16, 1.785), d3(W + 0.046, q - 0.06, 1.815), 0.006);
        FOR(double, y, y0 - 0.07, y1 + 0.07) bow_pipe(h, C, BRASS, THE(D3s, {{W - 0.01, y, 1.42}}, {{W + 0.07, y, 1.44}}, {{W + 0.075, y, 1.60}}, {{W + 0.075, y, 2.45}}, {{W + 0.07, y, 2.61}}, {{W - 0.01, y, 2.63}}), 0.014, true);
        FOR(D2, k, {{0.80, 0.}}, {{0.46, 0.05}}) {
            bow_box(h, C, WOOD, d3(W - 0.24 + k.c[1], y0 - 0.05, k.c[0]), d3(W + 0.09 + k.c[1], y1 + 0.05, k.c[0] + 0.035), 0.006);
        }
        FOR(double, y, y0 + 0.02, y1 - 0.02) bow_box(h, C, STEEL, d3(W - 0.16, y - 0.025, 0.46), d3(W - 0.14, y + 0.025, SOLE), 0.004);
    }
    // The sole of steel that carries it, its trusses, boxes.
    bar(h, C, STEEL, THE(D2s, {{W - 0.12, 0.86}}, {{W - 0.03, 0.86}}, {{W - 0.03, SOLE}}, {{W - 0.12, SOLE}}), -L, L, 0.004);
    bow_pipe(h, C, STEEL, THE(D3s, {{1.02, -4.3, 0.86}}, {{1.02, -1.5, 0.44}}, {{1.02, 1.5, 0.44}}, {{1.02, 4.3, 0.86}}), 0.022, false);
    FOR(double, y, -1.5, 1.5) shell_turned(craft_on(h, C, STEEL), stand_at(d3(1.02, y, 0.44)), THE(D2s, {{0.045, 0.}}, {{0.03, 0.03}}, {{0.026, 0.42}}), 12);
    bow_box(h, C, WOOD, d3(0.78, -3.05, 0.44), d3(1.24, -1.75, 0.84), 0.02);
    FOR(double, y, -2.9, -2.4, -1.9) bow_box(h, C, STEEL, d3(0.77, y - 0.03, 0.42), d3(1.26, y + 0.03, 0.87), 0.004);
    bow_both(b, h);
}

static void ends(Craft *b) {
    Mem *mem = b->mem;
    FOR(double, to, -1., 1.) {
        Stand f = stand_along(d3(0., to * (L + 0.010), 0.), d3(0., to, 0.), d3(1., 0., 0.));
        double s = f.y.c[2] > 0. ? 1. : -1.;                              // which way is up in it
        D2s way = drawn_boxed(mem, -0.37, s > 0. ? FLOOR_AT : -3.0, 0.37, s > 0. ? 3.0 : -FLOOR_AT, 0.);
        double lo = s > 0. ? SOLE : -TOP, hi = s > 0. ? TOP : -SOLE;
        shell_plate(craft_on(b, C, PAINT), f, drawn_boxed(mem, -W + 0.001, lo, W - 0.001, hi, 0.), THE(Outlines, way), 0.05, 0.004);
        rail_bellows(b, C, to * L, to, 0.50, FLOOR_AT - 0.10, 3.06, 6);
        bow_box(b, C, STEEL, d3(-0.36, least(to * (L - 0.05), to * (L + 0.30)), FLOOR_AT - 0.03), d3(0.36, most(to * (L - 0.05), to * (L + 0.30)), FLOOR_AT), 0.);
        const char *d = to < 0. ? "door_end_front" : "door_end_rear";
        double y = to * (L - 0.075);
        craft_bone(b, d, C, d3(0.365, y, 2.1), d3(0., 0., 1.));
        bow_box(b, d, WOOD, d3(-0.362, y - 0.02, FLOOR_AT + 0.006), d3(0.362, y + 0.02, 1.95), 0.006);
        FOR(double, x, -0.31, 0.31) bow_box(b, d, WOOD, d3(x - 0.052, y - 0.02, 1.95), d3(x + 0.052, y + 0.02, 2.99), 0.006);
        bow_box(b, d, WOOD, d3(-0.26, y - 0.02, 2.86), d3(0.26, y + 0.02, 2.99), 0.);
        bow_box(b, d, GLASS, d3(-0.262, y - 0.003, 1.945), d3(0.262, y + 0.003, 2.865), 0.);
        FOR(double, e, -1., 1.) { shell_rod(craft_on(b, d, BRASS), d3(-0.30, y + e * 0.018, 2.08), d3(-0.30, y + e * 0.075, 2.08), 0.012, 10); shell_turned(craft_on(b, d, BRASS), stand_along(d3(-0.30, y + e * 0.05, 2.08), d3(0., e, 0.), d3(1., 0., 0.)), THE(D2s, {{0.012, 0.}}, {{0.030, 0.012}}, {{0.030, 0.026}}, {{0.018, 0.038}}, {{0., 0.040}}), 14); }
        rail_buffers(b, C, to * (L - 0.005), 1.02 - 0.02, to);
        craft_point(b, to < 0. ? "couple_front" : "couple_rear", C, d3(0., to * (L + 0.62), 1.0), d3(0., 0., 0.));
        // Tail lamps on irons.
        FOR(double, x, -1.12, 1.12) {
            bow_box(b, C, TRIM, d3(x - 0.055, least(to * (L + 0.01), to * (L + 0.12)), 1.62), d3(x + 0.055, most(to * (L + 0.01), to * (L + 0.12)), 1.78), 0.012);
            shell_turned(craft_on(b, C, RED), stand_along(d3(x, to * (L + 0.12), 1.70), d3(0., to, 0.), d3(1., 0., 0.)), THE(D2s, {{0.042, -0.01}}, {{0.042, 0.005}}, {{0.028, 0.018}}, {{0., 0.022}}), 16);
        }
        // Irons to climb by.
        for (int i = 0; i < 5; i++) bow_pipe(b, C, STEEL, THE(D3s, {{-0.98, to * L, 1.35 + 0.36 * i}}, {{-0.98, to * (L + 0.09), 1.35 + 0.36 * i}}, {{-0.68, to * (L + 0.09), 1.35 + 0.36 * i}}, {{-0.68, to * L, 1.35 + 0.36 * i}}), 0.013, false);
    }
    bow_box(b, C, STEEL, d3(-W + 0.1, -L + 0.02, SOLE - 0.02), d3(W - 0.1, L - 0.02, SOLE + 0.03), 0.004);
}

static void over(Craft *b) {
    Mem *mem = b->mem;
    size_t n = craft_sides(b, 20, 2);
    // Two roofs, the upper with little panes along it.
    D2s low = {0};
    PUSH(mem, low, d2(-W - 0.09, TOP)); PUSH(mem, low, d2(W + 0.09, TOP)); PUSH(mem, low, d2(W + 0.09, TOP + 0.025));
    for (size_t i = 1; i <= n / 2; i++) { double t = (double)i / (double)(n / 2); PUSH(mem, low, d2(mix(W + 0.09, 0.70, t), TOP + 0.025 + 0.42 * sin(PI / 2. * t) )); }
    for (size_t i = n / 2; i >= 1; i--) { double t = (double)i / (double)(n / 2); PUSH(mem, low, d2(-mix(W + 0.09, 0.70, t), TOP + 0.025 + 0.42 * sin(PI / 2. * t))); }
    PUSH(mem, low, d2(-W - 0.09, TOP + 0.025));
    bar(b, C, TRIM, low, -L - 0.08, L + 0.08, 0.006);
    double y = 7.9;
    bow_box(b, C, PAINT, d3(-0.66, -y, TOP + 0.40), d3(0.66, y, TOP + 0.672), 0.004);
    bar(b, C, TRIM, vault(mem, 0.76, TOP + 0.68, TOP + 0.86, 0.02, n), -y - 0.07, y + 0.07, 0.006);
    Craft *h = craft_half(b);
    for (int i = 0; i < 14; i++) {
        double at = (i - 6.5) * 1.08;
        sheet(h, C, SECOND, 0.675, square(mem, at - 0.46, at + 0.46, TOP + 0.47, TOP + 0.655, 0.03), THE(Outlines, square(mem, at - 0.42, at - 0.02, TOP + 0.50, TOP + 0.63, 0.02), square(mem, at + 0.02, at + 0.42, TOP + 0.50, TOP + 0.63, 0.02)), 0.02);
        FOR(double, d, -0.22, 0.22) { bow_box(h, C, CABIN, d3(0.655, at + d - 0.21, TOP + 0.49), d3(0.6615, at + d + 0.21, TOP + 0.64), 0.); bow_box(h, C, GLASS, d3(0.6635, at + d - 0.21, TOP + 0.49), d3(0.667, at + d + 0.21, TOP + 0.64), 0.); }
    }
    bow_both(b, h);
    for (int i = 0; i < 7; i++) {
        D3 at = d3(0., (i - 3) * 2.3, TOP + 0.855);
        shell_turned(craft_on(b, C, STEEL), stand_at(at), THE(D2s, {{0.06, -0.02}}, {{0.06, 0.07}}, {{0.13, 0.085}}, {{0.135, 0.105}}, {{0.08, 0.14}}, {{0., 0.15}}), 16);
    }
}

static void room(Craft *b) {
    Mem *mem = b->mem;
    bow_box(b, C, WOOD, d3(-W + 0.06, -L + 0.06, SOLE + 0.031), d3(W - 0.06, L - 0.06, FLOOR_AT), 0.);
    bow_box(b, C, SECOND, d3(-W + 0.055, -L + 0.055, TOP - 0.03), d3(W - 0.055, L - 0.055, TOP - 0.001), 0.);
    bow_box(b, C, CLOTH, d3(-0.27, -7.2, FLOOR_AT - 0.01), d3(0.27, 7.2, FLOOR_AT + 0.008), 0.);
    Craft *h = craft_half(b);
    Outlines eyes = {0};
    for (int i = 0; i < 8; i++) { double y = (i - 3.5) * 1.80; PUSH(mem, eyes, square(mem, y - 0.60, y + 0.60, 2.02, 2.86, 0.10)); }
    sheet(h, C, WOOD, W - 0.052, square(mem, -7.26, 7.26, FLOOR_AT, TOP - 0.03, 0.), eyes, 0.012);
    for (int i = 0; i < 8; i++) {
        double y = (i - 3.5) * 1.80;
        FOR(double, s, -1., 1.) {
            // Two benches that look at each other under each window.
            double at = y + s * 0.62, x0 = 0.38, x1 = W - 0.08, m = (x0 + x1) / 2., w = x1 - x0;
            bow_box(h, C, WOOD, d3(x0, at - 0.22, FLOOR_AT - 0.01), d3(x1, at + 0.24, FLOOR_AT + 0.30), 0.008);
            Stand f = stand_at(d3(m, at, FLOOR_AT + 0.365));
            gear_cushion(craft_on(h, C, CLOTH), f, d3(w - 0.02, 0.50, 0.14), 5., craft_sides(b, 16, 8));
            Stand k = stand_turn(stand_at(d3(m, at + s * 0.215, FLOOR_AT + 0.80)), 0, s * -7.);
            gear_cushion(craft_on(h, C, CLOTH), k, d3(w - 0.02, 0.12, 0.72), 5., craft_sides(b, 16, 8));
        }
        bow_box(h, C, WOOD, d3(0.36, y + 0.875, FLOOR_AT - 0.01), d3(W - 0.07, y + 0.925, FLOOR_AT + 1.24), 0.01);
        bow_box(h, C, WOOD, d3(W - 0.40, y - 0.02, FLOOR_AT + 0.66), d3(W - 0.06, y + 0.24, FLOOR_AT + 0.69), 0.008);
        // Racks of brass over them.
        FOR(double, x, 0.86, 0.96, 1.06, 1.16, 1.26) shell_rod(craft_on(h, C, BRASS), d3(x, y - 0.88, 2.93), d3(x, y + 0.88, 2.93), 0.008, 6);
        FOR(double, s, -0.6, 0.6) bow_pipe(h, C, BRASS, THE(D3s, {{W - 0.06, y + s, 2.94}}, {{0.85, y + s, 2.94}}, {{0.83, y + s, 3.02}}), 0.011, false);
        if (i % 2 == 0) craft_point(b, craft_name(mem, "seat_%d", i / 2 + 1), C, d3(0.85, y - 0.62, FLOOR_AT + 0.45), d3(0., 0., 180.));
    }
    bow_both(b, h);
    for (int i = 0; i < 5; i++) {
        D3 at = d3(0., (i - 2) * 2.7, TOP - 0.03);
        shell_turned(craft_on(b, C, BRASS), stand_turn(stand_at(at), 0, 180.), THE(D2s, {{0.09, -0.004}}, {{0.09, 0.01}}, {{0.02, 0.03}}, {{0.015, 0.09}}, {{0.06, 0.10}}, {{0.06, 0.115}}), 16);
        shell_turned(craft_on(b, C, LAMP), stand_turn(stand_at(dadd(at, d3(0., 0., -0.105))), 0, 180.), THE(D2s, {{0.05, 0.}}, {{0.085, 0.05}}, {{0.08, 0.11}}, {{0.04, 0.15}}, {{0., 0.155}}), 16);
    }
}

void wagon_coach(Craft *b) {
    craft_bone(b, C, "root", d3(0., 0., 1.1), d3(0., 0., 1.));
    sides(b);
    ends(b);
    over(b);
    room(b);
    RailWheel w = {0.46, RAIL_GAUGE, 0, 1.};
    rail_bogie(b, "front", C, -5.9, 2.4, 0.62, w, BOGIE_OLD);
    rail_bogie(b, "rear", C, 5.9, 2.4, 0.62, w, BOGIE_OLD);
}

// ---- the van
void wagon_goods(Craft *b) {
    Mem *mem = b->mem;
    craft_bone(b, C, "root", d3(0., 0., 1.1), d3(0., 0., 1.));
    double l = 6.10, w = 1.36, z0 = 1.16, z1 = 3.12, gap = 1.05;
    Craft *h = craft_half(b);
    // Boards on end, each by itself, between irons.
    double plank = 0.158;
    FOR(double, s, -1., 1.) {
        double a = s < 0. ? -l + 0.03 : gap, e = s < 0. ? -gap : l - 0.03;
        size_t n = place(round((e - a) / plank));
        for (size_t i = 0; i < n; i++) {
            double y0 = mix(a, e, (double)i / (double)n), y1 = mix(a, e, (double)(i + 1) / (double)n), off = 0.0025 * (double)((i * 7 + 3) % 4);
            bow_box(h, C, PAINT, d3(w - 0.045, y0 + 0.002, z0), d3(w - off, y1 - 0.002, z1), 0.006);
        }
        size_t m = 3;
        for (size_t i = 0; i <= m; i++) {
            double y = mix(a, e, (double)i / (double)m);
            y = within(y, a + 0.05, e - 0.05);
            bow_box(h, C, STEEL, d3(w - 0.002, y - 0.05, z0 - 0.04), d3(w + 0.012, y + 0.05, z1), 0.003);
            bow_box(h, C, STEEL, d3(w + 0.010, y - 0.008, z0 - 0.04), d3(w + 0.065, y + 0.008, z1), 0.003);
            for (int j = 0; j < 7; j++) FOR(double, d, -0.032, 0.032) shell_stud(craft_on(h, C, STEEL), d3(w + 0.011, y + d, z0 + 0.10 + 0.29 * j), d3(1., 0., 0.), 0.010, 6);
        }
        // One slanting iron in each bay but the middle's.
        FOR(size_t, i, 0, 2) {
            double y0 = mix(a, e, (double)i / (double)m) + 0.07, y1 = mix(a, e, (double)(i + 1) / (double)m) - 0.07;
            bool up = (i == 0) == (s < 0.);
            shell_swept(craft_on(h, C, STEEL), THE(D3s, {{w + 0.006, y0, up ? z0 + 0.05 : z1 - 0.05}}, {{w + 0.006, y1, up ? z1 - 0.05 : z0 + 0.05}}), drawn_boxed(mem, -0.045, -0.007, 0.045, 0.007, 0.), d3(1., 0., 0.), false);
        }
    }
    FOR(D3, q, {{z0 - 0.10, z0 + 0.02, 0.055}}, {{z1 - 0.02, z1 + 0.09, 0.040}}) bow_box(h, C, STEEL, d3(w - 0.05, -l, q.c[0]), d3(w + q.c[2], l, q.c[1]), 0.006);
    // The door hangs on rollers from a rail, slides back along the side.
    bow_box(h, C, STEEL, d3(w + 0.040, -gap - 0.12, z1 + 0.02), d3(w + 0.075, 3.35, z1 + 0.10), 0.006);
    bow_box(h, C, STEEL, d3(w + 0.040, -gap - 0.12, z0 - 0.09), d3(w + 0.115, 3.35, z0 - 0.05), 0.006);
    for (int i = 0; i < 9; i++) bow_box(h, C, STEEL, d3(w - 0.01, -1.02 + 0.53 * i, z1 + 0.03), d3(w + 0.05, -0.96 + 0.53 * i, z1 + 0.07), 0.);
    craft_bone(h, "door_l", C, d3(w + 0.10, 0., 2.1), d3(0., 0., 1.));
    double x = w + 0.080, y0 = -gap - 0.06, y1 = gap + 0.06;
    size_t n = 14;
    for (size_t i = 0; i < n; i++) bow_box(h, "door_l", PAINT, d3(x, mix(y0, y1, (double)i / (double)n) + 0.002, z0 - 0.045), d3(x + 0.032, mix(y0, y1, (double)(i + 1) / (double)n) - 0.002, z1 - 0.01), 0.006);
    FOR(double, z, z0 + 0.02, (z0 + z1) / 2., z1 - 0.075) bow_box(h, "door_l", STEEL, d3(x + 0.030, y0, z - 0.055), d3(x + 0.046, y1, z + 0.055), 0.004);
    FOR(double, y, y0 + 0.05, y1 - 0.05) bow_box(h, "door_l", STEEL, d3(x + 0.030, y - 0.05, z0 - 0.04), d3(x + 0.048, y + 0.05, z1 - 0.015), 0.004);
    FOR(D2, q, {{z0 + 0.08, (z0 + z1) / 2. - 0.06}}, {{z1 - 0.14, (z0 + z1) / 2. + 0.06}}) shell_swept(craft_on(h, "door_l", STEEL), THE(D3s, {{x + 0.038, y0 + 0.09, q.c[0]}}, {{x + 0.038, y1 - 0.09, q.c[1]}}), drawn_boxed(mem, -0.04, -0.007, 0.04, 0.007, 0.), d3(1., 0., 0.), false);
    FOR(double, y, y0 + 0.28, y1 - 0.28) {
        bow_box(h, "door_l", STEEL, d3(x + 0.026, y - 0.045, z1 - 0.12), d3(x + 0.040, y + 0.045, z1 + 0.13), 0.004);
        shell_turned(craft_on(h, "door_l", STEEL), stand_axle(d3(w + 0.045, y, z1 + 0.135)), THE(D2s, {{0.052, 0.}}, {{0.052, 0.008}}, {{0.036, 0.012}}, {{0.036, 0.026}}, {{0.052, 0.030}}, {{0.052, 0.038}}, {{0.02, 0.066}}), 16);
    }
    bow_pipe(h, "door_l", STEEL, THE(D3s, {{x + 0.03, y0 + 0.22, 1.72}}, {{x + 0.10, y0 + 0.22, 1.74}}, {{x + 0.10, y0 + 0.22, 1.98}}, {{x + 0.03, y0 + 0.22, 2.00}}), 0.014, false);
    bow_box(h, "door_l", STEEL, d3(x + 0.035, y0 - 0.16, 1.50), d3(x + 0.055, y0 + 0.30, 1.56), 0.005);
    bow_box(h, C, STEEL, d3(w, y0 - 0.20, 1.44), d3(x + 0.03, y0 - 0.12, 1.62), 0.006);
    // Steps under it and at two corners, rungs up one.
    FOR(double, y, -l + 0.42, l - 0.42) bow_pipe(h, C, STEEL, THE(D3s, {{w - 0.03, y - 0.19, 1.10}}, {{w + 0.02, y - 0.19, 0.56}}, {{w + 0.02, y + 0.19, 0.56}}, {{w - 0.03, y + 0.19, 1.10}}), 0.014, false);
    for (int i = 0; i < 6; i++) bow_pipe(h, C, STEEL, THE(D3s, {{w, l - 0.60, 1.42 + 0.33 * i}}, {{w + 0.09, l - 0.60, 1.42 + 0.33 * i}}, {{w + 0.09, l - 0.22, 1.42 + 0.33 * i}}, {{w, l - 0.22, 1.42 + 0.33 * i}}), 0.013, false);
    // The sole.
    bar(h, C, STEEL, THE(D2s, {{w - 0.18, 0.82}}, {{w - 0.02, 0.82}}, {{w - 0.02, 0.85}}, {{w - 0.02, z0 - 0.02}}, {{w - 0.18, z0 - 0.02}}), -l, l, 0.004);
    bow_box(h, C, STEEL, d3(0.70, -0.9, 0.50), d3(1.18, -0.2, 0.84), 0.03);
    bow_both(b, h);
    bow_box(b, C, STEEL, d3(-0.20, -l, 0.80), d3(0.20, l, z0 - 0.02), 0.01);
    for (int i = 0; i < 6; i++) bow_box(b, C, STEEL, d3(-w + 0.1, (i - 2.5) * 1.6 - 0.05, 0.92), d3(w - 0.1, (i - 2.5) * 1.6 + 0.05, z0 - 0.02), 0.);
    shell_rod(craft_on(b, C, STEEL), d3(-0.75, 1.0, 0.68), d3(-0.75, 1.95, 0.68), 0.15, 18);
    // The ends.
    FOR(double, to, -1., 1.) {
        size_t many = 16;
        for (size_t i = 0; i < many; i++) {
            double a = mix(z0, z1 + 0.05, (double)i / (double)many), e = mix(z0, z1 + 0.05, (double)(i + 1) / (double)many);
            bow_box(b, C, PAINT, d3(-w + 0.004, least(to * (l - 0.045), to * l), a + 0.002), d3(w - 0.004, most(to * (l - 0.045), to * l), e - 0.002), 0.006);
        }
        // Boards that close the bow above.
        bar(b, C, PAINT, vault(mem, w - 0.02, z1 + 0.03, z1 + 0.38, 0.01, 16), to < 0. ? -l : l - 0.045, to < 0. ? -l + 0.045 : l, 0.);
        FOR(double, q, -w + 0.05, -0.46, 0.46, w - 0.05) {
            bow_box(b, C, STEEL, d3(q - 0.05, least(to * l, to * (l + 0.014)), z0 - 0.12), d3(q + 0.05, most(to * l, to * (l + 0.014)), z1 + 0.09), 0.003);
            bow_box(b, C, STEEL, d3(q - 0.008, least(to * l, to * (l + 0.075)), z0 - 0.12), d3(q + 0.008, most(to * l, to * (l + 0.075)), z1 + 0.05), 0.003);
        }
        bow_box(b, C, STEEL, d3(-w - 0.05, least(to * (l - 0.02), to * (l + 0.10)), 0.80), d3(w + 0.05, most(to * (l - 0.02), to * (l + 0.10)), z0 - 0.02), 0.012);
        rail_buffers(b, C, to * (l + 0.095), 1.0, to);
        craft_point(b, to < 0. ? "couple_front" : "couple_rear", C, d3(0., to * (l + 0.72), 1.0), d3(0., 0., 0.));
        for (int i = 0; i < 6; i++) bow_pipe(b, C, STEEL, THE(D3s, {{to * 0.72, to * l, 1.36 + 0.33 * i}}, {{to * 0.72, to * (l + 0.10), 1.36 + 0.33 * i}}, {{to * 1.12, to * (l + 0.10), 1.36 + 0.33 * i}}, {{to * 1.12, to * l, 1.36 + 0.33 * i}}), 0.013, false);
    }
    // A wheel for the brake, up at one end.
    shell_rod(craft_on(b, C, STEEL), d3(-0.92, l + 0.12, 0.95), d3(-0.92, l + 0.12, 3.35), 0.017, 10);
    craft_bone(b, "brake", C, d3(-0.92, l + 0.12, 3.36), d3(0., 0., 1.));
    shell_hoop(craft_on(b, "brake", STEEL), stand_at(d3(-0.92, l + 0.12, 3.36)), ({ D2s o = drawn_disc(mem, 0.20, 0., 0.014, 8); PUSH(mem, o, AT(o, 0)); o; }), 28);
    for (int i = 0; i < 5; i++) shell_rod(craft_on(b, "brake", STEEL), d3(-0.92, l + 0.12, 3.36), d3(-0.92 + 0.20 * cos(i * TAU / 5.), l + 0.12 + 0.20 * sin(i * TAU / 5.), 3.36), 0.010, 8);
    shell_rod(craft_on(b, "brake", STEEL), d3(-0.92, l + 0.12, 3.33), d3(-0.92, l + 0.12, 3.39), 0.035, 12);
    // The roof, its joints, planks to walk on.
    bar(b, C, SECOND, vault(mem, w + 0.09, z1 + 0.085, z1 + 0.47, 0.02, craft_sides(b, 24, 2)), -l - 0.09, l + 0.09, 0.006);
    for (int i = 0; i < 9; i++) {
        double y = (i - 4) * 1.5;
        D3s line = {0};
        D2s o = vault(mem, w + 0.09, z1 + 0.085, z1 + 0.47, 0.02, craft_sides(b, 24, 2));
        for (size_t j = 2; j < o.n; j++) PUSH(mem, line, d3(AT(o, j).c[0], y, AT(o, j).c[1]));
        shell_swept(craft_on(b, C, SECOND), line, drawn_boxed(mem, -0.03, -0.012, 0.03, 0.016, 0.), d3(0., 1., 0.), false);
    }
    FOR(double, q, -0.20, 0., 0.20) bow_box(b, C, WOOD, d3(q - 0.092, -l - 0.12, z1 + 0.535), d3(q + 0.092, l + 0.12, z1 + 0.57), 0.006);
    for (int i = 0; i < 8; i++) bow_box(b, C, STEEL, d3(-0.29, (i - 3.5) * 1.62 - 0.02, z1 + 0.44), d3(0.29, (i - 3.5) * 1.62 + 0.02, z1 + 0.534), 0.);
    // Within: a floor of boards.
    for (int i = 0; i < 9; i++) bow_box(b, C, WOOD, d3(mix(-w + 0.05, w - 0.05, i / 9.) + 0.002, -l + 0.05, z0 - 0.015), d3(mix(-w + 0.05, w - 0.05, (i + 1) / 9.) - 0.002, l - 0.05, z0 + 0.03), 0.004);
    craft_point(b, "cargo", C, d3(0., 0., z0 + 0.03), d3(0., 0., 0.));
    RailWheel wheel = {0.46, RAIL_GAUGE, 0, 1.};
    rail_bogie(b, "front", C, -4.3, 1.8, 0.66, wheel, BOGIE_FREIGHT);
    rail_bogie(b, "rear", C, 4.3, 1.8, 0.66, wheel, BOGIE_FREIGHT);
}

// ---- the mine's cart
static D3s ring(Mem *mem, double x, double y, double z, double r) {
    D3s o = {0};
    D2s of = drawn_boxed(mem, -x, -y, x, y, r);
    EACH(D2, q, of) PUSH(mem, o, d3(q.c[0], q.c[1], z));
    return o;
}
void wagon_mine(Craft *b) {
    Mem *mem = b->mem;
    double g = 0.60, r = 0.17, base = 0.34;
    craft_bone(b, C, "root", d3(0., 0., 0.35), d3(0., 0., 1.));
    RailWheel w = {r, g, 6, 0.55};
    rail_pair(b, "wheel_front", C, d3(0., -base, r), w, STEEL);
    rail_pair(b, "wheel_rear", C, d3(0., base, r), w, STEEL);
    // Two beams of wood shod with iron, crossed at the ends.
    Craft *h = craft_half(b);
    bow_box(h, C, WOOD, d3(0.17, -0.80, 0.24), d3(0.245, 0.80, 0.37), 0.008);
    FOR(double, y, -base, base) {
        bow_box(h, C, STEEL, d3(0.160, y - 0.075, 0.115), d3(0.255, y + 0.075, 0.245), 0.012);
        FOR(double, d, -0.06, 0.06) shell_stud(craft_on(h, C, STEEL), d3(0.255, y + d, 0.22), d3(1., 0., 0.), 0.011, 6);
        bow_box(h, C, STEEL, d3(0.243, y - 0.10, 0.27), d3(0.252, y + 0.10, 0.31), 0.002);
    }
    FOR(double, y, -0.72, 0.72) FOR(double, z, 0.275, 0.335) shell_stud(craft_on(h, C, STEEL), d3(0.246, y, z), d3(1., 0., 0.), 0.012, 6);
    bow_both(b, h);
    FOR(double, to, -1., 1.) {
        bow_box(b, C, WOOD, d3(-0.34, least(to * 0.80, to * 0.90), 0.225), d3(0.34, most(to * 0.80, to * 0.90), 0.385), 0.012);
        bow_box(b, C, STEEL, d3(-0.30, least(to * 0.90, to * 0.912), 0.245), d3(0.30, most(to * 0.90, to * 0.912), 0.365), 0.004);
        FOR(double, x, -0.24, 0.24) shell_stud(craft_on(b, C, STEEL), d3(x, to * 0.912, 0.305), d3(0., to, 0.), 0.014, 6);
        // A hook, and a link hung on it.
        bow_pipe(b, C, STEEL, THE(D3s, {{0., to * 0.90, 0.30}}, {{0., to * 0.985, 0.30}}, {{0., to * 1.03, 0.325}}, {{0., to * 1.02, 0.365}}, {{0., to * 0.985, 0.365}}), 0.014, true);
        D3s l = {0};
        D2s disc = drawn_disc(mem, 0., 0., 1., 16);
        EACH(D2, q, disc) PUSH(mem, l, d3(0.030 * q.c[0], to * (1.012 + 0.012 * q.c[1]), 0.245 + 0.075 * q.c[1]));
        shell_swept(craft_on(b, C, STEEL), l, drawn_disc(mem, 0., 0., 0.0085, 8), d3(0., to, 0.), true);
        craft_point(b, to < 0. ? "couple_front" : "couple_rear", C, d3(0., to * 1.03, 0.30), d3(0., 0., 0.));
    }
    // Cradles, and the pin on the left that the tub tips about.
    FOR(double, y, -0.52, 0.52) bow_box(b, C, STEEL, d3(-0.33, y - 0.03, 0.37), d3(0.36, y + 0.03, 0.405), 0.004);
    shell_rod(craft_on(b, C, STEEL), d3(0.345, -0.60, 0.425), d3(0.345, 0.60, 0.425), 0.017, 12);
    FOR(double, y, -0.58, -0.46, 0.46, 0.58) bow_box(b, C, STEEL, d3(0.315, y - 0.012, 0.37), d3(0.375, y + 0.012, 0.450), 0.004);
    const char *t = "tub";
    craft_bone(b, t, C, d3(0.345, 0., 0.425), d3(0., 1., 0.));
    double k = 0.012, z0 = 0.42, z1 = 1.02;
    Rings cup = {0};
    double x0 = 0.31, y0 = 0.62, x1 = 0.44, y1 = 0.78, f = 0.05;
    PUSH(mem, cup, ring(mem, x0 - 0.03, y0 - 0.03, z0, f)); PUSH(mem, cup, ring(mem, x0, y0, z0 + 0.03, f)); PUSH(mem, cup, ring(mem, x1, y1, z1, f));
    PUSH(mem, cup, ring(mem, x1 - k, y1 - k, z1, f - 0.01)); PUSH(mem, cup, ring(mem, x0 - k, y0 - k, z0 + 0.035, f - 0.01)); PUSH(mem, cup, ring(mem, x0 - 0.04, y0 - 0.04, z0 + 0.014, f - 0.01));
    shell_loft(craft_on(b, t, PAINT), cup, true, true, true);
    // A rolled lip, a band round it, irons down its sides, rivets.
    D3s lip = ring(mem, x1 - k / 2., y1 - k / 2., z1 + 0.004, f);
    shell_swept(craft_on(b, t, STEEL), lip, drawn_disc(mem, 0., 0., 0.017, 10), d3(0., 0., 1.), true);
    double band = 0.72, u = (band - z0 - 0.03) / (z1 - z0 - 0.03);
    shell_swept(craft_on(b, t, STEEL), ring(mem, mix(x0, x1, u) + 0.004, mix(y0, y1, u) + 0.004, band, f), drawn_boxed(mem, -0.006, -0.028, 0.006, 0.028, 0.), d3(0., 0., 1.), true);
    double tilt = atan2(x1 - x0, z1 - z0 - 0.03) * 180. / PI, tilty = atan2(y1 - y0, z1 - z0 - 0.03) * 180. / PI;
    FOR(double, s, -1., 1.) {
        for (int i = 0; i < 5; i++) {
            double y = (i - 2) * 0.27;
            if (i % 2 == 0) {
                shell_block(craft_on(b, t, STEEL), stand_turn(stand_at(d3(s * mix(x0, x1, 0.5), y * 0.98, (z0 + z1) / 2. + 0.015)), 1, s * tilt), d3(-0.004, -0.022, -0.27), d3(s > 0. ? 0.012 : 0.004, 0.022, 0.27), 0.002);
                if (s < 0.) shell_block(craft_on(b, t, STEEL), stand_turn(stand_at(d3(s * mix(x0, x1, 0.5), y * 0.98, (z0 + z1) / 2. + 0.015)), 1, s * tilt), d3(-0.012, -0.022, -0.27), d3(-0.003, 0.022, 0.27), 0.002);
                for (int j = 0; j < 5; j++) { double v = 0.1 + 0.19 * j; shell_stud(craft_on(b, t, STEEL), d3(s * (mix(x0, x1, v) + 0.011), y * 0.98, mix(z0 + 0.03, z1, v)), d3(s, 0., 0.), 0.011, 6); }
            }
        }
        for (int i = 0; i < 3; i++) {
            double x = (i - 1) * 0.24;
            shell_block(craft_on(b, t, STEEL), stand_turn(stand_at(d3(x, s * mix(y0, y1, 0.5), (z0 + z1) / 2. + 0.015)), 0, -s * tilty), d3(-0.022, s > 0. ? -0.004 : -0.012, -0.27), d3(0.022, s > 0. ? 0.012 : 0.004, 0.27), 0.002);
            for (int j = 0; j < 5; j++) { double v = 0.1 + 0.19 * j; shell_stud(craft_on(b, t, STEEL), d3(x, s * (mix(y0, y1, v) + 0.011), mix(z0 + 0.03, z1, v)), d3(0., s, 0.), 0.011, 6); }
        }
        // A grip at each end.
        bow_pipe(b, t, STEEL, THE(D3s, {{-0.13, s * (y1 - 0.03), 0.90}}, {{-0.13, s * (y1 + 0.045), 0.91}}, {{0.13, s * (y1 + 0.045), 0.91}}, {{0.13, s * (y1 - 0.03), 0.90}}), 0.012, false);
    }
    // The catch that holds it down on the right.
    craft_bone(b, "catch", C, d3(-0.36, 0., 0.37), d3(0., 1., 0.));
    bow_box(b, "catch", STEEL, d3(-0.375, -0.035, 0.33), d3(-0.355, 0.035, 0.56), 0.005);
    bow_box(b, "catch", STEEL, d3(-0.42, -0.025, 0.52), d3(-0.36, 0.025, 0.545), 0.005);
    bow_box(b, C, STEEL, d3(-0.36, -0.06, 0.31), d3(-0.17, 0.06, 0.35), 0.006);
    // What is in it, by itself, so that a game may take it out.
    craft_bone(b, "load", t, d3(0., 0., 0.9), d3(0., 0., 1.));
    rail_heap(b, "load", COAL, d3(-x1 + 0.055, -y1 + 0.055, z1 - 0.14), d3(x1 - 0.055, y1 - 0.055, z1 - 0.05), 0.17, 0.085, 11);
    craft_point(b, "seat", t, d3(0., 0.1, z0 + 0.05), d3(0., 0., 0.));
}
