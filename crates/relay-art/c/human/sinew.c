// The body of a brute: no man's with more of everything, but bones, muscles and fat each a shape of its own. A trunk that follows its bent
// back is the ribs; on it and on thin limbs lie the muscles, from where they begin to where they end, so near each other that a furrow is
// left between two; over them the bones that lie bare, and last the fat, which hangs and hides what is under it.
//
// A place is told by what it is on: the trunk, so far down the back from the root of the neck (metres on a body of 1.8 m); the arm or the
// leg, 0 to 1 along its upper bone and 1 to 2 along its lower. Then degrees round it (0 in front, 90 outside, 180 behind), and in
// millimetres how far off the skin its middle lies, half its width and half its thickness.
#include "human/make.h"
#include "human/sinew.h"

/// The middle of a trunk along its bent back, and how it is turned: `d` metres (of 1.8) below the neck's root.

Spine spine_new(SkelBones b) {
    static const char *const LINE[7] = {"neck_01", "spine_05", "spine_04", "spine_03", "spine_02", "spine_01", "pelvis"};
    Spine o = {.s = body_scale(b)};
    float far = 0.f, s = o.s;
    for (int i = 0; i < 7; i++) {
        o.at[i + 1] = body_bone(b, LINE[i]);
        if (i) far += len(sub(o.at[i + 1], o.at[i])) / s;
        o.d[i + 1] = far;
    }
    // Past the hips it goes on straight down, past the neck as the neck begins.
    o.d[8] = far + 0.20f;
    o.at[8] = add(o.at[7], v3(0.f, 0.f, -0.20f * s));
    o.d[0] = -0.10f;
    o.at[0] = add(o.at[1], mul(unit(sub(o.at[1], o.at[2])), 0.10f * s));
    return o;
}
static V3 spine_mid(const Spine *o, float d) {
    int k = 0;
    while (k < 7 && !(d <= o->d[k + 1])) k++;
    return lerp(o->at[k], o->at[k + 1], (d - o->d[k]) / (o->d[k + 1] - o->d[k]));
}
V3 spine_height(const Spine *o, float z) {
    int k = 0;
    while (k < 7 && !(z >= o->at[k + 1].c[2])) k++;
    V3 a = o->at[k], b = o->at[k + 1];
    return lerp(a, b, withinf((z - a.c[2]) / leastf(b.c[2] - a.c[2], -1e-6f), 0.f, 1.f));
}
/// Smooth: the mean of what is a hand's width about it.
static V3 spine_on(const Spine *o, float d) {
    static const float BY[4] = {-0.045f, -0.015f, 0.015f, 0.045f};
    V3 s = {{0}};
    for (int i = 0; i < 4; i++) s = add(s, spine_mid(o, d + BY[i]));
    return mul(s, 0.25f);
}
/// Which way out of it so many degrees round are.
static V3 spine_way(const Spine *o, float d, float degrees) {
    V3 up = unit(sub(spine_mid(o, d - 0.06f), spine_mid(o, d + 0.06f))), ahead = cross(up, v3(1.f, 0.f, 0.f));
    float r = to_radians(degrees), sn = sinf(r), cs = cosf(r);
    return unit(v3(sn, -fabsf(ahead.c[1]) * cs, ahead.c[1] < 0.f ? ahead.c[2] * cs : -ahead.c[2] * cs));
}

typedef struct { float t, r[4], o[2]; } RingRow;
static const Limb *limb(Mem *m, V3 a, V3 b, V3 out, const RingRow *rows, size_t n, float k, float e0, float e1) {
    float l = len(sub(b, a)), end[2] = {e0, e1};
    RingList all = {0};
    for (size_t i = 0; i < n; i++) {
        const RingRow *r = &rows[i];
        PUSH(m, all, (Ring){r->t * l, {r->r[0] * k, r->r[1] * k, r->r[2] * k, r->r[3] * k}, {r->o[0] * k, r->o[1] * k}, 2.f});
    }
    return limb_new(m, a, sub(b, a), out, all, end);
}

