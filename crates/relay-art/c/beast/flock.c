// The beasts of a farm: cow and ox, sheep and ram, goat, pig. As in kinds.c: each with its own bones and flesh, in heights at the withers: ahead of
// the middle between its feet, up from the floor, out from the middle; a head in shares of its length.
#include "beast/beast.h"

#define ROWS(T, name) {name, sizeof name / sizeof *name}

// ------------------------------------------------------------------ cow and ox
// A cow is a box on short legs: her back is level, her hips' points stand out and between them and the tail she is broad and flat; the belly is deepest
// before the udder, and skin hangs from throat to breast bone.
static const BackAt COW_BACK[7] = {
    {"pelvis", {{-0.36f, 0.86f}}}, {"spine_01", {{-0.20f, 0.88f}}}, {"spine_02", {{-0.02f, 0.88f}}}, {"spine_03", {{0.16f, 0.87f}}}, {"neck_01", {{0.38f, 0.83f}}},
    {"neck_02", {{0.53f, 0.88f}}}, {"head", {{0.675f, 0.945f}}},
};
static const V3 COW_TAIL[7] = {
    {{-0.595f, 0.950f, 0.030f}}, {{-0.655f, 0.915f, 0.022f}}, {{-0.686f, 0.80f, 0.016f}}, {{-0.700f, 0.67f, 0.014f}}, {{-0.708f, 0.54f, 0.013f}}, {{-0.712f, 0.42f, 0.013f}},
    {{-0.714f, 0.34f, 0.011f}},
};
static const Row6 COW_TRUNK[11] = {
    {{-0.620f, 0.83f, 0.075f, 0.10f, 0.070f, 2.2f}}, {{-0.56f, 0.82f, 0.130f, 0.150f, 0.128f, 2.7f}}, {{-0.44f, 0.80f, 0.165f, 0.185f, 0.176f, 3.0f}},
    {{-0.29f, 0.77f, 0.196f, 0.262f, 0.200f, 2.6f}}, {{-0.13f, 0.735f, 0.226f, 0.294f, 0.222f, 2.2f}}, {{0.03f, 0.725f, 0.236f, 0.292f, 0.216f, 2.1f}},
    {{0.17f, 0.725f, 0.246f, 0.268f, 0.188f, 2.1f}}, {{0.29f, 0.725f, 0.256f, 0.258f, 0.160f, 2.f}}, {{0.40f, 0.72f, 0.205f, 0.242f, 0.140f, 2.f}},
    {{0.49f, 0.70f, 0.145f, 0.190f, 0.110f, 2.f}}, {{0.55f, 0.685f, 0.08f, 0.10f, 0.06f, 2.f}},
};
static const Row4 COW_NECK[4] = {
    {{0.f, 0.150f, 0.235f, 0.104f}}, {{0.35f, 0.122f, 0.190f, 0.086f}}, {{0.7f, 0.102f, 0.140f, 0.076f}}, {{1.0f, 0.086f, 0.095f, 0.074f}},
};
static const Row5 COW_FORE[13] = {
    {{0.f, 0.060f, 0.055f, 0.070f, 0.085f}}, {{0.5f, 0.064f, 0.052f, 0.066f, 0.092f}}, {{1.f, 0.054f, 0.044f, 0.056f, 0.066f}}, {{1.25f, 0.048f, 0.040f, 0.052f, 0.050f}},
    {{1.6f, 0.036f, 0.032f, 0.037f, 0.035f}}, {{1.88f, 0.034f, 0.031f, 0.036f, 0.031f}}, {{2.f, 0.036f, 0.033f, 0.039f, 0.032f}},
    {{2.2f, 0.027f, 0.025f, 0.028f, 0.029f}}, {{2.5f, 0.023f, 0.022f, 0.024f, 0.028f}}, {{2.8f, 0.025f, 0.024f, 0.025f, 0.029f}},
    {{3.f, 0.032f, 0.031f, 0.029f, 0.034f}}, {{3.3f, 0.028f, 0.027f, 0.028f, 0.028f}}, {{3.62f, 0.034f, 0.033f, 0.034f, 0.032f}},
};
static const Row5 COW_HIND[13] = {
    {{0.f, 0.080f, 0.050f, 0.110f, 0.115f}}, {{0.45f, 0.086f, 0.055f, 0.108f, 0.145f}}, {{1.f, 0.062f, 0.048f, 0.062f, 0.105f}}, {{1.3f, 0.050f, 0.041f, 0.052f, 0.072f}},
    {{1.65f, 0.034f, 0.030f, 0.036f, 0.042f}}, {{1.9f, 0.033f, 0.030f, 0.035f, 0.040f}}, {{2.05f, 0.033f, 0.031f, 0.036f, 0.042f}},
    {{2.2f, 0.027f, 0.025f, 0.029f, 0.032f}}, {{2.5f, 0.023f, 0.022f, 0.025f, 0.028f}}, {{2.8f, 0.024f, 0.023f, 0.025f, 0.028f}},
    {{3.f, 0.031f, 0.030f, 0.029f, 0.033f}}, {{3.3f, 0.027f, 0.026f, 0.027f, 0.027f}}, {{3.62f, 0.033f, 0.032f, 0.033f, 0.031f}},
};
/// at (ahead, up, out), half sizes, tipped, melted, raised, lean.
static const BeastLump COW_LUMPS[] = {
    // The hips' points, the seat bones beside the tail, the hollow before the hip.
    {{{-0.375f, 0.930f, 0.150f}}, {{0.060f, 0.045f, 0.055f}}, 0.f, 0.f, 0.022f, 0.f}, {{{-0.590f, 0.850f, 0.080f}}, {{0.045f, 0.045f, 0.045f}}, 0.f, 0.f, 0.016f, 0.f},
    {{{-0.255f, 0.860f, 0.165f}}, {{0.090f, 0.075f, 0.080f}}, 0.f, 0.f, -0.020f, 0.f}, {{{-0.480f, 0.955f, 0.070f}}, {{0.090f, 0.050f, 0.050f}}, 0.f, 0.f, -0.010f, 0.f},
    // The dewlap: a thin fold from the throat down between the forelegs.
    {{{0.500f, 0.660f, 0.f}}, {{0.150f, 0.105f, 0.025f}}, -52.f, 0.045f, 0.f, 0.f}, {{{0.440f, 0.530f, 0.f}}, {{0.085f, 0.075f, 0.030f}}, -20.f, 0.050f, 0.f, 0.f},
    // The udder, its two halves, and four teats.
    {{{-0.335f, 0.475f, 0.045f}}, {{0.130f, 0.095f, 0.074f}}, 6.f, 0.040f, 0.f, 0.f}, {{{-0.275f, 0.388f, 0.054f}}, {{0.014f, 0.032f, 0.014f}}, 0.f, 0.012f, 0.f, 0.f},
    {{{-0.370f, 0.386f, 0.048f}}, {{0.014f, 0.032f, 0.014f}}, 0.f, 0.012f, 0.f, 0.f},
};
static const Row5 COW_COAT[2] = {{{0.0f, 0.10f, 0.09f, 3.0f, 0.0012f}}, {{0.62f, 1.06f, 0.f, 0.10f, 0.012f}}};
static const Row5 COW_RINGS[] = {
    {{0.f, .165f, -.14f, .176f, 2.2f}}, {{.1f, .188f, -.215f, .222f, 2.4f}}, {{.22f, .184f, -.268f, .238f, 2.5f}}, {{.36f, .168f, -.270f, .232f, 2.5f}},
    {{.5f, .146f, -.238f, .194f, 2.5f}}, {{.64f, .130f, -.204f, .162f, 2.6f}}, {{.78f, .122f, -.190f, .158f, 2.7f}}, {{.9f, .118f, -.184f, .170f, 2.7f}},
    {{.965f, .100f, -.160f, .156f, 2.5f}}, {{1.f, .058f, -.112f, .116f, 2.2f}},
};
static const Row7 COW_FACE[5] = {
    {{0.24f, -0.13f, 0.18f, 0.15f, 0.12f, 0.06f, 0.012f}}, {{0.35f, 0.115f, 0.165f, 0.09f, 0.045f, 0.05f, 0.016f}}, {{0.55f, 0.03f, 0.14f, 0.13f, 0.06f, 0.05f, -0.010f}},
    {{0.03f, 0.150f, 0.f, 0.06f, 0.05f, 0.12f, 0.030f}}, {{0.25f, 0.175f, 0.f, 0.14f, 0.05f, 0.08f, -0.008f}},
};
static const Row2 COW_LIPS[] = {
    {{.68f, -.108f}}, {{.76f, -.104f}}, {{.86f, -.100f}}, {{.95f, -.094f}}, {{1.005f, -.084f}},
};
/// A leaf that hangs level, broadest in its middle.
static const Row2 LEAF[6] = {{{0.f, 0.42f}}, {{0.20f, 0.80f}}, {{0.45f, 1.0f}}, {{0.68f, 0.88f}}, {{0.88f, 0.50f}}, {{1.0f, 0.18f}}};
static const BeastHorn COW_HORNS[1] = {{.root = {{0.030f, 0.115f, 0.140f}}, .way = {{1.f, 0.05f, 0.04f}}, .bend = {{-0.52f, -0.10f, 0.72f}}, .long_ = 0.44f, .thick = 0.056f, .tines = {0}}};
#define COW_SKULL {.long_ = 0.350f, .down = 50.f, .rings = ROWS(Row5, COW_RINGS), .eye = {{0.355f, 0.055f, 0.62f}}, .ball = 0.050f, .looks = {{74.f, 4.f, 12.f}}, .lids = {{0.92f, 0.56f, 0.46f}}, \
    .ear = {{0.085f, 0.085f, 0.170f}}, .ear_size = {0.44f, 0.115f}, .ear_way = {{84.f, 14.f, 14.f}}, .ear_shape = ROWS(Row2, LEAF), .nose = {0.975f, 0.004f, 0.128f, 0.082f}, \
    .nostril = {0.992f, 0.022f, 0.092f, 0.025f}, .lips = ROWS(Row2, COW_LIPS), .hinge = {0.15f, -0.07f}, .lumps = ROWS(Row7, COW_FACE), .fang = 0.f, .whisk = 0.f, .coat = {0}}
