// Blocks as phones hold them (ASTC, the kind for plain colour), read and written: a line or two of colours, and for each pixel how far along, told for fewer places than there
// are pixels where that will do. Khronos Data Format Specification 1.4, chapter 23.
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include "small/in.h"

const SlimSteps slim_STEPS[21] = {{1, 0, 0, 2}, {0, 1, 0, 3}, {2, 0, 0, 4}, {0, 0, 1, 5}, {1, 1, 0, 6}, {3, 0, 0, 8}, {1, 0, 1, 10}, {2, 1, 0, 12}, {4, 0, 0, 16}, {2, 0, 1, 20}, {3, 1, 0, 24}, {5, 0, 0, 32},
    {3, 0, 1, 40}, {4, 1, 0, 48}, {6, 0, 0, 64}, {4, 0, 1, 80}, {5, 1, 0, 96}, {7, 0, 0, 128}, {5, 0, 1, 160}, {6, 1, 0, 192}, {8, 0, 0, 256}};

// ---- numbers as they are written there, made whole again
int slim_end_of(int steps, int v) {
    const SlimSteps s = slim_STEPS[steps];
    const int bits = v & ((1 << s.bits) - 1), d = v >> s.bits;
    if (!s.threes && !s.fives) { int x = 0; for (int have = 8; have > 0; have -= s.bits) x |= have >= s.bits ? bits << (have - s.bits) : bits >> (s.bits - have); return x; }
    const int a = bits & 1, b = bits >> 1 & 1, c = bits >> 2 & 1, e = bits >> 3 & 1, f = bits >> 4 & 1, g = bits >> 5 & 1;
    int by = 0, more = 0;
    if (s.threes) switch (s.bits) {
        case 1: by = 204; break;
        case 2: by = 93; more = b * 0x116; break;
        case 3: by = 44; more = c * 0x10a | b * 0x85; break;
        case 4: by = 22; more = e * 0x104 | c * 0x82 | b * 0x41; break;
        case 5: by = 11; more = f * 0x102 | e * 0x81 | c * 0x40 | b * 0x20; break;
        default: by = 5; more = g * 0x101 | f * 0x80 | e * 0x40 | c * 0x20 | b * 0x10; break;
    } else switch (s.bits) {
        case 1: by = 113; break;
        case 2: by = 54; more = b * 0x10c; break;
        case 3: by = 26; more = c * 0x105 | b * 0x82; break;
        case 4: by = 13; more = e * 0x102 | c * 0x81 | b * 0x40; break;
        default: by = 6; more = f * 0x101 | e * 0x80 | c * 0x40 | b * 0x20; break;
    }
    const int t = (d * by + more) ^ (a ? 511 : 0);
    return (a ? 0x80 : 0) | t >> 2;
}
int slim_weight_of(int steps, int v) {
    const SlimSteps s = slim_STEPS[steps];
    const int bits = v & ((1 << s.bits) - 1), d = v >> s.bits, a = bits & 1, b = bits >> 1 & 1, c = bits >> 2 & 1;
    int x;
    if (!s.threes && !s.fives) { x = 0; for (int have = 6; have > 0; have -= s.bits) x |= have >= s.bits ? bits << (have - s.bits) : bits >> (s.bits - have); }
    else if (!s.bits) x = s.threes ? (int[]){0, 32, 63}[d] : (int[]){0, 16, 32, 47, 63}[d];
    else {
        const int by = s.threes ? s.bits == 1 ? 50 : s.bits == 2 ? 23 : 11 : s.bits == 1 ? 28 : 13;
        const int more = s.bits == 1 ? 0 : s.bits == 3 ? c * 0x42 | b * 0x21 : s.threes ? b * 0x45 : b * 0x42;
        const int t = (d * by + more) ^ (a ? 127 : 0);
        x = (a ? 0x20 : 0) | t >> 2;
    }
    return x > 32 ? x + 1 : x;
}
/// Which of a block's parts a pixel is of.
int slim_part(int seed, int x, int y, int z, int parts, bool few) {
    if (few) { x <<= 1; y <<= 1; z <<= 1; }
    seed += (parts - 1) * 1024;
    uint32_t r = (uint32_t)seed;
    r ^= r >> 15; r -= r << 17; r += r << 7; r += r << 4; r ^= r >> 5; r += r << 16; r ^= r >> 7; r ^= r >> 3; r ^= r << 6; r ^= r >> 17;
    uint8_t s[12];
    for (int i = 0; i < 8; i++) s[i] = (uint8_t)(r >> 4 * i & 15);
    s[8] = (uint8_t)(r >> 18 & 15); s[9] = (uint8_t)(r >> 22 & 15); s[10] = (uint8_t)(r >> 26 & 15); s[11] = (uint8_t)((r >> 30 | r << 2) & 15);
    for (int i = 0; i < 12; i++) s[i] = (uint8_t)(s[i] * s[i]);
    const int one = seed & 1 ? seed & 2 ? 4 : 5 : parts == 3 ? 6 : 5, two = seed & 1 ? parts == 3 ? 6 : 5 : seed & 2 ? 4 : 5, three = seed & 16 ? one : two;
    for (int i = 0; i < 8; i++) s[i] = (uint8_t)(s[i] >> (i & 1 ? two : one));
    for (int i = 8; i < 12; i++) s[i] = (uint8_t)(s[i] >> three);
    const int a = (s[0] * x + s[1] * y + s[10] * z + (int)(r >> 14)) & 63, b = (s[2] * x + s[3] * y + s[11] * z + (int)(r >> 10)) & 63;
    const int c = parts < 3 ? 0 : (s[4] * x + s[5] * y + s[8] * z + (int)(r >> 6)) & 63, d = parts < 4 ? 0 : (s[6] * x + s[7] * y + s[9] * z + (int)(r >> 2)) & 63;
    return a >= b && a >= c && a >= d ? 0 : b >= c && b >= d ? 1 : c >= d ? 2 : 3;
}

