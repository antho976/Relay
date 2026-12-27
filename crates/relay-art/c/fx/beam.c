// Light from one place to another: a beam with threads wound round its core, lightning that forks, and a stream of threads and drops that
// goes along a path. The C of src/fx/beam.rs.
#include "fx/in.h"

/// The way out of whatever a beam strikes: up, where it comes from above; else back along it.
static V3 off_it(V3 t) { return t.c[2] < -0.35f ? v3(0.f, 0.f, 1.f) : mul(t, -1.f); }
static int32_t clamped(size_t x, size_t lo, size_t hi) { return (int32_t)(x < lo ? lo : x > hi ? hi : x); }

typedef struct { const FxNow *n; V3 at; float w; FxLines *out; } Rays;
static void ray(Mem *mem, const Rays *q, float way, float long_, float thin, V3 c) {
    Turn t = turn_of(way);
    FxLines *out = q->out;
    V3 d = add(mul(q->n->eye->right, t.c), mul(q->n->eye->up, t.s)), p = add(q->at, mul(d, q->w * 0.1f));
    static const float of[2][4] = {{0.f, 0.3f, 1.f, 0.3f}, {0.3f, 1.f, 0.3f, 0.f}};
    for (int i = 0; i < 2; i++) {
        float from = of[i][0], to = of[i][1];
        LINE(add(p, mul(d, long_ * from)), add(p, mul(d, long_ * to)), thin * (1.f - 0.6f * from), thin * (1.f - 0.6f * to), mul(c, of[i][2]), mul(c, of[i][3]));
    }
}
/// What it comes out of: a star, too bright to look at, with rays and a long streak across the lens.
static void star(Mem *mem, const FxNow *n, V3 at, float w, float k, uint32_t seed, FxLines *out) {
    const FxAsk *a = n->ask;
    spark(mem, out, at, NOUGHT, w * 1.9f, mul(a->ramp[2], 0.8f * k));
    spark(mem, out, at, NOUGHT, w * 0.85f, mul(a->ramp[1], 1.2f * k));
    spark(mem, out, at, NOUGHT, w * 0.34f, mul(a->ramp[0], 8.f * k));
    Rays q = {n, at, w, out};
    Mem own;
    mem_open(&own);
    const FxNoise *beat = fx_noise(&own, seed ^ 0x3a, fx_phase(n), times_of(n, 1.5f));
    for (uint32_t i = 0; i < 18; i++) {
#define U(j) luck(seed ^ 0x5a, i, j)
        float live = mostf(0.55f + 0.6f * fx_noise_at(beat, v3((float)i * 3.1f, 0.4f, 0.f)), 0.f);
        ray(mem, &q, TAU_F * ((float)i + 0.8f * U(0)) / 18.f, w * (0.8f + 1.7f * U(1) * U(1)) * live, w * 0.035f, mul(heat(a->ramp, 0.75f), 1.3f * k * live));
#undef U
    }
    for (int i = 0; i < 2; i++) ray(mem, &q, i ? TAU_F / 2.f : 0.f, w * 5.5f, w * 0.05f, mul(heat(a->ramp, 0.6f), 0.9f * k));
    mem_close(&own);
}

