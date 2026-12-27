// Light a body burns with: a mantle of flame that lies on it and licks upward, threads of it that part and fold, and flecks. What it lies on
// is known by points all over the body. The C of src/fx/aura.rs.
#include "fx/in.h"

/// How far each place of a line is from what is marked in it, squared (Felzenszwalb and Huttenlocher). `f`: a copy; `at` and `z`: room.
static void line_apart(float *v, float *f, size_t *at, float *z, size_t n) {
    memcpy(f, v, n * sizeof *v);
    size_t k = 0;
    at[0] = 0;
    z[0] = -FLT_MAX;
    z[1] = FLT_MAX;
    for (size_t q = 1; q < n; q++) for (;;) {
        size_t p = at[k];
        float s = ((f[q] + (float)(q * q)) - (f[p] + (float)(p * p))) / (float)(2 * (q - p));
        if (s <= z[k] && k > 0) { k--; continue; }
        if (s <= z[k]) { at[0] = q; z[0] = -FLT_MAX; z[1] = FLT_MAX; break; }
        k++;
        at[k] = q;
        z[k] = s;
        z[k + 1] = FLT_MAX;
        break;
    }
    k = 0;
    for (size_t q = 0; q < n; q++) {
        while (z[k + 1] < (float)q) k++;
        v[q] = p2((float)q - (float)at[k]) + f[at[k]];
    }
}
typedef struct { float *f; const size_t *n; int axis; } Apart;
static void apart_some(void *of, size_t from, size_t to) {
    const Apart *w = of;
    size_t n = w->n[w->axis], floor_ = w->n[0] * w->n[1], by = w->axis == 0 ? 1 : w->axis == 1 ? w->n[0] : floor_;
    Mem own;
    mem_open(&own);
    Floats v = {0}, f = {0}, z = {0};
    PlumeSteps at = {0};
    SIZED(&own, v, n);
    SIZED(&own, f, n);
    SIZED(&own, z, n + 1);
    SIZED(&own, at, n);
    for (size_t i = from; i < to; i++) {
        float *row = w->f + (w->axis == 0 ? i * n : w->axis == 1 ? i % w->n[0] + i / w->n[0] * floor_ : i);
        for (size_t k = 0; k < n; k++) v.p[k] = row[k * by];
        line_apart(v.p, f.p, at.p, z.p, n);
        for (size_t k = 0; k < n; k++) row[k * by] = v.p[k];
    }
    mem_close(&own);
}

typedef struct { const Floats *far; Floats heat; V3 lo; float step_, size, often, wild, scroll, one, two; const size_t *m; const FxNoise *slow, *fast; } Mantle;
static void mantle_some(void *of, size_t from, size_t to) {
    Mantle *w = of;
    for (size_t i = from; i < to; i++) {
        float d = AT(*w->far, i) / w->size;
        if (d > 1.7f) { AT(w->heat, i) = 0.f; continue; }
        size_t q[3] = {i % w->m[0], i / w->m[0] % w->m[1], i / (w->m[0] * w->m[1])};
        V3 p;
        for (int k = 0; k < 3; k++) p.c[k] = (w->lo.c[k] + ((float)q[k] + 0.5f) * w->step_) * w->often;
        V3 bent = fx_noise_push(w->slow, v3(p.c[0] * 1.6f, p.c[1] * 1.6f, p.c[2] * 0.8f - w->scroll * w->one * 0.5f)), v = add(p, mul(bent, 0.35f * w->wild));
        // Tongues: folds of noise drawn out upward that go up.
        float tongue = fx_noise_veins(w->fast, v3(v.c[0] * 2.7f, v.c[1] * 2.7f, v.c[2] * 0.95f - w->scroll * w->one), 2);
        float cloud = fx_noise_cloudy(w->fast, v3(v.c[0] * 3.4f, v.c[1] * 3.4f, v.c[2] * 1.3f - w->scroll * w->two * 0.5f), 2);
        float reach = 0.4f + 0.95f * step(-0.6f, 0.7f, cloud) * step(0.2f, 0.75f, tongue), k = step(reach, reach * 0.12f, d);
        AT(w->heat, i) = (k * (0.22f + 1.1f * p3(tongue)) * (0.35f + 0.65f * step(0.05f, 0.45f, d)) + 0.5f * expf(-d / 0.12f)) * (0.55f + 0.45f * step(-0.5f, 0.5f, cloud));
    }
}

