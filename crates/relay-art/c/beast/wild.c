// Beasts of the open: rabbit, fox, elephant, camel with one hump and with two. As in kinds.c: each with its own bones and flesh, in heights at the
// withers: ahead of the middle between its feet, up from the floor, out from the middle; a head in shares of its length.
#include "beast/beast.h"

#define ROWS(T, name) {name, sizeof name / sizeof *name}

// ------------------------------------------------------------------ rabbit
// Folded up to leap: long feet flat on the floor behind, haunches that stand higher than the shoulders, the head drawn in between them.
static const BackAt RABBIT_BACK[7] = {
    {"pelvis", {{-0.66f, 0.66f}}}, {"spine_01", {{-0.46f, 0.88f}}}, {"spine_02", {{-0.18f, 0.98f}}}, {"spine_03", {{0.10f, 0.90f}}}, {"neck_01", {{0.34f, 0.80f}}},
    {"neck_02", {{0.44f, 0.90f}}}, {"head", {{0.535f, 0.985f}}},
};
static const V3 RABBIT_TAIL[4] = {{{-0.905f, 0.470f, 0.075f}}, {{-0.975f, 0.490f, 0.095f}}, {{-1.035f, 0.545f, 0.085f}}, {{-1.065f, 0.600f, 0.045f}}};
static const Row6 RABBIT_TRUNK[11] = {
    {{-0.940f, 0.420f, 0.07f, 0.08f, 0.07f, 2.f}}, {{-0.88f, 0.440f, 0.190f, 0.190f, 0.180f, 2.f}}, {{-0.74f, 0.520f, 0.300f, 0.280f, 0.300f, 2.f}},
    {{-0.54f, 0.610f, 0.370f, 0.320f, 0.345f, 2.f}}, {{-0.30f, 0.640f, 0.400f, 0.320f, 0.335f, 2.f}}, {{-0.06f, 0.630f, 0.370f, 0.310f, 0.300f, 2.f}},
    {{0.14f, 0.610f, 0.310f, 0.280f, 0.255f, 2.f}}, {{0.30f, 0.605f, 0.260f, 0.250f, 0.215f, 2.f}}, {{0.42f, 0.610f, 0.200f, 0.200f, 0.170f, 2.f}},
    {{0.51f, 0.620f, 0.120f, 0.130f, 0.110f, 2.f}}, {{0.56f, 0.630f, 0.06f, 0.07f, 0.06f, 2.f}},
};
static const Row4 RABBIT_NECK[3] = {{{0.f, 0.190f, 0.210f, 0.165f}}, {{0.5f, 0.165f, 0.180f, 0.150f}}, {{1.0f, 0.130f, 0.150f, 0.130f}}};
static const Row5 RABBIT_FORE[7] = {
    {{0.f, 0.075f, 0.060f, 0.085f, 0.085f}}, {{0.5f, 0.066f, 0.052f, 0.070f, 0.078f}}, {{1.f, 0.052f, 0.044f, 0.052f, 0.058f}}, {{1.5f, 0.043f, 0.037f, 0.043f, 0.042f}},
    {{2.f, 0.036f, 0.033f, 0.036f, 0.036f}}, {{2.5f, 0.040f, 0.037f, 0.034f, 0.036f}}, {{3.f, 0.046f, 0.042f, 0.032f, 0.036f}},
};
static const Row5 RABBIT_HIND[7] = {
    {{0.f, 0.140f, 0.070f, 0.220f, 0.200f}}, {{0.45f, 0.160f, 0.085f, 0.230f, 0.225f}}, {{0.8f, 0.140f, 0.080f, 0.170f, 0.170f}}, {{1.f, 0.105f, 0.070f, 0.110f, 0.130f}},
    {{1.45f, 0.070f, 0.055f, 0.070f, 0.080f}}, {{1.8f, 0.050f, 0.043f, 0.052f, 0.055f}}, {{2.f, 0.048f, 0.042f, 0.050f, 0.050f}},
};
static const Row5 RABBIT_COAT[9] = {
    {{-0.45f, 0.95f, 0.05f, 0.50f, 0.046f}}, {{-0.60f, 0.62f, 0.20f, 0.50f, 0.044f}}, {{0.00f, 0.90f, 0.05f, 0.50f, 0.040f}}, {{0.10f, 0.52f, 0.12f, 0.48f, 0.044f}},
    {{0.45f, 0.66f, 0.04f, 0.30f, 0.060f}}, {{-0.25f, 0.34f, 0.08f, 0.40f, 0.048f}}, {{-1.02f, 0.53f, 0.f, 0.20f, 0.080f}}, {{-0.50f, 0.08f, 0.20f, 0.46f, 0.014f}},
    {{0.0f, 0.10f, 0.09f, 3.0f, 0.007f}},
};
static const Row5 RABBIT_RINGS[] = {
    {{0.f, .165f, -.160f, .160f, 2.f}}, {{.12f, .230f, -.225f, .205f, 2.f}}, {{.27f, .262f, -.255f, .222f, 2.1f}}, {{.42f, .266f, -.268f, .212f, 2.2f}},
    {{.56f, .250f, -.262f, .186f, 2.2f}}, {{.70f, .222f, -.242f, .164f, 2.2f}}, {{.82f, .192f, -.214f, .148f, 2.2f}}, {{.91f, .158f, -.182f, .130f, 2.2f}},
    {{.965f, .118f, -.144f, .102f, 2.1f}}, {{.99f, .072f, -.100f, .066f, 2.f}},
};
static const Row2 RABBIT_EAR[7] = {{{0.f, 0.55f}}, {{0.15f, 0.74f}}, {{0.38f, 0.94f}}, {{0.58f, 1.0f}}, {{0.78f, 0.86f}}, {{0.92f, 0.56f}}, {{1.0f, 0.24f}}};
static const Row2 RABBIT_LIPS[5] = {{{0.74f, -0.130f}}, {{0.80f, -0.120f}}, {{0.87f, -0.102f}}, {{0.93f, -0.084f}}, {{0.985f, -0.066f}}};
static const Row7 RABBIT_LUMPS[4] = {
    {{0.55f, -0.095f, 0.165f, 0.18f, 0.12f, 0.08f, 0.022f}}, {{0.87f, -0.050f, 0.080f, 0.10f, 0.065f, 0.06f, 0.022f}}, {{0.46f, 0.165f, 0.150f, 0.12f, 0.050f, 0.06f, 0.012f}},
    {{0.68f, 0.020f, 0.140f, 0.10f, 0.06f, 0.05f, -0.010f}},
};
static const Row5 RABBIT_FACE[2] = {{{0.10f, -0.06f, 0.18f, 0.36f, 0.050f}}, {{0.50f, -0.16f, 0.14f, 0.26f, 0.024f}}};
const BeastKind beast_RABBIT = {.name = "rabbit", .height = 0.18, .foot = {FOOT_PAW, 0.062f, 0.0230f, 0.026f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, RABBIT_BACK),
    .fore = {{{0.20f, 0.830f, 0.080f}}, {{0.390f, 0.545f, 0.135f}}, {{0.255f, 0.370f, 0.150f}}, {{0.355f, 0.145f, 0.110f}}, {{0.390f, 0.055f, 0.108f}}, {{0.490f, 0.024f, 0.110f}}},
    .hind = {{{-0.620f, 0.620f, 0.155f}}, {{-0.300f, 0.345f, 0.265f}}, {{-0.760f, 0.085f, 0.205f}}, {{-0.395f, 0.048f, 0.225f}}, {{-0.265f, 0.025f, 0.235f}}},
    .tail = ROWS(V3, RABBIT_TAIL), .trunk = ROWS(Row6, RABBIT_TRUNK), .neck = ROWS(Row4, RABBIT_NECK), .fore_r = ROWS(Row5, RABBIT_FORE), .hind_r = ROWS(Row5, RABBIT_HIND),
    .coat = ROWS(Row5, RABBIT_COAT), .mane = 0.f, .brush = 0.f, .bushy = 0.f, .shows = 0.f, .gait = "hop",
    .skull = {.long_ = 0.520f, .down = 32.f, .rings = ROWS(Row5, RABBIT_RINGS), .eye = {{0.440f, 0.075f, 0.56f}}, .ball = 0.0780f, .looks = {{80.f, 8.f, 8.f}}, .lids = {{0.92f, 0.70f, 0.60f}},
        .ear = {{0.17f, 0.205f, 0.075f}}, .ear_size = {0.98f, 0.115f}, .ear_way = {{11.f, 16.f, 34.f}}, .ear_shape = ROWS(Row2, RABBIT_EAR), .nose = {0.968f, 0.010f, 0.034f, 0.030f}, .nostril = {0.985f, 0.010f, 0.026f, 0.012f},
        .lips = ROWS(Row2, RABBIT_LIPS), .hinge = {0.24f, -0.09f}, .lumps = ROWS(Row7, RABBIT_LUMPS), .fang = 0.f, .whisk = 0.62f, .coat = ROWS(Row5, RABBIT_FACE)}};

