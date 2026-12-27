// A hand as it is under its skin: a palm hollow between two mounds, knuckles in an arc, fingers of three bones with bony joints and soft
// pads between, a thumb that grows from the wrist's side turned a quarter from them, the webs between, tendons, nails. Metres on a hand
// whose palm is 8.55 cm from wrist to middle knuckle.
#include <float.h>
#include <stdio.h>
#include "human/make.h"

const char *const hand_NAMES[5] = {"thumb", "index", "middle", "ring", "pinky"};
/// Where each digit's three joints are at rest: along the hand, toward the little finger, out of its back. The knuckles lie in an arc both
/// ways, and the fingers fan a little from them.
static const V3 KNUCKLE[5] = {{{0.0170f, -0.0190f, -0.0050f}}, {{0.0845f, -0.0268f, -0.0010f}}, {{0.0853f, -0.0045f, 0.0010f}}, {{0.0805f, 0.0165f, -0.0006f}}, {{0.0725f, 0.0350f, -0.0042f}}};
static const float LONG[5][3] = {{0.0446f, 0.0334f, 0.0262f}, {0.0405f, 0.0245f, 0.0238f}, {0.0445f, 0.0280f, 0.0248f}, {0.0415f, 0.0265f, 0.0246f}, {0.0330f, 0.0195f, 0.0216f}};
/// Degrees each points aside, and how thick it is beside the first finger.
static const float ASIDE[5] = {0.f, -5.f, -1.f, 3.5f, 9.f}, THICK[5] = {1.18f, 1.0f, 1.03f, 0.97f, 0.85f};

static HandFrame frame_of(V3 wrist, V3 elbow, float k) {
    V3 on = unit(sub(wrist, elbow)), out = v3(HALF_ROOT, 0.f, HALF_ROOT), up = unit(sub(out, mul(on, dot(out, on)))), side = cross(up, on);
    return (HandFrame){wrist, on, side.c[1] < 0.f ? mul(side, -1.f) : side, up, k};
}
HandFrame hand_frame(SkelBones b) {
    V3 wrist = body_bone(b, "hand_l");
    return frame_of(wrist, body_bone(b, "lowerarm_l"), len(sub(body_bone(b, "middle_01_l"), wrist)) / 0.0855f);
}
V3 hand_way(const HandFrame *f, V3 p) { return add(mul(f->long_, p.c[0]), add(mul(f->side, p.c[1]), mul(f->up, p.c[2]))); }
V3 hand_place(const HandFrame *f, V3 p) { return add(f->wrist, hand_way(f, mul(p, f->k))); }
/// Where the joints of a left hand's digits are, thumb first, for a hand `k` times the usual.
void hand_joints(V3 wrist, V3 elbow, float k, V3 out[5][3]) {
    static const V3 THUMB[2] = {{{0.0330f, -0.0265f, -0.0140f}}, {{0.0275f, -0.0150f, -0.0115f}}};
    HandFrame f = frame_of(wrist, elbow, k);
    for (int i = 0; i < 5; i++) {
        V3 p = KNUCKLE[i];
        out[i][0] = hand_place(&f, p);
        for (int j = 0; j < 2; j++) {
            // They rest a little curled, each bone more than the last.
            float r = to_radians(ASIDE[i]), curl = j ? 0.40f + 0.03f * (float)i : 0.14f + 0.02f * (float)i;
            V3 d = i ? v3(cosf(r), sinf(r), -curl) : THUMB[j];
            p = add(p, mul(unit(d), LONG[i][j]));
            out[i][j + 1] = hand_place(&f, p);
        }
    }
}
static V3 off(V3 d, V3 n) { return unit(sub(d, mul(n, dot(d, n)))); }

