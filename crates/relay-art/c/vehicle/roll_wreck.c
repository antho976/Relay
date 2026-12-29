// What becomes of them: a tank whose track has run off, a digger that let its arm down for good, an engine that stands and rusts, a
// carriage on three wheels. As in wreck.c what was hit is pushed in, what burnt has holes, what hung by a hinge hangs now.
#include "vehicle/roll.h"

enum { ON_PAINT = WRECK_ON(PAINT), ON_SECOND = WRECK_ON(SECOND), ON_WOOD = WRECK_ON(WOOD), ON_TRIM = WRECK_ON(TRIM), ON_STEEL = WRECK_ON(STEEL), ON_CABIN = WRECK_ON(CABIN), ON_CLOTH = WRECK_ON(CLOTH), ON_LAMP = WRECK_ON(LAMP) };
static void gone(Craft *b, const char *bone) { wreck_gone(b, bone, NO_STUFF); }
static void turn(Craft *b, const char *bone, double deg) { wreck_turn(b, bone, NULL, deg); }

/// The track of one side off its wheels: what lay on the ground lies there still, what came next is drawn out behind it, the rest lost.
static void thrown(Craft *b, const char *side, size_t drawn) {
    D3s pins = {0};
    for (;;) {
        const char *n = craft_name(b->mem, "track_%02zu_%s", pins.n + 1, side);
        bool has = false;
        EACH(VehicleBone, k, b->bones) has |= craft_is(k.name, n);
        if (!has) break;
        PUSH(b->mem, pins, craft_at(b, n));
    }
    size_t n = pins.n;
    if (n < 8) return;
    double low = 99.;
    EACH(D3, p, pins) low = least(low, p.c[2]);
    // The last one that lies flat, by the way the belt goes: backward along the ground.
    size_t last = 0;
    for (size_t i = 0; i < n; i++) if (AT(pins, i).c[2] < low + 0.01 && AT(pins, (i + 1) % n).c[2] < low + 0.01 && AT(pins, (i + 2) % n).c[2] >= low + 0.01) last = i;
    D3 at = AT(pins, (last + 1) % n);
    double heading = 0.;
    for (size_t j = 1; j < n; j++) {
        size_t i = (last + j) % n;
        const char *bone = craft_name(b->mem, "track_%02zu_%s", i + 1, side);
        D3 p = AT(pins, i), q = AT(pins, (i + 1) % n), way = dsub(q, p);
        if (q.c[2] < low + 0.01 && p.c[2] < low + 0.01) break;
        if (j > drawn) { gone(b, bone); continue; }
        Stand from = {p, d3(1., 0., 0.), dunit(way), dcross(d3(1., 0., 0.), dunit(way))};
        heading += 2.2 * sin((double)j * 0.45);
        // A hump where one link rides on another, no more than a hand high.
        double t = radians(heading), hump = 0.055 * most(sin((double)j * 0.9), 0.) * ((double)j / (double)drawn), next = 0.055 * most(sin((double)(j + 1) * 0.9), 0.) * ((double)(j + 1) / (double)drawn);
        D3 to = dunit(d3(sin(t) * dlen(way), cos(t) * dlen(way), next - hump)), x = dunit(dcross(to, d3(0., 0., 1.)));
        Stand put = {dadd(at, d3(0., 0., hump)), x, to, dcross(x, to)};
        wreck_put(b, bone, from, put);
        at = dmad(at, d3(to.c[0], to.c[1], 0.), dlen(way));
    }
}

