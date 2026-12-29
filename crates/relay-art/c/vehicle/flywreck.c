// What becomes of an aircraft that came down: wings snapped, legs folded under it, cloth torn from its ribs, blades bent.
#include "vehicle/fly.h"
#include "vehicle/crash.h"

typedef const char *Name;
#define SKIN (ON_PAINT | ON_SECOND)
static void holes(Craft *b, uint64_t seed, unsigned of, D4s at) { EACH(D4, q, at) crash_hole(b, seed, of, d3(q.c[0], q.c[1], q.c[2]), q.c[3]); }
/// Its blades bent back where they struck, less near the hub.
typedef struct { D3 at, back; double r, far; uint64_t seed; } Curl;
static D3 curled(const void *of, D3 p) {
    const Curl *k = of;
    D3 d = dsub(p, k->at), w = dunit(k->back);
    double l = dlen(dsub(d, dmul(w, ddot(d, w)))) / k->r, much = ease(0.25, 1., l);
    // Each blade by its own measure.
    double own = 0.65 + 0.7 * (0.5 + 0.5 * crash_noise(dmul(dunit(d), 1.3), 1., k->seed));
    return dadd(dmad(p, w, k->far * much * much * own), dmul(d, -0.16 * much * much * own));
}
static void curl(Craft *b, uint64_t seed, const char *bone, D3 back, double r, double far) {
    EACH(VehicleBone, k, b->bones) if (craft_is(k.name, bone)) {
        Curl of = {k.at, back, r, far, seed};
        EACH(PartAt, p, b->parts) if (craft_is(p->bone, bone)) shell_bent(&p->s, (Bend3){curled, &of});
    }
}