/// Each digit's joints, its end, the way its nail looks, and how thick it is beside a first finger of the usual hand.
Digits hand_digits(const HumanRecipe *h, SkelBones b) {
    HandFrame f = hand_frame(b);
    Digits o;
    float slim = (0.885f + 0.115f * (float)h->masc) * (0.95f + 0.05f * (float)h->muscle + 0.05f * ((float)least(h->weight, 1.4) - 0.5f)) * (1.f + 0.07f * human_young(h)) * (brute_of(h->kind) ? 1.15f : 1.f);
    for (int i = 0; i < 5; i++) {
        Digit *d = &o.c[i];
        for (int n = 0; n < 3; n++) {
            char name[16];
            snprintf(name, sizeof name, "%s_0%d_l", hand_NAMES[i], n + 1);
            d->at[n] = body_bone(b, name);
        }
        V3 on = unit(add(unit(sub(d->at[2], d->at[1])), mul(f.up, i ? -0.10f : 0.f)));
        d->at[3] = add(d->at[2], mul(on, LONG[i][2] * f.k * (0.96f + 0.04f * (float)h->masc)));
        // A thumb looks across the palm, a quarter turned from the fingers.
        d->nail = i ? f.up : hand_way(&f, v3(0.f, -0.86f, 0.60f));
        d->thick = THICK[i] * slim * f.k;
    }
    return o;
}
/// A nail to each finger of the left hand.
Nails hand_nails(const HumanRecipe *h, SkelBones b) {
    // Where those are that its skin was modelled with.
    static const float OWN[5][3] = {{0.76f, 0.0062f, 0.255f}, {0.68f, 0.0058f, 0.265f}, {0.68f, 0.0057f, 0.255f}, {0.73f, 0.0056f, 0.245f}, {0.77f, 0.0056f, 0.215f}};
    static const float DRAWN[2][3] = {{0.70f, 0.0066f, 0.31f}, {0.70f, 0.0057f, 0.285f}};
    Digits all = hand_digits(h, b);
    Nails o;
    for (int i = 0; i < 5; i++) {
        const Digit *d = &all.c[i];
        V3 way = unit(sub(d->at[3], d->at[2]));
        float t = len(sub(d->at[3], d->at[2]));
        const float *k = body_moulded(h) ? OWN[i] : DRAWN[i > 0];
        o.c[i] = (Nail){add(d->at[2], mul(way, t * k[0])), way, off(d->nail, way), k[1] * d->thick, k[2] * t};
    }
    return o;
}

/// How much bone and cord show.
static float bony_of(const HumanRecipe *h) {
    float lean = mostf(1.f - 2.f * (float)h->weight, 0.f), fat = ((float)least(h->weight, 1.4) - 0.5f) * 2.f;
    return withinf((0.22f + 0.30f * (float)h->masc + 0.40f * lean + 0.35f * human_old(h) + 0.20f * (float)h->muscle) * (1.f - 0.75f * human_young(h)) - 0.3f * mostf(fat, 0.f), 0.05f, 1.4f);
}

typedef struct { float t, r[3]; bool joint; } FingerRow;
/// One of a digit's three parts, swelling between its joints. j: how far joints stand out, soft: how full it is between them.
static FleshShape finger(Mem *m, const Digit *d, int i, int n, float q, float j, float soft, float k, const FingerRow *rows, size_t many, float e0, float e1) {
    V3 a = d->at[n], c = d->at[n + 1], way = unit(sub(c, a));
    float l = len(sub(c, a)), ends[2] = {e0 * q, e1 * q};
    RingList all = {0};
    for (size_t x = 0; x < many; x++) {
        const FingerRow *r = &rows[x];
        // Where two parts meet, what melts them swells them.
        float g = q * (r->joint ? j : soft), less = !r->joint ? 0.f : i == 0 && n == 1 && r->t < 0.5f ? 0.0012f * k : 0.0006f * k;
        PUSH(m, all, (Ring){r->t * l, {r->r[0] * g - less, r->r[1] * g - less, r->r[2] * g - less, r->r[2] * g - less}, {0.f, 0.f}, 2.25f});
    }
    return as_limb(limb_new(m, a, way, off(d->nail, way), all, ends));
}
#define COUNT(a) (sizeof(a) / sizeof *(a))
#define AT3(x, y, z) hand_place(&f, v3(x, y, z))
#define V(x, y, z) v3((x) * k, (y) * k, (z) * k)
#define RIDGE(wide, h, ...) do { const V3 l_[] = {__VA_ARGS__}; body_ridge(m, l_, COUNT(l_), wide, h, true); } while (0)
static const D3 TURN = {{0., 45., 0.}};

