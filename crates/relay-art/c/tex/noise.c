// Patterns by code: src/tex/noise.rs in C, where it is told what each is and why it is done so.
#include <string.h>
#include "tex/eight.h"
#include "tex/noise.h"

typedef struct { F8 c[3]; } P8;        // eight places

HOT int32_t around(int32_t x, int32_t n) {
    if (n <= 0) return x;
    int32_t r = x % n;
    return r < 0 ? r + n : r;
}
HOT int32_t whole(float x, float *part) {
    int32_t i = to_i32(x);
    i = plus(i, -((float)i > x));
    *part = x - (float)i;
    return i;
}
/// `whole` of eight.
HOT void whole8(const F8 *x, U8 *i, F8 *part) {
    U8 in = (U8)(*x >= -2147483648.f) & (U8)(*x < 2147483648.f);
    U8 w = (U8)__builtin_convertvector((F8)((U8)*x & in), I8) | ((U8)(*x >= 2147483648.f) & 0x7fffffffu) | ((U8)(*x < -2147483648.f) & 0x80000000u);
    w += (U8)(__builtin_convertvector((I8)w, F8) > *x);
    *i = w;
    *part = *x - __builtin_convertvector((I8)w, F8);
}
/// The same for places within four million cells, sooner.
HOT void down8(const F8 *x, U8 *i, F8 *part) {
    const float BIG = 12582912.f;
    U8 w = (U8)(*x + BIG) - 0x4b400000u;
    w += (U8)(__builtin_convertvector((I8)w, F8) > *x);
    *i = w;
    *part = *x - __builtin_convertvector((I8)w, F8);
}
HOT void mix8(U8 *h) {
    U8 a = *h;
    a ^= a >> 15; a *= 0x2c1b3c6du;
    a ^= a >> 12; a *= 0x297a2d39u;
    *h = a ^ a >> 15;
}
HOT float fade(float t) { return t * t * t * (t * (t * 6.f - 15.f) + 10.f); }
HOT float between(float a, float b, float t) { return a + (b - a) * t; }

HOT float corner(uint32_t h, float x, float y, float z) {
    h &= 15;
    float a = h < 8 ? x : y, b = h < 4 ? y : h == 12 || h == 14 ? x : z;
    return (h & 1 ? -a : a) + (h & 2 ? -b : b);
}
float noise_smooth(V3 p, uint32_t seed, Wrap w) {
    float f[3], ease[3], g[8];
    int32_t i[3];
    for (int k = 0; k < 3; k++) { i[k] = whole(p.c[k], &f[k]); ease[k] = fade(f[k]); }
    for (int c = 0; c < 8; c++) {
        int o[3] = {c & 1, c >> 1 & 1, c >> 2};
        uint32_t h = noise_hash(around(plus(i[0], o[0]), w.n[0]), around(plus(i[1], o[1]), w.n[1]), around(plus(i[2], o[2]), w.n[2]), seed);
        g[c] = corner(h, f[0] - (float)o[0], f[1] - (float)o[1], f[2] - (float)o[2]);
    }
    float a = between(between(g[0], g[1], ease[0]), between(g[2], g[3], ease[0]), ease[1]);
    float b = between(between(g[4], g[5], ease[0]), between(g[6], g[7], ease[0]), ease[1]);
    return between(a, b, ease[2]);
}

/// Between eight corners' numbers.
HOT void blend(const F8 g[8], const F8 e[3], F8 *out) {
    F8 a = g[0] + (g[1] - g[0]) * e[0], b = g[2] + (g[3] - g[2]) * e[0], c = g[4] + (g[5] - g[4]) * e[0], d = g[6] + (g[7] - g[6]) * e[0];
    F8 u = a + (b - a) * e[1], v = c + (d - c) * e[1];
    *out = u + (v - u) * e[2];
}
/// The twelve ways of Perlin's: x or y, then y, x or z, each with a sign of its own. Picked by bits, with no branch.
HOT void corner8(const U8 *hash, const F8 *x, const F8 *y, const F8 *z, F8 *out) {
    U8 h = *hash & 15;
    F8 a = PICK(h < 8, *x, *y), b = PICK(h < 4, *y, PICK((h & 13) == 12, *x, *z));
    *out = (F8)((U8)a ^ (h & 1) << 31) + (F8)((U8)b ^ (h & 2) << 30);
}
static const uint32_t BY[3] = {0x8da6b343u, 0xd8163841u, 0xcb1ab31fu};

/// `noise_smooth` at eight places.
HOT void smooth8(const P8 *p, uint32_t seed, Wrap w, F8 *out) {
    F8 t[3], ease[3], g[8];
    U8 ends[3][2];
    for (int k = 0; k < 3; k++) {
        U8 at;
        whole8(&p->c[k], &at, &t[k]);
        F8 f = t[k];
        ease[k] = f * f * f * (f * (f * 6.f - 15.f) + 10.f);
        if (w.n[k] > 0) {
            for (uint32_t e = 0; e < 2; e++) for (int l = 0; l < LANES; l++) ends[k][e][l] = (uint32_t)around((int32_t)(at[l] + e), w.n[k]) * BY[k];
        } else {
            ends[k][0] = at * BY[k];
            ends[k][1] = ends[k][0] + BY[k];
        }
    }
    seed *= 0x9e3779b9u;
    for (int c = 0; c < 8; c++) {
        int i = c & 1, j = c >> 1 & 1, k = c >> 2;
        U8 h = ends[0][i] ^ ends[1][j] ^ ends[2][k] ^ seed;
        mix8(&h);
        F8 x = t[0] - (float)i, y = t[1] - (float)j, z = t[2] - (float)k;
        corner8(&h, &x, &y, &z, &g[c]);
    }
    blend(g, ease, out);
}

/// Eight places from `from` on; past the end they are nowhere, and nobody asks what is found there.
HOT void eight(const V3 *p, size_t from, size_t n, P8 *out) {
    if (n - from >= LANES) {
        p += from;
        for (int k = 0; k < 3; k++) out->c[k] = (F8){p[0].c[k], p[1].c[k], p[2].c[k], p[3].c[k], p[4].c[k], p[5].c[k], p[6].c[k], p[7].c[k]};
        return;
    }
    *out = (P8){0};
    for (size_t l = 0; l < n - from; l++) for (int k = 0; k < 3; k++) out->c[k][l] = p[from + l].c[k];
}
HOT void put(const F8 *v, float *out, size_t from, size_t n) {
    if (n - from >= LANES) { memcpy(out + from, v, sizeof *v); return; }
    for (size_t l = 0; l < n - from; l++) out[from + l] = (*v)[l];
}

