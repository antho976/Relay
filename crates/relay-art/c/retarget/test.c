// Bodies as other programs make them, with nothing of theirs: a person of ours under other names, with other axes in its bones, arms held out, in
// centimetres, turned, with bones it had not and without some it had; then with none at all. Known, brought in, moved, given back.
//   test names <threads>   seven kinds of names, each with arms down and out: every bone found, its clips where they were to a tenth of a millimetre,
//                          and what is written the same bones, under their names, on what they hung
//   test hands <threads>   hands on one another and on hips, from a person onto a dwarf and a child
//   test fit <threads>     bodies with no bones at all, five of them, turned and in centimetres: how far each joint is from the true one; and one of
//                          fifty thousand faces: its skin goes from bone to bone without a leap
//   test odd <n>           n skeletons and bodies that are none, and people spoilt: refused with a reason, or brought in
//   test worn <threads>    a recipe on such a body from its file: gloves, boots, hair, a sword, and clips from a file with no body
// run: names 2
// run: hands 2
// run: fit 2
// run: odd 160
// run: worn 2
// threads: fit 8
// threads: worn 4
#include "make/make.h"
#include "retarget/in.h"
#include "groom/person.h"
#include "dress/swing.h"
#include "fig/fig.h"
#include <unistd.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
Figure judge_turned(Mem *m, const Figure *f, float degrees, float scale);           // judge/taken.c
void member_bend(const Figure *f, Pose p, const size_t limb[3], V3 to, const V3 *pole, float by, float soft);              // motion/move.h, whose words clash with those of a person made whole
static float both(void) { return chance() * 2.f - 1.f; }

// ---- as others call them
enum { MIXAMO, VRM, RIGIFY, BIP, NUMBERS, SMPL, SOURCE, KINDS };
static const char *const CALLED[KINDS] = {"Mixamo", "VRM", "Rigify", "Biped", "numbers", "SMPL", "Source"};
/// `*` is L or R, as each writes it; "" for a bone it has not.
static const char *const NAMES[][KINDS + 1] = {
    {"root", "", "Root", "root", "Bip01", "", "", ""},
    {"pelvis", "mixamorig:Hips", "J_Bip_C_Hips", "DEF-spine", "Bip01 Pelvis", "#", "Pelvis", "ValveBiped.Bip01_Pelvis"},
    {"spine_01", "mixamorig:Spine", "J_Bip_C_Spine", "DEF-spine.001", "Bip01 Spine", "#", "Spine1", "ValveBiped.Bip01_Spine"},
    {"spine_02", "mixamorig:Spine1", "J_Bip_C_Chest", "DEF-spine.002", "Bip01 Spine1", "#", "Spine2", "ValveBiped.Bip01_Spine1"},
    {"spine_03", "mixamorig:Spine2", "J_Bip_C_UpperChest", "DEF-spine.003", "Bip01 Spine2", "#", "Spine3", "ValveBiped.Bip01_Spine2"},
    {"spine_04", "", "", "", "", "", "", ""}, {"spine_05", "", "", "", "", "", "", ""},
    {"neck_01", "mixamorig:Neck", "J_Bip_C_Neck", "DEF-spine.004", "Bip01 Neck", "#", "Neck", "ValveBiped.Bip01_Neck1"},
    {"neck_02", "", "", "", "", "", "", ""},
    {"head", "mixamorig:Head", "J_Bip_C_Head", "DEF-spine.006", "Bip01 Head", "#", "Head", "ValveBiped.Bip01_Head1"},
    {"clavicle_*", "mixamorig:<Shoulder", "J_Bip_*_Shoulder", "DEF-shoulder.*", "Bip01 * Clavicle", "#", "*_Collar", "ValveBiped.Bip01_*_Clavicle"},
    {"upperarm_*", "mixamorig:<Arm", "J_Bip_*_UpperArm", "DEF-upper_arm.*", "Bip01 * UpperArm", "#", "*_Shoulder", "ValveBiped.Bip01_*_UpperArm"},
    {"lowerarm_*", "mixamorig:<ForeArm", "J_Bip_*_LowerArm", "DEF-forearm.*", "Bip01 * Forearm", "#", "*_Elbow", "ValveBiped.Bip01_*_Forearm"},
    {"hand_*", "mixamorig:<Hand", "J_Bip_*_Hand", "DEF-hand.*", "Bip01 * Hand", "#", "*_Wrist", "ValveBiped.Bip01_*_Hand"},
    {"thigh_*", "mixamorig:<UpLeg", "J_Bip_*_UpperLeg", "DEF-thigh.*", "Bip01 * Thigh", "#", "*_Hip", "ValveBiped.Bip01_*_Thigh"},
    {"calf_*", "mixamorig:<Leg", "J_Bip_*_LowerLeg", "DEF-shin.*", "Bip01 * Calf", "#", "*_Knee", "ValveBiped.Bip01_*_Calf"},
    {"foot_*", "mixamorig:<Foot", "J_Bip_*_Foot", "DEF-foot.*", "Bip01 * Foot", "#", "*_Ankle", "ValveBiped.Bip01_*_Foot"},
    {"ball_*", "mixamorig:<ToeBase", "J_Bip_*_ToeBase", "DEF-toe.*", "Bip01 * Toe0", "#", "*_Foot", "ValveBiped.Bip01_*_Toe0"}};
