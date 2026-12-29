// What is under a foot and under a wheel: how high each place of it is over its lowest one.
#include "trod/in.h"

const char *const trod_feet[TROD_FEET] = {"boot", "shoe", "bare", "dog", "wolf", "cat", "bear", "horse", "cow", "deer", "pig", "sheep", "bird", "goose"};
const char *const trod_wheels[TROD_WHEELS] = {"cart", "bike", "car", "truck", "tractor", "tank"};
enum { IS_BOOT, IS_SHOE, IS_BARE, IS_DOG, IS_WOLF, IS_CAT, IS_BEAR, IS_HORSE, IS_COW, IS_DEER, IS_PIG, IS_SHEEP, IS_BIRD, IS_GOOSE };
enum { IS_CART, IS_BIKE, IS_CAR, IS_TRUCK, IS_TRACTOR, IS_TANK };
const Beast trod_beasts[TROD_FEET] = {
    {"boot", 2, 0.300f, 0.72f, 0.19f, 7.f, 1.f, 1.f}, {"shoe", 2, 0.285f, 0.70f, 0.18f, 7.f, 0.9f, 1.f}, {"bare", 2, 0.255f, 0.66f, 0.18f, 6.f, 0.85f, 1.f},
    {"dog", 4, 0.080f, 0.36f, 0.13f, 3.f, 0.42f, 0.88f}, {"wolf", 4, 0.115f, 0.46f, 0.14f, 2.f, 0.55f, 0.88f}, {"cat", 4, 0.038f, 0.20f, 0.07f, 0.f, 0.20f, 0.95f}, {"bear", 4, 0.200f, 0.62f, 0.34f, -6.f, 1.0f, 1.25f},
    {"horse", 4, 0.135f, 0.82f, 0.22f, 2.f, 1.5f, 0.95f}, {"cow", 4, 0.115f, 0.68f, 0.26f, 5.f, 1.5f, 0.92f}, {"deer", 4, 0.070f, 0.48f, 0.13f, 4.f, 0.9f, 0.92f}, {"pig", 4, 0.062f, 0.36f, 0.16f, 6.f, 0.9f, 0.92f}, {"sheep", 4, 0.060f, 0.34f, 0.15f, 4.f, 0.75f, 0.94f},
    {"bird", 2, 0.065f, 0.10f, 0.05f, -4.f, 0.10f, 1.f}, {"goose", 2, 0.095f, 0.20f, 0.11f, -10.f, 0.35f, 1.f}};
const Wheel trod_rollers[TROD_WHEELS] = {{"cart", 0.055f, 1.35f, 1.7f, 0.f}, {"bike", 0.045f, 0.f, 0.7f, 0.004f}, {"car", 0.19f, 1.5f, 1.2f, 0.008f}, {"truck", 0.28f, 1.95f, 1.8f, 0.014f}, {"tractor", 0.42f, 1.75f, 1.9f, 0.032f}, {"tank", 0.45f, 2.3f, 1.8f, 0.028f}};

// ---- of cushions: shares of how long it is
typedef struct { float x, y, a, b, turn, z, round; } P;
#define BOTH(x, y, a, b, t, z, r) {x, y, a, b, t, z, r}, {-(x), y, a, b, -(t), z, r}
static const P BARE_[] = {{0.02f, -0.37f, 0.125f, 0.135f, 0.f, 0.f, 0.10f}, {0.075f, -0.08f, 0.095f, 0.28f, 4.f, 0.014f, 0.07f}, {0.095f, 0.19f, 0.105f, 0.13f, 0.f, 0.004f, 0.07f}, {-0.065f, 0.235f, 0.125f, 0.125f, 0.f, 0.f, 0.08f}, {0.02f, 0.22f, 0.15f, 0.11f, 0.f, 0.005f, 0.07f},
    {-0.118f, 0.425f, 0.060f, 0.075f, 4.f, 0.006f, 0.06f}, {-0.012f, 0.450f, 0.037f, 0.050f, 0.f, 0.012f, 0.05f}, {0.056f, 0.428f, 0.034f, 0.046f, -6.f, 0.014f, 0.05f}, {0.113f, 0.392f, 0.032f, 0.042f, -12.f, 0.016f, 0.05f}, {0.158f, 0.338f, 0.030f, 0.038f, -18.f, 0.018f, 0.045f},
    {-0.01f, -0.06f, 0.15f, 0.36f, 3.f, 0.060f, 0.12f}, {0.02f, 0.36f, 0.165f, 0.11f, 0.f, 0.050f, 0.08f}};
