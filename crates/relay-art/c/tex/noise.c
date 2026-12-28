// Patterns by code: src/tex/noise.rs in C, where it is told what each is and why it is done so.
#include <string.h>
#include "tex/eight.h"
#include "tex/layers.h"

HOT int32_t steps_in(float x, float *part) {
    int32_t i = to_i32(x);
    i = plus(i, -((float)i > x));
    *part = x - (float)i;
    return i;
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
    for (int k = 0; k < 3; k++) { i[k] = steps_in(p.c[k], &f[k]); ease[k] = fade(f[k]); }
    for (int c = 0; c < 8; c++) {
        int o[3] = {c & 1, c >> 1 & 1, c >> 2};
        uint32_t h = noise_hash(around(plus(i[0], o[0]), w.n[0]), around(plus(i[1], o[1]), w.n[1]), around(plus(i[2], o[2]), w.n[2]), seed);
        g[c] = corner(h, f[0] - (float)o[0], f[1] - (float)o[1], f[2] - (float)o[2]);
    }
    float a = between(between(g[0], g[1], ease[0]), between(g[2], g[3], ease[0]), ease[1]);
    float b = between(between(g[4], g[5], ease[0]), between(g[6], g[7], ease[0]), ease[1]);
    return between(a, b, ease[2]);
}

// ------------------------------------------------------------------ noise by the many: tex/layers.h, for eight places at once and, in tex/broad.c, for sixteen
THRICE(noise_smooth_all, (V3s p, uint32_t seed, Wrap w, Floats out), (p, seed, w, out))
THRICE(noise_fbm, (V3s p, uint32_t octaves, uint32_t seed, Wrap w, Floats out), (p, octaves, seed, w, out))
THRICE(noise_places, (V3s p, Rich r, Wrap w, V3s out), (p, r, w, out))
THRICE(noise_rich, (V3s p, Rich r, Wrap w, Floats out), (p, r, w, out))

// ------------------------------------------------------------------ things strewn about, a few to a cell

typedef struct { int32_t i[3]; float f[3]; } Cell;
HOT Cell cell_of(V3 p) { Cell c; for (int k = 0; k < 3; k++) c.i[k] = steps_in(p.c[k], &c.f[k]); return c; }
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
            // Below, `round` is no less than the way there and `box` no less than 0.72 of it: 0.888 in all. Further off than that it is
            // nothing, and most are: known before the sine and cosine are asked for.
            if (square(d[0]) + square(d[1]) + square(d[2]) > square(r / 0.88f)) continue;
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

/// The scattered points of a cell and the 26 round it, which every place in it asks about: their hashes, which cell each is of, counted from it, and
/// eight tenths of how far into its cell it lies. `first`: the order the steps of each axis are gone through in.
enum { ROUND = 27, ROUND8 = (ROUND + LANES - 1) / LANES };       // the cells round one, and how many eights hold them
typedef struct { bool is; int32_t at[3]; F8 step[3][ROUND8], in[3][ROUND8]; uint32_t hash[ROUND8 * LANES]; } Points;
HOT void points_of(Points *all, const Cell *c, const int first[3], uint32_t seed, Wrap w) {
    if (all->is && all->at[0] == c->i[0] && all->at[1] == c->i[1] && all->at[2] == c->i[2]) return;
    all->is = true;
    for (int k = 0; k < 3; k++) all->at[k] = c->i[k];
    // As lists first: eight numbers written one by one are slow to be read as one.
    float step[3][ROUND8 * LANES] = {{0.f}};
    uint32_t end[3][3];
    for (int k = 0; k < 3; k++) for (int e = 0; e < 3; e++) end[k][e] = (uint32_t)around(plus(c->i[k], first[e]), w.n[k]) * BY[k];
    for (int m = 0; m < ROUND8 * LANES; m++) {
        const int at[3] = {m % 3, m / 3 % 3, m / 9 % 3};
        for (int k = 0; k < 3; k++) step[k][m] = (float)first[at[k]];
        all->hash[m] = end[0][at[0]] ^ end[1][at[1]] ^ end[2][at[2]] ^ seed * 0x9e3779b9u;
    }
    for (int g = 0; g < ROUND8; g++) {
        U8 h;
        memcpy(&h, all->hash + g * LANES, sizeof h);
        mix8(&h);
        memcpy(all->hash + g * LANES, &h, sizeof h);
        for (int k = 0; k < 3; k++) {
            memcpy(&all->step[k][g], step[k] + g * LANES, sizeof(F8));
            all->in[k][g] = 0.8f * (__builtin_convertvector((I8)(h >> (uint32_t)(k * 10) & 1023), F8) / 1023.f);
        }
    }
}
/// The two nearest scattered points: how far, squared, and the hash of each.
typedef struct { float a, b; uint32_t ha, hb; } Two;
HOT Two two_near(V3 p, uint32_t seed, Wrap w, Points *all) {
    static const int IN_ORDER[3] = {-1, 0, 1};
    const Cell c = cell_of(p);
    points_of(all, &c, IN_ORDER, seed, w);
    Two t = {9.f, 9.f, 0, 0};
    float far[ROUND8 * LANES];
    for (int g = 0; g < ROUND8; g++) {
        F8 d[3];
        for (int k = 0; k < 3; k++) { d[k] = all->step[k][g] + 0.1f + all->in[k][g] - c.f[k]; d[k] *= d[k]; }
        d[0] = d[0] + d[1] + d[2];
        memcpy(far + g * LANES, d, sizeof *d);
    }
    for (int m = 0; m < ROUND; m++) {
        if (far[m] < t.a) t = (Two){far[m], t.a, all->hash[m], t.ha};
        else if (far[m] < t.b) { t.b = far[m]; t.hb = all->hash[m]; }
    }
    return t;
}
HOT void noise_crystals_body(V3s p, float px, uint32_t seed, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n);
    Points near;
    near.is = false;
    for (size_t i = 0; i < p.n; i++) {
        Two t = two_near(p.p[i], seed, w, &near);
        float a = noise_unit(noise_mix(t.ha ^ 0x77)), b = noise_unit(noise_mix(t.hb ^ 0x77));
        float half = 0.5f + 0.5f * fwithin((sqrtf(t.b) - sqrtf(t.a)) / at_least(px, 1e-6f), 0.f, 1.f);
        o[i] = a * half + b * (1.f - half);
    }
}
TWICE(noise_crystals, (V3s p, float px, uint32_t seed, Wrap w, Floats out), (p, px, seed, w, out))

