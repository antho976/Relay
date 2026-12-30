// A ball and what lies over it, seen from its middle.
#include "mimic/in.h"

// ---- small sums
bool mimic_solved(Mem *m, double *a, double *b, size_t n, size_t wide) {
    (void)m;
    for (size_t i = 0; i < n; i++) {
        size_t best = i;
        for (size_t k = i + 1; k < n; k++) if (fabs(a[k * n + i]) > fabs(a[best * n + i])) best = k;
        if (!(fabs(a[best * n + i]) > 1e-12)) return false;
        if (best != i) {
            for (size_t k = 0; k < n; k++) { const double t = a[i * n + k]; a[i * n + k] = a[best * n + k]; a[best * n + k] = t; }
            for (size_t k = 0; k < wide; k++) { const double t = b[i * wide + k]; b[i * wide + k] = b[best * wide + k]; b[best * wide + k] = t; }
        }
        for (size_t r = i + 1; r < n; r++) {
            const double by = a[r * n + i] / a[i * n + i];
            if (by == 0.) continue;
            for (size_t k = i; k < n; k++) a[r * n + k] -= by * a[i * n + k];
            for (size_t k = 0; k < wide; k++) b[r * wide + k] -= by * b[i * wide + k];
        }
    }
    for (size_t i = n; i-- > 0;) for (size_t w = 0; w < wide; w++) {
        double s = b[i * wide + w];
        for (size_t k = i + 1; k < n; k++) s -= a[i * n + k] * b[k * wide + w];
        b[i * wide + w] = s / a[i * n + i];
    }
    return true;
}
bool mimic_ball(V3s at, V3 *mid, float *r) {
    if (at.n < 6) return false;
    V3 lo = at.p[0], hi = at.p[0]; double a[16] = {0}, b[4] = {0};
    for (size_t i = 0; i < at.n; i++) { lo = lower(lo, at.p[i]); hi = upper(hi, at.p[i]); }
    const V3 c = mul(add(lo, hi), 0.5f); const float size = len(sub(hi, lo));
    if (!(size > 0.f) || !(size < 1e6f)) return false;
    for (size_t i = 0; i < at.n; i++) {
        double row[4] = {0., 0., 0., 1.}, s = 0.;
        for (int k = 0; k < 3; k++) { const double x = (double)((at.p[i].c[k] - c.c[k]) / size); row[k] = 2. * x; s += x * x; }
        for (int y = 0; y < 4; y++) { b[y] += row[y] * s; for (int x = 0; x < 4; x++) a[y * 4 + x] += row[y] * row[x]; }
    }
    if (!mimic_solved(NULL, a, b, 4, 1)) return false;
    const double l = b[3] + b[0] * b[0] + b[1] * b[1] + b[2] * b[2];
    if (!(l > 0.) || !(l < 100.)) return false;
    *mid = add(c, mul(v3((float)b[0], (float)b[1], (float)b[2]), size)); *r = (float)sqrt(l) * size;
    return true;
}

