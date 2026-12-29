#include "human/make.h"

void body_put(BodyMake *b, FleshShape shape, FleshWhat what, bool both) {
    if (b->joins && what.is != FLESH_JOIN) return;
    Flesh p = flesh_new(shape, what, b->part);
    if (both) { Flesh o = flesh_across(b->m, &p); PUSH(b->m, b->pieces, o); }
    PUSH(b->m, b->pieces, p);
}
static FleshShape egg(V3 at, V3 r, D3 rot) {
    Form f = {.is = FORM_EGG, .a = at, .b = r};
    grow_rows(rot, f.turn);
    return as_form(f);
}
void body_egg(BodyMake *b, V3 at, V3 r, D3 rot, float melt, bool both) { body_put(b, egg(at, r, rot), flesh_join(melt), both); }
void body_bar(BodyMake *b, V3 a, V3 to, float ra, float rb, float melt, bool both) { body_put(b, as_form((Form){.is = FORM_BAR, .a = a, .b = to, .ra = ra, .rb = rb}), flesh_join(melt), both); }
void body_raise(BodyMake *b, V3 at, V3 r, D3 rot, float h, bool both) { if (!b->joins && fabsf(h) > 1e-6f) body_put(b, egg(at, r, rot), flesh_does(FLESH_RAISE, h), both); }
/// The same along a line of points: a ridge, or a fold when `h` is below 0.
void body_ridge(BodyMake *b, const V3 *points, size_t many, float wide, float h, bool both) {
    if (b->joins) return;
    for (size_t w = 0; w + 1 < many; w++) {
        float l = len(sub(points[w + 1], points[w]));
        size_t n = place((double)mostf(ceilf(l / (wide * 0.45f)), 1.f));
        if (n > 1u << 20) give_up("a ridge of no width");
        // Eggs so near each other that together they are one ridge.
        for (size_t i = 0; i < n; i++) body_raise(b, lerp(points[w], points[w + 1], ((float)i + 0.5f) / (float)n), all3(wide), (D3){{0}}, h * 0.42f, both);
    }
}
V3 body_bone(SkelBones b, const char *n) {
    for (size_t i = 0; i < b.n; i++) if (!strcmp(AT(b, i).name, n)) return AT(b, i).at;
    return (V3){{0}};
}
float body_scale(SkelBones b) {
    V3 neck = body_bone(b, "neck_01"), hips = body_bone(b, "pelvis");
    float far = len(sub(neck, hips)), sum = 0.f;
    // A bent back is measured along it.
    if (hips.c[1] - neck.c[1] < 0.1f * far) return far / 0.5f;
    static const char *const LINE[7] = {"pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01"};
    for (int i = 0; i < 6; i++) sum += len(sub(body_bone(b, LINE[i + 1]), body_bone(b, LINE[i])));
    return sum / 0.5035f;
}
bool body_moulded(const HumanRecipe *h) { return !brute_of(h->kind) && strcmp(h->kind, "toon"); }

typedef struct { float t, r[4], o[2]; } RingRow;
/// A limb whose rings are told as shares of its length, `k` times as thick.
static const Limb *limb(Mem *m, V3 a, V3 b, V3 out, const RingRow *rows, size_t n, float k, float e0, float e1) {
    float l = len(sub(b, a)), ends[2] = {e0, e1};
    RingList all = {0};
    for (size_t i = 0; i < n; i++) {
        const RingRow *r = &rows[i];
        PUSH(m, all, (Ring){r->t * l, {r->r[0] * k, r->r[1] * k, r->r[2] * k, r->r[3] * k}, {r->o[0] * k, r->o[1] * k}, 2.f});
    }
    return limb_new(m, a, sub(b, a), out, all, ends);
}
#define COUNT(a) (sizeof(a) / sizeof *(a))
#define V(x, y, z) v3((x) * s, (y) * s, (z) * s)
#define FROM(j, x, y, z) add(j, V(x, y, z))
#define ROT(x, y, z) ((D3){{x, y, z}})