HOT void noise_smooth_all_body(V3s p, uint32_t seed, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n);
    for (size_t i = 0; i < p.n; i += LANES) { P8 q; F8 v; eight(p.p, i, p.n, &q); smooth8(&q, seed, w, &v); put(&v, o, i, p.n); }
}
TWICE(noise_smooth_all, (V3s p, uint32_t seed, Wrap w, Floats out), (p, seed, w, out))

HOT void noise_fbm_body(V3s p, uint32_t octaves, uint32_t seed, Wrap wrap, Floats out) {
    float *o = SPAN(out, 0, p.n);
    if (!octaves) octaves = 1;
    for (size_t i = 0; i < p.n; i += LANES) {
        P8 q;
        eight(p.p, i, p.n, &q);
        F8 sum = {0};
        float all = 0.f, by = 1.f, size = 1.f;
        Wrap w = wrap;
        for (uint32_t k = 0; k < octaves; k++) {
            P8 at = {{q.c[0] * size, q.c[1] * size, q.c[2] * size}};
            F8 v;
            smooth8(&at, seed + k * 131, w, &v);
            sum += by * v;
            all += by;
            by *= 0.5f;
            size *= 2.f;
            for (int a = 0; a < 3; a++) w.n[a] = times(w.n[a], 2);
        }
        // Layers seldom peak together: made as strong as one.
        F8 v = sum / all * 1.5f;
        put(&v, o, i, p.n);
    }
}
TWICE(noise_fbm, (V3s p, uint32_t octaves, uint32_t seed, Wrap w, Floats out), (p, octaves, seed, w, out))

// ------------------------------------------------------------------ noise with no grid in it

static const int32_t TURNS[NOISE_MOST][2] = {{1, 0}, {2, 1}, {2, -3}, {7, 4}, {9, 13}, {31, -9}, {41, 49}, {120, -45}, {200, 160}, {500, -110}, {700, 747}, {1990, 480}};
static const float WAYS[4][3][3] = {
    {{0.733398f, -0.514974f, -0.443766f}, {0.319900f, 0.837438f, -0.443127f}, {0.599826f, 0.183028f, 0.778916f}},
    {{0.822165f, -0.035041f, 0.568169f}, {0.477324f, 0.586281f, -0.654550f}, {-0.310171f, 0.809350f, 0.498746f}},
    {{-0.278824f, -0.838829f, 0.467571f}, {0.152213f, 0.442124f, 0.883944f}, {-0.948203f, 0.317635f, 0.004406f}},
    {{-0.565291f, -0.545112f, 0.619112f}, {0.114298f, -0.795058f, -0.595666f}, {0.816935f, -0.265962f, 0.511744f}},
};
static const float RMS = 0.27f;

/// What is left of `k` over whole `n`s, with no division; `by` is 1 / n.
HOT void left8(U8 *k, int32_t n, float by) {
    F8 q = __builtin_convertvector((I8)*k, F8) * by, none;
    U8 d, m = ALL8U((uint32_t)n);
    down8(&q, &d, &none);
    U8 r = *k - d * m;
    r += m & (U8)((I8)r >> 31);
    *k = r - (m & (U8)((I8)(m - 1u - r) >> 31));
}

/// One layer of `noise_rich` at eight places, or `many` of them that share their grid: turned and moved, so that neither the
/// grid nor its flat places lie over another layer's.
HOT void layer8(const P8 *p, uint32_t k, uint32_t seed, Wrap w, int many, F8 *out) {
    seed += k * 131;
    float off[3], by = (float)(1u << k);
    for (uint32_t a = 0; a < 3; a++) off[a] = 0.11f + 0.78f * noise_unit(noise_mix(seed ^ (a + 1) * 0x9e3779b9u));
    bool tile = w.n[0] > 0 || w.n[1] > 0;
    int32_t a = TURNS[k][0], b = TURNS[k][1];
    float m[3][3] = {{(float)a, -(float)b, 0.f}, {(float)b, (float)a, 0.f}, {0.f, 0.f, by}};
    if (!tile) for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) m[r][c] = WAYS[k % 4][r][c] * by;
    U8 at[3];
    F8 t[3], ease[3], g[3][8];
    for (int c = 0; c < 3; c++) {
        F8 q = p->c[0] * m[c][0] + p->c[1] * m[c][1] + p->c[2] * m[c][2] + off[c], f;
        down8(&q, &at[c], &f);
        t[c] = f;
        ease[c] = f * f * f * (f * (f * 6.f - 15.f) + 10.f);
    }
    int32_t all = a * a + b * b, nx = times(all, w.n[0] > 1 ? w.n[0] : 1), ny = times(all, w.n[1] > 1 ? w.n[1] : 1);
    float bx = 1.f / (float)nx, bz = 1.f / (float)ny;
    seed *= 0x9e3779b9u;
    for (uint32_t c = 0; c < 4; c++) {
        uint32_t i = c & 1, j = c >> 1;
        U8 x = at[0] + i, y = at[1] + j;
        if (tile) {
            U8 u = (uint32_t)a * x + (uint32_t)b * y, v = (uint32_t)a * y - (uint32_t)b * x;
            left8(&u, nx, bx);
            left8(&v, ny, bz);
            x = u; y = v;
        }
        U8 h = x * BY[0] ^ y * BY[1] ^ seed;
        for (uint32_t d = 0; d < 2; d++) {
            U8 n = h ^ (at[2] + d) * BY[2];
            mix8(&n);
            F8 dx = t[0] - (float)i, dy = t[1] - (float)j, dz = t[2] - (float)d;
            for (int o = 0; o < many; o++) { U8 own = n >> (5 * o); corner8(&own, &dx, &dy, &dz, &g[o][c + 4 * d]); }
        }
    }
    for (int o = 0; o < many; o++) blend(g[o], ease, &out[o]);
}

