// A picture in a JPEG file as zune-jpeg reads it (its processor's own ways and its plain ones give the same): the coefficients of all
// scans, each block back to its samples in whole numbers, the coarser components spread between their neighbours, and the colours of it.
//
// Of a file whose codes are spoilt but can still be read, some samples come out otherwise than there.
// Read: 8 bits, by Huffman's codes, in one go or progressive, of one, three or four components. Refused in words of its own: files that
// are not whole, and the rare kinds (by arithmetic, lossless, 12 bits, two components, files that leave out their tables).
#include "ask/look.h"

enum { ENDS_ = 16384 };                                     // pixels a side may have
static const uint8_t ZIG[80] = {0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
    63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63};
/// For each 16 bits that may come: the length of the code they begin with (0: none), and what it stands for.
typedef struct { uint8_t len, is; } Code;
LIST(Code, Codes);
LIST(int16_t, Coeffs);
typedef struct {
    uint8_t id, h, v, table;
    bool latched, seen;                                     // its quantities are taken; its first coefficients came
    uint16_t quant[64];
    size_t wide, high, across, down;                        // blocks held; blocks a scan of it alone has
    Coeffs at;
    int before;
} Part_;
typedef struct {
    Mem *m;
    const uint8_t *p;
    size_t n, at;
    uint64_t bits;
    unsigned held, lent;                                    // bits waiting; of them, those made up past the end of the scan
    uint16_t quant[4][64];
    bool quants[4];
    Codes codes[2][4];
    Part_ part[4];
    size_t parts, w, h, hmax, vmax, every;
    unsigned skip;                                          // blocks whose band has ended
    bool jfif, adobe, progressive;
    uint8_t transform;
    const char *why;
} Jpeg;
static bool no_(Jpeg *j, const char *why) { if (!j->why) j->why = why; return false; }

// ---- bits
static void more(Jpeg *j) {
    while (j->held <= 56) {
        uint64_t b = 0;
        if (j->at < j->n && (j->p[j->at] != 0xff || (j->at + 1 < j->n && !j->p[j->at + 1]))) { b = j->p[j->at]; j->at += b == 0xff ? 2 : 1; }
        else j->lent += 8;
        j->bits |= b << (56 - j->held);
        j->held += 8;
    }
}
static bool drop(Jpeg *j, unsigned n) {
    j->bits <<= n;
    j->held -= n;
    return j->held >= j->lent || no_(j, "it is not whole");
}
/// 0 where nothing more is to be had: `why` is said then.
static unsigned take(Jpeg *j, unsigned n) {
    if (!n) return 0;
    if (j->held < n) more(j);
    unsigned v = (unsigned)(j->bits >> (64 - n));
    return drop(j, n) ? v : 0;
}
static int code(Jpeg *j, const Codes *of) {
    if (j->held < 16) more(j);
    if (!of->n) { no_(j, "a table of codes is missing"); return -1; }
    Code c = AT(*of, j->bits >> 48);
    if (!c.len) { no_(j, "a code that is none"); return -1; }
    return drop(j, c.len) ? c.is : -1;
}
static int extended(unsigned v, unsigned n) { return n && v < 1u << (n - 1) ? (int)v - (1 << n) + 1 : (int)v; }

