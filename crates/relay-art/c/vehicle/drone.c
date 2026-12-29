// A small drone with four propellers: arms that fold, an eye under its nose that keeps level, lamps on its feet.
#include "vehicle/fly.h"

static Stuff skin(size_t i, size_t j) { return i == 0 && j == 2 ? SECOND : i == 3 ? TRIM : PAINT; }

static void arm(Craft *half, const char *name, D3 at, D3 end, bool front) {
    Mem *mem = half->mem;
    const char *bone = craft_name(mem, "arm_%s_l", name), *prop = craft_name(mem, "propeller_%s_l", name);
    craft_bone(half, bone, "hull", at, d3(0., 0., 1.));
    D3 d = dsub(end, at);
    size_t n = craft_sides(half, 20, 4);
    // A hinge at the body, a flat bar that thins, a motor on its end.
    shell_turned(craft_on(half, bone, TRIM), stand_at(dadd(at, d3(0., 0., -0.016))), THE(D2s, {{0.0125, 0.}}, {{0.0145, 0.002}}, {{0.0145, 0.028}}, {{0.0125, 0.030}}), n);
    shell_stud(craft_on(half, bone, METAL), dadd(at, d3(0., 0., 0.014)), d3(0., 0., 1.), 0.0042, 6);
    Rings r = {0};
    D3 x = dunit(d), y = dunit(dcross(d3(0., 0., 1.), x));
    FOR(D4, q, {{0.0, 0.0115, 0.0105, 0.}}, {{0.15, 0.0125, 0.0105, 0.001}}, {{0.55, 0.0095, 0.0085, 0.002}}, {{0.88, 0.0085, 0.0080, 0.0}}, {{1.0, 0.0085, 0.0075, 0.}}) {
        D3s ring = {0};
        D2s o = drawn_boxed(mem, -q.c[1], -q.c[2], q.c[1], q.c[2], q.c[2] * 0.8);
        EACH(D2, p, o) PUSH(mem, ring, dadd(dmad(at, d, q.c[0]), dadd(dmul(y, p.c[0]), d3(0., 0., p.c[1] + q.c[3]))));
        PUSH(mem, r, ring);
    }
    shell_loft(craft_on(half, bone, PAINT), r, true, true, true);
    shell_block(craft_on(half, bone, SECOND), stand_along(dadd(dmad(at, d, 0.60), d3(0., 0., 0.0100)), d3(0., 0., 1.), x), d3(-0.018, -0.004, 0.), d3(0.018, 0.004, 0.0008), 0.0003);
    shell_turned(craft_on(half, bone, TRIM), stand_at(dadd(end, d3(0., 0., -0.013))), THE(D2s, {{0.0125, 0.}}, {{0.0140, 0.002}}, {{0.0140, 0.021}}, {{0.0130, 0.023}}), n);
    // The motor: a bell with slots over a ring of copper.
    shell_turned(craft_on(half, bone, AMBER), stand_at(dadd(end, d3(0., 0., 0.0095))), THE(D2s, {{0.0105, 0.}}, {{0.0105, 0.009}}), n);
    craft_bone(half, prop, bone, dadd(end, d3(0., 0., 0.026)), d3(0., 0., 1.));
    shell_turned(craft_on(half, prop, METAL), stand_at(dadd(end, d3(0., 0., 0.0135))), THE(D2s, {{0.0128, 0.}}, {{0.0130, 0.001}}, {{0.0130, 0.0100}}, {{0.0118, 0.0115}}, {{0.0040, 0.0122}}, {{0.0040, 0.0160}}, {{0., 0.0162}}), n);
    for (int i = 0; i < 9; i++) { double a = TAU * i / 9.; shell_block(craft_on(half, prop, TRIM), stand_turn(stand_at(dadd(end, d3(0., 0., 0.0252))), 2, degrees(a)), d3(0.0052, -0.0011, -0.0006), d3(0.0104, 0.0011, 0.0002), 0.); }
    // Two blades on pins, so that they fold.
    for (int i = 0; i < 2; i++) {
        Stand f = stand_turn(stand_at(dadd(end, d3(0., 0., 0.0290))), 2, 180. * i + (front ? 28. : 74.));
        shell_block(craft_on(half, prop, TRIM), f, d3(-0.0005, -0.0045, -0.0022), d3(0.0125, 0.0045, 0.0022), 0.001);
        shell_turned(craft_on(half, prop, METAL), stand_move(f, d3(0.0085, 0., 0.0018)), THE(D2s, {{0.0026, 0.}}, {{0.0024, 0.0014}}, {{0., 0.0015}}), 10);
        Rings blade = {0};
        size_t m = craft_sides(half, 14, 1);
        for (size_t j = 0; j <= m; j++) {
            double t = 1. - pow(1. - (double)j / (double)m, 1.35), e = sqrt(most(1. - power(within((t - 0.90) / 0.10, 0., 1.), 2) * 0.93, 0.)), w = mix(0.0050, 0.0118, ease(0., 0.28, t)) * mix(1., 0.62, ease(0.35, 1., t)) * e, h = mix(0.0016, 0.0006, t), a = radians(mix(22., 9., t)) * (front ? 1. : -1.);
            D3s ring = {0};
            FOR(D2, q, {{1., 0.}}, {{0.35, 1.}}, {{-0.45, 0.7}}, {{-1., 0.}}, {{-0.45, -0.5}}, {{0.35, -0.6}}) { double yy = q.c[0] * w, zz = q.c[1] * h; PUSH(mem, ring, stand_of(f, d3(0.0075 + 0.112 * t, yy * cos(a) - zz * sin(a), yy * sin(a) + zz * cos(a)))); }
            PUSH(mem, blade, ring);
        }
        // Its last tenth is bright.
        Rings tip = PART(blade, blade.n - 4, blade.n), rest = PART(blade, 0, blade.n - 3);
        shell_loft(craft_on(half, prop, TRIM), rest, true, true, true);
        shell_loft(craft_on(half, prop, AMBER), tip, true, false, true);
    }
    // A foot under it with a lamp.
    double down = front ? 0.052 : 0.030;
    D3 foot = dadd(end, d3(0., front ? -0.004 : 0.004, -0.013 - down));
    fly_strut(half, bone, dadd(end, d3(0., 0., -0.010)), foot, 0.0155, 0.0090, d3(0., 1., 0.), PAINT);
    shell_turned(craft_on(half, bone, RUBBER), stand_at(dadd(foot, d3(0., 0., -0.003))), THE(D2s, {{0.0085, 0.}}, {{0.0102, 0.0015}}, {{0.0098, 0.0075}}, {{0.0060, 0.0088}}), 12);
    fly_lamp(half, bone, dadd(end, d3(0., front ? -0.0140 : 0.0140, -0.004)), d3(0., front ? -1. : 1., 0.), 0.0032, front ? RED : GLOW);
}

