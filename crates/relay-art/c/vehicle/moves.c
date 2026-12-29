// What a vehicle does by itself: ready clips that turn its wheels, open what opens, steer, row, brace the yards. The C of
// src/vehicle/moves.rs.
#include <float.h>
#include "vehicle/fly.h"
#include "vehicle/clips.h"
#include "vehicle/roll.h"

/// A turn by degrees about a line, as turns about x, then y, then z.
D3 vehicle_about(D3 a, double deg) {
    Stand f = stand_along(d3(0., 0., 0.), a, d3(0.31, 0.92, 0.23)), g = stand_turn(f, 2, deg);
    // The columns of what brings `f` to `g`.
    D3 m[3];
    for (int i = 0; i < 3; i++) {
        D3 v = d3(i == 0, i == 1, i == 2);
        m[i] = stand_dir(g, d3(f.x.c[0] * v.c[0] + f.x.c[1] * v.c[1] + f.x.c[2] * v.c[2], f.y.c[0] * v.c[0] + f.y.c[1] * v.c[1] + f.y.c[2] * v.c[2], f.z.c[0] * v.c[0] + f.z.c[1] * v.c[1] + f.z.c[2] * v.c[2]));
    }
    return d3(degrees(atan2(m[1].c[2], m[2].c[2])), degrees(asin(within(-m[0].c[2], -1., 1.))), degrees(atan2(m[0].c[1], m[0].c[0])));
}

static const VehicleBone *bone_of(const Clips *k, const char *name) {
    for (size_t i = 0; i < k->craft->bones.n; i++) if (craft_is(AT(k->craft->bones, i).name, name)) return &AT(k->craft->bones, i);
    return NULL;
}
static Text own(Clips *k, const char *name) { return recipe_words(craft_name(k->mem, "%s", name)); }
static void clip(Clips *k, const char *name, double seconds, bool looped) {
    PUSH(k->mem, k->out, ((RClipRecipe){.name = own(k, name), .seconds = {true, seconds}, .fps = 30., .looped = looped, .span = k->span}));
}
static void keys(Clips *k, const char *bone, RKeyAts all) {
    if (!bone_of(k, bone)) return;
    RActNoSpan act = {.a = {.is = ACT_KEY, .key = {.bone = own(k, bone), .keys = all}}, .b = {k->span}};
    PUSH(k->mem, LAST(k->out).acts, act);
}
/// Turned about its own hinge: (seconds, degrees).
static void turn(Clips *k, const char *bone, D2s at, REase how) {
    const VehicleBone *b = bone_of(k, bone);
    if (!b) return;
    RKeyAts all = {0};
    EACH(D2, p, at) PUSH(k->mem, all, ((RKeyAt){.t = p.c[0], .rot = {true, vehicle_about(b->about, p.c[1])}, .ease = how}));
    keys(k, bone, all);
}
/// The same on both sides: the right's hinge is the mirror image already, so that the same number opens it.
static void both(Clips *k, const char *bone, D2s at, REase how) {
    turn(k, craft_name(k->mem, "%s_l", bone), at, how);
    turn(k, craft_name(k->mem, "%s_r", bone), at, how);
}
/// Turned about x, y or z of its own, whatever its hinge is.
static void plain(Clips *k, const char *bone, int axis, double by, D2s at) {
    RKeyAts all = {0};
    EACH(D2, p, at) { D3 r = {{0., 0., 0.}}; r.c[axis] = p.c[1] * by; PUSH(k->mem, all, ((RKeyAt){.t = p.c[0], .rot = {true, r}, .ease = EASE_SMOOTH})); }
    keys(k, bone, all);
}
static void spin(Clips *k, const char *bone, double seconds, double times) {
    size_t n = place(ceil(fabs(times) * 4.));
    D2s at = {0};
    for (size_t i = 0; i <= n; i++) PUSH(k->mem, at, d2(seconds * (double)i / (double)n, 360. * times * (double)i / (double)n));
    turn(k, bone, at, EASE_LINEAR);
}
/// Moved by so much: (seconds, how far along x, y, z).
static void shift(Clips *k, const char *bone, D4s at) {
    RKeyAts all = {0};
    EACH(D4, p, at) PUSH(k->mem, all, ((RKeyAt){.t = p.c[0], .at = {true, d3(p.c[1], p.c[2], p.c[3])}, .ease = EASE_SMOOTH}));
    keys(k, bone, all);
}
static void rock(Clips *k, const char *bone, Rocks at) {
    RKeyAts all = {0};
    EACH(Rock, p, at) PUSH(k->mem, all, ((RKeyAt){.t = p.t, .rot = {true, p.rot}, .at = {true, p.at}, .ease = EASE_SMOOTH}));
    keys(k, bone, all);
}
static bool begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }

