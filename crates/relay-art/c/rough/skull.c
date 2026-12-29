// A person's skull and its lower jaw with every tooth, in clay. Numbers are metres from the head's bone, on a head 23.5 cm from chin to crown.
#include "rough/in.h"

static const char *const PARTS[] = {"cranium", "jaw", NULL};
static const V3 HINGE = {{0.050f, 0.004f, 0.0640f}}, UP = {{0.f, 0.f, 1.f}}, AHEAD = {{0.f, -1.f, 0.f}};
static RoughSliders sliders(Mem *m, const char *kind) {
    RoughSliders o = {0};
    (void)kind;
    PUSH(m, o, ((RoughSlider){"masc", 0.f, 1.f, 0.5f}));
    return o;
}
static RoughNames poses(Mem *m, const char *kind) { RoughNames o = {0}; (void)kind; PUSH(m, o, "stand"); return o; }

typedef struct { float at[3], r[2]; } Knot;                          // across, and along `up`
static void path(Mem *m, RoughSteps *s, const Knot *k, size_t n, V3 up, float join, bool both) {
    V3 at[8], by[8];
    for (size_t i = 0; i < n && i < 8; i++) at[i] = v3(k[i].at[0], k[i].at[1], k[i].at[2]), by[i] = v3(k[i].r[0], k[i].r[1], 0.f);
    knead_limb(m, s, at, by, n, up, join, both);
}
#define PATH(up, join, both, ...) do { static const Knot k_[] = {__VA_ARGS__}; path(m, s, k_, sizeof k_ / sizeof *k_, up, join, both); } while (0)
static void egg(Mem *m, RoughSteps *s, V3 at, V3 r, float join, bool both) { knead_ball(m, s, at, r, join, both); }
/// Taken away, on both sides where it is off the middle; `tilt`: degrees its outer side is tipped down.
static void take(Mem *m, RoughSteps *s, V3 at, V3 r, float tilt, float join) {
    bool both = at.c[0] > 1e-5f;
    knead_ball(m, s, at, r, join, both);
    for (size_t i = s->n - (both ? 2 : 1); i < s->n; i++) {
        RoughStep *x = &AT(*s, i);
        Quat q = quat_axis(v3(0.f, 1.f, 0.f), to_radians(AT(x->at, 0).c[0] < 0.f ? -tilt : tilt));
        x->cut = true;
        for (int k = 0; k < 3; k++) x->ways[k] = quat_turn(q, x->ways[k]);
    }
}
/// Along the arch the teeth stand in, from the middle to the last molar.
static V3 arch(float t, bool upper) {
    float k = upper ? 1.f : 0.955f, a = t * 1.38f;
    return v3(0.0305f * k * sinf(a) * (1.f + 0.03f * a), -0.0925f + (upper ? 0.f : 0.0028f) + 0.050f * (1.f - cosf(a)) * 1.12f, 0.f);
}
static void teeth(Mem *m, RoughSteps *s, bool upper) {
    // Half as wide, deep and high, in millimetres, from the first to the last.
    static const float SET[2][7][3] = {{{2.7f, 3.0f, 5.0f}, {3.0f, 3.1f, 5.0f}, {3.4f, 3.8f, 5.6f}, {3.5f, 3.9f, 4.6f}, {3.6f, 4.2f, 4.2f}, {5.5f, 5.1f, 3.9f}, {5.2f, 5.0f, 3.7f}},
        {{4.3f, 3.3f, 5.6f}, {3.4f, 3.1f, 5.0f}, {3.8f, 3.9f, 5.8f}, {3.5f, 4.3f, 4.4f}, {3.4f, 4.3f, 4.1f}, {4.9f, 5.0f, 3.9f}, {4.6f, 4.9f, 3.6f}}};
    float whole = 0.f, gone = 0.f;
    for (int i = 0; i < 7; i++) whole += SET[upper][i][0] * 2.f;
    for (int i = 0; i < 7; i++) {
        const float *z = SET[upper][i];
        float t = (gone + z[0]) / whole;
        gone += z[0] * 2.f;
        V3 at = arch(t, upper), along = unit(sub(arch(leastf(t + 0.02f, 1.f), upper), arch(mostf(t - 0.02f, 0.f), upper))), out = v3(along.c[1], -along.c[0], 0.f);
        // A block of a tooth, by a leaf as thick as it is deep: its crown narrower at the neck.
        float up = upper ? -1.f : 1.f, w = z[0] * 0.00092f, h = z[2] * 0.001f, base = upper ? 0.0335f : 0.0232f;
        const float RIM[6][2] = {{-0.66f, -1.2f}, {-0.98f, 0.2f}, {-0.86f, 0.98f}, {0.86f, 0.98f}, {0.98f, 0.2f}, {0.66f, -1.2f}};
        V3 rim[7];
        size_t n = 0;
        for (int k = 0; k < 6; k++) {
            rim[n++] = add(at, add(mul(along, RIM[k][0] * w), v3(0.f, 0.f, base + up * h * RIM[k][1])));
            if (k == 2) rim[n++] = add(at, v3(0.f, 0.f, base + up * h * (i == 2 ? 1.28f : 1.04f)));
        }
        knead_flap(m, s, rim, n, NULL, 0, out, z[1] * (i < 2 ? 0.00125f : 0.00165f), 0.0004f, true);
        AT(*s, s->n - 1).mark = AT(*s, s->n - 2).mark = "teeth";
    }
}
static void cranium(Mem *m, RoughSteps *s, float masc) {
    float brow = 0.8f + 0.4f * masc;
    // The vault: wide behind, narrow at the temples, a brow that slopes back; its floor, and the face hung before it.
    egg(m, s, v3(0.f, 0.026f, 0.1460f), v3(0.0720f, 0.0880f, 0.0770f), 0.02f, false);
    egg(m, s, v3(0.f, -0.027f, 0.1490f), v3(0.0590f, 0.0610f, 0.0630f), 0.03f, false);
    egg(m, s, v3(0.f, 0.072f, 0.1220f), v3(0.0540f, 0.0440f, 0.0470f), 0.03f, false);
    egg(m, s, v3(0.040f, 0.036f, 0.1560f), v3(0.0340f, 0.0500f, 0.0480f), 0.03f, true);
    egg(m, s, v3(0.f, 0.018f, 0.0800f), v3(0.0500f, 0.0620f, 0.0220f), 0.02f, false);
    egg(m, s, v3(0.f, -0.046f, 0.0960f), v3(0.0360f, 0.0350f, 0.0330f), 0.02f, false);
    egg(m, s, v3(0.f, -0.066f, 0.0600f), v3(0.0285f, 0.0250f, 0.0230f), 0.015f, false);
    // The brow bone down to the eyes, and the bone beside the nose down to the teeth.
    egg(m, s, v3(0.f, -0.0580f, 0.1310f), v3(0.0430f, 0.0310f, 0.0260f), 0.025f, false);
    egg(m, s, v3(0.0330f, -0.0500f, 0.1200f), v3(0.0200f, 0.0260f, 0.0240f), 0.018f, true);
    egg(m, s, v3(0.0220f, -0.0700f, 0.0690f), v3(0.0150f, 0.0170f, 0.0220f), 0.012f, true);
    egg(m, s, v3(0.0360f, -0.0560f, 0.0800f), v3(0.0150f, 0.0160f, 0.0130f), 0.010f, true);
    // Hollowed at the temples, before the arches stand free of them, and under the cheeks.
    take(m, s, v3(0.0900f, -0.0300f, 0.1180f), v3(0.0300f, 0.0420f, 0.0460f), 0.f, 0.018f);
    take(m, s, v3(0.0540f, -0.0440f, 0.0520f), v3(0.0170f, 0.0260f, 0.0160f), 0.f, 0.010f);
    size_t from = s->n;
    PATH(UP, 0.010f, true, {{0.0060f, -0.0820f, 0.1160f}, {0.0085f, 0.0060f}}, {{0.0230f, -0.0830f, 0.1240f}, {0.0085f, 0.0055f}}, {{0.0405f, -0.0745f, 0.1235f}, {0.0075f, 0.0050f}}, {{0.0520f, -0.0600f, 0.1140f}, {0.0070f, 0.0050f}}, {{0.0550f, -0.0540f, 0.1000f}, {0.0050f, 0.0060f}});
    for (size_t i = from; i < s->n; i++) { RoughStep *x = &AT(*s, i); for (size_t k = 0; k < x->by.n; k++) AT(x->by, k) = mul(AT(x->by, k), brow); }
    egg(m, s, v3(0.f, -0.0840f, 0.1190f), v3(0.0170f, 0.0100f, 0.0110f), 0.012f, false);
    // The cheek, up the outer side of the eye and back to the ear as an arch that stands free.
    PATH(AHEAD, 0.008f, true, {{0.0550f, -0.0545f, 0.1010f}, {0.0050f, 0.0060f}}, {{0.0530f, -0.0590f, 0.0870f}, {0.0070f, 0.0070f}}, {{0.0460f, -0.0690f, 0.0760f}, {0.0095f, 0.0085f}}, {{0.0330f, -0.0790f, 0.0660f}, {0.0110f, 0.0090f}}, {{0.0240f, -0.0800f, 0.0520f}, {0.0090f, 0.0090f}});
    PATH(UP, 0.005f, true, {{0.0500f, -0.0640f, 0.0780f}, {0.0060f, 0.0085f}}, {{0.0610f, -0.0440f, 0.0760f}, {0.0034f, 0.0066f}}, {{0.0665f, -0.0220f, 0.0770f}, {0.0032f, 0.0052f}}, {{0.0660f, 0.f, 0.0800f}, {0.0036f, 0.0050f}}, {{0.0600f, 0.0160f, 0.0830f}, {0.0060f, 0.0060f}});
    // Bone round the ear and behind it; the ridge the neck pulls on.
    PATH(AHEAD, 0.014f, true, {{0.0560f, 0.0260f, 0.0860f}, {0.0110f, 0.0170f}}, {{0.0560f, 0.0250f, 0.0680f}, {0.0095f, 0.0135f}}, {{0.0535f, 0.0215f, 0.0520f}, {0.0060f, 0.0080f}});
    egg(m, s, v3(0.f, 0.1080f, 0.1020f), v3(0.0130f, 0.0070f, 0.0060f), 0.010f, false);
    // The upper jaw; the bridge of the nose, and the spine under it.
    V3 at[6], by[6];
    for (int i = 0; i < 6; i++) at[i] = add(arch((float)i / 5.f, true), v3(0.f, 0.004f, 0.0440f)), by[i] = v3(0.0062f, 0.0105f, 0.f);
    knead_limb(m, s, at, by, 6, UP, 0.008f, true);
    PATH(AHEAD, 0.005f, false, {{0.f, -0.0790f, 0.1130f}, {0.0085f, 0.0060f}}, {{0.f, -0.0860f, 0.1010f}, {0.0072f, 0.0050f}}, {{0.f, -0.0925f, 0.0885f}, {0.0064f, 0.0040f}});
    PATH(AHEAD, 0.005f, true, {{0.0075f, -0.0800f, 0.1100f}, {0.0040f, 0.0070f}}, {{0.0115f, -0.0810f, 0.0930f}, {0.0040f, 0.0080f}}, {{0.0170f, -0.0800f, 0.0760f}, {0.0060f, 0.0090f}});
    egg(m, s, v3(0.f, -0.0935f, 0.0600f), v3(0.0030f, 0.0055f, 0.0030f), 0.005f, false);
    // The eyes: squarish, tipped down at their outer side, narrowing as they go in. The nose: a pear, with its wall down the middle.
    take(m, s, v3(0.0320f, -0.0800f, 0.0985f), v3(0.0185f, 0.0200f, 0.0165f), 14.f, 0.004f);
    take(m, s, v3(0.0265f, -0.0790f, 0.1015f), v3(0.0135f, 0.0200f, 0.0135f), 0.f, 0.004f);
    take(m, s, v3(0.0260f, -0.0600f, 0.0985f), v3(0.0130f, 0.0230f, 0.0120f), 0.f, 0.004f);
    take(m, s, v3(0.0056f, -0.0920f, 0.0690f), v3(0.0072f, 0.0260f, 0.0098f), -12.f, 0.002f);
    take(m, s, v3(0.f, -0.0930f, 0.0800f), v3(0.0068f, 0.0240f, 0.0125f), 0.f, 0.002f);
    PATH(AHEAD, 0.0015f, false, {{0.f, -0.0720f, 0.0920f}, {0.0013f, 0.006f}}, {{0.f, -0.0730f, 0.0640f}, {0.0015f, 0.006f}});
    // The ear's hole, the great hole under it, the hollow roof of the mouth.
    take(m, s, v3(0.0650f, 0.0115f, 0.0730f), v3(0.0120f, 0.0038f, 0.0042f), 0.f, 0.0015f);
    take(m, s, v3(0.f, 0.0300f, 0.0580f), v3(0.0150f, 0.0180f, 0.0160f), 0.f, 0.004f);
    take(m, s, v3(0.f, -0.0560f, 0.0340f), v3(0.0195f, 0.0300f, 0.0140f), 0.f, 0.004f);
    teeth(m, s, true);
}
static void jaw(Mem *m, RoughSteps *s, float masc) {
    float wide = 0.9f + 0.2f * masc;
    // Its body round the front, the branch up to its joint, the point before that, the chin and the corner under the ear.
    PATH(UP, 0.004f, true, {{0.f, -0.0872f, 0.0070f}, {0.0062f, 0.0116f}}, {{0.0150f, -0.0824f, 0.0068f}, {0.0060f, 0.0110f}}, {{0.0260f, -0.0670f, 0.0078f}, {0.0062f, 0.0106f}}, {{0.0350f, -0.0440f, 0.0096f}, {0.0062f, 0.0116f}}, {{0.0420f, -0.0220f, 0.0130f}, {0.0052f, 0.0140f}}, {{0.0460f, -0.0080f, 0.0220f}, {0.0046f, 0.0120f}});
    PATH(AHEAD, 0.008f, true, {{0.0445f, -0.0140f, 0.0140f}, {0.0042f, 0.0150f}}, {{0.0475f, -0.0100f, 0.0320f}, {0.0038f, 0.0160f}}, {{0.0490f, -0.0060f, 0.0480f}, {0.0036f, 0.0135f}});
    PATH(AHEAD, 0.005f, true, {{0.0490f, -0.0020f, 0.0440f}, {0.0042f, 0.0060f}}, {{0.0500f, 0.0040f, 0.0610f}, {0.0068f, 0.0046f}});
    PATH(AHEAD, 0.005f, true, {{0.0480f, -0.0200f, 0.0420f}, {0.0032f, 0.0070f}}, {{0.0480f, -0.0235f, 0.0590f}, {0.0024f, 0.0032f}});
    egg(m, s, v3(0.f, -0.0905f, -0.0002f), mul(v3(0.0120f, 0.0060f, 0.0080f), wide), 0.014f, false);
    egg(m, s, v3(0.0125f, -0.0870f, 0.0002f), mul(v3(0.0065f, 0.0055f, 0.0060f), wide), 0.012f, true);
    egg(m, s, v3(0.0440f, -0.0100f, 0.0090f), mul(v3(0.0050f, 0.0120f, 0.0100f), wide), 0.010f, true);
    // The sockets its teeth stand in.
    V3 at[6], by[6];
    for (int i = 0; i < 6; i++) at[i] = add(arch((float)i / 5.f, false), v3(0.f, 0.001f, 0.0130f)), by[i] = v3(0.0052f, 0.0060f, 0.f);
    knead_limb(m, s, at, by, 6, UP, 0.004f, true);
    teeth(m, s, false);
}
static bool make(Mem *m, const RoughAsk *a, unsigned threads, RoughSteps *steps, RoughSpots *out, RoughPose *pose, const char **why) {
    (void)pose; (void)threads; (void)why;
    bool top = strcmp(a->part, "jaw") != 0, low = strcmp(a->part, "cranium") != 0;
    float masc = rough_set(a, "masc", 0.5f);
    // Open by up to 28 degrees, the front down.
    Quat q = quat_axis(v3(1.f, 0.f, 0.f), to_radians(28.f * a->jaw));
    V3 axis = v3(0.f, HINGE.c[1], HINGE.c[2]), off = sub(axis, quat_turn(q, axis));
    float floor_ = low ? add(quat_turn(q, v3(0.f, -0.090f, -0.0077f)), off).c[2] : 0.028f, size = (a->height > 0.f ? a->height : 0.218f) / 0.231f;
    if (steps) {
        if (low) { jaw(m, steps, masc); knead_turn(steps, q); knead_move(steps, off); }
        if (top) {
            RoughSteps skull = {0};
            cranium(m, &skull, masc);
            // What is taken from the skull is to leave the jaw as it is: the skull first, then what is not cut.
            RoughSteps lower = *steps;
            *steps = skull;
            for (size_t i = 0; i < lower.n; i++) PUSH(m, *steps, AT(lower, i));
        }
        knead_move(steps, v3(0.f, 0.f, -floor_)); knead_size(steps, size);
    }
    if (!out) return true;
    static const struct { const char *name; float at[3]; bool jaw; } ALL[] = {{"eye_*", {0.031f, -0.082f, 0.0985f}, false}, {"brow_*", {0.0300f, -0.0915f, 0.1245f}, false}, {"nose", {0.f, -0.093f, 0.072f}, false}, {"bridge", {0.f, -0.094f, 0.100f}, false}, {"cheek_*", {0.0500f, -0.072f, 0.0760f}, false},
        {"arch_*", {0.0700f, -0.022f, 0.0770f}, false}, {"temple_*", {0.0600f, -0.030f, 0.1220f}, false}, {"forehead", {0.f, -0.081f, 0.150f}, false}, {"crown", {0.f, 0.020f, 0.223f}, false}, {"back", {0.f, 0.116f, 0.122f}, false}, {"ear_*", {0.0640f, 0.0115f, 0.0730f}, false}, {"mastoid_*", {0.0580f, 0.026f, 0.0460f}, false},
        {"teeth", {0.f, -0.096f, 0.0330f}, false}, {"teeth_low", {0.f, -0.093f, 0.0230f}, true}, {"chin", {0.f, -0.097f, 0.f}, true}, {"jaw_*", {0.0480f, -0.004f, 0.0060f}, true}, {"hinge_*", {0.0500f, 0.004f, 0.0640f}, true}};
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        if (ALL[i].jaw ? !low : !top) continue;
        V3 at = v3(ALL[i].at[0], ALL[i].at[1], ALL[i].at[2]);
        if (ALL[i].jaw) at = add(quat_turn(q, at), off);
        rough_spot(m, out, ALL[i].name, at, at.c[0] > 1e-5f);
    }
    rough_moved(out, STILL, v3(0.f, 0.f, -floor_), size);
    return true;
}
const RoughWay rough_SKULL = {.sliders = sliders, .poses = poses, .parts = PARTS, .make = make};