/// The hand's flesh, from the wrist on. `girth`: how thick its arm is beside the usual.
void hand_flesh(BodyMake *m, const HumanRecipe *h, SkelBones b, float girth) {
    Mem *mem = m->m;
    HandFrame f = hand_frame(b);
    float k = f.k, young = human_young(h), masc = (float)h->masc, fat = ((float)least(h->weight, 1.4) - 0.5f) * 2.f;
    float slim = (0.90f + 0.10f * masc) * (0.82f + 0.18f * girth) * (1.f + 0.05f * young), bony = bony_of(h);
    // The knuckles of one that goes about hitting things.
    if (brute_of(h->kind)) bony = mostf(bony, 0.7f) * 1.5f;
    // The palm: back, inside, toward the little finger, toward the thumb.
    static const float PALM[6][6] = {
        {-0.006f, 0.0165f, 0.0185f, 0.0262f, 0.0262f, 2.1f},
        {0.010f, 0.0150f, 0.0185f, 0.0272f, 0.0268f, 2.2f},
        {0.030f, 0.0135f, 0.0165f, 0.0325f, 0.0275f, 2.4f},
        {0.052f, 0.0125f, 0.0145f, 0.0378f, 0.0315f, 2.6f},
        {0.070f, 0.0115f, 0.0135f, 0.0398f, 0.0352f, 2.7f},
        {0.082f, 0.0095f, 0.0125f, 0.0390f, 0.0350f, 2.6f},
    };
    int flip = dot(cross(f.long_, f.up), f.side) < 0.f;
    RingList palm = {0};
    for (int i = 0; i < 6; i++) {
        const float *p = PALM[i];
        PUSH(mem, palm, (Ring){p[0] * k, {p[1] * k * slim, p[2] * k * slim, p[3 + flip] * k * slim, p[4 - flip] * k * slim}, {0.f * k, 0.f * k}, p[5]});
    }
    body_put(m, as_limb(limb_new(mem, f.wrist, f.long_, f.up, palm, (float[]){0.012f * k, 0.007f * k})), flesh_join(0.014f * k), true);
    Digits all = hand_digits(h, b);
    // The two mounds: the thumb's round its first bone, the little finger's down that side.
    static const float MOUND[5][5] = {{-0.10f, 0.0120f, 0.0150f, 0.0130f, 0.0130f}, {0.20f, 0.0125f, 0.0185f, 0.0150f, 0.0150f}, {0.50f, 0.0118f, 0.0190f, 0.0145f, 0.0145f}, {0.80f, 0.0112f, 0.0150f, 0.0125f, 0.0125f}, {1.05f, 0.0106f, 0.0112f, 0.0110f, 0.0110f}};
    const Digit *t = &all.c[0];
    V3 along = unit(sub(t->at[1], t->at[0]));
    float l = len(sub(t->at[1], t->at[0])), tq = t->thick / 1.18f;
    RingList mound = {0};
    for (int i = 0; i < 5; i++) { const float *p = MOUND[i]; PUSH(mem, mound, (Ring){p[0] * l, {p[1] * tq, p[2] * tq, p[3] * tq, p[4] * tq}, {0.f, 0.f}, 2.f}); }
    body_put(m, as_limb(limb_new(mem, t->at[0], along, off(t->nail, along), mound, (float[]){0.010f * k, 0.006f * k})), flesh_join(0.016f * k), true);
    body_bar(m, AT3(0.014f, 0.0165f, -0.0060f), AT3(0.062f, 0.0285f, -0.0045f), 0.0125f * k * slim, 0.0098f * k * slim, 0.014f * k, true);
    // The web from the thumb to the first finger: thinner toward its edge.
    static const float WEB[3][6] = {{0.30f, 0.040f, -0.020f, -0.004f, 0.0090f, 0.014f}, {0.62f, 0.056f, -0.024f, -0.004f, 0.0070f, 0.013f}, {0.90f, 0.069f, -0.0265f, -0.004f, 0.0050f, 0.011f}};
    for (int i = 0; i < 3; i++) {
        const float *w = WEB[i], r = w[4];
        V3 p = lerp(t->at[0], t->at[1], w[0]), q = AT3(w[1], w[2], w[3]);
        // It sags between them, as a sheet pulled at two sides does.
        V3 mid = add(lerp(p, q, 0.5f), hand_way(&f, v3(-0.004f * k, 0.f, -0.002f * k)));
        body_bar(m, p, mid, r * k * slim * 1.05f, r * k * slim * 0.85f, w[5] * k, true);
        body_bar(m, mid, q, r * k * slim * 0.85f, r * k * slim, w[5] * k, true);
    }
    // ---- the fingers, each of three parts that swell between their joints
    static const FingerRow T1[] = {{-0.10f, {0.0112f, 0.0118f, 0.0118f}, true}, {0.08f, {0.0112f, 0.0112f, 0.0120f}, true}, {0.45f, {0.0094f, 0.0112f, 0.0106f}, false}, {0.80f, {0.0093f, 0.0102f, 0.0108f}, false}, {1.0f, {0.0097f, 0.0092f, 0.0112f}, true}, {1.08f, {0.0095f, 0.0091f, 0.0111f}, true}};
    static const FingerRow T2[] = {{-0.10f, {0.0095f, 0.0091f, 0.0111f}, true}, {0.06f, {0.0091f, 0.0096f, 0.0111f}, true}, {0.32f, {0.0076f, 0.0110f, 0.0113f}, false}, {0.52f, {0.0068f, 0.0111f, 0.0111f}, false}, {0.68f, {0.0060f, 0.0104f, 0.0104f}, false}};
    static const FingerRow F0[] = {{-0.22f, {0.0082f, 0.0100f, 0.0095f}, false}, {0.0f, {0.0100f, 0.0108f, 0.0104f}, true}, {0.30f, {0.0090f, 0.0104f, 0.0097f}, false}, {0.62f, {0.0084f, 0.0098f, 0.0091f}, false}, {0.86f, {0.0085f, 0.0089f, 0.0092f}, false}, {1.0f, {0.0088f, 0.0082f, 0.0095f}, true}, {1.08f, {0.0086f, 0.0082f, 0.0094f}, true}};
    static const FingerRow F1[] = {{-0.10f, {0.0087f, 0.0082f, 0.0094f}, true}, {0.06f, {0.0084f, 0.0085f, 0.0093f}, true}, {0.42f, {0.0077f, 0.0092f, 0.0088f}, false}, {0.76f, {0.0074f, 0.0085f, 0.0085f}, false}, {1.0f, {0.0076f, 0.0074f, 0.0086f}, true}, {1.10f, {0.0074f, 0.0074f, 0.0085f}, true}};
    static const FingerRow F2[] = {{-0.12f, {0.0075f, 0.0074f, 0.0085f}, true}, {0.05f, {0.0072f, 0.0078f, 0.0084f}, true}, {0.30f, {0.0063f, 0.0087f, 0.0083f}, false}, {0.50f, {0.0057f, 0.0088f, 0.0081f}, false}, {0.68f, {0.0050f, 0.0082f, 0.0075f}, false}};
    // Joints of a lean or an old hand stand out, those of a child or a fat one are drawn in.
    float j = 1.f + 0.045f * (bony - 0.6f), soft = 1.f + 0.05f * fat + 0.03f * young;
    for (int i = 0; i < 5; i++) {
        const Digit *d = &all.c[i];
        float q = d->thick / (i ? 1.f : 1.18f), melt = 0.0030f * k;
        m->part = (BodyPart){PART_FINGER, (uint16_t)i};
#define FINGER(n, rows, e0, e1) finger(mem, d, i, n, q, j, soft, k, rows, COUNT(rows), e0, e1)
        if (i == 0) {
            body_put(m, FINGER(1, T1, 0.006f, 0.005f), flesh_join(0.006f * k), true);
            body_put(m, FINGER(2, T2, 0.004f, 0.0083f), flesh_join(melt), true);
        } else {
            body_put(m, FINGER(0, F0, 0.007f, 0.005f), flesh_join(0.0055f * k), true);
            body_put(m, FINGER(1, F1, 0.005f, 0.0045f), flesh_join(melt), true);
            body_put(m, FINGER(2, F2, 0.004f, 0.0078f), flesh_join(melt), true);
        }
    }
    // Webs: lower on the palm's side than on the back, a soft bridge between each two.
    m->part = part_of(PART_ARM);
    for (int i = 1; i < 4; i++) {
        const Digit *w = &all.c[i], *x = &all.c[i + 1];
        V3 a = lerp(w->at[0], w->at[1], 0.34f), c = lerp(x->at[0], x->at[1], 0.36f), down = mul(f.up, -0.0022f * k);
        body_bar(m, add(a, down), add(c, down), 0.0052f * k * slim, 0.0052f * k * slim, 0.0055f * k, true);
        // And none of the gap goes back into the hand.
        body_bar(m, lerp(w->at[0], w->at[1], 0.10f), lerp(x->at[0], x->at[1], 0.12f), 0.0074f * k * slim, 0.0074f * k * slim, 0.0060f * k, true);
    }
    if (m->joins) return;
    // ---- what shows under the skin
    for (int i = 1; i < 5; i++) {
        const Digit *d = &all.c[i];
        float r = d->thick;
        // Pads under the knuckles, and hollows between the knuckles' heads.
        body_raise(m, add(d->at[0], hand_way(&f, v3(0.002f * k, 0.f, -0.0125f * k))), V(0.0170f, 0.0150f, 0.012f), TURN, 0.0013f * k, true);
        body_raise(m, add(d->at[0], mul(f.up, 0.0085f * r)), V(0.0115f, 0.0105f, 0.011f), TURN, (0.0014f + 0.0026f * bony) * k, true);
        // The next one's first joint is where its bone is.
        if (i < 4) body_raise(m, add(lerp(d->at[0], all.c[i + 1].at[0], 0.5f), hand_way(&f, v3(0.002f * k, 0.f, 0.009f * k))), V(0.014f, 0.0065f, 0.010f), TURN, -(0.0006f + 0.0021f * bony) * k, true);
        // The cord to each from the wrist's middle, and the shallow between two.
        V3 from = AT3(0.012f, -0.004f + 0.0045f * ((float)i - 2.f), 0.0150f * slim), to = add(d->at[0], mul(f.up, 0.0100f * r));
        RIDGE(0.0050f * k, (0.0005f + 0.0029f * bony) * k, lerp(from, to, 0.12f), lerp(from, to, 0.55f), lerp(from, to, 0.93f));
        // Skin gathered on the middle joint.
        body_raise(m, add(d->at[1], mul(off(d->nail, unit(sub(d->at[2], d->at[1]))), 0.0072f * r)), V(0.0085f, 0.0085f, 0.0075f), TURN, (0.0005f + 0.0011f * bony) * k, true);
    }
    // The pads a finger closes on, one to each bone, and the waists where it folds between them. A hand of few triangles has points too far
    // apart to hold them: they came out as corners, and a handle lay in one and off the rest.
    for (int i = 0; i < (h->tris <= 10000 ? 0 : 5); i++) {
        const Digit *d = &all.c[i];
        float full = (1.f + 0.4f * mostf(fat, -0.5f)) * k;
        for (int n = i ? 0 : 1; n < 3; n++) {
            V3 way = unit(sub(d->at[n + 1], d->at[n])), in = mul(off(d->nail, way), -1.f);
            float e = len(sub(d->at[n + 1], d->at[n])), at = n == 0 ? 0.74f : n == 1 ? 0.50f : 0.52f;          // the first bone's lies past the web
            body_raise(m, add(lerp(d->at[n], d->at[n + 1], at), mul(in, 0.0088f * d->thick)), all3(0.0070f * k * (n ? 1.f : 0.9f) * withinf(e / (0.026f * k), 0.8f, 1.25f)), TURN, 0.0009f * full, true);
            if (n) body_raise(m, add(d->at[n], mul(in, 0.0096f * d->thick)), V(0.0052f, 0.0060f, 0.0052f), TURN, -0.0011f * k, true);
        }
    }
    // The hollow of the palm, and the heel's dip between the mounds.
    body_raise(m, AT3(0.050f, 0.0045f, -0.0165f), V(0.032f, 0.019f, 0.015f), TURN, -0.0034f * k, true);
    body_raise(m, AT3(0.008f, -0.001f, -0.0195f), V(0.020f, 0.008f, 0.010f), TURN, -0.0022f * k, true);
    // The thumb's cords, with the pit between them at the wrist.
    V3 back = off(t->nail, along);
    RIDGE(0.0060f * k, (0.0004f + 0.0017f * bony) * k, AT3(-0.004f, -0.0215f, 0.0085f), add(lerp(t->at[0], t->at[1], 0.5f), mul(back, 0.0115f * k)), add(t->at[1], mul(back, 0.0110f * k)));
    body_raise(m, AT3(0.006f, -0.0200f, 0.0125f), V(0.013f, 0.007f, 0.008f), TURN, -(0.0006f + 0.0012f * bony) * k, true);
    body_raise(m, add(t->at[1], mul(back, 0.0095f * k)), V(0.013f, 0.012f, 0.012f), TURN, (0.0002f + 0.0010f * bony) * k, true);
    body_raise(m, add(t->at[2], mul(back, 0.0085f * k)), V(0.009f, 0.010f, 0.009f), TURN, (0.0003f + 0.0008f * bony) * k, true);
    // The outer bone's head at the wrist, the inner one's edge, and two cords inside.
    body_raise(m, AT3(-0.014f, 0.0190f, 0.0115f), V(0.0125f, 0.0105f, 0.011f), TURN, (0.0018f + 0.0026f * bony) * k, true);
    body_raise(m, AT3(-0.006f, -0.0240f, 0.0020f), V(0.013f, 0.009f, 0.012f), TURN, (0.0006f + 0.0010f * bony) * k, true);
    for (int i = 0; i < 2; i++) {
        float y = i ? 0.0015f : -0.0065f, by = i ? 0.8f : 1.f;
        RIDGE(0.0062f * k, by * (0.0003f + 0.0019f * bony) * k, AT3(-0.052f, y * 0.8f, -0.0205f), AT3(-0.028f, y, -0.0195f), AT3(-0.006f, y, -0.0190f));
    }
}