// ------------------------------------------------------------------ fox
// Light where a wolf is heavy: a long low back on thin legs that end dark, a brush as long as the body, a wedge of a face under tall ears.
static const BackAt FOX_BACK[7] = {
    {"pelvis", {{-0.42f, 0.83f}}}, {"spine_01", {{-0.25f, 0.85f}}}, {"spine_02", {{-0.05f, 0.86f}}}, {"spine_03", {{0.15f, 0.85f}}}, {"neck_01", {{0.36f, 0.83f}}},
    {"neck_02", {{0.49f, 0.935f}}}, {"head", {{0.605f, 1.045f}}},
};
static const V3 FOX_TAIL[8] = {
    {{-0.575f, 0.840f, 0.034f}}, {{-0.690f, 0.785f, 0.040f}}, {{-0.810f, 0.700f, 0.046f}}, {{-0.925f, 0.600f, 0.050f}}, {{-1.035f, 0.500f, 0.050f}}, {{-1.145f, 0.415f, 0.046f}},
    {{-1.260f, 0.360f, 0.034f}}, {{-1.370f, 0.345f, 0.014f}},
};
static const Row6 FOX_TRUNK[10] = {
    {{-0.600f, 0.795f, 0.055f, 0.08f, 0.060f, 2.f}}, {{-0.54f, 0.795f, 0.095f, 0.110f, 0.098f, 2.f}}, {{-0.41f, 0.795f, 0.122f, 0.128f, 0.114f, 2.1f}},
    {{-0.21f, 0.785f, 0.122f, 0.116f, 0.106f, 2.1f}}, {{-0.02f, 0.775f, 0.130f, 0.142f, 0.114f, 2.1f}}, {{0.15f, 0.770f, 0.140f, 0.172f, 0.116f, 2.f}},
    {{0.28f, 0.765f, 0.150f, 0.180f, 0.108f, 2.f}}, {{0.38f, 0.760f, 0.142f, 0.165f, 0.096f, 2.f}}, {{0.46f, 0.750f, 0.110f, 0.125f, 0.076f, 2.f}},
    {{0.515f, 0.742f, 0.05f, 0.06f, 0.04f, 2.f}},
};
static const Row4 FOX_NECK[4] = {{{0.f, 0.116f, 0.132f, 0.090f}}, {{0.35f, 0.098f, 0.112f, 0.080f}}, {{0.7f, 0.088f, 0.098f, 0.074f}}, {{1.0f, 0.072f, 0.082f, 0.068f}}};
static const Row5 FOX_FORE[10] = {
    {{0.f, 0.042f, 0.040f, 0.050f, 0.062f}}, {{0.5f, 0.040f, 0.035f, 0.046f, 0.066f}}, {{1.f, 0.033f, 0.028f, 0.037f, 0.045f}}, {{1.25f, 0.028f, 0.024f, 0.034f, 0.034f}},
    {{1.6f, 0.0220f, 0.0200f, 0.0250f, 0.0245f}}, {{1.88f, 0.0200f, 0.0185f, 0.0220f, 0.0220f}}, {{2.f, 0.0215f, 0.0200f, 0.0225f, 0.0220f}},
    {{2.2f, 0.0200f, 0.0190f, 0.0205f, 0.0210f}}, {{2.7f, 0.0215f, 0.0200f, 0.0195f, 0.0200f}}, {{3.f, 0.0260f, 0.0245f, 0.0205f, 0.0205f}},
};
static const Row5 FOX_HIND[10] = {
    {{0.f, 0.046f, 0.034f, 0.076f, 0.082f}}, {{0.5f, 0.050f, 0.037f, 0.080f, 0.096f}}, {{1.f, 0.035f, 0.030f, 0.042f, 0.064f}}, {{1.35f, 0.031f, 0.027f, 0.036f, 0.046f}},
    {{1.7f, 0.0240f, 0.0220f, 0.0265f, 0.0300f}}, {{1.92f, 0.0210f, 0.0195f, 0.0240f, 0.0270f}}, {{2.1f, 0.0225f, 0.0210f, 0.0245f, 0.0265f}},
    {{2.4f, 0.0200f, 0.0190f, 0.0215f, 0.0220f}}, {{2.8f, 0.0220f, 0.0205f, 0.0215f, 0.0215f}}, {{3.f, 0.0270f, 0.0255f, 0.0235f, 0.0220f}},
};
static const Row5 FOX_COAT[20] = {
    {{0.55f, 1.05f, 0.04f, 0.16f, 0.034f}}, {{0.42f, 0.80f, 0.08f, 0.26f, 0.046f}}, {{0.50f, 0.78f, 0.f, 0.20f, 0.046f}}, {{0.36f, 0.94f, 0.04f, 0.24f, 0.034f}},
    {{0.36f, 0.62f, 0.04f, 0.18f, 0.030f}}, {{0.20f, 0.88f, 0.07f, 0.32f, 0.033f}}, {{0.22f, 0.68f, 0.11f, 0.28f, 0.031f}}, {{0.00f, 0.90f, 0.05f, 0.38f, 0.031f}},
    {{0.00f, 0.68f, 0.10f, 0.34f, 0.031f}}, {{-0.20f, 0.88f, 0.05f, 0.34f, 0.031f}}, {{-0.25f, 0.70f, 0.10f, 0.32f, 0.028f}}, {{-0.44f, 0.84f, 0.06f, 0.28f, 0.031f}},
    {{-0.42f, 0.62f, 0.10f, 0.22f, 0.024f}}, {{-0.62f, 0.82f, 0.f, 0.18f, 0.040f}}, {{-0.80f, 0.70f, 0.f, 0.24f, 0.066f}}, {{-1.00f, 0.54f, 0.f, 0.26f, 0.078f}},
    {{-1.18f, 0.39f, 0.f, 0.24f, 0.070f}}, {{-1.32f, 0.35f, 0.f, 0.16f, 0.040f}}, {{-0.50f, 0.46f, 0.08f, 0.14f, 0.016f}}, {{0.f, 0.1f, 0.09f, 3.f, 0.005f}},
};
static const Row5 FOX_RINGS[10] = {
    {{0.f, 0.160f, -0.170f, 0.170f, 2.1f}}, {{0.13f, 0.196f, -0.226f, 0.228f, 2.2f}}, {{0.27f, 0.196f, -0.230f, 0.240f, 2.3f}}, {{0.37f, 0.178f, -0.206f, 0.206f, 2.3f}},
    {{0.46f, 0.150f, -0.176f, 0.146f, 2.3f}}, {{0.545f, 0.120f, -0.152f, 0.108f, 2.3f}}, {{0.65f, 0.098f, -0.140f, 0.088f, 2.3f}},
    {{0.78f, 0.084f, -0.126f, 0.074f, 2.3f}}, {{0.90f, 0.076f, -0.110f, 0.062f, 2.3f}}, {{0.968f, 0.062f, -0.090f, 0.046f, 2.2f}},
};
static const Row2 FOX_EAR[7] = {{{0.f, 1.0f}}, {{0.18f, 1.02f}}, {{0.40f, 0.90f}}, {{0.62f, 0.68f}}, {{0.82f, 0.40f}}, {{0.94f, 0.20f}}, {{1.0f, 0.09f}}};
static const Row2 FOX_LIPS[6] = {{{0.54f, -0.070f}}, {{0.60f, -0.064f}}, {{0.70f, -0.056f}}, {{0.82f, -0.050f}}, {{0.92f, -0.044f}}, {{0.985f, -0.030f}}};
static const Row7 FOX_LUMPS[7] = {
    {{0.24f, -0.10f, 0.185f, 0.18f, 0.13f, 0.12f, 0.020f}}, {{0.375f, -0.005f, 0.185f, 0.19f, 0.065f, 0.12f, 0.032f}}, {{0.46f, 0.150f, 0.100f, 0.12f, 0.045f, 0.07f, 0.010f}},
    {{0.48f, 0.160f, 0.f, 0.14f, 0.05f, 0.040f, -0.012f}}, {{0.335f, 0.10f, 0.200f, 0.1f, 0.07f, 0.08f, -0.012f}}, {{0.62f, 0.f, 0.100f, 0.13f, 0.06f, 0.05f, -0.010f}},
    {{0.86f, -0.018f, 0.058f, 0.11f, 0.042f, 0.035f, 0.013f}},
};
/// The white of its cheeks stands out to both sides.
static const Row5 FOX_FACE[4] = {{{0.05f, -0.06f, 0.24f, 0.28f, 0.120f}}, {{0.19f, -0.10f, 0.27f, 0.22f, 0.130f}}, {{0.f, 0.13f, 0.10f, 0.24f, 0.060f}}, {{0.31f, -0.11f, 0.22f, 0.17f, 0.070f}}};
const BeastKind beast_FOX = {.name = "fox", .height = 0.38, .foot = {FOOT_PAW, 0.0400f, 0.0136f, 0.018f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, FOX_BACK),
    .fore = {{{0.23f, 0.93f, 0.045f}}, {{0.400f, 0.680f, 0.075f}}, {{0.262f, 0.550f, 0.078f}}, {{0.280f, 0.210f, 0.062f}}, {{0.312f, 0.056f, 0.064f}}, {{0.390f, 0.0140f, 0.066f}}},
    .hind = {{{-0.480f, 0.780f, 0.062f}}, {{-0.370f, 0.555f, 0.086f}}, {{-0.590f, 0.310f, 0.070f}}, {{-0.548f, 0.055f, 0.071f}}, {{-0.474f, 0.0140f, 0.073f}}},
    .tail = ROWS(V3, FOX_TAIL), .trunk = ROWS(Row6, FOX_TRUNK), .neck = ROWS(Row4, FOX_NECK), .fore_r = ROWS(Row5, FOX_FORE), .hind_r = ROWS(Row5, FOX_HIND), .flesh = &beast_KINDS[0],
    .coat = ROWS(Row5, FOX_COAT), .mane = 0.f, .brush = 0.f, .bushy = 0.f, .shows = 0.35f,
    .skull = {.long_ = 0.365f, .down = 20.f, .rings = ROWS(Row5, FOX_RINGS), .eye = {{0.475f, 0.074f, 0.64f}}, .ball = 0.0600f, .looks = {{38.f, 6.f, 34.f}}, .lids = {{0.94f, 0.42f, 0.36f}},
        .ear = {{0.14f, 0.160f, 0.140f}}, .ear_size = {0.500f, 0.150f}, .ear_way = {{17.f, 0.f, 24.f}}, .ear_shape = ROWS(Row2, FOX_EAR), .nose = {0.968f, 0.026f, 0.036f, 0.029f}, .nostril = {0.990f, 0.024f, 0.019f, 0.011f},
        .lips = ROWS(Row2, FOX_LIPS), .hinge = {0.20f, -0.075f}, .lumps = ROWS(Row7, FOX_LUMPS), .fang = 0.060f, .whisk = 0.34f, .coat = ROWS(Row5, FOX_FACE)}};

