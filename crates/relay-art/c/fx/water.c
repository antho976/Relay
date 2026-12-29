// Water in the air, as a surface that light goes through: a splash (a crown that rises, breaks into fingers and falls, a jet after it,
// drops, rings that run out) and a ribbon of water along a path, with drops beside it. The C of src/fx/water.rs.
//
// What was thrown flies as thrown things do, so a splash of a metre takes longer than one of a hand.
#include "fx/in.h"

#define G 9.81f

// ---- faces put together
typedef struct { Mem *mem; V3s at; Tris tris; } Wet;
static void tri(Wet *w, uint32_t a, uint32_t b, uint32_t c) { PUSH(w->mem, w->tris, (Tri){{a, b, c}}); }
static V3 middle(const V3 *p, uint32_t n) {
    V3 sum = NOUGHT;
    for (uint32_t i = 0; i < n; i++) sum = add(sum, p[i]);
    return mul(sum, 1.f / (float)n);
}
/// Rows of `n` points that go round, one after another, closed at both ends: a tube, a drop.
static void tube(Wet *w, V3s rows, uint32_t n) {
    uint32_t from = (uint32_t)w->at.n, m = (uint32_t)rows.n / n, last = from + (m - 1) * n, a = from + m * n, b = a + 1;
    for (size_t i = 0; i < (size_t)m * n; i++) PUSH(w->mem, w->at, AT(rows, i));
    for (uint32_t i = 0; i < m - 1; i++) for (uint32_t j = 0; j < n; j++) {
        uint32_t p = from + i * n + j, q = from + i * n + (j + 1) % n;
        tri(w, p, q, q + n);
        tri(w, p, q + n, p + n);
    }
    PUSH(w->mem, w->at, middle(rows.p, n));
    PUSH(w->mem, w->at, middle(rows.p + (size_t)(m - 1) * n, n));
    for (uint32_t j = 0; j < n; j++) {
        uint32_t k = (j + 1) % n;
        tri(w, a, from + k, from + j);
        tri(w, b, last + j, last + k);
    }
}
/// Rows that go round and come back to the first of them: a ring.
static void ring(Wet *w, V3s rows, uint32_t n) {
    uint32_t from = (uint32_t)w->at.n, m = (uint32_t)rows.n / n;
    for (size_t i = 0; i < (size_t)m * n; i++) PUSH(w->mem, w->at, AT(rows, i));
    for (uint32_t i = 0; i < m; i++) for (uint32_t j = 0; j < n; j++) {
        uint32_t a = from + i * n + j, b = from + i * n + (j + 1) % n, a2 = i + 1 == m ? a - i * n : a + n, b2 = i + 1 == m ? b - i * n : b + n;
        tri(w, a, b, b2);
        tri(w, a, b2, a2);
    }
}
/// One way square to `up`.
static V3 across(V3 up) { return unit(cross(up, fabsf(up.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))); }
/// A drop, drawn out by as much as it is fast.
static void drop(Wet *s, V3 p, float r, V3 v, bool fine) {
    float fast = len(v), long_ = 1.f + leastf(fast * 0.09f, 0.5f);
    V3 up = fast > 1e-3f ? unit(v) : v3(0.f, 0.f, 1.f), u = across(up), w = cross(up, u), rows[16 * 8];
    uint32_t n = fine ? 16 : 8, m = fine ? 9 : 5, all = 0;
    for (uint32_t i = 1; i < m; i++) {
        float th = PI_F * (float)i / (float)m, ct = cosf(th);
        // Fuller ahead, thinner behind.
        float z = -ct * long_, k = sinf(th) / sqrtf(long_) * (1.f + 0.12f * -ct);
        for (uint32_t j = 0; j < n; j++) {
            Turn t = turn_of(TAU_F * (float)j / (float)n);
            SPOT(rows, all++) = add(p, mul(add(mul(up, z), add(mul(u, t.c * k), mul(w, t.s * k))), r));
        }
    }
    tube(s, (V3s){rows, all, all}, n);
}
static Mesh mesh_of(Mem *mem, const Wet *w) {
    Mem own;
    mem_open(&own);
    V3s face = {0}, ways = {0};
    SIZED(&own, face, w->at.n);
    SIZED(&own, ways, w->tris.n * 3);
    for (size_t t = 0; t < w->tris.n; t++) {
        const uint32_t *v = w->tris.p[t].v;
        V3 a = AT(w->at, v[0]), n = cross(sub(AT(w->at, v[1]), a), sub(AT(w->at, v[2]), a));
        for (int k = 0; k < 3; k++) AT(face, v[k]) = add(AT(face, v[k]), n);
    }
    for (size_t t = 0; t < w->tris.n; t++) for (size_t k = 0; k < 3; k++) {
        V3 n = AT(face, w->tris.p[t].v[k]);
        AT(ways, t * 3 + k) = dot(n, n) > 0.f ? unit(n) : v3(0.f, 0.f, 1.f);
    }
    Mesh m = mesh_of_tris(mem, w->at, w->tris);
    mesh_set(mem, &m, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = ways});
    mem_close(&own);
    return m;
}