/// Where it strikes: a flash, rays, rings that go out from it, and sparks that fly and fall.
static void strike(Mem *mem, const FxNow *n, V3 at, V3 up, float w, float k, uint32_t seed, float off, bool rings, FxLines *out) {
    const FxAsk *a = n->ask;
    V3 x = beside(up), y = cross(up, x), p = add(at, mul(up, w * 0.12f));
    float phase = fx_phase(n);
    spark(mem, out, p, NOUGHT, w * 2.6f, mul(a->ramp[2], 0.7f * k));
    spark(mem, out, p, NOUGHT, w * 1.05f, mul(a->ramp[1], 1.3f * k));
    spark(mem, out, p, NOUGHT, w * 0.42f, mul(a->ramp[0], 7.f * k));
    // Rings along what it strikes.
    for (int i = 0; i < (rings ? 3 : 0); i++) {
        float rate = times_of(n, 0.7f), age = part_of(phase * rate + (float)i / 3.f) + off / a->round * rate, far = w * (0.35f + 2.6f * powf(mostf(age, 0.f), 0.6f));
        V3 c = mul(heat(a->ramp, 0.62f - 0.4f * age), 0.9f * k * step(0.f, 0.1f, age) * p2(mostf(1.f - age, 0.f)));
        STRAND(40,
            Turn t = turn_of(s * TAU_F);
            is.p = add(add(at, mul(up, w * 0.02f)), add(mul(x, t.c * far), mul(y, t.s * far)));
            is.c = c;
            is.r = w * 0.03f * (1.f + 2.f * age););
    }
    // Rays that flare and are gone.
    for (uint32_t i = 0; i < 14; i++) {
        float rate = times_of(n, 1.4f + 2.f * luck(seed, i, 0)), t = phase * rate + luck(seed, i, 1), age = part_of(t);
        uint32_t own = strewn(seed ^ which_of(t, rate) << 8);
        V3 d = way_of(own, i, 2);
        d = unit(add(d, mul(up, 0.9f - leastf(dot(d, up), 0.f) * 1.2f)));
        float long_ = w * (0.7f + 2.2f * luck(own, i, 5)) * step(0.f, 0.3f, age);
        LINE(add(p, mul(d, w * 0.1f)), add(p, mul(d, long_)), w * 0.035f, w * 0.008f, mul(heat(a->ramp, 0.8f), 1.6f * k * p2(1.f - age)), NOUGHT);
    }
    for (uint32_t i = 0, some = to_u32(70.f * a->sparks); i < some; i++) {
#define U(k) luck(seed ^ 0x55, i, k)
        float rate = times_of(n, 0.9f + 0.8f * U(0)), t = phase * rate + U(1), age = part_of(t) + off / a->round * rate;
        uint32_t own = seed ^ which_of(t, rate) * 0x71u;
        if (!in_one(age)) { nothing(mem, out, p); continue; }
        V3 d = way_of(own, i, 3), q[2];
        d = unit(add(d, mul(up, 1.f - leastf(dot(d, up), 0.f) * 1.6f)));
        // Thrown, slowed by the air, and falling.
        float far = w * (1.2f + 5.5f * U(6) * U(6)), when[2] = {age, mostf(age - 0.05f, 0.f)};
        for (int e = 0; e < 2; e++) {
            float g = when[e], m = 1.f - p2(1.f - g);
            q[e] = add(p, mul(d, far * m));
            q[e].c[2] = q[e].c[2] - far * 0.55f * g * g;
        }
        spark(mem, out, q[0], sub(q[1], q[0]), w * (0.012f + 0.028f * U(7) * U(7)), mul(heat(a->ramp, 1.f - 0.6f * age), 3.f * leastf(k, 1.f) * (1.f - age)));
#undef U
    }
}

/// How a beam goes and trembles.
typedef struct { const Curve *c; const FxNoise *noise; float w, size, wild, t, shake, slow; } Sway;
static float wave(const Sway *q, float s) {
    return (0.8f + 0.2f * fx_noise_at(q->noise, v3(s * q->c->along / q->size * 0.35f - (float)FX_WRAP * q->t * q->slow, 0.3f, 7.f))) * q->shake;
}
static V2 sway_at(const Sway *b, float s) {
    float q = s * b->c->along / b->size * 0.22f, e = ends(s, 0.12f, 0.12f) * b->wild;
    return (V2){{fx_noise_at(b->noise, v3(q, 4.1f, 0.f)) * 0.14f * e, fx_noise_at(b->noise, v3(q, 0.f, 9.2f)) * 0.14f * e}};
}
static V3 axis_at(const Sway *b, float s) { V2 q = sway_at(b, s); return fx_curve_beside(b->c, s, q.c[0] * b->w, q.c[1] * b->w); }
static float thins(float s) { return 1.f - 0.45f * s; }