// ------------------------------------------------------------------ elephant
// Columns for legs, a back that sinks between shoulder and hip, a head as deep as it is long with ears that hang from its whole side.
static const BackAt ELEPHANT_BACK[7] = {
    {"pelvis", {{-0.34f, 0.84f}}}, {"spine_01", {{-0.18f, 0.86f}}}, {"spine_02", {{0.00f, 0.85f}}}, {"spine_03", {{0.17f, 0.85f}}}, {"neck_01", {{0.33f, 0.84f}}},
    {"neck_02", {{0.43f, 0.875f}}}, {"head", {{0.525f, 0.915f}}},
};
static const V3 ELEPHANT_TAIL[6] = {{{-0.555f, 0.800f, 0.034f}}, {{-0.600f, 0.725f, 0.026f}}, {{-0.618f, 0.620f, 0.018f}}, {{-0.624f, 0.510f, 0.013f}}, {{-0.628f, 0.415f, 0.011f}}, {{-0.630f, 0.350f, 0.009f}}};
static const Row6 ELEPHANT_TRUNK[11] = {
    {{-0.585f, 0.670f, 0.08f, 0.11f, 0.08f, 2.f}}, {{-0.53f, 0.675f, 0.160f, 0.200f, 0.150f, 2.2f}}, {{-0.42f, 0.680f, 0.235f, 0.250f, 0.205f, 2.3f}},
    {{-0.27f, 0.670f, 0.262f, 0.280f, 0.232f, 2.2f}}, {{-0.09f, 0.655f, 0.250f, 0.300f, 0.250f, 2.1f}}, {{0.08f, 0.655f, 0.262f, 0.295f, 0.242f, 2.1f}},
    {{0.21f, 0.665f, 0.285f, 0.285f, 0.222f, 2.f}}, {{0.32f, 0.675f, 0.270f, 0.265f, 0.196f, 2.f}}, {{0.41f, 0.690f, 0.215f, 0.215f, 0.160f, 2.f}},
    {{0.47f, 0.705f, 0.130f, 0.140f, 0.110f, 2.f}}, {{0.50f, 0.710f, 0.07f, 0.08f, 0.06f, 2.f}},
};
static const Row4 ELEPHANT_NECK[3] = {{{0.f, 0.170f, 0.215f, 0.150f}}, {{0.5f, 0.145f, 0.190f, 0.130f}}, {{1.0f, 0.110f, 0.140f, 0.110f}}};
static const Row5 ELEPHANT_FORE[9] = {
    {{0.f, 0.100f, 0.080f, 0.115f, 0.125f}}, {{0.5f, 0.098f, 0.080f, 0.108f, 0.118f}}, {{1.f, 0.086f, 0.074f, 0.092f, 0.096f}}, {{1.4f, 0.078f, 0.070f, 0.082f, 0.080f}},
    {{1.8f, 0.070f, 0.064f, 0.074f, 0.070f}}, {{2.f, 0.068f, 0.064f, 0.074f, 0.068f}}, {{2.35f, 0.064f, 0.061f, 0.066f, 0.066f}}, {{2.7f, 0.068f, 0.065f, 0.068f, 0.070f}}, {{3.f, 0.074f, 0.071f, 0.074f, 0.074f}},
};
static const Row5 ELEPHANT_HIND[9] = {
    {{0.f, 0.115f, 0.070f, 0.150f, 0.150f}}, {{0.5f, 0.118f, 0.080f, 0.140f, 0.150f}}, {{1.f, 0.092f, 0.072f, 0.098f, 0.112f}}, {{1.4f, 0.076f, 0.066f, 0.080f, 0.086f}},
    {{1.8f, 0.066f, 0.060f, 0.068f, 0.072f}}, {{2.f, 0.063f, 0.058f, 0.066f, 0.070f}}, {{2.35f, 0.060f, 0.057f, 0.062f, 0.064f}}, {{2.7f, 0.064f, 0.061f, 0.064f, 0.066f}}, {{3.f, 0.070f, 0.067f, 0.069f, 0.069f}},
};
static const Row5 ELEPHANT_RINGS[10] = {
    {{0.f, 0.280f, -0.260f, 0.260f, 2.1f}}, {{0.13f, 0.350f, -0.340f, 0.330f, 2.2f}}, {{0.28f, 0.366f, -0.372f, 0.345f, 2.3f}}, {{0.42f, 0.340f, -0.374f, 0.312f, 2.3f}},
    {{0.55f, 0.300f, -0.340f, 0.268f, 2.2f}}, {{0.67f, 0.266f, -0.292f, 0.240f, 2.2f}}, {{0.79f, 0.240f, -0.240f, 0.220f, 2.1f}}, {{0.90f, 0.214f, -0.180f, 0.192f, 2.f}},
    {{0.98f, 0.185f, -0.120f, 0.165f, 2.f}}, {{1.02f, 0.130f, -0.060f, 0.120f, 2.f}},
};
/// From inside the face down to its tip, which turns up a little.
static const V3 ELEPHANT_SNOUT[10] = {
    {{0.74f, 0.045f, 0.185f}}, {{0.98f, 0.020f, 0.172f}}, {{1.22f, -0.045f, 0.152f}}, {{1.47f, -0.140f, 0.133f}}, {{1.71f, -0.250f, 0.116f}}, {{1.94f, -0.355f, 0.101f}},
    {{2.15f, -0.435f, 0.089f}}, {{2.33f, -0.455f, 0.079f}}, {{2.47f, -0.390f, 0.071f}}, {{2.54f, -0.270f, 0.064f}},
};
static const Row2 ELEPHANT_LIPS[5] = {{{0.50f, -0.210f}}, {{0.58f, -0.200f}}, {{0.68f, -0.185f}}, {{0.78f, -0.165f}}, {{0.90f, -0.140f}}};
static const Row7 ELEPHANT_FACE[7] = {
    // The two domes of the brow, the hollow of the temple, the cheekbone, the socket a tusk stands in, the chin.
    {{0.10f, 0.270f, 0.130f, 0.18f, 0.14f, 0.13f, 0.030f}}, {{0.34f, 0.160f, 0.300f, 0.12f, 0.10f, 0.08f, -0.030f}}, {{0.46f, -0.010f, 0.290f, 0.18f, 0.08f, 0.10f, 0.026f}},
    {{0.78f, 0.020f, 0.190f, 0.17f, 0.10f, 0.08f, 0.034f}}, {{0.24f, -0.20f, 0.280f, 0.18f, 0.16f, 0.12f, 0.024f}}, {{0.62f, 0.240f, 0.f, 0.20f, 0.08f, 0.10f, -0.016f}},
    {{0.86f, -0.215f, 0.f, 0.08f, 0.06f, 0.08f, 0.020f}},
};
/// As the map of the land it comes from: broad over its whole length, drawn in below.
static const Row2 ELEPHANT_EAR[8] = {{{0.f, 0.86f}}, {{0.12f, 0.98f}}, {{0.28f, 1.05f}}, {{0.46f, 1.0f}}, {{0.64f, 0.86f}}, {{0.80f, 0.66f}}, {{0.92f, 0.42f}}, {{1.0f, 0.18f}}};
static const BeastHorn ELEPHANT_TUSKS[1] = {{.root = {{0.800f, -0.045f, 0.165f}}, .way = {{0.26f, 0.92f, 0.10f}}, .bend = {{-0.12f, -0.18f, 0.62f}}, .long_ = 1.15f, .thick = 0.054f, .tines = {0}}};
const BeastKind beast_ELEPHANT = {.name = "elephant", .height = 3.1, .foot = {FOOT_PAD, 0.080f, 0.034f, 0.026f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, ELEPHANT_BACK),
    .fore = {{{0.21f, 0.900f, 0.090f}}, {{0.345f, 0.610f, 0.140f}}, {{0.255f, 0.445f, 0.150f}}, {{0.285f, 0.215f, 0.145f}}, {{0.283f, 0.075f, 0.142f}}, {{0.340f, 0.018f, 0.142f}}},
    .hind = {{{-0.390f, 0.690f, 0.110f}}, {{-0.315f, 0.420f, 0.142f}}, {{-0.405f, 0.205f, 0.135f}}, {{-0.390f, 0.072f, 0.132f}}, {{-0.335f, 0.018f, 0.132f}}},
    .tail = ROWS(V3, ELEPHANT_TAIL), .trunk = ROWS(Row6, ELEPHANT_TRUNK), .neck = ROWS(Row4, ELEPHANT_NECK), .fore_r = ROWS(Row5, ELEPHANT_FORE), .hind_r = ROWS(Row5, ELEPHANT_HIND),
    .horns = ROWS(BeastHorn, ELEPHANT_TUSKS), .mane = 0.f, .brush = 0.09f, .bushy = 0.014f, .shows = 0.f, .gait = "amble", .cover = HIDE_BARE,
    .skull = {.long_ = 0.350f, .down = 58.f, .rings = ROWS(Row5, ELEPHANT_RINGS), .eye = {{0.520f, 0.075f, 0.62f}}, .ball = 0.0290f, .looks = {{76.f, 6.f, 10.f}}, .lids = {{0.94f, 0.56f, 0.46f}},
        .ear = {{0.17f, 0.050f, 0.290f}}, .ear_size = {0.88f, 0.500f}, .ear_way = {{118.f, 40.f, 34.f}}, .ear_shape = ROWS(Row2, ELEPHANT_EAR), .nose = {0.98f, 0.05f, 0.05f, 0.04f}, .nostril = {0.98f, 0.05f, 0.03f, 0.f},
        .lips = ROWS(Row2, ELEPHANT_LIPS), .hinge = {0.20f, -0.14f}, .lumps = ROWS(Row7, ELEPHANT_FACE), .fang = 0.f, .whisk = 0.f, .coat = {0}, .snout = ROWS(V3, ELEPHANT_SNOUT), .ear_thin = 0.13f}};