static const char *theirs(Mem *m, const char *is, int kind, size_t number) {
    const size_t n = strlen(is); const char side = n > 2 && is[n - 2] == '_' && (is[n - 1] == 'l' || is[n - 1] == 'r') ? is[n - 1] : 0; const char *as = NULL;
    for (size_t i = 0; i < sizeof NAMES / sizeof *NAMES; i++) if (!strncmp(NAMES[i][0], is, side ? n - 1 : n) && NAMES[i][0][side ? n - 1 : n] == (side ? '*' : 0)) as = NAMES[i][kind + 1];
    if (!as) {
        // A finger.
        static const char *const OF[5] = {"thumb", "index", "middle", "ring", "pinky"}, *const BIG[5] = {"Thumb", "Index", "Middle", "Ring", "Pinky"}; int d = 0;
        while (d < 5 && strncmp(is, OF[d], strlen(OF[d]))) d++;
        if (d == 5) return is;
        const int bit = is[strlen(OF[d]) + 2] - '0';
        if (kind == SMPL) return "";
        if (kind == MIXAMO) as = rig_words(m, "mixamorig:<Hand%s%d", BIG[d], bit);
        else if (kind == VRM) as = rig_words(m, "J_Bip_*_%s%d", d == 4 ? "Little" : BIG[d], bit);
        else if (kind == RIGIFY) as = d ? rig_words(m, "DEF-f_%s.%02d.*", OF[d], bit) : rig_words(m, "DEF-thumb.%02d.*", bit);
        else if (kind == NUMBERS) as = "#";
        else as = rig_words(m, "%sBip01%c*%cFinger%d%s", kind == SOURCE ? "ValveBiped." : "", kind == SOURCE ? '_' : ' ', kind == SOURCE ? '_' : ' ', d, bit == 1 ? "" : bit == 2 ? "1" : "2");
    }
    if (!strcmp(as, "#")) return rig_words(m, "Bone_%03zu", number);
    const char *star = strchr(as, '*'), *word = strchr(as, '<');
    if (star) return rig_words(m, "%.*s%c%s", (int)(star - as), as, side == 'l' ? 'L' : 'R', star + 1);
    if (word) return rig_words(m, "%.*s%s%s", (int)(word - as), as, side == 'l' ? "Left" : "Right", word + 1);
    return as;
}

// ---- one of ours made one of theirs
static Figure *man(Mem *m, const HeadLore *l, const char *kind, unsigned threads) { HumanRecipe h = of_kind(kind, 6000); const char *why = NULL; Figure *f = person(m, l, &h, threads, &why); if (!f) SAY("%s: %s\n", kind, why); f->morphs = (Morphs){0}; return f; }
static Quat swing(float x, float y, float z) { return quat_euler((D3){{(double)x, (double)y, (double)z}}); }
static size_t bone(const Figure *f, const char *is) { const size_t j = rig_joint(f, is); if (j == NO_BONE) SAY("%s has no %s\n", f->name, is); return j; }
/// It moves its arms, legs and back.
static Clip moves(Mem *m, const Figure *f, size_t frames) {
    Clip c = {.name = "Moves", .fps = 30.f}; static const char *const OF[] = {"spine_01", "head", "upperarm_l", "lowerarm_r", "hand_l", "thigh_r", "calf_l", "pelvis"};
    for (size_t i = 0; i < frames; i++) {
        Pose p = COPY_OF_(m, rig_rest(m, f));
        for (size_t k = 0; k < sizeof OF / sizeof *OF; k++) { const size_t j = rig_joint(f, OF[k]); const V3 a = chances(); if (j != NO_BONE) p.p[j].r = quat_mul(p.p[j].r, swing(a.c[0] * 40.f - 20.f, a.c[1] * 40.f - 20.f, a.c[2] * 40.f - 20.f)); }
        p.p[bone(f, "pelvis")].t.c[2] += 0.05f * both();
        PUSH(m, c.frames, p);
    }
    return c;
}
/// Where it stood it stands, its bones turned each its own way; `out`: with its arms straight out. Its clips go along.
static Figure strange(Mem *m, const Figure *f, int kind, bool out, unsigned threads) {
    const size_t n = f->joints.n; Pose p = COPY_OF_(m, rig_rest(m, f)); Quats own = {0}; Ats to = {0}, was = {0}; Figure o = *f;
    if (out) for (int s = 0; s < 2; s++) p.p[bone(f, s ? "upperarm_r" : "upperarm_l")].r = swing(0.f, s ? 45.f : -45.f, 0.f);
    const Pose g = rig_where(m, f, p);
    o.name = CALLED[kind]; o.joints = (Joints){0}; o.skin = (Hangs){0}; o.clips = (Clips){0};
    o.mesh.at = rig_posed(m, f, p, (Floats){0}, threads);
    for (size_t j = 0; j < n; j++) {
        const V3 a = chances(); PUSH(m, own, swing(a.c[0] * 360.f, a.c[1] * 170.f - 85.f, a.c[2] * 360.f));
        const char *is = theirs(m, f->joints.p[j].name, kind, was.n);
        PUSH(m, to, *is ? was.n : NO_BONE);
        if (!*is) continue;
        size_t up = f->joints.p[j].parent;
        while (up != NO_BONE && to.p[up] == NO_BONE) up = f->joints.p[up].parent;
        // Blender's have their limbs loose.
        const bool loose = kind == RIGIFY && (!strncmp(f->joints.p[j].name, "thigh", 5) || !strncmp(f->joints.p[j].name, "clavicle", 8));
        PUSH(m, was, j);
        PUSH(m, o.joints, ((Joint){.name = is, .parent = up == NO_BONE || loose ? NO_BONE : to.p[up]}));
    }
    // What hung on one it has not hangs on the one that held that.
    for (size_t v = 0; v < f->skin.n; v++) {
        Shares w = {0};
        for (int k = 0; k < HANGS; k++) if (f->skin.p[v].c[k].by > 0.f) {
            size_t j = f->skin.p[v].c[k].bone, i = 0;
            while (to.p[j] == NO_BONE && f->joints.p[j].parent != NO_BONE) j = f->joints.p[j].parent;
            const uint16_t b = to.p[j] == NO_BONE ? 0 : (uint16_t)to.p[j];
            while (i < w.n && w.p[i].bone != b) i++;
            if (i == w.n) PUSH(m, w, ((Share){b, 0.f}));
            w.p[i].by += f->skin.p[v].c[k].by;
        }
        PUSH(m, o.skin, rig_hang(w));
    }
#define TURNED(from, into) do { Pose l_ = {0}; for (size_t i = 0; i < was.n; i++) { Trs x_ = AT(from, was.p[i]); x_.r = quat_mul(x_.r, own.p[was.p[i]]); PUSH(m, l_, x_); } rig_locals(m, &o.joints, l_, &(into)); } while (0)
    Pose rest = {0};
    TURNED(g, rest);
    for (size_t i = 0; i < o.joints.n; i++) o.joints.p[i].rest = rest.p[i];
    for (size_t c = 0; c < f->clips.n; c++) {
        Clip x = f->clips.p[c]; x.frames = (Poses){0};
        for (size_t i = 0; i < f->clips.p[c].frames.n; i++) { const Pose at = rig_where(m, f, f->clips.p[c].frames.p[i]); Pose q = {0}; TURNED(at, q); PUSH(m, x.frames, q); }
        PUSH(m, o.clips, x);
    }
    return o;
}
static float worst(V3s a, V3s b) { float o = 0.f; if (a.n != b.n) SAY("%zu points, and %zu\n", a.n, b.n); for (size_t i = 0; i < a.n; i++) o = mostf(o, len(sub(a.p[i], b.p[i]))); return o; }

