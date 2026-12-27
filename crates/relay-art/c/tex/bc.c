// Pictures packed for the graphics card: src/tex/bc.rs in C, where it is told why each step is done so.
#include <float.h>
#include "tex/bc.h"
#include "tex/eight.h"

typedef struct { F8 c[3][2]; } Px;            // a block as eights

// ------------------------------------------------------------------ one line of colours

static const uint32_t TWO[4] = {0, 21, 43, 64};
static const uint32_t THREE[8] = {0, 9, 18, 27, 37, 46, 55, 64};
static const uint32_t FOUR[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
typedef struct { const uint32_t *w; size_t n; } Steps;

/// How a line's ends are written: bits a channel, and the one bit more that all of an end's channels share, if there is one.
typedef enum { NO_LAST, ONE_LAST, EACH_LAST } Last;
typedef struct { uint32_t bits; Last last; } Ends;
/// Its ends as written, without the shared bits, and those.
typedef struct { uint32_t ends[2][3], last[2]; uint8_t at[16]; float err; } Line;

HOT uint32_t mixed(uint32_t a, uint32_t b, uint32_t w) { return ((64 - w) * a + w * b + 32) >> 6; }
/// `bits` wide made 8 wide, its top bits again below.
HOT uint32_t wide8(uint32_t v, uint32_t bits) { return bits == 8 ? v : v << (8 - bits) | v >> (2 * bits - 8); }

/// The nearest that can be written to an end, with its shared bit as said.
HOT uint32_t near_end(Ends e, float x, uint32_t last) {
    float top = (float)((1u << e.bits) - 1);
    uint32_t more = e.last != NO_LAST;
    // Of the values there are, every other one has this last bit.
    float v = x * (float)((1u << (e.bits + more)) - 1) / 255.f;
    return to_u32(fwithin(more ? (v - (float)last) / 2.f + 0.5f : v + 0.5f, 0.f, top));
}
HOT uint32_t whole_end(Ends e, uint32_t v, uint32_t last) { return e.last == NO_LAST ? wide8(v, e.bits) : wide8(v << 1 | last, e.bits + 1); }

typedef struct { V3 mid, way; float off; } Spread;
/// The middle of the pixels in `on` and the way they spread most.
HOT Spread spread(const Block4 *px, uint32_t on) {
    float n = (float)__builtin_popcount(on), d[3][16];
    if (!on) n = 1.f;
    Spread s = {0};
    for (int k = 0; k < 3; k++) {
        float sum = -0.f;
        for (int i = 0; i < 16; i++) sum += px->c[k][i] * (float)(on >> i & 1);
        s.mid.c[k] = sum / n;
        for (int i = 0; i < 16; i++) d[k][i] = (px->c[k][i] - s.mid.c[k]) * (float)(on >> i & 1);
    }
    float c[3][3];
    for (int a = 0; a < 3; a++) for (int b = a; b < 3; b++) {
        float sum = -0.f;
        for (int i = 0; i < 16; i++) sum += d[a][i] * d[b][i];
        c[a][b] = c[b][a] = sum;
    }
    float all = c[0][0] + c[1][1] + c[2][2];
    // From the channel that spreads most, a few steps towards the way that is longest.
    int m = 0;
    for (int k = 0; k < 3; k++) if (c[k][k] > c[m][m]) m = k;
    float v[3] = {c[m][0], c[m][1], c[m][2]};
    for (int step = 0; step < 4; step++) {
        float t[3];
        for (int r = 0; r < 3; r++) t[r] = c[r][0] * v[0] + c[r][1] * v[1] + c[r][2] * v[2];
        float l = fmost(fmost(fabsf(t[0]), fabsf(t[1])), fabsf(t[2]));
        if (l < 1e-9f) break;
        for (int r = 0; r < 3; r++) v[r] = t[r] / l;
    }
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l < 1e-9f) return s;
    float along = -0.f;
    for (int r = 0; r < 3; r++) v[r] = v[r] / l;
    for (int r = 0; r < 3; r++) along += v[r] * (c[r][0] * v[0] + c[r][1] * v[1] + c[r][2] * v[2]);
    s.way = v3(v[0], v[1], v[2]);
    // What a line through them all would still be off by.
    s.off = at_least(all - along, 0.f);
    return s;
}

