// What a horse draws: wheels of wood shod with iron, a closed carriage on springs whose fore axle steers, and a farm's cart on two wheels.
#include "vehicle/roll.h"

static const char *const C = "chassis";

void wain_wheel(Craft *b, const char *bone, D3 at, WainWheel w) {
    // About a frame's z, which goes out of the vehicle; the spokes lean out to the rim, as a wheelwright sets them.
    Stand f = stand_axle(at);
    size_t n = craft_sides(b, 48, 4), hub = craft_sides(b, 20, 4);
    double t = w.wide / 2., deep = w.wide * 1.5, in = w.r - 0.012 - deep, d = w.deep;
    shell_hoop(craft_on(b, bone, w.of), f, THE(D2s, {{in + 0.006, d - t * 0.86}}, {{w.r - 0.012, d - t * 0.92}}, {{w.r - 0.012, d + t * 0.92}}, {{in + 0.006, d + t * 0.86}}, {{in, d + t * 0.55}}, {{in, d - t * 0.55}}, {{in + 0.006, d - t * 0.86}}), n);
    shell_hoop(craft_on(b, bone, w.tyre), f, THE(D2s, {{w.r - 0.013, d - t}}, {{w.r - 0.002, d - t}}, {{w.r, d - t * 0.85}}, {{w.r, d + t * 0.85}}, {{w.r - 0.002, d + t}}, {{w.r - 0.013, d + t}}, {{w.r - 0.013, d - t}}), n);
    // Bent pieces make the rim, two spokes to each: a seam and a strap of iron between them.
    for (int i = 0; i < w.spokes / 2; i++) {
        double a = (i * 2 + 0.5) * TAU / w.spokes, m = (in + w.r - 0.012) / 2.;
        Stand k = {stand_of(f, d3(m * cos(a), m * sin(a), d)), stand_dir(f, d3(cos(a), sin(a), 0.)), stand_dir(f, d3(-sin(a), cos(a), 0.)), f.z};
        shell_block(craft_on(b, bone, w.tyre), k, d3(-deep / 2. - 0.004, -0.022, -t * 0.90 - 0.003), d3(deep / 2. - 0.002, 0.022, t * 0.90 + 0.003), 0.003);
    }
    for (int i = 0; i < w.spokes; i++) {
        double a = i * TAU / w.spokes, wide = w.wide * 0.52;
        Stand k = {stand_of(f, d3(0., 0., 0.)), stand_dir(f, d3(-sin(a), cos(a), 0.)), f.z, stand_dir(f, d3(cos(a), sin(a), 0.))};
        Rings r = {0};
        FOR(D3, q, {{0.60, 1.15, 0.72}}, {{0.52, 0.95, 0.85}}, {{0.42, 0.62, 1.4}}, {{0.40, 0.55, 0.}}) {
            double out = q_i == 0 ? w.nave * 0.72 : q_i == 1 ? w.nave * 1.25 : q_i == 2 ? mix(w.nave, in, 0.45) : in + 0.004;
            double lean = d * (out - w.nave) / (in - w.nave), p = wide * q.c[0], s = wide * q.c[1];
            D3s o = {0};
            for (size_t j = 0, m = craft_sides(b, 8, 4); j < m; j++) { double u = TAU * ((double)j + 0.5) / (double)m; PUSH(b->mem, o, stand_of(k, d3(p * cos(u), lean + s * sin(u), out))); }
            PUSH(b->mem, r, o);
        }
        shell_loft(craft_on(b, bone, w.of), r, true, false, false);
    }
    // The nave, banded, with a cap of metal.
    double k = w.nave, l = w.nave * 1.35;
    shell_turned(craft_on(b, bone, w.of), f, THE(D2s, {{0., -l}}, {{k * 0.62, -l}}, {{k * 0.82, -l * 0.62}}, {{k, -l * 0.28}}, {{k, l * 0.34}}, {{k * 0.80, l * 0.70}}, {{k * 0.66, l * 1.12}}, {{0., l * 1.12}}), hub);
    FOR(D3, q, {{-0.95, 0.72, 0.11}}, {{-0.42, 0.98, 0.10}}, {{0.52, 0.96, 0.10}}, {{1.0, 0.74, 0.11}}) shell_hoop(craft_on(b, bone, w.tyre), f, THE(D2s, {{k * q.c[1] * 0.9, l * (q.c[0] - q.c[2])}}, {{k * q.c[1] + 0.006, l * (q.c[0] - q.c[2])}}, {{k * q.c[1] + 0.006, l * (q.c[0] + q.c[2])}}, {{k * q.c[1] * 0.9, l * (q.c[0] + q.c[2])}}, {{k * q.c[1] * 0.9, l * (q.c[0] - q.c[2])}}), hub);
    shell_turned(craft_on(b, bone, w.tyre == BRASS ? BRASS : w.tyre), f, THE(D2s, {{k * 0.42, l * 1.10}}, {{k * 0.42, l * 1.42}}, {{k * 0.34, l * 1.52}}, {{0., l * 1.55}}), hub);
}

