// Lighter than air: an airship with ribs under its skin and a cabin below, a balloon with a basket.
#include "vehicle/fly.h"

// ---- the airship
static Stuff car_skin(size_t i, size_t j) { (void)j; return i == 0 ? SECOND : i == 3 ? SECOND : PAINT; }
static Stuff pod_skin(size_t i, size_t j) { (void)i; return j == 0 || j == 3 ? METAL : SECOND; }

/// An engine in its own case on struts, which turns to push up or on; the propeller behind it.
static void pod(Craft *half, const char *c, const char *name, D3 at, D3 in) {
    Mem *mem = half->mem;
    const char *bone = craft_name(mem, "pod_%s_l", name), *prop = craft_name(mem, "propeller_%s_l", name);
    craft_bone(half, bone, c, at, d3(1., 0., 0.));
    Craft *t = craft_half(half);
    FlyBody n = fly_body(mem, THE(FlyRows, {-1.55, 0.05, 0.05, -0.05, 2., 2., 0.5}, {-1.45, 0.26, 0.26, -0.28, 2., 2., 0.5}, {-1.0, 0.44, 0.46, -0.50, 2.2, 2.4, 0.5}, {-0.2, 0.50, 0.52, -0.56, 2.3, 2.6, 0.5}, {0.6, 0.44, 0.46, -0.46, 2.2, 2.3, 0.5}, {1.25, 0.28, 0.28, -0.28, 2., 2., 0.5}, {1.4, 0.22, 0.22, -0.22, 2., 2., 0.5}));
    fly_skin(t, bone, &n, (FlyPlates){.u = THE(Reals, 0.2, 0.5, 0.8), .v = fly_lines(mem, &n, THE(Reals, -1.5, -0.95, -0.2, 0.55, 1.36)), .of = FLY_CHOSEN(pod_skin), .step = 0.17, .gap = 0.004, .deep = 0.012, .shut = true, .seed = 3}, 0.016, 0.);
    for (size_t i = 0; i < 6; i++) FOR(double, side, 1., -1.) {
        D2 q = fly_side(&n, -0.72 + 0.17 * (double)i, 0.14);
        D3 p = surf_at(fly_on(&n), side > 0. ? q : d2(-q.c[0], q.c[1]));
        shell_tube(craft_on(t, bone, STEEL), drawn_curve(mem, THE(D3s, p, dadd(p, d3(side * 0.05, 0., 0.02)), dadd(p, d3(side * 0.07, 0.07, 0.05))), 3), 0.026, 8);
    }
    shell_hoop(craft_on(t, bone, TRIM), stand_along(d3(0., -1.50, 0.), d3(0., -1., 0.), d3(1., 0., 0.)), THE(D2s, {{0.20, 0.}}, {{0.20, 0.06}}, {{0.17, 0.07}}, {{0.15, 0.02}}), 20);
    fly_put(half, t, stand_at(at));
    fly_propeller(half, prop, bone, stand_along(dadd(at, d3(0., 1.50, 0.)), d3(0., -1., 0.), d3(1., 0., 0.)), 1.35, 4, FLY_WOOD, d2(0.22, 0.38), METAL);
    // Its axle in a bearing at the end of two pairs of struts.
    shell_rod(craft_on(half, c, STEEL), dadd(at, d3(-0.78, 0., 0.)), dadd(at, d3(-0.42, 0., 0.)), 0.07, 12);
    D3 e = dadd(at, d3(-0.66, 0., 0.));
    FOR(D2, q, {{-0.9, 0.55}}, {{0.9, 0.55}}, {{-0.9, -0.75}}, {{0.9, -0.75}}) fly_strut(half, c, e, dadd(in, d3(0.10 * q.c[1] - 0.15, q.c[0], q.c[1])), 0.10, 0.045, d3(0., 1., 0.), METAL);
}