static const P DOG_[] = {{0.f, -0.17f, 0.25f, 0.19f, 0.f, 0.f, 0.17f}, BOTH(0.17f, -0.27f, 0.14f, 0.13f, 0.f, 0.01f, 0.13f), BOTH(0.135f, 0.215f, 0.110f, 0.165f, -4.f, 0.f, 0.14f), BOTH(0.335f, 0.02f, 0.105f, 0.155f, -14.f, 0.01f, 0.13f),
    BOTH(0.150f, 0.435f, 0.028f, 0.065f, 0.f, 0.03f, 0.06f), BOTH(0.375f, 0.215f, 0.026f, 0.055f, -12.f, 0.05f, 0.06f), {0.f, 0.f, 0.43f, 0.45f, 0.f, 0.13f, 0.30f}};
static const P CAT_[] = {{0.f, -0.17f, 0.23f, 0.18f, 0.f, 0.f, 0.17f}, BOTH(0.17f, -0.26f, 0.13f, 0.12f, 0.f, 0.f, 0.13f), {-0.09f, 0.27f, 0.115f, 0.145f, 0.f, 0.f, 0.14f}, {0.16f, 0.22f, 0.115f, 0.145f, -6.f, 0.f, 0.14f}, BOTH(0.355f, 0.03f, 0.105f, 0.135f, -14.f, 0.f, 0.13f), {0.f, 0.f, 0.46f, 0.44f, 0.f, 0.14f, 0.30f}};
static const P BEAR_[] = {{0.f, -0.10f, 0.46f, 0.22f, 0.f, 0.f, 0.14f}, {0.02f, -0.24f, 0.30f, 0.16f, 0.f, 0.02f, 0.12f}, {0.f, 0.265f, 0.095f, 0.105f, 0.f, 0.f, 0.10f}, BOTH(0.205f, 0.235f, 0.090f, 0.100f, -6.f, 0.f, 0.10f), BOTH(0.385f, 0.150f, 0.082f, 0.095f, -14.f, 0.01f, 0.09f),
    {0.f, 0.500f, 0.020f, 0.070f, 0.f, 0.02f, 0.05f}, BOTH(0.225f, 0.470f, 0.020f, 0.068f, -6.f, 0.02f, 0.05f), BOTH(0.420f, 0.370f, 0.019f, 0.062f, -14.f, 0.03f, 0.05f), {0.f, 0.02f, 0.50f, 0.42f, 0.f, 0.09f, 0.20f}};
static const P BEHIND_[] = {{0.f, 0.10f, 0.40f, 0.17f, 0.f, 0.f, 0.12f}, {0.02f, -0.15f, 0.31f, 0.26f, 0.f, 0.03f, 0.12f}, {0.03f, -0.36f, 0.21f, 0.15f, 0.f, 0.01f, 0.11f}, {0.f, 0.345f, 0.080f, 0.085f, 0.f, 0.f, 0.09f}, BOTH(0.175f, 0.325f, 0.075f, 0.082f, -6.f, 0.f, 0.09f), BOTH(0.330f, 0.260f, 0.068f, 0.078f, -14.f, 0.01f, 0.08f),
    {0.f, 0.500f, 0.017f, 0.050f, 0.f, 0.03f, 0.05f}, BOTH(0.190f, 0.480f, 0.017f, 0.050f, -6.f, 0.03f, 0.05f), {0.f, 0.f, 0.42f, 0.47f, 0.f, 0.09f, 0.20f}};
