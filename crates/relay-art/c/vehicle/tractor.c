// A farm's tractor: big lugged wheels behind, a bonnet that slopes, a cab glazed all round, weights before and arms to lift with behind.
#include "vehicle/roll.h"

static const char *const C = "chassis";

/// A tyre with bars set aslant to its middle, on a dished disc. `at` its middle, its bone turns about x.
static void lugged(Craft *b, const char *bone, D3 at, double r, double wide, double rim, int bars) {
    Mem *mem = b->mem;
    Stand f = stand_axle(at);
    size_t n = craft_sides(b, 48, 4);
    double w = wide / 2., deep = r * 0.055, t = r - deep;
    shell_hoop(craft_on(b, bone, RUBBER), f, THE(D2s, {{rim, w * 0.70}}, {{rim, -w * 0.70}}, {{rim + (t - rim) * 0.22, -w * 0.86}}, {{rim + (t - rim) * 0.55, -w * 0.97}}, {{rim + (t - rim) * 0.84, -w * 0.96}}, {{t - (t - rim) * 0.03, -w * 0.86}}, {{t, -w * 0.45}}, {{t + 0.004, 0.}}, {{t, w * 0.45}}, {{t - (t - rim) * 0.03, w * 0.86}}, {{rim + (t - rim) * 0.84, w * 0.96}}, {{rim + (t - rim) * 0.55, w * 0.97}}, {{rim + (t - rim) * 0.22, w * 0.86}}, {{rim, w * 0.70}}), n);
    // Bars: from past the middle out to the shoulder and a little down the side, one half set between the other's.
    FOR(double, s, -1., 1.) for (int i = 0; i < bars; i++) {
        double a0 = TAU * (i + (s > 0. ? 0. : 0.5)) / bars, slant = 0.72 * wide / r;
        Rings l = {0};
        FOR(D3, q, {{-0.06, 0., 1.}}, {{0.35, 0.36, 1.}}, {{0.78, 0.80, 0.975}}, {{0.985, 1.0, 0.90}}, {{1.02, 1.04, 0.80}}) {
            // How far out, how far round, how high; its foot lies in the tyre.
            double z = s * w * q.c[0], a = a0 + slant * q.c[1] * 0.62, top = r, low = q_i < 3 ? t - 0.012 : q_i == 3 ? mix(rim, t, 0.90) : mix(rim, t, 0.72);
            top = q_i < 3 ? r : q_i == 3 ? r - deep * 0.35 : mix(rim, t, 0.80);
            double half = r * 0.021 * (q_i < 2 ? 1. : q_i == 2 ? 1.15 : 1.3), foot = half * 1.45;
            D3s o = {0};
            FOR(D2, c, {{-foot, low}}, {{foot, low}}, {{half, top}}, {{-half, top}}) { double v = a + c.c[0] / r; PUSH(mem, o, stand_of(f, d3(c.c[1] * cos(v), c.c[1] * sin(v), z))); }
            PUSH(mem, l, o);
        }
        if (s > 0.) for (size_t j = 0; j < l.n; j++) { D3s *o = &AT(l, j); D3 x = AT(*o, 1); AT(*o, 1) = AT(*o, 3); AT(*o, 3) = x; }
        shell_loft(craft_on(b, bone, RUBBER), l, true, true, true);
    }
    // The rim with its lips, a dished disc held by lumps, a hub with bolts.
    shell_hoop(craft_on(b, bone, SECOND), f, THE(D2s, {{rim + 0.018, w * 0.72}}, {{rim - 0.024, w * 0.70}}, {{rim - 0.050, w * 0.25}}, {{rim - 0.050, -w * 0.25}}, {{rim - 0.024, -w * 0.70}}, {{rim + 0.018, -w * 0.72}}, {{rim + 0.018, -w * 0.69}}, {{rim - 0.012, -w * 0.66}}, {{rim - 0.035, -w * 0.25}}, {{rim - 0.035, w * 0.25}}, {{rim - 0.012, w * 0.66}}, {{rim + 0.018, w * 0.69}}, {{rim + 0.018, w * 0.72}}), n);
    double in = rim * 0.40;
    shell_turned(craft_on(b, bone, SECOND), f, THE(D2s, {{0., -w * 0.10}}, {{in, -w * 0.10}}, {{rim * 0.62, -w * 0.02}}, {{rim * 0.80, w * 0.16}}, {{rim - 0.040, w * 0.17}}, {{rim - 0.040, w * 0.22}}, {{rim * 0.79, w * 0.21}}, {{rim * 0.60, w * 0.04}}, {{in, -w * 0.04}}, {{0., -w * 0.04}}), n);
    shell_turned(craft_on(b, bone, STEEL), f, THE(D2s, {{in * 0.92, -w * 0.05}}, {{in * 0.92, w * 0.02}}, {{in * 0.62, w * 0.05}}, {{in * 0.56, w * 0.24}}, {{in * 0.45, w * 0.30}}, {{0., w * 0.31}}), craft_sides(b, 28, 4));
    for (int i = 0; i < 10; i++) { double a = TAU * i / 10.; shell_stud(craft_on(b, bone, METAL), stand_of(f, d3(in * 0.78 * cos(a), in * 0.78 * sin(a), w * 0.035)), f.z, r * 0.017, 6); }
    for (int i = 0; i < 8; i++) {
        double a = TAU * i / 8.;
        Stand k = {stand_of(f, d3((rim - 0.075) * cos(a), (rim - 0.075) * sin(a), w * 0.24)), stand_dir(f, d3(cos(a), sin(a), 0.)), stand_dir(f, d3(-sin(a), cos(a), 0.)), f.z};
        shell_block(craft_on(b, bone, SECOND), k, d3(-0.03, -0.045, -0.02), d3(0.035, 0.045, 0.035), 0.008);
        shell_stud(craft_on(b, bone, METAL), stand_of(k, d3(-0.008, 0., 0.035)), f.z, 0.014, 6);
    }
}

