// On eight legs, and the crab on its ten: spider, tarantula, scorpion, crab (kit.h).
#include "insect/parts.h"

static void begin(Bug *b, float high) { b->out->high = high; insect_bone(b, "root", NULL, v3(0.f, 0.f, -high)); insect_bone(b, "trunk", "root", v3(0.f, 0.f, 0.f)); }
#define LEGS(b, ...) do { const LegPlan legs_[] = {__VA_ARGS__}; BOTH(b) for (size_t i_ = 0; i_ < sizeof legs_ / sizeof *legs_; i_++) insect_leg(b, legs_[i_], "trunk"); } while (0)

/// Furrows that run from the pit in the middle of its back to where each leg is hung, and one that parts the head from the rest.
static float furrowed(const void *of, float u, float a) {
    (void)of; float x = fabsf(a), o = -0.10f * wob(u, 0.60f, 0.045f) * wob(x, 0.f, 0.16f), top = withinf((1.75f - x) * 2.f, 0.f, 1.f);
    static const float TO[4] = {0.40f, 0.55f, 0.70f, 0.84f};
    for (int i = 0; i < 4; i++) { float at = 0.60f + (TO[i] - 0.60f) * withinf(x / 1.3f, 0.f, 1.f); o -= (i ? 0.030f : 0.055f) * wob(u, at, 0.030f) * withinf(x * 5.f, 0.f, 1.f) * top; }
    return o + 0.045f * wob(x, 1.80f, 0.16f);
}
static float soft_back(const void *of, float u, float a) {
    // Pits in pairs where muscles pull its skin in.
    (void)of; float x = fabsf(a), o = 0.f; for (int i = 0; i < 4; i++) o -= 0.022f * wob(u, 0.28f + 0.13f * (float)i, 0.022f) * wob(x, 0.24f + 0.03f * (float)i, 0.05f); return o;
}
void insect_spider(Bug *b, bool tarantula) {
    Mem *m = b->m; const RInsect *r = b->r; float high = tarantula ? 0.215f : 0.285f; begin(b, high); Grown was; bool t = tarantula; InsectStuff skin = r->hair > 0.4 ? INSECT_FUZZ : INSECT_SHELL;
    insect_on(b, "trunk", skin);
    insect_hull(b, t ? RINGS({{{0.f, -0.500f, 0.004f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.485f, 0.006f}}, 0.090f, 0.062f, 0.040f}, {{{0.f, -0.420f, 0.006f}}, 0.126f, 0.094f, 0.058f}, {{{0.f, -0.310f, 0.f}}, 0.176f, 0.092f, 0.066f}, {{{0.f, -0.190f, 0.f}}, 0.186f, 0.080f, 0.066f}, {{{0.f, -0.090f, 0.f}}, 0.128f, 0.060f, 0.052f}, {{{0.f, -0.040f, 0.f}}, 0.f, 0.f, 0.f})
        : RINGS({{{0.f, -0.480f, 0.010f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.470f, 0.012f}}, 0.064f, 0.056f, 0.036f}, {{{0.f, -0.415f, 0.012f}}, 0.084f, 0.082f, 0.048f}, {{{0.f, -0.320f, 0.002f}}, 0.126f, 0.078f, 0.054f}, {{{0.f, -0.220f, 0.f}}, 0.144f, 0.068f, 0.054f}, {{{0.f, -0.130f, 0.f}}, 0.106f, 0.050f, 0.044f}, {{{0.f, -0.085f, 0.f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 32, .sides = 30, .bump = furrowed});
    // The plate its legs stand round.
    b->stuff = INSECT_UNDER; insect_ball(b, v3(0.f, -0.250f, t ? -0.052f : -0.042f), v3(t ? 0.074f : 0.056f, t ? 0.120f : 0.095f, 0.030f), v3(0.f, 1.f, 0.f), 9, 14);
    insect_on(b, "trunk", INSECT_JOINT); insect_limb(b, v3(0.f, -0.105f, -0.002f), v3(0.f, 0.000f, 0.010f), UPRIGHT, (Girth[]){{0.f, 0.028f, 0.026f}, {0.5f, 0.022f, 0.020f}, {1.f, 0.028f, 0.026f}}, 3, 10, 0.f);
    V3 waist = v3(0.f, -0.060f, 0.004f); insect_bone(b, "abdomen_1", "trunk", waist); b->out->plates = 1; was = insect_grown(b, waist, r->abdomen); insect_on(b, "abdomen_1", skin);
    Rings back = t ? RINGS({{{0.f, -0.050f, 0.008f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.015f, 0.018f}}, 0.100f, 0.076f, 0.068f}, {{{0.f, 0.100f, 0.030f}}, 0.176f, 0.140f, 0.118f}, {{{0.f, 0.240f, 0.030f}}, 0.206f, 0.158f, 0.134f}, {{{0.f, 0.370f, 0.016f}}, 0.168f, 0.122f, 0.108f}, {{{0.f, 0.460f, 0.000f}}, 0.086f, 0.060f, 0.056f}, {{{0.f, 0.490f, -0.006f}}, 0.f, 0.f, 0.f})
        : RINGS({{{0.f, -0.050f, 0.012f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.030f, 0.030f}}, 0.112f, 0.112f, 0.080f}, {{{0.f, 0.070f, 0.056f}}, 0.198f, 0.190f, 0.146f}, {{{0.f, 0.200f, 0.062f}}, 0.222f, 0.202f, 0.164f}, {{{0.f, 0.330f, 0.034f}}, 0.174f, 0.154f, 0.132f}, {{{0.f, 0.440f, -0.006f}}, 0.086f, 0.074f, 0.070f}, {{{0.f, 0.480f, -0.022f}}, 0.f, 0.f, 0.f});
    insect_hull(b, back, UPRIGHT, (Form){.rings = 28, .sides = 32, .bump = soft_back});
    insect_ridged(b, back, UPRIGHT, 1, "abdomen_1", 0.07f, CUTS(0.1f, 0.40f)); insect_ridged(b, back, UPRIGHT, 1, "abdomen_1", 0.07f, CUTS(0.3f, 0.62f));
    BOTH(b) { V3 e = t ? v3(0.024f, 0.458f, -0.030f) : v3(0.018f, 0.452f, -0.050f); insect_on(b, "abdomen_1", INSECT_LIMB); insect_beads(b, KEPT(V3s, e, add(e, v3(0.010f, 0.030f, -0.004f)), add(e, v3(0.016f, t ? 0.075f : 0.050f, 0.006f))), UPRIGHT, t ? 0.015f : 0.012f, 0.006f, 3, 7); }
    insect_ungrown(b, was);
    // No neck: eyes and jaws are at the front of its shell. The bone is there for what is hung on a head.
    V3 brow = t ? v3(0.f, -0.470f, 0.040f) : v3(0.f, -0.455f, 0.050f); insect_bone(b, "head", "trunk", brow);
    static const float EYES[2][4][4] = {{{0.017f, -0.478f, 0.052f, 0.0125f}, {0.045f, -0.468f, 0.046f, 0.0100f}, {0.021f, -0.462f, 0.078f, 0.0105f}, {0.052f, -0.445f, 0.070f, 0.0095f}}, {{0.0085f, -0.468f, 0.086f, 0.0085f}, {0.026f, -0.470f, 0.078f, 0.0070f}, {0.014f, -0.450f, 0.095f, 0.0052f}, {0.030f, -0.448f, 0.090f, 0.0060f}}};
    if (t) { insect_on(b, "trunk", INSECT_CLAW); insect_ball(b, v3(0.f, -0.452f, 0.076f), v3(0.036f, 0.026f, 0.017f), v3(0.f, 1.f, 0.2f), 6, 12); }
    BOTH(b) {
        was = insect_grown(b, brow, r->head);
        for (int i = 0; i < 4; i++) { const float *e = EYES[t][i]; insect_eye(b, "head", v3(e[0], e[1], e[2]), v3(e[3], e[3], e[3]), v3(e[0] * 6.f, -1.f, 0.5f), 10); }
        insect_ungrown(b, was);
        // A jaw is a stout joint, and the fang shuts under it like a clasp knife.
        V3 j = t ? v3(0.046f, -0.470f, 0.020f) : v3(0.034f, -0.460f, 0.010f), e = t ? v3(0.044f, -0.590f, -0.066f) : v3(0.034f, -0.500f, -0.128f), f = t ? v3(0.034f, -0.500f, -0.158f) : v3(0.012f, -0.462f, -0.176f); float w = t ? 0.044f : 0.031f;
        was = insect_grown(b, j, r->jaws); insect_bone(b, "jaw_*", "head", j); insect_bone(b, "fang_*", "jaw_*", e);
        insect_on(b, "jaw_*", skin); insect_limb(b, j, e, v3(0.f, -0.6f, 0.6f), (Girth[]){{0.05f, w * 0.85f, w * 0.95f}, {0.35f, w * 1.02f, w * 1.25f}, {0.75f, w * 0.90f, w * 1.05f}, {0.98f, w * 0.60f, w * 0.70f}}, 4, 14, 0.06f);
        insect_on(b, "fang_*", INSECT_CLAW); insect_hook(b, KEPT(V3s, mad(e, unit(sub(j, e)), w * 0.35f), add(lerp(e, f, 0.35f), v3(0.f, -w * 0.55f, -w * 0.10f)), add(lerp(e, f, 0.75f), v3(0.f, -w * 0.45f, -w * 0.10f)), f), v3(1.f, 0.f, 0.f), w * 0.46f, 0.f, 0.9f, 8);
        insect_ungrown(b, was);
        // Feelers that are short legs.
        V3 p = t ? v3(0.084f, -0.445f, -0.020f) : v3(0.058f, -0.420f, -0.018f), q = t ? v3(0.170f, -0.610f, 0.085f) : v3(0.112f, -0.545f, 0.080f), h = t ? v3(0.190f, -0.760f, 0.020f) : v3(0.118f, -0.640f, 0.010f), z = t ? v3(0.176f, -0.850f, -0.120f) : v3(0.102f, -0.685f, -0.110f); float g = (t ? 0.030f : 0.0135f) * s_of(r->thick);
        was = insect_grown(b, p, r->feelers); insect_bone(b, "palp_1_*", "trunk", p); insect_bone(b, "palp_2_*", "palp_1_*", q); insect_bone(b, "palp_3_*", "palp_2_*", h);
        insect_on(b, "palp_1_*", INSECT_LIMB); insect_limb(b, p, q, UPRIGHT, (Girth[]){{0.03f, g, g}, {0.4f, g * 1.12f, g * 1.15f}, {0.96f, g, g}}, 3, 9, 0.03f);
        insect_on(b, "palp_2_*", INSECT_LIMB); insect_limb(b, q, h, UPRIGHT, (Girth[]){{0.03f, g * 0.95f, g * 0.95f}, {0.5f, g * 1.02f, g}, {0.96f, g * 0.88f, g * 0.88f}}, 3, 9, 0.02f);
        insect_on(b, "palp_3_*", INSECT_LIMB); insect_limb(b, h, z, UPRIGHT, (Girth[]){{0.03f, g * 0.85f, g * 0.85f}, {0.6f, g * 0.95f, g * 0.90f}, {0.95f, g * 0.55f, g * 0.55f}}, 3, 9, 0.f);
        insect_ungrown(b, was);
    }
    float k = t ? 0.78f : 1.f, thick = t ? 1.65f : 1.f; const float bend[4] = {0.f, 30.f, 22.f, 58.f};
#define SPIDER_LEG(n_, x_, y_, fx, fy, l_) {.pair = n_, .hip = {{x_, y_, -0.022f}}, .foot = {{fx, fy}}, .high = high, .coxa = 0.070f, .n = 4, .long_ = {0.350f * k * (l_), 0.115f * k * (l_), 0.300f * k * (l_), 0.330f * k * (l_)}, .bend = {bend[0], bend[1], bend[2], bend[3]}, .girth = {0.0310f * thick, 0.0225f * thick, 0.0200f * thick, 0.0135f * thick, 0.0085f * thick}, .sole = 0.130f * k * (l_), .slope = t ? 34.f : 46.f, .look = LEG_SPIDER}
    if (t) LEGS(b, SPIDER_LEG(1, 0.112f, -0.385f, 0.460f, -0.990f, 1.02f), SPIDER_LEG(2, 0.140f, -0.310f, 0.690f, -0.560f, 0.94f), SPIDER_LEG(3, 0.146f, -0.225f, 0.700f, 0.020f, 0.86f), SPIDER_LEG(4, 0.122f, -0.145f, 0.600f, 0.560f, 1.06f));
    else LEGS(b, SPIDER_LEG(1, 0.080f, -0.355f, 0.480f, -1.130f, 1.12f), SPIDER_LEG(2, 0.106f, -0.290f, 0.800f, -0.640f, 0.98f), SPIDER_LEG(3, 0.112f, -0.220f, 0.690f, 0.050f, 0.78f), SPIDER_LEG(4, 0.092f, -0.155f, 0.560f, 0.720f, 1.08f));
#undef SPIDER_LEG
}

// ---------------------------------------------------------------- scorpion
static float keeled(const void *of, float u, float a) { (void)of; (void)u; float o = 0.f, x = fabsf(a); FOR(float, k, 0.42f, 1.15f, 2.0f, 2.7f) o += 0.10f * wob(x, k, 0.13f); return o - 0.03f; }
static float backed(const void *of, float u, float a) { (void)of; (void)u; return 0.05f * wob(a, 0.f, 0.10f) + 0.05f * wob(fabsf(a), 1.62f, 0.16f); }
static float prow(const void *of, float u, float a) { (void)of; return -0.07f * wob(a, 0.f, 0.14f) * withinf(1.2f - fabsf(u - 0.45f) * 3.f, 0.f, 1.f) + 0.05f * wob(fabsf(a), 1.62f, 0.16f); }
void insect_scorpion(Bug *b) {
    Mem *m = b->m; const RInsect *r = b->r; begin(b, 0.140f); Grown was;
    insect_on(b, "trunk", INSECT_SHELL);
    insect_hull(b, RINGS({{{0.f, -0.440f, 0.f}}, 0.066f, 0.022f, 0.024f}, {{{0.f, -0.405f, 0.f}}, 0.086f, 0.042f, 0.036f}, {{{0.f, -0.330f, 0.f}}, 0.108f, 0.058f, 0.046f}, {{{0.f, -0.250f, 0.f}}, 0.130f, 0.064f, 0.050f}, {{{0.f, -0.215f, 0.f}}, 0.136f, 0.064f, 0.050f}), UPRIGHT, (Form){.rings = 20, .sides = 24, .square = 2.2f, .bump = prow});
    was = insect_grown(b, v3(0.f, -0.215f, 0.f), r->abdomen);
    Rings back = RINGS({{{0.f, -0.245f, 0.f}}, 0.128f, 0.058f, 0.048f}, {{{0.f, -0.170f, 0.f}}, 0.146f, 0.068f, 0.054f}, {{{0.f, -0.060f, 0.f}}, 0.162f, 0.074f, 0.058f}, {{{0.f, 0.050f, 0.f}}, 0.160f, 0.070f, 0.056f}, {{{0.f, 0.150f, 0.f}}, 0.130f, 0.058f, 0.050f}, {{{0.f, 0.235f, 0.f}}, 0.074f, 0.044f, 0.042f}); Floats cuts = CUTS(0.f, 0.16f, 0.29f, 0.42f, 0.56f, 0.71f, 1.f);
    insect_plates(b, back, UPRIGHT, (Form){.rings = 44, .sides = 26, .square = 2.2f, .bump = backed}, "abdomen_%zu", "trunk", cuts, 0.045f); b->out->plates = 6;
    insect_ridged(b, back, UPRIGHT, 6, "abdomen_%zu", 0.05f, cuts);
    // Five joints of a tail bent over its back, each square and keeled, then the bulb and its sting.
    static const V3 T_[7] = {{{0.f, 0.215f, 0.004f}}, {{0.f, 0.318f, 0.040f}}, {{0.f, 0.408f, 0.125f}}, {{0.f, 0.455f, 0.248f}}, {{0.f, 0.432f, 0.385f}}, {{0.f, 0.335f, 0.505f}}, {{0.f, 0.215f, 0.540f}}}; const char *on = "abdomen_6";
    for (size_t i = 0; i < 5; i++) {
        const char *own = rig_words(m, "tail_%zu", i + 1); insect_bone(b, own, on, T_[i]); on = own; insect_on(b, own, INSECT_SHELL); b->ring = (float)i / 4.f;
        float w = 0.056f - 0.0045f * (float)i, h = 0.046f - 0.0020f * (float)i; V3 p = T_[i], q = T_[i + 1], up = unit(cross(v3(1.f, 0.f, 0.f), sub(q, p)));
        insect_hull(b, RINGS({mad(p, unit(sub(q, p)), -h * 0.45f), 0.f, 0.f, 0.f}, {lerp(p, q, 0.04f), w * 0.66f, h * 0.70f, h * 0.70f}, {lerp(p, q, 0.26f), w * 0.94f, h * 1.00f, h * 0.98f}, {lerp(p, q, 0.60f), w * 1.00f, h * 1.04f, h}, {lerp(p, q, 0.90f), w * 0.92f, h * 0.98f, h * 0.90f}, {lerp(p, q, 1.00f), w * 0.60f, h * 0.60f, h * 0.60f}, {lerp(p, q, 1.10f), 0.f, 0.f, 0.f}), up, (Form){.rings = 14, .sides = 18, .square = 2.8f, .bump = keeled});
    }
    b->out->tail = 5; b->ring = 0.f;
    insect_bone(b, "sting", "tail_5", T_[5]); insect_on(b, "sting", INSECT_SHELL); V3 way = unit(sub(T_[6], T_[5])), down = v3(0.f, way.c[2], -way.c[1]); down = Z(down) > 0.f ? neg(down) : down;
#define S_(f_, d_) add(mad(T_[5], way, f_), mul(down, d_))
    insect_hull(b, RINGS({S_(-0.018f, 0.f), 0.f, 0.f, 0.f}, {S_(0.012f, 0.f), 0.024f, 0.024f, 0.024f}, {S_(0.052f, 0.008f), 0.048f, 0.046f, 0.052f}, {S_(0.096f, 0.018f), 0.044f, 0.040f, 0.046f}, {S_(0.136f, 0.032f), 0.f, 0.f, 0.f}), neg(down), (Form){.rings = 13, .sides = 16});
    b->stuff = INSECT_CLAW; insect_hook(b, KEPT(V3s, S_(0.108f, 0.020f), S_(0.150f, 0.036f), S_(0.182f, 0.072f), S_(0.190f, 0.124f)), neg(down), 0.027f, 0.f, 0.95f, 10);
#undef S_
    insect_ungrown(b, was);
    V3 brow = v3(0.f, -0.400f, 0.030f); insect_bone(b, "head", "trunk", brow);
    BOTH(b) {
        insect_eye(b, "head", v3(0.0135f, -0.335f, 0.0560f), v3(0.0110f, 0.0120f, 0.0100f), v3(0.6f, 0.f, 1.f), 9);
        for (int i = 0; i < 3; i++) insect_eye(b, "head", v3(0.064f + 0.005f * (float)i, -0.432f + 0.014f * (float)i, 0.014f), v3(0.0055f, 0.0055f, 0.0055f), v3(0.4f, -1.f, 0.4f), 6);
        // Two small pincers it eats with.
        V3 j = v3(0.032f, -0.430f, -0.004f); was = insect_grown(b, j, r->jaws); insect_bone(b, "jaw_*", "head", j); insect_on(b, "jaw_*", INSECT_SHELL);
        insect_limb(b, j, v3(0.034f, -0.490f, -0.008f), UPRIGHT, (Girth[]){{0.05f, 0.022f, 0.019f}, {0.5f, 0.027f, 0.022f}, {0.95f, 0.018f, 0.016f}}, 3, 10, 0.f);
        b->stuff = INSECT_CLAW; insect_hook(b, KEPT(V3s, v3(0.044f, -0.485f, -0.006f), v3(0.050f, -0.512f, -0.008f), v3(0.036f, -0.536f, -0.012f)), UPRIGHT, 0.0095f, 0.f, 1.f, 6); insect_hook(b, KEPT(V3s, v3(0.024f, -0.485f, -0.010f), v3(0.020f, -0.510f, -0.013f), v3(0.030f, -0.530f, -0.014f)), UPRIGHT, 0.0085f, 0.f, 1.f, 6);
        insect_ungrown(b, was);
        // The great ones.
        V3 a = v3(0.080f, -0.395f, -0.008f), e = v3(0.215f, -0.470f, 0.030f), h = v3(0.290f, -0.610f, 0.036f), t = v3(0.180f, -0.950f, 0.006f); was = insect_grown(b, a, r->claws);
        insect_bone(b, "arm_1_*", "trunk", a); insect_bone(b, "arm_2_*", "arm_1_*", e);
        insect_on(b, "arm_1_*", INSECT_SHELL); insect_limb(b, a, e, UPRIGHT, (Girth[]){{0.02f, 0.024f, 0.026f}, {0.3f, 0.029f, 0.032f}, {0.75f, 0.034f, 0.034f}, {0.97f, 0.026f, 0.027f}}, 4, 12, 0.03f);
        insect_on(b, "arm_2_*", INSECT_SHELL); insect_limb(b, e, h, UPRIGHT, (Girth[]){{0.02f, 0.026f, 0.027f}, {0.3f, 0.040f, 0.038f}, {0.7f, 0.041f, 0.038f}, {0.97f, 0.024f, 0.024f}}, 4, 12, 0.02f);
        insect_hand(b, h, t, v3(-1.f, 0.f, 0.f), UPRIGHT, 0.066f, 0.050f, "arm_2_*", 7);
        insect_ungrown(b, was);
    }
#define LEG_(n_, x_, y_, fx, fy, l_) {.pair = n_, .hip = {{x_, y_, -0.026f}}, .foot = {{fx, fy}}, .high = 0.140f, .coxa = 0.060f, .n = 4, .long_ = {0.150f * (l_), 0.070f * (l_), 0.135f * (l_), 0.105f * (l_)}, .bend = {0.f, 48.f, 16.f, 34.f}, .girth = {0.0205f, 0.0185f, 0.0150f, 0.0105f, 0.0080f}, .sole = 0.070f * (l_), .slope = 34.f, .look = LEG_SPIDER}
    LEGS(b, LEG_(1, 0.090f, -0.350f, 0.385f, -0.480f, 0.88f), LEG_(2, 0.104f, -0.305f, 0.480f, -0.290f, 1.00f), LEG_(3, 0.114f, -0.255f, 0.540f, 0.020f, 1.18f), LEG_(4, 0.120f, -0.205f, 0.520f, 0.360f, 1.42f));
#undef LEG_
}

// ---------------------------------------------------------------- crab
static float shelled(const void *of, float u, float a) {
    // Humps over what is in it, a groove across like an H, and teeth along its front corners.
    (void)of; float x = fabsf(a), o = 0.f, up = withinf((1.50f - x) * 3.f, 0.f, 1.f); FOR(V3, h, {{0.30f, 0.55f, 0.13f}}, {{0.42f, 0.0f, 0.16f}}, {{0.62f, 0.0f, 0.13f}}, {{0.55f, 0.80f, 0.17f}}, {{0.80f, 0.45f, 0.13f}}) o += 0.050f * wob(u, X(h), Z(h) * 0.8f) * wob(x, Y(h), Z(h) * 1.7f);
    o -= up * (0.065f * wob(x, 0.30f, 0.055f) * wob(u, 0.55f, 0.22f) + 0.050f * wob(u, 0.50f, 0.025f) * withinf(x * 3.f - 0.7f, 0.f, 1.f));
    float n = u * 21.f, t = n - floorf(n), rim = wob(x, FPI / 2.f, 0.10f);
    return o + rim * (0.028f + (u > 0.07f && u < 0.46f ? 0.060f * powf(sinf(t * FPI), 2.f) : 0.f));
}
void insect_crab(Bug *b) {
    Mem *m = b->m; const RInsect *r = b->r; begin(b, 0.250f); Grown was, all = insect_grown(b, v3(0.f, 0.f, 0.f), r->abdomen);
    insect_on(b, "trunk", INSECT_SHELL);
    insect_hull(b, RINGS({{{0.f, -0.318f, -0.006f}}, 0.180f, 0.020f, 0.030f}, {{{0.f, -0.292f, 0.f}}, 0.275f, 0.052f, 0.060f}, {{{0.f, -0.225f, 0.f}}, 0.390f, 0.096f, 0.092f}, {{{0.f, -0.110f, 0.f}}, 0.490f, 0.132f, 0.110f}, {{{0.f, 0.010f, 0.f}}, 0.480f, 0.142f, 0.116f}, {{{0.f, 0.130f, 0.f}}, 0.385f, 0.130f, 0.108f}, {{{0.f, 0.240f, 0.f}}, 0.275f, 0.098f, 0.086f}, {{{0.f, 0.292f, -0.008f}}, 0.205f, 0.058f, 0.054f}, {{{0.f, 0.318f, -0.014f}}, 0.130f, 0.024f, 0.026f}, {{{0.f, 0.326f, -0.016f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 40, .sides = 56, .square = 2.05f, .bump = shelled});
    // Its tail lies folded under it.
    insect_on(b, "trunk", INSECT_UNDER); for (int i = 0; i < 5; i++) { float t = (float)i / 4.f; insect_ball(b, v3(0.f, 0.225f - 0.075f * (float)i, -0.098f - 0.018f * sinf(t * FPI)), v3(0.120f - 0.070f * t, 0.052f, 0.016f), v3(0.f, 1.f, 0.f), 6, 12); }
    insect_ungrown(b, all);
    V3 brow = v3(0.f, -0.290f, 0.030f); insect_bone(b, "head", "trunk", brow);
    insect_on(b, "head", INSECT_SHELL); FOR(float, x, -0.034f, 0.034f) insect_spike(b, v3(x, -0.312f, 0.002f), v3(0.f, -1.f, 0.10f), 0.034f, 0.014f, v3(0.f, 0.f, 0.f));
    BOTH(b) {
        // Eyes on stalks, short feelers between them, and the doors of its mouth.
        V3 e = v3(0.092f, -0.300f, 0.012f), t = v3(0.112f, -0.340f, 0.082f); was = insect_grown(b, e, r->head); insect_bone(b, "eye_*", "head", e); insect_on(b, "eye_*", INSECT_LIMB);
        insect_limb(b, e, t, v3(0.f, 1.f, 0.f), (Girth[]){{0.f, 0.017f, 0.017f}, {0.5f, 0.013f, 0.013f}, {0.95f, 0.019f, 0.019f}}, 3, 9, 0.f); insect_eye(b, "eye_*", mad(t, unit(sub(t, e)), 0.010f), v3(0.024f, 0.028f, 0.024f), sub(t, e), 14); insect_ungrown(b, was);
        insect_feeler(b, v3(0.040f, -0.312f, -0.010f), v3(0.048f, -0.340f, 0.004f), v3(0.074f, -0.400f, 0.040f), v3(0.100f, -0.450f, 0.044f), 0.0068f, 0.0020f, 7, FEELER_PLAIN);
        V3 d = v3(0.052f, -0.270f, -0.052f); was = insect_grown(b, d, r->jaws); insect_bone(b, "jaw_*", "head", d); insect_on(b, "jaw_*", INSECT_UNDER); insect_ball(b, v3(0.038f, -0.305f, -0.066f), v3(0.034f, 0.012f, 0.046f), v3(0.f, 1.f, 0.f), 6, 12); insect_ball(b, v3(0.028f, -0.316f, -0.040f), v3(0.022f, 0.010f, 0.020f), v3(0.f, 1.f, 0.f), 5, 10); insect_ungrown(b, was);
        V3 a = v3(0.250f, -0.215f, -0.046f), k = v3(0.505f, -0.330f, 0.000f), h = v3(0.500f, -0.480f, 0.000f), z = v3(0.115f, -0.735f, -0.050f); was = insect_grown(b, a, r->claws);
        insect_bone(b, "arm_1_*", "trunk", a); insect_bone(b, "arm_2_*", "arm_1_*", k);
        insect_on(b, "arm_1_*", INSECT_SHELL); insect_limb(b, a, k, UPRIGHT, (Girth[]){{0.02f, 0.046f, 0.050f}, {0.3f, 0.056f, 0.060f}, {0.75f, 0.064f, 0.062f}, {0.97f, 0.046f, 0.048f}}, 4, 14, 0.03f);
        insect_on(b, "arm_2_*", INSECT_SHELL); insect_limb(b, k, h, UPRIGHT, (Girth[]){{0.02f, 0.048f, 0.050f}, {0.35f, 0.068f, 0.064f}, {0.7f, 0.066f, 0.062f}, {0.97f, 0.040f, 0.040f}}, 4, 14, 0.f);
        FOR(V3, s, {{0.548f, -0.375f, 0.040f}}, {{0.440f, -0.400f, 0.046f}}) { b->stuff = INSECT_SHELL; insect_spike(b, s, v3(X(s) > 0.5f ? 0.6f : -0.7f, -0.6f, 0.5f), 0.036f, 0.013f, v3(0.f, 0.f, 0.f)); }
        insect_hand(b, h, z, v3(0.55f, -0.75f, 0.10f), UPRIGHT, 0.098f, 0.066f, "arm_2_*", 7);
        insect_ungrown(b, was);
    }
#define LEG_(n_, x_, y_, fx, fy, l_) {.pair = n_, .hip = {{x_, y_, -0.060f}}, .foot = {{fx, fy}}, .high = 0.250f, .coxa = 0.080f, .n = 3, .long_ = {0.285f * (l_), 0.125f * (l_), 0.170f * (l_)}, .bend = {0.f, 42.f, 24.f}, .girth = {0.0480f, 0.0410f, 0.0350f, 0.0235f}, .sole = 0.185f * (l_), .slope = 66.f, .look = LEG_CRAB}
    LEGS(b, LEG_(1, 0.330f, -0.130f, 0.900f, -0.330f, 1.00f), LEG_(2, 0.345f, -0.030f, 0.985f, -0.050f, 1.06f), LEG_(3, 0.320f, 0.070f, 0.920f, 0.265f, 1.00f), LEG_(4, 0.270f, 0.155f, 0.740f, 0.500f, 0.86f));
#undef LEG_
}
