// On six legs: ant, beetle, bee, wasp, fly, mantis, locust. Places are shares of the body's length about its middle; front is -Y (kit.h).
#include "insect/parts.h"

/// Belly plates seen from below: a rib at the end of each.
typedef struct { float n, deep; } Ribs;
static float ribbed(const void *of, float u, float a) { const Ribs *r = of; float x = u * r->n, t = x - floorf(x); return r->deep * (t * t * t - 0.4f) * withinf(fabsf(a) / FPI * 3.f - 0.8f, 0.f, 1.f); }
static void begin(Bug *b, float high) { b->out->high = high; insect_bone(b, "root", NULL, v3(0.f, 0.f, -high)); insect_bone(b, "trunk", "root", v3(0.f, 0.f, 0.f)); }
/// Drawn on both sides.
#define LEGS(b, ...) do { const LegPlan legs_[] = {__VA_ARGS__}; BOTH(b) for (size_t i_ = 0; i_ < sizeof legs_ / sizeof *legs_; i_++) insect_leg(b, legs_[i_], "trunk"); } while (0)

// ---------------------------------------------------------------- ant
static float node(const void *of, float u, float a) { (void)of; return 0.10f * wob(u, 0.32f, 0.10f) * cosf(a) - 0.16f * wob(u, 0.50f, 0.055f) * mostf(cosf(a), 0.f) + 0.05f * wob(u, 0.72f, 0.12f); }
static float cheeks(const void *of, float u, float a) { (void)of; return -0.10f * wob(u, 1.f, 0.16f) * wob(fabsf(a), 0.f, 0.5f) - 0.04f * wob(u, 0.30f, 0.08f) * wob(fabsf(a), 0.f, 0.35f); }
void insect_ant(Bug *b) {
    Mem *m = b->m; const RInsect *r = b->r; begin(b, 0.235f);
    insect_on(b, "trunk", INSECT_SHELL);
    insect_hull(b, RINGS({{{0.f, -0.325f, 0.035f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.290f, 0.032f}}, 0.040f, 0.036f, 0.034f}, {{{0.f, -0.235f, 0.030f}}, 0.066f, 0.062f, 0.050f}, {{{0.f, -0.165f, 0.018f}}, 0.056f, 0.058f, 0.052f}, {{{0.f, -0.095f, 0.004f}}, 0.048f, 0.050f, 0.050f}, {{{0.f, -0.040f, -0.010f}}, 0.036f, 0.040f, 0.038f}, {{{0.f, -0.018f, -0.018f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 24, .sides = 18, .bump = node});
    // Its waist: a scale that stands up between two thin necks.
    insect_bone(b, "waist", "trunk", v3(0.f, -0.025f, -0.020f)); insect_on(b, "waist", INSECT_SHELL);
    insect_hull(b, RINGS({{{0.f, -0.040f, -0.020f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.026f, -0.020f}}, 0.016f, 0.016f, 0.016f}, {{{0.f, 0.000f, -0.018f}}, 0.020f, 0.022f, 0.020f}, {{{0.f, 0.022f, -0.012f}}, 0.036f, 0.056f, 0.022f}, {{{0.f, 0.044f, -0.016f}}, 0.022f, 0.022f, 0.020f}, {{{0.f, 0.066f, -0.018f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 14, .sides = 12});
    Grown was = insect_grown(b, v3(0.f, 0.05f, -0.018f), r->abdomen);
    Rings back = RINGS({{{0.f, 0.045f, -0.018f}}, 0.f, 0.f, 0.f}, {{{0.f, 0.085f, -0.010f}}, 0.074f, 0.070f, 0.066f}, {{{0.f, 0.165f, 0.004f}}, 0.118f, 0.114f, 0.104f}, {{{0.f, 0.265f, 0.006f}}, 0.122f, 0.116f, 0.108f}, {{{0.f, 0.365f, -0.006f}}, 0.092f, 0.086f, 0.084f}, {{{0.f, 0.440f, -0.022f}}, 0.048f, 0.042f, 0.044f}, {{{0.f, 0.480f, -0.030f}}, 0.f, 0.f, 0.f}); Floats cuts = CUTS(0.f, 0.44f, 0.63f, 0.80f, 1.f);
    insect_on(b, "waist", INSECT_SHELL); insect_plates(b, back, UPRIGHT, (Form){.rings = 32, .sides = 22}, "abdomen_%zu", "waist", cuts, 0.030f); b->out->plates = 4;
    insect_ridged(b, back, UPRIGHT, 4, "abdomen_%zu", 0.05f, cuts);
    insect_ungrown(b, was);
    insect_bone(b, "head", "trunk", v3(0.f, -0.305f, 0.035f)); was = insect_grown(b, v3(0.f, -0.305f, 0.035f), r->head);
    insect_on(b, "head", INSECT_SHELL);
    // Heart shaped: broad behind, its brow bent down to the jaws.
    insect_hull(b, RINGS({{{0.f, -0.490f, -0.048f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.478f, -0.040f}}, 0.056f, 0.022f, 0.022f}, {{{0.f, -0.440f, -0.018f}}, 0.084f, 0.044f, 0.040f}, {{{0.f, -0.385f, 0.010f}}, 0.101f, 0.062f, 0.054f}, {{{0.f, -0.335f, 0.034f}}, 0.100f, 0.056f, 0.052f}, {{{0.f, -0.300f, 0.044f}}, 0.066f, 0.036f, 0.036f}, {{{0.f, -0.288f, 0.045f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 24, .sides = 24, .square = 2.3f, .bump = cheeks});
    insect_horned(b, v3(0.f, -0.40f, 0.06f), v3(0.f, -0.6f, 0.8f), 0.14f, 0.022f);
    BOTH(b) {
        insect_eye(b, "head", v3(0.088f, -0.395f, 0.028f), v3(0.018f, 0.030f, 0.026f), v3(-0.15f, -1.f, -0.35f), 12);
        insect_jaw(b, v3(0.046f, -0.476f, -0.046f), v3(0.010f, -0.590f, -0.082f), 0.021f, 0.24f, 5);
        insect_feeler(b, v3(0.028f, -0.446f, 0.018f), v3(0.150f, -0.500f, 0.110f), v3(0.165f, -0.600f, 0.075f), v3(0.150f, -0.715f, 0.000f), 0.0095f, 0.0125f, 11, FEELER_PLAIN);
    }
    insect_ungrown(b, was);
    LEGS(b, {.pair = 1, .hip = {{0.036f, -0.225f, -0.012f}}, .foot = {{0.290f, -0.520f}}, .high = 0.235f, .coxa = 0.075f, .n = 2, .long_ = {0.205f, 0.180f}, .bend = {0.f, 92.f}, .girth = {0.0185f, 0.0130f, 0.0098f}, .sole = 0.135f, .slope = 20.f, .look = LEG_SIX},
        {.pair = 2, .hip = {{0.038f, -0.145f, -0.018f}}, .foot = {{0.400f, -0.115f}}, .high = 0.235f, .coxa = 0.065f, .n = 2, .long_ = {0.205f, 0.185f}, .bend = {0.f, 92.f}, .girth = {0.0175f, 0.0130f, 0.0098f}, .sole = 0.140f, .slope = 20.f, .look = LEG_SIX},
        {.pair = 3, .hip = {{0.036f, -0.075f, -0.026f}}, .foot = {{0.370f, 0.300f}}, .high = 0.235f, .coxa = 0.070f, .n = 2, .long_ = {0.250f, 0.235f}, .bend = {0.f, 92.f}, .girth = {0.0180f, 0.0135f, 0.0098f}, .sole = 0.165f, .slope = 19.f, .look = LEG_SIX});
}

// ---------------------------------------------------------------- beetle
/// Rows of fine grooves down a wing case, and a rim along its side.
static float cased(const void *of, float u, float a) {
    const float *deep = of; float x = fabsf(a) * 9.f / 1.65f, g = x - roundf(x), in = withinf((u - 0.06f) * 9.f, 0.f, 1.f) * withinf((0.90f - u) * 9.f, 0.f, 1.f) * withinf((1.55f - fabsf(a)) * 5.f, 0.f, 1.f);
    return -*deep * wob(g, 0.f, 0.17f) * in + 0.030f * wob(fabsf(a), 1.68f, 0.10f);
}
static float collar(const void *of, float u, float a) { (void)of; return 0.035f * wob(u, 1.f, 0.08f) + 0.028f * wob(fabsf(a), 1.72f, 0.13f) - 0.030f * wob(a, 0.f, 0.05f) * wob(u, 0.55f, 0.30f) - 0.05f * wob(u, 0.55f, 0.13f) * wob(fabsf(a), 0.95f, 0.22f); }
void insect_beetle(Bug *b) {
    Mem *m = b->m; const RInsect *r = b->r; begin(b, 0.150f); static const Ribs RIBS = {7.f, 0.055f}; const float deep = 0.022f;
    insect_on(b, "trunk", INSECT_UNDER);
    Rings under = RINGS({{{0.f, -0.330f, -0.005f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.260f, -0.005f}}, 0.150f, 0.070f, 0.070f}, {{{0.f, -0.110f, 0.f}}, 0.188f, 0.055f, 0.088f}, {{{0.f, 0.040f, 0.f}}, 0.215f, 0.030f, 0.092f}, {{{0.f, 0.230f, 0.f}}, 0.200f, 0.030f, 0.078f}, {{{0.f, 0.380f, 0.f}}, 0.130f, 0.024f, 0.054f}, {{{0.f, 0.470f, 0.002f}}, 0.f, 0.f, 0.f});
    insect_hull(b, under, UPRIGHT, (Form){.rings = 14, .sides = 22, .bump = ribbed, .of = &RIBS, .to = 0.50f});
    insect_plates(b, under, UPRIGHT, (Form){.rings = 14, .sides = 22, .bump = ribbed, .of = &RIBS}, "abdomen_%zu", "trunk", CUTS(0.46f, 1.f), 0.f); b->out->plates = 1; insect_bone(b, "abdomen_end", "abdomen_1", v3(0.f, 0.400f, 0.f)); insect_on(b, "trunk", INSECT_UNDER);
    b->stuff = INSECT_SHELL;
    insect_shield(b, RINGS({{{0.f, -0.345f, 0.f}}, 0.105f, 0.066f, 0.05f}, {{{0.f, -0.300f, 0.f}}, 0.160f, 0.102f, 0.06f}, {{{0.f, -0.215f, 0.f}}, 0.206f, 0.140f, 0.07f}, {{{0.f, -0.115f, 0.f}}, 0.214f, 0.148f, 0.07f}), UPRIGHT, (Form){.rings = 13, .sides = 28, .square = 2.2f, .bump = collar}, v2(-104.f, 104.f), 0.013f);
    // The little shield between the cases.
    insect_ball(b, v3(0.f, -0.080f, 0.1395f), v3(0.030f, 0.055f, 0.009f), v3(0.f, 1.f, 0.10f), 6, 8);
    Rings dome = RINGS({{{0.f, -0.128f, 0.f}}, 0.186f, 0.132f, 0.05f}, {{{0.f, -0.060f, 0.f}}, 0.226f, 0.156f, 0.05f}, {{{0.f, 0.080f, 0.f}}, 0.248f, 0.178f, 0.05f}, {{{0.f, 0.230f, 0.f}}, 0.242f, 0.170f, 0.05f}, {{{0.f, 0.370f, 0.f}}, 0.186f, 0.126f, 0.05f}, {{{0.f, 0.455f, 0.f}}, 0.100f, 0.066f, 0.04f}, {{{0.f, 0.492f, 0.f}}, 0.f, 0.f, 0.f});
    insect_ridged(b, dome, UPRIGHT, 1, "trunk", 0.05f, CUTS(-0.9f, 0.f));
    // Each case a hair to its own side: where the two end in one point they would be one piece.
    Rings half = rings_of(m, dome.p, dome.n); for (size_t i = 0; i < half.n; i++) X(half.p[i].at) = 0.0015f;
    BOTH(b) {
        insect_bone(b, "case_*", "trunk", v3(0.060f, -0.118f, 0.100f)); insect_on(b, "case_*", INSECT_CASE);
        insect_shield(b, half, UPRIGHT, (Form){.rings = 20, .sides = 20, .square = 2.15f, .bump = cased, .of = &deep}, v2(0.15f, 100.f), 0.012f);
        insect_end(b, "case_*", v3(0.080f, 0.400f, 0.040f)); insect_winged(b, "case_*", v3(0.060f, -0.118f, 0.100f), v3(0.8f, 0.4f, 0.45f), quat_mul(insect_turned(0.f, -38.f, 0.f), insect_turned(30.f, 0.f, -62.f)), 5.f, 0.f, true);
        if (r->wings > 0.) {
            Grown was = insect_grown(b, v3(0.090f, -0.070f, 0.075f), r->wings); b->stuff = INSECT_WING;
            insect_wing(b, (Chord[]){{0.f, -0.010f, 0.020f}, {0.06f, -0.026f, 0.055f}, {0.20f, -0.036f, 0.105f}, {0.36f, -0.032f, 0.112f}, {0.46f, -0.014f, 0.080f}, {0.51f, 0.012f, 0.040f}}, 6, (WingLay){.bone = "wing_1_*", .parent = "trunk", .at = {{0.090f, -0.070f, 0.075f}}, .rest = quat_mul(insect_turned(0.f, 0.f, 88.f), insect_turned(6.f, 0.f, 0.f)), .open = insect_turned(0.f, -12.f, -4.f), .beat = 58.f, .veins = 6.f, .hump = 0.03f, .thick = 0.0032f}, 10, 12);
            insect_ungrown(b, was);
        }
    }
    insect_bone(b, "head", "trunk", v3(0.f, -0.330f, -0.006f)); Grown was = insect_grown(b, v3(0.f, -0.330f, -0.006f), r->head);
    insect_on(b, "head", INSECT_SHELL);
    insect_hull(b, RINGS({{{0.f, -0.468f, -0.030f}}, 0.050f, 0.010f, 0.012f}, {{{0.f, -0.450f, -0.026f}}, 0.068f, 0.020f, 0.024f}, {{{0.f, -0.405f, -0.014f}}, 0.086f, 0.040f, 0.040f}, {{{0.f, -0.360f, -0.006f}}, 0.094f, 0.050f, 0.050f}, {{{0.f, -0.315f, -0.004f}}, 0.080f, 0.046f, 0.046f}, {{{0.f, -0.285f, -0.004f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 15, .sides = 20, .square = 2.6f});
    insect_horned(b, v3(0.f, -0.425f, 0.000f), v3(0.f, -0.82f, 0.62f), 0.36f, 0.036f);
    BOTH(b) {
        insect_eye(b, "head", v3(0.084f, -0.385f, 0.000f), v3(0.021f, 0.030f, 0.027f), v3(0.f, -1.f, 0.f), 13);
        insect_jaw(b, v3(0.046f, -0.456f, -0.032f), v3(0.012f, -0.545f, -0.036f), 0.019f, 0.36f, 3);
        insect_feeler(b, v3(0.070f, -0.436f, -0.012f), v3(0.138f, -0.462f, 0.012f), v3(0.176f, -0.500f, 0.012f), v3(0.192f, -0.548f, 0.004f), 0.0085f, 0.0070f, 7, FEELER_FAN);
        insect_on(b, "head", INSECT_LIMB); insect_beads(b, KEPT(V3s, v3(0.026f, -0.455f, -0.044f), v3(0.034f, -0.485f, -0.060f), v3(0.030f, -0.505f, -0.082f)), UPRIGHT, 0.0075f, 0.0070f, 3, 6);
    }
    insect_ungrown(b, was);
    if (r->horn > 0.) { insect_on(b, "trunk", INSECT_SHELL); insect_horned(b, v3(0.f, -0.285f, 0.098f), v3(0.f, -0.92f, 0.40f), 0.17f, 0.030f); }
    LEGS(b, {.pair = 1, .hip = {{0.110f, -0.215f, -0.050f}}, .foot = {{0.360f, -0.470f}}, .high = 0.150f, .coxa = 0.060f, .n = 2, .long_ = {0.165f, 0.150f}, .bend = {0.f, 88.f}, .girth = {0.0300f, 0.0210f, 0.0125f}, .sole = 0.120f, .slope = 14.f, .look = LEG_SIX},
        {.pair = 2, .hip = {{0.125f, -0.060f, -0.056f}}, .foot = {{0.485f, -0.060f}}, .high = 0.150f, .coxa = 0.060f, .n = 2, .long_ = {0.180f, 0.165f}, .bend = {0.f, 88.f}, .girth = {0.0290f, 0.0205f, 0.0125f}, .sole = 0.130f, .slope = 14.f, .look = LEG_SIX},
        {.pair = 3, .hip = {{0.115f, 0.075f, -0.056f}}, .foot = {{0.440f, 0.380f}}, .high = 0.150f, .coxa = 0.065f, .n = 2, .long_ = {0.215f, 0.200f}, .bend = {0.f, 88.f}, .girth = {0.0320f, 0.0220f, 0.0130f}, .sole = 0.150f, .slope = 13.f, .look = LEG_SIX});
}

// ---------------------------------------------------------------- bee and wasp
static float face_of(const void *of, float u, float a) { (void)of; return -0.10f * wob(fabsf(a), FPI, 0.5f) * wob(u, 0.30f, 0.2f); }
void insect_bee(Bug *b, bool wasp) {
    Mem *m = b->m; const RInsect *r = b->r; begin(b, wasp ? 0.250f : 0.235f); InsectStuff body = r->hair > 0.4 ? INSECT_FUZZ : INSECT_SHELL; Rings back; Grown was; float s = wasp ? 0.88f : 1.f;
    insect_on(b, "trunk", body);
    insect_hull(b, RINGS({{{0.f, -0.310f, -0.005f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.265f, 0.000f}}, 0.094f * s, 0.090f * s, 0.082f * s}, {{{0.f, -0.180f, 0.008f}}, 0.134f * s, 0.126f * s, 0.114f * s}, {{{0.f, -0.095f, 0.002f}}, 0.124f * s, 0.112f * s, 0.110f * s}, {{{0.f, -0.030f, -0.010f}}, 0.080f * s, 0.066f * s, 0.076f * s}, {{{0.f, 0.000f, -0.020f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 20, .sides = 24});
    insect_on(b, "trunk", INSECT_SHELL); insect_ball(b, v3(0.f, -0.058f, 0.094f * s), v3(0.058f, 0.030f, 0.026f), v3(0.f, 1.f, -0.5f), 7, 12);      // the shield at its back
    // A wasp's body hangs on a thread, a bee's sits close.
    was = insect_grown(b, v3(0.f, -0.010f, -0.020f), r->abdomen);
    if (wasp) {
        insect_bone(b, "waist", "trunk", v3(0.f, -0.006f, -0.020f)); insect_on(b, "waist", INSECT_SHELL);
        insect_hull(b, RINGS({{{0.f, -0.030f, -0.018f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.012f, -0.020f}}, 0.020f, 0.020f, 0.020f}, {{{0.f, 0.020f, -0.022f}}, 0.017f, 0.017f, 0.017f}, {{{0.f, 0.055f, -0.020f}}, 0.024f, 0.026f, 0.024f}, {{{0.f, 0.075f, -0.020f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 9, .sides = 12});
        back = RINGS({{{0.f, 0.040f, -0.020f}}, 0.f, 0.f, 0.f}, {{{0.f, 0.075f, -0.016f}}, 0.066f, 0.062f, 0.060f}, {{{0.f, 0.145f, -0.012f}}, 0.112f, 0.106f, 0.096f}, {{{0.f, 0.240f, -0.020f}}, 0.114f, 0.104f, 0.098f}, {{{0.f, 0.345f, -0.040f}}, 0.088f, 0.078f, 0.078f}, {{{0.f, 0.440f, -0.066f}}, 0.048f, 0.042f, 0.042f}, {{{0.f, 0.500f, -0.086f}}, 0.f, 0.f, 0.f});
    } else back = RINGS({{{0.f, -0.030f, -0.020f}}, 0.f, 0.f, 0.f}, {{{0.f, 0.015f, -0.016f}}, 0.092f, 0.084f, 0.084f}, {{{0.f, 0.100f, -0.012f}}, 0.138f, 0.122f, 0.112f}, {{{0.f, 0.200f, -0.018f}}, 0.142f, 0.124f, 0.114f}, {{{0.f, 0.310f, -0.036f}}, 0.114f, 0.098f, 0.094f}, {{{0.f, 0.410f, -0.058f}}, 0.062f, 0.054f, 0.054f}, {{{0.f, 0.470f, -0.074f}}, 0.f, 0.f, 0.f});
    Floats cuts = wasp ? CUTS(0.f, 0.34f, 0.49f, 0.63f, 0.76f, 0.88f, 1.f) : CUTS(0.f, 0.30f, 0.45f, 0.60f, 0.74f, 0.87f, 1.f);
    b->stuff = !wasp && r->hair > 1.2 ? INSECT_FUZZ : INSECT_SHELL; b->downy = !wasp && r->hair > 0.4; insect_plates(b, back, UPRIGHT, (Form){.rings = 42, .sides = 24}, "abdomen_%zu", wasp ? "waist" : "trunk", cuts, 0.028f); b->out->plates = 6;
    insect_ridged(b, back, UPRIGHT, 6, "abdomen_%zu", 0.05f, cuts);
    V3 end = LAST(back).at; insect_bone(b, "sting", "abdomen_6", mad(end, v3(0.f, 1.f, -0.33f), -0.030f)); insect_on(b, "sting", INSECT_CLAW);
    insect_hook(b, KEPT(V3s, add(end, v3(0.f, -0.030f, 0.010f)), add(end, v3(0.f, 0.022f, -0.012f)), add(end, v3(0.f, 0.064f, -0.040f))), UPRIGHT, 0.0095f, 0.f, 1.f, 7);
    insect_ungrown(b, was);
    insect_bone(b, "head", "trunk", v3(0.f, -0.310f, -0.010f)); was = insect_grown(b, v3(0.f, -0.310f, -0.010f), r->head);
    insect_on(b, "head", INSECT_SHELL);
    // It looks ahead: a disc on edge, narrower below, where the jaws are.
    insect_hull(b, RINGS({{{0.f, -0.350f, 0.112f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.356f, 0.092f}}, 0.072f, 0.034f, 0.030f}, {{{0.f, -0.364f, 0.036f}}, 0.118f, 0.050f, 0.046f}, {{{0.f, -0.368f, -0.036f}}, 0.108f, 0.052f, 0.042f}, {{{0.f, -0.374f, -0.092f}}, 0.066f, 0.044f, 0.030f}, {{{0.f, -0.380f, -0.126f}}, 0.038f, 0.026f, 0.020f}, {{{0.f, -0.382f, -0.134f}}, 0.f, 0.f, 0.f}), v3(0.f, -1.f, 0.f), (Form){.rings = 20, .sides = 24, .bump = face_of});
    insect_horned(b, v3(0.f, -0.40f, 0.07f), v3(0.f, -0.7f, 0.7f), 0.14f, 0.020f);
    if (!wasp) { insect_on(b, "head", INSECT_CLAW); insect_hook(b, KEPT(V3s, v3(0.f, -0.385f, -0.115f), v3(0.f, -0.392f, -0.165f), v3(0.f, -0.375f, -0.215f)), v3(0.f, -1.f, 0.f), 0.012f, 0.005f, 1.f, 7); }
    BOTH(b) {
        insect_eye(b, "head", v3(0.098f, -0.366f, 0.020f), v3(0.031f, 0.080f, 0.043f), v3(-0.16f, 0.03f, 1.f), 18);
        insect_jaw(b, v3(0.036f, -0.386f, -0.112f), v3(wasp ? 0.012f : 0.009f, -0.402f, -0.176f), wasp ? 0.016f : 0.012f, 0.22f, wasp ? 3 : 1);
        insect_feeler(b, v3(0.020f, -0.410f, 0.018f), v3(0.062f, -0.462f, 0.098f), v3(0.110f, -0.545f, 0.082f), v3(0.150f, -0.625f, wasp ? 0.030f : 0.040f), 0.0088f, 0.0088f, 10, FEELER_PLAIN);
    }
    FOR(float, x, -1.f, 0.f, 1.f) insect_eye(b, "head", v3(x * 0.017f, -0.372f - (x == 0.f ? 0.006f : 0.f), x == 0.f ? 0.094f : 0.106f), v3(0.0062f, 0.0062f, 0.0062f), UPRIGHT, 6);
    insect_ungrown(b, was);
    float high = b->out->high, thick = wasp ? 0.92f : 1.12f, reach = wasp ? 1.10f : 0.96f;
    LEGS(b, {.pair = 1, .hip = {{0.052f, -0.215f, -0.080f}}, .foot = {{0.235f, -0.420f * reach}}, .high = high, .coxa = 0.050f, .n = 2, .long_ = {0.135f * reach, 0.130f * reach}, .bend = {0.f, 84.f}, .girth = {0.0160f * thick, 0.0145f * thick, 0.0115f * thick}, .sole = 0.115f, .slope = 26.f, .look = LEG_SIX},
        {.pair = 2, .hip = {{0.058f, -0.145f, -0.088f}}, .foot = {{0.330f * reach, -0.120f}}, .high = high, .coxa = 0.050f, .n = 2, .long_ = {0.145f * reach, 0.145f * reach}, .bend = {0.f, 84.f}, .girth = {0.0160f * thick, 0.0150f * thick, 0.0120f * thick}, .sole = 0.130f, .slope = 25.f, .look = LEG_SIX},
        {.pair = 3, .hip = {{0.054f, -0.075f, -0.086f}}, .foot = {{0.300f * reach, 0.225f}}, .high = high, .coxa = 0.055f, .n = 2, .long_ = {0.175f * reach, 0.190f * reach}, .bend = {0.f, 84.f}, .girth = {0.0180f * thick, 0.0180f * thick, wasp ? 0.0125f : 0.0240f}, .sole = 0.155f, .slope = 24.f, .look = LEG_SIX});
    if (r->wings > 0.) BOTH(b) {
        V3 at = v3(0.088f * s, -0.165f, 0.092f * s); was = insect_grown(b, at, r->wings); b->stuff = INSECT_WING;
        insect_wing(b, (Chord[]){{0.f, -0.008f, 0.016f}, {0.08f, -0.018f, 0.030f}, {0.24f, -0.030f, 0.072f}, {0.42f, -0.030f, 0.104f}, {0.56f, -0.018f, 0.098f}, {0.64f, 0.008f, 0.066f}, {0.665f, 0.030f, 0.046f}}, 7, (WingLay){.bone = "wing_1_*", .parent = "trunk", .at = at, .rest = quat_mul(insect_turned(0.f, 7.f, 78.f), insect_turned(-16.f, 0.f, 0.f)), .open = insect_turned(0.f, -8.f, -8.f), .beat = 60.f, .veins = 6.f, .hump = 0.02f, .thick = 0.0034f}, 14, 12);
        insect_ungrown(b, was); at = v3(0.080f * s, -0.115f, 0.078f * s); was = insect_grown(b, at, r->wings); b->stuff = INSECT_WING;
        insect_wing(b, (Chord[]){{0.f, -0.006f, 0.014f}, {0.08f, -0.014f, 0.034f}, {0.22f, -0.020f, 0.070f}, {0.34f, -0.016f, 0.078f}, {0.42f, 0.000f, 0.056f}, {0.445f, 0.018f, 0.034f}}, 6, (WingLay){.bone = "wing_2_*", .parent = "trunk", .at = at, .rest = quat_mul(insect_turned(0.f, 10.f, 70.f), insect_turned(-8.f, 0.f, 0.f)), .open = insect_turned(0.f, -6.f, 6.f), .beat = 56.f, .late = 0.05f, .veins = 5.f, .hump = 0.02f, .thick = 0.0034f}, 10, 10);
        insect_ungrown(b, was);
    }
}

// ---------------------------------------------------------------- fly
void insect_fly(Bug *b) {
    Mem *m = b->m; const RInsect *r = b->r; begin(b, 0.215f); InsectStuff skin = INSECT_SHELL; Grown was;
    insect_on(b, "trunk", skin);
    insect_hull(b, RINGS({{{0.f, -0.325f, -0.005f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.285f, 0.004f}}, 0.096f, 0.090f, 0.076f}, {{{0.f, -0.195f, 0.016f}}, 0.138f, 0.128f, 0.112f}, {{{0.f, -0.090f, 0.010f}}, 0.134f, 0.126f, 0.112f}, {{{0.f, -0.010f, -0.008f}}, 0.092f, 0.086f, 0.084f}, {{{0.f, 0.030f, -0.018f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 20, .sides = 24});
    insect_ball(b, v3(0.f, 0.000f, 0.086f), v3(0.064f, 0.040f, 0.026f), v3(0.f, 1.f, -0.42f), 7, 12);
    was = insect_grown(b, v3(0.f, -0.010f, -0.015f), r->abdomen);
    Rings back = RINGS({{{0.f, -0.030f, -0.015f}}, 0.f, 0.f, 0.f}, {{{0.f, 0.030f, -0.008f}}, 0.104f, 0.090f, 0.086f}, {{{0.f, 0.130f, -0.004f}}, 0.148f, 0.116f, 0.106f}, {{{0.f, 0.240f, -0.012f}}, 0.142f, 0.106f, 0.098f}, {{{0.f, 0.350f, -0.034f}}, 0.096f, 0.070f, 0.068f}, {{{0.f, 0.425f, -0.054f}}, 0.f, 0.f, 0.f}); Floats cuts = CUTS(0.f, 0.36f, 0.56f, 0.76f, 1.f);
    b->stuff = skin; insect_plates(b, back, UPRIGHT, (Form){.rings = 32, .sides = 24}, "abdomen_%zu", "trunk", cuts, 0.022f); b->out->plates = 4;
    // Stiff bristles stand along the hind edge of each plate, and in rows on its back.
    if (b->fine > 0.45f && r->spikes > 0.) for (size_t i = 1; i < 4; i++) for (int k = 0; k < 13; k++) {
        float a = rad(-96.f + 16.f * (float)k), u = AT(cuts, i + 1) - 0.035f; Ring g = insect_ring(&back, u); V3 out = v3(sinf(a), 0.f, cosf(a));
        insect_on(b, rig_words(m, "abdomen_%zu", i + 1), INSECT_CLAW); insect_spike(b, add(g.at, v3(sinf(a) * g.w * 0.98f, 0.f, cosf(a) * (cosf(a) > 0.f ? g.up : g.down) * 0.98f)), unit(add(out, v3(0.f, 1.3f, 0.f))), 0.062f * s_of(r->spikes), 0.0022f, v3(0.f, 0.5f, 0.f));
    }
    insect_ungrown(b, was);
    if (b->fine > 0.45f && r->spikes > 0.) for (int k = 0; k < 20; k++) {
        float x = 0.026f + 0.034f * (float)(k % 2) + 0.004f * (float)(k / 4), y = -0.265f + 0.050f * (float)(k / 4), z = 0.128f * sqrtf(mostf(1.f - sq(x / 0.136f) - sq((y + 0.145f) / 0.22f), 0.05f)) + 0.012f;
        if (k % 4 >= 2) x = -x;
        insect_on(b, "trunk", INSECT_CLAW); insect_spike(b, v3(x, y, z), unit(v3(x * 2.f, 0.55f, 0.9f)), 0.072f * s_of(r->spikes), 0.0023f, v3(0.f, 0.6f, 0.f));
    }
    insect_bone(b, "head", "trunk", v3(0.f, -0.318f, 0.000f)); was = insect_grown(b, v3(0.f, -0.318f, 0.000f), r->head);
    insect_on(b, "head", skin);
    insect_hull(b, RINGS({{{0.f, -0.362f, 0.108f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.366f, 0.088f}}, 0.070f, 0.044f, 0.040f}, {{{0.f, -0.374f, 0.030f}}, 0.112f, 0.066f, 0.052f}, {{{0.f, -0.376f, -0.030f}}, 0.098f, 0.066f, 0.050f}, {{{0.f, -0.376f, -0.084f}}, 0.056f, 0.044f, 0.036f}, {{{0.f, -0.374f, -0.104f}}, 0.f, 0.f, 0.f}), v3(0.f, -1.f, 0.f), (Form){.rings = 15, .sides = 20});
    // What it drinks with: a stalk that ends in a pad.
    insect_bone(b, "tongue", "head", v3(0.f, -0.380f, -0.080f)); insect_on(b, "tongue", INSECT_LIMB);
    insect_limb(b, v3(0.f, -0.384f, -0.080f), v3(0.f, -0.402f, -0.148f), v3(0.f, -1.f, 0.f), (Girth[]){{0.05f, 0.022f, 0.022f}, {0.5f, 0.015f, 0.016f}, {0.95f, 0.014f, 0.015f}}, 3, 9, 0.f);
    insect_ball(b, v3(0.f, -0.404f, -0.158f), v3(0.030f, 0.030f, 0.013f), v3(0.f, 1.f, 0.f), 6, 10);
    insect_horned(b, v3(0.f, -0.42f, 0.05f), v3(0.f, -0.8f, 0.6f), 0.14f, 0.018f);
    BOTH(b) {
        insect_eye(b, "head", v3(0.078f, -0.372f, 0.024f), v3(0.056f, 0.086f, 0.068f), v3(-0.10f, 0.05f, 1.f), 26);
        insect_feeler(b, v3(0.014f, -0.436f, 0.034f), v3(0.020f, -0.458f, 0.012f), v3(0.030f, -0.478f, 0.020f), v3(0.052f, -0.510f, 0.040f), 0.0085f, 0.0014f, 4, FEELER_PLAIN);
        // The knobs behind its wings that keep it level.
        insect_on(b, "trunk", INSECT_JOINT); insect_hook(b, KEPT(V3s, v3(0.090f, -0.005f, 0.030f), v3(0.130f, 0.020f, 0.028f), v3(0.150f, 0.036f, 0.022f)), UPRIGHT, 0.0050f, 0.0040f, 1.f, 5); insect_ball(b, v3(0.156f, 0.040f, 0.020f), v3(0.012f, 0.015f, 0.011f), v3(1.f, 0.6f, 0.f), 5, 7);
    }
    insect_ungrown(b, was);
    LEGS(b, {.pair = 1, .hip = {{0.055f, -0.235f, -0.080f}}, .foot = {{0.245f, -0.440f}}, .high = 0.215f, .coxa = 0.052f, .n = 2, .long_ = {0.150f, 0.140f}, .bend = {0.f, 96.f}, .girth = {0.0170f, 0.0120f, 0.0090f}, .sole = 0.135f, .slope = 20.f, .look = LEG_SIX},
        {.pair = 2, .hip = {{0.062f, -0.145f, -0.090f}}, .foot = {{0.385f, -0.130f}}, .high = 0.215f, .coxa = 0.052f, .n = 2, .long_ = {0.170f, 0.165f}, .bend = {0.f, 96.f}, .girth = {0.0170f, 0.0120f, 0.0090f}, .sole = 0.150f, .slope = 19.f, .look = LEG_SIX},
        {.pair = 3, .hip = {{0.056f, -0.060f, -0.086f}}, .foot = {{0.335f, 0.245f}}, .high = 0.215f, .coxa = 0.055f, .n = 2, .long_ = {0.185f, 0.180f}, .bend = {0.f, 96.f}, .girth = {0.0175f, 0.0125f, 0.0090f}, .sole = 0.155f, .slope = 19.f, .look = LEG_SIX});
    if (r->wings > 0.) BOTH(b) {
        V3 at = v3(0.104f, -0.110f, 0.086f); was = insect_grown(b, at, r->wings); b->stuff = INSECT_WING;
        insect_wing(b, (Chord[]){{0.f, -0.012f, 0.030f}, {0.07f, -0.022f, 0.090f}, {0.20f, -0.034f, 0.158f}, {0.40f, -0.046f, 0.182f}, {0.58f, -0.034f, 0.156f}, {0.69f, 0.004f, 0.104f}, {0.725f, 0.034f, 0.068f}}, 7, (WingLay){.bone = "wing_1_*", .parent = "trunk", .at = at, .rest = quat_mul(insect_turned(0.f, 6.f, 60.f), insect_turned(-9.f, 0.f, 0.f)), .open = insect_turned(0.f, -8.f, -4.f), .beat = 66.f, .veins = 6.f, .hump = 0.02f, .thick = 0.0034f}, 14, 12);
        insect_ungrown(b, was);
    }
}

// ---------------------------------------------------------------- mantis
void insect_mantis(Bug *b) {
    Mem *m = b->m; const RInsect *r = b->r; begin(b, 0.270f); Grown was;
    insect_on(b, "trunk", INSECT_SHELL);
    insect_hull(b, RINGS({{{0.f, -0.115f, 0.026f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.085f, 0.014f}}, 0.030f, 0.026f, 0.032f}, {{{0.f, -0.015f, 0.f}}, 0.046f, 0.034f, 0.046f}, {{{0.f, 0.075f, -0.006f}}, 0.048f, 0.034f, 0.046f}, {{{0.f, 0.125f, -0.010f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 14, .sides = 16});
    // Its long neck stands up, with a crest and a collar where the arms are hung.
    insect_bone(b, "neck", "trunk", v3(0.f, -0.085f, 0.016f)); insect_on(b, "neck", INSECT_SHELL); V3 up = unit(v3(0.f, 0.52f, 0.85f));
    insect_hull(b, RINGS({{{0.f, -0.070f, 0.008f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.095f, 0.024f}}, 0.026f, 0.022f, 0.022f}, {{{0.f, -0.190f, 0.084f}}, 0.0215f, 0.020f, 0.017f}, {{{0.f, -0.275f, 0.142f}}, 0.028f, 0.022f, 0.022f}, {{{0.f, -0.325f, 0.176f}}, 0.046f, 0.027f, 0.031f}, {{{0.f, -0.365f, 0.200f}}, 0.031f, 0.022f, 0.026f}, {{{0.f, -0.392f, 0.215f}}, 0.f, 0.f, 0.f}), up, (Form){.rings = 20, .sides = 14, .square = 2.f});
    was = insect_grown(b, v3(0.f, 0.090f, -0.010f), r->abdomen);
    Rings back = RINGS({{{0.f, 0.070f, -0.010f}}, 0.f, 0.f, 0.f}, {{{0.f, 0.115f, -0.012f}}, 0.048f, 0.034f, 0.044f}, {{{0.f, 0.210f, -0.014f}}, 0.070f, 0.036f, 0.056f}, {{{0.f, 0.320f, -0.016f}}, 0.076f, 0.036f, 0.056f}, {{{0.f, 0.430f, -0.018f}}, 0.056f, 0.030f, 0.042f}, {{{0.f, 0.505f, -0.018f}}, 0.028f, 0.018f, 0.022f}, {{{0.f, 0.540f, -0.016f}}, 0.f, 0.f, 0.f}); Floats cuts = CUTS(0.f, 0.26f, 0.40f, 0.53f, 0.66f, 0.79f, 1.f);
    b->stuff = INSECT_UNDER; insect_plates(b, back, UPRIGHT, (Form){.rings = 38, .sides = 20}, "abdomen_%zu", "trunk", cuts, 0.035f); b->out->plates = 6;
    BOTH(b) { insect_on(b, "abdomen_6", INSECT_LIMB); insect_beads(b, KEPT(V3s, v3(0.018f, 0.515f, -0.008f), v3(0.036f, 0.550f, 0.000f), v3(0.052f, 0.590f, 0.010f)), UPRIGHT, 0.0070f, 0.0035f, 5, 6); }
    insect_ungrown(b, was);
    V3 neck = v3(0.f, -0.378f, 0.210f); insect_bone(b, "head", "neck", neck); was = insect_grown(b, neck, r->head);
    insect_on(b, "head", INSECT_SHELL);
    // Three-cornered, an eye at each upper corner.
    insect_hull(b, RINGS({{{0.f, -0.404f, 0.274f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.410f, 0.262f}}, 0.060f, 0.014f, 0.020f}, {{{0.f, -0.418f, 0.240f}}, 0.066f, 0.021f, 0.024f}, {{{0.f, -0.426f, 0.206f}}, 0.036f, 0.019f, 0.022f}, {{{0.f, -0.432f, 0.172f}}, 0.018f, 0.013f, 0.015f}, {{{0.f, -0.434f, 0.158f}}, 0.f, 0.f, 0.f}), v3(0.f, -1.f, -0.1f), (Form){.rings = 16, .sides = 18});
    insect_horned(b, v3(0.f, -0.41f, 0.26f), v3(0.f, -0.2f, 1.f), 0.10f, 0.012f);
    BOTH(b) {
        insect_eye(b, "head", v3(0.066f, -0.414f, 0.248f), v3(0.024f, 0.038f, 0.026f), v3(0.42f, 0.f, 1.f), 18);
        insect_jaw(b, v3(0.012f, -0.436f, 0.172f), v3(0.005f, -0.446f, 0.142f), 0.0075f, 0.22f, 2);
        insect_feeler(b, v3(0.010f, -0.432f, 0.258f), v3(0.018f, -0.448f, 0.275f), v3(0.075f, -0.580f, 0.330f), v3(0.150f, -0.740f, 0.300f), 0.0048f, 0.0012f, 14, FEELER_PLAIN);
    }
    FOR(float, x, -1.f, 0.f, 1.f) insect_eye(b, "head", v3(x * 0.009f, -0.432f, 0.262f + (x == 0.f ? -0.006f : 0.005f)), v3(0.0040f, 0.0040f, 0.0040f), v3(0.f, -1.f, 0.f), 6);
    insect_ungrown(b, was);
    BOTH(b) {
        // The arms it strikes with: held up folded, the hooked shin shut on the thigh.
        V3 a = v3(0.036f, -0.318f, 0.156f), e = v3(0.062f, -0.352f, 0.004f), h = v3(0.066f, -0.555f, 0.118f), t = v3(0.060f, -0.440f, 0.020f);
        insect_bone(b, "arm_1_*", "neck", a); was = insect_grown(b, a, r->claws);
        insect_bone(b, "arm_2_*", "arm_1_*", e); insect_bone(b, "hand_*", "arm_2_*", h); insect_bone(b, "finger_*", "hand_*", t);
        insect_on(b, "arm_1_*", INSECT_LIMB); insect_limb(b, a, e, v3(0.f, -1.f, 0.f), (Girth[]){{0.03f, 0.020f, 0.022f}, {0.25f, 0.019f, 0.023f}, {0.7f, 0.013f, 0.016f}, {0.97f, 0.013f, 0.015f}}, 4, 10, 0.f);
        V3 d = unit(sub(h, e)), n = unit(cross(v3(1.f, 0.f, 0.f), d));
        if (Z(n) > 0.f) n = neg(n);
        insect_on(b, "arm_2_*", INSECT_LIMB); insect_limb(b, e, h, neg(n), (Girth[]){{0.02f, 0.012f, 0.014f}, {0.14f, 0.015f, 0.024f}, {0.36f, 0.017f, 0.034f}, {0.62f, 0.014f, 0.027f}, {0.90f, 0.010f, 0.015f}, {0.98f, 0.010f, 0.013f}}, 6, 12, 0.03f);
        insect_on(b, "hand_*", INSECT_LIMB); insect_limb(b, h, t, neg(n), (Girth[]){{0.03f, 0.010f, 0.012f}, {0.4f, 0.0085f, 0.0105f}, {0.95f, 0.0070f, 0.0080f}}, 3, 9, 0.02f);
        b->stuff = INSECT_CLAW; V3 w = unit(sub(t, h)); insect_hook(b, KEPT(V3s, mad(t, w, -0.015f), mad(t, w, 0.018f), add(mad(t, w, 0.036f), mul(n, -0.012f))), n, 0.0072f, 0.f, 1.f, 6);
        if (b->fine > 0.4f) for (int i = 0; i < 9; i++) FOR(float, s, -1.f, 1.f) {
            float t_ = 0.20f + 0.075f * (float)i, l = (i % 3 == 1 ? 0.030f : 0.016f) * s_of(r->spikes);
            b->on = "arm_2_*"; if (l > 0.f) insect_spike(b, add(lerp(e, h, t_), add(mul(n, 0.024f * (1.f - 0.4f * t_)), v3(s * 0.008f, 0.f, 0.f))), unit(add(n, v3(s * 0.30f, 0.f, 0.f))), l, l * 0.12f, mul(d, -0.5f));
            b->on = "hand_*"; if (l > 0.f && i < 8) insect_spike(b, lerp(h, t, 0.14f + 0.10f * (float)i), unit(add(v3(s * 0.35f, 0.f, 0.f), mul(n, -1.f))), l * 0.75f, l * 0.10f, mul(w, 0.5f));
        }
        insect_on(b, "finger_*", INSECT_LIMB); insect_beads(b, KEPT(V3s, t, add(t, v3(0.012f, 0.006f, -0.045f)), add(t, v3(0.018f, -0.020f, -0.095f))), v3(0.f, -1.f, 0.f), 0.0055f, 0.0035f, 5, 6);
        insect_ungrown(b, was);
    }
    LEGS(b, {.pair = 2, .hip = {{0.034f, -0.025f, -0.030f}}, .foot = {{0.385f, -0.310f}}, .high = 0.270f, .coxa = 0.060f, .n = 2, .long_ = {0.270f, 0.255f}, .bend = {0.f, 84.f}, .girth = {0.0135f, 0.0095f, 0.0075f}, .sole = 0.115f, .slope = 15.f, .look = LEG_SIX},
        {.pair = 3, .hip = {{0.034f, 0.065f, -0.034f}}, .foot = {{0.400f, 0.385f}}, .high = 0.270f, .coxa = 0.060f, .n = 2, .long_ = {0.300f, 0.300f}, .bend = {0.f, 84.f}, .girth = {0.0140f, 0.0095f, 0.0075f}, .sole = 0.125f, .slope = 15.f, .look = LEG_SIX});
    if (r->wings > 0.) BOTH(b) {
        // Leaves of leather that lie flat over the back, and the thin ones under them.
        V3 at = v3(0.036f, 0.005f, 0.036f); was = insect_grown(b, at, r->wings); b->stuff = INSECT_CASE;
        insect_wing(b, (Chord[]){{0.f, -0.016f, 0.014f}, {0.08f, -0.034f, 0.034f}, {0.24f, -0.052f, 0.040f}, {0.42f, -0.052f, 0.040f}, {0.54f, -0.032f, 0.036f}, {0.59f, -0.004f, 0.026f}}, 6, (WingLay){.bone = "case_*", .parent = "trunk", .at = at, .rest = quat_mul(insect_turned(15.f, 3.4f, 90.f), insect_turned(0.f, 0.f, 0.f)), .open = quat_mul(insect_turned(0.f, -30.f, 8.f), insect_turned(-20.f, 0.f, 0.f)), .beat = 16.f, .veins = 7.f, .hump = 0.06f, .thick = 0.0052f, .casing = true}, 14, 12);
        insect_ungrown(b, was); at = v3(0.036f, 0.035f, 0.030f); was = insect_grown(b, at, r->wings); b->stuff = INSECT_WING;
        insect_wing(b, (Chord[]){{0.f, -0.012f, 0.012f}, {0.08f, -0.030f, 0.036f}, {0.22f, -0.044f, 0.046f}, {0.38f, -0.044f, 0.044f}, {0.49f, -0.026f, 0.036f}, {0.53f, -0.002f, 0.022f}}, 6, (WingLay){.bone = "wing_1_*", .parent = "trunk", .at = at, .rest = quat_mul(insect_turned(10.f, 3.0f, 90.f), insect_turned(0.f, 0.f, 0.f)), .open = insect_turned(0.f, -10.f, 4.f), .beat = 52.f, .late = 0.06f, .veins = 7.f, .hump = 0.02f, .thick = 0.0034f}, 12, 12);
        insect_ungrown(b, was);
    }
}

// ---------------------------------------------------------------- locust
static float saddle(const void *of, float u, float a) { (void)of; return 0.06f * wob(fabsf(a), 0.f, 0.10f) - 0.04f * (wob(u, 0.36f, 0.035f) + wob(u, 0.56f, 0.035f)) * withinf(2.f - fabsf(a), 0.f, 1.f) + 0.05f * wob(u, 1.f, 0.08f); }
void insect_locust(Bug *b) {
    Mem *m = b->m; const RInsect *r = b->r; begin(b, 0.165f); Grown was;
    insect_on(b, "trunk", INSECT_UNDER);
    insect_hull(b, RINGS({{{0.f, -0.350f, 0.f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.300f, 0.f}}, 0.066f, 0.066f, 0.076f}, {{{0.f, -0.180f, 0.f}}, 0.080f, 0.070f, 0.090f}, {{{0.f, -0.060f, 0.f}}, 0.078f, 0.066f, 0.084f}, {{{0.f, 0.010f, 0.f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 14, .sides = 18});
    b->stuff = INSECT_SHELL;
    insect_shield(b, RINGS({{{0.f, -0.352f, 0.004f}}, 0.071f, 0.078f, 0.075f}, {{{0.f, -0.290f, 0.004f}}, 0.079f, 0.087f, 0.085f}, {{{0.f, -0.200f, 0.004f}}, 0.086f, 0.095f, 0.090f}, {{{0.f, -0.110f, 0.006f}}, 0.090f, 0.100f, 0.088f}), UPRIGHT, (Form){.rings = 20, .sides = 28, .square = 2.3f, .bump = saddle}, v2(-126.f, 126.f), 0.009f);
    was = insect_grown(b, v3(0.f, -0.030f, 0.f), r->abdomen);
    Rings back = RINGS({{{0.f, -0.060f, 0.f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.015f, 0.f}}, 0.066f, 0.060f, 0.072f}, {{{0.f, 0.090f, -0.002f}}, 0.068f, 0.062f, 0.072f}, {{{0.f, 0.220f, -0.006f}}, 0.058f, 0.052f, 0.060f}, {{{0.f, 0.350f, -0.010f}}, 0.043f, 0.039f, 0.044f}, {{{0.f, 0.440f, -0.010f}}, 0.026f, 0.025f, 0.026f}, {{{0.f, 0.485f, -0.006f}}, 0.f, 0.f, 0.f}); Floats cuts = CUTS(0.f, 0.27f, 0.39f, 0.51f, 0.63f, 0.75f, 0.87f, 1.f);
    b->stuff = INSECT_UNDER; insect_plates(b, back, UPRIGHT, (Form){.rings = 44, .sides = 18}, "abdomen_%zu", "trunk", cuts, 0.040f); b->out->plates = 7;
    insect_ridged(b, back, UPRIGHT, 7, "abdomen_%zu", 0.05f, cuts);
    insect_ungrown(b, was);
    insect_bone(b, "head", "trunk", v3(0.f, -0.345f, 0.010f)); was = insect_grown(b, v3(0.f, -0.345f, 0.010f), r->head);
    insect_on(b, "head", INSECT_SHELL);
    // Its face slopes back under it.
    insect_hull(b, RINGS({{{0.f, -0.400f, 0.092f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.400f, 0.078f}}, 0.040f, 0.046f, 0.044f}, {{{0.f, -0.398f, 0.030f}}, 0.064f, 0.066f, 0.060f}, {{{0.f, -0.392f, -0.030f}}, 0.068f, 0.062f, 0.056f}, {{{0.f, -0.384f, -0.076f}}, 0.056f, 0.050f, 0.038f}, {{{0.f, -0.380f, -0.106f}}, 0.036f, 0.032f, 0.022f}, {{{0.f, -0.380f, -0.114f}}, 0.f, 0.f, 0.f}), v3(0.f, -1.f, 0.f), (Form){.rings = 20, .sides = 22, .square = 2.3f});
    insect_horned(b, v3(0.f, -0.43f, 0.06f), v3(0.f, -0.7f, 0.7f), 0.12f, 0.016f);
    BOTH(b) {
        insect_eye(b, "head", v3(0.050f, -0.410f, 0.050f), v3(0.022f, 0.034f, 0.026f), v3(0.f, 0.2f, 1.f), 16);
        insect_jaw(b, v3(0.030f, -0.408f, -0.086f), v3(0.007f, -0.414f, -0.126f), 0.0135f, 0.26f, 2);
        insect_feeler(b, v3(0.018f, -0.452f, 0.046f), v3(0.026f, -0.476f, 0.064f), v3(0.070f, -0.580f, 0.130f), v3(0.130f, -0.700f, 0.170f), 0.0072f, 0.0030f, 14, FEELER_PLAIN);
        insect_on(b, "head", INSECT_LIMB); insect_beads(b, KEPT(V3s, v3(0.030f, -0.392f, -0.096f), v3(0.042f, -0.410f, -0.124f), v3(0.034f, -0.408f, -0.150f)), UPRIGHT, 0.0062f, 0.0052f, 3, 6);
    }
    insect_ungrown(b, was);
    LEGS(b, {.pair = 1, .hip = {{0.050f, -0.270f, -0.056f}}, .foot = {{0.215f, -0.420f}}, .high = 0.165f, .coxa = 0.040f, .n = 2, .long_ = {0.130f, 0.125f}, .bend = {0.f, 88.f}, .girth = {0.0135f, 0.0100f, 0.0085f}, .sole = 0.075f, .slope = 16.f, .look = LEG_SIX},
        {.pair = 2, .hip = {{0.054f, -0.165f, -0.060f}}, .foot = {{0.270f, -0.110f}}, .high = 0.165f, .coxa = 0.040f, .n = 2, .long_ = {0.135f, 0.135f}, .bend = {0.f, 88.f}, .girth = {0.0135f, 0.0100f, 0.0085f}, .sole = 0.080f, .slope = 16.f, .look = LEG_SIX},
        {.pair = 3, .hip = {{0.064f, -0.060f, -0.040f}}, .foot = {{0.205f, 0.270f}}, .high = 0.165f, .coxa = 0.030f, .n = 2, .long_ = {0.430f, 0.400f}, .bend = {0.f, 100.f}, .girth = {0.0210f, 0.0110f, 0.0090f}, .sole = 0.100f, .slope = 14.f, .look = LEG_HOPPER});
    if (r->wings > 0.) BOTH(b) {
        V3 at = v3(0.048f, -0.110f, 0.066f); was = insect_grown(b, at, r->wings); b->stuff = INSECT_CASE;
        insect_wing(b, (Chord[]){{0.f, -0.026f, 0.018f}, {0.08f, -0.048f, 0.038f}, {0.26f, -0.052f, 0.042f}, {0.48f, -0.044f, 0.044f}, {0.62f, -0.028f, 0.038f}, {0.675f, -0.004f, 0.022f}}, 6, (WingLay){.bone = "case_*", .parent = "trunk", .at = at, .rest = quat_mul(insect_turned(-1.5f, 0.f, 91.5f), insect_turned(58.f, 0.f, 0.f)), .open = quat_mul(insect_turned(0.f, -24.f, 6.f), insect_turned(-14.f, 0.f, 0.f)), .beat = 30.f, .veins = 8.f, .hump = 0.10f, .thick = 0.0048f, .casing = true}, 16, 12);
        insect_ungrown(b, was); at = v3(0.034f, -0.075f, 0.062f); was = insect_grown(b, at, r->wings); b->stuff = INSECT_WING;
        insect_wing(b, (Chord[]){{0.f, -0.018f, 0.014f}, {0.08f, -0.036f, 0.028f}, {0.26f, -0.040f, 0.032f}, {0.44f, -0.034f, 0.034f}, {0.56f, -0.018f, 0.028f}, {0.60f, 0.000f, 0.016f}}, 6, (WingLay){.bone = "wing_1_*", .parent = "trunk", .at = at, .rest = quat_mul(insect_turned(-1.5f, 0.f, 91.f), insect_turned(56.f, 0.f, 0.f)), .open = insect_turned(0.f, -10.f, 4.f), .beat = 56.f, .late = 0.06f, .veins = 8.f, .hump = 0.05f, .thick = 0.0034f}, 14, 12);
        insect_ungrown(b, was);
    }
}