static const P COW_[] = {BOTH(0.225f, 0.f, 0.185f, 0.50f, 5.f, 0.f, 0.09f), BOTH(0.250f, -0.20f, 0.200f, 0.30f, 0.f, 0.f, 0.10f), {0.f, -0.12f, 0.30f, 0.34f, 0.f, 0.12f, 0.20f}};
static const P DEER_[] = {BOTH(0.165f, 0.02f, 0.135f, 0.50f, 6.f, 0.f, 0.08f), BOTH(0.185f, -0.22f, 0.150f, 0.27f, 0.f, 0.f, 0.10f), {0.f, -0.16f, 0.24f, 0.30f, 0.f, 0.14f, 0.20f}};
static const P PIG_[] = {BOTH(0.210f, 0.04f, 0.170f, 0.44f, -5.f, 0.f, 0.10f), BOTH(0.225f, -0.18f, 0.185f, 0.26f, 0.f, 0.f, 0.10f), BOTH(0.400f, -0.62f, 0.075f, 0.120f, -20.f, 0.10f, 0.08f), {0.f, -0.10f, 0.28f, 0.34f, 0.f, 0.12f, 0.20f}};
static const P BIRD_[] = {{0.f, 0.20f, 0.045f, 0.32f, 0.f, 0.f, 0.07f}, BOTH(0.165f, 0.140f, 0.042f, 0.270f, -36.f, 0.f, 0.07f), {0.02f, -0.28f, 0.040f, 0.230f, 4.f, 0.02f, 0.07f}, {0.f, -0.05f, 0.080f, 0.085f, 0.f, 0.f, 0.08f}};
static const P GOOSE_[] = {{0.f, 0.10f, 0.050f, 0.40f, 0.f, 0.f, 0.07f}, BOTH(0.215f, 0.070f, 0.045f, 0.390f, -30.f, 0.f, 0.07f), {0.f, 0.17f, 0.31f, 0.22f, 0.f, 0.045f, 0.06f}, {0.f, 0.f, 0.17f, 0.22f, 0.f, 0.040f, 0.06f}};

// ---- of an outline: from the middle of the heel round by the outside, shares of how long it is
static const float EDGE_[][2] = {{0.005f, 0.f}, {0.085f, 0.018f}, {0.133f, 0.085f}, {0.142f, 0.190f}, {0.130f, 0.310f}, {0.138f, 0.440f}, {0.166f, 0.580f}, {0.176f, 0.700f}, {0.158f, 0.830f}, {0.108f, 0.935f}, {0.025f, 0.995f}, {-0.060f, 0.985f}, {-0.127f, 0.915f}, {-0.166f, 0.790f}, {-0.166f, 0.665f},
    {-0.128f, 0.520f}, {-0.098f, 0.395f}, {-0.106f, 0.270f}, {-0.130f, 0.150f}, {-0.112f, 0.048f}, {-0.058f, 0.006f}};