/// What goes on four legs is nobody: its shoulder blade is no upper arm, and it keeps its own names. Stood on its hind legs it is somebody.
static void fours(void) {
    static const struct { const char *name; int up; float at[3]; } WOLF[] = {{"root", -1, {0.f, 0.f, 0.f}}, {"pelvis", 0, {0.f, .3f, .7f}}, {"spine_01", 1, {0.f, .1f, .72f}}, {"spine_02", 2, {0.f, -.1f, .72f}}, {"spine_03", 3, {0.f, -.25f, .7f}},
        {"neck_01", 4, {0.f, -.4f, .78f}}, {"head", 5, {0.f, -.6f, .9f}}, {"thigh", 1, {.1f, .3f, .65f}}, {"shin", 7, {.1f, .25f, .4f}}, {"hock", 8, {.1f, .4f, .2f}}, {"hind_paw", 9, {.1f, .36f, .03f}},
        {"blade", 4, {.08f, -.2f, .68f}}, {"arm", 11, {.1f, -.32f, .5f}}, {"forearm", 12, {.1f, -.25f, .3f}}, {"fore_paw", 13, {.1f, -.28f, .03f}}};
    for (int stood = 0; stood < 2; stood++) {
        Mem m; mem_open(&m); Figure f = {.name = "SK_Fours"}; Ats up[2] = {{0}, {0}}; V3s at = {0};
        for (size_t i = 0; i < sizeof WOLF / sizeof *WOLF; i++) for (int k = 0; k < (WOLF[i].at[0] > 0.f ? 2 : 1); k++) {
            V3 p = v3(k ? -WOLF[i].at[0] : WOLF[i].at[0], WOLF[i].at[1], WOLF[i].at[2]);
            // Up on its hind legs about its hips: its back upright, its forelegs down at its sides.
            const bool back = i > 1 && i < 7, fore = i > 10;
            if (stood && back) p = v3(p.c[0], .3f, .7f + (.3f - p.c[1]));
            if (stood && fore) p = v3(p.c[0] * 2.f, .3f, i == 11 ? 1.2f : 1.2f - .22f * (float)(i - 11));
            const size_t on = WOLF[i].up < 0 ? NO_BONE : AT(up[up[1].n > (size_t)WOLF[i].up && k ? 1 : 0], WOLF[i].up);
            PUSH(&m, f.joints, ((Joint){WOLF[i].at[0] > 0.f ? rig_words(&m, "%s.%c", WOLF[i].name, k ? 'R' : 'L') : WOLF[i].name, on, {on == NO_BONE ? p : sub(p, AT(at, on)), {{0.f, 0.f, 0.f, 1.f}}, v3(1.f, 1.f, 1.f)}}));
            PUSH(&m, at, p);
            PUSH(&m, up[k], f.joints.n - 1);
            if (WOLF[i].at[0] <= 0.f) PUSH(&m, up[1], f.joints.n - 1);
        }
        const RetargetKnown k = retarget_known(&m, &f, (Pair2s){0});
        if (k.person != (stood == 1)) SAY("a wolf %s is %s\n", stood ? "on its hind legs" : "on four", k.person ? "a person" : "nobody");
        mem_close(&m);
    }
}
static void names(unsigned threads) {
    fours();
    Mem m; size_t found = 0, placed = 0;
    mem_open(&m);
    const HeadLore *l = skull_lore(&m, threads);
    Figure *two[2] = {man(&m, l, "human", threads), man(&m, l, "elf", threads)};
    for (int i = 0; i < 2; i++) PUSH(&m, two[i]->clips, moves(&m, two[i], 6));
    for (int kind = 0; kind < KINDS; kind++) for (int out = 0; out < 2; out++) {
        const Figure *f = two[kind % 2]; const char *why = NULL;
        const Figure s = strange(&m, f, kind, out, threads); Figure in = s; const RetargetKnown k = retarget_known(&m, &s, (Pair2s){0}); const RetargetWay way = retarget_way(&m, &s, (Pair2s){0});
        if (!k.person || way.turn != 0.f || way.scale != 1.f) SAY("%s: a person %d, turned %g, by %g\n", CALLED[kind], k.person, (double)way.turn, (double)way.scale);
        // Turned about and in centimetres it is told, and put right.
        for (int t = 1; t < 4; t++) {
            const Figure x = judge_turned(&m, &s, 90.f * (float)t, 100.f); const RetargetWay w = retarget_way(&m, &x, (Pair2s){0}); const float back = remainderf(w.turn + 90.f * (float)t, 360.f);
            if (fabsf(back) > 1.f || w.scale != 0.01f) SAY("%s, turned by %d: back by %g and %g\n", CALLED[kind], 90 * t, (double)w.turn, (double)w.scale);
        }
        if (!retarget_in(&m, &in, (Pair2s){0}, true, threads, &why)) SAY("%s: %s\n", CALLED[kind], why);
        // Every bone of ours that it has goes by our name, and is where it was.
        const Pose g = rig_stands(&m, f), h = rig_where(&m, &in, in.clips.p[0].frames.p[0]), w = rig_where(&m, f, f->clips.p[0].frames.p[0]); size_t number = 0;
        for (size_t j = 0; j < f->joints.n; j++) {
            const char *is = theirs(&m, f->joints.p[j].name, kind, number); if (!*is) continue;
            number++;
            // A finger with no words is told as far as the hand; a root is none of a person's.
            const size_t a = rig_joint(&in, f->joints.p[j].name), b = rig_joint(&in, is);
            if (!strcmp(f->joints.p[j].name, "root")) continue;
            if (a == NO_BONE || a != b) SAY("%s, arms %s: %s is %s\n", CALLED[kind], out ? "out" : "down", is, b == NO_BONE ? "nowhere" : in.joints.p[b].name);
            if (len(sub(h.p[a].t, w.p[j].t)) > 1e-4f) SAY("%s: %s is %.2f mm off in its clip\n", CALLED[kind], is, (double)len(sub(h.p[a].t, w.p[j].t)) * 1e3);
            found++;
        }
        placed += k.by_place;
        // Its arms are down now, and its skin goes with its clip as it did.
        const Pose r = rig_stands(&m, &in); const V3 arm = unit(sub(r.p[bone(&in, "lowerarm_l")].t, r.p[bone(&in, "upperarm_l")].t));
        if (fabsf(to_degrees(asinf(arm.c[2])) + 45.f) > 8.f) SAY("%s: its arm hangs at %.0f degrees\n", CALLED[kind], (double)to_degrees(asinf(arm.c[2])));
        const float off = worst(rig_posed(&m, &s, s.clips.p[0].frames.p[1], (Floats){0}, threads), rig_posed(&m, &in, in.clips.p[0].frames.p[1], (Floats){0}, threads));
        if (off > (out ? 0.012f : 1e-4f)) SAY("%s: its skin is %.2f mm off in its clip\n", CALLED[kind], (double)off * 1e3);
        // And back.
        const Figure o = retarget_out(&m, &in);
        if (o.joints.n != s.joints.n) SAY("%s: %zu bones, and %zu given back\n", CALLED[kind], s.joints.n, o.joints.n);
        for (size_t j = 0; j < o.joints.n; j++) {
            const size_t a = rig_joint(&s, o.joints.p[j].name), up = a == NO_BONE ? NO_BONE : s.joints.p[a].parent, now = o.joints.p[j].parent;
            if (a == NO_BONE) SAY("%s: %s is none of its\n", CALLED[kind], o.joints.p[j].name);
            // One that was loose hangs on the first now: a game wants one root.
            if (up == NO_BONE ? now != NO_BONE && o.joints.p[now].parent != NO_BONE && kind != RIGIFY : now == NO_BONE || strcmp(o.joints.p[now].name, s.joints.p[up].name)) SAY("%s: %s hangs on %s\n", CALLED[kind], o.joints.p[j].name, now == NO_BONE ? "nothing" : o.joints.p[now].name);
        }
        const float again = worst(rig_posed(&m, &in, in.clips.p[0].frames.p[2], (Floats){0}, threads), rig_posed(&m, &o, o.clips.p[0].frames.p[2], (Floats){0}, threads));
        if (again > 1e-4f) SAY("%s: given back it is %.2f mm off\n", CALLED[kind], (double)again * 1e3);
        (void)g;
    }
    // What is said of a bone stands; what is no bone is told.
    const Figure *f = two[0]; Figure s = strange(&m, f, NUMBERS, false, threads); const char *why = NULL; Pair2s map = {0};
    PUSH(&m, map, ((Pair2){"Bone_005", "head"}));
    if (!retarget_in(&m, &s, map, true, threads, &why) || strcmp(s.joints.p[bone(&s, "Bone_005")].name, "head")) SAY("a map: %s\n", why ? why : "not heeded");
    map.p[0].theirs = "Bone_999"; s = strange(&m, f, NUMBERS, false, threads);
    if (retarget_in(&m, &s, map, true, threads, &why) || !strstr(why, "Bone_999")) SAY("a map of what is not there is heeded\n");
    mem_close(&m);
    printf("%d bodies of others: %zu bones known, %zu of them by where they are\n", KINDS * 2, found, placed);
}