// ---- blocks
static bool plain(Jpeg *j, Part_ *c, int16_t *b, const Codes *dc, const Codes *ac) {
    int s = code(j, dc);
    if (s < 0 || s > 15) return no_(j, "a code that is none");
    c->before = (int16_t)(c->before + extended(take(j, (unsigned)s), (unsigned)s));
    b[0] = (int16_t)c->before;
    for (unsigned k = 1; k < 64; k++) {
        int rs = code(j, ac);
        if (rs < 0) return false;
        unsigned r = (unsigned)rs >> 4, n = (unsigned)rs & 15;
        if (!n) { if (r != 15) break; k += 15; continue; }
        k += r;
        if (k > 63) return no_(j, "a block of too many");
        b[ZIG[k]] = (int16_t)extended(take(j, n), n);
    }
    return !j->why;
}
static bool band_first(Jpeg *j, int16_t *b, const Codes *ac, unsigned from, unsigned to, unsigned low) {
    if (j->skip) { j->skip--; return true; }
    for (unsigned k = from; k <= to; k++) {
        int rs = code(j, ac);
        if (rs < 0) return false;
        unsigned r = (unsigned)rs >> 4, n = (unsigned)rs & 15;
        if (!n) {
            if (r == 15) { k += 15; continue; }
            j->skip = (1u << r) - 1 + take(j, r);
            break;
        }
        k += r;
        if (k > to) return no_(j, "a block of too many");
        b[ZIG[k]] = (int16_t)(extended(take(j, n), n) * (1 << low));
    }
    return !j->why;
}
/// One bit more of a coefficient there is.
static void finer(Jpeg *j, int16_t *x, int bit) { if (take(j, 1) && !(*x & bit)) *x = (int16_t)(*x + (*x >= 0 ? bit : -bit)); }
static bool band_next(Jpeg *j, int16_t *b, const Codes *ac, unsigned from, unsigned to, unsigned low) {
    int bit = 1 << low;
    unsigned k = from;
    if (!j->skip) for (; k <= to; k++) {
        int rs = code(j, ac), put = 0;
        if (rs < 0) return false;
        unsigned r = (unsigned)rs >> 4, n = (unsigned)rs & 15;
        if (n > 1) return no_(j, "a code that is none");
        if (n) put = take(j, 1) ? bit : -bit;
        else if (r < 15) { j->skip = (1u << r) + take(j, r); break; }
        for (; k <= to; k++) {
            int16_t *x = &b[ZIG[k]];
            if (*x) finer(j, x, bit);
            else if (!r--) { *x = (int16_t)put; break; }
        }
        if (j->why) return false;
    }
    if (j->skip) {
        for (; k <= to; k++) if (b[ZIG[k]]) finer(j, &b[ZIG[k]], bit);
        j->skip--;
    }
    return !j->why;
}
static bool scan(Jpeg *j, const uint8_t *s, size_t n) {
    size_t many = n ? s[0] : 0, w, h;
    Part_ *of[4] = {NULL};
    uint8_t with[4] = {0};
    if (!j->parts) return no_(j, "a scan before its frame");
    if (!many || many > 4 || n != 4 + 2 * many) return no_(j, "a scan of a wrong length");
    for (size_t i = 0; i < many; i++) {
        for (size_t k = 0; k < j->parts && !of[i]; k++) if (j->part[k].id == s[1 + 2 * i]) of[i] = &j->part[k];
        with[i] = s[2 + 2 * i];
        if (!of[i] || with[i] >> 4 > 3 || (with[i] & 15) > 3) return no_(j, "a scan of a component there is none of");
        for (size_t k = 0; k < i; k++) if (of[k] == of[i]) return no_(j, "a scan with a component twice");
    }
    unsigned from = s[n - 3], to = s[n - 2], high = s[n - 1] >> 4, low = s[n - 1] & 15;
    if (!j->progressive) { from = 0; to = 63; high = low = 0; }
    else if (from > to || to > 63 || low > 13 || (!from && to) || (from && many > 1) || (high && high != low + 1)) return no_(j, "a scan of a wrong band");
    for (size_t i = 0; i < many; i++) {
        if (!of[i]->latched) {
            if (!SPOT(j->quants, of[i]->table)) return no_(j, "a table of quantities is missing");
            copy(of[i]->quant, SPOT(j->quant, of[i]->table), sizeof of[i]->quant);
            of[i]->latched = true;
        }
        if (!from) { if (!j->progressive && of[i]->seen) return no_(j, "a component in two scans"); if (high && !of[i]->seen) return no_(j, "a scan of a wrong band"); of[i]->seen = true; }
        of[i]->before = 0;
    }
    if (many == 1) { w = of[0]->across; h = of[0]->down; }
    else { w = of[0]->wide / of[0]->h; h = of[0]->high / of[0]->v; }
    j->bits = 0;
    j->held = j->lent = j->skip = 0;
    for (size_t i = 0; i < w * h; i++) {
        if (j->every && i && i % j->every == 0) {
            // What is left of the last byte, then the mark.
            if (j->held - j->lent >= 8 || j->at + 1 >= j->n || j->p[j->at] != 0xff || (j->p[j->at + 1] & 0xf8) != 0xd0) return no_(j, "it is not whole");
            j->at += 2;
            j->bits = 0;
            j->held = j->lent = j->skip = 0;
            for (size_t k = 0; k < many; k++) of[k]->before = 0;
        }
        for (size_t k = 0; k < many; k++) {
            Part_ *c = of[k];
            size_t bw = many == 1 ? 1 : c->h, bh = many == 1 ? 1 : c->v;
            for (size_t y = 0; y < bh; y++) for (size_t x = 0; x < bw; x++) {
                int16_t *b = SPAN(c->at, ((i / w * bh + y) * c->wide + i % w * bw + x) * 64, 64);
                const Codes *dc = &j->codes[0][with[k] >> 4], *ac = &j->codes[1][with[k] & 15];
                bool ok = true;
                if (!j->progressive) ok = plain(j, c, b, dc, ac);
                else if (from) ok = high ? band_next(j, b, ac, from, to, low) : band_first(j, b, ac, from, to, low);
                else if (high) { if (take(j, 1)) b[0] = (int16_t)(b[0] | 1 << low); }
                else {
                    int s_ = code(j, dc);
                    if (s_ < 0 || s_ > 15) return no_(j, "a code that is none");
                    c->before = (int16_t)(c->before + extended(take(j, (unsigned)s_), (unsigned)s_));
                    b[0] = (int16_t)(c->before * (1 << low));
                }
                if (!ok || j->why) return false;
            }
        }
    }
    return true;
}

