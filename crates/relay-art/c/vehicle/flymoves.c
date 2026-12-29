// What aircraft do by themselves: fly and taxi, start their engines, steer, fold their wheels away, open what opens.
#include "vehicle/coat.h"
#include "vehicle/fly.h"

typedef const char *Name;
typedef struct { Mem *mem; const Craft *craft; RClipRecipes out; RSpan span; } Ways;

static Text said(Ways *k, const char *name) { return recipe_words(craft_name(k->mem, "%s", name)); }
static bool begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static void clip(Ways *k, const char *name, double seconds, bool looped) {
    PUSH(k->mem, k->out, ((RClipRecipe){.name = said(k, name), .seconds = {true, seconds}, .fps = 30., .looped = looped, .span = k->span}));
}
static void keys(Ways *k, const char *bone, RKeyAts all) {
    RActNoSpan act = {.a = {.is = ACT_KEY, .key = {.bone = said(k, bone), .keys = all}}, .b = {k->span}};
    PUSH(k->mem, LAST(k->out).acts, act);
}
/// Turned about its own hinge: (seconds, degrees). What it does not have does nothing.
static void turn(Ways *k, const char *bone, D2s at, REase how) {
    for (size_t i = 0; i < k->craft->bones.n; i++) {
        const VehicleBone *b = &AT(k->craft->bones, i);
        if (!craft_is(b->name, bone)) continue;
        RKeyAts all = {0};
        EACH(D2, p, at) PUSH(k->mem, all, ((RKeyAt){.t = p.c[0], .rot = {true, vehicle_about(b->about, p.c[1])}, .ease = how}));
        keys(k, bone, all);
        return;
    }
}
/// Both sides: the right's hinge is the mirror image, so the same number does the same there. `against`: the other way there, as ailerons go.
static void pair(Ways *k, const char *bone, D2s at, bool against) {
    turn(k, craft_name(k->mem, "%s_l", bone), at, EASE_SMOOTH);
    D2s other = AGAIN(k->mem, at);
    if (against) for (size_t i = 0; i < other.n; i++) AT(other, i).c[1] *= -1.;
    turn(k, craft_name(k->mem, "%s_r", bone), other, EASE_SMOOTH);
}
static D2s times(Ways *k, D2s at, double by) { D2s to = AGAIN(k->mem, at); for (size_t i = 0; i < to.n; i++) AT(to, i).c[1] *= by; return to; }
static void shift(Ways *k, const char *bone, D4s at) {
    bool is = false;
    EACH(VehicleBone, b, k->craft->bones) is |= craft_is(b.name, bone);
    if (!is) return;
    RKeyAts all = {0};
    EACH(D4, p, at) PUSH(k->mem, all, ((RKeyAt){.t = p.c[0], .at = {true, d3(p.c[1], p.c[2], p.c[3])}, .ease = EASE_SMOOTH}));
    keys(k, bone, all);
}
/// The whole of it: seconds, turned about x, y and z, and how much higher.
typedef struct { double t; D3 rot; double up; } Sway;
LIST(Sway, Sways);
static void sway(Ways *k, const char *bone, Sways at) {
    RKeyAts all = {0};
    EACH(Sway, p, at) PUSH(k->mem, all, ((RKeyAt){.t = p.t, .rot = {true, p.rot}, .at = {true, d3(0., 0., p.up)}, .ease = EASE_SMOOTH}));
    keys(k, bone, all);
}
/// All that spins, so many times round in the clip; those of the right side the other way round.
static void spins(Ways *k, const char *with, double seconds, double round) {
    EACH(VehicleBone, b, k->craft->bones) if (begins(b.name, with)) {
        size_t n = place(ceil(round * 4.));
        D2s at = {0};
        for (size_t i = 0; i <= n; i++) PUSH(k->mem, at, d2(seconds * (double)i / (double)n, 360. * round * (double)i / (double)n));
        turn(k, b.name, at, EASE_LINEAR);
    }
}
/// From rest, coughing first, to so many times round a second.
static void starts(Ways *k, const char *with, double seconds, double most_) {
    EACH(VehicleBone, b, k->craft->bones) if (begins(b.name, with)) {
        D2s at = {0};
        double deg = 0., was = 0.;
        size_t n = place(seconds * 15.);
        for (size_t i = 0; i <= n; i++) {
            double t = seconds * (double)i / (double)n, x = t / seconds;
            double v = most_ * 360. * (0.10 * ease(0., 0.12, x) + 0.90 * ease(0.22, 0.95, x) - 0.06 * ease(0.14, 0.18, x) * ease(0.26, 0.22, x));
            if (i) deg += (v + was) / 2. * seconds / (double)n;
            was = v;
            PUSH(k->mem, at, d2(t, deg));
        }
        turn(k, b.name, at, EASE_LINEAR);
    }
}