#define COW_LEGS .fore = {{{0.25f, 0.945f, 0.075f}}, {{0.455f, 0.610f, 0.125f}}, {{0.300f, 0.490f, 0.130f}}, {{0.325f, 0.275f, 0.105f}}, {{0.323f, 0.108f, 0.100f}}, {{0.375f, 0.020f, 0.100f}}}, \
    .hind = {{{-0.455f, 0.760f, 0.115f}}, {{-0.330f, 0.540f, 0.150f}}, {{-0.530f, 0.355f, 0.110f}}, {{-0.515f, 0.112f, 0.105f}}, {{-0.460f, 0.020f, 0.105f}}}
const BeastKind beast_COW = {.name = "cow", .height = 1.4, .foot = {FOOT_CLOVEN, 0.036f, 0.f, 0.f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, COW_BACK), COW_LEGS,
    .tail = ROWS(V3, COW_TAIL), .trunk = ROWS(Row6, COW_TRUNK), .neck = ROWS(Row4, COW_NECK), .fore_r = ROWS(Row5, COW_FORE), .hind_r = ROWS(Row5, COW_HIND), .flesh = &beast_KINDS[7],
    .horns = ROWS(BeastHorn, COW_HORNS), .coat = ROWS(Row5, COW_COAT), .mane = 0.f, .gait = "trot", .brush = 0.16f, .bushy = 0.030f, .shows = 0.55f, .skull = COW_SKULL, .lumps = ROWS(BeastLump, COW_LUMPS)};