static void biplane(Craft *b, uint64_t seed) {
    crash_hit(b, seed, THE(Knocks, {{{0.25, -2.5, 1.6}}, 0.75, {{-0.06, 0.20, 0.05}}}, {{{-2.9, -0.6, 2.4}}, 1.1, {{0.10, 0.22, -0.18}}}));
    holes(b, seed, SKIN, THE(D4s, {{1.9, -0.2, 2.42, 0.42}}, {{2.6, 0.1, 0.82, 0.36}}, {{-1.5, 0.3, 0.80, 0.30}}, {{0.36, 2.2, 1.0, 0.34}}, {{-0.34, 1.5, 1.2, 0.26}}, {{0., 3.9, 1.7, 0.24}}, {{-1.2, 3.4, 0.7, 0.20}}));
    crash_off(b, seed, NULL, d3(-3.0, 0., 1.5), d3(-1., 0.1, 0.), 0.16, 0.);
    curl(b, seed, "propeller", d3(0., 1., -0.2), 1.25, 0.34);
    crash_off(b, seed, "propeller", d3(0.3, -2.9, 1.3), d3(0.5, 0., -1.), 0.05, 0.);
    crash_turn(b, "aileron_l", NULL, -28.);
    crash_turn(b, "elevator_l", NULL, -24.);
    crash_turn(b, "rudder", NULL, 26.);
    crash_gone(b, "wheel_r", NO_STUFF);
    // Up on its nose.
    crash_lay(b, -7., 27.);
}
static void fighter(Craft *b, uint64_t seed) {
    crash_hit(b, seed, THE(Knocks, {{{0.1, -3.2, 1.9}}, 0.8, {{-0.05, 0.16, 0.12}}}, {{{3.7, -0.8, 1.3}}, 0.9, {{-0.05, 0.30, 0.03}}}, {{{0.2, 2.2, 1.2}}, 0.7, {{0.02, 0., 0.14}}}, {{{-0.4, -1.6, 1.4}}, 0.6, {{0.10, 0., 0.08}}}));
    holes(b, seed, SKIN, THE(D4s, {{2.62, -0.24, 1.33, 0.22}}, {{-1.9, 0.3, 1.2, 0.28}}, {{-3.0, -0.1, 1.35, 0.20}}, {{0.42, 1.6, 1.6, 0.17}}, {{-0.4, 2.4, 1.4, 0.20}}, {{0.35, -2.4, 2.2, 0.20}}, {{0., 4.4, 2.2, 0.16}}));
    crash_off(b, seed, NULL, d3(-4.1, 0., 1.4), d3(-1., 0.15, 0.), 0.14, 0.);
    crash_off(b, seed, "hull", d3(1.0, 4.2, 0.9), d3(1., 0.2, 0.), 0.06, 1.3);
    crash_gone(b, "elevator_l", NO_STUFF);
    curl(b, seed, "propeller", d3(0., 1., -0.22), 1.5, 0.75);
    crash_glass(b, seed, -0.15);
    FOR(Name, leg, "gear_l", "gear_r") crash_turn(b, leg, NULL, 84.);
    crash_turn(b, "gear_tail", NULL, 74.);
    crash_turn(b, "flap_l", NULL, -46.);
    crash_turn(b, "flap_r", NULL, -20.);
    crash_turn(b, "aileron_l", NULL, 17.);
    crash_turn(b, "rudder", NULL, -19.);
    // On its belly: what it stood on is folded, so its tail comes up again.
    crash_lay(b, 5., 10.5);
}
static void jet(Craft *b, uint64_t seed) {
    crash_hit(b, seed, THE(Knocks, {{{0.15, -7.4, 1.5}}, 0.9, {{0.10, 0.34, 0.16}}}, {{{1.4, -1.6, 1.9}}, 0.6, {{-0.12, 0.10, 0.}}}, {{{4.6, 2.2, 2.0}}, 0.9, {{-0.05, 0.18, 0.12}}}, {{{0.7, 4.2, 2.3}}, 0.7, {{0., 0., -0.14}}}));
    holes(b, seed, SKIN, THE(D4s, {{2.6, 1.6, 2.1, 0.30}}, {{0.5, -5.9, 1.8, 0.18}}, {{-0.6, -0.2, 2.45, 0.30}}, {{0.9, 1.8, 2.2, 0.26}}, {{-1.2, 3.2, 2.2, 0.32}}, {{1.45, 5.3, 3.3, 0.24}}, {{-1.3, -1.3, 1.7, 0.26}}));
    crash_off(b, seed, NULL, d3(-2.7, 1.9, 2.0), d3(-1., 0.2, 0.), 0.18, 0.);
    crash_turn(b, "canopy", NULL, -41.);
    crash_glass(b, seed, -0.10);
    crash_turn(b, "gear_front", NULL, 88.);
    crash_gone(b, "missile_l", NO_STUFF);
    crash_gone(b, "missile_tip_l", NO_STUFF);
    crash_gone(b, "tank_r", NO_STUFF);
    crash_turn(b, "tail_l", NULL, -21.);
    crash_turn(b, "rudder_l", NULL, 22.);
    crash_turn(b, "flap_l", NULL, -30.);
    crash_turn(b, "nozzle_r", NULL, -8.);
    // Down on its nose.
    crash_lay(b, 0.8, 9.);
}
static void transport(Craft *b, uint64_t seed) {
    crash_hit(b, seed, THE(Knocks, {{{0.4, -8.4, 2.2}}, 1.5, {{-0.10, 0.45, 0.14}}}, {{{1.7, -3.4, 2.6}}, 1.5, {{-0.28, 0.05, 0.}}}, {{{-1.5, 4.0, 3.4}}, 1.3, {{0.26, 0., -0.08}}}, {{{9.5, -1.0, 4.7}}, 1.6, {{0., 0.35, 0.10}}}));
    holes(b, seed, SKIN, THE(D4s, {{1.6, -2.4, 3.0, 0.55}}, {{-1.6, 3.2, 3.2, 0.75}}, {{0.8, 6.4, 4.2, 0.50}}, {{4.0, 0.2, 4.7, 0.45}}, {{8.2, 0.1, 4.8, 0.55}}, {{-3.4, 0.3, 4.7, 0.60}}, {{0., 11.4, 6.6, 0.42}}, {{1.4, -5.6, 3.5, 0.32}}));
    crash_off(b, seed, NULL, d3(-7.6, 0., 4.6), d3(-1., 0.12, 0.), 0.35, 0.);
    curl(b, seed, "propeller_l", d3(0., 1., 0.), 1.9, 0.8);
    crash_glass(b, seed, -0.12);
    FOR(Name, leg, "gear_l", "gear_front") crash_turn(b, leg, NULL, 86.);
    crash_turn(b, "door_l", NULL, 74.);
    crash_turn(b, "ramp", NULL, 9.);
    crash_turn(b, "ramp_door", NULL, -13.);
    crash_turn(b, "flap_l", NULL, -40.);
    crash_turn(b, "aileron_l", NULL, 21.);
    crash_turn(b, "elevator_r", NULL, -18.);
    crash_turn(b, "rudder", NULL, 15.);
    crash_lay(b, 8.5, 2.6);
}
/// Its long blades hang when nothing turns them, and the last of one is gone.
typedef struct { D3 at; double from, r, far; } Droop;
static D3 drooped(const void *of, D3 p) { const Droop *k = of; double l = hypot(p.c[0] - k->at.c[0], p.c[1] - k->at.c[1]); return d3(p.c[0], p.c[1], p.c[2] - k->far * power(most(l - k->from, 0.) / (k->r - k->from), 2)); }
static void copter(Craft *b, uint64_t seed) {
    crash_hit(b, seed, THE(Knocks, {{{0.3, -3.3, 1.2}}, 0.95, {{-0.06, 0.34, 0.06}}}, {{{-0.9, -0.2, 1.4}}, 0.8, {{0.20, 0., 0.05}}}, {{{0.4, -0.4, 2.8}}, 0.7, {{0., 0., -0.14}}}, {{{0.2, 4.4, 2.2}}, 0.7, {{-0.12, 0., -0.12}}}));
    holes(b, seed, SKIN, THE(D4s, {{0.9, 1.7, 1.9, 0.28}}, {{-0.8, 2.0, 2.0, 0.34}}, {{0.5, 0.9, 3.1, 0.24}}, {{0.25, 3.6, 2.3, 0.20}}, {{-0.3, -2.9, 1.5, 0.22}}));
    // The tail boom broke behind the cabin, and what was past it lies elsewhere.
    crash_off(b, seed, NULL, d3(0., 5.9, 2.2), d3(0.1, 1., 0.), 0.13, 0.);
    EACH(VehicleBone, k, b->bones) if (craft_is(k.name, "rotor")) { Droop of = {k.at, 0.8, 5.9, 1.15}; EACH(PartAt, p, b->parts) if (craft_is(p->bone, "rotor")) shell_bent(&p->s, (Bend3){drooped, &of}); }
    crash_off(b, seed, "rotor", d3(-1.3, -1.6, 3.5), d3(-0.6, -1., 0.), 0.09, 0.);
    crash_off(b, seed, "rotor", d3(2.6, 0.6, 3.5), d3(1., 0.2, 0.), 0.09, 0.);
    crash_gone(b, "door_l", NO_STUFF);
    crash_turn(b, "door_front_r", NULL, 57.);
    crash_glass(b, seed, -0.12);
    crash_lay(b, 9., 5.5);
}
static void airship(Craft *b, uint64_t seed) {
    lighter_ribs(b);
    double z = 7.6;
    crash_hit(b, seed, THE(Knocks, {{{0.5, -17.6, z - 0.8}}, 4.5, {{-0.3, 1.5, 0.5}}}, {{{1.5, 3., z + 4.}}, 5., {{0., 0.2, -1.3}}}, {{{-4., -6., z + 1.}}, 3.6, {{0.9, 0.1, -0.2}}}));
    holes(b, seed, SKIN, THE(D4s, {{3.4, -8.5, z + 2.6, 2.1}}, {{3.8, -3.0, z + 1.9, 1.6}}, {{2.0, 3.5, z + 3.4, 2.4}}, {{-3.2, -2.0, z + 2.8, 2.2}}, {{-3.6, 6.5, z + 0.6, 1.7}}, {{3.2, 9.5, z + 0.2, 1.3}}, {{0.5, -13., z + 3.2, 1.5}}, {{0.1, 15.2, z + 4.2, 0.8}}, {{4.6, 14.8, z + 0.1, 0.7}}));
    crash_lined(b, "hull", SKIN, 0.010);
    crash_turn(b, "rudder", NULL, 24.);
    crash_turn(b, "elevator_l", NULL, -26.);
    curl(b, seed, "propeller_front_l", d3(0., -1., 0.), 1.35, 0.5);
    crash_off(b, seed, "propeller_rear_r", d3(-4.95, 6.9, 5.3), d3(0.2, 0., 1.), 0.06, 0.);
    crash_turn(b, "pod_front_l", NULL, -24.);
    crash_turn(b, "door_r", NULL, 80.);
    crash_glass(b, seed, -0.10);
    crash_lay(b, 5., 3.5);
}

