// What a shoe or a glove is held together and shut with: stitches, laces in their eyelets, straps with buckles, tongues, tabs and cuffs.
// src/rig/fitted/trim.rs in C.
#include "dress/in.h"
#include "dress/fitted.h"

#define TURN 6.28318530717958647692f
#define UP3 v3(0.f, 0.f, 0.f)
/// Two triangles for a face of four corners, looking the way `out` goes.
static void face4(Mem *m, FittedBits *o, uint32_t a, uint32_t b, uint32_t c, uint32_t d, V3 out, FittedOf of) {
    fitted_facing(m, o, (Tri){{a, b, c}}, out, of);
    fitted_facing(m, o, (Tri){{a, c, d}}, out, of);
}

FittedWay fitted_way(Mem *m, FittedSpots at) {
    FittedWay w = {.at = at};
    PUSH(m, w.far, 0.f);
    for (size_t i = 1; i < at.n; i++) { float far = w.far.p[i - 1]; PUSH(m, w.far, far + len(sub(at.p[i].at, at.p[i - 1].at))); }
    return w;
}
float fitted_way_long(const FittedWay *w) { return AT(w->far, w->far.n - 1); }
FittedSpot fitted_way_at(const FittedWay *w, float s) {
    if (w->at.n < 2) return AT(w->at, 0);
    size_t j = 0, hi = w->far.n;
    while (j < hi) { size_t mid = (j + hi) / 2; if (w->far.p[mid] < s) j = mid + 1; else hi = mid; }
    j = j < 1 ? 1 : j > w->at.n - 1 ? w->at.n - 1 : j;
    float a = AT(w->far, j - 1), t = withinf((s - a) / mostf(AT(w->far, j) - a, 1e-9f), 0.f, 1.f);
    FittedSpot p = AT(w->at, j - 1), q = AT(w->at, j);
    return (FittedSpot){lerp(p.at, q.at, t), unit(lerp(p.out, q.out, t))};
}

void fitted_stitches(Mem *m, FittedBits *o, FittedSpots way, float length, float gap, float r, float low) {
    FittedWay w = fitted_way(m, way);
    float many = floorf(fitted_way_long(&w) / (length + gap));
    if (many < 1.f) return;
    float step = fitted_way_long(&w) / many;
    for (size_t i = 0, n = place((double)many); i < n; i++) {
        float s = (float)i * step + gap / 2.f;
        FittedSpot a = fitted_way_at(&w, s), b = fitted_way_at(&w, s + step - gap);
        V3 up = unit(add(a.out, b.out)), side = unit(cross(up, sub(b.at, a.at))), mid = lerp(a.at, b.at, 0.5f), c = add(mid, mul(up, r * 1.1f));
        V3 at[5] = {sub(a.at, mul(up, r * 0.3f)), sub(b.at, mul(up, r * 0.3f)), add(mid, mul(side, r)), sub(mid, mul(side, r)), c};
        uint32_t p[5];
        for (int k = 0; k < 5; k++) p[k] = fitted_point(m, o, at[k], mid, low);
        fitted_facing(m, o, (Tri){{p[0], p[3], p[4]}}, up, FIT_THREAD);
        fitted_facing(m, o, (Tri){{p[3], p[1], p[4]}}, up, FIT_THREAD);
        fitted_facing(m, o, (Tri){{p[1], p[2], p[4]}}, up, FIT_THREAD);
        fitted_facing(m, o, (Tri){{p[2], p[0], p[4]}}, up, FIT_THREAD);
    }
}