// One bred to pull: all of him is before. A crest of muscle over the shoulders, a neck as deep as the chest, long horns.
static const Row6 OX_TRUNK[11] = {
    {{-0.600f, 0.82f, 0.075f, 0.10f, 0.070f, 2.2f}}, {{-0.54f, 0.81f, 0.130f, 0.150f, 0.128f, 2.5f}}, {{-0.43f, 0.79f, 0.168f, 0.175f, 0.178f, 2.7f}},
    {{-0.29f, 0.765f, 0.190f, 0.200f, 0.190f, 2.6f}}, {{-0.13f, 0.740f, 0.216f, 0.240f, 0.208f, 2.3f}}, {{0.03f, 0.735f, 0.236f, 0.280f, 0.218f, 2.2f}},
    {{0.17f, 0.735f, 0.256f, 0.290f, 0.214f, 2.1f}}, {{0.29f, 0.735f, 0.268f, 0.285f, 0.196f, 2.f}}, {{0.40f, 0.73f, 0.235f, 0.270f, 0.174f, 2.f}},
    {{0.50f, 0.71f, 0.170f, 0.215f, 0.138f, 2.f}}, {{0.57f, 0.695f, 0.09f, 0.11f, 0.07f, 2.f}},
};
static const Row4 OX_NECK[4] = {
    {{0.f, 0.205f, 0.265f, 0.150f}}, {{0.35f, 0.180f, 0.220f, 0.132f}}, {{0.7f, 0.135f, 0.165f, 0.108f}}, {{1.0f, 0.096f, 0.110f, 0.088f}},
};
static const Row5 OX_FORE[13] = {
    {{0.f, 0.078f, 0.066f, 0.090f, 0.105f}}, {{0.5f, 0.082f, 0.062f, 0.086f, 0.112f}}, {{1.f, 0.066f, 0.052f, 0.068f, 0.080f}}, {{1.25f, 0.058f, 0.047f, 0.062f, 0.058f}},
    {{1.6f, 0.042f, 0.037f, 0.043f, 0.041f}}, {{1.88f, 0.039f, 0.036f, 0.041f, 0.036f}}, {{2.f, 0.041f, 0.038f, 0.044f, 0.037f}},
    {{2.2f, 0.032f, 0.030f, 0.033f, 0.034f}}, {{2.5f, 0.028f, 0.027f, 0.029f, 0.032f}}, {{2.8f, 0.030f, 0.029f, 0.030f, 0.034f}},
    {{3.f, 0.037f, 0.036f, 0.034f, 0.039f}}, {{3.3f, 0.033f, 0.032f, 0.033f, 0.033f}}, {{3.62f, 0.039f, 0.038f, 0.039f, 0.037f}},
};
static const BeastLump OX_LUMPS[] = {
    // The hump of muscle over the shoulders, the crest behind the poll.
    {{{0.235f, 0.985f, 0.f}}, {{0.170f, 0.085f, 0.075f}}, 0.f, 0.090f, 0.f, 0.30f}, {{{0.500f, 1.010f, 0.f}}, {{0.150f, 0.070f, 0.060f}}, -8.f, 0.070f, 0.f, 0.25f},
    {{{-0.375f, 0.925f, 0.145f}}, {{0.060f, 0.045f, 0.055f}}, 0.f, 0.f, 0.012f, 0.f}, {{{-0.255f, 0.850f, 0.165f}}, {{0.090f, 0.070f, 0.080f}}, 0.f, 0.f, -0.012f, 0.f},
    {{{0.505f, 0.610f, 0.f}}, {{0.165f, 0.130f, 0.028f}}, -50.f, 0.050f, 0.f, 0.f}, {{{0.430f, 0.470f, 0.f}}, {{0.105f, 0.090f, 0.034f}}, -22.f, 0.060f, 0.f, 0.f},
    // His sheath.
    {{{-0.170f, 0.470f, 0.f}}, {{0.105f, 0.036f, 0.036f}}, 8.f, 0.055f, 0.f, 0.f},
};
static const BeastHorn OX_HORNS[1] = {{.root = {{0.030f, 0.110f, 0.145f}}, .way = {{1.f, 0.26f, -0.10f}}, .bend = {{-0.42f, -0.46f, 0.72f}}, .long_ = 1.12f, .thick = 0.086f, .tines = {0}}};
static const Row5 OX_COAT[4] = {{{0.0f, 0.10f, 0.09f, 3.0f, 0.0016f}}, {{0.62f, 1.06f, 0.f, 0.13f, 0.020f}}, {{0.50f, 0.98f, 0.f, 0.22f, 0.010f}}, {{0.52f, 0.62f, 0.f, 0.20f, 0.008f}}};
const BeastKind beast_OX = {.name = "ox", .height = 1.55, .foot = {FOOT_CLOVEN, 0.042f, 0.f, 0.f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, COW_BACK), COW_LEGS,
    .tail = ROWS(V3, COW_TAIL), .trunk = ROWS(Row6, OX_TRUNK), .neck = ROWS(Row4, OX_NECK), .fore_r = ROWS(Row5, OX_FORE), .hind_r = ROWS(Row5, COW_HIND), .flesh = &beast_KINDS[7],
    .horns = ROWS(BeastHorn, OX_HORNS), .coat = ROWS(Row5, OX_COAT), .mane = 0.f, .gait = "trot", .brush = 0.16f, .bushy = 0.032f, .shows = 0.9f, .skull = COW_SKULL, .lumps = ROWS(BeastLump, OX_LUMPS)};

