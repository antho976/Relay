// See sky.h. Heights of the air are in kilometres, of clouds in metres.
#include <stdio.h>
#include "render/sky.h"
#include "render/in.h"
#include "tex/noise.h"

#define EACH(c) for (int c = 0; c < 3; c++)
static inline float sign(float x) { return x == x ? copysignf(1.f, x) : x; }
static inline float two(float x) { return x * x; }
static inline float luck_of(uint32_t x) { return noise_unit(sample_hash(x)); }
/// The place before `x` in a table of `n`, one left after it.
static inline size_t before(float x, size_t n) { size_t i = place((double)x); return i < n - 2 ? i : n - 2; }
/// Between four of a table `wide` across.
static inline V3 between(const V3s *of, size_t wide, float x, float y, size_t high) {
    size_t i = before(x, wide), j = before(y, high);
    float u = x - (float)i, v = y - (float)j;
    const V3 *a = SPAN(*of, j * wide + i, wide + 2), *b = a + wide;
    V3 o;
    EACH(c) o.c[c] = (a[0].c[c] * (1.f - u) + a[1].c[c] * u) * (1.f - v) + (b[0].c[c] * (1.f - u) + b[1].c[c] * u) * v;
    return o;
}

// ------------------------------------------------------------------ kinds
bool sky_kind(const char *s, SkyKind *o) {
    SkyKind k = {.sun = {35.f, 38.f}, .wide = 1400.f, .tall = .7f, .high = 3000.f, .thick = 500.f, .veil = .2f, .dust = 1.f, .air = "clear"};
    #define SUN(a, b) k.sun[0] = a, k.sun[1] = b
    if (!strcmp(s, "fair")) { k.heaps = .45f; k.wide = 1300.f; k.tall = .42f; k.veil = .24f; }
    else if (!strcmp(s, "cumulus")) { SUN(58.f, 34.f); k.heaps = .75f; k.wide = 3300.f; k.tall = .60f; k.veil = .3f; k.air = "soft"; }
    else if (!strcmp(s, "towering")) { SUN(62.f, 26.f); k.heaps = .75f; k.wide = 4600.f; k.tall = .95f; k.veil = .35f; k.air = "soft"; }
    else if (!strcmp(s, "dawn")) { SUN(-38.f, 5.f); k.heaps = .62f; k.wide = 3400.f; k.tall = .40f; k.layer = .26f; k.high = 4200.f; k.thick = 420.f; k.veil = .25f; k.dust = 1.6f; k.air = "sea"; }
    else if (!strcmp(s, "dusk")) { SUN(12.f, 3.5f); k.layer = .62f; k.high = 3600.f; k.thick = 620.f; k.veil = .5f; k.dust = 2.4f; k.air = "valley"; }
    else if (!strcmp(s, "torn")) { SUN(30.f, 22.f); k.layer = .62f; k.high = 2400.f; k.thick = 700.f; k.veil = .3f; k.dust = 1.3f; k.air = "soft"; }
    else if (!strcmp(s, "overcast")) { SUN(30.f, 40.f); k.layer = .97f; k.high = 1500.f; k.thick = 900.f; k.veil = 0.f; k.dust = 1.6f; k.air = "misty"; }
    else if (!strcmp(s, "storm")) { SUN(60.f, 24.f); k.layer = .86f; k.high = 1700.f; k.thick = 1300.f; k.veil = 0.f; k.dust = 1.6f; k.air = "misty"; }
    else if (!strcmp(s, "night")) { SUN(35.f, 40.f); k.layer = .34f; k.high = 5200.f; k.thick = 190.f; k.veil = .3f; }
    else if (!strcmp(s, "clear")) k.veil = .06f;
    else return false;
    #undef SUN
    *o = k;
    return true;
}
bool sky_air(const char *s, AirAsk *o) {
    AirAsk k = {.far = 9000.f, .thick = 120.f, .uneven = .6f, .rays = .7f};
    if (!strcmp(s, "soft")) k.far = 3200.f;
    else if (!strcmp(s, "misty")) { k.far = 700.f; k.mist = 60.f; k.thick = 420.f; }
    // What is a kilometre off keeps its light and its shade; the mist lies in banks, and leaves ground between them.
    else if (!strcmp(s, "valley")) { k.far = 2600.f; k.mist = 28.f; k.thick = 230.f; k.uneven = 1.f; k.billows = (MaybeF){true, 210.f}; }
    else if (!strcmp(s, "sea")) { k.far = 3600.f; k.mist = 30.f; k.thick = 14.f; k.flat = 1.f; k.uneven = .5f; }
    else if (strcmp(s, "clear")) return false;
    *o = k;
    return true;
}
V3 sky_way(const SkyAsk *a) {
    float t = to_radians(a->sun[0] + a->ahead), u = to_radians(a->sun[1]), z = sinf(u), h = cosf(u);
    return v3(sinf(t) * h, cosf(t) * h, z);
}

// ------------------------------------------------------------------ the air (kilometres)
#define GROUND 6360.f
#define TOP 6460.f
/// What a kilometre of clean air at the ground throws about, red to blue; what ozone takes; and dust.
static const float CLEAN[3] = {5.802e-3f, 13.558e-3f, 33.1e-3f}, OZONE[3] = {.65e-3f, 1.881e-3f, .085e-3f};
#define DUST 3.996e-3f
enum { LH = 32, LM = 128, MH = 16 };

