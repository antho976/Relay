// Noise worked out for LANES places at once (src/tex/noise.rs has why it is so): the bodies of tex/noise.c's, eight at a time, and of tex/broad.c's, sixteen.
#pragma once
#include <string.h>
#include "tex/eight.h"
#include "tex/noise.h"

HOT int32_t around(int32_t x, int32_t n) {
    if (n <= 0) return x;
    int32_t r = x % n;
    return r < 0 ? r + n : r;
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

HOT void noise_smooth_all_body(V3s p, uint32_t seed, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n);
    for (size_t i = 0; i < p.n; i += LANES) { P8 q; F8 v; eight(p.p, i, p.n, &q); smooth8(&q, seed, w, &v); put(&v, o, i, p.n); }
}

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
