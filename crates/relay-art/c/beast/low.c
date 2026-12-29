// Those that go low, and one that goes on its knuckles: crocodile, turtle, frog, ape. As in kinds.c: each with its own bones and flesh, in heights
// at the withers (of a turtle, at the top of its shell): ahead of the middle between its feet, up from the floor, out from the middle; a head in
// shares of its length.
#include "beast/beast.h"

#define ROWS(T, name) {name, sizeof name / sizeof *name}

// ------------------------------------------------------------------ crocodile
// Eight heights long and as broad as it is high, its legs set out to the sides, a tail that is a paddle.
static const BackAt CROC_BACK[7] = {
    {"pelvis", {{-0.95f, 0.72f}}}, {"spine_01", {{-0.55f, 0.75f}}}, {"spine_02", {{-0.05f, 0.76f}}}, {"spine_03", {{0.45f, 0.75f}}}, {"neck_01", {{0.92f, 0.72f}}},
    {"neck_02", {{1.20f, 0.71f}}}, {"head", {{1.46f, 0.72f}}},
};
static const V3 CROC_TAIL[9] = {
    {{-1.45f, 0.640f, 0.290f}}, {{-1.90f, 0.590f, 0.262f}}, {{-2.35f, 0.510f, 0.232f}}, {{-2.80f, 0.420f, 0.200f}}, {{-3.25f, 0.330f, 0.170f}}, {{-3.70f, 0.255f, 0.140f}},
    {{-4.12f, 0.195f, 0.110f}}, {{-4.50f, 0.150f, 0.076f}}, {{-4.82f, 0.125f, 0.030f}},
};
static const Row6 CROC_TRUNK[12] = {
    {{-1.60f, 0.630f, 0.18f, 0.18f, 0.20f, 2.f}}, {{-1.45f, 0.640f, 0.265f, 0.280f, 0.290f, 2.2f}}, {{-1.20f, 0.650f, 0.300f, 0.330f, 0.390f, 2.3f}},
    {{-0.90f, 0.655f, 0.325f, 0.360f, 0.480f, 2.4f}}, {{-0.50f, 0.655f, 0.340f, 0.385f, 0.560f, 2.4f}}, {{-0.05f, 0.655f, 0.345f, 0.395f, 0.585f, 2.4f}},
    {{0.35f, 0.655f, 0.340f, 0.380f, 0.530f, 2.4f}}, {{0.70f, 0.660f, 0.320f, 0.345f, 0.440f, 2.3f}}, {{0.95f, 0.665f, 0.290f, 0.310f, 0.365f, 2.2f}},
    {{1.15f, 0.670f, 0.250f, 0.265f, 0.310f, 2.2f}}, {{1.28f, 0.675f, 0.170f, 0.185f, 0.210f, 2.f}}, {{1.34f, 0.680f, 0.08f, 0.09f, 0.10f, 2.f}},
};
static const Row4 CROC_NECK[4] = {{{0.f, 0.250f, 0.300f, 0.355f}}, {{0.4f, 0.215f, 0.265f, 0.320f}}, {{0.75f, 0.190f, 0.235f, 0.300f}}, {{1.0f, 0.165f, 0.205f, 0.265f}}};
static const Row5 CROC_FORE[8] = {
    {{0.f, 0.135f, 0.120f, 0.150f, 0.170f}}, {{0.5f, 0.125f, 0.110f, 0.135f, 0.150f}}, {{1.f, 0.105f, 0.092f, 0.110f, 0.115f}}, {{1.4f, 0.095f, 0.082f, 0.095f, 0.095f}},
    {{1.8f, 0.076f, 0.070f, 0.074f, 0.074f}}, {{2.f, 0.074f, 0.068f, 0.070f, 0.070f}}, {{2.5f, 0.084f, 0.076f, 0.062f, 0.064f}}, {{3.f, 0.098f, 0.090f, 0.048f, 0.058f}},
};
static const Row5 CROC_HIND[8] = {
    {{0.f, 0.170f, 0.150f, 0.220f, 0.250f}}, {{0.5f, 0.165f, 0.140f, 0.190f, 0.220f}}, {{1.f, 0.130f, 0.110f, 0.135f, 0.150f}}, {{1.4f, 0.115f, 0.098f, 0.110f, 0.130f}},
    {{1.8f, 0.088f, 0.078f, 0.084f, 0.092f}}, {{2.f, 0.084f, 0.076f, 0.078f, 0.084f}}, {{2.5f, 0.092f, 0.084f, 0.066f, 0.070f}}, {{3.f, 0.108f, 0.100f, 0.050f, 0.062f}},
};
static const Row5 CROC_RINGS[11] = {
    {{0.f, 0.125f, -0.140f, 0.190f, 2.4f}}, {{0.10f, 0.148f, -0.178f, 0.242f, 2.6f}}, {{0.22f, 0.146f, -0.190f, 0.252f, 2.7f}}, {{0.33f, 0.118f, -0.176f, 0.216f, 2.7f}},
    {{0.44f, 0.086f, -0.150f, 0.166f, 2.6f}}, {{0.56f, 0.070f, -0.130f, 0.140f, 2.6f}}, {{0.68f, 0.064f, -0.120f, 0.130f, 2.6f}}, {{0.79f, 0.060f, -0.110f, 0.114f, 2.6f}},
    {{0.89f, 0.070f, -0.104f, 0.122f, 2.5f}}, {{0.96f, 0.062f, -0.088f, 0.104f, 2.3f}}, {{1.0f, 0.034f, -0.058f, 0.068f, 2.f}},
};
/// It smiles: up behind, and in and out along the jaw as the teeth stand.
static const Row2 CROC_LIPS[9] = {{{0.13f, -0.020f}}, {{0.21f, -0.048f}}, {{0.31f, -0.058f}}, {{0.43f, -0.036f}}, {{0.56f, -0.050f}}, {{0.68f, -0.030f}}, {{0.79f, -0.044f}}, {{0.90f, -0.026f}}, {{0.99f, -0.022f}}};
static const Row7 CROC_LUMPS[8] = {
    // The hood over the eye, the table of the skull and its corners, the ridge before the eye, the nose's knob, the jaw's muscle, two teeth's bulges.
    {{0.285f, 0.150f, 0.100f, 0.075f, 0.060f, 0.055f, 0.040f}}, {{0.10f, 0.140f, 0.140f, 0.10f, 0.05f, 0.07f, 0.022f}}, {{0.20f, 0.165f, 0.f, 0.09f, 0.05f, 0.055f, -0.014f}},
    {{0.40f, 0.095f, 0.060f, 0.10f, 0.03f, 0.035f, 0.014f}}, {{0.925f, 0.066f, 0.f, 0.060f, 0.035f, 0.070f, 0.024f}}, {{0.12f, -0.100f, 0.220f, 0.13f, 0.08f, 0.07f, 0.024f}},
    {{0.62f, -0.020f, 0.135f, 0.05f, 0.04f, 0.04f, 0.012f}}, {{0.89f, -0.010f, 0.115f, 0.05f, 0.04f, 0.04f, 0.012f}},
};
static const Row2 NO_EAR[2] = {{{0.f, 1.f}}, {{1.f, 1.f}}};
const BeastKind beast_CROCODILE = {.name = "crocodile", .height = 0.45, .foot = {FOOT_PAW, 0.098f, 0.0330f, 0.070f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, CROC_BACK),
    .fore = {{{0.70f, 0.800f, 0.260f}}, {{0.760f, 0.610f, 0.410f}}, {{0.570f, 0.420f, 0.700f}}, {{0.760f, 0.165f, 0.730f}}, {{0.850f, 0.080f, 0.755f}}, {{1.060f, 0.034f, 0.815f}}},
    .hind = {{{-1.000f, 0.640f, 0.360f}}, {{-0.700f, 0.500f, 0.730f}}, {{-1.040f, 0.205f, 0.740f}}, {{-0.880f, 0.082f, 0.785f}}, {{-0.610f, 0.034f, 0.870f}}},
    .tail = ROWS(V3, CROC_TAIL), .trunk = ROWS(Row6, CROC_TRUNK), .neck = ROWS(Row4, CROC_NECK), .fore_r = ROWS(Row5, CROC_FORE), .hind_r = ROWS(Row5, CROC_HIND),
    .has_crest = true, .crest = {38, 0.110f, 0.44f, 0.985f}, .mane = 0.f, .brush = 0.f, .bushy = 0.f, .shows = 0.f, .gait = "crawl", .melt = 0.16f, .cover = HIDE_PLATED, .tail_flat = 0.62f,
    .skull = {.long_ = 1.120f, .down = 4.f, .rings = ROWS(Row5, CROC_RINGS), .eye = {{0.285f, 0.128f, 0.40f}}, .ball = 0.0320f, .looks = {{58.f, 26.f, 6.f}}, .lids = {{0.94f, 0.58f, 0.44f}},
        .ear = {{0.05f, 0.05f, 0.10f}}, .ear_size = {0.f, 0.f}, .ear_way = {{0.f, 0.f, 0.f}}, .ear_shape = ROWS(Row2, NO_EAR), .nose = {0.945f, 0.062f, 0.046f, 0.022f}, .nostril = {0.940f, 0.090f, 0.026f, 0.0110f},
        .lips = ROWS(Row2, CROC_LIPS), .hinge = {0.055f, -0.030f}, .lumps = ROWS(Row7, CROC_LUMPS), .fang = 0.058f, .whisk = 0.f, .coat = {0}}};