/// Its outline, about its middle: nose to tail.
static FlyBody envelope_of(Mem *mem) {
    double long_ = 19., wide = 4.5;
    FlyRows rows = {0};
    FOR(D2, q, {{-1., 0.02}}, {{-0.985, 0.17}}, {{-0.94, 0.37}}, {{-0.85, 0.61}}, {{-0.70, 0.83}}, {{-0.50, 0.965}}, {{-0.25, 1.}}, {{0., 0.99}}, {{0.25, 0.93}}, {{0.48, 0.80}}, {{0.68, 0.60}}, {{0.84, 0.37}}, {{0.94, 0.18}}, {{0.985, 0.07}}, {{1., 0.02}})
        PUSH(mem, rows, ((FlyRow){q.c[0] * long_, q.c[1] * wide, q.c[1] * wide, -q.c[1] * wide, 2., 2., 0.5}));
    return fly_body(mem, rows);
}
/// How high its middle is as it stands.
#define MIDDLE 7.59
void lighter_ribs(Craft *whole_) {
    Craft *b = craft_half(whole_);
    FlyBody k = envelope_of(b->mem);
    Surf s = fly_on(&k);
    double h = k.half;
    for (int i = -7; i <= 7; i++) {
        D3s ring = {0};
        double v = fly_along(&k, 2.4 * i);
        for (size_t j = 0; j < 24; j++) { D2 q = d2(2. * h * (double)j / 24., v); PUSH(b->mem, ring, dmad(surf_at(s, q), surf_way(s, q), -0.24)); }
        shell_swept(craft_on(b, "hull", METAL), ring, drawn_boxed(b->mem, -0.04, -0.07, 0.04, 0.07, 0.), d3(0., 1., 0.), true);
    }
    for (size_t j = 0; j < 24; j++) {
        D3s line = {0};
        for (int i = 0; i <= 20; i++) { D2 q = d2(2. * h * (double)j / 24., fly_along(&k, mix(-17.6, 17.6, i / 20.))); PUSH(b->mem, line, dmad(surf_at(s, q), surf_way(s, q), -0.14)); }
        shell_tube(craft_on(b, "hull", METAL), line, 0.035, 5);
    }
    craft_put(whole_, b, stand_at(d3(0., 0., MIDDLE)), d3(1., 1., 1.));
}

