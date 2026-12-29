// A person's bones, each by itself or all of them standing: what a skeleton that walks is hung together from (call/bones.c). In metres on a person
// of 1.75 m as human() stands: the joints are that body's own.
#include "rough/in.h"
#include <stdio.h>

static const V3 UP = {{0.f, 0.f, 1.f}}, AHEAD = {{0.f, -1.f, 0.f}}, BACK = {{0.f, 1.f, 0.f}}, SIDE = {{1.f, 0.f, 0.f}};
static RoughSliders sliders(Mem *m, const char *kind) { (void)m; (void)kind; return (RoughSliders){0}; }
static RoughNames poses(Mem *m, const char *kind) { RoughNames o = {0}; (void)kind; PUSH(m, o, "stand"); return o; }

/// The joints of that body, its left side.
static const struct { const char *name; float at[3]; } JOINTS[] = {{"pelvis", {0.f, 0.010f, 0.950f}}, {"spine_01", {0.f, 0.005f, 1.000f}}, {"spine_02", {0.f, -0.002f, 1.079f}}, {"spine_03", {0.f, 0.f, 1.158f}},
    {"spine_04", {0.f, 0.015f, 1.247f}}, {"spine_05", {0.f, 0.030f, 1.336f}}, {"neck_01", {0.f, 0.020f, 1.445f}}, {"neck_02", {0.f, 0.005f, 1.481f}}, {"head", {0.f, -0.010f, 1.517f}}, {"clavicle", {0.020f, 0.f, 1.391f}},
    {"upperarm", {0.174f, 0.025f, 1.396f}}, {"lowerarm", {0.385f, 0.035f, 1.185f}}, {"hand", {0.568f, -0.005f, 1.002f}}, {"thumb_01", {0.574f, -0.027f, 0.988f}}, {"thumb_02", {0.585f, -0.060f, 0.957f}}, {"thumb_03", {0.595f, -0.080f, 0.930f}},
    {"index_01", {0.626f, -0.046f, 0.943f}}, {"index_02", {0.650f, -0.056f, 0.909f}}, {"index_03", {0.659f, -0.061f, 0.886f}}, {"middle_01", {0.630f, -0.023f, 0.941f}}, {"middle_02", {0.656f, -0.031f, 0.903f}}, {"middle_03", {0.666f, -0.035f, 0.876f}},
    {"ring_01", {0.628f, -0.001f, 0.941f}}, {"ring_02", {0.652f, -0.004f, 0.905f}}, {"ring_03", {0.661f, -0.007f, 0.879f}}, {"pinky_01", {0.621f, 0.020f, 0.942f}}, {"pinky_02", {0.640f, 0.020f, 0.913f}}, {"pinky_03", {0.646f, 0.020f, 0.894f}},
    {"thigh", {0.093f, 0.010f, 0.916f}}, {"calf", {0.095f, 0.f, 0.499f}}, {"foot", {0.091f, 0.030f, 0.084f}}, {"ball", {0.095f, -0.099f, 0.022f}}};
static V3 joint(const char *name) {
    for (size_t i = 0; i < sizeof JOINTS / sizeof *JOINTS; i++) if (!strcmp(JOINTS[i].name, name)) return v3(JOINTS[i].at[0], JOINTS[i].at[1], JOINTS[i].at[2]);
    give_up("a joint that is not there");
}

/// Knots of a bar: where, half as wide across and half as thick along `up`.
typedef struct { float at[3], r[2]; } Knot;
enum { KNOTS = 16 };
static void bar(Mem *m, RoughSteps *s, const Knot *k, size_t n, V3 up, float join) {
    V3 at[KNOTS], by[KNOTS];
    for (size_t i = 0; i < n && i < KNOTS; i++) at[i] = v3(k[i].at[0], k[i].at[1], k[i].at[2]), by[i] = v3(k[i].r[0], k[i].r[1] > 0.f ? k[i].r[1] : k[i].r[0], 0.f);
    knead_limb(m, s, at, by, n < KNOTS ? n : KNOTS, up, join, false);
}
#define BAR(up, join, ...) do { static const Knot k_[] = {__VA_ARGS__}; bar(m, s, k_, sizeof k_ / sizeof *k_, up, join); } while (0)
static void egg(Mem *m, RoughSteps *s, float x, float y, float z, float a, float b, float c, float join) { knead_ball(m, s, v3(x, y, z), v3(a, b, c), join, false); }
static void taken(Mem *m, RoughSteps *s, float x, float y, float z, float a, float b, float c, float join) { egg(m, s, x, y, z, a, b, c, join); knead_last(s)->cut = true; }