/// A spring of leaves bent into an eye at both ends: two bows, one on the other, between two heights.
static void spring(Craft *b, const char *bone, D3 low, double half, double high, double w, bool whole) {
    size_t n = craft_sides(b, 10, 2);
    FOR(double, s, 1., -1.) {
        if (s < 0. && !whole) break;
        for (int leaf = 0; leaf < 4; leaf++) {
            double l = half * (1. - 0.21 * leaf);
            D3s line = {0};
            for (size_t i = 0; i <= n; i++) {
                double u = 2. * (double)i / (double)n - 1., y = u * l, z = (y / half) * (y / half) * high * 0.5;
                // The lower bow hangs, the upper stands on its ends.
                PUSH(b->mem, line, d3(low.c[0], low.c[1] + y, s > 0. ? low.c[2] + z + 0.008 * leaf : low.c[2] + high - z - 0.008 * leaf));
            }
            shell_swept(craft_on(b, bone, STEEL), line, drawn_boxed(b->mem, -w / 2., -0.0036, w / 2., 0.0036, 0.), d3(0., 0., 1.), false);
        }
    }
    if (whole) FOR(double, s, -1., 1.) shell_rod(craft_on(b, bone, STEEL), d3(low.c[0] - w * 0.62, low.c[1] + s * half, low.c[2] + high / 2.), d3(low.c[0] + w * 0.62, low.c[1] + s * half, low.c[2] + high / 2.), 0.016, 12);
    FOR(double, z, low.c[2] + 0.010, low.c[2] + high - 0.010) { if (z > low.c[2] + 0.02 && !whole) break; bow_box(b, bone, STEEL, d3(low.c[0] - w * 0.66, low.c[1] - 0.035, z - 0.026), d3(low.c[0] + w * 0.66, low.c[1] + 0.035, z + 0.026), 0.006); }
}

/// Shafts for one horse on a bone that rises and falls: what they are bent through on the left, with irons, and a bar to pull by.
static void shafts(Craft *b, const char *parent, D3 hinge, D3s line, double r) {
    const char *s = "shafts";
    craft_bone(b, s, parent, hinge, d3(1., 0., 0.));
    Craft *h = craft_half(b);
    D3s l = drawn_curve(b->mem, line, craft_sides(b, 5, 1));
    shell_tube(craft_on(h, s, WOOD), l, r, craft_sides(b, 12, 4));
    D3 tip = AT(line, line.n - 1), was = AT(line, line.n - 2);
    D3 way = dunit(dsub(tip, was));
    shell_rod(craft_on(h, s, BRASS), dmad(tip, way, -0.05), dmad(tip, way, 0.012), r + 0.004, 14);
    size_t n = l.n;
    FOR(double, q, 0.30, 0.52, 0.80) {
        size_t i = place(q * (double)(n - 1));
        D3 p = AT(l, i), d = dunit(dsub(AT(l, i + 1), p));
        shell_rod(craft_on(h, s, STEEL), dmad(p, d, -0.022), dmad(p, d, 0.022), r + 0.005, 14);
        if (q_i) bow_pipe(h, s, STEEL, KEPT(b->mem, D3s, dadd(p, d3(0., -0.05, r)), dadd(p, d3(0., -0.045, r + 0.035)), dadd(p, d3(0., 0.045, r + 0.035)), dadd(p, d3(0., 0.05, r))), 0.0065, false);
    }
    bow_both(b, h);
}

static D2s clipped(Mem *mem, D2s o, double z, bool over) {
    // What of an outline is above a height, or below it.
    D2s r = {0};
    for (size_t i = 0; i < o.n; i++) {
        D2 a = AT(o, i), c = AT(o, (i + 1) % o.n);
        bool ina = (a.c[1] >= z) == over, inc = (c.c[1] >= z) == over;
        if (ina) PUSH(mem, r, a);
        if (ina != inc) PUSH(mem, r, d2(mix(a.c[0], c.c[0], (z - a.c[1]) / (c.c[1] - a.c[1])), z));
    }
    return car_dedup(mem, r);
}

/// An outline that ends at a height, with a door's cut into that edge: no hole, so nothing of it is left across the door.
static D2s notched(Mem *mem, D2s o, D2s door, double z) {
    D2s r = {0};
    size_t n = o.n, m = door.n, at = 0;
    for (size_t j = 0; j < m; j++) if (fabs(AT(door, j).c[1] - z) < 1e-9 && fabs(AT(door, (j + 1) % m).c[1] - z) < 1e-9) at = j;
    for (size_t i = 0; i < n; i++) {
        PUSH(mem, r, AT(o, i));
        if (fabs(AT(o, i).c[1] - z) > 1e-9 || fabs(AT(o, (i + 1) % n).c[1] - z) > 1e-9) continue;
        for (size_t j = 0; j < m; j++) PUSH(mem, r, AT(door, (at + m - j) % m));
    }
    return r;
}

// ---- the carriage: its body is one line seen from the side, bent a little out to the belt
typedef struct { Bow line; } Shape;
static const double BELT = 1.36, WIDE = 0.665;
static double broad(double z) { return z < BELT ? WIDE - 0.115 * power((BELT - z) / 0.74, 2) : WIDE - 0.022 * power((z - BELT) / 0.8, 2); }
static D3 flank_at(const void *of, D2 q) { (void)of; return d3(broad(q.c[1]), q.c[0], q.c[1]); }
static D3 round_at(const void *of, D2 q) {
    const Shape *k = of;
    D2 p = bow_at(&k->line, q.c[1]);
    return d3(-q.c[0] / WIDE * broad(p.c[1]), p.c[0], p.c[1]);
}