void lighter_airship(Craft *whole_) {
    Craft *b = craft_half(whole_);
    Mem *mem = b->mem;
    const char *c = "hull";
    craft_bone(b, c, "root", d3(0., 0., 0.), d3(0., 0., 1.));
    // ---- the hull: laths and rings under cloth
    FlyBody k = envelope_of(mem);
    double h = k.half;
    FlyStrung cloth = {&k, 24., 2.4, 0.075};
    Surf s = {fly_strung, &cloth};
    // The cloth in lengths: a metal cap, then one colour with a band of the other along its side.
    double v0 = fly_along(&k, -18.2), v1 = fly_along(&k, 18.6), per = b->coarse > 1.5 ? 2. : 4.;
    static const double LINES[] = {-1., -7. / 12., -5. / 12., 5. / 12., 7. / 12., 1.};
    for (size_t i = 0; i + 1 < 6; i++) fly_cloth(b, c, s, d2(SPOT(LINES, i) * h, v0), d2(SPOT(LINES, i + 1) * h, v1), place(round((SPOT(LINES, i + 1) - SPOT(LINES, i)) * 12. * per)), b->coarse > 1.5 ? 32 : 64, i % 2 ? SECOND : PAINT);
    fly_cloth(b, c, fly_on(&k), d2(-h, 0.002), d2(h, v0 + 0.25), 36, 8, METAL);
    fly_cloth(b, c, fly_on(&k), d2(-h, v1 - 0.06), d2(h, wrap_high(&k.w) - 0.002), 24, 3, METAL);
    shell_turned(craft_on(b, c, STEEL), stand_along(d3(0., -18.95, 0.), d3(0., -1., 0.), d3(1., 0., 0.)), THE(D2s, {{0.34, -0.1}}, {{0.32, 0.03}}, {{0.12, 0.10}}, {{0.10, 0.36}}, {{0.17, 0.40}}, {{0.17, 0.52}}, {{0.07, 0.60}}, {{0., 0.61}}), 18);
    shell_turned(craft_on(b, c, METAL), stand_along(d3(0., 18.9, 0.), d3(0., 1., 0.), d3(1., 0., 0.)), THE(D2s, {{0.12, 0.}}, {{0.11, 0.10}}, {{0.04, 0.16}}, {{0., 0.17}}), 14);
    // Its number, as tall as a man and more, sewn on.
    FOR(double, side, 1., -1.) {
        FlyMarks m = fly_number(mem, (FlyMarks){0}, d2(0.285 * h, fly_along(&k, -8.6)), 2.1, "57", side > 0., SECOND);
        EACH(FlyMark, x, m) shell_panel(craft_on(b, c, SECOND), s, x.o, (Outlines){0}, (Lay){.step = craft_step(b, 0.22), .out = 0.022});
    }
    // Rings it hangs from, ropes along it.
    Craft *half = craft_half(b);
    FOR(double, u, 0.80, 0.90) {
        D3s line = {0};
        for (size_t i = 0; i <= 28; i++) { D2 q = d2(u * h, fly_along(&k, mix(-13., 9., (double)i / 28.))); double hang = 0.10 * pow(fabs(sin(PI * (double)i / 4.)), 0.8); PUSH(mem, line, dadd(dmad(surf_at(s, q), surf_way(s, q), 0.06), d3(0., 0., -hang))); }
        shell_tube(craft_on(half, c, ROPE), line, 0.022, 6);
    }
    // ---- four fins with edges that move
    FOR(double, up, 1., 0.) {
        FlyCuts cuts = {0};
        FOR(D3, q, {{1.0, 10.4, 17.4}}, {{3.1, 11.3, 17.7}}, {{5.0, 13.1, 17.6}}, {{5.7, 14.2, 17.2}}) PUSH(mem, cuts, ((FlyCut){up > 0. ? d3(0., q.c[1], q.c[0]) : d3(q.c[0], q.c[1], 0.), up > 0. ? d3(0., q.c[2], q.c[0]) : d3(q.c[0], q.c[2], 0.), 0.055, 0.}));
        FlyWing w = fly_wing(mem, cuts);
        w.sag = 0.022; w.rib = 0.62;
        double l = fly_wing_long(&w);
        FlyHow how = {.u = THE(Reals, 0., 3.4, l), .v = THE(Reals, 0.05, 0.70), .of = FLY_CHOSEN(fly_paint), .flaps = {0}, .nose = METAL, .trail = PAINT, .tip = PAINT, .round = 0.45, .step = 0.5, .cloth = true};
        how.flaps = up > 0. ? KEPT(mem, FlyFlaps, {"rudder", 2.3, l - 0.25, SECOND}) : KEPT(mem, FlyFlaps, {"elevator_l", 2.3, l - 0.25, SECOND});
        if (up > 0.) {
            fly_wing_draw(b, c, &w, &how);
            FlyCuts low = {0};
            EACH(FlyCut, x, cuts) PUSH(mem, low, ((FlyCut){d3(0., x.lead.c[1], -x.lead.c[2]), d3(0., x.trail.c[1], -x.trail.c[2]), x.thick, 0.}));
            FlyWing d = fly_wing(mem, low);
            d.sag = w.sag; d.rib = w.rib;
            how.flaps = KEPT(mem, FlyFlaps, {"rudder_low", 2.3, l - 0.25, SECOND});
            fly_wing_draw(b, c, &d, &how);
        } else fly_wing_draw(half, c, &w, &how);
        FOR(double, side, 1., -1.) if (up > 0. || side > 0.) fly_wire(up > 0. ? b : half, c, fly_wing_at(&w, 3.4, 0.35, side), up > 0. ? d3(side * 3.3, 13.2, 0.2) : d3(0.2, 13.2, side * 3.3), 0.012);
    }
    // ---- the cabin: windows all round, a door, boards for a floor
    double zc = -5.62;
    Craft *car = craft_half(b);
    FlyBody g = fly_body(mem, THE(FlyRows, {-9.6, 0.05, 0.12, -0.10, 2., 2., 0.5}, {-9.5, 0.45, 0.55, -0.45, 2.2, 2.2, 0.5}, {-9.1, 0.90, 0.95, -0.85, 2.6, 2.4, 0.5}, {-8.3, 1.16, 1.12, -1.08, 3.2, 2.8, 0.5}, {-7., 1.24, 1.16, -1.14, 3.6, 3., 0.5}, {-4., 1.24, 1.16, -1.14, 3.6, 3., 0.5}, {-1.4, 1.20, 1.16, -1.10, 3.4, 3., 0.5},
        {0.2, 0.98, 1.10, -0.84, 3., 2.6, 0.5}, {1.4, 0.55, 0.95, -0.35, 2.4, 2.2, 0.5}, {2.0, 0.10, 0.75, 0.25, 2., 2., 0.5}));
    double gh = g.half;
    Surf gs = fly_on(&g);
    Outlines panes = {0}, all = {0};
    PUSH(mem, panes, drawn_boxed(mem, 0.21 * gh, fly_along(&g, -9.30), 0.455 * gh, fly_along(&g, -8.72), 0.08));
    FOR(double, y, -8.55, -7.62, -6.69, -4.62, -3.69, -2.76, -1.83) PUSH(mem, panes, drawn_boxed(mem, 0.30 * gh, fly_along(&g, y), 0.475 * gh, fly_along(&g, y + 0.80), 0.09));
    PUSH(mem, panes, drawn_boxed(mem, 0.015 * gh, fly_along(&g, -9.36), 0.185 * gh, fly_along(&g, -8.86), 0.08));
    D2s door = drawn_boxed(mem, 0.275 * gh, fly_along(&g, -5.72), 0.735 * gh, fly_along(&g, -4.82), 0.12);
    APPEND(mem, all, panes);
    PUSH(mem, all, door);
    fly_skin(car, c, &g, (FlyPlates){.u = THE(Reals, 0.265, 0.60, 0.80), .v = fly_lines(mem, &g, THE(Reals, -9.48, 1.0, 1.9)), .of = FLY_CHOSEN(fly_paint), .step = 0.3}, 0., 0.);
    EACH(PartAt, p, car->parts) p->s = (Shell){.mem = mem};
    fly_skin(car, c, &g, (FlyPlates){.u = THE(Reals, 0.25, 0.755), .v = fly_lines(mem, &g, THE(Reals, -9.59, -8.65, -5.80, -4.70, -0.96, 0.4, 1.9)), .of = FLY_CHOSEN(car_skin), .holes = {0}, .step = 0.24}, 0., 0.);
    EACH(PartAt, p, car->parts) p->s = (Shell){.mem = mem};
    fly_skin(car, c, &g, (FlyPlates){.u = THE(Reals, 0.20, 0.755), .v = fly_lines(mem, &g, THE(Reals, -9.59, -0.93, 0.4, 1.985)), .of = FLY_CHOSEN(car_skin), .holes = all, .step = 0.24, .gap = 0.004, .deep = 0.016, .shut = true, .seed = 3}, 0.026, 0.04);
    EACH(D2s, o, panes) fly_glaze(car, c, &g, o, 0.026, true);
    Craft *side_ = craft_half(b);
    D3 a = surf_at(gs, d2(0.30 * gh, fly_along(&g, -5.72))), e = surf_at(gs, d2(0.70 * gh, fly_along(&g, -5.72)));
    fly_lid(side_, "door_l", c, gs, car_drawn_in(mem, gs, door, 0.002), THE(Outlines, drawn_boxed(mem, 0.315 * gh, fly_along(&g, -5.60), 0.475 * gh, fly_along(&g, -4.94), 0.08)), a, e, 0., SECOND, false);
    D3 hand = surf_at(gs, d2(0.53 * gh, fly_along(&g, -4.92)));
    shell_rod(craft_on(side_, "door_l", METAL), dadd(hand, d3(0.03, 0.02, 0.)), dadd(hand, d3(0.03, -0.10, 0.)), 0.010, 8);
    shell_rod(craft_on(side_, "door_l", METAL), dadd(hand, d3(-0.02, 0.01, 0.)), dadd(hand, d3(0.035, 0.01, 0.)), 0.010, 8);
    // A belt of brass, steps, a rail to hold.
    FOR(double, u, 0.265, 0.52, 0.745) {
        D3s l = {0};
        for (size_t i = 0; i <= 30; i++) { D2 q = d2(u * gh, fly_along(&g, mix(-9.2, 0.9, (double)i / 30.))); PUSH(mem, l, dmad(surf_at(gs, q), surf_way(gs, q), 0.004)); }
        if (u != 0.52) shell_tube(craft_on(side_, c, METAL), l, 0.020, 6);
    }
    shell_block(craft_on(side_, c, TRIM), HERE, d3(0.72, -5.68, -1.36), d3(1.42, -4.86, -1.32), 0.012);
    FOR(double, y, -5.6, -4.94) fly_strut(side_, c, d3(0.72, y, -1.02), d3(1.38, y, -1.34), 0.05, 0.025, d3(0., 1., 0.), METAL);
    // Seats along the walls with a table, before them the pilot's.
    FOR(double, y, -4.1, -2.5) {
        shell_block(craft_on(side_, c, SEAT), HERE, d3(0.60, y - 0.55, -0.50), d3(1.10, y + 0.55, -0.36), 0.05);
        shell_block(craft_on(side_, c, SEAT), stand_turn(stand_at(d3(1.10, y, -0.36)), 1, 6.), d3(-0.09, -0.55, 0.), d3(0.02, 0.55, 0.42), 0.04);
        shell_block(craft_on(side_, c, WOOD), HERE, d3(0.56, y - 0.53, -0.88), d3(0.90, y + 0.53, -0.49), 0.02);
    }
    Stand seat = stand_at(d3(0.52, -7.35, -0.24));
    gear_seat(side_, c, seat, 0.62, false);
    shell_turned(craft_on(side_, c, METAL), stand_at(d3(0.52, -7.33, -0.88)), THE(D2s, {{0.20, 0.}}, {{0.18, 0.03}}, {{0.05, 0.06}}, {{0.05, 0.52}}), 16);
    craft_pair(car, side_);
    fly_floor(car, c, &g, -8.5, -0.3, -0.87, 0.07, 0.05, DECK);
    fly_board(car, c, fly_to_pilot(d3(0., -8.72, 0.02), 16.), 0.55, 0.24, false);
    shell_block(craft_on(car, c, WOOD), HERE, d3(-0.44, -8.78, -0.74), d3(0.44, -8.62, -0.12), 0.02);
    Stand helm = stand_along(d3(0., -8.42, 0.02), d3(0., 0.92, 0.38), d3(1., 0., 0.));
    craft_bone(car, "steering", c, helm.o, helm.z);
    shell_rod(craft_on(car, c, METAL), stand_of(helm, d3(0., 0., -0.26)), stand_of(helm, d3(0., 0., -0.02)), 0.025, 10);
    gear_steering(car, "steering", helm, 0.24);
    fly_throttle(car, "throttle", c, d3(0.40, -8.35, -0.10));
    shell_block(craft_on(car, c, CABIN), HERE, d3(0.34, -8.46, -0.88), d3(0.46, -8.24, -0.18), 0.02);
    // What it hangs by, a wheel it lands on, lamps.
    FOR(double, y, -8.3, -5.6, -2.9, -0.2) FOR(double, x, -0.62, 0.62) fly_strut(car, c, d3(x, y, 0.98), d3(x * 1.35, y, 1.62), 0.13, 0.05, d3(0., 1., 0.), METAL);
    FlyLeg leg = {.top = d3(0., -4.2, -0.98), .axle = d3(0., -4.0, -1.66), .about = d3(1., 0., 0.), .r = 0.055, .w = {.r = 0.31, .wide = 0.20, .rim = 0.16, .tread = TREAD_ROAD, .kind = RIM_CAST, .painted = true, .of = METAL}, .fork = true, .of = METAL};
    fly_leg(car, "belly", c, &leg);
    fly_headlamp(car, c, stand_along(d3(0., -9.25, -0.78), d3(0., -0.9, -0.45), d3(1., 0., 0.)), 0.13);
    craft_point(car, "pilot", c, d3(0.52, -7.35, -0.14), d3(0., 0., 0.));
    craft_point(car, "ladder", c, d3(1.4, -5.27, -1.34), d3(0., 0., 90.));
    fly_put(b, car, stand_at(d3(0., 0., zc)));
    // ---- engines
    pod(half, c, "front", d3(5.35, -5.2, -2.55), d3(3.62, -5.2, -2.60));
    pod(half, c, "rear", d3(4.95, 5.4, -2.45), d3(3.20, 5.4, -2.30));
    craft_pair(b, half);
    FOR(double, x, -1., 1.) fly_wire(b, c, d3(0.2 * x, -18.9, -0.25), d3(1.5 * x, -18.2, -5.9), 0.016);
    fly_lamp(b, c, d3(0., 0., 4.46), d3(0., 0., 1.), 0.09, RED);
    craft_point(b, "mooring", c, d3(0., -19.55, 0.), d3(0., 0., 0.));
    fly_down(whole_, b, stand_at(d3(0., 0., 5.62 + 1.97)));
    fly_sewn(whole_);
}