HOT void noise_cells_body(V3s p, uint32_t seed, Wrap w, Floats out, Floats second, Numbers own) {
    float *o = SPAN(out, 0, p.n), *s = second.n ? SPAN(second, 0, p.n) : NULL;
    uint32_t *id = own.n ? SPAN(own, 0, p.n) : NULL;
    Points near;
    near.is = false;
    for (size_t i = 0; i < p.n; i++) {
        Two t = two_near(p.p[i], seed, w, &near);
        o[i] = sqrtf(t.a);
        if (s) s[i] = sqrtf(t.b);
        if (id) id[i] = noise_mix(t.ha);
    }
}
TWICE(noise_cells, (V3s p, uint32_t seed, Wrap w, Floats out, Floats second, Numbers own), (p, seed, w, out, second, own))

HOT float outside_cell(float x, int i) { return square(at_least(fmost((float)i + 0.1f - x, x - (float)i - 0.9f), 0.f)); }
HOT float facets(V3 p, uint32_t seed, Wrap w, Points *all) {
    static const int NEAR_FIRST[3] = {0, 1, -1};
    const Cell c = cell_of(p);
    points_of(all, &c, NEAR_FIRST, seed, w);
    F8 off[3][ROUND8];
    float to[ROUND8 * LANES];
    for (int g = 0; g < ROUND8; g++) {
        for (int k = 0; k < 3; k++) off[k][g] = c.f[k] - all->step[k][g] - 0.1f - all->in[k][g];
        const F8 far = off[0][g] * off[0][g] + off[1][g] * off[1][g] + off[2][g] * off[2][g];
        memcpy(to + g * LANES, &far, sizeof far);
    }
    // The two nearest, so that a piece breaks off along a slope and not a wall.
    float a = 9.f, va = 0.f, b = 9.f, vb = 0.f;
    for (int m = 0; m < ROUND; m++) {
        const float far = to[m];
        if (far >= b || outside_cell(c.f[0], NEAR_FIRST[m % 3]) + outside_cell(c.f[1], NEAR_FIRST[m / 3 % 3]) + outside_cell(c.f[2], NEAR_FIRST[m / 9]) >= b) continue;
        float d[3];
        for (int k = 0; k < 3; k++) d[k] = off[k][m / LANES][m % LANES];
        uint32_t t = noise_mix(all->hash[m] ^ 0x77);
        float lean = (part(t, 0) - 0.5f) * 1.1f * d[0] + (part(t, 1) - 0.5f) * 1.1f * d[1] + (part(t, 2) - 0.5f) * 1.1f * d[2];
        float v = (noise_unit(noise_mix(t ^ 0x99)) - 0.5f) * 0.7f + lean;
        if (far < a) { b = a; vb = va; a = far; va = v; } else { b = far; vb = v; }
    }
    float t = at_most((sqrtf(b) - sqrtf(a)) / 0.10f, 1.f) * 0.5f + 0.5f;
    return fwithin(0.5f + va * t + vb * (1.f - t), 0.f, 1.f);
}
HOT void noise_facets_body(V3s p, uint32_t seed, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n);
    Points near;
    near.is = false;
    for (size_t i = 0; i < p.n; i++) o[i] = facets(p.p[i], seed, w, &near);
}
TWICE(noise_facets, (V3s p, uint32_t seed, Wrap w, Floats out), (p, seed, w, out))

