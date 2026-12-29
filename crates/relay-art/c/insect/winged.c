// Those that are mostly wings: butterfly, moth, dragonfly (kit.h).
#include "insect/parts.h"

static void begin(Bug *b, float high) { b->out->high = high; insect_bone(b, "root", NULL, v3(0.f, 0.f, -high)); insect_bone(b, "trunk", "root", v3(0.f, 0.f, 0.f)); }
#define LEGS(b, ...) do { const LegPlan legs_[] = {__VA_ARGS__}; BOTH(b) for (size_t i_ = 0; i_ < sizeof legs_ / sizeof *legs_; i_++) insect_leg(b, legs_[i_], "trunk"); } while (0)
/// An eye in the pattern of the wing that is at hand: how far along it and back, and how large.
static void eyed(Bug *b, V3 at, Quat rest, float x, float y, float r) {
    Mem *m = b->m; V3 p = insect_put(b, add(at, quat_turn(rest, v3(x, y, 0.f))));
    PUSH(m, b->out->spots, p); PUSH(m, b->out->spot_r, r * b->size);
}

void insect_scaled(Bug *b, bool moth) {
    Mem *m = b->m; const RInsect *r = b->r; begin(b, moth ? 0.185f : 0.215f); Grown was; float s = moth ? 1.f : 0.62f, high = b->out->high; InsectStuff skin = r->hair > 0.4 ? INSECT_FUZZ : INSECT_SHELL;
    insect_on(b, "trunk", skin);
    insect_hull(b, RINGS({{{0.f, -0.310f, 0.f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.270f, 0.004f}}, 0.078f * s, 0.072f * s, 0.068f * s}, {{{0.f, -0.180f, 0.010f}}, 0.112f * s, 0.106f * s, 0.096f * s}, {{{0.f, -0.080f, 0.004f}}, 0.104f * s, 0.094f * s, 0.090f * s}, {{{0.f, -0.010f, -0.004f}}, 0.070f * s, 0.062f * s, 0.064f * s}, {{{0.f, 0.030f, -0.006f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 18, .sides = 20});
    was = insect_grown(b, v3(0.f, -0.010f, -0.004f), r->abdomen); float w = moth ? 1.f : 0.54f;
    Rings back = RINGS({{{0.f, -0.040f, -0.004f}}, 0.f, 0.f, 0.f}, {{{0.f, 0.010f, -0.004f}}, 0.078f * w, 0.074f * w, 0.074f * w}, {{{0.f, 0.110f, -0.008f}}, 0.090f * w, 0.082f * w, 0.082f * w}, {{{0.f, 0.250f, -0.018f}}, 0.080f * w, 0.072f * w, 0.072f * w}, {{{0.f, 0.390f, -0.030f}}, 0.052f * w, 0.048f * w, 0.048f * w}, {{{0.f, 0.480f, -0.038f}}, 0.f, 0.f, 0.f}); Floats cuts = CUTS(0.f, 0.30f, 0.44f, 0.58f, 0.72f, 0.86f, 1.f);
    insect_on(b, "trunk", skin); insect_plates(b, back, UPRIGHT, (Form){.rings = 36, .sides = 18}, "abdomen_%zu", "trunk", cuts, 0.045f); b->out->plates = 6;
    insect_ungrown(b, was);
    V3 neck = v3(0.f, -0.292f, 0.004f); insect_bone(b, "head", "trunk", neck); was = insect_grown(b, neck, r->head);
    insect_on(b, "head", skin); insect_ball(b, v3(0.f, -0.338f, 0.004f), v3(0.052f * (moth ? 1.f : 0.86f), 0.046f, 0.050f), v3(0.f, 1.f, 0.f), 9, 14);
    BOTH(b) {
        float e = moth ? 1.f : 0.92f; insect_eye(b, "head", v3(0.040f * e, -0.348f, 0.008f), v3(0.024f, 0.030f, 0.030f), v3(0.f, 0.2f, 1.f), 16);
        // Lips that stand up before its face.
        insect_on(b, "head", skin); insect_hook(b, KEPT(V3s, v3(0.014f, -0.372f, -0.024f), v3(0.018f, -0.396f, -0.010f), v3(0.018f, -0.412f, 0.020f)), v3(0.f, -1.f, 0.f), 0.0095f, 0.004f, 1.f, 6);
        if (moth) insect_feeler(b, v3(0.022f, -0.370f, 0.034f), v3(0.036f, -0.392f, 0.048f), v3(0.120f, -0.480f, 0.080f), v3(0.225f, -0.540f, 0.080f), 0.0052f, 0.0022f, 12, FEELER_FEATHER);
        else insect_feeler(b, v3(0.014f, -0.370f, 0.032f), v3(0.022f, -0.392f, 0.056f), v3(0.095f, -0.530f, 0.150f), v3(0.170f, -0.690f, 0.205f), 0.0042f, 0.0034f, 16, FEELER_CLUB);
    }
    if (!moth) {
        // The tongue, rolled up as a watch spring.
        V3s coil = {0}; insect_on(b, "head", INSECT_CLAW); PUSH(m, coil, v3(0.f, -0.366f, -0.018f));
        for (int i = 0; i <= 22; i++) { float t = (float)i / 22.f, a = t * FTAU * 1.9f, d = 0.024f * (1.f - 0.80f * t); PUSH(m, coil, v3(0.f, -0.392f - sinf(a) * d, -0.044f + cosf(a) * d)); }
        PUSH(m, coil, LAST(coil)); coil.n--;
        insect_hook(b, coil, v3(1.f, 0.f, 0.f), 0.0048f, 0.0022f, 1.f, 5);
    }
    insect_ungrown(b, was);
    float t = moth ? 0.0140f : 0.0088f, k = moth ? 1.f : 1.08f; int first = 1;
    LEGS(b, {.pair = first, .hip = {{0.040f * s, -0.215f, -0.060f * s}}, .foot = {{0.170f, -0.350f}}, .high = high, .coxa = 0.045f, .n = 2, .long_ = {0.110f * k, 0.105f * k}, .bend = {0.f, 80.f}, .girth = {t, t * 0.80f, t * 0.62f}, .sole = 0.090f, .slope = 24.f, .look = LEG_SIX},
        {.pair = 2, .hip = {{0.044f * s, -0.150f, -0.066f * s}}, .foot = {{0.245f, -0.130f}}, .high = high, .coxa = 0.045f, .n = 2, .long_ = {0.120f * k, 0.120f * k}, .bend = {0.f, 80.f}, .girth = {t, t * 0.80f, t * 0.62f}, .sole = 0.100f, .slope = 24.f, .look = LEG_SIX},
        {.pair = 3, .hip = {{0.042f * s, -0.090f, -0.064f * s}}, .foot = {{0.215f, 0.120f}}, .high = high, .coxa = 0.045f, .n = 2, .long_ = {0.135f * k, 0.145f * k}, .bend = {0.f, 80.f}, .girth = {t, t * 0.80f, t * 0.62f}, .sole = 0.110f, .slope = 24.f, .look = LEG_SIX});
    if (r->wings <= 0.) return;
    BOTH(b) {
        // A moth lays them back as a roof, a butterfly holds them up.
        Quat one = moth ? quat_mul(insect_turned(0.f, 15.f, 0.f), insect_turned(0.f, 0.f, 47.f)) : quat_mul(insect_turned(0.f, -58.f, 0.f), insect_turned(0.f, 0.f, 6.f)), two = moth ? quat_mul(insect_turned(0.f, 11.f, 0.f), insect_turned(0.f, 0.f, 42.f)) : quat_mul(insect_turned(0.f, -54.f, 0.f), insect_turned(0.f, 0.f, 4.f));
        V3 at = v3(0.062f * s, -0.190f, 0.074f * s); was = insect_grown(b, at, r->wings); insect_on(b, "trunk", INSECT_WING); b->ring = 0.f;
        static const Chord FORE[2][8] = {{{0.f, -0.020f, 0.030f}, {0.12f, -0.060f, 0.115f}, {0.32f, -0.150f, 0.215f}, {0.52f, -0.235f, 0.225f}, {0.70f, -0.290f, 0.205f}, {0.84f, -0.290f, 0.160f}, {0.93f, -0.250f, 0.060f}, {0.965f, -0.180f, -0.070f}},
            {{0.f, -0.018f, 0.030f}, {0.12f, -0.048f, 0.125f}, {0.30f, -0.095f, 0.225f}, {0.50f, -0.130f, 0.265f}, {0.68f, -0.135f, 0.275f}, {0.82f, -0.100f, 0.245f}, {0.90f, -0.040f, 0.180f}, {0.925f, 0.020f, 0.110f}}};
        static const Chord HIND[2][8] = {{{0.f, -0.030f, 0.040f}, {0.10f, -0.070f, 0.190f}, {0.24f, -0.080f, 0.350f}, {0.38f, -0.060f, 0.430f}, {0.52f, -0.020f, 0.430f}, {0.63f, 0.040f, 0.380f}, {0.71f, 0.120f, 0.310f}, {0.735f, 0.180f, 0.250f}},
            {{0.f, -0.030f, 0.040f}, {0.10f, -0.060f, 0.170f}, {0.22f, -0.070f, 0.260f}, {0.36f, -0.050f, 0.310f}, {0.50f, -0.010f, 0.310f}, {0.60f, 0.040f, 0.275f}, {0.66f, 0.090f, 0.225f}, {0.68f, 0.130f, 0.180f}}};
        insect_wing(b, FORE[moth], 8, (WingLay){.bone = "wing_1_*", .parent = "trunk", .at = at, .rest = one, .open = insect_turned(0.f, -6.f, -4.f), .beat = 62.f, .veins = 9.f, .hump = 0.025f, .thick = 0.0036f}, 18, 18);
        eyed(b, at, one, moth ? 0.56f : 0.76f, moth ? 0.070f : -0.110f, moth ? 0.075f : 0.050f);
        insect_ungrown(b, was);
        at = v3(0.056f * s, -0.120f, 0.056f * s); was = insect_grown(b, at, r->wings); b->stuff = INSECT_WING; b->ring = 1.f;
        insect_wing(b, HIND[moth], 8, (WingLay){.bone = "wing_2_*", .parent = "trunk", .at = at, .rest = two, .open = insect_turned(0.f, -3.f, 2.f), .beat = 56.f, .late = 0.06f, .veins = 8.f, .hump = 0.025f, .thick = 0.0036f}, 16, 18);
        eyed(b, at, two, moth ? 0.40f : 0.52f, moth ? 0.130f : 0.250f, moth ? 0.080f : 0.062f);
        insect_ungrown(b, was); b->ring = 0.f;
    }
}

static float ridged(const void *of, float u, float a) { (void)of; (void)u; return 0.05f * wob(fabsf(a), 0.f, 0.22f); }
void insect_dragonfly(Bug *b) {
    Mem *m = b->m; const RInsect *r = b->r; begin(b, 0.170f); Grown was;
    insect_on(b, "trunk", INSECT_SHELL);
    insect_hull(b, RINGS({{{0.f, -0.345f, -0.004f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.320f, 0.000f}}, 0.036f, 0.034f, 0.036f}, {{{0.f, -0.250f, 0.018f}}, 0.066f, 0.066f, 0.076f}, {{{0.f, -0.160f, 0.026f}}, 0.070f, 0.068f, 0.080f}, {{{0.f, -0.090f, 0.014f}}, 0.046f, 0.040f, 0.050f}, {{{0.f, -0.055f, 0.006f}}, 0.f, 0.f, 0.f}), UPRIGHT, (Form){.rings = 18, .sides = 20, .bump = ridged});
    was = insect_grown(b, v3(0.f, -0.080f, 0.008f), r->abdomen);
    Rings back = RINGS({{{0.f, -0.100f, 0.008f}}, 0.f, 0.f, 0.f}, {{{0.f, -0.070f, 0.008f}}, 0.038f, 0.034f, 0.036f}, {{{0.f, 0.000f, 0.008f}}, 0.034f, 0.031f, 0.032f}, {{{0.f, 0.090f, 0.010f}}, 0.0235f, 0.022f, 0.022f}, {{{0.f, 0.200f, 0.012f}}, 0.0235f, 0.021f, 0.021f}, {{{0.f, 0.330f, 0.012f}}, 0.027f, 0.022f, 0.022f}, {{{0.f, 0.450f, 0.010f}}, 0.026f, 0.021f, 0.021f}, {{{0.f, 0.545f, 0.006f}}, 0.f, 0.f, 0.f}); Floats cuts = CUTS(0.f, 0.22f, 0.32f, 0.42f, 0.52f, 0.62f, 0.72f, 0.82f, 0.91f, 1.f);
    insect_on(b, "trunk", INSECT_SHELL); insect_plates(b, back, UPRIGHT, (Form){.rings = 54, .sides = 16, .bump = ridged}, "abdomen_%zu", "trunk", cuts, 0.055f); b->out->plates = 9;
    BOTH(b) { insect_on(b, "abdomen_9", INSECT_CLAW); insect_hook(b, KEPT(V3s, v3(0.010f, 0.525f, 0.008f), v3(0.018f, 0.555f, 0.012f), v3(0.012f, 0.590f, 0.008f)), UPRIGHT, 0.0062f, 0.002f, 1.6f, 6); }
    insect_ungrown(b, was);
    V3 neck = v3(0.f, -0.335f, 0.000f); insect_bone(b, "head", "trunk", neck); was = insect_grown(b, neck, r->head);
    insect_on(b, "head", INSECT_SHELL); insect_ball(b, v3(0.f, -0.382f, -0.012f), v3(0.060f, 0.040f, 0.052f), v3(0.f, 1.f, 0.f), 10, 16);
    insect_ball(b, v3(0.f, -0.418f, -0.018f), v3(0.030f, 0.018f, 0.024f), v3(0.f, 1.f, 0.f), 7, 10);
    insect_horned(b, v3(0.f, -0.41f, 0.03f), v3(0.f, -0.8f, 0.6f), 0.10f, 0.012f);
    BOTH(b) {
        // Two eyes that meet on top and are most of its head.
        insect_eye(b, "head", v3(0.040f, -0.376f, 0.016f), v3(0.045f, 0.050f, 0.048f), v3(0.40f, 0.f, 1.f), 28);
        insect_jaw(b, v3(0.022f, -0.412f, -0.044f), v3(0.002f, -0.428f, -0.066f), 0.0085f, 0.24f, 2);
        insect_feeler(b, v3(0.012f, -0.428f, 0.012f), v3(0.016f, -0.440f, 0.020f), v3(0.026f, -0.462f, 0.034f), v3(0.038f, -0.482f, 0.044f), 0.0030f, 0.0008f, 4, FEELER_PLAIN);
    }
    insect_ungrown(b, was);
    LEGS(b, {.pair = 1, .hip = {{0.030f, -0.285f, -0.040f}}, .foot = {{0.135f, -0.440f}}, .high = 0.170f, .coxa = 0.030f, .n = 2, .long_ = {0.095f, 0.085f}, .bend = {0.f, 78.f}, .girth = {0.0095f, 0.0070f, 0.0055f}, .sole = 0.050f, .slope = 26.f, .look = LEG_SIX},
        {.pair = 2, .hip = {{0.034f, -0.245f, -0.050f}}, .foot = {{0.200f, -0.300f}}, .high = 0.170f, .coxa = 0.030f, .n = 2, .long_ = {0.115f, 0.100f}, .bend = {0.f, 78.f}, .girth = {0.0095f, 0.0070f, 0.0055f}, .sole = 0.055f, .slope = 26.f, .look = LEG_SIX},
        {.pair = 3, .hip = {{0.034f, -0.205f, -0.054f}}, .foot = {{0.205f, -0.050f}}, .high = 0.170f, .coxa = 0.030f, .n = 2, .long_ = {0.135f, 0.125f}, .bend = {0.f, 78.f}, .girth = {0.0095f, 0.0070f, 0.0055f}, .sole = 0.060f, .slope = 26.f, .look = LEG_SIX});
    if (r->wings > 0.) BOTH(b) {
        V3 at = v3(0.036f, -0.205f, 0.088f); was = insect_grown(b, at, r->wings); insect_on(b, "trunk", INSECT_WING); b->ring = 0.f; Quat rest = quat_mul(insect_turned(0.f, -3.f, 0.f), insect_turned(0.f, 0.f, 3.f));
        insect_wing(b, (Chord[]){{0.f, -0.010f, 0.012f}, {0.08f, -0.022f, 0.036f}, {0.22f, -0.034f, 0.076f}, {0.38f, -0.034f, 0.092f}, {0.54f, -0.030f, 0.088f}, {0.64f, -0.016f, 0.070f}, {0.69f, 0.004f, 0.050f}, {0.70f, 0.014f, 0.040f}}, 8, (WingLay){.bone = "wing_1_*", .parent = "trunk", .at = at, .rest = rest, .open = rest, .beat = 40.f, .veins = 7.f, .hump = 0.02f, .thick = 0.0030f}, 18, 14);
        insect_ungrown(b, was); at = v3(0.038f, -0.140f, 0.080f); was = insect_grown(b, at, r->wings); b->stuff = INSECT_WING; b->ring = 1.f; rest = quat_mul(insect_turned(0.f, 1.f, 0.f), insect_turned(0.f, 0.f, 9.f));
        // The hind pair is broader at its root, and beats against the first.
        insect_wing(b, (Chord[]){{0.f, -0.010f, 0.016f}, {0.07f, -0.022f, 0.100f}, {0.18f, -0.032f, 0.136f}, {0.34f, -0.034f, 0.126f}, {0.50f, -0.030f, 0.104f}, {0.60f, -0.014f, 0.078f}, {0.65f, 0.006f, 0.054f}, {0.66f, 0.016f, 0.042f}}, 8, (WingLay){.bone = "wing_2_*", .parent = "trunk", .at = at, .rest = rest, .open = rest, .beat = 40.f, .late = 0.32f, .veins = 7.f, .hump = 0.02f, .thick = 0.0030f}, 18, 14);
        insect_ungrown(b, was); b->ring = 0.f;
    }
}
