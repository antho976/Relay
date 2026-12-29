// A bicycle for the town: a lugged frame, wheels of wire, cranks that turn with their chain, lamps, a rack, a stand.
#include "vehicle/roll.h"

static const char *const C = "chassis";
static const double R = 0.335, AXLE_F = -0.590, AXLE_R = 0.490, CRANK_Y = 0.050, CRANK_Z = 0.285, CRANK = 0.170, TOOTH = 0.098, COG = 0.0392;

static void wire_wheel(Craft *b, const char *bone, D3 at, double hub, bool cog) {
    Mem *mem = b->mem;
    Stand f = stand_axle(at);
    size_t n = craft_sides(b, 60, 4);
    double t = 0.0185, in = R - 2. * t;
    D2s tyre = {0};
    for (size_t i = 0, m = craft_sides(b, 12, 4); i <= m; i++) {
        double a = TAU * (double)(i % m) / (double)m, tread = fabs(cos(a)) > 0.2 && cos(a) > 0. ? 0.0010 * (double)(i % 2) : 0.;
        PUSH(mem, tyre, d2(R - t + (t - tread) * cos(a), t * sin(a)));
    }
    shell_hoop(craft_on(b, bone, RUBBER), f, tyre, n);
    shell_hoop(craft_on(b, bone, METAL), f, THE(D2s, {{in + 0.007, -0.0125}}, {{in + 0.007, 0.0125}}, {{in - 0.006, 0.0125}}, {{in - 0.014, 0.0070}}, {{in - 0.016, 0.}}, {{in - 0.014, -0.0070}}, {{in - 0.006, -0.0125}}, {{in + 0.007, -0.0125}}), n);
    // Spokes cross each other from the flanges of the hub to the rim, and a nipple ends each.
    double flange = 0.024;
    int many = 32;
    for (int i = 0; i < many; i++) {
        double side = i % 2 ? 1. : -1., a = TAU * i / many, to = a + (i / 2 % 2 ? 1. : -1.) * 1.05;
        D3 p = stand_of(f, d3(flange * cos(to), flange * sin(to), side * hub)), q = stand_of(f, d3((in - 0.014) * cos(a), (in - 0.014) * sin(a), 0.));
        shell_rod(craft_on(b, bone, METAL), p, q, 0.00125, 4);
        D3 way = dunit(dsub(p, q));
        shell_rod(craft_on(b, bone, METAL), q, dmad(q, way, 0.014), 0.0024, 5);
    }
    shell_turned(craft_on(b, bone, METAL), f, THE(D2s, {{0., -hub - 0.012}}, {{0.010, -hub - 0.012}}, {{0.014, -hub - 0.004}}, {{0.029, -hub - 0.0015}}, {{0.029, -hub + 0.0015}}, {{0.014, -hub + 0.006}}, {{0.012, 0.}}, {{0.014, hub - 0.006}}, {{0.029, hub - 0.0015}}, {{0.029, hub + 0.0015}}, {{0.014, hub + 0.004}}, {{0.010, hub + 0.012}}, {{0., hub + 0.012}}), craft_sides(b, 20, 4));
    // Its valve, and two reflectors.
    shell_rod(craft_on(b, bone, METAL), stand_of(f, d3((in - 0.012) * cos(0.098), (in - 0.012) * sin(0.098), 0.)), stand_of(f, d3((in - 0.05) * cos(0.098), (in - 0.05) * sin(0.098), 0.)), 0.0035, 8);
    FOR(double, a, 0.9, 0.9 + PI) {
        Stand k = {stand_of(f, d3(in * 0.72 * cos(a), in * 0.72 * sin(a), 0.)), stand_dir(f, d3(cos(a), sin(a), 0.)), stand_dir(f, d3(-sin(a), cos(a), 0.)), f.z};
        shell_block(craft_on(b, bone, AMBER), k, d3(-0.011, -0.036, -0.005), d3(0.011, 0.036, 0.005), 0.004);
    }
    if (cog) shell_hoop(craft_on(b, bone, STEEL), stand_move(f, d3(0., 0., -hub - 0.010)), THE(D2s, {{COG, -0.0012}}, {{COG, 0.0012}}, {{0.012, 0.0035}}, {{0.012, -0.0035}}, {{COG, -0.0012}}), 16);
}

