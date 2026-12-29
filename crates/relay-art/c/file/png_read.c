#include "file/png.h"
#include <emmintrin.h>
#include <stdio.h>

/// One pixel of `b` bytes (3 to 8) as the low half of a register. For 3 one byte more is read, for 6 two.
static inline __m128i pixel(const uint8_t *p, size_t b) {
    if (b > 4) return _mm_loadl_epi64((const __m128i *)(const void *)p);
    int32_t x;
    memcpy(&x, p, 4);
    return _mm_cvtsi32_si128(x);
}
static inline void put_pixel(uint8_t *p, __m128i v, size_t b) {
    if (b > 4) { _mm_storel_epi64((__m128i *)(void *)p, v); return; }
    int32_t x = _mm_cvtsi128_si32(v);
    memcpy(p, &x, 4);
}
static inline __m128i pick(__m128i when, __m128i a, __m128i b) { return _mm_or_si128(_mm_and_si128(when, a), _mm_andnot_si128(when, b)); }
static inline __m128i size_of(__m128i x) { return _mm_max_epi16(x, _mm_sub_epi16(_mm_setzero_si128(), x)); }

/// The three filters that need the pixel before, for pixels of `b` bytes known where this is put in.
static inline __attribute__((always_inline)) void by_pixels(uint8_t *to, const uint8_t *from, const uint8_t *up, size_t n, size_t b, int filter) {
    const __m128i zero = _mm_setzero_si128(), all = _mm_set1_epi8(-1);
    __m128i a = zero, c = zero;
    if (filter == 3) {
        // The machine means up and the file down. Of what is left to 255 it is the other way round, and taking those for the
        // pixels leaves two steps from one to the next.
        a = all;
        for (size_t i = 0; i < n; i += b) {
            __m128i x = pixel(from + i, b), u = _mm_xor_si128(pixel(up + i, b), all);
            a = _mm_sub_epi8(_mm_avg_epu8(a, u), x);
            put_pixel(to + i, _mm_xor_si128(a, all), b);
        }
        return;
    }
    for (size_t i = 0; i < n; i += b) {
        __m128i x = pixel(from + i, b);
        if (filter == 1) { a = _mm_add_epi8(a, x); put_pixel(to + i, a, b); continue; }
        __m128i u = pixel(up + i, b);
        __m128i wa = _mm_unpacklo_epi8(a, zero), wu = _mm_unpacklo_epi8(u, zero), pa = _mm_sub_epi16(wu, c), pb = _mm_sub_epi16(wa, c), pc = _mm_add_epi16(pa, pb);
        pa = size_of(pa);
        pb = size_of(pb);
        pc = size_of(pc);
        __m128i best = _mm_min_epi16(pc, _mm_min_epi16(pa, pb));
        __m128i by = pick(_mm_cmpeq_epi16(best, pa), wa, pick(_mm_cmpeq_epi16(best, pb), wu, c));
        a = _mm_add_epi8(x, _mm_packus_epi16(by, by));
        c = wu;
        put_pixel(to + i, a, b);
    }
}
static uint8_t paeth(int a, int b, int c) {
    int pa = b > c ? b - c : c - b, pb = a > c ? a - c : c - a, pc = a + b - 2 * c;
    if (pc < 0) pc = -pc;
    return (uint8_t)(pa <= pb && pa <= pc ? a : pb <= pc ? b : c);
}

/// A row without its filter. Up to 5 bytes past the row are written, and as many past `from` and `up` read. `to` may be 16 bytes or
/// more before `from`.
static bool unfilter(uint8_t *to, const uint8_t *from, const uint8_t *up, size_t n, size_t b, int filter) {
    if (filter > 4) return false;
    if (filter == 0) { memmove(to, from, n); return true; }
    if (filter == 2) {
        size_t i = 0;
        for (; n - i >= 16; i += 16) _mm_storeu_si128((__m128i *)(void *)(to + i), _mm_add_epi8(_mm_loadu_si128((const __m128i *)(const void *)(from + i)), _mm_loadu_si128((const __m128i *)(const void *)(up + i))));
        for (; i < n; i++) to[i] = (uint8_t)(from[i] + up[i]);
        return true;
    }
#define KIND(B) case B: if (filter == 1) by_pixels(to, from, up, n, B, 1); else if (filter == 3) by_pixels(to, from, up, n, B, 3); else by_pixels(to, from, up, n, B, 4); return true;
    switch (b) { KIND(3) KIND(4) KIND(6) KIND(8) default: break; }
#undef KIND
    for (size_t i = 0; i < n; i++) {
        int a = i < b ? 0 : to[i - b], c = i < b ? 0 : up[i - b];
        to[i] = (uint8_t)(from[i] + (filter == 1 ? a : filter == 3 ? (a + up[i]) >> 1 : paeth(a, up[i], c)));
    }
    return true;
}