/// The balloon's basket fallen on its side, all that held air flat on the ground behind it.
#define EDGE 0.62
static D3 tipped(const void *of, D3 p) { (void)of; double e = EDGE; return d3(p.c[0], e + p.c[2], e - p.c[1]); }
static D3 spread(const void *of, D3 p) {
    uint64_t seed = *(const uint64_t *)of;
    double e = EDGE, t = ease(3.0, 6.2, p.c[2]), y = p.c[2], out = hypot(p.c[0], p.c[1]);
    // Pulled together in lengthwise folds as it sank, shorter than it was, blown a little to one side.
    double x = p.c[0] * mix(1., 0.72, t), side = 1.9 * ease(4., 24., y) * ease(4., 24., y);
    D3 on = d3(x, y, 0.);
    double fold = 0.5 + 0.5 * crash_noise(d3(x, y * 0.22, 0.), 1.05, seed), small = 0.5 + 0.5 * crash_noise(d3(x, y * 0.4, 3.), 0.42, seed + 3), hill = 0.5 + 0.5 * crash_noise(on, 3.6, seed + 5);
    double rise = (0.10 + 0.62 * fold * hill + 0.20 * small) * ease(1.02, 0.80, fabs(p.c[0]) / most(out, 0.3) * ease(23.2, 20., y));
    double over = 0.5 - 0.5 * p.c[1] / most(out, 1e-6), flat = 0.02 + (0.12 + 0.88 * over) * rise + 0.07 * over;
    double x1 = x + side + 0.22 * crash_noise(on, 1.4, seed + 7) * t, y1 = e + y - 0.09 * most(y - 6., 0.) + 0.3 * crash_noise(on, 1.7, seed + 8) * t;
    // Nothing goes into the ground, and nothing that lies on it is quite flat.
    double z = mix(e - p.c[1], flat, t);
    return d3(mix(p.c[0], x1, t), mix(e + y, y1, t), z > 0.03 ? z : 0.03 * exp((z - 0.03) / 0.03));
}
static void balloon(Craft *b, uint64_t seed) {
    unsigned cloth = SKIN | 1u << SAIL;
    // Nobody looks into it any more.
    EACH(PartAt, p, b->parts) if (p->of == SAIL && craft_is(p->bone, "envelope") && p->s.t.n > LIGHTER_LINING) { p->s.t.n -= LIGHTER_LINING; p->s.soft.n -= LIGHTER_LINING; }
    double z = 14.;
    const D4s torn = THE(D4s, {{3.5, -6., z, 1.5}}, {{-5.0, -4.6, z + 4.5, 1.2}}, {{1.0, -5.0, z - 3.5, 0.9}}, {{-2., -7.2, z + 3., 0.8}}, {{4.8, -4.8, z + 6., 1.0}});
    holes(b, seed, cloth, torn);
    // What is round, pressed flat, would be nothing: the bands sewn on it, the hem of its mouth and the wires to it are drawn again where
    // the cloth comes to lie, the bands as far as they are on top and whole.
    Mem *mem = b->mem;
    EACH(PartAt, p, b->parts) if (1u << p->of & (ON_TRIM | 1u << ROPE | 1u << STEEL) && craft_is(p->bone, "envelope")) p->s = (Shell){.mem = p->s.mem};
    crash_finer(b, "envelope", 0.42 * b->coarse);
    const char *const cloths[] = {"envelope"}, *const rest[] = {"hull"};
    crash_bent(b, rest, 1, (Bend3){tipped, NULL});
    crash_bent(b, cloths, 1, (Bend3){spread, &seed});
    for (size_t i = 0; i < 24; i++) {
        D3s all = lighter_seam(mem, i), run = {0};
        for (size_t j = 0; j < all.n * 2; j++) {
            bool ends = j + 2 >= all.n * 2;
            D3 p = ends ? AT(all, all.n - 1) : dlerp(AT(all, j / 2), AT(all, j / 2 + 1), (double)(j % 2) / 2.);
            bool there = !ends && p.c[1] < 0.35 * hypot(p.c[0], p.c[1]);
            EACH(D4, h, torn) there = there && dlen(dsub(p, d3(h.c[0], h.c[1], h.c[2]))) > h.c[3] * 1.15;
            if (there) PUSH(mem, run, dadd(spread(&seed, p), d3(0., 0., 0.004)));
            if (!there && run.n > 3) shell_swept(craft_on(b, "envelope", TRIM), run, drawn_boxed(mem, -0.030, -0.006, 0.030, 0.010, 0.), d3(0., 0., 1.), false);
            if (!there) run = (D3s){0};
        }
    }
    D3s hem = {0};
    for (size_t i = 0; i < 48; i++) PUSH(mem, hem, dadd(spread(&seed, dlerp(lighter_foot((double)i / 48.), d3(0., 0., 5.3), 0.01)), d3(0., 0., 0.02)));
    shell_swept(craft_on(b, "envelope", ROPE), hem, drawn_disc(mem, 0., 0., 0.022, 6), d3(0., 0., 1.), true);
    for (size_t i = 0; i < 24; i++) {
        D3s l = lighter_wire(mem, i);
        D3s bent = {0};
        for (size_t j = 0; j < l.n; j += 2) PUSH(mem, bent, dadd(spread(&seed, AT(l, j)), d3(0., 0., 0.02)));
        shell_tube(craft_on(b, "envelope", STEEL), bent, 0.007, 3);
    }
    crash_lined(b, "envelope", cloth, 0.004);
    crash_hit(b, seed, THE(Knocks, {{{0.5, 1.6, 1.1}}, 0.5, {{-0.08, 0., -0.16}}}, {{{-0.3, 3.5, 1.0}}, 0.6, {{0.10, -0.14, -0.18}}}));
    crash_hole(b, seed, 1u << ROPE | ON_WOOD, d3(-0.75, 1.4, 0.9), 0.24);
    crash_lay(b, 0., 0.);
}
static void drone(Craft *b, uint64_t seed) {
    crash_hit(b, seed, THE(Knocks, {{{0.03, -0.10, 0.06}}, 0.05, {{-0.004, 0.010, -0.004}}}, {{{-0.04, 0.03, 0.08}}, 0.04, {{0.007, 0., -0.004}}}));
    holes(b, seed, SKIN, THE(D4s, {{0.03, -0.06, 0.085, 0.014}}, {{-0.03, 0.05, 0.085, 0.012}}));
    crash_turn(b, "arm_front_l", &(D3){{0.5, 0.86, 0.5}}, 34.);
    crash_off(b, seed, NULL, d3(-0.10, 0.09, 0.05), d3(-1., 0.5, 0.), 0.006, 0.);
    crash_gone(b, "propeller_rear_r", NO_STUFF);
    crash_off(b, seed, "propeller_front_r", d3(-0.125, -0.15, 0.09), d3(0.2, -1., 0.), 0.005, 0.);
    crash_turn(b, "camera", NULL, 48.);
    crash_turn(b, "gimbal", &(D3){{0.3, 1., 0.2}}, 38.);
    crash_glass(b, seed, -0.1);
    crash_lay(b, -13., 6.);
}