/// The wheels that steer, so that all of them go round one middle, which lies in line with the hindmost axle: the inner one turns further.
static void steers(Clips *k, D2s at) {
    double back = -DBL_MAX, front = DBL_MAX;
    EACH(VehicleBone, b, k->craft->bones) if (begins(b.name, "hub_")) { back = most(back, b.at.c[1]); front = least(front, b.at.c[1]); }
    EACH(VehicleBone, b, k->craft->bones) if (begins(b.name, "hub_front") || begins(b.name, "hub_middle")) {
        D2s own_ = AGAIN(k->mem, at);
        for (size_t i = 0; i < own_.n; i++) {
            double t = tan(radians(AT(at, i).c[1]));
            AT(own_, i).c[1] = degrees(atan((back - b.at.c[1]) * t / (back - front - b.at.c[0] * t)));
        }
        plain(k, b.name, 2, 1., own_);
    }
}
static void steered(Clips *k) {
    clip(k, "steer", 3., true);
    D2s steer = THE(D2s, {{0., 0.}}, {{0.7, 30.}}, {{1.0, 30.}}, {{2.1, -30.}}, {{2.4, -30.}}, {{3., 0.}});
    D2s wheel = AGAIN(k->mem, steer);
    for (size_t j = 0; j < steer.n; j++) AT(wheel, j).c[1] = -AT(steer, j).c[1] * 9.;
    steers(k, steer);
    turn(k, "steering", wheel, EASE_SMOOTH);
}
static void rolls(Clips *k, double body) {
    clip(k, "drive", 2., true);
    EACH(VehicleBone, b, k->craft->bones) if (begins(b.name, "wheel_")) spin(k, b.name, 2., 3.);
    // Each wheel goes over its own bumps, and the body answers late and less.
    size_t i = 0;
    EACH(VehicleBone, b, k->craft->bones) if (begins(b.name, "hub_")) {
        double a = (double)(i++ * 7 % 5) * 0.21, w = 0.014 * body;
        D4s at = {0};
        for (int j = 0; j <= 10; j++) { double t = (double)j / 5.; PUSH(k->mem, at, ((D4){{t, 0., 0., w * 0.6 * power(sin((t + a) * PI), 2) + w * 0.4 * power(sin((t * 2. + a * 3.) * PI), 2)}})); }   // up only: under it is the road
        shift(k, b.name, at);
    }
    rock(k, "chassis", THE(Rocks, {0., {{0., 0., 0.}}, {{0., 0., 0.}}}, {0.5, {{0.25 * body, 0.35 * body, 0.}}, {{0., 0., 0.006 * body}}}, {1., {{-0.15 * body, 0.1, 0.}}, {{0., 0., -0.004 * body}}},
        {1.5, {{0.1, -0.35 * body, 0.}}, {{0., 0., 0.005 * body}}}, {2., {{0., 0., 0.}}, {{0., 0., 0.}}}));
    steered(k);
}
typedef struct { const char *bone; double deg; } Opened;
LIST(Opened, Openeds);
static void opens(Clips *k, const char *name, double seconds, Openeds what) {
    clip(k, name, seconds, false);
    EACH(Opened, o, what) turn(k, o.bone, THE(D2s, {{0., 0.}}, {{seconds * 0.75, o.deg * 1.04}}, {{seconds, o.deg}}), EASE_SMOOTH);
}