// ---- several numbers in a row, five with a third each in eight bits more, three with a fifth each in seven
static int row_bits(SlimSteps s, int n) { return n * s.bits + (s.threes ? (8 * n + 4) / 5 : s.fives ? (7 * n + 2) / 3 : 0); }
static uint32_t bits_at(const uint8_t b[16], int at, int n) { uint32_t x = 0; for (int i = 0; i < n; i++) if (at + i < 128 && at + i >= 0) x |= (uint32_t)(b[(at + i) >> 3] >> ((at + i) & 7) & 1) << i; return x; }
static void set_bits(uint8_t b[16], int at, int n, uint32_t x) { for (int i = 0; i < n; i++) if (at + i < 128) b[(at + i) >> 3] = (uint8_t)(b[(at + i) >> 3] | (x >> i & 1) << ((at + i) & 7)); }
static void threes_of(int t, int o[5]) {
    int c;
    if ((t >> 2 & 7) == 7) { c = (t >> 5 & 7) << 2 | (t & 3); o[4] = o[3] = 2; } else { c = t & 31; if ((t >> 5 & 3) == 3) { o[4] = 2; o[3] = t >> 7 & 1; } else { o[4] = t >> 7 & 1; o[3] = t >> 5 & 3; } }
    if ((c & 3) == 3) { o[2] = 2; o[1] = c >> 4 & 1; o[0] = (c >> 3 & 1) << 1 | ((c >> 2 & 1) & ~(c >> 3 & 1)); }
    else if ((c >> 2 & 3) == 3) { o[2] = 2; o[1] = 2; o[0] = c & 3; }
    else { o[2] = c >> 4 & 1; o[1] = c >> 2 & 3; o[0] = (c >> 1 & 1) << 1 | ((c & 1) & ~(c >> 1 & 1)); }
}
static void fives_of(int q, int o[3]) {
    if ((q >> 1 & 3) == 3 && !(q >> 5 & 3)) { o[2] = (q & 1) << 2 | ((q >> 4 & 1) & ~(q & 1)) << 1 | ((q >> 3 & 1) & ~(q & 1)); o[1] = o[0] = 4; return; }
    int c;
    if ((q >> 1 & 3) == 3) { o[2] = 4; c = (q >> 3 & 3) << 3 | (~(q >> 5) & 3) << 1 | (q & 1); } else { o[2] = q >> 5 & 3; c = q & 31; }
    if ((c & 7) == 5) { o[1] = 4; o[0] = c >> 3 & 3; } else { o[1] = c >> 3 & 3; o[0] = c & 7; }
}
/// Where the bits of a group's one number lie among its values.
static const int T_CUT[5] = {2, 2, 1, 2, 1}, Q_CUT[3] = {3, 2, 2};
static void row_read(const uint8_t b[16], int at, SlimSteps s, int n, int *out) {
    const int group = s.threes ? 5 : s.fives ? 3 : 1;
    for (int i = 0; i < n; i += group) {
        int low[5] = {0}, g = 0, got = 0, d[5] = {0};
        for (int k = 0; k < group; k++) {
            // What lies behind the last number is not there, and counts as zeroes.
            low[k] = i + k < n ? (int)bits_at(b, at, s.bits) : 0;
            if (i + k < n) at += s.bits;
            const int cut = s.threes ? T_CUT[k] : s.fives ? Q_CUT[k] : 0;
            if (i + k < n) { g |= (int)bits_at(b, at, cut) << got; at += cut; }
            got += cut;
        }
        if (s.threes) threes_of(g, d); else if (s.fives) fives_of(g, d);
        for (int k = 0; k < group && i + k < n; k++) out[i + k] = d[k] << s.bits | low[k];
    }
}
static uint8_t T_PUT[243], Q_PUT[125];
static pthread_once_t put_once = PTHREAD_ONCE_INIT;
static void put_made(void) {
    // Of several that say the same the lowest, which leaves the most of what is cut off at zero.
    for (int g = 255; g >= 0; g--) { int d[5]; threes_of(g, d); T_PUT[d[0] + 3 * (d[1] + 3 * (d[2] + 3 * (d[3] + 3 * d[4])))] = (uint8_t)g; }
    for (int g = 127; g >= 0; g--) { int d[3]; fives_of(g, d); Q_PUT[d[0] + 5 * (d[1] + 5 * d[2])] = (uint8_t)g; }
}
static void row_write(uint8_t b[16], int at, SlimSteps s, int n, const int *v) {
    pthread_once(&put_once, put_made);
    const int group = s.threes ? 5 : s.fives ? 3 : 1;
    for (int i = 0; i < n; i += group) {
        int g = 0;
        for (int k = group; k--;) g = g * (s.threes ? 3 : 5) + (i + k < n ? v[i + k] >> s.bits : 0);
        g = s.threes ? T_PUT[g] : s.fives ? Q_PUT[g] : 0;
        for (int k = 0; k < group && i + k < n; k++) {
            set_bits(b, at, s.bits, (uint32_t)v[i + k] & ((1u << s.bits) - 1));
            at += s.bits;
            const int cut = s.threes ? T_CUT[k] : s.fives ? Q_CUT[k] : 0;
            set_bits(b, at, cut, (uint32_t)g & ((1u << cut) - 1));
            g >>= cut;
            at += cut;
        }
    }
}

