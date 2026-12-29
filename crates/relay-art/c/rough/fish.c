// A fish and a shark to begin from: a body along its middle line, fins that are leaves, an eye, a mouth and the edge of its gills. Numbers are lengths
// of its own, its snout at y = -0.48.
#include "rough/in.h"
#include "human/make.h"

static const char *const PARTS[] = {NULL};
static RoughSliders sliders(Mem *m, const char *kind) {
    static const RoughSlider ALL[] = {{"bulk", 0.6f, 1.6f, 1.f}, {"head", 0.7f, 1.4f, 1.f}, {"fins", 0.5f, 2.f, 1.f}, {"tail", 0.6f, 1.8f, 1.f}};
    RoughSliders o = {0};
    (void)kind;
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) PUSH(m, o, ALL[i]);
    return o;
}
static RoughNames poses(Mem *m, const char *kind) { RoughNames o = {0}; (void)kind; PUSH(m, o, "stand"); PUSH(m, o, "swim"); return o; }
/// y, z, half as wide, to the back, to the belly.
typedef struct { float y, z, w, o, u; } Node;
static const Node FISH[11] = {{-0.468f, -0.022f, 0.018f, 0.018f, 0.015f}, {-0.436f, -0.014f, 0.035f, 0.041f, 0.031f}, {-0.375f, -0.004f, 0.0515f, 0.066f, 0.055f}, {-0.290f, 0.002f, 0.066f, 0.094f, 0.084f}, {-0.170f, 0.004f, 0.0735f, 0.116f, 0.111f},
    {-0.030f, 0.003f, 0.069f, 0.111f, 0.112f}, {0.100f, 0.001f, 0.0545f, 0.084f, 0.086f}, {0.205f, 0.f, 0.0345f, 0.054f, 0.052f}, {0.280f, 0.f, 0.0205f, 0.0385f, 0.037f}, {0.335f, 0.f, 0.0115f, 0.0385f, 0.0385f}, {0.350f, 0.f, 0.008f, 0.036f, 0.036f}};
static const Node SHARK[11] = {{-0.478f, 0.012f, 0.014f, 0.010f, 0.009f}, {-0.440f, 0.010f, 0.036f, 0.026f, 0.022f}, {-0.370f, 0.006f, 0.058f, 0.046f, 0.046f}, {-0.280f, 0.004f, 0.070f, 0.062f, 0.066f}, {-0.170f, 0.003f, 0.0765f, 0.074f, 0.078f},
    {-0.040f, 0.002f, 0.072f, 0.073f, 0.076f}, {0.090f, 0.002f, 0.056f, 0.057f, 0.058f}, {0.200f, 0.002f, 0.036f, 0.038f, 0.036f}, {0.285f, 0.003f, 0.022f, 0.024f, 0.021f}, {0.335f, 0.005f, 0.016f, 0.017f, 0.014f}, {0.360f, 0.008f, 0.011f, 0.013f, 0.011f}};