// ---- hands
static float between_hands(Mem *m, const Figure *f, Pose p) {
    const Pose g = rig_where(m, f, p); V3 at[2];
    for (int s = 0; s < 2; s++) at[s] = lerp(AT(g, bone(f, s ? "hand_r" : "hand_l")).t, AT(g, bone(f, s ? "middle_01_r" : "middle_01_l")).t, 0.85f);
    return len(sub(at[0], at[1]));
}
static void hands(unsigned threads) {
    static const char *const TO[] = {"dwarf", "child"}; Mem m; float was = 0.f, now = 0.f;
    mem_open(&m);
    const HeadLore *l = skull_lore(&m, threads); Figure *f = man(&m, l, "human", threads); Clip c = {.name = "Meet", .fps = 30.f};
    // Both hands before the chest, one on the other, and let go.
    for (int i = 0; i < 12; i++) {
        Pose p = COPY_OF_(&m, rig_rest(&m, f)); const Pose g = rig_stands(&m, f); const V3 chest = AT(g, bone(f, "spine_04")).t; const float up = i < 9 ? 1.f : 0.f;
        for (int s = 0; s < 2 && up > 0.f; s++) {
            const size_t limb[3] = {bone(f, s ? "upperarm_r" : "upperarm_l"), bone(f, s ? "lowerarm_r" : "lowerarm_l"), bone(f, s ? "hand_r" : "hand_l")};
            member_bend(f, p, limb, add(chest, v3(s ? -0.05f : 0.05f, -0.32f, 0.02f * (float)i)), NULL, 1.f, 0.f);
        }
        PUSH(&m, c.frames, p);
    }
    PUSH(&m, f->clips, c);
    const float want = between_hands(&m, f, c.frames.p[4]);
    for (size_t i = 0; i < sizeof TO / sizeof *TO; i++) {
        Figure *to = man(&m, l, TO[i], threads); Clip x; RetargetHands said; const char *why = NULL;
        if (!moved_onto(&m, f, &c, to, c.fps, (Pair2s){0}, &x, &why)) SAY("%s: %s\n", TO[i], why);
       
        const Pose there = rig_stands(&m, to), here = rig_stands(&m, f); const float size = AT(there, bone(to, "head")).t.c[2] / AT(here, bone(f, "head")).t.c[2], before = fabsf(between_hands(&m, to, x.frames.p[4]) - want * size);
        retarget_hands(f, &c, to, &x, &said);
        const float after = fabsf(between_hands(&m, to, x.frames.p[4]) - want * size);
        if (said.together < 8 || said.left > 0.03f || after > 0.03f + 0.25f * want * size) SAY("%s: %zu frames together, %.1f cm left, %.1f cm off\n", TO[i], said.together, (double)said.left * 100., (double)after * 100.);
        was = mostf(was, before); now = mostf(now, after);
        if (retarget_lost(&m, f, &c, to)) SAY("%s: %s\n", TO[i], retarget_lost(&m, f, &c, to));
    }
    mem_close(&m);
    printf("hands that meet, on two others: %.1f cm off at most, %.1f before\n", (double)now * 100., (double)was * 100.);
}

