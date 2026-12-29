// Blocks of sixteen pixels in sixteen bytes that turn into whatever a graphics card takes without being worked out anew (UASTC LDR 4x4): nineteen ways to write one, all of
// them ways ASTC has too, so what they mean is astc.c's; how the bits lie is their own. Its description, in the public domain, is on Basis Universal's wiki.
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include "small/in.h"

/// The bits a way begins with, and what it is made of: bits a weight, steps of the ends, parts, weights a pixel, channels, and which hints it has.
static const struct { uint8_t code, long_, weight, steps, parts, each, kinds, bias, bc1, clear; } WAY[19] = {
    {0x01, 4, 4, 19, 1, 1, 3, 1, 2, 0}, {0x35, 6, 2, 20, 1, 1, 3, 1, 2, 0}, {0x1d, 5, 3, 8, 2, 1, 3, 1, 2, 0}, {0x03, 5, 2, 7, 3, 1, 3, 1, 2, 0}, {0x13, 5, 2, 12, 2, 1, 3, 1, 2, 0}, {0x0b, 5, 3, 20, 1, 1, 3, 1, 2, 0},
    {0x1b, 5, 2, 18, 1, 2, 3, 1, 2, 0}, {0x07, 5, 2, 12, 2, 1, 3, 1, 2, 0}, {0x17, 5, 0, 0, 0, 0, 4, 0, 0, 1}, {0x0f, 5, 2, 8, 2, 1, 4, 1, 2, 1}, {0x02, 3, 4, 13, 1, 1, 4, 0, 1, 1}, {0x00, 2, 2, 13, 1, 2, 4, 0, 1, 1},
    {0x06, 3, 3, 19, 1, 1, 4, 0, 1, 1}, {0x1f, 5, 1, 20, 1, 2, 4, 1, 2, 1}, {0x0d, 5, 2, 20, 1, 1, 4, 1, 2, 1}, {0x05, 7, 4, 20, 1, 1, 2, 1, 2, 1}, {0x15, 6, 2, 20, 2, 1, 2, 1, 2, 1}, {0x25, 6, 2, 20, 1, 2, 2, 1, 2, 1}, {0x09, 4, 5, 11, 1, 1, 3, 1, 2, 0}};
enum { ONE_COLOR = 8, NO_BIAS = 13 };
/// The splits it has, each by the number ASTC knows it by: in two, in three, and those in two that another format has in three.
static const uint16_t TWO[30] = {28, 20, 16, 29, 91, 9, 107, 72, 149, 204, 50, 114, 496, 17, 78, 39, 252, 828, 43, 156, 116, 210, 476, 273, 684, 359, 246, 195, 694, 524};
static const uint16_t THREE[11] = {260, 74, 32, 156, 183, 15, 745, 0, 335, 902, 254}, TWO_OF_THREE[19] = {36, 48, 61, 137, 161, 183, 226, 281, 302, 307, 479, 495, 593, 594, 605, 799, 812, 988, 993};
static const uint8_t STEPS_OF[6] = {0, 0, 2, 5, 8, 11};               // of so many bits a weight
typedef struct { uint8_t of[16], first[3]; } Split;
static struct { Split two[30], three[11], other[19]; uint8_t near_end[21][256]; int weight[6][32]; } HAS;
static pthread_once_t has_once = PTHREAD_ONCE_INIT;
static Split split_of(int seed, int parts) {
    Split s = {{0}, {255, 255, 255}};
    for (int i = 0; i < 16; i++) { s.of[i] = (uint8_t)slim_part(seed, i & 3, i >> 2, 0, parts, true); if (s.first[s.of[i]] == 255) s.first[s.of[i]] = (uint8_t)i; }
    return s;
}
static void has_made(void) {
    for (int i = 0; i < 30; i++) HAS.two[i] = split_of(TWO[i], 2);
    for (int i = 0; i < 11; i++) HAS.three[i] = split_of(THREE[i], 3);
    for (int i = 0; i < 19; i++) HAS.other[i] = split_of(TWO_OF_THREE[i], 2);
    for (int s = 0; s < 21; s++) for (int x = 0; x < 256; x++) { int best = 0; for (int v = 0; v < slim_STEPS[s].many; v++) if (abs(slim_end_of(s, v) - x) < abs(slim_end_of(s, best) - x)) best = v; HAS.near_end[s][x] = (uint8_t)best; }
    for (int b = 1; b < 6; b++) for (int v = 0; v < 1 << b; v++) HAS.weight[b][v] = slim_weight_of(STEPS_OF[b], v);
}
static const Split *split_at(int way, uint32_t which) {
    static const Split WHOLE = {{0}, {0, 255, 255}};
    if (WAY[way].parts < 2) return &WHOLE;
    if (WAY[way].parts == 3) return which < 11 ? &HAS.three[which] : NULL;
    return way == 7 ? which < 19 ? &HAS.other[which] : NULL : which < 30 ? &HAS.two[which] : NULL;
}
static int left_bits(SlimSteps s, int n) { return s.threes ? (int[]){0, 2, 4, 5, 7, 8}[n] : (int[]){0, 3, 5, 7}[n]; }

