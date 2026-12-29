// What runs on rails: wheels with flanges, their axles, frames on a pivot, buffers and the coupling between them. z = 0 is where the
// wheels touch: the rails' top.
#include "vehicle/roll.h"

void rail_wheel(Craft *b, const char *bone, Stand f, RailWheel w, Stuff of, double crank, double at) {
    Mem *mem = b->mem;
    double r = w.r, k = w.size, hub = k * (w.spokes ? 0.13 + r * 0.07 : 0.11), deep = k * 0.028;
    size_t n = craft_sides(b, r > 0.7 ? 56 : 40, 4);
    // Out from the flange's back: 0 to .135; the tread falls away a little outward.
    Shell *steel = craft_on(b, bone, METAL), *body = craft_on(b, bone, of);
    double band = k * 0.062;
    shell_hoop(steel, f, THE(D2s, {{r - band, k * 0.001}}, {{r + deep * 0.7, 0.}}, {{r + deep, k * 0.008}}, {{r + deep, k * 0.020}}, {{r + deep * 0.6, k * 0.030}}, {{r + k * 0.002, k * 0.036}}, {{r - k * 0.002, k * 0.128}}, {{r - k * 0.007, k * 0.135}}, {{r - band, k * 0.135}}, {{r - band, k * 0.001}}), n);
    if (!w.spokes) {
        shell_turned(body, f, THE(D2s, {{hub, -k * 0.02}}, {{hub, k * 0.02}}, {{hub + k * 0.03, k * 0.035}}, {{r - band - k * 0.05, k * 0.052}}, {{r - band - k * 0.03, k * 0.012}}, {{r - band + k * 0.002, k * 0.010}}, {{r - band + k * 0.002, k * 0.126}},
            {{r - band - k * 0.025, k * 0.124}}, {{r - band - k * 0.05, k * 0.090}}, {{hub + k * 0.03, k * 0.078}}, {{hub, k * 0.10}}, {{hub, k * 0.15}}, {{hub * 0.85, k * 0.158}}, {{hub * 0.6, k * 0.158}}, {{hub * 0.58, k * 0.150}}, {{0., k * 0.150}}), n);
        return;
    }
    shell_hoop(body, f, THE(D2s, {{r - band - k * 0.055, k * 0.045}}, {{r - band - k * 0.045, k * 0.025}}, {{r - band + k * 0.001, k * 0.022}}, {{r - band + k * 0.001, k * 0.116}}, {{r - band - k * 0.045, k * 0.112}}, {{r - band - k * 0.055, k * 0.092}}, {{r - band - k * 0.055, k * 0.045}}), n);
    shell_turned(body, f, THE(D2s, {{hub * 0.95, -k * 0.02}}, {{hub, -k * 0.01}}, {{hub, k * 0.150}}, {{hub * 0.92, k * 0.160}}, {{hub * 0.62, k * 0.160}}, {{hub * 0.60, k * 0.150}}, {{0., k * 0.150}}), n / 2);
    double weight = at + PI;
    for (int i = 0; i < w.spokes; i++) {
        double a = at + TAU * ((double)i + 0.5) / (double)w.spokes, c = cos(a), s = sin(a);
        Rings rings = {0};
        FOR(D3, q, {{0., 1.25, 1.25}}, {{0.35, 0.95, 1.05}}, {{0.9, 0.85, 0.9}}, {{1., 1.15, 1.0}}) {
            double d = mix(hub * 0.94, r - band - k * 0.052, q.c[0]), x = k * 0.026 * q.c[1], y = k * 0.034 * q.c[2], mid = k * 0.070;
            D3s ring = {0};
            for (int j = 0; j < 8; j++) { double t = TAU * j / 8. + PI / 8.; PUSH(mem, ring, stand_of(f, d3(d * c - x * 1.08 * cos(t) * s, d * s + x * 1.08 * cos(t) * c, mid + y * 1.08 * sin(t)))); }
            PUSH(mem, rings, ring);
        }
        shell_loft(body, rings, true, false, false);
    }
    if (crank > 0.) {
        double c = cos(at), s = sin(at);
        Stand g = {f.o, dadd(dmul(f.x, c), dmul(f.y, s)), dsub(dmul(f.y, c), dmul(f.x, s)), f.z};
        shell_slab(body, g, drawn_round(mem, THE(D3s, {{-hub * 0.4, -hub * 0.95, 0.08}}, {{crank + k * 0.12, -k * 0.115, k * 0.11}}, {{crank + k * 0.12, k * 0.115, k * 0.11}}, {{-hub * 0.4, hub * 0.95, 0.08}}), 5), k * 0.03, k * 0.158, 0.008);
        shell_turned(steel, stand_move(g, d3(crank, 0., 0.)), THE(D2s, {{k * 0.055, k * 0.150}}, {{k * 0.055, k * 0.36}}, {{k * 0.048, k * 0.366}}), n / 3);
        // What balances it: a filled piece of the rim across from it.
        double in = r - band - k * 0.05, half = 0.62;
        D2s o = {0};
        APPEND(mem, o, drawn_arc(mem, 0., 0., in, degrees(weight - half), degrees(weight + half), 12));
        shell_slab(body, f, o, k * 0.030, k * 0.120, 0.006);
    }
}
void rail_pair(Craft *b, const char *bone, const char *parent, D3 at, RailWheel w, Stuff of) {
    craft_bone(b, bone, parent, at, d3(1., 0., 0.));
    double in = w.gauge / 2. - 0.036 * w.size;
    Craft one = craft_new(b->mem, b->coarse);
    rail_wheel(&one, bone, stand_axle(d3(at.c[0] + in, at.c[1], at.c[2])), w, of, 0., PI / 2.);
    EACH(PartAt, p, one.parts) { Shell o = shell_other_side(&p->s); shell_add(craft_on(b, bone, p->of), &p->s); shell_add(craft_on(b, bone, p->of), &o); }
    shell_rod(craft_on(b, bone, STEEL), d3(at.c[0] - in - 0.01, at.c[1], at.c[2]), d3(at.c[0] + in + 0.01, at.c[1], at.c[2]), 0.075 * w.size, 16);
}