// ---- the back
/// How far back the middle of the bodies lies, by height: hollow at the loins, out between the shoulders, in again at the neck.
static float back_at(float z) {
    static const float LINE[][2] = {{1.010f, 0.040f}, {1.070f, 0.033f}, {1.138f, 0.044f}, {1.200f, 0.062f}, {1.290f, 0.074f}, {1.370f, 0.067f}, {1.425f, 0.050f}, {1.470f, 0.034f}, {1.520f, 0.023f}, {1.570f, 0.019f}};
    enum { N = sizeof LINE / sizeof *LINE };
    if (z <= LINE[0][0]) return LINE[0][1];
    for (size_t i = 1; i < N; i++) if (z <= LINE[i][0]) { float t = (z - LINE[i - 1][0]) / (LINE[i][0] - LINE[i - 1][0]); return LINE[i - 1][1] + (LINE[i][1] - LINE[i - 1][1]) * t; }
    return LINE[N - 1][1];
}
enum { BACKS = 24, NECKS = 7, RIBS = 12 };
/// The middle of each, from the first of the neck to the last of the loins.
static float height_of(int i) { return i < NECKS ? 1.566f - 0.0197f * (float)i : i < NECKS + RIBS ? 1.425f - 0.0236f * (float)(i - NECKS) : 1.1365f - 0.0315f * (float)(i - NECKS - RIBS); }
static void vertebra(Mem *m, RoughSteps *s, int i) {
    bool neck = i < NECKS, loin = i >= NECKS + RIBS;
    float z = height_of(i), y = back_at(z), t = (float)i / (float)(BACKS - 1);
    float w = neck ? 0.0115f : 0.0125f + 0.0115f * t, d = neck ? 0.0080f : 0.0105f + 0.0060f * t, h = neck ? 0.0068f : loin ? 0.0125f : 0.0092f;
    // The body, a spool; the arch behind it; what stands out to the sides, and back.
    const V3 at[3] = {v3(0.f, y, z - h), v3(0.f, y, z), v3(0.f, y, z + h)}, by[3] = {v3(w, d, 0.f), v3(w * 0.84f, d * 0.84f, 0.f), v3(w * 0.98f, d * 0.98f, 0.f)};
    knead_limb(m, s, at, by, 3, BACK, 0.001f, false);
    float b = y + d;
    knead_ball(m, s, v3(w * 0.62f, b + 0.004f, z + h * 0.2f), v3(0.0042f, 0.0070f, h * 0.62f), 0.003f, true);
    egg(m, s, 0.f, b + 0.0115f, z, w * 0.62f, 0.0040f, h * 0.70f, 0.004f);
    float out = neck ? 0.0240f : loin ? 0.0400f : 0.0310f - 0.0005f * (float)(i - NECKS), far = neck ? 0.017f + 0.0022f * (float)i : loin ? 0.034f : 0.036f, fall = neck ? 0.006f : loin ? 0.004f : 0.026f;
    const V3 side[3] = {v3(w * 0.6f, b + 0.0050f, z), v3((w * 0.6f + out) * 0.55f, b + (neck ? 0.003f : 0.0080f), z), v3(out, b + (neck ? 0.f : loin ? 0.007f : 0.0140f), z + (loin ? 0.f : 0.002f))};
    const V3 thick[3] = {v3(0.0040f, 0.0048f, 0.f), v3(0.0030f, 0.0036f, 0.f), v3(0.0042f, 0.0050f, 0.f)};
    knead_limb(m, s, side, thick, 3, UP, 0.003f, true);
    const V3 spine[3] = {v3(0.f, b + 0.0100f, z), v3(0.f, b + 0.0100f + far * 0.5f, z - fall * 0.45f), v3(0.f, b + 0.0100f + far * (loin ? 0.78f : 0.72f), z - fall)};
    const V3 flat[3] = {v3(0.0032f, h * 0.55f, 0.f), v3(0.0026f, loin ? h * 0.72f : 0.0052f, 0.f), v3(0.0036f, loin ? h * 0.66f : 0.0046f, 0.f)};
    knead_limb(m, s, spine, flat, 3, UP, 0.003f, false);
}
/// Those whose middle lies from this height to that one.
static void backs(Mem *m, RoughSteps *s, float from, float to) { for (int i = 0; i < BACKS; i++) if (height_of(i) >= from && height_of(i) < to) vertebra(m, s, i); }