typedef struct { uint8_t b[16]; int at; } Bits;
static void put(Bits *b, uint32_t x, int n) { for (int i = 0; i < n; i++, b->at++) if (b->at < 128) b->b[b->at >> 3] = (uint8_t)(b->b[b->at >> 3] | (x >> i & 1) << (b->at & 7)); }
static uint32_t take(const uint8_t *b, int *at, int n) { uint32_t x = 0; for (int i = 0; i < n; i++, (*at)++) if (*at < 128) x |= (uint32_t)(b[*at >> 3] >> (*at & 7) & 1) << i; return x; }

typedef struct { int way, which, plane, v[18], w[32]; float off; } Tried;
HOT int along(int a, int b, int w) { return ((a * 257 * (64 - w) + b * 257 * w + 32) >> 6) >> 8; }
/// The pixels of one, whoever wrote it. `clear` ways of two channels are grey and how much is there.
static void drawn(const Tried *t, uint8_t out[16][4]) {
    const Split *s = split_at(t->way, (uint32_t)t->which);
    const int kinds = WAY[t->way].kinds, each = WAY[t->way].each, steps = WAY[t->way].steps, bits = WAY[t->way].weight;
    for (int i = 0; i < 16; i++) for (int k = 0; k < 4; k++) {
        const int c = kinds == 2 ? k == 3 : k;
        if (c >= kinds) { out[i][k] = 255; continue; }
        const int *v = &t->v[(s->of[i] * kinds + c) * 2];
        out[i][k] = (uint8_t)along(slim_end_of(steps, v[0]), slim_end_of(steps, v[1]), HAS.weight[bits][t->w[i * each + (each == 2 && k == t->plane)]]);
    }
}
bool slim_uastc_shown(const uint8_t b[16], uint8_t out[16][4]) {
    pthread_once(&has_once, has_made);
    int way = 0, at;
    while (way < 19 && (b[0] & ((1u << WAY[way].long_) - 1)) != WAY[way].code) way++;
    if (way == 19) return false;
    at = WAY[way].long_;
    if (way == ONE_COLOR) { uint8_t c[4]; for (int k = 0; k < 4; k++) c[k] = (uint8_t)take(b, &at, 8); for (int i = 0; i < 16; i++) memcpy(out[i], c, 4); return true; }
    at += WAY[way].bc1 + 8 + (WAY[way].bias ? 5 : 0) + (WAY[way].clear ? 8 : 0);
    Tried t = {.way = way, .plane = WAY[way].kinds == 2 && WAY[way].each == 2 ? 3 : -1};
    if (WAY[way].parts > 1) t.which = (int)take(b, &at, WAY[way].parts == 3 ? 4 : 5);
    const Split *s = split_at(way, (uint32_t)t.which);
    if (!s) return false;
    if (WAY[way].each == 2 && WAY[way].kinds > 2) { t.plane = (int)take(b, &at, 2); if (t.plane >= WAY[way].kinds) return false; }
    const SlimSteps st = slim_STEPS[WAY[way].steps];
    const int n = WAY[way].kinds * 2 * WAY[way].parts, group = st.threes ? 5 : 3, base = st.threes ? 3 : 5;
    int d[20] = {0};
    if (st.threes || st.fives) for (int i = 0; i < n; i += group) {
        int g = (int)take(b, &at, left_bits(st, n - i < group ? n - i : group));
        for (int k = 0; k < group; k++, g /= base) if (i + k < 20) d[i + k] = g % base;
    }
    for (int i = 0; i < n; i++) { t.v[i] = d[i] << st.bits | (int)take(b, &at, st.bits); if (t.v[i] >= st.many) return false; }
    const int bits = WAY[way].weight;
    for (int i = 0; i < 16; i++) for (int l = 0; l < WAY[way].each; l++) t.w[i * WAY[way].each + l] = (int)take(b, &at, bits - (i == s->first[0] || i == s->first[1] || i == s->first[2]));
    drawn(&t, out);
    return true;
}