// ---- the balloon
typedef struct { D2s shape; double gores, puff; } Skin;
/// Places are shares round it and from its mouth to its crown.
static D3 envelope(const void *of, D2 q) {
    const Skin *me = of;
    double a = TAU * q.c[0], x = fabs(sin(PI * me->gores * q.c[0]));
    size_t n = me->shape.n;
    // The outline is told by angle from its foot, so that it is as round as it should be.
    double at = within(q.c[1], 0., 1.) * (double)(n - 1);
    size_t i = place(floor(at)); if (i > n - 2) i = n - 2;
    double t = at - (double)i;
    D2 p0 = AT(me->shape, i ? i - 1 : 0), p1 = AT(me->shape, i), p2 = AT(me->shape, i + 1), p3 = AT(me->shape, i + 2 < n ? i + 2 : n - 1), p;
    for (int k = 0; k < 2; k++) p.c[k] = p1.c[k] + 0.5 * t * (p2.c[k] - p0.c[k] + t * (2. * p0.c[k] - 5. * p1.c[k] + 4. * p2.c[k] - p3.c[k] + t * (3. * (p1.c[k] - p2.c[k]) + p3.c[k] - p0.c[k])));
    // Each gore stands out between its tapes, and between the seams across it a little too.
    double k = 1. + me->puff * (pow(x, 0.75) - 0.35) * ease(0., 0.12, q.c[1]);
    return d3(p.c[0] * k * cos(a), p.c[0] * k * sin(a), p.c[1]);
}
static Stuff gore_of(size_t i, size_t j, size_t rows) {
    // Steps that climb round it, the crown and the foot of one colour.
    if (j < 2 || j + 2 >= rows) return SECOND;
    size_t k = (i % 8 < 4 ? i % 4 : 3 - i % 4) + j;
    return k % 6 < 3 ? PAINT : k % 6 < 5 ? SECOND : SAIL;
}