/// Places moved about by the warp.
HOT void moved(const Rich *r, P8 *p, Wrap w) {
    if (r->warp <= 0.f) return;
    uint32_t seed = r->seed ^ 0x5bd1e995u;
    F8 a[3], b[3];
    layer8(p, 0, seed, w, 3, a);
    layer8(p, 1, seed, w, 3, b);
    for (int k = 0; k < 3; k++) p->c[k] += (a[k] + 0.5f * b[k]) * r->warp;
}
HOT void noise_places_body(V3s p, Rich r, Wrap w, V3s out) {
    V3 *o = SPAN(out, 0, p.n);
    for (size_t i = 0; i < p.n; i += LANES) {
        P8 q;
        eight(p.p, i, p.n, &q);
        moved(&r, &q, w);
        for (size_t l = 0; l < LANES && i + l < p.n; l++) o[i + l] = v3(q.c[0][l], q.c[1][l], q.c[2][l]);
    }
}
TWICE(noise_places, (V3s p, Rich r, Wrap w, V3s out), (p, r, w, out))

HOT void noise_rich_body(V3s p, Rich r, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n);
    // Layers' strengths; what is too fine to show is its own middle, 0, and does not make the rest louder.
    uint32_t n = r.octaves < 1 ? 1 : r.octaves > NOISE_MOST ? NOISE_MOST : r.octaves;
    float by[NOISE_MOST], all = -0.f;
    for (uint32_t k = 0; k < n; k++) {
        float v = 1.f, x = r.gain;
        for (uint32_t e = k; ; x *= x) { if (e & 1) v *= x; e >>= 1; if (!e) break; }
        by[k] = v;
        all += v * v;
    }
    all = sqrtf(all) * RMS;
    for (uint32_t k = 0; k < n; k++) by[k] = by[k] * fwithin(1.f / ((float)(1u << k) * at_least(r.px, 1e-9f)) - 1.6f, 0.f, 1.f) / all;
    for (size_t i = 0; i < p.n; i += LANES) {
        P8 q;
        eight(p.p, i, p.n, &q);
        moved(&r, &q, w);
        F8 sum = {0};
        for (uint32_t k = 0; k < n; k++) if (by[k] > 0.f) { F8 v; layer8(&q, k, r.seed, w, 1, &v); sum += by[k] * v; }
        put(&sum, o, i, p.n);
    }
}
TWICE(noise_rich, (V3s p, Rich r, Wrap w, Floats out), (p, r, w, out))

// ------------------------------------------------------------------ things strewn about, a few to a cell

typedef struct { int32_t i[3]; float f[3]; } Cell;
HOT Cell cell_of(V3 p) { Cell c; for (int k = 0; k < 3; k++) c.i[k] = whole(p.c[k], &c.f[k]); return c; }
HOT uint32_t hash_at(const Cell *c, int i, int j, int k, Wrap w, uint32_t seed) {
    return noise_hash(around(plus(c->i[0], i), w.n[0]), around(plus(c->i[1], j), w.n[1]), around(plus(c->i[2], k), w.n[2]), seed);
}
HOT float square(float x) { return x * x; }
/// One of three numbers in a hash, 0 to 1.
HOT float part(uint32_t h, int k) { return (float)(h >> (k * 10) & 1023) / 1023.f; }
/// The `a`th number of a thing.
HOT float nth(uint32_t h, uint32_t a) { return noise_unit(noise_mix(h + a * 0x9e3779b9u)); }
/// The nearer two of a cell and its neighbours, for what is no wider than half of one.
HOT int nearer(float t) { return t < 0.5f ? -1 : 0; }

HOT float grit(V3 p, float share, float px, uint32_t seed0, Wrap wrap) {
    float out = 0.f;
    for (uint32_t k = 0; k < 3; k++) {
        float by = (float)(1 << k);
        // Too small to be seen: only their middle is left, which is nothing.
        float seen = fwithin(0.5f / at_least(px * by, 1e-9f) - 0.7f, 0.f, 1.f);
        if (seen <= 0.f) break;
        uint32_t seed = seed0 + k * 977;
        V3 q;
        Wrap w;
        for (uint32_t a = 0; a < 3; a++) {
            q.c[a] = p.c[a] * by + noise_unit(noise_mix(seed ^ (a + 1) * 0x9e3779b9u));
            w.n[a] = (int32_t)((uint32_t)wrap.n[a] << k);
        }
        Cell c = cell_of(q);
        int x0 = nearer(c.f[0]), y0 = nearer(c.f[1]), z0 = nearer(c.f[2]);
        for (int l = z0; l < z0 + 2; l++) for (int j = y0; j < y0 + 2; j++) for (int i = x0; i < x0 + 2; i++) {
            uint32_t h = hash_at(&c, i, j, l, w, seed);
            if (noise_unit(noise_mix(h ^ 0x55)) >= share) continue;
            float d[3] = {(float)i + nth(h, 1) - c.f[0], (float)j + nth(h, 2) - c.f[1], (float)l + nth(h, 3) - c.f[2]};
            float r = 0.16f + 0.34f * nth(h, 4) * nth(h, 5);
            // Longer one way than another, and with a corner or two.
            float a = nth(h, 6) * 6.28318530717958647692f, b = nth(h, 7) * 2.f - 1.f, s = sqrtf(1.f - b * b);
            float way[3] = {cosf(a) * s, sinf(a) * s, b}, e[3];
            float along = d[0] * way[0] + d[1] * way[1] + d[2] * way[2];
            for (int m = 0; m < 3; m++) e[m] = d[m] + way[m] * along * 0.7f;
            float round = sqrtf(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]);
            float box = fmost(fmost(fabsf(e[0]), fabsf(e[1])), fabsf(e[2])) * 1.25f;
            float t = fwithin((r - (round * 0.6f + box * 0.4f)) / fmost(r * 0.35f, px * by * 0.7f), 0.f, 1.f);
            float tone = nth(h, 8) * 2.f - 1.f;
            float own = t * seen * copysignf(1.f, tone) * (0.3f + 0.7f * fabsf(tone));
            if (fabsf(own) > fabsf(out)) out = own;
        }
    }
    return 0.5f + 0.5f * out;
}
HOT void noise_grit_body(V3s p, float share, float px, uint32_t seed, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n);
    for (size_t i = 0; i < p.n; i++) o[i] = grit(p.p[i], share, px, seed, w);
}
TWICE(noise_grit, (V3s p, float share, float px, uint32_t seed, Wrap w, Floats out), (p, share, px, seed, w, out))