static void car(Clips *k, double tailgate) {
    rolls(k, 1.);
    opens(k, "open_doors", 1.2, THE(Openeds, {"door_front_l", -62.}, {"door_front_r", -62.}, {"door_rear_l", -60.}, {"door_rear_r", -60.}));
    opens(k, "open_bonnet", 1.4, THE(Openeds, {"bonnet", -52.}));
    opens(k, "open_tailgate", 1.4, THE(Openeds, {"tailgate", tailgate}));
}
static void hatchback(Clips *k) { car(k, 78.); }
static void pickup(Clips *k) { car(k, -92.); }
static void truck(Clips *k) {
    rolls(k, 1.3);
    opens(k, "open_doors", 1.3, THE(Openeds, {"door_l", -66.}, {"door_r", -66.}));
    opens(k, "open_cargo", 2.4, THE(Openeds, {"cargo_door_l", 178.}, {"cargo_door_r", 178.}));
    opens(k, "tip_cab", 3., THE(Openeds, {"cab", 48.}));
}
static void carrier(Clips *k) {
    rolls(k, 0.8);
    clip(k, "aim", 4., true);
    turn(k, "turret", THE(D2s, {{0., 0.}}, {{1.2, 48.}}, {{2., 48.}}, {{3.2, -35.}}, {{4., 0.}}), EASE_SMOOTH);
    turn(k, "gun", THE(D2s, {{0., 0.}}, {{1.2, -14.}}, {{2., -14.}}, {{3.2, 6.}}, {{4., 0.}}), EASE_SMOOTH);
    opens(k, "open_hatches", 1.6, THE(Openeds, {"hatch_commander", 112.}, {"hatch_driver", 112.}, {"hatch_front", 112.}, {"hatch_rear_l", 104.}, {"hatch_rear_r", 104.}));
    opens(k, "lower_ramp", 2.6, THE(Openeds, {"ramp", -113.}));
}
static void motorbike(Clips *k) {
    clip(k, "drive", 2., true);
    spin(k, "wheel_front", 2., 3.);
    spin(k, "wheel_rear", 2., 3.);
    shift(k, "slider", THE(D4s, {{0., 0., 0., 0.}}, {{0.5, 0., 0.008, 0.022}}, {{1., 0., 0., -0.004}}, {{1.5, 0., 0.005, 0.014}}, {{2., 0., 0., 0.}}));
    turn(k, "swingarm", THE(D2s, {{0., 0.}}, {{0.6, 1.6}}, {{1.1, -0.6}}, {{1.6, 1.1}}, {{2., 0.}}), EASE_SMOOTH);
    turn(k, "stand", THE(D2s, {{0., -72.}}, {{2., -72.}}), EASE_HOLD);
    clip(k, "steer", 3., true);
    turn(k, "fork", THE(D2s, {{0., 0.}}, {{0.8, 24.}}, {{2.2, -24.}}, {{3., 0.}}), EASE_SMOOTH);
    opens(k, "raise_stand", 0.7, THE(Openeds, {"stand", -72.}));
}
static void rowboat(Clips *k) {
    clip(k, "row", 2.4, true);
    // Out of the water and forward, in, a long pull, out again. The lock turns about z and the oar about y.
    D2s lock = THE(D2s, {{0., 34.}}, {{0.7, 34.}}, {{1.6, -30.}}, {{1.85, -32.}}, {{2.4, 34.}}), oar = THE(D2s, {{0., -6.}}, {{0.45, 6.}}, {{0.75, 9.}}, {{1.5, 9.}}, {{1.75, -6.}}, {{2.4, -6.}});
    plain(k, "rowlock_l", 2, -1., lock);
    plain(k, "oar_l", 1, 1., oar);
    plain(k, "rowlock_r", 2, 1., lock);
    plain(k, "oar_r", 1, -1., oar);
    rock(k, "hull", THE(Rocks, {0., {{0.8, 0., 0.}}, {{0., 0., 0.}}}, {0.8, {{-0.6, 0.4, 0.}}, {{0., -0.02, 0.008}}}, {1.6, {{0.4, -0.4, 0.}}, {{0., 0.02, 0.}}}, {2.4, {{0.8, 0., 0.}}, {{0., 0., 0.}}}));
    clip(k, "steer", 3., true);
    turn(k, "rudder", THE(D2s, {{0., 0.}}, {{0.8, 32.}}, {{2.2, -32.}}, {{3., 0.}}), EASE_SMOOTH);
}
static void ship(Clips *k) {
    clip(k, "sail", 6., true);
    rock(k, "hull", THE(Rocks, {0., {{0., 3., 0.}}, {{0., 0., 0.}}}, {1.5, {{1.1, 4.4, 0.}}, {{0., 0., 0.22}}}, {3., {{0., 5.6, 0.}}, {{0., 0., 0.}}}, {4.5, {{-1.1, 4.2, 0.}}, {{0., 0., -0.22}}}, {6., {{0., 3., 0.}}, {{0., 0., 0.}}}));
    for (int i = 1; i <= 3; i++) turn(k, craft_name(k->mem, "jib_%d", i), THE(D2s, {{0., 0.}}, {{1.5, 2. + i}}, {{3., 0.}}, {{4.5, -2.}}, {{6., 0.}}), EASE_SMOOTH);
    turn(k, "spanker", THE(D2s, {{0., 6.}}, {{3., 11.}}, {{6., 6.}}), EASE_SMOOTH);
    turn(k, "helm", THE(D2s, {{0., 0.}}, {{1.5, 25.}}, {{3., 0.}}, {{4.5, -25.}}, {{6., 0.}}), EASE_SMOOTH);
    turn(k, "rudder", THE(D2s, {{0., 0.}}, {{1.5, 4.}}, {{3., 0.}}, {{4.5, -4.}}, {{6., 0.}}), EASE_SMOOTH);
    clip(k, "brace_yards", 6., true);
    static const char *const MAST[] = {"fore", "main", "mizzen"}, *const YARD[] = {"lower", "top", "topgallant"};
    for (int i = 0; i < 3; i++) for (int y = 0; y < 3; y++) {
        double late = 0.3 * i;
        turn(k, craft_name(k->mem, "yard_%s_%s", MAST[i], YARD[y]), THE(D2s, {{0., 0.}}, {{1.4 + late, 32.}}, {{2.2 + late, 32.}}, {{4.2 + late, -32.}}, {{6., 0.}}), EASE_SMOOTH);
    }
    turn(k, "spanker", THE(D2s, {{0., 0.}}, {{1.8, -28.}}, {{4.5, 28.}}, {{6., 0.}}), EASE_SMOOTH);
    clip(k, "steer", 4., true);
    turn(k, "helm", THE(D2s, {{0., 0.}}, {{1., 200.}}, {{2., 0.}}, {{3., -200.}}, {{4., 0.}}), EASE_LINEAR);
    turn(k, "rudder", THE(D2s, {{0., 0.}}, {{1., 30.}}, {{2., 0.}}, {{3., -30.}}, {{4., 0.}}), EASE_SMOOTH);
    clip(k, "open_ports", 2., false);
    for (int i = 1; i <= 7; i++) { double t = 0.12 * i; both(k, craft_name(k->mem, "port_%d", i), THE(D2s, {{0., 0.}}, {{t, 0.}}, {{t + 0.8, -96.}}, {{2., -92.}}), EASE_SMOOTH); }
    opens(k, "open_doors", 1.4, THE(Openeds, {"cabin_door_l", 85.}, {"cabin_door_r", 85.}, {"fore_door_l", -85.}, {"fore_door_r", -85.}));
}
static void hovercraft(Clips *k) {
    clip(k, "drive", 2., true);
    spin(k, "propeller_l", 2., 6.);
    spin(k, "propeller_r", 2., 6.);
    spin(k, "radar", 2., 1.);
    rock(k, "hull", THE(Rocks, {0., {{0., 0., 0.}}, {{0., 0., 0.}}}, {0.6, {{0.4, 0.5, 0.}}, {{0., 0., 0.02}}}, {1.3, {{-0.3, -0.4, 0.}}, {{0., 0., -0.01}}}, {2., {{0., 0., 0.}}, {{0., 0., 0.}}}));
    clip(k, "steer", 3., true);
    for (int s = 0; s < 2; s++) for (int i = 1; i <= 3; i++) plain(k, craft_name(k->mem, "vane_%d_%s", i, s ? "r" : "l"), 2, 1., THE(D2s, {{0., 0.}}, {{0.8, 30.}}, {{2.2, -30.}}, {{3., 0.}}));
    turn(k, "steering", THE(D2s, {{0., 0.}}, {{0.8, 80.}}, {{2.2, -80.}}, {{3., 0.}}), EASE_SMOOTH);
    clip(k, "open_doors", 1.4, false);
    for (int s = 0; s < 2; s++) { double m = s ? -1. : 1.; shift(k, s ? "door_r" : "door_l", THE(D4s, {{0., 0., 0., 0.}}, {{0.35, 0.03 * m, 0.02, 0.}}, {{1.4, 0.03 * m, 0.98, 0.}})); }
}
static void spaceship(Clips *k) {
    opens(k, "open_canopy", 1.8, THE(Openeds, {"canopy", -58.}));
    clip(k, "raise_gear", 2.2, false);
    turn(k, "gear_l", THE(D2s, {{0., 0.}}, {{1.7, 88.}}), EASE_SMOOTH);
    turn(k, "gear_r", THE(D2s, {{0., 0.}}, {{1.7, 88.}}), EASE_SMOOTH);
    turn(k, "gear_front", THE(D2s, {{0., 0.}}, {{1.6, 88.}}), EASE_SMOOTH);
    D2s door = THE(D2s, {{0., 0.}}, {{1.5, 0.}}, {{2.2, 107.}});
    turn(k, "gear_door_l", door, EASE_SMOOTH);
    turn(k, "gear_door_r", door, EASE_SMOOTH);
    turn(k, "gear_front_door", door, EASE_SMOOTH);
    clip(k, "steer", 4., true);
    for (int s = 0; s < 2; s++) turn(k, s ? "flap_r" : "flap_l", THE(D2s, {{0., 0.}}, {{0.8, s ? -18. : 18.}}, {{1.6, 0.}}, {{2.4, 14.}}, {{3.2, -14.}}, {{4., 0.}}), EASE_SMOOTH);
    for (int s = 0; s < 2; s++) { double m = s ? -1. : 1.; turn(k, s ? "rudder_r" : "rudder_l", THE(D2s, {{0., 0.}}, {{0.8, 16. * m}}, {{1.6, 0.}}, {{2.4, 0.}}, {{3.2, -16. * m}}, {{4., 0.}}), EASE_SMOOTH); }
    for (int s = 0; s < 2; s++) turn(k, s ? "nozzle_r" : "nozzle_l", THE(D2s, {{0., 0.}}, {{1.6, 0.}}, {{2.4, 14.}}, {{3.2, -14.}}, {{4., 0.}}), EASE_SMOOTH);
    turn(k, "stick", THE(D2s, {{0., 0.}}, {{1.6, 0.}}, {{2.4, 12.}}, {{3.2, -12.}}, {{4., 0.}}), EASE_SMOOTH);
}