// ------------------------------------------------------------------ camel, one hump or two
// High on thin legs, the chest deep and the loins drawn up, the neck slung down from the shoulders and up to a head it carries level.
static const BackAt CAMEL_BACK[8] = {
    {"pelvis", {{-0.36f, 0.83f}}}, {"spine_01", {{-0.21f, 0.87f}}}, {"spine_02", {{-0.03f, 0.89f}}}, {"spine_03", {{0.15f, 0.87f}}}, {"neck_01", {{0.36f, 0.775f}}},
    {"neck_02", {{0.560f, 0.740f}}}, {"neck_03", {{0.715f, 0.880f}}}, {"head", {{0.785f, 1.100f}}},
};
static const V3 CAMEL_TAIL[5] = {{{-0.510f, 0.810f, 0.024f}}, {{-0.545f, 0.745f, 0.020f}}, {{-0.560f, 0.660f, 0.016f}}, {{-0.566f, 0.575f, 0.013f}}, {{-0.570f, 0.505f, 0.010f}}};
static const Row6 CAMEL_TRUNK[11] = {
    {{-0.535f, 0.760f, 0.05f, 0.08f, 0.05f, 2.f}}, {{-0.48f, 0.765f, 0.095f, 0.115f, 0.090f, 2.f}}, {{-0.37f, 0.775f, 0.130f, 0.140f, 0.116f, 2.1f}},
    {{-0.23f, 0.770f, 0.162f, 0.165f, 0.140f, 2.1f}}, {{-0.07f, 0.750f, 0.190f, 0.205f, 0.164f, 2.f}}, {{0.08f, 0.735f, 0.200f, 0.235f, 0.166f, 2.f}},
    {{0.21f, 0.725f, 0.190f, 0.245f, 0.148f, 2.f}}, {{0.32f, 0.715f, 0.165f, 0.230f, 0.124f, 2.f}}, {{0.41f, 0.705f, 0.130f, 0.180f, 0.098f, 2.f}},
    {{0.475f, 0.700f, 0.085f, 0.110f, 0.066f, 2.f}}, {{0.51f, 0.700f, 0.04f, 0.05f, 0.03f, 2.f}},
};
static const Row4 CAMEL_NECK[5] = {{{0.f, 0.105f, 0.150f, 0.082f}}, {{0.25f, 0.088f, 0.118f, 0.068f}}, {{0.5f, 0.078f, 0.098f, 0.060f}}, {{0.75f, 0.070f, 0.082f, 0.054f}}, {{1.0f, 0.060f, 0.066f, 0.050f}}};
static const Row5 CAMEL_FORE[13] = {
    {{0.f, 0.052f, 0.046f, 0.062f, 0.076f}}, {{0.5f, 0.054f, 0.045f, 0.060f, 0.084f}}, {{1.f, 0.048f, 0.040f, 0.050f, 0.060f}}, {{1.25f, 0.040f, 0.034f, 0.042f, 0.042f}},
    {{1.6f, 0.029f, 0.027f, 0.030f, 0.030f}}, {{1.86f, 0.029f, 0.028f, 0.032f, 0.030f}}, {{2.f, 0.034f, 0.032f, 0.038f, 0.034f}},
    {{2.2f, 0.024f, 0.022f, 0.025f, 0.026f}}, {{2.5f, 0.021f, 0.020f, 0.021f, 0.024f}}, {{2.75f, 0.023f, 0.022f, 0.023f, 0.026f}},
    {{3.f, 0.030f, 0.029f, 0.029f, 0.031f}}, {{3.2f, 0.034f, 0.033f, 0.034f, 0.034f}}, {{3.4f, 0.036f, 0.035f, 0.036f, 0.035f}},
};
static const Row5 CAMEL_HIND[13] = {
    {{0.f, 0.060f, 0.040f, 0.085f, 0.082f}}, {{0.45f, 0.064f, 0.044f, 0.080f, 0.092f}}, {{1.f, 0.049f, 0.040f, 0.050f, 0.068f}}, {{1.3f, 0.040f, 0.034f, 0.041f, 0.050f}},
    {{1.65f, 0.028f, 0.026f, 0.029f, 0.034f}}, {{1.9f, 0.028f, 0.026f, 0.030f, 0.034f}}, {{2.05f, 0.029f, 0.027f, 0.032f, 0.036f}},
    {{2.2f, 0.023f, 0.022f, 0.025f, 0.027f}}, {{2.5f, 0.020f, 0.019f, 0.021f, 0.023f}}, {{2.75f, 0.022f, 0.021f, 0.022f, 0.025f}},
    {{3.f, 0.029f, 0.028f, 0.028f, 0.030f}}, {{3.2f, 0.033f, 0.032f, 0.033f, 0.033f}}, {{3.4f, 0.035f, 0.034f, 0.035f, 0.034f}},
};
/// The hump; the callus it lies on under the breast, on its elbows, knees and stifles.
static const BeastLump CAMEL_LUMPS[] = {
    {{{-0.060f, 0.975f, 0.f}}, {{0.200f, 0.215f, 0.100f}}, 4.f, 0.110f, 0.f, 0.42f}, {{{0.215f, 0.470f, 0.f}}, {{0.065f, 0.040f, 0.055f}}, 0.f, 0.030f, 0.f, 0.f},
    {{{0.255f, 0.500f, 0.135f}}, {{0.030f, 0.034f, 0.022f}}, 0.f, 0.f, 0.010f, 0.f}, {{{-0.215f, 0.545f, 0.135f}}, {{0.030f, 0.036f, 0.026f}}, 0.f, 0.f, 0.010f, 0.f},
};
static const BeastLump BACTRIAN_LUMPS[] = {
    {{{0.135f, 0.985f, 0.f}}, {{0.105f, 0.215f, 0.080f}}, -7.f, 0.075f, 0.f, 0.42f}, {{{-0.215f, 0.985f, 0.f}}, {{0.115f, 0.220f, 0.086f}}, 7.f, 0.075f, 0.f, 0.42f},
    {{{0.215f, 0.470f, 0.f}}, {{0.065f, 0.040f, 0.055f}}, 0.f, 0.030f, 0.f, 0.f}, {{{0.255f, 0.500f, 0.135f}}, {{0.030f, 0.034f, 0.022f}}, 0.f, 0.f, 0.010f, 0.f},
};
static const Row5 CAMEL_COAT[6] = {
    {{-0.05f, 1.16f, 0.f, 0.14f, 0.018f}}, {{0.55f, 0.66f, 0.f, 0.16f, 0.018f}}, {{0.30f, 0.93f, 0.04f, 0.20f, 0.012f}}, {{0.80f, 1.14f, 0.f, 0.08f, 0.012f}}, {{0.30f, 0.60f, 0.10f, 0.14f, 0.010f}},
    {{0.0f, 0.10f, 0.09f, 3.0f, 0.0025f}},
};
static const Row5 BACTRIAN_COAT[9] = {
    {{0.15f, 1.18f, 0.f, 0.14f, 0.040f}}, {{-0.21f, 1.18f, 0.f, 0.14f, 0.040f}}, {{0.52f, 0.62f, 0.f, 0.19f, 0.060f}}, {{0.70f, 0.80f, 0.f, 0.16f, 0.044f}}, {{0.34f, 0.82f, 0.05f, 0.22f, 0.032f}},
    {{0.82f, 1.16f, 0.f, 0.10f, 0.026f}}, {{0.31f, 0.60f, 0.10f, 0.17f, 0.046f}}, {{0.00f, 0.80f, 0.06f, 0.50f, 0.014f}}, {{0.0f, 0.10f, 0.09f, 3.0f, 0.0035f}},
};
static const Row5 CAMEL_RINGS[] = {
    {{0.f, .125f, -.135f, .140f, 2.f}}, {{.11f, .172f, -.206f, .184f, 2.1f}}, {{.25f, .184f, -.242f, .202f, 2.2f}}, {{.38f, .170f, -.236f, .186f, 2.3f}},
    {{.51f, .142f, -.208f, .152f, 2.3f}}, {{.64f, .128f, -.190f, .132f, 2.4f}}, {{.77f, .126f, -.190f, .130f, 2.4f}}, {{.89f, .118f, -.188f, .126f, 2.3f}},
    {{.965f, .090f, -.164f, .106f, 2.1f}}, {{1.0f, .048f, -.118f, .070f, 2.f}},
};
static const Row2 CAMEL_EAR[6] = {{{0.f, 0.60f}}, {{0.22f, 0.92f}}, {{0.45f, 1.0f}}, {{0.68f, 0.86f}}, {{0.88f, 0.52f}}, {{1.0f, 0.20f}}};
static const Row2 CAMEL_LIPS[] = {
    {{.60f, -.104f}}, {{.70f, -.094f}}, {{.82f, -.086f}}, {{.92f, -.080f}}, {{1.0f, -.074f}},
};
static const Row7 CAMEL_FACE[7] = {
    // Jaw, cheekbone, the shelf of its brow, the hollow over the nose, the loose upper lip's two halves, the one that hangs below.
    {{0.24f, -0.10f, 0.165f, 0.14f, 0.12f, 0.07f, 0.014f}}, {{0.44f, -0.030f, 0.150f, 0.15f, 0.040f, 0.06f, 0.014f}}, {{0.36f, 0.140f, 0.150f, 0.10f, 0.045f, 0.07f, 0.030f}},
    {{0.56f, 0.115f, 0.f, 0.12f, 0.06f, 0.08f, -0.014f}}, {{0.93f, -0.020f, 0.052f, 0.09f, 0.055f, 0.045f, 0.018f}}, {{0.93f, -0.110f, 0.f, 0.08f, 0.050f, 0.060f, 0.016f}},
    {{0.60f, 0.000f, 0.115f, 0.10f, 0.05f, 0.04f, -0.012f}},
};
static const Row5 CAMEL_TUFT[2] = {{{0.04f, 0.14f, 0.f, 0.16f, 0.060f}}, {{0.14f, -0.20f, 0.f, 0.20f, 0.070f}}};
#define CAMEL_SKULL {.long_ = 0.285f, .down = 14.f, .rings = ROWS(Row5, CAMEL_RINGS), .eye = {{0.375f, 0.062f, 0.60f}}, .ball = 0.0560f, .looks = {{72.f, 4.f, 10.f}}, .lids = {{0.94f, 0.50f, 0.48f}}, \
    .ear = {{0.055f, 0.125f, 0.115f}}, .ear_size = {0.24f, 0.066f}, .ear_way = {{34.f, 22.f, 30.f}}, .ear_shape = ROWS(Row2, CAMEL_EAR), .nose = {0.965f, 0.012f, 0.050f, 0.036f}, \
    .nostril = {0.950f, 0.036f, 0.056f, 0.014f}, .lips = ROWS(Row2, CAMEL_LIPS), .hinge = {0.15f, -0.06f}, .lumps = ROWS(Row7, CAMEL_FACE), .fang = 0.f, .whisk = 0.f, .coat = ROWS(Row5, CAMEL_TUFT)}
