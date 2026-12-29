// What a body acts, takes and holds, by itself for the checkers (roam/trial.h makes it up):
//   test all <threads>   on four bodies            test bad <n>   on n spoilt ones
//   test beasts, test people                      real bodies: what is in the floor, what is drawn along it, a wrist, a knee
// run: beasts
// run: people
// run: all 1
// run: bad 16
// threads: all 8
#include "act/floor.h"

static void makes(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    if (any(t, 3) == 0) r->seconds = (RRealOpt){true, long_};
    if (any(t, 3) == 0) act_on(t, r, (RAct){.is = ACT_GRAB, .grab = grab_of(t, long_)});
    else for (uint32_t i = 0, n = 1 + any(t, 3); i < n; i++) act_on(t, r, (RAct){.is = ACT_PLAY, .play = play_of(t, f, done, beast)});
    if (any(t, 4) == 0) act_on(t, r, (RAct){.is = ACT_GRAB, .grab = grab_of(t, long_)});
}
/// What a beast does on its feet it does on them: nothing of it in the floor, no paw drawn along that stands.
static void beasts(Mem *m) {
    static const struct { const char *kind; RPlayWhat what; const char *how; float slid; } ALL[15] = {{"wolf", PLAY_WHAT_STRIKE, "claw", 0.01f}, {"wolf", PLAY_WHAT_HIT, "left", 0.01f}, {"wolf", PLAY_WHAT_FALL, "", 0.15f},
        {"horse", PLAY_WHAT_STRIKE, "claw", 0.01f}, {"horse", PLAY_WHAT_FALL, "", 0.30f}, {"cat", PLAY_WHAT_GESTURE, "sit", 0.02f}, {"cat", PLAY_WHAT_GESTURE, "lie", 0.02f},
        {"cow", PLAY_WHAT_STRIKE, "butt", 0.02f}, {"cow", PLAY_WHAT_GESTURE, "graze", 0.02f}, {"cow", PLAY_WHAT_GESTURE, "lie", 0.05f}, {"camel", PLAY_WHAT_GESTURE, "lie", 0.05f}, {"elephant", PLAY_WHAT_FALL, "", 0.30f}, {"crocodile", PLAY_WHAT_FALL, "", 0.30f},
        {"ape", PLAY_WHAT_GESTURE, "drum", 0.02f}, {"rabbit", PLAY_WHAT_FALL, "", 0.30f}};
    Figure f = {0};
    Clips done = {0};
    for (int k = 0; k < 15; k++) {
        if (!k || strcmp(ALL[k].kind, ALL[k - 1].kind)) {
            f = floor_beast(m, ALL[k].kind);
            done.n = 0;
            PUSH(m, done, floor_clip(m, &f, "Look", floor_play(m, PLAY_WHAT_LOOK, "", ""), NULL, (Clips){0}, false));
        }
        const char *what = rig_words(m, "a %s: %s", ALL[k].kind, *ALL[k].how ? ALL[k].how : "its death");
        const Clip c = floor_clip(m, &f, "Act", floor_play(m, ALL[k].what, ALL[k].how, "Look"), NULL, done, false);
        floor_most(rig_words(m, "%s, in the floor", what), floor_in(&f, &c, 0.f), 0.01f);
        floor_most(rig_words(m, "%s, a paw drawn along", what), floor_slid(&f, &c, 0, c.frames.n), ALL[k].slid);
    }
}
/// How far either end of what a hand holds is in the floor.
static float blade_in(const Figure *f, const Clip *c, Pose rest, size_t hand, const V3 ends[2]) {
    float in = 0.f;
    for (size_t i = 0; i < c->frames.n; i++) {
        const Trs g = member_at(f, c->frames.p[i], hand);
        for (int e = 0; e < 2; e++) in = mostf(in, -add(g.t, quat_turn(quat_mul(g.r, quat_inv(rest.p[hand].r)), ends[e])).c[2]);
    }
    return in;
}
static void people(Mem *m) {
    Figure f = floor_person(m, "toon");
    const size_t hand = rig_joint(&f, "hand_r");
    const Pose rest = rig_stands(m, &f);
    const char *why = "";
    size_t cap = 0;
    Clips done = {0};
    Hand *h = mem_grow(m, NULL, &cap, 1, sizeof *h);
    if (rig_joint(&f, "middle_01_r") == NO_BONE || !fingers_of(m, &f, "hand_r", (Ids){0}, h, &why)) { printf("no hand to hold with: %s\n", why); exit(1); }

    // Out of another clip into a blow the toes stay out of the floor and the feet where they are.
    PUSH(m, done, floor_clip(m, &f, "Guard", floor_play(m, PLAY_WHAT_STANCE, "fists", ""), NULL, (Clips){0}, false));
    static const char *const BLOWS[3] = {"kick", "jab", "thrust"};
    for (int k = 0; k < 3; k++) {
        const Clip c = floor_clip(m, &f, "Blow", floor_play(m, PLAY_WHAT_STRIKE, BLOWS[k], "Guard"), NULL, done, false);
        floor_most(rig_words(m, "a %s, in the floor", BLOWS[k]), floor_in(&f, &c, 0.f), 0.004f);
        floor_most(rig_words(m, "a %s, a foot drawn along", BLOWS[k]), floor_slid(&f, &c, 0, c.frames.n), 0.03f);
    }
    // A leap comes down on knees that are bent already.
    Clip leap = floor_clip(m, &f, "Leap", floor_play(m, PLAY_WHAT_JUMP, "", "Guard"), NULL, done, false);
    for (size_t i = 0; i < leap.events.n; i++) if (!strcmp(leap.events.p[i].name, "land")) {
        const Pose p = leap.frames.p[place(floor((double)(leap.events.p[i].t * leap.fps)))];
        floor_most("a leap that lands, how much straighter than 15 degrees its knees are", 15.f - leastf(floor_bent(&f, p, "thigh_l", "calf_l", "foot_l"), floor_bent(&f, p, "thigh_r", "calf_r", "foot_r")), 0.f);
    }
    // A hand comes to a rail beside it, and to a cup that is brought to it, the way its arm does: it does not break its wrist over them.
    const float size = rest.p[rig_joint(&f, "head")].t.c[2] / 1.6f;
    for (int k = 0; k < 4; k++) {
        const V3 on = k < 3 ? v3(-0.25f + 0.2f * (float)(k - 1), -0.2f, 1.2f) : v3(-0.45f, -0.2f, 1.f), half = k < 3 ? v3(0.018f, 0.6f, 0.018f) : v3(0.03f, 0.03f, 0.05f);
        Stage s = {0};
        const Mesh thing = trial_box(m, mul(on, size), mul(half, size));
        stage_put(m, &s, "thing", &thing, false);
        cap = 0;
        RGrab *g = mem_grow(m, NULL, &cap, 1, sizeof *g);
        *g = (RGrab){.hand = said("hand_r"), .what = said("thing"), .start = 0.8, .end = {true, 1.6}, .much = 1.};
        const Clip takes = floor_clip(m, &f, "Take", (RAct){.is = ACT_GRAB, .grab = g}, &s, (Clips){0}, false);
        float bent = 0.f;
        for (size_t i = 26; i < 46 && i < takes.frames.n; i++) bent = mostf(bent, floor_bent(&f, takes.frames.p[i], "lowerarm_r", "hand_r", "middle_01_r"));
        floor_most(rig_words(m, "a hand on a %s, degrees that its wrist is bent", k < 3 ? "rail" : "cup"), bent, k < 3 ? 85.f : 72.f);
    }

    // A sword as long as that: neither it nor its pommel in the floor, whatever the body does; and a roll steps in and out of it.
    const V3 at = add(mul(h->ahead, 0.07f * size), mul(h->palm, 0.02f * size)), ends[2] = {add(at, mul(h->thumb, 1.1f * size)), sub(at, mul(h->thumb, 0.1f * size))};
    cap = 0;
    Hold *sword = mem_grow(m, NULL, &cap, 1, sizeof *sword);
    *sword = (Hold){.hand = h, .has_on = true, .joint = hand, .name = "sword", .always = true};
    if (!fingers_ready("fist", &sword->digits)) exit(1);
    sword->grip = (Grip){.kind = GRIP_POWER, .digits = sword->digits, .shape = {.at = add(rest.p[hand].t, at), .ways = {h->thumb, h->palm, h->ahead}, .half = {0.05f, 0.015f, 0.015f}, .long_ = 0.6f * size, .ends = {0.1f * size, 1.1f * size}}};
    PUSH(m, f.holds, sword);
    static const struct { RPlayWhat what; const char *kind; } DOWN[3] = {{PLAY_WHAT_DODGE, "roll"}, {PLAY_WHAT_JUMP, ""}, {PLAY_WHAT_FALL, "knees"}};
    for (int k = 0; k < 3; k++) {
        const Clip c = floor_clip(m, &f, "Down", floor_play(m, DOWN[k].what, DOWN[k].kind, ""), NULL, (Clips){0}, false);
        floor_most(rig_words(m, "a sword in a %s, in the floor", k == 1 ? "leap" : DOWN[k].kind), blade_in(&f, &c, rest, hand, ends), 0.01f);
        if (!k) floor_most("a roll, a foot drawn along", floor_slid(&f, &c, 0, c.frames.n), 0.25f);
    }
    cap = 0;
    RWalk *w = mem_grow(m, NULL, &cap, 1, sizeof *w);
    *w = (RWalk){.speed = 0.9, .cycles = 1, .narrow = 1., .style = {true, said("sneak")}};
    const Clip c = floor_clip(m, &f, "Sneak", (RAct){.is = ACT_WALK, .walk = w}, NULL, (Clips){0}, true);
    floor_most("a sword carried along low, in the floor", blade_in(&f, &c, rest, hand, ends), 0.01f);
}
int main(int argc, char **argv) {
    if (argc != 2) return trial_main(argc, argv, makes, 12);
    Mem m;
    mem_open(&m);
    (strcmp(argv[1], "beasts") ? people : beasts)(&m);
    mem_close(&m);
    puts("looked at");
    return floor_bad != 0;
}