// ---- looking out of it
MimicView mimic_view(const MimicEye *e, V3 p) {
    const V3 d = sub(p, e->mid); const float a = dot(d, e->across), h = dot(d, e->ahead), u = dot(d, e->up);
    return (MimicView){asinf(withinf(a / mostf(len(d), 1e-12f), -1.f, 1.f)), atan2f(u, h), len(d)};
}
V3 mimic_way(const MimicEye *e, float across, float up) { return add(mul(add(mul(e->ahead, cosf(up)), mul(e->up, sinf(up))), cosf(across)), mul(e->across, sinf(across))); }
float mimic_round(const MimicEye *e, V3 way) {
    Hit h; float far = 0.f, past = 0.f;
    for (int i = 0; i < 12 && bvh_next(&e->ball, e->mid, way, past, 1.6f * e->r, &h); i++) { far = h.t; past = h.t + 1e-4f * e->r; }
    return far > 0.6f * e->r ? far : e->r;
}
bool mimic_bare(const MimicEye *e, const Bvh *skin, V3 way, float *deep) {
    const float round = mimic_round(e, way); Hit h; float past = 0.f, under = 0.f;
    for (int i = 0; i < 24 && bvh_next(skin, e->mid, way, past, 60.f * e->r, &h); i++) {
        if (h.t > round * 1.0002f) {
            // Far off it is a nose or a brow one looks at, or, seen from its back, the head's other side: that way lies the inside of it.
            const Tri3 t = AT(skin->tris, h.tri);
            if (h.t > 2.6f * e->r && dot(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0])), way) < 0.f) break;
            *deep = 0.f;
            return false;
        }
        if (h.t > 0.5f * round) under = round - h.t;
        past = h.t + 1e-4f * e->r;
    }
    *deep = under;
    return true;
}
bool mimic_seen(const MimicEye *e, const Bvh *skin, V3 way) {
    const V3 p = add(e->mid, mul(way, mimic_round(e, way) + 2e-3f * e->r)), side = cross(e->ahead, e->up);
    // From straight before it, and from where else one stands and looks at a face.
    const V3 from[7] = {way, e->ahead, add(e->ahead, mul(side, 0.6f)), add(e->ahead, mul(side, -0.6f)), add(e->ahead, mul(e->up, 0.35f)), add(e->ahead, mul(e->up, -0.35f)), v3(0.f, -1.f, 0.f)};
    for (int i = 0; i < 7; i++) { const V3 d = unit(from[i]); if (dot(d, way) > 0.2f && !bvh_meets(skin, p, d, 60.f * e->r)) return true; }
    return false;
}
static bool bare(const MimicEye *e, const Bvh *skin, float across, float up) { float deep; return mimic_bare(e, skin, mimic_way(e, across, up), &deep); }
#define DEG 0.017453292f
#define EDGE (76.f * DEG)
/// The open stretch of one column that holds `near` or lies nearest to it, within `most_`.
static bool column(const MimicEye *e, const Bvh *skin, float across, float near, float most_, float *low, float *high) {
    const float step = 2.5f * DEG; float at = FAR_OFF;
    for (int i = 0; i < 64 && step * (float)i <= most_; i++) for (int s = i ? -1 : 1; s <= 1; s += 2) { const float x = near + step * (float)(i * s); if (at == FAR_OFF && fabsf(x) < EDGE && bare(e, skin, across, x)) at = x; }
    if (at == FAR_OFF) return false;
    for (int s = -1; s <= 1; s += 2) {
        float in = at, out = at;
        while (out == in) { const float x = in + step * (float)s; if (fabsf(x) > EDGE) { out = x; break; } if (bare(e, skin, across, x)) in = out = x; else out = x; }
        for (int i = 0; i < 9 && fabsf(out) <= EDGE; i++) { const float x = 0.5f * (in + out); if (bare(e, skin, across, x)) in = x; else out = x; }
        *(s < 0 ? low : high) = in;
    }
    return true;
}
/// As far as it is open to one side: the last place across, and its height there.
static float corner(const MimicEye *e, const Bvh *skin, int s, float *up) {
    const float step = 3.f * DEG; float in = 0.f, mid = 0.f, low, high, wide = 0.f;
    if (!column(e, skin, 0.f, 0.f, 60.f * DEG, &low, &high)) return 0.f;
    mid = 0.5f * (low + high); wide = high - low;
    float out = 0.f;
    for (int i = 1; i < 30; i++) { out = step * (float)(i * s); if (!column(e, skin, out, mid, 0.5f * wide + 2.f * DEG, &low, &high)) break; in = out; mid = 0.5f * (low + high); wide = high - low; }
    for (int i = 0; i < 6; i++) { const float x = 0.5f * (in + out); if (column(e, skin, x, mid, 0.5f * wide + 3.f * DEG, &low, &high)) { in = x; mid = 0.5f * (low + high); wide = high - low; } else out = x; }
    *up = mid;
    return in;
}
bool mimic_lids(MimicEye *e, const Bvh *skin) {
    // Which way it looks: the middle of all that is open, from what looks ahead on.
    V3 ahead = v3(0.f, -1.f, 0.f);
    e->lids = false;
    for (int round = 0; round < 4; round++) {
        V3 sum = mimic_none(); size_t open = 0; float deep; const float near = round ? 0.62f : 0.05f;
        for (int i = 0; i < 1500; i++) {
            const float z = 1.f - 2.f * ((float)i + 0.5f) / 1500.f, a = 2.3999632f * (float)i, c = sqrtf(mostf(1.f - z * z, 0.f)); const V3 way = v3(c * cosf(a), c * sinf(a), z);
            if (dot(way, ahead) < near || way.c[1] > 0.25f || !mimic_bare(e, skin, way, &deep)) continue;
            sum = add(sum, way); open++;
        }
        if (!open) { if (round) break; return false; }
        ahead = unit(sum);
    }
    const float out = e->across.c[0] < 0.f ? -1.f : 1.f;
    V3 side = v3(out, 0.f, 0.f);
    for (int round = 0; round < 2; round++) {
        float up[2];
        e->ahead = ahead; e->across = unit(sub(side, mul(ahead, dot(side, ahead)))); e->up = cross(e->across, ahead);
        if (e->up.c[2] < 0.f) e->up = mul(e->up, -1.f);
        e->from = corner(e, skin, -1, &up[0]); e->to = corner(e, skin, 1, &up[1]);
        if (!(e->to - e->from > 8.f * DEG)) return false;
        if (round) break;
        const V3 a = mimic_way(e, e->from, up[0]), b = mimic_way(e, e->to, up[1]);
        side = sub(b, a); ahead = unit(add(a, b));
    }
    float mid = 0.f, wide = 60.f * DEG; bool lost = false;
    for (int s = 0; s < 2; s++) for (int i = 0; i <= MIMIC_COLS / 2; i++) {
        const int k = MIMIC_COLS / 2 + (s ? i : -i); const float t = (float)k / (float)(MIMIC_COLS - 1), x = e->from + (e->to - e->from) * withinf(t, 0.004f, 0.996f);
        if (!i) { mid = 0.f; wide = 60.f * DEG; }
        float low = mid, high = mid;
        if (column(e, skin, x, mid, 0.5f * wide + 4.f * DEG, &low, &high)) { mid = 0.5f * (low + high); wide = high - low; } else low = high = mid;
        e->low[k] = low; e->high[k] = high;
        lost |= fabsf(low) >= EDGE - 2.f * DEG || fabsf(high) >= EDGE - 2.f * DEG;
    }
    // A corner that runs out into a slit says nothing of where the lids are there: they come together evenly over the last of the way.
    for (int s = 0; s < 2; s++) {
        enum { LAST = 5 }; const int in = s ? MIMIC_COLS - 1 - LAST : LAST, d = s ? 1 : -1; const float mid_ = 0.5f * (e->low[in] + e->high[in]);
        for (int i = 1; i <= LAST; i++) { const float t = 1.f - (float)i / (float)LAST; const int k = in + d * i; e->low[k] = leastf(e->low[k], mid_ + (e->low[in] - mid_) * t); e->high[k] = mostf(e->high[k], mid_ + (e->high[in] - mid_) * t); }
    }
    e->lids = !lost && e->from > -88.f * DEG && e->to < 88.f * DEG;
    return true;
}
void mimic_rims(const MimicEye *e, float across, float *low, float *high) {
    const float x = mimic_01((across - e->from) / mostf(e->to - e->from, 1e-6f)) * (float)(MIMIC_COLS - 1); size_t k = place((double)x); k = k < MIMIC_COLS - 1 ? k : MIMIC_COLS - 2;
    const float t = x - (float)k;
    *low = SPOT(e->low, k) + (SPOT(e->low, k + 1) - SPOT(e->low, k)) * t; *high = SPOT(e->high, k) + (SPOT(e->high, k + 1) - SPOT(e->high, k)) * t;
}