/// The two nearest scattered points: how far, squared, and the hash of each.
typedef struct { float a, b; uint32_t ha, hb; } Two;
HOT Two two_near(V3 p, uint32_t seed, Wrap w) {
    Cell c = cell_of(p);
    Two t = {9.f, 9.f, 0, 0};
    for (int k = -1; k <= 1; k++) for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        uint32_t h = hash_at(&c, i, j, k, w, seed);
        float d = square((float)i + 0.1f + 0.8f * part(h, 0) - c.f[0]) + square((float)j + 0.1f + 0.8f * part(h, 1) - c.f[1]) + square((float)k + 0.1f + 0.8f * part(h, 2) - c.f[2]);
        if (d < t.a) t = (Two){d, t.a, h, t.ha};
        else if (d < t.b) { t.b = d; t.hb = h; }
    }
    return t;
}
HOT void noise_crystals_body(V3s p, float px, uint32_t seed, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n);
    for (size_t i = 0; i < p.n; i++) {
        Two t = two_near(p.p[i], seed, w);
        float a = noise_unit(noise_mix(t.ha ^ 0x77)), b = noise_unit(noise_mix(t.hb ^ 0x77));
        float half = 0.5f + 0.5f * fwithin((sqrtf(t.b) - sqrtf(t.a)) / at_least(px, 1e-6f), 0.f, 1.f);
        o[i] = a * half + b * (1.f - half);
    }
}
TWICE(noise_crystals, (V3s p, float px, uint32_t seed, Wrap w, Floats out), (p, px, seed, w, out))

HOT void noise_cells_body(V3s p, uint32_t seed, Wrap w, Floats out, Floats second, Numbers own) {
    float *o = SPAN(out, 0, p.n), *s = second.n ? SPAN(second, 0, p.n) : NULL;
    uint32_t *id = own.n ? SPAN(own, 0, p.n) : NULL;
    for (size_t i = 0; i < p.n; i++) {
        Two t = two_near(p.p[i], seed, w);
        o[i] = sqrtf(t.a);
        if (s) s[i] = sqrtf(t.b);
        if (id) id[i] = noise_mix(t.ha);
    }
}
TWICE(noise_cells, (V3s p, uint32_t seed, Wrap w, Floats out, Floats second, Numbers own), (p, seed, w, out, second, own))

HOT float outside_cell(float x, int i) { return square(at_least(fmost((float)i + 0.1f - x, x - (float)i - 0.9f), 0.f)); }
HOT float facets(V3 p, uint32_t seed, Wrap w) {
    static const int NEAR_FIRST[3] = {0, 1, -1};
    Cell c = cell_of(p);
    // The two nearest, so that a piece breaks off along a slope and not a wall.
    float a = 9.f, va = 0.f, b = 9.f, vb = 0.f;
    for (int kk = 0; kk < 3; kk++) for (int jj = 0; jj < 3; jj++) for (int ii = 0; ii < 3; ii++) {
        int i = NEAR_FIRST[ii], j = NEAR_FIRST[jj], k = NEAR_FIRST[kk];
        // A cell whose points are all farther off than the two that were found is not asked: most are not.
        if (outside_cell(c.f[0], i) + outside_cell(c.f[1], j) + outside_cell(c.f[2], k) >= b) continue;
        uint32_t h = hash_at(&c, i, j, k, w, seed);
        float d[3] = {c.f[0] - (float)i - 0.1f - 0.8f * part(h, 0), c.f[1] - (float)j - 0.1f - 0.8f * part(h, 1), c.f[2] - (float)k - 0.1f - 0.8f * part(h, 2)};
        float far = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        if (far >= b) continue;
        uint32_t t = noise_mix(h ^ 0x77);
        float lean = (part(t, 0) - 0.5f) * 1.1f * d[0] + (part(t, 1) - 0.5f) * 1.1f * d[1] + (part(t, 2) - 0.5f) * 1.1f * d[2];
        float v = (noise_unit(noise_mix(t ^ 0x99)) - 0.5f) * 0.7f + lean;
        if (far < a) { b = a; vb = va; a = far; va = v; } else { b = far; vb = v; }
    }
    float t = at_most((sqrtf(b) - sqrtf(a)) / 0.10f, 1.f) * 0.5f + 0.5f;
    return fwithin(0.5f + va * t + vb * (1.f - t), 0.f, 1.f);
}
HOT void noise_facets_body(V3s p, uint32_t seed, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n);
    for (size_t i = 0; i < p.n; i++) o[i] = facets(p.p[i], seed, w);
}
TWICE(noise_facets, (V3s p, uint32_t seed, Wrap w, Floats out), (p, seed, w, out))

HOT float spots(V3 p, float share, uint32_t seed, Wrap w) {
    Cell c = cell_of(p);
    float most = 0.f;
    int x0 = nearer(c.f[0]), y0 = nearer(c.f[1]), z0 = nearer(c.f[2]);
    for (int k = z0; k < z0 + 2; k++) for (int j = y0; j < y0 + 2; j++) for (int i = x0; i < x0 + 2; i++) {
        uint32_t h = hash_at(&c, i, j, k, w, seed);
        if (noise_unit(noise_mix(h ^ 0x55)) >= share) continue;
        float r = 0.15f + 0.35f * square(noise_unit(noise_mix(h ^ 0xaa)));
        float d = sqrtf(square((float)i + part(h, 0) - c.f[0]) + square((float)j + part(h, 1) - c.f[1]) + square((float)k + part(h, 2) - c.f[2]));
        most = fmost(most, fwithin((r - d) / (r * 0.4f), 0.f, 1.f));
    }
    return most;
}
HOT void noise_spots_body(V3s p, float share, uint32_t seed, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n);
    for (size_t i = 0; i < p.n; i++) o[i] = spots(p.p[i], share, seed, w);
}
TWICE(noise_spots, (V3s p, float share, uint32_t seed, Wrap w, Floats out), (p, share, seed, w, out))