// ---- how a splash goes
/// How fast its crown is thrown up and out, how long it is being thrown, when the jet starts, and how fast.
typedef struct { float up, out, feeds, jet, leaps; } Goes;
static Goes goes_of(float size) {
    float up = sqrtf(2.f * G * size * 0.42f), flies = 2.f * up / G;
    return (Goes){up, size * 0.5f / flies * 0.72f, flies * 0.62f, flies * 0.62f, up * 0.95f};
}
float fx_water_lasts(float size) {
    Goes g = goes_of(size);
    return withinf((g.jet + 2.f * g.leaps * 1.12f / G) * 1.05f, 0.5f, 30.f);
}
/// When it is at its best: what a still picture shows.
static float prime(float size) { return goes_of(size).up / G * 0.86f; }

/// The fingers a crown breaks into: where round it each is, how wide and how strong. And how it is thrown, all round it: nothing is thrown
/// straight up, so it is higher on one side and torn in places (where round it, how wide, how deep).
typedef struct { float at, wide, much; } Finger;
typedef struct { float size, up, out, feeds, tears[6][3]; Finger fingers[32]; uint32_t many; const FxNoise *noise; } Crown;
/// How far round from one place to another, at most half of all.
static float round_from(float a, float b) { return frest(a - b + 0.5f, 1.f) - 0.5f; }
static Crown crown_of(Mem *mem, float size, const Goes *g, uint32_t seed) {
    Crown w = {.size = size, .up = g->up, .out = g->out, .feeds = g->feeds, .noise = fx_noise(mem, seed ^ 0x6372, 0.f, 1.f), .many = 19 + to_u32(luck(seed, 1, 1) * 8.f)};
    float many = (float)w.many;
    for (uint32_t i = 0; i < w.many; i++) SPOT(w.fingers, i) = (Finger){((float)i + 0.5f + (luck(seed, 2, i) - 0.5f) * 0.9f) / many, (0.22f + 0.30f * luck(seed, 4, i)) / many, 0.25f + 0.85f * powf(luck(seed, 3, i), 1.3f)};
    for (uint32_t i = 0; i < 6; i++) { w.tears[i][0] = luck(seed, 6, i); w.tears[i][1] = 0.006f + 0.018f * luck(seed, 7, i); w.tears[i][2] = 0.25f + 0.55f * luck(seed, 8, i); }
    return w;
}
/// How uneven it is thrown at one place round it: broad and fine.
typedef struct { float wob, fine; } Side;
static Side side_of(const Crown *w, Turn t) {
    return (Side){fx_noise_at(w->noise, v3(t.c * 1.1f + 3.f, t.s * 1.1f + 5.f, 7.f)), fx_noise_at(w->noise, v3(t.c * 4.2f + 3.f, t.s * 4.2f + 9.f, 2.f))};
}
/// Where round it goes what left the water at `e`, `age` ago: how far out, and how high.
static V2 thrown(const Crown *w, Side s, float e, float age, float more) {
    float k = e / w->feeds, slow = mostf(1.f - k * 0.86f, 0.f);
    float up = w->up * powf(slow, 0.75f) * (1.f + 0.30f * s.wob + 0.10f * s.fine) * more, out = w->out * (0.80f + 0.62f * slow) * (1.f + 0.22f * s.wob + 0.12f * s.fine) * more;
    float flies = 2.f * w->up / G;
    return (V2){{w->size * 0.17f * (0.55f + 0.75f * sqrtf(k)) + out * age + 0.14f * w->size * p2(age / flies), up * age - G * age * age / 2.f}};
}
/// How much of its height is a sheet there, when it is so old (0 to 1), and how much of a finger it is.
static float sheet(const Crown *w, float x, float aged, float *finger) {
    Turn t = turn_of(TAU_F * x);
    float f = 0.f, torn = 0.f;
    for (uint32_t i = 0; i < w->many; i++) { const Finger *o = &w->fingers[i]; f = mostf(f, o->much * expf(-p2(round_from(x, o->at) / o->wide))); }
    // Torn from its rim down, more and more; the rim draws back between its fingers, and at last they are all there is.
    for (int i = 0; i < 6; i++) { const float *o = w->tears[i]; torn = mostf(torn, o[2] * expf(-p2(round_from(x, o[0]) / (o[1] * (0.6f + 1.6f * aged))))); }
    torn = torn * step(0.12f, 0.5f, aged);
    float rough = 0.13f * fx_noise_at(w->noise, v3(t.c * 2.3f + 1.f, t.s * 2.3f + 2.f, 11.f)) + 0.07f * fx_noise_at(w->noise, v3(t.c * 9.f + 1.f, t.s * 9.f + 2.f, 13.f));
    float all = 0.80f + rough - 0.80f * step(0.34f, 0.98f, aged);
    *finger = f;
    return withinf(all + 0.20f * f * (1.f - aged) - torn, 0.03f, 1.f);
}