RClipRecipes vehicle_moves(Mem *mem, const Craft *b, const char *kind, RSpan span) {
    static const struct { const char *kind; void (*of)(Clips *); } ALL[] = {{"car", hatchback}, {"pickup", pickup}, {"truck", truck}, {"armoured", carrier}, {"motorbike", motorbike},
        {"rowboat", rowboat}, {"ship", ship}, {"hovercraft", hovercraft}, {"spaceship", spaceship}};
    Clips k = {.mem = mem, .craft = b, .span = span};
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (craft_is(ALL[i].kind, kind)) ALL[i].of(&k);
    if (!k.out.n) moves_rolling(&k, kind);
    return k.out.n ? k.out : fly_moves(mem, b, kind, span);
}

// ---- for the vehicles of other files (clips.h)
void moves_clip(Clips *k, const char *name, double seconds, bool looped) { clip(k, name, seconds, looped); }
void moves_turn(Clips *k, const char *bone, D2s at, REase how) { turn(k, bone, at, how); }
void moves_both(Clips *k, const char *bone, D2s at, REase how) { both(k, bone, at, how); }
void moves_spin(Clips *k, const char *bone, double seconds, double times) { spin(k, bone, seconds, times); }
void moves_shift(Clips *k, const char *bone, D4s at) { shift(k, bone, at); }
void moves_rock(Clips *k, const char *bone, Rocks at) { rock(k, bone, at); }
void moves_keys(Clips *k, const char *bone, RKeyAts all) { keys(k, bone, all); }
const VehicleBone *moves_bone(const Clips *k, const char *name) { return bone_of(k, name); }
void moves_steer(Clips *k) { steered(k); }
void moves_rolls(Clips *k, double body) { rolls(k, body); }