FxGlow fx_beam(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    float w = a->size / 2.f, phase = fx_phase(n);
    uint32_t seed = a->seed * 7919u ^ 0xbea;
    Mem own_;
    mem_open(&own_);
    const FxNoise *noise = fx_noise(&own_, seed, phase, times_of(n, 0.8f)), *fast = fx_noise(&own_, seed ^ 77, phase, times_of(n, 2.f));
    Curve *c = one_of(&own_, sizeof *c);
    FxGlow g = {0};
    for (size_t k = 0; k < n->moments; k++) {
        V3s at = n->here[k].at;
        fx_curve(at.p, at.n, a->bend * 0.25f, c);
        float off = fx_off(n, k), t = phase + off / a->round, long_ = c->along;
        FxLines lines = {0}, *out = &lines;
        // As fine along as it needs to be for what winds round it.
        float turns = a->twist * withinf(long_ / (a->size * 9.f), 0.5f, 24.f);
        size_t fine = (size_t)clamped(whole_of(long_ / a->size * 9.f), 48, 420), wound_ = whole_of(fabsf(turns) * 18.f);
        fine = fine > wound_ ? fine : wound_;
        fine = fine < 420 ? fine : 420;
        float flow = times_of(n, 1.1f) * 0.9f;
        // It trembles, all of it, and more so in waves that go along it.
        float shake = 1.f + 0.1f * a->wild * fx_noise_at(fast, v3(3.3f, 1.7f, 0.5f));
        Sway b = {c, noise, w, a->size, a->wild, t, shake, times_of(n, 0.25f)};
        size_t few = fine / 5 > 24 ? fine / 5 : 24;
        // The air it lights, its body and its core: most where it comes from.
        STRAND(few, is.p = axis_at(&b, s); is.c = mul(a->ramp[2], 0.26f * wave(&b, s) * thins(s)); is.r = w * 1.5f;);
        STRAND(few, is.p = axis_at(&b, s); is.c = mul(a->ramp[1], 0.34f * wave(&b, s) * thins(s)); is.r = w * 0.42f;);
        // Veils beside it: long faint streaks that come and go, some well off from it.
        for (uint32_t i = 0, some = to_u32(roundf(24.f * a->many)); i < some; i++) {
#define U(k) luck(seed ^ 0x7e, i, k)
            float rho = 0.3f + 1.7f * U(0), side = U(1) * TAU_F, own = U(2) * 60.f, u3 = U(3), u4 = U(4), slow = times_of(n, 0.06f);
#undef U
            Turn q = turn_of(side + TAU_F * phase * times_of(n, 0.1f) * (i % 2 == 0 ? 1.f : -1.f));
            STRAND(few,
                float x = s * long_ / a->size * 0.1f;
                float lit = step(0.05f, 0.75f, fx_noise_at(noise, v3(x - (float)FX_WRAP * t * slow, own, 3.f)) + 0.35f);
                float e = 0.35f + 0.65f * ends(s, 0.2f, 0.1f);
                is.p = fx_curve_beside(c, s, rho * q.c * w * e, rho * q.s * w * e);
                is.c = mul(heat(a->ramp, 0.3f + 0.25f * u4), 0.75f * lit * ends(s, 0.02f, 0.06f) * shake * thins(s));
                is.r = w * (0.05f + 0.13f * u3) * (0.6f + 0.8f * s););
        }
        STRAND(fine / 2, is.p = axis_at(&b, s); is.c = mul(heat(a->ramp, 0.85f), 1.4f * wave(&b, s) * thins(s)); is.r = w * 0.16f * (0.7f + 0.45f * wave(&b, s)););
        STRAND(fine / 2, is.p = axis_at(&b, s); is.c = mul(a->ramp[0], 7.f * wave(&b, s) * thins(s)); is.r = w * 0.06f * (0.6f + 0.6f * wave(&b, s)););
        // Threads: some that all but follow it, some wound round it, each with light running down it.
        for (uint32_t i = 0, some = to_u32(roundf(22.f * a->many)); i < some; i++) {
#define U(k) luck(seed, i, k)
            bool wound = i % 3 != 0;
            float rho = wound ? 0.3f + 0.7f * U(0) : 0.15f + 0.95f * U(0), side = U(1) * TAU_F;
            float wind = wound ? turns * (0.7f + 0.6f * U(2)) * (i % 6 == 1 ? -1.f : 1.f) : 0.f;
            float spin = times_of(n, 0.5f + 0.5f * U(3)) * (wind < 0.f ? -1.f : 1.f);
            float often = mostf(long_ / a->size * (0.12f + 0.16f * U(4)), 0.6f), own = U(5), thin = w * (0.018f + 0.026f * U(6) * U(6)), u7 = U(7);
#undef U
            STRAND(fine,
                V2 z = sway_at(&b, s);
                float q = s * long_ / a->size;
                float e = ends(s, 0.06f, 0.04f);
                float r = rho * (0.25f + 0.75f * e) * (1.f + 0.45f * a->wild * fx_noise_at(noise, v3(q * 0.6f, own * 9.f, t * 0.f)) * e);
                Turn y = turn_of(side + TAU_F * (wind * s - spin * t));
                float jig = fx_noise_at(fast, v3(q * 1.4f + own * 31.f, own * 7.f, 3.f)) * 0.07f * a->wild * e;
                float run = 0.5f + 0.5f * sinf(TAU_F * (often * s - flow * t - own));
                float lit = (0.12f + 0.88f * step(0.35f, 1.f, run)) * (0.5f + 0.5f * u7);
                is.p = fx_curve_beside(c, s, (z.c[0] + r * y.c + jig) * w, (z.c[1] + r * y.s - jig) * w);
                is.c = mul(heat(a->ramp, 0.42f + 0.5f * run * run), 1.5f * lit * shake);
                is.r = thin;);
        }
        // Flecks that go along with it.
        for (uint32_t i = 0, some = to_u32(90.f * a->sparks * withinf(long_ / (a->size * 12.f), 0.5f, 4.f)); i < some; i++) {
#define U(k) luck(seed ^ 0x99, i, k)
            float rate = times_of(n, 0.5f + 0.7f * U(0)), s = part_of(phase * rate + U(1)) + off / a->round * rate;
            if (!in_one(s)) { nothing(mem, out, AT(at, 0)); continue; }
            float r = w * (0.3f + 1.5f * U(2) * U(2)), side = TAU_F * (U(3) + 0.8f * s * signum(a->twist)), s0 = mostf(s - 0.012f, 0.f);
            float lit = ends(s, 0.1f, 0.05f) * (0.3f + 0.7f * (0.5f + 0.5f * sinf(TAU_F * (s * 5.f + U(4)))));
            V3 p = fx_curve_beside(c, s, r * cosf(side + s * 3.f), r * sinf(side + s * 3.f)), was = fx_curve_beside(c, s0, r * cosf(side + s0 * 3.f), r * sinf(side + s0 * 3.f));
            spark(mem, out, p, sub(was, p), w * (0.012f + 0.03f * p3(U(5))), mul(heat(a->ramp, 0.9f), 2.4f * lit));
#undef U
        }
        V3 ways[3];
        if (a->source) {
            V3 p0 = fx_curve_at(c, 0.f, ways);
            star(mem, n, p0, w * 1.1f, shake, seed ^ 0x3c, out);
            // Threads that break out where it starts, whip round and are drawn into it.
            for (uint32_t i = 0, some = to_u32(roundf(26.f * a->many)); i < some; i++) {
                float rate = times_of(n, 0.9f + 1.2f * luck(seed ^ 0x2d, i, 0)), when = phase * rate + luck(seed ^ 0x2d, i, 1), age = part_of(when) + off / a->round * rate;
                uint32_t own = strewn(seed ^ i << 9 ^ which_of(when, rate));
#define U(k) luck(own, 1, k)
                V3 d = unit(add(mul(way_of(own, 2, 0), 1.f), mul(ways[0], -0.35f))), e = beside(d);
                float far = w * (1.f + 2.6f * U(3) * U(3)), lit = step(0.f, 0.2f, age) * step(1.f, 0.45f, age) * (0.4f + 0.6f * U(4)), mine = U(5) * 40.f;
#undef U
                STRAND(26,
                    // Out along its way and round, and back towards the beam.
                    float q = TAU_F * 0.42f * s;
                    V3 to = add(mul(d, far * sinf(q)), mul(e, far * 0.55f * (1.f - cosf(q)) * 0.5f * (0.4f + age)));
                    V3 j = fx_noise_push(fast, v3(s * 2.6f + mine, mine * 0.3f, 1.f));
                    is.p = add(add(p0, to), mul(j, far * 0.3f * s * sqrtf(a->wild)));
                    is.c = mul(heat(a->ramp, 0.72f - 0.5f * s), 1.25f * lit * (1.f - s * 0.85f));
                    is.r = w * (0.05f - 0.032f * s););
            }
        }
        if (a->strike) {
            V3 p = fx_curve_at(c, 1.f, ways);
            strike(mem, n, p, off_it(ways[0]), w, shake, seed ^ 0x57, off, true, out);
        }
        PUSH(mem, g.lines, lines);
    }
    mem_close(&own_);
    return g;
}