/// How far to a ball round the earth's middle from inside it, by the height and the way's cosine to up.
static float out_of(float r, float mu, float ball) { return -r * mu + sqrtf(mostf(r * r * (mu * mu - 1.f) + ball * ball, 0.f)); }
/// Whether a way meets the ground, and how far on.
static bool down(float r, float mu, float *far) {
    float h = r * r * (mu * mu - 1.f) + GROUND * GROUND;
    if (!(mu < 0.f && h >= 0.f)) return false;
    *far = mostf(-r * mu - sqrtf(h), 0.f);
    return true;
}
typedef struct { float clean, dust, ozone; } Thick;
static Thick thick_at(float h) { return (Thick){expf(-h / 8.f), expf(-h / 1.2f), mostf(1.f - fabsf(h - 25.f) / 15.f, 0.f)}; }
static V3 stops(const Skyward *s, Thick t) { V3 o; EACH(c) o.c[c] = CLEAN[c] * t.clean + DUST * 1.11f * s->dust * t.dust + OZONE[c] * t.ozone; return o; }
/// How much of the sun gets to a height.
static V3 through(const Skyward *s, float h, float mu) {
    float y = leastf(sqrtf(mostf(h, 0.f) / (TOP - GROUND)), 1.f) * (float)(LH - 1), x = (sqrtf(fabsf(mu)) * sign(mu) * .5f + .5f) * (float)(LM - 1);
    return between(&s->lets, LM, x, y, LH);
}
static V3 over(const Skyward *s, float h, float mus) {
    float y = withinf(h / 40.f, 0.f, 1.f) * (float)(MH - 1), x = withinf(mus * .5f + .5f, 0.f, 1.f) * (float)(MH - 1);
    return between(&s->many, MH, x, y, MH);
}
/// How much goes on ahead at a cosine (Henyey and Greenstein).
static inline float forward(float g, float cos) { float d = mostf(1.f + g * g - 2.f * g * cos, 1e-4f); return (1.f - g * g) / (4.f * PI_F * d * sqrtf(d)); }
/// The light that comes along a way, for a sun of 1. `even`: thrown all ways alike, with how much of an even light all round would be
/// thrown on in `*rest_`; else as it is, and there what is left of what is behind.
static V3 once(const Skyward *s, float r, V3 d, V3 sun, bool even, V3 *rest_) {
    float mu = d.c[2], far = 0.f, cos = dot(d, sun);
    bool hit = down(r, mu, &far);
    if (!hit) far = out_of(r, mu, TOP);
    int n = even ? 20 : 40;
    float pr = even ? 1.f / (4.f * PI_F) : 3.f / (16.f * PI_F) * (1.f + cos * cos), pm = even ? 1.f / (4.f * PI_F) : forward(.78f, cos);
    V3 l = v3(0.f, 0.f, 0.f), left = v3(1.f, 1.f, 1.f), f = l;
    for (int k = 0; k < n; k++) {
        float a = two((float)k / (float)n) * far, b = two((float)(k + 1) / (float)n) * far, t = a + (b - a) * .4f;
        V3 q = v3(d.c[0] * t, d.c[1] * t, r + d.c[2] * t);
        float rr = len(q), h = mostf(rr - GROUND, 0.f);
        Thick th = thick_at(h);
        V3 e = stops(s, th);
        float mus = dot(q, sun) / rr;
        // The earth's own shadow has a soft edge.
        V3 lit = through(s, h, mus), many = even || !s->many.n ? v3(0.f, 0.f, 0.f) : over(s, h, mus);
        EACH(c) {
            float sr = CLEAN[c] * th.clean, sm = DUST * s->dust * th.dust, go = expf(-e.c[c] * (b - a)), some = (1.f - go) / mostf(e.c[c], 1e-9f) * left.c[c];
            l.c[c] += some * ((sr * pr + sm * pm) * lit.c[c] + (sr + sm) * many.c[c]);
            f.c[c] += some * (sr + sm);
            left.c[c] *= go;
        }
    }
    if (hit) { V3 g = through(s, 0.f, sun.c[2]); EACH(c) l.c[c] = l.c[c] + left.c[c] * g.c[c] * mostf(sun.c[2], 0.f) * .2f / PI_F; }
    *rest_ = even ? f : left;
    return l;
}
static void lets(void *of, size_t from, size_t to) {
    Skyward *s = of;
    for (size_t i = from; i < to; i++) {
        // Most of the table is for ways near the horizon.
        float x = (float)(i % LM) / (float)(LM - 1) * 2.f - 1.f, r = GROUND + two((float)(i / LM) / (float)(LH - 1)) * (TOP - GROUND), mu = x * x * sign(x), far;
        if (down(r, mu, &far)) { AT(s->lets, i) = v3(0.f, 0.f, 0.f); continue; }
        far = out_of(r, mu, TOP);
        V3 sum = v3(0.f, 0.f, 0.f);
        for (int k = 0; k < 48; k++) {
            // Closer together near where it starts, which is the thickest of it.
            float a = two((float)k / 48.f) * far, b = two((float)(k + 1) / 48.f) * far, t = (a + b) / 2.f;
            V3 e = stops(s, thick_at(mostf(sqrtf(r * r + t * t + 2.f * r * t * mu) - GROUND, 0.f)));
            EACH(c) sum.c[c] = sum.c[c] + e.c[c] * (b - a);
        }
        EACH(c) sum.c[c] = expf(-sum.c[c]);
        AT(s->lets, i) = sum;
    }
}
typedef struct { const Skyward *s; V3s *to; } Manies;
static void manies(void *of, size_t from, size_t to) {
    Manies *g = of;
    for (size_t i = from; i < to; i++) {
        float r = GROUND + .01f + (float)(i / MH) / (float)(MH - 1) * 40.f, mus = (float)(i % MH) / (float)(MH - 1) * 2.f - 1.f;
        V3 sun = v3(sqrtf(mostf(1.f - mus * mus, 0.f)), 0.f, mus), l = v3(0.f, 0.f, 0.f), f = l;
        for (int k = 0; k < 64; k++) {
            float z = 1.f - ((float)k + .5f) / 64.f * 2.f, a = (float)k * 2.399963f, h = sqrtf(1.f - z * z);
            V3 b;
            l = add(l, once(g->s, r, v3(h * cosf(a), h * sinf(a), z), sun, true, &b));
            f = add(f, b);
        }
        V3 o;
        EACH(c) o.c[c] = l.c[c] / 64.f / (1.f - leastf(f.c[c] / 64.f, .95f));
        AT(*g->to, i) = o;
    }
}
static Skyward skyward(Mem *m, float dust, unsigned threads) {
    Skyward s = {.dust = dust};
    V3s many = {0};
    SIZED(m, s.lets, LH * LM);
    share(LH * LM, 64, threads, lets, &s);
    SIZED(m, many, MH * MH);
    share(MH * MH, 4, threads, manies, &(Manies){&s, &many});
    s.many = many;
    return s;
}

// ------------------------------------------------------------------ clouds (metres)
enum { GN = SKY_GRAIN, CELLS = 8 };
static void grains(void *of, size_t from, size_t to) {
    V2s *v = of;
    for (size_t i = from; i < to; i++) {
        V3 p = v3((float)(i % GN) / (float)GN, (float)(i / GN % GN) / (float)GN, (float)(i / (GN * GN)) / (float)GN), q;
        float s = 0.f, by = 1.f, all = 0.f, near = 9.f;
        for (int o = 0; o < 3; o++) {
            int32_t n = 6 << o;
            s += noise_smooth(mul(p, (float)n), 0x5eedu + (uint32_t)o, (Wrap){{n, n, n}}) * by;
            all += by;
            by *= .5f;
        }
        q = mul(p, (float)CELLS);
        for (int z = -1; z <= 1; z++) for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) {
            int32_t at[3] = {(int32_t)q.c[0] + x, (int32_t)q.c[1] + y, (int32_t)q.c[2] + z};
            uint32_t h = noise_hash(rest(at[0], CELLS), rest(at[1], CELLS), rest(at[2], CELLS), 0x77);
            float d = 0.f;
            EACH(k) d += two((float)at[k] + ((float)(h >> 10 * k & 1023) / 1023.f * .86f + .07f) - q.c[k]);
            near = leastf(near, d);
        }
        AT(*v, i) = (V2){{withinf(s / all * .75f + .5f, 0.f, 1.f), leastf(sqrtf(near), 1.f)}};
    }
}
void sky_grain(Mem *m, unsigned threads, SkyGrain *o) { o->v = (V2s){0}; SIZED(m, o->v, GN * GN * GN); share(o->v.n, 1024, threads, grains, &o->v); }

static inline V2 mix(V2 a, V2 b, float t) { return (V2){{a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t}}; }
/// At a place given in blocks.
static inline V2 grain(const SkyGrain *g, float x, float y, float z) {
    float p[3] = {x, y, z}, f[3];
    size_t i[3], j[3];
    EACH(k) {
        float q = (p[k] - floorf(p[k])) * (float)GN;
        int32_t a = q >= (float)GN ? GN - 1 : q > 0.f ? (int32_t)q : 0;
        f[k] = q - (float)a; i[k] = (size_t)a; j[k] = a + 1 == GN ? 0 : (size_t)a + 1;
    }
    const V2 *v = SPAN(g->v, 0, GN * GN * GN);
    #define ROW(y, z) ({ const V2 *r_ = v + GN * ((y) + GN * (z)); mix(r_[i[0]], r_[j[0]], f[0]); })
    return mix(mix(ROW(i[1], i[2]), ROW(j[1], i[2]), f[1]), mix(ROW(i[1], j[2]), ROW(j[1], j[2]), f[1]), f[2]);
    #undef ROW
}