/// What shows through a modelled hand's skin, the more the leaner or older it is: knuckles, cords, the bone at the wrist's outside.
void hand_shows(BodyMake *m, const HumanRecipe *h, SkelBones b, const OnBody *on) {
    HandFrame f = hand_frame(b);
    float k = f.k, bony = bony_of(h);
    Digits all = hand_digits(h, b);
#define ON(p) on_body(on, p)
    for (int i = 1; i < 5; i++) {
        const Digit *d = &all.c[i];
        body_raise(m, ON(add(d->at[0], mul(f.up, 0.012f * k))), V(0.0105f, 0.0095f, 0.010f), TURN, (0.0002f + 0.0017f * bony) * k, true);
        V3 from = AT3(0.012f, -0.004f + 0.0045f * ((float)i - 2.f), 0.018f), to = add(d->at[0], mul(f.up, 0.012f * k));
        RIDGE(0.0046f * k, 0.0017f * bony * k, ON(lerp(from, to, 0.12f)), ON(lerp(from, to, 0.40f)), ON(lerp(from, to, 0.68f)), ON(lerp(from, to, 0.93f)));
    }
    body_raise(m, ON(AT3(-0.014f, 0.0190f, 0.016f)), V(0.0115f, 0.0100f, 0.010f), TURN, (0.0006f + 0.0020f * bony) * k, true);
    // The three lines a palm folds along, where the skin's paint has them: round the thumb's ball, across under it, and across under the
    // fingers.
    static const struct { size_t n; float at[5][2], deep; } LINES[3] = {
        {5, {{0.80f, 1.02f}, {0.79f, 0.90f}, {0.80f, 0.6f}, {0.90f, 0.28f}, {1.00f, 0.10f}}, 0.0011f},
        {4, {{0.80f, -0.16f}, {0.72f, 0.15f}, {0.62f, 0.55f}, {0.48f, 0.90f}}, 0.0010f},
        {5, {{0.80f, -0.16f}, {0.66f, 0.02f}, {0.42f, 0.22f}, {0.18f, 0.30f}, {0.04f, 0.28f}}, 0.0014f},
    };
    V3 wrist = body_bone(b, "hand_l"), i = body_bone(b, "index_01_l"), p = body_bone(b, "pinky_01_l"), on_ = sub(lerp(i, p, 0.5f), wrist), across = sub(p, i);
    for (int x = 0; x < 3; x++) {
        V3 line[32], was[32];
        size_t n = LINES[x].n;
        for (size_t c = 0; c < n; c++) line[c] = add(add(wrist, add(mul(on_, LINES[x].at[c][0]), mul(across, LINES[x].at[c][1] - 0.5f))), mul(f.up, -0.016f * k));
        // Its corners cut twice: a bow.
        for (int turn = 0; turn < 2; turn++) {
            copy(was, line, sizeof line);
            for (size_t c = 0; c + 1 < n; c++) { SPOT(line, 1 + 2 * c) = lerp(was[c], was[c + 1], 0.25f); SPOT(line, 2 + 2 * c) = lerp(was[c], was[c + 1], 0.75f); }
            SPOT(line, 2 * n - 1) = was[n - 1];
            n = 2 * n;
        }
        for (size_t c = 0; c < n; c++) line[c] = ON(line[c]);
        // Wide and shallow: the skin has a point every 2 mm there, and a sharper groove than that is a row of nicks. The paint draws it fine.
        body_ridge(m, line, n, 0.0056f * k, -0.8f * LINES[x].deep * k, true);
    }
}