// The bonnet's cross cut at a place along it: how wide, how high, how round.
static const double NOSE = -2.18, WALL = -0.42;
static D3s cut(Mem *mem, double y, double w, double low, double top, double r, size_t n) {
    D3s o = {0};
    PUSH(mem, o, d3(w, y, low));
    for (size_t i = 0; i <= n; i++) { double a = PI / 2. * (double)i / (double)n; PUSH(mem, o, d3(w - 0.035 - r + r * cos(a), y, top - r * 0.8 + r * 0.8 * sin(a))); }
    for (size_t i = 0; i <= n; i++) { double a = PI / 2. * (1. + (double)i / (double)n); PUSH(mem, o, d3(-w + 0.035 + r + r * cos(a), y, top - r * 0.8 + r * 0.8 * sin(a))); }
    PUSH(mem, o, d3(-w, y, low));
    // Clockwise seen from before, since the rings go backward.
    for (size_t i = 0; i < o.n / 2; i++) { D3 t = AT(o, i); AT(o, i) = AT(o, o.n - 1 - i); AT(o, o.n - 1 - i) = t; }
    return o;
}
static double wide_at(double y) { double t = (y - NOSE) / (WALL - NOSE); return mix(0.315, 0.375, t); }
static double top_at(double y) { double t = within((y - NOSE) / (WALL - NOSE), 0., 1.); return mix(1.33, 1.66, sin(t * PI / 2. * 0.92)); }