/// Of the threads of one finger: where on it a part `q` of its way up is.
typedef struct { const Crown *w; V3 foot; float at, turn, from, quick, much, last, t; } Thread;
static V3 thread_at(const Thread *h, float q) {
    // Past its first water it goes on as far as that was thrown harder.
    float far = withinf((q - h->from) / (1.25f - h->from), 0.f, 1.f), e = h->last * (1.f - leastf(q, 1.f)), more = 1.f + (h->quick - 1.f) * far + 0.24f * h->much * mostf(q - 1.f, 0.f);
    Turn t = turn_of(TAU_F * (h->at + h->turn * far));
    V2 p = thrown(h->w, side_of(h->w, t), e, h->t - e, more);
    return add(h->foot, v3(p.c[0] * t.c, p.c[0] * t.s, p.c[1]));
}
/// What the fingers draw out to: threads that lean out, knot, and break into drops one after another.
static void threads_of(Wet *s, V3 foot, const Crown *w, float t, float mid, const Goes *g, uint32_t seed) {
    enum { LONG = 22, THICK = 9 };
    float size = w->size, flies = 2.f * g->up / G;
    for (uint32_t i = 0; i < w->many; i++) {
#define U(k) luck(seed ^ 0x7468, i, k)
        const Finger *f = &w->fingers[i];
        // By the picture's middle, so that it has the same faces at each of its moments.
        if (mid < 0.07f * flies || mid > flies * (0.55f + 0.3f * f->much) || f->much < 0.34f) continue;
        float none, from = mostf(sheet(w, f->at, t / flies, &none) - 0.05f, 0.f);
        Thread h = {w, foot, f->at, (U(1) - 0.5f) * 0.03f, from, 1.f + 0.16f * f->much * U(2), f->much, leastf(t, g->feeds), t};
        float end = 0.92f + 0.30f * f->much, r0 = size * (0.0050f + 0.0055f * f->much) * (0.75f + 0.5f * U(3));
#define Q(k) (from + (end - from) * (k))
        if (thread_at(&h, Q(1.f)).c[2] < foot.c[2]) continue;
        float beat = 2.2f + 2.6f * U(4), u5 = U(5);
        V3 rows[(LONG + 1) * THICK];
        for (int j = 0; j <= LONG; j++) {
            float k = (float)j / (float)LONG;
            V3 p = thread_at(&h, Q(k)), d = sub(thread_at(&h, Q(leastf(k + 0.02f, 1.f))), thread_at(&h, Q(mostf(k - 0.02f, 0.f)))), up = dot(d, d) > 1e-14f ? unit(d) : v3(0.f, 0.f, 1.f), side = across(up), other = cross(up, side);
            // Knots that grow along it, thin between, and a drop at its end.
            float knots = 1.f + (0.75f * k) * sinf(TAU_F * (k * beat + u5)), head = sqrtf(mostf(1.f - p2((k - 0.93f) / 0.07f), 0.f)) * 1.5f;
            float r = r0 * mostf(mostf((1.f - 0.62f * k) * knots * step(1.f, 0.90f, k), head), 0.05f);
            for (int e = 0; e < THICK; e++) {
                Turn b = turn_of(TAU_F * (float)e / (float)THICK);
                SPOT(rows, j * THICK + e) = add(p, mul(add(mul(side, b.c), mul(other, b.s)), r));
            }
        }
        tube(s, (V3s){rows, sizeof rows / sizeof *rows, 0}, THICK);
        // And those that have broken off ahead of it, smaller and farther apart.
        float ahead = end + 0.05f;
        for (uint32_t j = 0, all = to_u32(1.f + 4.5f * f->much * U(6)); j < all; j++) {
#define V(k) luck(seed ^ 0x6f66, i * 16 + j, k)
            V3 p = thread_at(&h, ahead), b = thread_at(&h, ahead - 0.03f);
            float r = r0 * mostf(1.35f - 0.2f * (float)j, 0.5f) * (0.6f + 0.7f * V(1));
            p = add(p, mul(v3(V(2) - 0.5f, V(3) - 0.5f, V(4) - 0.5f), size * 0.02f));
            if (p.c[2] > foot.c[2]) drop(s, p, r, mul(sub(p, b), 9.f), true);
            ahead += 0.05f + 0.07f * V(5);
#undef V
        }
#undef Q
#undef U
    }
}
static void crown(Wet *s, V3 foot, float size, float t, float mid, const Goes *g, uint32_t seed) {
    enum { ROUND = 288, UP = 26 };
    float flies = 2.f * g->up / G;
    if (mid <= 0.02f * flies || mid >= flies * 1.02f) return;
    t = mostf(t, 1e-4f);
    Mem own;
    mem_open(&own);
    float aged = t / flies, last = leastf(t, g->feeds);
    Crown w = crown_of(&own, size, g, seed);
    // Up its outside and down its inside: round about it is a ring.
    V3s rows = {0};
    SIZED(&own, rows, (size_t)2 * (UP + 1) * ROUND);
    for (size_t j = 0; j < ROUND; j++) {
        float x = (float)j / (float)ROUND, f, top = sheet(&w, x, aged, &f);
        Turn b = turn_of(TAU_F * x);
        Side side = side_of(&w, b);
        for (size_t i = 0; i <= UP; i++) {
            float k = (float)i / (float)UP, q = k * top;
            // The k-th part of what has left the water so far, the first of it highest.
#define PLACE(k) ({ float e_ = last * (1.f - (k)); thrown(&w, side, e_, t - e_, 1.f); })
            V2 p = PLACE(q), p1 = PLACE(leastf(q + 0.02f, 1.f)), p0 = PLACE(mostf(q - 0.02f, 0.f));
#undef PLACE
            float ax = p1.c[0] - p0.c[0], ay = p1.c[1] - p0.c[1], l = mostf(hypotf(ax, ay), 1e-9f), sx = ay / l, sy = -ax / l;
            // Small waves all over it, that go up with it: light is bent another way at each, and it is no pane of glass.
            float rides = q * 3.2f - aged * 2.f;
            float waves = fx_noise_at(w.noise, v3(b.c * 5.5f, b.s * 5.5f, rides * 2.2f + 20.f)) * 0.65f + fx_noise_at(w.noise, v3(b.c * 13.f, b.s * 13.f, rides * 5.f + 40.f)) * 0.35f;
            // Thick where it leaves the water, a film above, a bead along its rim, and more of it in the fingers.
            float rim = expf(-p2((1.f - k) * (float)UP / 1.6f));
            float wide_ = size * (0.0035f + 0.018f * p5(1.f - q) + rim * (0.0035f + 0.006f * f) + 0.003f * f * q) * (1.f + 0.55f * waves) * (1.f - 0.45f * step(0.5f, 1.f, aged));
            float off = size * 0.020f * waves * step(0.02f, 0.3f, q), end = i == UP ? 0.25f : 1.f, z = mostf(p.c[1], -0.004f * size);
            for (int e = 0; e < 2; e++) {
                float o = off + wide_ * (e ? 1.f : -1.f) * end, r = p.c[0] + sx * o;
                AT(rows, (e ? i : 2 * UP + 1 - i) * ROUND + j) = add(foot, v3(r * b.c, r * b.s, z + sy * o));
            }
        }
    }
    ring(s, rows, ROUND);
    threads_of(s, foot, &w, t, mid, g, seed);
    mem_close(&own);
}
static void jet(Wet *s, V3 foot, float size, float t, float mid, const Goes *g, uint32_t seed) {
    enum { M = 26, N = 20 };
    t = mostf(t - g->jet, 1e-4f);
    mid = mid - g->jet;
    float flies = 2.f * g->leaps / G;
    if (mid <= 0.03f * flies || mid >= flies) return;
    float high = mostf(g->leaps * t - G * t * t / 2.f, 0.f), lean[2] = {(luck(seed, 5, 1) - 0.5f) * 0.14f, (luck(seed, 5, 2) - 0.5f) * 0.14f};
    float base = size * 0.075f * (1.f - 0.35f * t / flies), neck = 0.32f + 0.5f * step(0.5f, 0.95f, t / flies);
    V3 rows[(M + 1) * N];
    for (int i = 0; i <= M; i++) {
        float x = (float)i / (float)M;
        // Wide at its foot, a neck, a head that is a drop nearly.
        float head = 0.62f * sqrtf(mostf(1.f - p2((x - 0.90f) / 0.10f), 0.f));
        float r = base * (1.7f * expf(-x * 6.5f) + mostf(0.55f * (1.f - x * neck * 1.3f), 0.10f) * step(1.0f, 0.86f, x) + head * step(0.8f, 0.9f, x) * (0.75f + 0.25f * step(0.2f, 0.6f, t / flies)));
        r = i == M ? base * 0.05f : r * (1.f + 0.10f * sinf(x * 19.f + t * 30.f) * step(0.1f, 0.4f, x));
        for (int j = 0; j < N; j++) {
            Turn b = turn_of(TAU_F * (float)j / 20.f);
            SPOT(rows, i * N + j) = add(foot, v3(r * b.c + lean[0] * high * x * x, r * b.s + lean[1] * high * x * x, high * x - 0.003f * size * (i ? 0.f : 1.f)));
        }
    }
    tube(s, (V3s){rows, sizeof rows / sizeof *rows, 0}, N);
}