// ---- how a block's weights lie: so many across and down, in such steps, one or two a place
typedef struct { int across, down, steps; bool two; } Grid;
static bool grid_of(int mode, Grid *g) {
    if ((mode & 0x1ff) == 0x1fc || !(mode & 15)) return false;
    const int a = mode >> 5 & 3;
    int b = mode >> 7 & 3, r = mode >> 4 & 1;
    bool high = mode >> 9 & 1;
    g->two = mode >> 10 & 1;
    if (mode & 3) {
        r |= (mode & 3) << 1;
        switch (mode >> 2 & 3) {
            case 0: g->across = b + 4; g->down = a + 2; break;
            case 1: g->across = b + 8; g->down = a + 2; break;
            case 2: g->across = a + 2; g->down = b + 8; break;
            default: if (b & 2) { g->across = (b & 1) + 2; g->down = a + 2; } else { g->across = a + 2; g->down = (b & 1) + 6; }
        }
    } else {
        r |= (mode >> 2 & 3) << 1;
        switch (b) {
            case 0: g->across = 12; g->down = a + 2; break;
            case 1: g->across = a + 2; g->down = 12; break;
            case 2: g->across = a + 6; g->down = (mode >> 9 & 3) + 6; high = g->two = false; break;
            default: if (a > 1) return false; g->across = a ? 10 : 6; g->down = a ? 6 : 10;
        }
    }
    if (r < 2) return false;
    g->steps = r - 2 + (high ? 6 : 0);
    return true;
}
/// Of each pixel the four places round it and what each counts, of 16.
typedef struct { uint8_t at[64][4], much[64][4]; } Between;
static void between(int side, int across, int down, Between *out) {
    const int d = (1024 + side / 2) / (side - 1);
    for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) {
        const int gx = (d * x * (across - 1) + 32) >> 6, gy = (d * y * (down - 1) + 32) >> 6, fx = gx & 15, fy = gy & 15, at = (gx >> 4) + (gy >> 4) * across, i = y * side + x;
        const int w11 = (fx * fy + 8) >> 4, w[4] = {16 - fx - fy + w11, fx - w11, fy - w11, w11}, p[4] = {at, at + 1, at + across, at + across + 1};
        for (int k = 0; k < 4; k++) { out->at[i][k] = (uint8_t)(w[k] ? p[k] : at); out->much[i][k] = (uint8_t)w[k]; }
    }
}

