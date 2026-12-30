// Clips judged by what a file holds (played/), by itself for the checkers, on a man of nineteen boxes who breathes, and on bodies of over/dressed.h:
//   test faults     of him as he is nothing is said, and each of thirteen faults put into his clip is told by its own name, whatever his bones are called
//   test written    the same through a .glb: written, read again, and told as a recipe's and as a file's; what a recipe has a reason for is left out
//   test names      what a clip is called tells what is right for it: one that hangs has no floor; one shot by hand does not jump, nor what was thrown and is back
//   test large      the man in centimetres and one of 40 m: the same faults, and none more
//   test strip      a strip of each fault: ten pictures or five, not empty, at either end of a clip too
//   test joined     what is said beside another look at the same clip: once for a kind, and of a file only what holds for any
//   test asked      a file asked of as `rig` is: what is wrong in one clip and nothing in the other, the same from the shelf; of one clip a picture that is there
//   test seeds <folder>   the faults two by two as small files for fuzz/fuzz_played.c to begin with (tests/fuzz/played has some)
//   test odd <n>    n bodies and clips of any kind, sound and spoilt, with numbers that are none: an answer, the same on three threads
// run: faults
// run: written
// run: names
// run: large
// run: strip
// run: joined
// run: asked
// run: odd 12
// threads: odd 6
#define _XOPEN_SOURCE 700
#define _DEFAULT_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "fig/fig.h"
#include "over/dressed.h"
#include "paint/shelf.h"
#include "played/played.h"
#include "service/figure.h"
#include <ftw.h>
#include <unistd.h>