LIST(float, Lucks);
typedef struct { uint32_t seed, n; } Own;
static float luck(Own *o) { o->n++; return luck_of(o->seed ^ o->n * 0x9e3779b9u); }
typedef struct { float c[4]; } Ball;
LIST(Ball, BallList);
static Heap grown(Mem *m, BallList *balls, const float at[2], float wide, float tall, float foot_, uint32_t seed) {
    Own o = {seed, 0};
    balls->n = 0;
    float along_ = luck(&o) * TAU_F, sn = sinf(along_), cs = cosf(along_);
    // A wide low heap on one foot, and out of it some towers, the highest near the middle.
    for (int i = 0; i < 14; i++) {
        float a = (float)i * 2.399963f + luck(&o), r = sqrtf(((float)i + .5f) / 14.f), x = cosf(a) * r * wide * .62f, y = sinf(a) * r * wide * .40f;
        float k = wide * (.21f - .09f * r) * (.8f + .4f * luck(&o));
        PUSH(m, *balls, ((Ball){{x * cs - y * sn, x * sn + y * cs, k * .45f, k}}));
    }
    int towers = 3 + (int)(luck(&o) * 4.f);
    for (int t = 0; t < towers; t++) {
        float along = t == 0 ? luck(&o) * .3f - .15f : ((float)t / (float)towers - .5f) * 1.35f + luck(&o) * .25f, side = (luck(&o) - .5f) * .4f;
        float mid[2] = {(along * cs - side * sn) * wide * .6f, (along * sn + side * cs) * wide * .6f};
        float h = tall * wide * (t == 0 ? 1.f : (.25f + .55f * luck(&o) * mostf(1.f - fabsf(along), .2f))), foot = wide * (t == 0 ? .27f : .16f + .10f * luck(&o));
        float z = foot * .35f, lx = 0.f, ly = 0.f;
        while (z < h) {
            // Each ball smaller than the one it sits on, the last still a good part of the first.
            float r = foot * (1.f - .62f * powf(z / h, 1.4f)) * (.88f + .24f * luck(&o));
            PUSH(m, *balls, ((Ball){{mid[0] + lx, mid[1] + ly, z, r}}));
            // Buds on its sides.
            for (int b = 0; b < 4; b++) {
                float a = luck(&o) * TAU_F, up = luck(&o) * 1.3f - .35f, k = r * (.30f + .34f * luck(&o)), f = sqrtf(mostf(1.f - up * up, .1f));
                PUSH(m, *balls, ((Ball){{mid[0] + lx + cosf(a) * f * r * .9f, mid[1] + ly + sinf(a) * f * r * .9f, z + up * r * .9f, k}}));
            }
            z += r * (.55f + .3f * luck(&o));
            lx += (luck(&o) - .5f) * r * .8f;
            ly += (luck(&o) - .5f) * r * .8f;
        }
    }
    size_t n = 0;
    for (size_t i = 0; i < balls->n; i++) if (AT(*balls, i).c[3] > wide * .02f) { Ball b = AT(*balls, i); AT(*balls, n) = b; n++; }
    balls->n = n;
    float top = 0.f, reach = 0.f;
    for (size_t i = 0; i < n; i++) { const float *b = AT(*balls, i).c; top = mostf(top, b[2] + b[3]); }
    for (size_t i = 0; i < n; i++) { const float *b = AT(*balls, i).c; reach = mostf(reach, sqrtf(b[0] * b[0] + b[1] * b[1] + two(b[2] - top / 2.f)) + b[3]); }
    while (balls->n % 8) PUSH(m, *balls, ((Ball){{0.f, 0.f, -1e7f, 0.f}}));
    Heap u = {.mid = v3(at[0], at[1], foot_ + top / 2.f), .reach = reach * 1.06f, .foot = foot_, .top = foot_ + top, .grain = wide};
    EACH(c) u.seed.c[c] = luck(&o) * 7.f;
    SIZED(m, u.balls, balls->n / 8);
    for (size_t i = 0; i < balls->n; i++) {
        const float *b = AT(*balls, i).c;
        Balls *e = &AT(u.balls, i / 8);
        e->x[i % 8] = b[0] + at[0]; e->y[i % 8] = b[1] + at[1]; e->z[i % 8] = b[2] + foot_; e->r[i % 8] = b[3] + 0.f;
    }
    return u;
}
/// How far it is to its balls (below 0 within one).
static float far_from(const Heap *h, V3 p) {
    float best[8];
    for (int i = 0; i < 8; i++) best[i] = FLT_MAX;
    const Balls *e = h->balls.p;
    for (size_t k = 0; k < h->balls.n; k++, e++) for (int i = 0; i < 8; i++) {
        float a = e->x[i] - p.c[0], b = e->y[i] - p.c[1], c = e->z[i] - p.c[2], d = sqrtf(a * a + b * b + c * c) - e->r[i];
        best[i] = d < best[i] ? d : best[i];
    }
    float all = FLT_MAX;
    for (int i = 0; i < 8; i++) all = leastf(all, best[i]);
    return all;
}
/// How deep in it a place is, metres, its skin broken up as finely as `least_` metres.
static float deep_in(const Heap *h, const SkyGrain *g, V3 p, float least_) {
    float d = far_from(h, p), most_ = h->grain * .11f;
    if (d > most_) return -(d - most_ * .8f);
    V3 q;
    EACH(k) q.c[k] = p.c[k] / h->grain + h->seed.c[k];
    // Drawn about a little, then bump on bump, each lot rounder outside than in.
    V2 w = grain(g, q.c[0] * .21f, q.c[1] * .21f, q.c[2] * .21f);
    q = v3(q.c[0] + w.c[0] * .10f, q.c[1] + w.c[1] * .08f, q.c[2] + w.c[0] * .07f);
    float s = 0.f, k = 3.1f, by = .125f;
    while (h->grain / k > least_ && by > .003f) {
        V2 n = grain(g, q.c[0] * k / (float)CELLS, q.c[1] * k / (float)CELLS, q.c[2] * k / (float)CELLS);
        // Round outside, creased where two meet.
        float b = 1.f - n.c[1] * n.c[1] * 1.15f;
        s += (b - .62f + (n.c[0] - .5f) * .4f) * by;
        k *= 2.13f;
        by *= .56f;
    }
    float up = (p.c[2] - h->foot) / (h->top - h->foot);
    // Its foot is level and frayed.
    float foot = (p.c[2] - h->foot) + (w.c[0] - .5f) * h->grain * .05f + s * h->grain * .25f;
    return leastf(-d + s * h->grain * (.55f + .6f * withinf(up, 0.f, 1.f)), foot);
}
/// How much of a layer is there, 0 to 1.
static float shred(const Shreds *l, const SkyGrain *g, V3 p, float least_) {
    float along = p.c[0] * l->wind[0] + p.c[1] * l->wind[1], side = p.c[1] * l->wind[0] - p.c[0] * l->wind[1];
    V3 q = v3(along / l->wide * .42f + l->seed.c[0], side / l->wide + l->seed.c[1], l->seed.c[2]);
    V2 w = grain(g, q.c[0] * .13f, q.c[1] * .13f, .3f + l->seed.c[2]);
    q = v3(q.c[0] + (w.c[0] - .5f) * 1.6f, q.c[1] + (w.c[1] - .5f) * 1.1f, q.c[2]);
    // Large shapes, and shreds in them.
    float a = grain(g, q.c[0] / 6.f, q.c[1] / 6.f, q.c[2]).c[0], b = grain(g, q.c[0] / 2.1f, q.c[1] / 2.1f, q.c[2] + .4f).c[0];
    float there = (a * .66f + b * .34f - .5f) * 2.1f + (l->much * 2.f - 1.f) * .78f;
    if (there <= 0.f) return 0.f;
    float z = (p.c[2] - l->high) / l->thick;
    // Flat under, heaped on top.
    float high = leastf(there, 1.f) * (.35f + .65f * w.c[1]);
    if (z < 0.f) z *= 3.4f;
    float d = high - fabsf(z);
    if (d <= -.35f) return 0.f;
    // Where there is little of it bumps only wear it away, or scraps with an edge would hang in the open sky; and the finer they are the
    // longer the wind has drawn them.
    float some = leastf(there * 1.7f, 1.f), k = 1.1f, by = .40f, long_ = 1.f;
    while (l->wide / k > least_ && by > .03f) {
        V2 n = grain(g, q.c[0] * k * long_ / 3.f, q.c[1] * k / 3.f, p.c[2] / l->wide * k / 3.f + l->seed.c[1]);
        float more = (.52f - n.c[1]) * by + (n.c[0] - .5f) * by * .7f;
        d += more > 0.f ? more * some : more;
        k *= 2.2f;
        by *= .62f;
        long_ *= .72f;
    }
    // Thin at its edge, and only the thick of it hides what is behind.
    d = withinf(d, 0.f, 1.f);
    return d * (.35f + 1.4f * d) * (.12f + .88f * some * some);
}