// ---- the parts of a file

typedef struct {
    uint32_t wide, high;
    uint8_t kind, bits;
    bool laced, seen;                              // seen: its size was read
    uint8_t palette[768], clear[256];
    size_t n_palette, n_clear;                     // bytes
    bool cicp, bkgd;                               // there already
    uint64_t frame;                                // the number of the next step of a film
    size_t left, room;                             // of the 64 MB, and of what a part is read into
} File;

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static size_t row_bytes(uint32_t wide, unsigned kind, unsigned bits) { return (size_t)(((uint64_t)wide * png_channels(kind) * bits + 7) / 8); }

static bool head(File *f, const uint8_t *p, Wrong *w) {
    if (f->seen) return file_wrong(w, "its IHDR part is there twice");
    f->wide = be32(p);
    f->high = be32(p + 4);
    f->bits = p[8];
    f->kind = p[9];
    if (!f->wide || !f->high) return file_wrong(w, "it is %u x %u pixels", f->wide, f->high);
    bool good = f->bits == 8 || (f->bits == 16 && f->kind != PNG_PALETTE) || ((f->bits == 1 || f->bits == 2 || f->bits == 4) && (f->kind == PNG_GREY || f->kind == PNG_PALETTE));
    if (!good || f->kind > 6 || f->kind == 1 || f->kind == 5) return file_wrong(w, "there are no pictures of kind %u with %u bits", f->kind, f->bits);
    if (p[10] || p[11] || p[12] > 1) return file_wrong(w, "it is packed (%u), filtered (%u) or interlaced (%u) in a way there is not", p[10], p[11], p[12]);
    f->laced = p[12];
    f->seen = true;
    return true;
}

/// A part that is whole and whose sum is right. What is wrong with one that a picture can do without is passed over, but
/// where the Rust's reader stops. The picture's own pixels are not here yet, so none is too late.
static bool part(File *f, uint32_t what, const uint8_t *p, size_t n, Wrong *w) {
#define NAME(a, b, c, d) ((uint32_t)a << 24 | (uint32_t)b << 16 | (uint32_t)c << 8 | (uint32_t)d)
    switch (what) {
        case NAME('I', 'H', 'D', 'R'): return head(f, p, w);
        case NAME('I', 'E', 'N', 'D'): return file_wrong(w, "it has no pixels");
        case NAME('P', 'L', 'T', 'E'):
            if (f->n_palette) return file_wrong(w, "its PLTE part is there twice");
            memcpy(f->palette, p, n);
            f->n_palette = n;
            return true;
        case NAME('t', 'R', 'N', 'S'): {
            if (f->n_clear) return true;
            size_t wide = f->bits < 16 ? 1 : 2, many = f->kind == PNG_GREY ? 1 : f->kind == PNG_RGB ? 3 : 0;
            if (f->kind == PNG_PALETTE ? !f->n_palette : !many || n < many * 2) return true;
            if (many && wide == 1) { for (size_t i = 0; i < many; i++) f->clear[i] = p[i * 2 + 1]; f->n_clear = many; }
            else { memcpy(f->clear, p, n); f->n_clear = n; }
            return true;
        }
        case NAME('f', 'c', 'T', 'L'):
            if (be32(p) != f->frame) return file_wrong(w, "the steps of its film are not in order");
            f->frame++;
            if (p[24] > 2 || p[25] > 1) return file_wrong(w, "a step of its film is put on in a way there is not");
            if (be32(p + 4) != f->wide || be32(p + 8) != f->high || be32(p + 12) || be32(p + 16)) return file_wrong(w, "its film's first picture is not of its size");
            return true;
        case NAME('c', 'I', 'C', 'P'):
            if (f->cicp || f->n_palette) return true;
            if (p[3] > 1 || p[2]) return file_wrong(w, "its colours are said (cICP) in a way there is not");
            f->cicp = true;
            return true;
        case NAME('b', 'K', 'G', 'D'):
            if (!f->bkgd && f->kind == PNG_PALETTE && !f->n_palette) return file_wrong(w, "a background from a palette it does not have");
            if (n == (f->kind == PNG_PALETTE ? 1u : f->kind == PNG_RGB || f->kind == PNG_RGBA ? 6u : 2u)) f->bkgd = true;
            return true;
        case NAME('t', 'E', 'X', 't'): case NAME('z', 'T', 'X', 't'): case NAME('i', 'T', 'X', 't'):
            if (f->left < n) return file_wrong(w, "it has more words than are read");
            f->left -= n;
            return true;
        default: return true;
    }
}