/// Half its frame's width and length, how high it hangs.
#define FRAME_W 0.78
#define FRAME_L 0.58
#define FRAME_Z 2.95
static Skin skin_of(Mem *mem) {
    return (Skin){KEPT(mem, D2s, {{1.45, 5.3}}, {{2.45, 6.75}}, {{3.55, 8.3}}, {{4.75, 9.95}}, {{5.95, 11.75}}, {{6.95, 13.7}}, {{7.55, 15.7}}, {{7.62, 17.7}}, {{7.10, 19.55}}, {{5.95, 21.1}}, {{4.25, 22.25}}, {{2.20, 22.90}}, {{0.55, 23.08}}), 24., 0.055};
}
/// Where one of its 24 tapes lies, from the mouth to the crown.
D3s lighter_seam(Mem *mem, size_t i) {
    Skin skin = skin_of(mem);
    D3s l = {0};
    for (size_t j = 0; j <= 30; j++) { D3 p = envelope(&skin, d2((double)i / 24., (double)j / 30.)); PUSH(mem, l, dmad(p, dunit(d3(p.c[0], p.c[1], (p.c[2] - 15.) * 0.6)), 0.004)); }
    return l;
}
/// A place on the rim of its mouth.
D3 lighter_foot(double round) { return d3(1.45 * cos(TAU * round), 1.45 * sin(TAU * round), 5.3); }
/// One of the 24 wires from the frame with the burners to the mouth, six from each corner.
D3s lighter_wire(Mem *mem, size_t i) {
    double x = i / 6 % 2 ? 1. : -1., y = i / 12 ? 1. : -1., a = floor(atan2(y, x) / TAU * 24. - 2.5 + (double)(i % 6) + 0.5) / 24.;
    Skin skin = skin_of(mem);
    D3 head = d3(x * FRAME_W * 0.70, y * FRAME_L * 0.70, FRAME_Z + 0.03), to = envelope(&skin, d2(a, 0.004));
    D3s l = {0};
    for (int j = 0; j <= 8; j++) PUSH(mem, l, dlerp(head, to, (double)j / 8.));
    return l;
}

