// The C of src/fx/curve.rs.
#include "fx/in.h"

enum { TWICE = CURVE * 2 };
/// A place of what is gone through, or as far beyond an end as the next one is before it.
static V3 beyond(const V3 *p, size_t n, ptrdiff_t k) {
    return k < 0 ? sub(mul(p[0], 2.f), p[1]) : (size_t)k >= n ? sub(mul(p[n - 1], 2.f), p[n - 2]) : p[k];
}
/// Through each place, its slope there that of the line between those beside it.
static V3 smooth(const V3 *p, size_t n, float t) {
    float x = t * (float)(n - 1);
    size_t i = whole_of(x);
    i = i < n - 2 ? i : n - 2;
    float f = x - (float)i;
    V3 a = beyond(p, n, (ptrdiff_t)i - 1), b = beyond(p, n, (ptrdiff_t)i), c = beyond(p, n, (ptrdiff_t)i + 1), d = beyond(p, n, (ptrdiff_t)i + 2), o;
    // Evenly even where some places are close and others far apart.
    float l0 = mostf(len(sub(b, a)), 1e-6f), l1 = mostf(len(sub(c, b)), 1e-6f), l2 = mostf(len(sub(d, c)), 1e-6f), f2 = f * f, f3 = f * f * f;
    for (int k = 0; k < 3; k++) {
        float m1 = ((b.c[k] - a.c[k]) / l0 * l1 + (c.c[k] - b.c[k]) / l1 * l0) / (l0 + l1) * l1;
        float m2 = ((c.c[k] - b.c[k]) / l1 * l2 + (d.c[k] - c.c[k]) / l2 * l1) / (l1 + l2) * l1;
        o.c[k] = b.c[k] * (2.f * f3 - 3.f * f2 + 1.f) + m1 * (f3 - 2.f * f2 + f) + c.c[k] * (3.f * f2 - 2.f * f3) + m2 * (f3 - f2);
    }
    return o;
}
static V3 along_at(const Curve *c, size_t i) { return unit(sub(c->at[i < CURVE ? i + 1 : CURVE], c->at[i ? i - 1 : 0])); }

void fx_curve(const V3 *places, size_t many, float bend, Curve *out) {
    Mem own;
    mem_open(&own);
    V3s p = {0};
    for (size_t i = 0; i < many; i++) if (!p.n || !(len(sub(places[i], AT(p, p.n - 1))) < 1e-6f)) PUSH(&own, p, places[i]);
    if (p.n < 2) {
        if (!p.n) PUSH(&own, p, NOUGHT);
        PUSH(&own, p, add(AT(p, 0), v3(0.f, 0.f, -1e-3f)));
    }
    float straight = len(sub(AT(p, p.n - 1), AT(p, 0))), sums[TWICE + 1];
    V3 fine[TWICE + 1];
    for (int i = 0; i <= TWICE; i++) {
        float t = (float)i / (float)TWICE;
        fine[i] = smooth(p.p, p.n, t);
        fine[i].c[2] = fine[i].c[2] - bend * straight * 4.f * t * (1.f - t);
    }
    mem_close(&own);
    // The same at even steps of its length.
    sums[0] = 0.f;
    for (int i = 0; i < TWICE; i++) sums[i + 1] = sums[i] + len(sub(fine[i + 1], fine[i]));
    out->along = mostf(sums[TWICE], 1e-6f);
    for (int i = 0; i <= CURVE; i++) {
        float s = out->along * (float)i / (float)CURVE;
        int lo = 0, hi = TWICE + 1;
        while (lo < hi) { int m = (lo + hi) / 2; if (sums[m] < s) lo = m + 1; else hi = m; }
        int k = lo < 1 ? 1 : lo > TWICE ? TWICE : lo;
        float f = withinf((s - sums[k - 1]) / mostf(sums[k] - sums[k - 1], 1e-12f), 0.f, 1.f);
        out->at[i] = add(fine[k - 1], mul(sub(fine[k], fine[k - 1]), f));
    }
    V3 u = beside(along_at(out, 0));
    for (size_t i = 0; i <= CURVE; i++) {
        V3 t = along_at(out, i), v = sub(u, mul(t, dot(u, t)));
        u = len(v) > 1e-4f ? unit(v) : beside(t);
        out->ways[i][0] = t;
        out->ways[i][1] = u;
        out->ways[i][2] = cross(t, u);
    }
}
static size_t spot_of(float s, float *f) {
    float x = withinf(s, 0.f, 1.f) * (float)CURVE;
    size_t i = whole_of(x);
    i = i < CURVE - 1 ? i : CURVE - 1;
    *f = x - (float)i;
    return i;
}
V3 fx_curve_at(const Curve *c, float s, V3 ways[3]) {
    float f;
    size_t i = spot_of(s, &f);
    if (ways) memcpy(ways, c->ways[f < 0.5f ? i : i + 1], sizeof c->ways[0]);
    return add(c->at[i], mul(sub(c->at[i + 1], c->at[i]), f));
}
V3 fx_curve_beside(const Curve *c, float s, float x, float y) {
    float f;
    size_t i = spot_of(s, &f);
    const V3 *w = c->ways[i], *z = c->ways[i + 1];
    V3 p = add(c->at[i], mul(sub(c->at[i + 1], c->at[i]), f));
    for (int k = 0; k < 3; k++) p.c[k] = p.c[k] + (w[1].c[k] + (z[1].c[k] - w[1].c[k]) * f) * x + (w[2].c[k] + (z[2].c[k] - w[2].c[k]) * f) * y;
    return p;
}
