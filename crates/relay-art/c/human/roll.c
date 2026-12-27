#include <float.h>
#include "human/flesh.h"

enum { STEPS = 4, MOST = 96 };
typedef struct { V3 d; float t; } Seg;
static Seg segment(V3 p, V3 a, V3 b) {
    V3 d = sub(b, a);
    float t = withinf(dot(sub(p, a), d) / mostf(dot(d, d), 1e-12f), 0.f, 1.f);
    return (Seg){sub(p, add(a, mul(d, t))), t};
}

static int64_t held(int64_t x, int64_t lo, int64_t hi) { return x < lo ? lo : x > hi ? hi : x; }
static RollCut cut_at(const Roll *r, int64_t j) {
    int64_t n = (int64_t)r->cuts.n;
    return AT(r->cuts, r->closed ? (j % n + n) % n : held(j, 0, n - 1));
}
static RollCut cut_near(const Roll *r, int64_t j) {
    int64_t n = (int64_t)r->cuts.n;
    if (r->closed || (j >= 0 && j < n) || n < 2) return cut_at(r, j);
    // Past an end as far on as the last was from it, which keeps the end where it is.
    RollCut e = cut_at(r, j < 0 ? 0 : n - 1), i = cut_at(r, j < 0 ? 1 : n - 2);
    return (RollCut){sub(mul(e.a, 2.f), i.a), sub(mul(e.b, 2.f), i.b), mostf(2.f * e.ra - i.ra, 0.f), mostf(2.f * e.rb - i.rb, 0.f)};
}
/// The cut at a place between them, on a smooth line that keeps near each and never has a corner.
static RollCut round_at(const Roll *r, float u) {
    if (!r->closed) u = withinf(u, 0.f, (float)((int64_t)r->cuts.n - 1));
    int64_t i = whole((double)floorf(u + 0.5f));
    float x = u - (float)i;
    RollCut p = cut_near(r, i - 1), q = cut_near(r, i), s = cut_near(r, i + 1), o;
    float a = 0.5f * (0.5f - x) * (0.5f - x), c = 0.5f * (0.5f + x) * (0.5f + x), b = 1.f - a - c;
    for (int k = 0; k < 3; k++) {
        o.a.c[k] = p.a.c[k] * a + q.a.c[k] * b + s.a.c[k] * c;
        o.b.c[k] = p.b.c[k] * a + q.b.c[k] * b + s.b.c[k] * c;
    }
    o.ra = p.ra * a + q.ra * b + s.ra * c;
    o.rb = p.rb * a + q.rb * b + s.rb * c;
    return o;
}
const Roll *roll_new(Mem *m, RollCuts cuts, bool closed, float above, float under) {
    LIST(Roll, One);
    One one = {0};
    PUSH(m, one, (Roll){cuts, closed, above, under, {0}, {0}});
    Roll *r = &AT(one, 0);
    if (!cuts.n) give_up("a roll of nothing");
    size_t lengths = closed ? cuts.n : (cuts.n > 2 ? cuts.n : 2) - 1;
    for (size_t i = 0; i <= lengths * STEPS; i++) PUSH(m, r->fine, round_at(r, (float)i / (float)STEPS));
    for (size_t i = 0; i < lengths; i++) {
        V3 mid = {{0}};
        float most_ = 0.f;
        for (size_t k = 0; k <= STEPS; k++) mid = add(mid, add(AT(r->fine, i * STEPS + k).a, AT(r->fine, i * STEPS + k).b));
        mid = mul(mid, 0.5f / (float)(STEPS + 1));
        for (size_t k = 0; k <= STEPS; k++) {
            const RollCut *c = &AT(r->fine, i * STEPS + k);
            most_ = mostf(most_, mostf(len(sub(c->a, mid)), len(sub(c->b, mid))) + mostf(c->ra, c->rb));
        }
        PUSH(m, r->balls, (Ball){mid, most_});
    }
    return r;
}
float roll_about(const Roll *r, V3 p) {
    float o = FLT_MAX;
    for (size_t i = 0; i < r->balls.n; i++) o = leastf(o, len(sub(p, AT(r->balls, i).at)) - AT(r->balls, i).r);
    return o;
}
OnRoll roll_on(const Roll *r, V3 p) {
    OnRoll o;
    return roll_within(r, p, FLT_MAX, &o) ? o : (OnRoll){FLT_MAX, 0.f, {{0}}, 0.f, {{0.f, 0.f, 1.f}}};
}
bool roll_within(const Roll *r, V3 p, float most_, OnRoll *out) {
    float off[MOST], near[MOST], ups[MOST], first = FLT_MAX;
    size_t at = 0, n = r->balls.n < MOST ? r->balls.n : MOST;
    for (size_t i = 0; i < n; i++) {
        off[i] = len(sub(p, AT(r->balls, i).at)) - AT(r->balls, i).r;
        near[i] = FLT_MAX;
        ups[i] = 0.f;
        if (off[i] < first) { first = off[i]; at = i; }
    }
    if (first > most_) return false;
    // The nearest of all its lengths: one alone would leave a step where two are as near.
    OnRoll best = {FLT_MAX, 0.f, {{0}}, 0.f, {{0}}};
    for (size_t turn = 0; turn <= n; turn++) {
        if (turn && turn - 1 == at) continue;
        size_t i = turn ? turn - 1 : at;
        if (SPOT(off, i) > best.far + 0.36f * best.r) continue;
        const RollCut *fine = SPAN(r->fine, i * STEPS, STEPS + 1);
        for (int k = 0; k < STEPS; k++) {
            const RollCut *c = &fine[k], *e = &fine[k + 1];
            float t = segment(p, lerp(c->a, c->b, 0.6f), lerp(e->a, e->b, 0.6f)).t;
            V3 a = lerp(c->a, e->a, t), b = lerp(c->b, e->b, t);
            float ra = c->ra + (e->ra - c->ra) * t, rb = c->rb + (e->rb - c->rb) * t;
            Seg s = segment(p, a, b);
            // Fuller toward its tip than a straight cone: what hangs is a drop.
            float far = len(s.d) - (ra + (rb - ra) * s.t * (1.6f - 0.6f * s.t));
            if (far < near[i]) { near[i] = far; ups[i] = 1.f - s.t; }
            if (far < best.far) best = (OnRoll){far, 1.f - s.t, sub(a, b), rb, s.d};
        }
    }
    best.out = unit(best.out);
    // How far up it is goes over from one length to the next, for how softly it melts depends on it.
    float wide_ = 0.35f * best.r + 1e-6f, up = 0.f, all = 0.f;
    for (size_t i = 0; i < n; i++) {
        if (!(near[i] < best.far + wide_)) continue;
        float w = 1.f - (near[i] - best.far) / wide_;
        w = w * w;
        up += ups[i] * w;
        all += w;
    }
    if (all > 0.f) best.up = up / all;
    *out = best;
    return true;
}
void roll_smooth(Mem *m, RollCuts cuts, bool closed, size_t times) {
    size_t n = cuts.n;
    RollCuts was = {0};
    SIZED(m, was, n);
    for (size_t t = 0; t < times; t++) {
        copy(was.p, cuts.p, n * sizeof *cuts.p);
        for (size_t i = 0; i < n; i++) {
            if (!closed && (i == 0 || i + 1 == n)) continue;
            const RollCut *p = &AT(was, (i + n - 1) % n), *q = &AT(was, (i + 1) % n);
            RollCut *c = &AT(cuts, i);
            c->a = lerp(c->a, lerp(p->a, q->a, 0.5f), 0.5f);
            c->b = lerp(c->b, lerp(p->b, q->b, 0.5f), 0.5f);
            c->rb = 0.5f * c->rb + 0.25f * (p->rb + q->rb);
        }
    }
}