// ---- written
typedef struct { float c[4][16], w[4]; int kinds; } Px;
static void spread_of(const Px *p, const uint8_t *of, int part, int skip, float ends[2][4], float *left) {
    float mid[4] = {0.f}, m[4][4] = {{0.f}}, v[4], n = 0.f, all = 0.f, on = 0.f;
    for (int i = 0; i < 16; i++) if (of[i] == part) { n += 1.f; for (int k = 0; k < p->kinds; k++) mid[k] += p->c[k][i]; }
    for (int k = 0; k < p->kinds; k++) mid[k] /= mostf(n, 1.f);
    int top = skip == 0;
    for (int a = 0; a < p->kinds; a++) for (int b = a; b < p->kinds; b++) if (a != skip && b != skip) {
        float s = 0.f;
        for (int i = 0; i < 16; i++) if (of[i] == part) s += (p->c[a][i] - mid[a]) * (p->c[b][i] - mid[b]);
        m[a][b] = m[b][a] = s;
        if (a == b) { all += s; if (s > m[top][top]) top = a; }
    }
    for (int k = 0; k < 4; k++) v[k] = m[top][k];
    for (int again = 0; again < 5; again++) {
        float t[4], l = 0.f;
        for (int a = 0; a < 4; a++) { t[a] = 0.f; for (int b = 0; b < 4; b++) t[a] += m[a][b] * v[b]; l = mostf(l, fabsf(t[a])); }
        if (l < 1e-9f) break;
        for (int a = 0; a < 4; a++) v[a] = t[a] / l;
    }
    const float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]);
    float lo = 0.f, hi = 0.f;
    for (int k = 0; k < 4; k++) v[k] = l > 1e-6f ? v[k] / l : 0.f;
    for (int i = 0; i < 16; i++) if (of[i] == part) { float t = 0.f; for (int k = 0; k < p->kinds; k++) t += (p->c[k][i] - mid[k]) * v[k]; lo = leastf(lo, t); hi = mostf(hi, t); on += t * t; }
    for (int k = 0; k < p->kinds; k++) { ends[0][k] = withinf(mid[k] + v[k] * lo, 0.f, 255.f); ends[1][k] = withinf(mid[k] + v[k] * hi, 0.f, 255.f); }
    if (left) *left += all - on;
    if (skip >= 0) { ends[0][skip] = 255.f; ends[1][skip] = 0.f; for (int i = 0; i < 16; i++) { ends[0][skip] = leastf(ends[0][skip], p->c[skip][i]); ends[1][skip] = mostf(ends[1][skip], p->c[skip][i]); } }
}
static void try_way(const Px *p, int way, int which, int plane, float e[3][2][4], Tried *best) {
    const Split *s = split_at(way, (uint32_t)which);
    const int kinds = WAY[way].kinds, each = WAY[way].each, steps = WAY[way].steps, levels = 1 << WAY[way].weight, *W = HAS.weight[WAY[way].weight];
    Tried t = {.way = way, .which = which, .plane = plane};
    for (int again = 0; again < 3; again++) {
        float got[3][2][4], off = 0.f;
        for (int q = 0; q < WAY[way].parts; q++) for (int k = 0; k < kinds; k++) for (int h = 0; h < 2; h++) {
            const int v = HAS.near_end[steps][(int)(e[q][h][k] + .5f)];
            t.v[(q * kinds + k) * 2 + h] = v;
            got[q][h][k] = (float)slim_end_of(steps, v);
        }
        for (int i = 0; i < 16; i++) for (int l = 0; l < each; l++) {
            const float (*g)[4] = (const float (*)[4])got[s->of[i]];
            float up = 0.f, down = 0.f;
            for (int k = 0; k < kinds; k++) if (each == 1 || (k == plane) == l) { const float d = g[1][k] - g[0][k]; up += d * (p->c[k][i] - g[0][k]) * p->w[k]; down += d * d * p->w[k]; }
            const int near_ = slim_in((int)((down > 0.f ? up / down : 0.f) * (float)(levels - 1) + .5f), 0, levels - 1);
            float least_ = FLT_MAX;
            for (int v = near_ > 0 ? near_ - 1 : 0; v <= near_ + 1 && v < levels; v++) {
                const float w = (float)W[v] / 64.f;
                float o = 0.f;
                for (int k = 0; k < kinds; k++) if (each == 1 || (k == plane) == l) { const float d = g[0][k] + (g[1][k] - g[0][k]) * w - p->c[k][i]; o += d * d * p->w[k]; }
                if (o < least_) { least_ = o; t.w[i * each + l] = v; }
            }
            off += least_;
        }
        t.off = off;
        if (off < best->off) *best = t;
        for (int q = 0; q < WAY[way].parts; q++) for (int k = 0; k < kinds; k++) {
            float aa = 0.f, ab = 0.f, bb = 0.f, ax = 0.f, bx = 0.f;
            for (int i = 0; i < 16; i++) if (s->of[i] == q) { const float b = (float)W[t.w[i * each + (each == 2 && k == plane)]] / 64.f, a = 1.f - b; aa += a * a; ab += a * b; bb += b * b; ax += a * p->c[k][i]; bx += b * p->c[k][i]; }
            const float det = aa * bb - ab * ab;
            if (det < 1e-3f) continue;
            e[q][0][k] = withinf((ax * bb - bx * ab) / det, 0.f, 255.f);
            e[q][1][k] = withinf((bx * aa - ax * ab) / det, 0.f, 255.f);
        }
    }
}
/// How the block is to be written in ETC1 where a card has no more than that: which way it is halved, whether the halves' colours are told apart by a step, and how far
/// each one's shades lie apart; found as whoever turns it into that will use it.
typedef struct { uint32_t flip, step, t[2]; } Halves;
static int64_t half_off(const uint8_t px[16][4], bool flip, int half, const int c[3], uint32_t *t) {
    int64_t best = INT64_MAX;
    for (uint32_t k = 0; k < 8; k++) {
        int64_t sum = 0;
        for (int i = 0; i < 16; i++) {
            if ((flip ? i >> 3 : (i & 3) >> 1) != half) continue;
            int least_ = INT32_MAX;
            for (int s = 0; s < 4; s++) { int o = 0; for (int q = 0; q < 3; q++) { const int d = slim_in(c[q] + slim_SHADES[k][s], 0, 255) - px[i][q]; o += d * d; } if (o < least_) least_ = o; }
            sum += least_;
        }
        if (sum < best) { best = sum; *t = k; }
    }
    return best;
}
static Halves halves_of(const uint8_t px[16][4]) {
    Halves out = {0};
    int64_t best = INT64_MAX;
    for (uint32_t flip = 0; flip < 2; flip++) {
        int sum[2][3] = {{0}};
        for (int i = 0; i < 16; i++) for (int k = 0; k < 3; k++) sum[flip ? i >> 3 : (i & 3) >> 1][k] += px[i][k];
        for (uint32_t step = 0; step < 2; step++) {
            const int most_ = step ? 31 : 15;
            int c[2][3];
            Halves h = {flip, step, {0}};
            for (int s = 0; s < 2; s++) for (int k = 0; k < 3; k++) c[s][k] = (sum[s][k] * most_ + 1020) / (8 * 255);
            if (step) for (int k = 0; k < 3; k++) c[1][k] = c[0][k] + slim_in(c[1][k] - c[0][k], -4, 3);
            for (int s = 0; s < 2; s++) for (int k = 0; k < 3; k++) c[s][k] = step ? c[s][k] << 3 | c[s][k] >> 2 : c[s][k] * 17;
            int64_t off = half_off(px, flip, 0, c[0], &h.t[0]);
            off += half_off(px, flip, 1, c[1], &h.t[1]);
            if (off < best) { best = off; out = h; }
        }
    }
    return out;
}
/// The same of its fourth channel in EAC, sixteen tables of steps: of each the middle ones, which place it, and all of them.
static const int8_t EAC[16][4] = {{2, 5, 8, 14}, {2, 6, 9, 12}, {1, 4, 7, 12}, {1, 3, 5, 12}, {2, 5, 7, 11}, {2, 6, 8, 10}, {3, 6, 7, 10}, {2, 4, 7, 10}, {1, 5, 7, 9}, {1, 4, 7, 9}, {1, 3, 7, 9}, {1, 4, 6, 9}, {2, 3, 6, 9}, {0, 1, 2, 9}, {3, 5, 7, 8}, {2, 4, 6, 8}};
static uint32_t clear_of(const uint8_t px[16][4]) {
    int lo = 255, hi = 0;
    for (int i = 0; i < 16; i++) { if (px[i][3] < lo) lo = px[i][3]; if (px[i][3] > hi) hi = px[i][3]; }
    if (lo == hi) return 13 | 1 << 4;
    uint32_t out = 0;
    int64_t best = INT64_MAX;
    for (int t = 0; t < 16; t++) {
        const int top = EAC[t][3], under = t == 13 ? -10 : -top - 1, c = (int)roundf((float)lo + (float)(hi - lo) * (float)-under / (float)(top - under));
        const int about = (hi - lo) / (top - under);
        for (int by = about > 1 ? about - 1 : 1; by <= about + 2 && by < 16; by++) {
            int64_t sum = 0;
            for (int i = 0; i < 16; i++) { int l = INT32_MAX; for (int s = 0; s < 8; s++) { const int x = s < 4 ? EAC[t][s] : -EAC[t][s - 4] - 1, d = slim_in(c + x * by, 0, 255) - px[i][3]; if (d * d < l) l = d * d; } sum += l; }
            if (sum < best) { best = sum; out = (uint32_t)t | (uint32_t)by << 4; }
        }
    }
    return out;
}
/// A part's first weight has one bit less: where it would need it, the ends change places.
static void set_right(Tried *t) {
    const int kinds = WAY[t->way].kinds, each = WAY[t->way].each, bits = WAY[t->way].weight;
    const Split *s = split_at(t->way, (uint32_t)t->which);
    for (int q = 0; q < WAY[t->way].parts; q++) for (int l = 0; l < each; l++) if (t->w[s->first[q] * each + l] >> (bits - 1)) {
        for (int i = 0; i < 16; i++) if (s->of[i] == q) t->w[i * each + l] = (1 << bits) - 1 - t->w[i * each + l];
        for (int k = 0; k < kinds; k++) if (each == 1 || (k == t->plane) == l) { int *v = &t->v[(q * kinds + k) * 2]; const int x = v[0]; v[0] = v[1]; v[1] = x; }
    }
}
static void one_color(const uint8_t c[4], uint8_t out[16]);
static void written(const Tried *of, uint8_t out[16]) {
    const Tried t = *of;
    if (t.way == ONE_COLOR) { one_color((const uint8_t[4]){(uint8_t)t.v[0], (uint8_t)t.v[1], (uint8_t)t.v[2], (uint8_t)t.v[3]}, out); return; }
    const int way = t.way, kinds = WAY[way].kinds, each = WAY[way].each, bits = WAY[way].weight, n = kinds * 2 * WAY[way].parts;
    const Split *s = split_at(way, (uint32_t)t.which);
    const SlimSteps st = slim_STEPS[WAY[way].steps];
    uint8_t px[16][4];
    drawn(&t, px);
    const Halves h = halves_of((const uint8_t (*)[4])px);
    Bits b = {{0}, 0};
    put(&b, WAY[way].code, WAY[way].long_);
    put(&b, 0, WAY[way].bc1);
    put(&b, h.flip, 1);
    put(&b, h.step, 1);
    put(&b, h.t[0], 3);
    put(&b, h.t[1], 3);
    if (WAY[way].bias) put(&b, NO_BIAS, 5);
    if (WAY[way].clear) put(&b, clear_of((const uint8_t (*)[4])px), 8);
    if (WAY[way].parts > 1) put(&b, (uint32_t)t.which, WAY[way].parts == 3 ? 4 : 5);
    if (each == 2 && kinds > 2) put(&b, (uint32_t)t.plane, 2);
    const int group = st.threes ? 5 : 3, base = st.threes ? 3 : 5;
    if (st.threes || st.fives) for (int i = 0; i < n; i += group) {
        const int some = n - i < group ? n - i : group;
        int g = 0;
        for (int k = some; k--;) g = g * base + (t.v[i + k] >> st.bits);
        put(&b, (uint32_t)g, left_bits(st, some));
    }
    for (int i = 0; i < n; i++) put(&b, (uint32_t)t.v[i] & ((1u << st.bits) - 1), st.bits);
    for (int i = 0; i < 16; i++) for (int l = 0; l < each; l++) put(&b, (uint32_t)t.w[i * each + l], bits - (i == s->first[0] || i == s->first[1] || i == s->first[2]));
    memcpy(out, b.b, 16);
}
static void one_color(const uint8_t c[4], uint8_t out[16]) {
    Bits b = {{0}, 0};
    int64_t best = INT64_MAX;
    uint32_t is[6] = {0};
    // The nearest ETC1 has: a colour, how far apart its shades, and which of them.
    for (uint32_t step = 0; step < 2; step++) for (uint32_t t = 0; t < 8; t++) for (uint32_t s = 0; s < 4; s++) {
        uint32_t v[3];
        int64_t off = 0;
        for (int k = 0; k < 3; k++) {
            const int most_ = step ? 31 : 15, x = slim_in(((c[k] - slim_SHADES[t][s]) * most_ + 127) / 255, 0, most_), d = slim_in((step ? x << 3 | x >> 2 : x * 17) + slim_SHADES[t][s], 0, 255) - c[k];
            v[k] = (uint32_t)x;
            off += d * d;
        }
        if (off < best) { best = off; is[0] = step; is[1] = t; is[2] = s; for (int k = 0; k < 3; k++) is[3 + k] = v[k]; }
    }
    put(&b, WAY[ONE_COLOR].code, WAY[ONE_COLOR].long_);
    for (int k = 0; k < 4; k++) put(&b, c[k], 8);
    put(&b, is[0], 1); put(&b, is[1], 3); put(&b, is[2], 2); put(&b, is[3], 5); put(&b, is[4], 5); put(&b, is[5], 5);
    memcpy(out, b.b, 16);
}
static Px px_of(const uint8_t (*px)[4], SlimIs is, bool clear) {
    Px p = {.kinds = 3, .w = {is == SLIM_COLOR ? .9f : 1.f, is == SLIM_COLOR ? 1.5f : 1.f, is == SLIM_COLOR ? .6f : is == SLIM_NORMAL ? .5f : 1.f, 1.f}};
    for (int i = 0; i < 16; i++) { for (int k = 0; k < 4; k++) p.c[k][i] = k == 3 && !clear ? 255.f : (float)px[i][k]; if (clear && px[i][3] != 255) p.kinds = 4; }
    return p;
}
/// The best way for a block by itself.
static Tried best_of(const Px *p, int fine) {
    bool one = true;
    for (int i = 1; i < 16; i++) for (int k = 0; k < 4; k++) one &= p->c[k][i] == p->c[k][0];
    Tried best = {.way = ONE_COLOR};
    if (one) { for (int k = 0; k < 4; k++) best.v[k] = (int)p->c[k][0]; return best; }
    best.off = FLT_MAX;
    static const uint8_t ALL[16] = {0};
    const bool whole_ = p->kinds == 3;
    float e[3][2][4], line[3][2][4];
    spread_of(p, ALL, 0, -1, line[0], NULL);
    static const int8_t SOLID[] = {0, 5, 18, -1}, CLEAR[] = {10, 12, 14, -1};
    for (const int8_t *w = whole_ ? SOLID : CLEAR; *w >= 0; w++) { memcpy(e, line, sizeof e); try_way(p, *w, 0, -1, e, &best); }
    const float well = 16.f * (fine >= 80 ? .5f : fine >= 50 ? 2.f : 6.f);
    if (best.off > well) for (int k = 0; k < p->kinds; k++) { float again[3][2][4]; spread_of(p, ALL, 0, k, e[0], NULL); memcpy(again, e, sizeof e); try_way(p, whole_ ? 6 : 11, 0, k, e, &best); if (!whole_ && k == 3) try_way(p, 13, 0, k, again, &best); }
    if (best.off > well) {
        // The splits whose parts lie nearest to a line each.
        float left[30];
        int few[4] = {0};
        const int want = fine >= 80 ? 4 : fine >= 50 ? 2 : 1;
        for (int s = 0; s < 30; s++) { left[s] = 0.f; for (int q = 0; q < 2; q++) spread_of(p, HAS.two[s].of, q, -1, e[q], &left[s]); }
        for (int f = 0; f < want; f++) { int l = 0; for (int s = 1; s < 30; s++) if (left[s] < left[l]) l = s; few[f] = l; left[l] = FLT_MAX; }
        for (int f = 0; f < want; f++) for (int w = 0; w < (whole_ ? 2 : 1); w++) { for (int q = 0; q < 2; q++) spread_of(p, HAS.two[few[f]].of, q, -1, e[q], NULL); try_way(p, whole_ ? w ? 4 : 2 : 9, few[f], -1, e, &best); }
        if (whole_ && fine >= 80 && best.off > well) for (int s = 0; s < 11; s++) { for (int q = 0; q < 3; q++) spread_of(p, HAS.three[s].of, q, -1, e[q], NULL); try_way(p, 3, s, -1, e, &best); }
    }
    set_right(&best);
    return best;
}
/// How far off a block is that has another's weights: with ends of its own, or with the other's too.
static float with_weights(const Px *p, Tried *t, bool ends) {
    const Split *s = split_at(t->way, (uint32_t)t->which);
    const int kinds = WAY[t->way].kinds, each = WAY[t->way].each, steps = WAY[t->way].steps, *W = HAS.weight[WAY[t->way].weight];
    float off = 0.f;
    for (int k = 0; k < kinds; k++) {
        float w[16], o = 0.f;
        for (int i = 0; i < 16; i++) w[i] = (float)W[t->w[i * each + (each == 2 && k == t->plane)]] / 64.f;
        for (int q = 0; q < WAY[t->way].parts; q++) {
            int *v = &t->v[(q * kinds + k) * 2];
            if (ends) {
                float aa = 0.f, ab = 0.f, bb = 0.f, ax = 0.f, bx = 0.f;
                for (int i = 0; i < 16; i++) { const float in = s->of[i] == q ? 1.f : 0.f, b = w[i], a = 1.f - b, x = p->c[k][i]; aa += a * a * in; ab += a * b * in; bb += b * b * in; ax += a * x * in; bx += b * x * in; }
                const float det = aa * bb - ab * ab, n = aa + 2.f * ab + bb;
                const float lo = det < 1e-3f ? (ax + bx) / n : (ax * bb - bx * ab) / det, hi = det < 1e-3f ? lo : (bx * aa - ax * ab) / det;
                v[0] = HAS.near_end[steps][(int)(withinf(lo, 0.f, 255.f) + .5f)];
                v[1] = HAS.near_end[steps][(int)(withinf(hi, 0.f, 255.f) + .5f)];
            }
            const float a = (float)slim_end_of(steps, v[0]), b = (float)slim_end_of(steps, v[1]) - a;
            for (int i = 0; i < 16; i++) { const float d = a + b * w[i] - p->c[k][i]; o += s->of[i] == q ? d * d : 0.f; }
        }
        off += o * p->w[k];
    }
    return off;
}