/// Everything of a splash `t` seconds after something fell in, of a picture whose middle is at `mid`: what there is then there is at each of
/// its moments, so that they have the same faces.
static void splash(Wet *s, const FxNow *n, float t, float mid) {
    const FxAsk *a = n->ask;
    float size = a->size;
    V3 foot = AT(mid_of(n)->at, 0);
    Goes g = goes_of(size);
    crown(s, foot, size, t, mid, &g, a->seed);
    jet(s, foot, size, t, mid, &g, a->seed);
    // Drops: off the fingers' ends as they fly, a few off the jet.
    float flies = 2.f * g.up / G;
    for (uint32_t i = 0, many = to_u32(110.f * a->sparks); i < many; i++) {
#define U(k) luck(a->seed ^ 0x6472, i, k)
        bool of_jet = i % 12 == 11;
        float from = of_jet ? g.jet + 0.1f * flies * U(1) : flies * (0.02f + 0.42f * U(1) * U(1)), th = TAU_F * U(2);
        if (mid <= from) continue;
        float k = 0.72f + 0.62f * U(3), up = of_jet ? g.leaps * (1.02f + 0.10f * U(3)) : g.up * k * (1.f - 0.5f * from / flies), out = of_jet ? g.out * 0.25f * U(4) : g.out * (0.8f + 1.5f * U(4)), r0 = of_jet ? 0.f : size * 0.15f + out * from;
#define Z(age) ((of_jet ? 0.f : up * from * 0.6f) + up * (age) - G * (age) * (age) / 2.f)
        float r = size * (0.0035f + 0.0135f * p3(U(5))) * (of_jet ? 1.6f : 1.f);
        if (Z(mid - from) < -r) continue;
        float age = t - from, wx = cosf(th), wy = sinf(th), far = r0 + out * age;
        drop(s, add(foot, v3(wx * far, wy * far, Z(age))), r, v3(wx * out, wy * out, up - G * age), pixel_at(n, foot) * 9.f < r);
#undef Z
#undef U
    }
    // Rings that run out over what it fell on.
    for (uint32_t i = 0; i < a->rings; i++) {
        enum { ROUND = 96, OVER = 14 };
        float from = flies * 0.28f * (float)i;
        if (mid - from <= 0.02f) continue;
        float age = mostf(t - from, 0.01f), r = size * 0.2f + sqrtf(size * 1.1f) * 0.62f * age;
        float high = size * 0.020f * expf(-age * 1.9f / sqrtf(size)) * step(0.f, 0.1f, age) * step(fx_water_lasts(size), fx_water_lasts(size) * 0.55f, mid);
        if (high < size * 2e-4f) continue;
        float wide_ = size * (0.045f + 0.03f * age / flies);
        V3 rows[OVER * ROUND];
        for (int k = 0; k < OVER; k++) {
            float x = (float)k / 5.f - 1.f, o = k <= 10 ? -x : ((float)k - 12.f) / 2.5f * 1.0f, z = k <= 10 ? p2(1.f - x * x) * high : -high * 0.05f;
            for (int j = 0; j < ROUND; j++) {
                Turn b = turn_of(TAU_F * (float)j / 96.f);
                SPOT(rows, k * ROUND + j) = add(foot, v3((r + o * wide_) * b.c, (r + o * wide_) * b.s, z + 0.0006f * size));
            }
        }
        ring(s, (V3s){rows, sizeof rows / sizeof *rows, 0}, ROUND);
    }
}