// ------------------------------------------------------------------ the weather
enum { CW = 96, CH = 128 };
/// How high the eye is over the ground, in kilometres; what a metre of a heaped cloud stops, and of a layer.
#define EYE .15f
#define DENSE .045f
#define THIN .009f

/// What is left of a turn over whole ones, as `frest` finds it, with no call for one that is near.
static inline float turned(float x) { return x >= 0.f && x < TAU_F ? x : frest(x, TAU_F); }
V3 sky_open(const Weather *w, V3 d) {
    float turn = turned(atan2f(d.c[0], d.c[1]) - w->turn + PI_F) - PI_F, x = sqrtf(fabsf(turn) / PI_F) * (float)(CW - 1);
    float v = (sqrtf(fabsf(d.c[2])) * sign(d.c[2]) + .12f) / 1.12f, y = withinf(v, 0.f, 1.f) * (float)(CH - 1);
    return between(&w->clear, CW, x, y, CH);
}
static float flat_of(V3 d) { return mostf(hypotf(d.c[0], d.c[1]), 1e-6f); }
V3 sky_edge(const Weather *w, V3 d) { float h = flat_of(d); return sky_open(w, unit(v3(d.c[0] / h, d.c[1] / h, .035f))); }

typedef struct { const Weather *w; V3s *to; } Clears;
static void clears(void *of, size_t from, size_t to) {
    Clears *g = of;
    for (size_t i = from; i < to; i++) {
        float u = (float)(i % CW) / (float)(CW - 1), v = (float)(i / CW) / (float)(CH - 1), turn = u * u * PI_F + g->w->turn, x = v * 1.12f - .12f, z = fabsf(x) * x, h = sqrtf(mostf(1.f - z * z, 0.f));
        V3 left;
        AT(*g->to, i) = once(&g->w->air, GROUND + EYE, v3(sinf(turn) * h, cosf(turn) * h, z), g->w->way, false, &left);
    }
}
static V3 dim(V3 v) { static const float to[3] = {.78f, 1.f, 1.42f}; float l = lum(v); V3 o; EACH(c) o.c[c] = (v.c[c] + (l * to[c] - v.c[c]) * .6f) * .38f; return o; }
static V3 grey(V3 v, float low, float shut) { float l = lum(v), to[3] = {.96f - .20f * low, 1.f - .02f * low, 1.06f + .30f * low}; V3 o; EACH(c) o.c[c] = v.c[c] + (l * to[c] - v.c[c]) * shut; return o; }
static float much_of(const SkyAsk *a, float own) { return a->clouds <= .5f ? own * a->clouds * 2.f : own + (1.f - own) * (a->clouds - .5f) * 2.f; }

void sky_weather(Mem *m, const SkyAsk *a, const SkyGrain *g, unsigned threads, Weather *w) {
    SkyKind k;
    if (!sky_kind(a->kind, &k)) give_up("a sky of no kind");
    bool moon = !strcmp(a->kind, "night");
    *w = (Weather){.ask = *a, .grain = g, .way = sky_way(a), .moon = moon};
    w->air = skyward(m, k.dust * a->hazy, threads);
    w->turn = atan2f(w->way.c[0], w->way.c[1]);
    float wind = to_radians(a->wind), lucks[7];
    for (uint32_t i = 0; i < 7; i++) lucks[i] = luck_of(a->seed ^ 0xc10du ^ i * 0x9e3779b9u);
    if (k.heaps > 0.f && a->clouds > 0.f) {
        Mem own;
        mem_open(&own);
        BallList balls = {0};
        float wide = k.wide * a->size, step = wide * 1.7f, part = much_of(a, k.heaps), foot = a->high.is ? a->high.x : 900.f + .12f * wide;
        int32_t n = to_i32(52000.f / step);
        if (n > 22) n = 22;
        for (int32_t y = -n; y <= n; y++) for (int32_t x = -n; x <= n; x++) {
            uint32_t h = sample_hash(a->seed ^ sample_hash((uint32_t)(x + 999) ^ sample_hash((uint32_t)(y + 999))));
            #define L(k) luck_of(h ^ (k))
            float at[2] = {((float)x + .5f + (L(1) - .5f) * .9f) * step, ((float)y + .5f + (L(2) - .5f) * .9f) * step};
            // They come in groups, with open sky between.
            float group = grain(g, at[0] / 60000.f + lucks[1], at[1] / 60000.f + lucks[2], lucks[3]).c[0];
            if (L(3) > part * (.35f + 1.3f * withinf((group - .35f) / .3f, 0.f, 1.f)) || hypotf(at[0], at[1]) < step * 1.7f) continue;
            float size = .5f + .9f * L(4) * L(4) + .25f * L(5);
            Heap one = grown(m, &balls, at, wide * size, k.tall * (.65f + .6f * L(6)), foot * (.97f + .06f * L(7)), h);
            PUSH(m, w->heaps, one);
            #undef L
        }
        mem_close(&own);
    }
    // A night that is shut has rain over it: that hangs low and is lit from under by the lamps of a town, not a high sheet drawn out by
    // the wind.
    bool under = moon && a->clouds > .85f;
    if (under) { k.high = 750.f; k.thick = 700.f; k.layer = .97f; }
    w->layered = k.layer > 0.f && a->clouds > 0.f;
    if (w->layered) w->layer = (Shreds){a->high.is ? a->high.x : k.high, k.thick * sqrtf(a->size), much_of(a, k.layer), (under ? 2300.f : 1700.f) * a->size, {sinf(wind), cosf(wind)}, v3(lucks[4] * 9.f, lucks[5] * 9.f, lucks[6] * 9.f)};
    w->veil = k.veil * leastf(a->clouds * 2.f, 1.f);
    w->low = moon ? 0.f : 1.f - ease(2.f, 16.f, a->sun[1]);
    // As bright as an eye that is used to it finds it: a dusk is darker than noon, but not a thousand times.
    SIZED(m, w->clear, CW * CH);
    share(CW * CH, 64, threads, clears, &(Clears){w, &w->clear});
    V3 all = v3(0.f, 0.f, 0.f);
    float sum = 0.f;
    for (int i = 0; i < 256; i++) {
        float z = ((float)i + .5f) / 256.f, t = (float)i * 2.399963f, h = sqrtf(1.f - z * z);
        all = add(all, mul(sky_open(w, v3(h * cosf(t), h * sinf(t), z)), z));
        sum += z;
    }
    V3 sky = mul(all, PI_F / sum), sun = through(&w->air, EYE, w->way.c[2]);
    float whole_ = lum(add(sky, mul(sun, mostf(w->way.c[2], .02f)))), by = (8.2f / mostf(whole_, 1e-6f)) * powf(leastf(whole_ / .75f, 1.f), .95f);
    if (moon) by *= .055f;
    by *= a->power;
    w->by = v3(by * (1.f + .28f * a->warm), by * (1.f + .02f * a->warm), by * (1.f - .30f * a->warm));
    // A low sun is rather rose than yellow.
    w->by = v3(w->by.c[0] * (1.f + .08f * w->low), w->by.c[1] * (1.f - .06f * w->low), w->by.c[2] * (1.f + .05f * w->low));
    if (moon) w->by = v3(w->by.c[0] * .62f, w->by.c[1] * .86f, w->by.c[2] * 1.32f);
    // Under a sky that is shut, light has been thrown about in cloud until it has no colour of its own: grey by day, blue when the sun is low.
    float shut = ease(.80f, .95f, k.layer) * leastf(a->clouds * 2.f, 1.f) * .92f;
    w->sun = each_mul(sun, w->by);
    EACH(c) w->shade.c[c] = sky.c[c] / PI_F * w->by.c[c];
    // By the moon an eye hardly sees colour, and what the moon falls on is lighter than the sky.
    if (moon) w->shade = dim(w->shade);
    w->on_clouds = each_mul(through(&w->air, (w->layered ? w->layer.high : 2500.f) / 1000.f, w->way.c[2]), w->by);
    if (shut > 0.f) { w->sun = grey(w->sun, w->low, shut); w->shade = grey(w->shade, w->low, shut); w->on_clouds = grey(w->on_clouds, w->low, shut); }
    for (size_t i = 0; i < w->clear.n; i++) {
        V3 p = each_mul(AT(w->clear, i), w->by);
        if (moon) p = dim(p);
        AT(w->clear, i) = shut > 0.f ? grey(p, w->low, shut) : p;
    }
    if (under) { float l = lum(w->shade); w->under = v3(l * 2.3f, l * 1.35f, l * .70f); }
}