// ------------------------------------------------------------------ sheep and ram
// Under the fleece a small deep body on thin legs; the fleece makes a barrel of it, and ends at the cheeks and over the knees.
static const BackAt SHEEP_BACK[7] = {
    {"pelvis", {{-0.36f, 0.84f}}}, {"spine_01", {{-0.20f, 0.86f}}}, {"spine_02", {{-0.02f, 0.86f}}}, {"spine_03", {{0.15f, 0.85f}}}, {"neck_01", {{0.35f, 0.83f}}},
    {"neck_02", {{0.475f, 0.945f}}}, {"head", {{0.565f, 1.075f}}},
};
static const V3 SHEEP_TAIL[4] = {{{-0.560f, 0.850f, 0.036f}}, {{-0.605f, 0.775f, 0.036f}}, {{-0.620f, 0.685f, 0.030f}}, {{-0.625f, 0.600f, 0.014f}}};
static const Row6 SHEEP_TRUNK[11] = {
    {{-0.590f, 0.780f, 0.06f, 0.09f, 0.06f, 2.f}}, {{-0.53f, 0.780f, 0.105f, 0.125f, 0.105f, 2.3f}}, {{-0.42f, 0.775f, 0.130f, 0.160f, 0.138f, 2.5f}},
    {{-0.27f, 0.755f, 0.150f, 0.190f, 0.158f, 2.4f}}, {{-0.11f, 0.735f, 0.166f, 0.215f, 0.168f, 2.2f}}, {{0.04f, 0.730f, 0.172f, 0.215f, 0.160f, 2.1f}},
    {{0.17f, 0.730f, 0.180f, 0.205f, 0.144f, 2.f}}, {{0.28f, 0.730f, 0.190f, 0.200f, 0.126f, 2.f}}, {{0.37f, 0.725f, 0.170f, 0.180f, 0.110f, 2.f}},
    {{0.445f, 0.720f, 0.125f, 0.135f, 0.088f, 2.f}}, {{0.495f, 0.715f, 0.07f, 0.07f, 0.050f, 2.f}},
};
static const Row4 SHEEP_NECK[4] = {
    {{0.f, 0.130f, 0.170f, 0.096f}}, {{0.33f, 0.110f, 0.140f, 0.084f}}, {{0.66f, 0.096f, 0.115f, 0.076f}}, {{1.0f, 0.078f, 0.088f, 0.066f}},
};
static const Row5 SHEEP_FORE[13] = {
    {{0.f, 0.050f, 0.045f, 0.058f, 0.072f}}, {{0.5f, 0.052f, 0.043f, 0.055f, 0.076f}}, {{1.f, 0.045f, 0.038f, 0.046f, 0.054f}}, {{1.25f, 0.041f, 0.035f, 0.043f, 0.042f}},
    {{1.6f, 0.031f, 0.028f, 0.032f, 0.031f}}, {{1.88f, 0.029f, 0.027f, 0.030f, 0.028f}}, {{2.f, 0.031f, 0.029f, 0.032f, 0.029f}},
    {{2.2f, 0.024f, 0.023f, 0.025f, 0.026f}}, {{2.5f, 0.021f, 0.020f, 0.021f, 0.024f}}, {{2.8f, 0.022f, 0.021f, 0.022f, 0.025f}},
    {{3.f, 0.027f, 0.026f, 0.025f, 0.030f}}, {{3.3f, 0.023f, 0.022f, 0.023f, 0.023f}}, {{3.62f, 0.028f, 0.027f, 0.028f, 0.026f}},
};
static const Row5 SHEEP_HIND[13] = {
    {{0.f, 0.072f, 0.046f, 0.105f, 0.105f}}, {{0.45f, 0.078f, 0.052f, 0.100f, 0.130f}}, {{1.f, 0.054f, 0.043f, 0.054f, 0.092f}}, {{1.3f, 0.045f, 0.037f, 0.045f, 0.063f}},
    {{1.65f, 0.030f, 0.027f, 0.031f, 0.036f}}, {{1.9f, 0.027f, 0.025f, 0.029f, 0.033f}}, {{2.05f, 0.027f, 0.025f, 0.030f, 0.034f}},
    {{2.2f, 0.024f, 0.023f, 0.026f, 0.029f}}, {{2.5f, 0.021f, 0.020f, 0.022f, 0.025f}}, {{2.8f, 0.021f, 0.020f, 0.022f, 0.025f}},
    {{3.f, 0.026f, 0.025f, 0.025f, 0.029f}}, {{3.3f, 0.022f, 0.021f, 0.022f, 0.022f}}, {{3.62f, 0.027f, 0.026f, 0.027f, 0.025f}},
};
static const Row5 SHEEP_COAT[] = {
    {{-.35f, .84f, .05f, .36f, .080f}}, {{-.10f, .86f, .05f, .38f, .080f}}, {{.15f, .86f, .05f, .36f, .080f}}, {{-.25f, .66f, .10f, .36f, .080f}},
    {{.05f, .60f, .10f, .38f, .078f}}, {{.33f, .72f, .08f, .32f, .076f}}, {{.45f, .86f, .04f, .27f, .074f}}, {{.45f, .68f, .03f, .26f, .074f}},
    {{-.45f, .66f, .10f, .27f, .076f}}, {{-.60f, .72f, 0.f, .18f, .036f}}, {{.52f, .99f, .03f, .18f, .046f}}, {{.27f, .56f, .10f, .16f, .030f}},
    {{-.36f, .52f, .12f, .16f, .030f}}, {{0.f, .10f, .09f, 3.0f, .0016f}},
};
static const Row5 SHEEP_RINGS[10] = {
    {{0.f, 0.150f, -0.150f, 0.145f, 2.1f}}, {{0.11f, 0.180f, -0.225f, 0.188f, 2.2f}}, {{0.24f, 0.186f, -0.262f, 0.200f, 2.3f}}, {{0.37f, 0.178f, -0.246f, 0.184f, 2.4f}},
    {{0.50f, 0.164f, -0.205f, 0.146f, 2.4f}}, {{0.63f, 0.150f, -0.166f, 0.118f, 2.4f}}, {{0.76f, 0.134f, -0.148f, 0.106f, 2.3f}},
    {{0.88f, 0.108f, -0.134f, 0.100f, 2.2f}}, {{0.955f, 0.078f, -0.114f, 0.082f, 2.1f}}, {{0.992f, 0.040f, -0.078f, 0.054f, 2.f}},
};
static const Row2 SHEEP_LIPS[5] = {{{0.72f, -0.066f}}, {{0.79f, -0.063f}}, {{0.88f, -0.058f}}, {{0.95f, -0.050f}}, {{0.998f, -0.042f}}};
static const Row7 SHEEP_FACE[4] = {
    {{0.25f, -0.12f, 0.165f, 0.14f, 0.12f, 0.06f, 0.012f}}, {{0.46f, -0.030f, 0.145f, 0.15f, 0.035f, 0.05f, 0.010f}}, {{0.375f, 0.135f, 0.130f, 0.10f, 0.040f, 0.06f, 0.016f}},
    {{0.60f, 0.005f, 0.110f, 0.10f, 0.05f, 0.04f, -0.010f}},
};
/// Wool on the poll and the cheeks.
static const Row5 SHEEP_POLL[2] = {{{0.06f, 0.13f, 0.03f, 0.30f, 0.190f}}, {{0.02f, -0.10f, 0.14f, 0.27f, 0.170f}}};
#define SHEEP_SKULL(poll) {.long_ = 0.330f, .down = 44.f, .rings = ROWS(Row5, SHEEP_RINGS), .eye = {{0.385f, 0.078f, 0.66f}}, .ball = 0.056f, .looks = {{68.f, 6.f, 14.f}}, .lids = {{0.92f, 0.54f, 0.44f}}, \
    .ear = {{0.10f, 0.080f, 0.150f}}, .ear_size = {0.40f, 0.092f}, .ear_way = {{96.f, 12.f, 20.f}}, .ear_shape = ROWS(Row2, LEAF), .nose = {0.968f, 0.010f, 0.048f, 0.040f}, \
    .nostril = {0.984f, 0.014f, 0.036f, 0.016f}, .lips = ROWS(Row2, SHEEP_LIPS), .hinge = {0.15f, -0.07f}, .lumps = ROWS(Row7, SHEEP_FACE), .fang = 0.f, .whisk = 0.f, .coat = poll}