/// The nearest of a line's colours for each pixel, and how far off those in `on` are in all.
HOT float choose(const Px *px, uint32_t on, const uint32_t a[3], const uint32_t b[3], Steps w, uint8_t at[16]) {
    U8 which[2] = {{0}};
    F8 best[2] = {ALL8(FLT_MAX), ALL8(FLT_MAX)};
    for (uint32_t j = 0; j < w.n; j++) {
        float c[3];
        for (int k = 0; k < 3; k++) c[k] = (float)mixed(a[k], b[k], w.w[j]);
        for (int h = 0; h < 2; h++) {
            F8 x = px->c[0][h] - c[0], y = px->c[1][h] - c[1], z = px->c[2][h] - c[2], off = x * x + y * y + z * z;
            U8 less = (U8)(off < best[h]);
            which[h] = (less & j) | (~less & which[h]);
            best[h] = PICK(less, off, best[h]);
        }
    }
    float err = -0.f;
    for (int i = 0; i < 16; i++) { at[i] = (uint8_t)which[i / 8][i % 8]; err += on >> i & 1 ? best[i / 8][i % 8] : 0.f; }
    return err;
}

/// The line through the pixels in `on` that is least off, as it can be written.
HOT Line line(const Block4 *flat, const Px *px, uint32_t on, Ends how, Steps w) {
    static const uint32_t LASTS[3][4][2] = {{{0, 0}}, {{0, 0}, {1, 1}}, {{0, 0}, {0, 1}, {1, 0}, {1, 1}}};
    Spread s = spread(flat, on);
    float lo = FLT_MAX, hi = -FLT_MAX, ends[2][3];
    for (int i = 0; i < 16; i++) if (on >> i & 1) {
        float t = -0.f;
        for (int k = 0; k < 3; k++) t += (flat->c[k][i] - s.mid.c[k]) * s.way.c[k];
        lo = fleast(lo, t);
        hi = fmost(hi, t);
    }
    for (int k = 0; k < 3; k++) { ends[0][k] = fwithin(s.mid.c[k] + s.way.c[k] * lo, 0.f, 255.f); ends[1][k] = fwithin(s.mid.c[k] + s.way.c[k] * hi, 0.f, 255.f); }
    Line best = {.err = FLT_MAX};
    for (int round = 0; round < 3; round++) {
        Line made = {.err = FLT_MAX};
        for (int l = 0; l < 1 << how.last; l++) {
            Line e = {.last = {LASTS[how.last][l][0], LASTS[how.last][l][1]}};
            uint32_t full[2][3];
            for (int a = 0; a < 2; a++) for (int k = 0; k < 3; k++) { e.ends[a][k] = near_end(how, ends[a][k], e.last[a]); full[a][k] = whole_end(how, e.ends[a][k], e.last[a]); }
            e.err = choose(px, on, full[0], full[1], w, e.at);
            if (e.err < made.err) made = e;
        }
        bool better = made.err < best.err * 0.999f;
        if (made.err < best.err) best = made;
        if (round == 2 || !better || best.err <= 0.f) break;
        // Given which colour each pixel took, the ends that would have been best for them.
        float aa = 0.f, ab = 0.f, bb = 0.f, ax[3] = {0}, bx[3] = {0};
        for (int i = 0; i < 16; i++) if (on >> i & 1) {
            float b = (float)w.w[best.at[i]] / 64.f, a = 1.f - b;
            aa += a * a; ab += a * b; bb += b * b;
            for (int k = 0; k < 3; k++) { ax[k] += a * flat->c[k][i]; bx[k] += b * flat->c[k][i]; }
        }
        float det = aa * bb - ab * ab;
        if (fabsf(det) < 1e-6f) break;
        for (int k = 0; k < 3; k++) { ends[0][k] = fwithin((ax[k] * bb - bx[k] * ab) / det, 0.f, 255.f); ends[1][k] = fwithin((bx[k] * aa - ax[k] * ab) / det, 0.f, 255.f); }
    }
    return best;
}

// ------------------------------------------------------------------ BC7

/// The bits of a block, lowest first.
typedef struct { unsigned __int128 v; uint32_t n; } Bits;
HOT void put_bits(Bits *b, uint32_t v, uint32_t bits) { b->v |= (unsigned __int128)v << b->n; b->n += bits; }
HOT Packed bits_done(const Bits *b) { Packed p; for (int i = 0; i < 16; i++) p.b[i] = (uint8_t)(b->v >> (8 * i)); return p; }