// ---- water so finely torn that it is white: spray off the rim, a mist round the foot, and foam that lies on the water
static void puff(Mem *mem, FxLines *out, V3 foot, V3 p, float r, float white, float hides) {
    bool there = p.c[2] > -r && hides > 0.f;
    // What hides little gives little back. Each is lit as what is there is.
    white = white * hides;
    V3 at = add(foot, p), c = there ? v3(white, white, white * 1.01f) : NOUGHT;
    PUSH(mem, *out, (FxLine){{at, at}, {r, r}, {c, c}, true, there ? leastf(hides, 0.95f) : 0.f});
}
FxMoments fx_spray(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    Goes g = goes_of(a->size);
    float size = a->size, k = mostf(a->speed, 1e-3f), mid = fmodf(fx_phase(n) * a->round + prime(size), a->round) * k, flies = 2.f * g.up / G;
    uint32_t seed = a->seed ^ 0x73707279;
    Mem own;
    mem_open(&own);
    Crown w = crown_of(&own, size, &g, a->seed);
    FxMoments all = {0};
    for (size_t m = 0; m < n->moments; m++) {
        float t = mostf(mid + fx_off(n, m) * k, 1e-4f);
        V3 foot = AT(n->here[m].at, 0);
        FxLines out = {0};
        for (uint32_t i = 0, many = to_u32(1500.f * a->sparks); i < many; i++) {
#define U(k) luck(seed, i, k)
            // Most of it comes off the fingers.
            const Finger *f = &SPOT(w.fingers, whole_of(U(1) * (float)w.many) % w.many);
            float x = U(2) < 0.75f ? f->at + (U(3) + U(4) - 1.f) * 0.05f : U(3), e = g.feeds * 0.55f * U(5) * U(5);
            if (mid <= e) { puff(mem, &out, foot, v3(0.f, 0.f, -1.f), size * 1e-3f, 0.f, 0.f); continue; }
            float age = t - e, more = 0.55f + 0.72f * sqrtf(U(6)) + 0.12f * f->much;
            Turn b = turn_of(TAU_F * x);
            V2 p = thrown(&w, side_of(&w, b), e, age, more);
            V3 off = mul(v3(U(7) - 0.5f, U(8) - 0.5f, U(9) - 0.5f), size * 0.05f + size * 0.10f * age / flies);
            puff(mem, &out, foot, add(v3(p.c[0] * b.c, p.c[0] * b.s, p.c[1]), off), size * (0.0010f + 0.0030f * p4(U(10))), 1.3f, 0.8f);
#undef U
        }
        // Mist: large, soft and hardly there.
        for (uint32_t i = 0, many = to_u32(46.f * a->sparks); i < many; i++) {
#define U(k) luck(seed ^ 0x6d69, i, k)
            float e = flies * 0.30f * U(1), age = mostf(t - e, 0.f), r = size * (0.16f + 0.10f * U(3)) + g.out * (0.5f + 0.6f * U(4)) * age;
            Turn b = turn_of(TAU_F * U(2));
            float there = step(0.f, 0.12f, age / flies) * mostf(1.f - age / flies * 0.95f, 0.f);
            puff(mem, &out, foot, v3(r * b.c, r * b.s, size * 0.03f + size * 0.26f * U(5) * leastf(age / flies * 3.f, 1.f)), size * (0.05f + 0.05f * U(6)) * (0.7f + age / flies), 1.0f, mid > e ? 0.10f * there : 0.f);
#undef U
        }
        // Foam in rags round where it fell in, which runs out with the rings and dies.
        for (uint32_t i = 0; a->rings && i < 900; i++) {
#define U(k) luck(seed ^ 0x666f, i, k)
            Turn b = turn_of(TAU_F * U(1));
            float rag = fx_noise_at(w.noise, v3(b.c * 3.f + 30.f, b.s * 3.f + 30.f, 3.f)) + 0.7f * fx_noise_at(w.noise, v3(b.c * 9.f + 30.f, b.s * 9.f + 30.f, 5.f));
            float front = 0.19f + 0.30f * (1.f - expf(-1.7f * t / flies)), r = size * (front + (U(2) - 0.62f) * (0.07f + 0.16f * t / flies) + 0.035f * rag);
            float there = step(-0.25f, 0.35f, rag + 0.5f * (U(3) - 0.5f)) * step(0.02f, 0.15f, t / flies) * step(fx_water_lasts(size), fx_water_lasts(size) * 0.4f, mid);
            puff(mem, &out, foot, v3(r * b.c, r * b.s, size * 0.003f), size * (0.0022f + 0.0052f * U(4) * U(4)), 1.2f, 0.72f * there * (0.4f + 0.6f * U(5)));
#undef U
        }
        PUSH(mem, all, out);
    }
    mem_close(&own);
    return all;
}