static void lamp(Craft *h, D3 at) {
    // A lantern of brass with three panes and a chimney.
    Stand f = stand_at(at);
    shell_turned(craft_on(h, C, BRASS), stand_turn(f, 2, 45.), THE(D2s, {{0.02, -0.17}}, {{0.026, -0.155}}, {{0.018, -0.13}}, {{0.030, -0.10}}, {{0.088, -0.085}}, {{0.094, -0.078}}, {{0.094, -0.066}}, {{0., -0.066}}), 4);
    shell_turned(craft_on(h, C, BRASS), stand_turn(f, 2, 45.), THE(D2s, {{0.080, 0.082}}, {{0.104, 0.084}}, {{0.104, 0.094}}, {{0.050, 0.135}}, {{0.040, 0.14}}, {{0.040, 0.16}}, {{0.052, 0.165}}, {{0.030, 0.19}}, {{0., 0.20}}), 4);
    FOR(D2, q, {{-1., -1.}}, {{1., -1.}}, {{1., 1.}}, {{-1., 1.}}) bow_box(h, C, BRASS, dadd(at, d3(q.c[0] * 0.058 - 0.005, q.c[1] * 0.058 - 0.005, -0.07)), dadd(at, d3(q.c[0] * 0.058 + 0.005, q.c[1] * 0.058 + 0.005, 0.084)), 0.);
    bow_box(h, C, GLASS, dadd(at, d3(-0.055, -0.055, -0.066)), dadd(at, d3(0.055, 0.055, 0.082)), 0.);
    shell_turned(craft_on(h, C, SAIL), f, THE(D2s, {{0.014, -0.066}}, {{0.014, -0.01}}, {{0., -0.008}}), 10);
    shell_turned(craft_on(h, C, LAMP), f, THE(D2s, {{0.004, -0.008}}, {{0.012, 0.006}}, {{0.008, 0.028}}, {{0., 0.048}}), 10);
}
static void guard(Craft *h, const char *bone, double x, double y, double z, double r, double a0, double a1, double w) {
    // Leather on an iron, over a wheel.
    D3s l = {0};
    size_t n = craft_sides(h, 16, 2);
    for (size_t i = 0; i <= n; i++) { double a = mix(a0, a1, (double)i / (double)n) * PI / 180.; PUSH(h->mem, l, d3(x, y - r * cos(a), z + r * sin(a))); }
    shell_swept(craft_on(h, bone, TRIM), l, THE(D2s, {{-w, -0.016}}, {{0., -0.005}}, {{w, -0.016}}, {{w, -0.010}}, {{0., 0.004}}, {{-w, -0.010}}), d3(0., 0., 1.), false);
}