static void bank_face(Mem *m, FittedBits *o, const uint32_t v[4], V3 mid, FittedOf of) {
    V3 s = UP3;
    for (int k = 0; k < 4; k++) s = add(s, AT(o->at, v[k]));
    face4(m, o, v[0], v[1], v[2], v[3], sub(mul(s, 0.25f), mid), of);
}
void fitted_bank(Mem *m, FittedBits *o, const V3 hi[4], const V3 lo[4], FittedOf of, V3 by) {
    V3 mid = UP3;
    for (int k = 0; k < 8; k++) mid = add(mid, k < 4 ? hi[k] : lo[k - 4]);
    mid = mul(mid, 1.f / 8.f);
    uint32_t a[4], b[4];
    for (int k = 0; k < 4; k++) a[k] = fitted_point(m, o, hi[k], by, 1.f);
    for (int k = 0; k < 4; k++) b[k] = fitted_point(m, o, lo[k], by, 1.f);
    bank_face(m, o, b, mid, of);
    for (int i = 0; i < 4; i++) { int j = (i + 1) % 4; bank_face(m, o, (uint32_t[4]){a[i], a[j], b[j], b[i]}, mid, of); }
}

void fitted_cord(Mem *m, FittedBits *o, V3s at, float r, size_t sides, FittedOf of, const V3 *hung) {
    if (at.n < 2) return;
    size_t n = at.n;
    V3 up = v3(0.f, 0.f, 1.f);
    uint32_t first = (uint32_t)o->at.n;
    #define ON(i, k) (first + (uint32_t)((i) * sides + (k)))
    for (size_t i = 0; i < n; i++) {
        V3 d = unit(sub(at.p[i + 1 < n ? i + 1 : n - 1], at.p[i ? i - 1 : 0]));
        if (fabsf(dot(up, d)) > 0.97f) up = v3(1.f, 0.f, 0.f);
        // Carried along, so that it does not twist.
        up = unit(sub(up, mul(d, dot(up, d))));
        V3 side = cross(d, up);
        for (size_t k = 0; k < sides; k++) {
            float a = (float)k / (float)sides * TURN, s = sinf(a), c = cosf(a);
            fitted_point(m, o, add(at.p[i], add(mul(up, r * c), mul(side, r * s))), hung ? *hung : at.p[i], 0.f);
        }
    }
    for (size_t i = 0; i + 1 < n; i++) for (size_t k = 0; k < sides; k++) {
        size_t j = (k + 1) % sides;
        fitted_tri(m, o, (Tri){{ON(i, k), ON(i, j), ON(i + 1, j)}}, of, false);
        fitted_tri(m, o, (Tri){{ON(i, k), ON(i + 1, j), ON(i + 1, k)}}, of, false);
    }
    for (size_t k = 1; k + 1 < sides; k++) fitted_facing(m, o, (Tri){{ON(0, 0), ON(0, k), ON(0, k + 1)}}, sub(at.p[0], at.p[1]), of);
    for (size_t k = 1; k + 1 < sides; k++) fitted_facing(m, o, (Tri){{ON(n - 1, 0), ON(n - 1, k), ON(n - 1, k + 1)}}, sub(at.p[n - 1], at.p[n - 2]), of);
    #undef ON
}

static V3 beside(V3 n) { return unit(cross(n, fabsf(n.c[0]) < 0.7f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f))); }
void fitted_eyelet(Mem *m, FittedBits *o, V3 at, V3 n, float r) {
    enum { S = 9 };
    V3 u = beside(n), v = cross(n, u);
    const float ring[4][2] = {{r, -0.1f * r}, {r * 0.86f, 0.26f * r}, {r * 0.58f, 0.24f * r}, {r * 0.5f, -0.05f * r}};
    uint32_t rows[4][S];
    for (int i = 0; i < 4; i++) for (int k = 0; k < S; k++) {
        float a = (float)k / (float)S * TURN, s = sinf(a), c = cosf(a);
        rows[i][k] = fitted_point(m, o, add(at, add(mul(n, ring[i][1]), add(mul(u, ring[i][0] * c), mul(v, ring[i][0] * s)))), at, 0.f);
    }
    for (int i = 0; i < 3; i++) for (int k = 0; k < S; k++) { int j = (k + 1) % S; face4(m, o, rows[i][k], rows[i][j], rows[i + 1][j], rows[i + 1][k], n, FIT_METAL); }
    for (int k = 1; k < S - 1; k++) fitted_facing(m, o, (Tri){{rows[3][0], rows[3][k], rows[3][k + 1]}}, n, FIT_SOLE);
}