Sole trod_sole_of(Mem *m, int kind, bool hind, float size, uint32_t seed) {
    Sole s = {.kind = kind, .size = size, .reach = {size * 0.54f, size * 0.56f}, .tread = (int)(seed % 3)}; const P *of = NULL; size_t n = 0;
#define OF(list) do { of = list; n = COUNT(list); } while (0)
    switch (kind) {
        case IS_BOOT: case IS_SHOE: {
            const size_t k = COUNT(EDGE_);
            for (size_t i = 0; i < k; i++) for (int j = 0; j < 3; j++) {
                const float *a = EDGE_[(i + k - 1) % k], *b = EDGE_[i], *c = EDGE_[(i + 1) % k], *d = EDGE_[(i + 2) % k], t = (float)j / 3.f; float p[2];
                for (int e = 0; e < 2; e++) p[e] = 0.5f * (2.f * b[e] + (c[e] - a[e]) * t + (2.f * a[e] - 5.f * b[e] + 4.f * c[e] - d[e]) * t * t + (3.f * b[e] - a[e] - 3.f * c[e] + d[e]) * t * t * t);
                PUSH(m, s.line, uv2(p[0] * size, (p[1] - 0.5f) * size));
            }
            s.reach[0] = size * 0.2f;
            s.reach[1] = size * 0.51f;
            return s;
        }
        case IS_BARE: OF(BARE_); s.reach[0] = size * 0.24f; break;
        case IS_DOG: case IS_WOLF: OF(DOG_); break;
        case IS_CAT: OF(CAT_); break;
        case IS_BEAR: if (hind) OF(BEHIND_); else OF(BEAR_); s.reach[1] = size * 0.60f; break;
        case IS_HORSE: return s;
        case IS_COW: case IS_SHEEP: OF(COW_); break;
        case IS_DEER: OF(DEER_); break;
        case IS_PIG: OF(PIG_); s.reach[1] = size * 0.78f; break;
        case IS_BIRD: OF(BIRD_); break;
        default: OF(GOOSE_); break;
    }
    // A wolf's foot is longer than a dog's of its size, and its toes lie closer.
    const float slim = kind == IS_WOLF ? 0.88f : 1.f;
    for (size_t i = 0; i < n; i++) PUSH(m, s.pads, (Pad){{of[i].x * size * slim, of[i].y * size}, {of[i].a * size * slim, of[i].b * size}, of[i].turn * (float)(PI64 / 180.), of[i].z * size, of[i].round * size});
    return s;
}
#undef OF