/// Which pixels of a block are the second line's, first pixel lowest, for each of the 64 cuts.
static const uint16_t CUTS[64] = {
    0xcccc, 0x8888, 0xeeee, 0xecc8, 0xc880, 0xfeec, 0xfec8, 0xec80, 0xc800, 0xffec, 0xfe80, 0xe800, 0xffe8, 0xff00, 0xfff0, 0xf000, 0xf710, 0x008e, 0x7100, 0x08ce, 0x008c, 0x7310, 0x3100, 0x8cce, 0x088c, 0x3110, 0x6666, 0x366c, 0x17e8, 0x0ff0, 0x718e, 0x399c,
    0xaaaa, 0xf0f0, 0x5a5a, 0x33cc, 0x3c3c, 0x55aa, 0x9696, 0xa55a, 0x73ce, 0x13c8, 0x324c, 0x3bdc, 0x6996, 0xc33c, 0x9966, 0x0660, 0x0272, 0x04e4, 0x4e40, 0x2720, 0xc936, 0x936c, 0x39c6, 0x639c, 0x9336, 0x9cc6, 0x817e, 0xe718, 0xccf0, 0x0fcc, 0x7744, 0xee22,
};
/// The pixel of the second line that is written a bit short, for each cut; the first line's is pixel 0.
static const uint8_t SHORT[64] = {
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 2, 8, 2, 2, 8, 8, 15, 2, 8, 2, 2, 8, 8, 2, 2, 15, 15, 6, 8, 2, 8, 15, 15, 2, 8, 2, 2, 2, 15, 15, 6, 6, 2, 6, 8, 15, 15, 2, 2, 15, 15, 15, 15, 15, 2, 2, 15,
};

/// Turns a line round where the pixel written short needs the bit it does not have.
static void turned(Line *l, uint32_t on, uint32_t shorter, uint8_t top) {
    if (l->at[shorter] <= top / 2) return;
    for (int k = 0; k < 3; k++) { uint32_t e = l->ends[0][k]; l->ends[0][k] = l->ends[1][k]; l->ends[1][k] = e; }
    uint32_t e = l->last[0]; l->last[0] = l->last[1]; l->last[1] = e;
    for (int i = 0; i < 16; i++) if (on >> i & 1) l->at[i] = (uint8_t)(top - l->at[i]);
}

HOT void as_eights(const Block4 *px, Px *out) { memcpy(out, px, sizeof *out); }

enum { ALL = 0xffff };
/// How far off a block may be, in all, before two lines are tried: under half a step a pixel.
static const float GOOD = 16.f * 3.f * 0.5f;