/// Leaves of a spring bent over an axle's box, on the left.
static void leaves(Craft *half, const char *bone, D3 at, double long_, int n) {
    Mem *mem = half->mem;
    for (int i = 0; i < n; i++) {
        double l = long_ * (1. - 0.75 * i / n), z = at.c[2] - 0.013 * i;
        D3s line = {0};
        for (int j = 0; j <= 8; j++) { double t = j / 4. - 1.; PUSH(mem, line, d3(at.c[0], at.c[1] + t * l, z + 0.10 * long_ / 0.55 * power(t * l / long_, 2) * -1. + 0.0)); }
        shell_swept(craft_on(half, bone, STEEL), line, drawn_boxed(mem, -0.045, -0.006, 0.045, 0.006, 0.), d3(0., 0., 1.), false);
    }
    shell_block(craft_on(half, bone, STEEL), stand_at(dadd(at, d3(0., 0., -0.0065 * n))), d3(-0.055, -0.045, -0.0075 * n - 0.01), d3(0.055, 0.045, 0.0075 * n + 0.01), 0.008);
}
void rail_box(Craft *half, const char *bone, D3 at) {
    shell_block(craft_on(half, bone, STEEL), stand_at(at), d3(-0.09, -0.13, -0.13), d3(0.08, 0.13, 0.13), 0.022);
    Stand f = stand_axle(dadd(at, d3(0.08, 0., -0.01)));
    shell_slab(craft_on(half, bone, STEEL), f, drawn_round(half->mem, THE(D3s, {{-0.085, -0.09, 0.03}}, {{0.085, -0.09, 0.03}}, {{0.085, 0.07, 0.06}}, {{-0.085, 0.07, 0.06}}), 4), -0.005, 0.030, 0.008);
    FOR(double, y, -0.06, 0.06) shell_stud(craft_on(half, bone, STEEL), stand_of(f, d3(y, -0.05, 0.030)), f.z, 0.010, 6);
}