void wain_carriage(Craft *b) {
    Mem *mem = b->mem;
    craft_bone(b, C, "root", d3(0., 0.2, 0.85), d3(0., 0., 1.));
    double front = -1.32, rear = 0.92, x = 0.76;
    WainWheel small = {0.46, 0.036, 0.058, 0.03, 12, WOOD, TRIM}, big = {0.58, 0.038, 0.062, 0.035, 14, WOOD, TRIM};
    // The body.
    Shape k = {bow_new(mem, THE(D3s, {{-0.44, BELT, 0.}}, {{-0.40, 0.98, 0.30}}, {{-0.62, 0.66, 0.07}}, {{0.30, 0.60, 0.60}}, {{0.86, 0.80, 0.45}}, {{1.02, BELT, 1.2}}, {{0.96, 2.14, 0.13}}, {{-0.46, 2.14, 0.10}}), true)};
    D2s line = {0};
    size_t many = craft_sides(b, 96, 4);
    for (size_t i = 0; i < many; i++) PUSH(mem, line, bow_at(&k.line, k.line.all * (double)i / (double)many));
    Surf flank = {flank_at, NULL}, about = {round_at, &k};
    Lay l = craft_lay(b, 0.07);
    l.gap = 0.0005; l.back = true; l.deep = 0.022;
    double dy0 = -0.37, dy1 = 0.30, foot = 0.70, head = 2.03;
    D2s door = drawn_round(mem, THE(D3s, {{dy0 - 0.045, foot, 0.10}}, {{dy1, foot, 0.12}}, {{dy1, head, 0.04}}, {{dy0, head, 0.04}}, {{dy0, 1.02, 0.25}}), 5);
    D2s eye = drawn_round(mem, THE(D3s, {{dy0 + 0.075, BELT + 0.06, 0.03}}, {{dy1 - 0.075, BELT + 0.06, 0.03}}, {{dy1 - 0.075, head - 0.07, 0.05}}, {{dy0 + 0.075, head - 0.07, 0.05}}), 4);
    Craft *h = craft_half(b);
    D2s low = clipped(mem, line, BELT, false), up = clipped(mem, line, BELT, true);
    // Cut round the door, which is as wide as what is between: the piece before it and the one behind.
    shell_panel(craft_on(h, C, PAINT), flank, notched(mem, low, clipped(mem, door, BELT, false), BELT), (Outlines){0}, l);
    shell_panel(craft_on(h, C, TRIM), flank, notched(mem, up, clipped(mem, door, BELT, true), BELT), (Outlines){0}, l);
    const char *d = "door_l";
    craft_bone(h, d, C, d3(broad(1.4), dy1, 1.35), d3(0., 0., 1.));
    D2s leaf = car_drawn_in(mem, flank, door, 0.005);
    Lay on = l;
    on.out = 0.004;
    shell_panel(craft_on(h, d, PAINT), flank, clipped(mem, leaf, BELT, false), (Outlines){0}, on);
    shell_panel(craft_on(h, d, TRIM), flank, clipped(mem, leaf, BELT, true), THE(Outlines, eye), on);
    Lay sash = on;
    sash.out = 0.007; sash.r = 0.003; sash.deep = 0.020;
    D2s in = car_drawn_in(mem, flank, eye, 0.028);
    shell_panel(craft_on(h, d, WOOD), flank, eye, THE(Outlines, in), sash);
    shell_panel(craft_on(h, d, GLASS), flank, car_drawn_in(mem, flank, eye, 0.022), (Outlines){0}, (Lay){.step = craft_step(b, 0.3), .out = -0.004});
    // Mouldings of brass along the belt and round the panels.
    FOR(int, i, 0, 1, 2) {
        D3s q = {0};
        double y0 = PICK(double, i, -0.43, dy0 + 0.012, dy1 + 0.010), y1 = PICK(double, i, dy0 - 0.010, dy1 - 0.012, 1.005);
        for (int j = 0; j <= 6; j++) PUSH(mem, q, d3(broad(BELT) + (i == 1 ? 0.006 : 0.002), mix(y0, y1, j / 6.), BELT));
        shell_swept(craft_on(h, i == 1 ? d : C, BRASS), q, THE(D2s, {{-0.011, -0.004}}, {{0.011, -0.004}}, {{0.007, 0.007}}, {{-0.007, 0.007}}), d3(1., 0., 0.), false);
    }
    FOR(int, i, 0, 1) {
        D2s o = i ? drawn_round(mem, THE(D3s, {{dy1 + 0.06, 0.80, 0.08}}, {{0.62, 0.80, 0.10}}, {{0.90, BELT - 0.10, 0.10}}, {{dy1 + 0.06, BELT - 0.07, 0.05}}), 5) : drawn_round(mem, THE(D3s, {{dy0 + 0.03, 0.78, 0.06}}, {{dy1 - 0.06, 0.78, 0.06}}, {{dy1 - 0.06, BELT - 0.07, 0.05}}, {{dy0 + 0.07, BELT - 0.07, 0.05}}), 5);
        D3s q = {0};
        EACH(D2, p, o) PUSH(mem, q, d3(broad(p.c[1]) + (i ? 0.001 : 0.005), p.c[0], p.c[1]));
        shell_swept(craft_on(h, i ? C : d, BRASS), q, THE(D2s, {{-0.005, -0.004}}, {{0.005, -0.004}}, {{0.003, 0.003}}, {{-0.003, 0.003}}), d3(1., 0., 0.), true);
    }
    // Its handle, hinges, an iron to pull up by, a step below.
    shell_turned(craft_on(h, d, BRASS), stand_axle(d3(broad(1.25) + 0.002, dy0 + 0.05, 1.27)), THE(D2s, {{0.022, 0.}}, {{0.022, 0.006}}, {{0.008, 0.010}}, {{0.008, 0.045}}, {{0., 0.046}}), 12);
    shell_rod(craft_on(h, d, BRASS), d3(broad(1.25) + 0.042, dy0 + 0.05, 1.31), d3(broad(1.25) + 0.042, dy0 + 0.05, 1.23), 0.009, 10);
    FOR(double, z, 0.92, 1.5, 1.92) shell_rod(craft_on(h, d, BRASS), d3(broad(z) + 0.008, dy1, z - 0.035), d3(broad(z) + 0.008, dy1, z + 0.035), 0.010, 8);
    bow_pipe(h, C, BRASS, THE(D3s, {{broad(1.6), dy1 + 0.09, 1.50}}, {{broad(1.6) + 0.05, dy1 + 0.09, 1.52}}, {{broad(1.6) + 0.05, dy1 + 0.09, 1.76}}, {{broad(1.6), dy1 + 0.09, 1.78}}), 0.009, true);
    bow_pipe(h, C, STEEL, THE(D3s, {{0.46, -0.18, 0.63}}, {{0.66, -0.18, 0.55}}, {{0.70, -0.18, 0.36}}, {{0.70, 0.12, 0.36}}, {{0.66, 0.12, 0.55}}, {{0.46, 0.12, 0.63}}), 0.011, false);
    bow_box(h, C, STEEL, d3(0.60, -0.19, 0.350), d3(0.78, 0.13, 0.362), 0.004);
    lamp(h, d3(0.80, -0.50, 1.62));
    bow_pipe(h, C, BRASS, THE(D3s, {{0.60, -0.42, 1.52}}, {{0.72, -0.46, 1.50}}, {{0.80, -0.50, 1.46}}), 0.010, true);
    guard(h, C, x + 0.03, rear, 0.58, 0.68, 40., 150., 0.075);
    FOR(double, a, 60., 125.) bow_rod(h, C, STEEL, d3(0.52, rear - 0.2 * cos(a * PI / 180.), 0.95), d3(x + 0.03, rear - 0.67 * cos(a * PI / 180.), 0.58 + 0.67 * sin(a * PI / 180.)), 0.008);
    bow_both(b, h);
    // Round it: before, over, behind, below, with a pane before and one behind.
    double all = k.line.all, back = 0., look0 = 0., look1 = 0., pane0 = 0., pane1 = 0.;
    for (int i = 0; i < 4000; i++) {
        double s = all * i / 4000.;
        D2 p = bow_at(&k.line, s);
        if (p.c[0] > 0.5) { if (p.c[1] < BELT) back = s; if (p.c[1] < 1.56) pane0 = s; if (p.c[1] < 1.88 && s < all * 0.75) pane1 = s; }
        else if (s > all / 2.) { if (p.c[1] > 1.98) look0 = s; if (p.c[1] > BELT + 0.07) look1 = s; }
    }
    double e = WIDE;
    D2s glass = drawn_boxed(mem, -0.47, look0, 0.47, look1, 0.04), little = drawn_boxed(mem, -0.24, pane0, 0.24, pane1, 0.08);
    shell_panel(craft_on(b, C, PAINT), about, THE(D2s, {{-e, 0.}}, {{e, 0.}}, {{e, back}}, {{-e, back}}), (Outlines){0}, l);
    shell_panel(craft_on(b, C, TRIM), about, THE(D2s, {{-e, back}}, {{e, back}}, {{e, all}}, {{-e, all}}), THE(Outlines, glass, little), l);
    FOR(int, i, 0, 1) {
        D2s o = i ? glass : little;
        shell_panel(craft_on(b, C, WOOD), about, o, THE(Outlines, car_drawn_in(mem, about, o, 0.03)), sash);
        shell_panel(craft_on(b, C, GLASS), about, car_drawn_in(mem, about, o, 0.024), (Outlines){0}, (Lay){.step = craft_step(b, 0.3), .out = -0.004});
    }
    // A gutter round the roof, a rail of brass on it.
    FOR(double, s, -1., 1.) bow_box(b, C, BRASS, d3(s * 0.652 - 0.010, -0.42, 2.075), d3(s * 0.652 + 0.010, 0.93, 2.092), 0.005);
    D3s rail = {0};
    D2s plan = drawn_boxed(mem, -0.52, -0.33, 0.52, 0.84, 0.10);
    EACH(D2, q, plan) PUSH(mem, rail, d3(q.c[0], q.c[1], 2.235));
    shell_swept(craft_on(b, C, BRASS), rail, drawn_disc(mem, 0., 0., 0.009, 8), d3(0., 0., 1.), true);
    FOR(D2, q, {{-0.52, -0.2}}, {{-0.52, 0.25}}, {{-0.52, 0.7}}, {{0.52, -0.2}}, {{0.52, 0.25}}, {{0.52, 0.7}}, {{-0.25, 0.84}}, {{0.25, 0.84}}, {{-0.25, -0.33}}, {{0.25, -0.33}}) shell_turned(craft_on(b, C, BRASS), stand_at(d3(q.c[0], q.c[1], 2.13)), THE(D2s, {{0.018, 0.}}, {{0.018, 0.010}}, {{0.007, 0.02}}, {{0.007, 0.100}}, {{0.013, 0.105}}, {{0., 0.118}}), 10);
    // Within: a bench stuffed and buttoned, another that folds down, a carpet, curtains.
    gear_cushion(craft_on(b, C, CLOTH), stand_at(d3(0., 0.62, 1.03)), d3(1.08, 0.50, 0.16), 5., craft_sides(b, 24, 8));
    bow_box(b, C, CLOTH, d3(-0.55, 0.38, 0.70), d3(0.55, 0.56, 0.97), 0.02);
    for (int i = 0; i < 5; i++) for (int j = 0; j < 3; j++) {
        Stand f = stand_turn(stand_at(d3((i - 2) * 0.215, 0.905 - 0.010 * j, 1.23 + 0.205 * j)), 0, 3.);
        gear_cushion(craft_on(b, C, CLOTH), f, d3(0.225, 0.11, 0.215), 3., craft_sides(b, 12, 4));
    }
    bow_box(b, C, CLOTH, d3(-0.50, -0.45, 0.665), d3(0.50, 0.40, 0.690), 0.006);
    gear_cushion(craft_on(b, C, CLOTH), stand_at(d3(0., -0.24, 1.02)), d3(0.90, 0.26, 0.09), 5., craft_sides(b, 16, 8));
    bow_box(b, C, WOOD, d3(-0.44, -0.40, 0.94), d3(0.44, -0.12, 0.975), 0.006);
    FOR(double, s, -1., 1.) FOR(double, y, -0.30, 0.235) {
        D3s fold = {0};
        for (int i = 0; i <= 8; i++) PUSH(mem, fold, d3(s * (0.612 + 0.008 * (i % 2)), y - 0.045 + 0.011 * i, 1.72));
        shell_swept(craft_on(b, C, CLOTH), fold, THE(D2s, {{0.27, -0.004}}, {{0.27, 0.004}}, {{-0.27, 0.004}}, {{-0.27, -0.004}}), d3(1., 0., 0.), false);
    }
    FOR(double, s, -0.28, 0.28) craft_point(b, s < 0. ? "seat_2" : "seat_1", C, d3(s, 0.60, 1.11), d3(0., 0., 0.));
    // Where the driver sits: a boot that curves up from the turntable, a seat on it, a board for the feet.
    D3s fore = KEPT(mem, D3s, {{-0.42, 1.02, 0.}}, {{-0.42, 1.42, 0.03}}, {{-1.02, 1.42, 0.05}}, {{-1.10, 1.14, 0.10}}, {{-1.52, 1.00, 0.04}}, {{-1.52, 0.93, 0.03}}, {{-0.98, 0.93, 0.05}});
    D2s boot = drawn_round(mem, fore, 5);
    Stand mid = stand_axle(d3(0.40, 0., 0.));
    shell_plate(craft_on(b, C, PAINT), mid, boot, (Outlines){0}, 0.80, 0.008);
    FOR(double, s, -1., 1.) {
        D3s q = {0};
        EACH(D2, p, boot) PUSH(mem, q, d3(s * 0.402, p.c[0], p.c[1]));
        shell_swept(craft_on(b, C, BRASS), q, drawn_disc(mem, 0., 0., 0.006, 6), d3(1., 0., 0.), true);
    }
    gear_cushion(craft_on(b, C, SEAT), stand_at(d3(0., -0.76, 1.485)), d3(0.92, 0.42, 0.13), 5., craft_sides(b, 24, 8));
    bow_pipe(b, C, BRASS, THE(D3s, {{-0.385, -0.96, 1.42}}, {{-0.47, -0.92, 1.60}}, {{-0.45, -0.60, 1.74}}, {{-0.36, -0.53, 1.78}}, {{0.36, -0.53, 1.78}}, {{0.45, -0.60, 1.74}}, {{0.47, -0.92, 1.60}}, {{0.385, -0.96, 1.42}}), 0.011, true);
    FOR(double, s, -0.30, 0., 0.30) bow_rod(b, C, BRASS, d3(s, -0.545, 1.43), d3(s, -0.53, 1.78), 0.008);
    Stand dash = stand_turn(stand_at(d3(0., -1.58, 1.16)), 0, 24.);
    shell_block(craft_on(b, C, TRIM), dash, d3(-0.44, -0.014, -0.20), d3(0.44, 0.014, 0.20), 0.010);
    bow_pipe(b, C, BRASS, KEPT(mem, D3s, stand_of(dash, d3(-0.445, 0., -0.20)), stand_of(dash, d3(-0.445, 0., 0.19)), stand_of(dash, d3(-0.425, 0., 0.21)), stand_of(dash, d3(0.425, 0., 0.21)), stand_of(dash, d3(0.445, 0., 0.19)), stand_of(dash, d3(0.445, 0., -0.20))), 0.009, false);
    craft_point(b, "seat_driver", C, d3(0., -0.76, 1.55), d3(0., 0., 0.));
    // Below: springs on the axle behind, irons to the body; a turntable before, whose half goes with the shafts.
    shell_rod(craft_on(b, C, STEEL), d3(-x, rear, 0.58), d3(x, rear, 0.58), 0.024, 14);
    bow_box(b, C, WOOD, d3(-0.60, rear - 0.035, 0.555), d3(0.60, rear + 0.035, 0.635), 0.012);
    FOR(double, s, -0.52, 0.52) { spring(b, C, d3(s, rear, 0.655), 0.40, 0.20, 0.045, true); bow_box(b, C, STEEL, d3(s - 0.022, 0.50, 0.848), d3(s + 0.022, rear + 0.06, 0.868), 0.004); }
    FOR(double, s, -0.30, 0.30) bow_pipe(b, C, STEEL, THE(D3s, {{s, -0.98, 0.915}}, {{s, -0.72, 0.84}}, {{s, -0.55, 0.64}}, {{s, 0.10, 0.590}}, {{s, 0.60, 0.66}}, {{s, rear, 0.845}}), 0.020, true);
    shell_hoop(craft_on(b, C, STEEL), stand_at(d3(0., front, 0.915)), THE(D2s, {{0.30, 0.}}, {{0.30, 0.016}}, {{0.262, 0.016}}, {{0.262, 0.}}, {{0.30, 0.}}), craft_sides(b, 36, 4));
    shell_rod(craft_on(b, C, STEEL), d3(0., front, 0.90), d3(0., front, 0.99), 0.03, 14);
    const char *g = "steer";
    craft_bone(b, g, C, d3(0., front, 0.90), d3(0., 0., 1.));
    shell_hoop(craft_on(b, g, STEEL), stand_at(d3(0., front, 0.895)), THE(D2s, {{0.30, 0.}}, {{0.30, 0.017}}, {{0.262, 0.017}}, {{0.262, 0.}}, {{0.30, 0.}}), craft_sides(b, 36, 4));
    bow_box(b, g, WOOD, d3(-0.58, front - 0.04, 0.815), d3(0.58, front + 0.04, 0.896), 0.012);
    shell_rod(craft_on(b, g, STEEL), d3(-x, front, 0.46), d3(x, front, 0.46), 0.024, 14);
    FOR(double, s, -0.52, 0.52) spring(b, g, d3(s, front, 0.485), 0.37, 0.325, 0.045, true);
    FOR(double, s, -0.34, 0.34) bow_pipe(b, g, STEEL, THE(D3s, {{s, front, 0.83}}, {{s, front - 0.24, 0.80}}, {{s, front - 0.42, 0.70}}), 0.018, true);
    shell_rod(craft_on(b, g, STEEL), d3(-0.47, front - 0.42, 0.70), d3(0.47, front - 0.42, 0.70), 0.018, 12);
    Craft *w = craft_half(b);
    craft_bone(w, "wheel_front_l", g, d3(x, front, 0.46), d3(1., 0., 0.));
    wain_wheel(w, "wheel_front_l", d3(x, front, 0.46), small);
    craft_bone(w, "wheel_rear_l", C, d3(x, rear, 0.58), d3(1., 0., 0.));
    wain_wheel(w, "wheel_rear_l", d3(x, rear, 0.58), big);
    guard(w, g, x + 0.03, front, 0.46, 0.535, 50., 135., 0.070);
    FOR(double, a, 65., 118.) bow_rod(w, g, STEEL, d3(0.55, front - 0.05 * cos(a * PI / 180.), 0.85), d3(x + 0.03, front - 0.53 * cos(a * PI / 180.), 0.46 + 0.53 * sin(a * PI / 180.)), 0.008);
    bow_both(b, w);
    shafts(b, g, d3(0., front - 0.42, 0.70), THE(D3s, {{0.44, front - 0.40, 0.70}}, {{0.445, front - 0.62, 0.72}}, {{0.40, front - 0.95, 0.98}}, {{0.36, front - 1.55, 1.10}}, {{0.34, front - 2.30, 1.13}}, {{0.37, front - 2.62, 1.09}}), 0.024);
    shell_rod(craft_on(b, "shafts", WOOD), d3(-0.43, front - 0.62, 0.725), d3(0.43, front - 0.62, 0.725), 0.026, 12);
    shell_rod(craft_on(b, "shafts", WOOD), d3(-0.33, front - 0.69, 0.735), d3(0.33, front - 0.69, 0.735), 0.019, 12);
    FOR(double, s, -0.30, 0., 0.30) shell_rod(craft_on(b, "shafts", BRASS), d3(s - 0.018, front - 0.69, 0.735), d3(s + 0.018, front - 0.69, 0.735), 0.024, 12);
    craft_point(b, "horse", "shafts", d3(0., front - 1.72, 0.), d3(0., 0., 0.));
}