static void bonnet(Craft *b) {
    Mem *mem = b->mem;
    size_t n = craft_sides(b, 7, 1);
    Rings r = {0};
    FOR(double, y, NOSE - 0.05, NOSE - 0.03, NOSE + 0.04, -1.9, -1.6, -1.2, -0.8, WALL) {
        double in = y_i == 0 ? 0.05 : y_i == 1 ? 0.018 : 0.;
        PUSH(mem, r, cut(mem, y, wide_at(y) - in, 1.02, top_at(y) - in, 0.13, n));
    }
    shell_loft(craft_on(b, C, PAINT), r, true, true, true);
    Craft *h = craft_half(b);
    // Its sides below: a frame of dark mesh the engine breathes through, bars across it.
    FOR(int, i, 0, 1) {
        double a = i ? -1.20 : -2.10, e = i ? -0.62 : -1.27, xa = wide_at(a) + 0.002, xe = wide_at(e) + 0.002, za = 1.06, zb = i ? 1.40 : 1.25;
        for (int j = 0; j < 9; j++) {
            double z = mix(za, zb, j / 8.);
            shell_swept(craft_on(h, C, TRIM), THE(D3s, {{xa - 0.012, a, z}}, {{xe - 0.012, e, z}}), drawn_boxed(mem, -0.009, -0.012, 0.009, 0.010, 0.), d3(1., 0., 0.), false);
        }
        shell_swept(craft_on(h, C, TRIM), THE(D3s, {{xa, a, za - 0.02}}, {{xe, e, za - 0.02}}, {{xe, e, zb + 0.02}}, {{xa, a, zb + 0.02}}), drawn_boxed(mem, -0.012, -0.010, 0.012, 0.008, 0.), d3(1., 0., 0.), true);
    }
    // A stripe along it.
    shell_swept(craft_on(h, C, SECOND), THE(D3s, {{wide_at(-2.1) - 0.018, -2.10, 1.285}}, {{wide_at(-1.4) - 0.010, -1.40, 1.44}}, {{wide_at(-0.44) - 0.010, -0.44, 1.52}}), drawn_boxed(mem, -0.022, -0.006, 0.022, 0.007, 0.), d3(1., 0., 0.), false);
    bow_both(b, h);
    // The face: a grille between lamps.
    double y = NOSE - 0.052;
    bow_box(b, C, TRIM, d3(-0.255, y - 0.012, 0.90), d3(0.255, y + 0.03, 1.27), 0.02);
    for (int i = 0; i < 9; i++) bow_box(b, C, STEEL, d3(-0.225, y - 0.024, 0.925 + 0.026 * i), d3(0.225, y - 0.006, 0.935 + 0.026 * i), 0.);
    bow_box(b, C, SECOND, d3(-0.045, y - 0.026, 1.18), d3(0.045, y - 0.006, 1.245), 0.008);
    FOR(double, x, -0.165, 0.165) { bow_box(b, C, METAL, d3(x - 0.080, y - 0.022, 1.165), d3(x + 0.080, y - 0.004, 1.260), 0.012); FOR(double, d, -0.037, 0.037) gear_bowl(b, C, stand_along(d3(x + d, y - 0.022, 1.213), d3(0., -1., 0.), d3(1., 0., 0.)), 0.034, LAMP); }
    bow_box(b, C, PAINT, d3(-0.30, NOSE - 0.03, 0.88), d3(0.30, NOSE + 0.10, 1.03), 0.02);
}