/// A bolt from one place to another, as places along it: parted over and over, not in the middle, each part put aside by less, and now and
/// then by much more than the rest: it goes straight a way and turns sharply.
void fx_bolt(Mem *mem, V3 a, V3 b, float rough, uint32_t seed, uint32_t many, V3s *out) {
    V3 x = beside(unit(sub(b, a))), y = cross(unit(sub(b, a)), x);
    if (many > 20) give_up("a bolt too fine");
    size_t n = ((size_t)1 << many) + 1, by = n - 1;
    *out = (V3s){0};
    SIZED(mem, *out, n);
    AT(*out, 0) = a;
    AT(*out, by) = b;
    // Each round's new places come in between those there are, so all stand where they will end from the first.
    for (uint32_t round_ = 0; round_ < many; round_++, by /= 2) for (size_t i = 0; i * by + by < n; i++) {
#define U(k) (luck(seed ^ round_ << 20, (uint32_t)i, k) * 2.f - 1.f)
        V3 p = AT(*out, i * by), q = AT(*out, i * by + by);
        float at = 0.5f + 0.16f * U(2), far = len(sub(q, p)), leap = rough * far * (0.55f + 1.5f * p4(fabsf(U(3)))) * (1.f + 0.10f * (float)round_);
        Turn t = turn_of(TAU_F * U(0));
        AT(*out, i * by + by / 2) = add(add(mul(p, 1.f - at), mul(q, at)), add(mul(x, t.c * leap), mul(y, t.s * leap)));
#undef U
    }
}