/// Where the breastbone's front is, at that height.
static float breast_at(float z) { return -0.046f - 0.044f * withinf((1.392f - z) / 0.150f, 0.f, 1.1f); }
static void ribs(Mem *m, RoughSteps *s) {
    // Half as wide, how far back and to the front, how far it falls on its way, and how far round it goes.
    static const float R[RIBS][5] = {{0.058f, 0.072f, -0.045f, 0.028f, 150.f}, {0.084f, 0.088f, -0.062f, 0.042f, 150.f}, {0.102f, 0.100f, -0.074f, 0.054f, 150.f}, {0.113f, 0.107f, -0.084f, 0.064f, 150.f}, {0.121f, 0.112f, -0.091f, 0.073f, 150.f},
        {0.127f, 0.114f, -0.096f, 0.081f, 148.f}, {0.131f, 0.115f, -0.098f, 0.088f, 145.f}, {0.133f, 0.114f, -0.096f, 0.092f, 138.f}, {0.132f, 0.110f, -0.088f, 0.092f, 130.f}, {0.127f, 0.105f, -0.074f, 0.086f, 120.f}, {0.117f, 0.099f, -0.030f, 0.054f, 92.f}, {0.103f, 0.092f, 0.f, 0.036f, 72.f}};
    static const float MEETS[7] = {1.383f, 1.362f, 1.339f, 1.317f, 1.296f, 1.277f, 1.260f};
    enum { ALONG = 12 };
    for (int i = 0; i < RIBS; i++) {
        const float *r = R[i], z = height_of(NECKS + i), mid = 0.022f;
        V3 at[ALONG + 1], by[ALONG + 1];
        size_t n = 0;
        // Its head on the bodies, then round.
        at[n] = v3(0.012f, back_at(z) + 0.004f, z + 0.008f), by[n++] = v3(0.0040f, 0.0048f, 0.f);
        for (int k = 0; k < ALONG; k++) {
            float a = to_radians(15.f + (r[4] - 15.f) * (float)k / (float)(ALONG - 1)), c = cosf(a), round_ = powf(sinf(a), 0.82f), t = (1.f - c) * 0.5f;
            at[n] = v3(r[0] * round_, mid + (c > 0.f ? r[1] - mid : mid - r[2]) * c, z + 0.006f - r[3] * powf(t, 0.9f)), by[n++] = v3(0.0031f, 0.0058f + 0.0012f * t, 0.f);
        }
        knead_limb(m, s, at, by, n, UP, 0.002f, true);
        if (i > 6) continue;
        // What was gristle, up to the breastbone.
        V3 last = at[n - 1], to = v3(0.012f, breast_at(MEETS[i]) + 0.001f, MEETS[i]), way = lerp(last, to, 0.5f);
        way.c[2] -= 0.004f + 0.0022f * (float)i;
        const V3 g[3] = {last, way, to}, wide[3] = {v3(0.0031f, 0.0066f, 0.f), v3(0.0034f, 0.0056f, 0.f), v3(0.0036f, 0.0052f, 0.f)};
        knead_limb(m, s, g, wide, 3, UP, 0.002f, true);
    }
    BAR(AHEAD, 0.002f, {{0.f, -0.0455f, 1.3960f}, {0.0215f, 0.0068f}}, {{0.f, -0.0530f, 1.3680f}, {0.0165f, 0.0062f}}, {{0.f, -0.0590f, 1.3480f}, {0.0115f, 0.0060f}}, {{0.f, -0.0730f, 1.3000f}, {0.0150f, 0.0058f}}, {{0.f, -0.0835f, 1.2620f}, {0.0160f, 0.0058f}},
        {{0.f, -0.0885f, 1.2440f}, {0.0090f, 0.0044f}}, {{0.f, -0.0900f, 1.2190f}, {0.0050f, 0.0030f}});
}
static void hips(Mem *m, RoughSteps *s) {
    static const V3 RIM[] = {{{0.034f, 0.066f, 0.978f}}, {{0.047f, 0.068f, 1.012f}}, {{0.072f, 0.056f, 1.036f}}, {{0.103f, 0.030f, 1.046f}}, {{0.128f, -0.006f, 1.036f}}, {{0.138f, -0.040f, 1.008f}}, {{0.128f, -0.044f, 0.984f}}, {{0.114f, -0.032f, 0.956f}},
        {{0.100f, -0.010f, 0.932f}}, {{0.082f, 0.024f, 0.928f}}, {{0.058f, 0.050f, 0.945f}}};
    static const V3 IN[] = {{{0.098f, 0.026f, 0.990f}}};
    knead_flap(m, s, RIM, sizeof RIM / sizeof *RIM, IN, 1, v3(0.66f, 0.68f, -0.32f), 0.0075f, 0.004f, true);
    static const V3 CREST[] = {{{0.040f, 0.070f, 0.996f}}, {{0.050f, 0.068f, 1.014f}}, {{0.072f, 0.056f, 1.037f}}, {{0.103f, 0.030f, 1.047f}}, {{0.128f, -0.006f, 1.037f}}, {{0.138f, -0.038f, 1.010f}}, {{0.136f, -0.045f, 0.998f}}};
    static const V3 THICK[] = {{{0.0060f, 0.0060f, 0.f}}, {{0.0068f, 0.0066f, 0.f}}, {{0.0064f, 0.0060f, 0.f}}, {{0.0068f, 0.0060f, 0.f}}, {{0.0078f, 0.0064f, 0.f}}, {{0.0076f, 0.0072f, 0.f}}, {{0.0060f, 0.0060f, 0.f}}};
    knead_limb(m, s, CREST, THICK, 7, UP, 0.004f, true);
    // Round the socket of the leg; the bars to the front and down, with the hole between them.
    knead_ball(m, s, v3(0.0840f, 0.0120f, 0.9170f), v3(0.0260f, 0.0310f, 0.0310f), 0.010f, true);
    static const V3 PUBIS[] = {{{0.076f, -0.010f, 0.914f}}, {{0.048f, -0.038f, 0.908f}}, {{0.024f, -0.050f, 0.902f}}, {{0.0090f, -0.052f, 0.892f}}}, P[] = {{{0.0100f, 0.0110f, 0.f}}, {{0.0070f, 0.0070f, 0.f}}, {{0.0076f, 0.0100f, 0.f}}, {{0.0076f, 0.0170f, 0.f}}};
    knead_limb(m, s, PUBIS, P, 4, UP, 0.006f, true);
    static const V3 SEAT[] = {{{0.082f, 0.032f, 0.900f}}, {{0.074f, 0.044f, 0.868f}}, {{0.066f, 0.038f, 0.842f}}, {{0.052f, 0.014f, 0.842f}}, {{0.030f, -0.022f, 0.858f}}, {{0.0110f, -0.045f, 0.880f}}},
        T[] = {{{0.0130f, 0.0130f, 0.f}}, {{0.0110f, 0.0125f, 0.f}}, {{0.0130f, 0.0140f, 0.f}}, {{0.0074f, 0.0084f, 0.f}}, {{0.0058f, 0.0066f, 0.f}}, {{0.0066f, 0.0080f, 0.f}}};
    knead_limb(m, s, SEAT, T, 6, AHEAD, 0.006f, true);
    knead_ball(m, s, v3(0.1010f, 0.0080f, 0.9150f), v3(0.0260f, 0.0255f, 0.0255f), 0.003f, true);
    AT(*s, s->n - 1).cut = AT(*s, s->n - 2).cut = true;
    // The tail of the back, wide above, with its two rows of holes.
    BAR(BACK, 0.003f, {{0.f, 0.0480f, 0.9850f}, {0.0420f, 0.0150f}}, {{0.f, 0.0620f, 0.9560f}, {0.0370f, 0.0125f}}, {{0.f, 0.0730f, 0.9240f}, {0.0270f, 0.0095f}}, {{0.f, 0.0730f, 0.8920f}, {0.0150f, 0.0070f}}, {{0.f, 0.0620f, 0.8680f}, {0.0080f, 0.0052f}}, {{0.f, 0.0500f, 0.8540f}, {0.0044f, 0.0040f}});
    for (int i = 0; i < 3; i++) {
        float z = 0.962f - 0.0215f * (float)i, y = 0.061f + 0.0075f * (float)i;
        knead_ball(m, s, v3(0.0165f - 0.0028f * (float)i, y, z), v3(0.0036f, 0.030f, 0.0040f), 0.002f, true);
        AT(*s, s->n - 1).cut = AT(*s, s->n - 2).cut = true;
        egg(m, s, 0.f, y + 0.0125f, z, 0.0040f, 0.0060f, 0.0080f, 0.004f);
    }
}