FxGlow fx_aura(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    V3s body = n->body;
    FxGlow g = {0};
    if (!body.n) return g;
    Mem own;
    mem_open(&own);
    uint32_t seed = a->seed * 7919u ^ 0xa07a, many = (uint32_t)body.n;
    float phase = fx_phase(n), size = a->size, rise = a->rise * sqrtf(a->wild), wide_ = size * 1.7f;
    const FxNoise *slow = fx_noise(&own, seed, phase, times_of(n, 0.4f)), *fast = fx_noise(&own, seed ^ 0x33, phase, times_of(n, 0.9f));
    V3 lo = FAR_UP, hi = FAR_DOWN;
    for (size_t i = 0; i < body.n; i++) { lo = lower(lo, AT(body, i)); hi = upper(hi, AT(body, i)); }
    lo = sub(lo, v3(wide_, wide_, wide_));
    hi = add(hi, v3(wide_, wide_, wide_ + size * 4.5f * rise));
    V3 all = sub(hi, lo), mid = mul(add(lo, hi), 0.5f);
    // As fine as a few pixels, and no finer than there is room for.
    float step_ = mostf(mostf(pixel_at(n, mid) * 2.2f, size / 14.f), cbrtf(all.c[0] * all.c[1] * all.c[2] / 5000000.f));
    size_t m[3];
    for (int k = 0; k < 3; k++) { m[k] = whole_of(ceilf(all.c[k] / step_)) + 1; if (m[k] > 1u << 20) give_up("a body too large to burn"); }
    size_t floor_ = m[0] * m[1], cells = floor_ * m[2];
    Floats far = {0};
    SIZED(&own, far, cells);
    FILL(far, 1e6f);
    for (size_t j = 0; j < body.n; j++) {
        size_t i[3];
        for (int k = 0; k < 3; k++) { i[k] = whole_of(mostf(roundf((AT(body, j).c[k] - lo.c[k]) / step_ - 0.5f), 0.f)); i[k] = i[k] < m[k] - 1 ? i[k] : m[k] - 1; }
        AT(far, i[0] + m[0] * (i[1] + m[1] * i[2])) = 0.f;
    }
    for (int axis = 0; axis < 3; axis++) share(cells / m[axis], 64, n->threads, apart_some, &(Apart){far.p, m, axis});
    // From each place down to the body: what is above it is nearer than what is beside, for flame goes up.
    for (size_t i = 0; i < cells; i++) far.p[i] = sqrtf(far.p[i]) * step_;
    float cost = step_ / (1.f + 3.4f * rise);
    for (size_t i = floor_; i < cells; i++) far.p[i] = leastf(far.p[i], far.p[i - floor_] + cost);
    float scroll = (float)FX_WRAP * phase, one = times_of(n, 0.22f), often = 0.34f / size;
    Mantle w = {.far = &far, .lo = lo, .step_ = step_, .size = size, .often = often, .wild = a->wild, .scroll = scroll, .one = one, .two = times_of(n, 0.35f), .m = m, .slow = slow, .fast = fast};
    SIZED(mem, w.heat, cells);
    share(cells, 2048, n->threads, mantle_some, &w);
    PUSH(mem, g.mists, (FxMist){lo, step_, {m[0], m[1], m[2]}, w.heat, {mul(a->ramp[0], 0.8f), a->ramp[1], a->ramp[2]}, 0.42f / size});
    // Places on the body to leave from, the same ones whatever its pose.
    for (size_t k = 0; k < n->moments; k++) {
        float off = fx_off(n, k), along = (phase + off / a->round) * times_of(n, 0.5f);
        FxLines lines = {0}, *out = &lines;
        enum { LONG = 22 };
        for (uint32_t i = 0, some = to_u32(roundf(34.f * a->wisps)); i < some; i++) {
#define U(k) luck(seed ^ 0x77, i, k)
            V3 root = AT(body, strewn(seed ^ i) % many);
            float high = size * (2.5f + 5.5f * U(0)) * mostf(rise, 0.2f);
            for (uint32_t j = 0; j < 5; j++) {
#define V(k) luck(seed ^ 0x78, i * 8 + j, k)
                V3 p = add(root, mul(sub(v3(V(0), V(1), V(2)), v3(0.5f, 0.5f, 0.5f)), size * 0.5f)), o = NOUGHT, oc = NOUGHT;
                for (int s = 0; s <= LONG; s++) {
                    float x = (float)s / (float)LONG;
                    float run = 0.25f + 0.75f * step(-0.2f, 1.f, sinf(TAU_F * (x * 0.9f - along + U(1) + 0.1f * V(3))));
                    V3 c = mul(heat(a->ramp, 0.5f * (1.f - x) + 0.15f), 0.7f * run * step(0.f, 0.15f, x) * powf(1.f - x, 1.3f));
                    float r = size * (0.03f + 0.05f * x);
                    if (s) LINE(o, p, r, r, oc, c);
                    o = p;
                    oc = c;
                    V3 q = mul(p, often * 1.6f), sway = fx_noise_push(slow, v3(q.c[0], q.c[1], q.c[2] - scroll * one * 0.5f));
                    p = add(p, mul(unit(add(v3(sway.c[0] * 1.1f * a->wild, sway.c[1] * 1.1f * a->wild, 0.f), v3(0.f, 0.f, 1.f))), high / (float)LONG));
                }
#undef V
            }
#undef U
        }
        for (uint32_t i = 0, some = to_u32(220.f * a->sparks); i < some; i++) {
#define U(k) luck(seed ^ 0x79, i, k)
            float rate = times_of(n, 0.35f + 0.5f * U(0)), t = phase * rate + U(1), age = part_of(t) + off / a->round * rate;
            V3 root = AT(body, strewn(seed ^ strewn(i ^ which_of(t, rate) << 16)) % many), q = mul(root, often * 2.f), sway = fx_noise_push(slow, v3(q.c[0], q.c[1], q.c[2] + age)), at[2];
            float x[2] = {age, mostf(age - 0.025f, 0.f)};
            for (int e = 0; e < 2; e++) at[e] = add(root, add(mul(v3(sway.c[0], sway.c[1], 0.f), size * 2.f * x[e]), v3(0.f, 0.f, size * (2.f + 6.f * U(2)) * mostf(rise, 0.3f) * x[e])));
            float k_ = step(0.f, 0.12f, age) * powf(mostf(1.f - age, 0.f), 0.8f) * (0.4f + 0.6f * (0.5f + 0.5f * sinf(TAU_F * (4.f * age + U(3)))));
            DOT(at[0], at[1], size * (0.018f + 0.05f * p3(U(4))), mul(heat(a->ramp, 0.95f), 2.4f * k_), mul(heat(a->ramp, 0.7f), k_));
#undef U
        }
        PUSH(mem, g.lines, lines);
    }
    mem_close(&own);
    return g;
}