/// How strong a bolt is along it: in stretches, no two alike.
typedef struct { uint32_t seed; size_t n; float fades, lit, part, w; } Strong;
static float own_at(const Strong *b, size_t i) {
    float q = (float)i / 9.f, x = luck(b->seed, to_u32(q), 91), y = luck(b->seed, to_u32(q) + 1, 91);
    return 0.55f + 0.75f * (x + (y - x) * step(0.f, 1.f, part_of(q)));
}
static float left_at(const Strong *b, size_t i) { return mostf(1.f - b->fades * ((float)i / (float)b->n), 0.f); }
static float lit_at(const Strong *b, size_t i) { return b->lit * powf(b->part, 0.7f) * powf(left_at(b, i), 0.7f) * own_at(b, i); }
static float thin_at(const Strong *b, size_t i) { return b->w * (0.018f + 0.085f * b->part) * (0.35f + 0.65f * left_at(b, i)) * (0.6f + 0.5f * own_at(b, i)); }
static V3 near_at(const V3 *p, size_t n, size_t i, size_t by) {
    size_t a = i > by ? i - by : 0, b = i + by < n ? i + by : n;
    V3 s = NOUGHT;
    for (size_t j = a; j <= b; j++) s = add(s, p[j]);
    return mul(s, 1.f / (float)(b - a + 1));
}
/// One bolt: a thread too bright to look at, thin, here thicker and there thinner, in a close sheath of its colour; the air about it lights up
/// faintly along where it goes and not round each of its corners. Thinner and fainter to its end by `fades`.
void fx_bolt_drawn(Mem *mem, FxLines *out, const V3 *p, size_t many, float w, float lit, float part, const V3 ramp[3], float fades, uint32_t seed) {
    if (many < 2) give_up("a bolt of no length");
    size_t n = many - 1;
    Strong q = {seed, n, fades, lit, part, w};
    float a = lit_at(&q, 0), ta = thin_at(&q, 0);
    for (size_t i = 0; i < n; i++) {
        float b = lit_at(&q, i + 1), tb = thin_at(&q, i + 1);
        LINE(p[i], p[i + 1], ta, tb, mul(ramp[0], 13.f * a), mul(ramp[0], 13.f * b));
        LINE(p[i], p[i + 1], ta * 3.2f, tb * 3.2f, mul(ramp[1], 1.15f * a), mul(ramp[1], 1.15f * b));
        a = b;
        ta = tb;
    }
    // What is wide is drawn along fewer places, each the middle of those round it.
    for (int e = 0; e < 2; e++) {
        size_t by = e ? 8 : 4;
        float r = e ? 2.6f : 0.75f;
        V3 c = e ? mul(ramp[2], 0.15f) : mul(ramp[1], 0.16f);
        for (size_t i = 0; i < n; i += by) {
            size_t j = i + by < n ? i + by : n;
            LINE(near_at(p, n, i, by / 2), near_at(p, n, j, by / 2), w * r * (0.25f + 0.75f * part) * (0.4f + 0.6f * left_at(&q, i)), w * r * (0.25f + 0.75f * part) * (0.4f + 0.6f * left_at(&q, j)), mul(c, lit_at(&q, i)), mul(c, lit_at(&q, j)));
        }
    }
}

static float beat(float age, float from, float k, float fast) { return age < from ? 0.f : k * expf(-(age - from) * fast); }
typedef struct { V3s way; float part, along; uint32_t deep; } Arm;
LIST(Arm, Arms);