/// How cloud throws light on to an eye that sees the sun `cos` off. Thrown on and on it goes farther and more evenly (Wrenninge); so
/// little of it goes straight on that a thin edge before a low sun is bright, and no line drawn round the cloud.
typedef struct { float by[5]; } Throws;
static Throws throws(float cos) {
    Throws t;
    float g = 1.f;
    for (int i = 0; i < 5; i++) { t.by[i] = .72f * leastf(forward(.72f * g, cos), .19f) + .28f * forward(-.28f * g, cos); g *= .55f; }
    return t;
}
/// Light a place in a cloud sends to the eye: past `t` of cloud on the way to the sun, and as deep as `a` from the open sky.
static V3 sent(const Weather *w, const Throws *on, float t, float a, float up) {
    float s = 0.f, e = 1.f, l = 1.f;
    for (int i = 0; i < 5; i++) { s += l * expf(-t * e) * on->by[i]; e *= .38f; l *= .66f; }
    float shade = .25f + .75f * expf(-a * .30f), low = .55f + .45f * up;
    V3 o;
    EACH(c) o.c[c] = w->on_clouds.c[c] * s * 3.f + w->shade.c[c] * shade * low * .72f + w->under.c[c] * (1.f - up) * (1.f - up);
    return o;
}
/// How thick a cloud is so deep under its skin: frayed at first, and thinnest at its foot's rim.
static float skin(const Weather *w, float deep, const Heap *h, V3 p) {
    float k = leastf(deep / withinf(h->grain * .16f, 140.f, 420.f) * 1.5f, 1.f);
    if (k >= 1.f) return 1.f;
    V2 n = grain(w->grain, p.c[0] / 520.f + h->seed.c[0], p.c[1] / 520.f + h->seed.c[0], p.c[2] / 520.f + h->seed.c[0]);
    return withinf(k * (1.5f - n.c[1] * 1.1f) - (n.c[1] - .45f) * .5f * (1.f - k), 0.f, 1.f);
}
#define CURVE (.5f / (GROUND * 1000.f))
static inline V3 on_way(V3 d, float t) { float x = d.c[0] * t, y = d.c[1] * t; return v3(x, y, EYE * 1000.f + d.c[2] * t + (x * x + y * y) * CURVE); }
static float to_height(V3 d, float h) {
    float a = (1.f - d.c[2] * d.c[2]) * CURVE, b = d.c[2], c = EYE * 1000.f - h;
    return a > 1e-12f ? (-b + sqrtf(mostf(b * b - 4.f * a * c, 0.f))) / (2.f * a) : -c / mostf(b, 1e-4f);
}
/// `edge`: what far things fade to that way, found when it is first asked for.
typedef struct { const Weather *w; V3 d, light, edge; bool found; float left; } Mist;
static void mist(Mist *m, float t, V3 some, float go) {
    // What is far off is seen through the air before it.
    float clear = expf(-t * .000020f * (.5f + m->w->air.dust * .5f));
    if (!m->found) { m->edge = sky_edge(m->w, m->d); m->found = true; }
    EACH(c) m->light.c[c] += m->left * (1.f - go) * (some.c[c] * clear + m->edge.c[c] * (1.f - clear));
    m->left *= go;
}
static void in_heap(Mist *m, const Throws *on, const Heap *h, float t, float to, float fine, float u) {
    const Weather *w = m->w;
    bool first = true;
    for (int steps = 0; t < to && m->left > .01f && steps < 160; steps++) {
        V3 p = on_way(m->d, t);
        float least_ = mostf(t * fine * 1.5f, 18.f), deep = deep_in(h, w->grain, p, least_);
        if (deep <= 0.f) { t += mostf(-deep * .8f, least_ * .8f); first = true; continue; }
        float step = mostf(12.f + deep * .35f, least_ * .5f);
        if (first) step *= .3f + .7f * u;
        first = false;
        // A small one is thin: light comes through all of it, and no bright line runs round a dark middle.
        float dense = DENSE * withinf(h->grain / 3000.f, .16f, 1.f), thick = skin(w, deep, h, p) * dense;
        // Towards the sun, farther apart as it goes.
        float toward = 0.f, s = 0.f, go = 22.f;
        for (int i = 0; i < 8; i++) {
            float e = deep_in(h, w->grain, add(p, mul(w->way, s + go * .5f)), least_ * 2.f + go * .3f);
            toward += withinf(e / 75.f + .15f, 0.f, 1.f) * dense * go;
            s += go;
            go *= 1.6f;
            if (toward > 14.f || e < -h->grain * .5f) break;
        }
        float up = withinf((p.c[2] - h->foot) / (h->top - h->foot), 0.f, 1.f);
        mist(m, t, sent(w, on, toward, deep * dense * 1.6f, up), expf(-thick * step));
        t += step;
    }
}
static void in_layer(Mist *m, const Throws *on, float from, float to, float fine, float u) {
    const Weather *w = m->w;
    const Shreds *l = &w->layer;
    float t = from + leastf(to - from, l->thick) * .05f * u;
    for (int steps = 0; t < to && m->left > .01f && steps < 220; steps++) {
        V3 p = on_way(m->d, t);
        float least_ = mostf(t * fine * 1.5f, 30.f), much = shred(l, w->grain, p, least_), step = mostf(l->thick * .10f, t * .006f) * (much > 0.f ? 1.f : 1.7f);
        if (much > 0.f) {
            float toward = 0.f, s = 0.f, go = l->thick * .16f;
            for (int i = 0; i < 5; i++) { toward += shred(l, w->grain, add(p, mul(w->way, s + go * .5f)), least_ * 2.5f) * THIN * go; s += go; go *= 1.7f; }
            float up = withinf((p.c[2] - l->high) / l->thick + .3f, 0.f, 1.f);
            mist(m, t, sent(w, on, toward, much * 2.f, up), expf(-much * THIN * step));
        }
        t += step;
    }
}
/// A cloud on the way, and where it begins and ends there; the layer when it is none.
typedef struct { float from, to; const Heap *heap; } Met;
V3 sky_clouds(const Weather *w, V3 d, float fine, float u, float *left) {
    Mist m = {.w = w, .d = d, .left = 1.f};
    *left = 1.f;
    if (d.c[2] < -.01f) return m.light;
    // Those on the way, near to far; of two as near the one that was made first.
    Met met[SKY_HEAPS + 1];
    size_t n = 0;
    #define MEET(...) do { Met e_ = __VA_ARGS__; size_t lo_ = 0, hi_ = n; while (lo_ < hi_) { size_t c_ = (lo_ + hi_) / 2; if (rank(SPOT(met, c_).from) <= rank(e_.from)) lo_ = c_ + 1; else hi_ = c_; } \
        SPOT(met, n) = e_; memmove(met + lo_ + 1, met + lo_, (n - lo_) * sizeof *met); met[lo_] = e_; n++; } while (0)
    for (size_t i = 0; i < w->heaps.n; i++) {
        const Heap *h = &AT(w->heaps, i);
        V3 mid = v3(h->mid.c[0], h->mid.c[1], h->mid.c[2] - EYE * 1000.f - (h->mid.c[0] * h->mid.c[0] + h->mid.c[1] * h->mid.c[1]) * CURVE);
        float b = dot(mid, d), q = h->reach * h->reach - (dot(mid, mid) - b * b);
        if (!(q > 0.f)) continue;
        q = sqrtf(q);
        if (b + q > 0.f) MEET({mostf(b - q, 0.f), b + q, h});
    }
    if (w->layered) {
        float a = to_height(d, w->layer.high - w->layer.thick * .35f), b = to_height(d, w->layer.high + w->layer.thick);
        if (a < 120000.f) MEET({a, leastf(b, 140000.f), NULL});
    }
    if (!n) return m.light;
    Throws on = throws(dot(d, w->way));
    for (size_t i = 0; i < n && !(m.left < .01f); i++) {
        if (met[i].heap) in_heap(&m, &on, met[i].heap, met[i].from, met[i].to, fine, u);
        else in_layer(&m, &on, met[i].from, met[i].to, fine, u);
    }
    *left = m.left;
    return m.light;
}