void fitted_band(Mem *m, FittedBits *o, float k, const FittedBand *b, FittedOf of, bool stitch) {
    // Across it: its edge, up, over with a slight crown, down.
    enum { A = 7 };
    static const float ACROSS[A][2] = {{-1.f, 0.f}, {-1.f, 0.72f}, {-0.90f, 1.f}, {0.f, 1.08f}, {0.90f, 1.f}, {1.f, 0.72f}, {1.f, 0.f}};
    size_t n = b->ring ? b->many : b->many + 1;
    uint32_t first = (uint32_t)o->at.n;
    #define ROW(i, k) (first + (uint32_t)((i) * A + (k)))
    V3s mid = {0};
    FittedSpots seams[2] = {{0}};
    for (size_t i = 0; i < n; i++) {
        float u = (float)i / (float)b->many;
        FittedSpot c = b->on.at(b->on.of, u, 0.f);
        float half = b->wide.at(b->wide.of, u) / 2.f;
        PUSH(m, mid, add(c.at, mul(c.out, b->high - b->thick * 0.5f)));
        for (int a = 0; a < A; a++) {
            // Its edges follow the surface, or a wide one would stand off or cut in.
            FittedSpot q = b->on.at(b->on.of, u, half * ACROSS[a][0]);
            V3 way = unit(add(mul(c.out, 0.35f), mul(q.out, 0.65f)));
            fitted_point(m, o, add(q.at, mul(way, b->high - b->thick * (1.f - ACROSS[a][1]))), q.at, 0.f);
        }
        if (stitch) for (int s = 0; s < 2; s++) {
            FittedSpot q = b->on.at(b->on.of, u, (s ? 1.f : -1.f) * (half - 0.0022f * k));
            PUSH(m, seams[s], (FittedSpot){add(q.at, mul(q.out, b->high + b->thick * 0.03f)), q.out});
        }
    }
    for (size_t i = 0; i < b->many; i++) {
        size_t c = (i + 1) % n;
        V3 half = lerp(AT(mid, i), AT(mid, c), 0.5f);
        for (int a = 0; a < A - 1; a++) face4(m, o, ROW(i, a), ROW(i, a + 1), ROW(c, a + 1), ROW(c, a), sub(lerp(AT(o->at, ROW(i, a)), AT(o->at, ROW(c, a + 1)), 0.5f), half), of);
    }
    if (!b->ring) for (int e = 0; e < 2; e++) {
        size_t r = e ? n - 1 : 0, s = e ? n - 2 : 1;
        V3 out = sub(AT(o->at, ROW(r, 3)), AT(o->at, ROW(s, 3)));
        for (int a = 1; a < A - 1; a++) fitted_facing(m, o, (Tri){{ROW(r, 0), ROW(r, a), ROW(r, a + 1)}}, out, of);
    }
    #undef ROW
    for (int s = 0; s < 2; s++) {
        if (seams[s].n < 2) continue;
        if (b->ring) { FittedSpot f = seams[s].p[0]; PUSH(m, seams[s], f); }
        fitted_stitches(m, o, seams[s], 0.0030f * k, 0.0014f * k, 0.00045f * k, 0.f);
    }
}