HOT void bc7_on_body(const Block4 *px, Packed *done) {
    const Steps two_w = {TWO, 4}, three_w = {THREE, 8}, four_w = {FOUR, 16};
    Px flat;
    as_eights(px, &flat);
    Bits out = {0};
    // One line. What is solid is written with its bit more set, as clearness has no other way to be whole: an end without that
    // bit is 254 in 255 there; no picture for colour shows it, but it counts a little.
    Line six = line(px, &flat, ALL, (Ends){7, EACH_LAST}, four_w);
    six.err += (float)(2 - six.last[0] - six.last[1]) * 2.f;
    float least = six.err;
    if (least > GOOD) {
        // One channel by itself.
        uint32_t five = 3, own[2] = {0};
        Line rest5 = {0};
        uint8_t at5[16] = {0};
        for (uint32_t k = 0; k < 3; k++) {
            float lo = FLT_MAX, hi = -FLT_MAX;
            for (int i = 0; i < 16; i++) { lo = fleast(lo, px->c[k][i]); hi = fmost(hi, px->c[k][i]); }
            Block4 alone = *px, one = {0};
            for (int i = 0; i < 16; i++) { alone.c[k][i] = 255.f; one.c[0][i] = px->c[k][i]; }
            Px a8, one8;
            as_eights(&alone, &a8);
            as_eights(&one, &one8);
            Line l = line(&alone, &a8, ALL, (Ends){7, NO_LAST}, two_w);
            if (l.err >= least) continue;
            uint32_t ends[2] = {to_u32(roundf(lo)), to_u32(roundf(hi))};
            uint8_t at[16] = {0};
            float best = FLT_MAX;
            // Its four values, with the ends drawn in by as much as serves the middle ones.
            static const uint8_t IN[6][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {2, 2}, {3, 3}};
            for (int t = 0; t < 6; t++) {
                float step = (hi - lo) / 24.f;
                uint32_t a = to_u32(roundf(lo + step * (float)IN[t][0])), b = to_u32(at_least(roundf(hi - step * (float)IN[t][1]), 0.f));
                if (a > 255) a = 255;
                uint8_t to[16];
                float err = choose(&one8, ALL, (uint32_t[3]){a, 0, 0}, (uint32_t[3]){b, 0, 0}, two_w, to);
                if (err < best) { best = err; ends[0] = a; ends[1] = b; memcpy(at, to, 16); }
            }
            if (l.err + best < least) {
                least = l.err + best;
                five = k; rest5 = l; own[0] = ends[0]; own[1] = ends[1];
                memcpy(at5, at, 16);
            }
        }
        // Two lines: the two cuts that leave least off either (of equals the first), tried in full.
        float left[2] = {INFINITY, INFINITY};
        uint32_t cuts[2] = {64, 64}, cut = 64;
        for (uint32_t i = 0; i < 64; i++) {
            float off = spread(px, CUTS[i]).off + spread(px, ~(uint32_t)CUTS[i] & ALL).off;
            if (cuts[0] == 64 || off < left[0]) { left[1] = left[0]; cuts[1] = cuts[0]; left[0] = off; cuts[0] = i; }
            else if (cuts[1] == 64 || off < left[1]) { left[1] = off; cuts[1] = i; }
        }
        bool fine = false;
        Line pair[2] = {0};
        for (int t = 0; t < 2; t++) {
            if (left[t] >= least) break;
            uint32_t on = CUTS[cuts[t]], other = ~on & ALL;
            for (int f = 0; f < 2; f++) {
                Ends how = f ? (Ends){7, EACH_LAST} : (Ends){6, ONE_LAST};
                Steps w = f ? two_w : three_w;
                Line a = line(px, &flat, other, how, w);
                if (a.err >= least) continue;
                Line b = line(px, &flat, on, how, w);
                if (a.err + b.err < least) { least = a.err + b.err; cut = cuts[t]; fine = f; pair[0] = a; pair[1] = b; }
            }
        }
        if (cut < 64) {
            uint8_t top = fine ? 3 : 7;
            uint32_t on = CUTS[cut], shorter = SHORT[cut], bits = fine ? 2 : 3;
            turned(&pair[0], ~on & ALL, 0, top);
            turned(&pair[1], on, shorter, top);
            if (fine) put_bits(&out, 8, 4); else put_bits(&out, 2, 2);
            put_bits(&out, cut, 6);
            for (int k = 0; k < 3; k++) for (int l = 0; l < 2; l++) for (int e = 0; e < 2; e++) put_bits(&out, pair[l].ends[e][k], fine ? 7 : 6);
            for (int l = 0; l < 2; l++) { put_bits(&out, pair[l].last[0], 1); if (fine) put_bits(&out, pair[l].last[1], 1); }
            for (uint32_t i = 0; i < 16; i++) put_bits(&out, pair[on >> i & 1].at[i], i == 0 || i == shorter ? bits - 1 : bits);
            *done = bits_done(&out);
            return;
        }
        if (five < 3) {
            turned(&rest5, ALL, 0, 3);
            if (at5[0] > 1) {
                uint32_t e = own[0]; own[0] = own[1]; own[1] = e;
                for (int i = 0; i < 16; i++) at5[i] = (uint8_t)(3 - at5[i]);
            }
            put_bits(&out, 32, 6);
            // Which channel changed places with clearness.
            put_bits(&out, five + 1, 2);
            for (int k = 0; k < 3; k++) for (int e = 0; e < 2; e++) put_bits(&out, rest5.ends[e][k], 7);
            for (int e = 0; e < 2; e++) put_bits(&out, own[e], 8);
            for (int i = 0; i < 16; i++) put_bits(&out, rest5.at[i], i ? 2 : 1);
            for (int i = 0; i < 16; i++) put_bits(&out, at5[i], i ? 2 : 1);
            *done = bits_done(&out);
            return;
        }
    }
    turned(&six, ALL, 0, 15);
    put_bits(&out, 64, 7);
    for (int k = 0; k < 3; k++) for (int e = 0; e < 2; e++) put_bits(&out, six.ends[e][k], 7);
    put_bits(&out, 127, 7);
    put_bits(&out, 127, 7);
    for (int e = 0; e < 2; e++) put_bits(&out, six.last[e], 1);
    for (int i = 0; i < 16; i++) put_bits(&out, six.at[i], i ? 4 : 3);
    *done = bits_done(&out);
}
TWICE(bc7_on, (const Block4 *px, Packed *done), (px, done))
Packed bc_7(const Block4 *px) { Packed p; bc7_on(px, &p); return p; }

