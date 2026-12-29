// A middle line through a recipe's points, drawn finely, with a frame at each place that turns no more about the line than it must.
#include "serpent/serpent.h"

static V3 near_(D3 p) { return v3((float)p.c[0], (float)p.c[1], (float)p.c[2]); }
/// Of four points, the curve between the middle two, each stretch by the root of its length: no loops where they lie unevenly.
static V3 between(const V3 p[4], float x) {
    float t[4] = {0.f};
    for (int i = 1; i < 4; i++) t[i] = t[i - 1] + mostf(sqrtf(len(sub(p[i], p[i - 1]))), 1e-5f);
    const float u = t[1] + (t[2] - t[1]) * x;
#define MIX(a, b, i, j) lerp(a, b, (u - t[i]) / (t[j] - t[i]))
    const V3 a = MIX(p[0], p[1], 0, 1), b = MIX(p[1], p[2], 1, 2), c = MIX(p[2], p[3], 2, 3), d = MIX(a, b, 0, 2), e = MIX(b, c, 1, 3);
    return MIX(d, e, 1, 2);
#undef MIX
}
SerpentLine serpent_line(Mem *m, D3s through, V3 up, size_t fine) {
    SerpentLine o = {0}; V3s p = {0}, all = {0};
    for (size_t i = 0; i < through.n; i++) { const V3 q = near_(through.p[i]); if (!p.n || len(sub(q, p.p[p.n - 1])) > 1e-6f) PUSH(m, p, q); }
    if (!p.n) PUSH(m, p, v3(0.f, 0.f, 0.f));
    if (p.n == 1) PUSH(m, p, add(p.p[0], v3(0.f, 0.f, 1e-3f)));
    const size_t each = fine / (p.n - 1) + 2;
    for (size_t i = 0; i + 1 < p.n; i++) {
        const V3 four[4] = {i ? p.p[i - 1] : sub(mul(p.p[0], 2.f), p.p[1]), p.p[i], p.p[i + 1], i + 2 < p.n ? p.p[i + 2] : sub(mul(p.p[i + 1], 2.f), p.p[i])};
        for (size_t k = 0; k < each; k++) PUSH(m, all, between(four, (float)k / (float)each));
    }
    PUSH(m, all, p.p[p.n - 1]);
    for (size_t i = 0; i < all.n; i++) {
        SerpentAt f = {.at = all.p[i], .way = unit(sub(all.p[i + 1 < all.n ? i + 1 : i], all.p[i ? i - 1 : 0]))};
        // The up of the place before, leant as the line leans.
        V3 u = i ? o.p.p[i - 1].up : up;
        u = sub(u, mul(f.way, dot(u, f.way)));
        if (len(u) < 1e-4f) { u = fabsf(f.way.c[1]) < .9f ? v3(0.f, 1.f, 0.f) : v3(0.f, 0.f, 1.f); u = sub(u, mul(f.way, dot(u, f.way))); }
        f.up = unit(u);
        f.side = cross(f.up, f.way);                        // a nose to the front and a back up have the left at +X
        PUSH(m, o.p, f);
        PUSH(m, o.far, i ? o.far.p[i - 1] + len(sub(all.p[i], all.p[i - 1])) : 0.f);
    }
    o.long_ = o.far.p[o.far.n - 1];
    return o;
}
SerpentAt serpent_on(const SerpentLine *l, float far) {
    size_t lo = 0, hi = l->far.n - 1;
    if (!(far > 0.f)) return AT(l->p, 0);
    if (far >= l->long_) return AT(l->p, hi);
    while (hi - lo > 1) { const size_t k = (lo + hi) / 2; if (l->far.p[k] <= far) lo = k; else hi = k; }
    const SerpentAt *a = &l->p.p[lo], *b = &l->p.p[hi];
    const float t = (far - l->far.p[lo]) / mostf(l->far.p[hi] - l->far.p[lo], 1e-12f);
    SerpentAt o = {.at = lerp(a->at, b->at, t), .way = unit(lerp(a->way, b->way, t))};
    const V3 u = lerp(a->up, b->up, t);
    o.up = unit(sub(u, mul(o.way, dot(u, o.way))));
    o.side = cross(o.up, o.way);
    return o;
}
float serpent_nearest(const SerpentLine *l, V3 p, float *off) {
    float best = 3e38f, at = 0.f;
    for (size_t i = 0; i + 1 < l->p.n; i++) {
        const V3 a = l->p.p[i].at, ab = sub(l->p.p[i + 1].at, a), ap = sub(p, a);
        const float t = withinf(dot(ap, ab) / mostf(dot(ab, ab), 1e-20f), 0.f, 1.f); const V3 d = sub(ap, mul(ab, t)); const float s = dot(d, d);
        if (s < best) { best = s; at = l->far.p[i] + (l->far.p[i + 1] - l->far.p[i]) * t; }
    }
    if (off) *off = sqrtf(best);
    return at;
}
