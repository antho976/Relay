// A face to be seen close: one that has the 52 shapes of face capture (human/speak.c). Thirty feelings with a left and a right that differ,
// speech whose lips shut on m, b and p and whose tongue goes up and out, eyes that turn with their lids and keep still on a point; and, on any
// face, the later eighteen feelings and somebody who listens.
#include <float.h>
#include "human/spoken.h"
#include "talk/in.h"

static size_t shape_of(const Figure *f, const char *name) { for (size_t i = 0; i < f->morphs.n; i++) if (!strcmp(f->morphs.p[i].name, name)) return i; return NO_BONE; }
bool talk_close(const Figure *f) { return shape_of(f, "jawOpen") != NO_BONE; }
/// The shapes of a name without its side, the left one first; one that has no sides is both.
typedef struct { size_t c[2]; } Pair;
static Pair pair_of(Mem *m, const Figure *f, const char *name) {
    size_t i = shape_of(f, name);
    if (i != NO_BONE) return (Pair){{i, i}};
    return (Pair){{shape_of(f, rig_words(m, "%sLeft", name)), shape_of(f, rig_words(m, "%sRight", name))}};
}
Ats talk_also(Mem *m, const Figure *f, const char *name) {
    Ats o = {0};
    const char *is;
    for (int k = 0; (is = speak_also(name, k)); k++) { size_t i = shape_of(f, is); if (i != NO_BONE) PUSH(m, o, i); }
    return o;
}
/// The other way round, for a face that has only those: which old shape, and how much of it.
static const struct { const char *is, *old; float by; } LESS[13] = {{"mouthSmile", "smile", 1.f}, {"mouthFrown", "frown", 1.f}, {"jawOpen", "jaw_open", 1.f}, {"mouthPucker", "pucker", 1.f}, {"mouthFunnel", "pucker", 0.6f},
    {"browInnerUp", "brow_up", 0.85f}, {"browOuterUp", "brow_up", 0.6f}, {"browDown", "brow_down", 1.f}, {"eyeSquint", "squint", 0.8f}, {"cheekSquint", "squint", 0.5f}, {"noseSneer", "sneer", 1.f}, {"mouthUpperUp", "sneer", 0.5f}, {"eyeBlink", "blink", 1.f}};
static Pair less_of(Mem *m, const Figure *f, const char *name, float *by) {
    *by = 1.f;
    for (int i = 0; i < 13; i++) if (!strcmp(LESS[i].is, name)) {
        *by = LESS[i].by;
        size_t one = shape_of(f, LESS[i].old);
        if (one != NO_BONE) return (Pair){{one, one}};
        return (Pair){{shape_of(f, rig_words(m, "%s_l", LESS[i].old)), shape_of(f, rig_words(m, "%s_r", LESS[i].old))}};
    }
    return (Pair){{NO_BONE, NO_BONE}};
}

size_t talk_less(Mem *m, const Figure *f, const char *name, float *by) {
    size_t n = strlen(name);
    int side = n > 4 && !strcmp(name + n - 4, "Left") ? 0 : n > 5 && !strcmp(name + n - 5, "Right") ? 1 : -1;
    Pair p = less_of(m, f, side < 0 ? name : rig_words(m, "%.*s", (int)(n - (side ? 5 : 4)), name), by);
    return SPOT(p.c, side == 1);
}