HOT float scratches(V2 p, float wide, float px, float share, uint32_t seed, Wrap w) {
    float x, y, most = 0.f;
    int32_t xi = whole(p.c[0], &x), yi = whole(p.c[1], &y);
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        uint32_t h = noise_hash(around(plus(xi, i), w.n[0]), around(plus(yi, j), w.n[1]), 0, seed);
        if (noise_unit(h) >= share) continue;
        float r4 = nth(h, 4), cx = (float)i + nth(h, 1), cy = (float)j + nth(h, 2), way = nth(h, 3) * 3.14159265358979323846f, half = 0.10f + 0.85f * r4 * r4 * r4;
        float s = sinf(way), c = cosf(way), dx = x - cx, dy = y - cy;
        float along = dx * c + dy * s;
        // Not quite straight, begun hard and let go: broad near its one end and a hair at the other.
        float across = -dx * s + dy * c + (nth(h, 5) - 0.5f) * 0.5f * along * along;
        float t = fabsf(along) / half;
        if (t < 1.f) {
            float e = along / half * (nth(h, 8) < 0.5f ? 1.f : -1.f), r6 = nth(h, 6);
            float broad = wide * (1.f - t * t) * (1.f - 0.65f * e) * (0.35f + 1.1f * r6 * r6);
            float seen = at_least(fmost(broad, px * 1.1f), 1e-6f);
            most = fmost(most, fwithin(1.f - fabsf(across) / seen, 0.f, 1.f) * sqrtf(broad / seen) * (0.35f + 0.65f * nth(h, 7)));
        }
    }
    return most;
}
HOT void noise_scratches_body(V2s p, float wide, float px, float share, uint32_t seed, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n);
    for (size_t i = 0; i < p.n; i++) o[i] = scratches(p.p[i], wide, px, share, seed, w);
}
TWICE(noise_scratches, (V2s p, float wide, float px, float share, uint32_t seed, Wrap w, Floats out), (p, wide, px, share, seed, w, out))

// ------------------------------------------------------------------ rubbed one way for a cell, then another

enum { ROUND = 27, ROUND8 = 4 };       // the cells round one, and how many eights hold them
/// Places wait here until eight can be worked out side by side; each one's sum is made in its own order whatever its neighbours are.
typedef struct { P8 at; size_t of[LANES]; float by[LANES]; int had; } Waiting;
HOT void done_waiting(Waiting *q, uint32_t seed, float *out) {
    F8 got;
    smooth8(&q->at, seed, (Wrap){{0, 0, 0}}, &got);
    for (int l = 0; l < q->had; l++) out[q->of[l]] += q->by[l] * got[l];
    q->had = 0;
}
HOT void wait_for(Waiting *q, float x, float y, float z, size_t of, float by, uint32_t seed, float *out) {
    int l = q->had++;
    q->at.c[0][l] = x; q->at.c[1][l] = y; q->at.c[2][l] = z;
    q->of[l] = of; q->by[l] = by;
    if (q->had == LANES) done_waiting(q, seed, out);
}
/// The middles of the cells round the one a place is in: neighbours in a picture are nearly always in the same.
typedef struct { bool is; int32_t at[3]; F8 mid[3][ROUND8]; } Home;
HOT bool moved_house(Home *h, const Cell *c) {
    if (h->is && h->at[0] == c->i[0] && h->at[1] == c->i[1] && h->at[2] == c->i[2]) return false;
    h->is = true;
    for (int k = 0; k < 3; k++) h->at[k] = c->i[k];
    return true;
}
HOT float mid_of(const Home *h, int k, int cell) { return h->mid[k][cell / LANES][cell % LANES]; }
/// How near each middle is: 1 at it, 0 and less from one off.
HOT void near_mids(const Home *h, const float f[3], F8 out[ROUND8]) {
    for (int e = 0; e < ROUND8; e++) {
        F8 a = f[0] - h->mid[0][e], b = f[1] - h->mid[1][e], c = f[2] - h->mid[2][e];
        out[e] = 1.f - (a * a + b * b + c * c);
    }
}

HOT void noise_strokes_body(V3s p, V3s n, Floats layers, uint32_t seed, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n), own[ROUND] = {0};
    const V3 *face = SPAN(n, 0, p.n);
    V3 rub[ROUND] = {0};
    Waiting q = {0};
    Home home = {0};
    // The weights are summed after all of a place's streaks are known, and those come eight at a time: kept a while.
    enum { PIECE = 256 };
    float all[PIECE];
    for (size_t from = 0; from < p.n; from += PIECE) {
        size_t many = p.n - from < PIECE ? p.n - from : PIECE;
        for (size_t i = 0; i < many; i++) {
            Cell c = cell_of(p.p[from + i]);
            V3 u = face[from + i];
            o[from + i] = 0.f;
            if (moved_house(&home, &c)) for (int m = 0; m < ROUND; m++) {
                int at[3] = {m % 3 - 1, m / 3 % 3 - 1, m / 9 - 1};
                uint32_t h = hash_at(&c, at[0], at[1], at[2], w, seed), g = noise_mix(h ^ 0x3b);
                for (int k = 0; k < 3; k++) { home.mid[k][m / LANES][m % LANES] = (float)at[k] + 0.1f + 0.8f * part(h, k); rub[m].c[k] = part(g, k) - 0.5f; }
                own[m] = (float)(g & 0xff) * 1.37f;
            }
            F8 near[ROUND8];
            near_mids(&home, c.f, near);
            float sum = 0.f;
            for (int m = 0; m < ROUND; m++) {
                float by = near[m / LANES][m % LANES];
                if (!(by > 0.f)) continue;
                by *= by;
                sum += by * by;
                float d[3] = {c.f[0] - mid_of(&home, 0, m), c.f[1] - mid_of(&home, 1, m), c.f[2] - mid_of(&home, 2, m)};
                V3 way = rub[m];
                float t[3] = {u.c[1] * way.c[2] - u.c[2] * way.c[1], u.c[2] * way.c[0] - u.c[0] * way.c[2], u.c[0] * way.c[1] - u.c[1] * way.c[0]};
                float l = at_least(sqrtf(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]), 1e-3f);
                for (int k = 0; k < 3; k++) t[k] /= l;
                float s[3] = {u.c[1] * t[2] - u.c[2] * t[1], u.c[2] * t[0] - u.c[0] * t[2], u.c[0] * t[1] - u.c[1] * t[0]};
                // Each fineness on a sheet of its own.
                float x = d[0] * t[0] + d[1] * t[1] + d[2] * t[2], y = d[0] * s[0] + d[1] * s[1] + d[2] * s[2], f = NOISE_STREAKS;
                for (size_t k = 0; k < layers.n; k++) {
                    wait_for(&q, x * f * 0.09f + own[m], y * f + own[m], (float)k * 7.3f + 0.4f + own[m], from + i, by * layers.p[k], seed, o);
                    f *= 2.1f;
                }
            }
            all[i] = sum;
        }
        done_waiting(&q, seed, o);
        for (size_t i = 0; i < many; i++) o[from + i] /= at_least(sqrtf(all[i]), 0.12f);
    }
}
TWICE(noise_strokes, (V3s p, V3s n, Floats layers, uint32_t seed, Wrap w, Floats out), (p, n, layers, seed, w, out))