/// How long a part may be; false for one that is not known, and passed over.
static bool known(uint32_t what, uint32_t *least, uint32_t *most) {
#define LONG(a, b) *least = a; *most = b; return true
    switch (what) {
        case NAME('I', 'H', 'D', 'R'): LONG(13, 13);
        case NAME('P', 'L', 'T', 'E'): LONG(3, 768);
        case NAME('I', 'E', 'N', 'D'): LONG(0, 0);
        case NAME('t', 'R', 'N', 'S'): LONG(1, 256);
        case NAME('f', 'c', 'T', 'L'): LONG(26, 26);
        case NAME('c', 'I', 'C', 'P'): LONG(4, 4);
        case NAME('b', 'K', 'G', 'D'): LONG(1, 6);
        case NAME('e', 'X', 'I', 'f'): case NAME('i', 'C', 'C', 'P'): case NAME('t', 'E', 'X', 't'): case NAME('z', 'T', 'X', 't'): case NAME('i', 'T', 'X', 't'): LONG(0, UINT32_MAX >> 1);
        // sBIT, pHYs, gAMA, cHRM, sRGB, mDCV, cLLI and acTL say nothing that is asked here, and whatever is wrong with them is passed over.
        default: return false;
    }
#undef LONG
}

typedef struct { const uint8_t *p; size_t n; } Piece;
LIST(Piece, Pieces);