typedef struct {
    Spine sp;
    float s, ab, lg, swell, bare, soft, heavy;
    const Brute *x;
    FleshField trunk, arms, legs;
    LimbAxis ax, lx;
} Muscles;
static float size_at(const Muscles *w, On on, float t) {
    return on == ON_TRUNK ? w->s : on == ON_ARM ? w->s * w->x->arm[t > 1.f] * w->ab * 0.92f : w->s * w->x->leg[t > 1.f] * w->lg * 0.94f;
}
static bool place_at(const Muscles *w, On on, float t, float g, V3 *at, V3 *way) {
    V3 from = on == ON_TRUNK ? spine_on(&w->sp, t) : muscle_at(on == ON_ARM ? &w->ax : &w->lx, t);
    *way = on == ON_TRUNK ? spine_way(&w->sp, t, g) : muscle_way(on == ON_ARM ? &w->ax : &w->lx, t, g);
    // Where a limb begins, it is as thick as it is a little further on.
    float d;
    if (!muscle_skin(on == ON_TRUNK ? &w->trunk : on == ON_ARM ? &w->arms : &w->legs, from, *way, (on == ON_TRUNK ? 0.40f : on == ON_ARM ? 0.16f : 0.20f) * w->s, &d)) return false;
    *at = add(from, mul(*way, d));
    return true;
}
/// One muscle, each found from the bones out; bone: what is held to how far bones stand out, not strength.
static void lay(const Muscles *w, BodyMake *m, const SinewRow *rows, size_t n, bool bone, PartIs part) {
    float grow = bone ? w->bare : w->swell, sum = -0.f;
    PathNodes nodes = {0};
    V3s over = {0};
    bool fork = false;
    for (size_t i = 0; i < n; i++) {
        const SinewRow *r = &rows[i];
        V3 at, way;
        sum += size_at(w, r->on, r->t) / w->s;
        fork |= r->on == ON_LEG && r->t < 0.16f && sinf(to_radians(r->round)) < -0.35f;
        if (!place_at(w, r->on, r->t, r->round, &at, &way)) continue;
        // Its bed stays where it is, so that a weak one is thin and not afloat.
        float k = 0.001f * size_at(w, r->on, r->t), wide = r->wide * k * (0.8f + 0.2f * grow), thick = r->thick * k * (0.35f + 0.65f * grow), off = (r->off - r->thick * 0.55f * (1.f - leastf(grow, 1.3f))) * k;
        PUSH(m->m, nodes, (PathNode){add(at, mul(way, off)), {wide, wide, thick, thick}, 2.f});
        PUSH(m->m, over, way);
    }
    if (nodes.n < 3) return;
    // On a limb half as thick again the furrows are as much wider, and are filled as much more, or they are cracks. But at the fork, where
    // the two thighs lie against each other and the belly.
    float big = withinf(sum / (float)n, 1.f, 1.6f), end[2] = {0.8f * AT(nodes, 0).r[0], 0.8f * AT(nodes, nodes.n - 1).r[0]};
    big = fork ? 1.f : 1.f + (big - 1.f) * (1.f - 0.8f * w->heavy);
    m->part = part_of(part);
    body_put(m, as_path(path_laid(m->m, nodes, over, end)), flesh_join(w->soft * big), true);
}
static FleshField some_of(BodyMake *m, PartIs part) {
    Fleshes some = {0};
    for (size_t i = 0; i < m->pieces.n; i++) if (AT(m->pieces, i).part.is == part && !flesh_left_out(&AT(m->pieces, i))) PUSH(m->m, some, AT(m->pieces, i));
    return flesh_field(m->m, some, m->threads);
}
#define COUNT(a) (sizeof(a) / sizeof *(a))
#define V(x, y, z) v3((x) * s, (y) * s, (z) * s)
#define ROT(x, y, z) ((D3){{x, y, z}})