static void tank(Craft *b, uint64_t seed) {
    wreck_hit(b, seed, THE(Blows, {{{-1.45, 0.4, 1.15}}, 0.85, {{0.16, 0., 0.02}}}, {{{0.95, -0.4, 1.95}}, 0.7, {{-0.12, 0.04, 0.}}}, {{{0.8, -3.2, 1.0}}, 0.8, {{-0.03, 0.18, -0.03}}}));
    wreck_hole(b, seed, ON_PAINT, d3(-1.62, 0.55, 1.05), 0.30);
    wreck_hole(b, seed, ON_PAINT, d3(1.12, -0.35, 1.90), 0.15);
    wreck_hole(b, seed, ON_PAINT | ON_STEEL, d3(0.2, 2.8, 1.45), 0.36);
    thrown(b, "l", 15);
    gone(b, "wheel_3_l");
    wreck_gone(b, "wheel_2_l", RUBBER);
    wreck_gone(b, "wheel_5_l", RUBBER);
    wreck_gone(b, "wheel_6_r", RUBBER);
    turn(b, "turret", -27.);
    wreck_turn(b, "turret", &(D3){{1., 0.35, 0.}}, 4.5);
    turn(b, "gun", 8.);
    turn(b, "machine_gun", 60.);
    turn(b, "hatch_commander", 124.);
    turn(b, "hatch_driver", 108.);
    gone(b, "hatch_loader");
}
static void digger(Craft *b, uint64_t seed) {
    // Its arm first, whose rams are solved as they rest: the bucket on the ground, the house a little round.
    double t[13];
    digger_posed(b, 5., 12., 30., t);
    for (size_t i = 0; i < 13; i++) turn(b, DIGGER_ARM[i], t[i]);
    turn(b, "house", 24.);
    wreck_hit(b, seed, THE(Blows, {{{1.0, -0.9, 2.0}}, 0.75, {{-0.13, 0.13, -0.02}}}, {{{-0.4, 2.2, 1.6}}, 0.8, {{0.05, -0.17, 0.}}}, {{{0.55, 0.1, 2.75}}, 0.6, {{0., 0., -0.12}}}));
    wreck_hole(b, seed, ON_PAINT | ON_SECOND | ON_TRIM, d3(-1.2, 1.2, 1.7), 0.30);
    turn(b, "door_l", 58.);
    thrown(b, "r", 11);
    wreck_glass(b, seed, -0.15);
}
static double tractor_low(double x, double y) { return y < 0. ? 0.012 - 0.075 * y * (0.6 + 0.8 * x) : 0.012; }
static void tractor(Craft *b, uint64_t seed) {
    wreck_hit(b, seed, THE(Blows, {{{0.30, -2.2, 1.15}}, 0.95, {{-0.08, 0.30, -0.03}}}, {{{0.60, 0.2, 2.50}}, 0.75, {{-0.10, 0.02, -0.14}}}, {{{-0.95, 0.9, 1.7}}, 0.55, {{0.10, 0., -0.08}}}));
    wreck_hole(b, seed, ON_PAINT, d3(-0.36, -1.1, 1.4), 0.17);
    wreck_hole(b, seed, ON_PAINT, d3(1.0, 1.4, 1.5), 0.14);
    turn(b, "door_l", 64.);
    turn(b, "lift", -7.);
    turn(b, "hub_front_r", 16.);
    gone(b, "wheel_front_l");
    gone(b, "beacon");
    wreck_glass(b, seed, -0.14);
    wreck_sink(b, tractor_low);
}
static double bus_low(double x, double y) { return 0.07 - 0.03 * x - (y < 0. ? 0.012 * y * (1. - 0.7 * x) : 0.); }
static void bus(Craft *b, uint64_t seed) {
    wreck_hit(b, seed, THE(Blows, {{{-0.85, -5.7, 1.1}}, 1.45, {{0.10, 0.44, 0.03}}}, {{{1.28, 1.2, 1.1}}, 1.15, {{-0.26, 0., 0.03}}}, {{{0.2, -1.4, 3.1}}, 1.3, {{0., 0., -0.20}}}, {{{0.9, 5.7, 1.2}}, 0.8, {{-0.05, -0.20, 0.}}}));
    wreck_hole(b, seed, ON_PAINT | ON_SECOND, d3(0.3, 3.4, 3.05), 0.36);
    wreck_hole(b, seed, ON_PAINT | ON_SECOND, d3(1.26, 4.4, 0.8), 0.24);
    turn(b, "door_front_1", 40.);
    turn(b, "door_middle_2", -74.);
    gone(b, "door_middle_1");
    turn(b, "hatch", 58.);
    wreck_gone(b, "wheel_front_r", RUBBER);
    wreck_gone(b, "wheel_rear_r", RUBBER);
    turn(b, "hub_front_l", 14.);
    wreck_glass(b, seed, -0.16);
    wreck_sink(b, bus_low);
}
static void bicycle(Craft *b, uint64_t seed) {
    wreck_gone(b, "wheel_front", RUBBER);
    wreck_gone(b, "wheel_rear", RUBBER);
    wreck_hit(b, seed, THE(Blows, {{{0.06, -0.86, 0.42}}, 0.36, {{-0.13, 0.15, 0.}}}, {{{0.05, 0.76, 0.22}}, 0.30, {{-0.10, -0.05, 0.03}}}, {{{0., -0.76, 0.68}}, 0.20, {{0.05, 0.05, -0.05}}}));
    wreck_turn(b, "steer", NULL, 38.);
    turn(b, "stand", 78.);
    wreck_gone(b, "pedal_l", RUBBER);
    wreck_gone(b, "chassis", RED);
    wreck_gone(b, "steer", LAMP);
    wreck_lay(b, 82., 0.);
}