static void under(Craft *b) {
    Mem *mem = b->mem;
    // Engine, gears and axles are its frame: iron, with ribs.
    bow_box(b, C, STEEL, d3(-0.20, -2.10, 0.62), d3(0.20, -0.95, 0.84), 0.03);
    bow_box(b, C, STEEL, d3(-0.25, -1.75, 0.78), d3(0.25, -0.70, 1.05), 0.03);
    bow_box(b, C, STEEL, d3(-0.23, -0.95, 0.55), d3(0.23, 0.55, 0.96), 0.06);
    bow_box(b, C, STEEL, d3(-0.27, 0.42, 0.55), d3(0.27, 1.18, 1.10), 0.07);
    for (int i = 0; i < 5; i++) bow_box(b, C, STEEL, d3(-0.245, -0.80 + 0.26 * i, 0.60), d3(0.245, -0.77 + 0.26 * i, 0.92), 0.01);
    shell_turned(craft_on(b, C, STEEL), stand_along(d3(-0.62, 0.80, 0.84), d3(1., 0., 0.), d3(0., 1., 0.)), THE(D2s, {{0., 0.}}, {{0.12, 0.}}, {{0.13, 0.10}}, {{0.15, 0.30}}, {{0.21, 0.40}}, {{0.21, 0.84}}, {{0.15, 0.94}}, {{0.13, 1.14}}, {{0.12, 1.24}}, {{0., 1.24}}), craft_sides(b, 24, 4));
    // The front axle rocks on a pin.
    craft_bone(b, "axle_front", C, d3(0., -1.55, 0.62), d3(0., 1., 0.));
    shell_plate(craft_on(b, "axle_front", STEEL), stand_along(d3(0., -1.63, 0.), d3(0., -1., 0.), d3(1., 0., 0.)), drawn_round(mem, THE(D3s, {{-0.52, 0.50, 0.05}}, {{-0.20, 0.44, 0.10}}, {{0.20, 0.44, 0.10}}, {{0.52, 0.50, 0.05}}, {{0.52, 0.62, 0.04}}, {{0.18, 0.68, 0.10}}, {{-0.18, 0.68, 0.10}}, {{-0.52, 0.62, 0.04}}), 4), (Outlines){0}, 0.16, 0.012);
    shell_rod(craft_on(b, C, STEEL), d3(0., -1.80, 0.62), d3(0., -1.28, 0.62), 0.055, 16);
    Craft *h = craft_half(b);
    craft_bone(h, "hub_front_l", "axle_front", d3(0.58, -1.55, 0.56), d3(0., 0., 1.));
    shell_rod(craft_on(h, "hub_front_l", STEEL), d3(0.555, -1.55, 0.38), d3(0.555, -1.55, 0.74), 0.050, 16);
    shell_rod(craft_on(h, "hub_front_l", STEEL), d3(0.55, -1.55, 0.56), d3(0.80, -1.55, 0.56), 0.075, 18);
    bow_box(h, "hub_front_l", STEEL, d3(0.50, -1.56, 0.42), d3(0.56, -1.28, 0.47), 0.01);
    bow_rod(h, "axle_front", METAL, d3(0., -1.30, 0.445), d3(0.53, -1.30, 0.445), 0.017);
    craft_bone(h, "wheel_front_l", "hub_front_l", d3(0.88, -1.55, 0.56), d3(1., 0., 0.));
    lugged(h, "wheel_front_l", d3(0.88, -1.55, 0.56), 0.56, 0.36, 0.335, 18);
    craft_bone(h, "wheel_rear_l", C, d3(0.95, 0.80, 0.84), d3(1., 0., 0.));
    lugged(h, "wheel_rear_l", d3(0.95, 0.80, 0.84), 0.84, 0.50, 0.505, 21);
    // Over the hind wheel a guard, over the front one a small one that steers with it.
    FOR(int, i, 0, 1) {
        double r = i ? 0.615 : 0.905, y = i ? -1.55 : 0.80, z = i ? 0.56 : 0.84, x0 = i ? 0.70 : 0.665, x1 = i ? 1.05 : 1.19, a0 = i ? 58. : 28., a1 = i ? 150. : 148.;
        Rings o = {0};
        size_t n = craft_sides(b, i ? 10 : 14, 2);
        for (size_t j = 0; j <= n; j++) {
            double a = mix(a0, a1, (double)j / (double)n) * PI / 180.;
            D3s p = {0};
            FOR(D2, q, {{x0, 0.}}, {{x1 - 0.03, 0.}}, {{x1, -0.045}}, {{x1 - 0.007, -0.047}}, {{x1 - 0.034, -0.010}}, {{x0, -0.010}}) PUSH(mem, p, d3(q.c[0], y - (r + q.c[1]) * cos(a), z + (r + q.c[1]) * sin(a)));
            PUSH(mem, o, p);
        }
        shell_loft(craft_on(h, i ? "hub_front_l" : C, i ? TRIM : PAINT), o, true, true, true);
        if (i) bow_pipe(h, "hub_front_l", STEEL, THE(D3s, {{0.60, y, 0.72}}, {{0.64, y, 1.0}}, {{0.66, y, 1.155}}, {{0.95, y, 1.160}}), 0.018, false);
    }
    // Between: a tank with steps on the left and the right, hoses.
    bow_box(h, C, TRIM, d3(0.28, -0.72, 0.52), d3(0.62, 0.02, 0.98), 0.05);
    FOR(double, z, 0.36, 0.62, 0.86) { bow_box(h, C, STEEL, d3(0.60, -0.42, z), d3(0.80, -0.06, z + 0.028), 0.006); for (int i = 0; i < 5; i++) bow_box(h, C, STEEL, d3(0.61, -0.40 + 0.075 * i, z + 0.026), d3(0.79, -0.385 + 0.075 * i, z + 0.036), 0.); }
    FOR(double, y, -0.43, -0.05) bow_box(h, C, STEEL, d3(0.60, y - 0.008, 0.34), d3(0.80, y + 0.008, 0.90), 0.004);
    shell_rod(craft_on(h, C, TRIM), d3(0.50, -0.55, 0.97), d3(0.50, -0.55, 1.01), 0.045, 16);
    bow_pipe(h, C, RUBBER, THE(D3s, {{0.22, -0.9, 0.80}}, {{0.34, -1.05, 0.72}}, {{0.42, -1.28, 0.66}}, {{0.50, -1.42, 0.60}}), 0.014, true);
    bow_pipe(h, C, RUBBER, THE(D3s, {{0.22, -0.9, 0.86}}, {{0.36, -1.05, 0.79}}, {{0.44, -1.30, 0.71}}, {{0.50, -1.44, 0.64}}), 0.012, true);
    bow_both(b, h);
    // Weights hung before it: slabs side by side, each with a grip.
    bow_box(b, C, STEEL, d3(-0.24, -2.34, 0.66), d3(0.24, -2.05, 0.82), 0.02);
    for (int i = 0; i < 8; i++) {
        double x = (i - 3.5) * 0.088;
        shell_plate(craft_on(b, C, SECOND), stand_axle(d3(x + 0.040, 0., 0.)), drawn_round(mem, THE(D3s, {{-2.66, 0.52, 0.05}}, {{-2.36, 0.52, 0.05}}, {{-2.33, 0.88, 0.03}}, {{-2.50, 0.92, 0.04}}, {{-2.66, 0.86, 0.06}}), 4), THE(Outlines, drawn_boxed(mem, -2.60, 0.74, -2.50, 0.80, 0.02)), 0.080, 0.008);
    }
}