// ---- the left side
static void shoulder(Mem *m, RoughSteps *s) {
    BAR(UP, 0.003f, {{0.0170f, -0.0420f, 1.3920f}, {0.0098f, 0.0098f}}, {{0.0380f, -0.0500f, 1.3980f}, {0.0064f, 0.0066f}}, {{0.0700f, -0.0470f, 1.4070f}, {0.0056f, 0.0056f}}, {{0.1050f, -0.0230f, 1.4150f}, {0.0054f, 0.0050f}}, {{0.1380f, 0.0040f, 1.4190f}, {0.0070f, 0.0046f}}, {{0.1620f, 0.0180f, 1.4190f}, {0.0088f, 0.0048f}});
    static const V3 RIM[] = {{{0.080f, 0.074f, 1.406f}}, {{0.070f, 0.090f, 1.372f}}, {{0.076f, 0.105f, 1.310f}}, {{0.090f, 0.110f, 1.248f}}, {{0.104f, 0.106f, 1.252f}}, {{0.126f, 0.086f, 1.306f}}, {{0.148f, 0.056f, 1.366f}}, {{0.156f, 0.044f, 1.392f}}, {{0.128f, 0.058f, 1.408f}}};
    static const V3 IN[] = {{{0.104f, 0.078f, 1.360f}}};
    knead_flap(m, s, RIM, sizeof RIM / sizeof *RIM, IN, 1, v3(0.42f, 0.90f, 0.10f), 0.0042f, 0.004f, false);
    BAR(UP, 0.003f, {{0.0720f, 0.0900f, 1.3680f}, {0.0034f, 0.0040f}}, {{0.0800f, 0.1060f, 1.3080f}, {0.0036f, 0.0040f}}, {{0.0920f, 0.1110f, 1.2500f}, {0.0050f, 0.0050f}});
    BAR(UP, 0.003f, {{0.0960f, 0.1100f, 1.2520f}, {0.0046f, 0.0046f}}, {{0.1250f, 0.0880f, 1.3040f}, {0.0048f, 0.0048f}}, {{0.1500f, 0.0540f, 1.3680f}, {0.0062f, 0.0062f}});
    BAR(UP, 0.003f, {{0.0720f, 0.0920f, 1.3740f}, {0.0040f, 0.0030f}}, {{0.1050f, 0.0930f, 1.3920f}, {0.0080f, 0.0036f}}, {{0.1400f, 0.0780f, 1.4120f}, {0.0098f, 0.0042f}}, {{0.1690f, 0.0520f, 1.4260f}, {0.0120f, 0.0048f}}, {{0.1760f, 0.0280f, 1.4260f}, {0.0110f, 0.0046f}});
    egg(m, s, 0.1540f, 0.0400f, 1.3860f, 0.0080f, 0.0140f, 0.0190f, 0.006f);
    BAR(UP, 0.004f, {{0.1460f, 0.0420f, 1.4060f}, {0.0070f, 0.0060f}}, {{0.1440f, 0.0150f, 1.4100f}, {0.0058f, 0.0054f}}, {{0.1520f, -0.0040f, 1.4000f}, {0.0062f, 0.0052f}});
}
/// On a line from a joint to the next, `t` of the way, off it by so much outward and back.
typedef struct { V3 a, d, x, y; } Line;
static Line line_of(const char *a, const char *b) {
    V3 p = joint(a), d = sub(joint(b), p), x = unit(cross(BACK, d));
    if (x.c[0] < 0.f) x = mul(x, -1.f);
    return (Line){p, d, x, unit(cross(d, x)).c[1] > 0.f ? unit(cross(d, x)) : mul(unit(cross(d, x)), -1.f)};
}
static V3 on(const Line *l, float t, float x, float y) { return add(add(l->a, mul(l->d, t)), add(mul(l->x, x), mul(l->y, y))); }
typedef struct { float t, x, y, r[2]; } Mark;
static void along(Mem *m, RoughSteps *s, const Line *l, const Mark *k, size_t n, float join) {
    V3 at[KNOTS], by[KNOTS];
    for (size_t i = 0; i < n && i < KNOTS; i++) at[i] = on(l, k[i].t, k[i].x, k[i].y), by[i] = v3(k[i].r[0], k[i].r[1] > 0.f ? k[i].r[1] : k[i].r[0], 0.f);
    knead_limb(m, s, at, by, n < KNOTS ? n : KNOTS, l->y, join, false);
}
#define ALONG(l, join, ...) do { static const Mark k_[] = {__VA_ARGS__}; along(m, s, l, k_, sizeof k_ / sizeof *k_, join); } while (0)
static void upperarm(Mem *m, RoughSteps *s) {
    const Line l = line_of("upperarm", "lowerarm");
    knead_ball(m, s, on(&l, 0.012f, -0.005f, 0.f), v3(0.0220f, 0.0225f, 0.0220f), 0.f, false);
    knead_ball(m, s, on(&l, 0.055f, 0.0130f, -0.0040f), v3(0.0130f, 0.0140f, 0.0140f), 0.008f, false);
    ALONG(&l, 0.008f, {0.050f, 0.0020f, 0.f, {0.0190f, 0.0180f}}, {0.130f, 0.0030f, 0.f, {0.0135f, 0.0130f}}, {0.260f, 0.0020f, 0.f, {0.0108f, 0.0108f}}, {0.420f, 0.0030f, 0.f, {0.0116f, 0.0104f}}, {0.640f, 0.f, 0.f, {0.0100f, 0.0098f}},
        {0.820f, 0.f, 0.f, {0.0150f, 0.0086f}}, {0.930f, 0.f, 0.f, {0.0260f, 0.0070f}}, {0.965f, 0.f, 0.f, {0.0250f, 0.0074f}});
    // The spool the forearm turns on, and the corners beside it.
    const V3 at[4] = {on(&l, 0.990f, -0.0210f, -0.0010f), on(&l, 0.992f, -0.0060f, -0.0010f), on(&l, 0.992f, 0.0060f, -0.0020f), on(&l, 0.990f, 0.0200f, -0.0030f)}, by[4] = {{{0.0125f, 0.0125f, 0.f}}, {{0.0084f, 0.0084f, 0.f}}, {{0.0092f, 0.0092f, 0.f}}, {{0.0110f, 0.0110f, 0.f}}};
    knead_limb(m, s, at, by, 4, l.y, 0.004f, false);
    knead_ball(m, s, on(&l, 0.950f, -0.0280f, 0.0020f), v3(0.0070f, 0.0060f, 0.0070f), 0.005f, false);
    knead_ball(m, s, on(&l, 0.950f, 0.0270f, 0.0010f), v3(0.0060f, 0.0060f, 0.0070f), 0.005f, false);
}
static void lowerarm(Mem *m, RoughSteps *s) {
    const Line l = line_of("lowerarm", "hand");
    ALONG(&l, 0.002f, {-0.060f, -0.0060f, 0.0150f, {0.0100f, 0.0090f}}, {-0.010f, -0.0070f, 0.0190f, {0.0100f, 0.0085f}}, {0.060f, -0.0080f, 0.0120f, {0.0095f, 0.0110f}}, {0.160f, -0.0090f, 0.0100f, {0.0074f, 0.0082f}}, {0.450f, -0.0100f, 0.0120f, {0.0058f, 0.0062f}}, {0.750f, -0.0060f, 0.0150f, {0.0048f, 0.0050f}},
        {0.930f, -0.0010f, 0.0160f, {0.0062f, 0.0064f}}, {0.965f, 0.f, 0.0160f, {0.0066f, 0.0070f}});
    ALONG(&l, 0.002f, {0.045f, 0.0140f, -0.0010f, {0.0105f, 0.0105f}}, {0.066f, 0.0140f, -0.0010f, {0.0100f, 0.0100f}}, {0.110f, 0.0120f, -0.0010f, {0.0062f, 0.0062f}}, {0.170f, 0.0100f, 0.f, {0.0078f, 0.0070f}}, {0.450f, 0.0110f, -0.0050f, {0.0062f, 0.0074f}}, {0.750f, 0.0060f, -0.0080f, {0.0064f, 0.0086f}},
        {0.920f, 0.0010f, -0.0070f, {0.0088f, 0.0135f}}, {0.970f, 0.f, -0.0060f, {0.0088f, 0.0145f}});
}
static void hand(Mem *m, RoughSteps *s) {
    static const char *const FINGERS[] = {"index_01", "middle_01", "ring_01", "pinky_01"};
    const V3 w = joint("hand"), middle = joint("middle_01"), down = sub(middle, w), out = unit(cross(BACK, down));
    // Two rows of pebbles, and four rods.
    for (int row = 0; row < 2; row++) for (int i = 0; i < 4; i++) {
        float y = -0.0185f + 0.0122f * (float)i + (row ? 0.0015f : 0.f), t = row ? 0.270f - 0.012f * (float)(i % 2) : 0.105f + 0.016f * (float)((i + 1) % 2);
        V3 at = add(add(w, mul(down, t)), add(v3(0.f, y, 0.f), mul(out, (i == 1 || i == 2) ? -0.0022f : 0.0016f)));
        knead_ball(m, s, at, row ? v3(0.0074f, 0.0070f, 0.0074f) : v3(0.0076f, 0.0072f, 0.0080f), 0.0012f, false);
    }
    for (int i = 0; i < 4; i++) {
        V3 to = joint(FINGERS[i]), from = add(add(w, mul(down, 0.380f)), v3(0.f, -0.0165f + 0.0112f * (float)i, 0.f)), at[5], by[5];
        static const float T[5] = {0.f, 0.14f, 0.48f, 0.84f, 0.97f}, R[5] = {0.0062f, 0.0050f, 0.0036f, 0.0046f, 0.0064f};
        for (int k = 0; k < 5; k++) at[k] = add(lerp(from, to, T[k]), mul(out, -0.0026f * sinf(T[k] * 3.1f))), by[k] = v3(R[k], R[k], 0.f);
        knead_limb(m, s, at, by, 5, BACK, 0.0012f, false);
    }
}
/// A bone of a finger or toe from here to there; `last`: the one that ends in a tuft.
static void rod(Mem *m, RoughSteps *s, V3 a, V3 b, float r, bool last) {
    static const float T[5] = {0.07f, 0.20f, 0.55f, 0.82f, 0.94f}, R[2][5] = {{1.f, 0.84f, 0.62f, 0.72f, 0.88f}, {0.96f, 0.76f, 0.46f, 0.46f, 0.62f}};
    V3 at[5], by[5], bow = mul(unit(cross(BACK, sub(b, a))), 0.05f * len(sub(b, a)));
    for (int k = 0; k < 5; k++) at[k] = add(lerp(a, b, T[k]), mul(bow, last ? 0.f : sinf(T[k] * 3.1f))), by[k] = v3(r * R[last][k], r * R[last][k], 0.f);
    knead_limb(m, s, at, by, 5, BACK, 0.f, false);
}
static void thigh(Mem *m, RoughSteps *s) {
    egg(m, s, 0.0930f, 0.0100f, 0.9160f, 0.0232f, 0.0232f, 0.0232f, 0.f);
    BAR(BACK, 0.004f, {{0.1000f, 0.0110f, 0.9120f}, {0.0150f, 0.0140f}}, {{0.1160f, 0.0130f, 0.8980f}, {0.0150f, 0.0130f}}, {{0.1300f, 0.0140f, 0.8840f}, {0.0170f, 0.0150f}});
    egg(m, s, 0.1370f, 0.0180f, 0.9000f, 0.0130f, 0.0180f, 0.0240f, 0.010f);
    egg(m, s, 0.1100f, 0.0290f, 0.8600f, 0.0085f, 0.0085f, 0.0110f, 0.008f);
    BAR(BACK, 0.010f, {{0.1310f, 0.0140f, 0.8850f}, {0.0180f, 0.0160f}}, {{0.1290f, 0.0080f, 0.8400f}, {0.0150f, 0.0145f}}, {{0.1260f, 0.0010f, 0.7700f}, {0.0133f, 0.0136f}}, {{0.1180f, -0.0060f, 0.6900f}, {0.0128f, 0.0138f}}, {{0.1080f, -0.0060f, 0.6050f}, {0.0140f, 0.0138f}}, {{0.1010f, -0.0010f, 0.5500f}, {0.0205f, 0.0160f}}, {{0.0970f, 0.0010f, 0.5260f}, {0.0300f, 0.0180f}});
    egg(m, s, 0.0750f, 0.0110f, 0.5140f, 0.0170f, 0.0265f, 0.0200f, 0.008f);
    egg(m, s, 0.1200f, 0.0110f, 0.5150f, 0.0170f, 0.0265f, 0.0195f, 0.008f);
    taken(m, s, 0.0970f, 0.0330f, 0.5050f, 0.0085f, 0.0190f, 0.0190f, 0.004f);
    taken(m, s, 0.0970f, -0.0210f, 0.5120f, 0.0090f, 0.0060f, 0.0230f, 0.006f);
    // The rough line down its back.
    BAR(SIDE, 0.004f, {{0.1290f, 0.0220f, 0.8300f}, {0.0032f, 0.0030f}}, {{0.1240f, 0.0145f, 0.7300f}, {0.0032f, 0.0030f}}, {{0.1130f, 0.0090f, 0.6300f}, {0.0032f, 0.0030f}});
}
static void calf(Mem *m, RoughSteps *s) {
    egg(m, s, 0.0755f, 0.0080f, 0.4800f, 0.0185f, 0.0225f, 0.0100f, 0.f);
    egg(m, s, 0.1180f, 0.0080f, 0.4800f, 0.0180f, 0.0215f, 0.0100f, 0.012f);
    BAR(BACK, 0.010f, {{0.0970f, 0.0060f, 0.4700f}, {0.0330f, 0.0200f}}, {{0.0960f, 0.0030f, 0.4420f}, {0.0215f, 0.0180f}}, {{0.0940f, -0.0010f, 0.3950f}, {0.0142f, 0.0165f}}, {{0.0910f, 0.f, 0.3100f}, {0.0114f, 0.0146f}}, {{0.0890f, 0.0070f, 0.2150f}, {0.0104f, 0.0122f}}, {{0.0880f, 0.0170f, 0.1420f}, {0.0120f, 0.0120f}}, {{0.0880f, 0.0260f, 0.1080f}, {0.0190f, 0.0165f}}, {{0.0880f, 0.0280f, 0.0990f}, {0.0195f, 0.0165f}});
    egg(m, s, 0.0960f, -0.0170f, 0.4420f, 0.0090f, 0.0075f, 0.0170f, 0.008f);
    egg(m, s, 0.0700f, 0.0260f, 0.0920f, 0.0066f, 0.0110f, 0.0150f, 0.006f);
    BAR(BACK, 0.001f, {{0.1330f, 0.0220f, 0.4640f}, {0.0098f, 0.0100f}}, {{0.1340f, 0.0220f, 0.4400f}, {0.0062f, 0.0062f}}, {{0.1290f, 0.0220f, 0.3300f}, {0.0052f, 0.0056f}}, {{0.1210f, 0.0270f, 0.2000f}, {0.0052f, 0.0056f}}, {{0.1130f, 0.0340f, 0.1250f}, {0.0062f, 0.0068f}}, {{0.1120f, 0.0360f, 0.0920f}, {0.0074f, 0.0105f}}, {{0.1120f, 0.0360f, 0.0760f}, {0.0056f, 0.0070f}});
}
static void cap(Mem *m, RoughSteps *s) { egg(m, s, 0.0970f, -0.0300f, 0.5080f, 0.0205f, 0.0088f, 0.0215f, 0.f); egg(m, s, 0.0970f, -0.0290f, 0.4900f, 0.0100f, 0.0070f, 0.0100f, 0.008f); }
/// Where the five rods of a foot begin and end.
static const float FEET[5][2][3] = {{{0.0730f, -0.0420f, 0.0480f}, {0.0680f, -0.1020f, 0.0160f}}, {{0.0840f, -0.0460f, 0.0500f}, {0.0835f, -0.1120f, 0.0150f}}, {{0.0940f, -0.0420f, 0.0470f}, {0.0970f, -0.1080f, 0.0140f}}, {{0.1030f, -0.0360f, 0.0410f}, {0.1090f, -0.1000f, 0.0130f}}, {{0.1120f, -0.0280f, 0.0340f}, {0.1200f, -0.0890f, 0.0120f}}};
static void foot(Mem *m, RoughSteps *s) {
    egg(m, s, 0.0900f, 0.0260f, 0.0800f, 0.0165f, 0.0230f, 0.0120f, 0.f);
    egg(m, s, 0.0840f, 0.0020f, 0.0670f, 0.0120f, 0.0140f, 0.0120f, 0.006f);
    BAR(UP, 0.003f, {{0.1010f, 0.0060f, 0.0440f}, {0.0130f, 0.0130f}}, {{0.0980f, 0.0320f, 0.0460f}, {0.0130f, 0.0170f}}, {{0.0960f, 0.0600f, 0.0380f}, {0.0145f, 0.0185f}}, {{0.0960f, 0.0780f, 0.0290f}, {0.0150f, 0.0190f}});
    egg(m, s, 0.0790f, -0.0170f, 0.0590f, 0.0140f, 0.0085f, 0.0125f, 0.001f);
    egg(m, s, 0.1050f, -0.0160f, 0.0410f, 0.0120f, 0.0140f, 0.0110f, 0.001f);
    egg(m, s, 0.0720f, -0.0320f, 0.0530f, 0.0088f, 0.0100f, 0.0115f, 0.001f);
    egg(m, s, 0.0850f, -0.0330f, 0.0550f, 0.0066f, 0.0095f, 0.0090f, 0.001f);
    egg(m, s, 0.0950f, -0.0310f, 0.0510f, 0.0066f, 0.0095f, 0.0090f, 0.001f);
    for (int i = 0; i < 5; i++) {
        static const float T[5] = {0.f, 0.14f, 0.50f, 0.86f, 0.97f}, R[5] = {1.f, 0.80f, 0.56f, 0.74f, 0.98f};
        const float r = i ? 0.0066f : 0.0092f;
        V3 a = v3(FEET[i][0][0], FEET[i][0][1], FEET[i][0][2]), b = v3(FEET[i][1][0], FEET[i][1][1], FEET[i][1][2]), at[5], by[5];
        for (int k = 0; k < 5; k++) at[k] = add(lerp(a, b, T[k]), v3(0.f, 0.f, 0.0030f * sinf(T[k] * 3.1f))), by[k] = v3(r * R[k], r * R[k], 0.f);
        knead_limb(m, s, at, by, 5, SIDE, 0.0006f, false);
    }
}
static void toes(Mem *m, RoughSteps *s) {
    for (int i = 0; i < 5; i++) {
        static const float LONG[5][3] = {{0.0290f, 0.0230f, 0.f}, {0.0220f, 0.0110f, 0.0090f}, {0.0200f, 0.0100f, 0.0088f}, {0.0180f, 0.0090f, 0.0084f}, {0.0160f, 0.0080f, 0.0080f}};
        V3 a = v3(FEET[i][1][0], FEET[i][1][1] - 0.002f, FEET[i][1][2]), way = unit(v3(i ? 0.10f * (float)(i - 1) : 0.02f, -1.f, -0.06f));
        for (int k = 0; k < 3; k++) {
            if (!(LONG[i][k] > 0.f)) break;
            V3 b = add(a, mul(way, LONG[i][k]));
            rod(m, s, a, b, i ? 0.0056f - 0.0006f * (float)k : 0.0094f - 0.0012f * (float)k, k == 2 || (!i && k == 1));
            a = b;
        }
    }
}