enum { ROOT, HIPS, WAIST, CHEST, NECK, HEAD, ARM_L, FORE_L, HAND_L, ARM_R, FORE_R, HAND_R, LEG_L, SHIN_L, FOOT_L, LEG_R, SHIN_R, FOOT_R, SWORD, BONES };
static const struct { int up; float at[3], lo[3], hi[3]; const char *is[4]; } MAN[BONES] = {
    // Where each stands, and its box from there: a hand hangs down beside the thigh, a sword goes ahead out of the right one.
    [ROOT] = {-1, {0.f, 0.f, 0.f}, {0.f}, {0.f}, {"root", "Armature", "b0", "Root"}},
    [HIPS] = {ROOT, {0.f, 0.f, .95f}, {-.15f, -.1f, -.08f}, {.15f, .1f, .1f}, {"pelvis", "mixamorig:Hips", "b1", "Bip01"}},
    [WAIST] = {HIPS, {0.f, 0.f, 1.06f}, {-.14f, -.09f, 0.f}, {.14f, .09f, .15f}, {"spine_01", "mixamorig:Spine", "b2", "Bip01 Spine"}},
    [CHEST] = {WAIST, {0.f, 0.f, 1.22f}, {-.17f, -.11f, 0.f}, {.17f, .11f, .26f}, {"spine_02", "mixamorig:Spine1", "b3", "Bip01 Spine1"}},
    [NECK] = {CHEST, {0.f, 0.f, 1.49f}, {-.05f, -.05f, 0.f}, {.05f, .05f, .08f}, {"neck_01", "mixamorig:Neck", "b4", "Bip01 Neck"}},
    [HEAD] = {NECK, {0.f, 0.f, 1.58f}, {-.08f, -.11f, 0.f}, {.08f, .09f, .22f}, {"head", "mixamorig:Head", "b5", "Bip01 Head"}},
    [ARM_L] = {CHEST, {.235f, 0.f, 1.44f}, {-.045f, -.045f, -.28f}, {.045f, .045f, .03f}, {"upperarm_l", "mixamorig:LeftArm", "b6", "Bip01 L UpperArm"}},
    [FORE_L] = {ARM_L, {.235f, 0.f, 1.15f}, {-.04f, -.04f, -.25f}, {.04f, .04f, 0.f}, {"lowerarm_l", "mixamorig:LeftForeArm", "b7", "Bip01 L Forearm"}},
    [HAND_L] = {FORE_L, {.235f, 0.f, .89f}, {-.02f, -.045f, -.17f}, {.02f, .045f, 0.f}, {"hand_l", "mixamorig:LeftHand", "b8", "Bip01 L Hand"}},
    [ARM_R] = {CHEST, {-.235f, 0.f, 1.44f}, {-.045f, -.045f, -.28f}, {.045f, .045f, .03f}, {"upperarm_r", "mixamorig:RightArm", "b9", "Bip01 R UpperArm"}},
    [FORE_R] = {ARM_R, {-.235f, 0.f, 1.15f}, {-.04f, -.04f, -.25f}, {.04f, .04f, 0.f}, {"lowerarm_r", "mixamorig:RightForeArm", "b10", "Bip01 R Forearm"}},
    [HAND_R] = {FORE_R, {-.235f, 0.f, .89f}, {-.02f, -.045f, -.17f}, {.02f, .045f, 0.f}, {"hand_r", "mixamorig:RightHand", "b11", "Bip01 R Hand"}},
    [LEG_L] = {HIPS, {.09f, 0.f, .9f}, {-.07f, -.08f, -.41f}, {.07f, .08f, 0.f}, {"thigh_l", "mixamorig:LeftUpLeg", "b12", "Bip01 L Thigh"}},
    [SHIN_L] = {LEG_L, {.09f, -.01f, .48f}, {-.05f, -.05f, -.39f}, {.05f, .06f, 0.f}, {"calf_l", "mixamorig:LeftLeg", "b13", "Bip01 L Calf"}},
    [FOOT_L] = {SHIN_L, {.09f, .01f, .08f}, {-.045f, -.19f, -.08f}, {.045f, .07f, 0.f}, {"foot_l", "mixamorig:LeftFoot", "b14", "Bip01 L Foot"}},
    [LEG_R] = {HIPS, {-.09f, 0.f, .9f}, {-.07f, -.08f, -.41f}, {.07f, .08f, 0.f}, {"thigh_r", "mixamorig:RightUpLeg", "b15", "Bip01 R Thigh"}},
    [SHIN_R] = {LEG_R, {-.09f, -.01f, .48f}, {-.05f, -.05f, -.39f}, {.05f, .06f, 0.f}, {"calf_r", "mixamorig:RightLeg", "b16", "Bip01 R Calf"}},
    [FOOT_R] = {SHIN_R, {-.09f, .01f, .08f}, {-.045f, -.19f, -.08f}, {.045f, .07f, 0.f}, {"foot_r", "mixamorig:RightFoot", "b17", "Bip01 R Foot"}},
    [SWORD] = {ROOT, {-.235f, 0.f, .8f}, {-.012f, -.95f, -.012f}, {.012f, .1f, .012f}, {"weapon", "Sword", "b18", "Sword"}},
};
/// Each side of a box in so many squares a side: points enough to be felt.
static uint32_t CUT = 5;
static void box(Mem *m, V3s *at, Tris *tris, Hangs *skin, uint32_t bone, V3 lo, V3 hi) {
    for (int side = 0; side < 6; side++) {
        const int a = side / 2, u = (a + 1) % 3, v = (a + 2) % 3;
        const bool up = side & 1;
        const uint32_t first = (uint32_t)at->n;
        for (uint32_t i = 0; i <= CUT; i++) for (uint32_t j = 0; j <= CUT; j++) {
            V3 p;
            p.c[a] = up ? hi.c[a] : lo.c[a];
            p.c[u] = lo.c[u] + (hi.c[u] - lo.c[u]) * (float)i / (float)CUT;
            p.c[v] = lo.c[v] + (hi.c[v] - lo.c[v]) * (float)j / (float)CUT;
            PUSH(m, *at, p);
            PUSH(m, *skin, ((Hang){.c = {{(uint16_t)bone, 1.f}}}));
        }
        for (uint32_t i = 0; i < CUT; i++) for (uint32_t j = 0; j < CUT; j++) {
            const uint32_t q = first + i * (CUT + 1) + j, r = q + CUT + 1;
            PUSH(m, *tris, up ? ((Tri){{q, r, r + 1}}) : ((Tri){{q, r + 1, r}}));
            PUSH(m, *tris, up ? ((Tri){{q, r + 1, q + 1}}) : ((Tri){{q, q + 1, r + 1}}));
        }
    }
}
static Figure man(Mem *m, int called, float size) {
    Figure f = {.name = "Man"};
    V3s at = {0}; Tris tris = {0}; Ids of = {0};
    PUSH(m, f.mats, "Skin"); PUSH(m, f.parts, "Skin");
    for (uint32_t j = 0; j < BONES; j++) {
        const V3 here = v3(MAN[j].at[0], MAN[j].at[1], MAN[j].at[2]), up = MAN[j].up < 0 ? v3(0.f, 0.f, 0.f) : v3(MAN[MAN[j].up].at[0], MAN[MAN[j].up].at[1], MAN[MAN[j].up].at[2]);
        PUSH(m, f.joints, ((Joint){MAN[j].is[called], MAN[j].up < 0 ? NO_BONE : (size_t)MAN[j].up, trs_at(mul(sub(here, up), size))}));
        if (j) box(m, &at, &tris, &f.skin, j, mul(add(here, v3(MAN[j].lo[0], MAN[j].lo[1], MAN[j].lo[2])), size), mul(add(here, v3(MAN[j].hi[0], MAN[j].hi[1], MAN[j].hi[2])), size));
    }
    for (size_t i = 0; i < tris.n; i++) PUSH(m, of, 0);
    f.mesh = mesh_of_tris(m, at, tris);
    if (!mesh_set(m, &f.mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = of}) || !mesh_set(m, &f.mesh, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = of})) give_up("no such layer");
    return f;
}
typedef enum { SOUND, SINKS, HOVERS, LEANS, SLIDES, SEAM, SPIKE, KNEE, NECK_ROUND, THROUGH, LETS_GO, SWITCHED, DEAD, FAULTS } Fault;
static const struct { const char *check, *is; bool named; } TOLD[FAULTS] = {
    [SOUND] = {NULL, "as he is", false}, [SINKS] = {"ground", "sunk", false}, [HOVERS] = {"ground", "in the air", false}, [LEANS] = {"balance", "leaning", false}, [SLIDES] = {"slide", "sliding", false}, [SEAM] = {"loop", "not meeting", false},
    [SPIKE] = {"jump", "an arm that jumps", false}, [KNEE] = {"hinge", "a knee the wrong way", true}, [NECK_ROUND] = {"limit", "a neck turned round", true}, [THROUGH] = {"through", "an arm in the chest", false}, [LETS_GO] = {"held", "a sword let go", true},
    [SWITCHED] = {"stiff", "all at once", false}, [DEAD] = {"stiff", "stopping dead", false}};
