#include "file/flate.h"
#include <wmmintrin.h>

// ---- sums

void crc_open(Crc *c) {
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t x = i;
        for (int k = 0; k < 8; k++) x = x >> 1 ^ (x & 1 ? 0xEDB88320u : 0);
        c->t[0][i] = x;
    }
    for (int s = 1; s < 16; s++) for (int i = 0; i < 256; i++) c->t[s][i] = c->t[s - 1][i] >> 8 ^ c->t[0][c->t[s - 1][i] & 255];
}
/// The same by the processor's multiplying without carries, where it has that: 64 bytes at once are folded into the next 64. Gives
/// back 16 bytes whose sum, begun with 0, is that of the `n` (64 or more, whole sixteens).
__attribute__((target("pclmul"))) static __m128i folded(uint32_t x, const uint8_t *p, size_t n) {
#define FOLD(a, k, next) _mm_xor_si128(_mm_xor_si128(_mm_clmulepi64_si128(a, k, 0), _mm_clmulepi64_si128(a, k, 0x11)), next)
#define SIXTEEN(i) _mm_loadu_si128((const __m128i *)(const void *)(p + 16 * (i)))
    const __m128i by_64 = _mm_set_epi64x(0x1c6e41596, 0x154442bd4), by_16 = _mm_set_epi64x(0x0ccaa009e, 0x1751997d0);
    __m128i a[4];
    for (int i = 0; i < 4; i++) a[i] = SIXTEEN(i);
    a[0] = _mm_xor_si128(a[0], _mm_cvtsi32_si128((int32_t)x));
    for (p += 64, n -= 64; n >= 64; p += 64, n -= 64) for (int i = 0; i < 4; i++) a[i] = FOLD(a[i], by_64, SIXTEEN(i));
    for (int i = 1; i < 4; i++) a[0] = FOLD(a[0], by_16, a[i]);
    for (; n; p += 16, n -= 16) a[0] = FOLD(a[0], by_16, SIXTEEN(0));
    return a[0];
#undef SIXTEEN
#undef FOLD
}

static uint32_t by_table(const Crc *c, uint32_t x, const uint8_t *p, size_t n) {
    for (; n >= 16; p += 16, n -= 16) {
        uint32_t w[4];
        memcpy(w, p, 16);
        w[0] ^= x;
        x = 0;
        for (int k = 0; k < 4; k++) x ^= c->t[15 - 4 * k][w[k] & 255] ^ c->t[14 - 4 * k][w[k] >> 8 & 255] ^ c->t[13 - 4 * k][w[k] >> 16 & 255] ^ c->t[12 - 4 * k][w[k] >> 24];
    }
    for (; n; n--) x = x >> 8 ^ c->t[0][(x ^ *p++) & 255];
    return x;
}
uint32_t file_crc(const Crc *c, uint32_t sum, const uint8_t *p, size_t n) {
    uint32_t x = ~sum;
    if (n >= 64 && __builtin_cpu_supports("pclmul")) {
        size_t many = n & ~(size_t)15;
        uint8_t left[16];
        _mm_storeu_si128((__m128i *)(void *)left, folded(x, p, many));
        x = by_table(c, 0, left, 16);
        p += many;
        n -= many;
    }
    return ~by_table(c, x, p, n);
}