// ---- what is said before a scan
static bool tables(Jpeg *j, const uint8_t *s, size_t n) {
    while (n) {
        unsigned kind = s[0] >> 4, id = s[0] & 15, at = 0, many = 0;
        if (kind > 1 || id > 3 || n < 17) return no_(j, "a table of codes that is none");
        for (int i = 1; i <= 16; i++) many += s[i];
        if (many > 256 || n < 17 + many) return no_(j, "a table of codes that is none");
        Codes *c = &j->codes[kind][id];
        SIZED(j->m, *c, 65536);
        FILL(*c, ((Code){0, 0}));
        const uint8_t *is = s + 17;
        for (unsigned len_ = 1; len_ <= 16; len_++) for (unsigned i = 0; i < s[len_]; i++, is++) {
            unsigned wide = 1u << (16 - len_);
            if (at + wide > 65536) return no_(j, "a table of codes that is none");
            Code *to = SPAN(*c, at, wide);
            for (unsigned k = 0; k < wide; k++) to[k] = (Code){(uint8_t)len_, *is};
            at += wide;
        }
        s += 17 + many;
        n -= 17 + many;
    }
    return true;
}
static bool quantities(Jpeg *j, const uint8_t *s, size_t n) {
    while (n) {
        unsigned wide = s[0] >> 4, id = s[0] & 15;
        if (wide > 1 || id > 3 || n < 1 + 64 * (wide + 1)) return no_(j, "a table of quantities that is none");
        for (size_t i = 0; i < 64; i++) j->quant[id][ZIG[i]] = wide ? (uint16_t)(s[1 + 2 * i] << 8 | s[2 + 2 * i]) : s[1 + i];
        j->quants[id] = true;
        s += 1 + 64 * (wide + 1);
        n -= 1 + 64 * (wide + 1);
    }
    return true;
}
static bool framed(Jpeg *j, const uint8_t *s, size_t n) {
    if (j->parts) return no_(j, "two frames");
    if (n < 6 || n != 6 + 3 * (size_t)s[5]) return no_(j, "a frame of a wrong length");
    size_t many = s[5], blocks = 0;
    j->h = (size_t)(s[1] << 8 | s[2]);
    j->w = (size_t)(s[3] << 8 | s[4]);
    if (s[0] != 8 || (many != 1 && many != 3 && many != 4)) return no_(j, "a kind that is not read");
    if (!j->w || !j->h || j->w > ENDS_ || j->h > ENDS_) return no_(j, "a size that is not read");
    j->hmax = j->vmax = 1;
    for (size_t i = 0; i < many; i++) {
        Part_ *c = &j->part[i];
        *c = (Part_){.id = s[6 + 3 * i], .h = s[7 + 3 * i] >> 4, .v = s[7 + 3 * i] & 15, .table = s[8 + 3 * i]};
        if ((c->h != 1 && c->h != 2 && c->h != 4) || !c->v || c->v > 4 || c->table > 3) return no_(j, "a component that is none");
        // One alone is not finer or coarser than any other.
        if (many == 1) c->h = c->v = 1;
        if (c->h > j->hmax) j->hmax = c->h;
        if (c->v > j->vmax) j->vmax = c->v;
    }
    size_t mw = (j->w + 8 * j->hmax - 1) / (8 * j->hmax), mh = (j->h + 8 * j->vmax - 1) / (8 * j->vmax);
    for (size_t i = 0; i < many; i++) {
        Part_ *c = &j->part[i];
        if (j->vmax % c->v) return no_(j, "a kind that is not read");
        c->wide = mw * c->h;
        c->high = mh * c->v;
        c->across = ((j->w * c->h + j->hmax - 1) / j->hmax + 7) / 8;
        c->down = ((j->h * c->v + j->vmax - 1) / j->vmax + 7) / 8;
        blocks += c->across * c->down;
    }
    // Each block has a bit at least: a short file that says it is large is none, and gets no room.
    if (blocks / 8 > j->n) return no_(j, "it is not whole");
    for (size_t i = 0; i < many; i++) { Part_ *c = &j->part[i]; SIZED(j->m, c->at, c->wide * c->high * 64); memset(c->at.p, 0, c->at.n * sizeof *c->at.p); }
    j->parts = many;
    return true;
}