// ---- each part by its name
typedef enum { HIPS, BACK_1, BACK_2, BACK_3, BACK_4, BACK_5, NECK_1, NECK_2, RIBS_, SHOULDER, UPPERARM, LOWERARM, HAND, THIGH, CALF, CAP, FOOT, TOES, ROD, TIP, PARTS_ } Which;
/// The bone it goes with, and from which joint to which it is long. `sided`: made for the left, and turned over for the right.
static const RoughBone BONES[] = {
    {"hips", "pelvis", "thigh_r", "thigh_l", false, 3600}, {"back_1", "spine_01", "spine_01", "spine_02", false, 1500}, {"back_2", "spine_02", "spine_02", "spine_03", false, 1500}, {"back_3", "spine_03", "spine_03", "spine_04", false, 2000}, {"back_4", "spine_04", "spine_04", "spine_05", false, 2000},
    {"back_5", "spine_05", "spine_05", "neck_01", false, 2000}, {"neck_1", "neck_01", "neck_01", "neck_02", false, 900}, {"neck_2", "neck_02", "neck_02", "head", false, 2000}, {"ribs", "spine_04", "spine_03", "neck_01", false, 9000},
    {"shoulder", "clavicle", "clavicle", "upperarm", true, 1500}, {"upperarm", "upperarm", "upperarm", "lowerarm", true, 1100}, {"lowerarm", "lowerarm", "lowerarm", "hand", true, 1400}, {"hand", "hand", "hand", "middle_01", true, 1900},
    {"thigh", "thigh", "thigh", "calf", true, 1500}, {"calf", "calf", "calf", "foot", true, 1500}, {"cap", "calf", "calf", "foot", true, 220}, {"foot", "foot", "foot", "ball", true, 1900}, {"toes", "ball", "foot", "ball", true, 1300},
    {"rod", "", "", "", false, 170}, {"tip", "", "", "", false, 130}};