// ------------------------------------------------------------------ BC5

/// One channel: two ends and six numbers between them.
HOT void bc4(const float px[16], uint8_t out[8]) {
    float lof = FLT_MAX, hif = -FLT_MAX, least = FLT_MAX;
    for (int i = 0; i < 16; i++) { lof = fleast(lof, px[i]); hif = fmost(hif, px[i]); }
    int32_t lo = to_i32(roundf(lof)), hi = to_i32(roundf(hif)), far = plus(hi, times(lo, -1)) / 10, ends[2] = {hi, lo};
    far = far < 1 ? 1 : far > 6 ? 6 : far;
    F8 p[2];
    memcpy(p, px, sizeof p);
    uint8_t at[16] = {0};
    // The ends are the best more often than not; drawn in a little, the numbers between fall better.
    for (int64_t a = hi; a >= plus(hi, -far); a--) for (int64_t b = lo; b <= plus(lo, far); b++) {
        if (a <= b) continue;
        U8 which[2] = {{0}};
        F8 best[2] = {ALL8(FLT_MAX), ALL8(FLT_MAX)};
        for (uint32_t j = 0; j < 8; j++) {
            float v = j == 0 ? (float)a : j == 1 ? (float)b : ((float)(8 - j) * (float)a + (float)(j - 1) * (float)b) / 7.f;
            for (int h = 0; h < 2; h++) {
                F8 d = (p[h] - v) * (p[h] - v);
                U8 less = (U8)(d < best[h]);
                which[h] = (less & j) | (~less & which[h]);
                best[h] = PICK(less, d, best[h]);
            }
        }
        float err = -0.f;
        for (int i = 0; i < 16; i++) err += best[i / 8][i % 8];
        if (err < least) {
            least = err; ends[0] = (int32_t)a; ends[1] = (int32_t)b;
            for (int i = 0; i < 16; i++) at[i] = (uint8_t)which[i / 8][i % 8];
        }
    }
    // All of one value: both ends are it, and every pixel the first.
    Bits o = {0};
    put_bits(&o, (uint32_t)ends[0], 8);
    put_bits(&o, (uint32_t)ends[1], 8);
    for (int i = 0; i < 16; i++) put_bits(&o, at[i], 3);
    memcpy(out, bits_done(&o).b, 8);
}
HOT void bc5_on_body(const Block4 *px, Packed *done) { bc4(px->c[0], done->b); bc4(px->c[1], done->b + 8); }
TWICE(bc5_on, (const Block4 *px, Packed *done), (px, done))
Packed bc_5(const Block4 *px) { Packed p; bc5_on(px, &p); return p; }

// ------------------------------------------------------------------ a file

float tex_seen(float x) {
    x = fwithin(x, 0.f, 1.f);
    return x <= 0.0031308f ? x * 12.92f : 1.055f * powf(x, 1.f / 2.4f) - 0.055f;
}
static float light(float x) { return x <= 10.31475f ? x / 3294.6f : powf((x / 255.f + 0.055f) / 1.055f, 2.4f); }

typedef struct { V3s from, to; size_t side; PictureOf of; uint8_t *out; } Level;