// ---- a ribbon of water along its path, as it is at a part `ph` of its loop; `mid` is that of the picture's middle
typedef struct { float often, times, much, from, round; } Wave;
static float wave_at(const Wave *w, float x, float ph) { return TAU_F * (w->often * x - w->times * ph); }
static void ribbon(Wet *s, const FxNow *n, float ph, float mid, V3s at) {
    enum { WAVES = 4, AROUND = 28 };
    const FxAsk *a = n->ask;
    Curve way;
    fx_curve(at.p, at.n, a->bend * 0.25f, &way);
    float r = a->size / 2.f, long_ = way.along;
#define U0(k) luck(a->seed ^ 0x7277, 0, k)
    // Waves that run along it a whole number of times in a loop: slow and long, quick and short.
    static const float some[WAVES][2] = {{26.f, 0.30f}, {13.f, 0.20f}, {7.3f, 0.11f}, {4.1f, 0.05f}};
    Wave waves[WAVES];
    for (uint32_t i = 0; i < WAVES; i++) {
        float per = some[i][0];
        waves[i] = (Wave){mostf(long_ / (r * per), 0.5f), withinf(roundf(0.55f * a->speed * a->round * per / 9.f / (r * per) * 0.9f * mostf(r, 0.02f) / 0.03f), 1.f, 60.f), some[i][1] * a->wild, TAU_F * U0(i), (U0(9 + i) - 0.5f) * 2.f};
    }
    size_t many = whole_of(long_ / (r * 0.22f));
    many = many < 60 ? 60 : many > 700 ? 700 : many;
    float twist = a->twist * long_ / (r * 34.f), u21 = U0(21), u22 = U0(22), u30 = U0(30);
#undef U0
    V3s body = {0};
    for (size_t i = 0; i <= many; i++) {
        float x = (float)i / (float)many;
        // Drawn out to a point at both ends, longer behind.
        float full = powf(ends(x, leastf(r * 9.f / long_, 0.45f), leastf(r * 5.f / long_, 0.3f)), 0.7f), sum = -0.f;
        for (int k = 0; k < WAVES; k++) sum += waves[k].much * sinf(wave_at(&waves[k], x, ph) + waves[k].from);
        float swell = 1.f + sum;
        // It sways about its path, less where it is held.
#define OFF(k, u) (sinf(TAU_F * (long_ / (r * 31.f) * x - (k) * ph) + TAU_F * (u)) * r * 0.55f * a->wild * full)
        float ox = OFF(1.f, u21), oy = OFF(2.f, u22), k = r * mostf(full * swell, 0.012f);
#undef OFF
        Turn turn = turn_of(TAU_F * (twist * x - ph) + u30 * TAU_F);
        for (int j = 0; j < AROUND; j++) {
            float th = TAU_F * (float)j / (float)AROUND, more = -0.f;
            Turn b = turn_of(th);
            for (int e = 1; e < WAVES; e++) {
                const Wave *w = &waves[e];
                more += 0.55f * w->much * sinf(wave_at(w, x, ph) + w->from * 1.7f + th * signum(w->round) * (1.f + floorf(fabsf(w->round) * 2.f)));
            }
            float skin = 1.f + more;
            // Flat as a ribbon is, and turning.
            float px = b.c * 1.25f * skin, py = b.s * 0.72f * skin;
            PUSH(s->mem, body, fx_curve_beside(&way, x, ox + (px * turn.c - py * turn.s) * k, oy + (px * turn.s + py * turn.c) * k));
        }
    }
    tube(s, body, AROUND);
    // Drops that go with it, thrown off and falling behind.
    for (uint32_t i = 0, all = to_u32(leastf(long_ / (r * 5.f) * 2.2f * a->sparks, 400.f)); i < all; i++) {
#define U(k) luck(a->seed ^ 0x6472, i, k)
        float often = 1.f + floorf(U(1) * 3.f), gone = part_of(mid * often + U(2));
        if (gone * (1.f - gone) < 0.01f) continue;
        gone = withinf(gone + (ph - mid) * often, 0.f, 1.f);
        float life = mostf(4.f * gone * (1.f - gone), 0.01f), x = withinf(0.04f + 0.9f * U(3) + 0.16f * (gone - 0.5f), 0.f, 1.f), off = r * (0.7f + (1.1f + 2.6f * U(5) * U(5)) * sqrtf(gone));
        Turn b = turn_of(TAU_F * (U(4) + 0.3f * gone));
        V3 p = fx_curve_beside(&way, x, b.c * off, b.s * off), ways[3];
        p.c[2] -= r * 1.6f * gone * gone;
        float big = r * (0.05f + 0.22f * p3(U(6))) * sqrtf(life);
        fx_curve_at(&way, x, ways);
        drop(s, p, big, mul(ways[0], 1.5f), pixel_at(n, p) * 7.f < big);
#undef U
    }
}