_Static_assert(sizeof BONES / sizeof *BONES == PARTS_, "a part without its line");
/// A finger's bone by itself: down from its joint, so long.
static void put(Mem *m, RoughSteps *s, Which w) {
    switch (w) {
        case HIPS: hips(m, s); break;
        case BACK_1: backs(m, s, 0.990f, 1.079f); break;
        case BACK_2: backs(m, s, 1.079f, 1.158f); break;
        case BACK_3: backs(m, s, 1.158f, 1.247f); break;
        case BACK_4: backs(m, s, 1.247f, 1.336f); break;
        case BACK_5: backs(m, s, 1.336f, 1.440f); break;
        case NECK_1: backs(m, s, 1.440f, 1.481f); break;
        case NECK_2: backs(m, s, 1.481f, 1.600f); break;
        case RIBS_: ribs(m, s); break;
        case SHOULDER: shoulder(m, s); break;
        case UPPERARM: upperarm(m, s); break;
        case LOWERARM: lowerarm(m, s); break;
        case HAND: hand(m, s); break;
        case THIGH: thigh(m, s); break;
        case CALF: calf(m, s); break;
        case CAP: cap(m, s); break;
        case FOOT: foot(m, s); break;
        case TOES: toes(m, s); break;
        case ROD: rod(m, s, v3(0.f, 0.f, 0.f), v3(0.f, 0.f, -ROUGH_ROD), 0.0058f, false); break;
        case TIP: rod(m, s, v3(0.f, 0.f, 0.f), v3(0.f, 0.f, -ROUGH_ROD), 0.0066f, true); break;
        case PARTS_: break;
    }
}
/// The other side: left and right changed over.
static void over(Mem *m, RoughSteps *s) {
    for (size_t i = 0; i < s->n; i++) {
        RoughStep *x = &AT(*s, i), was = *x;
        x->at = x->by = x->more = (V3s){0};
        for (size_t k = 0; k < was.at.n; k++) { V3 p = AT(was.at, k); PUSH(m, x->at, v3(-p.c[0], p.c[1], p.c[2])); }
        for (size_t k = 0; k < was.by.n; k++) { V3 b = AT(was.by, k); PUSH(m, x->by, was.is == ROUGH_LIMB ? v3(b.c[0], b.c[1], -b.c[2]) : b); }
        for (size_t k = 0; k < was.more.n; k++) { V3 p = AT(was.more, k); PUSH(m, x->more, v3(-p.c[0], p.c[1], p.c[2])); }
        for (int k = 0; k < 3; k++) x->ways[k].c[0] = -x->ways[k].c[0];
    }
}
static void joined(Mem *m, RoughSteps *s, const RoughSteps *more) { for (size_t i = 0; i < more->n; i++) PUSH(m, *s, AT(*more, i)); }