void lighter_balloon(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "hull", *top = "envelope";
    craft_bone(b, c, "root", d3(0., 0., 1.2), d3(0., 0., 1.));
    craft_bone(b, top, c, d3(0., 0., 2.95), d3(1., 0., 0.));
    // ---- the envelope
    Skin skin = skin_of(mem);
    Surf s = {envelope, &skin};
    size_t gores = 24, rows = 24, nu = b->coarse > 1.5 ? 3 : 6;
    for (size_t j = 0; j < rows; j++) for (size_t i = 0; i < gores; i++)
        fly_cloth(b, top, s, d2((double)i / 24., (double)j / 24.), d2((double)(i + 1) / 24., (double)(j + 1) / 24.), nu, b->coarse > 1.5 ? 1 : 3, gore_of(i, j, rows));
    // Seen from below through its mouth.
    shell_grid(craft_on(b, top, SAIL), (Surf){envelope, &skin}, 48, 18, true);
    {   // that last one turned inward, a hand's breadth within
        Shell *in = craft_on(b, top, SAIL);
        size_t pts = 49 * 19, tris_ = LIGHTER_LINING;
        for (size_t i = in->p.n - pts; i < in->p.n; i++) { D3 *p = &AT(in->p, i), *n = &AT(in->n, i); *p = dmad(*p, *n, -0.16); *n = dmul(*n, -1.); }
        for (size_t i = in->t.n - tris_; i < in->t.n; i++) { Tri *t = &AT(in->t, i); uint32_t x = t->v[1]; t->v[1] = t->v[2]; t->v[2] = x; }
    }
    // Tapes over its seams, a ring at the crown with its line, the mouth's hem.
    for (size_t i = 0; i < gores; i++) {
        shell_swept(craft_on(b, top, TRIM), lighter_seam(mem, i), drawn_boxed(mem, -0.030, -0.014, 0.030, 0.016, 0.), d3(cos(TAU * (double)i / 24.), sin(TAU * (double)i / 24.), 0.05), false);
    }
    shell_turned(craft_on(b, top, METAL), stand_at(d3(0., 0., 23.05)), THE(D2s, {{0.62, -0.02}}, {{0.62, 0.03}}, {{0.55, 0.05}}, {{0.10, 0.06}}, {{0.08, 0.14}}, {{0., 0.15}}), 24);
    D3s hem = {0};
    for (size_t i = 0; i < 48; i++) PUSH(mem, hem, surf_at(s, d2((double)i / 48., 0.)));
    shell_swept(craft_on(b, top, ROPE), hem, drawn_disc(mem, 0., 0., 0.028, 6), d3(0., 0., 1.), true);
    // A scoop of cloth under the mouth, open to the wind in front.
    Rings out = {0}, in = {0};
    for (size_t j = 0; j <= 4; j++) {
        double t = (double)j / 4.;
        D3s r0 = {0}, r1 = {0};
        for (size_t i = 0; i < 48; i++) {
            double a = TAU * (double)i / 48., r = mix(1.20, 1.47, t) + 0.025 * fabs(sin(12. * a)) * (1. - t), cut = 0.42 * ease(-0.2, 1., -sin(a)), z = mix(4.15 + cut, 5.36, t);
            PUSH(mem, r0, d3(r * cos(a), r * sin(a), z));
            PUSH(mem, r1, d3((r - 0.012) * cos(a), (r - 0.012) * sin(a), z));
        }
        TURNED_ROUND(r1);
        PUSH(mem, out, r0);
        PUSH(mem, in, r1);
    }
    shell_loft(craft_on(b, top, SECOND), out, true, false, false);
    shell_loft(craft_on(b, top, SECOND), in, true, false, false);
    // ---- the frame with its burners, on four poles
    double w = FRAME_W, l = FRAME_L, z0 = 0.10, z1 = 1.20, zf = FRAME_Z;
    D3s frame = {0};
    { D2s o = drawn_boxed(mem, -w * 0.72, -l * 0.72, w * 0.72, l * 0.72, 0.14); EACH(D2, q, o) PUSH(mem, frame, d3(q.c[0], q.c[1], zf)); }
    shell_swept(craft_on(b, c, METAL), frame, drawn_disc(mem, 0., 0., 0.022, 8), d3(0., 0., 1.), true);
    FOR(double, x, -0.21, 0.21) {
        Stand g = stand_at(d3(x, 0., zf + 0.02));
        shell_rod(craft_on(b, c, METAL), d3(x, -l * 0.72, zf), d3(x, l * 0.72, zf), 0.016, 8);
        shell_turned(craft_on(b, c, STEEL), g, THE(D2s, {{0.10, -0.06}}, {{0.12, -0.04}}, {{0.12, 0.02}}, {{0.05, 0.05}}, {{0.05, 0.09}}, {{0., 0.10}}), 20);
        D3s coil = {0};
        size_t round = 20;
        for (size_t i = 0; i <= round * 6; i++) { double a = TAU * (double)i / (double)round, h = (double)i / (double)round; PUSH(mem, coil, stand_of(g, d3(0.155 * cos(a), 0.155 * sin(a), 0.03 + 0.052 * h))); }
        shell_tube(craft_on(b, c, STEEL), coil, 0.019, 6);
        FOR(double, a, 0.4, 2.5, 4.6) shell_rod(craft_on(b, c, METAL), stand_of(g, d3(0.13 * cos(a), 0.13 * sin(a), -0.02)), stand_of(g, d3(0.13 * cos(a), 0.13 * sin(a), 0.36)), 0.007, 6);
        shell_hoop(craft_on(b, c, METAL), g, THE(D2s, {{0.182, 0.0}}, {{0.186, 0.0}}, {{0.186, 0.30}}, {{0.182, 0.30}}, {{0.182, 0.0}}), 24);
        shell_block(craft_on(b, c, RED), g, d3(-0.03, -0.13, -0.10), d3(0.03, -0.02, -0.06), 0.008);
        shell_tube(craft_on(b, c, TRIM), drawn_curve(mem, THE(D3s, {{x, 0.10, zf - 0.05}}, {{x * 1.6, 0.30, zf - 0.30}}, {{x * 2.9, 0.42, 2.1}}, {{x * 3.2, 0.44, 1.25}}, {{x * 2.7, 0.36, 0.95}}), 6), 0.014, 7);
    }
    FOR(double, x, -1., 1.) FOR(double, y, -1., 1.) {
        D3 foot = d3(x * w * 0.94, y * l * 0.94, z1 - 0.20), head = d3(x * w * 0.70, y * l * 0.70, zf);
        shell_rod(craft_on(b, c, SEAT), foot, dlerp(foot, head, 0.93), 0.034, 10);
        shell_rod(craft_on(b, c, METAL), dlerp(foot, head, 0.92), head, 0.020, 8);
        shell_stud(craft_on(b, c, STEEL), dadd(head, d3(0., 0., 0.02)), d3(0., 0., 1.), 0.028, 6);
    }
    for (size_t i = 0; i < 24; i++) { D3s wire = lighter_wire(mem, i); fly_wire(b, top, AT(wire, 0), AT(wire, wire.n - 1), 0.006); }
    // ---- the basket: willow woven round canes, leather on its rim, boards below
    D2s plan = drawn_boxed(mem, -w, -l, w, l, 0.16);
    Reals far = {0};
    double all = 0.;
    for (size_t i = 0; i < plan.n; i++) { D2 p = AT(plan, i), q = AT(plan, (i + 1) % plan.n); PUSH(mem, far, all); all += hypot(q.c[0] - p.c[0], q.c[1] - p.c[1]); }
    size_t canes = 50, lines = b->coarse > 1.5 ? 12 : 24, per = 2;
    D2s ring = {0}, way = {0};
    for (size_t i = 0; i < canes * per; i++) {
        double x = all * (double)i / (double)(canes * per);
        size_t j = plan.n - 1;
        while (j && AT(far, j) > x) j--;
        D2 p = AT(plan, j), q = AT(plan, (j + 1) % plan.n);
        double t = hypot(q.c[0] - p.c[0], q.c[1] - p.c[1]), u = (x - AT(far, j)) / most(t, 1e-9);
        PUSH(mem, ring, d2(mix(p.c[0], q.c[0], u), mix(p.c[1], q.c[1], u)));
        PUSH(mem, way, d2((q.c[1] - p.c[1]) / most(t, 1e-9), -(q.c[0] - p.c[0]) / most(t, 1e-9)));
    }
    double pitch = (z1 - z0 - 0.06) / (double)lines;
    for (size_t j = 0; j < lines; j++) {
        D3s line = {0};
        double z = z0 + 0.05 + pitch * (double)j, lean = 1. - 0.05 * (1. - (double)j / (double)lines);
        for (size_t i = 0; i < ring.n; i++) {
            // In front of one cane and behind the next, the row above the other way.
            double o = 0.014 * cos(PI * (double)i / (double)per + (j % 2 ? PI : 0.));
            D2 p = AT(ring, i), n = AT(way, i);
            PUSH(mem, line, d3(p.c[0] * lean + n.c[0] * o, p.c[1] * lean + n.c[1] * o, z + 0.003 * sin((double)i * 1.7 + (double)j)));
        }
        shell_swept(craft_on(b, c, ROPE), line, THE(D2s, {{-0.011, -pitch * 0.42}}, {{0., -pitch * 0.72}}, {{0.011, -pitch * 0.42}}, {{0.011, pitch * 0.42}}, {{0., pitch * 0.72}}, {{-0.011, pitch * 0.42}}), d3(0., 0., 1.), true);
    }
    for (size_t i = 0; i < canes; i++) { D2 p = AT(ring, i * per + 1); shell_rod(craft_on(b, c, WOOD), d3(p.c[0] * 0.95, p.c[1] * 0.95, z0), d3(p.c[0], p.c[1], z1), 0.010, 5); }
    D3s rim = {0}, foot = {0};
    EACH(D2, q, plan) { PUSH(mem, rim, d3(q.c[0], q.c[1], z1)); PUSH(mem, foot, d3(q.c[0] * 0.95, q.c[1] * 0.95, z0 + 0.03)); }
    shell_swept(craft_on(b, c, SEAT), rim, drawn_disc(mem, 0., 0., 0.050, 12), d3(0., 0., 1.), true);
    shell_swept(craft_on(b, c, SEAT), foot, drawn_boxed(mem, -0.032, -0.07, 0.032, 0.05, 0.02), d3(0., 0., 1.), true);
    shell_slab(craft_on(b, c, DECK), HERE, car_dedup(mem, drawn_boxed(mem, -w * 0.94, -l * 0.94, w * 0.94, l * 0.94, 0.14)), z0 - 0.02, z0 + 0.02, 0.);
    FOR(double, y, -0.38, 0., 0.38) shell_block(craft_on(b, c, WOOD), HERE, d3(-w * 0.90, y - 0.05, 0.), d3(w * 0.90, y + 0.05, z0 - 0.018), 0.012);
    // Loops of rope to hold, bottles of gas in two corners, a bag, a clock for height.
    FOR(double, x, -0.4, 0.4) FOR(double, y, -1., 1.) shell_tube(craft_on(b, c, ROPE), drawn_curve(mem, THE(D3s, {{x - 0.12, y * (l + 0.012), 0.86}}, {{x - 0.08, y * (l + 0.05), 0.76}}, {{x + 0.08, y * (l + 0.05), 0.76}}, {{x + 0.12, y * (l + 0.012), 0.86}}), 4), 0.013, 7);
    FOR(double, x, -1., 1.) FOR(double, y, -1., 1.) {
        if (x * y < 0.) continue;
        Stand g = stand_at(d3(x * 0.55, y * 0.36, z0 + 0.02));
        shell_turned(craft_on(b, c, METAL), g, THE(D2s, {{0.13, 0.}}, {{0.148, 0.03}}, {{0.148, 0.66}}, {{0.135, 0.72}}, {{0.08, 0.76}}, {{0.05, 0.77}}, {{0.05, 0.80}}, {{0., 0.805}}), 22);
        shell_hoop(craft_on(b, c, METAL), g, THE(D2s, {{0.10, 0.74}}, {{0.115, 0.74}}, {{0.115, 0.86}}, {{0.10, 0.86}}, {{0.10, 0.74}}), 20);
        FOR(double, z, 0.20, 0.52) shell_hoop(craft_on(b, c, SEAT), g, THE(D2s, {{0.147, z - 0.025}}, {{0.155, z - 0.022}}, {{0.155, z + 0.022}}, {{0.147, z + 0.025}}), 20);
        shell_turned(craft_on(b, c, RED), stand_move(g, d3(0., 0., 0.80)), THE(D2s, {{0.035, 0.}}, {{0.035, 0.03}}, {{0., 0.035}}), 10);
    }
    gear_dial(b, c, stand_along(d3(0.30, l - 0.05, 1.0), d3(0., -1., 0.), d3(1., 0., 0.)), 0.06, 0.4);
    shell_turned(craft_on(b, c, TRIM), stand_along(d3(0.30, l - 0.012, 1.0), d3(0., -1., 0.), d3(1., 0., 0.)), THE(D2s, {{0.066, 0.}}, {{0.066, 0.036}}, {{0.058, 0.037}}), 18);
    keel_coil(craft_on(b, c, ROPE), d3(-0.22, 0.30, z0 + 0.02), 0.15, 0.014, 6, 1.);
    craft_point(b, "pilot", c, d3(0., 0., z0 + 0.02), d3(0., 0., 0.));
    FOR(double, x, -0.21, 0.21) craft_point(b, x < 0. ? "burner_r" : "burner_l", c, d3(x, 0., zf + 0.38), d3(0., 0., 0.));
    fly_sewn(b);
}