void rail_bogie(Craft *b, const char *name, const char *parent, double y, double apart, double pivot, RailWheel w, BogieKind kind) {
    Mem *mem = b->mem;
    const char *g = craft_name(mem, "bogie_%s", name);
    craft_bone(b, g, parent, d3(0., y, pivot), d3(0., 0., 1.));
    double h = apart / 2., r = w.r, x = kind == BOGIE_NEW ? 0.98 : 1.0;
    FOR(double, s, -1., 1.) {
        const char *n = craft_name(mem, "wheel_%s_%d", name, s < 0. ? 1 : 2);
        rail_pair(b, n, g, d3(0., y + s * h, r), w, STEEL);
        if (kind == BOGIE_NEW) FOR(double, d, -0.32, 0.32) shell_turned(craft_on(b, n, METAL), stand_axle(d3(d, y + s * h, r)), THE(D2s, {{0.10, -0.06}}, {{0.30, -0.055}}, {{0.30, -0.02}}, {{0.14, -0.018}}, {{0.14, 0.018}}, {{0.30, 0.02}}, {{0.30, 0.055}}, {{0.10, 0.06}}), craft_sides(b, 32, 4));
    }
    Craft *half = craft_half(b);
    if (kind == BOGIE_FREIGHT) {
        // A side cast in one piece, with a window for its springs.
        Stand f = stand_axle(d3(x, y, 0.));
        shell_plate(craft_on(half, g, STEEL), stand_move(f, d3(0., 0., 0.055)), drawn_round(mem, THE(D3s, {{-h - 0.16, r - 0.14, 0.05}}, {{-h + 0.17, r - 0.14, 0.05}}, {{-0.34, 0.17, 0.12}}, {{0.34, 0.17, 0.12}}, {{h - 0.17, r - 0.14, 0.05}}, {{h + 0.16, r - 0.14, 0.05}}, {{h + 0.16, r + 0.16, 0.06}}, {{0.30, r + 0.33, 0.12}}, {{-0.30, r + 0.33, 0.12}}, {{-h - 0.16, r + 0.16, 0.06}}), 5),
            THE(Outlines, drawn_boxed(mem, -0.23, 0.27, 0.23, r + 0.20, 0.05), drawn_round(mem, THE(D3s, {{-h + 0.24, r + 0.02, 0.04}}, {{-0.33, 0.33, 0.04}}, {{-0.33, r + 0.16, 0.04}}, {{-h + 0.26, r + 0.08, 0.04}}), 3), drawn_round(mem, THE(D3s, {{h - 0.24, r + 0.02, 0.04}}, {{h - 0.26, r + 0.08, 0.04}}, {{0.33, r + 0.16, 0.04}}, {{0.33, 0.33, 0.04}}), 3)), 0.11, 0.010);
        FOR(double, d, -0.13, 0., 0.13) {
            Shell coil = {.mem = mem};
            D3s line = {0};
            for (int i = 0; i <= 50; i++) { double t = i / 50., a = t * 5. * TAU; PUSH(mem, line, d3(x + 0.055 * cos(a), y + d + 0.055 * sin(a), mix(0.29, r + 0.09, t))); }
            shell_tube(&coil, line, 0.014, 6);
            shell_add(craft_on(half, g, STEEL), &coil);
        }
        shell_block(craft_on(half, g, STEEL), stand_at(d3(0., y, r + 0.14)), d3(0., -0.17, -0.055), d3(x + 0.11, 0.17, 0.07), 0.02);
        FOR(double, s, -h, h) rail_box(half, g, d3(x + 0.02, y + s, r));
        FOR(double, s, -1., 1.) {   // shoes at the wheels
            shell_block(craft_on(half, g, STEEL), stand_turn(stand_at(d3(w.gauge / 2. + 0.03, y + s * (h - r - 0.045), r - 0.02)), 0, s * -4.), d3(-0.045, -0.025, -0.15), d3(0.045, 0.025, 0.15), 0.012);
            bow_rod(half, g, STEEL, d3(0., y + s * (h - r - 0.10), r - 0.02), d3(w.gauge / 2. + 0.04, y + s * (h - r - 0.10), r - 0.02), 0.03);
        }
    } else if (kind == BOGIE_OLD) {
        // Sheet and angle riveted: a long side, horns round each box, leaves over it, a bar under.
        Stand f = stand_axle(d3(x - 0.02, y, 0.));
        shell_slab(craft_on(half, g, STEEL), f, drawn_round(mem, THE(D3s, {{-h - 0.42, r + 0.10, 0.04}}, {{h + 0.42, r + 0.10, 0.04}}, {{h + 0.42, r + 0.28, 0.04}}, {{-h - 0.42, r + 0.28, 0.04}}), 3), -0.012, 0.012, 0.003);
        bow_box(half, g, STEEL, d3(x - 0.09, y - h - 0.42, r + 0.27), d3(x + 0.05, y + h + 0.42, r + 0.295), 0.004);
        for (int i = 0; i < 16; i++) shell_stud(craft_on(half, g, STEEL), d3(x - 0.008, y + mix(-h - 0.36, h + 0.36, i / 15.), r + 0.235), d3(1., 0., 0.), 0.013, 8);
        FOR(double, s, -h, h) {
            FOR(double, d, -0.16, 0.16) bow_box(half, g, STEEL, d3(x - 0.05, y + s + d - 0.03, r - 0.17), d3(x + 0.03, y + s + d + 0.03, r + 0.12), 0.008);
            rail_box(half, g, d3(x + 0.02, y + s, r));
            leaves(half, g, d3(x + 0.05, y + s, r + 0.235), 0.40, 6);
            FOR(double, d, -0.38, 0.38) { bow_rod(half, g, STEEL, d3(x + 0.05, y + s + d, r + 0.04), d3(x + 0.05, y + s + d, r + 0.17), 0.013); bow_box(half, g, STEEL, d3(x - 0.01, y + s + d - 0.03, r + 0.09), d3(x + 0.08, y + s + d + 0.03, r + 0.125), 0.006); }
        }
        bow_box(half, g, STEEL, d3(x - 0.03, y - h - 0.16, r - 0.185), d3(x + 0.01, y + h + 0.16, r - 0.155), 0.006);
        bow_box(half, g, STEEL, d3(0., y - 0.22, r + 0.02), d3(x - 0.02, y + 0.22, r + 0.26), 0.02);
        FOR(double, s, -1., 1.) bow_box(half, g, STEEL, d3(0., y + s * (h + 0.40) - 0.03, r + 0.12), d3(x - 0.02, y + s * (h + 0.40) + 0.03, r + 0.27), 0.01);
        FOR(double, s, -1., 1.) shell_block(craft_on(half, g, STEEL), stand_turn(stand_at(d3(w.gauge / 2. + 0.03, y + s * (h - r - 0.045), r - 0.02)), 0, s * -4.), d3(-0.045, -0.025, -0.15), d3(0.045, 0.025, 0.15), 0.012);
    } else {
        // Welded, low between its wheels: air bags on it, dampers along it, coils at the boxes.
        D3s line = drawn_curve(mem, THE(D3s, {{x, y - h - 0.36, r + 0.18}}, {{x, y - h + 0.08, r + 0.19}}, {{x, y - h * 0.52, r + 0.06}}, {{x, y, r + 0.02}}, {{x, y + h * 0.52, r + 0.06}}, {{x, y + h - 0.08, r + 0.19}}, {{x, y + h + 0.36, r + 0.18}}), 4);
        shell_swept(craft_on(half, g, STEEL), line, drawn_boxed(mem, -0.075, -0.075, 0.075, 0.075, 0.015), d3(0., 0., 1.), false);
        bow_box(half, g, STEEL, d3(0., y - 0.20, r - 0.04), d3(x - 0.06, y + 0.20, r + 0.12), 0.02);
        shell_turned(craft_on(half, g, RUBBER), stand_at(d3(x, y, 0.)), THE(D2s, {{0.20, r + 0.09}}, {{0.255, r + 0.12}}, {{0.27, r + 0.16}}, {{0.255, r + 0.20}}, {{0.22, r + 0.225}}, {{0.24, r + 0.25}}, {{0.21, r + 0.29}}), craft_sides(b, 28, 4));
        FOR(double, s, -1., 1.) {
            rail_box(half, g, d3(x + 0.02, y + s * h, r));
            FOR(double, d, -0.20, 0.20) {
                Shell coil = {.mem = mem};
                D3s c = {0};
                for (int i = 0; i <= 40; i++) { double t = i / 40., a = t * 4. * TAU; PUSH(mem, c, d3(x + 0.055 * cos(a), y + s * h + d + 0.055 * sin(a), mix(r - 0.05, r + 0.12, t))); }
                shell_tube(&coil, c, 0.013, 6);
                shell_add(craft_on(half, g, TRIM), &coil);
                bow_box(half, g, STEEL, d3(x - 0.05, y + s * h + d - 0.07, r - 0.085), d3(x + 0.07, y + s * h + d + 0.07, r - 0.05), 0.01);
            }
            shell_block(craft_on(half, g, STEEL), stand_at(d3(0.32, y + s * (h - 0.30), r)), d3(-0.09, -0.06, -0.10), d3(0.09, 0.06, 0.12), 0.02);
        }
        D3 a = d3(x + 0.17, y - 0.75, r + 0.14), e = d3(x + 0.17, y + 0.05, r + 0.14);
        shell_turned(craft_on(half, g, TRIM), stand_along(a, dsub(e, a), d3(1., 0., 0.)), THE(D2s, {{0.03, 0.}}, {{0.042, 0.02}}, {{0.042, 0.42}}, {{0.018, 0.43}}, {{0.018, 0.78}}, {{0.034, 0.79}}, {{0.034, 0.82}}), 14);
        bow_box(half, g, STEEL, d3(x + 0.05, y - 0.80, r + 0.08), d3(x + 0.22, y - 0.73, r + 0.20), 0.01);
        shell_block(craft_on(half, g, TRIM), stand_at(d3(x - 0.10, y, r - 0.16)), d3(-0.05, -0.30, -0.06), d3(0.05, 0.30, 0.05), 0.02);
    }
    bow_both(b, half);
}