uint32_t file_adler(uint32_t sum, const uint8_t *p, size_t n) {
    typedef uint8_t B16 __attribute__((vector_size(16)));
    typedef uint16_t H8 __attribute__((vector_size(16)));
    typedef uint32_t W4 __attribute__((vector_size(16)));
    uint32_t a = sum & 0xFFFF, b = sum >> 16;
    while (n) {
        size_t some = n < 5552 ? n : 5552, sixteen = some / 16;
        n -= some;
        // The bytes, and the same each times how many of its sixteen are left from it on.
        W4 plain = {0}, steps = {0}, times = {0};
        for (size_t left = sixteen; left; ) {
            size_t now = left < 32 ? left : 32;   // so many fit sixteen bits: 32 * 2 * 255 * 16
            left -= now;
            H8 ones = {0}, low = {0}, high = {0};
            for (; now; now--, p += 16) {
                B16 v;
                memcpy(&v, p, 16);
                steps += plain;
                H8 even = (H8)v & 0xFF, odd = (H8)v >> 8, both = even + odd;
                // `plain` is a round old here: what this round has brought so far is added to `steps` with it.
                steps += ((W4)ones & 0xFFFF) + ((W4)ones >> 16);
                ones += both;
                low += even;
                high += odd;
            }
            plain += ((W4)ones & 0xFFFF) + ((W4)ones >> 16);
            const H8 e = {16, 14, 12, 10, 8, 6, 4, 2}, o = {15, 13, 11, 9, 7, 5, 3, 1};
            for (int i = 0; i < 8; i++) times[i & 3] += (uint32_t)low[i] * e[i] + (uint32_t)high[i] * o[i];
        }
        uint32_t s = plain[0] + plain[1] + plain[2] + plain[3];
        uint64_t t = (uint64_t)steps[0] + steps[1] + steps[2] + steps[3];
        b = (uint32_t)((b + (uint64_t)a * 16 * sixteen + 16 * t + times[0] + times[1] + times[2] + times[3]) % 65521);
        a = (a + s) % 65521;
        for (size_t i = sixteen * 16; i < some; i++) { a += *p++; b += a; }
        a %= 65521;
        b %= 65521;
    }
    return b << 16 | a;
}

// ---- unpacking

// A place of a table: how many bits the code takes, how many more belong to it (from bit 8), what it is, and its value (from 16).
// Two bytes that fit in one place together are TWO: the bits of both, and from bit 8 those of the first alone.
enum { LITERAL = 1 << 15, END = 1 << 14, TABLE = 1 << 13, TWO = 1 << 12, LIT_BITS = 12, DIST_BITS = 9, LONGEST = 15 };
typedef struct {
    uint32_t lit[(1 << LIT_BITS) + 288 * (1 << (LONGEST - LIT_BITS))];
    uint32_t dist[(1 << DIST_BITS) + 32 * (1 << (LONGEST - DIST_BITS))];
    bool fixed;
} Tables;