#define SHEEP_LEGS .fore = {{{0.24f, 0.945f, 0.060f}}, {{0.405f, 0.635f, 0.098f}}, {{0.270f, 0.510f, 0.108f}}, {{0.290f, 0.290f, 0.094f}}, {{0.288f, 0.118f, 0.092f}}, {{0.335f, 0.018f, 0.092f}}}, \
    .hind = {{{-0.425f, 0.745f, 0.090f}}, {{-0.300f, 0.545f, 0.120f}}, {{-0.480f, 0.350f, 0.098f}}, {{-0.468f, 0.122f, 0.094f}}, {{-0.418f, 0.018f, 0.094f}}}
const BeastKind beast_SHEEP = {.name = "sheep", .height = 0.72, .foot = {FOOT_CLOVEN, 0.032f, 0.f, 0.f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, SHEEP_BACK), SHEEP_LEGS,
    .tail = ROWS(V3, SHEEP_TAIL), .trunk = ROWS(Row6, SHEEP_TRUNK), .neck = ROWS(Row4, SHEEP_NECK), .fore_r = ROWS(Row5, SHEEP_FORE), .hind_r = ROWS(Row5, SHEEP_HIND),
    .coat = ROWS(Row5, SHEEP_COAT), .mane = 0.f, .gait = "trot", .brush = 0.f, .bushy = 0.f, .cover = HIDE_WOOL, .shows = 0.f, .skull = SHEEP_SKULL(ROWS(Row5, SHEEP_POLL))};
static const BeastHorn RAM_HORNS[1] = {{.root = {{0.130f, 0.150f, 0.095f}}, .way = {{0.62f, -0.90f, -0.02f}}, .bend = {{0.46f, 0.69f, -0.72f}}, .long_ = 2.10f, .thick = 0.145f, .tines = {0}, .coil = 1.30f}};
const BeastKind beast_RAM = {.name = "ram", .height = 0.85, .foot = {FOOT_CLOVEN, 0.034f, 0.f, 0.f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, SHEEP_BACK), SHEEP_LEGS,
    .tail = ROWS(V3, SHEEP_TAIL), .trunk = ROWS(Row6, SHEEP_TRUNK), .neck = ROWS(Row4, SHEEP_NECK), .fore_r = ROWS(Row5, SHEEP_FORE), .hind_r = ROWS(Row5, SHEEP_HIND), .horns = ROWS(BeastHorn, RAM_HORNS),
    .coat = ROWS(Row5, SHEEP_COAT), .mane = 0.f, .gait = "trot", .brush = 0.f, .bushy = 0.f, .cover = HIDE_WOOL, .shows = 0.f, .skull = SHEEP_SKULL(ROWS(Row5, SHEEP_POLL))};