// ---- feelings
/// One shape of a feeling, left and right. What has no sides goes by its left.
typedef struct { const char *shape; float l, r; } Pull;
/// `head`: how far it nods, turns to its left and leans to its left, in degrees.
typedef struct { Pull of[13]; float head[3]; } Mood;
#define BOTH(n, x) {n, x, x}
static const Mood MOODS[30] = {
    // The twelve there were, as talk_FEELINGS has them.
    {{{"mouthSmile", 0.84f, 0.90f}, BOTH("cheekSquint", 0.75f), {"eyeSquint", 0.36f, 0.32f}, {"mouthUpperUp", 0.18f, 0.22f}, BOTH("browOuterUp", 0.14f), BOTH("mouthDimple", 0.15f), {"jawOpen", 0.06f, 0.f}}, {-2.f, 0.f, 2.f}},
    {{{"mouthSmile", 0.48f, 0.55f}, {"cheekSquint", 0.28f, 0.34f}, BOTH("eyeSquint", 0.14f), {"mouthDimple", 0.12f, 0.2f}}, {0.f, 0.f, 1.5f}},
    {{{"mouthSmile", 0.06f, 0.62f}, {"mouthDimple", 0.f, 0.5f}, {"cheekSquint", 0.05f, 0.38f}, {"eyeSquint", 0.16f, 0.3f}, {"browOuterUp", 0.32f, 0.f}, {"browDown", 0.f, 0.18f}, BOTH("mouthPress", 0.14f)}, {-2.f, 0.f, 3.f}},
    {{{"browInnerUp", 0.85f, 0.f}, BOTH("browDown", 0.16f), {"mouthFrown", 0.66f, 0.6f}, {"mouthShrugLower", 0.34f, 0.f}, BOTH("eyeBlink", 0.16f), BOTH("eyeLookDown", 0.22f), BOTH("cheekSquint", 0.12f)}, {5.f, 0.f, 2.f}},
    {{{"browDown", 1.f, 0.94f}, BOTH("eyeSquint", 0.5f), BOTH("eyeWide", 0.22f), {"noseSneer", 0.34f, 0.42f}, BOTH("mouthPress", 0.5f), BOTH("mouthFrown", 0.32f), {"jawForward", 0.25f, 0.f}, {"mouthRollLower", 0.15f, 0.f}}, {4.f, 0.f, 0.f}},
    {{{"browInnerUp", 0.95f, 0.f}, {"browOuterUp", 0.42f, 0.36f}, BOTH("browDown", 0.26f), BOTH("eyeWide", 0.8f), {"mouthStretch", 0.55f, 0.62f}, {"jawOpen", 0.16f, 0.f}, BOTH("mouthLowerDown", 0.2f)}, {-4.f, 0.f, 0.f}},
    {{{"browInnerUp", 0.95f, 0.f}, {"browOuterUp", 0.92f, 0.86f}, BOTH("eyeWide", 0.62f), {"jawOpen", 0.42f, 0.f}, {"mouthFunnel", 0.14f, 0.f}}, {-3.f, 0.f, 0.f}},
    {{{"noseSneer", 0.95f, 0.8f}, {"mouthUpperUp", 0.62f, 0.46f}, {"browDown", 0.42f, 0.5f}, BOTH("eyeSquint", 0.5f), BOTH("cheekSquint", 0.5f), {"mouthShrugLower", 0.3f, 0.f}, BOTH("mouthFrown", 0.34f)}, {-3.f, -5.f, 0.f}},
    {{BOTH("browDown", 0.8f), {"browInnerUp", 0.3f, 0.f}, {"cheekSquint", 0.9f, 0.8f}, {"eyeSquint", 0.9f, 0.82f}, {"eyeBlink", 0.4f, 0.32f}, BOTH("noseSneer", 0.55f), BOTH("mouthUpperUp", 0.4f), {"mouthStretch", 0.55f, 0.45f}, {"jawOpen", 0.12f, 0.f}}, {5.f, 0.f, 3.f}},
    {{BOTH("browDown", 0.74f), BOTH("eyeSquint", 0.55f), BOTH("cheekSquint", 0.36f), {"noseSneer", 0.4f, 0.5f}, BOTH("mouthPress", 0.75f), BOTH("mouthStretch", 0.3f), {"jawForward", 0.16f, 0.f}, {"mouthRollLower", 0.22f, 0.f}}, {4.f, 0.f, 0.f}},
    {{{"browDown", 0.5f, 0.05f}, {"browOuterUp", 0.f, 0.66f}, {"eyeSquint", 0.36f, 0.1f}, BOTH("mouthPress", 0.3f), {"mouthLeft", 0.26f, 0.f}, {"mouthShrugLower", 0.26f, 0.f}, BOTH("mouthFrown", 0.2f)}, {-1.f, 0.f, 4.f}},
    {{BOTH("eyeBlink", 0.34f), {"browInnerUp", 0.16f, 0.f}, BOTH("mouthFrown", 0.24f), {"jawOpen", 0.06f, 0.f}, BOTH("eyeLookDown", 0.16f)}, {6.f, 0.f, 2.f}},
    // laugh, tender, proud, hope, shy, guilt
    {{{"mouthSmile", 1.f, 0.95f}, BOTH("cheekSquint", 1.f), BOTH("eyeSquint", 0.6f), BOTH("eyeBlink", 0.26f), {"jawOpen", 0.4f, 0.f}, BOTH("mouthUpperUp", 0.48f), BOTH("mouthLowerDown", 0.26f), BOTH("browOuterUp", 0.16f), BOTH("noseSneer", 0.16f)}, {-8.f, 0.f, 3.f}},
    {{{"mouthSmile", 0.34f, 0.38f}, {"browInnerUp", 0.42f, 0.f}, BOTH("eyeSquint", 0.16f), BOTH("eyeBlink", 0.12f), BOTH("cheekSquint", 0.24f), BOTH("mouthDimple", 0.1f)}, {2.f, 0.f, 6.f}},
    {{BOTH("mouthSmile", 0.3f), BOTH("mouthPress", 0.32f), BOTH("mouthDimple", 0.26f), {"browOuterUp", 0.28f, 0.34f}, BOTH("eyeBlink", 0.18f), {"mouthShrugLower", 0.16f, 0.f}}, {-7.f, 0.f, 0.f}},
    {{{"browInnerUp", 0.6f, 0.f}, BOTH("browOuterUp", 0.3f), BOTH("eyeWide", 0.26f), {"mouthSmile", 0.26f, 0.32f}, BOTH("cheekSquint", 0.12f), {"jawOpen", 0.05f, 0.f}, BOTH("eyeLookUp", 0.12f)}, {-5.f, 0.f, 1.f}},
    {{{"mouthSmile", 0.42f, 0.26f}, BOTH("mouthPress", 0.34f), {"mouthRollLower", 0.32f, 0.f}, {"browInnerUp", 0.36f, 0.f}, BOTH("eyeLookDown", 0.5f), {"eyeLookOutLeft", 0.3f, 0.f}, {"eyeLookInRight", 0.3f, 0.f}, BOTH("cheekSquint", 0.24f)}, {9.f, 6.f, 4.f}},
    {{{"browInnerUp", 0.62f, 0.f}, BOTH("browDown", 0.26f), BOTH("eyeLookDown", 0.62f), BOTH("mouthPress", 0.5f), BOTH("mouthFrown", 0.36f), {"mouthRollLower", 0.2f, 0.f}, {"mouthShrugLower", 0.2f, 0.f}}, {11.f, -3.f, 0.f}},
    // grief, worry, terror, rage, contempt, bored
    {{{"browInnerUp", 1.f, 0.f}, BOTH("browDown", 0.46f), BOTH("cheekSquint", 0.6f), {"eyeSquint", 0.66f, 0.6f}, {"eyeBlink", 0.34f, 0.3f}, {"mouthFrown", 0.86f, 0.78f}, {"mouthStretch", 0.36f, 0.44f}, {"jawOpen", 0.15f, 0.f}, BOTH("mouthLowerDown", 0.32f), {"mouthShrugLower", 0.5f, 0.f}, BOTH("noseSneer", 0.2f)}, {7.f, 0.f, 3.f}},
    {{{"browInnerUp", 0.76f, 0.f}, {"browDown", 0.42f, 0.36f}, BOTH("eyeSquint", 0.14f), {"mouthPress", 0.4f, 0.3f}, BOTH("mouthFrown", 0.3f), {"mouthStretch", 0.18f, 0.1f}, {"mouthRollLower", 0.24f, 0.f}}, {2.f, 0.f, 1.f}},
    {{{"browInnerUp", 1.f, 0.f}, BOTH("browOuterUp", 0.6f), BOTH("browDown", 0.34f), BOTH("eyeWide", 1.f), {"jawOpen", 0.5f, 0.f}, {"mouthStretch", 0.86f, 0.95f}, BOTH("mouthLowerDown", 0.5f), BOTH("mouthUpperUp", 0.2f), BOTH("noseSneer", 0.2f)}, {-8.f, 0.f, 0.f}},
    {{BOTH("browDown", 1.f), {"noseSneer", 0.86f, 0.95f}, BOTH("eyeWide", 0.44f), BOTH("eyeSquint", 0.4f), BOTH("cheekSquint", 0.36f), {"mouthUpperUp", 0.66f, 0.78f}, BOTH("mouthLowerDown", 0.7f), {"jawOpen", 0.3f, 0.f}, BOTH("mouthStretch", 0.36f), {"jawForward", 0.3f, 0.f}}, {6.f, 0.f, 0.f}},
    {{{"mouthDimple", 0.f, 0.9f}, {"mouthSmile", 0.f, 0.26f}, {"mouthUpperUp", 0.f, 0.3f}, {"noseSneer", 0.f, 0.26f}, BOTH("mouthPress", 0.28f), BOTH("eyeBlink", 0.24f), {"browOuterUp", 0.3f, 0.f}}, {-6.f, 4.f, -2.f}},
    {{{"eyeBlink", 0.46f, 0.42f}, {"browOuterUp", 0.18f, 0.12f}, BOTH("mouthFrown", 0.14f), BOTH("mouthPress", 0.16f), {"mouthRight", 0.22f, 0.f}, {"cheekPuff", 0.12f, 0.f}, {"eyeLookOutLeft", 0.3f, 0.f}, {"eyeLookInRight", 0.3f, 0.f}}, {2.f, 5.f, 7.f}},
    // confused, curious, determined, awe, suspicion, calm
    {{{"browDown", 0.72f, 0.26f}, {"browInnerUp", 0.34f, 0.f}, {"browOuterUp", 0.f, 0.36f}, {"eyeSquint", 0.5f, 0.24f}, {"mouthUpperUp", 0.26f, 0.f}, {"jawOpen", 0.07f, 0.f}, {"mouthFrown", 0.12f, 0.22f}}, {1.f, 0.f, 8.f}},
    {{{"browInnerUp", 0.42f, 0.f}, {"browOuterUp", 0.56f, 0.76f}, {"eyeWide", 0.26f, 0.32f}, {"mouthSmile", 0.1f, 0.16f}, {"jawOpen", 0.05f, 0.f}, {"mouthFunnel", 0.1f, 0.f}}, {3.f, 0.f, 6.f}},
    {{BOTH("browDown", 0.62f), BOTH("eyeSquint", 0.4f), BOTH("mouthPress", 0.62f), {"jawForward", 0.3f, 0.f}, {"mouthShrugLower", 0.32f, 0.f}, BOTH("mouthDimple", 0.12f)}, {4.f, 0.f, 0.f}},
    {{{"browInnerUp", 0.62f, 0.f}, BOTH("browOuterUp", 0.5f), BOTH("eyeWide", 0.46f), {"jawOpen", 0.28f, 0.f}, {"mouthFunnel", 0.1f, 0.f}, BOTH("mouthSmile", 0.1f), BOTH("eyeLookUp", 0.2f)}, {-7.f, 0.f, 0.f}},
    {{{"browDown", 0.6f, 0.34f}, {"eyeSquint", 0.8f, 0.62f}, BOTH("eyeBlink", 0.12f), BOTH("mouthPress", 0.42f), {"mouthRight", 0.18f, 0.f}, {"eyeLookInLeft", 0.3f, 0.f}, {"eyeLookOutRight", 0.3f, 0.f}}, {3.f, 9.f, 0.f}},
    {{BOTH("mouthSmile", 0.1f), BOTH("eyeBlink", 0.09f), BOTH("eyeSquint", 0.05f), BOTH("mouthPress", 0.06f)}, {0.f, 0.f, 0.f}},
};
/// What would hold the lips together, or the jaw, against a word.
static bool mutes(const char *shape) { return starts_with(shape, "mouthPress") || starts_with(shape, "mouthRoll") || starts_with(shape, "mouthShrug") || starts_with(shape, "mouthPucker") || starts_with(shape, "jaw") || starts_with(shape, "mouthFunnel") || starts_with(shape, "mouthStretch"); }
/// How much is being said at a moment, by what was said in the clip before.
static float said_at(const Clip *c, double t) {
    float o = 0.f;
    for (size_t i = 0; i < c->did.n; i++) {
        const Json *say = json_get(&c->did.p[i], "say");
        double a, b;
        if (say->kind == JSON_OBJECT && json_f64(json_get(say, "from"), &a) && json_f64(json_get(say, "to"), &b)) o = mostf(o, quick((float)((t - a + 0.12) / 0.12)) * quick((float)((b + 0.2 - t) / 0.2)));
    }
    return o;
}
/// A turn of the head over all it does, in degrees: down, to its left, and leant to its left.
static void head_goes(Pose rest, Pose p, size_t head, float nod, float turn, float lean) {
    member_give(rest, p, head, quat_mul(quat_axis(ZWAY, to_radians(turn)), quat_mul(quat_axis(XWAY, to_radians(nod)), quat_axis(YWAY, to_radians(lean)))));
}
bool talk_mood(Mem *m, const Figure *f, Clip *c, size_t which, float much, double from, double to, double fade, uint64_t seed) {
    const Mood *o = &SPOT(MOODS, which);
    const bool close = talk_close(f);
    double whole = (double)clip_length(c);
    Chance dice = chance_new(seed ^ 0xFACE);
    bool any = false;
    #define THERE(t, late) ((from <= 0. ? 1.f : quick((float)(((t) - from - (late)) / fade))) * (to >= whole ? 1.f : quick((float)((to + fade - (t)) / (fade * 1.5)))))
    for (int k = 0; k < 13 && o->of[k].shape; k++) {
        Pull part = o->of[k];
        float by = 1.f;
        Pair all = close ? pair_of(m, f, part.shape) : less_of(m, f, part.shape, &by);
        // The eyes and brows first, then the mouth; no two on one frame.
        double late = (starts_with(part.shape, "brow") || starts_with(part.shape, "eye") ? 0. : 0.05) + 0.015 * (double)k;
        float p = chance_roll(&dice) * TAUf, q = chance_within(&dice, 0.35f, 0.6f);
        for (int s = 0; s < 2; s++) {
            if (all.c[s] == NO_BONE || (s && all.c[1] == all.c[0])) continue;
            // A face whose shapes have no sides takes the stronger one.
            float pull = (all.c[0] == all.c[1] ? mostf(part.l, part.r) : s ? part.r : part.l) * by * much;
            any = true;
            for (size_t i = 0; pull > 0.f && i < c->frames.n; i++) {
                double t = at_frame(c, i);
                float lives = c->looped ? 1.f : 1.f - 0.09f * (0.5f + 0.5f * sinf((float)t * q * TAUf + p + 0.6f * (float)s));
                raise_to(c, i, all.c[s], pull * THERE(t, late) * lives * (mutes(part.shape) ? 1.f - 0.85f * said_at(c, t) : 1.f));
            }
        }
    }
    size_t head = talk_bone(m, f, "head");
    if (any && head != NO_BONE && (o->head[0] != 0.f || o->head[1] != 0.f || o->head[2] != 0.f)) {
        Pose rest = rig_stands(m, f);
        for (size_t i = 0; i < c->frames.n; i++) {
            float on = THERE(at_frame(c, i), 0.03) * leastf(much, 1.5f);
            if (on > 0.f) head_goes(rest, c->frames.p[i], head, o->head[0] * on, o->head[1] * on, o->head[2] * on);
        }
    }
    #undef THERE
    return any;
}