const RoughBone *rough_bone(size_t i) { return i < PARTS_ ? &BONES[i] : NULL; }
/// A joint of the body these were made for, by a bone's name with its side.
V3 rough_joint(const char *name) {
    size_t n = strlen(name);
    bool right = n > 2 && !strcmp(name + n - 2, "_r"), left = n > 2 && !strcmp(name + n - 2, "_l");
    char bare[24];
    if (n >= sizeof bare) give_up("a joint with too long a name");
    snprintf(bare, sizeof bare, "%.*s", (int)(right || left ? n - 2 : n), name);
    V3 p = joint(bare);
    return right ? v3(-p.c[0], p.c[1], p.c[2]) : p;
}
/// One part by its name, with its side where it has one: from its own joint, which is at (0, 0, 0).
static bool alone(Mem *m, const char *name, RoughSteps *s) {
    size_t n = strlen(name);
    bool right = n > 2 && !strcmp(name + n - 2, "_r");
    for (size_t i = 0; i < PARTS_; i++) {
        const RoughBone *b = &BONES[i];
        size_t is = strlen(b->part);
        if (strncmp(b->part, name, is) != 0 || (b->sided ? n != is + 2 || name[is] != '_' : n != is)) continue;
        put(m, s, (Which)i);
        if (right) over(m, s);
        if (b->from[0]) knead_move(s, mul(rough_joint(b->sided ? right ? rig_words(m, "%s_r", b->from) : rig_words(m, "%s_l", b->from) : b->from), -1.f));
        return true;
    }
    return false;
}
/// All of it as it stands but for the skull, which is a form of its own.
static void standing(Mem *m, RoughSteps *s) {
    static const char *const FINGERS[5][3] = {{"thumb_01", "thumb_02", "thumb_03"}, {"index_01", "index_02", "index_03"}, {"middle_01", "middle_02", "middle_03"}, {"ring_01", "ring_02", "ring_03"}, {"pinky_01", "pinky_02", "pinky_03"}};
    for (int i = HIPS; i <= RIBS_; i++) put(m, s, (Which)i);
    RoughSteps side = {0};
    // What is taken away in the thigh would take from the hips.
    static const Which ORDER[] = {THIGH, SHOULDER, UPPERARM, LOWERARM, HAND, CALF, CAP, FOOT, TOES};
    for (size_t i = 0; i < sizeof ORDER / sizeof *ORDER; i++) put(m, &side, ORDER[i]);
    for (int f = 0; f < 5; f++) for (int k = 0; k < 3; k++) {
        V3 a = joint(FINGERS[f][k]), b = k < 2 ? joint(FINGERS[f][k + 1]) : add(a, mul(sub(a, joint(FINGERS[f][1])), 0.86f));
        rod(m, &side, a, b, (f ? 0.0058f : 0.0068f) * (1.f - 0.10f * (float)k), k == 2);
    }
    joined(m, s, &side);
    over(m, &side);
    joined(m, s, &side);
}
static const char *const PARTS[] = {"hips", "ribs", "back_1", "back_2", "back_3", "back_4", "back_5", "neck_1", "neck_2", "shoulder_l", "shoulder_r", "upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r", "hand_l", "hand_r", "thigh_l", "thigh_r", "calf_l", "calf_r", "cap_l", "cap_r",
    "foot_l", "foot_r", "toes_l", "toes_r", "rod", "tip", NULL};