/// How a leg folds: by how many degrees, and what its lids do while it does and once it is up.
typedef struct { const char *bone; double deg, first; } Fold;   // `first`: when it begins, as a share of the whole
LIST(Fold, Folds);
/// What is folded away stays there all through a clip in the air.
static void held(Ways *k, Folds legs) { EACH(Fold, f, legs) turn(k, f.bone, THE(D2s, {{0., f.deg}}, {{2., f.deg}}), EASE_HOLD); }
static void folds(Ways *k, double seconds, Folds legs) {
    clip(k, "raise_gear", seconds, false);
    EACH(Fold, f, legs) turn(k, f.bone, THE(D2s, {{0., 0.}}, {{seconds * f.first, 0.}}, {{seconds * least(f.first + 0.62, 1.), f.deg}}, {{seconds, f.deg}}), EASE_SMOOTH);
}
/// A slow roll and climb such as the air gives.
static void airs(Ways *k, double much, double up) {
    clip(k, "fly", 2., true);
    sway(k, "hull", THE(Sways, {0., {{0., 0., 0.}}, 0.}, {0.5, {{0.5 * much, 0.9 * much, 0.}}, up}, {1., {{0., 0.2 * much, 0.}}, 0.2 * up}, {1.5, {{-0.4 * much, -0.8 * much, 0.}}, -up}, {2., {{0., 0., 0.}}, 0.}));
}
/// Over the ground on its wheels, its propeller turning over.
static void taxis(Ways *k, double much, const char *spun) {
    clip(k, "drive", 2., true);
    spins(k, "wheel_", 2., 2.);
    if (spun) spins(k, spun, 2., 5.);
    size_t i = 0;
    EACH(VehicleBone, b, k->craft->bones) if (begins(b.name, "hub_")) {
        double a = (double)(i++ * 7 % 5) * 0.21, w = 0.010 * much;
        D4s at = {0};
        for (int j = 0; j <= 10; j++) { double t = (double)j / 5.; PUSH(k->mem, at, ((D4){{t, 0., 0., w * power(sin((t + a) * PI), 2)}})); }
        shift(k, b.name, at);
    }
    sway(k, "hull", THE(Sways, {0., {{0., 0., 0.}}, 0.}, {0.5, {{0.15, 0.22, 0.}}, 0.006 * much}, {1., {{-0.1, 0.05, 0.}}, 0.}, {1.5, {{0.05, -0.2, 0.}}, 0.005 * much}, {2., {{0., 0., 0.}}, 0.}));
}
/// Rolled left and right, then up and down, then its nose left and right, all that belongs to it moving with the stick.
static void steers(Ways *k, double much) {
    D2s roll = THE(D2s, {{0., 0.}}, {{0.5, much}}, {{1.0, -much}}, {{1.5, 0.}}, {{5., 0.}}), pitch = THE(D2s, {{0., 0.}}, {{1.5, 0.}}, {{2.0, much}}, {{2.6, -much}}, {{3.1, 0.}}, {{5., 0.}}), yaw = THE(D2s, {{0., 0.}}, {{3.1, 0.}}, {{3.7, much}}, {{4.4, -much}}, {{5., 0.}});
    clip(k, "steer", 5., true);
    pair(k, "aileron", roll, true);
    pair(k, "aileron_low", roll, true);
    pair(k, "elevator", pitch, false);
    pair(k, "tail", times(k, pitch, 0.7), false);
    turn(k, "rudder", yaw, EASE_SMOOTH);
    pair(k, "rudder", yaw, true);
    pair(k, "nozzle", times(k, pitch, 0.14), false);
    turn(k, "hub_tail", times(k, yaw, 1.2), EASE_SMOOTH);
    // The stick goes over to one side and back to one: about y, then about x.
    FOR(Name, name, "stick", "stick_front", "stick_l", "stick_r", "yoke_l", "yoke_r") {
        bool is = false;
        EACH(VehicleBone, b, k->craft->bones) is |= craft_is(b.name, name);
        if (!is) continue;
        double by = 0.6;
        keys(k, name, KEPT(k->mem, RKeyAts, {.t = 0., .rot = {true, {{0., 0., 0.}}}, .ease = EASE_SMOOTH}, {.t = 0.5, .rot = {true, {{0., -much * by, 0.}}}, .ease = EASE_SMOOTH}, {.t = 1., .rot = {true, {{0., much * by, 0.}}}, .ease = EASE_SMOOTH},
            {.t = 1.5, .rot = {true, {{0., 0., 0.}}}, .ease = EASE_SMOOTH}, {.t = 2., .rot = {true, {{-much * by, 0., 0.}}}, .ease = EASE_SMOOTH}, {.t = 2.6, .rot = {true, {{much * by * 0.6, 0., 0.}}}, .ease = EASE_SMOOTH},
            {.t = 3.1, .rot = {true, {{0., 0., 0.}}}, .ease = EASE_SMOOTH}, {.t = 5., .rot = {true, {{0., 0., 0.}}}, .ease = EASE_SMOOTH}));
    }
}
static void opens(Ways *k, const char *name, double seconds, const char *bone, double deg, bool two) {
    D2s at = KEPT(k->mem, D2s, {{0., 0.}}, {{seconds * 0.75, deg * 1.03}}, {{seconds, deg}});
    if (name) clip(k, name, seconds, false);
    if (two) pair(k, bone, at, false); else turn(k, bone, at, EASE_SMOOTH);
}