// ------------------------------------------------------------------ turtle
// What shows of it is a head on a wrinkled neck, four short pillars and a tail: the rest is in its shell.
static const BackAt TURTLE_BACK[8] = {
    {"pelvis", {{-0.48f, 0.50f}}}, {"spine_01", {{-0.28f, 0.54f}}}, {"spine_02", {{0.00f, 0.56f}}}, {"spine_03", {{0.28f, 0.54f}}}, {"neck_01", {{0.58f, 0.47f}}},
    {"neck_02", {{0.80f, 0.475f}}}, {"neck_03", {{0.965f, 0.555f}}}, {"head", {{1.055f, 0.665f}}},
};
static const V3 TURTLE_TAIL[4] = {{{-0.66f, 0.400f, 0.085f}}, {{-0.80f, 0.330f, 0.060f}}, {{-0.92f, 0.265f, 0.038f}}, {{-1.01f, 0.215f, 0.014f}}};
static const Row6 TURTLE_TRUNK[9] = {
    {{-0.76f, 0.430f, 0.05f, 0.05f, 0.10f, 2.f}}, {{-0.68f, 0.440f, 0.120f, 0.110f, 0.280f, 2.2f}}, {{-0.50f, 0.460f, 0.230f, 0.150f, 0.420f, 2.3f}},
    {{-0.25f, 0.470f, 0.310f, 0.170f, 0.490f, 2.3f}}, {{0.02f, 0.470f, 0.335f, 0.170f, 0.500f, 2.3f}}, {{0.28f, 0.470f, 0.300f, 0.170f, 0.480f, 2.3f}},
    {{0.50f, 0.460f, 0.220f, 0.150f, 0.400f, 2.2f}}, {{0.67f, 0.450f, 0.130f, 0.120f, 0.260f, 2.f}}, {{0.75f, 0.450f, 0.05f, 0.05f, 0.10f, 2.f}},
};
static const Row4 TURTLE_NECK[4] = {{{0.f, 0.150f, 0.160f, 0.175f}}, {{0.35f, 0.122f, 0.135f, 0.132f}}, {{0.7f, 0.108f, 0.122f, 0.114f}}, {{1.0f, 0.090f, 0.105f, 0.100f}}};
static const Row5 TURTLE_FORE[7] = {
    {{0.f, 0.130f, 0.120f, 0.140f, 0.140f}}, {{0.5f, 0.128f, 0.115f, 0.135f, 0.135f}}, {{1.f, 0.115f, 0.100f, 0.120f, 0.120f}}, {{1.5f, 0.104f, 0.094f, 0.108f, 0.104f}},
    {{2.f, 0.096f, 0.090f, 0.098f, 0.096f}}, {{2.5f, 0.096f, 0.092f, 0.098f, 0.096f}}, {{3.f, 0.100f, 0.096f, 0.102f, 0.100f}},
};
static const Row5 TURTLE_HIND[7] = {
    {{0.f, 0.130f, 0.120f, 0.150f, 0.150f}}, {{0.5f, 0.130f, 0.115f, 0.145f, 0.145f}}, {{1.f, 0.118f, 0.102f, 0.122f, 0.130f}}, {{1.5f, 0.104f, 0.094f, 0.108f, 0.110f}},
    {{2.f, 0.094f, 0.088f, 0.098f, 0.098f}}, {{2.5f, 0.094f, 0.090f, 0.098f, 0.096f}}, {{3.f, 0.098f, 0.094f, 0.100f, 0.098f}},
};
static const Row5 TURTLE_RINGS[9] = {
    {{0.f, 0.230f, -0.240f, 0.250f, 2.f}}, {{0.14f, 0.290f, -0.290f, 0.310f, 2.1f}}, {{0.30f, 0.310f, -0.300f, 0.320f, 2.2f}}, {{0.46f, 0.292f, -0.285f, 0.285f, 2.2f}},
    {{0.62f, 0.248f, -0.258f, 0.236f, 2.2f}}, {{0.76f, 0.196f, -0.230f, 0.188f, 2.2f}}, {{0.88f, 0.140f, -0.200f, 0.136f, 2.1f}}, {{0.96f, 0.085f, -0.160f, 0.084f, 2.f}}, {{1.0f, 0.040f, -0.100f, 0.044f, 2.f}},
};
/// The upper beak comes down over the lower at its point.
static const Row2 TURTLE_LIPS[6] = {{{0.38f, -0.075f}}, {{0.48f, -0.095f}}, {{0.62f, -0.092f}}, {{0.76f, -0.078f}}, {{0.89f, -0.085f}}, {{0.985f, -0.120f}}};
static const Row7 TURTLE_LUMPS[4] = {
    {{0.52f, 0.215f, 0.190f, 0.12f, 0.06f, 0.08f, 0.030f}}, {{0.24f, -0.06f, 0.290f, 0.14f, 0.13f, 0.08f, 0.020f}}, {{0.70f, 0.060f, 0.190f, 0.10f, 0.07f, 0.05f, -0.014f}}, {{0.22f, 0.200f, 0.200f, 0.13f, 0.08f, 0.08f, 0.012f}},
};
const BeastKind beast_TURTLE = {.name = "turtle", .height = 0.34, .foot = {FOOT_PAD, 0.106f, 0.040f, 0.042f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, TURTLE_BACK),
    .fore = {{{0.40f, 0.540f, 0.240f}}, {{0.500f, 0.450f, 0.400f}}, {{0.440f, 0.310f, 0.520f}}, {{0.540f, 0.150f, 0.535f}}, {{0.550f, 0.070f, 0.535f}}, {{0.640f, 0.020f, 0.540f}}},
    .hind = {{{-0.430f, 0.450f, 0.300f}}, {{-0.420f, 0.330f, 0.480f}}, {{-0.560f, 0.175f, 0.500f}}, {{-0.550f, 0.070f, 0.500f}}, {{-0.460f, 0.020f, 0.505f}}},
    .tail = ROWS(V3, TURTLE_TAIL), .trunk = ROWS(Row6, TURTLE_TRUNK), .neck = ROWS(Row4, TURTLE_NECK), .fore_r = ROWS(Row5, TURTLE_FORE), .hind_r = ROWS(Row5, TURTLE_HIND),
    .mane = 0.f, .brush = 0.f, .bushy = 0.f, .shows = 0.f, .gait = "crawl", .cover = HIDE_SHELLED, .shell = {.ahead = 0.f, .up = 0.400f, .long_ = 0.900f, .wide = 0.700f, .high = 0.600f, .deep = 0.180f, .thick = 0.050f},
    .skull = {.long_ = 0.350f, .down = 12.f, .rings = ROWS(Row5, TURTLE_RINGS), .eye = {{0.550f, 0.095f, 0.58f}}, .ball = 0.0760f, .looks = {{66.f, 8.f, 4.f}}, .lids = {{0.92f, 0.58f, 0.52f}},
        .ear = {{0.05f, 0.05f, 0.10f}}, .ear_size = {0.f, 0.f}, .ear_way = {{0.f, 0.f, 0.f}}, .ear_shape = ROWS(Row2, NO_EAR), .nose = {0.930f, 0.040f, 0.060f, 0.050f}, .nostril = {0.965f, 0.055f, 0.030f, 0.0130f},
        .lips = ROWS(Row2, TURTLE_LIPS), .hinge = {0.17f, -0.08f}, .lumps = ROWS(Row7, TURTLE_LUMPS), .fang = -0.001f, .whisk = 0.f, .coat = {0}}};