static void guard(Craft *b, const char *bone, D3 at, double a0, double a1) {
    D3s l = {0};
    double r = R + 0.022;
    size_t n = craft_sides(b, 26, 2);
    for (size_t i = 0; i <= n; i++) { double a = mix(a0, a1, (double)i / (double)n) * PI / 180.; PUSH(b->mem, l, d3(0., at.c[1] - r * cos(a), at.c[2] + r * sin(a))); }
    shell_swept(craft_on(b, bone, PAINT), l, THE(D2s, {{-0.027, -0.0125}}, {{-0.021, -0.0045}}, {{0., -0.0012}}, {{0.021, -0.0045}}, {{0.027, -0.0125}}, {{0.0285, -0.012}}, {{0.022, -0.0025}}, {{0., 0.0008}}, {{-0.022, -0.0025}}, {{-0.0285, -0.012}}), d3(0., 0., 1.), false);
    double a = a1 * PI / 180. - 0.12 * (a1 > a0 ? 1. : -1.);
    FOR(double, s, -1., 1.) bow_rod(b, bone, METAL, d3(s * 0.058, at.c[1], at.c[2] + 0.004), d3(s * 0.026, at.c[1] - (r - 0.006) * cos(a), at.c[2] + (r - 0.006) * sin(a)), 0.0022);
}
static void lug(Craft *b, D3 at, D3 way, double r, double l) { D3 w = dunit(way); shell_rod(craft_on(b, C, SECOND), dmad(at, w, -l), dmad(at, w, l), r, craft_sides(b, 16, 4)); }