/// A hash's upper bits, 0 to 1.
HOT void unit8(const U8 *h, F8 *out) { *out = __builtin_convertvector((I8)(*h >> 8), F8) / 16777216.f; }
HOT float spots(V3 p, float share, uint32_t seed, Wrap w) {
    _Static_assert(LANES == 8, "two cells each way");
    const Cell c = cell_of(p);
    int first[3];
    uint32_t end[3][2];
    for (int k = 0; k < 3; k++) { first[k] = nearer(c.f[k]); for (int e = 0; e < 2; e++) end[k][e] = (uint32_t)around(plus(c.i[k], first[k] + e), w.n[k]) * BY[k]; }
    U8 h = ((U8){0, 1, 0, 1, 0, 1, 0, 1} * (end[0][1] ^ end[0][0]) ^ end[0][0]) ^ ((U8){0, 0, 1, 1, 0, 0, 1, 1} * (end[1][1] ^ end[1][0]) ^ end[1][0])
         ^ ((U8){0, 0, 0, 0, 1, 1, 1, 1} * (end[2][1] ^ end[2][0]) ^ end[2][0]) ^ seed * 0x9e3779b9u, a, b;
    mix8(&h);
    a = h ^ 0x55;
    b = h ^ 0xaa;
    mix8(&a);
    mix8(&b);
    F8 is, big;
    unit8(&a, &is);
    unit8(&b, &big);
    const F8 r = 0.15f + 0.35f * (big * big);
    F8 d[3];
    const F8 on[3] = {{0.f, 1.f, 0.f, 1.f, 0.f, 1.f, 0.f, 1.f}, {0.f, 0.f, 1.f, 1.f, 0.f, 0.f, 1.f, 1.f}, {0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f}};
    for (int k = 0; k < 3; k++) { d[k] = (float)first[k] + on[k] + __builtin_convertvector((I8)(h >> (uint32_t)(k * 10) & 1023), F8) / 1023.f - c.f[k]; d[k] *= d[k]; }
    const F8 far2 = d[0] + d[1] + d[2];
    // What is no nearer than it is large shows nothing: most.
    const U8 in = ~(U8)(is >= share) & (U8)(far2 < r * r * 1.0001f);
    uint64_t some[4];
    memcpy(some, &in, sizeof some);
    if (!(some[0] | some[1] | some[2] | some[3])) return 0.f;
    float most = 0.f;
    for (int l = 0; l < LANES; l++) if (in[l]) most = fmost(most, fwithin((r[l] - sqrtf(far2[l])) / (r[l] * 0.4f), 0.f, 1.f));
    return most;
}
HOT void noise_spots_body(V3s p, float share, uint32_t seed, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n);
    for (size_t i = 0; i < p.n; i++) o[i] = spots(p.p[i], share, seed, w);
}
TWICE(noise_spots, (V3s p, float share, uint32_t seed, Wrap w, Floats out), (p, share, seed, w, out))