HOT void noise_furrows_body(Bytes on, V3s p, V3s n, V3s way, float length, float wide, uint32_t seed, Floats out) {
    // How many furrows a patch holds that keeps one middle to measure from: the way turns too little over it to be seen.
    static const float HOLDS = 6.f;
    enum { PIECE = 256 };
    float *o = SPAN(out, 0, p.n), own[ROUND] = {0}, all[PIECE];
    const uint8_t *is = SPAN(on, 0, p.n);
    const V3 *face = SPAN(n, 0, p.n), *run = SPAN(way, 0, p.n);
    Waiting q = {0};
    Home home = {0};
    for (size_t from = 0; from < p.n; from += PIECE) {
        size_t many = p.n - from < PIECE ? p.n - from : PIECE;
        for (size_t i = 0; i < many; i++) {
            o[from + i] = all[i] = 0.f;
            if (!is[from + i]) continue;
            V3 at = p.p[from + i], u = face[from + i], t = run[from + i];
            Cell c = cell_of(v3(at.c[0] / HOLDS, at.c[1] / HOLDS, at.c[2] / HOLDS));
            if (moved_house(&home, &c)) for (int m = 0; m < ROUND; m++) {
                int a[3] = {m % 3 - 1, m / 3 % 3 - 1, m / 9 - 1};
                uint32_t h = hash_at(&c, a[0], a[1], a[2], (Wrap){{0, 0, 0}}, seed);
                for (int k = 0; k < 3; k++) home.mid[k][m / LANES][m % LANES] = (float)a[k] + 0.1f + 0.8f * part(h, k);
                own[m] = (float)(noise_mix(h ^ 0x71) & 0xff) * 1.37f;
            }
            float s[3] = {u.c[1] * t.c[2] - u.c[2] * t.c[1], u.c[2] * t.c[0] - u.c[0] * t.c[2], u.c[0] * t.c[1] - u.c[1] * t.c[0]};
            F8 near[ROUND8];
            near_mids(&home, c.f, near);
            for (int m = 0; m < ROUND; m++) {
                float by = near[m / LANES][m % LANES];
                if (by <= 0.f) continue;
                by *= by;
                all[i] += 2.f * by * by;
                float d[3] = {c.f[0] - mid_of(&home, 0, m), c.f[1] - mid_of(&home, 1, m), c.f[2] - mid_of(&home, 2, m)};
                float x = (d[0] * t.c[0] + d[1] * t.c[1] + d[2] * t.c[2]) * HOLDS / length, y = (d[0] * s[0] + d[1] * s[1] + d[2] * s[2]) * HOLDS;
                // The same from both ends, since a way has no first one.
                wait_for(&q, x * 1.f + own[m], y * 1.f + own[m] * 0.7f, own[m] + 0.4f, from + i, by, seed, o);
                wait_for(&q, x * -1.f + own[m], y * -1.f + own[m] * 0.7f, own[m] + 0.4f, from + i, by, seed, o);
            }
        }
        done_waiting(&q, seed, o);
        // They lie where that noise goes through its middle.
        for (size_t i = 0; i < many; i++) o[from + i] = all[i] > 0.f ? square(at_least(1.f - fabsf(o[from + i]) / at_least(sqrtf(all[i]), 0.12f) / wide, 0.f)) : 0.f;
    }
}
TWICE(noise_furrows, (Bytes on, V3s p, V3s n, V3s way, float length, float wide, uint32_t seed, Floats out), (on, p, n, way, length, wide, seed, out))

// ------------------------------------------------------------------ leaves, cloth, stone, bricks

static const float TAU = 6.28318530717958647692f;

Fallen noise_fallen(V2 p, float wide, float share, uint32_t seed, Wrap w) {
    float x, y, high = -1.f;
    int32_t xi = whole(p.c[0], &x), yi = whole(p.c[1], &y);
    Fallen top = {0.f, 0.f};
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        uint32_t cell = noise_hash(around(plus(xi, i), w.n[0]), around(plus(yi, j), w.n[1]), 0, seed);
        // Two to a place: they lie in heaps, not in rows.
        for (int second = 0; second < 2; second++) {
            uint32_t h = second ? noise_mix(cell ^ 0x5bd1e995u) : cell;
            if (noise_unit(h) >= share) continue;
            float over = nth(h, 8);
            if (over <= high) continue;
            float turn = nth(h, 3) * TAU, s = sinf(turn), c = cosf(turn), half = 0.30f + 0.20f * nth(h, 4);
            float dx = x - (float)i - nth(h, 1), dy = y - (float)j - nth(h, 2), along = (dx * c + dy * s) / half;
            if (fabsf(along) >= 1.f) continue;
            float across = (-dx * s + dy * c) / half + (nth(h, 5) - 0.5f) * 0.5f * along * along;
            // Widest behind its middle, drawn out to a point; the edge of some goes in and out.
            float r6 = nth(h, 6), lobes = 1.f - 0.42f * r6 * r6 * (0.5f + 0.5f * cosf(along * 11.f + nth(h, 7) * 6.f));
            float broad = wide * (0.8f + 0.4f * nth(h, 9)) * powf(1.f - along * along, 0.85f) * (1.f - 0.38f * along) * lobes;
            float q = fabsf(across) / at_least(broad, 1e-6f);
            if (q >= 1.f) continue;
            // Hollow along its middle, where its rib is, ribs going out from that, its edge curled up.
            float v = 0.5f + 0.5f * cosf((along + q * 0.35f) * 26.f), v2 = v * v;
            float rib = at_least(1.f - q * broad / 0.035f, 0.f) * 0.5f + v2 * (v2 * v2) * 0.22f * (1.f - q);
            high = over;
            top = (Fallen){fwithin(0.50f + 0.38f * q * q + 0.12f * along * (nth(h, 10) - 0.5f) - rib * 0.35f, 0.12f, 1.f), nth(h, 11)};
        }
    }
    return top;
}