/// The right one of its two shafts is broken off, and what was before the break is lost.
static void snapped(Craft *b, uint64_t seed, D3 at, double r) {
    wreck_hole(b, seed, ON_WOOD, at, r);
    EACH(PartAt, p, b->parts) if (craft_is(p->bone, "shafts") || craft_is(p->bone, "chassis")) {
        Shell *s = &p->s;
        size_t n = 0;
        for (size_t i = 0; i < s->t.n; i++) {
            Tri t = AT(s->t, i);
            D3 c = dmul(dadd(dadd(AT(s->p, t.v[0]), AT(s->p, t.v[1])), AT(s->p, t.v[2])), 1. / 3.);
            if (c.c[0] < -0.2 && c.c[1] < at.c[1]) continue;
            AT(s->t, n) = t; AT(s->soft, n) = AT(s->soft, i); n++;
        }
        s->t.n = s->soft.n = n;
    }
}
static double lame(double x, double y) { return y < 0. ? 0.30 * within((x + 0.76) / 1.52, 0., 1.) * within(-y / 1.32, 0., 1.4) : 0.; }
static void carriage(Craft *b, uint64_t seed) {
    wreck_hit(b, seed, THE(Blows, {{{0.62, 0.7, 1.1}}, 0.55, {{-0.13, 0., 0.02}}}, {{{-0.2, 0.2, 2.15}}, 0.60, {{0., 0., -0.16}}}, {{{0.35, -1.5, 1.15}}, 0.40, {{-0.05, 0.13, 0.}}}));
    unsigned wood = ON_PAINT | ON_TRIM | ON_WOOD;
    wreck_hole(b, seed, wood, d3(0.65, 0.72, 1.12), 0.17);
    wreck_hole(b, seed, wood, d3(-0.25, 0.35, 2.13), 0.24);
    wreck_hole(b, seed, wood | ON_CLOTH, d3(-0.55, 0.8, 1.0), 0.16);
    snapped(b, seed, d3(-0.36, -2.75, 1.10), 0.13);
    turn(b, "door_l", 68.);
    wreck_turn(b, "door_l", &(D3){{1., 0., 0.}}, -9.);
    gone(b, "wheel_front_l");
    turn(b, "steer", -14.);
    turn(b, "shafts", 14.);
    wreck_glass(b, seed, -0.15);
    wreck_sink(b, lame);
}
static void cart(Craft *b, uint64_t seed) {
    unsigned wood = ON_PAINT | ON_WOOD;
    wreck_hole(b, seed, wood, d3(0.59, -0.45, 1.25), 0.17);
    wreck_hole(b, seed, wood, d3(-0.15, 0.4, 0.97), 0.20);
    wreck_hole(b, seed, wood, d3(-0.59, 0.75, 1.32), 0.14);
    snapped(b, seed, d3(-0.36, -2.15, 1.04), 0.12);
    turn(b, "tailboard", -104.);
    gone(b, "wheel_r");
    gone(b, "prop");
    // Down on its axle's right end and the tips of its shafts.
    wreck_lay(b, -21., 11.);
}