/// All of it below the head.
Fleshes sinew_pieces(Mem *mem, const HumanRecipe *h, SkelBones b, const Brute *x, unsigned threads) {
    Muscles w = {.sp = spine_new(b), .x = x};
    const Spine *sp = &w.sp;
    float s = w.s = sp->s, mus = (float)h->muscle, wt = (float)h->weight, heavy = w.heavy = withinf((wt - 0.5f) * 2.f, 0.f, 1.f), lean = mostf((0.5f - wt) * 2.f, 0.f);
    // How far a muscle stands out of the bone, and a bone out of the flesh.
    w.swell = (0.62f + 0.62f * mus) * (1.f - 0.12f * human_old(h));
    float bulk = 1.f + (mus - 0.5f) * 0.30f, bare = w.bare = (1.f - 0.20f * heavy) * (1.f + 0.35f * lean), sh = (float)h->shoulders, hip = (float)h->hips;
    // Fat fills the furrows.
    w.soft = (0.0165f + 0.0080f * heavy) * s;
    BodyMake make = {.m = mem, .threads = threads}, *m = &make;
    V3 neck = body_bone(b, "neck_01"), head = body_bone(b, "head"), arm = body_bone(b, "upperarm_l");

    // ---- the ribs, the loins and the hips: wide, back, front
    float wide = 0.55f + 0.45f * sh, deep = 0.4f + 0.6f * wide, loin = 1.f - 0.18f * (1.f - 0.8f * heavy) * mostf(sh - 1.f, 0.f);
    const float RIBS[10][4] = {
        {-0.03f, 0.066f, 0.060f, 0.050f}, {0.03f, 0.104f, 0.078f, 0.066f}, {0.09f, 0.136f, 0.094f, 0.096f}, {0.16f, 0.148f, 0.098f, 0.114f}, {0.24f, 0.146f, 0.088f, 0.116f},
        {0.32f, 0.132f * loin, 0.074f, 0.100f}, {0.40f, 0.132f * loin, 0.074f, 0.092f}, {0.48f, 0.134f, 0.088f, 0.088f}, {0.55f, 0.120f, 0.092f, 0.076f}, {0.61f, 0.092f, 0.070f, 0.056f},
    };
    PathNodes nodes = {0};
    V3s over = {0};
    for (int i = 0; i < 10; i++) {
        const float *r = RIBS[i], low = withinf((r[0] - 0.30f) / 0.18f, 0.f, 1.f);
        float e = r[1] * (wide * (1.f - low) + hip * 1.04f * low) * (1.f + 0.10f * heavy) * s, k = deep * (1.f + 0.08f * heavy) * s;
        PUSH(mem, nodes, (PathNode){spine_on(sp, r[0]), {e, e, r[2] * k, r[3] * k}, 2.25f});
        PUSH(mem, over, spine_way(sp, r[0], 180.f));
    }
    body_put(m, as_path(path_laid(mem, nodes, over, (float[]){0.05f * s, 0.04f * s})), flesh_join(0.02f * s), false);
    // The hump: what holds the head up from behind.
    if (x->hump > 0.f) {
        V3 p = add(spine_on(sp, 0.085f), mul(spine_way(sp, 0.085f, 180.f), 0.045f * s));
        float r = x->hump;
        body_egg(m, add(p, V(0.045f * wide, 0.f, 0.f)), V(0.070f * wide + 0.3f * r, 0.050f + 0.75f * r, 0.085f + 0.7f * r), ROT(35., 0., 0.), 0.07f * s, true);
    }

    // ---- the neck, thick and short, out of the hump to under the skull
    float masc = (float)h->masc;
    V3 up = sub(head, neck);
    float nk = len(up);
    float thick = (0.047f + 0.012f * masc) * (0.8f + 0.2f * (float)least(h->head, 1.4)) * (1.f + (mus - 0.5f) * 0.3f + 0.10f * heavy * withinf(1.5f - x->neck, 0.f, 0.5f) * 2.f) * s * x->neck;
    const float NECK[6][2] = {{-0.10f * s, 0.85f}, {-0.05f * s, 1.12f}, {0.f, 1.10f}, {nk * 0.5f, 1.0f}, {nk, 0.98f}, {nk + 0.05f * s, 0.98f}};
    RingList rings = {0};
    for (int i = 0; i < 6; i++) {
        // The girth of such a neck is behind and beside it: before, its throat goes in under the jaw, or the jaw would stand in a collar.
        float at = NECK[i][0], k = NECK[i][1], throat = 1.f + (leastf(1.14f / x->neck, 1.f) - 1.f) * withinf((at + 0.02f * s) / (0.5f * nk + 0.02f * s), 0.f, 1.f);
        PUSH(mem, rings, (Ring){at, {thick * k, thick * k, thick * k * 1.02f * throat, thick * k * 1.04f}, {0.f, 0.f}, 2.f});
    }
    body_put(m, as_limb(limb_new(mem, add(neck, V(0.f, -0.004f, 0.f)), add(up, V(0.f, 0.014f, 0.f)), v3(-1.f, 0.f, 0.f), rings, (float[]){0.04f * s, 0.03f * s})), flesh_join(0.045f * s), false);
    if (x->slope > 0.f) {
        float r = x->slope;
        body_bar(m, add(lerp(neck, head, 0.75f), V(0.030f, 0.022f, 0.f)), add(arm, V(-0.050f, 0.010f, 0.026f)), (0.024f + 0.30f * r) * s, (0.030f + 0.20f * r) * s, 0.05f * s, true);
    }
    // What carries the arm: from the ribs' top out to its joint, before and behind.
    V3 top = spine_on(sp, 0.075f);
    body_bar(m, v3(0.30f * arm.c[0], top.c[1] - 0.030f * s, top.c[2] - 0.005f * s), add(arm, V(-0.020f, 0.010f, -0.004f)), 0.056f * s, 0.040f * s * sqrtf(x->arm[0]), 0.05f * s, true);
    body_bar(m, v3(0.35f * arm.c[0], top.c[1] + 0.045f * s, top.c[2] - 0.010f * s), add(arm, V(-0.018f, 0.016f, 0.f)), 0.052f * s, 0.040f * s * sqrtf(x->arm[0]), 0.05f * s, true);
    Fleshes core = {0};
    for (size_t i = 0; i < m->pieces.n; i++) PUSH(mem, core, AT(m->pieces, i));

    // ---- seat, legs
    V3 thigh = body_bone(b, "thigh_l"), knee = body_bone(b, "calf_l"), ankle = body_bone(b, "foot_l"), pelvis = body_bone(b, "pelvis"), side = v3(1.f, 0.f, 0.f);
    body_egg(m, v3(thigh.c[0] * 0.84f, pelvis.c[1] + 0.050f * s, thigh.c[2] - 0.010f * s), V(0.082f * hip, 0.076f * (0.9f + 0.2f * mus) + 0.012f * heavy, 0.094f), ROT(14., 0., 0.), 0.030f * s, true);
    m->part = part_of(PART_LEG);
    float lg = w.lg = bulk * sqrtf(hip);
#define LEG(a, b, rows, girth) limb(mem, a, b, side, rows, COUNT(rows), (girth) * (s * 0.8f + 0.2f * len(sub(b, a)) / 0.42f), 0.045f * s, 0.03f * s)
    static const RingRow UPPER_LEG[] = {
        {-0.12f, {0.034f, 0.046f, 0.050f, 0.044f}, {0.f, 0.f}}, {0.0f, {0.046f, 0.060f, 0.066f, 0.062f}, {0.f, 0.f}}, {0.14f, {0.054f, 0.062f, 0.076f, 0.072f}, {-0.002f, 0.003f}}, {0.30f, {0.060f, 0.060f, 0.073f, 0.068f}, {-0.002f, 0.004f}},
        {0.50f, {0.059f, 0.055f, 0.065f, 0.058f}, {0.f, 0.004f}}, {0.72f, {0.047f, 0.047f, 0.052f, 0.046f}, {0.f, 0.002f}}, {0.88f, {0.042f, 0.043f, 0.045f, 0.040f}, {0.f, 0.f}}, {1.0f, {0.041f, 0.043f, 0.042f, 0.038f}, {0.f, 0.002f}}, {1.05f, {0.039f, 0.041f, 0.039f, 0.036f}, {0.f, 0.002f}},
    };
    body_put(m, as_limb(LEG(thigh, knee, UPPER_LEG, 1.08f * lg * x->leg[0])), flesh_join(0.030f * s), true);
    V3 end = spine_on(sp, 0.575f);
    body_egg(m, v3(0.f, end.c[1] - 0.004f * s, end.c[2]), V(0.060f, 0.062f, 0.062f), ROT(0., 0., 0.), 0.040f * s, false);
    static const RingRow LOWER_LEG[] = {
        {-0.04f, {0.039f, 0.041f, 0.039f, 0.036f}, {0.f, 0.002f}}, {0.05f, {0.039f, 0.040f, 0.037f, 0.038f}, {0.f, 0.f}}, {0.18f, {0.042f, 0.041f, 0.035f, 0.044f}, {0.f, 0.f}}, {0.32f, {0.041f, 0.040f, 0.034f, 0.045f}, {0.f, 0.f}},
        {0.52f, {0.035f, 0.034f, 0.031f, 0.037f}, {0.f, 0.f}}, {0.72f, {0.028f, 0.028f, 0.028f, 0.030f}, {0.f, 0.f}}, {0.90f, {0.026f, 0.028f, 0.027f, 0.029f}, {0.f, -0.002f}}, {1.0f, {0.030f, 0.032f, 0.030f, 0.034f}, {0.f, -0.004f}}, {1.06f, {0.030f, 0.032f, 0.030f, 0.034f}, {0.f, -0.004f}},
    };
    body_put(m, as_limb(LEG(knee, ankle, LOWER_LEG, 1.08f * lg * x->leg[1])), flesh_join(0.016f * s), true);
    foot_flesh(m, h, b, s);

    // ---- arms
    m->part = part_of(PART_ARM);
    V3 elbow = body_bone(b, "lowerarm_l"), wrist = body_bone(b, "hand_l"), out = v3(HALF_ROOT, 0.f, HALF_ROOT);
    float ab = w.ab = bulk * (1.f + 0.12f * masc);
#define ARM(a, b, rows, girth) limb(mem, a, b, out, rows, COUNT(rows), (girth) * (s * 0.6f + 0.4f * len(sub(b, a)) / 0.28f), 0.030f * s, 0.02f * s)
    static const RingRow UPPER_ARM[] = {
        {-0.04f, {0.034f, 0.040f, 0.040f, 0.038f}, {0.f, 0.f}}, {0.10f, {0.037f, 0.040f, 0.041f, 0.040f}, {0.f, 0.f}}, {0.30f, {0.035f, 0.037f, 0.037f, 0.037f}, {0.f, 0.f}}, {0.55f, {0.031f, 0.032f, 0.033f, 0.033f}, {0.f, 0.f}},
        {0.78f, {0.029f, 0.030f, 0.030f, 0.030f}, {0.f, 0.f}}, {0.92f, {0.030f, 0.031f, 0.028f, 0.028f}, {0.f, 0.f}}, {1.03f, {0.029f, 0.031f, 0.027f, 0.027f}, {0.f, 0.f}},
    };
    body_put(m, as_limb(ARM(arm, elbow, UPPER_ARM, 1.12f * ab * x->arm[0])), flesh_join(0.040f * s), true);
    // What makes a forearm thick ends in sinew: its wrist is bone, and the hand stands off it.
    float narrow = powf(x->arm[1], -0.38f);
    RingRow LOWER_ARM[] = {
        {-0.05f, {0.029f, 0.030f, 0.027f, 0.027f}, {0.f, 0.f}}, {0.08f, {0.029f, 0.029f, 0.029f, 0.028f}, {0.f, 0.f}}, {0.22f, {0.028f, 0.028f, 0.030f, 0.028f}, {0.f, 0.f}}, {0.42f, {0.0255f, 0.0255f, 0.029f, 0.027f}, {0.f, 0.f}},
        {0.68f, {0.021f, 0.021f, 0.026f, 0.025f}, {0.f, 0.f}}, {0.90f, {0.0185f, 0.0185f, 0.0265f, 0.0255f}, {0.f, 0.f}}, {1.0f, {0.0180f, 0.0180f, 0.0265f, 0.0260f}, {0.f, 0.f}}, {1.05f, {0.0175f, 0.0180f, 0.0265f, 0.0260f}, {0.f, 0.f}},
    };
    for (int i = 5; i < 8; i++) for (int k = 0; k < 4; k++) LOWER_ARM[i].r[k] *= narrow;
    body_put(m, as_limb(ARM(elbow, wrist, LOWER_ARM, 1.05f * ab * x->arm[1])), flesh_join(0.016f * s), true);
    hand_flesh(m, h, b, ab * (0.4f + 0.6f * x->arm[1]));

    // ---- the muscles, each found from the bones out
    w.trunk = flesh_field(mem, core, threads);
    w.arms = some_of(m, PART_ARM);
    w.legs = some_of(m, PART_LEG);
    w.ax = muscle_axis(arm, elbow, wrist, out);
    w.lx = muscle_axis(thigh, knee, ankle, side);
    BodyMake made = {.m = mem, .threads = threads};
    for (int on = 1; on < 3; on++) for (int i = 0; i < (on == ON_ARM ? 17 : 27); i++) {
        // Furrows come by themselves; the shoulder's three and what is bone have rows of their own.
        if (on == ON_ARM ? i < 3 : (i >= 9 && i < 16) || i > 22) continue;
        const MuscleLine *l = on == ON_ARM ? &muscle_ARM[i] : &muscle_LEG[i];
        // What is a furrow on a person is the thin sheet at the bottom of one here, so that none goes down to the bone.
        SinewRow rows[6];
        bool furrow = l->high <= 0.f;
        float high = leastf(l->high, 7.5f);
        for (size_t k = 0; k < l->n; k++) {
            const float *r = l->at[k];
            rows[k] = furrow ? (SinewRow){(On)on, r[0], r[1], -3.f, r[2] * 1.5f, 7.f} : (SinewRow){(On)on, r[0], r[1], high * (1.7f * r[3] - 0.8f), r[2] * 1.05f, high * (0.9f + 0.6f * r[3])};
        }
        lay(&w, &made, rows, l->n, furrow, on == ON_ARM ? PART_ARM : PART_LEG);
    }
    for (size_t i = 0; i < COUNT(TRUNK); i++) lay(&w, &made, TRUNK[i].at, TRUNK[i].n, TRUNK[i].bone, TRUNK[i].at[0].on == ON_ARM ? PART_ARM : PART_TRUNK);
    for (size_t i = 0; i < COUNT(BARE); i++) lay(&w, &made, BARE[i].at, BARE[i].n, true, BARE[i].at[0].on == ON_ARM ? PART_ARM : PART_LEG);
    for (size_t i = 0; i < made.pieces.n; i++) PUSH(mem, m->pieces, AT(made.pieces, i));
    m->part = part_of(PART_TRUNK);
    V3 p, way;
    // On a heavy one the breast hangs, with a fold under it.
    if (heavy > 0.1f && place_at(&w, ON_TRUNK, 0.158f, 30.f, &p, &way))
        body_egg(m, add(p, mul(way, 0.008f * heavy * s)), V(0.082f * wide, 0.034f + 0.022f * heavy, 0.060f + 0.014f * heavy), ROT(18., 0., -20.), 0.055f * s, true);
    // The spine's own points, down between the two blades: broad and low, for a mesh makes a torn crest of small ones.
    for (int i = 0; i < 9; i++) {
        float d = -0.01f + 0.031f * (float)i, r = 0.019f * bare * (1.f - 0.05f * (float)i);
        if (place_at(&w, ON_TRUNK, d, 180.f, &p, &way)) body_egg(m, add(p, mul(spine_way(sp, d, 180.f), -0.006f * s * bare)), V(r, r * 0.9f, r * 1.1f), ROT(0., 0., 0.), 0.022f * s, false);
    }
    // ---- the gut: it hangs from under the ribs over whatever holds the breeches up
    if (x->gut > 0.f) {
        float g = x->gut * (0.55f + 0.45f * leastf(wt, 1.4f)), e = 0.105f * hip;
        p = spine_on(sp, 0.385f);
        body_egg(m, v3(0.028f * s, p.c[1] - (0.030f + 0.42f * g) * s, p.c[2] - 0.020f * s), V(e + 0.32f * g, 0.064f + 1.02f * g, 0.105f + 0.36f * g), ROT(-6., 0., 0.), 0.030f * s, true);
        body_egg(m, v3(0.036f * s, p.c[1] - (0.040f + 0.66f * g) * s, p.c[2] - (0.070f + 0.25f * g) * s), V(e - 0.005f + 0.32f * g, 0.045f + 0.72f * g, 0.066f + 0.34f * g), ROT(10., 0., 0.), 0.024f * s, true);
        body_raise(m, v3(0.f, p.c[1] - (0.09f + 1.36f * g) * s, p.c[2] - 0.075f * s), V(0.016f, 0.05f, 0.020f), ROT(0., 0., 0.), -0.020f * s, false);
    }
    const V3 cleft[2] = {v3(0.f, pelvis.c[1] + 0.120f * s, pelvis.c[2] - 0.030f * s), v3(0.f, pelvis.c[1] + 0.115f * s, pelvis.c[2] - 0.115f * s)};
    body_ridge(m, cleft, 2, 0.026f * s, -0.026f * s, false);
    return m->pieces;
}