/// The scratches of a cell and those round it, which every place in it asks about: where each is, which way it runs, how far to either end, how it
/// bends, which end is the broad one, how broad it is and how deep.
enum { NEAR = 9, NEAR8 = (NEAR + LANES - 1) / LANES };
typedef struct { bool is; int32_t x, y; F8 cx[NEAR8], cy[NEAR8], s[NEAR8], c[NEAR8], half[NEAR8]; float bend[NEAR8 * LANES], end[NEAR8 * LANES], broad[NEAR8 * LANES], deep[NEAR8 * LANES]; } Scratches;
HOT void scratched(Scratches *all, int32_t xi, int32_t yi, float share, uint32_t seed, Wrap w) {
    *all = (Scratches){.is = true, .x = xi, .y = yi};
    int at = 0;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        uint32_t h = noise_hash(around(plus(xi, i), w.n[0]), around(plus(yi, j), w.n[1]), 0, seed);
        if (noise_unit(h) >= share) continue;
        const float r4 = nth(h, 4), r6 = nth(h, 6), way = nth(h, 3) * 3.14159265358979323846f;
        const int e = at / LANES, l = at % LANES;
        all->cx[e][l] = (float)i + nth(h, 1);
        all->cy[e][l] = (float)j + nth(h, 2);
        all->s[e][l] = sinf(way);
        all->c[e][l] = cosf(way);
        all->half[e][l] = 0.10f + 0.85f * r4 * r4 * r4;
        all->bend[at] = (nth(h, 5) - 0.5f) * 0.5f;
        all->end[at] = nth(h, 8) < 0.5f ? 1.f : -1.f;
        all->broad[at] = 0.35f + 1.1f * r6 * r6;
        all->deep[at] = 0.35f + 0.65f * nth(h, 7);
        at++;
    }
}
HOT float scratches(V2 p, float wide, float px, float share, uint32_t seed, Wrap w, Scratches *all) {
    float x, y, most = 0.f;
    int32_t xi = steps_in(p.c[0], &x), yi = steps_in(p.c[1], &y);
    if (!all->is || all->x != xi || all->y != yi) scratched(all, xi, yi, share, seed, w);
    for (int g = 0; g < NEAR8; g++) {
        const F8 dx = x - all->cx[g], dy = y - all->cy[g], along8 = dx * all->c[g] + dy * all->s[g], t8 = ABS8(along8) / all->half[g];
        // Where there is none it is no number.
        const U8 in = (U8)(t8 < 1.f);
        uint64_t some[sizeof in / 8], any = 0;
        memcpy(some, &in, sizeof in);
        for (size_t i = 0; i < sizeof in / 8; i++) any |= some[i];
        if (!any) continue;
        for (int l = 0; l < LANES; l++) {
            if (!in[l]) continue;
            const int k = g * LANES + l;
            const float along = along8[l], t = t8[l];
            // Not quite straight, begun hard and let go: broad near its one end and a hair at the other.
            const float across = -dx[l] * all->s[g][l] + dy[l] * all->c[g][l] + all->bend[k] * along * along;
            const float e = along / all->half[g][l] * all->end[k], broad = wide * (1.f - t * t) * (1.f - 0.65f * e) * all->broad[k];
            const float seen = at_least(fmost(broad, px * 1.1f), 1e-6f);
            most = fmost(most, fwithin(1.f - fabsf(across) / seen, 0.f, 1.f) * sqrtf(broad / seen) * all->deep[k]);
        }
    }
    return most;
}
HOT void noise_scratches_body(V2s p, float wide, float px, float share, uint32_t seed, Wrap w, Floats out) {
    float *o = SPAN(out, 0, p.n);
    Scratches near;
    near.is = false;
    for (size_t i = 0; i < p.n; i++) o[i] = scratches(p.p[i], wide, px, share, seed, w, &near);
}
TWICE(noise_scratches, (V2s p, float wide, float px, float share, uint32_t seed, Wrap w, Floats out), (p, wide, px, share, seed, w, out))

// ------------------------------------------------------------------ rubbed one way for a cell, then another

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
    int32_t xi = steps_in(p.c[0], &x), yi = steps_in(p.c[1], &y);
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
        int32_t i = steps_in(p.p[k].c[0], &x), j = steps_in(p.p[k].c[1], &y), ij = plus(i, j);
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
        steps_in(p.p[k].c[0], &x);
        float half = fabsf(x * 2.f - 1.f);
        steps_in(p.p[k].c[1] - half * 0.75f, &y);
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
        int32_t sheet = steps_in(t + 0.5f, &x);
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
    int32_t row = around(steps_in(p.c[1], &y), w.n[1]);
    int32_t col = steps_in(p.c[0] / length + moved_by(row, shift, seed), &x);
    return (Brick){fleast(fleast(x, 1.f - x) * length, fleast(y, 1.f - y)), noise_hash(around(col, w.n[0]), row, 3, seed)};
}
float noise_head(V2 p, float length, float shift, uint32_t seed, int32_t rows) {
    float x, y;
    int32_t row = around(steps_in(p.c[1], &y), rows);
    steps_in(p.c[0] / length + moved_by(row, shift, seed), &x);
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
    int32_t n = steps_in(t, &f);
    // Slowly darker through the year, then all at once light again; no two years alike.
    float year = 0.55f + 0.45f * noise_unit(noise_hash(n, 9, 9, seed));
    return f * f * sqrtf(f) * (1.f - fwithin((f - 0.93f) / 0.07f, 0.f, 1.f)) * year;
}

/// How dark a log is so many years from its middle.
static float years(float t, uint32_t seed) {
    float f;
    int32_t n = steps_in(t, &f);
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
            int32_t mid = steps_in(p.c[0] / step, &none);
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