typedef struct { Mem *m; RoughSteps *s; RoughSpots *out; Node n[11]; float mid, bulk, head, fins, tail; bool shark; } Plan;
static Node at(const Plan *p, float y) {
    int i = 0;
    while (i < 9 && p->n[i + 1].y < y) i++;
    const Node *a = &p->n[i], *b = &p->n[i + 1];
    float t = withinf((y - a->y) / (b->y - a->y), 0.f, 1.f);
    return (Node){y, a->z + (b->z - a->z) * t, a->w + (b->w - a->w) * t, a->o + (b->o - a->o) * t, a->u + (b->u - a->u) * t};
}
static void spot(const Plan *p, const char *name, V3 q, bool both) { if (p->out) rough_spot(p->m, p->out, name, q, both); }
static const V3 UP = {{0.f, 0.f, 1.f}};
/// A fin: its root's two ends, then its rim, on the flat of `to`.
static void fin(const Plan *p, const V3 *rim, size_t n, V3 to, float thick, bool both) { if (p->s) knead_flap(p->m, p->s, rim, n, NULL, 0, to, thick, 0.010f, both); }
static void fins(const Plan *p) {
    float k = p->fins, t = p->tail, m = p->mid;
    const V3 side = v3(1.f, 0.f, 0.f);
    if (p->shark) {
        Node d = at(p, -0.10f), e = at(p, 0.02f), b = at(p, 0.24f);
        float top = m + d.z + d.o, low = m + e.z + e.o;
        const V3 back[5] = {v3(0.f, -0.125f, top - 0.02f), v3(0.f, -0.045f, top + 0.095f * k), v3(0.f, -0.005f, top + 0.135f * k), v3(0.f, 0.005f, top + 0.060f * k), v3(0.f, 0.030f, low - 0.012f)};
        const V3 small[4] = {v3(0.f, 0.225f, m + b.z + b.o - 0.008f), v3(0.f, 0.260f, m + b.z + b.o + 0.030f * k), v3(0.f, 0.270f, m + b.z + b.o + 0.012f * k), v3(0.f, 0.262f, m + b.z + b.o - 0.010f)};
        const V3 lobe[9] = {v3(0.f, 0.335f, m + 0.010f), v3(0.f, 0.395f, m + 0.095f * t), v3(0.f, 0.350f + 0.135f * t, m + 0.205f * t), v3(0.f, 0.365f + 0.135f * t, m + 0.200f * t), v3(0.f, 0.440f, m + 0.085f * t), v3(0.f, 0.405f, m + 0.012f), v3(0.f, 0.425f, m - 0.080f * t), v3(0.f, 0.415f, m - 0.090f * t), v3(0.f, 0.365f, m - 0.030f * t)};
        const Node r = at(p, -0.19f), v = at(p, 0.12f);
        const V3 breast[5] = {v3(r.w * 0.75f, -0.225f, m - 0.040f * p->bulk), v3(0.75f * r.w + 0.095f * k, -0.160f, m - 0.062f), v3(0.75f * r.w + 0.190f * k, -0.070f, m - 0.088f), v3(0.75f * r.w + 0.170f * k, -0.062f, m - 0.084f), v3(r.w * 0.75f, -0.125f, m - 0.044f * p->bulk)};
        const V3 belly[4] = {v3(v.w * 0.45f, 0.110f, m - v.u * 0.78f), v3(v.w * 0.45f + 0.050f * k, 0.165f, m - v.u - 0.018f * k), v3(v.w * 0.45f + 0.040f * k, 0.172f, m - v.u - 0.016f * k), v3(v.w * 0.35f, 0.162f, m - v.u * 0.66f)};
        fin(p, back, 5, side, 0.013f, false); fin(p, small, 4, side, 0.008f, false); fin(p, lobe, 9, side, 0.012f, false); fin(p, breast, 5, UP, 0.013f, true); fin(p, belly, 4, UP, 0.009f, true);
        spot(p, "fin_back", back[2], false); spot(p, "tail_tip", lobe[2], false); spot(p, "tail_low", lobe[6], false); spot(p, "fin_breast_*", breast[2], true); spot(p, "fin_belly_*", belly[1], true);
        return;
    }
    // On its back: high in front on hard rays, low behind.
    static const float HIGH[6][2] = {{0.f, 0.050f}, {0.10f, 0.118f}, {0.22f, 0.112f}, {0.55f, 0.066f}, {0.85f, 0.052f}, {1.f, 0.030f}};
    V3 back[12], under[8], fan[12];
    for (int i = 0; i < 6; i++) {
        float u = HIGH[i][0], h = HIGH[i][1] * k, y = -0.135f + 0.320f * u;
        Node c = at(p, y);
        back[i] = v3(0.f, y + h * (0.55f + 0.45f * u) + 0.02f * k, m + c.z + c.o + h);
        back[11 - i] = v3(0.f, y, m + c.z + c.o - 0.014f);
    }
    fin(p, back, 12, side, 0.0085f, false);
    static const float LOW[4][2] = {{0.f, 0.050f}, {0.18f, 0.088f}, {0.6f, 0.058f}, {1.f, 0.026f}};
    for (int i = 0; i < 4; i++) { float y = 0.130f + 0.095f * LOW[i][0], h = LOW[i][1] * k; Node c = at(p, y); under[i] = v3(0.f, y + 0.75f * h, m + c.z - c.u - 0.92f * h); under[7 - i] = v3(0.f, y, m + c.z - c.u + 0.012f); }
    fin(p, under, 8, side, 0.0075f, false);
    // The tail, forked.
    for (int i = 0; i < 9; i++) {
        float x = (float)i / 4.f - 1.f, a = to_radians(47.f * x), far = t * (0.088f + 0.108f * powf(fabsf(x), 1.35f));
        fan[i] = v3(0.f, 0.336f - 0.018f * x * x + far * cosf(a) + 0.030f * t * fabsf(x), m + 0.049f * x + far * sinf(a) * 1.06f);
    }
    fan[9] = v3(0.f, 0.318f, m + 0.034f), fan[10] = v3(0.f, 0.300f, m), fan[11] = v3(0.f, 0.318f, m - 0.034f);
    fin(p, fan, 12, side, 0.0095f, false);
    const Node b = at(p, -0.222f), v = at(p, -0.035f);
    V3 r = v3(b.w * 0.86f, -0.225f, m - 0.046f * p->bulk);
    const V3 breast[6] = {add(r, v3(0.f, -0.004f, 0.018f)), add(r, v3(0.050f * k, 0.080f * k, 0.006f * k)), add(r, v3(0.082f * k, 0.128f * k, -0.026f * k)), add(r, v3(0.070f * k, 0.110f * k, -0.062f * k)), add(r, v3(0.038f * k, 0.060f * k, -0.060f * k)), add(r, v3(0.f, 0.006f, -0.020f))};
    V3 g = v3(0.0235f * p->bulk, -0.035f, m + v.z - 0.90f * v.u);
    const V3 belly[5] = {add(g, v3(-0.006f, -0.014f, 0.004f)), add(g, v3(0.026f * k, 0.050f * k, -0.052f * k)), add(g, v3(0.040f * k, 0.080f * k, -0.054f * k)), add(g, v3(0.030f * k, 0.074f * k, -0.022f * k)), add(g, v3(0.006f, 0.020f, 0.010f))};
    fin(p, breast, 6, unit(v3(1.f, -0.5f, 0.35f)), 0.0075f, true); fin(p, belly, 5, unit(v3(1.f, -0.35f, 0.75f)), 0.0075f, true);
    spot(p, "fin_back", back[1], false); spot(p, "fin_under", under[1], false); spot(p, "tail_tip", fan[8], false); spot(p, "tail_low", fan[0], false); spot(p, "fin_breast_*", breast[2], true); spot(p, "fin_belly_*", belly[2], true);
}
static void lines(const Plan *p) {
    float m = p->mid;
    if (!p->s) return;
    if (p->shark) {
        for (int i = 0; i < 5; i++) {
            float y = -0.262f + 0.017f * (float)i;
            Node c = at(p, y);
            const V3 slit[3] = {v3(c.w * 1.02f, y - 0.003f, m + 0.026f), v3(c.w * 1.04f, y + 0.004f, m), v3(c.w * 1.0f, y - 0.002f, m - 0.030f)};
            knead_line(p->m, p->s, slit, 3, 0.0032f, -0.0028f, true);
        }
        V3 lip[7];
        for (int i = 0; i < 7; i++) { float a = 1.35f * ((float)i / 3.f - 1.f); Node c = at(p, -0.345f - 0.055f * cosf(a)); lip[i] = v3(sinf(a) * 0.044f, -0.345f - 0.055f * cosf(a), m + c.z - c.u * 0.93f); }
        knead_line(p->m, p->s, lip, 7, 0.0055f, -0.0049f, false);
        return;
    }
    // The free edge of the lid over its gills, and the furrow before it.
    V3 lid[7], before[5];
    for (int i = 0; i < 7; i++) { float z = -0.082f + 0.140f * (float)i / 6.f, e = (z + 0.012f) / 0.092f, y = -0.262f + 0.052f * (1.f - e * e); lid[i] = v3(at(p, y).w, y, m + z * p->bulk); }
    for (int i = 0; i < 5; i++) { float z = -0.050f + 0.090f * (float)i / 4.f; before[i] = v3(at(p, -0.30f).w, -0.296f + 0.006f * (float)(i == 2), m + z); }
    knead_line(p->m, p->s, lid, 7, 0.0065f, -0.0055f, true);
    knead_line(p->m, p->s, before, 5, 0.0050f, -0.0025f, true);
    const V3 lip[5] = {v3(0.0320f, -0.432f, m - 0.032f), v3(0.0215f, -0.462f, m - 0.027f), v3(0.f, -0.484f, m - 0.024f), v3(-0.0215f, -0.462f, m - 0.027f), v3(-0.0320f, -0.432f, m - 0.032f)};
    knead_line(p->m, p->s, lip, 5, 0.0050f, -0.0045f, false);
}
/// A fish that swims is bent to one side and the other, the more the nearer its tail.
static V3 bent(V3 q) { float y = q.c[1] + 0.48f; return v3(q.c[0] + (0.018f + 0.085f * y * y) * sinf(5.6f * y - 1.1f) + 0.016f, q.c[1], q.c[2]); }
static bool make(Mem *m, const RoughAsk *a, unsigned threads, RoughSteps *steps, RoughSpots *out, RoughPose *pose, const char **why) {
    (void)pose; (void)threads; (void)why;
    Plan p = {.m = m, .s = steps, .out = out, .shark = !strcmp(a->kind, "shark"), .bulk = rough_set(a, "bulk", 1.f), .head = rough_set(a, "head", 1.f), .fins = rough_set(a, "fins", 1.f), .tail = rough_set(a, "tail", 1.f)};
    V3 line[11], by[11];
    for (int i = 0; i < 11; i++) {
        Node n = p.shark ? SHARK[i] : FISH[i];
        float b = 1.f + (p.bulk - 1.f) * easef((n.y + 0.44f) / 0.12f) * easef((0.34f - n.y) / 0.2f), h = 1.f + (p.head - 1.f) * easef((-0.18f - n.y) / 0.14f);
        n.w *= b * h, n.o *= b * h, n.u *= b * h;
        p.n[i] = n;
    }
    p.mid = p.shark ? mostf(mostf(0.080f * p.bulk, 0.095f), 0.092f * p.tail) + 0.002f : mostf(0.085f * p.fins + 0.118f * p.bulk, 0.045f + 0.157f * p.tail);
    for (int i = 0; i < 11; i++) { const Node *n = &p.n[i]; line[i] = v3(0.f, n->y, p.mid + n->z + (n->o - n->u) * 0.5f), by[i] = v3(n->w, (n->o + n->u) * 0.5f, 0.f); }
    if (steps) knead_limb(m, steps, line, by, 11, UP, 0.01f, false);
    float ey = p.shark ? -0.392f : -0.382f, ez = p.shark ? 0.022f : 0.020f;
    Node e = at(&p, ey);
    float r = (p.shark ? 0.0085f : 0.0200f) * p.head, x = e.w * sqrtf(mostf(1.f - (ez - e.z) * (ez - e.z) / (e.o * e.o), 0.05f));
    if (steps) {
        if (!p.shark) {
            knead_ball(m, steps, v3(0.030f, -0.335f, p.mid - 0.010f), v3(0.034f, 0.055f, 0.050f), 0.03f, true);
            knead_ball(m, steps, v3(x - 0.45f * r, ey, p.mid + ez), v3(r * 1.10f, r * 1.32f, r * 1.32f), 0.008f, true);
        }
        knead_ball(m, steps, v3(x - 0.35f * r, ey, p.mid + ez), v3(r, r, r), 0.0012f, true);
        AT(*steps, steps->n - 1).mark = AT(*steps, steps->n - 2).mark = "eye";
    }
    spot(&p, "eye_*", v3(x + 0.6f * r, ey, p.mid + ez), true);
    spot(&p, "snout", v3(0.f, p.n[0].y - 0.012f, p.mid + p.n[0].z), false);
    spot(&p, "mouth", v3(0.f, p.shark ? -0.400f : -0.482f, p.shark ? p.mid - 0.030f : p.mid - 0.024f), false);
    Node g = at(&p, -0.225f), b = at(&p, -0.10f), t = at(&p, 0.30f);
    spot(&p, "gill_*", v3(g.w, -0.225f, p.mid), true); spot(&p, "back", v3(0.f, -0.10f, p.mid + b.z + b.o), false); spot(&p, "belly", v3(0.f, -0.10f, p.mid + b.z - b.u), false);
    spot(&p, "side_*", v3(b.w, -0.10f, p.mid), true); spot(&p, "tail", v3(0.f, 0.30f, p.mid + t.z), false);
    fins(&p); lines(&p);
    if (!strcmp(a->pose, "swim")) {
        if (steps) for (size_t i = 0; i < steps->n; i++) { RoughStep *s = &AT(*steps, i); for (size_t j = 0; j < s->at.n; j++) AT(s->at, j) = bent(AT(s->at, j)); }
        if (out) for (size_t i = 0; i < out->n; i++) AT(*out, i).at = bent(AT(*out, i).at);
    }
    // `height` is its length: the one measure a fish has.
    float size = a->height > 0.f ? a->height : p.shark ? 3.f : 0.5f;
    if (steps) knead_size(steps, size);
    if (out) rough_moved(out, STILL, v3(0.f, 0.f, 0.f), size);
    return true;
}
const RoughWay rough_FISH = {.sliders = sliders, .poses = poses, .parts = PARTS, .make = make};