// ---- read
static int held(int x) { return x < 0 ? 0 : x > 255 ? 255 : x; }
static void given(int *a, int *b) { *b >>= 1; *b |= *a & 0x80; *a >>= 1; *a &= 63; if (*a & 32) *a -= 64; }
static void pale(int c[4]) { c[0] = (c[0] + c[2]) >> 1; c[1] = (c[1] + c[2]) >> 1; }
/// The two ends of a line from their numbers; false for the kinds of brighter than white.
static bool ends_of(int kind, int v[8], int e[2][4]) {
#define END(k, r, g, b, a) do { e[k][0] = r; e[k][1] = g; e[k][2] = b; e[k][3] = a; } while (0)
    switch (kind) {
        case 0: END(0, v[0], v[0], v[0], 255); END(1, v[1], v[1], v[1], 255); return true;
        case 1: { const int l = v[0] >> 2 | (v[1] & 0xc0), h = l + (v[1] & 0x3f) > 255 ? 255 : l + (v[1] & 0x3f); END(0, l, l, l, 255); END(1, h, h, h, 255); return true; }
        case 4: END(0, v[0], v[0], v[0], v[2]); END(1, v[1], v[1], v[1], v[3]); return true;
        case 5: given(&v[1], &v[0]); given(&v[3], &v[2]); END(0, v[0], v[0], v[0], v[2]); END(1, held(v[0] + v[1]), held(v[0] + v[1]), held(v[0] + v[1]), held(v[2] + v[3])); return true;
        case 6: END(0, v[0] * v[3] >> 8, v[1] * v[3] >> 8, v[2] * v[3] >> 8, 255); END(1, v[0], v[1], v[2], 255); return true;
        case 10: END(0, v[0] * v[3] >> 8, v[1] * v[3] >> 8, v[2] * v[3] >> 8, v[4]); END(1, v[0], v[1], v[2], v[5]); return true;
        case 8: case 12: {
            const int a0 = kind == 12 ? v[6] : 255, a1 = kind == 12 ? v[7] : 255;
            if (v[1] + v[3] + v[5] >= v[0] + v[2] + v[4]) { END(0, v[0], v[2], v[4], a0); END(1, v[1], v[3], v[5], a1); } else { END(0, v[1], v[3], v[5], a1); END(1, v[0], v[2], v[4], a0); pale(e[0]); pale(e[1]); }
            return true;
        }
        case 9: case 13: {
            for (int k = 0; k < (kind == 13 ? 8 : 6); k += 2) given(&v[k + 1], &v[k]);
            const int a0 = kind == 13 ? v[6] : 255, a1 = kind == 13 ? held(v[6] + v[7]) : 255;
            if (v[1] + v[3] + v[5] >= 0) { END(0, v[0], v[2], v[4], held(a0)); END(1, held(v[0] + v[1]), held(v[2] + v[3]), held(v[4] + v[5]), a1); }
            else { END(0, v[0] + v[1], v[2] + v[3], v[4] + v[5], a1); END(1, v[0], v[2], v[4], a0); pale(e[0]); pale(e[1]); }
            for (int i = 0; i < 2; i++) for (int k = 0; k < 4; k++) e[i][k] = held(e[i][k]);
            return true;
        }
        default: return false;
    }
#undef END
}
HOT int mixed(int a, int b, int w, bool seen) { const int x = a << 8 | (seen ? 0x80 : a), y = b << 8 | (seen ? 0x80 : b); return ((x * (64 - w) + y * w + 32) >> 6) >> 8; }
bool slim_astc_shown(const uint8_t b[16], int side, bool seen, uint8_t (*out)[4]) {
    const int mode = (int)bits_at(b, 0, 11);
    if ((mode & 0x1ff) == 0x1fc) {
        // One colour throughout.
        if (mode & 0x200) return false;
        for (int i = 0; i < side * side; i++) for (int k = 0; k < 4; k++) out[i][k] = b[9 + 2 * k];
        return true;
    }
    Grid g;
    if (!grid_of(mode, &g) || g.across > side || g.down > side) return false;
    const SlimSteps ws = slim_STEPS[g.steps];
    const int places_ = g.across * g.down * (g.two ? 2 : 1), wbits = row_bits(ws, places_), parts = (int)bits_at(b, 11, 2) + 1;
    if (places_ > 64 || wbits < 24 || wbits > 96 || (g.two && parts == 4)) return false;
    int kind[4], at = 17, end = 128 - wbits, seed = 0, numbers = 0;
    if (parts == 1) kind[0] = (int)bits_at(b, 13, 4);
    else {
        seed = (int)bits_at(b, 13, 10);
        const int how = (int)bits_at(b, 23, 2);
        at = 29;
        if (!how) for (int p = 0; p < parts; p++) kind[p] = (int)bits_at(b, 25, 4);
        else {
            const int more = 3 * parts - 4;
            end -= more;
            const uint32_t x = bits_at(b, 25, 4) | bits_at(b, end, more) << 4;
            for (int p = 0; p < parts; p++) kind[p] = (int)((how - 1 + (int)(x >> p & 1)) << 2 | (x >> (parts + 2 * p) & 3));
        }
    }
    int which = -1;
    if (g.two) { end -= 2; which = (int)bits_at(b, end, 2); }
    for (int p = 0; p < parts; p++) numbers += 2 * (kind[p] >> 2) + 2;
    if (numbers > 18 || end - at < (13 * numbers + 4) / 5) return false;
    int steps = 20, v[20] = {0}, w[64] = {0};
    while (steps > 4 && row_bits(slim_STEPS[steps], numbers) > end - at) steps--;
    row_read(b, at, slim_STEPS[steps], numbers, v);
    int e[4][2][4];
    for (int p = 0, k = 0; p < parts; p++) {
        int own[8] = {0};
        const int n = 2 * (kind[p] >> 2) + 2;
        for (int i = 0; i < n; i++) own[i] = slim_end_of(steps, v[k++]);
        if (!ends_of(kind[p], own, e[p])) return false;
    }
    uint8_t back[16];
    for (int i = 0; i < 16; i++) { uint8_t x = b[15 - i], y = 0; for (int k = 0; k < 8; k++) y = (uint8_t)(y | (x >> k & 1) << (7 - k)); back[i] = y; }
    row_read(back, 0, ws, places_, w);
    for (int i = 0; i < places_; i++) w[i] = slim_weight_of(g.steps, w[i]);
    Between by;
    between(side, g.across, g.down, &by);
    const int each = g.two ? 2 : 1;
    for (int i = 0; i < side * side; i++) {
        int is[2];
        for (int l = 0; l < each; l++) { int sum = 8; for (int k = 0; k < 4; k++) sum += w[by.at[i][k] * each + l] * by.much[i][k]; is[l] = sum >> 4; }
        const int p = parts > 1 ? slim_part(seed, i % side, i / side, 0, parts, side * side < 31) : 0;
        for (int k = 0; k < 4; k++) out[i][k] = (uint8_t)mixed(e[p][0][k], e[p][1][k], is[k == which], seen);
    }
    return true;
}