// ------------------------------------------------------------------ what is seen
/// How bright the stars are that way. `fine`: how wide a point of the picture is; a star is never less than about one, and as much
/// fainter, or it would be there in one picture and gone in the next.
static float stars_at(V3 d, float fine) {
    static const float all[3][3] = {{46.f, .07f, 40.f}, {120.f, .09f, 12.f}, {210.f, .12f, 5.f}};
    float s = 0.f;
    // Cells on the ball's own three axes: each may hold one.
    for (int i = 0; i < 3; i++) {
        int32_t c[3];
        EACH(k) c[k] = to_i32(floorf(d.c[k] * all[i][0]));
        uint32_t h = noise_hash(c[0], c[1], c[2], 0x57a2);
        if (noise_unit(h) > all[i][1]) continue;
        V3 o;
        EACH(k) o.c[k] = (float)c[k] + .2f + .6f * luck_of(h ^ (uint32_t)k);
        float off = len(sub(unit(o), d)), b = luck_of(h ^ 77), b2 = b * b, b4 = b2 * b2;
        // Many faint ones and few bright.
        b = b * (b4 * b4);
        // A point: smaller than what any picture tells apart, and bright by its light alone.
        float own = .00026f + .00016f * b, r = mostf(own, .55f * leastf(fine, .004f));
        s += expf(-two(off / r)) * (.025f + b) * all[i][2] * .35f * own / r;
    }
    return s;
}
/// How high a row of mountains stands over the horizon that way, as a slope.
static float ridge(const Weather *w, float a, int row) {
    static const float fs[3] = {1.15f, 1.9f, 3.1f}, highs[3] = {.088f, .060f, .034f};
    float s = sinf(a), c = cosf(a), f = fs[row], seed = (float)w->ask.seed * .31f + (float)row * 2.7f;
    // Massifs with passes between them, and peaks on their backs.
    float big = grain(w->grain, c * f * .33f + seed, s * f * .33f, .37f + seed).c[0], h = 0.f, by = .52f, k = .8f, last = 1.f;
    for (int i = 0; i < 6; i++) {
        float n = grain(w->grain, c * f * k + seed, s * f * k + .7f * (float)i, .11f + .3f * (float)i).c[0], r = mostf(1.f - fabsf(2.f * n - 1.f) * 2.2f, 0.f);
        h += r * by * last;
        last = leastf(.35f + r, 1.f);
        by *= .48f;
        k *= 2.05f;
    }
    return highs[row] * w->ask.ranges * withinf((big - .32f) * 2.6f, .12f, 1.1f) * (.30f + .85f * h);
}
static float spur(const SkyGrain *g, float a, float t, int row) {
    float x = cosf(a) * 9.f + (1.f - t) * .35f, y = sinf(a) * 9.f + (1.f - t) * .5f, z = .6f + (float)row;
    return grain(g, x, y, z).c[0] * .65f + grain(g, x * 2.7f, y * 2.7f, z * 2.7f).c[0] * .35f;
}
/// The mountains along the horizon over what is behind them: each row paler than the one before it, lit from where the sun is.
static V3 ranged(const Weather *w, V3 d, float fine, V3 behind) {
    static const float rocks[3] = {.17f, .155f, .145f}, woods[3] = {.050f, .068f, .040f}, snows[3] = {.72f, .76f, .82f}, lefts[3] = {.20f, .36f, .56f}, fades[3] = {.86f, .90f, .97f};
    float flat = flat_of(d), a = atan2f(d.c[1], d.c[0]), up = d.c[2] / flat;
    V3 l = behind, fade = sky_edge(w, d);
    const SkyGrain *g = w->grain;
    for (int row = 0; row < 3; row++) {
        float top = ridge(w, a, row), there = withinf((top - up) / mostf(fine, 2e-4f) + .5f, 0.f, 1.f);
        if (there <= 0.f) continue;
        // Spurs run down from the crest, each with a side to the light and one from it.
        float t = withinf(up / mostf(top, 1e-4f), 0.f, 1.f), e = .0022f * ((float)row * .6f + 1.f);
        float turn = withinf(((ridge(w, a + e, row) - ridge(w, a - e, row)) * 2.2f + (spur(g, a + e, t, row) - spur(g, a - e, t, row)) * .055f) / (2.f * e), -1.6f, 1.6f);
        float side[2] = {-d.c[1] / flat, d.c[0] / flat};
        V3 n = unit(v3(-d.c[0] / flat * .75f - side[0] * turn, -d.c[1] / flat * .75f - side[1] * turn, .75f));
        float sun = mostf(dot(n, w->way), 0.f);
        // Forest at its foot, rock over it, snow where it is high and not too steep.
        float high = up / (.088f * w->ask.ranges), snow = ease(.52f, .66f, high + (spur(g, a, t, row) - .5f) * .45f), wood = 1.f - ease(.10f, .30f, high + (spur(g, a * 1.3f, t, row) - .5f) * .3f);
        // So much of its own is left past the air before it; least low down, where the haze lies, but the plain at its foot is no bright line.
        float left = powf(lefts[row], .6f + .4f * leastf(w->air.dust, 2.f)) * (.5f + .5f * ease(0.f, .05f, up));
        EACH(c) {
            float x = rocks[c] + (woods[c] - rocks[c]) * wood, own = x + (snows[c] - x) * snow, lit = own * (w->sun.c[c] * sun / PI_F + w->shade.c[c] * (.55f + .45f * n.c[2]));
            float seen = lit * left + fade.c[c] * fades[c] * (1.f - left);
            l.c[c] = l.c[c] * (1.f - there) + seen * there;
        }
    }
    return l;
}
V3 sky_disc(const Weather *w) {
    static const float to[3] = {.75f, .66f, .50f};
    // Behind a sky that is shut no disc is seen, only where it is lighter: a sharp white one there is a hole in the cloud.
    float shows = 1.f - sky_hid(w);
    shows *= shows;
    if (w->moon) return mul(w->sun, 2.2f * shows);
    // So bright that its colour is lost to an eye: kept as strong as what it lights, a low sun is an orange hole in its own glow.
    float l = lum(w->sun);
    V3 o;
    EACH(c) o.c[c] = (w->sun.c[c] * .35f + l * to[c]) * 40.f * shows;
    return o;
}
float sky_hid(const Weather *w) { return ease(.78f, 1.f, w->layered ? w->layer.much : 0.f) * .94f; }
Light sky_light(const Weather *w) {
    // Through cloud its light comes from all of it.
    float hid = sky_hid(w);
    Light l = light_sun(w->way, .6f + 6.f * hid, mul(w->sun, 1.f - hid));
    l.seen = false;
    return l;
}
/// The ground far off, and over it the air.
static V3 below(const Weather *w, V3 d, float fine) {
    float far = EYE * 1000.f / mostf(-d.c[2], 1e-4f), h = flat_of(d);
    V3 g = add(mul(w->sun, mostf(w->way.c[2], 0.f) / PI_F), w->shade), o;
    if (w->ask.ranges > 0.f) {
        // Before mountains lies a plain with woods on it, as far through the air as its place is, and never as pale as the sky: a bare bright
        // strip under far peaks is a sheet of water where nobody said one.
        static const float opens[3] = {.105f, .115f, .062f}, woods[3] = {.040f, .054f, .032f}, pale[3] = {.80f, .85f, .95f};
        float q = grain(w->grain, d.c[0] / h * far / 9000.f + .3f, d.c[1] / h * far / 9000.f + .6f, .45f).c[0] * .6f + grain(w->grain, d.c[0] / h * far / 2600.f, d.c[1] / h * far / 2600.f, .15f).c[0] * .4f;
        float wood = ease(.42f, .56f, q), k = .24f + .62f * expf(-far / 7000.f * (.6f + .4f * leastf(w->air.dust, 2.f)));
        V3 e = sky_edge(w, d);
        EACH(c) { float own = g.c[c] * (opens[c] + (woods[c] - opens[c]) * wood); o.c[c] = own * k + e.c[c] * pale[c] * (1.f - k); }
        // It goes up into the mountains' feet, with no line between.
        float on = ease(0.f, .016f, -d.c[2]);
        if (on >= 1.f) return o;
        V3 foot = ranged(w, unit(v3(d.c[0] / h, d.c[1] / h, .0004f)), fine, e);
        EACH(c) o.c[c] = foot.c[c] * (1.f - on) + o.c[c] * on;
        return o;
    }
    float k = expf(-far * .00025f * (.5f + w->air.dust));
    g = v3(g.c[0] * .13f, g.c[1] * .14f, g.c[2] * .10f);
    // As the sky is just over the line, so that there is none.
    V3 e = sky_open(w, unit(v3(d.c[0] / h, d.c[1] / h, .001f + leastf(-d.c[2] * .4f, .034f))));
    EACH(c) o.c[c] = g.c[c] * k + e.c[c] * (1.f - k);
    return o;
}
static float soft(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
/// Ice, drawn out by the wind: too thin to have a side.
static V3 iced(const Weather *w, V3 d, float cos, V3 l) {
    float t = 8200.f / (d.c[2] + .035f), turn = to_radians(w->ask.wind + 24.f), s = sinf(turn), c = cosf(turn), x = d.c[0] * t, y = d.c[1] * t;
    float a = (x * s + y * c) / 46000.f + (float)w->ask.seed * .37f, b = (y * s - x * c) / 6200.f;
    const SkyGrain *g = w->grain;
    V2 m = grain(g, a * .5f, b * .35f, .17f);
    a = a + (m.c[0] - .5f) * .12f;
    b = b + (m.c[1] - .5f) * .10f + (m.c[0] - .5f) * .26f;
    #define ICE(k, long_, z) grain(g, a * k, b * k * long_, z).c[0]
    // Where it is at all, and the threads it is made of; the finest only overhead: far off they are thinner than a point of the picture.
    float n = ICE(.5f, .6f, .6f) * .62f + ICE(1.1f, 1.2f, .2f) * .38f, near = leastf(d.c[2] * 3.f, 1.f);
    float thread = ICE(.9f, 1.5f, .4f) * .52f + ICE(1.9f, 2.3f, .8f) * .30f + (ICE(4.1f, 3.f, .1f) * near + .5f * (1.f - near)) * .18f;
    #undef ICE
    float k = soft((n - .56f + w->veil * .34f) * 1.7f) * (.35f + .65f * soft((thread - .12f) * 1.35f));
    k = k * .27f * leastf(d.c[2] * 9.f, 1.f);
    Throws on = throws(cos);
    V3 lit = sent(w, &on, .4f, .2f, 1.f), o;
    float clear = expf(-t * .000012f * (.5f + w->air.dust * .5f));
    EACH(i) { float p = lit.c[i] * clear + l.c[i] * (1.f - clear); o.c[i] = l.c[i] * (1.f - k) + p * k; }
    return o;
}
V3 sky_seen(const Weather *w, V3 d, float fine, float u, bool stars, bool disc) {
    if (d.c[2] < 0.f) return below(w, d, fine);
    V3 l = sky_open(w, d);
    if (stars && w->ask.stars > 0.f) {
        // They are lost where the sky itself is bright.
        float dark = expf(-lum(l) * (w->moon ? 9.f : 5.5f)), s = stars_at(d, fine) * w->ask.stars * dark * leastf(d.c[2] * 5.f, 1.f);
        l = add(l, v3(s * .9f, s * .95f, s * 1.1f));
    }
    float cos = dot(d, w->way);
    if (disc && cos > .9999f) { float edge = cosf(to_radians(.27f)), wide_ = cosf(to_radians(.36f)); l = add(l, mul(sky_disc(w), withinf((cos - wide_) / (edge - wide_), 0.f, 1.f))); }
    if (disc && cos > .6f) {
        // The air and the eye throw some of it about: a disc with a sharp edge on an even sky is no sun.
        float a = to_degrees(acosf(withinf(cos, -1.f, 1.f)));
        float much = (.60f * expf(-a / .9f) + .17f * expf(-a / 4.f) + .040f * expf(-a / 13.f)) * (.6f + .4f * leastf(w->air.dust, 2.5f)) * (w->moon ? .35f : 1.f) * (1.f - sky_hid(w));
        l = add(l, mul(w->sun, much));
    }
    if (w->veil > 0.f && d.c[2] > .015f) l = iced(w, d, cos, l);
    float left;
    V3 c = sky_clouds(w, d, fine, u, &left);
    l = add(c, mul(l, left));
    if (w->ask.ranges > 0.f && d.c[2] < .2f * w->ask.ranges) l = ranged(w, d, fine, l);
    // An eye, and a painter, sees a low sun's colours stronger than they are.
    float k = 1.f + .55f * w->low, y = lum(l);
    EACH(i) l.c[i] = mostf(y + (l.c[i] - y) * k, 0.f);
    return l;
}

// ------------------------------------------------------------------ whole pictures of it
typedef struct { const Weather *w; const Eye *eye; size_t wide, high; float fine; bool sharp; const V3s *old; V3s *to; } Draws;
static void rounds(void *of, size_t from, size_t to) {
    Draws *g = of;
    for (size_t i = from; i < to; i++) {
        float x = (float)(i % g->wide), y = (float)(i / g->wide);
        AT(*g->to, i) = sky_seen(g->w, world_way((x + .5f) / (float)g->wide, (y + .5f) / (float)g->high), g->fine, luck_of((uint32_t)i ^ 0x51u), g->sharp, g->sharp);
    }
}
V3s sky_round(Mem *m, const Weather *w, size_t wide, bool sharp, unsigned threads) {
    V3s o = {0};
    SIZED(m, o, wide * wide / 2);
    share(o.n, 64, threads, rounds, &(Draws){.w = w, .wide = wide, .high = wide / 2, .fine = TAU_F / (float)wide, .sharp = sharp, .to = &o});
    return o;
}
World sky_world(Mem *m, const Weather *w, size_t wide, unsigned threads) { return world_of(m, wide, wide / 2, sky_round(m, w, wide, false, threads)); }

static void plates(void *of, size_t from, size_t to) {
    Draws *g = of;
    const Eye *e = g->eye;
    V3 ahead = mul(e->back, -1.f);
    for (size_t i = from; i < to; i++) {
        float a = (float)(i % g->wide), b = (float)(i / g->wide), s[2];
        eye_slope(e, (a + .5f) / (float)g->wide, (b + .5f) / (float)g->high, s);
        V3 d = e->flat ? ahead : unit(add(ahead, add(mul(e->right, s[0]), mul(e->up, s[1]))));
        // Each place starts elsewhere in its first step, evenly over any few that lie together.
        float u = .7548777f * a + .5698403f * b;
        AT(*g->to, i) = sky_seen(g->w, d, g->fine, u - truncf(u), true, true);
    }
}
/// What that leaves uneven goes with its neighbours.
static void evened(void *of, size_t from, size_t to) {
    Draws *g = of;
    for (size_t i = from; i < to; i++) {
        size_t x = i % g->wide, y = i / g->wide;
        V3 s = v3(0.f, 0.f, 0.f);
        float w = 0.f, own = lum(AT(*g->old, i));
        for (size_t b = y ? y - 1 : 0; b < y + 2 && b < g->high; b++) for (size_t a = x ? x - 1 : 0; a < x + 2 && a < g->wide; a++) {
            V3 q = AT(*g->old, b * g->wide + a);
            float k = (a == x && b == y ? 1.f : .6f) / (1.f + 6.f * fabsf(lum(q) - own) / (own + .05f));
            s = add(s, mul(q, k));
            w += k;
        }
        AT(*g->to, i) = mul(s, 1.f / w);
    }
}
Plate sky_plate(Mem *m, const Weather *w, const Eye *eye, const uint32_t size[2], unsigned threads) {
    // Stars are as fine as the picture: at half of it each is a square.
    size_t less = size[0] * size[1] > (w->ask.stars > 0.f ? 4000000u : 1300000u) ? 2 : 1;
    Plate p = {.eye = *eye};
    for (int k = 0; k < 2; k++) { size_t n = (size[k] + less - 1) / less; p.n[k] = n > 2 ? n : 2; }
    Mem own;
    mem_open(&own);
    V3s old = {0};
    SIZED(&own, old, p.n[0] * p.n[1]);
    SIZED(m, p.px, old.n);
    Draws g = {.w = w, .eye = eye, .wide = p.n[0], .high = p.n[1], .fine = 2.f * eye->half[0] / (float)p.n[0], .to = &old};
    share(old.n, 64, threads, plates, &g);
    g.old = &old; g.to = &p.px;
    share(old.n, 1024, threads, evened, &g);
    mem_close(&own);
    return p;
}
bool sky_plate_see(const Plate *p, V3 d, V3 *out) {
    float at[2];
    eye_see(&p->eye, add(p->eye.at, d), at);
    for (int k = 0; k < 2; k++) if (!(at[k] >= 0.f && at[k] <= 1.f)) return false;
    float x = withinf(at[0] * (float)p->n[0] - .5f, 0.f, (float)p->n[0] - 1.001f), y = withinf(at[1] * (float)p->n[1] - .5f, 0.f, (float)p->n[1] - 1.001f);
    *out = between(&p->px, p->n[0], x, y, p->n[1]);
    return true;
}

/// Two to a whole power, as the Rust's `powi` comes by it.
static float two_to(int32_t n) {
    uint32_t left = n < 0 ? 0u - (uint32_t)n : (uint32_t)n;
    float a = 2.f, o = 1.f;
    for (;;) { if (left & 1) o *= a; left >>= 1; if (!left) break; a *= a; }
    return n < 0 ? 1.f / o : o;
}
static uint8_t byte(float x) { return x >= 255.f ? 255 : x > 0.f ? (uint8_t)x : 0; }
typedef struct { uint8_t c[4]; } Rgbe;
LIST(Rgbe, Rgbes);
Bytes sky_hdr(Mem *m, size_t wide, size_t high, const V3s *px) {
    Bytes b = {0};
    char head[96];
    int said = snprintf(head, sizeof head, "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y %zu +X %zu\n", high, wide);
    bytes_put(m, &b, head, (size_t)said);
    Mem own;
    mem_open(&own);
    Rgbes e = {0};
    SIZED(&own, e, wide);
    for (size_t y = 0; wide && y < px->n / wide; y++) {
        for (size_t x = 0; x < wide; x++) {
            V3 p = AT(*px, y * wide + x);
            float top = mostf(mostf(p.c[0], p.c[1]), p.c[2]);
            Rgbe o = {{0}};
            if (!(top < 1e-32f)) {
                int32_t up = plus(to_i32(floorf(log2f(top))), 1), at = plus(up, 128);
                float k = 256.f / two_to(up);
                EACH(c) o.c[c] = byte(mostf(p.c[c], 0.f) * k);
                o.c[3] = (uint8_t)(at < 0 ? 0 : at > 255 ? 255 : at);
            }
            AT(e, x) = o;
        }
        if (wide < 8 || wide >= 32768) { bytes_put(m, &b, e.p, wide * 4); continue; }
        const uint8_t row[4] = {2, 2, (uint8_t)(wide >> 8), (uint8_t)wide};
        bytes_put(m, &b, row, 4);
        for (int k = 0; k < 4; k++) for (size_t x = 0; x < wide;) {
            #define C(i) AT(e, i).c[k]
            size_t same = 1;
            while (same < 127 && x + same < wide && C(x + same) == C(x)) same++;
            if (same > 3) {
                const uint8_t run[2] = {(uint8_t)(128 + same), C(x)};
                bytes_put(m, &b, run, 2);
                x += same;
                continue;
            }
            // As many as go on without four alike.
            size_t end = x + 128 < wide ? x + 128 : wide, i = x;
            while (i < end && !(i + 3 < wide && C(i + 1) == C(i) && C(i + 2) == C(i) && C(i + 3) == C(i))) i++;
            uint8_t n = (uint8_t)(i - x);
            bytes_put(m, &b, &n, 1);
            for (; x < i; x++) { uint8_t v = C(x); bytes_put(m, &b, &v, 1); }
            #undef C
        }
    }
    mem_close(&own);
    return b;
}