/// To the end of the pixels: what the file says before them, and where they are.
static bool walk(Mem *m, const uint8_t *p, size_t n, const Crc *sums, File *f, Pieces *pixels, Wrong *w) {
    static const uint8_t SIGN[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    const uint32_t IDAT = NAME('I', 'D', 'A', 'T');
    if (n < 8 || memcmp(p, SIGN, 8)) return file_wrong(w, "it is no PNG");
    for (size_t at = 8;;) {
        if (n - at < 8) return file_wrong(w, "it is cut short");
        uint32_t len = be32(p + at), what = be32(p + at + 4), least, most;
        char name[5] = {0};
        for (int i = 0; i < 4; i++) { uint8_t c = p[at + 4 + (size_t)i]; name[i] = c > 32 && c < 127 ? (char)c : '?'; }
        if (pixels->n && what != IDAT) return true;
        bool must = !(p[at + 4] & 32), is = known(what, &least, &most), fits = is && len >= least && len <= most;
        if (!f->seen && what != NAME('I', 'H', 'D', 'R')) return file_wrong(w, "its %s part is before its size", name);
        if (what == NAME('f', 'd', 'A', 'T')) return file_wrong(w, "a later picture of its film is before the first");
        if (what != IDAT && !is && must) return file_wrong(w, "it has a part (%s) that is not known and cannot be done without", name);
        if (is && !fits && (must || what == NAME('f', 'c', 'T', 'L'))) return file_wrong(w, "its %s part is of the wrong length", name);
        if (n - at - 8 < len || n - at - 8 - len < 4) return file_wrong(w, "it is cut short");
        const uint8_t *body = p + at + 8;
        if (fits) for (; f->room < len; f->room *= 2) {
            // The crate reads a part into a list that doubles, and counts that.
            if (!f->left) return file_wrong(w, "it has more beside its picture than is read");
            size_t more = f->room < f->left ? f->room : f->left;
            f->left -= more;
            if (more < f->room) { f->room += more; if (f->room < len) return file_wrong(w, "it has more beside its picture than is read"); break; }
        }
        bool right = file_crc(sums, 0, body - 4, (size_t)len + 4) == be32(body + len);
        if (!right && must) return file_wrong(w, "the sum of its %s part is not right", name);
        if (what == IDAT) PUSH(m, *pixels, (Piece){body, len});
        else if (right && fits && !part(f, what, body, len, w)) return false;
        at += (size_t)len + 12;
    }
}

// ---- from its rows to ours

typedef struct { const File *f; bool as8; uint8_t kind, bits; uint8_t of[256][4]; } Turn;

static void turn_row(const Turn *t, const uint8_t *from, uint8_t *to, size_t many) {
    const File *f = t->f;
    if (!t->as8 || (f->bits == 8 && f->kind == t->kind)) { memcpy(to, from, row_bytes((uint32_t)many, f->kind, f->bits)); return; }
    if (f->bits < 16 && (f->kind == PNG_PALETTE || f->bits < 8)) {
        // Small numbers: each is looked up.
        unsigned c = png_channels(t->kind), b = f->bits, mask = (1u << b) - 1;
        for (size_t i = 0; i < many; i++, to += c) {
            size_t bit = i * b;
            const uint8_t *q = t->of[from[bit >> 3] >> (8 - b - (bit & 7)) & mask];
            to[0] = q[0];
            if (c == 2) to[1] = q[3];
            if (c > 2) { to[1] = q[1]; to[2] = q[2]; }
            if (c > 3) to[3] = q[3];
        }
        return;
    }
    size_t c = png_channels(f->kind), wide = f->bits / 8, each = c * wide;
    bool clear = f->n_clear > 0, can = f->n_clear == each;
    for (size_t i = 0; i < many; i++, from += each) {
        for (size_t k = 0; k < c; k++) *to++ = from[k * wide];
        if (clear) *to++ = can && !memcmp(from, f->clear, each) ? 0 : 255;
    }
}

static void looked_up(Turn *t) {
    const File *f = t->f;
    for (unsigned i = 0; i < 256; i++) {
        uint8_t *q = t->of[i];
        q[3] = 255;
        if (f->kind == PNG_PALETTE) {
            if (i < f->n_palette / 3) memcpy(q, f->palette + i * 3, 3); else memset(q, 0, 3);
            if (f->n_clear <= f->n_palette / 3 && i < f->n_clear) q[3] = f->clear[i];
        } else {
            q[0] = q[1] = q[2] = (uint8_t)(i * (255 / ((1u << f->bits) - 1)));
            if (f->n_clear && i == f->clear[0]) q[3] = 0;
        }
    }
}

static const uint8_t PASS[7][4] = {{0, 0, 8, 8}, {4, 0, 8, 8}, {0, 4, 4, 8}, {2, 0, 4, 4}, {0, 2, 2, 4}, {1, 0, 2, 2}, {0, 1, 1, 2}};   // from x, y; every x, y
static uint32_t of_pass(uint32_t all, uint32_t from, uint32_t every) { return all > from ? (all - from - 1) / every + 1 : 0; }

static bool png_in(Mem *m, const uint8_t *p, size_t n, bool as8, Png *out, Mem *own, Wrong *w) {
    Crc sums;
    crc_open(&sums);
    File f = {.left = 64 << 20, .room = 128};
    Pieces pixels = {0};
    if (!walk(own, p, n, &sums, &f, &pixels, w)) return false;
    Turn t = {.f = &f, .as8 = as8, .kind = f.kind, .bits = f.bits};
    if (as8) {
        t.bits = 8;
        if (f.kind == PNG_PALETTE) t.kind = f.n_clear ? PNG_RGBA : PNG_RGB;
        else if (f.n_clear) t.kind = f.kind == PNG_GREY ? PNG_GREY_ALPHA : PNG_RGBA;
        if (f.kind == PNG_PALETTE && (!f.n_palette || f.n_palette % 3)) return file_wrong(w, f.n_palette ? "its palette is cut short" : "it has no palette");
        if (f.kind == PNG_PALETTE || f.bits < 8) looked_up(&t);
    }
    *out = (Png){.wide = f.wide, .high = f.high, .kind = t.kind, .bits = t.bits, .row = row_bytes(f.wide, t.kind, t.bits)};
    if (out->row > f.left) return file_wrong(w, "its rows are longer than are read");
    // Rows as they are packed: a byte for the filter before each.
    size_t packed = 0, b = (size_t)png_channels(f.kind) * f.bits / 8, all = 0;
    if (!b) b = 1;
    for (size_t i = 0; i < pixels.n; i++) packed += AT(pixels, i).n;
    unsigned passes = f.laced ? 7 : 1;
    uint32_t wide[7], high[7];
    for (unsigned k = 0; k < passes; k++) {
        const uint8_t *s = PASS[k];
        wide[k] = f.laced ? of_pass(f.wide, s[0], s[2]) : f.wide;
        high[k] = f.laced ? of_pass(f.high, s[1], s[3]) : f.high;
        size_t rows;
        if (wide[k] && (__builtin_mul_overflow(1 + row_bytes(wide[k], f.kind, f.bits), high[k], &rows) || __builtin_add_overflow(all, rows, &all))) return file_wrong(w, "it is larger than memory");
    }
    if (all > PNG_MOST + ((size_t)f.high * 2)) return file_wrong(w, "its pixels take more than the %zu bytes that are read", PNG_MOST);
    if (all > unpack_most(packed)) return file_wrong(w, "it does not have enough pixels for its size");
    const uint8_t *from = AT(pixels, 0).p;
    Bytes joined = {0}, raw = {0}, rows = {0};
    if (pixels.n > 1) {
        SIZED(own, joined, packed + 1);
        packed = 0;
        for (size_t i = 0; i < pixels.n; i++) { Piece q = AT(pixels, i); memcpy(joined.p + packed, q.p, q.n); packed += q.n; }
        from = joined.p;
    }
    // Where rows stay as they are they are unpacked where they will be, AHEAD bytes on: a row is filtered to before where it is read.
    enum { AHEAD = 16 };
    bool straight = !f.laced && t.kind == f.kind && t.bits == f.bits;
    SIZED(straight ? m : own, raw, AHEAD + all + SPARE);
    if (!file_unpack(from, packed, raw.p + AHEAD, all, w)) return false;
    // The pixels asked for can be 4 bytes for each bit there is: made only now that all are known to be there.
    size_t whole;
    if (__builtin_mul_overflow(out->row, f.high, &whole) || whole > PNG_MOST) return file_wrong(w, "its pixels take more than the %zu bytes that are read", PNG_MOST);
    if (straight) out->px = raw; else SIZED(m, out->px, whole + SPARE);
    size_t longest = row_bytes(f.wide, f.kind, f.bits) + SPARE;
    SIZED(own, rows, 3 * longest);
    uint8_t *up = rows.p, *here = rows.p + longest, *turned = NULL;
    Bytes wider = {0};
    if (f.laced) { SIZED(own, wider, out->row + SPARE); turned = wider.p; }
    size_t pixel = (size_t)png_channels(t.kind) * t.bits;   // bits of one of ours
    const uint8_t *q = raw.p + AHEAD;
    for (unsigned k = 0; k < passes; k++) {
        if (!wide[k]) continue;
        size_t row = row_bytes(wide[k], f.kind, f.bits);
        memset(up, 0, row + 8);
        for (uint32_t y = 0; y < high[k]; y++, q += row + 1) {
            uint8_t *to = out->px.p + (size_t)y * out->row;
            if (!unfilter(straight ? to : here, q + 1, straight && y ? to - out->row : up, row, b, *q)) return file_wrong(w, "there is no filter %u", *q);
            if (straight) continue;
            if (!f.laced) turn_row(&t, here, to, wide[k]);
            else {
                turn_row(&t, here, turned, wide[k]);
                const uint8_t *s = PASS[k];
                uint8_t *line = out->px.p + ((size_t)y * s[3] + s[1]) * out->row;
                size_t by = pixel / 8;
                for (size_t x = 0; x < wide[k]; x++) {
                    size_t at = x * s[2] + s[0];
                    if (by) { memcpy(line + at * by, turned + x * by, by); continue; }
                    unsigned v = turned[x * pixel >> 3] >> (8 - pixel - (x * pixel & 7)) & ((1u << pixel) - 1);
                    line[at * pixel >> 3] = (uint8_t)(line[at * pixel >> 3] | v << (8 - pixel - (at * pixel & 7)));
                }
            }
            uint8_t *other = up;
            up = here;
            here = other;
        }
    }
    out->px.n = whole;
    return true;
}

bool png_read(Mem *m, const void *file, size_t n, bool as8, Png *out, Wrong *w) {
    Mem own;
    mem_open(&own);
    bool good = png_in(m, file, n, as8, out, &own, w);
    mem_close(&own);
    if (!good) *out = (Png){0};
    return good;
}

bool png_rgba(Mem *m, const void *file, size_t n, Png *out, Wrong *w) {
    // A grey one of a gigabyte would be four: known from its first part, before any of it is unpacked.
    const uint8_t *p = file;
    if (n >= 24 && !memcmp(p + 12, "IHDR", 4) && (uint64_t)be32(p + 16) * be32(p + 20) > PNG_MOST / 4) return file_wrong(w, "its pixels take more than the %zu bytes that are read", PNG_MOST);
    if (!png_read(m, file, n, true, out, w)) return false;
    if (out->kind == PNG_RGBA) return true;
    unsigned c = png_channels(out->kind);
    size_t many = out->px.n / c, row = (size_t)out->wide * 4;
    if (many > SIZE_MAX / 16) return file_wrong(w, "it is larger than memory");
    Bytes px = {0};
    SIZED(m, px, many * 4);
    const uint8_t *from = out->px.p;
    uint8_t *to = px.p;
    for (size_t i = 0; i < many; i++, from += c, to += 4) {
        bool grey = c < 3;
        to[0] = from[0];
        to[1] = from[grey ? 0 : 1];
        to[2] = from[grey ? 0 : 2];
        to[3] = c == 2 ? from[1] : 255;
    }
    out->px = px;
    out->kind = PNG_RGBA;
    out->row = row;
    return true;
}
