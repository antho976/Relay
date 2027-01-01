// What a body acts, takes and holds, by itself for the checkers (roam/trial.h makes it up):
//   test all <threads>   on four bodies            test bad <n>   on n spoilt ones
//   test beasts, test people                      real bodies: what is in the floor, what is drawn along it, a wrist, a knee
//   test torn                 a body and a clip on the shelf with one place in them past the end of the list it is of, the sum right all the same: refused
// run: torn
// run: beasts
// run: people
// run: all 1
// run: bad 16
// threads: all 8
#include "act/floor.h"
#include "over/over.h"
#include "fig/plated.h"
#include "fuzz/fuzz_held.h"
#define SAY(...) do { printf(__VA_ARGS__); puts(""); exit(1); } while (0)

static void makes(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    if (any(t, 3) == 0) r->seconds = (RRealOpt){true, long_};
    if (any(t, 3) == 0) act_on(t, r, (RAct){.is = ACT_GRAB, .grab = grab_of(t, long_)});
    else for (uint32_t i = 0, n = 1 + any(t, 3); i < n; i++) act_on(t, r, (RAct){.is = ACT_PLAY, .play = play_of(t, f, done, beast)});
    if (any(t, 4) == 0) act_on(t, r, (RAct){.is = ACT_GRAB, .grab = grab_of(t, long_)});
}
/// What a beast does on its feet it does on them: nothing of it in the floor, no paw drawn along that stands.
/// A cat's and a lion's head lies down a little otherwise since their cheeks are drawn back round their eyes: 34 cm in its death and 2.5 cm lying down.
static void beasts(Mem *m) {
    static const struct { const char *kind; RPlayWhat what; const char *how; float slid; } ALL[17] = {{"wolf", PLAY_WHAT_STRIKE, "claw", 0.01f}, {"wolf", PLAY_WHAT_HIT, "left", 0.01f}, {"wolf", PLAY_WHAT_FALL, "", 0.20f},
        {"horse", PLAY_WHAT_STRIKE, "claw", 0.01f}, {"horse", PLAY_WHAT_FALL, "", 0.30f}, {"deer", PLAY_WHAT_FALL, "", 0.30f}, {"lion", PLAY_WHAT_FALL, "", 0.35f}, {"cat", PLAY_WHAT_GESTURE, "sit", 0.02f}, {"cat", PLAY_WHAT_GESTURE, "lie", 0.03f},
        {"cow", PLAY_WHAT_STRIKE, "butt", 0.02f}, {"cow", PLAY_WHAT_GESTURE, "graze", 0.02f}, {"cow", PLAY_WHAT_GESTURE, "lie", 0.05f}, {"camel", PLAY_WHAT_GESTURE, "lie", 0.05f}, {"elephant", PLAY_WHAT_FALL, "", 0.30f}, {"crocodile", PLAY_WHAT_FALL, "", 0.30f},
        {"ape", PLAY_WHAT_GESTURE, "drum", 0.02f}, {"rabbit", PLAY_WHAT_FALL, "", 0.30f}};
    Figure f = {0};
    Clips done = {0};
    for (int k = 0; k < 17; k++) {
        if (!k || strcmp(ALL[k].kind, ALL[k - 1].kind)) {
            f = floor_beast(m, ALL[k].kind);
            done.n = 0;
            PUSH(m, done, floor_clip(m, &f, "Look", floor_play(m, PLAY_WHAT_LOOK, "", ""), NULL, (Clips){0}, false));
        }
        const char *what = rig_words(m, "a %s: %s", ALL[k].kind, *ALL[k].how ? ALL[k].how : "its death");
        const Clip c = floor_clip(m, &f, "Act", floor_play(m, ALL[k].what, ALL[k].how, "Look"), NULL, done, false);
        floor_most(rig_words(m, "%s, in the floor", what), floor_in(&f, &c, 0.f), 0.01f);
        floor_most(rig_words(m, "%s, a paw drawn along", what), floor_slid(&f, &c, 0, c.frames.n), ALL[k].slid);
        if (ALL[k].what != PLAY_WHAT_FALL || f.gait) continue;
        // Nor is its skin drawn in under its elbows as they fold.
        const BrokenWhole whole = broken_whole(m, &f, 2);
        const BrokenSpots seen = broken_check(m, &whole, &c, 2);
        float most_ = 0.f;
        for (size_t i = 0; i < seen.n; i++) if (seen.p[i].kind == BROKEN_BACK) most_ = mostf(most_, seen.p[i].cm2);
        floor_most(rig_words(m, "%s, square centimetres of its skin seen from within", what), most_, 12.f);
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
/// A flag on a pole behind a body, a sheet two metres wide on a row of bones of its own, does not pull it over.
static void flagged(Mem *m, const Figure *bare) {
    Figure f = *bare;
    f.joints = (Joints){0}; f.skin = (Hangs){0}; f.mesh = mesh_copy(m, &bare->mesh);
    const Pose stands_ = rig_stands(m, bare);
    for (size_t j = 0; j < bare->joints.n; j++) PUSH(m, f.joints, bare->joints.p[j]);
    for (size_t i = 0; i < bare->skin.n; i++) PUSH(m, f.skin, bare->skin.p[i]);
    const size_t back = rig_joint(bare, "spine_04"), faces = faces_of(&f.mesh);
    for (int j = 0; j < 5; j++) PUSH(m, f.joints, ((Joint){rig_words(m, "flag_%02d", j + 1), back, trs_at(v3(0.f, 0.3f + 0.4f * (float)j, 0.9f))}));
    V3s at = {0};
    Tris tris = {0};
    for (int x = 0; x <= 20; x++) for (int z = 0; z <= 8; z++) {
        PUSH(m, at, v3(0.f, 0.2f + 0.1f * (float)x, AT(stands_, back).t.c[2] + 0.5f + 0.1f * (float)z));
        PUSH(m, f.skin, ((Hang){{{(uint16_t)(bare->joints.n + (size_t)(x < 20 ? x / 4 : 4)), 1.f}}}));
        const uint32_t k = (uint32_t)(x * 9 + z);
        if (x < 20 && z < 8) { PUSH(m, tris, ((Tri){{k, k + 1, k + 10}})); PUSH(m, tris, ((Tri){{k, k + 10, k + 9}})); }
    }
    const Mesh sheet = mesh_of_tris(m, at, tris);
    mesh_add(m, &f.mesh, &sheet);
    Data part = {.kind = OF_U32};
    for (size_t t = 0; t < faces_of(&f.mesh); t++) PUSH(m, part.u32, t >= faces);
    f.parts = (Words){0};
    PUSH(m, f.parts, "skin"); PUSH(m, f.parts, "Silk");
    if (!mesh_set(m, &f.mesh, "part", BY_FACE, &part)) exit(1);
    float cm[2] = {0.f, 0.f}, when = 0.f;
    for (int k = 0; k < 2; k++) {
        const Figure *of = k ? &f : bare;
        Clip c = {.name = "Stands", .fps = 30.f};
        Flags all = {0};
        for (int i = 0; i < 2; i++) { PUSH(m, c.frames, rig_rest(m, of)); PUSH(m, all, 1); }
        if (!entire_balance(m, of, &c, all, &cm[k], &when)) { puts("a body that stands on nothing"); exit(1); }
    }
    floor_most("a flag behind a body, by how many cm it pulls it over", fabsf(cm[1] - cm[0]), 0.5f);
}
/// A pole that is only the leather round it, a tube half a millimetre thick, stays in the palm and does not go through it.
static void hollow(Mem *m, const Hand *h) {
    for (int k = 0; k < 4; k++) {
        const float thick = k < 3 ? 0.0004f + 0.0005f * (float)k : 0.015f;
        V3s at = {0};
        Tris tris = {0};
        for (int in = 0; in < 2; in++) for (int z = 0; z < 41; z++) for (int i = 0; i < 12; i++) {
            const float r = 0.016f - (in ? leastf(thick, 0.0155f) : 0.f), a = (float)i * 0.5235988f;
            const uint32_t on = (uint32_t)(in * 41 * 12 + z * 12), u = (uint32_t)i, v = (uint32_t)(i + 1) % 12;
            PUSH(m, at, v3(r * cosf(a), r * sinf(a), 0.05f * (float)z));
            if (z == 40) continue;
            const Tri one = {{on + u, on + v, on + v + 12}}, two = {{on + u, on + v + 12, on + u + 12}};
            PUSH(m, tris, (in ? (Tri){{one.v[0], one.v[2], one.v[1]}} : one));
            PUSH(m, tris, (in ? (Tri){{two.v[0], two.v[2], two.v[1]}} : two));
        }
        const Mesh pole = mesh_of_tris(m, at, tris);
        GripThing thing;
        if (!grip_thing(m, &pole, &thing)) exit(1);
        const GripAsk ask = {.has_up = true, .up = v3(0.f, 0.f, 1.f), .now = trs_at(mul(h->rest.t, -1.f)), .seat = true, .at = v3(0.f, 0.f, 0.9f)};
        const Grip g = grip_close(m, h, &thing, &ask);
        float off = 0.f;
        if (grip_missed(&g, h->k, &off)) floor_most(rig_words(m, "a pole of leather %.1f mm thick, how far the nearest finger is off it", (double)(thick * 1000.f)), off, 0.f);
    }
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

    hollow(m, h);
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
    f.holds = (Holds){0};
    flagged(m, &f);
}
/// One number of a sound one put wrong, and it on the shelf: it is refused. Were it not, all of it is used as the program does, for the checker to say where that ends.
static void torn(void) {
    enum { FAR_ = 1 << 20 };
    static const char *const ALL[] = {"none", "a finger of four bones", "a finger with no end", "a finger's skin", "a finger's pad", "a hand's skin", "a hand's inside", "a finger's bone", "what a hand is", "what a thing hangs on",
        "a lame's bone", "what a lame slides on", "a lame's lap", "what is soft under it", "a lame that hangs", "a hung plate's lap", "a material", "a layer of another kind", "faces of one corner", "a finer part's material",
        "what is on its back", "what is let go of", "a prop's thing", "a prop's places", "who holds a prop", "what an arm is led by", "an arm that is led", "a hand's own", "what it has in its lap", "shapes of a clip", "the pose before", "what its hand in a clip has"};
    enum { N = sizeof ALL / sizeof *ALL };
    for (size_t i = 0; i < N; i++) for (int alone = 0; alone < 2; alone++) {
        Mem m; Bytes b = {0}; Figure read = {0}; Clip one = {0};
        mem_open(&m);
        Figure f = held_all(&m, 5); const Figure sound = held_all(&m, 5);
        Hold *hold = (Hold *)(uintptr_t)f.holds.p[0]; Hand *h = (Hand *)(uintptr_t)hold->hand; Finger *q = &h->digits[2]; Clip *c = f.clips.p; Prop *p = c->props.p;
        struct SlideMore *more = (struct SlideMore *)(uintptr_t)f.slides.p[0].more; Stage *s = (Stage *)(uintptr_t)c->stage;
        switch (i) {
        case 0: break;
        case 1: PUSH(&m, q->joints, 3); PUSH(&m, q->at, v3(.2f, 0.f, 0.f)); break;
        case 2: q->at.n--; break;
        case 3: q->skin[1].p[0] = FAR_; break;
        case 4: q->pad.p[0] = FAR_; break;
        case 5: h->tris.p[0].v[1] = FAR_; break;
        case 6: h->inside.p[0] = FAR_; break;
        case 7: q->joints.p[1] = FAR_; break;
        case 8: h->joint = FAR_; break;
        case 9: hold->joint = FAR_; break;
        case 10: f.slides.p[0].joint = FAR_; break;
        case 11: f.slides.p[0].of[1] = FAR_; break;
        case 12: more->laps.p[0].low = FAR_; break;
        case 13: more->soft.p[0].on.p[0].bone = 60000; break;
        case 14: f.hung.p[0].leaves.p[0].joint = FAR_; break;
        case 15: f.hung.p[0].laps.p[0].lap.up = FAR_; break;
        case 16: f.mesh.layers.p[0].data.u32.p[0] = 9; break;
        case 17: { Data d = {.kind = OF_F32}; for (size_t k = 0; k < f.mesh.corners.n; k++) PUSH(&m, d.f32, 1.f); mesh_set(&m, &f.mesh, "strip", BY_CORNER, &d); break; }
        case 18: f.mesh.layers.n = 0; f.mesh.from = (Ids){0}; for (size_t k = 0; k <= f.mesh.corners.n; k++) PUSH(&m, f.mesh.from, (uint32_t)k); break;
        case 19: PUSH(&m, f.fine, ((FinePart){0, 7, &s->things.p[0]->mesh})); break;
        case 20: c->roam.away.p[0] = FAR_; break;
        case 21: s->loose.p[0] = FAR_; break;
        case 22: p->thing = FAR_; break;
        case 23: p->at.n--; break;
        case 24: { Hold *own = NEW(&m, Hold, {0}); *own = *hold; own->joint = FAR_; p->by.p[0].by = own; break; }
        case 25: p->led.p[0].by.n--; break;
        case 26: p->led.p[0].limb[1] = FAR_; break;
        case 27: c->free.p[0].by.n = 1; break;
        case 28: c->lap.n--; break;
        case 29: c->morphs.p[1].n = 0; break;
        case 30: PUSH(&m, c->before, TRS_HERE); break;
        default: { Hold *own = NEW(&m, Hold, {0}); Hand *of = NEW(&m, Hand, {0}); *own = *hold; *of = *h; of->joint = FAR_; own->hand = of; p->by.p[0].by = own; break; }
        }
        // By itself goes only the clip: what is wrong with the body is not in it.
        if (alone && i && i < 20) { mem_close(&m); continue; }
        // What writes one looks as what reads it does, and writes none that it would not read. Neither looks at a clip that goes by itself but the reading.
        const bool kept = alone ? fig_clip_keep(&m, &b, &(FigClipOf){&f, c}) : fig_body_keep(&m, &b, &f);
        const bool is = kept && (alone ? fig_clip_kept(&m, &b, &sound, &one) : fig_body_kept(&m, b.p, b.n, &read));
        if (is) {
            const Figure *of = alone ? &sound : &read; const Clip *k = alone ? &one : read.clips.p;
            (void)fig_write(&m, of, &(FigMaps){0}, true);
            if (i == 17) { Mesh x = of->mesh; fig_plate_marks(&m, &(FigPlates){.n = 1, .size = 1.f}, &x, member_layer(&x, "part") ? *member_layer(&x, "part") : (Ids){0}); }
            for (size_t j = 0; j < of->holds.n; j++) held_hand(&m, of, of->holds.p[j]->hand);
            for (size_t j = 0; j < k->props.n; j++) for (size_t l = 0; l < k->props.p[j].by.n; l++) held_hand(&m, of, k->props.p[j].by.p[l].by->hand);
        }
        if (is != !i) SAY("%s%s: %s\n", ALL[i], alone ? ", a clip alone" : "", i ? "it comes back as if it were sound" : "what is sound does not come back");
        mem_close(&m);
    }
    printf("of %d kinds of damage none comes back\n", N - 1);
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "torn")) { torn(); return 0; }
    if (argc != 2) return trial_main(argc, argv, makes, 12);
    Mem m;
    mem_open(&m);
    (strcmp(argv[1], "beasts") ? people : beasts)(&m);
    mem_close(&m);
    puts("looked at");
    return floor_bad != 0;
}