static void biplane(Ways *k) {
    airs(k, 1.6, 0.03);
    spins(k, "propeller", 2., 9.);
    taxis(k, 1., "propeller");
    clip(k, "start_engine", 4., false);
    starts(k, "propeller", 4., 4.5);
    steers(k, 20.);
}
static void fighter(Ways *k) {
    Folds legs = KEPT(k->mem, Folds, {"gear_l", 84., 0.05}, {"gear_r", 84., 0.12}, {"gear_tail", 74., 0.2});
    airs(k, 1.2, 0.03);
    spins(k, "propeller", 2., 9.);
    held(k, legs);
    taxis(k, 1., "propeller");
    clip(k, "start_engine", 4., false);
    starts(k, "propeller", 4., 4.5);
    steers(k, 18.);
    opens(k, "lower_flaps", 2., "flap", -42., true);
    folds(k, 3., legs);
    clip(k, "open_canopy", 1.6, false);
    D4s back = THE(D4s, {{0., 0., 0., 0.}}, {{0.3, 0., 0.04, 0.02}}, {{1.6, 0., 0.78, -0.12}});
    shift(k, "canopy", back);
}
static void jet(Ways *k) {
    Folds legs = KEPT(k->mem, Folds, {"gear_l", 88., 0.}, {"gear_r", 88., 0.}, {"gear_front", 88., 0.}, {"gear_door_front_l", -92., 0.45}, {"gear_door_front_r", -92., 0.45}, {"gear_door_l", -94., 0.45}, {"gear_door_r", -94., 0.45});
    airs(k, 0.9, 0.03);
    held(k, legs);
    pair(k, "tail", THE(D2s, {{0., 0.}}, {{0.5, 2.}}, {{1.5, -2.}}, {{2., 0.}}), false);
    taxis(k, 1., NULL);
    steers(k, 20.);
    opens(k, "lower_flaps", 2., "flap", -35., true);
    folds(k, 3., legs);
    opens(k, "open_canopy", 2.2, "canopy", -48., false);
}
static void transport(Ways *k) {
    Folds legs = KEPT(k->mem, Folds, {"gear_l", 90., 0.}, {"gear_r", 90., 0.}, {"gear_front", 88., 0.}, {"gear_door_front_l", -88., 0.45}, {"gear_door_front_r", -88., 0.45}, {"gear_door_l", -96., 0.45}, {"gear_door_r", -96., 0.45});
    airs(k, 0.7, 0.05);
    spins(k, "propeller", 2., 8.);
    held(k, legs);
    taxis(k, 1.2, "propeller");
    clip(k, "start_engine", 5., false);
    starts(k, "propeller", 5., 4.);
    steers(k, 18.);
    opens(k, "lower_flaps", 2.4, "flap", -38., true);
    pair(k, "flap_out", THE(D2s, {{0., 0.}}, {{1.8, -39.}}, {{2.4, -38.}}), false);
    folds(k, 4., legs);
    opens(k, "open_doors", 1.6, "door", 95., true);
    opens(k, "lower_ramp", 4., "ramp", 16., false);
    turn(k, "ramp_door", THE(D2s, {{0., 0.}}, {{2.4, -24.}}, {{4., -24.}}), EASE_SMOOTH);
}
static void copter(Ways *k) {
    clip(k, "fly", 2., true);
    sway(k, "hull", THE(Sways, {0., {{4., 0., 0.}}, 0.}, {0.5, {{4.6, 1., 0.}}, 0.03}, {1., {{4.2, 0.2, 0.}}, 0.}, {1.5, {{3.6, -0.9, 0.}}, -0.03}, {2., {{4., 0., 0.}}, 0.}));
    spins(k, "rotor", 2., 7.);
    spins(k, "tail_rotor", 2., 13.);
    clip(k, "start_engine", 6., false);
    starts(k, "rotor", 6., 3.5);
    starts(k, "tail_rotor", 6., 6.5);
    steers(k, 14.);
    opens(k, "open_doors", 1.6, "door_front", 68., true);
    for (int s = 0; s < 2; s++) { double m = s ? -1. : 1.; shift(k, s ? "door_r" : "door_l", THE(D4s, {{0., 0., 0., 0.}}, {{0.35, 0.055 * m, 0.03, 0.}}, {{1.6, 0.03 * m, 1.42, 0.}})); }
}
static void airship(Ways *k) {
    clip(k, "fly", 4., true);
    sway(k, "hull", THE(Sways, {0., {{0., 0., 0.}}, 0.}, {1., {{0.5, 0.4, 0.}}, 0.10}, {2., {{0., 0., 0.}}, 0.}, {3., {{-0.5, -0.4, 0.}}, -0.10}, {4., {{0., 0., 0.}}, 0.}));
    spins(k, "propeller_", 4., 11.);
    clip(k, "start_engine", 5., false);
    starts(k, "propeller_", 5., 2.75);
    steers(k, 22.);
    turn(k, "rudder_low", THE(D2s, {{0., 0.}}, {{3.1, 0.}}, {{3.7, -22.}}, {{4.4, 22.}}, {{5., 0.}}), EASE_SMOOTH);
    turn(k, "steering", THE(D2s, {{0., 0.}}, {{3.1, 0.}}, {{3.7, 160.}}, {{4.4, -160.}}, {{5., 0.}}), EASE_SMOOTH);
    // Its engines lean to push it up or down.
    FOR(Name, pod, "pod_front", "pod_rear") pair(k, pod, THE(D2s, {{0., 0.}}, {{1.5, 0.}}, {{2.0, -40.}}, {{2.6, 40.}}, {{3.1, 0.}}, {{5., 0.}}), false);
    opens(k, "open_doors", 1.4, "door", 88., true);
}
static void balloon(Ways *k) {
    clip(k, "fly", 6., true);
    sway(k, "hull", THE(Sways, {0., {{0., 0., 0.}}, 0.}, {1.5, {{0.9, 0.7, 1.}}, 0.08}, {3., {{0., 0., 0.}}, 0.}, {4.5, {{-0.9, -0.7, -1.}}, -0.08}, {6., {{0., 0., 0.}}, 0.}));
    // The envelope is slower than what hangs under it.
    keys(k, "envelope", KEPT(k->mem, RKeyAts, {.t = 0., .rot = {true, {{0.5, 0.3, 0.}}}, .ease = EASE_SMOOTH}, {.t = 1.5, .rot = {true, {{-0.7, -0.5, 0.}}}, .ease = EASE_SMOOTH}, {.t = 3., .rot = {true, {{-0.5, -0.3, 0.}}}, .ease = EASE_SMOOTH},
        {.t = 4.5, .rot = {true, {{0.7, 0.5, 0.}}}, .ease = EASE_SMOOTH}, {.t = 6., .rot = {true, {{0.5, 0.3, 0.}}}, .ease = EASE_SMOOTH}));
}
static void drone(Ways *k) {
    clip(k, "fly", 2., true);
    sway(k, "hull", THE(Sways, {0., {{6., 0., 0.}}, 0.}, {0.5, {{7., 1.6, 0.}}, 0.006}, {1., {{5.5, 0., 0.}}, 0.}, {1.5, {{6.5, -1.6, 0.}}, -0.006}, {2., {{6., 0., 0.}}, 0.}));
    spins(k, "propeller_", 2., 13.);
    // What it looks with stays level.
    keys(k, "camera", KEPT(k->mem, RKeyAts, {.t = 0., .rot = {true, {{-6., 0., 0.}}}, .ease = EASE_SMOOTH}, {.t = 0.5, .rot = {true, {{-7., -1.6, 0.}}}, .ease = EASE_SMOOTH}, {.t = 1., .rot = {true, {{-5.5, 0., 0.}}}, .ease = EASE_SMOOTH},
        {.t = 1.5, .rot = {true, {{-6.5, 1.6, 0.}}}, .ease = EASE_SMOOTH}, {.t = 2., .rot = {true, {{-6., 0., 0.}}}, .ease = EASE_SMOOTH}));
    clip(k, "start_engine", 2., false);
    starts(k, "propeller_", 2., 6.5);
    clip(k, "look", 4., true);
    turn(k, "gimbal", THE(D2s, {{0., 0.}}, {{0.8, 38.}}, {{1.4, 38.}}, {{2.6, -38.}}, {{3.2, -38.}}, {{4., 0.}}), EASE_SMOOTH);
    turn(k, "camera", THE(D2s, {{0., 0.}}, {{0.8, 25.}}, {{1.4, 60.}}, {{2.6, 20.}}, {{3.2, 60.}}, {{4., 0.}}), EASE_SMOOTH);
    clip(k, "fold", 2.4, false);
    pair(k, "arm_front", THE(D2s, {{0., 0.}}, {{1.4, 113.}}, {{2.4, 113.}}), false);
    pair(k, "arm_rear", THE(D2s, {{0., 0.}}, {{0.9, 0.}}, {{2.4, -112.}}), false);
    shift(k, "hull", THE(D4s, {{0., 0., 0., 0.}}, {{0.9, 0., 0., 0.004}}, {{2.4, 0., 0., 0.03}}));
}

RClipRecipes fly_moves(Mem *mem, const Craft *b, const char *kind, RSpan span) {
    static const struct { const char *kind; void (*of)(Ways *); } ALL[] = {{"biplane", biplane}, {"fighter", fighter}, {"jet", jet}, {"transport", transport}, {"helicopter", copter}, {"airship", airship}, {"balloon", balloon}, {"drone", drone}};
    Ways k = {.mem = mem, .craft = b, .span = span};
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (craft_is(ALL[i].kind, kind)) ALL[i].of(&k);
    return k.out;
}
