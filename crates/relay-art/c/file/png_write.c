#include "file/png.h"
#include <emmintrin.h>
#include "other/miniz_ask.h"

static inline __m128i six(const uint8_t *p) { return _mm_loadu_si128((const __m128i *)(const void *)p); }
static uint8_t paeth(int a, int b, int c) {
    int pa = b > c ? b - c : c - b, pb = a > c ? a - c : c - a, pc = a + b - 2 * c;
    if (pc < 0) pc = -pc;
    return (uint8_t)(pa <= pb && pa <= pc ? a : pb <= pc ? b : c);
}
static uint8_t guess(int filter, int a, int b, int c) { return (uint8_t)(filter == 1 ? a : filter == 2 ? b : filter == 3 ? (a + b) >> 1 : paeth(a, b, c)); }
static inline __m128i guesses(int filter, __m128i a, __m128i b, __m128i c) {
    if (filter == 1) return a;
    if (filter == 2) return b;
    if (filter == 3) return _mm_sub_epi8(_mm_avg_epu8(a, b), _mm_and_si128(_mm_xor_si128(a, b), _mm_set1_epi8(1)));
    // In bytes: c is the nearest only where it lies between the other two, and then it is the difference of the two
    // distances away; anywhere else it is further than both.
    __m128i pa = _mm_or_si128(_mm_subs_epu8(b, c), _mm_subs_epu8(c, b)), pb = _mm_or_si128(_mm_subs_epu8(a, c), _mm_subs_epu8(c, a)), zero = _mm_setzero_si128();
    __m128i pc = _mm_or_si128(_mm_subs_epu8(pa, pb), _mm_subs_epu8(pb, pa));
    __m128i b_over = _mm_cmpeq_epi8(_mm_subs_epu8(c, b), zero), a_over = _mm_cmpeq_epi8(_mm_subs_epu8(c, a), zero);   // not below c
    pc = _mm_or_si128(pc, _mm_cmpeq_epi8(a_over, b_over));
    __m128i best = _mm_min_epu8(pc, _mm_min_epu8(pa, pb)), is_a = _mm_cmpeq_epi8(best, pa), is_b = _mm_andnot_si128(is_a, _mm_cmpeq_epi8(best, pb));
    return _mm_or_si128(_mm_and_si128(is_a, a), _mm_or_si128(_mm_and_si128(is_b, b), _mm_andnot_si128(_mm_or_si128(is_a, is_b), c)));
}

/// The row less what is guessed from its neighbours, and how much that is in all, each byte as a number from -128 to 127.
static inline __attribute__((always_inline)) uint64_t filtered(uint8_t *to, const uint8_t *row, const uint8_t *up, size_t n, size_t b, int filter) {
    uint64_t sum = 0;
    size_t i = 0;
    __m128i all = _mm_setzero_si128(), zero = all;
    for (; i < b; i++) { uint8_t d = (uint8_t)(row[i] - guess(filter, 0, up[i], 0)); to[i] = d; sum += d < 128 ? d : 256u - d; }
    for (; n - i >= 16; i += 16) {
        __m128i d = _mm_sub_epi8(six(row + i), guesses(filter, six(row + i - b), six(up + i), six(up + i - b)));
        _mm_storeu_si128((__m128i *)(void *)(to + i), d);
        all = _mm_add_epi64(all, _mm_sad_epu8(_mm_min_epu8(d, _mm_sub_epi8(zero, d)), zero));
    }
    for (; i < n; i++) { uint8_t d = (uint8_t)(row[i] - guess(filter, row[i - b], up[i], up[i - b])); to[i] = d; sum += d < 128 ? d : 256u - d; }
    uint64_t two[2];
    memcpy(two, &all, 16);
    return sum + two[0] + two[1];
}

/// Filters a row the way that leaves the least: it is in the one of the two that is given back, which way before it. Of equals the
/// last tried, as the crate.
static const uint8_t *best(uint8_t *to, uint8_t *other, const uint8_t *row, const uint8_t *up, size_t n, size_t b) {
    uint64_t least = UINT64_MAX;
    int is = 0;
    for (int k = 0; k < 4 && least; k++) {
        uint64_t much;
        uint8_t *into = is ? other : to;   // the best so far is not written over
        int f = "\2\1\3\4"[k];
        switch (f) {
            case 1: much = filtered(into + 1, row, up, n, b, 1); break;
            case 2: much = filtered(into + 1, row, up, n, b, 2); break;
            case 3: much = filtered(into + 1, row, up, n, b, 3); break;
            default: much = filtered(into + 1, row, up, n, b, 4);
        }
        if (much > least) continue;
        least = much;
        is = f;
        into[0] = (uint8_t)f;
        if (into == other) { other = to; to = into; }
    }
    return to;
}

static mz_bool more(const void *p, int n, void *of) { Pack *k = of; bytes_put(k->m, k->out, p, (size_t)n); return MZ_TRUE; }

static void be32(uint8_t *p, uint32_t x) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(x >> (24 - 8 * i)); }
/// The start of a part, whose bytes go after it; and its end.
static size_t begin(Mem *m, Bytes *out, const char *name) { size_t at = out->n; uint8_t *p = bytes_more(m, out, 8); memset(p, 0, 4); memcpy(p + 4, name, 4); return at; }
static bool end(Mem *m, Bytes *out, size_t at, const Crc *sums, Wrong *w) {
    size_t n = out->n - at - 8;
    if (n > INT32_MAX) return file_wrong(w, "a part of a PNG of over 2 GB");
    be32(out->p + at, (uint32_t)n);
    uint32_t sum = file_crc(sums, 0, out->p + at + 4, n + 4);
    be32(bytes_more(m, out, 4), sum);
    return true;
}