// ---- the cart
void wain_cart(Craft *b) {
    Mem *mem = b->mem;
    craft_bone(b, C, "root", d3(0., 0., 0.95), d3(0., 0., 1.));
    double r = 0.66, x = 0.80, y = 0.12, bed = 0.98, w = 0.60, y0 = -0.98, y1 = 1.12, high = 0.46;
    WainWheel wheel = {r, 0.064, 0.105, 0.045, 12, WOOD, STEEL};
    Craft *h = craft_half(b);
    craft_bone(h, "wheel_l", C, d3(x, y, r), d3(1., 0., 0.));
    wain_wheel(h, "wheel_l", d3(x, y, r), wheel);
    // Beams that go on as the shafts, cross pieces, boards.
    bow_box(h, C, WOOD, d3(0.36, y0 - 0.10, bed - 0.13), d3(0.44, y1, bed - 0.03), 0.010);
    bow_box(h, C, WOOD, d3(0.33, y - 0.09, r + 0.035), d3(0.47, y + 0.09, bed - 0.12), 0.012);
    FOR(double, s, -0.06, 0.06) bow_pipe(h, C, STEEL, THE(D3s, {{0.31, y + s, r + 0.10}}, {{0.31, y + s, r - 0.045}}, {{0.49, y + s, r - 0.045}}, {{0.49, y + s, r + 0.10}}), 0.009, false);
    // A side: three boards between stakes with irons.
    for (int i = 0; i < 3; i++) bow_box(h, C, PAINT, d3(w - 0.026, y0, bed + 0.004 + i * high / 3.), d3(w, y1 - 0.03, bed - 0.003 + (i + 1) * high / 3.), 0.006);
    FOR(double, q, y0 + 0.06, mix(y0, y1, 0.36), mix(y0, y1, 0.66), y1 - 0.09) {
        bow_box(h, C, WOOD, d3(w - 0.002, q - 0.035, bed - 0.14), d3(w + 0.052, q + 0.035, bed + high + 0.05), 0.010);
        for (int i = 0; i < 3; i++) shell_stud(craft_on(h, C, STEEL), d3(w + 0.052, q, bed + 0.08 + i * high / 3.), d3(1., 0., 0.), 0.011, 6);
        bow_pipe(h, C, STEEL, THE(D3s, {{w + 0.03, q + 0.045, bed - 0.10}}, {{w + 0.058, q + 0.045, bed - 0.10}}, {{w + 0.058, q - 0.045, bed - 0.10}}, {{w + 0.03, q - 0.045, bed - 0.10}}), 0.006, false);
    }
    bow_box(h, C, WOOD, d3(w - 0.036, y0 - 0.02, bed + high), d3(w + 0.034, y1 - 0.02, bed + high + 0.035), 0.010);
    // Raves: a rail set out over the wheel.
    bow_box(h, C, WOOD, d3(w + 0.17, y0 + 0.02, bed + high + 0.10), d3(w + 0.215, y1 - 0.06, bed + high + 0.145), 0.010);
    FOR(double, q, y0 + 0.14, mix(y0, y1, 0.36), mix(y0, y1, 0.66), y1 - 0.17) bow_pipe(h, C, STEEL, THE(D3s, {{w + 0.02, q, bed + high + 0.01}}, {{w + 0.10, q, bed + high + 0.04}}, {{w + 0.19, q, bed + high + 0.11}}), 0.010, false);
    bow_both(b, h);
    shell_rod(craft_on(b, C, STEEL), d3(-x, y, r), d3(x, y, r), 0.032, 14);
    bow_box(b, C, WOOD, d3(-0.56, y - 0.055, r + 0.01), d3(0.56, y + 0.055, r + 0.10), 0.012);
    FOR(double, q, y0 + 0.06, mix(y0, y1, 0.36), mix(y0, y1, 0.66), y1 - 0.09) bow_box(b, C, WOOD, d3(-w - 0.05, q - 0.035, bed - 0.14 + 0.105), d3(w + 0.05, q + 0.035, bed - 0.022), 0.006);
    for (int i = 0; i < 8; i++) bow_box(b, C, WOOD, d3(mix(-w + 0.03, w - 0.03, i / 8.) + 0.0025, y0, bed - 0.022), d3(mix(-w + 0.03, w - 0.03, (i + 1) / 8.) - 0.0025, y1, bed + 0.004), 0.004);
    // The front, a board to sit on, the tailboard on its hinges.
    for (int i = 0; i < 3; i++) bow_box(b, C, PAINT, d3(-w + 0.026, y0 - 0.002, bed + 0.004 + i * high / 3.), d3(w - 0.026, y0 + 0.024, bed - 0.003 + (i + 1) * high / 3.), 0.006);
    FOR(double, s, -0.3, 0.3) bow_box(b, C, WOOD, d3(s - 0.03, y0 - 0.045, bed - 0.03), d3(s + 0.03, y0, bed + high), 0.008);
    bow_box(b, C, WOOD, d3(-w - 0.03, y0 + 0.02, bed + high + 0.036), d3(w + 0.03, y0 + 0.31, bed + high + 0.068), 0.010);
    craft_point(b, "seat", C, d3(0., y0 + 0.17, bed + high + 0.07), d3(0., 0., 0.));
    const char *t = "tailboard";
    craft_bone(b, t, C, d3(0., y1 + 0.012, bed + 0.005), d3(1., 0., 0.));
    for (int i = 0; i < 3; i++) bow_box(b, t, PAINT, d3(-w + 0.03, y1 - 0.025, bed + 0.008 + i * high / 3.), d3(w - 0.03, y1, bed - 0.003 + (i + 1) * high / 3.), 0.006);
    FOR(double, s, -0.40, 0., 0.40) {
        bow_box(b, t, STEEL, d3(s - 0.022, y1 - 0.002, bed + 0.01), d3(s + 0.022, y1 + 0.008, bed + high - 0.03), 0.003);
        shell_rod(craft_on(b, t, STEEL), d3(s - 0.03, y1 + 0.012, bed + 0.005), d3(s + 0.03, y1 + 0.012, bed + 0.005), 0.012, 10);
        for (int i = 0; i < 3; i++) shell_stud(craft_on(b, t, STEEL), d3(s, y1 + 0.008, bed + 0.09 + i * high / 3.), d3(0., 1., 0.), 0.009, 6);
    }
    FOR(double, s, -1., 1.) {
        // Pins on chains that hold it shut.
        shell_rod(craft_on(b, C, STEEL), d3(s * (w - 0.05), y1 + 0.010, bed + high - 0.02), d3(s * (w + 0.06), y1 + 0.010, bed + high - 0.02), 0.009, 10);
        bow_box(b, C, STEEL, d3(s * w - 0.006 + s * 0.012, y1 - 0.08, bed + high - 0.045), d3(s * w + 0.006 + s * 0.012, y1 + 0.03, bed + high + 0.005), 0.003);
        for (int i = 0; i < 7; i++) {
            D3s l = {0};
            for (int j = 0; j < 10; j++) { double a = TAU * j / 10., u = 0.008 * cos(a), v = 0.015 * sin(a); D3 m = d3(s * (w + 0.063), y1 + 0.012 - 0.008 * i, bed + high - 0.035 - 0.022 * i); PUSH(mem, l, i % 2 ? dadd(m, d3(u, 0., v)) : dadd(m, d3(0., u, v))); }
            shell_swept(craft_on(b, C, STEEL), l, drawn_disc(mem, 0., 0., 0.0027, 5), i % 2 ? d3(0., 1., 0.) : d3(1., 0., 0.), true);
        }
    }
    // Shafts, and the sticks it stands on with no horse in it.
    shafts(b, C, d3(0., y0 - 0.06, bed - 0.08), THE(D3s, {{0.40, y0 + 0.02, bed - 0.08}}, {{0.40, y0 - 0.45, bed - 0.05}}, {{0.36, y0 - 1.05, 1.03}}, {{0.35, y0 - 1.60, 1.08}}, {{0.38, y0 - 2.15, 1.07}}), 0.032);
    shell_rod(craft_on(b, "shafts", WOOD), d3(-0.40, y0 - 0.36, bed - 0.052), d3(0.40, y0 - 0.36, bed - 0.052), 0.028, 12);
    FOR(double, s, -0.40, 0.40) { shell_rod(craft_on(b, "shafts", STEEL), d3(s - 0.05, y0 - 0.36, bed - 0.052), d3(s + 0.05, y0 - 0.36, bed - 0.052), 0.012, 8); bow_pipe(b, "shafts", STEEL, THE(D3s, {{s, y0 - 0.50, bed - 0.03}}, {{s * 1.1, y0 - 0.52, bed - 0.05}}, {{s * 1.1, y0 - 0.55, bed - 0.02}}, {{s, y0 - 0.56, bed - 0.02}}), 0.008, true); }
    craft_bone(b, "prop", "shafts", d3(0., y0 - 0.62, bed - 0.06), d3(1., 0., 0.));
    FOR(double, s, -0.40, 0.40) {
        shell_rod(craft_on(b, "prop", WOOD), d3(s * 0.985, y0 - 0.62, bed - 0.04), d3(s, y0 - 0.70, 0.02), 0.021, 12);
        shell_rod(craft_on(b, "prop", STEEL), d3(s, y0 - 0.694, 0.09), d3(s, y0 - 0.702, 0.), 0.025, 12);
        shell_rod(craft_on(b, "prop", STEEL), d3(s * 0.985 - 0.05, y0 - 0.62, bed - 0.045), d3(s * 0.985 + 0.05, y0 - 0.62, bed - 0.045), 0.010, 8);
    }
    shell_rod(craft_on(b, "prop", WOOD), d3(-0.40, y0 - 0.665, 0.48), d3(0.40, y0 - 0.665, 0.48), 0.014, 10);
    craft_point(b, "horse", "shafts", d3(0., y0 - 1.32, 0.), d3(0., 0., 0.));
    craft_point(b, "cargo", C, d3(0., 0.2, bed + 0.01), d3(0., 0., 0.));
}