bool fx_water_solid(Mem *mem, const FxNow *n, const float *offs, size_t many, FxSolid *out) {
    const FxAsk *a = n->ask;
    *out = (FxSolid){0};
    if (!many) give_up("water at no moment");
    bool is = false;
    for (size_t i = 0; i < many; i++) {
        Mem own;
        mem_open(&own);
        Wet w = {.mem = &own};
        if (a->kind == FX_SPLASH) {
            // The clock begins where a still shows it best.
            float mid = fmodf(fx_phase(n) * a->round + prime(a->size), a->round) * mostf(a->speed, 1e-3f);
            splash(&w, n, mid + offs[i] * mostf(a->speed, 1e-3f), mid);
        } else {
            size_t k = many < 2 ? n->moments / 2 : i * (n->moments - 1) / (many - 1);
            if (k >= n->moments) out_of_list(__FILE__, __LINE__, k, n->moments);
            ribbon(&w, n, fx_phase(n) + offs[i] / a->round, fx_phase(n), n->here[k].at);
        }
        if (!i) is = w.tris.n > 0;
        if (is) PUSH(mem, out->meshes, mesh_of(mem, &w));
        mem_close(&own);
        if (!is) return false;
    }
    // What it is made of: clear, and as deep a colour as is asked for, a hand's breadth of it.
    float thick = a->kind == FX_SPLASH ? a->size * 0.12f : a->size * 1.6f;
    out->rough = 0.01f;
    out->glass = 1.f;
    out->ior = 1.33f;
    for (int k = 0; k < 3; k++) out->absorb.c[k] = -logf(withinf(a->ramp[1].c[k], 0.004f, 0.995f)) / thick;
    return true;
}