// ---- speech
enum { S_JAW, S_FUNNEL, S_PUCKER, S_SMILE, S_STRETCH, S_UPPER, S_LOWER, S_ROLL, S_TUCK, S_PRESS, S_TIP, S_OUT, SPOKEN };
static const char *const SPEAKS[SPOKEN] = {"jawOpen", "mouthFunnel", "mouthPucker", "mouthSmile", "mouthStretch", "mouthUpperUp", "mouthLowerDown", "mouthRollLower", "mouthRollUpper", "mouthPress", "tongueUp", "tongueOut"};
/// Each mouth by those, and how much it has its way with the sounds beside it: a vowel gives way to lips that must meet.
static const struct { float to[SPOKEN], rules; } CLOSE[MOUTHS + 1] = {
    [M_REST] = {{0.f}, 0.8f},
    [M_AA] = {{0.52f, 0.f, 0.f, 0.05f, 0.08f, 0.12f, 0.22f, 0.f, 0.f, 0.f, 0.f, 0.f}, 1.f},
    [M_EH] = {{0.32f, 0.f, 0.f, 0.16f, 0.16f, 0.14f, 0.24f, 0.f, 0.f, 0.f, 0.f, 0.f}, 1.f},
    [M_IH] = {{0.17f, 0.f, 0.f, 0.30f, 0.20f, 0.12f, 0.22f, 0.f, 0.f, 0.f, 0.25f, 0.f}, 1.f},
    [M_OH] = {{0.38f, 0.42f, 0.34f, 0.f, 0.f, 0.f, 0.05f, 0.f, 0.f, 0.f, 0.f, 0.f}, 1.2f},
    [M_OO] = {{0.16f, 0.28f, 0.80f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f}, 1.5f},
    [M_ER] = {{0.20f, 0.34f, 0.18f, 0.f, 0.f, 0.05f, 0.10f, 0.f, 0.f, 0.f, 0.35f, 0.f}, 1.f},
    [M_MBP] = {{0.08f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.14f, 0.10f, 0.32f, 0.f, 0.f}, 5.f},
    [M_FV] = {{0.10f, 0.f, 0.f, 0.05f, 0.f, 0.34f, 0.f, 0.72f, 0.f, 0.f, 0.f, 0.f}, 4.f},
    [M_L] = {{0.24f, 0.f, 0.f, 0.06f, 0.05f, 0.08f, 0.18f, 0.f, 0.f, 0.f, 0.95f, 0.f}, 1.8f},
    [M_TDN] = {{0.13f, 0.f, 0.f, 0.06f, 0.10f, 0.08f, 0.20f, 0.f, 0.f, 0.f, 0.80f, 0.f}, 1.2f},
    [M_SZ] = {{0.05f, 0.f, 0.f, 0.14f, 0.22f, 0.18f, 0.32f, 0.f, 0.f, 0.f, 0.40f, 0.f}, 2.f},
    [M_SH] = {{0.08f, 0.62f, 0.16f, 0.f, 0.f, 0.14f, 0.18f, 0.f, 0.f, 0.f, 0.40f, 0.f}, 2.f},
    [M_KG] = {{0.20f, 0.f, 0.f, 0.05f, 0.06f, 0.05f, 0.12f, 0.f, 0.f, 0.f, 0.f, 0.f}, 0.6f},
    [M_TH] = {{0.17f, 0.f, 0.f, 0.05f, 0.08f, 0.10f, 0.22f, 0.f, 0.f, 0.f, 0.15f, 0.30f}, 3.f},
};
/// The mouth through a list of sounds. Each sound pulls the mouth toward its own shape while it is near, by how much it has its way; lips that must
/// meet do, however far the jaw is down: mouthClose is as much as the jaw is open, and what holds them apart lets go.
void talk_speak(Mem *m, const Figure *f, Clip *c, Saids said, float much) {
    Pair of[SPOKEN], shut_ = pair_of(m, f, "mouthClose");
    for (int k = 0; k < SPOKEN; k++) of[k] = pair_of(m, f, SPEAKS[k]);
    if (!said.n) return;
    const Said *a = &said.p[0], *z = &said.p[said.n - 1];
    Ats held = {0};
    for (size_t k = 0; k < f->morphs.n; k++) if (mutes(f->morphs.p[k].name)) PUSH(m, held, k);
    size_t first = 0;
    for (size_t i = 0; i < c->frames.n; i++) {
        double t = at_frame(c, i);
        if (t < a->from - 0.15 || t > z->to + 0.2) continue;
        // Lips are there some 40 ms before the sound.
        t += 0.04;
        float v[SPOKEN] = {0}, w = 0.f, shut = 0.f;
        while (first < said.n && said.p[first].to + 1.5 < t) first++;
        for (size_t s = first; s < said.n && said.p[s].from < t + 1.5; s++) {
            const Said *o = &said.p[s];
            double mid = (o->from + o->to) / 2., half = (o->to - o->from) / 2. + 0.04;
            float x = (float)((t - mid) / half);
            if (fabsf(x) >= 1.9f) continue;
            float g = expf(-x * x * 1.7f) * CLOSE[o->m].rules;
            if (o->m == M_MBP) shut = mostf(shut, quick(1.55f - fabsf(x)));
            // Harder is a wider jaw, and a little more of the rest.
            for (int k = 0; k < SPOKEN; k++) v[k] += g * CLOSE[o->m].to[k] * (k ? leastf(o->hard, 1.1f) : o->hard);
            w += g;
        }
        float edge = quick((float)((t - a->from + 0.1) / 0.12)) * quick((float)((z->to + 0.15 - t) / 0.18));
        // What a feeling holds shut lets go for as long as it speaks.
        if (i < c->morphs.n) for (size_t k = 0; k < held.n; k++) AT(c->morphs.p[i], held.p[k]) *= 1.f - 0.85f * edge;
        float jaw = 0.f;
        for (int k = 0; k < SPOKEN; k++) {
            float x = v[k] / mostf(w, 0.6f) * edge * (k == S_PRESS || k == S_TUCK || k == S_ROLL ? leastf(much, 1.f) : much);
            if (k == S_JAW) x *= 1.f - 0.55f * shut;
            else if (k != S_PRESS && k != S_TUCK && k != S_ROLL && k != S_TIP && k != S_PUCKER && k != S_SMILE) x *= 1.f - shut;
            for (int s = 0; s < 2; s++) if (of[k].c[s] != NO_BONE && !(s && of[k].c[1] == of[k].c[0])) raise_to(c, i, of[k].c[s], x);
            if (k == S_JAW && of[k].c[0] != NO_BONE && i < c->morphs.n) jaw = AT(c->morphs.p[i], of[k].c[0]);
        }
        if (shut_.c[0] != NO_BONE && i < c->morphs.n) { float *x = &AT(c->morphs.p[i], shut_.c[0]); *x = leastf(mostf(*x, jaw * shut), jaw); }
        // Nor does what a feeling does to one lip keep them apart then.
        static const char *const APART[5] = {"mouthUpperUp", "mouthLowerDown", "mouthFunnel", "mouthShrugUpper", "mouthStretch"};
        if (shut > 0.f && i < c->morphs.n) for (int k = 0; k < 5; k++) { Pair p = pair_of(m, f, APART[k]); for (int s = 0; s < 2; s++) if (p.c[s] != NO_BONE && !(s && p.c[1] == p.c[0])) AT(c->morphs.p[i], p.c[s]) *= 1.f - shut; }
    }
}