// ------------------------------------------------------------------ frog
// It sits: the back slopes up to a head that is all mouth and eyes, and the hind legs lie folded at its sides.
static const BackAt FROG_BACK[6] = {
    {"pelvis", {{-0.72f, 0.500f}}}, {"spine_01", {{-0.48f, 0.600f}}}, {"spine_02", {{-0.20f, 0.670f}}}, {"spine_03", {{0.06f, 0.690f}}}, {"neck_01", {{0.24f, 0.665f}}}, {"head", {{0.38f, 0.655f}}},
};
static const Row6 FROG_TRUNK[10] = {
    {{-1.000f, 0.330f, 0.06f, 0.06f, 0.08f, 2.f}}, {{-0.92f, 0.350f, 0.150f, 0.130f, 0.200f, 2.f}}, {{-0.74f, 0.410f, 0.235f, 0.210f, 0.310f, 2.1f}},
    {{-0.50f, 0.480f, 0.290f, 0.290f, 0.420f, 2.1f}}, {{-0.22f, 0.530f, 0.320f, 0.350f, 0.490f, 2.1f}}, {{0.04f, 0.560f, 0.315f, 0.370f, 0.490f, 2.1f}},
    {{0.24f, 0.580f, 0.285f, 0.340f, 0.450f, 2.f}}, {{0.40f, 0.590f, 0.230f, 0.280f, 0.390f, 2.f}}, {{0.52f, 0.600f, 0.150f, 0.180f, 0.260f, 2.f}}, {{0.58f, 0.600f, 0.06f, 0.08f, 0.10f, 2.f}},
};
static const Row4 FROG_NECK[3] = {{{0.f, 0.225f, 0.270f, 0.420f}}, {{0.5f, 0.225f, 0.255f, 0.420f}}, {{1.0f, 0.215f, 0.235f, 0.400f}}};
static const Row5 FROG_FORE[7] = {
    {{0.f, 0.120f, 0.105f, 0.120f, 0.120f}}, {{0.5f, 0.105f, 0.092f, 0.108f, 0.108f}}, {{1.f, 0.080f, 0.070f, 0.080f, 0.082f}}, {{1.4f, 0.088f, 0.074f, 0.084f, 0.082f}},
    {{1.8f, 0.060f, 0.054f, 0.056f, 0.056f}}, {{2.f, 0.050f, 0.046f, 0.046f, 0.046f}}, {{3.f, 0.058f, 0.054f, 0.036f, 0.040f}},
};
static const Row5 FROG_HIND[8] = {
    {{0.f, 0.150f, 0.120f, 0.165f, 0.165f}}, {{0.4f, 0.170f, 0.140f, 0.185f, 0.185f}}, {{0.8f, 0.140f, 0.115f, 0.145f, 0.145f}}, {{1.f, 0.105f, 0.090f, 0.105f, 0.110f}},
    {{1.4f, 0.112f, 0.096f, 0.110f, 0.112f}}, {{1.8f, 0.064f, 0.056f, 0.062f, 0.064f}}, {{2.f, 0.056f, 0.050f, 0.054f, 0.056f}}, {{3.f, 0.050f, 0.046f, 0.040f, 0.042f}},
};
static const Row5 FROG_RINGS[9] = {
    {{0.f, 0.340f, -0.360f, 0.640f, 2.f}}, {{0.14f, 0.360f, -0.360f, 0.690f, 2.1f}}, {{0.30f, 0.350f, -0.340f, 0.680f, 2.2f}}, {{0.46f, 0.310f, -0.310f, 0.610f, 2.2f}},
    {{0.62f, 0.260f, -0.280f, 0.500f, 2.2f}}, {{0.76f, 0.205f, -0.245f, 0.380f, 2.1f}}, {{0.88f, 0.150f, -0.205f, 0.255f, 2.1f}}, {{0.96f, 0.095f, -0.160f, 0.150f, 2.f}}, {{1.0f, 0.045f, -0.105f, 0.075f, 2.f}},
};
static const Row2 FROG_LIPS[6] = {{{0.10f, -0.135f}}, {{0.24f, -0.110f}}, {{0.45f, -0.085f}}, {{0.66f, -0.066f}}, {{0.85f, -0.052f}}, {{0.985f, -0.045f}}};
static const Row7 FROG_LUMPS[4] = {
    // Where each eye stands out of the skull, the ridge from it to the hip, the drum behind it, the hollow between nose and eye.
    {{0.38f, 0.300f, 0.340f, 0.22f, 0.20f, 0.20f, 0.130f}}, {{0.04f, 0.270f, 0.400f, 0.20f, 0.07f, 0.09f, 0.026f}}, {{0.13f, 0.060f, 0.660f, 0.11f, 0.11f, 0.08f, -0.022f}}, {{0.68f, 0.120f, 0.330f, 0.12f, 0.09f, 0.08f, -0.024f}},
};
/// The two folds along its back, the hump where its hips break the line.
static const BeastLump FROG_LUMPS_ON[] = {
    {{{-0.200f, 0.820f, 0.250f}}, {{0.460f, 0.060f, 0.050f}}, 12.f, 0.f, 0.028f, 0.f}, {{{-0.560f, 0.720f, 0.110f}}, {{0.120f, 0.080f, 0.110f}}, 0.f, 0.f, 0.030f, 0.f},
};
const BeastKind beast_FROG = {.name = "frog", .height = 0.09, .foot = {FOOT_WEB, 0.076f, 0.0250f, 0.f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, FROG_BACK),
    .fore = {{{0.14f, 0.660f, 0.220f}}, {{0.200f, 0.470f, 0.370f}}, {{0.080f, 0.280f, 0.560f}}, {{0.330f, 0.110f, 0.480f}}, {{0.400f, 0.056f, 0.460f}}, {{0.660f, 0.024f, 0.400f}}},
    .hind = {{{-0.780f, 0.400f, 0.200f}}, {{-0.200f, 0.330f, 0.640f}}, {{-0.900f, 0.130f, 0.580f}}, {{-0.520f, 0.056f, 0.700f}}, {{-0.040f, 0.024f, 0.880f}}},
    .tail = {0}, .trunk = ROWS(Row6, FROG_TRUNK), .neck = ROWS(Row4, FROG_NECK), .fore_r = ROWS(Row5, FROG_FORE), .hind_r = ROWS(Row5, FROG_HIND),
    .mane = 0.f, .brush = 0.f, .bushy = 0.f, .shows = 0.f, .lumps = ROWS(BeastLump, FROG_LUMPS_ON), .gait = "hop", .melt = 0.10f, .cover = HIDE_SLICK,
    .skull = {.long_ = 0.640f, .down = 10.f, .rings = ROWS(Row5, FROG_RINGS), .eye = {{0.390f, 0.300f, 0.05f}}, .ball = 0.1300f, .looks = {{66.f, 20.f, 4.f}}, .lids = {{0.96f, 0.80f, 0.62f}},
        .ear = {{0.05f, 0.05f, 0.10f}}, .ear_size = {0.f, 0.f}, .ear_way = {{0.f, 0.f, 0.f}}, .ear_shape = ROWS(Row2, NO_EAR), .nose = {0.930f, 0.040f, 0.090f, 0.050f}, .nostril = {0.880f, 0.100f, 0.100f, 0.0150f},
        .lips = ROWS(Row2, FROG_LIPS), .hinge = {0.03f, -0.13f}, .lumps = ROWS(Row7, FROG_LUMPS), .fang = -0.001f, .whisk = 0.f, .coat = {0}}};