void cycle_bicycle(Craft *b) {
    Mem *mem = b->mem;
    craft_bone(b, C, "root", d3(0., 0.05, 0.55), d3(0., 0., 1.));
    D3 bb = d3(0., CRANK_Y, CRANK_Z), seat = d3(0., 0.236, 0.785), top = d3(0., -0.352, 0.845), low = d3(0., -0.408, 0.690), rear = d3(0., AXLE_R, R);
    D3 down = dunit(dsub(low, top)), up = dunit(dsub(seat, bb));
    size_t n = craft_sides(b, 18, 2);
    shell_rod(craft_on(b, C, PAINT), bb, dmad(seat, up, 0.012), 0.0158, n);
    shell_rod(craft_on(b, C, PAINT), dmad(seat, up, -0.030), dmad(top, down, 0.030), 0.0145, n);
    shell_rod(craft_on(b, C, PAINT), bb, dmad(low, down, -0.024), 0.0172, n);
    shell_rod(craft_on(b, C, PAINT), dmad(top, down, -0.008), dmad(low, down, 0.008), 0.0195, n);
    FOR(D3, p, dmad(top, down, -0.010), dmad(low, down, 0.010)) shell_rod(craft_on(b, C, METAL), dmad(p, down, -0.007), dmad(p, down, 0.007), 0.0225, 20);
    lug(b, dmad(top, down, 0.030), down, 0.0212, 0.022);
    lug(b, dmad(low, down, -0.022), down, 0.0212, 0.024);
    lug(b, dmad(seat, up, -0.020), up, 0.0175, 0.034);
    lug(b, dmad(dmad(top, down, 0.030), dsub(seat, top), 0.07), dsub(seat, top), 0.0162, 0.020);
    lug(b, dmad(dmad(low, down, -0.024), dunit(dsub(bb, low)), 0.040), dsub(bb, low), 0.0190, 0.022);
    shell_rod(craft_on(b, C, PAINT), d3(-0.034, CRANK_Y, CRANK_Z), d3(0.034, CRANK_Y, CRANK_Z), 0.0225, n);
    Craft *h = craft_half(b);
    bow_pipe(h, C, PAINT, THE(D3s, {{0.022, CRANK_Y + 0.012, CRANK_Z}}, {{0.034, CRANK_Y + 0.10, CRANK_Z + 0.012}}, {{0.055, 0.32, 0.317}}, {{0.060, AXLE_R - 0.022, R - 0.003}}), 0.0092, true);
    bow_pipe(h, C, PAINT, KEPT(mem, D3s, dadd(dmad(seat, up, -0.022), d3(0.016, 0.004, 0.)), d3(0.045, 0.35, 0.578), d3(0.060, AXLE_R - 0.012, R + 0.022)), 0.0072, true);
    shell_plate(craft_on(h, C, METAL), stand_axle(d3(0.063, 0., 0.)), drawn_round(mem, THE(D3s, {{AXLE_R - 0.035, R - 0.016, 0.008}}, {{AXLE_R + 0.018, R - 0.020, 0.010}}, {{AXLE_R + 0.020, R + 0.012, 0.010}}, {{AXLE_R - 0.006, R + 0.034, 0.008}}), 3), (Outlines){0}, 0.005, 0.001);
    shell_stud(craft_on(h, C, METAL), d3(0.063, AXLE_R, R), d3(1., 0., 0.), 0.0095, 6);
    // A rack over the wheel behind.
    bow_pipe(h, C, METAL, THE(D3s, {{0.066, AXLE_R + 0.004, R + 0.022}}, {{0.066, AXLE_R + 0.02, 0.735}}), 0.0045, false);
    bow_pipe(h, C, METAL, THE(D3s, {{0.066, 0.330, 0.735}}, {{0.066, 0.690, 0.735}}, {{0.050, 0.715, 0.735}}, {{0., 0.722, 0.735}}), 0.0050, false);
    bow_pipe(h, C, METAL, THE(D3s, {{0.022, 0.300, 0.735}}, {{0.022, 0.722, 0.735}}), 0.0040, false);
    bow_both(b, h);
    FOR(double, y, 0.330, 0.45, 0.58) bow_rod(b, C, METAL, d3(-0.066, y, 0.735), d3(0.066, y, 0.735), 0.0045);
    bow_pipe(b, C, METAL, KEPT(mem, D3s, d3(0., 0.330, 0.735), dmad(seat, up, -0.052)), 0.0045, false);
    guard(b, C, rear, 40., 192.);
    shell_turned(craft_on(b, C, RED), stand_along(d3(0., 0.727, 0.722), d3(0., 1., 0.), d3(1., 0., 0.)), THE(D2s, {{0., -0.006}}, {{0.024, -0.006}}, {{0.026, 0.006}}, {{0.019, 0.016}}, {{0., 0.020}}), 18);
    bow_box(b, C, TRIM, d3(-0.034, 0.700, 0.706), d3(0.034, 0.724, 0.738), 0.005);
    // The saddle on its post, on two coils.
    D3 clip = dmad(seat, up, 0.135);
    shell_rod(craft_on(b, C, METAL), seat, clip, 0.0128, 14);
    shell_rod(craft_on(b, C, METAL), dadd(clip, d3(-0.024, 0., 0.)), dadd(clip, d3(0.024, 0., 0.)), 0.014, 12);
    FOR(double, s, -1., 1.) {
        bow_pipe(b, C, METAL, KEPT(mem, D3s, dadd(clip, d3(s * 0.012, -0.150, 0.035)), dadd(clip, d3(s * 0.018, -0.06, 0.008)), dadd(clip, d3(s * 0.022, 0.03, 0.002)), dadd(clip, d3(s * 0.055, 0.092, 0.004))), 0.0038, true);
        D3s coil = {0};
        for (int i = 0; i <= 40; i++) { double a = TAU * i / 10.; PUSH(mem, coil, dadd(clip, d3(s * 0.060 + 0.0125 * cos(a), 0.092 + 0.0125 * sin(a), 0.002 + 0.045 * i / 40.))); }
        shell_tube(craft_on(b, C, METAL), coil, 0.0028, 5);
    }
    Rings sad = {0};
    double z = clip.c[2] + 0.052, y0 = clip.c[1] - 0.165;
    FOR(D3, q, {{0., 0.010, -0.010}}, {{0.012, 0.020, -0.002}}, {{0.06, 0.024, 0.002}}, {{0.12, 0.034, 0.002}}, {{0.17, 0.062, 0.004}}, {{0.215, 0.086, 0.010}}, {{0.250, 0.088, 0.014}}, {{0.270, 0.070, 0.012}}, {{0.278, 0.040, 0.006}}) {
        D3s o = {0};
        for (size_t i = 0, m = craft_sides(b, 20, 4); i < m; i++) { double a = -TAU * (double)i / (double)m, c = cos(a), s = sin(a); PUSH(mem, o, d3(q.c[1] * c, y0 + q.c[0], z + q.c[2] + (s > 0. ? 0.018 : 0.026) * s)); }
        PUSH(mem, sad, o);
    }
    shell_loft(craft_on(b, C, SEAT), sad, true, true, true);
    craft_point(b, "seat", C, d3(0., clip.c[1] + 0.055, z + 0.030), d3(0., 0., 0.));
    // The fork, which steers about its own slant.
    const char *g = "steer";
    craft_bone(b, g, C, low, dmul(down, -1.));
    D3 crown = dmad(low, down, 0.030);
    shell_rod(craft_on(b, g, PAINT), dmad(low, down, 0.018), dmad(low, down, 0.036), 0.0215, 16);
    bow_box(b, g, SECOND, dadd(crown, d3(-0.046, -0.014, -0.012)), dadd(crown, d3(0.046, 0.014, 0.010)), 0.007);
    Craft *k = craft_half(b);
    bow_pipe(k, g, PAINT, KEPT(mem, D3s, dadd(crown, d3(0.038, 0., 0.006)), dadd(dmad(crown, down, 0.10), d3(0.041, 0., 0.)), dadd(dmad(crown, down, 0.20), d3(0.045, 0., 0.)), d3(0.049, AXLE_F + 0.030, R + 0.06), d3(0.050, AXLE_F, R)), 0.0105, true);
    shell_rod(craft_on(k, g, METAL), d3(0.044, AXLE_F, R), d3(0.056, AXLE_F, R), 0.013, 12);
    shell_stud(craft_on(k, g, METAL), d3(0.056, AXLE_F, R), d3(1., 0., 0.), 0.0085, 6);
    // Bars swept back to the hands, grips, levers.
    D3 head = dmad(top, down, -0.075), bar = dadd(head, d3(0., -0.058, 0.026));
    D3s line = drawn_curve(mem, KEPT(mem, D3s, bar, dadd(bar, d3(0.055, -0.002, 0.)), dadd(bar, d3(0.150, -0.012, 0.055)), dadd(bar, d3(0.235, 0.045, 0.075)), dadd(bar, d3(0.285, 0.165, 0.070)), dadd(bar, d3(0.297, 0.215, 0.066))), craft_sides(b, 6, 1));
    shell_tube(craft_on(k, g, METAL), line, 0.0110, craft_sides(b, 14, 2));
    D3 grip0 = dadd(bar, d3(0.270, 0.112, 0.073)), grip1 = dadd(bar, d3(0.299, 0.226, 0.066)), gw = dunit(dsub(grip1, grip0));
    Stand gf = stand_along(grip0, gw, d3(0., 0., 1.));
    D2s turned = {0};
    PUSH(mem, turned, d2(0.011, -0.002));
    for (int i = 0; i < 9; i++) { PUSH(mem, turned, d2(0.0165, 0.003 + 0.0125 * i)); PUSH(mem, turned, d2(0.0152, 0.0095 + 0.0125 * i)); }
    PUSH(mem, turned, d2(0.0185, 0.114)); PUSH(mem, turned, d2(0.0170, 0.120)); PUSH(mem, turned, d2(0., 0.121));
    shell_turned(craft_on(k, g, RUBBER), gf, turned, craft_sides(b, 14, 2));
    D3 lever = dadd(bar, d3(0.246, 0.060, 0.076));
    shell_rod(craft_on(k, g, METAL), dadd(lever, d3(-0.006, -0.010, 0.)), dadd(lever, d3(0.006, 0.012, 0.)), 0.0165, 14);
    bow_pipe(k, g, METAL, KEPT(mem, D3s, dadd(lever, d3(0.004, -0.004, -0.014)), dadd(lever, d3(0.032, 0.010, -0.024)), dadd(lever, d3(0.052, 0.070, -0.030)), dadd(lever, d3(0.068, 0.130, -0.026))), 0.0052, true);
    bow_pipe(k, g, RUBBER, KEPT(mem, D3s, dadd(lever, d3(-0.004, -0.010, -0.008)), dadd(lever, d3(-0.070, -0.125, -0.010)), d3(0.090, bar.c[1] - 0.095, bar.c[2] - 0.060), d3(0.030, crown.c[1] - 0.075, crown.c[2] + 0.13), d3(0.012, crown.c[1] - 0.024, crown.c[2] + 0.024)), 0.0028, true);
    bow_both(b, k);
    shell_turned(craft_on(b, g, METAL), stand_along(dmad(top, down, -0.016), dmul(down, -1.), d3(1., 0., 0.)), THE(D2s, {{0.0125, 0.}}, {{0.0125, 0.052}}, {{0.0165, 0.056}}, {{0.0165, 0.068}}, {{0., 0.071}}), 14);
    shell_rod(craft_on(b, g, METAL), head, bar, 0.0122, 14);
    shell_rod(craft_on(b, g, METAL), dadd(bar, d3(-0.021, 0., 0.)), dadd(bar, d3(0.021, 0., 0.)), 0.0165, 16);
    FOR(double, s, -1., 1.) craft_point(b, s < 0. ? "hand_r" : "hand_l", g, d3(s * (bar.c[0] + 0.286), bar.c[1] + 0.170, bar.c[2] + 0.075), d3(0., 0., 0.));
    // A lamp before, a bell, a brake on the rim.
    D3 lamp = dadd(low, d3(0., -0.078, 0.060));
    Stand lf = stand_along(lamp, d3(0., -1., -0.10), d3(1., 0., 0.));
    shell_turned(craft_on(b, g, METAL), lf, THE(D2s, {{0., -0.038}}, {{0.012, -0.036}}, {{0.026, -0.022}}, {{0.034, 0.004}}, {{0.036, 0.018}}, {{0.031, 0.020}}, {{0.030, 0.014}}), 20);
    shell_turned(craft_on(b, g, LAMP), lf, THE(D2s, {{0.031, 0.013}}, {{0.018, 0.020}}, {{0., 0.022}}), 20);
    bow_pipe(b, g, METAL, KEPT(mem, D3s, dadd(lamp, d3(0., 0.020, -0.020)), dadd(lamp, d3(0., 0.030, -0.075)), dadd(crown, d3(0., -0.014, 0.))), 0.0045, true);
    Stand bell = stand_along(dadd(bar, d3(-0.115, -0.006, 0.046)), d3(0.15, 0.2, 1.), d3(1., 0., 0.));
    shell_turned(craft_on(b, g, BRASS), bell, THE(D2s, {{0.026, 0.010}}, {{0.0265, 0.014}}, {{0.022, 0.026}}, {{0.010, 0.033}}, {{0.003, 0.034}}, {{0.003, 0.037}}, {{0., 0.038}}), 20);
    shell_turned(craft_on(b, g, METAL), bell, THE(D2s, {{0., -0.018}}, {{0.009, -0.016}}, {{0.009, 0.}}, {{0.024, 0.005}}, {{0.024, 0.010}}, {{0., 0.011}}), 16);
    bow_box(b, g, TRIM, stand_of(bell, d3(-0.030, -0.004, 0.002)), stand_of(bell, d3(-0.018, 0.004, 0.010)), 0.002);
    FOR(double, s, -1., 1.) {
        D3 q = dadd(crown, d3(0., -0.024, -0.004));
        bow_pipe(b, g, METAL, KEPT(mem, D3s, dadd(q, d3(s * -0.012, 0., 0.026)), dadd(q, d3(s * 0.030, 0., 0.012)), dadd(q, d3(s * 0.034, 0., -0.030)), dadd(q, d3(s * 0.022, 0.004, -0.048))), 0.0042, true);
        bow_box(b, g, RUBBER, dadd(q, d3(s * 0.0185 - 0.0045, -0.018, -0.058)), dadd(q, d3(s * 0.0185 + 0.0045, 0.026, -0.044)), 0.002);
    }
    guard(b, g, d3(0., AXLE_F, R), 62., 188.);
    craft_bone(b, "wheel_front", g, d3(0., AXLE_F, R), d3(1., 0., 0.));
    wire_wheel(b, "wheel_front", d3(0., AXLE_F, R), 0.032, false);
    craft_bone(b, "wheel_rear", C, rear, d3(1., 0., 0.));
    wire_wheel(b, "wheel_rear", rear, 0.036, true);
    // Cranks with a toothed ring on the right, pedals that stay level.
    const char *q = "cranks";
    craft_bone(b, q, C, bb, d3(1., 0., 0.));
    shell_rod(craft_on(b, q, METAL), d3(-0.062, CRANK_Y, CRANK_Z), d3(0.062, CRANK_Y, CRANK_Z), 0.0090, 12);
    double cx = -0.0465;
    D2s teeth = {0};
    for (int i = 0; i < 46; i++) FOR(D2, e, {{0.12, 0.0030}}, {{0.38, 0.0030}}, {{0.62, -0.0035}}, {{0.88, -0.0035}}) { double a = TAU * (i + e.c[0]) / 46.; PUSH(mem, teeth, d2((TOOTH + e.c[1]) * cos(a), (TOOTH + e.c[1]) * sin(a))); }
    Outlines holes = {0};
    for (int i = 0; i < 5; i++) {
        double a = TAU * (i + 0.5) / 5.;
        D2s o = {0};
        for (int j = 0; j <= 6; j++) { double u = a + (j / 6. - 0.5) * 0.92; PUSH(mem, o, d2(0.082 * cos(u), 0.082 * sin(u))); }
        for (int j = 6; j >= 0; j--) { double u = a + (j / 6. - 0.5) * 0.62; PUSH(mem, o, d2(0.034 * cos(u), 0.034 * sin(u))); }
        PUSH(mem, holes, o);
    }
    shell_plate(craft_on(b, q, METAL), stand_axle(d3(cx, CRANK_Y, CRANK_Z)), teeth, holes, 0.0028, 0.0004);
    double a0 = 25. * PI / 180.;
    FOR(double, s, 1., -1.) {
        D3 out = d3(0., s * cos(a0), s * sin(a0)), base = d3(s * 0.058, CRANK_Y, CRANK_Z), end = dmad(d3(s * 0.066, CRANK_Y, CRANK_Z), out, CRANK);
        Stand cf = {base, d3(1., 0., 0.), dcross(out, d3(1., 0., 0.)), out};
        Rings arm = {0};
        FOR(D3, e, {{-0.016, 0.0080, 0.014}}, {{0.016, 0.0080, 0.015}}, {{0.060, 0.0062, 0.0115}}, {{0.140, 0.0060, 0.0100}}, {{0.165, 0.0070, 0.0125}}, {{0.182, 0.0060, 0.0100}}) {
            D3s o = {0};
            D2s box = drawn_boxed(mem, -e.c[1], -e.c[2], e.c[1], e.c[2], least(e.c[1], e.c[2]) * 0.5);
            EACH(D2, c, box) PUSH(mem, o, stand_of(cf, d3(c.c[0], c.c[1], e.c[0])));
            PUSH(mem, arm, o);
        }
        shell_loft(craft_on(b, q, METAL), arm, true, true, true);
        const char *p = s > 0. ? "pedal_l" : "pedal_r";
        craft_bone(b, p, q, end, d3(1., 0., 0.));
        shell_rod(craft_on(b, p, METAL), end, dadd(end, d3(s * 0.108, 0., 0.)), 0.0062, 12);
        FOR(double, e, -0.030, 0.030) { bow_box(b, p, RUBBER, d3(least(end.c[0] + s * 0.020, end.c[0] + s * 0.104), end.c[1] + e - 0.012, end.c[2] - 0.0125), d3(most(end.c[0] + s * 0.020, end.c[0] + s * 0.104), end.c[1] + e + 0.012, end.c[2] + 0.0125), 0.004); }
        FOR(double, e, 0.017, 0.106) bow_box(b, p, METAL, d3(least(end.c[0] + s * e, end.c[0] + s * (e + 0.003)), end.c[1] - 0.042, end.c[2] - 0.011), d3(most(end.c[0] + s * e, end.c[0] + s * (e + 0.003)), end.c[1] + 0.042, end.c[2] + 0.011), 0.001);
        FOR(double, e, -0.0435, 0.0425) bow_box(b, p, AMBER, d3(least(end.c[0] + s * 0.030, end.c[0] + s * 0.094), end.c[1] + e, end.c[2] - 0.007), d3(most(end.c[0] + s * 0.030, end.c[0] + s * 0.094), end.c[1] + e + 0.0012, end.c[2] + 0.007), 0.);
        craft_point(b, s > 0. ? "foot_l" : "foot_r", p, dadd(end, d3(s * 0.062, 0., 0.014)), d3(0., 0., 0.));
    }
    // The chain: links of two plates and a roller between, round both, and a guard over it.
    Bow way = bow_belt(mem, THE(D3s, {{CRANK_Y, CRANK_Z, TOOTH}}, {{AXLE_R, R, COG}}));
    size_t links = place(round(way.all / 0.0127 / 2.)) * 2;
    if (b->coarse > 1.6) links /= 2;
    for (size_t i = 0; i < links; i++) {
        D2 u = bow_at(&way, way.all * (double)i / (double)links), v = bow_at(&way, way.all * (double)(i + 1) / (double)links);
        D3 m = d3(cx, (u.c[0] + v.c[0]) / 2., (u.c[1] + v.c[1]) / 2.), w = dunit(d3(0., v.c[0] - u.c[0], v.c[1] - u.c[1]));
        double l = dlen(d3(0., v.c[0] - u.c[0], v.c[1] - u.c[1])) / 2. + 0.0030, wide = i % 2 ? 0.0044 : 0.0033;
        Stand f = {m, d3(1., 0., 0.), w, dcross(d3(1., 0., 0.), w)};
        FOR(double, s, -1., 1.) shell_block(craft_on(b, C, STEEL), f, d3(least(s * wide, s * (wide - 0.0010)), -l, -0.0040), d3(most(s * wide, s * (wide - 0.0010)), l, 0.0040), 0.);
        shell_rod(craft_on(b, C, STEEL), d3(cx - 0.0036, u.c[0], u.c[1]), d3(cx + 0.0036, u.c[0], u.c[1]), 0.0038, 6);
    }
    D3s over = {0};
    for (int i = 0; i <= 14; i++) { double a = mix(200., 82., i / 14.) * PI / 180.; PUSH(mem, over, d3(cx - 0.006, CRANK_Y + (TOOTH + 0.026) * cos(a), CRANK_Z + (TOOTH + 0.026) * sin(a))); }
    PUSH(mem, over, d3(cx - 0.006, AXLE_R - 0.03, R + COG + 0.026));
    shell_swept(craft_on(b, C, PAINT), over, THE(D2s, {{-0.022, -0.017}}, {{-0.020, -0.018}}, {{-0.017, -0.001}}, {{0.012, -0.001}}, {{0.012, 0.001}}, {{-0.019, 0.001}}), d3(0., 0., 1.), false);
    // A stand on the left.
    craft_bone(b, "stand", C, d3(0.040, CRANK_Y + 0.115, 0.290), d3(1., 0., 0.));
    shell_rod(craft_on(b, C, METAL), d3(-0.030, CRANK_Y + 0.115, 0.295), d3(0.050, CRANK_Y + 0.115, 0.290), 0.012, 12);
    bow_pipe(b, "stand", METAL, THE(D3s, {{0.045, CRANK_Y + 0.115, 0.290}}, {{0.075, CRANK_Y + 0.140, 0.20}}, {{0.135, CRANK_Y + 0.175, 0.030}}, {{0.165, CRANK_Y + 0.180, 0.012}}), 0.0065, true);
    shell_rod(craft_on(b, "stand", RUBBER), d3(0.130, CRANK_Y + 0.174, 0.036), d3(0.172, CRANK_Y + 0.182, 0.0095), 0.0095, 10);
}