// ------------------------------------------------------------------ goat
static const BackAt GOAT_BACK[7] = {
    {"pelvis", {{-0.32f, 0.86f}}}, {"spine_01", {{-0.16f, 0.88f}}}, {"spine_02", {{0.00f, 0.875f}}}, {"spine_03", {{0.15f, 0.86f}}}, {"neck_01", {{0.33f, 0.84f}}},
    {"neck_02", {{0.46f, 0.99f}}}, {"head", {{0.555f, 1.155f}}},
};
static const Row6 GOAT_TRUNK[11] = {
    {{-0.530f, 0.800f, 0.06f, 0.09f, 0.055f, 2.f}}, {{-0.48f, 0.800f, 0.105f, 0.125f, 0.096f, 2.2f}}, {{-0.38f, 0.790f, 0.135f, 0.160f, 0.128f, 2.3f}},
    {{-0.25f, 0.765f, 0.155f, 0.195f, 0.145f, 2.2f}}, {{-0.10f, 0.745f, 0.170f, 0.215f, 0.152f, 2.1f}}, {{0.04f, 0.740f, 0.170f, 0.215f, 0.148f, 2.f}},
    {{0.17f, 0.740f, 0.185f, 0.210f, 0.136f, 2.f}}, {{0.28f, 0.740f, 0.200f, 0.200f, 0.120f, 2.f}}, {{0.36f, 0.735f, 0.170f, 0.180f, 0.106f, 2.f}},
    {{0.425f, 0.730f, 0.125f, 0.135f, 0.086f, 2.f}}, {{0.475f, 0.725f, 0.07f, 0.07f, 0.050f, 2.f}},
};
static const V3 GOAT_TAIL[4] = {{{-0.495f, 0.880f, 0.030f}}, {{-0.545f, 0.910f, 0.030f}}, {{-0.590f, 0.950f, 0.020f}}, {{-0.620f, 0.985f, 0.006f}}};
static const Row4 GOAT_NECK[4] = {
    {{0.f, 0.128f, 0.170f, 0.088f}}, {{0.33f, 0.104f, 0.136f, 0.072f}}, {{0.66f, 0.090f, 0.104f, 0.062f}}, {{1.0f, 0.074f, 0.080f, 0.056f}},
};
static const Row5 GOAT_RINGS[9] = {
    {{0.f, 0.145f, -0.150f, 0.132f, 2.f}}, {{0.12f, 0.186f, -0.225f, 0.176f, 2.1f}}, {{0.26f, 0.190f, -0.256f, 0.192f, 2.2f}}, {{0.40f, 0.166f, -0.236f, 0.174f, 2.3f}},
    {{0.53f, 0.132f, -0.198f, 0.134f, 2.3f}}, {{0.68f, 0.112f, -0.166f, 0.108f, 2.3f}}, {{0.82f, 0.100f, -0.150f, 0.096f, 2.2f}},
    {{0.93f, 0.082f, -0.132f, 0.084f, 2.1f}}, {{0.988f, 0.046f, -0.094f, 0.058f, 2.f}},
};
static const Row2 GOAT_LIPS[5] = {{{0.70f, -0.078f}}, {{0.77f, -0.073f}}, {{0.87f, -0.066f}}, {{0.945f, -0.058f}}, {{0.997f, -0.050f}}};
static const Row7 GOAT_FACE[4] = {
    {{0.25f, -0.12f, 0.165f, 0.14f, 0.12f, 0.06f, 0.012f}}, {{0.46f, -0.030f, 0.155f, 0.16f, 0.030f, 0.06f, 0.010f}}, {{0.37f, 0.145f, 0.135f, 0.10f, 0.040f, 0.06f, 0.016f}},
    {{0.60f, 0.015f, 0.115f, 0.10f, 0.04f, 0.04f, -0.012f}},
};
static const BeastHorn GOAT_HORNS[1] = {{.root = {{0.175f, 0.175f, 0.060f}}, .way = {{0.20f, -0.05f, 1.0f}}, .bend = {{0.34f, -1.30f, -0.52f}}, .long_ = 0.92f, .thick = 0.070f, .tines = {0}}};
static const Row5 GOAT_COAT[6] = {
    {{-0.05f, 0.94f, 0.f, 0.40f, 0.010f}}, {{0.35f, 0.70f, 0.04f, 0.24f, 0.014f}}, {{-0.40f, 0.64f, 0.10f, 0.18f, 0.016f}}, {{0.00f, 0.55f, 0.05f, 0.30f, 0.014f}},
    {{-0.57f, 0.93f, 0.f, 0.10f, 0.016f}}, {{0.0f, 0.10f, 0.09f, 3.0f, 0.0030f}},
};
/// The two small lobes that hang from a throat, and a shaggy one's knees.
static const BeastLump GOAT_LUMPS[] = {{{{-0.255f, 0.560f, 0.030f}}, {{0.060f, 0.050f, 0.042f}}, 10.f, 0.035f, 0.f, 0.f}};
const BeastKind beast_GOAT = {.name = "goat", .height = 0.75, .foot = {FOOT_CLOVEN, 0.030f, 0.f, 0.f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, GOAT_BACK),
    .fore = {{{0.24f, 0.950f, 0.055f}}, {{0.400f, 0.645f, 0.092f}}, {{0.262f, 0.520f, 0.102f}}, {{0.290f, 0.295f, 0.086f}}, {{0.288f, 0.120f, 0.084f}}, {{0.332f, 0.018f, 0.084f}}},
    .hind = {{{-0.390f, 0.765f, 0.082f}}, {{-0.270f, 0.560f, 0.112f}}, {{-0.450f, 0.362f, 0.090f}}, {{-0.436f, 0.124f, 0.086f}}, {{-0.388f, 0.018f, 0.086f}}},
    .tail = ROWS(V3, GOAT_TAIL), .trunk = ROWS(Row6, GOAT_TRUNK), .neck = ROWS(Row4, GOAT_NECK), .fore_r = ROWS(Row5, SHEEP_FORE), .hind_r = ROWS(Row5, SHEEP_HIND), .flesh = &beast_KINDS[7],
    .horns = ROWS(BeastHorn, GOAT_HORNS), .coat = ROWS(Row5, GOAT_COAT), .mane = 0.f, .gait = "trot", .brush = 0.f, .bushy = 0.f, .shows = 0.7f, .lumps = ROWS(BeastLump, GOAT_LUMPS),
    .skull = {.long_ = 0.325f, .down = 40.f, .rings = ROWS(Row5, GOAT_RINGS), .eye = {{0.385f, 0.078f, 0.66f}}, .ball = 0.056f, .looks = {{68.f, 6.f, 16.f}}, .lids = {{0.92f, 0.55f, 0.44f}},
        .ear = {{0.10f, 0.095f, 0.140f}}, .ear_size = {0.46f, 0.095f}, .ear_way = {{82.f, 10.f, 20.f}}, .ear_shape = ROWS(Row2, LEAF), .nose = {0.968f, 0.006f, 0.050f, 0.042f},
        .nostril = {0.985f, 0.012f, 0.037f, 0.016f}, .lips = ROWS(Row2, GOAT_LIPS), .hinge = {0.15f, -0.07f}, .lumps = ROWS(Row7, GOAT_FACE), .fang = 0.f, .whisk = 0.f, .coat = {0}, .beard = 0.62f}};