// ---- back to samples: libjpeg's slow whole numbers, rounded once down and once across
static int32_t scaled(int32_t a, int32_t b) { return (int32_t)((uint32_t)a * (uint32_t)b); }
static int32_t plus(int32_t a, int32_t b) { return (int32_t)((uint32_t)a + (uint32_t)b); }
static int32_t less_(int32_t a, int32_t b) { return (int32_t)((uint32_t)a - (uint32_t)b); }
static void line(int32_t *v, size_t s, int32_t round_, int shift) {
    int32_t p1 = scaled(plus(v[2 * s], v[6 * s]), 4433), t2 = plus(p1, scaled(v[6 * s], -15137)), t3 = plus(p1, scaled(v[2 * s], 6270));
    int32_t t0 = scaled(plus(v[0], v[4 * s]), 8192), t1 = scaled(less_(v[0], v[4 * s]), 8192);
    int32_t x0 = plus(plus(t0, t3), round_), x3 = plus(less_(t0, t3), round_), x1 = plus(plus(t1, t2), round_), x2 = plus(less_(t1, t2), round_);
    t0 = v[7 * s]; t1 = v[5 * s]; t2 = v[3 * s]; t3 = v[s];
    int32_t p3 = plus(t0, t2), p4 = plus(t1, t3), p2 = plus(t1, t2), p5 = scaled(plus(p3, p4), 9633);
    p1 = plus(p5, scaled(plus(t0, t3), -7373));
    p2 = plus(p5, scaled(p2, -20995));
    p3 = scaled(p3, -16069);
    p4 = scaled(p4, -3196);
    t3 = plus(scaled(t3, 12299), plus(p1, p4));
    t2 = plus(scaled(t2, 25172), plus(p2, p3));
    t1 = plus(scaled(t1, 16819), plus(p2, p4));
    t0 = plus(scaled(t0, 2446), plus(p1, p3));
    v[0] = plus(x0, t3) >> shift;
    v[s] = plus(x1, t2) >> shift;
    v[2 * s] = plus(x2, t1) >> shift;
    v[3 * s] = plus(x3, t0) >> shift;
    v[4 * s] = less_(x3, t0) >> shift;
    v[5 * s] = less_(x2, t1) >> shift;
    v[6 * s] = less_(x1, t2) >> shift;
    v[7 * s] = less_(x0, t3) >> shift;
}
static uint8_t byte(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
/// A component as large as the picture. Past its own edge its last samples go on.
static Bytes whole_(Mem *m, const Jpeg *j, const Part_ *c) {
    size_t w = c->wide * 8, h = c->high * 8, own_w = (j->w * c->h + j->hmax - 1) / j->hmax, own_h = (j->h * c->v + j->vmax - 1) / j->vmax, hs = j->hmax / c->h, vs = j->vmax / c->v;
    Bytes s = {0}, out = {0};
    SIZED(m, s, w * h);
    for (size_t b = 0; b < c->wide * c->high; b++) {
        int32_t v[64];
        const int16_t *from = SPAN(c->at, b * 64, 64);
        for (int i = 0; i < 64; i++) v[i] = from[i] * (int32_t)c->quant[i];
        for (size_t i = 0; i < 8; i++) line(v + i, 8, 1 << 10, 11);
        for (size_t i = 0; i < 8; i++) {
            line(v + 8 * i, 1, (1 << 17) + (128 << 18), 18);
            uint8_t *to = SPAN(s, (b / c->wide * 8 + i) * w + b % c->wide * 8, 8);
            for (int k = 0; k < 8; k++) to[k] = byte(v[8 * i + (size_t)k]);
        }
    }
    for (size_t y = 0; y < own_h; y++) { uint8_t *r = SPAN(s, y * w, w); memset(r + own_w, r[own_w - 1], w - own_w); }
    if (hs == 1 && vs == 1) return s;
    SIZED(m, out, j->w * j->h);
    bool smooth_h = hs == 2 && own_w > 2, smooth = (hs == 1 && vs == 2) || (smooth_h && vs <= 2);
    LIST(int32_t, Sums);
    Sums sum = {0};
    SIZED(m, sum, w);
    for (size_t y = 0; y < j->h; y++) {
        size_t at = y / vs;
        const uint8_t *r = SPAN(s, at * w, w);
        uint8_t *to = SPAN(out, y * j->w, j->w);
        if (!smooth) { for (size_t x = 0; x < j->w; x++) to[x] = r[x / hs]; continue; }
        if (vs == 2) {
            size_t near = y % 2 ? (at + 1 < own_h ? at + 1 : at) : at ? at - 1 : 0;
            const uint8_t *o = SPAN(s, near * w, w);
            for (size_t x = 0; x < w; x++) sum.p[x] = 3 * r[x] + o[x];
        } else for (size_t x = 0; x < w; x++) sum.p[x] = r[x];
        if (hs == 1) { for (size_t x = 0; x < j->w; x++) to[x] = (uint8_t)((sum.p[x] + (y % 2 ? 2 : 1)) >> 2); continue; }
        // Even ones lean to the left, odd ones to the right.
        int even = vs == 2 ? 8 : 1, odd = vs == 2 ? 7 : 2, shift = vs == 2 ? 4 : 2;
        for (size_t x = 0; x < j->w; x++) {
            size_t i = x / 2, o = x % 2 ? (i + 1 < w ? i + 1 : i) : i ? i - 1 : 0;
            to[x] = (uint8_t)((3 * sum.p[i] + sum.p[o] + (x % 2 ? odd : even)) >> shift);
        }
    }
    return out;
}
static uint8_t times(unsigned a, unsigned b) { unsigned t = a * b + 128; return (uint8_t)((t + (t >> 8)) >> 8); }

bool look_jpeg(Mem *m, const uint8_t *p, size_t n, Picture *out, const char **why) {
    Mem own = {0};
    Jpeg j = {.m = &own, .p = p, .n = n, .at = 2};
    bool done = false;
    while (!done && !j.why) {
        while (j.at < n && p[j.at] != 0xff) j.at++;
        while (j.at < n && p[j.at] == 0xff) j.at++;
        if (j.at >= n) { no_(&j, "it is not whole"); break; }
        uint8_t mark = p[j.at++];
        if (!mark || mark == 0x01 || (mark >= 0xd0 && mark <= 0xd8)) continue;
        if (mark == 0xd9) { done = true; break; }
        size_t len_ = j.at + 2 <= n ? (size_t)(p[j.at] << 8 | p[j.at + 1]) : 0;
        if (len_ < 2 || len_ > n - j.at) { no_(&j, "it is not whole"); break; }
        const uint8_t *s = p + j.at + 2;
        j.at += len_;
        len_ -= 2;
        if (mark == 0xc4) tables(&j, s, len_);
        else if (mark == 0xdb) quantities(&j, s, len_);
        else if (mark == 0xc0 || mark == 0xc1 || mark == 0xc2) { j.progressive = mark == 0xc2; framed(&j, s, len_); }
        else if (mark >= 0xc3 && mark <= 0xcf) no_(&j, "a kind that is not read");
        else if (mark == 0xdd) { if (len_ != 2) no_(&j, "it is not whole"); else j.every = (size_t)(s[0] << 8 | s[1]); }
        else if (mark == 0xe0) j.jfif = j.jfif || (len_ >= 14 && !memcmp(s, "JFIF", 5));
        else if (mark == 0xee) { if (len_ >= 12 && !memcmp(s, "Adobe", 5)) { j.adobe = true; j.transform = s[11]; } }
        else if (mark == 0xda) scan(&j, s, len_);
    }
    for (size_t i = 0; i < j.parts && !j.why; i++) if (!j.part[i].seen) no_(&j, "it is not whole");
    if (!j.why && !j.parts) no_(&j, "it is not whole");
    bool plain_ = !(j.parts == 3 && j.jfif) && (j.adobe ? !j.transform : j.parts == 4 || (j.part[0].id == 'R' && j.part[1].id == 'G' && j.part[2].id == 'B'));
    if (!j.why && j.parts == 3 && plain_) { *why = "a broken JPEG: \"Unimplemented colorspace mapping from RGB to RGBA\""; mem_close(&own); return false; }
    if (j.why) { *why = ask_say(m, "a broken JPEG: %s", j.why); mem_close(&own); return false; }
    Bytes of[4] = {{0}};
    for (size_t i = 0; i < j.parts; i++) of[i] = whole_(&own, &j, &j.part[i]);
    LIST(Rgba, Pixels);
    Pixels px = {0};
    SIZED(m, px, j.w * j.h);
    for (size_t y = 0; y < j.h; y++) for (size_t x = 0; x < j.w; x++) {
        int v[4] = {0};
        for (size_t i = 0; i < j.parts; i++) v[i] = AT(of[i], y * (j.hmax == j.part[i].h && j.vmax == j.part[i].v ? j.part[i].wide * 8 : j.w) + x);
        Rgba c = {{(uint8_t)v[0], (uint8_t)v[0], (uint8_t)v[0], 255}};
        if (j.parts > 1 && !plain_) {
            int cb = v[1] - 128, cr = v[2] - 128;
            c.c[0] = byte(v[0] + cr + ((26345 * cr + 32768) >> 16));
            c.c[1] = byte(v[0] - ((23401 * cr + 11277 * cb + 16383) >> 15));
            c.c[2] = byte(v[0] + cb + ((25297 * cb + 16384) >> 15));
        }
        if (j.parts == 4) for (int i = 0; i < 3; i++) c.c[i] = times(plain_ ? (unsigned)v[i] : 255u - c.c[i], (unsigned)v[3]);
        px.p[y * j.w + x] = c;
    }
    *out = (Picture){.wide = j.w, .high = j.h, .px = px.p};
    mem_close(&own);
    return true;
}