typedef struct { float masc, mus, old, young, heavy, lean, cut, w; } Frame;
static Frame frame_of(const HumanRecipe *h) {
    Frame f = {(float)h->masc, (float)h->muscle, human_old(h), human_young(h), 0.f, 0.f, 0.f, (float)least(h->weight, 1.)};
    f.heavy = mostf((f.w - 0.5f) * 2.f, 0.f);
    f.lean = mostf((0.5f - f.w) * 2.f, 0.f);
    // How far muscles stand out: more on a man, less under fat, on a child and with age.
    f.cut = mostf((0.35f + 1.3f * f.mus) * (0.75f + 0.5f * f.masc) * (1.f - 0.55f * f.heavy) * (1.f - 0.75f * f.young) * (1.f - 0.35f * f.old), 0.05f);
    return f;
}

typedef struct { V3 from, to; float s; } Collar;
static V3 collar_at(const Collar *c, float t, float up) {
    float s = c->s;
    return add(lerp(c->from, c->to, t), V(0.f, -0.016f * sinf(t * 3.14159265358979323846f * 1.25f), up));
}
static Collar collar_of(SkelBones b, float s) { return (Collar){add(body_bone(b, "neck_01"), V(0.020f, -0.060f, -0.052f)), add(body_bone(b, "upperarm_l"), V(-0.010f, -0.020f, 0.045f)), s}; }
V3 body_collar(SkelBones b, float t) { Collar c = collar_of(b, body_scale(b)); return collar_at(&c, t, 0.f); }
/// What stands out of a modelled skin the more for its build: the bones that lie right under it and its muscles' edges, which a mean of
/// many people has lost.
static void shows(BodyMake *m, const HumanRecipe *h, SkelBones b) {
    float s = body_scale(b);
    Frame f = frame_of(h);
    float heavy = f.heavy, young = f.young, lean = f.lean;
    // Each lies on the skin there is.
    Fleshes own = {0};
    for (size_t i = 0; i < m->pieces.n; i++) if (AT(m->pieces, i).part.is == PART_WHOLE) PUSH(m->m, own, AT(m->pieces, i));
    FleshField skin = flesh_field(m->m, own, m->threads);
    OnBody on = {&skin, s};
    if (!human_lacks(h, "trunk") && human_has(h, "arms")) {
        // Collar bones, bent forward by the neck and back by the shoulder, and the pits over and between them.
        V3 neck = body_bone(b, "neck_01"), arm = body_bone(b, "upperarm_l");
        Collar c = collar_of(b, s);
        float bone = 0.0052f * (1.f - 0.85f * heavy) * (1.f - 0.5f * young) * (1.f + 0.5f * lean + 0.2f * f.old);
#define CV(t, up) on_body(&on, collar_at(&c, t, up))
        V3 line[6] = {CV(0.f, 0.f), CV(0.2f, 0.001f), CV(0.4f, 0.002f), CV(0.6f, 0.002f), CV(0.8f, 0.001f), CV(0.98f, 0.f)}, over[3] = {CV(0.14f, 0.022f), CV(0.4f, 0.024f), CV(0.70f, 0.022f)};
        body_ridge(m, line, 6, 0.018f * s, bone, true);
        body_ridge(m, over, 3, 0.019f * s, -bone * 0.85f, true);
        body_raise(m, CV(0.72f, -0.030f), V(0.024f, 0.03f, 0.022f), ROT(0., 0., 0.), -0.0032f * (1.f - 0.8f * heavy), true);
        body_raise(m, on_body(&on, add(neck, V(0.f, -0.060f, -0.040f))), V(0.019f, 0.03f, 0.027f), ROT(0., 0., 0.), -0.0030f * (1.f - 0.6f * heavy), false);
        // Between chin and collar the throat goes in, less on a man: his larynx stands there.
        if (human_has(h, "head")) body_raise(m, on_body(&on, add(lerp(neck, body_bone(b, "head"), 0.65f), V(0.f, -0.060f, 0.f))), V(0.050f, 0.05f, 0.045f), ROT(0., 0., 0.), -0.0095f * (1.f - 0.3f * f.masc), false);
        body_raise(m, on_body(&on, add(arm, V(-0.004f, -0.002f, 0.05f))), V(0.020f, 0.020f, 0.018f), ROT(0., 20., 0.), bone * 0.6f, true);
#undef CV
    }
    if (human_has(h, "arms")) {
        // The elbow's point, and its two sides.
        float knob = (1.f - 0.75f * heavy) * (1.f - 0.4f * young) * (1.f + 0.5f * lean);
        body_raise(m, on_body(&on, add(body_bone(b, "lowerarm_l"), V(0.004f, 0.045f, 0.002f))), V(0.020f, 0.022f, 0.026f), ROT(0., 45., 0.), 0.0026f * knob, true);
        hand_shows(m, h, b, &on);
    }
    if (!human_lacks(h, "legs")) foot_shows(m, h, b, s, &on);
    float fem = 1.f - f.masc;
    MuscleBuild k = {s, 0.58f * f.cut * (0.4f + 0.4f * f.mus) * (1.15f - 0.3f * f.w) * (1.f - 0.35f * heavy), 0.55f, heavy, lean, young, fem * fem * (1.f - young)};
    muscle_lay(m, h, b, &k);
    for (size_t i = 0; i < m->pieces.n; i++) if (AT(m->pieces, i).what.is == FLESH_RAISE) AT(m->pieces, i).part = part_of(PART_WHOLE);
}