static void lift(Craft *b) {
    // Two arms and a strut behind on one bone, a hook, a shaft that turns what is hung there.
    const char *k = "lift";
    craft_bone(b, k, C, d3(0., 1.02, 0.60), d3(1., 0., 0.));
    Craft *h = craft_half(b);
    shell_swept(craft_on(h, k, STEEL), THE(D3s, {{0.24, 1.02, 0.60}}, {{0.30, 1.35, 0.54}}, {{0.42, 1.92, 0.50}}), drawn_boxed(b->mem, -0.020, -0.045, 0.020, 0.045, 0.008), d3(0., 0., 1.), false);
    shell_turned(craft_on(h, k, STEEL), stand_axle(d3(0.395, 1.95, 0.50)), THE(D2s, {{0.035, 0.}}, {{0.062, 0.002}}, {{0.062, 0.048}}, {{0.035, 0.050}}), 18);
    shell_rod(craft_on(h, k, RED), d3(0.398, 1.95, 0.50), d3(0.442, 1.95, 0.50), 0.037, 16);
    bow_rod(h, k, STEEL, d3(0.33, 1.44, 0.56), d3(0.29, 1.25, 1.12), 0.018);
    bow_rod(h, k, METAL, d3(0.32, 1.40, 0.68), d3(0.30, 1.29, 1.00), 0.026);
    bow_box(h, C, STEEL, d3(0.255, 0.95, 1.06), d3(0.315, 1.30, 1.16), 0.014);
    FOR(double, x, 0.10, 0.17) shell_rod(craft_on(h, C, x < 0.15 ? RED : GLOW), d3(x, 1.18, 1.02), d3(x, 1.225, 1.02), 0.022, 12);
    bow_both(b, h);
    bow_rod(b, C, STEEL, d3(-0.31, 1.0, 1.11), d3(0.31, 1.0, 1.11), 0.045);
    craft_bone(b, "top_link", C, d3(0., 1.20, 0.92), d3(1., 0., 0.));
    // Two ears behind the gearbox and a pin through them.
    FOR(double, x, -0.036, 0.036) bow_box(b, C, STEEL, d3(x - 0.007, 1.04, 0.885), d3(x + 0.007, 1.235, 0.955), 0.003);
    shell_rod(craft_on(b, C, METAL), d3(-0.052, 1.20, 0.92), d3(0.052, 1.20, 0.92), 0.011, 12);
    shell_rod(craft_on(b, "top_link", STEEL), d3(0., 1.20, 0.92), d3(0., 1.42, 0.945), 0.020, 12);
    shell_rod(craft_on(b, "top_link", PAINT), d3(0., 1.42, 0.945), d3(0., 1.70, 0.975), 0.030, 14);
    shell_rod(craft_on(b, "top_link", STEEL), d3(0., 1.70, 0.975), d3(0., 1.90, 0.997), 0.020, 12);
    shell_rod(craft_on(b, "top_link", STEEL), d3(-0.028, 1.93, 1.0), d3(0.028, 1.93, 1.0), 0.045, 16);
    craft_bone(b, "shaft", C, d3(0., 1.18, 0.70), d3(0., 1., 0.));
    shell_rod(craft_on(b, "shaft", METAL), d3(0., 1.14, 0.70), d3(0., 1.30, 0.70), 0.020, 12);
    for (int i = 0; i < 6; i++) { double a = TAU * i / 6.; bow_box(b, "shaft", METAL, d3(0.021 * cos(a) - 0.005, 1.20, 0.70 + 0.021 * sin(a) - 0.005), d3(0.021 * cos(a) + 0.005, 1.295, 0.70 + 0.021 * sin(a) + 0.005), 0.001); }
    bow_box(b, C, TRIM, d3(-0.13, 1.16, 0.80), d3(0.13, 1.34, 0.815), 0.005);
    FOR(double, s, -0.13, 0.13) bow_box(b, C, TRIM, d3(s - 0.006, 1.16, 0.62), d3(s + 0.006, 1.34, 0.81), 0.003);
    bow_box(b, C, STEEL, d3(-0.055, 0.95, 0.42), d3(0.055, 1.52, 0.46), 0.012);
    bow_box(b, C, STEEL, d3(-0.055, 1.38, 0.53), d3(0.055, 1.52, 0.56), 0.012);
    bow_box(b, C, STEEL, d3(-0.055, 1.33, 0.455), d3(0.055, 1.39, 0.56), 0.008);
    shell_rod(craft_on(b, C, METAL), d3(0., 1.47, 0.40), d3(0., 1.47, 0.62), 0.018, 12);
    craft_point(b, "hitch", C, d3(0., 1.47, 0.49), d3(0., 0., 0.));
    craft_point(b, "tool", k, d3(0., 1.95, 0.50), d3(0., 0., 0.));
}