// ------------------------------------------------------------------ ape
// Its weight is before: arms longer than its legs, the back falling from the shoulders to the hips, a skull with a crest and a face with a brow.
static const BackAt APE_BACK[7] = {
    {"pelvis", {{-0.37f, 0.600f}}}, {"spine_01", {{-0.23f, 0.680f}}}, {"spine_02", {{-0.05f, 0.770f}}}, {"spine_03", {{0.12f, 0.850f}}}, {"neck_01", {{0.285f, 0.905f}}},
    {"neck_02", {{0.360f, 0.940f}}}, {"head", {{0.430f, 0.960f}}},
};
static const Row6 APE_TRUNK[10] = {
    {{-0.540f, 0.520f, 0.06f, 0.08f, 0.09f, 2.f}}, {{-0.48f, 0.535f, 0.130f, 0.140f, 0.160f, 2.1f}}, {{-0.37f, 0.565f, 0.165f, 0.185f, 0.195f, 2.2f}},
    {{-0.21f, 0.615f, 0.185f, 0.225f, 0.222f, 2.2f}}, {{-0.05f, 0.675f, 0.205f, 0.255f, 0.242f, 2.2f}}, {{0.10f, 0.740f, 0.225f, 0.275f, 0.262f, 2.2f}},
    {{0.22f, 0.800f, 0.225f, 0.270f, 0.262f, 2.1f}}, {{0.31f, 0.845f, 0.190f, 0.225f, 0.215f, 2.f}}, {{0.375f, 0.875f, 0.125f, 0.150f, 0.140f, 2.f}}, {{0.41f, 0.890f, 0.05f, 0.06f, 0.06f, 2.f}},
};
static const Row4 APE_NECK[3] = {{{0.f, 0.180f, 0.180f, 0.180f}}, {{0.5f, 0.155f, 0.150f, 0.150f}}, {{1.0f, 0.110f, 0.110f, 0.110f}}};
static const Row5 APE_FORE[9] = {
    {{0.f, 0.098f, 0.085f, 0.105f, 0.110f}}, {{0.35f, 0.092f, 0.076f, 0.096f, 0.104f}}, {{0.75f, 0.076f, 0.064f, 0.080f, 0.086f}}, {{1.f, 0.068f, 0.058f, 0.068f, 0.076f}},
    {{1.3f, 0.072f, 0.062f, 0.070f, 0.068f}}, {{1.7f, 0.052f, 0.046f, 0.050f, 0.050f}}, {{2.f, 0.042f, 0.038f, 0.040f, 0.040f}}, {{2.5f, 0.046f, 0.042f, 0.030f, 0.034f}}, {{3.f, 0.050f, 0.046f, 0.026f, 0.028f}},
};
static const Row5 APE_HIND[7] = {
    {{0.f, 0.112f, 0.070f, 0.130f, 0.140f}}, {{0.45f, 0.110f, 0.074f, 0.118f, 0.130f}}, {{0.8f, 0.090f, 0.066f, 0.092f, 0.104f}}, {{1.f, 0.076f, 0.060f, 0.078f, 0.084f}},
    {{1.4f, 0.068f, 0.056f, 0.062f, 0.076f}}, {{1.8f, 0.050f, 0.044f, 0.048f, 0.050f}}, {{2.f, 0.046f, 0.042f, 0.044f, 0.044f}},
};
static const Row5 APE_COAT[13] = {
    {{0.10f, 0.98f, 0.05f, 0.32f, 0.030f}}, {{-0.20f, 0.82f, 0.05f, 0.32f, 0.026f}}, {{-0.42f, 0.62f, 0.10f, 0.24f, 0.026f}}, {{0.10f, 0.70f, 0.22f, 0.24f, 0.026f}}, {{-0.18f, 0.52f, 0.16f, 0.24f, 0.026f}},
    {{0.24f, 0.66f, 0.26f, 0.17f, 0.040f}}, {{0.23f, 0.46f, 0.27f, 0.17f, 0.046f}}, {{0.28f, 0.33f, 0.25f, 0.13f, 0.034f}}, {{-0.27f, 0.36f, 0.18f, 0.18f, 0.030f}}, {{-0.34f, 0.20f, 0.18f, 0.10f, 0.018f}},
    {{0.32f, 1.03f, 0.05f, 0.18f, 0.030f}}, {{0.35f, 0.90f, 0.13f, 0.13f, 0.024f}}, {{0.0f, 0.10f, 0.09f, 3.0f, 0.0010f}},
};
static const Row5 APE_RINGS[] = {
    {{0.f, .50f, -.06f, .22f, 2.f}}, {{.14f, .70f, -.12f, .28f, 2.f}}, {{.30f, .76f, -.16f, .30f, 2.f}}, {{.44f, .72f, -.19f, .295f, 2.1f}},
    {{.55f, .64f, -.21f, .285f, 2.2f}}, {{.63f, .53f, -.222f, .27f, 2.2f}}, {{.70f, .42f, -.226f, .25f, 2.2f}}, {{.77f, .32f, -.226f, .235f, 2.3f}},
    {{.84f, .25f, -.22f, .22f, 2.3f}}, {{.91f, .19f, -.20f, .19f, 2.2f}}, {{.97f, .13f, -.15f, .14f, 2.1f}}, {{1.0f, .07f, -.09f, .08f, 2.f}},
};
static const Row2 APE_EAR[6] = {{{0.f, 0.62f}}, {{0.25f, 0.86f}}, {{0.5f, 1.0f}}, {{0.75f, 0.94f}}, {{0.92f, 0.66f}}, {{1.0f, 0.34f}}};
static const Row2 APE_LIPS[] = {
    {{.72f, -.030f}}, {{.80f, -.012f}}, {{.88f, -.004f}}, {{.95f, 0.f}}, {{1.0f, 0.f}},
};
static const Row7 APE_FACE[9] = {
    // The shelf of the brow, the dent over the nose's root, cheekbones, the hollow under them, the swell of the upper lip, the wings of the nose, the jaw, the crest.
    {{.655f, .500f, .120f, .075f, .060f, .120f, .064f}}, {{.670f, .500f, 0.f, .07f, .05f, .06f, .030f}}, {{.700f, .250f, .200f, .09f, .055f, .07f, .030f}},
    {{.780f, .140f, .210f, .08f, .06f, .05f, -.014f}}, {{.930f, .080f, .070f, .06f, .060f, .09f, .020f}}, {{.885f, .205f, .078f, .05f, .042f, .045f, .026f}},
    {{.45f, -.050f, .250f, .16f, .13f, .07f, .022f}}, {{.24f, .730f, 0.f, .20f, .08f, .05f, .045f}}, {{.94f, -.110f, 0.f, .06f, .06f, .09f, .016f}},
};
static const Row5 APE_HAIR[3] = {{{0.14f, 0.60f, 0.f, 0.34f, 0.085f}}, {{0.20f, 0.29f, 0.24f, 0.26f, 0.070f}}, {{0.22f, -0.04f, 0.18f, 0.22f, 0.060f}}};
/// The muscle of the breast, of the shoulder, the furrow down the back's middle, the belly.
static const BeastLump APE_LUMPS[] = {
    {{{0.330f, 0.700f, 0.110f}}, {{0.060f, 0.090f, 0.110f}}, -20.f, 0.f, 0.030f, 0.f}, {{{0.285f, 0.780f, 0.290f}}, {{0.110f, 0.130f, 0.060f}}, 0.f, 0.f, 0.028f, 0.f},
    {{{0.040f, 0.975f, 0.f}}, {{0.240f, 0.050f, 0.035f}}, 24.f, 0.f, -0.014f, 0.f}, {{{-0.070f, 0.440f, 0.f}}, {{0.200f, 0.090f, 0.170f}}, -14.f, 0.060f, 0.f, 0.6f},
};
const BeastKind beast_APE = {.name = "ape", .height = 1.1, .foot = {FOOT_FIST, 0.066f, 0.0205f, 0.016f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, APE_BACK),
    .fore = {{{0.17f, 0.930f, 0.120f}}, {{0.265f, 0.790f, 0.230f}}, {{0.205f, 0.495f, 0.285f}}, {{0.305f, 0.200f, 0.262f}}, {{0.330f, 0.098f, 0.260f}}, {{0.392f, 0.022f, 0.258f}}},
    .hind = {{{-0.375f, 0.530f, 0.112f}}, {{-0.215f, 0.335f, 0.195f}}, {{-0.415f, 0.115f, 0.165f}}, {{-0.285f, 0.046f, 0.180f}}, {{-0.180f, 0.020f, 0.192f}}},
    .tail = {0}, .trunk = ROWS(Row6, APE_TRUNK), .neck = ROWS(Row4, APE_NECK), .fore_r = ROWS(Row5, APE_FORE), .hind_r = ROWS(Row5, APE_HIND),
    .coat = ROWS(Row5, APE_COAT), .mane = 0.f, .brush = 0.f, .bushy = 0.f, .shows = 0.f, .lumps = ROWS(BeastLump, APE_LUMPS), .gait = "knuckle", .melt = 0.085f,
    .skull = {.long_ = 0.325f, .down = 10.f, .rings = ROWS(Row5, APE_RINGS), .eye = {{0.675f, 0.395f, 0.22f}}, .ball = 0.0520f, .looks = {{11.f, 4.f, 4.f}}, .lids = {{0.96f, 0.46f, 0.40f}},
        .ear = {{0.28f, 0.300f, 0.275f}}, .ear_size = {0.170f, 0.078f}, .ear_way = {{40.f, 24.f, 58.f}}, .ear_shape = ROWS(Row2, APE_EAR), .nose = {0.880f, 0.200f, 0.096f, 0.048f}, .nostril = {0.925f, 0.190f, 0.044f, 0.0240f},
        .lips = ROWS(Row2, APE_LIPS), .hinge = {0.30f, 0.09f}, .lumps = ROWS(Row7, APE_FACE), .fang = 0.050f, .whisk = 0.f, .coat = ROWS(Row5, APE_HAIR)}};
