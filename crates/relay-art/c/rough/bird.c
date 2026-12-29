// A bird to begin from, out of limbs, balls and leaves: standing with its wings folded, or with them spread. Numbers are heights of a crow.
#include "rough/in.h"

static const char *const PARTS[] = {"head", NULL};
/// low: how much shorter its legs are than a crow's; chest, throat: how deep and thick; beak: long, high, wide; brow, hook: 0 to 1; hand: how long the outer feathers are.
typedef struct { const char *name; float height, low, chest, throat, neck, head, beak[3], eye, brow, hook, thigh, leg, toe, claw, wings, broad, hand, tail, vane; bool yoke, web; } Breed;
static const Breed BREEDS[] = {
    {"bird", 0.36f, 0.045f, 1.00f, 1.10f, 0.90f, 1.00f, {1.00f, 1.00f, 1.00f}, 1.00f, 0.15f, 0.25f, 1.00f, 1.00f, 0.95f, 0.90f, 1.00f, 1.00f, 1.00f, 0.95f, 1.00f, false, false},
    {"eagle", 0.85f, 0.095f, 1.10f, 1.18f, 0.80f, 0.92f, {0.86f, 1.04f, 1.06f}, 1.00f, 1.00f, 0.95f, 1.30f, 1.55f, 1.05f, 1.65f, 1.12f, 1.18f, 1.02f, 0.88f, 1.35f, false, false},
    {"gull", 0.42f, 0.080f, 1.04f, 1.12f, 0.80f, 0.98f, {0.95f, 0.80f, 0.78f}, 0.92f, 0.35f, 0.40f, 0.88f, 0.88f, 0.95f, 0.55f, 1.10f, 0.88f, 1.14f, 0.74f, 1.10f, false, true},
    {"parrot", 0.45f, 0.135f, 1.02f, 1.30f, 0.82f, 1.26f, {0.80f, 1.12f, 1.25f}, 0.82f, 0.00f, 1.00f, 1.00f, 1.30f, 0.95f, 0.95f, 1.00f, 1.00f, 1.02f, 1.65f, 0.92f, true, false},
};
static const Breed *breed_of(const char *kind) { for (size_t i = 1; i < sizeof BREEDS / sizeof *BREEDS; i++) if (!strcmp(BREEDS[i].name, kind)) return &BREEDS[i]; return &BREEDS[0]; }
static RoughSliders sliders(Mem *m, const char *kind) {
    static const RoughSlider ALL[] = {{"bulk", 0.7f, 1.4f, 1.f}, {"neck", 0.7f, 1.6f, 1.f}, {"head", 0.75f, 1.4f, 1.f}, {"beak", 0.4f, 1.8f, 1.f}, {"wings", 0.6f, 1.5f, 1.f}, {"tail", 0.4f, 1.8f, 1.f}, {"legs", 0.4f, 1.6f, 1.f}, {"claws", 0.f, 2.f, 1.f}};
    RoughSliders o = {0};
    (void)kind;
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) PUSH(m, o, ALL[i]);
    return o;
}
static RoughNames poses(Mem *m, const char *kind) { RoughNames o = {0}; (void)kind; PUSH(m, o, "stand"); PUSH(m, o, "open"); return o; }