void tractor_whole(Craft *b) {
    Mem *mem = b->mem;
    craft_bone(b, C, "root", d3(0., 0., 0.84), d3(0., 0., 1.));
    bonnet(b);
    under(b);
    lift(b);
    Cab c = {.half = 0.665, .y0 = -0.42, .y1 = 1.06, .foot = 1.0, .head = 2.60, .belt = 1.50, .sill = 1.62, .round = 0.12, .doors = {true, true}, .behind = true, .bone = C, .of = PAINT};
    bow_cab(b, &c);
    // A roof thicker than the walls, with lamps in its corners and a light that turns.
    D2s lid = drawn_boxed(mem, -0.70, -0.56, 0.70, 1.14, 0.14);
    shell_slab(craft_on(b, C, SECOND), stand_at(d3(0., 0., 0.)), lid, 2.585, 2.705, 0.035);
    FOR(double, x, -0.55, 0.55) FOR(double, to, -1., 1.) {
        double y = to < 0. ? -0.565 : 1.145;
        bow_box(b, C, TRIM, d3(x - 0.095, least(y, y - to * 0.03), 2.600), d3(x + 0.095, most(y, y - to * 0.03) + (to > 0. ? 0.004 : 0.), 2.672), 0.008);
        FOR(double, d, -0.044, 0.044) gear_bowl(b, C, stand_along(d3(x + d, y + to * 0.002, 2.636), d3(0., to, 0.), d3(1., 0., 0.)), 0.030, LAMP);
    }
    shell_turned(craft_on(b, C, TRIM), stand_at(d3(0.45, 0.95, 2.70)), THE(D2s, {{0.058, 0.}}, {{0.055, 0.03}}, {{0., 0.031}}), 18);
    craft_bone(b, "beacon", C, d3(0.45, 0.95, 2.73), d3(0., 0., 1.));
    shell_turned(craft_on(b, "beacon", AMBER), stand_at(d3(0.45, 0.95, 2.73)), THE(D2s, {{0., 0.}}, {{0.050, 0.}}, {{0.050, 0.075}}, {{0.038, 0.095}}, {{0., 0.100}}), 18);
    // Within: a seat on a bellows, a wheel on its column, screens, sticks, pedals.
    double z = 1.045;
    gear_seat(b, C, stand_at(d3(0., 0.42, z + 0.50)), 0.56, false);
    for (int i = 0; i < 4; i++) bow_box(b, C, RUBBER, d3(-0.17 + 0.012 * (i % 2), 0.27, z + 0.06 + 0.075 * i), d3(0.17 - 0.012 * (i % 2), 0.60, z + 0.13 + 0.075 * i), 0.02);
    shell_swept(craft_on(b, C, CABIN), THE(D3s, {{0., -0.30, z}}, {{0., -0.27, z + 0.42}}, {{0., -0.15, z + 0.72}}), drawn_boxed(mem, -0.10, -0.055, 0.10, 0.055, 0.02), d3(1., 0., 0.), false);
    gear_steering(b, C, stand_along(d3(0., -0.10, z + 0.79), d3(0., 0.55, 0.84), d3(1., 0., 0.)), 0.205);
    gear_screen(b, C, stand_turn((Stand){d3(0., -0.24, z + 0.80), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)}, 0, -30.), 0.12, 0.06);
    bow_box(b, C, CABIN, d3(-0.60, 0.05, z), d3(-0.34, 0.85, z + 0.62), 0.05);
    bow_box(b, C, CABIN, d3(0.36, 0.40, z), d3(0.60, 0.88, z + 0.55), 0.05);
    gear_screen(b, C, stand_turn((Stand){d3(-0.40, 0.02, z + 0.86), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)}, 1, 25.), 0.115, 0.08);
    bow_rod(b, C, STEEL, d3(-0.47, 0.12, z + 0.60), d3(-0.42, 0.01, z + 0.84), 0.012);
    craft_bone(b, "stick", C, d3(-0.42, 0.24, z + 0.62), d3(1., 0., 0.));
    bow_rod(b, "stick", METAL, d3(-0.42, 0.24, z + 0.61), d3(-0.42, 0.22, z + 0.72), 0.010);
    gear_cushion(craft_on(b, "stick", RUBBER), stand_at(d3(-0.42, 0.215, z + 0.765)), d3(0.050, 0.060, 0.12), 2.6, craft_sides(b, 12, 4));
    for (int i = 0; i < 4; i++) { bow_rod(b, C, METAL, d3(-0.52 + 0.045 * i, 0.44, z + 0.61), d3(-0.52 + 0.045 * i, 0.42, z + 0.69), 0.006); shell_turned(craft_on(b, C, PICK(Stuff, i, RED, AMBER, SECOND, TRIM)), stand_at(d3(-0.52 + 0.045 * i, 0.42, z + 0.685)), THE(D2s, {{0.008, 0.}}, {{0.016, 0.012}}, {{0.014, 0.030}}, {{0., 0.036}}), 10); }
    FOR(double, x, -0.24, -0.13, 0.20) { bow_rod(b, C, STEEL, d3(x, -0.34, z + 0.02), d3(x, -0.27, z + 0.17), 0.011); bow_box(b, C, RUBBER, d3(x - 0.042, -0.285, z + 0.13), d3(x + 0.042, -0.262, z + 0.21), 0.005); }
    craft_point(b, "seat_driver", C, d3(0., 0.42, z + 0.56), d3(0., 0., 0.));
    // The chimney up its right corner, the pipe it breathes by, mirrors, a wiper, a plate.
    shell_turned(craft_on(b, C, STEEL), stand_at(d3(-0.52, -0.56, 1.10)), THE(D2s, {{0., 0.}}, {{0.07, 0.}}, {{0.085, 0.03}}, {{0.085, 0.72}}, {{0.07, 0.76}}, {{0.042, 0.78}}), craft_sides(b, 20, 4));
    for (int i = 0; i < 9; i++) for (int j = 0; j < 3; j++) { double a = (200. + 32. * j) * PI / 180.; bow_box(b, C, TRIM, d3(-0.52 + 0.092 * cos(a) - 0.012, -0.56 + 0.092 * sin(a) - 0.012, 1.20 + 0.065 * i), d3(-0.52 + 0.092 * cos(a) + 0.012, -0.56 + 0.092 * sin(a) + 0.012, 1.235 + 0.065 * i), 0.); }
    bow_pipe(b, C, METAL, THE(D3s, {{-0.52, -0.56, 1.86}}, {{-0.52, -0.56, 2.72}}, {{-0.52, -0.59, 2.84}}), 0.040, false);
    gear_mouth(b, C, stand_along(d3(-0.52, -0.589, 2.836), d3(0., -0.25, 1.), d3(1., 0., 0.)), 0.044, 0.09);
    bow_pipe(b, C, STEEL, THE(D3s, {{-0.36, -0.60, 1.18}}, {{-0.50, -0.58, 1.14}}), 0.045, false);
    craft_point(b, "exhaust", C, d3(-0.52, -0.62, 2.93), d3(0., 0., 0.));
    Craft *h = craft_half(b);
    bow_pipe(h, C, TRIM, THE(D3s, {{0.64, -0.36, 2.30}}, {{0.80, -0.46, 2.32}}, {{0.93, -0.48, 2.30}}, {{0.93, -0.48, 2.22}}), 0.012, true);
    bow_box(h, C, TRIM, d3(0.84, -0.505, 1.90), d3(1.02, -0.455, 2.24), 0.018);
    bow_box(h, C, METAL, d3(0.855, -0.457, 1.92), d3(1.005, -0.4535, 2.22), 0.002);
    bow_box(h, C, AMBER, d3(1.19, 0.45, 1.36), d3(1.215, 0.53, 1.46), 0.006);
    bow_box(h, C, RED, d3(1.02, 1.545, 1.30), d3(1.16, 1.57, 1.38), 0.006);
    bow_box(h, C, TRIM, d3(1.00, 1.500, 1.28), d3(1.18, 1.555, 1.40), 0.010);
    bow_both(b, h);
}