void rail_buffers(Craft *b, const char *bone, double y, double z, double to) {
    Mem *mem = b->mem;
    size_t n = craft_sides(b, 24, 4);
    FOR(double, x, -0.875, 0.875) {
        Stand f = stand_along(d3(x, y, z), d3(0., to, 0.), d3(1., 0., 0.));
        shell_slab(craft_on(b, bone, PAINT), f, drawn_boxed(mem, -0.16, -0.16, 0.16, 0.16, 0.03), 0., 0.022, 0.005);
        FOR(double, a, -0.12, 0.12) FOR(double, e, -0.12, 0.12) shell_stud(craft_on(b, bone, STEEL), stand_of(f, d3(a, e, 0.022)), f.z, 0.016, 6);
        shell_turned(craft_on(b, bone, TRIM), f, THE(D2s, {{0.13, 0.02}}, {{0.115, 0.05}}, {{0.105, 0.34}}, {{0.115, 0.35}}, {{0.115, 0.375}}, {{0.085, 0.38}}), n);
        shell_turned(craft_on(b, bone, METAL), f, THE(D2s, {{0.080, 0.37}}, {{0.080, 0.555}}, {{0.12, 0.575}}, {{0.225, 0.585}}, {{0.230, 0.60}}, {{0.225, 0.615}}, {{0.12, 0.632}}, {{0., 0.638}}), n);
    }
    // The hook and its links, hung down.
    Stand f = {d3(0., y, z), d3(0., to, 0.), d3(0., 0., 1.), d3(to, 0., 0.)};
    bow_box(b, bone, PAINT, d3(-0.13, least(y, y + to * 0.02), z - 0.13), d3(0.13, most(y, y + to * 0.02), z + 0.13), 0.004);
    shell_slab(craft_on(b, bone, STEEL), f, drawn_round(mem, THE(D3s, {{-0.02, -0.045, 0.}}, {{0.22, -0.045, 0.02}}, {{0.36, -0.07, 0.06}}, {{0.40, 0.03, 0.05}}, {{0.36, 0.10, 0.03}}, {{0.31, 0.09, 0.02}}, {{0.30, 0.035, 0.02}}, {{0.20, 0.045, 0.02}}, {{-0.02, 0.045, 0.}}), 4), -0.028, 0.028, 0.008);
    FOR(D2, q, {{0.02, 0.13}}, {{-0.33, -0.17}}) {
        D3s l = KEPT(mem, D3s, stand_of(f, d3(0.12, q.c[0], -0.05)), stand_of(f, d3(0.13, q.c[1] - 0.18, -0.055)), stand_of(f, d3(0.13, q.c[1] - 0.24, 0.)), stand_of(f, d3(0.13, q.c[1] - 0.18, 0.055)), stand_of(f, d3(0.12, q.c[0], 0.05)));
        bow_pipe(b, bone, STEEL, l, 0.017, true);
    }
    shell_rod(craft_on(b, bone, STEEL), stand_of(f, d3(0.125, -0.09, 0.)), stand_of(f, d3(0.13, -0.36, 0.)), 0.022, 10);
    FOR(double, q, -0.10, -0.34) shell_rod(craft_on(b, bone, STEEL), stand_of(f, d3(0.128, q, -0.085)), stand_of(f, d3(0.128, q, 0.085)), 0.028, 10);
    // Hoses for the brakes.
    FOR(double, x, -0.36, 0.36) {
        bow_pipe(b, bone, RUBBER, THE(D3s, {{x, y - to * 0.03, z - 0.04}}, {{x, y + to * 0.10, z - 0.05}}, {{x * 1.02, y + to * 0.15, z - 0.25}}, {{x * 1.06, y + to * 0.10, z - 0.46}}, {{x * 1.1, y + to * 0.03, z - 0.44}}), 0.024, true);
        shell_block(craft_on(b, bone, STEEL), stand_at(d3(x * 1.1, y + to * 0.025, z - 0.43)), d3(-0.035, -0.035, -0.04), d3(0.035, 0.035, 0.04), 0.01);
    }
}