// ---- none at all
static float share_of(const Hang *h, uint16_t bone) { float x = 0.f; for (int k = 0; k < HANGS; k++) if (h->c[k].bone == bone) x += h->c[k].by; return x; }
/// What holds it goes over from one bone to the next, on a scan of many small faces too: how fast at most, in shares a hundredth of its height.
static float leaps(const Figure *f, float tall, bool belly) {
    float most_ = 0.f;
    for (size_t i = 0; i < f->mesh.corners.n; i++) {
        const uint32_t a = f->mesh.corners.p[i], b = f->mesh.corners.p[i % 3 == 2 ? i - 2 : i + 1]; const float far = len(sub(f->mesh.at.p[a], f->mesh.at.p[b])) / tall;
        if (far < 0.0005f || (belly && (fabsf(f->mesh.at.p[a].c[0]) > 0.2f * tall || fabsf(f->mesh.at.p[a].c[2] / tall - 0.6f) > 0.1f))) continue;
        float d = 0.f; const Hang *of[2] = {&f->skin.p[a], &f->skin.p[b]};
        for (int s = 0; s < 2; s++) for (int k = 0; k < HANGS; k++) {
            const uint16_t is = of[s]->c[k].bone; bool had = s && share_of(of[0], is) > 0.f;
            for (int q = 0; q < k; q++) if (of[s]->c[q].bone == is) had = true;
            if (!had) d += fabsf(share_of(of[0], is) - share_of(of[1], is));
        }
        most_ = mostf(most_, d / far * 0.01f);
    }
    return most_;
}
static void fit(unsigned threads) {
    static const char *const OF[] = {"human", "dwarf", "child", "elf", "giant"}; Mem m; float most_ = 0.f; const char *who = "";
    mem_open(&m);
    const HeadLore *l = skull_lore(&m, threads);
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) {
        Figure *f = man(&m, l, OF[i], threads); const char *why = NULL; Figure bare = *f; RetargetWay way; int turns = 0;
        bare.joints = (Joints){0}; bare.skin = (Hangs){0}; PUSH(&m, bare.joints, ((Joint){"scan", NO_BONE, TRS_HERE})); for (size_t v = 0; v < bare.mesh.at.n; v++) PUSH(&m, bare.skin, ((Hang){.c = {{0, 1.f}}}));
        Figure x = judge_turned(&m, &bare, 90.f * (float)(i % 4), i % 2 ? 100.f : 1.f);
        for (;; turns++) {
            if (turns > 3 || !retarget_fit(&m, &x, threads, &way, &why)) SAY("%s: %s\n", OF[i], why ? why : "turned round and round");
            if (way.turn == 0.f && way.scale == 1.f) break;
            x = judge_turned(&m, &x, way.turn, way.scale);
        }
        const Pose a = rig_stands(&m, f), b = rig_stands(&m, &x); const float tall = AT(a, bone(f, "head")).t.c[2] / 0.87f;
        for (size_t j = 0; j < f->joints.n; j++) {
            const size_t k = rig_joint(&x, f->joints.p[j].name); if (k == NO_BONE) SAY("%s has no %s\n", OF[i], f->joints.p[j].name);
            const float off = len(sub(a.p[j].t, b.p[k].t)) / tall;
            if (off > 0.085f) SAY("%s: %s is %.1f cm off\n", OF[i], f->joints.p[j].name, (double)(off * tall) * 100.);
            if (off > most_) { most_ = off; who = rig_words(&m, "%s of the %s", f->joints.p[j].name, OF[i]); }
        }
        for (size_t v = 0; v < x.skin.n; v++) { float all = 0.f; for (int k = 0; k < HANGS; k++) all += x.skin.p[v].c[k].by; if (fabsf(all - 1.f) > 1e-3f) SAY("%s: a point hangs by %g\n", OF[i], (double)all); }
    }
    // One of them in many small faces.
    Figure x = *man(&m, l, "human", threads); const char *why = NULL; const float tall = rig_stands(&m, &x).p[bone(&x, "head")].t.c[2] / 0.87f;
    x.mesh = mesh_triangulate(&m, &x.mesh); x.mesh = swing_finer(&m, &x.mesh, 0.007f * tall, 1e9f, threads); x.joints = (Joints){0}; x.skin = (Hangs){0}; x.morphs = (Morphs){0};
    PUSH(&m, x.joints, ((Joint){"scan", NO_BONE, TRS_HERE})); for (size_t v = 0; v < x.mesh.at.n; v++) PUSH(&m, x.skin, ((Hang){.c = {{0, 1.f}}}));
    if (!retarget_fit(&m, &x, threads, NULL, &why)) SAY("a dense one: %s\n", why);
    const float leap = leaps(&x, tall, true), hand_ = leaps(&x, tall, false);
    printf("%zu faces: its skin goes over by %.2f a hundredth of its height from hip to chest at most, %.1f between thumb and hand\n", x.mesh.corners.n / 3, (double)leap, (double)hand_);
    if (leap > 0.7f || hand_ > 5.f) SAY("its skin leaps\n");
    printf("5 bodies with no bones: every joint found, the worst %.1f %% of its height off, %s\n", (double)most_ * 100., who);
    mem_close(&m);
}