typedef struct { const Breed *of; float bulk, neck, head, beak, wings, tail, claws, low, girth; } Plan;
static float easing(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static V3 upped(const Plan *p, V3 q, float much) { float k = much * (p->neck - 1.f) * 0.20f; return v3(q.c[0], q.c[1] - 0.25f * k, q.c[2] + k); }
static V3 necked(const Plan *p, V3 q) { return upped(p, q, easing((q.c[2] - 0.70f) / 0.12f)); }
static V3 headed(const Plan *p, V3 q) { const V3 c = v3(0.f, -0.300f, 0.880f); return upped(p, add(c, mul(sub(q, c), p->head)), 1.f); }
static V3 hipped(const Plan *p, V3 q) { return v3(q.c[0] + 0.5f * p->girth, q.c[1], q.c[2]); }
static const V3 SHOULDER = {{0.100f, -0.150f, 0.690f}};
static V3 winged(const Plan *p, V3 q) { return add(add(SHOULDER, v3(p->girth, 0.f, 0.f)), mul(sub(q, SHOULDER), p->wings)); }

typedef struct { Mem *m; RoughSteps *s; RoughSpots *out; const Plan *p; } Making;
static void spot(const Making *k, const char *name, V3 at, bool both) { if (k->out) rough_spot(k->m, k->out, name, at, both); }
static void limb(const Making *k, const V3 *at, const V3 *by, size_t n, V3 up, float join, bool both) { if (k->s) knead_limb(k->m, k->s, at, by, n, up, join, both); }
static void ball(const Making *k, V3 at, V3 r, float join, bool both) { if (k->s) knead_ball(k->m, k->s, at, r, join, both); }
static void marked(const Making *k, const char *mark, bool both) { if (k->s) { knead_last(k->s)->mark = mark; if (both) AT(*k->s, k->s->n - 2).mark = mark; } }
static const V3 UP = {{0.f, 0.f, 1.f}};

static void trunk(const Making *k) {
    const Plan *p = k->p;
    float b = p->bulk, c = p->of->chest, t = p->of->throat;
    // y, z, half as wide, over, under, and by what of its breed it is thicker.
    const float LINE[10][6] = {{0.335f, 0.440f, 0.046f, 0.030f, 0.034f, 1.f}, {0.250f, 0.474f, 0.078f, 0.052f, 0.062f, 1.f}, {0.140f, 0.515f, 0.118f, 0.086f, 0.112f, sqrtf(c)}, {0.020f, 0.558f, 0.146f, 0.110f, 0.158f, c},
        {-0.090f, 0.606f, 0.155f, 0.116f, 0.172f, c}, {-0.180f, 0.662f, 0.138f, 0.104f, 0.150f, 0.6f * c + 0.4f * t}, {-0.238f, 0.735f, 0.110f, 0.094f, 0.114f, t}, {-0.268f, 0.805f, 0.088f, 0.082f, 0.090f, t}, {-0.285f, 0.865f, 0.074f, 0.072f, 0.074f, 0.5f + 0.5f * t}, {-0.300f, 0.900f, 0.050f, 0.040f, 0.044f, 1.f}};
    V3 at[10], by[10], top[10], low[10];
    for (int i = 0; i < 10; i++) {
        const float *n = LINE[i];
        float o = n[3] * sqrtf(b * n[5]), u = n[4] * b * n[5];
        V3 q = necked(p, v3(0.f, n[0], n[1]));
        at[i] = v3(0.f, q.c[1], q.c[2] + (o - u) * 0.5f), by[i] = v3(n[2] * b * n[5], (o + u) * 0.5f, 0.f), top[i] = v3(0.f, q.c[1], q.c[2] + o), low[i] = v3(0.f, q.c[1], q.c[2] - u);
    }
    limb(k, at, by, 10, UP, 0.03f, false);
    spot(k, "back", top[4], false); spot(k, "rump", top[1], false); spot(k, "nape", v3(0.f, at[7].c[1] + by[7].c[1], at[7].c[2]), false);
    spot(k, "belly", low[2], false); spot(k, "breast", v3(0.f, at[4].c[1] - 0.8f * by[4].c[1], at[4].c[2] - 0.62f * by[4].c[1]), false); spot(k, "throat", v3(0.f, at[7].c[1] - by[7].c[1], at[7].c[2]), false);
    spot(k, "flank_*", add(at[3], v3(by[3].c[0], 0.f, 0.f)), true);
}
static void head(const Making *k) {
    const Plan *p = k->p;
    float s = p->head, w = p->of->brow, long_ = 0.158f * p->beak * p->of->beak[0], hook = p->of->hook;
    ball(k, headed(p, v3(0.f, -0.300f, 0.895f)), mul(v3(0.072f, 0.096f, 0.064f), s), 0.045f, false);
    ball(k, headed(p, v3(0.f, -0.358f, 0.888f)), mul(v3(0.047f, 0.058f, 0.046f), s), 0.045f, false);
    ball(k, headed(p, v3(0.046f + 0.010f * w, -0.345f - 0.008f * w, 0.925f)), mul(v3(0.020f, 0.042f, 0.011f), s), 0.018f, true);
    V3 eye = headed(p, v3(0.0545f, -0.350f, 0.9040f));
    float r = 0.0165f * s * p->of->eye;
    ball(k, eye, v3(r, r, r), 0.002f, true); marked(k, "eye", true);
    spot(k, "eye_*", add(eye, v3(r, 0.f, 0.f)), true); spot(k, "crown", headed(p, v3(0.f, -0.300f, 0.959f)), false); spot(k, "cheek_*", headed(p, v3(0.066f, -0.330f, 0.872f)), true);
    // The beak: an upper half that runs over the lower one's end, by as much as it is hooked.
    V3 at[2][7], by[2][7];
    for (int h = 0; h < 2; h++) for (int i = 0; i < 7; i++) {
        float x = (float)i / 6.f, t = h ? x * (0.94f - 0.10f * hook) : x, y = -0.372f - long_ * t + 0.022f * (1.f - x), z = 0.888f - (0.011f + 0.045f * hook) * t * t * t * sqrtf(p->beak);
        float high = (0.0385f * powf(1.f - powf(t, 2.2f), 0.75f) + 0.004f) * (1.f + 0.35f * hook) * p->of->beak[1], wide = mostf(0.0275f * p->of->beak[2] * (1.f - 0.86f * powf(t, 0.85f)), 0.0045f);
        if (h) high *= -0.52f;
        at[h][i] = headed(p, v3(0.f, y, z + 0.40f * high + (h ? -0.002f : 0.001f))), by[h][i] = mul(v3(wide * (h ? 0.86f : 1.f), mostf(fabsf(high) * 0.58f, 0.004f), 0.f), s);
    }
    limb(k, at[1], by[1], 7, UP, 0.004f, false); marked(k, "beak", false);
    limb(k, at[0], by[0], 7, UP, 0.002f, false); marked(k, "beak", false);
    spot(k, "beak", add(at[0][1], v3(0.f, 0.f, by[0][1].c[1])), false); spot(k, "beak_tip", at[0][6], false); spot(k, "chin", sub(at[1][1], v3(0.f, 0.f, by[1][1].c[1])), false);
}
static void legs(const Making *k) {
    const Plan *p = k->p;
    const Breed *b = p->of;
    float q = b->thigh, low = p->low, stout = b->leg;
    V3 ankle = hipped(p, v3(0.090f, 0.075f, 0.250f)), foot = hipped(p, v3(0.088f, 0.002f, 0.024f + low));
    const V3 at[5] = {hipped(p, v3(0.058f, 0.045f, 0.515f)), hipped(p, v3(0.086f, -0.004f, 0.440f)), hipped(p, v3(0.098f, 0.010f, 0.370f)), hipped(p, v3(0.094f, 0.047f, 0.300f)), hipped(p, v3(0.0905f, 0.070f, 0.258f))};
    const V3 by[5] = {v3(0.046f * q, 0.066f * q, 0.f), v3(0.050f * q, 0.068f * q, 0.f), v3(0.045f * q, 0.060f * q, 0.f), v3(0.029f * q, 0.036f * q, 0.f), v3(0.0165f * stout, 0.018f * stout, 0.f)};
    limb(k, at, by, 5, v3(0.f, -1.f, 0.f), 0.035f, true);
    V3 line[4] = {add(ankle, v3(0.f, 0.004f, 0.030f)), ankle, lerp(ankle, foot, 0.45f), add(foot, v3(0.f, 0.002f, 0.004f))};
    const float R[4] = {0.0150f, 0.0195f, 0.0122f, 0.0180f};
    V3 round_[4];
    for (int i = 0; i < 4; i++) round_[i] = v3(R[i] * stout, R[i] * stout * 1.1f, 0.f);
    limb(k, line, round_, 4, v3(0.f, -1.f, 0.f), 0.008f, true);
    spot(k, "thigh_*", add(at[1], v3(by[1].c[0], 0.f, 0.f)), true); spot(k, "ankle_*", ankle, true); spot(k, "foot_*", foot, true);
    // Three toes ahead and one behind, or two and two.
    const float TOES[4][4] = {{0.006f, -0.160f, 1.f, 1.f}, {-0.052f, -0.122f, 0.85f, 0.95f}, {b->yoke ? 0.052f : 0.060f, b->yoke ? 0.098f : -0.114f, 0.9f, 0.9f}, {b->yoke ? -0.028f : -0.010f, 0.090f, 0.8f, 1.f}};
    V3 ends[4];
    for (int i = 0; i < 4; i++) {
        const float *t = TOES[i];
        float r = 0.0118f * t[3] * sqrtf(stout);
        V3 from = v3(foot.c[0], foot.c[1], low + r * 1.7f), to = ends[i] = v3(foot.c[0] + t[0] * b->toe, foot.c[1] + t[1] * b->toe, low + r * 1.04f), way = unit(sub(to, from));
        const float KNOTS[5] = {1.25f, 0.98f, 1.10f, 0.90f, 0.86f};
        V3 a[5], w[5];
        for (int j = 0; j < 5; j++) { float x = (float)j / 4.f; a[j] = add(lerp(from, to, x), v3(0.f, 0.f, 0.005f * sinf(x * 3.1416f))), w[j] = v3(KNOTS[j] * r, KNOTS[j] * r, 0.f); }
        limb(k, a, w, 5, UP, 0.006f, true);
        if (!(p->claws > 0.f)) continue;
        float long_ = 0.052f * t[2] * b->claw * p->claws, thick = 0.0074f * sqrtf(b->claw);
        V3 c[4], v[4];
        for (int j = 0; j < 4; j++) { float x = (float)j / 3.f; c[j] = add(to, add(mul(way, long_ * x - 0.004f), v3(0.f, 0.f, long_ * (0.30f * x - 0.58f * x * x)))), v[j] = v3(thick * mostf(1.f - 0.85f * x, 0.2f), thick * mostf(1.f - 0.85f * x, 0.2f), 0.f); c[j].c[2] = mostf(c[j].c[2], low + v[j].c[0]); }
        limb(k, c, v, 4, UP, 0.002f, true); marked(k, "claw", true);
    }
    spot(k, "toe_*", ends[0], true);
    if (b->web && k->s) for (int i = 0; i < 2; i++) {
        V3 o = add(foot, v3(0.f, -0.010f, -0.010f)), a = ends[0], c = ends[1 + i], mid = lerp(lerp(a, c, 0.5f), o, 0.22f);
        const V3 rim[4] = {o, a, mid, c};
        knead_flap(k->m, k->s, rim, 4, NULL, 0, UP, 0.006f, 0.003f, true);
    }
}
/// The end of a flight feather: rooted there, that many degrees back from straight out.
static V3 quill(V3 at, float back, float long_, float drop) { float a = to_radians(back); return add(at, v3(cosf(a) * long_, sinf(a) * long_, -drop * long_)); }
static void wings(const Making *k, bool open) {
    const Plan *p = k->p;
    const Breed *b = p->of;
    float w = p->wings;
    if (open) {
        const V3 elbow = winged(p, v3(0.275f, -0.055f, 0.700f)), wrist = winged(p, v3(0.505f, -0.160f, 0.710f)), hand = winged(p, v3(0.665f, -0.140f, 0.706f)), root = winged(p, SHOULDER);
        const V3 arm[4] = {root, elbow, wrist, hand}, by[4] = {v3(0.050f, 0.034f, 0.f), v3(0.036f, 0.026f, 0.f), v3(0.026f, 0.019f, 0.f), v3(0.013f, 0.010f, 0.f)};
        limb(k, arm, by, 4, UP, 0.02f, true);
        spot(k, "wing_*", root, true); spot(k, "elbow_*", elbow, true); spot(k, "wrist_*", wrist, true); spot(k, "wing_tip_*", quill(hand, 9.f, 0.54f * w * b->hand, 0.04f), true);
        if (!k->s) return;
        // Outer feathers one by one, each a leaf of its own; the inner ones as a sheet with a scalloped edge.
        for (int i = 0; i < 7; i++) {
            float t = (float)i / 6.f, back = 9.f + 60.f * t, long_ = (0.54f + 0.10f * sinf(t * 2.6f) - 0.13f * t) * w * b->hand, wide = (0.030f + 0.022f * t) * w;
            V3 at = lerp(hand, add(wrist, v3(0.012f, 0.012f, 0.f)), powf(t, 0.85f)), end = quill(at, back, long_, 0.04f), way = unit(sub(end, at)), side = unit(cross(UP, way)), lift = v3(0.f, 0.f, 0.0035f * (float)i);
            const V3 rim[6] = {add(sub(at, mul(side, wide * 0.4f)), lift), add(sub(lerp(at, end, 0.55f), mul(side, wide * 0.6f)), lift), add(sub(lerp(at, end, 0.92f), mul(side, wide * 0.42f)), lift), add(end, lift), add(add(lerp(at, end, 0.88f), mul(side, wide * 0.85f)), lift), add(add(lerp(at, end, 0.45f), mul(side, wide)), lift)};
            knead_flap(k->m, k->s, rim, 6, NULL, 0, UP, 0.011f, 0.004f, true);
        }
        V3 rim[32];
        size_t n = 0;
        rim[n++] = add(wrist, v3(0.02f * w, 0.f, 0.f)), rim[n++] = elbow, rim[n++] = root;
        for (int i = 8; i >= 0; i--) {
            float t = (float)i / 8.f;
            V3 at = i > 4 ? lerp(elbow, root, (t - 0.5f) * 1.7f) : lerp(wrist, elbow, t * 2.f);
            float long_ = (0.400f - 0.09f * t) * w * b->broad;
            // Each feather's end is round; between two of them the edge steps in.
            rim[n++] = quill(at, 75.f + 30.f * t, 0.985f * long_, 0.05f), rim[n++] = quill(at, 70.f + 30.f * t, long_, 0.05f);
            if (i) rim[n++] = quill(lerp(at, i > 4 ? elbow : wrist, i > 4 ? 0.18f : 0.24f), 71.f + 30.f * t, 0.94f * long_, 0.05f);
        }
        const V3 in[2] = {add(lerp(elbow, wrist, 0.5f), v3(0.f, 0.10f * w, 0.012f * w)), add(lerp(elbow, root, 0.5f), v3(0.f, 0.12f * w, 0.012f * w))};
        knead_flap(k->m, k->s, rim, n, in, 2, UP, 0.013f, 0.010f, true);
        return;
    }
    // Folded: the wrist before the breast, the hand's feathers over the rump to the tail.
    float g = p->girth, l = sqrtf(w);
    const V3 at[6] = {v3(0.112f + g, -0.205f, 0.662f), v3(0.142f + g, -0.120f, 0.622f), v3(0.146f + g, 0.000f, 0.575f), v3(0.118f + g, 0.130f * l, 0.528f), v3(0.076f + 0.6f * g, 0.270f * l, 0.478f), v3(0.036f, 0.430f * w * b->hand, 0.420f)};
    const V3 by[6] = {v3(0.026f, 0.044f, 0.f), v3(0.032f, 0.082f, 0.f), v3(0.032f, 0.100f * b->broad, 0.f), v3(0.028f, 0.078f * b->broad, 0.f), v3(0.018f, 0.044f, 0.f), v3(0.006f, 0.010f, 0.f)};
    limb(k, at, by, 6, UP, 0.016f, true);
    spot(k, "wing_*", v3(at[1].c[0] + by[1].c[0], at[1].c[1], at[1].c[2]), true); spot(k, "wrist_*", at[0], true); spot(k, "wing_tip_*", at[5], true);
    if (!k->s) return;
    // The edges of its rows of feathers, sunk in.
    for (int i = 0; i < 6; i++) {
        float u = -0.62f + 0.24f * (float)i;
        V3 line[4];
        for (int j = 0; j < 4; j++) { float x = 0.34f + 0.60f * (float)j / 3.f, f = x * 5.f; int a = (int)f; a = a > 4 ? 4 : a; V3 c = lerp(at[a], at[a + 1], f - (float)a), r = lerp(by[a], by[a + 1], f - (float)a); line[j] = v3(c.c[0] + r.c[0], c.c[1], c.c[2] + r.c[1] * u); }
        knead_line(k->m, k->s, line, 4, 0.0055f, -0.0035f, true);
    }
}
static void tail(const Making *k) {
    const Plan *p = k->p;
    const V3 root = v3(0.f, 0.285f, 0.462f), slope = unit(v3(0.f, 0.93f, -0.36f)), over = unit(v3(0.f, 0.36f, 0.93f));
    float long_ = 0.440f * p->tail, wide = 0.045f * p->of->vane, fan = 0.10f * long_;
    V3 end = add(root, mul(slope, long_));
    spot(k, "tail", root, false); spot(k, "tail_tip", end, false);
    if (!k->s) return;
    const V3 rim[7] = {add(sub(root, mul(slope, 0.05f)), v3(wide * 0.8f, 0.f, 0.f)), add(add(root, mul(slope, 0.55f * long_)), v3(wide + 0.6f * fan, 0.f, 0.f)), add(add(root, mul(slope, 0.93f * long_)), v3(wide + fan, 0.f, 0.f)), end,
        add(add(root, mul(slope, 0.93f * long_)), v3(-wide - fan, 0.f, 0.f)), add(add(root, mul(slope, 0.55f * long_)), v3(-wide - 0.6f * fan, 0.f, 0.f)), add(sub(root, mul(slope, 0.05f)), v3(-wide * 0.8f, 0.f, 0.f))};
    const V3 in[1] = {add(add(root, mul(slope, 0.5f * long_)), mul(over, 0.012f))};
    knead_flap(k->m, k->s, rim, 7, in, 1, over, 0.018f, 0.020f, false);
    for (int i = 0; i < 3; i++) {
        float x = (float)i / 2.5f;
        const V3 line[3] = {add(add(root, mul(slope, 0.18f * long_)), v3(x * wide * 0.8f, 0.f, 0.02f)), add(add(root, mul(slope, 0.6f * long_)), v3(x * (wide + 0.6f * fan), 0.f, 0.02f)), add(add(root, mul(slope, 0.92f * long_)), v3(x * (wide + fan), 0.f, 0.02f))};
        knead_line(k->m, k->s, line, 3, 0.005f, -0.003f, i > 0);
    }
}
static bool make(Mem *m, const RoughAsk *a, unsigned threads, RoughSteps *steps, RoughSpots *out, RoughPose *pose, const char **why) {
    (void)pose; (void)threads; (void)why;
    const Breed *b = breed_of(a->kind);
    #define S(name) rough_set(a, name, 1.f)
    Plan p = {.of = b, .bulk = S("bulk"), .neck = mostf(b->neck * S("neck"), 0.55f), .head = b->head * S("head"), .beak = S("beak"), .wings = b->wings * S("wings"), .tail = b->tail * S("tail"), .claws = S("claws"),
        .low = withinf(b->low + (1.f - S("legs")) * 0.16f, -0.12f, 0.17f)};
    #undef S
    p.girth = (b->chest * p.bulk - 1.f) * 0.13f;
    Making k = {m, steps, out, &p};
    trunk(&k); head(&k); legs(&k); wings(&k, !strcmp(a->pose, "open")); tail(&k);
    float high = a->height > 0.f ? a->height : b->height, size = high / (headed(&p, v3(0.f, -0.300f, 0.959f)).c[2] - p.low);
    V3 cut = necked(&p, v3(0.f, -0.252f, 0.770f)), way = unit(v3(0.f, -0.35f, 1.f)), off = v3(0.f, 0.f, -p.low);
    if (!strcmp(a->part, "head")) {
        off = mul(cut, -1.f);
        if (steps) knead_keep(m, steps, cut, way, 2.f);
        if (out) { RoughSpots all = *out; *out = (RoughSpots){0}; for (size_t i = 0; i < all.n; i++) if (dot(sub(AT(all, i).at, cut), way) > 0.f && AT(all, i).at.c[2] > cut.c[2] - 0.02f) PUSH(m, *out, AT(all, i)); }
    }
    if (steps) { knead_move(steps, off); knead_size(steps, size); }
    if (out) rough_moved(out, STILL, off, size);
    return true;
}
const RoughWay rough_BIRD = {.sliders = sliders, .poses = poses, .parts = PARTS, .make = make};
