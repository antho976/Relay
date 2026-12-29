// What a controller plays, by itself for the checkers: a gun of joints alone in the hand of a body as a recipe has it.
//   test held 1      each act of c.wield() with it: aimed where it is told, whole at both ends, no bone flung about
//   test low 1       lower in its knees over whatever it does, its feet where they were; its hips turned under a chest that stays
//   test ways 1      a walk that starts from standing and stops again, whichever way it goes
//   test turns 1     turned on the spot, upright and on its toes in a crouch: the root as far as told and no further, all else on it as it was
//   test off 1       a jump out of the stance of a bow, whose feet stand turned
//   test bad <n>     n acts with numbers and words nobody means: done, or refused with a reason
// run: held 1
// run: low 1
// run: ways 1
// run: turns 1
// run: off 1
// run: bad 60
// threads: ways 4
#include "act/floor.h"
#include "moves/moves.h"

static Quat turned_of(const Figure *f, Pose p, Pose rest, const char *bone) { const size_t j = rig_joint(f, bone); return quat_norm(quat_mul(member_at(f, p, j).r, quat_inv(rest.p[j].r))); }
static size_t hang(Mem *m, Figure *f, const char *name, size_t parent, V3 at, Pose rest) {
    const Trs g = {at, STILL, {{1.f, 1.f, 1.f}}}, up = rest.p[parent];
    Joint j = {.name = name, .parent = parent, .rest = trs_from(&g, &up)};
    PUSH(m, f->joints, j);
    return f->joints.n - 1;
}
/// Its bones are where a rifle's are, but nothing is on them.
static Figure armed(Mem *m) {
    Figure f = floor_person(m, "toon");
    const Pose rest = rig_stands(m, &f);
    const size_t hand = rig_joint(&f, "hand_r");
    const V3 at = add(rest.p[hand].t, v3(0.f, -0.02f, -0.06f));
    const size_t grip = hang(m, &f, "grip_r", hand, at, rest);
    static const struct { const char *n; V3 at; } ON[4] = {{"muzzle", {{0.f, -0.55f, 0.05f}}}, {"aim", {{0.f, 0.05f, 0.11f}}}, {"butt", {{0.f, 0.27f, 0.02f}}}, {"magazine", {{0.f, -0.07f, 0.f}}}};
    for (int i = 0; i < 4; i++) {
        Pose now = rig_stands(m, &f);
        hang(m, &f, ON[i].n, grip, add(at, ON[i].at), now);
    }
    return f;
}
static RAct wields(Mem *m, const char *what, const char *pose, D2 look) {
    size_t cap = 0;
    RWield *w = mem_grow(m, NULL, &cap, 1, sizeof *w);
    *w = (RWield){.what = said(what), .pose = said(pose), .power = 1., .weapon = said("rifle"), .stance = said("rifle"), .look = look, .gun_long = 2.4};
    return (RAct){.is = ACT_WIELD, .wield = w};
}
/// The most any bone turns from one frame to the next, in degrees a second.
static float flung(const Clip *c) {
    float o = 0.f;
    for (size_t i = 1; i < c->frames.n; i++) for (size_t j = 0; j < c->frames.p[i].n; j++) o = mostf(o, quat_degrees(quat_mul(quat_inv(c->frames.p[i - 1].p[j].r), c->frames.p[i].p[j].r)) * c->fps);
    return o;
}
static float apart(const Figure *f, Pose a, Pose b) { float o = 0.f; for (size_t j = 0; j < f->joints.n; j++) o = mostf(o, len(sub(member_at(f, a, j).t, member_at(f, b, j).t))); return o; }
static void held(Mem *m) {
    const Figure f = armed(m);
    const Pose rest = rig_stands(m, &f);
    const size_t grip = rig_joint(&f, "grip_r"), muzzle = rig_joint(&f, "muzzle");
    static const D2 LOOKS[4] = {{{0., 0.}}, {{40., 0.}}, {{-40., 0.}}, {{0., 30.}}};
    for (int k = 0; k < 4; k++) {
        const Clip c = floor_clip(m, &f, "Aim", wields(m, "look", "aim", LOOKS[k]), NULL, (Clips){0}, false);
        const V3 way = quat_turn(turned_of(&f, c.frames.p[0], rest, "grip_r"), v3(0.f, -1.f, 0.f));
        const float a = to_radians((float)LOOKS[k].c[0]), b = to_radians((float)LOOKS[k].c[1]);
        const V3 told = v3(sinf(a) * cosf(b), -cosf(a) * cosf(b), sinf(b));
        floor_most(rig_words(m, "aimed %.0f to its left and %.0f up, degrees beside that", LOOKS[k].c[0], LOOKS[k].c[1]), to_degrees(acosf(withinf(dot(way, told), -1.f, 1.f))), 2.f);
    }
    (void)grip; (void)muzzle;
    for (size_t k = 2; k < sizeof wield_ACTS / sizeof *wield_ACTS; k++) {
        const char *what = wield_ACTS[k];
        const bool loops = wield_loops(what);
        const Clip c = floor_clip(m, &f, "Act", wields(m, what, "ready", (D2){{0., 0.}}), NULL, (Clips){0}, loops);
        if (loops) floor_most(rig_words(m, "%s, its end from its beginning in metres", what), apart(&f, c.frames.p[0], c.frames.p[c.frames.n - 1]), 0.002f);
        floor_most(rig_words(m, "%s, degrees a second of the quickest bone", what), flung(&c), 2200.f);
        floor_most(rig_words(m, "%s, in the floor", what), floor_in(&f, &c, 0.f), 0.01f);
    }
}
static RAct deeper(double by, double turn) { return (RAct){.is = ACT_LOW, .low = {.by = by, .turn = turn, .fade = 0.3}}; }
static void low(Mem *m) {
    const Figure f = floor_person(m, "toon");
    const Pose rest = rig_stands(m, &f);
    const size_t hips = rig_joint(&f, "pelvis");
    const float leg = rest.p[rig_joint(&f, "thigh_l")].t.c[2];
    const Clip stands_ = floor_clip(m, &f, "Idle", floor_play(m, PLAY_WHAT_IDLE, "", ""), NULL, (Clips){0}, true);
    for (int k = 0; k < 4; k++) {
        const double by = k < 3 ? 0.12 * (k + 1) * (double)leg : 0.;
        Clip c = stands_;
        const char *why = "";
        const RLow l = deeper(by, k == 3 ? 25. : 0.).low;
        c.frames = (Poses){0};
        for (size_t i = 0; i < stands_.frames.n; i++) PUSH(m, c.frames, member_copy(m, stands_.frames.p[i]));
        if (!low_lay(m, &f, &c, &l, &why)) { printf("crouch(): %s\n", why); exit(1); }
        for (int s = 0; s < 2; s++) {
            const size_t toe = rig_joint(&f, s ? "ball_r" : "ball_l");
            const V3 off = sub(member_at(&f, c.frames.p[0], toe).t, member_at(&f, stands_.frames.p[0], toe).t);
            floor_most(rig_words(m, "%.2f m down, how far a foot is from where it stood", by), len(off), 0.012f);
        }
        floor_most(rig_words(m, "%.2f m down, its hips beside that", by), fabsf(member_at(&f, stands_.frames.p[0], hips).t.c[2] - member_at(&f, c.frames.p[0], hips).t.c[2] - (float)by), 0.002f);
        floor_most(rig_words(m, "%.2f m down, in the floor", by), floor_in(&f, &c, 0.f), 0.012f);
        if (k == 3) {
            const Quat was = turned_of(&f, stands_.frames.p[0], rest, "pelvis"), is = turned_of(&f, c.frames.p[0], rest, "pelvis"), chest = quat_mul(quat_inv(turned_of(&f, stands_.frames.p[0], rest, "spine_05")), turned_of(&f, c.frames.p[0], rest, "spine_05"));
            floor_most("hips turned 25 degrees, off that", fabsf(quat_degrees(quat_mul(quat_inv(was), is)) - 25.f), 0.5f);
            floor_most("hips turned, and the chest with them", quat_degrees(chest), 2.f);
        }
    }
    Clip c = stands_;
    const char *why = NULL;
    if (low_lay(m, &f, &c, &(RLow){.by = 2.}, &why) || !why) { puts("two metres down on legs of one, and no word of it"); floor_bad++; }
}
static void ways(Mem *m) {
    const Figure f = floor_person(m, "toon");
    Clips done = {0};
    PUSH(m, done, floor_clip(m, &f, "Idle", floor_play(m, PLAY_WHAT_IDLE, "", ""), NULL, (Clips){0}, true));
    for (int k = 0; k < 8; k++) for (int stop = 0; stop < 2; stop++) {
        size_t cap = 0;
        RWalk *w = mem_grow(m, NULL, &cap, 1, sizeof *w);
        const double way = 45. * k > 180. ? 45. * k - 360. : 45. * k;
        *w = (RWalk){.speed = 1.3, .cycles = 1, .narrow = 0.75, .way = way, .travel = true};
        *(stop ? &w->stop : &w->start) = (RTextOpt){true, said("Idle")};
        const Clip c = floor_clip(m, &f, stop ? "Stop" : "Start", (RAct){.is = ACT_WALK, .walk = w}, NULL, done, false);
        Pose p = member_copy(m, c.frames.p[stop ? c.frames.n - 1 : 0]);
        const Trs own = p.p[0];
        p.p[0] = done.p[0].frames.p[0].p[0];
        const char *what = rig_words(m, "a walk %.0f degrees to its left that %s", way, stop ? "stops" : "starts");
        // A hand is on its way already.
        floor_most(rig_words(m, "%s, from how it stands in metres", what), apart(&f, p, done.p[0].frames.p[0]), 0.035f);
        floor_most(rig_words(m, "%s, a foot drawn along", what), floor_slid(&f, &c, 0, c.frames.n), 0.06f);
        floor_most(rig_words(m, "%s, in the floor", what), floor_in(&f, &c, 0.f), 0.012f);
        // It went that way.
        const V3 from = c.frames.p[0].p[0].t, to = c.frames.p[c.frames.n - 1].p[0].t, off = sub(to, from);
        const float a = to_radians((float)way);
        floor_most(rig_words(m, "%s, how much of its way is another's", what), 1.f - dot(unit(v3(off.c[0], off.c[1], 0.f)), v3(sinf(a), -cosf(a), 0.f)), 0.02f);
        (void)own;
    }
}
static RAct stood(Mem *m, const char *stance) { RAct a = floor_play(m, PLAY_WHAT_IDLE, "", ""); size_t cap = 0; RPlay *p = mem_grow(m, NULL, &cap, 1, sizeof *p); *p = *a.play; p->stance = (RTextOpt){true, said(stance)}; a.play = p; return a; }
static void turns(Mem *m) {
    const Figure f = floor_person(m, "toon");
    static const double BY[4] = {90., -90., 180., -180.};
    for (int k = 0; k < 8; k++) {
        const double by = BY[k & 3];
        Clips done = {0};
        PUSH(m, done, floor_clip(m, &f, "Idle", stood(m, k < 4 ? "guard" : "crouch"), NULL, (Clips){0}, true));
        const Pose was = done.p[0].frames.p[0];
        for (int out = 0; out < 2; out++) {
            Clip c = floor_clip(m, &f, "Turn", (RAct){.is = ACT_TURN, .turn = {by, said("Idle")}}, NULL, done, false);
            const char *why = "", *what = rig_words(m, "turned %.0f degrees%s%s", by, k < 4 ? "" : " in a crouch", out ? ", in its place" : "");
            if (!(out || meet_root(m, &f, &c, &why)) || !turning_heading(m, &f, &c, out, &why)) { printf("%s: %s\n", what, why); exit(1); }
            const Quat r = quat_mul(c.frames.p[c.frames.n - 1].p[0].r, quat_inv(was.p[0].r));
            const double yaw = to_degrees(2.f * atan2f(r.c[2], r.c[3]));
            floor_most(rig_words(m, "%s, its root beside that", what), (float)fabs(remainder(yaw - (out ? 0. : by), 360.)), 0.5f);
            for (int end = 0; end < 2; end++) {
                Pose p = member_copy(m, c.frames.p[end ? c.frames.n - 1 : 0]);
                if (out && end) { const Trs hips = member_at(&f, p, rig_joint(&f, "pelvis")), own = member_at(&f, was, rig_joint(&f, "pelvis")); floor_most(rig_words(m, "%s, its hips from how they stood in metres", what), hypotf(hips.t.c[0] - own.t.c[0], hips.t.c[1] - own.t.c[1]), 0.05f); continue; }
                p.p[0] = was.p[0];
                floor_most(rig_words(m, "%s, its %s from how it stands in metres", what, end ? "end" : "beginning"), apart(&f, p, was), 0.012f);
            }
        }
    }
}
/// The most a bone turns from one frame to the next.
static float snaps(const Figure *f, const Clip *c, const char *bone) { const size_t j = rig_joint(f, bone); float o = 0.f; for (size_t i = 1; i < c->frames.n; i++) o = mostf(o, quat_degrees(quat_mul(quat_inv(member_at(f, c->frames.p[i - 1], j).r), member_at(f, c->frames.p[i], j).r))); return o; }
static void off(Mem *m) {
    const Figure f = floor_person(m, "toon");
    static const char *const KINDS[2] = {"start", ""};
    Clips done = {0};
    PUSH(m, done, floor_clip(m, &f, "Idle", stood(m, "bow"), NULL, (Clips){0}, true));
    for (int k = 0; k < 2; k++) {
        const Clip c = floor_clip(m, &f, "Jump", floor_play(m, PLAY_WHAT_JUMP, KINDS[k], "Idle"), NULL, done, false);
        for (int s = 0; s < 2; s++) floor_most(rig_words(m, "a jump out of the stance of a bow, degrees a frame of its %s thigh", s ? "right" : "left"), snaps(&f, &c, s ? "thigh_r" : "thigh_l"), 28.f);
    }
}
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double strange(uint32_t *s) { static const double ODD[10] = {0., 1., -1., 1e-9, 1e9, -1e9, 0.3, 45., 1e300, -0.}; return ODD[next(s) % 10]; }
static void bad(Mem *mem, int many) {
    const Figure f = armed(mem);
    uint32_t s = 7;
    int refused = 0;
    static const char *const WORDS[6] = {"", "aim", "ready", "zz", "rifle", "pistol"};
    static const char *const KINDS_[9] = {"", "pistol", "sniper", "pump", "shotgun", "revolver", "western", "flintlock", "smg"};
    for (int i = 0; i < many; i++) {
        Mem own, *m = &own;
        mem_open(m);
        Clip c = floor_clip(m, &f, "Idle", floor_play(m, PLAY_WHAT_STANCE, "", ""), NULL, (Clips){0}, next(&s) % 2);
        const char *why = NULL;
        bool ok;
        if (next(&s) % 3) {
            const RWield w = {.what = said(wield_ACTS[next(&s) % 21]), .pose = said(WORDS[next(&s) % 6]), .first = next(&s) % 2, .seconds = {next(&s) % 2, within(strange(&s), 0.05, 60.)}, .power = within(strange(&s), 0., 5.),
                .look = {{within(strange(&s), -180., 180.), within(strange(&s), -90., 90.)}}, .weapon = said(KINDS_[next(&s) % 9]), .stance = said(WORDS[next(&s) % 6]), .gun_long = within(strange(&s), 0., 10.)};
            ok = wield_lay(m, &f, &c, &w, &why);
        } else {
            const RLow l = {.by = strange(&s), .turn = within(strange(&s), -60., 60.), .start = within(strange(&s), 0., 1e9), .end = {next(&s) % 2, strange(&s)}, .fade = within(strange(&s), 0., 60.), .in = next(&s) % 2};
            ok = low_lay(m, &f, &c, &l, &why);
        }
        if (!ok && (!why || !*why)) { puts("refused without a reason"); exit(1); }
        refused += !ok;
        for (size_t k = 0; ok && k < c.frames.n; k++) for (size_t j = 0; j < c.frames.p[k].n; j++) for (int q = 0; q < 4; q++) if (!isfinite(c.frames.p[k].p[j].r.c[q]) || !isfinite(c.frames.p[k].p[j].t.c[q % 3])) { printf("act %d: a bone is nowhere\n", i); exit(1); }
        mem_close(m);
    }
    printf("%d of %d refused\n", refused, many);
}
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    Mem m;
    mem_open(&m);
    const char *what = argv[1];
    if (!strcmp(what, "held")) held(&m); else if (!strcmp(what, "low")) low(&m); else if (!strcmp(what, "ways")) ways(&m); else if (!strcmp(what, "turns")) turns(&m); else if (!strcmp(what, "off")) off(&m); else if (!strcmp(what, "bad")) bad(&m, atoi(argv[2])); else return 2;
    mem_close(&m);
    puts("looked at");
    return floor_bad != 0;
}