// ------------------------------------------------------------------ pig
// A long barrel that hangs low between short legs, hams behind, hardly a neck, jowls, and a disc of a nose.
static const BackAt PIG_BACK[7] = {
    {"pelvis", {{-0.52f, 0.76f}}}, {"spine_01", {{-0.32f, 0.81f}}}, {"spine_02", {{-0.08f, 0.83f}}}, {"spine_03", {{0.15f, 0.81f}}}, {"neck_01", {{0.40f, 0.75f}}},
    {"neck_02", {{0.535f, 0.745f}}}, {"head", {{0.650f, 0.750f}}},
};
/// It goes round once and ends down.
static const V3 PIG_TAIL[8] = {
    {{-0.795f, 0.790f, 0.022f}}, {{-0.850f, 0.770f, 0.016f}}, {{-0.890f, 0.790f, 0.013f}}, {{-0.895f, 0.835f, 0.012f}}, {{-0.858f, 0.850f, 0.011f}}, {{-0.835f, 0.815f, 0.010f}}, {{-0.860f, 0.765f, 0.009f}},
    {{-0.900f, 0.735f, 0.005f}},
};
static const Row6 PIG_TRUNK[11] = {
    {{-0.830f, 0.640f, 0.08f, 0.11f, 0.08f, 2.f}}, {{-0.77f, 0.645f, 0.150f, 0.180f, 0.150f, 2.2f}}, {{-0.62f, 0.650f, 0.205f, 0.225f, 0.215f, 2.4f}},
    {{-0.42f, 0.640f, 0.246f, 0.270f, 0.232f, 2.4f}}, {{-0.19f, 0.620f, 0.280f, 0.310f, 0.242f, 2.3f}}, {{0.04f, 0.615f, 0.282f, 0.312f, 0.238f, 2.2f}},
    {{0.23f, 0.620f, 0.262f, 0.290f, 0.220f, 2.2f}}, {{0.38f, 0.630f, 0.232f, 0.262f, 0.196f, 2.1f}}, {{0.50f, 0.645f, 0.190f, 0.220f, 0.166f, 2.f}},
    {{0.58f, 0.660f, 0.135f, 0.160f, 0.126f, 2.f}}, {{0.64f, 0.670f, 0.07f, 0.09f, 0.07f, 2.f}},
};
static const Row4 PIG_NECK[3] = {{{0.f, 0.112f, 0.235f, 0.172f}}, {{0.5f, 0.118f, 0.215f, 0.166f}}, {{1.0f, 0.110f, 0.155f, 0.132f}}};
static const Row5 PIG_FORE[11] = {
    {{0.f, 0.086f, 0.070f, 0.096f, 0.105f}}, {{0.5f, 0.080f, 0.064f, 0.084f, 0.105f}}, {{1.f, 0.064f, 0.053f, 0.064f, 0.072f}}, {{1.3f, 0.054f, 0.047f, 0.054f, 0.054f}},
    {{1.7f, 0.040f, 0.037f, 0.041f, 0.041f}}, {{2.f, 0.039f, 0.037f, 0.041f, 0.040f}}, {{2.3f, 0.032f, 0.030f, 0.032f, 0.034f}}, {{2.7f, 0.032f, 0.030f, 0.032f, 0.035f}},
    {{3.f, 0.037f, 0.036f, 0.035f, 0.041f}}, {{3.3f, 0.032f, 0.031f, 0.032f, 0.032f}}, {{3.62f, 0.037f, 0.036f, 0.035f, 0.034f}},
};
static const Row5 PIG_HIND[11] = {
    {{0.f, 0.116f, 0.062f, 0.160f, 0.155f}}, {{0.5f, 0.122f, 0.072f, 0.155f, 0.175f}}, {{1.f, 0.086f, 0.060f, 0.088f, 0.126f}}, {{1.35f, 0.060f, 0.049f, 0.061f, 0.078f}},
    {{1.7f, 0.041f, 0.037f, 0.042f, 0.047f}}, {{2.f, 0.037f, 0.035f, 0.039f, 0.045f}}, {{2.3f, 0.031f, 0.030f, 0.033f, 0.037f}}, {{2.7f, 0.030f, 0.029f, 0.032f, 0.036f}},
    {{3.f, 0.036f, 0.035f, 0.035f, 0.041f}}, {{3.3f, 0.031f, 0.031f, 0.031f, 0.031f}}, {{3.62f, 0.036f, 0.035f, 0.034f, 0.033f}},
};
static const Row5 PIG_COAT[1] = {{{0.0f, 0.10f, 0.09f, 3.0f, 0.0010f}}};
static const Row5 PIG_RINGS[] = {
    {{0.f, .210f, -.250f, .205f, 2.f}}, {{.11f, .262f, -.340f, .262f, 2.f}}, {{.25f, .256f, -.372f, .276f, 2.1f}}, {{.38f, .210f, -.338f, .246f, 2.2f}},
    {{.50f, .160f, -.284f, .196f, 2.4f}}, {{.63f, .134f, -.238f, .160f, 2.6f}}, {{.78f, .122f, -.198f, .138f, 2.6f}}, {{.91f, .116f, -.162f, .124f, 2.4f}},
    {{.985f, .110f, -.120f, .110f, 2.1f}},
};
static const Row2 PIG_EAR[6] = {{{0.f, 0.70f}}, {{0.20f, 0.95f}}, {{0.42f, 1.0f}}, {{0.66f, 0.80f}}, {{0.86f, 0.44f}}, {{1.0f, 0.14f}}};
static const Row2 PIG_LIPS[5] = {{{0.52f, -0.156f}}, {{0.62f, -0.150f}}, {{0.76f, -0.128f}}, {{0.88f, -0.112f}}, {{0.975f, -0.100f}}};
static const Row7 PIG_FACE[7] = {
    // The jowl, the cheek, the brow, folds over the nose.
    {{0.24f, -0.24f, 0.215f, 0.17f, 0.13f, 0.10f, 0.046f}}, {{0.40f, -0.030f, 0.215f, 0.17f, 0.090f, 0.10f, 0.022f}}, {{0.37f, 0.165f, 0.150f, 0.12f, 0.070f, 0.09f, 0.024f}},
    {{0.54f, 0.045f, 0.155f, 0.11f, 0.070f, 0.06f, -0.014f}}, {{0.56f, 0.150f, 0.f, 0.06f, 0.07f, 0.12f, -0.012f}}, {{0.78f, 0.110f, 0.f, 0.05f, 0.05f, 0.10f, 0.008f}},
    {{0.87f, 0.115f, 0.f, 0.030f, 0.04f, 0.10f, -0.009f}},
};
/// The ham's fold before the stifle.
static const BeastLump PIG_LUMPS[] = {{{{-0.450f, 0.440f, 0.160f}}, {{0.050f, 0.110f, 0.060f}}, 0.f, 0.f, -0.016f, 0.f}, {{{0.270f, 0.430f, 0.165f}}, {{0.040f, 0.100f, 0.060f}}, 0.f, 0.f, -0.014f, 0.f}};
const BeastKind beast_PIG = {.name = "pig", .height = 0.75, .foot = {FOOT_CLOVEN, 0.040f, 0.f, 0.f}, .stands = STANDS_FOUR, .back = ROWS(BackAt, PIG_BACK),
    .fore = {{{0.27f, 0.880f, 0.075f}}, {{0.445f, 0.525f, 0.130f}}, {{0.300f, 0.395f, 0.140f}}, {{0.335f, 0.215f, 0.120f}}, {{0.337f, 0.096f, 0.118f}}, {{0.390f, 0.018f, 0.120f}}},
    .hind = {{{-0.620f, 0.640f, 0.115f}}, {{-0.480f, 0.415f, 0.150f}}, {{-0.665f, 0.265f, 0.122f}}, {{-0.655f, 0.102f, 0.118f}}, {{-0.600f, 0.018f, 0.120f}}},
    .tail = ROWS(V3, PIG_TAIL), .trunk = ROWS(Row6, PIG_TRUNK), .neck = ROWS(Row4, PIG_NECK), .fore_r = ROWS(Row5, PIG_FORE), .hind_r = ROWS(Row5, PIG_HIND),
    .coat = ROWS(Row5, PIG_COAT), .mane = 0.f, .gait = "trot", .brush = 0.f, .bushy = 0.f, .shows = 0.f, .lumps = ROWS(BeastLump, PIG_LUMPS),
    .skull = {.long_ = 0.395f, .down = 32.f, .rings = ROWS(Row5, PIG_RINGS), .eye = {{0.420f, 0.090f, 0.62f}}, .ball = 0.0400f, .looks = {{54.f, 6.f, 14.f}}, .lids = {{0.92f, 0.46f, 0.38f}},
        .ear = {{0.10f, 0.225f, 0.165f}}, .ear_size = {0.400f, 0.150f}, .ear_way = {{36.f, -44.f, 14.f}}, .ear_shape = ROWS(Row2, PIG_EAR), .nose = {0.990f, -0.002f, 0.110f, 0.104f}, .nostril = {1.018f, -0.002f, 0.044f, 0.025f}, .lips = ROWS(Row2, PIG_LIPS),
        .hinge = {0.18f, -0.12f}, .lumps = ROWS(Row7, PIG_FACE), .fang = 0.030f, .whisk = 0.f, .coat = {0}}};