static bool write_in(Mem *m, Mem *own, const PngAsk *a, const uint8_t *px, size_t n, Bytes *out, Wrong *w) {
    bool kinds = a->kind == PNG_GREY || a->kind == PNG_RGB || a->kind == PNG_GREY_ALPHA || a->kind == PNG_RGBA;
    if (!a->wide || !a->high || !kinds || (a->bits != 8 && a->bits != 16)) return file_wrong(w, "no PNG is made of %u x %u pixels of kind %u with %u bits", a->wide, a->high, a->kind, a->bits);
    size_t b = (size_t)png_channels(a->kind) * a->bits / 8, row = b * a->wide, whole;
    if (__builtin_mul_overflow(row, a->high, &whole) || whole != n) return file_wrong(w, "%zu bytes are not %u x %u pixels of %zu", n, a->wide, a->high, b);
    Crc sums;
    crc_open(&sums);
    static const uint8_t SIGN[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    bytes_put(m, out, SIGN, 8);
    size_t at = begin(m, out, "IHDR");
    uint8_t *h = bytes_more(m, out, 13);
    memset(h, 0, 13);
    be32(h, a->wide);
    be32(h + 4, a->high);
    h[8] = a->bits;
    h[9] = a->kind;
    if (!end(m, out, at, &sums, w)) return false;
    if (a->srgb) { at = begin(m, out, "sRGB"); PUSH(m, *out, 0); if (!end(m, out, at, &sums, w)) return false; }
    if (a->key) {
        size_t k = strlen(a->key);
        if (!k || k > 79) return file_wrong(w, "a key of %zu letters", k);
        at = begin(m, out, "tEXt");
        bytes_put(m, out, a->key, k + 1);
        bytes_put(m, out, a->text, a->text ? strlen(a->text) : 0);
        if (!end(m, out, at, &sums, w)) return false;
    }
    at = begin(m, out, "IDAT");
    Bytes up = {0}, to = {0}, other = {0};
    SIZED(own, up, row);
    SIZED(own, to, row + 1);
    SIZED(own, other, row + 1);
    const uint8_t *before = up.p;
    Pack k = {.m = m, .out = out};
    tdefl_compressor *small = NULL;
    if (a->how == PNG_QUICK) {
        // As much as it takes when nothing repeats, so the list does not grow on the way.
        size_t from = out->n;
        bytes_more(m, out, whole / 2);
        out->n = from;
        pack_open(&k, m, out);
    } else {
        size_t cap = 0;
        small = mem_grow(own, NULL, &cap, 1, sizeof *small);
        // miniz's level 6: 128 tries, and one byte more looked at before a match is taken.
        if (tdefl_init(small, more, &k, TDEFL_WRITE_ZLIB_HEADER | 128) != TDEFL_STATUS_OKAY) give_up("miniz does not start");
    }
    for (uint32_t y = 0; y < a->high; y++) {
        const uint8_t *line = px + (size_t)y * row;
        const uint8_t *is = best(to.p, other.p, line, before, row, b);
        before = line;
        if (a->how == PNG_QUICK) pack_row(&k, is, row + 1);
        else if (tdefl_compress_buffer(small, is, row + 1, TDEFL_NO_FLUSH) != TDEFL_STATUS_OKAY) give_up("miniz does not pack");
    }
    if (small) { if (tdefl_compress_buffer(small, NULL, 0, TDEFL_FINISH) != TDEFL_STATUS_DONE) give_up("miniz does not end"); }
    else {
        pack_close(&k);
        // Larger than not packed at all: then it is not. The crate counts the last stretch so, and means the same.
        size_t all = (row + 1) * a->high, stretch = UINT16_MAX, plain = (all - 1) / stretch * (stretch + 5) + all % stretch + 5 + 6;
        if (out->n - at - 8 > plain) {
            out->n = at + 8;
            uint32_t sum = 1;
            size_t left = all, here = 0;   // of all, and of this stretch
            static const uint8_t ZLIB[2] = {0x78, 1}, NO_FILTER[1] = {0};
            bytes_put(m, out, ZLIB, 2);
            for (uint32_t y = 0; y < a->high; y++) for (int part = 0; part < 2; part++) {
                const uint8_t *p = part ? px + (size_t)y * row : NO_FILTER;
                size_t many = part ? row : 1;
                sum = file_adler(sum, p, many);
                while (many) {
                    if (!here) {
                        here = left < stretch ? left : stretch;
                        uint8_t s[5] = {left <= stretch, (uint8_t)here, (uint8_t)(here >> 8), (uint8_t)~here, (uint8_t)(~here >> 8)};
                        bytes_put(m, out, s, 5);
                    }
                    size_t now = many < here ? many : here;
                    bytes_put(m, out, p, now);
                    p += now;
                    many -= now;
                    here -= now;
                    left -= now;
                }
            }
            be32(bytes_more(m, out, 4), sum);
        }
    }
    if (!end(m, out, at, &sums, w)) return false;
    at = begin(m, out, "IEND");
    return end(m, out, at, &sums, w);
}

bool png_write(Mem *m, const PngAsk *ask, const void *px, size_t n, Bytes *out, Wrong *w) {
    Mem own;
    mem_open(&own);
    *out = (Bytes){0};
    bool good = write_in(m, &own, ask, px, n, out, w);
    mem_close(&own);
    return good;
}