Fires fly_burnt(const char *kind) {
    static const struct { const char *kind; size_t n; Fire at[2]; } FIRES[] = {
        {"biplane", 1, {{{{0., -1.6, 1.3}}, 1.0}}}, {"fighter", 1, {{{{0.2, -2.0, 1.2}}, 1.5}}}, {"jet", 2, {{{{0.9, 4.6, 1.8}}, 1.9}, {{{-2.0, 1.6, 1.9}}, 1.4}}},
        {"transport", 2, {{{{4.9, -2.4, 3.9}}, 2.6}, {{{-1.2, 3.6, 3.4}}, 2.2}}}, {"helicopter", 1, {{{{0.2, 0.9, 2.7}}, 1.3}}}, {"airship", 2, {{{{2.4, -4.0, 9.5}}, 5.6}, {{{-1.5, 5.0, 10.}}, 4.4}}},
        {"balloon", 1, {{{{0.4, 9.0, 0.3}}, 2.4}}}, {"drone", 1, {{{{0., 0.05, 0.07}}, 0.055}}}};
    for (size_t i = 0; i < sizeof FIRES / sizeof *FIRES; i++) if (craft_is(FIRES[i].kind, kind)) return (Fires){FIRES[i].at, FIRES[i].n};
    return (Fires){NULL, 0};
}
bool fly_wreck(Craft *b, const char *kind, uint64_t seed) {
    static const struct { const char *kind; void (*to)(Craft *, uint64_t); } HOW[] = {{"biplane", biplane}, {"fighter", fighter}, {"jet", jet}, {"transport", transport}, {"helicopter", copter}, {"airship", airship}, {"balloon", balloon}, {"drone", drone}};
    for (size_t i = 0; i < sizeof HOW / sizeof *HOW; i++) if (craft_is(HOW[i].kind, kind)) { HOW[i].to(b, seed); return true; }
    return false;
}