void rail_bellows(Craft *b, const char *bone, double y, double to, double w, double z0, double z1, int folds) {
    for (int i = 0; i < folds; i++) {
        double out = 0.03 + 0.045 * i, half = i % 2 ? w - 0.06 : w;
        D3s ring = {0};
        D2s o = drawn_boxed(b->mem, -half, z0, half, z1, 0.10);
        EACH(D2, q, o) PUSH(b->mem, ring, d3(q.c[0], y + to * out, q.c[1]));
        shell_swept(craft_on(b, bone, RUBBER), ring, THE(D2s, {{-0.024, -0.05}}, {{0.024, -0.05}}, {{0.024, 0.05}}, {{-0.024, 0.05}}), d3(0., 1., 0.), true);
    }
}

// ---- a heap
static double chance(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return (double)(*s >> 8) / 16777216.; }
typedef struct { D3 lo, hi; double high; Reals up; size_t nu, nv; } Heap;
static D3 heap_at(const void *of, D2 q) {
    const Heap *k = of;
    double u = within(q.c[0], 0., 1.), v = within(q.c[1], 0., 1.);
    size_t i = place(round(u * (double)k->nu)), j = place(round(v * (double)k->nv));
    double dome = sqrt(most(1. - power(2. * u - 1., 4), 0.) * most(1. - power(2. * v - 1., 6), 0.));
    bool rim = !i || !j || i == k->nu || j == k->nv;
    return d3(mix(k->lo.c[0], k->hi.c[0], u), mix(k->lo.c[1], k->hi.c[1], v), k->hi.c[2] + (rim ? 0. : k->high * dome + AT(k->up, j * (k->nu + 1) + i)));
}
void rail_heap(Craft *b, const char *bone, Stuff m, D3 lo, D3 hi, double high, double lump, uint32_t seed) {
    Mem *mem = b->mem;
    double w = hi.c[0] - lo.c[0], l = hi.c[1] - lo.c[1], step = lump * 1.1 * b->coarse;
    Heap k = {.lo = lo, .hi = hi, .high = high, .nu = place(most(round(w / step), 4.)), .nv = place(most(round(l / step), 4.))};
    uint32_t s = seed;
    for (size_t i = 0; i < (k.nu + 1) * (k.nv + 1); i++) PUSH(mem, k.up, (chance(&s) - 0.5) * lump * 0.9);
    // Each face its own: broken stuff has no smooth way out.
    shell_grid(craft_on(b, bone, m), (Surf){heap_at, &k}, k.nu, k.nv, false);
    shell_slab(craft_on(b, bone, m), stand_at(d3(0., 0., 0.)), THE(D2s, {{lo.c[0], lo.c[1]}}, {{hi.c[0], lo.c[1]}}, {{hi.c[0], hi.c[1]}}, {{lo.c[0], hi.c[1]}}), lo.c[2], hi.c[2] - 0.0005, 0.);
    size_t many = place(w * l / (lump * lump) * 0.30 / (b->coarse * b->coarse));
    for (size_t i = 0; i < many; i++) {
        double u = 0.08 + 0.84 * chance(&s), v = 0.05;
        v += 0.90 * chance(&s);
        double size = lump;
        size *= 0.35 + 0.45 * chance(&s);
        D3 at = heap_at(&k, d2(u, v));
        double a = chance(&s) * 90.;
        double c = chance(&s) * 90.;
        double d = chance(&s) * 90.;
        double e = 0.6 + 0.5 * chance(&s);
        shell_block(craft_on(b, bone, m), stand_turn(stand_turn(stand_turn(stand_at(at), 2, a), 0, c), 1, d), d3(-size, -size * e, -size * 0.7), d3(size, size * e, size * 0.7), size * 0.45);
    }
}