static int32_t cell_no(float x) { return x >= 2147483648.f ? INT32_MAX : x >= -2147483648.f ? (int32_t)x : x < 0.f ? INT32_MIN : 0; }
static float hash(const uint32_t i[3], uint32_t seed) {
    uint32_t h = seed ^ 0x9e3779b9u;
    for (int k = 0; k < 3; k++) {
        h = (h ^ i[k]) * 0x85ebca6bu;
        h = (h << 13 | h >> 19) * 0xc2b2ae35u;
    }
    h ^= h >> 15;
    return (float)(h * 0x27d4eb2du >> 8) / 8388608.f - 1.f;
}
static inline float mix(float a, float b, float t) { return a + (b - a) * t; }
float roll_lumps(V3 p, uint32_t seed) {
    uint32_t i[3];
    float t[3], at[8];
    for (int k = 0; k < 3; k++) {
        float f = floorf(p.c[k]), x = p.c[k] - f;
        i[k] = (uint32_t)cell_no(f);
        t[k] = x * x * x * (x * (x * 6.f - 15.f) + 10.f);
    }
    for (uint32_t c = 0; c < 8; c++) at[c] = hash((uint32_t[]){i[0] + (c & 1), i[1] + (c >> 1 & 1), i[2] + (c >> 2)}, seed);
    return mix(mix(mix(at[0], at[1], t[0]), mix(at[2], at[3], t[0]), t[1]), mix(mix(at[4], at[5], t[0]), mix(at[6], at[7], t[0]), t[1]), t[2]);
}
float roll_along(const float *v, size_t many, float t) {
    if (many < 2) give_up("a line of one value");
    int64_t n = (int64_t)many - 1;
    float x = withinf(t, 0.f, 1.f) * (float)n;
    int64_t i = (int64_t)place((double)x);
    if (i > n - 1) i = n - 1;
    t = x - (float)i;
    float a = v[held(i - 1, 0, n)], b = v[i], c = v[i + 1], d = v[held(i + 2, 0, n)];
    return 0.5f * (2.f * b + (c - a) * t + (2.f * a - 5.f * b + 4.f * c - d) * t * t + (3.f * b - a - 3.f * c + d) * t * t * t);
}
V3 roll_way(float degrees) {
    float r = to_radians(degrees);
    return unit(v3(sinf(r), -cosf(r), 0.f));
}