static bool make(Mem *m, const RoughAsk *a, unsigned threads, RoughSteps *steps, RoughSpots *out, RoughPose *pose, const char **why) {
    (void)threads; (void)pose; (void)why;
    const float size = a->height > 0.f ? a->height / 1.75f : 1.f;
    if (steps) {
        if (a->part[0]) { if (!alone(m, a->part, steps)) give_up("a bone that is not there"); }
        else {
            standing(m, steps);
            RoughAsk head = {.kind = "skull", .part = "", .pose = "stand", .like = "", .jaw = a->jaw};
            RoughSteps top = {0};
            if (!rough_SKULL.make(m, &head, 1, &top, NULL, NULL, why)) return false;
            // The steps that take away there would take from the neck: the skull first.
            knead_move(&top, add(joint("head"), v3(0.f, 0.f, -0.0073f - 0.0420f * a->jaw)));
            RoughSteps rest = *steps;
            *steps = top;
            joined(m, steps, &rest);
        }
        knead_size(steps, size);
    }
    if (!out) return true;
    if (a->part[0]) { rough_spot(m, out, "joint", v3(0.f, 0.f, 0.f), false); return true; }
    static const struct { const char *name, *joint; } ALL[] = {{"shoulder_*", "upperarm"}, {"elbow_*", "lowerarm"}, {"wrist_*", "hand"}, {"hip_*", "thigh"}, {"knee_*", "calf"}, {"ankle_*", "foot"}};
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) rough_spot(m, out, ALL[i].name, mul(joint(ALL[i].joint), size), true);
    rough_spot(m, out, "breast", mul(v3(0.f, -0.088f, 1.262f), size), false);
    rough_spot(m, out, "neck", mul(v3(0.f, back_at(1.5f), 1.5f), size), false);
    return true;
}
const RoughWay rough_BONES = {.sliders = sliders, .poses = poses, .parts = PARTS, .make = make};