void drone_whole(Craft *whole_) {
    Craft *b = craft_half(whole_);
    Mem *mem = b->mem;
    const char *c = "hull";
    craft_bone(b, c, "root", d3(0., 0., 0.), d3(0., 0., 1.));
    FlyBody k = fly_body(mem, THE(FlyRows, {-0.112, 0.006, 0.010, 0.000, 2., 2., 0.5}, {-0.109, 0.026, 0.019, -0.010, 2.6, 2.4, 0.5}, {-0.098, 0.037, 0.026, -0.020, 3., 2.6, 0.5}, {-0.072, 0.042, 0.033, -0.026, 3.2, 3., 0.48}, {-0.030, 0.044, 0.038, -0.030, 3.2, 3.2, 0.46}, {0.020, 0.043, 0.039, -0.031, 3.2, 3.2, 0.46},
        {0.066, 0.039, 0.035, -0.029, 3.2, 3.2, 0.46}, {0.094, 0.033, 0.028, -0.024, 3., 3., 0.48}, {0.106, 0.022, 0.019, -0.015, 2.6, 2.6, 0.5}, {0.109, 0.004, 0.008, -0.004, 2., 2., 0.5}));
    double h = k.half;
    Surf s = fly_on(&k);
    fly_skin(b, c, &k, (FlyPlates){.u = THE(Reals, 0.27, 0.48, 0.72), .v = fly_lines(mem, &k, THE(Reals, -0.1105, -0.080, -0.028, 0.030, 0.074, 0.1075)), .of = FLY_CHOSEN(skin), .step = 0.010, .gap = 0.0004, .deep = 0.0012, .shut = true, .seed = 2}, 0.0012, 0.);
    fly_wall(b, c, &k, -0.1088, -0.0004, 0.002, (D2s){0}, TRIM);
    fly_wall(b, c, &k, 0.1068, -0.0004, -0.002, (D2s){0}, TRIM);
    Craft *half = craft_half(b);
    arm(half, "front", d3(0.040, -0.062, 0.006), d3(0.128, -0.118, 0.012), true);
    arm(half, "rear", d3(0.040, 0.060, -0.004), d3(0.132, 0.106, 0.004), false);
    // Eyes that see what is in its way, slots for air, a catch.
    { Stand f = stand_along(d3(0.0115, -0.1085, 0.0045), d3(0.12, -1., 0.05), d3(1., 0., 0.));
      shell_turned(craft_on(half, c, METAL), f, THE(D2s, {{0.0062, -0.004}}, {{0.0062, 0.0020}}, {{0.0056, 0.0028}}, {{0.0048, 0.0022}}, {{0.0046, 0.0004}}), 20);
      shell_turned(craft_on(half, c, GLASS), f, THE(D2s, {{0.0047, 0.0009}}, {{0.0034, 0.0021}}, {{0., 0.0026}}), 18); }
    for (size_t i = 0; i < 6; i++) { D2 q = d2(0.375 * h, fly_along(&k, 0.036 + 0.0062 * (double)i)); D3 p = surf_at(s, q), w = surf_way(s, q); shell_block(craft_on(half, c, TRIM), stand_along(p, w, d3(0., 1., 0.)), d3(-0.0014, -0.0075, -0.001), d3(0.0014, 0.0075, 0.0005), 0.0002); }
    for (size_t i = 0; i < 4; i++) { D2 q = d2(0.60 * h, fly_along(&k, -0.020 + 0.0070 * (double)i)); D3 p = surf_at(s, q), w = surf_way(s, q); shell_block(craft_on(half, c, STEEL), stand_along(p, w, d3(0., 1., 0.)), d3(-0.0018, -0.0060, -0.001), d3(0.0018, 0.0060, 0.0005), 0.0002); }
    craft_pair(b, half);
    { D3 p = surf_at(s, d2(0., fly_along(&k, 0.054))); shell_turned(craft_on(b, c, TRIM), stand_at(dadd(p, d3(0., 0., -0.001))), THE(D2s, {{0.0068, 0.}}, {{0.0066, 0.0017}}, {{0., 0.0019}}), 18);
      for (int i = 0; i < 4; i++) shell_block(craft_on(b, c, GLOW), stand_turn(stand_at(dadd(p, d3(0., 0., 0.0004))), 2, 90. * i + 45.), d3(0.0088, -0.0012, 0.), d3(0.0106, 0.0012, 0.0006), 0.0002); }
    shell_block(craft_on(b, c, TRIM), stand_at(d3(0., 0.1078, 0.004)), d3(-0.013, -0.004, -0.0045), d3(0.013, 0.0012, 0.0045), 0.001);
    for (int i = 0; i < 4; i++) shell_block(craft_on(b, c, i < 3 ? GLOW : TRIM), stand_at(d3(-0.0075 + 0.005 * i, 0.1090, 0.004)), d3(-0.0014, -0.0005, -0.0012), d3(0.0014, 0.0006, 0.0012), 0.0003);
    // ---- the eye: it hangs on four soft balls, turns, leans and rolls
    D3 at = d3(0., -0.084, -0.0225);
    FOR(double, x, -0.013, 0.013) FOR(double, y, -0.010, 0.010) shell_turned(craft_on(b, c, RUBBER), stand_at(dadd(at, d3(x, y, -0.0075))), THE(D2s, {{0.0020, 0.}}, {{0.0032, 0.0018}}, {{0.0032, 0.0038}}, {{0.0020, 0.0075}}), 10);
    shell_block(craft_on(b, c, TRIM), stand_at(dadd(at, d3(0., 0., -0.0092))), d3(-0.0185, -0.0145, 0.), d3(0.0185, 0.0145, 0.0022), 0.0008);
    D3 yaw = dadd(at, d3(0., 0., -0.0092)), pitch = dadd(at, d3(0., -0.004, -0.0325));
    craft_bone(b, "gimbal", c, yaw, d3(0., 0., 1.));
    craft_bone(b, "camera", "gimbal", pitch, d3(1., 0., 0.));
    shell_turned(craft_on(b, "gimbal", METAL), stand_at(dadd(yaw, d3(0., 0., -0.0060))), THE(D2s, {{0.0082, 0.}}, {{0.0090, 0.001}}, {{0.0090, 0.0062}}), 18);
    shell_swept(craft_on(b, "gimbal", METAL), drawn_curve(mem, THE(D3s, dadd(yaw, d3(0., 0.002, -0.0045)), dadd(yaw, d3(0.014, 0.001, -0.0060)), dadd(yaw, d3(0.0200, -0.002, -0.0120)), dadd(pitch, d3(0.0205, 0., 0.002))), 5), drawn_boxed(mem, -0.0024, -0.0052, 0.0024, 0.0052, 0.0012), d3(0., 1., 0.), false);
    shell_turned(craft_on(b, "gimbal", METAL), stand_along(dadd(pitch, d3(0.0150, 0., 0.)), d3(1., 0., 0.), d3(0., 1., 0.)), THE(D2s, {{0.0078, 0.}}, {{0.0084, 0.0010}}, {{0.0084, 0.0068}}, {{0.0074, 0.0078}}, {{0., 0.0080}}), 18);
    shell_block(craft_on(b, "camera", TRIM), stand_at(pitch), d3(-0.0150, -0.0125, -0.0118), d3(0.0148, 0.0120, 0.0118), 0.0030);
    Stand eye = stand_along(dadd(pitch, d3(-0.0015, -0.0120, 0.)), d3(0., -1., 0.), d3(1., 0., 0.));
    shell_turned(craft_on(b, "camera", METAL), eye, THE(D2s, {{0.0100, -0.001}}, {{0.0100, 0.0052}}, {{0.0092, 0.0062}}, {{0.0080, 0.0058}}, {{0.0076, 0.0030}}), 24);
    shell_turned(craft_on(b, "camera", TRIM), eye, THE(D2s, {{0.0076, 0.0028}}, {{0.0050, 0.0020}}, {{0., 0.0018}}), 20);
    shell_turned(craft_on(b, "camera", GLASS), eye, THE(D2s, {{0.0079, 0.0046}}, {{0.0050, 0.0062}}, {{0., 0.0070}}), 20);
    craft_point(b, "lens", "camera", dadd(eye.o, d3(0., -0.008, 0.)), d3(0., 0., 0.));
    fly_down(whole_, b, stand_at(d3(0., 0., 0.0560)));
    fly_sewn(whole_);
}