/// A body put together of round shapes. joins: only those that are flesh of their own.
static Fleshes drawn(Mem *mem, const HumanRecipe *h, SkelBones b, unsigned threads, bool joins) {
    float s = body_scale(b);
    Frame f = frame_of(h);
    float masc = f.masc, mus = f.mus, old = f.old, young = f.young, lean = f.lean, heavy = f.heavy, cut = f.cut, fat = (f.w - 0.5f) * 2.f;
    float bulk = 1.f + (mus - 0.5f) * 0.34f * (0.8f + 0.4f * masc) - 0.07f * lean - 0.08f * young - 0.08f * old;
    // Strong and heavy at once is broad and deep, not only round: a smith's or a wrestler's frame, all of it thicker.
    float stout = withinf((mus - 0.55f) / 0.4f, 0.f, 1.f) * leastf(heavy, 1.f) * (0.5f + 0.5f * masc) * (1.f - young);
    bulk = bulk * (1.f + 0.10f * stout);
    float fem = 1.f - masc;
    // With age a woman's waist goes, the belly comes forward and the shoulders draw in.
    float aged = fem * leastf(old, 1.f), sh = (float)h->shoulders, hip = (float)h->hips * (1.f - 0.08f * young) * (1.03f - 0.08f * masc);
    BodyMake make = {.m = mem, .threads = threads, .joins = joins}, *m = &make;

    // ---- trunk
    V3 neck = body_bone(b, "neck_01"), spine = body_bone(b, "spine_03");
    float belly = heavy * 0.075f + old * 0.014f + aged * 0.022f + young * 0.012f;
    float tw = (0.40f + 0.60f * sh) * (0.97f + 0.07f * masc) * (1.f + 0.07f * stout) * (1.f - 0.05f * old);
    float w4 = 0.148f - 0.008f * fem, w5 = 0.133f - 0.021f * fem + 0.022f * aged + 0.018f * young, w6 = 0.148f + 0.001f * fem, w7 = 0.156f + 0.016f * fem, w8 = 0.142f + 0.022f * fem;
    const Ring TRUNK[10] = {
        {0.0f, {0.060f, 0.060f, 0.042f, 0.055f}, {0.f, -0.012f}, 2.f},
        {0.045f, {0.112f, 0.112f, 0.066f, 0.080f}, {0.f, -0.006f}, 2.f},
        {0.10f, {0.143f, 0.143f, 0.094f, 0.100f}, {0.f, 0.f}, 2.15f},
        {0.17f, {0.155f, 0.155f, 0.110f, 0.099f}, {0.f, 0.f}, 2.25f},
        {0.24f, {w4, w4, 0.110f - 0.006f * fem, 0.086f}, {0.f, 0.f}, 2.25f},
        {0.33f, {w5, w5, 0.098f - 0.009f * fem + belly * 0.7f, 0.074f - 0.004f * fem}, {0.f, 0.004f}, 2.2f},
        {0.42f, {w6, w6, 0.097f - 0.004f * fem + belly, 0.080f}, {0.f, 0.006f}, 2.2f},
        {0.50f, {w7, w7, 0.094f + belly * 0.8f, 0.095f}, {0.f, 0.f}, 2.2f},
        {0.57f, {w8, w8, 0.080f + belly * 0.5f, 0.095f}, {0.f, 0.f}, 2.1f},
        {0.62f, {0.100f, 0.100f, 0.062f + belly * 0.2f, 0.075f}, {0.f, 0.f}, 2.f},
    };
    RingList rings = {0};
    for (int i = 0; i < 10; i++) {
        Ring r = TRUNK[i];
        r.at *= s;
        float low = withinf(((float)i - 4.f) / 3.f, 0.f, 1.f), wide = tw * (1.f - low) + hip * low;
        float chest = i < 5 ? (1.f - 0.035f * fem) * (1.f + (bulk - 1.f) * 0.5f) : 1.f, soft = 1.f + fat * (i < 3 ? 0.05f : 0.11f) - 0.05f * young;
        for (int k = 0; k < 2; k++) r.r[k] = r.r[k] * wide * chest * soft * s;
        for (int k = 2; k < 4; k++) r.r[k] = r.r[k] * (0.4f + 0.6f * wide) * soft * chest * s;
        for (int k = 0; k < 2; k++) r.off[k] *= s;
        PUSH(mem, rings, r);
    }
    body_put(m, as_limb(limb_new(mem, v3(0.f, spine.c[1], neck.c[2]), v3(0.f, 0.f, -1.f), v3(1.f, 0.f, 0.f), rings, (float[]){0.03f * s, 0.035f * s})), flesh_join(0.01f), false);

    // ---- neck, up into the head
    V3 head = body_bone(b, "head"), up = sub(head, neck);
    float nk = len(up);
    float thick = (0.045f + 0.014f * masc) * (0.8f + 0.2f * (float)least(h->head, 1.4)) * (1.f + (mus - 0.5f) * 0.3f * masc + 0.12f * fat - 0.14f * young + 0.10f * stout) * s;
    const float NECK[7][2] = {{-0.17f * s, 0.55f}, {-0.11f * s, 0.94f}, {-0.05f * s, 1.20f}, {0.f, 1.10f}, {nk * 0.5f, 0.98f}, {nk, 0.98f}, {nk + 0.05f * s, 0.98f}};
    RingList neck_rings = {0};
    for (int i = 0; i < 7; i++) { float k = NECK[i][1]; PUSH(mem, neck_rings, (Ring){NECK[i][0], {thick * k, thick * k, thick * k * 1.02f, thick * k * 1.04f}, {0.f, 0.f}, 2.f}); }
    // Its top is under the skull's back, well behind the chin, and it runs out down the upper back without a step.
    V3 ahead = add(up, v3(0.f, 0.020f * s, 0.f));
    // It runs up, so what is outward for it is -x: its front is then toward -y.
    body_put(m, as_limb(limb_new(mem, FROM(neck, 0.f, -0.006f, 0.f), ahead, v3(-1.f, 0.f, 0.f), neck_rings, (float[]){0.04f * s, 0.03f * s})), flesh_join(0.045f * s), false);

    // ---- shoulders: the slope of the neck, the collar bones, the shoulder blades
    V3 arm = body_bone(b, "upperarm_l");
    float trap = 0.021f + 0.016f * mus * (0.5f + masc * 0.5f);
    // From under the skull's back down to the shoulder's top: the neck comes out of the shoulders as two slopes.
    body_bar(m, add(lerp(neck, head, 1.0f), V(0.016f + 0.006f * masc, 0.018f, 0.f)), add(lerp(neck, arm, 0.50f), V(0.f, 0.014f, 0.004f + 0.010f * masc)), (0.006f + 0.004f * masc) * s, (0.014f + 0.012f * masc) * s, (0.032f + 0.023f * masc) * s, true);
    body_bar(m, FROM(neck, 0.018f, 0.022f, 0.030f), FROM(arm, -0.018f, 0.006f, 0.014f), trap * s, 0.034f * s, 0.06f * s, true);
    body_egg(m, add(lerp(neck, arm, 0.55f), V(0.f, 0.012f, 0.022f)), V(0.060f, 0.034f, 0.030f), ROT(0., 14., 0.), 0.05f * s, true);
    body_bar(m, FROM(neck, 0.036f, 0.022f, -0.055f), FROM(arm, -0.03f, 0.02f, -0.02f), 0.046f * s, 0.036f * s, 0.08f * s, true);

    // ---- seat and hips
    V3 thigh = body_bone(b, "thigh_l"), pelvis = body_bone(b, "pelvis");
    float seat = 1.f + 0.16f * fat + 0.07f * fem + 0.12f * (mus - 0.5f) - 0.12f * old;
    body_egg(m, v3(thigh.c[0] * 0.86f, pelvis.c[1] + 0.040f * s, thigh.c[2] - 0.012f * s), V(0.084f * seat * hip, 0.074f * seat, 0.092f * seat), ROT(12., 0., 0.), 0.045f * s, true);

    // ---- chest
    float breast = fem * fem * (1.f - young) * (0.75f + 0.45f * f.w) * 1.3f, chest_z = neck.c[2] - (0.155f + 0.055f * aged) * s;
    float chest_y = spine.c[1] - 0.095f * s * (1.f + (bulk - 1.f) * 0.5f) * (0.4f + 0.6f * tw);
    if (breast > 0.15f) {
        float r = 0.047f * powf(breast, 0.7f);
        body_egg(m, v3(0.072f * s * tw, chest_y - (0.004f - 0.012f * aged) * s, chest_z - 0.010f * s), V(r * 1.1f, r * (0.95f - 0.15f * aged), r * (1.12f + 0.15f * aged)), ROT(12., 0., 12.), 0.062f * s, true);
    }

    // ---- legs, as thick as they are long, half way
    m->part = part_of(PART_LEG);
    V3 knee = body_bone(b, "calf_l"), ankle = body_bone(b, "foot_l"), side = v3(1.f, 0.f, 0.f);
#define LEG(a, b, rows, girth) limb(mem, a, b, side, rows, COUNT(rows), (girth) * (s * 0.8f + 0.2f * len(sub(b, a)) / 0.42f) * sqrtf(hip), 0.045f * s, 0.03f * s)
    float tf = 1.f + 0.15f * fat + 0.09f * fem, q = 0.004f + 0.007f * (cut - 0.7f), lg = bulk * (1.f + 0.05f * fat);
    RingRow THIGH[] = {
        {-0.12f, {0.058f * tf, 0.050f * tf, 0.066f, 0.056f}, {0.f, 0.f}},
        {0.0f, {0.083f * tf, 0.070f * tf, 0.083f, 0.076f}, {0.f, 0.f}},
        {0.12f, {0.091f * tf, 0.080f * tf, 0.091f, 0.083f}, {-0.002f, 0.003f}},
        {0.28f, {0.087f * tf, 0.079f * tf, 0.089f, 0.080f}, {-0.002f, 0.005f}},
        {0.48f, {0.075f * tf, 0.070f * tf, 0.080f + q, 0.071f}, {0.f, 0.005f}},
        {0.70f, {0.060f, 0.060f, 0.065f + q, 0.057f}, {0.f, 0.003f}},
        {0.88f, {0.049f, 0.052f, 0.053f, 0.046f}, {0.f, 0.f}},
        {1.0f, {0.046f, 0.049f, 0.049f, 0.043f}, {0.f, 0.002f}},
        {1.05f, {0.045f, 0.048f, 0.046f, 0.041f}, {0.f, 0.002f}},
    };
    // Bulk goes on in front, behind and outside: within there is the other leg.
    for (size_t i = 0; i < COUNT(THIGH); i++) THIGH[i].r[1] /= 1.f + 1.2f * mostf(lg - 1.f, 0.f);
    body_put(m, as_limb(LEG(thigh, knee, THIGH, lg)), flesh_join(0.035f * s), true);
    // Between the two and the trunk's end it is plain and smooth, as under cloth.
    body_egg(m, v3(0.f, spine.c[1] - 0.016f * s, neck.c[2] - 0.572f * s), V(0.060f, 0.062f, 0.062f), ROT(0., 0., 0.), 0.040f * s, false);
    float calf = 0.008f * (cut - 0.7f);
    const RingRow CALF[] = {
        {-0.04f, {0.045f, 0.048f, 0.046f, 0.042f}, {0.f, 0.002f}},
        {0.05f, {0.046f, 0.048f, 0.043f, 0.046f}, {0.f, 0.f}},
        {0.18f, {0.054f, 0.053f, 0.041f, 0.060f + calf}, {0.f, 0.f}},
        {0.32f, {0.054f, 0.053f + calf * 0.5f, 0.040f, 0.064f + calf}, {0.f, 0.f}},
        {0.52f, {0.044f, 0.042f, 0.037f, 0.050f + calf * 0.6f}, {0.f, 0.f}},
        {0.72f, {0.032f, 0.032f, 0.032f, 0.036f}, {0.f, 0.f}},
        {0.90f, {0.027f, 0.029f, 0.028f, 0.032f}, {0.f, -0.002f}},
        {1.0f, {0.030f, 0.032f, 0.030f, 0.034f}, {0.f, -0.004f}},
        {1.06f, {0.030f, 0.032f, 0.030f, 0.034f}, {0.f, -0.004f}},
    };
    body_put(m, as_limb(LEG(knee, ankle, CALF, lg * (1.f + 0.05f * heavy))), flesh_join(0.02f * s), true);
    foot_flesh(m, h, b, s);

    // ---- arms
    m->part = part_of(PART_ARM);
    V3 elbow = body_bone(b, "lowerarm_l"), wrist = body_bone(b, "hand_l"), out = v3(HALF_ROOT, 0.f, HALF_ROOT);
    float ab = bulk * (1.0f + 0.12f * masc) * (1.f + 0.09f * fat), delt = 0.008f * (cut - 0.7f);
#define ARM(a, b, rows, girth) limb(mem, a, b, out, rows, COUNT(rows), (girth) * (s * 0.6f + 0.4f * len(sub(b, a)) / 0.28f), 0.030f * s, 0.02f * s)
    const RingRow UPPER[] = {
        {-0.04f, {0.037f + delt * 0.5f, 0.046f, 0.044f, 0.042f}, {0.f, 0.f}},
        {0.10f, {0.046f + delt, 0.048f, 0.051f + delt, 0.049f + delt}, {0.002f, 0.f}},
        {0.26f, {0.049f + delt * 1.4f, 0.046f, 0.049f, 0.048f}, {0.001f, 0.f}},
        {0.46f, {0.041f, 0.043f, 0.046f, 0.045f}, {0.f, 0.f}},
        {0.70f, {0.037f, 0.039f, 0.042f, 0.040f}, {0.f, 0.f}},
        {0.90f, {0.035f, 0.036f, 0.0375f, 0.0365f}, {0.f, 0.f}},
        {1.03f, {0.034f, 0.036f, 0.0380f, 0.0365f}, {0.f, 0.f}},
    };
    body_put(m, as_limb(ARM(arm, elbow, UPPER, ab)), flesh_join(0.050f * s), true);
    // The shoulder's cap, out past the arm it covers.
    float cap = ab * (0.94f + 0.10f * masc);
    body_egg(m, add(lerp(arm, elbow, 0.13f), mul(out, 0.010f * s)), v3(0.040f * cap * s, 0.047f * cap * s, 0.078f * s), ROT(0., -45., 0.), 0.022f * s, true);
    const RingRow LOWER[] = {
        {-0.05f, {0.033f, 0.034f, 0.0380f, 0.0365f}, {0.f, 0.f}},
        {0.08f, {0.036f, 0.036f, 0.0405f, 0.0372f}, {0.f, 0.f}},
        {0.22f, {0.036f, 0.036f, 0.042f, 0.037f}, {0.f, 0.f}},
        {0.42f, {0.032f, 0.032f, 0.038f, 0.034f}, {0.f, 0.f}},
        {0.68f, {0.024f, 0.024f, 0.030f, 0.028f}, {0.f, 0.f}},
        {0.90f, {0.0185f, 0.0185f, 0.0265f, 0.0255f}, {0.f, 0.f}},
        {1.0f, {0.0180f, 0.0180f, 0.0265f, 0.0260f}, {0.f, 0.f}},
        {1.05f, {0.0175f, 0.0180f, 0.0265f, 0.0260f}, {0.f, 0.f}},
    };
    body_put(m, as_limb(ARM(elbow, wrist, LOWER, ab * (0.99f + 0.07f * stout))), flesh_join(0.018f * s), true);
    hand_flesh(m, h, b, ab);
    if (joins) return m->pieces;

    // ---- what shows through the skin
    m->part = part_of(PART_TRUNK);
    float y0 = spine.c[1];
#define FRONT(x, z, y) v3((x) * s * tw, y0 + (y) * s, neck.c[2] - (z) * s)
#define RIDGE(wide, h, both, ...) do { const V3 l_[] = {__VA_ARGS__}; body_ridge(m, l_, COUNT(l_), wide, h, both); } while (0)
    // The chest's bulk, and the fold under it.
    float pec = 0.013f * cut * mostf(1.f - breast * 0.75f, 0.f);
    body_raise(m, FRONT(0.066f, 0.118f, -0.105f), V(0.098f, 0.090f, 0.074f), ROT(0., 18., 0.), pec, true);
    // Between the two halves of the chest and down the belly.
    RIDGE(0.020f * s, -0.0042f * cut, false, FRONT(0.f, 0.075f, -0.09f), FRONT(0.f, 0.20f, -0.115f));
    RIDGE(0.015f * s, -0.003f * cut * (1.f - heavy), false, FRONT(0.f, 0.22f, -0.11f), FRONT(0.f, 0.36f, -0.10f - belly * 0.7f));
    body_raise(m, FRONT(0.f, 0.375f, -0.100f - belly), V(0.011f, 0.03f, 0.013f), ROT(0., 0., 0.), -0.009f, false);
    RIDGE(0.026f * s, -0.0045f * (0.6f + 0.4f * cut) * (1.f - 0.5f * heavy), true, v3(0.125f * s * hip, pelvis.c[1] - 0.07f * s, pelvis.c[2] - 0.01f * s), v3(0.03f * s * hip, pelvis.c[1] - 0.075f * s, pelvis.c[2] - 0.095f * s));
    // Collar bones, bent forward by the neck and back by the shoulder, and the pits over and between them.
    Collar c = {FROM(neck, 0.018f, -0.052f, -0.05f), FROM(arm, 0.0f, -0.012f, 0.035f), s};
#define CV(t, up) collar_at(&c, t, up)
    float bone = 0.0068f * (1.f - 0.8f * heavy) * (1.f - 0.5f * young) * (1.f + 0.5f * lean);
    RIDGE(0.013f * s, bone, true, CV(0.f, 0.f), CV(0.2f, 0.001f), CV(0.4f, 0.002f), CV(0.6f, 0.002f), CV(0.8f, 0.001f), CV(0.98f, 0.f));
    RIDGE(0.020f * s, -bone * 0.95f, true, CV(0.10f, 0.021f), CV(0.4f, 0.023f), CV(0.72f, 0.022f));
    body_raise(m, CV(0.72f, -0.030f), V(0.024f, 0.03f, 0.022f), ROT(0., 0., 0.), -0.0045f * (1.f - 0.8f * heavy), true);
    body_raise(m, FROM(neck, 0.f, -0.055f, -0.036f), V(0.017f, 0.03f, 0.024f), ROT(0., 0., 0.), -0.0095f * (1.f - 0.6f * heavy), false);
    // The shoulder's own point, where the collar bone meets the blade.
    body_raise(m, add(arm, V(-0.004f, -0.002f, 0.046f)), V(0.020f, 0.020f, 0.018f), ROT(0., 20., 0.), bone * 0.7f, true);
    // The two cords of the neck.
    RIDGE(0.016f * s, 0.0062f * (1.f - 0.7f * heavy) * (0.7f + 0.5f * cut), true, FROM(neck, 0.012f, -0.050f, -0.035f), add(head, V(0.055f, 0.012f, 0.055f)));
    if (masc > 0.4f) body_raise(m, add(lerp(neck, head, 0.70f), V(0.f, -0.062f, 0.f)), V(0.015f, 0.03f, 0.026f), ROT(0., 0., 0.), 0.0050f * (masc - 0.3f) * (1.f - 0.6f * heavy) * (1.f - young), false);
    // The back: a blade's bulk, the broad back's.
    body_raise(m, FRONT(0.088f, 0.125f, 0.100f), V(0.062f, 0.06f, 0.080f), ROT(0., 14., 0.), 0.007f * (0.6f + 0.4f * cut) * (1.f - 0.6f * heavy), true);
    body_raise(m, FRONT(0.125f, 0.20f, 0.045f), V(0.060f, 0.085f, 0.120f), ROT(0., -10., 0.), 0.010f * cut * (0.3f + 0.7f * mus), true);
    // The cleft of the seat.
    RIDGE(0.024f * s, -0.020f, false, v3(0.f, pelvis.c[1] + 0.115f * s, pelvis.c[2] - 0.035f * s), v3(0.f, pelvis.c[1] + 0.105f * s, pelvis.c[2] - 0.115f * s));
    // The elbow's point and its two sides, a little of each on any arm.
    m->part = part_of(PART_ARM);
    float knob = (1.f - 0.75f * heavy) * (1.f - 0.4f * young) * (1.f + 0.5f * lean);
    V3 inner = mul(out, -1.f);
    body_raise(m, add(elbow, V(0.004f, 0.034f, 0.002f)), V(0.017f, 0.022f, 0.024f), ROT(0., 45., 0.), 0.0085f * knob, true);
    body_raise(m, add(add(elbow, mul(inner, 0.034f * s)), V(-0.004f, 0.012f, 0.006f)), V(0.022f, 0.022f, 0.030f), ROT(0., 0., 0.), 0.0036f * knob, true);
    body_raise(m, add(add(elbow, mul(out, 0.032f * s)), V(-0.004f, 0.010f, 0.006f)), V(0.022f, 0.022f, 0.030f), ROT(0., 0., 0.), 0.0024f * knob, true);
    MuscleBuild k = {s, cut * (0.4f + 0.4f * mus) * (1.15f - 0.3f * f.w) * (1.f - 0.35f * heavy), 1.f, heavy, lean, young, breast};
    muscle_lay(m, h, b, &k);
    return m->pieces;
}
Fleshes body_pieces(Mem *m, const HumanRecipe *h, SkelBones b, unsigned threads) { return body_pieces_of(m, h, b, NULL, threads); }
Fleshes body_pieces_of(Mem *mem, const HumanRecipe *h, SkelBones b, StandKept *kept, unsigned threads) {
    const Brute *x = brute_of(h->kind);
    if (x) return sinew_pieces(mem, h, b, x, threads);
    if (!body_moulded(h)) return drawn(mem, h, b, threads, false);
    // One skin, and the simple shapes of a body to say which of it is whose.
    BodyMake m = {.m = mem, .threads = threads, .part = part_of(PART_WHOLE)};
    m.pieces = drawn(mem, h, b, threads, true);
    for (size_t i = 0; i < m.pieces.n; i++) AT(m.pieces, i) = flesh_marking(AT(m.pieces, i));
    PUSH(mem, m.pieces, flesh_new(as_stand(mould_stand(mem, h, b, kept, threads)), flesh_join(0.f), part_of(PART_WHOLE)));
    shows(&m, h, b);
    return m.pieces;
}