static void locomotive(Craft *b, uint64_t seed) {
    wreck_hit(b, seed, THE(Blows, {{{1.0, -2.2, 3.0}}, 1.1, {{-0.28, 0., -0.05}}}, {{{-0.9, -5.5, 1.5}}, 1.0, {{0.06, 0.26, -0.05}}}, {{{0.3, 4.4, 4.0}}, 1.0, {{0., 0., -0.26}}}, {{{-1.4, 8.6, 2.0}}, 1.3, {{0.24, 0., 0.}}}, {{{0.1, -4.9, 3.9}}, 0.6, {{0.10, 0.08, -0.10}}}));
    unsigned sheet = ON_PAINT | ON_STEEL | ON_TRIM;
    wreck_hole(b, seed, sheet, d3(0.95, -1.9, 3.0), 0.34);
    wreck_hole(b, seed, sheet, d3(-0.6, 4.9, 3.9), 0.40);
    wreck_hole(b, seed, sheet, d3(-1.4, 9.4, 1.8), 0.38);
    wreck_hole(b, seed, sheet, d3(1.4, 7.2, 1.5), 0.24);
    turn(b, "smoke_door", 82.);
    turn(b, "fire_door", 64.);
    gone(b, "main_rod_r");
    gone(b, "crosshead_r");
    gone(b, "valve_rod_r");
    turn(b, "tender", 2.);
}
static void train(Craft *b, uint64_t seed) {
    bool cab = false;
    EACH(VehicleBone, k, b->bones) cab |= craft_is(k.name, "throttle");
    wreck_hit(b, seed, THE(Blows, {{{0.75, -9.7, 1.4}}, 1.5, {{-0.12, cab ? 0.55 : 0.30, 0.04}}}, {{{-1.42, 1.0, 1.6}}, 1.4, {{0.30, 0., 0.}}}, {{{1.42, 5.6, 2.6}}, 1.2, {{-0.24, 0., -0.05}}}, {{{0.3, -1.6, 3.7}}, 1.4, {{0., 0., -0.24}}}));
    wreck_hole(b, seed, ON_PAINT | ON_SECOND, d3(1.05, 1.8, 3.5), 0.42);
    wreck_hole(b, seed, ON_PAINT | ON_SECOND, d3(1.42, 7.8, 1.5), 0.32);
    // One leaf pushed open, one hangs, one lies somewhere.
    wreck_turn(b, "door_front_1_l", &(D3){{0., 1., 0.}}, -7.);
    gone(b, "door_front_2_l");
    turn(b, "door_rear_1_r", 14.);
    gone(b, "door_rear_2_r");
    wreck_glass(b, seed, -0.17);
    turn(b, "bogie_front", 4.);
    wreck_lay(b, 3.5, 0.);
}
static void coach(Craft *b, uint64_t seed) {
    unsigned wood = ON_PAINT | ON_SECOND | ON_WOOD | ON_TRIM;
    wreck_hit(b, seed, THE(Blows, {{{1.38, -2.0, 1.6}}, 1.3, {{-0.24, 0., 0.}}}, {{{0.3, 3.0, 3.7}}, 1.5, {{0., 0., -0.34}}}, {{{-1.38, 4.0, 2.4}}, 1.0, {{0.16, 0., 0.}}}));
    wreck_hole(b, seed, wood, d3(0.75, 2.6, 3.5), 0.62);
    wreck_hole(b, seed, wood, d3(1.38, -2.4, 1.5), 0.42);
    wreck_hole(b, seed, wood | ON_CLOTH, d3(-1.38, 5.2, 1.8), 0.48);
    wreck_hole(b, seed, wood, d3(-0.5, -5.0, 3.5), 0.40);
    turn(b, "door_front_l", -64.);
    gone(b, "door_rear_l");
    turn(b, "door_rear_r", -30.);
    turn(b, "door_end_front", -52.);
    wreck_glass(b, seed, -0.18);
    turn(b, "bogie_rear", 3.);
    wreck_lay(b, -2.5, 0.);
}
static void wagon(Craft *b, uint64_t seed) {
    unsigned wood = ON_PAINT | ON_WOOD;
    wreck_hit(b, seed, THE(Blows, {{{0.2, 2.0, 3.6}}, 1.4, {{0., 0., -0.30}}}, {{{1.36, 4.4, 2.0}}, 1.1, {{-0.20, 0., 0.}}}));
    wreck_hole(b, seed, wood, d3(1.36, 4.6, 2.2), 0.46);
    wreck_hole(b, seed, wood, d3(1.36, -3.0, 1.5), 0.30);
    wreck_hole(b, seed, wood, d3(-1.36, -4.4, 2.5), 0.50);
    wreck_hole(b, seed, wood | ON_SECOND, d3(0.4, 2.3, 3.5), 0.50);
    wreck_hole(b, seed, ON_WOOD, d3(-0.5, 1.0, 1.18), 0.40);
    wreck_turn(b, "door_l", &(D3){{1., 0., 0.}}, 9.);
    gone(b, "door_r");
    turn(b, "bogie_front", -4.);
    wreck_lay(b, 3., 0.);
}
static void minecart(Craft *b, uint64_t seed) {
    wreck_hit(b, seed, THE(Blows, {{{0.42, -0.45, 0.85}}, 0.42, {{-0.16, 0.07, -0.03}}}, {{{-0.40, 0.4, 0.95}}, 0.34, {{0.10, -0.02, -0.03}}}, {{{0., -0.95, 0.35}}, 0.28, {{0.03, 0.07, 0.}}}));
    wreck_hole(b, seed, ON_PAINT, d3(-0.36, -0.35, 0.6), 0.14);
    wreck_hole(b, seed, ON_WOOD, d3(0.21, 0.55, 0.3), 0.09);
    gone(b, "wheel_front");
    gone(b, "load");
    turn(b, "tub", 6.);
    turn(b, "catch", -70.);
    wreck_lay(b, 3., 8.);
}