/// 1 on a bar of `wide` in every `each`, 0 between two, `soft` metres from one to the other.
static float bar(float x, float each, float wide_, float soft) { float t = rest32(x, each), d = wide_ / 2.f - fabsf(t - wide_ / 2.f); d = mostf(d, t - each + 0.f); return ramp(-soft, soft, d); }
static float shod(const Sole *s, float x, float y) {
    float near = BIG, run = 0.f, along = 0.f; bool in = false; const size_t n = s->line.n;
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        const float *a = AT(s->line, j).c, *b = AT(s->line, i).c, ex = b[0] - a[0], ey = b[1] - a[1], px = x - a[0], py = y - a[1], l = ex * ex + ey * ey, t = withinf((px * ex + py * ey) / l, 0.f, 1.f), qx = px - ex * t, qy = py - ey * t, d = qx * qx + qy * qy, side = sqrtf(l);
        if ((a[1] > y) != (b[1] > y) && x < ex * (y - a[1]) / ey + a[0]) in = !in;
        if (d < near) { near = d; along = run + side * t; }
        run += side;
    }
    if (!in) return BIG;
    const float e = sqrtf(near), t = y / s->size + 0.5f, k = s->size / 0.30f, r = 0.005f * k;
    float p = e < r ? r - sqrtf(mostf(r * r - (r - e) * (r - e), 0.f)) : 0.f;
    if (s->kind == IS_SHOE) return p + 0.013f * k * ramp(0.268f, 0.276f, t) * (1.f - ramp(0.30f, 0.47f, t)) + 0.0012f * k * ramp(0.0015f, 0.f, fabsf(e - 0.009f * k));
    // Lugs along its rim and others between them; none under the arch.
    const float soft = 0.0011f * k; float lug;
    if (e < 0.0205f * k) lug = bar(along, 0.0270f * k, 0.0195f * k, soft) * ramp(0.0205f * k, 0.0185f * k, e);
    else {
        const float u = x + 0.012f * k, v = y; lug = ramp(0.0245f * k, 0.0265f * k, e);
        if (t < 0.36f) lug *= bar(v + 0.003f * k, 0.0215f * k, 0.0145f * k, soft);
        else if (s->tread == 0) lug *= bar(v + 0.55f * fabsf(u), 0.0265f * k, 0.0175f * k, soft);
        else if (s->tread == 1) lug *= bar(v, 0.0225f * k, 0.0160f * k, soft) * bar(u + (floorf(v / (0.0225f * k)) - 2.f * floorf(v / (0.045f * k))) * 0.0115f * k, 0.0230f * k, 0.0165f * k, soft);
        else lug *= bar(v + 0.0075f * k * (fabsf(rest32(u, 0.030f * k) - 0.015f * k) / (0.0075f * k) - 1.f), 0.0170f * k, 0.0105f * k, soft);
    }
    const float arch = ramp(0.335f, 0.350f, t) * (1.f - ramp(0.430f, 0.455f, t));
    return p + 0.0062f * k * (1.f - lug) * (1.f - arch) + 0.0125f * k * arch;
}
static float hoof(const Sole *s, float x, float y) {
    const float u = x / (s->size * 0.47f), v = y / (s->size * 0.5f), q = sqrtf(u * u + v * v), k = s->size;
    if (q >= 1.f) return BIG;
    const float edge = q > 0.93f ? (q - 0.93f) / 0.07f : 0.f, wall = ramp(0.80f, 0.76f, q);
    float p = 0.05f * k * edge * edge + wall * 0.055f * k + 0.03f * k * wall * (1.f - q);
    // The frog: a wedge from the heel, and the heel open to both sides of it.
    const float wedge = 0.30f * ramp(0.35f, -0.75f, v);
    if (v < 0.3f && fabsf(u) < wedge + 0.05f) p = leastf(p, 0.030f * k + 0.05f * k * ramp(wedge - 0.10f, wedge + 0.05f, fabsf(u)));
    if (v < -0.72f && fabsf(u) < 0.42f) p = mostf(p, 0.035f * k);
    return p;
}
float trod_sole_at(const Sole *s, float x, float y) {
    if (fabsf(x) > s->reach[0] || fabsf(y) > s->reach[1]) return BIG;
    if (s->line.n) return shod(s, x, y);
    if (!s->pads.n) return hoof(s, x, y);
    float o = BIG;
    for (size_t i = 0; i < s->pads.n; i++) {
        const Pad *p = &s->pads.p[i]; const float cs = cosf(p->turn), sn = sinf(p->turn), dx = x - p->at[0], dy = y - p->at[1], u = (dx * cs + dy * sn) / p->r[0], v = (dy * cs - dx * sn) / p->r[1], q = u * u + v * v;
        if (q < 1.f) o = leastf(o, p->z + p->round * (1.f - sqrtf(1.f - q)));
    }
    return o;
}
float trod_tread_at(int wheel, float half, float across, float along) {
    const float e = half - fabsf(across), k = half * 2.f / trod_rollers[wheel].wide, high = trod_rollers[wheel].high * k; float r = 0.f, lug = 1.f;
    // It never goes quite straight, and rubs the walls to a slope.
    if (e < 0.f) return e < -0.7f * half ? BIG : high - e * 2.6f;
    switch (wheel) {
        case IS_CART: r = 0.012f * k; break;
        case IS_BIKE: r = 0.018f * k; lug = bar(along + (across > 0.f ? 0.009f * k : 0.f), 0.018f * k, 0.011f * k, 0.0012f); break;
        case IS_CAR: case IS_TRUCK: {
            const float each = half * 2.f / 5.f, a = across + half, n = floorf(a / each);
            r = 0.022f * k;
            lug = bar(a - 0.004f * k, each, each - 0.008f * k, 0.0014f) * bar(along + n * 0.013f * k + 0.3f * fabsf(across), 0.034f * k, 0.029f * k, 0.0012f);
            break;
        }
        case IS_TRACTOR: r = 0.03f * k; lug = bar(along + fabsf(across) * 0.85f + (across > 0.f ? 0.10f * k : 0.f), 0.20f * k, 0.062f * k, 0.004f); break;
        default: r = 0.006f * k; lug = mostf(bar(along, 0.155f * k, 0.030f * k, 0.003f), 0.55f * bar(along + 0.0775f * k, 0.155f * k, 0.105f * k, 0.004f) * ramp(0.075f * k, 0.085f * k, fabsf(across))); break;
    }
    return (e < r ? r - sqrtf(mostf(r * r - (r - e) * (r - e), 0.f)) : 0.f) + high * (1.f - lug);
}