static float rounded(float x) { return copysignf(1.f, x) * powf(fabsf(x), 0.42f); }
void fitted_buckle(Mem *m, FittedBits *o, V3 at, V3 along, V3 out, float wide_, float length, float r) {
    V3 up = unit(cross(out, along));
    along = unit(cross(up, out));
    // A rounded square, sixteen points round, each a square section with its corners off.
    static const float SEC[5][2] = {{1.f, 0.f}, {0.5f, 0.9f}, {-0.5f, 0.9f}, {-1.f, 0.f}, {0.f, -0.9f}};
    V3 ring[16];
    uint32_t rows[16][5];
    for (int i = 0; i < 16; i++) {
        float a = ((float)i + 0.5f) / 16.f * TURN, s = sinf(a), c = cosf(a);
        ring[i] = add(mul(along, length / 2.f * rounded(c)), mul(up, wide_ / 2.f * rounded(s)));
        V3 n = unit(add(mul(along, c), mul(up, s)));
        for (int k = 0; k < 5; k++) rows[i][k] = fitted_point(m, o, add(at, add(ring[i], add(mul(n, r * SEC[k][0]), mul(out, r * SEC[k][1])))), at, 0.f);
    }
    for (int i = 0; i < 16; i++) {
        const uint32_t *a = rows[i], *b = rows[(i + 1) % 16];
        V3 mid = add(at, lerp(ring[i], ring[(i + 1) % 16], 0.5f));
        for (int k = 0; k < 5; k++) {
            int j = (k + 1) % 5;
            V3 c = mul(add(add(AT(o->at, a[k]), AT(o->at, a[j])), add(AT(o->at, b[k]), AT(o->at, b[j]))), 0.25f);
            face4(m, o, a[k], a[j], b[j], b[k], sub(c, mid), FIT_METAL);
        }
    }
    // Its tongue, from the bar behind over the strap to the bar in front.
    V3 from = add(at, add(mul(along, -length * 0.45f), mul(out, r * 0.6f))), to = add(at, add(mul(along, length * 0.52f), mul(out, r * 1.5f)));
    V3s line = {0};
    PUSH(m, line, from);
    PUSH(m, line, add(lerp(from, to, 0.5f), mul(out, r * 0.7f)));
    PUSH(m, line, to);
    fitted_cord(m, o, line, r * 0.72f, 5, FIT_METAL, &at);
}

void fitted_leaf(Mem *mem, FittedBits *o, FittedLeafOn at, size_t m, size_t n, float thick, FittedOf of) {
    uint32_t first = (uint32_t)o->at.n;
    #define ID(i, j) ((j) * (m + 1) + (i))
    #define BOTH(side, id) (first + 2 * (uint32_t)(id) + (side))        // the two sides' points by turns
    for (size_t j = 0; j <= n; j++) for (size_t i = 0; i <= m; i++) {
        float u = (float)i / (float)m * 2.f - 1.f, v = (float)j / (float)n;
        FittedLeaf l = at.at(at.of, u, v);
        // Thinner at its rim, so that this is round.
        float t = thick * (1.f - 0.55f * mostf(fitted_ease((fabsf(u) - 0.8f) / 0.2f), fitted_ease((v - 0.88f) / 0.12f)));
        fitted_point(mem, o, add(l.at, mul(l.out, t / 2.f)), l.by, 0.f);
        fitted_point(mem, o, sub(l.at, mul(l.out, t / 2.f)), l.by, 0.f);
    }
    for (size_t j = 0; j < n; j++) for (size_t i = 0; i < m; i++) for (uint32_t s = 0; s < 2; s++) {
        V3 out = sub(AT(o->at, BOTH(s, ID(i, j))), AT(o->at, BOTH(1 - s, ID(i, j))));
        face4(mem, o, BOTH(s, ID(i, j)), BOTH(s, ID(i + 1, j)), BOTH(s, ID(i + 1, j + 1)), BOTH(s, ID(i, j + 1)), out, of);
    }
    Ats rim = {0};
    for (size_t i = 0; i <= m; i++) PUSH(mem, rim, ID(i, 0));
    for (size_t j = 1; j <= n; j++) PUSH(mem, rim, ID(m, j));
    for (size_t i = m; i-- > 0;) PUSH(mem, rim, ID(i, n));
    for (size_t j = n; j-- > 1;) PUSH(mem, rim, ID(0, j));
    V3 mid = lerp(AT(o->at, BOTH(0, ID(m / 2, n / 2))), AT(o->at, BOTH(1, ID(m / 2, n / 2))), 0.5f);
    for (size_t i = 0; i < rim.n; i++) {
        size_t a = rim.p[i], b = rim.p[(i + 1) % rim.n];
        face4(mem, o, BOTH(0, a), BOTH(0, b), BOTH(1, b), BOTH(1, a), sub(AT(o->at, BOTH(0, a)), mid), of);
    }
    #undef ID
    #undef BOTH
}