FxGlow fx_lightning(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    float w = a->size / 2.f;
    // So many strikes in a loop, each another; one is at its brightest as it comes and flickers out.
    float many = times_of(n, a->rate), t = fx_phase(n) * many, age = part_of(t) / many * a->round;
    uint32_t seed = strewn(a->seed * 7919u ^ 0xb017 ^ which_of(t, many) * 0x9e37u);
#define U(k) luck(seed, 3, k)
    float lit = mostf(mostf(mostf(beat(age, 0.f, 1.f, 9.f), beat(age, 0.07f + 0.05f * U(0), 0.4f + 0.5f * U(1), 12.f)), beat(age, 0.17f + 0.08f * U(2), 0.7f * U(3), 14.f)), beat(age, 0.f, 0.3f, 3.f)) * (0.75f + 0.35f * U(4));
#undef U
    // What it lights is lit hard, and whiter than its own sheath.
    FxGlow g = {.white = 0.45f, .soft = a->size * 2.f};
    for (size_t k = 0; k < n->moments; k++) {
        V3s here = n->here[k].at;
        Mem own;
        mem_open(&own);
        FxLines lines = {0}, *out = &lines;
        Curve *c = one_of(&own, sizeof *c);
        fx_curve(here.p, here.n, a->bend * 0.25f, c);
        float rough = 0.17f * powf(a->wild, 0.6f);
        // Its stem, by way of a few places on the path it was given.
        size_t legs = here.n > 1 ? here.n - 1 : 1;
        legs = legs < 8 ? legs : 8;
        V3s stem = {0}, q;
        for (size_t i = 0; i < legs; i++) {
            fx_bolt(&own, fx_curve_at(c, (float)i / (float)legs, NULL), fx_curve_at(c, (float)(i + 1) / (float)legs, NULL), rough, seed ^ (uint32_t)i, 7, &q);
            for (size_t j = i > 0; j < q.n; j++) PUSH(&own, stem, AT(q, j));
        }
        V3 end = fx_curve_at(c, 1.f, NULL), going = unit(sub(end, fx_curve_at(c, 0.f, NULL)));
        fx_bolt_drawn(mem, out, stem.p, stem.n, w, lit, 1.f, a->ramp, 0.f, seed);
        // Thinner ones beside it that part from it and come back: it seeks more ways than one.
        for (uint32_t i = 0, some = to_u32(roundf(3.f * a->many)); i < some; i++) {
#define U(k) luck(seed ^ 0x51, i, k)
            float m = (float)(stem.n - 1), from = 0.75f * U(0) * sqrtf(U(0)), far = 0.18f + 0.5f * U(1);
            V3 p0 = AT(stem, whole_of(from * m)), p1 = AT(stem, whole_of(leastf(from + far, 1.f) * m)), d = unit(sub(p1, p0)), x = beside(d), y = cross(d, x);
            Turn r = turn_of(TAU_F * U(2));
            float off = len(sub(p1, p0)) * (0.06f + 0.16f * U(3)) * sqrtf(a->wild);
            V3 by = add(mul(add(p0, p1), 0.5f), add(mul(x, r.c * off), mul(y, r.s * off)));
            V3s way, more;
            fx_bolt(&own, p0, by, rough, seed ^ 0x7100 ^ i, 5, &way);
            fx_bolt(&own, by, p1, rough, seed ^ 0x7200 ^ i, 5, &more);
            for (size_t j = 1; j < more.n; j++) PUSH(&own, way, AT(more, j));
            fx_bolt_drawn(mem, out, way.p, way.n, w * 0.8f, lit * (0.35f + 0.65f * U(4)), 0.22f + 0.2f * U(5), a->ramp, 0.f, seed ^ i);
#undef U
        }
        // Arms, and arms of arms, that go on the way it goes and die away.
        Arms todo = {0};
        PUSH(&own, todo, (Arm){stem, 1.f, c->along, 0});
        uint32_t next = 0;
        while (todo.n) {
            Arm of = AT(todo, todo.n - 1);
            todo.n--;
            uint32_t arms = to_u32(of.deep == 0 ? roundf(15.f * a->many) : of.deep == 1 ? leastf(roundf(4.f * a->many), 8.f) : 1.f);
            size_t last = of.way.n - 1;
            for (uint32_t i = 0; i < arms; i++) {
                next++;
#define U(k) luck(seed ^ 0xa2, next, k)
                float s = ((float)i + 0.15f + 0.7f * U(0)) / (float)arms * 0.92f;
                size_t j = whole_of(s * (float)last);
                j = j < last - 1 ? j : last - 1;
                V3 from = AT(of.way, j), ahead = unit(sub(AT(of.way, j + 14 < last ? j + 14 : last), from)), x = beside(ahead), y = cross(ahead, x);
                Turn r = turn_of(TAU_F * U(1));
                float lean = 0.35f + 0.6f * U(2);
                V3 d = unit(add(ahead, add(mul(x, r.c * lean), mul(y, r.s * lean))));
                float far = of.along * (0.04f + 0.42f * p3(U(3))) * (of.deep == 0 ? 1.f : 1.6f);
                // No arm goes on past what the bolt strikes.
                far = leastf(far, mostf(dot(sub(end, from), going), 0.f) / mostf(dot(d, going), 0.05f) * 0.9f);
                V3s arm;
                fx_bolt(&own, from, add(from, mul(d, far)), rough * 1.25f, seed ^ next * 0x1f35u, 6 - of.deep, &arm);
                float part = of.part * (0.22f + 0.3f * U(4));
#undef U
                fx_bolt_drawn(mem, out, arm.p, arm.n, w * (0.85f - 0.2f * (float)of.deep), lit, part, a->ramp, 1.f, seed ^ next);
                if (of.deep < 2) PUSH(&own, todo, (Arm){arm, part, far, of.deep + 1});
            }
        }
        if (a->source) star(mem, n, AT(here, 0), w * 1.1f, lit, seed ^ 0x3c, out);
        if (a->strike) {
            V3 ways[3], p = fx_curve_at(c, 1.f, ways);
            strike(mem, n, p, off_it(ways[0]), w * 1.7f, lit, seed ^ 0x57, fx_off(n, k), false, out);
        }
        PUSH(mem, g.lines, lines);
        mem_close(&own);
    }
    return g;
}