bool wreck_rolling(Craft *b, const char *kind, uint64_t seed) {
    static const struct { const char *kind; void (*to)(Craft *, uint64_t); } HOW[] = {{"tank", tank}, {"digger", digger}, {"tractor", tractor}, {"bus", bus}, {"bicycle", bicycle}, {"carriage", carriage}, {"cart", cart},
        {"locomotive", locomotive}, {"coach", coach}, {"wagon", wagon}, {"train", train}, {"railcar", train}, {"minecart", minecart}};
    for (size_t i = 0; i < sizeof HOW / sizeof *HOW; i++) if (craft_is(HOW[i].kind, kind)) { HOW[i].to(b, seed); return true; }
    return false;
}
Fires wreck_scorched(const char *kind) {
    static const struct { const char *kind; size_t n; Fire at[2]; } FIRES[] = {
        {"tank", 2, {{{{0.2, 2.4, 1.5}}, 1.7}, {{{0.8, -0.2, 2.0}}, 1.0}}}, {"digger", 1, {{{{-0.6, 1.4, 1.9}}, 1.5}}}, {"tractor", 1, {{{{-0.2, -1.3, 1.3}}, 1.1}}},
        {"bus", 2, {{{{0.3, 4.2, 2.3}}, 2.4}, {{{0.3, -0.5, 2.8}}, 1.4}}}, {"carriage", 1, {{{{-0.3, 0.6, 1.9}}, 0.75}}}, {"cart", 1, {{{{-0.3, 0.6, 1.1}}, 0.6}}},
        {"locomotive", 1, {{{{0.2, 4.6, 3.4}}, 1.5}}}, {"coach", 2, {{{{0.4, 2.8, 3.1}}, 2.4}, {{{-0.6, -5.0, 3.0}}, 1.5}}}, {"wagon", 1, {{{{0.4, 2.6, 2.8}}, 2.0}}},
        {"train", 2, {{{{-0.4, 1.8, 3.0}}, 2.1}, {{{0.6, -8.8, 1.8}}, 1.4}}}, {"railcar", 1, {{{{-0.4, 1.8, 3.0}}, 2.1}}}};
    for (size_t i = 0; i < sizeof FIRES / sizeof *FIRES; i++) if (craft_is(FIRES[i].kind, kind)) return (Fires){FIRES[i].at, FIRES[i].n};
    return (Fires){0};
}