static float to_line(V3 p, V3 a, V3 b) {
    V3 d = sub(b, a), v = sub(p, a);
    return len(sub(v, mul(d, withinf(dot(v, d) / mostf(dot(d, d), 1e-12f), 0.f, 1.f))));
}
/// What holds each point of a hand's skin.
HandHolds hand_holds(const HumanRecipe *h, SkelBones b, const FleshField *on) {
    HandHolds o = {hand_frame(b), hand_digits(h, b), 0};
    for (size_t i = 0; i < on->pieces.n && !o.skin; i++) if (AT(on->pieces, i).shape.is == SHAPE_STAND) o.skin = AT(on->pieces, i).shape.stand;       // a skin that knows its own fingers
    return o;
}
static float past(float k, V3 p, V3 at, V3 way, float wide) { return ease_mid(dot(sub(p, at), unit(way)) / (wide * k)); }
static V3 bone(const Digit *d, int n) { return unit(sub(d->at[n + 1], d->at[n])); }
static float far_from(const Digit *d, V3 p) {
    float o = FLT_MAX;
    for (int n = 0; n < 3; n++) o = leastf(o, to_line(p, d->at[n], d->at[n + 1]));
    return o;
}
// Inside a bent joint the skin is short by as much as it is thick: over less than that it would fold back through itself.
static float short_at(const Digit *d, V3 p, int n, float k) { return ease_mid(dot(sub(p, d->at[n]), mul(off(d->nail, bone(d, n)), -1.f)) / (0.014f * k)); }
/// How much of each digit's three bones a place of the left hand goes with; the rest is the palm's.
FingerShares hand_held(const HandHolds *h, V3 p) {
    float k = h->f.k, fars[5], near_ = FLT_MAX;
    FingerShares out;
    // ---- the thumb: from the hand's middle to its first bone the skin goes over little by little, web and mound
    const Digit *t = &h->d.c[0], *first = &h->d.c[1];
    float mine = far_from(t, p);
    for (int i = 1; i < 5; i++) { fars[i] = far_from(&h->d.c[i], p); near_ = leastf(near_, fars[i]); }
    float theirs = leastf(leastf(leastf(to_line(p, hand_place(&h->f, v3(0.008f, -0.002f, 0.f)), first->at[0]), to_line(p, first->at[0], first->at[1])), to_line(p, hand_place(&h->f, v3(0.012f, 0.006f, 0.f)), h->d.c[2].at[0])), near_);
    float share_ = ease_mid((theirs - mine) / mostf(theirs + mine, 1e-6f) / 0.80f + 0.04f) * past(k, p, add(t->at[0], mul(bone(t, 0), 0.006f * k)), bone(t, 0), 0.030f);
    float b = past(k, p, t->at[1], add(bone(t, 0), bone(t, 1)), 0.018f), c = past(k, p, t->at[2], add(bone(t, 1), bone(t, 2)), 0.014f);
    // Past its knuckle only what is near it.
    float near = ease_mid((theirs - mine) / (0.012f * k) + 0.2f), known = -0.f;
    Six whose = {{0}};
    if (h->skin) whose = flesh_stand_whose(h->skin, p);
    for (int i = 0; i < 5; i++) known += whose.c[i];
    known = leastf(known, 1.f);
    near = near + (whose.c[0] / mostf(known, 1e-6f) - near) * known;
    b *= near;
    c *= near;
    out.c[0][0] = share_ * (1.f - b);
    out.c[0][1] = share_ * b * (1.f - c);
    out.c[0][2] = share_ * b * c;
    // ---- the fingers, each past its knuckle; between two at the web both have it
    float sum = -0.f, left = 1.f - share_;
    for (int i = 1; i < 5; i++) sum += expf(-fars[i] / (0.0030f * k));
    sum = mostf(sum, 1e-30f);
    for (int i = 1; i < 5; i++) {
        const Digit *d = &h->d.c[i];
        float of = expf(-fars[i] / (0.0030f * k)) / sum;
        // Two that lie side by side are told apart by the skin itself, not by which bone is nearer.
        of = of + (whose.c[i] / mostf(known - whose.c[0], 1e-6f) - of) * withinf(known - whose.c[0], 0.f, 1.f);
        // On the palm's side the skin goes with the palm as far as the web.
        float inner = ease_mid(-dot(sub(p, d->at[0]), h->f.up) / (0.016f * k));
        float a = past(k, p, add(d->at[0], mul(bone(d, 0), (0.001f + 0.010f * inner) * k)), add(h->f.long_, bone(d, 0)), h->skin ? 0.036f : 0.028f);
        b = past(k, p, d->at[1], add(bone(d, 0), bone(d, 1)), 0.0150f + (h->skin ? 0.015f : 0.010f) * short_at(d, p, 1, k));
        c = past(k, p, d->at[2], add(bone(d, 1), bone(d, 2)), 0.0125f + (h->skin ? 0.012f : 0.008f) * short_at(d, p, 2, k));
        float all = left * of * a;
        out.c[i][0] = all * (1.f - b);
        out.c[i][1] = all * b * (1.f - c);
        out.c[i][2] = all * b * c;
    }
    return out;
}
