// The beasts there are to begin from: those of c/beast, and some more made out of them, with sliders for what makes breeds differ.
#include "rough/herd.h"

// ---- numbers of their own: as in beast/kinds.c, in heights at the withers, a head's in shares of its length
static const Row5 HOUND_RINGS[10] = {
    {{0.f, 0.186f, -0.19f, 0.150f, 2.2f}}, {{0.13f, 0.212f, -0.25f, 0.200f, 2.3f}}, {{0.27f, 0.212f, -0.262f, 0.214f, 2.4f}}, {{0.38f, 0.200f, -0.252f, 0.194f, 2.4f}},
    {{0.47f, 0.176f, -0.240f, 0.156f, 2.5f}}, {{0.55f, 0.128f, -0.232f, 0.136f, 2.7f}}, {{0.64f, 0.112f, -0.226f, 0.128f, 2.9f}}, {{0.78f, 0.108f, -0.216f, 0.124f, 3.0f}},
    {{0.9f, 0.106f, -0.194f, 0.116f, 2.9f}}, {{0.965f, 0.090f, -0.150f, 0.090f, 2.5f}},
};
static const Row2 HOUND_LIPS[6] = {
    {{0.52f, -0.150f}}, {{0.57f, -0.150f}}, {{0.66f, -0.138f}}, {{0.8f, -0.118f}}, {{0.9f, -0.092f}}, {{0.985f, -0.056f}},
};
static const V3 HOUND_TAIL[6] = {
    {{-0.455f, 0.850f, 0.036f}}, {{-0.560f, 0.835f, 0.030f}}, {{-0.660f, 0.800f, 0.025f}}, {{-0.750f, 0.760f, 0.020f}}, {{-0.835f, 0.735f, 0.015f}}, {{-0.915f, 0.735f, 0.007f}},
};
static const Row5 FOX_RINGS[10] = {
    {{0.f, 0.165f, -0.185f, 0.18f, 2.2f}}, {{0.13f, 0.195f, -0.235f, 0.245f, 2.4f}}, {{0.27f, 0.196f, -0.235f, 0.262f, 2.5f}}, {{0.37f, 0.18f, -0.206f, 0.215f, 2.5f}},
    {{0.46f, 0.148f, -0.175f, 0.144f, 2.5f}}, {{0.545f, 0.118f, -0.150f, 0.106f, 2.5f}}, {{0.63f, 0.098f, -0.142f, 0.092f, 2.5f}},
    {{0.76f, 0.084f, -0.132f, 0.080f, 2.5f}}, {{0.88f, 0.080f, -0.122f, 0.074f, 2.4f}}, {{0.965f, 0.070f, -0.105f, 0.060f, 2.2f}},
};
static const V3 FOX_TAIL[6] = {
    {{-0.465f, 0.845f, 0.040f}}, {{-0.580f, 0.775f, 0.068f}}, {{-0.690f, 0.665f, 0.092f}}, {{-0.790f, 0.545f, 0.098f}}, {{-0.885f, 0.440f, 0.076f}}, {{-0.985f, 0.360f, 0.020f}},
};
static const Row2 CAT_EAR[6] = {{{0.f, 1.15f}}, {{0.20f, 1.08f}}, {{0.45f, 0.84f}}, {{0.70f, 0.54f}}, {{0.90f, 0.24f}}, {{1.0f, 0.10f}}};
static const BackAt COW_BACK[7] = {
    {"pelvis", {{-0.36f, 0.86f}}}, {"spine_01", {{-0.20f, 0.88f}}}, {"spine_02", {{-0.02f, 0.88f}}}, {"spine_03", {{0.16f, 0.87f}}}, {"neck_01", {{0.38f, 0.83f}}},
    {"neck_02", {{0.52f, 0.90f}}}, {"head", {{0.655f, 0.985f}}},
};
static const V3 COW_TAIL[7] = {
    {{-0.600f, 0.945f, 0.030f}}, {{-0.665f, 0.900f, 0.024f}}, {{-0.700f, 0.79f, 0.018f}}, {{-0.722f, 0.66f, 0.015f}}, {{-0.735f, 0.53f, 0.014f}}, {{-0.742f, 0.41f, 0.030f}},
    {{-0.745f, 0.28f, 0.010f}},
};
static const Row6 COW_TRUNK[11] = {
    {{-0.625f, 0.82f, 0.09f, 0.10f, 0.07f, 2.2f}}, {{-0.56f, 0.81f, 0.145f, 0.150f, 0.130f, 2.6f}}, {{-0.44f, 0.80f, 0.165f, 0.185f, 0.178f, 2.8f}},
    {{-0.29f, 0.77f, 0.185f, 0.225f, 0.200f, 2.6f}}, {{-0.13f, 0.735f, 0.210f, 0.265f, 0.212f, 2.3f}}, {{0.03f, 0.725f, 0.220f, 0.275f, 0.208f, 2.2f}},
    {{0.17f, 0.725f, 0.232f, 0.265f, 0.188f, 2.1f}}, {{0.29f, 0.725f, 0.250f, 0.255f, 0.165f, 2.f}}, {{0.40f, 0.72f, 0.205f, 0.235f, 0.145f, 2.f}},
    {{0.49f, 0.70f, 0.150f, 0.180f, 0.115f, 2.f}}, {{0.55f, 0.685f, 0.08f, 0.09f, 0.06f, 2.f}},
};
static const Row4 COW_NECK[4] = {
    {{0.f, 0.155f, 0.235f, 0.110f}}, {{0.35f, 0.130f, 0.190f, 0.098f}}, {{0.7f, 0.108f, 0.135f, 0.088f}}, {{1.0f, 0.088f, 0.095f, 0.078f}},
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
static const Row5 COW_RINGS[10] = {
    {{0.f, 0.159f, -0.14f, 0.171f, 2.2f}}, {{0.1f, 0.182f, -0.215f, 0.217f, 2.4f}}, {{0.22f, 0.178f, -0.265f, 0.234f, 2.5f}}, {{0.36f, 0.161f, -0.262f, 0.226f, 2.5f}},
    {{0.5f, 0.136f, -0.22f, 0.18f, 2.5f}}, {{0.64f, 0.117f, -0.178f, 0.144f, 2.5f}}, {{0.78f, 0.106f, -0.158f, 0.139f, 2.5f}},
    {{0.9f, 0.1f, -0.15f, 0.153f, 2.5f}}, {{0.965f, 0.085f, -0.132f, 0.141f, 2.4f}}, {{1.f, 0.048f, -0.095f, 0.103f, 2.2f}},
};
static const Row7 COW_LUMPS[4] = {
    {{0.24f, -0.13f, 0.18f, 0.15f, 0.12f, 0.06f, 0.012f}}, {{0.35f, 0.115f, 0.165f, 0.09f, 0.045f, 0.05f, 0.016f}}, {{0.55f, 0.03f, 0.14f, 0.13f, 0.06f, 0.05f, -0.010f}},
    {{0.03f, 0.150f, 0.f, 0.06f, 0.05f, 0.12f, 0.030f}},
};
static const Row2 COW_LIPS[5] = {
    {{0.68f, -0.088f}}, {{0.76f, -0.084f}}, {{0.86f, -0.080f}}, {{0.95f, -0.076f}}, {{1.005f, -0.070f}},
};
static const BeastHorn COW_HORNS[1] = {{.root = {{0.030f, 0.115f, 0.140f}}, .way = {{1.f, 0.02f, 0.10f}}, .bend = {{-0.25f, 0.35f, 0.75f}}, .long_ = 0.42f, .thick = 0.058f, .tines = {0}}};
static const BeastHorn GOAT_HORNS[1] = {{.root = {{0.175f, 0.175f, 0.060f}}, .way = {{0.22f, -0.10f, 1.0f}}, .bend = {{0.30f, -1.00f, -0.30f}}, .long_ = 0.85f, .thick = 0.070f, .tines = {0}}};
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
static const V3 PIG_TAIL[5] = {{{-0.600f, 0.790f, 0.022f}}, {{-0.640f, 0.800f, 0.016f}}, {{-0.665f, 0.775f, 0.013f}}, {{-0.655f, 0.735f, 0.011f}}, {{-0.680f, 0.705f, 0.007f}}};

/// base: whose bones and flesh it has. hang, lips, stop: what its breed has of them, see `herd_kind`.
static const HerdKind KINDS[] = {
    {.name = "hound", .base = "dog", .height = 0.66f, .muscle = 0.3f, .hang = 1.f, .lips = 0.6f, .stop = 0.55f}, {.name = "dog", .base = "dog", .height = 0.62f}, {.name = "wolf", .base = "wolf", .height = 0.80f},
    {.name = "fox", .base = "wolf", .height = 0.38f}, {.name = "cat", .base = "cat", .height = 0.25f, .muscle = 0.25f}, {.name = "panther", .base = "cat", .height = 0.70f},
    {.name = "lion", .base = "lion", .height = 1.1f}, {.name = "bear", .base = "bear", .height = 1.1f}, {.name = "boar", .base = "boar", .height = 0.9f},
    {.name = "pig", .base = "boar", .height = 0.75f, .bulk = 0.85f, .legs = 0.76f, .muzzle = 0.72f}, {.name = "rat", .base = "rat", .height = 0.12f}, {.name = "horse", .base = "horse", .height = 1.6f},
    {.name = "cow", .base = "deer", .height = 1.4f, .legs = 0.86f}, {.name = "goat", .base = "deer", .height = 0.75f, .legs = 0.84f, .neck = 0.82f, .horns = 0.7f}, {.name = "deer", .base = "deer", .height = 1.25f},
    {.name = "dragon", .base = "dragon", .height = 2.4f}, {.name = "wyvern", .base = "wyvern", .height = 2.2f}, {.name = "raptor", .base = "raptor", .height = 1.1f},
};
const HerdKind *herd_of(const char *name) {
    for (size_t i = 0; i < sizeof KINDS / sizeof *KINDS; i++) if (!strcmp(KINDS[i].name, name)) return &KINDS[i];
    return NULL;
}

#define ROWS(field_, table) (void)(k.field_.p = (table), k.field_.n = sizeof(table) / sizeof *(table))
/// The kind as c/beast knows it, before anybody's sliders.
static BeastKind bred(const HerdKind *of) {
    BeastKind k = *beast_kind((Text){of->base, strlen(of->base)});
    if (!strcmp(of->name, "hound")) {
        ROWS(tail, HOUND_TAIL); ROWS(skull.rings, HOUND_RINGS); ROWS(skull.lips, HOUND_LIPS);
        k.skull.long_ = 0.375f, k.skull.nose[2] = 0.066f, k.skull.nose[3] = 0.050f, k.skull.lids = v3(0.90f, 0.40f, 0.46f);
    } else if (!strcmp(of->name, "fox")) {
        ROWS(tail, FOX_TAIL); ROWS(skull.rings, FOX_RINGS);
        k.skull.long_ = 0.40f, k.skull.ear_size[0] = 0.46f, k.skull.ear_size[1] = 0.165f, k.skull.nose[2] = 0.042f, k.skull.nose[3] = 0.034f, k.skull.nostril[2] = 0.021f, k.skull.nostril[3] = 0.012f, k.skull.ball = 0.060f;
    } else if (!strcmp(of->name, "cat")) {
        k.skull.long_ = 0.40f, k.skull.ball = 0.082f, ROWS(skull.ear_shape, CAT_EAR), k.skull.ear_size[0] = 0.30f, k.skull.ear_size[1] = 0.140f, k.skull.ear_way = v3(16.f, 0.f, 24.f);
    } else if (!strcmp(of->name, "pig")) {
        ROWS(tail, PIG_TAIL);
        k.horns = (TableHorn){0}, k.coat = (Table5){0}, k.skull.coat = (Table5){0}, k.brush = k.bushy = k.mane = 0.f, k.skull.ear_way = v3(38.f, -46.f, 10.f), k.skull.ear_size[0] = 0.36f, k.skull.ear_size[1] = 0.125f, k.skull.long_ = 0.42f;
    } else if (!strcmp(of->name, "cow")) {
        ROWS(back, COW_BACK); ROWS(tail, COW_TAIL); ROWS(trunk, COW_TRUNK); ROWS(neck, COW_NECK); ROWS(fore_r, COW_FORE); ROWS(hind_r, COW_HIND);
        ROWS(skull.rings, COW_RINGS); ROWS(skull.lumps, COW_LUMPS); ROWS(skull.lips, COW_LIPS); ROWS(horns, COW_HORNS);
        static const V3 FORE[6] = {{{0.25f, 0.945f, 0.075f}}, {{0.455f, 0.610f, 0.125f}}, {{0.300f, 0.490f, 0.130f}}, {{0.325f, 0.275f, 0.105f}}, {{0.323f, 0.108f, 0.100f}}, {{0.375f, 0.020f, 0.100f}}};
        static const V3 HIND[5] = {{{-0.455f, 0.760f, 0.115f}}, {{-0.330f, 0.540f, 0.150f}}, {{-0.530f, 0.355f, 0.110f}}, {{-0.515f, 0.112f, 0.105f}}, {{-0.460f, 0.020f, 0.105f}}};
        memcpy(k.fore, FORE, sizeof FORE); memcpy(k.hind, HIND, sizeof HIND);
        k.foot.wide = 0.036f, k.coat = (Table5){0};
        k.skull.long_ = 0.365f, k.skull.down = 48.f, k.skull.eye = v3(0.355f, 0.055f, 0.62f), k.skull.ball = 0.050f, k.skull.nose[1] = -0.004f, k.skull.nose[2] = 0.112f, k.skull.nose[3] = 0.070f;
        k.skull.nostril[1] = 0.010f, k.skull.nostril[2] = 0.088f, k.skull.nostril[3] = 0.024f;
        k.skull.ear = v3(0.085f, 0.085f, 0.170f), k.skull.ear_size[0] = 0.44f, k.skull.ear_size[1] = 0.115f, k.skull.ear_way = v3(82.f, 14.f, 14.f);
    } else if (!strcmp(of->name, "goat")) {
        ROWS(back, GOAT_BACK); ROWS(trunk, GOAT_TRUNK); ROWS(tail, GOAT_TAIL); ROWS(horns, GOAT_HORNS);
        k.skull.long_ = 0.325f, k.skull.down = 40.f, k.skull.ear_way = v3(80.f, 10.f, 20.f), k.skull.ear_size[0] = 0.46f, k.skull.ear_size[1] = 0.095f, k.skull.ear = v3(0.10f, 0.095f, 0.140f);
    }
    return k;
}
/// What the sliders of a breed do to a head: how broad and deep its muzzle is, how steep its brow, how low its lips hang, how its ears are carried.
BeastKind herd_kind(Mem *m, const HerdKind *of, const RoughAsk *a, HerdHead *head) {
    BeastKind k = bred(of);
    float broad = rough_set(a, "broad", 1.f), stop = rough_set(a, "stop", of->stop > 0.f ? of->stop : 0.5f), rise = 2.f * (stop - (of->stop > 0.f ? of->stop : 0.5f));
    const float tall = rough_set(a, "tall", 1.f), stout = rough_set(a, "stout", 0.f);
    *head = (HerdHead){.lips = rough_set(a, "lips", of->lips), .hang = rough_set(a, "hang", of->hang), .low = rough_set(a, "low", 0.f)};
    float eye = k.skull.eye.c[0], end = AT(k.skull.rings, k.skull.rings.n - 1).c[0];
    Row5s rings = {0};
    Row7s lumps = {0};
    for (size_t i = 0; i < k.skull.rings.n; i++) {
        Row5 r = AT(k.skull.rings, i);
        float on = easef((r.c[0] - eye + 0.02f) / 0.14f), dip = on * easef((end - r.c[0]) / (end - eye) * 2.f);
        r.c[3] *= 1.f + (broad - 1.f) * on, r.c[2] *= (1.f + 0.6f * (broad - 1.f) * on) * (1.f + (tall - 1.f) * on), r.c[4] *= 1.f + 0.4f * (broad - 1.f) * on;
        // A steep one: the bridge of the nose lies lower, the brow over it higher.
        r.c[1] += -0.030f * rise * dip + 0.020f * rise * (1.f - on) * easef((r.c[0] - eye + 0.30f) / 0.2f);
        PUSH(m, rings, r);
    }
    for (size_t i = 0; i < k.skull.lumps.n; i++) {
        Row7 r = AT(k.skull.lumps, i);
        float on = easef((r.c[0] - eye + 0.02f) / 0.14f);
        r.c[2] *= 1.f + (broad - 1.f) * on, r.c[1] += r.c[1] > 0.f ? -0.030f * rise * on : 0.f;
        PUSH(m, lumps, r);
    }
    if (tall != 1.f) {
        // Its mouth lies as much lower.
        struct { Row2 *p; size_t n, cap; } lips = {0};
        for (size_t i = 0; i < k.skull.lips.n; i++) { Row2 r = AT(k.skull.lips, i); r.c[1] *= tall; PUSH(m, lips, r); }
        k.skull.lips.p = lips.p;
    }
    if (stout > 0.f) {
        // Heavy bone: legs and feet, and a barrel and a neck to go with them.
        Row5s fore = {0}, hind = {0};
        Row6s trunk = {0};
        Row4s neck = {0};
        for (size_t i = 0; i < k.fore_r.n; i++) { Row5 r = AT(k.fore_r, i); for (int c = 1; c < 5; c++) r.c[c] *= 1.f + (r.c[0] < 1.f ? 0.25f : 0.55f) * stout; PUSH(m, fore, r); }
        for (size_t i = 0; i < k.hind_r.n; i++) { Row5 r = AT(k.hind_r, i); for (int c = 1; c < 5; c++) r.c[c] *= 1.f + (r.c[0] < 1.f ? 0.20f : 0.45f) * stout; PUSH(m, hind, r); }
        for (size_t i = 0; i < k.trunk.n; i++) { Row6 r = AT(k.trunk, i); r.c[3] *= 1.f + 0.14f * stout, r.c[4] *= 1.f + 0.28f * stout; PUSH(m, trunk, r); }
        for (size_t i = 0; i < k.neck.n; i++) { Row4 r = AT(k.neck, i); for (int c = 1; c < 4; c++) r.c[c] *= 1.f + 0.22f * stout; PUSH(m, neck, r); }
        k.fore_r.p = fore.p, k.hind_r.p = hind.p, k.trunk.p = trunk.p, k.neck.p = neck.p;
        k.foot.wide *= 1.f + 0.40f * stout;
    }
    V3s dock = {0};
    for (size_t i = 0; i < k.tail.n; i++) { V3 t = AT(k.tail, i); t.c[2] = mostf(t.c[2], 0.010f); PUSH(m, dock, t); }
    k.tail.p = dock.p;
    // The edge a ruff has over the neck is for hair to end in: on a body of clay it is a collar.
    Row5s ruff = {0};
    for (size_t i = 0; i < k.skull.coat.n; i++) { Row5 r = AT(k.skull.coat, i); r.c[4] *= r.c[4] > 0.09f ? 0.45f : 1.f; PUSH(m, ruff, r); }
    k.skull.coat.p = ruff.p;
    k.skull.rings.p = rings.p, k.skull.lumps.p = lumps.p;
    k.skull.nose[1] -= 0.012f * rise, k.skull.nostril[1] -= 0.012f * rise;
    k.skull.nose[2] *= 1.f + 0.5f * (broad - 1.f), k.skull.nostril[2] *= 1.f + 0.5f * (broad - 1.f);
    if (k.skull.ear_size[0] > 0.f) {
        // Up to half way it leans out; from there on it hangs, and is put on afterwards (herd's own leaf).
        head->eared = true, head->ear = k.skull.ear, head->long_ = k.skull.ear_size[0], head->wide = k.skull.ear_size[1];
        if (head->hang >= 0.5f) k.skull.ear_size[0] = 0.f;
        else k.skull.ear_way.c[0] = mostf(k.skull.ear_way.c[0], k.skull.ear_way.c[0] + (86.f - k.skull.ear_way.c[0]) * 2.f * head->hang);
    }
    return k;
}