// ---- what is nobody
static void odd(size_t times) {
    size_t in = 0, no = 0, fits = 0; Mem all;
    mem_open(&all);
    const HeadLore *l = skull_lore(&all, 2); const Figure *whole = man(&all, l, "human", 2);
    for (size_t i = 0; i < times; i++) {
        Mem m; Figure f = {.name = "odd"}; const char *why = NULL; Pair2s map = {0}; static const char *const WORDS[] = {"Hips", "Spine", "L_Hand", "hand_l", "Bone", "", "LeftArm", "head", "Head", "DEF-thigh.L", "root", "foot_r", "DEF-thigh.L.001"};
        mem_open(&m);
        if (i % 2) {
            // Bones any way about, some of one name.
            const size_t n = 1 + die(90);
            for (size_t j = 0; j < n; j++) { const V3 a = chances(); const char *word = WORDS[die(sizeof WORDS / sizeof *WORDS)]; const bool hangs = j && die(12); const size_t on = hangs ? die((uint32_t)j) : NO_BONE; PUSH(&m, f.joints, ((Joint){word, on, trs_at(v3(a.c[0] - 0.5f, a.c[1] - 0.5f, a.c[2]))})); }
            for (size_t v = 0; v < 90; v++) { const V3 a = chances(); PUSH(&m, f.mesh.at, a); PUSH(&m, f.skin, ((Hang){.c = {{(uint16_t)die((uint32_t)n), 1.f}}})); }
        } else {
            // A person with bones let go, points thrown about, all of it a thousandth or a million as large.
            static const float BIG[] = {1.f, 1.f, 1e-6f, 1e6f, 1e30f, 0.f}; const float big = BIG[die(6)];
            const int kind = (int)die(KINDS); const bool turned = die(2);        // one after the other: in one call each compiler asks in an order of its own
            f = strange(&m, whole, kind, turned, 1);
            for (size_t j = 1; j < f.joints.n; j++) { if (!die(20)) f.joints.p[j].name = WORDS[die(sizeof WORDS / sizeof *WORDS)]; if (!die(30)) f.joints.p[j].parent = die((uint32_t)j); if (!die(40)) f.joints.p[j].rest.t = mul(chances(), 3.f); f.joints.p[j].rest.t = mul(f.joints.p[j].rest.t, big); }
            for (size_t v = 0; v < f.mesh.at.n; v++) { f.mesh.at.p[v] = mul(die(500) ? f.mesh.at.p[v] : mul(chances(), 9.f), big); if (big > 1e20f && !die(300)) f.mesh.at.p[v].c[1] = NAN; }
        }
        if (!die(3)) { const char *from = f.joints.p[die((uint32_t)f.joints.n)].name, *to = WORDS[die(sizeof WORDS / sizeof *WORDS)]; PUSH(&m, map, ((Pair2){from, to})); }
        const RetargetWay way = retarget_way(&m, &f, map);
        if (!(way.scale > 0.f)) SAY("made nothing of\n");
        Figure x = f;
        if (retarget_in(&m, &x, map, true, 2, &why)) {
            in++;
            const Figure o = retarget_out(&m, &x);
            if (x.joints.n != f.joints.n || o.joints.n != f.joints.n) SAY("%zu bones, %zu in, %zu out\n", f.joints.n, x.joints.n, o.joints.n);
            for (size_t j = 0; j < x.joints.n; j++) { if (x.joints.p[j].parent != NO_BONE && x.joints.p[j].parent >= j) SAY("in, a bone hangs on one after it\n"); if (o.joints.p[j].parent != NO_BONE && o.joints.p[j].parent >= j) SAY("out, a bone hangs on one after it\n"); }
        } else { no++; if (!why || !*why) SAY("refused without a reason\n"); }
        why = NULL; RetargetWay turn; x = f;
        if (retarget_fit(&m, &x, 2, die(2) ? &turn : NULL, &why)) fits++; else if (!why || !*why) SAY("no bones put in, without a reason\n");
        mem_close(&m);
    }
    // A person whose hips are said to be something else has no pelvis: that is told, and nothing goes on without one.
    Pair2s hips = {0}; Figure x = *whole; const char *why = NULL;
    PUSH(&all, hips, ((Pair2){"pelvis", "tail_01"}));
    if (retarget_in(&all, &x, hips, true, 2, &why) || !why || !strstr(why, "that is its pelvis")) SAY("hips called a tail: %s\n", why ? why : "brought in");
    mem_close(&all);
    printf("%zu odd ones: %zu brought in, %zu refused, bones put into %zu\n", times, in, no, fits);
}

