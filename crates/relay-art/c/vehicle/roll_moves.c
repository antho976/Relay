// What goes on tracks, rails, spokes and pedals does by itself. Every wheel turns as far as the ground goes by under it, so that one
// clip played as fast as the vehicle goes slides nowhere; rods, rams and links are solved, not guessed.
#include "vehicle/roll.h"

static double turned(D2 a) { return atan2(a.c[1], a.c[0]); }
static D2 less(D2 a, D2 b) { return d2(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
static D2 plus(D2 a, D2 b) { return d2(a.c[0] + b.c[0], a.c[1] + b.c[1]); }
static D2 spun(D2 a, double by) { return d2(a.c[0] * cos(by) - a.c[1] * sin(by), a.c[0] * sin(by) + a.c[1] * cos(by)); }
/// A bone's place seen from its left: (y, z).
static D2 flat(const Clips *k, const char *bone) { const VehicleBone *b = moves_bone(k, bone); return b ? d2(b->at.c[1], b->at.c[2]) : d2(0., 0.); }
static double wrapped(double a) { return a - TAU * round(a / TAU); }
/// The place that is `r` from `a` and `s` from `b`, on the side where `near` is.
static D2 joined(D2 a, double r, D2 b, double s, D2 near) {
    D2 d = less(b, a);
    double l = hypot(d.c[0], d.c[1]), x = (l * l + r * r - s * s) / (2. * l), h = sqrt(most(r * r - x * x, 0.));
    D2 u = d2(d.c[0] / l, d.c[1] / l), p = d2(a.c[0] + u.c[0] * x - u.c[1] * h, a.c[1] + u.c[1] * x + u.c[0] * h), q = d2(a.c[0] + u.c[0] * x + u.c[1] * h, a.c[1] + u.c[1] * x - u.c[0] * h);
    D2 m = less(p, near), n = less(q, near);
    return hypot(m.c[0], m.c[1]) <= hypot(n.c[0], n.c[1]) ? p : q;
}
static double apart(D2 a, D2 b) { return hypot(a.c[0] - b.c[0], a.c[1] - b.c[1]); }

static void swings(Clips *k, const char *name, double seconds, const char *bone, double deg) {
    moves_clip(k, name, seconds, false);
    moves_turn(k, bone, THE(D2s, {{0., 0.}}, {{seconds * 0.75, deg * 1.03}}, {{seconds, deg}}), EASE_SMOOTH);
}
static void also(Clips *k, double seconds, const char *bone, double deg) { moves_turn(k, bone, THE(D2s, {{0., 0.}}, {{seconds * 0.75, deg * 1.03}}, {{seconds, deg}}), EASE_SMOOTH); }
static void sway(Clips *k, const char *bone, double seconds, double much, double lift) {
    double q = seconds / 4.;
    moves_rock(k, bone, THE(Rocks, {0., {{0., 0., 0.}}, {{0., 0., 0.}}}, {q, {{0.3 * much, 0.4 * much, 0.}}, {{0., 0., lift}}}, {q * 2., {{-0.2 * much, 0., 0.}}, {{0., 0., 0.}}}, {q * 3., {{0.15 * much, -0.4 * much, 0.}}, {{0., 0., lift}}}, {seconds, {{0., 0., 0.}}, {{0., 0., 0.}}}));
}
/// To the left, to the right, back.
static D2s about_both(Mem *mem, double deg) { return KEPT(mem, D2s, {{0., 0.}}, {{0.8, deg}}, {{1.1, deg}}, {{2.2, -deg}}, {{2.5, -deg}}, {{3.2, 0.}}); }
static void each_wheel(Clips *k, const char *with, double seconds, double times) {
    EACH(VehicleBone, b, k->craft->bones) if (!strncmp(b.name, with, strlen(with))) moves_spin(k, b.name, seconds, times);
}

// ---- tracks
static void tank(Clips *k) {
    Mem *mem = k->mem;
    // 26 links of 0.16 m are 4.16 m: the sprocket's thirteen teeth twice round, and the road wheels too, to a fortieth.
    FOR(int, way, 0, 1) {
        moves_clip(k, way ? "steer" : "drive", 2., true);
        FOR(int, s, 0, 1) {
            const char *side = s ? "r" : "l";
            int to = way && !s ? -1 : 1;
            track_run(k, side, 2., 26 * to);
            moves_spin(k, craft_name(mem, "wheel_drive_%s", side), 2., 2. * to);
            moves_spin(k, craft_name(mem, "wheel_idler_%s", side), 2., 2. * to);
            for (int i = 1; i <= 7; i++) moves_spin(k, craft_name(mem, "wheel_%d_%s", i, side), 2., 2. * to);
            for (int i = 1; i <= 3; i++) moves_spin(k, craft_name(mem, "wheel_top_%d_%s", i, side), 2., 7. * to);
        }
        sway(k, "chassis", 2., way ? 0.3 : 0.7, 0.006);
    }
    moves_clip(k, "aim", 5., true);
    moves_turn(k, "turret", THE(D2s, {{0., 0.}}, {{1.5, 52.}}, {{2.3, 52.}}, {{4., -30.}}, {{5., 0.}}), EASE_SMOOTH);
    moves_turn(k, "gun", THE(D2s, {{0., 0.}}, {{1.5, -12.}}, {{2.3, -12.}}, {{4., 5.}}, {{5., 0.}}), EASE_SMOOTH);
    moves_turn(k, "sight", THE(D2s, {{0., 0.}}, {{0.8, 70.}}, {{2.3, 20.}}, {{3., -60.}}, {{5., 0.}}), EASE_SMOOTH);
    moves_turn(k, "machine_gun", THE(D2s, {{0., 0.}}, {{1.2, -40.}}, {{3.2, 45.}}, {{5., 0.}}), EASE_SMOOTH);
    moves_clip(k, "fire", 1.4, false);
    moves_shift(k, "gun", THE(D4s, {{0., 0., 0., 0.}}, {{0.06, 0., 0.24, 0.}}, {{0.16, 0., 0.22, 0.}}, {{0.7, 0., 0., 0.}}, {{1.4, 0., 0., 0.}}));
    moves_rock(k, "chassis", THE(Rocks, {0., {{0., 0., 0.}}, {{0., 0., 0.}}}, {0.10, {{-1.6, 0., 0.}}, {{0., 0.05, 0.}}}, {0.45, {{0.7, 0., 0.}}, {{0., -0.01, 0.}}}, {0.85, {{-0.25, 0., 0.}}, {{0., 0., 0.}}}, {1.4, {{0., 0., 0.}}, {{0., 0., 0.}}}));
    swings(k, "open_hatches", 1.6, "hatch_driver", 100.);
    also(k, 1.6, "hatch_commander", 100.);
    also(k, 1.6, "hatch_loader", 100.);
}

/// The digger's arm: how far its boom, its stick and its bucket are turned from where they rest, all else from that.
typedef struct { double boom, stick, bucket; } Arm;
typedef struct { D2 foot, elbow, wrist, knee, heel, knuckle; } Pins;
typedef enum { ON_HOUSE, ON_BOOM, ON_STICK, ON_ROCKER } On;
typedef struct { Arm a; double rocker, link; const Pins *p; } Posed;
static Posed posed(const Pins *p, Arm a) {
    D2 heel = plus(p->wrist, spun(less(p->heel, p->wrist), a.bucket));
    // Seen from the stick, the rocker's end is where both its own length and the link's reach.
    D2 end = joined(p->knee, apart(p->knee, p->knuckle), heel, apart(p->knuckle, p->heel), plus(p->knee, spun(less(p->knuckle, p->knee), a.bucket * 0.8)));
    double rocker = wrapped(turned(less(end, p->knee)) - turned(less(p->knuckle, p->knee))), link = wrapped(turned(less(heel, end)) - turned(less(p->heel, p->knuckle)));
    return (Posed){a, rocker, wrapped(link - rocker), p};
}
static double facing(const Posed *k, On on) { return on == ON_HOUSE ? 0. : on == ON_BOOM ? k->a.boom : on == ON_STICK ? k->a.boom + k->a.stick : k->a.boom + k->a.stick + k->rocker; }
static D2 standing(const Posed *k, On on, D2 q) {
    if (on == ON_ROCKER) q = plus(k->p->knee, spun(less(q, k->p->knee), k->rocker));
    if (on == ON_ROCKER || on == ON_STICK) q = plus(k->p->elbow, spun(less(q, k->p->elbow), k->a.stick));
    return on == ON_HOUSE ? q : plus(k->p->foot, spun(less(q, k->p->foot), k->a.boom));
}
const char *const DIGGER_ARM[13] = {"boom", "stick", "bucket", "rocker", "link", "boom_barrel_l", "boom_rod_l", "boom_barrel_r", "boom_rod_r", "stick_barrel", "stick_rod", "bucket_barrel", "bucket_rod"};
static D2 side_on(const Craft *b, const char *bone) { D3 p = craft_at(b, bone); return d2(p.c[1], p.c[2]); }
void digger_posed(const Craft *b, double boom, double stick, double bucket, double out[13]) {
    static const On ENDS[4][2] = {{ON_HOUSE, ON_BOOM}, {ON_HOUSE, ON_BOOM}, {ON_BOOM, ON_STICK}, {ON_STICK, ON_ROCKER}};
    Pins p = {side_on(b, "boom"), side_on(b, "stick"), side_on(b, "bucket"), side_on(b, "rocker"), digger_heel(), side_on(b, "link")};
    Posed w = posed(&p, (Arm){radians(boom), radians(stick), radians(bucket)});
    double turn[5] = {w.a.boom, w.a.stick, w.a.bucket, w.rocker, w.link};
    for (size_t i = 0; i < 5; i++) out[i] = degrees(turn[i]);
    for (size_t r = 0; r < 4; r++) {
        // A ram points from where its barrel is held to where its rod is, wherever those two have gone.
        D2 a = side_on(b, DIGGER_ARM[5 + r * 2]), c = side_on(b, DIGGER_ARM[6 + r * 2]);
        double by = wrapped(turned(less(standing(&w, ENDS[r][1], c), standing(&w, ENDS[r][0], a))) - turned(less(c, a)));
        for (size_t e = 0; e < 2; e++) out[5 + r * 2 + e] = degrees(wrapped(by - facing(&w, ENDS[r][e])));
    }
}
static void works(Clips *k, const char *name, double seconds, bool looped, D4s at) {
    // `at`: (seconds, boom, stick, bucket) in degrees; between them as smooth as a hand on the sticks.
    moves_clip(k, name, seconds, looped);
    RKeyAts all[13] = {0};
    size_t n = place(round(seconds * 8.));
    for (size_t i = 0; i <= n; i++) {
        double t = seconds * (double)i / (double)n, turn[13];
        size_t j = 0;
        while (j + 2 < at.n && AT(at, j + 1).c[0] < t) j++;
        D4 u = AT(at, j), v = AT(at, j + 1);
        double s = ease(u.c[0], v.c[0], t);
        digger_posed(k->craft, mix(u.c[1], v.c[1], s), mix(u.c[2], v.c[2], s), mix(u.c[3], v.c[3], s), turn);
        for (size_t c = 0; c < 13; c++) PUSH(k->mem, all[c], ((RKeyAt){.t = t, .rot = {true, d3(turn[c], 0., 0.)}, .ease = EASE_LINEAR}));
    }
    for (size_t c = 0; c < 13; c++) moves_keys(k, DIGGER_ARM[c], all[c]);
}
static void digger(Clips *k) {
    Mem *mem = k->mem;
    // Twelve links of 0.19 m: once round a sprocket of twelve teeth.
    FOR(int, way, 0, 1) {
        moves_clip(k, way ? "steer" : "drive", 2., true);
        FOR(int, s, 0, 1) {
            const char *side = s ? "r" : "l";
            int to = way && !s ? -1 : 1;
            track_run(k, side, 2., 12 * to);
            FOR(int, w, 0, 1) moves_spin(k, craft_name(mem, w ? "wheel_idler_%s" : "wheel_drive_%s", side), 2., to);
            for (int i = 1; i <= 8; i++) moves_spin(k, craft_name(mem, "wheel_%d_%s", i, side), 2., 4. * to);
            for (int i = 1; i <= 2; i++) moves_spin(k, craft_name(mem, "wheel_top_%d_%s", i, side), 2., 5. * to);
        }
        moves_rock(k, "house", THE(Rocks, {0., {{0., 0., 0.}}, {{0., 0., 0.}}}, {0.5, {{0.35, 0.2, 0.}}, {{0., 0., 0.004}}}, {1., {{-0.3, 0., 0.}}, {{0., 0., 0.}}}, {1.5, {{0.25, -0.2, 0.}}, {{0., 0., 0.004}}}, {2., {{0., 0., 0.}}, {{0., 0., 0.}}}));
    }
    // Out and down, through the ground, curled and up, round to the side, out, back.
    D4s dig = KEPT(mem, D4s, {{0., 0., 0., 0.}}, {{1.2, 4., -38., -20.}}, {{1.9, 15., -36., -10.}}, {{3.2, 10., 8., 52.}}, {{4.2, -16., 4., 62.}}, {{5.6, -16., -10., 58.}}, {{6.6, -14., -22., -32.}}, {{8.4, 0., 0., 0.}});
    works(k, "dig", 8.4, true, dig);
    moves_turn(k, "house", THE(D2s, {{0., 0.}}, {{4., 0.}}, {{5.6, 80.}}, {{6.7, 80.}}, {{8.2, 0.}}, {{8.4, 0.}}), EASE_SMOOTH);
    moves_turn(k, "stick_l", THE(D2s, {{0., 0.}}, {{1., -12.}}, {{2.6, 14.}}, {{4., 0.}}, {{5., 10.}}, {{7., -10.}}, {{8.4, 0.}}), EASE_SMOOTH);
    moves_turn(k, "stick_r", THE(D2s, {{0., 0.}}, {{1., 12.}}, {{2.6, -8.}}, {{4., -12.}}, {{6., 10.}}, {{8.4, 0.}}), EASE_SMOOTH);
    moves_clip(k, "swing", 6., true);
    moves_turn(k, "house", THE(D2s, {{0., 0.}}, {{1.6, 90.}}, {{2.1, 90.}}, {{4.6, -90.}}, {{5., -88.}}, {{6., 0.}}), EASE_SMOOTH);
    swings(k, "open_door", 1.2, "door_l", 95.);
}

// ---- rails
/// How far its bogies turn in a bend, and what hangs between them.
static void bends(Clips *k, double deg) {
    moves_clip(k, "steer", 3.2, true);
    D2s a = about_both(k->mem, deg), b = about_both(k->mem, -deg);
    moves_turn(k, "bogie_front", a, EASE_SMOOTH);
    moves_turn(k, "bogie_rear", b, EASE_SMOOTH);
    moves_turn(k, "coupler_front", b, EASE_SMOOTH);
    moves_turn(k, "coupler_rear", a, EASE_SMOOTH);
}
static void locomotive(Clips *k) {
    Mem *mem = k->mem;
    moves_clip(k, "drive", 2., true);
    each_wheel(k, "wheel_drive_", 2., 2.);
    each_wheel(k, "wheel_front_", 2., 4.);
    each_wheel(k, "wheel_tender_", 2., 3.);
    D2 axle = flat(k, "wheel_drive_2");
    FOR(int, s, 0, 1) {
        const char *n = s ? "r" : "l";
        const char *rod = craft_name(mem, "main_rod_%s", n), *head = craft_name(mem, "crosshead_%s", n), *small = craft_name(mem, "valve_rod_%s", n), *rock = craft_name(mem, "valve_link_%s", n);
        D2 pin = less(flat(k, rod), axle), h = flat(k, head), lead = less(flat(k, small), axle), pivot = flat(k, rock), foot = d2(pivot.c[0], pivot.c[1] - 0.46);
        double run = apart(plus(axle, pin), h), arm = apart(plus(axle, lead), foot), rest = turned(less(h, plus(axle, pin))), low = turned(less(foot, plus(axle, lead)));
        RKeyAts couple = {0}, drives = {0}, slides = {0}, leads = {0}, rocks = {0}, valve = {0};
        size_t many = 48;
        for (size_t i = 0; i <= many; i++) {
            double t = 2. * (double)i / (double)many, a = 2. * TAU * (double)i / (double)many;
            D2 p = spun(pin, a), at = plus(axle, p), l = plus(axle, spun(lead, a));
            // The crosshead stays on its level, the rod's length away; the little rod's foot on the link's own round.
            D2 x = d2(at.c[0] - sqrt(most(run * run - power(at.c[1] - h.c[1], 2), 0.)), h.c[1]), f = joined(pivot, 0.46, l, arm, foot);
            RKeyAt key = {.t = t, .ease = EASE_LINEAR};
            key.at = (typeof(key.at)){true, d3(0., p.c[0] - pin.c[0], p.c[1] - pin.c[1])};
            PUSH(mem, couple, key);
            key.rot = (typeof(key.rot)){true, d3(degrees(wrapped(turned(less(x, at)) - rest)), 0., 0.)};
            PUSH(mem, drives, key);
            key.at = (typeof(key.at)){true, d3(0., l.c[0] - axle.c[0] - lead.c[0], l.c[1] - axle.c[1] - lead.c[1])};
            key.rot.v = d3(degrees(wrapped(turned(less(f, l)) - low)), 0., 0.);
            PUSH(mem, leads, key);
            PUSH(mem, slides, ((RKeyAt){.t = t, .at = {true, d3(0., x.c[0] - h.c[0], 0.)}, .ease = EASE_LINEAR}));
            double tilt = wrapped(turned(less(f, pivot)) - turned(less(foot, pivot)));
            PUSH(mem, rocks, ((RKeyAt){.t = t, .rot = {true, d3(degrees(tilt), 0., 0.)}, .ease = EASE_LINEAR}));
            PUSH(mem, valve, ((RKeyAt){.t = t, .at = {true, d3(0., -0.17 * tilt, 0.)}, .ease = EASE_LINEAR}));
        }
        moves_keys(k, craft_name(mem, "coupling_rod_%s", n), couple);
        moves_keys(k, rod, drives);
        moves_keys(k, head, slides);
        moves_keys(k, small, leads);
        moves_keys(k, rock, rocks);
        moves_keys(k, craft_name(mem, "valve_%s", n), valve);
    }
    bends(k, 5.);
    moves_turn(k, "tender", about_both(mem, -8.), EASE_SMOOTH);
    swings(k, "open_doors", 1.6, "smoke_door", 115.);
    also(k, 1.6, "fire_door", 95.);
    moves_clip(k, "work_levers", 2.4, true);
    moves_turn(k, "throttle", THE(D2s, {{0., 0.}}, {{0.8, 35.}}, {{1.6, 35.}}, {{2.4, 0.}}), EASE_SMOOTH);
    moves_turn(k, "reverser", THE(D2s, {{0., 0.}}, {{1.0, -24.}}, {{1.8, 10.}}, {{2.4, 0.}}), EASE_SMOOTH);
}
static void rolling(Clips *k, double deg) {
    // Four turns of wheels 0.92 m high are 11.56 m.
    moves_clip(k, "drive", 2., true);
    each_wheel(k, "wheel_", 2., 4.);
    sway(k, "chassis", 2., 0.35, 0.002);
    bends(k, deg);
}
static void slides(Clips *k, const char *bone, double seconds, double out, double along) {
    const VehicleBone *b = moves_bone(k, bone);
    if (!b) return;
    double s = b->at.c[0] < 0. ? -out : out;
    moves_shift(k, bone, KEPT(k->mem, D4s, {{0., 0., 0., 0.}}, {{seconds * 0.25, s, 0., 0.}}, {{seconds, s, along, 0.}}));
}
static void train(Clips *k) {
    rolling(k, 6.);
    moves_clip(k, "open_doors", 1.8, false);
    FOR(int, d, 0, 1) FOR(int, i, 1, 2) FOR(int, s, 0, 1) slides(k, craft_name(k->mem, "door_%s_%d_%s", d ? "rear" : "front", i, s ? "r" : "l"), 1.8, 0.055, i == 1 ? -0.68 : 0.68);
    if (!moves_bone(k, "throttle")) return;
    moves_clip(k, "work_levers", 2.4, true);
    moves_turn(k, "throttle", THE(D2s, {{0., 0.}}, {{0.8, 28.}}, {{1.6, -20.}}, {{2.4, 0.}}), EASE_SMOOTH);
}
static void coach(Clips *k) {
    rolling(k, 5.5);
    moves_clip(k, "open_doors", 1.4, false);
    FOR(double, s, 0., 1.) FOR(int, d, 0, 1) also(k, 1.4, craft_name(k->mem, "door_%s_%s", d ? "rear" : "front", s > 0. ? "r" : "l"), -88.);
    also(k, 1.4, "door_end_front", -86.);
    also(k, 1.4, "door_end_rear", 86.);
}
static void wagon(Clips *k) {
    rolling(k, 4.);
    moves_clip(k, "open_doors", 2.6, false);
    FOR(int, s, 0, 1) moves_shift(k, s ? "door_r" : "door_l", THE(D4s, {{0., 0., 0., 0.}}, {{2.2, 0., 2.18, 0.}}, {{2.35, 0., 2.13, 0.}}, {{2.6, 0., 2.15, 0.}}));
    swings(k, "brake", 1.8, "brake", 540.);
}
static void minecart(Clips *k) {
    moves_clip(k, "drive", 2., true);
    each_wheel(k, "wheel_", 2., 4.);
    moves_rock(k, "tub", THE(Rocks, {0., {{0., 0., 0.}}, {{0., 0., 0.}}}, {0.25, {{0., 0.6, 0.}}, {{0., 0., 0.}}}, {0.5, {{0., 0., 0.}}, {{0., 0., 0.}}}, {1.1, {{0., 0.9, 0.}}, {{0., 0., 0.}}}, {1.35, {{0., 0., 0.}}, {{0., 0., 0.}}}, {2., {{0., 0., 0.}}, {{0., 0., 0.}}}));
    moves_clip(k, "tip", 3., false);
    moves_turn(k, "catch", THE(D2s, {{0., 0.}}, {{0.4, -55.}}, {{3., -55.}}), EASE_SMOOTH);
    moves_turn(k, "tub", THE(D2s, {{0., 0.}}, {{0.4, 0.}}, {{1.6, 84.}}, {{1.8, 78.}}, {{3., 80.}}), EASE_SMOOTH);
    // What was in it slides out along its side and lies beside the rails, told as the tub sees it, which lies on its side by then.
    const VehicleBone *tub = moves_bone(k, "tub"), *load = moves_bone(k, "load");
    if (!tub || !load) return;
    double a = radians(80.);
    D3 rest = dsub(load->at, tub->at), to = dsub(d3(1.42, 0., 0.03), tub->at);
    D3 lies = dsub(d3(to.c[0] * cos(a) - to.c[2] * sin(a), 0., to.c[0] * sin(a) + to.c[2] * cos(a)), rest);
    moves_rock(k, "load", KEPT(k->mem, Rocks, {0., {{0., 0., 0.}}, {{0., 0., 0.}}}, {1.2, {{0., 0., 0.}}, {{0., 0., 0.}}}, {1.65, {{0., -6., 0.}}, {{0.03, 0., 0.42}}}, {2.0, {{0., -80., 0.}}, lies}, {3., {{0., -80., 0.}}, lies}));
}

// ---- a horse
static void carriage(Clips *k) {
    Mem *mem = k->mem;
    // Four turns of the great wheels are five of the small ones, at a trot.
    moves_clip(k, "drive", 4., true);
    FOR(int, s, 0, 1) { moves_spin(k, s ? "wheel_rear_r" : "wheel_rear_l", 4., 4.); moves_spin(k, s ? "wheel_front_r" : "wheel_front_l", 4., 5.); }
    sway(k, "chassis", 4., 0.6, 0.004);
    D2s nod = {0};
    for (int i = 0; i <= 32; i++) PUSH(mem, nod, d2(i * 0.125, i % 2 ? -0.8 : 0.));
    moves_turn(k, "shafts", nod, EASE_SMOOTH);
    moves_clip(k, "steer", 3.2, true);
    moves_turn(k, "steer", about_both(mem, 32.), EASE_SMOOTH);
    moves_clip(k, "open_doors", 1.3, false);
    also(k, 1.3, "door_l", 82.);
    also(k, 1.3, "door_r", 82.);
}
static void cart(Clips *k) {
    moves_clip(k, "drive", 2., true);
    each_wheel(k, "wheel_", 2., 1.);
    moves_turn(k, "prop", THE(D2s, {{0., 80.}}, {{2., 80.}}), EASE_HOLD);
    moves_rock(k, "chassis", THE(Rocks, {0., {{0., 0., 0.}}, {{0., 0., 0.}}}, {0.5, {{0.7, 0.5, 0.}}, {{0., 0., 0.}}}, {1., {{0., 0., 0.}}, {{0., 0., 0.}}}, {1.5, {{0.7, -0.5, 0.}}, {{0., 0., 0.}}}, {2., {{0., 0., 0.}}, {{0., 0., 0.}}}));
    swings(k, "open_tailboard", 1., "tailboard", -100.);
    swings(k, "raise_prop", 0.8, "prop", 80.);
}

// ---- pedals, fields, streets
static void bicycle(Clips *k) {
    Mem *mem = k->mem;
    // Two turns of the cranks are five of the wheels, as its teeth are. The pedals stay level.
    moves_clip(k, "drive", 2., true);
    moves_spin(k, "cranks", 2., 2.);
    moves_spin(k, "pedal_l", 2., -2.);
    moves_spin(k, "pedal_r", 2., -2.);
    moves_spin(k, "wheel_front", 2., 5.);
    moves_spin(k, "wheel_rear", 2., 5.);
    moves_turn(k, "stand", THE(D2s, {{0., 78.}}, {{2., 78.}}), EASE_HOLD);
    moves_turn(k, "chassis", THE(D2s, {{0., 0.}}, {{2., 0.}}), EASE_HOLD);
    moves_clip(k, "steer", 3.2, true);
    moves_turn(k, "steer", about_both(mem, 32.), EASE_SMOOTH);
    swings(k, "raise_stand", 0.7, "stand", 78.);
}
static void tractor(Clips *k) {
    Mem *mem = k->mem;
    // The wheels before are two thirds as high as those behind.
    moves_clip(k, "drive", 2., true);
    FOR(int, s, 0, 1) { moves_spin(k, s ? "wheel_rear_r" : "wheel_rear_l", 2., 2.); moves_spin(k, s ? "wheel_front_r" : "wheel_front_l", 2., 3.); }
    moves_turn(k, "axle_front", THE(D2s, {{0., 0.}}, {{0.5, 2.}}, {{1.2, -1.6}}, {{2., 0.}}), EASE_SMOOTH);
    moves_spin(k, "beacon", 2., 2.);
    moves_clip(k, "steer", 3.2, true);
    // Both turn about one middle, in line with the axle behind: the inner one further.
    D2s wheel = about_both(mem, 38.);
    FOR(int, s, 0, 1) {
        D2s own = about_both(mem, 38.);
        const VehicleBone *b = moves_bone(k, s ? "hub_front_r" : "hub_front_l");
        if (!b) continue;
        for (size_t i = 0; i < own.n; i++) { double t = tan(radians(AT(wheel, i).c[1])), l = 2.35; AT(own, i).c[1] = (s ? -1. : 1.) * degrees(atan(l * t / (l - b->at.c[0] * t))); }
        moves_turn(k, b->name, own, EASE_SMOOTH);
    }
    EACH(D2, p, wheel) AT(wheel, p_i).c[1] = -p.c[1] * 9.;
    moves_turn(k, "steering", wheel, EASE_SMOOTH);
    moves_clip(k, "open_doors", 1.2, false);
    also(k, 1.2, "door_l", 72.);
    also(k, 1.2, "door_r", 72.);
    // The arms rise, the strut over them with their ends.
    moves_clip(k, "raise_lift", 2., false);
    also(k, 2., "lift", 24.);
    also(k, 2., "top_link", 27.);
    moves_turn(k, "stick", THE(D2s, {{0., 0.}}, {{0.3, -14.}}, {{1.5, -14.}}, {{2., 0.}}), EASE_SMOOTH);
    moves_clip(k, "work", 2., true);
    moves_spin(k, "shaft", 2., 9.);
    moves_spin(k, "beacon", 2., 2.);
}
static void bus(Clips *k) {
    moves_rolls(k, 0.8);
    moves_clip(k, "open_doors", 1.7, false);
    FOR(int, d, 0, 1) FOR(int, i, 1, 2) {
        const char *b = craft_name(k->mem, "door_%s_%d", d ? "middle" : "front", i);
        double s = i == 1 ? 1. : -1.;
        moves_rock(k, b, THE(Rocks, {0., {{0., 0., 0.}}, {{0., 0., 0.}}}, {0.4, {{0., 0., 8. * s}}, {{-0.05, 0., 0.}}}, {1.4, {{0., 0., 90. * s}}, {{-0.06, 0., 0.}}}, {1.7, {{0., 0., 88. * s}}, {{-0.06, 0., 0.}}}));
    }
    swings(k, "open_hatch", 1.4, "hatch", 72.);
    swings(k, "open_gate", 1., "gate", 80.);
}

void moves_rolling(Clips *k, const char *kind) {
    static const struct { const char *kind; void (*of)(Clips *); } ALL[] = {{"tank", tank}, {"digger", digger}, {"tractor", tractor}, {"bus", bus}, {"bicycle", bicycle}, {"carriage", carriage}, {"cart", cart},
        {"locomotive", locomotive}, {"coach", coach}, {"wagon", wagon}, {"train", train}, {"railcar", train}, {"minecart", minecart}};
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (craft_is(ALL[i].kind, kind)) ALL[i].of(k);
}