HOT void noise_weave_body(V2s p, int32_t over, bool up_only, Floats out) {
    float *o = SPAN(out, 0, p.n);
    int32_t n = plus(over, 1);
    for (size_t k = 0; k < p.n; k++) {
        float x, y;
        int32_t i = whole(p.p[k].c[0], &x), j = whole(p.p[k].c[1], &y), ij = plus(i, j);
        bool up = over <= 1 ? !(ij & 1) : rest(ij, n) != 0;
        if (up_only) { o[k] = up; continue; }
        // Across the thread it is round; along it, it dives under at the ends of its run.
        float across = up ? x : y, along = up ? y : x, t = up && over > 1 ? ((float)rest(ij, n) - 1.f + along) / (float)over : along;
        float bulge = sqrtf(at_least(1.f - square(2.f * across - 1.f), 0.f)), arch = sqrtf(at_least(sinf(3.14159265358979323846f * fwithin(t, 0.f, 1.f)), 0.f));
        o[k] = bulge * (0.35f + 0.65f * arch);
    }
}
TWICE(noise_weave, (V2s p, int32_t over, bool up, Floats out), (p, over, up, out))

HOT void noise_knit_body(V2s p, Floats out) {
    float *o = SPAN(out, 0, p.n);
    for (size_t k = 0; k < p.n; k++) {
        float x, y;
        whole(p.p[k].c[0], &x);
        float half = fabsf(x * 2.f - 1.f);
        whole(p.p[k].c[1] - half * 0.75f, &y);
        o[k] = sqrtf(at_least(1.f - square(2.f * half - 1.f), 0.f)) * sqrtf(at_least(1.f - square(2.f * y - 1.f), 0.f));
    }
}
TWICE(noise_knit, (V2s p, Floats out), (p, out))

float noise_veins(V3 p, float push, float thick, uint32_t seed, bool tile) {
    float turn = noise_unit(noise_hash(3, 1, 4, seed)) * TAU, s = sinf(turn), c = cosf(turn), most = 0.f;
    static const float LEAN[2] = {0.62f, 0.98f};
    for (int k = 0; k < 2; k++) {
        // Slanting, never level nor upright.
        float d[3] = {c * sinf(LEAN[k]), s * sinf(LEAN[k]), cosf(LEAN[k])};
        // On a tile they go up by one a cell along both sides, which comes out even, and none is unlike the rest.
        float t = (tile ? p.c[0] + p.c[1] * (float)(1 - 2 * k) : (p.c[0] * d[0] + p.c[1] * d[1] + p.c[2] * d[2]) * (k ? 0.8f : 1.f)) + push + (float)k * 0.37f, x;
        int32_t sheet = whole(t + 0.5f, &x);
        float own = tile ? 0.5f : noise_unit(noise_hash(sheet, k, 9, seed));
        float full = smoothstep((thick * (k ? -0.35f : 0.35f) + own * 0.9f + 0.25f - (float)k * 0.12f) / 0.7f);
        most = fmost(most, at_least(1.f - fabsf(x - 0.5f) * 2.f / at_least(0.25f + 0.75f * full, 0.05f), 0.f) * sqrtf(full));
    }
    return most;
}

/// How far a row of bricks is moved along.
static float moved_by(int32_t row, float shift, uint32_t seed) { return shift < 0.f ? noise_unit(noise_hash(row, 7, 1, seed)) : shift * (float)(row & 1); }
Brick noise_bricks(V2 p, float length, float shift, uint32_t seed, Wrap w) {
    float x, y;
    int32_t row = around(whole(p.c[1], &y), w.n[1]);
    int32_t col = whole(p.c[0] / length + moved_by(row, shift, seed), &x);
    return (Brick){fleast(fleast(x, 1.f - x) * length, fleast(y, 1.f - y)), noise_hash(around(col, w.n[0]), row, 3, seed)};
}
float noise_head(V2 p, float length, float shift, uint32_t seed, int32_t rows) {
    float x, y;
    int32_t row = around(whole(p.c[1], &y), rows);
    whole(p.c[0] / length + moved_by(row, shift, seed), &x);
    return sqrtf(1.f - square(2.f * x - 1.f)) * powf(1.f - square(2.f * y - 1.f), 0.7f);
}

// ------------------------------------------------------------------ wood

static const Wrap NO_WRAP = {{0, 0, 0}};

float noise_wood(V3 p, float ring, float wild, uint32_t seed) {
    // Where the tree's middle was, seen from this piece of it: outside it, as for most boards.
    float a = noise_unit(noise_hash(1, 2, 3, seed)) * TAU, r = ring * (7.f + 6.f * noise_unit(noise_hash(4, 5, 6, seed)));
    V3 q = v3(p.c[0] / (ring * 60.f), p.c[1] / (ring * 14.f), p.c[2] / (ring * 14.f));
    float y = p.c[1] - cosf(a) * r + noise_smooth(q, seed ^ 11, NO_WRAP) * ring * 3.5f * wild;
    float z = p.c[2] - sinf(a) * r + noise_smooth(q, seed ^ 29, NO_WRAP) * ring * 3.5f * wild;
    float t = hypotf(y, z) / ring + 0.35f * wild * noise_smooth(v3(p.c[0] / (ring * 9.f), p.c[1] / (ring * 1.5f), p.c[2] / (ring * 1.5f)), seed ^ 3, NO_WRAP), f;
    int32_t n = whole(t, &f);
    // Slowly darker through the year, then all at once light again; no two years alike.
    float year = 0.55f + 0.45f * noise_unit(noise_hash(n, 9, 9, seed));
    return f * f * sqrtf(f) * (1.f - fwithin((f - 0.93f) / 0.07f, 0.f, 1.f)) * year;
}