static float swell(float x) { return x <= 0.f || x >= 1.f ? 0.f : 0.5f - 0.5f * cosf(x * 6.2831853f); }
static Quat about(float x, float y, float z, float degrees) { return quat_axis(v3(x, y, z), to_radians(degrees)); }
/// Two seconds of breathing at 30 a second, the fault from the middle on or in it.
static Clip acts(Mem *m, const Figure *f, Fault is, float size) {
    Clip c = {.name = "Idle", .fps = 30.f, .looped = true};
    enum { N = 61 };
    for (int i = 0; i < N; i++) {
        const float t = (float)i / (float)(N - 1), w = t * 6.2831853f, mid = swell((t - .25f) * 2.f);
        const bool busy = is == SWITCHED || is == DEAD;
        Pose p = {0};
        for (size_t j = 0; j < f->joints.n; j++) PUSH(m, p, f->joints.p[j].rest);
        #define TURN(j, q) p.p[j].r = quat_mul(p.p[j].r, q)
        TURN(WAIST, about(1.f, 0.f, 0.f, 1.5f * sinf(w)));
        TURN(CHEST, about(1.f, 0.f, 0.f, 1.5f * sinf(w - .5f)));
        TURN(HEAD, about(0.f, 0.f, 1.f, 4.f * sinf(w - .9f)));
        TURN(ARM_L, about(1.f, 0.f, 0.f, 2.f * sinf(w - .7f)));
        if (is == SINKS) p.p[HIPS].t.c[2] -= .12f * size * mid;
        if (is == HOVERS) p.p[ROOT].t.c[2] += .12f * size * (t > .2f && t < .8f ? leastf(1.f, mostf(0.f, leastf((t - .2f) * 10.f, (.8f - t) * 10.f))) : 0.f);
        if (is == LEANS) {
            // Over at the ankles and so for a second, the soles where they were.
            const float over = leastf(1.f, mostf(0.f, leastf(t - .1f, .9f - t) * 5.f));
            const Quat q = about(1.f, 0.f, 0.f, 28.f * over * over * (3.f - 2.f * over));
            const V3 heel = v3(0.f, .01f * size, .08f * size);
            p.p[HIPS] = (Trs){.t = add(heel, quat_turn(q, sub(p.p[HIPS].t, heel))), .r = q, .s = p.p[HIPS].s};
            TURN(FOOT_L, quat_inv(q));
            TURN(FOOT_R, quat_inv(q));
        }
        if (is == SLIDES) p.p[ROOT].t.c[0] += .3f * size * (.5f - .5f * cosf(w * .5f));
        if (is == SEAM) TURN(ARM_L, about(1.f, 0.f, 0.f, -30.f * t * t));
        if (is == SPIKE && i == 30) TURN(ARM_L, about(1.f, 0.f, 0.f, -55.f));
        if (is == KNEE) { TURN(LEG_L, about(1.f, 0.f, 0.f, 30.f * mid)); TURN(SHIN_L, about(1.f, 0.f, 0.f, -60.f * mid)); }
        if (is == NECK_ROUND) TURN(HEAD, about(0.f, 0.f, 1.f, 165.f * mid));
        if (is == THROUGH) TURN(ARM_L, about(0.f, 1.f, 0.f, 50.f * mid));
        if (is == LETS_GO) p.p[SWORD].t.c[2] -= .1f * size * swell((t - .35f) * 4.f);
        if (busy) {
            // From one pose to the next in a straight line, all of them in the same frame; or on their way and then not at all.
            const float s = is == DEAD ? sinf(leastf(t, .45f) * 13.96f) : t < .3f ? 0.f : t < .45f ? (t - .3f) * 7.f : t < .6f ? 1.f : t < .75f ? 1.f - (t - .6f) * 10.f : -.5f;
            const float still = is == DEAD && t > .45f ? .45f : t;
            for (size_t j = WAIST; j <= HAND_R; j++) p.p[j].r = quat_mul(f->joints.p[j].rest.r, about(j % 2 ? 1.f : .4f, 0.f, j % 3 ? .3f : 1.f, (j < ARM_L ? 8.f : -22.f) * s + (is == DEAD ? 3.f * sinf(still * 6.2831853f) : 0.f)));
            p.p[HIPS].t.c[2] -= .015f * size * (is == DEAD ? 0.f : s);
            c.name = "Gesture";
            c.looped = false;
        }
        PUSH(m, c.frames, p);
    }
    // A hand that holds goes with what it holds.
    if (is == SWITCHED || is == DEAD || is == LEANS || is == SLIDES || is == HOVERS || is == SINKS) {
        for (size_t i = 0; i < c.frames.n; i++) {
            const Pose g = rig_where(m, f, c.frames.p[i]), rest = rig_stands(m, f);
            const Trs *hand = &AT(g, HAND_R), *root = &AT(g, ROOT), *stood = &AT(rest, HAND_R), *lay = &AT(rest, SWORD);
            const Quat q = quat_mul(hand->r, quat_inv(stood->r));
            const V3 at = add(hand->t, quat_turn(q, sub(lay->t, stood->t)));
            c.frames.p[i].p[SWORD].t = quat_turn(quat_inv(root->r), sub(at, root->t));
            c.frames.p[i].p[SWORD].r = quat_mul(quat_inv(root->r), q);
        }
    }
    return c;
}
static bool has(const PlayedFaults *l, const char *check) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].is.check, check)) return true; return false; }
static void all_said(const PlayedFaults *l) { for (size_t i = 0; i < l->n; i++) printf("    %s %.2f: %s\n", l->p[i].is.check, (double)l->p[i].far, l->p[i].is.message); }
static bool right(const PlayedFaults *l, int called, Fault i, const char *by) {
    // Without a name nobody knows a knee from an elbow, nor a hand.
    const bool want = i && !(TOLD[i].named && called == 2);
    if (want ? has(l, TOLD[i].check) : !l->n || i) return true;
    printf("%s, bones as %s: %s %s\n", TOLD[i].is, MAN[HIPS].is[called], want ? "not told as" : "something is told", want ? TOLD[i].check : by);
    all_said(l);
    return false;
}
static int faults(float size, bool all) {
    bool ok = true;
    for (int called = 0; called < (all ? 4 : 1); called++) {
        Mem m;
        mem_open(&m);
        const Figure f = man(&m, called, size);
        const PlayedBody b = played_body(&m, &f, 2);
        for (Fault i = SOUND; i < FAULTS; i++) {
            const Clip c = acts(&m, &f, i, size);
            const PlayedFaults l = played_clip(&m, &b, &c);
            ok &= right(&l, called, i, "");
            for (size_t k = 0; k < l.n; k++) if (!(l.p[k].from <= l.p[k].to || !strcmp(l.p[k].is.check, "loop")) || !(l.p[k].at >= 0.f && l.p[k].at <= clip_length(&c) + 1e-3f) || !(l.p[k].far >= 1.f)) { printf("%s: %s from %g to %g s, worst at %g, %g\n", TOLD[i].is, l.p[k].is.check, (double)l.p[k].from, (double)l.p[k].to, (double)l.p[k].at, (double)l.p[k].far); ok = false; }
        }
        mem_close(&m);
    }
    if (ok) printf("%d faults told, nothing of him as he is\n", FAULTS - 1);
    return !ok;
}
static int written_(void) {
    bool ok = true;
    Mem m;
    mem_open(&m);
    Figure f = man(&m, 0, 1.f);
    for (Fault i = SOUND; i < FAULTS; i++) PUSH(&m, f.clips, acts(&m, &f, i, 1.f));
    static const FigMaps NONE_;
    const Bytes b = fig_write(&m, &f, &NONE_, true);
    Figure g;
    const char *why;
    if (!fig_read(&m, b.p, b.n, "man", 2, &g, &why)) { printf("%s\n", why); return 1; }
    const PlayedTolds made = played_told(&m, &f, false, 2), file = played_told(&m, &g, true, 3);
    for (Fault i = SOUND; i < FAULTS; i++) {
        ok &= right(&AT(made, i).is, 0, i, "of a recipe's") && right(&AT(file, i).is, 0, i, "of a file");
        if (made.p[i].is.n != file.p[i].is.n) { printf("%s: %zu of a recipe's, %zu of a file\n", TOLD[i].is, made.p[i].is.n, file.p[i].is.n); ok = false; }
    }
    // A stage that no file shows, a leap that is meant, weights that fell.
    const Stage round = {.floored = true};
    const struct Baked fell = {0};
    f.clips.p[SINKS].stage = &round;
    PUSH(&m, f.clips.p[HOVERS].tossed, ((V2){{.2f, 1.9f}}));
    f.clips.p[SPIKE].physics = &fell;
    const PlayedTolds again = played_told(&m, &f, false, 1);
    if (AT(again, SINKS).is.n || AT(again, HOVERS).is.n || AT(again, SPIKE).is.n || !AT(again, SLIDES).is.n) { printf("what a recipe has a reason for: %zu %zu %zu told, and %zu of a slide\n", again.p[SINKS].is.n, again.p[HOVERS].is.n, again.p[SPIKE].is.n, again.p[SLIDES].is.n); ok = false; }
    // Nothing to look at is no fault: no clip, no body, one bone, a clip of one frame.
    Figure bare = f, one = f;
    bare.clips = (Clips){0};
    one.clips = (Clips){0};
    Clip short_ = acts(&m, &f, SPIKE, 1.f);
    short_.frames.n = 1;
    PUSH(&m, one.clips, short_);
    const Figure none = {.name = "None"};
    if (played_told(&m, &bare, true, 1).n || played_told(&m, &none, true, 1).n || played_told(&m, &one, true, 1).p[0].is.n) { printf("something is said of nothing\n"); ok = false; }
    mem_close(&m);
    if (ok) printf("%d clips the same through a file\n", FAULTS);
    return !ok;
}
static int names_(void) {
    Mem m;
    mem_open(&m);
    const Figure f = man(&m, 1, 1.f);
    const PlayedBody b = played_body(&m, &f, 1);
    bool ok = true;
    const struct { Fault is; const char *name; bool told; } ALL[] = {{HOVERS, "Idle", true}, {HOVERS, "Swim_Loop", false}, {HOVERS, "Climbing", false}, {LEANS, "Death_01", false}, {LEANS, "Lean_Wall", false}, {SLIDES, "Ice_Skate", false}};
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Clip c = acts(&m, &f, ALL[i].is, 1.f);
        c.name = ALL[i].name;
        const PlayedFaults l = played_clip(&m, &b, &c);
        if (has(&l, TOLD[ALL[i].is].check) != ALL[i].told) { printf("%s called %s: %stold\n", TOLD[ALL[i].is].is, c.name, ALL[i].told ? "not " : ""); all_said(&l); ok = false; }
    }
    // A sword thrown away for good that is in the hand again in the next frame, for the next throw.
    Clip shot = acts(&m, &f, SOUND, 1.f);
    shot.name = "Throw";
    shot.looped = false;
    for (size_t i = 20; i < 50; i++) shot.frames.p[i].p[SWORD].t.c[1] -= .4f * (float)(i - 19);
    const PlayedFaults thrown = played_clip(&m, &b, &shot);
    if (has(&thrown, "jump")) { printf("a sword that was thrown is back in the hand:\n"); all_said(&thrown); ok = false; }
    // Shot by hand: each pose for three frames, from any frame on.
    for (int cut = 0; cut < 3; cut++) {
        const Clip c = acts(&m, &f, SWITCHED, 1.f), s = acts(&m, &f, SOUND, 1.f);
        Clip held = s;
        held.frames = (Poses){0};
        for (size_t i = (size_t)cut; i < 61 * 3; i++) PUSH(&m, held.frames, s.frames.p[i / 3]);
        held.fps = 30.f;
        const PlayedFaults l = played_clip(&m, &b, &held);
        if (l.n || c.frames.n != 61) { printf("each pose for three frames, from the %d. on: something is told\n", cut + 1); all_said(&l); ok = false; }
    }
    mem_close(&m);
    if (ok) printf("a name is a reason, and so is a pose held for three frames\n");
    return !ok;
}
static int strips(void) {
    Mem m;
    mem_open(&m);
    const Figure f = man(&m, 0, 1.f);
    const PlayedBody b = played_body(&m, &f, 2);
    size_t many = 0;
    bool ok = true;
    for (Fault i = SINKS; i < FAULTS; i++) {
        const Clip c = acts(&m, &f, i, 1.f);
        const PlayedFaults l = played_clip(&m, &b, &c);
        for (size_t k = 0; k < l.n; k++) for (int end = 0; end < 3; end++) {
            PlayedFault x = l.p[k];
            if (end) { x.at = x.from = x.to = end == 1 ? 0.f : clip_length(&c); if (k) break; }
            const ViewSheet s = played_strip(&m, &b, &c, &x);
            size_t seen = 0;
            for (size_t q = 0; q + 3 < s.rgba.n; q += 4) seen += s.rgba.p[q] > 100;
            if ((s.panes.n != 5 && (s.panes.n != 10 || x.bone == NO_BONE)) || s.wide > 1000 || s.high > 500 || s.rgba.n != (size_t)s.wide * s.high * 4 || seen < 2000) { printf("%s, %s: %zu pictures of %u x %u, %zu points of it light\n", TOLD[i].is, x.is.check, s.panes.n, s.wide, s.high, seen); ok = false; }
            many++;
        }
    }
    mem_close(&m);
    if (ok) printf("%zu strips\n", many);
    return !ok;
}
static int joined(void) {
    Mem m;
    mem_open(&m);
    const PlayedFault here[3] = {{.is = {.check = "slide", .message = "a"}, .far = 3.f}, {.is = {.check = "through", .message = "b"}, .far = 2.f}, {.is = {.check = "held", .message = "c", .error = true}, .far = 1.f}};
    PlayedFaults l = {0};
    for (int i = 0; i < 3; i++) PUSH(&m, l, here[i]);
    static const char *const OTHER[4] = {"slide", "lifeless", "torn", "poke"};
    bool ok = true;
    for (int filed = 0; filed < 2; filed++) {
        RigFindings all = {0};
        for (int i = 0; i < 4; i++) PUSH(&m, all, ((RigFinding){.check = OTHER[i], .message = "there"}));
        played_with(&m, &all, &l, filed);
        const char *said = "";
        for (size_t i = 0; i < all.n; i++) said = rig_words(&m, "%s %s", said, all.p[i].check);
        for (size_t i = 0; i < all.n; i++) if (!strcmp(all.p[i].check, "held") && all.p[i].error != filed) { printf("%s of %s\n", all.p[i].error ? "an error" : "a warning", filed ? "a file" : "a recipe's"); ok = false; }
        const char *want = filed ? " slide through held torn poke" : " held slide lifeless torn poke";
        if (strcmp(said, want)) { printf("%s:%s, not%s\n", filed ? "a file" : "a recipe", said, want); ok = false; }
    }
    mem_close(&m);
    if (ok) printf("once for a kind\n");
    return !ok;
}
static int odd_(uint32_t n) {
    size_t said = 0;
    for (uint32_t seed = 0; seed < n; seed++) {
        Mem m;
        mem_open(&m);
        Trial own = {.s = mixed(seed, 82), .bad = seed % 3 == 2, .m = &m, .sum = 1u}, *t = &own;
        Figure f = trial_dressed(t);
        for (int i = 0; i < 3; i++) { Clip c = trial_moved(t, &f, 1 + any(t, 30)); if (any(t, 3) == 0) c.name = "Walk"; if (any(t, 9) == 0) c.fps = any(t, 2) ? 0.f : NAN; if (any(t, 5) == 0 && c.frames.n && c.frames.p[0].n) c.frames.p[0].p[0].t.c[any(t, 3)] = any(t, 2) ? NAN : 1e30f; PUSH(&m, f.clips, c); }
        const PlayedTolds a = played_told(&m, &f, true, 1), b = played_told(&m, &f, true, 3), c = played_told(&m, &f, false, 2);
        for (size_t i = 0; i < a.n; i++) {
            const PlayedFaults *x = &a.p[i].is, *y = &AT(b, i).is;
            bool same = x->n == y->n;
            for (size_t k = 0; same && k < x->n; k++) same = !strcmp(x->p[k].is.message, y->p[k].is.message);
            if (!same) { printf("body %u, clip %zu: not the same on three threads\n", seed, i); return 1; }
            said += x->n + AT(c, i).is.n;
            if (x->n && a.on) (void)played_strip(&m, a.on, a.p[i].clip, &x->p[0]);
        }
        mem_close(&m);
    }
    printf("%u bodies, %zu things told\n", n, said);
    return 0;
}
static Tree *rig_of(Mem *m, const char *dir, Shelf *shelf, const char *ask) {
    Mem own;
    mem_open(&own);
    JsonWrong w;
    FigureCall k = {.m = m, .own = &own, .req = jot_read(m, jot_t(ask), &w), .root = dir, .threads = 2, .shelf = shelf};
    Tree *v = service_rig(&k);
    if (!v) printf("%s: %.*s\n", ask, TREE_T(jot_text(m, k.wrong, false)));
    mem_close(&own);
    return v;
}
static int away_(const char *path, const struct stat *is, int kind, struct FTW *at) { (void)is; (void)kind; (void)at; return remove(path); }
static int asked_(void) {
    char dir[] = "/tmp/art-played-XXXXXX";
    if (!mkdtemp(dir)) give_up("no folder");
    Mem m;
    mem_open(&m);
    static const FigMaps NONE_;
    Figure f = man(&m, 1, 1.f);
    Clip a = acts(&m, &f, SLIDES, 1.f), b = acts(&m, &f, SOUND, 1.f);
    a.name = "Act";
    PUSH(&m, f.clips, a); PUSH(&m, f.clips, b);
    const Bytes glb = fig_write(&m, &f, &NONE_, true);
    FILE *o = fopen(rig_words(&m, "%s/man.glb", dir), "wb");
    if (!o || fwrite(glb.p, 1, glb.n, o) != glb.n || fclose(o)) give_up("not written");
    Shelf shelf = {.dir = rig_words(&m, "%s/shelf", dir), .worth = 0., .cap = SHELF_CAP};
    bool ok = true;
    Text said[2] = {{0}};
    for (int i = 0; i < 2; i++) {
        const Tree *v = rig_of(&m, dir, &shelf, "{\"path\":\"man.glb\"}");
        if (!v) return 1;
        said[i] = jot_text(&m, v, false);
        const Tree *l = jot_get(v, "clips"), *found_ = l->n == 2 ? jot_get(l->p[0].is, "findings") : l;
        if (l->n != 2 || found_->n != 1 || !jot_is(jot_get(found_->p[0].is, "check"), "slide") || jot_yes(jot_get(l->p[0].is, "ok")) || !jot_yes(jot_get(l->p[1].is, "ok")) || !jot_none(jot_get(l->p[1].is, "findings")) || !jot_none(jot_get(l->p[0].is, "strip")) || jot_none(jot_get(v, "see"))) { printf("time %d: %.*s\n", i + 1, TREE_T(said[i])); ok = false; }
    }
    if (said[0].n != said[1].n || memcmp(said[0].p, said[1].p, said[0].n)) { printf("from the shelf it is told otherwise\n"); ok = false; }
    for (int i = 0; i < 2; i++) {
        const Tree *v = rig_of(&m, dir, &shelf, i ? "{\"path\":\"man.glb\",\"clip\":\"Idle\"}" : "{\"path\":\"man.glb\",\"clip\":\"Act\"}");
        Text p = {0};
        if (!v) return 1;
        const bool pictured = jot_word(jot_get(v, "preview"), &p);
        if (pictured == (i == 1) || (pictured && access(rig_words(&m, "%s/%.*s", dir, TREE_T(p)), R_OK))) { printf("clip %d: %s\n", i + 1, pictured ? "a picture of nothing, or one that is not there" : "no picture"); ok = false; }
    }
    nftw(dir, away_, 16, FTW_DEPTH | FTW_PHYS);
    mem_close(&m);
    if (ok) printf("a file asked of twice, and one clip with its picture\n");
    return !ok;
}
static int seeds(const char *to) {
    CUT = 1;
    Mem m;
    mem_open(&m);
    static const FigMaps NONE_;
    for (Fault i = SINKS; i + 1 < FAULTS + 1; i += 2) {
        Figure f = man(&m, i % 3 == 0 ? 1 : 0, 1.f);
        for (Fault k = i; k < i + 2 && k < FAULTS; k++) {
            Clip c = acts(&m, &f, k, 1.f);
            // Half the frames do.
            for (size_t q = 0; q * 2 < c.frames.n; q++) c.frames.p[q] = c.frames.p[q * 2];
            c.frames.n = (c.frames.n + 1) / 2;
            c.fps = 15.f;
            PUSH(&m, f.clips, c);
        }
        const Bytes b = fig_write(&m, &f, &NONE_, true);
        FILE *o = fopen(rig_words(&m, "%s/man-%d", to, (int)i), "wb");
        const uint8_t asked[3] = {64};
        if (!o || fwrite(asked, 1, 3, o) != 3 || fwrite(b.p, 1, b.n, o) != b.n || fclose(o)) { printf("%s: not written\n", to); return 1; }
        printf("%s and %s: %zu bytes\n", TOLD[i].is, i + 1 < FAULTS ? TOLD[i + 1].is : "nothing", b.n);
    }
    mem_close(&m);
    return 0;
}
int main(int argc, char **argv) {
    const char *is = argc > 1 ? argv[1] : "faults";
    if (!strcmp(is, "written")) return written_();
    if (!strcmp(is, "names")) return names_();
    if (!strcmp(is, "large")) return faults(100.f, false) || faults(23.f, false);
    if (!strcmp(is, "strip")) return strips();
    if (!strcmp(is, "joined")) return joined();
    if (!strcmp(is, "asked")) return asked_();
    if (!strcmp(is, "seeds") && argc > 2) return seeds(argv[2]);
    if (!strcmp(is, "odd")) return odd_(argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 12);
    return faults(1.f, true);
}