// ---- a muscle under the skin
const FleshStrand *strand_new(Mem *m, StrandLine line, float soft) {
    LIST(FleshStrand, One);
    One one = {0};
    PUSH(m, one, (FleshStrand){{0}, soft});
    FleshStrand *s = &AT(one, 0);
    size_t n = line.n;
    for (size_t i = 0; i < n; i++) {
        const StrandAt *l = &AT(line, i);
        V3 way = sub(AT(line, i + 1 < n ? i + 1 : n - 1).at, AT(line, i ? i - 1 : 0).at);
        PUSH(m, s->knots, (StrandKnot){l->at, unit(cross(l->out, way)), l->out, mostf(l->wide, 1e-4f), l->high, mostf(l->deep, 1e-3f)});
    }
    return s;
}
float strand_at(const FleshStrand *s, V3 p) {
    float best = FLT_MAX, t = 0.f;
    size_t i = 0, n = s->knots.n;
    for (size_t k = 0; k + 1 < n; k++) {
        V3 a = AT(s->knots, k).at, b = AT(s->knots, k + 1).at, d = sub(b, a);
        float u = withinf(dot(sub(p, a), d) / mostf(dot(d, d), 1e-12f), 0.f, 1.f);
        V3 v = sub(p, lerp(a, b, u));
        float far = dot(v, v);
        if (far < best) { best = far; i = k; t = u; }
    }
    const StrandKnot *a = &AT(s->knots, i), *b = &AT(s->knots, i + 1);
    V3 v = sub(p, lerp(a->at, b->at, t));
    float wide_ = mix(a->wide, b->wide, t), u = dot(v, unit(lerp(a->side, b->side, t))) / wide_;
    if (fabsf(u) >= 1.f) return 0.f;
    // Past either end it is gone within its own width.
    float past = 0.f;
    if ((t <= 0.f && i == 0) || (t >= 1.f && i + 2 == n)) past = leastf(fabsf(dot(v, unit(sub(b->at, a->at))) / wide_), 1.f);
    // Of the skin it lies under, no lower than that curves away within its width, nor far over it: the other leg is right over this one's
    // inner side.
    float up = dot(v, unit(lerp(a->out, b->out, t))), high = mix(a->high, b->high, t);
    float low = (-up / (wide_ * (0.55f + 0.5f * wide_ / mix(a->deep, b->deep, t))) - 0.6f) / 0.8f;
    float over = (up / (1.2f * wide_ + 2.f * fabsf(high)) - 0.6f) / 0.8f;
    float here = 1.f - withinf(mostf(low, over), 0.f, 1.f);
    return high * powf(1.f - u * u, s->soft) * here * (2.f - here) * powf(1.f - past * past, 1.5f);
}
void strand_curve(const float *rows, size_t n, size_t wide_, float x, float *out) {
    if (n < 2) give_up("a curve of one place");
    x = withinf(x, 0.f, 1.f) * (float)(n - 1);
    int64_t i = (int64_t)place((double)x), last = (int64_t)n - 1;
    if (i > last - 1) i = last - 1;
    float t = x - (float)i;
    const float *a = rows + (size_t)held(i - 1, 0, last) * wide_, *b = rows + (size_t)i * wide_, *c = b + wide_, *d = rows + (size_t)held(i + 2, 0, last) * wide_;
    for (size_t k = 0; k < wide_; k++)
        out[k] = b[k] + 0.5f * t * (c[k] - a[k] + t * (2.f * a[k] - 5.f * b[k] + 4.f * c[k] - d[k] + t * (3.f * (b[k] - c[k]) + d[k] - a[k])));
}