/// How dark a log is so many years from its middle.
static float years(float t, uint32_t seed) {
    float f;
    int32_t n = whole(t, &f);
    float year = 0.5f + 0.5f * noise_unit(noise_hash(n, 9, 6, seed)), late = 0.72f + 0.16f * noise_unit(noise_hash(n, 10, 6, seed));
    // Pale spring wood that slowly darkens, a line of late wood, and soon pale again.
    float dark = (0.22f * f + 0.78f * smoothstep((f - late + 0.24f) / 0.24f)) * (1.f - smoothstep((f - late) / (1.f - late)));
    return dark * year;
}

static float along_sheet(V3 p, float tile, float length, float wide, uint32_t k, uint32_t seed) {
    float a = at_least(roundf(tile / length), 1.f);
    return noise_smooth(v3(p.c[0] / tile * a, p.c[1] / wide, (float)k * 0.37f), seed ^ k * 977, (Wrap){{to_i32(a), 0, 0}});
}
float noise_sheet(V3 p, float ring, float wild, uint32_t seed, float tile) {
    // How far off the heart it was sawn, and how deep under this face that lies as one goes along.
    float y = p.c[1] + (noise_unit(noise_hash(1, 2, 6, seed)) - 0.5f) * ring * 16.f + along_sheet(p, tile, ring * 60.f, ring * 14.f, 1, seed) * ring * 2.6f * wild;
    float z = ring * (3.2f + 3.f * noise_unit(noise_hash(2, 2, 6, seed))) + along_sheet(p, tile, tile * 0.5f, ring * 200.f, 2, seed) * ring * 5.f;
    return years(hypotf(y, z) / ring + (along_sheet(p, tile, ring * 24.f, ring * 5.f, 3, seed) * 0.42f + along_sheet(p, tile, ring * 9.f, ring * 1.6f, 4, seed) * 0.14f) * wild, seed);
}

static float on_tile(V3 p, float tile, float length, float wide, uint32_t k, uint32_t seed) {
    float a = at_least(roundf(tile / length), 1.f), b = at_least(roundf(tile / wide), 1.f);
    P8 q = {{ALL8(p.c[0] / tile * a), ALL8(p.c[1] / tile * b), ALL8(0.f)}};
    F8 v;
    layer8(&q, 0, seed ^ k * 977, (Wrap){{to_i32(a), to_i32(b), 0}}, 1, &v);
    return v[0];
}
static float bend(V3 p, float ring, uint32_t k, float s, uint32_t seed) {
    return noise_smooth(v3(p.c[0] / (ring * 55.f * s), p.c[1] / (ring * 13.f * s), p.c[2] / (ring * 13.f * s)), seed ^ k, NO_WRAP);
}
static float of_log(int32_t a, int32_t b, uint32_t seed) { return noise_unit(noise_hash(a, b, 6, seed)); }
Log noise_log(V3 p, float ring, float wild, float knots, uint32_t seed, float tile) {
    float t, most = 0.f, knot = 0.f;
    if (tile > 0.f) {
        // A sheet of it: straight rings that come out even, and wander by noise that does too.
        float rows = at_least(roundf(tile / (ring * 2.2f)), 2.f);
        t = p.c[1] / tile * rows + (on_tile(p, tile, ring * 90.f, ring * 26.f, 1, seed) * 3.6f + on_tile(p, tile, ring * 40.f, ring * 9.f, 2, seed) * 0.7f + on_tile(p, tile, ring * 14.f, ring * 2.f, 3, seed) * 0.16f) * wild;
        // Which of the years this is has to come round as well.
        t = frest(t, rows);
    } else {
        float a = of_log(1, 2, seed) * TAU, r = ring * (5.f + 7.f * of_log(4, 5, seed));
        float y = p.c[1] - cosf(a) * r + bend(p, ring, 11, 1.f, seed) * ring * 3.2f * wild, z = p.c[2] - sinf(a) * r + bend(p, ring, 29, 1.f, seed) * ring * 3.2f * wild;
        // A year's line runs calm: with much small wander in it it is a crack.
        t = hypotf(y, z) / ring + (0.75f * bend(p, ring, 3, 0.45f, seed) + 0.07f * bend(p, ring, 5, 0.12f, seed)) * wild;
        if (knots > 0.f) {
            // A branch every so far up the log, straight out from its middle.
            float step = ring * 42.f, none;
            int32_t mid = whole(p.c[0] / step, &none);
            for (int64_t l = plus(mid, -1); l <= plus(mid, 1); l++) {
                int32_t i = (int32_t)l;
                if (of_log(i, 21, seed) >= knots) continue;
                float way = of_log(i, 22, seed) * TAU, at = ((float)i + 0.2f + 0.6f * of_log(i, 23, seed)) * step, c = cosf(way), s = sinf(way);
                float far = y * c + z * s;
                if (far <= 0.f) continue;
                float wide = ring * (1.1f + 1.9f * of_log(i, 24, seed)) * (0.4f + 0.6f * at_most(far / (ring * 9.f), 1.f));
                // Longer along the log than across it, as a cut through a branch that leans is.
                float d = hypotf((p.c[0] - at - far * 0.25f) * 0.8f, z * c - y * s) / wide * (1.f + 0.18f * bend(p, ring, 41, 0.12f, seed));
                if (d < 1.f) {
                    most = fmost(most, d);
                    knot = 1.f;
                    t = d * (wide / ring) * 1.7f;
                } else {
                    t += 1.9f * expf(-(d - 1.f) * 0.9f) * at_least(of_log(i, 25, seed), 0.4f);
                    knot = fmost(knot, at_least(1.f - (d - 1.f) * 2.2f, 0.f) * 0.6f);
                }
            }
        }
    }
    return (Log){years(t, seed), most > 0.f ? at_most(1.15f - 0.35f * most, 1.f) : knot};
}