// ---- written
typedef struct { float c[4][64]; int n, kinds; float w[4]; } Px;
/// The line through the pixels of a part that lies nearest to them: their middle, the way they spread most.
static void line_of(const Px *p, const uint8_t *part, int is, int skip, float mid[4], float way[4]) {
    float n = 0.f, m[4][4] = {{0.f}};
    for (int k = 0; k < 4; k++) mid[k] = way[k] = 0.f;
    for (int i = 0; i < p->n; i++) if (part[i] == is) { n += 1.f; for (int k = 0; k < p->kinds; k++) mid[k] += p->c[k][i]; }
    if (n < .5f) return;
    for (int k = 0; k < p->kinds; k++) mid[k] /= n;
    for (int a = 0; a < p->kinds; a++) for (int b = a; b < p->kinds; b++) {
        if (a == skip || b == skip) continue;
        float s = 0.f;
        for (int i = 0; i < p->n; i++) if (part[i] == is) s += (p->c[a][i] - mid[a]) * (p->c[b][i] - mid[b]);
        m[a][b] = m[b][a] = s;
    }
    int top = 0;
    for (int k = 1; k < p->kinds; k++) if (m[k][k] > m[top][top]) top = k;
    for (int k = 0; k < 4; k++) way[k] = m[top][k];
    for (int again = 0; again < 6; again++) {
        float t[4], l = 0.f;
        for (int a = 0; a < 4; a++) { t[a] = 0.f; for (int b = 0; b < 4; b++) t[a] += m[a][b] * way[b]; if (fabsf(t[a]) > l) l = fabsf(t[a]); }
        if (l < 1e-9f) break;
        for (int a = 0; a < 4; a++) way[a] = t[a] / l;
    }
    float l = 0.f;
    for (int k = 0; k < 4; k++) l += way[k] * way[k];
    l = sqrtf(l);
    for (int k = 0; k < 4; k++) way[k] = l > 1e-6f ? way[k] / l : 0.f;
}
typedef struct { Grid g; int mode; Between by; int steps_w; } Form;
enum { FORMS = 240 };
static struct { Form f[FORMS]; int n; } FORMS_OF[9];
static uint8_t END_NEAR[21][256], WEIGHT_NEAR[12][65];
static pthread_once_t forms_once = PTHREAD_ONCE_INIT;
static void forms_made(void) {
    for (int s = 0; s < 21; s++) for (int x = 0; x < 256; x++) { int best = 0; for (int v = 0; v < slim_STEPS[s].many; v++) if (abs(slim_end_of(s, v) - x) < abs(slim_end_of(s, best) - x)) best = v; END_NEAR[s][x] = (uint8_t)best; }
    for (int s = 0; s < 12; s++) for (int x = 0; x < 65; x++) { int best = 0; for (int v = 0; v < slim_STEPS[s].many; v++) if (abs(slim_weight_of(s, v) - x) < abs(slim_weight_of(s, best) - x)) best = v; WEIGHT_NEAR[s][x] = (uint8_t)best; }
    // What is tried: places for the weights from as many as there are pixels down to three a side, in every step that leaves room for a line's ends.
    for (int side = 4; side <= 8; side++) {
        if (side == 7) continue;
        for (int mode = 0; mode < 2048; mode++) {
            Grid g;
            if (!grid_of(mode, &g) || g.across > side || g.down > side || g.across < 3 || g.down < 3 || abs(g.across - g.down) > 1) continue;
            const int n = g.across * g.down * (g.two ? 2 : 1), bits = n > 64 ? 999 : row_bits(slim_STEPS[g.steps], n);
            if (bits < (g.two ? 40 : 30) || bits > 80 || (g.across != g.down && side < 8)) continue;
            bool had = false;
            for (int k = 0; k < FORMS_OF[side].n; k++) { const Grid *o = &FORMS_OF[side].f[k].g; had |= o->across == g.across && o->down == g.down && o->steps == g.steps && o->two == g.two; }
            if (had || FORMS_OF[side].n == FORMS) continue;
            Form *f = &FORMS_OF[side].f[FORMS_OF[side].n++];
            f->g = g;
            f->mode = mode;
            between(side, g.across, g.down, &f->by);
        }
    }
}
/// A block as it is tried, and how far it is off.
typedef struct { float off; const Form *f; int seed, parts, which, steps, v[18], w[64]; } Tried;
/// The weights a grid's places should have so that the pixels between come out as `want` says.
static void to_places(const Form *f, int n, const float *want, float *out) {
    const int many = f->g.across * f->g.down;
    float all[64] = {0.f}, sum[64] = {0.f};
    for (int i = 0; i < n; i++) for (int k = 0; k < 4; k++) { const float m = (float)f->by.much[i][k]; sum[f->by.at[i][k]] += m * want[i]; all[f->by.at[i][k]] += m; }
    for (int i = 0; i < many; i++) out[i] = all[i] > 0.f ? sum[i] / all[i] : 0.f;
    if (many == n) return;
    // Then twice by what is still missing.
    for (int again = 0; again < 2; again++) {
        float more[64] = {0.f};
        for (int i = 0; i < n; i++) { float is = 0.f; for (int k = 0; k < 4; k++) is += out[f->by.at[i][k]] * (float)f->by.much[i][k] / 16.f; for (int k = 0; k < 4; k++) more[f->by.at[i][k]] += (float)f->by.much[i][k] * (want[i] - is); }
        for (int i = 0; i < many; i++) if (all[i] > 0.f) out[i] = withinf(out[i] + more[i] / all[i] * 1.3f, 0.f, 1.f);
    }
}
static void try_form(const Px *p, const Form *f, const uint8_t *part, int parts, int seed, int which, const float line[4][2][4], Tried *best) {
    const int numbers = 2 * p->kinds * parts, each = f->g.two ? 2 : 1, many = f->g.across * f->g.down, wbits = row_bits(slim_STEPS[f->g.steps], many * each);
    const int room = 128 - wbits - (parts > 1 ? 29 : 17) - (f->g.two ? 2 : 0);
    int steps = 20;
    while (steps > 4 && row_bits(slim_STEPS[steps], numbers) > room) steps--;
    if (steps < 7 || row_bits(slim_STEPS[steps], numbers) > room) return;
    Tried t = {.f = f, .seed = seed, .parts = parts, .which = which, .steps = steps};
    float e[4][2][4];
    memcpy(e, line, sizeof e);
    for (int again = 0; again < 2; again++) {
        float want[2][64], put_[2][64], is[2][64] = {{0.f}};
        // How far along its line each pixel lies.
        for (int l = 0; l < each; l++) {
            for (int i = 0; i < p->n; i++) {
                const float (*q)[4] = (const float (*)[4])e[part[i]];
                float up = 0.f, down = 0.f;
                for (int k = 0; k < p->kinds; k++) { if (each == 2 && (k == which) != l) continue; const float d = q[1][k] - q[0][k]; up += d * (p->c[k][i] - q[0][k]) * p->w[k]; down += d * d * p->w[k]; }
                want[l][i] = down > 1e-6f ? withinf(up / down, 0.f, 1.f) : 0.f;
            }
            to_places(f, p->n, want[l], put_[l]);
            for (int i = 0; i < many; i++) { const int v = WEIGHT_NEAR[f->g.steps][slim_in((int)(put_[l][i] * 64.f + .5f), 0, 64)]; t.w[i * each + l] = v; put_[l][i] = (float)slim_weight_of(f->g.steps, v) / 64.f; }
            for (int i = 0; i < p->n; i++) { float s = 0.f; for (int k = 0; k < 4; k++) s += put_[l][f->by.at[i][k]] * (float)f->by.much[i][k]; is[l][i] = s / 16.f; }
        }
        // The ends that fit those weights best.
        for (int q = 0; q < parts; q++) for (int k = 0; k < p->kinds; k++) {
            const float *w = is[each == 2 && k == which];
            float aa = 0.f, ab = 0.f, bb = 0.f, ax = 0.f, bx = 0.f;
            for (int i = 0; i < p->n; i++) if (part[i] == q) { const float b = w[i], a = 1.f - b; aa += a * a; ab += a * b; bb += b * b; ax += a * p->c[k][i]; bx += b * p->c[k][i]; }
            const float det = aa * bb - ab * ab;
            if (det > 1e-3f) { e[q][0][k] = withinf((ax * bb - bx * ab) / det, 0.f, 255.f); e[q][1][k] = withinf((bx * aa - ax * ab) / det, 0.f, 255.f); }
            else if (aa + bb > 0.f) e[q][0][k] = e[q][1][k] = withinf((ax + bx) / (aa + 2.f * ab + bb), 0.f, 255.f);
        }
        float off = 0.f, got[4][2][4];
        for (int q = 0; q < parts; q++) {
            int v[2][4];
            for (int s = 0; s < 2; s++) for (int k = 0; k < p->kinds; k++) { v[s][k] = END_NEAR[steps][(int)(e[q][s][k] + .5f)]; got[q][s][k] = (float)slim_end_of(steps, v[s][k]); }
            for (int s = 0; s < 2; s++) for (int k = 0; k < p->kinds; k++) t.v[(q * p->kinds + k) * 2 + s] = v[s][k];
        }
        for (int k = 0; k < p->kinds; k++) { const float *w = is[each == 2 && k == which]; float s = 0.f; for (int i = 0; i < p->n; i++) { const float d = got[part[i]][0][k] * (1.f - w[i]) + got[part[i]][1][k] * w[i] - p->c[k][i]; s += d * d; } off += s * p->w[k]; }
        t.off = off;
        if (off < best->off) *best = t;
    }
}
/// Whether each part's ends stand with the dark one first, else a reader takes them for another way of writing them; where not, all of the block's weights are turned, which only does for blocks whose parts agree.
static bool turned(Tried *t, int kinds) {
    int bad = 0;
    for (int q = 0; q < t->parts; q++) {
        int s[2] = {0, 0};
        for (int e = 0; e < 2; e++) for (int k = 0; k < 3; k++) s[e] += slim_end_of(t->steps, t->v[(q * kinds + k) * 2 + e]);
        bad |= (s[1] < s[0] ? 1 : s[1] > s[0] ? 2 : 0);
    }
    if (bad == 3) return false;
    if (bad != 1) return true;
    for (int i = 0; i < t->parts * kinds; i++) { const int x = t->v[i * 2]; t->v[i * 2] = t->v[i * 2 + 1]; t->v[i * 2 + 1] = x; }
    const int n = t->f->g.across * t->f->g.down * (t->f->g.two ? 2 : 1);
    for (int i = 0; i < n; i++) t->w[i] = WEIGHT_NEAR[t->f->g.steps][64 - slim_weight_of(t->f->g.steps, t->w[i])];
    return true;
}
void slim_astc(const uint8_t (*px)[4], int side, SlimIs is, bool clear, int fine, uint8_t out[16]) {
    pthread_once(&forms_once, forms_made);
    Px p = {.n = side * side, .kinds = clear ? 4 : 3, .w = {is == SLIM_COLOR ? .9f : 1.f, is == SLIM_COLOR ? 1.5f : 1.f, is == SLIM_COLOR ? .6f : is == SLIM_NORMAL ? .5f : 1.f, 1.f}};
    bool one = true;
    for (int i = 0; i < p.n; i++) for (int k = 0; k < 4; k++) { p.c[k][i] = (float)px[i][k]; one &= px[i][k] == px[0][k] || k >= p.kinds; }
    memset(out, 0, 16);
    if (one) {
        set_bits(out, 0, 12, 0xdfc);
        for (int i = 12; i < 64; i++) set_bits(out, i, 1, 1);
        for (int k = 0; k < 4; k++) out[8 + 2 * k] = out[9 + 2 * k] = clear || k < 3 ? px[0][k] : 255;
        return;
    }
    uint8_t whole_[64] = {0}, part[64];
    Tried best = {.off = FLT_MAX};
    const int n = FORMS_OF[side].n;
    // One line; then two channels' ways apart; then two lines, the few splits that part the pixels best.
    for (int which = -1; which < p.kinds; which++) {
        float mid[4], way[4], line[4][2][4] = {{{0.f}}};
        line_of(&p, whole_, 0, which, mid, way);
        float lo = FLT_MAX, hi = -FLT_MAX;
        for (int i = 0; i < p.n; i++) { float t = 0.f; for (int k = 0; k < p.kinds; k++) t += (p.c[k][i] - mid[k]) * way[k]; lo = leastf(lo, t); hi = mostf(hi, t); }
        for (int k = 0; k < p.kinds; k++) { line[0][0][k] = withinf(mid[k] + way[k] * lo, 0.f, 255.f); line[0][1][k] = withinf(mid[k] + way[k] * hi, 0.f, 255.f); }
        if (which >= 0) { line[0][0][which] = 255.f; line[0][1][which] = 0.f; for (int i = 0; i < p.n; i++) { line[0][0][which] = leastf(line[0][0][which], p.c[which][i]); line[0][1][which] = mostf(line[0][1][which], p.c[which][i]); } }
        // Which way it runs: from dark to light.
        float s[2] = {0.f, 0.f};
        for (int e = 0; e < 2; e++) for (int k = 0; k < 3; k++) s[e] += line[0][e][k];
        if (s[1] < s[0]) for (int k = 0; k < 4; k++) { const float t = line[0][0][k]; line[0][0][k] = line[0][1][k]; line[0][1][k] = t; }
        for (int i = 0; i < n; i++) if (FORMS_OF[side].f[i].g.two == (which >= 0)) {
            Tried t = {.off = best.off};
            try_form(&p, &FORMS_OF[side].f[i], whole_, 1, 0, which, (const float (*)[2][4])line, &t);
            if (t.f && turned(&t, p.kinds)) best = t;
        }
        if (fine < 40 && !clear) break;
    }
    if (fine >= 25 && best.off > (float)p.n * 6.f) {
        // Two groups of pixels by their colour, and the splits there are that part them nearly so.
        uint64_t in = 0, have = 0;
        float mid[4], way[4];
        line_of(&p, whole_, 0, -1, mid, way);
        for (int i = 0; i < p.n; i++) { float t = 0.f; for (int k = 0; k < p.kinds; k++) t += (p.c[k][i] - mid[k]) * way[k]; in |= (uint64_t)(t > 0.f) << i; have |= (uint64_t)1 << i; }
        int few[4] = {-1, -1, -1, -1}, far[4] = {99, 99, 99, 99};
        const int want = fine >= 80 ? 4 : 2, seeds = fine >= 60 ? 1024 : 256;
        for (int s = 0; s < seeds; s++) {
            uint64_t is_ = 0;
            for (int i = 0; i < p.n; i++) is_ |= (uint64_t)slim_part(s, i % side, i / side, 0, 2, p.n < 31) << i;
            if (!is_ || is_ == have) continue;
            const int a = __builtin_popcountll(is_ ^ in), b = p.n - a, d = a < b ? a : b;
            int k = want;
            while (k && far[k - 1] > d) k--;
            if (k == want) continue;
            for (int q = want - 1; q > k; q--) { far[q] = far[q - 1]; few[q] = few[q - 1]; }
            far[k] = d;
            few[k] = s;
        }
        for (int f = 0; f < want; f++) if (few[f] >= 0) {
            for (int i = 0; i < p.n; i++) part[i] = (uint8_t)slim_part(few[f], i % side, i / side, 0, 2, p.n < 31);
            float line[4][2][4] = {{{0.f}}};
            for (int q = 0; q < 2; q++) {
                line_of(&p, part, q, -1, mid, way);
                float lo = 0.f, hi = 0.f;
                for (int i = 0; i < p.n; i++) if (part[i] == q) { float t = 0.f; for (int k = 0; k < p.kinds; k++) t += (p.c[k][i] - mid[k]) * way[k]; lo = leastf(lo, t); hi = mostf(hi, t); }
                if (way[0] + way[1] + way[2] < 0.f) { const float t = lo; lo = hi; hi = t; }
                for (int k = 0; k < p.kinds; k++) { line[q][0][k] = withinf(mid[k] + way[k] * lo, 0.f, 255.f); line[q][1][k] = withinf(mid[k] + way[k] * hi, 0.f, 255.f); }
            }
            for (int i = 0; i < n; i++) if (!FORMS_OF[side].f[i].g.two) {
                Tried t = {.off = best.off};
                try_form(&p, &FORMS_OF[side].f[i], part, 2, few[f], -1, (const float (*)[2][4])line, &t);
                if (t.f && turned(&t, p.kinds)) best = t;
            }
        }
    }
    if (!best.f) give_up("a block that no form fits");
    const int each = best.f->g.two ? 2 : 1, many = best.f->g.across * best.f->g.down * each, kind = clear ? 12 : 8;
    const SlimSteps ws = slim_STEPS[best.f->g.steps];
    uint8_t back[16] = {0};
    row_write(back, 0, ws, many, best.w);
    for (int i = 0; i < 16; i++) for (int k = 0; k < 8; k++) out[15 - i] = (uint8_t)(out[15 - i] | (back[i] >> k & 1) << (7 - k));
    set_bits(out, 0, 11, (uint32_t)best.f->mode);
    set_bits(out, 11, 2, (uint32_t)best.parts - 1);
    if (best.parts == 1) set_bits(out, 13, 4, (uint32_t)kind); else { set_bits(out, 13, 10, (uint32_t)best.seed); set_bits(out, 25, 4, (uint32_t)kind); }
    if (each == 2) set_bits(out, 128 - row_bits(ws, many) - 2, 2, (uint32_t)best.which);
    row_write(out, best.parts == 1 ? 17 : 29, slim_STEPS[best.steps], 2 * p.kinds * best.parts, best.v);
}