/// A hole punched in leather: a small dark round.
static void hole(Mem *m, FittedBits *o, V3 at, V3 n, float r) {
    V3 u = beside(n), v = cross(n, u);
    uint32_t ring[6];
    for (int i = 0; i < 6; i++) { float a = (float)i / 6.f * TURN, s = sinf(a), c = cosf(a); ring[i] = fitted_point(m, o, add(at, add(mul(u, r * c), mul(v, r * s))), at, 0.f); }
    for (int i = 1; i < 5; i++) fitted_facing(m, o, (Tri){{ring[0], ring[i], ring[i + 1]}}, n, FIT_SOLE);
}
typedef struct { const FittedTrack *t; float k, wide; } Strapped;
static float far_on(const Strapped *s, float d) { return s->t->shut + d * s->k / s->t->length; }
static FittedSpot strap_on(const Strapped *s, float u, float x) { return s->t->on.at(s->t->on.of, u, x); }
static float strap_wide(const void *of, float u) { (void)u; return ((const Strapped *)of)->wide; }
static FittedSpot tail_on(const void *of, float u, float x) { const Strapped *s = of; return strap_on(s, s->t->shut + (far_on(s, -0.052f) - s->t->shut) * u, x); }
static float tip_wide(const void *of, float u) { return ((const Strapped *)of)->wide * 0.90f * (1.f - fitted_ease((u - 0.80f) / 0.20f) * 0.62f); }
static FittedSpot keep_on(const void *of, float u, float x) { const Strapped *s = of; return strap_on(s, far_on(s, -0.021f + x / s->k), (u - 0.5f) * (s->wide + 0.0045f * s->k)); }
static float keep_wide(const void *of, float u) { (void)u; return 0.0062f * ((const Strapped *)of)->k; }
void fitted_strap(Mem *m, FittedBits *o, float k, const FittedTrack *t, float wide_, float high, bool buckled, bool stitch) {
    Strapped s = {t, k, wide_};
    size_t many = place((double)(t->length / (0.0090f * k)));
    fitted_band(m, o, k, &(FittedBand){t->on, {&s, strap_wide}, high, high + 0.0004f * k, many < 8 ? 8 : many > 60 ? 60 : many, t->ring}, FIT_TRIM, stitch);
    if (!buckled) return;
    // The buckle, on the outer side a little ahead, and the strap's end through it.
    fitted_band(m, o, k, &(FittedBand){{&s, tail_on}, {&s, tip_wide}, high + 0.0024f * k, 0.0024f * k, 9, false}, FIT_TRIM, stitch);
    FittedSpot p = strap_on(&s, t->shut, 0.f);
    V3 along = unit(sub(strap_on(&s, far_on(&s, -0.004f), 0.f).at, strap_on(&s, far_on(&s, 0.004f), 0.f).at));
    fitted_buckle(m, o, add(p.at, mul(p.out, high + 0.0021f * k)), along, p.out, wide_ + 0.0072f * k, 0.0190f * k, 0.0016f * k);
    // A loop of the same leather that keeps the end down.
    fitted_band(m, o, k, &(FittedBand){{&s, keep_on}, {&s, keep_wide}, high + 0.0040f * k, 0.0044f * k, 5, false}, FIT_TRIM, false);
    for (int i = 0; i < 3; i++) { p = tail_on(&s, 0.52f + 0.15f * (float)i, 0.f); hole(m, o, add(p.at, mul(p.out, high + 0.0026f * k)), p.out, 0.0011f * k); }
}

float fitted_turn(V2s e, float u) {
    float want = u * AT(e, e.n - 1).c[0];
    size_t j = 0, hi = e.n;
    while (j < hi) { size_t mid = (j + hi) / 2; if (e.p[mid].c[0] < want) j = mid + 1; else hi = mid; }
    j = j < 1 ? 1 : j > e.n - 1 ? e.n - 1 : j;
    V2 a = AT(e, j - 1), b = AT(e, j);
    return a.c[1] + (b.c[1] - a.c[1]) * (want - a.c[0]) / mostf(b.c[0] - a.c[0], 1e-9f);
}