#define CAMEL_LEGS .fore = {{{0.23f, 0.925f, 0.050f}}, {{0.385f, 0.685f, 0.090f}}, {{0.268f, 0.560f, 0.104f}}, {{0.290f, 0.305f, 0.092f}}, {{0.288f, 0.085f, 0.090f}}, {{0.340f, 0.016f, 0.092f}}}, \
    .hind = {{{-0.385f, 0.785f, 0.074f}}, {{-0.255f, 0.565f, 0.106f}}, {{-0.440f, 0.375f, 0.090f}}, {{-0.420f, 0.082f, 0.088f}}, {{-0.370f, 0.016f, 0.090f}}}
const BeastKind beast_CAMEL = {.name = "camel", .height = 1.85, .foot = {FOOT_PAD, 0.052f, 0.026f, 0.014f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, CAMEL_BACK), CAMEL_LEGS,
    .tail = ROWS(V3, CAMEL_TAIL), .trunk = ROWS(Row6, CAMEL_TRUNK), .neck = ROWS(Row4, CAMEL_NECK), .fore_r = ROWS(Row5, CAMEL_FORE), .hind_r = ROWS(Row5, CAMEL_HIND), .flesh = &beast_KINDS[7],
    .coat = ROWS(Row5, CAMEL_COAT), .mane = 0.f, .brush = 0.10f, .bushy = 0.020f, .shows = 0.45f, .skull = CAMEL_SKULL, .lumps = ROWS(BeastLump, CAMEL_LUMPS), .gait = "pace"};
const BeastKind beast_BACTRIAN = {.name = "bactrian", .height = 1.8, .foot = {FOOT_PAD, 0.056f, 0.028f, 0.014f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, CAMEL_BACK), CAMEL_LEGS,
    .tail = ROWS(V3, CAMEL_TAIL), .trunk = ROWS(Row6, CAMEL_TRUNK), .neck = ROWS(Row4, CAMEL_NECK), .fore_r = ROWS(Row5, CAMEL_FORE), .hind_r = ROWS(Row5, CAMEL_HIND), .flesh = &beast_KINDS[7],
    .coat = ROWS(Row5, BACTRIAN_COAT), .mane = 0.f, .brush = 0.10f, .bushy = 0.024f, .shows = 0.2f, .skull = CAMEL_SKULL, .lumps = ROWS(BeastLump, BACTRIAN_LUMPS), .gait = "pace"};
