// What kinds there are, each by its own measures: a line of sections, the mouth and the gills cut into it, and its fins ray by ray. All in lengths from the snout
// to where the tail fin begins, as such a fish lies on a measuring board.
#include "fish/work.h"

const char *fish_stuff_name(const FishKind *k, FishStuff s) {
    switch (s) {
        case FISH_SKIN: return "FishSkin"; case FISH_FIN: return k->build == FISH_BELL ? "Bell" : "Fin"; case FISH_EYE: return "Eye"; case FISH_MOUTH: return "Mouth"; case FISH_TEETH: return "Teeth"; case FISH_STUFFS: break;
    }
    give_up("a fish: no such stuff");
}
const char *const fish_MARKS[SEA_MARKS] = {"mark:sea.along", "mark:sea.round", "mark:sea.out", "mark:sea.ray", "mark:sea.eye", "mark:sea.lip"};
const char *const fish_HANGS[4] = {"hang:0", "hang:1", "hang:2", "hang:3"};

#define FORK(up_, low_, mid, a) {{0.f, -(a), low_}, {0.22f, -(a) * 0.80f, (low_) * 0.80f}, {0.5f, 0.f, mid}, {0.78f, (a) * 0.80f, (up_) * 0.80f}, {1.f, a, up_}}
const FishKind fish_KINDS[] = {
    {.name = "trout", .also = {"salmon", "char", "fish"}, .long_ = 0.5, .tris = 16000, .coat = "brown", .eye = {0.083f, 24.f, 0.0165f, 0.30f}, .mouth = {0.112f, -0.012f, -0.006f, -0.004f, 0.006f}, .gill = 0.215f, .neck = 0.215f, .spine = 6,
        .wave_ = {0.018f, 0.016f, 0.095f}, .waves = 0.95f, .stride = 0.62f, .teeth = 13, .tooth = 0.0055f,
        .node = {{0.f, -0.004f, 0.019f, 0.018f, 0.017f, 2.2f}, {0.03f, -0.002f, 0.036f, 0.036f, 0.033f, 2.2f}, {0.08f, 0.f, 0.0490f, 0.053f, 0.050f, 2.2f}, {0.15f, 0.f, 0.057f, 0.067f, 0.064f, 2.2f}, {0.23f, 0.f, 0.064f, 0.084f, 0.082f, 2.1f},
            {0.35f, 0.f, 0.067f, 0.103f, 0.106f, 2.1f}, {0.48f, 0.f, 0.063f, 0.103f, 0.106f, 2.1f}, {0.62f, 0.f, 0.050f, 0.084f, 0.084f, 2.1f}, {0.75f, 0.f, 0.034f, 0.061f, 0.059f, 2.1f}, {0.86f, 0.f, 0.020f, 0.0465f, 0.0455f, 2.1f},
            {0.95f, 0.f, 0.0125f, 0.046f, 0.046f, 2.f}, {1.f, 0.f, 0.0075f, 0.050f, 0.050f, 2.f}},
        .fin = {{.is = FIN_BACK, .from = 0.40f, .to = 0.545f, .thick = 0.0032f, .bow = 16.f, .many = 13, .ray = {{0.f, 40.f, 0.050f}, {0.10f, 32.f, 0.118f}, {0.35f, 37.f, 0.115f}, {0.7f, 45.f, 0.085f}, {1.f, 54.f, 0.050f}}},
            {.is = FIN_BACK, .from = 0.790f, .to = 0.822f, .thick = 0.0050f, .bow = 22.f, .many = 1, .flesh = true, .ray = {{0.f, 46.f, 0.034f}, {0.45f, 52.f, 0.046f}, {1.f, 62.f, 0.030f}}},
            {.is = FIN_UNDER, .from = 0.725f, .to = 0.815f, .thick = 0.0030f, .bow = 14.f, .many = 11, .ray = {{0.f, 40.f, 0.045f}, {0.12f, 32.f, 0.098f}, {0.45f, 40.f, 0.080f}, {1.f, 54.f, 0.036f}}},
            {.is = FIN_TAIL, .from = 0.985f, .thick = 0.0050f, .bow = 0.f, .many = 19, .ray = FORK(0.165f, 0.163f, 0.118f, 31.f)},
            {.is = FIN_BREAST, .from = 0.232f, .to = 0.268f, .at = -50.f, .back = 50.f, .down = 24.f, .turn = 38.f, .thick = 0.0034f, .bow = 12.f, .many = 12, .ray = {{0.f, -4.f, 0.132f}, {0.15f, 2.f, 0.150f}, {0.5f, 16.f, 0.130f}, {1.f, 36.f, 0.066f}}},
            {.is = FIN_BELLY, .from = 0.500f, .to = 0.526f, .at = -66.f, .back = 54.f, .down = 38.f, .turn = 12.f, .thick = 0.0030f, .bow = 10.f, .many = 9, .ray = {{0.f, 0.f, 0.094f}, {0.2f, 5.f, 0.104f}, {0.6f, 18.f, 0.084f}, {1.f, 34.f, 0.044f}}}}},
    {.name = "perch", .also = {"bass", "grouper"}, .long_ = 0.35, .tris = 16000, .coat = "perch", .eye = {0.098f, 24.f, 0.0235f, 0.30f}, .mouth = {0.108f, -0.022f, -0.012f, -0.006f, 0.f}, .gill = 0.285f, .neck = 0.27f, .spine = 6,
        .wave_ = {0.014f, 0.014f, 0.095f}, .waves = 0.9f, .stride = 0.6f, .teeth = 12, .tooth = 0.004f,
        .node = {{0.f, -0.010f, 0.016f, 0.017f, 0.017f, 2.1f}, {0.03f, -0.007f, 0.032f, 0.036f, 0.032f, 2.2f}, {0.09f, 0.f, 0.050f, 0.066f, 0.056f, 2.2f}, {0.17f, 0.f, 0.066f, 0.105f, 0.082f, 2.2f}, {0.28f, 0.f, 0.076f, 0.148f, 0.106f, 2.1f},
            {0.40f, 0.f, 0.075f, 0.160f, 0.118f, 2.1f}, {0.52f, 0.f, 0.066f, 0.148f, 0.116f, 2.1f}, {0.66f, 0.f, 0.050f, 0.110f, 0.094f, 2.1f}, {0.80f, 0.f, 0.030f, 0.064f, 0.060f, 2.1f}, {0.90f, 0.f, 0.017f, 0.046f, 0.045f, 2.1f}, {0.97f, 0.f, 0.011f, 0.048f, 0.048f, 2.f}, {1.f, 0.f, 0.007f, 0.052f, 0.052f, 2.f}},
        .fin = {{.is = FIN_BACK, .from = 0.29f, .to = 0.575f, .thick = 0.0042f, .bow = 8.f, .many = 13, .ray = {{0.f, 30.f, 0.060f}, {0.18f, 26.f, 0.135f}, {0.45f, 32.f, 0.128f}, {0.8f, 44.f, 0.070f}, {1.f, 56.f, 0.024f}}},
            {.is = FIN_BACK, .from = 0.610f, .to = 0.815f, .thick = 0.0036f, .bow = 14.f, .many = 14, .ray = {{0.f, 26.f, 0.075f}, {0.12f, 26.f, 0.115f}, {0.5f, 36.f, 0.098f}, {1.f, 50.f, 0.050f}}},
            {.is = FIN_UNDER, .from = 0.665f, .to = 0.800f, .thick = 0.0036f, .bow = 14.f, .many = 10, .ray = {{0.f, 32.f, 0.060f}, {0.15f, 28.f, 0.112f}, {0.5f, 38.f, 0.094f}, {1.f, 52.f, 0.042f}}},
            {.is = FIN_TAIL, .from = 0.985f, .thick = 0.0052f, .many = 17, .ray = FORK(0.175f, 0.172f, 0.128f, 30.f)},
            {.is = FIN_BREAST, .from = 0.300f, .to = 0.345f, .at = -30.f, .back = 58.f, .down = 18.f, .turn = 62.f, .thick = 0.0032f, .bow = 8.f, .many = 13, .ray = {{0.f, -10.f, 0.120f}, {0.25f, 0.f, 0.155f}, {0.6f, 14.f, 0.140f}, {1.f, 32.f, 0.075f}}},
            {.is = FIN_BELLY, .from = 0.335f, .to = 0.365f, .at = -68.f, .back = 52.f, .down = 40.f, .turn = 14.f, .thick = 0.0038f, .bow = 8.f, .many = 7, .ray = {{0.f, 0.f, 0.125f}, {0.25f, 6.f, 0.140f}, {0.6f, 18.f, 0.110f}, {1.f, 36.f, 0.050f}}}}},
    {.name = "koi", .also = {"carp", "goldfish"}, .long_ = 0.6, .tris = 16000, .coat = "kohaku", .eye = {0.115f, 24.f, 0.0150f, 0.28f}, .mouth = {0.045f, -0.026f, -0.020f, -0.018f, 0.004f}, .gill = 0.25f, .neck = 0.24f, .spine = 6,
        .wave_ = {0.020f, 0.018f, 0.105f}, .waves = 1.f, .stride = 0.55f, .tooth = 0.f,
        .node = {{0.f, -0.014f, 0.017f, 0.015f, 0.014f, 2.2f}, {0.03f, -0.010f, 0.036f, 0.032f, 0.028f, 2.3f}, {0.08f, -0.002f, 0.056f, 0.058f, 0.047f, 2.3f}, {0.16f, 0.f, 0.074f, 0.092f, 0.070f, 2.3f}, {0.26f, 0.f, 0.086f, 0.122f, 0.092f, 2.2f},
            {0.38f, 0.f, 0.089f, 0.138f, 0.104f, 2.2f}, {0.50f, 0.f, 0.083f, 0.130f, 0.104f, 2.1f}, {0.64f, 0.f, 0.064f, 0.100f, 0.086f, 2.1f}, {0.78f, 0.f, 0.040f, 0.066f, 0.060f, 2.1f}, {0.88f, 0.f, 0.024f, 0.052f, 0.050f, 2.1f}, {0.96f, 0.f, 0.013f, 0.052f, 0.052f, 2.f}, {1.f, 0.f, 0.008f, 0.056f, 0.056f, 2.f}},
        .fin = {{.is = FIN_BACK, .from = 0.37f, .to = 0.705f, .thick = 0.0036f, .bow = 18.f, .many = 20, .ray = {{0.f, 40.f, 0.060f}, {0.08f, 30.f, 0.125f}, {0.28f, 38.f, 0.098f}, {0.7f, 46.f, 0.075f}, {1.f, 56.f, 0.055f}}},
            {.is = FIN_UNDER, .from = 0.755f, .to = 0.825f, .thick = 0.0034f, .bow = 16.f, .many = 7, .ray = {{0.f, 40.f, 0.070f}, {0.2f, 36.f, 0.125f}, {0.6f, 44.f, 0.100f}, {1.f, 54.f, 0.050f}}},
            {.is = FIN_TAIL, .from = 0.985f, .thick = 0.0050f, .bow = 0.f, .many = 19, .ray = FORK(0.245f, 0.240f, 0.140f, 34.f)},
            {.is = FIN_BREAST, .from = 0.262f, .to = 0.305f, .at = -48.f, .back = 40.f, .down = 14.f, .turn = 30.f, .thick = 0.0036f, .bow = 12.f, .many = 14, .ray = {{0.f, -6.f, 0.140f}, {0.2f, 2.f, 0.175f}, {0.55f, 16.f, 0.165f}, {1.f, 38.f, 0.085f}}},
            {.is = FIN_BELLY, .from = 0.480f, .to = 0.512f, .at = -64.f, .back = 46.f, .down = 30.f, .turn = 10.f, .thick = 0.0032f, .bow = 10.f, .many = 9, .ray = {{0.f, 0.f, 0.110f}, {0.25f, 6.f, 0.130f}, {0.6f, 20.f, 0.110f}, {1.f, 38.f, 0.055f}}}}},
    {.name = "tuna", .also = {"mackerel", "bonito"}, .long_ = 2.2, .tris = 18000, .coat = "tuna", .eye = {0.108f, 8.f, 0.0165f, 0.20f}, .mouth = {0.100f, -0.022f, -0.014f, -0.008f, 0.004f}, .gill = 0.262f, .neck = 0.25f, .spine = 6,
        .wave_ = {0.008f, 0.006f, 0.095f}, .waves = 1.05f, .stride = 0.75f, .teeth = 16, .tooth = 0.0035f,
        .node = {{0.f, -0.008f, 0.010f, 0.010f, 0.010f, 2.f}, {0.03f, -0.006f, 0.030f, 0.030f, 0.028f, 2.1f}, {0.09f, 0.f, 0.058f, 0.060f, 0.058f, 2.1f}, {0.17f, 0.f, 0.084f, 0.092f, 0.090f, 2.1f}, {0.27f, 0.f, 0.101f, 0.120f, 0.118f, 2.1f},
            {0.38f, 0.f, 0.104f, 0.128f, 0.130f, 2.1f}, {0.50f, 0.f, 0.096f, 0.118f, 0.120f, 2.1f}, {0.64f, 0.f, 0.072f, 0.088f, 0.088f, 2.1f}, {0.78f, 0.f, 0.040f, 0.048f, 0.048f, 2.1f}, {0.89f, 0.f, 0.025f, 0.021f, 0.021f, 2.f}, {0.95f, 0.f, 0.024f, 0.013f, 0.013f, 1.6f}, {1.f, 0.f, 0.007f, 0.016f, 0.016f, 2.f}},
        .fin = {{.is = FIN_BACK, .from = 0.275f, .to = 0.500f, .thick = 0.0030f, .bow = 10.f, .many = 13, .ray = {{0.f, 38.f, 0.100f}, {0.10f, 36.f, 0.118f}, {0.35f, 46.f, 0.070f}, {0.7f, 54.f, 0.034f}, {1.f, 60.f, 0.014f}}},
            {.is = FIN_BACK, .from = 0.525f, .to = 0.590f, .thick = 0.0045f, .bow = 22.f, .many = 6, .flesh = true, .ray = {{0.f, 34.f, 0.150f}, {0.25f, 40.f, 0.110f}, {0.6f, 50.f, 0.058f}, {1.f, 62.f, 0.040f}}},
            {.is = FIN_UNDER, .from = 0.575f, .to = 0.640f, .thick = 0.0045f, .bow = 22.f, .many = 6, .flesh = true, .ray = {{0.f, 34.f, 0.150f}, {0.25f, 40.f, 0.108f}, {0.6f, 50.f, 0.058f}, {1.f, 62.f, 0.040f}}},
            {.is = FIN_TAIL, .from = 0.982f, .thick = 0.0080f, .bow = 5.f, .many = 9, .flesh = true, .ray = {{0.f, -66.f, 0.205f}, {0.2f, -50.f, 0.105f}, {0.5f, 0.f, 0.038f}, {0.8f, 50.f, 0.107f}, {1.f, 66.f, 0.210f}}},
            {.is = FIN_BREAST, .from = 0.272f, .to = 0.312f, .at = -4.f, .back = 66.f, .down = 14.f, .turn = 52.f, .thick = 0.0050f, .bow = 8.f, .many = 9, .flesh = true, .ray = {{0.f, 0.f, 0.200f}, {0.3f, 5.f, 0.145f}, {0.65f, 14.f, 0.085f}, {1.f, 30.f, 0.040f}}},
            {.is = FIN_BELLY, .from = 0.310f, .to = 0.335f, .at = -70.f, .back = 58.f, .down = 34.f, .turn = 10.f, .thick = 0.0036f, .bow = 6.f, .many = 6, .ray = {{0.f, 0.f, 0.090f}, {0.3f, 6.f, 0.080f}, {1.f, 26.f, 0.028f}}}}},
    {.name = "sardine", .also = {"herring", "anchovy", "minnow"}, .long_ = 0.2, .tris = 9000, .coat = "silver", .eye = {0.082f, 10.f, 0.0260f, 0.16f}, .mouth = {0.062f, -0.014f, -0.006f, 0.002f, -0.004f}, .gill = 0.225f, .neck = 0.22f, .spine = 5,
        .wave_ = {0.018f, 0.014f, 0.100f}, .waves = 1.f, .stride = 0.6f, .tooth = 0.f,
        .node = {{0.f, 0.f, 0.009f, 0.010f, 0.012f, 2.1f}, {0.03f, 0.f, 0.022f, 0.026f, 0.027f, 2.2f}, {0.09f, 0.f, 0.035f, 0.048f, 0.050f, 2.2f}, {0.18f, 0.f, 0.044f, 0.068f, 0.074f, 2.1f}, {0.30f, 0.f, 0.048f, 0.080f, 0.094f, 2.f},
            {0.43f, 0.f, 0.047f, 0.080f, 0.098f, 2.f}, {0.57f, 0.f, 0.040f, 0.070f, 0.084f, 2.f}, {0.72f, 0.f, 0.028f, 0.052f, 0.058f, 2.f}, {0.85f, 0.f, 0.017f, 0.036f, 0.038f, 2.f}, {0.95f, 0.f, 0.010f, 0.034f, 0.034f, 2.f}, {1.f, 0.f, 0.006f, 0.038f, 0.038f, 2.f}},
        .fin = {{.is = FIN_BACK, .from = 0.42f, .to = 0.545f, .thick = 0.0028f, .bow = 16.f, .many = 12, .ray = {{0.f, 40.f, 0.050f}, {0.12f, 32.f, 0.105f}, {0.4f, 42.f, 0.075f}, {1.f, 58.f, 0.026f}}},
            {.is = FIN_UNDER, .from = 0.800f, .to = 0.920f, .thick = 0.0024f, .bow = 10.f, .many = 12, .ray = {{0.f, 44.f, 0.030f}, {0.12f, 40.f, 0.042f}, {0.5f, 50.f, 0.026f}, {1.f, 60.f, 0.016f}}},
            {.is = FIN_TAIL, .from = 0.985f, .thick = 0.0044f, .many = 17, .ray = FORK(0.215f, 0.215f, 0.055f, 36.f)},
            {.is = FIN_BREAST, .from = 0.232f, .to = 0.258f, .at = -62.f, .back = 62.f, .down = 26.f, .turn = 28.f, .thick = 0.0026f, .bow = 8.f, .many = 10, .ray = {{0.f, -2.f, 0.120f}, {0.3f, 6.f, 0.112f}, {1.f, 26.f, 0.050f}}},
            {.is = FIN_BELLY, .from = 0.500f, .to = 0.518f, .at = -74.f, .back = 58.f, .down = 40.f, .turn = 10.f, .thick = 0.0022f, .bow = 6.f, .many = 7, .ray = {{0.f, 0.f, 0.060f}, {0.4f, 8.f, 0.055f}, {1.f, 26.f, 0.026f}}}}},
    {.name = "angelfish", .also = {"reef", "tang", "butterflyfish"}, .long_ = 0.25, .tris = 16000, .coat = "angel", .eye = {0.150f, 20.f, 0.0270f, 0.26f}, .mouth = {0.036f, -0.052f, -0.048f, -0.044f, 0.f}, .gill = 0.29f, .neck = 0.27f, .spine = 5,
        .wave_ = {0.008f, 0.008f, 0.070f}, .waves = 0.8f, .stride = 0.45f, .tooth = 0.f,
        .node = {{0.f, -0.045f, 0.014f, 0.016f, 0.015f, 2.1f}, {0.03f, -0.036f, 0.026f, 0.040f, 0.032f, 2.1f}, {0.09f, -0.012f, 0.040f, 0.098f, 0.082f, 2.1f}, {0.17f, 0.f, 0.052f, 0.168f, 0.142f, 2.f}, {0.28f, 0.f, 0.062f, 0.238f, 0.205f, 2.f},
            {0.42f, 0.f, 0.066f, 0.275f, 0.245f, 2.f}, {0.56f, 0.f, 0.060f, 0.262f, 0.240f, 2.f}, {0.70f, 0.f, 0.045f, 0.205f, 0.190f, 2.f}, {0.82f, 0.f, 0.028f, 0.120f, 0.112f, 2.f}, {0.91f, 0.f, 0.017f, 0.074f, 0.070f, 2.f}, {0.97f, 0.f, 0.011f, 0.070f, 0.068f, 2.f}, {1.f, 0.f, 0.007f, 0.072f, 0.070f, 2.f}},
        .fin = {{.is = FIN_BACK, .from = 0.27f, .to = 0.905f, .thick = 0.0044f, .bow = 12.f, .many = 24, .ray = {{0.f, 30.f, 0.035f}, {0.25f, 34.f, 0.075f}, {0.55f, 44.f, 0.130f}, {0.75f, 54.f, 0.215f}, {0.9f, 58.f, 0.120f}, {1.f, 66.f, 0.050f}}},
            {.is = FIN_UNDER, .from = 0.55f, .to = 0.900f, .thick = 0.0044f, .bow = 12.f, .many = 17, .ray = {{0.f, 34.f, 0.050f}, {0.25f, 36.f, 0.100f}, {0.55f, 50.f, 0.195f}, {0.8f, 56.f, 0.120f}, {1.f, 66.f, 0.045f}}},
            {.is = FIN_TAIL, .from = 0.985f, .thick = 0.0056f, .many = 17, .ray = {{0.f, -20.f, 0.190f}, {0.3f, -11.f, 0.200f}, {0.5f, 0.f, 0.203f}, {0.7f, 11.f, 0.200f}, {1.f, 20.f, 0.190f}}},
            {.is = FIN_BREAST, .from = 0.300f, .to = 0.352f, .at = -8.f, .back = 52.f, .down = 6.f, .turn = 74.f, .thick = 0.0036f, .bow = 8.f, .many = 14, .ray = {{0.f, -14.f, 0.140f}, {0.25f, -2.f, 0.170f}, {0.6f, 14.f, 0.150f}, {1.f, 34.f, 0.080f}}},
            {.is = FIN_BELLY, .from = 0.335f, .to = 0.365f, .at = -74.f, .back = 60.f, .down = 46.f, .turn = 8.f, .thick = 0.0042f, .bow = 6.f, .many = 6, .ray = {{0.f, 0.f, 0.200f}, {0.35f, 6.f, 0.150f}, {1.f, 26.f, 0.050f}}}}},
    {.name = "shark", .also = {"white shark", "great white", "reef shark"}, .long_ = 4.2, .tris = 24000, .coat = "white", .eye = {0.082f, 14.f, 0.0098f, 0.20f}, .mouth = {0.122f, -0.030f, -0.034f, -0.026f, 0.050f}, .gill = 0.222f, .slits = 0.0135f, .neck = 0.20f, .spine = 6,
        .wave_ = {0.014f, 0.010f, 0.110f}, .waves = 0.95f, .stride = 0.65f, .teeth = 13, .tooth = 0.0125f,
        .node = {{0.f, 0.014f, 0.009f, 0.008f, 0.007f, 2.f}, {0.02f, 0.012f, 0.028f, 0.021f, 0.019f, 2.f}, {0.06f, 0.008f, 0.056f, 0.041f, 0.040f, 2.1f}, {0.12f, 0.003f, 0.080f, 0.062f, 0.064f, 2.1f}, {0.20f, 0.f, 0.095f, 0.083f, 0.084f, 2.1f},
            {0.30f, 0.f, 0.103f, 0.099f, 0.100f, 2.1f}, {0.42f, 0.f, 0.098f, 0.101f, 0.100f, 2.1f}, {0.55f, 0.f, 0.081f, 0.086f, 0.084f, 2.1f}, {0.68f, 0.f, 0.058f, 0.063f, 0.061f, 2.1f}, {0.80f, 0.002f, 0.037f, 0.041f, 0.038f, 2.f},
            {0.90f, 0.004f, 0.028f, 0.024f, 0.021f, 1.9f}, {0.96f, 0.006f, 0.030f, 0.018f, 0.016f, 1.7f}, {1.f, 0.009f, 0.014f, 0.018f, 0.016f, 2.f}},
        .fin = {{.is = FIN_BACK, .from = 0.365f, .to = 0.480f, .thick = 0.0100f, .bow = 13.f, .many = 1, .flesh = true, .ray = {{0.f, 40.f, 0.148f}, {0.3f, 38.f, 0.118f}, {0.6f, 40.f, 0.070f}, {0.85f, 58.f, 0.036f}, {1.f, 76.f, 0.040f}}},
            {.is = FIN_BACK, .from = 0.835f, .to = 0.860f, .thick = 0.0036f, .bow = 12.f, .many = 1, .flesh = true, .ray = {{0.f, 40.f, 0.026f}, {0.5f, 46.f, 0.020f}, {1.f, 74.f, 0.020f}}},
            {.is = FIN_UNDER, .from = 0.848f, .to = 0.872f, .thick = 0.0036f, .bow = 12.f, .many = 1, .flesh = true, .ray = {{0.f, 40.f, 0.028f}, {0.5f, 46.f, 0.020f}, {1.f, 74.f, 0.020f}}},
            {.is = FIN_TAIL, .from = 0.975f, .thick = 0.0090f, .bow = 7.f, .many = 1, .flesh = true, .ray = {{0.f, -56.f, 0.190f}, {0.2f, -44.f, 0.110f}, {0.5f, 0.f, 0.052f}, {0.8f, 44.f, 0.125f}, {1.f, 55.f, 0.250f}}},
            {.is = FIN_BREAST, .from = 0.270f, .to = 0.375f, .at = -42.f, .back = 14.f, .down = 24.f, .turn = 6.f, .thick = 0.0090f, .bow = 12.f, .many = 1, .flesh = true, .ray = {{0.f, 18.f, 0.225f}, {0.3f, 20.f, 0.185f}, {0.6f, 24.f, 0.118f}, {0.85f, 40.f, 0.062f}, {1.f, 62.f, 0.056f}}},
            {.is = FIN_BELLY, .from = 0.655f, .to = 0.705f, .at = -58.f, .back = 24.f, .down = 32.f, .turn = 4.f, .thick = 0.0052f, .bow = 8.f, .many = 1, .flesh = true, .ray = {{0.f, 16.f, 0.062f}, {0.4f, 22.f, 0.052f}, {0.8f, 46.f, 0.036f}, {1.f, 68.f, 0.042f}}}}},
    {.name = "eel", .also = {"moray", "sea snake"}, .long_ = 1.3, .tris = 18000, .coat = "moray", .eye = {0.040f, 34.f, 0.0052f, 0.24f}, .mouth = {0.066f, -0.002f, -0.001f, 0.f, 0.002f}, .gill = 0.f, .neck = 0.10f, .spine = 14,
        .wave_ = {0.018f, 0.050f, 0.075f}, .waves = 1.55f, .stride = 0.42f, .teeth = 9, .tooth = 0.0052f,
        .node = {{0.f, -0.001f, 0.0062f, 0.0065f, 0.0060f, 2.f}, {0.012f, 0.f, 0.0115f, 0.0125f, 0.0110f, 2.1f}, {0.035f, 0.f, 0.0170f, 0.0200f, 0.0175f, 2.1f}, {0.07f, 0.f, 0.0220f, 0.0315f, 0.0260f, 2.1f}, {0.11f, 0.f, 0.0245f, 0.0385f, 0.0330f, 2.1f}, {0.18f, 0.f, 0.0250f, 0.0375f, 0.0360f, 2.1f},
            {0.34f, 0.f, 0.0250f, 0.0350f, 0.0360f, 2.1f}, {0.52f, 0.f, 0.0225f, 0.0315f, 0.0315f, 2.f}, {0.70f, 0.f, 0.0175f, 0.0250f, 0.0245f, 2.f}, {0.85f, 0.f, 0.0110f, 0.0165f, 0.0160f, 2.f}, {0.95f, 0.f, 0.0055f, 0.0090f, 0.0088f, 2.f}, {1.f, 0.f, 0.0028f, 0.0045f, 0.0045f, 2.f}},
        .fin = {{.is = FIN_BACK, .from = 0.105f, .to = 0.998f, .thick = 0.0032f, .bow = 10.f, .many = 90, .ray = {{0.f, 60.f, 0.006f}, {0.10f, 40.f, 0.022f}, {0.5f, 42.f, 0.026f}, {0.85f, 50.f, 0.024f}, {1.f, 70.f, 0.022f}}},
            {.is = FIN_UNDER, .from = 0.450f, .to = 0.998f, .thick = 0.0028f, .bow = 10.f, .many = 60, .ray = {{0.f, 60.f, 0.004f}, {0.12f, 44.f, 0.014f}, {0.6f, 46.f, 0.017f}, {1.f, 70.f, 0.020f}}},
            {.is = FIN_TAIL, .from = 0.988f, .thick = 0.0020f, .many = 7, .ray = {{0.f, -30.f, 0.020f}, {0.5f, 0.f, 0.026f}, {1.f, 30.f, 0.020f}}}}},
    {.name = "dolphin", .also = {"porpoise"}, .long_ = 2.6, .tris = 18000, .wave = WAVE_UP, .coat = "dolphin", .eye = {0.150f, -4.f, 0.0095f, 0.22f}, .mouth = {0.132f, -0.006f, -0.016f, -0.010f, 0.002f}, .neck = 0.20f, .spine = 6,
        .wave_ = {0.016f, 0.008f, 0.115f}, .waves = 0.75f, .stride = 0.85f, .teeth = 21, .tooth = 0.0048f,
        .node = {{0.f, -0.012f, 0.012f, 0.0085f, 0.0095f, 2.2f}, {0.025f, -0.011f, 0.0190f, 0.0125f, 0.0135f, 2.2f}, {0.062f, -0.009f, 0.0255f, 0.0170f, 0.0190f, 2.2f}, {0.082f, -0.006f, 0.0370f, 0.0350f, 0.0270f, 2.2f}, {0.115f, 0.f, 0.0590f, 0.0700f, 0.0440f, 2.2f}, {0.18f, 0.f, 0.0790f, 0.0890f, 0.0640f, 2.1f},
            {0.28f, 0.f, 0.0950f, 0.1000f, 0.0880f, 2.1f}, {0.40f, 0.f, 0.1000f, 0.1040f, 0.1000f, 2.1f}, {0.53f, 0.f, 0.0880f, 0.0970f, 0.0920f, 2.1f}, {0.67f, 0.f, 0.0600f, 0.0790f, 0.0690f, 2.1f}, {0.80f, 0.f, 0.0330f, 0.0550f, 0.0460f, 2.f}, {0.90f, 0.f, 0.0170f, 0.0350f, 0.0300f, 2.f}, {0.97f, 0.f, 0.0130f, 0.0170f, 0.0150f, 2.f}, {1.f, 0.f, 0.0150f, 0.0090f, 0.0085f, 2.f}},
        .fin = {{.is = FIN_BACK, .from = 0.440f, .to = 0.565f, .thick = 0.0095f, .bow = 24.f, .many = 1, .flesh = true, .ray = {{0.f, 40.f, 0.140f}, {0.3f, 40.f, 0.108f}, {0.65f, 44.f, 0.060f}, {1.f, 64.f, 0.030f}}},
            {.is = FIN_FLUKE, .from = 0.962f, .thick = 0.0095f, .bow = -10.f, .many = 1, .flesh = true, .ray = {{0.f, -62.f, 0.150f}, {0.2f, -44.f, 0.105f}, {0.5f, 0.f, 0.052f}, {0.8f, 44.f, 0.105f}, {1.f, 62.f, 0.150f}}},
            {.is = FIN_BREAST, .from = 0.255f, .to = 0.320f, .at = -46.f, .back = 26.f, .down = 34.f, .turn = 4.f, .thick = 0.0098f, .bow = 20.f, .many = 1, .flesh = true, .ray = {{0.f, 14.f, 0.158f}, {0.35f, 18.f, 0.128f}, {0.7f, 28.f, 0.080f}, {1.f, 52.f, 0.042f}}}}},
    {.name = "orca", .also = {"killer whale"}, .long_ = 7., .tris = 20000, .wave = WAVE_UP, .coat = "orca", .eye = {0.128f, -6.f, 0.0062f, 0.20f}, .mouth = {0.112f, -0.030f, -0.034f, -0.026f, 0.012f}, .neck = 0.20f, .spine = 6,
        .wave_ = {0.014f, 0.008f, 0.105f}, .waves = 0.75f, .stride = 0.8f, .teeth = 11, .tooth = 0.0095f,
        .node = {{0.f, -0.006f, 0.022f, 0.022f, 0.020f, 2.2f}, {0.03f, -0.003f, 0.052f, 0.050f, 0.042f, 2.3f}, {0.08f, 0.f, 0.078f, 0.078f, 0.064f, 2.2f}, {0.16f, 0.f, 0.100f, 0.104f, 0.088f, 2.2f}, {0.26f, 0.f, 0.117f, 0.122f, 0.110f, 2.1f}, {0.38f, 0.f, 0.121f, 0.128f, 0.122f, 2.1f},
            {0.52f, 0.f, 0.106f, 0.118f, 0.110f, 2.1f}, {0.67f, 0.f, 0.071f, 0.092f, 0.080f, 2.1f}, {0.80f, 0.f, 0.039f, 0.062f, 0.053f, 2.f}, {0.90f, 0.f, 0.021f, 0.039f, 0.034f, 2.f}, {0.97f, 0.f, 0.016f, 0.020f, 0.018f, 2.f}, {1.f, 0.f, 0.018f, 0.011f, 0.010f, 2.f}},
        .fin = {{.is = FIN_BACK, .from = 0.375f, .to = 0.500f, .thick = 0.0110f, .bow = 12.f, .many = 1, .flesh = true, .ray = {{0.f, 26.f, 0.225f}, {0.3f, 26.f, 0.175f}, {0.65f, 28.f, 0.098f}, {1.f, 48.f, 0.035f}}},
            {.is = FIN_FLUKE, .from = 0.962f, .thick = 0.0110f, .bow = -10.f, .many = 1, .flesh = true, .ray = {{0.f, -62.f, 0.175f}, {0.2f, -44.f, 0.125f}, {0.5f, 0.f, 0.066f}, {0.8f, 44.f, 0.125f}, {1.f, 62.f, 0.175f}}},
            {.is = FIN_BREAST, .from = 0.245f, .to = 0.325f, .at = -46.f, .back = 30.f, .down = 30.f, .turn = 4.f, .thick = 0.0120f, .bow = 8.f, .many = 1, .flesh = true, .ray = {{0.f, 2.f, 0.165f}, {0.3f, 6.f, 0.182f}, {0.65f, 16.f, 0.162f}, {1.f, 34.f, 0.085f}}}}},
    {.name = "whale", .also = {"humpback", "blue whale", "baleen whale"}, .long_ = 14., .tris = 24000, .wave = WAVE_UP, .coat = "humpback", .eye = {0.208f, -16.f, 0.0052f, 0.20f}, .mouth = {0.200f, -0.032f, 0.004f, -0.004f, -0.006f}, .neck = 0.25f, .spine = 6,
        .wave_ = {0.014f, 0.008f, 0.100f}, .waves = 0.7f, .stride = 0.8f, .tooth = 0.f,
        .node = {{0.f, 0.004f, 0.016f, 0.008f, 0.016f, 2.1f}, {0.03f, 0.004f, 0.044f, 0.018f, 0.042f, 2.2f}, {0.09f, 0.002f, 0.074f, 0.032f, 0.072f, 2.2f}, {0.17f, 0.f, 0.092f, 0.050f, 0.096f, 2.2f}, {0.27f, 0.f, 0.104f, 0.076f, 0.108f, 2.1f}, {0.40f, 0.f, 0.105f, 0.092f, 0.104f, 2.1f},
            {0.53f, 0.f, 0.092f, 0.090f, 0.086f, 2.1f}, {0.67f, 0.f, 0.066f, 0.074f, 0.064f, 2.1f}, {0.80f, 0.f, 0.038f, 0.052f, 0.043f, 2.f}, {0.90f, 0.f, 0.021f, 0.034f, 0.029f, 2.f}, {0.97f, 0.f, 0.016f, 0.017f, 0.016f, 2.f}, {1.f, 0.f, 0.018f, 0.009f, 0.009f, 2.f}},
        .fin = {{.is = FIN_BACK, .from = 0.640f, .to = 0.735f, .thick = 0.0075f, .bow = 24.f, .many = 1, .flesh = true, .ray = {{0.f, 56.f, 0.062f}, {0.4f, 52.f, 0.048f}, {1.f, 70.f, 0.020f}}},
            {.is = FIN_FLUKE, .from = 0.962f, .thick = 0.0100f, .bow = -8.f, .many = 7, .flesh = true, .ray = {{0.f, -66.f, 0.185f}, {0.2f, -46.f, 0.128f}, {0.5f, 0.f, 0.060f}, {0.8f, 46.f, 0.128f}, {1.f, 66.f, 0.185f}}},
            {.is = FIN_BREAST, .from = 0.270f, .to = 0.332f, .at = -34.f, .back = 40.f, .down = 24.f, .turn = 4.f, .thick = 0.0120f, .bow = 12.f, .many = 9, .flesh = true, .ray = {{0.f, 2.f, 0.325f}, {0.3f, 4.f, 0.318f}, {0.7f, 8.f, 0.280f}, {1.f, 16.f, 0.180f}}}}},
    {.name = "ray", .also = {"stingray", "skate"}, .long_ = 1.2, .tris = 16000, .build = FISH_DISC, .wave = WAVE_UP, .coat = "sand", .eye = {0.170f, 0.f, 0.0150f, 0.f}, .spine = 7, .wave_ = {0.f, 0.f, 0.075f}, .waves = 1.1f, .stride = 0.42f},
    {.name = "manta", .also = {"eagle ray", "devil ray"}, .long_ = 4.5, .tris = 16000, .build = FISH_DISC, .wave = WAVE_UP, .coat = "manta", .eye = {0.080f, 0.f, 0.0100f, 0.f}, .spine = 5, .wave_ = {0.f, 0.f, 0.26f}, .waves = 0.35f, .stride = 0.95f},
    {.name = "octopus", .also = {"kraken"}, .long_ = 1.2, .tris = 40000, .build = FISH_ARMED, .coat = "octopus", .spine = 8, .waves = 1.f, .stride = 0.7f},
    {.name = "jellyfish", .also = {"medusa", "jelly"}, .long_ = 1.1, .tris = 20000, .build = FISH_BELL, .coat = "moon", .spine = 5, .waves = 1.f, .stride = 0.45f},
};
const size_t fish_MANY = COUNT(fish_KINDS);

const FishKind *fish_kind(Text name) {
    for (size_t i = 0; i < fish_MANY; i++) {
        const FishKind *k = &fish_KINDS[i];
        if (recipe_is(name, k->name)) return k;
        for (int j = 0; j < 3; j++) if (k->also[j] && recipe_is(name, k->also[j])) return k;
    }
    return NULL;
}
RFish fish_usual(const FishKind *k) { return (RFish){.kind = recipe_words(k->name), .coat = recipe_words(k->coat), .long_ = k->long_, .bulk = 1., .head = 1., .fins = 1., .tail = 1., .tris = k->tris, .seed = 1}; }
const RFish *fish_of(const RShape *s) {
    if (s->is != SHAPE_SOLID || s->solid->is != SOLID_MODEL || s->solid->model->is != OP_FISH) return NULL;
    return &s->solid->model->fish.fish;
}