/// A square picture at half the side; its pixels are averaged as what they mean.
static void halved(void *of, size_t from, size_t to) {
    const Level *l = of;
    size_t h = l->side / 2;
    V3 *o = SPAN(l->to, from, to - from);
    for (size_t i = from; i < to; i++) {
        size_t x = i % h * 2, y = i / h * 2;
        const V3 *up = SPAN(l->from, y * l->side + x, 2), *low = SPAN(l->from, (y + 1) * l->side + x, 2);
        V3 m;
        for (int k = 0; k < 3; k++) {
            float four[4] = {up[0].c[k], up[1].c[k], low[0].c[k], low[1].c[k]}, sum = -0.f;
            for (int q = 0; q < 4; q++) sum += l->of == OF_COLOR ? light(four[q]) : l->of == OF_DATA ? four[q] : four[q] / 127.5f - 1.f;
            m.c[k] = sum / 4.f;
        }
        if (l->of == OF_COLOR) for (int k = 0; k < 3; k++) m.c[k] = tex_seen(m.c[k]) * 255.f;
        if (l->of == OF_NORMAL) {
            float n = v_len(m);
            if (n > 1e-6f) for (int k = 0; k < 3; k++) m.c[k] = m.c[k] / n * 127.5f + 127.5f;
            else m = v3(127.5f, 127.5f, 255.f);
        }
        o[i - from] = m;
    }
}
static void packed(void *of, size_t from, size_t to) {
    const Level *l = of;
    size_t n = l->side, across = (n + 3) / 4;
    for (size_t b = from; b < to; b++) {
        Block4 px;
        for (size_t j = 0; j < 4; j++) {
            // The last sizes are smaller than a block: what is past their edge is their edge.
            size_t y = b / across * 4 + j;
            const V3 *row = SPAN(l->from, (y < n ? y : n - 1) * n, n);
            for (size_t i = 0; i < 4; i++) {
                size_t x = b % across * 4 + i;
                const V3 *p = &row[x < n ? x : n - 1];
                for (int k = 0; k < 3; k++) px.c[k][j * 4 + i] = p->c[k];
            }
        }
        Packed p = l->of == OF_NORMAL ? bc_5(&px) : bc_7(&px);
        memcpy(l->out + b * 16, p.b, 16);
    }
}

static void word(uint8_t *out, uint32_t v) { for (int i = 0; i < 4; i++) out[i] = (uint8_t)(v >> (8 * i)); }
enum { WORDS = 37 };
/// A `.dds` head for a square picture of a format as Direct3D 10 numbers them, a byte a pixel.
static void head(uint8_t *out, uint32_t side, uint32_t levels, uint32_t format) {
    const uint32_t DDS = 0x20534444u, DX10 = 0x30315844u;
    // Which of what follows is said: size, format, copies and the first one's bytes. Of two dimensions, one of it.
    uint32_t h[WORDS] = {[0] = DDS, [1] = 124, [2] = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000, [3] = side, [4] = side, [5] = side * side, [7] = levels,
        [19] = 32, [20] = 0x4, [21] = DX10, [27] = 0x1000 | 0x8 | 0x400000, [32] = format, [33] = 3, [35] = 1};
    for (int i = 0; i < WORDS; i++) word(out + i * 4, h[i]);
}

bool bc_dds(Mem *mem, V3s px, size_t side, PictureOf of, unsigned threads, Bytes *out) {
    if (!side || side > 1u << 16 || px.n != side * side) return false;
    uint32_t levels = 32 - (uint32_t)__builtin_clz((uint32_t)side);
    size_t at = out->n + WORDS * 4, all = at;
    for (uint32_t l = 0; l < levels; l++) { size_t across = ((side >> l) + 3) / 4; all += across * across * 16; }
    size_t begin = out->n;
    SIZED(mem, *out, all);
    head(SPAN(*out, begin, WORDS * 4), (uint32_t)side, levels, of == OF_COLOR ? 99 : of == OF_DATA ? 98 : 83);
    V3s now = px, room[2] = {{0}};
    for (uint32_t l = 0; l < levels; l++) {
        size_t n = side >> l, across = (n + 3) / 4;
        if (l) {
            V3s *next = &room[l % 2];
            SIZED(mem, *next, n * n);
            Level h = {.from = now, .to = *next, .side = n * 2, .of = of};
            share(n * n, 1024, threads, halved, &h);
            now = *next;
        }
        Level p = {.from = now, .side = n, .of = of, .out = SPAN(*out, at, across * across * 16)};
        share(across * across, 64, threads, packed, &p);
        at += across * across * 16;
    }
    return true;
}