static const uint16_t LEN_BASE[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint8_t LEN_MORE[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t DIST_BASE[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const uint8_t DIST_MORE[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

static uint32_t lit_entry(size_t s) {
    if (s < 256) return LITERAL | (uint32_t)s << 16;
    // 286 and 287 are in the fixed code alone and mean nothing: the Rust's reader takes them for the end, and so does this.
    if (s == 256 || s > 285) return END;
    return (uint32_t)LEN_BASE[s - 257] << 16 | (uint32_t)LEN_MORE[s - 257] << 8;
}
static uint32_t dist_entry(size_t s) { return s < 30 ? LITERAL | (uint32_t)DIST_BASE[s] << 16 | (uint32_t)DIST_MORE[s] << 8 : 0; }
static uint32_t plain_entry(size_t s) { return LITERAL | (uint32_t)s << 16; }

/// The table of a code by the lengths of its `n` words; false unless they fill the code whole. `room`: places in `t`.
static bool table(uint32_t *t, size_t room, unsigned bits, const uint8_t *length, size_t n, uint32_t (*entry)(size_t)) {
    uint32_t many[LONGEST + 1] = {0}, code[LONGEST + 2] = {0}, used = 0;
    for (size_t i = 0; i < n; i++) many[length[i]]++;
    for (unsigned l = 1; l <= LONGEST; l++) {
        used = (used << 1) + many[l];
        code[l + 1] = (code[l] + many[l]) << 1;
    }
    if (used != 1u << LONGEST) return false;
    size_t whole = (size_t)1 << bits, end = whole;
    memset(t, 0, whole * sizeof *t);
    for (size_t s = 0; s < n; s++) {
        unsigned l = length[s];
        if (!l) continue;
        uint32_t c = code[l]++, back = 0;
        for (unsigned i = 0; i < l; i++) back |= (c >> i & 1) << (l - 1 - i);
        uint32_t e = entry(s);
        if (e) e |= l;
        if (l <= bits) { for (size_t i = back; i < whole; i += (size_t)1 << l) t[i] = e; continue; }
        uint32_t *first = &t[back & (whole - 1)];
        size_t sub = (size_t)1 << (LONGEST - bits);
        if (!*first) {
            if (end + sub > room) give_up("a table of codes too long");
            memset(t + end, 0, sub * sizeof *t);
            *first = TABLE | (uint32_t)end << 16;
            end += sub;
        }
        for (size_t i = back >> bits; i < sub; i += (size_t)1 << (l - bits)) t[(*first >> 16) + i] = e;
    }
    return true;
}

static void in_twos(uint32_t *t) {
    // From the last place down: what comes after the first word is at a lower place, not yet made two.
    for (size_t i = ((size_t)1 << LIT_BITS); i-- > 0; ) {
        uint32_t a = t[i], l = a & 15;
        if (!(a & LITERAL)) continue;
        uint32_t b = t[i >> l];
        if (!(b & LITERAL) || b & TWO || l + (b & 15) > LIT_BITS) continue;
        t[i] = LITERAL | TWO | (l + (b & 15)) | l << 8 | (a & 0xFF0000) | (b & 0xFF0000) << 8;
    }
}

typedef struct { const uint8_t *p, *end; uint64_t bits; unsigned held; } In;
/// At least 56 bits, or all that are left.
static void fill(In *in) {
    if (in->end - in->p >= 8) {
        uint64_t x;
        memcpy(&x, in->p, 8);
        in->bits |= x << in->held;
        in->p += (63 - in->held) >> 3;
        in->held |= 56;
        return;
    }
    while (in->held < 56 && in->p < in->end) { in->bits |= (uint64_t)*in->p++ << in->held; in->held += 8; }
}
static uint32_t look(const In *in, unsigned n) { return (uint32_t)(in->bits & ((1ull << n) - 1)); }
static void drop(In *in, unsigned n) { in->bits >>= n; in->held -= n; }
static bool take(In *in, unsigned n, uint32_t *out) {
    if (in->held < n) { fill(in); if (in->held < n) return false; }
    *out = look(in, n);
    drop(in, n);
    return true;
}

static const char SHORT[] = "its packed pixels are cut short", BROKEN[] = "its packed pixels are broken: %s";

static bool codes(In *in, Tables *t, Wrong *w) {
    static const uint8_t ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    uint8_t length[320] = {0}, first[19] = {0};
    uint32_t lits, dists, many, x;
    if (!take(in, 5, &lits) || !take(in, 5, &dists) || !take(in, 4, &many)) return file_wrong(w, SHORT);
    lits += 257;
    dists += 1;
    if (lits > 286 || dists > 30) return file_wrong(w, BROKEN, "more codes than there are");
    for (uint32_t i = 0; i < many + 4; i++) { if (!take(in, 3, &x)) return file_wrong(w, SHORT); first[ORDER[i]] = (uint8_t)x; }
    uint32_t small[128];
    if (!table(small, 128, 7, first, 19, plain_entry)) return file_wrong(w, BROKEN, "no code for its codes");
    for (uint32_t i = 0; i < lits + dists; ) {
        fill(in);
        uint32_t e = small[look(in, 7)], l = e & 15, s = e >> 16;
        if (l > in->held) return file_wrong(w, SHORT);
        drop(in, l);
        if (s < 16) { length[i++] = (uint8_t)s; continue; }
        if (s == 16 && !i) return file_wrong(w, BROKEN, "a code repeated before the first");
        uint8_t again = s == 16 ? length[i - 1] : 0;
        if (!take(in, s == 16 ? 2 : s == 17 ? 3 : 7, &x)) return file_wrong(w, SHORT);
        x += s == 18 ? 11 : 3;
        if (x > lits + dists - i) return file_wrong(w, BROKEN, "a code repeated past the last");
        memset(length + i, again, x);
        i += x;
    }
    if (!length[256]) return file_wrong(w, BROKEN, "a code with no end");
    if (!table(t->lit, sizeof t->lit / 4, LIT_BITS, length, lits, lit_entry)) return file_wrong(w, BROKEN, "a code that is not whole");
    in_twos(t->lit);
    // Distances alone may be one word, or none.
    const uint8_t *d = length + lits;
    size_t words = 0, one = 0;
    for (size_t i = 0; i < dists; i++) if (d[i]) { words++; one = i; }
    if (!words) memset(t->dist, 0, sizeof(uint32_t) << DIST_BITS);
    else if (words == 1 && d[one] == 1) for (size_t i = 0; i < 1 << DIST_BITS; i++) t->dist[i] = i & 1 ? 0 : dist_entry(one) | 1;
    else if (!table(t->dist, sizeof t->dist / 4, DIST_BITS, d, dists, dist_entry)) return file_wrong(w, BROKEN, "distances that are not whole");
    t->fixed = false;
    return true;
}

static void fixed(Tables *t) {
    if (t->fixed) return;
    uint8_t length[288], five[32];
    for (int i = 0; i < 288; i++) length[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    memset(five, 5, sizeof five);
    if (!table(t->lit, sizeof t->lit / 4, LIT_BITS, length, 288, lit_entry) || !table(t->dist, sizeof t->dist / 4, DIST_BITS, five, 32, dist_entry)) give_up("the fixed code");
    in_twos(t->lit);
    t->fixed = true;
}

/// `n` bytes from `dist` before. Writes up to 16 past them, which the caller has room for.
static inline void again(uint8_t *to, size_t dist, size_t n) {
    uint8_t b[16];
    uint8_t *end = to + n;
    if (dist == 1) { memset(b, to[-1], 16); for (; to < end; to += 16) memcpy(to, b, 16); return; }
    // Each turn doubles how far back the same bytes are, so a short stretch is soon copied by sixteens.
    for (; dist < 16 && to < end; to += dist, dist *= 2) { memcpy(b, to - dist, 16); memcpy(to, b, 16); }
    for (; to < end; to += 16) { memcpy(b, to - dist, 16); memcpy(to, b, 16); }
}

enum { FAST_IN = 16, FAST_OUT = 258 + SPARE };
/// One block's words, until its end or until `to` is full.
static bool block(In *of, const Tables *t, const uint8_t *start, uint8_t **to, const uint8_t *full, Wrong *w) {
    In in = *of;
    uint8_t *o = *to;
    bool good = true;
    for (;;) {
        bool fast = in.end - in.p >= FAST_IN && full - o >= FAST_OUT;
        if (o == full) break;
        fill(&in);
        uint32_t e = t->lit[look(&in, LIT_BITS)];
        if (fast && (e & LITERAL)) {
            // Four of these take 48 bits of the 56 there are; the second byte is written whether it is there or not.
            int k = 4;
            do {
                drop(&in, e & 15);
                o[0] = (uint8_t)(e >> 16);
                o[1] = (uint8_t)(e >> 24);
                o += 1 + (e >> 12 & 1);
                e = t->lit[look(&in, LIT_BITS)];
            } while (--k && e & LITERAL);
            if (!k) continue;
            fill(&in);
        }
        if (e & TWO) e = (e & 0xFF0000) | LITERAL | (e >> 8 & 15);
        if (e & TABLE) e = t->lit[(e >> 16) + (look(&in, LONGEST) >> LIT_BITS)];
        if ((e & 15) > in.held) { good = file_wrong(w, SHORT); break; }
        if (!e) { good = file_wrong(w, in.held < LONGEST ? SHORT : BROKEN, "a word that is none"); break; }
        drop(&in, e & 15);
        if (e & LITERAL) { *o++ = (uint8_t)(e >> 16); continue; }
        if (e & END) break;
        // 15 bits are gone of 56; 5, 15 and 13 more are wanted.
        unsigned more = e >> 8 & 15;
        size_t len = (e >> 16) + look(&in, more);
        if (more > in.held) { good = file_wrong(w, SHORT); break; }
        drop(&in, more);
        uint32_t d = t->dist[look(&in, DIST_BITS)];
        if (d & TABLE) d = t->dist[(d >> 16) + (look(&in, LONGEST) >> DIST_BITS)];
        if (!d) { good = file_wrong(w, in.held < LONGEST ? SHORT : BROKEN, "a distance that is none"); break; }
        unsigned far = d >> 8 & 15;
        if ((d & 15) + far > in.held) { good = file_wrong(w, SHORT); break; }
        drop(&in, d & 15);
        size_t dist = (d >> 16) + look(&in, far);
        drop(&in, far);
        if (dist > (size_t)(o - start)) { good = file_wrong(w, BROKEN, "it goes back to before its start"); break; }
        if (len > (size_t)(full - o)) len = (size_t)(full - o);
        again(o, dist, len);
        o += len;
    }
    *of = in;
    *to = o;
    return good;
}

bool file_unpack(const uint8_t *p, size_t n, uint8_t *to, size_t len, Wrong *w) {
    In in = {.p = p, .end = p + n};
    Tables t;
    t.fixed = false;
    uint8_t *o = to;
    const uint8_t *full = to + len;
    if (n < 2) return file_wrong(w, SHORT);
    if ((p[0] & 15) != 8 || p[0] >> 4 > 7 || p[1] & 32 || (p[0] << 8 | p[1]) % 31) return file_wrong(w, BROKEN, "no zlib stream");
    in.p += 2;
    for (bool last = false; !last && o < full; ) {
        uint32_t x;
        if (!take(&in, 3, &x)) return file_wrong(w, SHORT);
        last = x & 1;
        switch (x >> 1) {
            case 0: {
                drop(&in, in.held & 7);
                uint32_t size, not;
                if (!take(&in, 16, &size) || !take(&in, 16, &not)) return file_wrong(w, SHORT);
                if ((size ^ not) != 0xFFFF) return file_wrong(w, BROKEN, "a plain stretch of no length");
                // What was taken ahead is given back.
                in.p -= in.held / 8;
                in.bits = 0;
                in.held = 0;
                size_t now = size < (size_t)(full - o) ? size : (size_t)(full - o);
                if ((size_t)(in.end - in.p) < now) return file_wrong(w, SHORT);
                memcpy(o, in.p, now);
                o += now;
                in.p += now;
                break;
            }
            case 1: fixed(&t); if (!block(&in, &t, to, &o, full, w)) return false; break;
            case 2: if (!codes(&in, &t, w) || !block(&in, &t, to, &o, full, w)) return false; break;
            default: return file_wrong(w, BROKEN, "a block of no kind");
        }
    }
    return o == full || file_wrong(w, "it does not have enough pixels for its size");
}

// ---- packing

/// How long each word of the one code is: the table `HUFFMAN_LENGTHS` of the crate fdeflate 0.3.7 (MIT or Apache-2.0).
static const uint8_t WORD[286] = {
    2, 3, 4, 5, 5, 6, 6, 7, 7, 7, 8, 8, 8, 8, 8, 9, 9, 9, 9, 9, 9, 9, 10, 10, 10, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
    11, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 11, 11, 11, 11, 11, 11, 11, 11,
    11, 11, 10, 11, 10, 10, 10, 10, 10, 10, 10, 10, 10, 9, 9, 9, 9, 9, 8, 9, 8, 8, 8, 8, 8, 7, 7, 7, 6, 6, 6, 5, 4, 3, 12, 12, 12, 9, 9, 11, 10, 11,
    11, 10, 11, 11, 11, 11, 11, 11, 12, 11, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 9};

// While a row is packed the end of the list is held in `at`, with room for all the row can take.
typedef struct { uint8_t *at; uint64_t bits; unsigned held; const uint16_t *code; } Put;
static Put begin(Pack *k, size_t most) {
    uint8_t *at = bytes_more(k->m, k->out, most);
    return (Put){at, k->bits, k->held, k->code};
}
static void end(Pack *k, const Put *p) { k->bits = p->bits; k->held = p->held; k->out->n = (size_t)(p->at - k->out->p); }

static inline void put_bits(Put *k, uint64_t bits, unsigned n) {
    k->bits |= bits << k->held;
    k->held += n;
    if (k->held < 64) return;
    memcpy(k->at, &k->bits, 8);
    k->at += 8;
    k->held -= 64;
    k->bits = n > k->held ? bits >> (n - k->held) : 0;
}
static inline void put_word(Put *k, size_t s) { put_bits(k, k->code[s], WORD[s]); }

static inline void put_run(Put *k, uint64_t run) {
    put_word(k, 0);
    run--;
    for (; run >= 258; run -= 258) put_bits(k, k->code[285], WORD[285] + 1u);
    if (run <= 4) { put_bits(k, 0, (unsigned)run * WORD[0]); return; }
    size_t s = 27;
    while (LEN_BASE[s] > run) s--;
    put_word(k, 257 + s);
    put_bits(k, run - LEN_BASE[s], LEN_MORE[s] + 1u);   // and one bit for a distance of 1
}

void pack_open(Pack *k, Mem *m, Bytes *out) {
    *k = (Pack){.m = m, .out = out, .sum = 1};
    uint32_t next = 0;
    for (unsigned l = 1; l <= LONGEST; l++, next <<= 1) for (size_t s = 0; s < 286; s++) if (WORD[s] == l) {
        uint32_t back = 0;
        for (unsigned i = 0; i < l; i++) back |= (next >> i & 1) << (l - 1 - i);
        k->code[s] = (uint16_t)back;
        next++;
    }
    static const uint8_t HEAD[54] = {120, 1, 237, 192, 3, 160, 36, 89, 150, 198, 241, 255, 119, 238, 141, 200, 204, 167, 114, 75, 99, 174, 109, 219, 182, 109, 219, 182, 109, 219, 182, 109,
        105, 140, 158, 150, 74, 175, 158, 50, 51, 34, 238, 249, 118, 183, 106, 122, 166, 135, 59, 107, 213, 15};
    bytes_put(m, out, HEAD, 53);
    k->bits = HEAD[53];
    k->held = 5;
}

void pack_row(Pack *k, const uint8_t *p, size_t n) {
    k->sum = file_adler(k->sum, p, n);
    // 12 bits a word at most, and what was held before.
    Put put = begin(k, n + n / 2 + 32);
    uint64_t run = 0;
    for (; n >= 8; p += 8, n -= 8) {
        uint64_t x;
        memcpy(&x, p, 8);
        if (!x) { run += 8; continue; }
        size_t from = 0, to = 8 - (size_t)__builtin_clzll(x) / 8;
        if (run) {
            from = (size_t)__builtin_ctzll(x) / 8;
            put_run(&put, run + from);
        }
        if (!from && to == 8) {
            for (int half = 0; half < 8; half += 4) {
                unsigned a = WORD[p[half]], b = a + WORD[p[half + 1]], c = b + WORD[p[half + 2]], d = c + WORD[p[half + 3]];
                put_bits(&put, (uint64_t)k->code[p[half]] | (uint64_t)k->code[p[half + 1]] << a | (uint64_t)k->code[p[half + 2]] << b | (uint64_t)k->code[p[half + 3]] << c, d);
            }
            run = 0;
            continue;
        }
        for (size_t i = from; i < to; i++) put_word(&put, p[i]);
        run = 8 - to;
    }
    if (run) put_run(&put, run);
    for (; n; n--) put_word(&put, *p++);
    end(k, &put);
}

void pack_close(Pack *k) {
    Put put = begin(k, 16);
    put_word(&put, 256);
    end(k, &put);
    for (; k->held; k->held = k->held > 8 ? k->held - 8 : 0, k->bits >>= 8) PUSH(k->m, *k->out, (uint8_t)k->bits);
    for (int i = 3; i >= 0; i--) PUSH(k->m, *k->out, (uint8_t)(k->sum >> 8 * i));
}