// ---- for a game
/// What a picture of its film holds, in its size: how wide it is, how high, and how much of that is under its foot; and from how far above
/// it is seen, in radians.
static const float card[3] = {1.8f, 1.8f, 0.45f};
#define ABOVE 0.24f
/// Of each pixel: the nearest that looks this way, the farthest that does, and how much is between front and back.
typedef struct { V3 near; float n; V3 far; float f, much; } Looks;
LIST(Looks, Seens);
typedef struct { const FxAsk *a; uint8_t *to; } Sheet;
static float turn_in(const float a[2], const float b[2], const float c[2]) { return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]); }
static void film_one(const Sheet *w, size_t i) {
    enum { FINE = 2, SIDE = FX_WATER_SIDE, ONE = FX_WATER_WIDE, BIG = ONE * FINE };
    const FxAsk *a = w->a;
    Mem own;
    mem_open(&own);
    Goes g = goes_of(a->size);
    Turn from = turn_of(ABOVE);
    float when = ((float)i + 0.5f) / (float)(SIDE * SIDE) * fx_water_lasts(a->size), k = (float)BIG / card[0];
    Wet s = {.mem = &own};
    crown(&s, NOUGHT, a->size, when, when, &g, a->seed);
    jet(&s, NOUGHT, a->size, when, when, &g, a->seed);
    // To the right, up, and toward the eye, in its size.
    V3s face = {0};
    SIZED(&own, face, s.at.n);
    for (size_t j = 0; j < s.at.n; j++) { V3 p = s.at.p[j]; s.at.p[j] = mul(v3(p.c[0], p.c[2] * from.c + p.c[1] * from.s, p.c[2] * from.s - p.c[1] * from.c), 1.f / a->size); }
    for (size_t t = 0; t < s.tris.n; t++) {
        const uint32_t *v = s.tris.p[t].v;
        V3 p = AT(s.at, v[0]), n = cross(sub(AT(s.at, v[1]), p), sub(AT(s.at, v[2]), p));
        for (int j = 0; j < 3; j++) AT(face, v[j]) = add(AT(face, v[j]), n);
    }
    Seens fine = {0};
    SIZED(&own, fine, (size_t)BIG * BIG);
    FILL(fine, ((Looks){.n = -FLT_MAX, .f = FLT_MAX}));
    for (size_t t = 0; t < s.tris.n; t++) {
        const uint32_t *v = s.tris.p[t].v;
        float p[3][2];
        V3 ways[3];
        for (int j = 0; j < 3; j++) { V3 q = AT(s.at, v[j]); p[j][0] = (q.c[0] + card[0] / 2.f) * k; p[j][1] = (card[1] - card[2] - q.c[1]) * k; ways[j] = unit(AT(face, v[j])); }
        float all = turn_in(p[0], p[1], p[2]);
        if (fabsf(all) < 1e-9f) continue;
        size_t lo[2], hi[2];
        for (int j = 0; j < 2; j++) {
            lo[j] = whole_of(mostf(leastf(leastf(p[0][j], p[1][j]), p[2][j]), 0.f));
            hi[j] = whole_of(mostf(ceilf(mostf(mostf(p[0][j], p[1][j]), p[2][j])), 0.f));
            if (hi[j] > BIG) hi[j] = BIG;
        }
        for (size_t y = lo[1]; y < hi[1]; y++) for (size_t x = lo[0]; x < hi[0]; x++) {
            float c[2] = {(float)x + 0.5f, (float)y + 0.5f}, b[3] = {turn_in(p[1], p[2], c) / all, turn_in(p[2], p[0], c) / all, turn_in(p[0], p[1], c) / all};
            if (b[0] < 0.f || b[1] < 0.f || b[2] < 0.f) continue;
            float deep = b[0] * AT(s.at, v[0]).c[2] + b[1] * AT(s.at, v[1]).c[2] + b[2] * AT(s.at, v[2]).c[2];
            Looks *f = &AT(fine, y * BIG + x);
            // Down the picture is down: what turns the other way round looks this way.
            if (!(all < 0.f)) { f->much -= deep; continue; }
            V3 way;
            for (int j = 0; j < 3; j++) way.c[j] = b[0] * ways[0].c[j] + b[1] * ways[1].c[j] + b[2] * ways[2].c[j];
            if (deep > f->n) { f->near = way; f->n = deep; }
            if (deep < f->f) { f->far = way; f->f = deep; }
            f->much += deep;
        }
    }
    for (size_t j = 0; j < ONE * ONE; j++) {
        float sum[4] = {0};
        for (size_t e = 0; e < FINE * FINE; e++) {
            const Looks *f = &AT(fine, (j / ONE * FINE + e / FINE) * BIG + j % ONE * FINE + e % FINE);
            if (f->n == -FLT_MAX) continue;
            // The far wall is seen through the near one.
            V3 v = add(f->near, mul(f->far, f->f < f->n - 0.05f ? 0.5f : 0.f));
            float l = mostf(len(v), 1e-6f);
            sum[0] += v.c[0] / l;
            sum[1] += v.c[1] / l;
            sum[2] += leastf(mostf(f->much, 0.f) * 14.f, 1.f);
            sum[3] += 1.f;
        }
        float n = mostf(sum[3], 1.f), is[4] = {0.5f + sum[0] / n * 0.5f, 0.5f + sum[1] / n * 0.5f, sum[2] / n, sum[3] / (float)(FINE * FINE)};
        uint8_t *to = w->to + ((i / SIDE * ONE + j / ONE) * SIDE * ONE + i % SIDE * ONE + j % ONE) * 4;
        for (int e = 0; e < 4; e++) to[e] = (uint8_t)(withinf(is[e], 0.f, 1.f) * 255.f + 0.5f);
    }
    mem_close(&own);
}
static void film_some(void *of, size_t from, size_t to) { for (size_t i = from; i < to; i++) film_one(of, i); }
Bytes fx_water_film(Mem *mem, const FxAsk *a, unsigned threads) {
    size_t side = (size_t)FX_WATER_SIDE * FX_WATER_WIDE;
    Bytes out = {0};
    SIZED(mem, out, side * side * 4);
    share(FX_WATER_SIDE * FX_WATER_SIDE, 1, threads, film_some, &(Sheet){a, out.p});
    return out;
}
/// What a game needs to know to have a splash go alike: seconds, metres a second.
void fx_put_water(JsonOut *o, const FxAsk *a) {
    Goes g = goes_of(a->size);
    float k = mostf(a->speed, 1e-3f), all = fx_water_lasts(a->size) / k;
    fx_put_rounded(o, "lasts_s", all);
    fx_put_rounded(o, "up_ms", g.up * k);
    fx_put_rounded(o, "out_ms", g.out * k);
    fx_put_all_rounded(o, "card", card, 3);
    json_key(o, "film");
    json_open(o, '[');
    json_whole(o, FX_WATER_SIDE);
    json_real(o, round((double)all * 1e4) / 1e4);
    json_close(o, ']');
    json_key(o, "rings");
    json_whole(o, a->rings);
}
void fx_water_told(JsonOut *o, const FxAsk *a) { json_open(o, '{'); fx_put_water(o, a); json_close(o, '}'); }