enum { STRIP = 2048, LATELY = 48 };
typedef struct { const uint8_t (*px)[4]; size_t n; SlimIs is; bool clear; int fine; uint8_t *out; } Work;
static void some_blocks(void *of, size_t from, size_t to) {
    const Work *w = of;
    // Blocks tell their weights last: where one gets by with those of a block told lately, eight bytes or more are a repeat, which costs two when all is packed.
    const float worth = w->fine >= 95 ? 0.f : powf(2.f, (float)(70 - w->fine) / 14.f);
    for (size_t s = from; s < to; s++) {
        Tried had[LATELY];
        size_t n = 0;
        for (size_t i = s * STRIP; i < (s + 1) * STRIP && i < w->n; i++) {
            const Px p = px_of(w->px + i * 16, w->is, w->clear);
            Tried t = best_of(&p, w->fine);
            if (worth > 0.f && t.way != ONE_COLOR) {
                float all = 0.f;
                for (int k = 0; k < p.kinds; k++) { float m = 0.f, two = 0.f; for (int q = 0; q < 16; q++) m += p.c[k][q] / 16.f; for (int q = 0; q < 16; q++) two += (p.c[k][q] - m) * (p.c[k][q] - m); all += two * p.w[k]; }
                // Never so much that what there is to see in the block goes.
                const float most_ = t.off + .25f * all + 4.f;
                float least_ = t.off;
                Tried now = t;
                bool other = false;
                for (size_t q = 0; q < n && q < LATELY; q++) {
                    if ((WAY[had[q].way].kinds == 4) != (p.kinds == 4)) continue;
                    for (int ends = 0; ends < 2; ends++) {
                        Tried x = had[q];
                        const float off = with_weights(&p, &x, ends), is_ = off - worth * (ends ? 50.f : 105.f);
                        if (off < most_ && is_ < least_) { least_ = is_; now = x; now.off = off; other = true; }
                    }
                }
                t = now;
                if (!other) had[n++ % LATELY] = t;
            }
            written(&t, w->out + i * 16);
        }
    }
}
void slim_uastc(const uint8_t (*px)[4], size_t blocks, SlimIs is, bool clear, int fine, unsigned threads, uint8_t *out) {
    pthread_once(&has_once, has_made);
    share((blocks + STRIP - 1) / STRIP, 1, threads, some_blocks, &(Work){px, blocks, is, clear, fine, out});
}