// ---- a recipe on one
/// A stuff of a file's that is on none of its triangles goes without its pictures, and the rest keep theirs.
static void undressed(Mem *m, const Figure *f) {
    static const char *const JS[] = {"{\"name\": \"Dropped\", \"pbrMetallicRoughness\": {\"baseColorTexture\": {\"index\": 0}}}", "{\"name\": \"Kept\", \"pbrMetallicRoughness\": {\"baseColorTexture\": {\"index\": 1}}}", "{\"source\": 0}", "{\"source\": 1}"};
    static uint8_t PIC[2][16] = {"picture-dropped", "picture-of-kept"};
    Figure x = *f;
    Ids mat = {0};
    x.mats = (Words){0}; x.look = (FileLook){0}; x.maps = NULL; x.guest = (Guests){0};
    for (int i = 0; i < 4; i++) { Json j; JsonWrong w; if (!json_read(m, JS[i], strlen(JS[i]), &j, &w)) SAY("%s\n", w.why); if (i < 2) PUSH(m, x.look.materials, j); else PUSH(m, x.look.textures, j); }
    for (int i = 0; i < 2; i++) { PUSH(m, x.mats, i ? "Kept" : "Dropped"); PUSH(m, x.look.images, ((FileImage){"image/png", "", {PIC[i], 16, 16}})); }
    for (int on = 1; on >= 0; on--) {
        mat.n = 0;
        for (size_t t = 0; t < faces_of(&x.mesh); t++) PUSH(m, mat, on || t % 2);
        x.mesh.layers = (Layers){0};
        for (size_t i = 0; i < f->mesh.layers.n; i++) PUSH(m, x.mesh.layers, AT(f->mesh.layers, i));
        (void)mesh_give(m, &x.mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
        const Bytes b = fig_write(m, &x, &(FigMaps){0}, true);
        if (!memmem(b.p, b.n, "picture-of-kept", 15) || !memmem(b.p, b.n, "\"Dropped\"", 9)) SAY("a stuff that is worn without its picture, or one lost\n");
        if (!memmem(b.p, b.n, "picture-dropped", 15) != (on == 1)) SAY("the pictures of a stuff that nothing wears\n");
        if (on && !memmem(b.p, b.n, "\"index\":0", 9)) SAY("a texture under its old number\n");
    }
}
static void worn(unsigned threads) {
    static const char OF[] =
        "f = Figure(\"SK_Bought\")\nf.base(\"theirs.glb\")\nf.hair(\"bob\", color=\"#5a3a20\")\nf.shoes(\"ankle\", \"Boot\")\nf.gloves(\"work\", \"Leather\")\nf.socket(\"grip_r\", \"hand_r\")\n"
        "f.add(forge.sword(\"arming\"), at=\"grip_r\")\nf.done(lods=[])\nf.clip(\"Theirs\").use(\"clips.glb\", clip=\"Moves\")\nf.clip(\"Own\").use(\"theirs.glb\", clip=\"Moves\")\n"
        // Alone, on what the file lent: what grows there grows in a list of its own.
        "g = Figure(\"SK_Bare\")\ng.base(\"theirs.glb\", clips=False)\ng.hair(\"bob\")\ng.done(lods=[])\nh = Figure(\"SK_Scan\")\nh.base(\"scan.glb\", bones=\"fit\")\nh.add(solid.box((.02, .02, .1)), \"Iron\", at=\"hand_r\")\nh.done(lods=[])\nh.clip(\"Walk\").use(\"clips.glb\", clip=\"Moves\")\n";
    char folder[] = "/tmp/art-guest-XXXXXX", path[64]; Mem m; const FigMaps none = {0};
    mem_open(&m);
    if (!mkdtemp(folder)) SAY("no folder\n");
    const HeadLore *l = skull_lore(&m, threads); Figure *f = man(&m, l, "human", threads);
    PUSH(&m, f->clips, moves(&m, f, 4));
    const Figure s = strange(&m, f, MIXAMO, true, threads), t = strange(&m, f, VRM, false, threads); Figure bare = *f;
    bare.clips = (Clips){0}; bare.joints = (Joints){0}; bare.skin = (Hangs){0}; PUSH(&m, bare.joints, ((Joint){"scan", NO_BONE, TRS_HERE})); for (size_t v = 0; v < bare.mesh.at.n; v++) PUSH(&m, bare.skin, ((Hang){.c = {{0, 1.f}}}));
    const Bytes files[3] = {fig_write(&m, &s, &none, true), fig_write(&m, &t, &none, false), fig_write(&m, &bare, &none, true)}; static const char *const AS[3] = {"theirs", "clips", "scan"};
    for (int i = 0; i < 3; i++) { snprintf(path, sizeof path, "%s/%s.glb", folder, AS[i]); FILE *o = fopen(path, "wb"); if (!o || fwrite(files[i].p, 1, files[i].n, o) != files[i].n || fclose(o)) SAY("%s cannot be written\n", path); }
    MakeTool *tool = make_open(&(MakeSet){.threads = threads}); MakeFiles out; MakeNotes notes; MakeWrong wrong; size_t bytes = 0;
    if (!make_recipe(tool, &m, &(MakeAsk){.file = "worn.star", .text = OF, .n = strlen(OF), .root = folder}, &out, &notes, &wrong)) SAY("%u:%u: %s\n", wrong.line, wrong.col, wrong.message);
    bool named = false;
    for (size_t i = 0; i < out.n; i++) { bytes += out.p[i].b.n; if (strstr(out.p[i].name, "SK_Bought")) named |= memmem(out.p[i].b.p, out.p[i].b.n, "mixamorig:LeftForeArm", 21) && !memmem(out.p[i].b.p, out.p[i].b.n, "\"lowerarm_l\"", 12); }
    if (!named) SAY("written under our names\n");
    undressed(&m, &bare);
    make_close(tool);
    // A solid of a file that is clips alone is still refused.
    tool = make_open(&(MakeSet){.threads = threads});
    static const char SOLID[] = "a = Asset(\"SM_A\")\na.add(solid.file(\"clips.glb\"), \"Iron\")\na.done()\n";
    if (make_recipe(tool, &m, &(MakeAsk){.file = "solid.star", .text = SOLID, .n = strlen(SOLID), .root = folder}, &out, &notes, &wrong) || !wrong.message || !strstr(wrong.message, "clips.glb")) SAY("a solid was made of clips\n");
    make_close(tool);
    for (int i = 0; i < 3; i++) { snprintf(path, sizeof path, "%s/%s.glb", folder, AS[i]); unlink(path); }
    rmdir(folder);
    mem_close(&m);
    printf("three figures on files of others: %zu bytes\n", bytes);
}

int main(int n, char **a) {
    const unsigned long k = n > 2 ? strtoul(a[2], NULL, 10) : 2;
    if (n > 1 && !strcmp(a[1], "names")) names((unsigned)k);
    else if (n > 1 && !strcmp(a[1], "hands")) hands((unsigned)k);
    else if (n > 1 && !strcmp(a[1], "fit")) fit((unsigned)k);
    else if (n > 1 && !strcmp(a[1], "odd")) odd(k);
    else if (n > 1 && !strcmp(a[1], "worn")) worn((unsigned)k);
    else { puts("test names|hands|fit|odd|worn <n>"); return 1; }
    return 0;
}