// ---- eyes
static Quat looks(float yaw, float up) { return quat_mul(quat_axis(ZWAY, to_radians(yaw)), quat_axis(XWAY, to_radians(-up))); }
Quat talk_look(Clip *c, const Figure *f, size_t frame, bool left, float yaw, float up) {
    const V3 ahead = v3(0.f, -1.f, 0.f);
    V3 by = ahead;
    for (size_t k = 0; frame < c->morphs.n && k < f->morphs.n; k++) {
        float y, u, *x = &AT(c->morphs.p[frame], k);
        if (!speak_look(speak_shape(f->morphs.p[k].name), left, &y, &u)) continue;
        *x = withinf(y != 0.f ? yaw / y : up / u, 0.f, 1.f);
        by = add(by, mul(sub(quat_turn(looks(y, u), ahead), ahead), *x));
    }
    // Two shapes at once, or half of one, turn the ball not quite as far: its bone turns the rest, so that it looks at the very point.
    float y = to_degrees(atan2f(by.c[0], -by.c[1])), u = to_degrees(atan2f(by.c[2], hypotf(by.c[0], by.c[1])));
    return quat_mul(looks(yaw, up), quat_inv(looks(y, u)));
}

// ---- somebody who listens
typedef struct { double at; float deep; } Nod;
LIST(Nod, Nods);
bool talk_hears(NearAsk near, Mem *m, const Figure *f, Clip *c, const RFaceAct *a, const char **why) {
    size_t head = talk_bone(m, f, "head");
    if (head == NO_BONE) { *why = "hears() needs a head bone"; return false; }
    double whole = (double)clip_length(c), from = a->start, to = a->end.is ? least(a->end.v, whole) : whole;
    float much = (float)a->much;
    Chance dice = chance_new(a->seed ^ 0x4EA5);
    Saids said = talk_said(m, a->text, from, NULL);
    Nods nods = {0}, flashes = {0};
    // At the end of what is said to them, a moment after it, and now and then within; and up go their brows at what is said hard.
    double last = from + 0.4;
    #define NODS(t_) do { double at_ = (t_); if (at_ < to - 0.3 && nods.n < 10000) { \
        float deep_ = chance_within(&dice, 3.f, 6.5f); \
        PUSH(m, nods, (Nod){at_, deep_}); \
        if (chance_roll(&dice) < 0.4f) PUSH(m, nods, (Nod){at_ + 0.34, deep_ * 0.6f}); \
        last = at_; } } while (0)
    for (size_t i = 0; i < said.n; i++) {
        const Said *s = &said.p[i];
        bool ends = i + 1 == said.n || (s->m == M_REST && s->to - s->from > 0.2);
        double at = (i + 1 == said.n ? s->to : s->from) + (double)chance_within(&dice, 0.12f, 0.34f);
        if (ends && at - last > 0.5 && chance_roll(&dice) < 0.85f) NODS(at);
        else if (at - last > 2.6) NODS(at);
        if (s->hard > 1.3f && (!flashes.n || s->from - flashes.p[flashes.n - 1].at > 0.9)) PUSH(m, flashes, (Nod){s->from + 0.22, 0.42f});
    }
    // Nobody said what they hear: then they nod by themselves.
    if (!said.n) for (double t = from + (double)chance_within(&dice, 1.f, 2.2f); t < to - 0.5 && nods.n < 10000;) { NODS(t); t += (double)chance_within(&dice, 2.2f, 4.8f); }
    Pose rest = rig_stands(m, f);
    Ats brows = talk_shapes(m, f, "brow_up"), lids = talk_shapes(m, f, "blink"), smile = talk_shapes(m, f, "smile");
    float side = chance_roll(&dice) < 0.5f ? -1.f : 1.f, p = chance_roll(&dice) * TAUf;
    for (size_t i = 0; i < c->frames.n; i++) {
        double t = at_frame(c, i);
        float on = (from <= 0. ? 1.f : quick((float)((t - from) / 0.35))) * (to >= whole ? 1.f : quick((float)((to - t) / 0.35))), nod = 0.f, up = 0.f;
        if (on <= 0.f) continue;
        for (size_t k = 0; k < nods.n; k++) { float x = (float)((t - nods.p[k].at) / 0.13); if (fabsf(x) < 4.f) nod += nods.p[k].deep * expf(-x * x); }
        for (size_t k = 0; k < flashes.n; k++) { float x = (float)((t - flashes.p[k].at) / 0.2); if (fabsf(x) < 4.f) up = mostf(up, flashes.p[k].deep * expf(-x * x)); }
        // Its head leans a little to one side, as of one who attends.
        float round = c->looped ? 0.f : 1.2f * sinf((float)t * 0.9f + p);
        head_goes(rest, c->frames.p[i], head, (nod + 0.8f) * on * much, round * on * much, side * (3.f + 0.8f * round) * on * much);
        for (size_t k = 0; k < brows.n; k++) raise_to(c, i, brows.p[k], (0.07f + up) * on * much);
        for (size_t k = 0; k < smile.n; k++) raise_to(c, i, smile.p[k], 0.06f * on * much);
    }
    for (size_t k = 0; k < nods.n; k++) if (chance_roll(&dice) < 0.6f) talk_blink(c, lids, nods.p[k].at - 0.06, 1.f);
    // The eyes stay on who speaks, and leave them for a moment every so often.
    if (a->at && (talk_bone(m, f, "eye_l") != NO_BONE || talk_bone(m, f, "eye_r") != NO_BONE)) for (double t = from; t < to;) {
        double stay = t + (double)chance_within(&dice, 3.2f, 6.f);
        if (stay > to - 1.) stay = a->end.is ? to : DBL_MAX;
        if (!talk_aim(near, m, f, c, a->at, t, stay, 0.1, leastf(much, 1.f), a->seed, why)) return false;
        t = stay + (double)chance_within(&dice, 0.45f, 0.9f);
    }
    JsonPairs o = {0};
    member_tell(m, &o, "nods", member_real(m, (double)nods.n));
    member_tell(m, &o, "to", member_real(m, limb_near(said.n ? said.p[said.n - 1].to : to, 100.)));
    member_did(m, c, "hears", limb_object(o));
    return true;
}