/// How a stream goes: where a thread is that starts out `rho` from its middle, on side `side`, at a place along it.
typedef struct { const Curve *c; const FxNoise *noise; float slim, turns, wild, w; } Goes;
static float wide_at(float s) { return (0.35f + 0.65f * step(0.f, 0.3f, s)) * (1.f - 0.45f * step(0.7f, 1.f, s)); }
static V3 goes_at(const Goes *g, float s, float rho, float side, float own) {
    float q = s * g->slim;
    V3 sway = fx_noise_push(g->noise, v3(q * 0.45f, rho * 0.8f + side * 0.25f, own * 0.6f));
    Turn t = turn_of(side + TAU_F * g->turns * s);
    float r = rho * wide_at(s) * (1.f + 0.35f * sway.c[2] * g->wild), more = 0.32f * g->wild * wide_at(s);
    return fx_curve_beside(g->c, s, (r * t.c + sway.c[0] * more) * g->w, (r * t.s + sway.c[1] * more) * g->w);
}

FxGlow fx_stream(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    float w = a->size / 2.f, phase = fx_phase(n);
    uint32_t seed = a->seed * 7919u ^ 0x57e;
    Mem own_;
    mem_open(&own_);
    const FxNoise *noise = fx_noise(&own_, seed, phase, times_of(n, 0.4f));
    Curve *c = one_of(&own_, sizeof *c);
    FxGlow g = {0};
    for (size_t k = 0; k < n->moments; k++) {
        V3s here = n->here[k].at;
        fx_curve(here.p, here.n, a->bend * 0.25f, c);
        float off = fx_off(n, k), slim = c->along / a->size;
        FxLines lines = {0}, *out = &lines;
        Goes b = {c, noise, slim, a->twist * withinf(slim / 7.f, 0.3f, 6.f), a->wild, w};
        STRAND(32, is.p = fx_curve_at(c, s, NULL); is.c = mul(a->ramp[2], 0.24f * ends(s, 0.1f, 0.12f)); is.r = w * 0.95f * wide_at(s););
        // Its body: soft strands that go over and under each other, hot where it begins.
        for (uint32_t i = 0; i < 5; i++) {
#define U(k) luck(seed ^ 0xb0d, i, k)
            float rho = 0.12f + 0.24f * U(0), side = TAU_F * ((float)i + 0.6f * U(1)) / 5.f, own = U(2), u3 = U(3), slow = times_of(n, 0.1f);
#undef U
#define RUN float run = step(-0.55f, 0.6f, fx_noise_at(noise, v3(s * slim * 0.5f - (float)FX_WRAP * phase * slow, own * 20.f, 5.f))), hot = expf(-s * 3.2f)
            STRAND(90,
                RUN;
                is.p = goes_at(&b, s, rho, side, own);
                is.c = mul(heat(a->ramp, 0.32f + 0.4f * hot + 0.2f * run), (0.2f + 0.4f * run + 0.5f * hot) * ends(s, 0.02f, 0.12f));
                is.r = w * (0.1f + 0.1f * u3) * wide_at(s););
            STRAND(90,
                RUN;
                is.p = goes_at(&b, s, rho * 0.8f, side, own);
                is.c = mul(heat(a->ramp, 0.7f + 0.3f * hot), (0.25f + 1.1f * run + 1.6f * hot) * ends(s, 0.02f, 0.1f));
                is.r = w * 0.035f * wide_at(s););
#undef RUN
        }
        // Threads as long as part of it, that go down it: bright at the head, thin at the tail.
        for (uint32_t i = 0, some = to_u32(roundf(150.f * a->many)); i < some; i++) {
#define U(k) luck(seed, i, k)
            // Sheaves: many keep near a few.
            uint32_t sheaf = strewn(seed ^ i % 13 * 7);
            float rho = fabsf(0.12f + 0.85f * luck(sheaf, 0, 0) + 0.2f * (U(0) - 0.5f)), side = TAU_F * luck(sheaf, 0, 1) + (U(1) - 0.5f) * 0.9f, own = luck(sheaf, 0, 2);
            float rate = times_of(n, 0.28f + 0.4f * U(2)), long_ = 0.16f + 0.4f * U(3), head = (part_of(phase * rate + U(4)) + off / a->round * rate) * (1.f + long_);
            float from = withinf(head - long_, 0.f, 1.f), to = withinf(head, 0.f, 1.f), bright = 0.35f + 0.65f * U(5) * U(5), thin = w * (0.008f + 0.022f * p3(U(6)));
#undef U
            STRAND((size_t)clamped(whole_of(slim * long_ * 7.f), 10, 60),
                float q = from + (to - from) * s;
                float on = withinf((q - head + long_) / long_, 0.f, 1.f);
                float lit = to <= from ? 0.f : powf(on, 1.6f) * step(0.f, 0.04f, head - q + 0.01f) * ends(q, 0.1f, 0.12f) * bright;
                is.p = goes_at(&b, q, rho, side, own);
                is.c = mul(heat(a->ramp, 0.25f + 0.65f * on * bright), 1.5f * lit);
                is.r = thin;);
        }
        // Drops and flecks among them.
        for (uint32_t i = 0, some = to_u32(roundf(170.f * a->sparks)); i < some; i++) {
#define U(k) luck(seed ^ 0xd0, i, k)
            float rate = times_of(n, 0.25f + 0.45f * U(0)), s = part_of(phase * rate + U(1)) + off / a->round * rate;
            if (!in_one(s)) { nothing(mem, out, AT(here, 0)); continue; }
            float rho = 0.2f + 1.5f * U(2) * U(2), side = TAU_F * U(3), lit = ends(s, 0.1f, 0.12f) * (0.35f + 0.65f * (0.5f + 0.5f * sinf(TAU_F * (s * 4.f + U(5)))));
            V3 p = goes_at(&b, s, rho, side, U(4)), q = goes_at(&b, mostf(s - 0.006f / mostf(slim, 1.f) * 6.f, 0.f), rho, side, U(4));
            spark(mem, out, p, mul(sub(q, p), 1.5f * U(6)), w * (0.012f + 0.04f * p4(U(7))), mul(heat(a->ramp, 0.5f + 0.55f * U(8)), 3.f * lit));
#undef U
        }
        // Motes that hang about all of it, and hardly go anywhere.
        for (uint32_t i = 0, some = to_u32(roundf(120.f * a->sparks)); i < some; i++) {
#define U(k) luck(seed ^ 0x40e, i, k)
            float s = powf(U(0), 1.3f), far = w * (1.2f + 6.f * U(1) * U(1) * (1.f - 0.5f * s));
            V3 sway = fx_noise_push(noise, v3(U(2) * 30.f, U(3) * 30.f, U(4) * 30.f)), p = add(add(fx_curve_at(c, s, NULL), mul(way_of(seed ^ 0x40f, i, 0), far)), mul(sway, w * 0.5f));
            float lit = (0.5f + 0.5f * sinf(TAU_F * (phase * times_of(n, 0.3f + 0.5f * U(5)) + U(6)))) * (0.25f + 0.75f * U(7) * U(7));
            spark(mem, out, p, NOUGHT, w * (0.012f + 0.03f * p3(U(8))), mul(heat(a->ramp, 0.85f), 1.7f * lit));
#undef U
        }
        if (a->source) star(mem, n, fx_curve_at(c, 0.f, NULL), w * 0.9f, 1.f, seed ^ 0x3c, out);
        // Where it falls onto something it spreads out.
        V3 ways[3], p = fx_curve_at(c, 1.f, ways);
        if (a->strike && ways[0].c[2] < -0.35f) strike(mem, n, p, off_it(ways[0]), w * 0.8f, 0.5f, seed ^ 0x57, off, true, out);
        PUSH(mem, g.lines, lines);
    }
    mem_close(&own_);
    return g;
}
