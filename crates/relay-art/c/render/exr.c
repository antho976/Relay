#include "render/exr.h"
#include <math.h>
#include "other/miniz_ask.h"

/// Kept at up to this many across: a larger one is averaged down as it is read.
#define WIDEST 4096
enum { WHOLE_, HALF_, FLOAT_ };
typedef struct { const char *name; uint8_t kind; } Channel;
LIST(Channel, Channels);
LIST(uint16_t, Shorts);
static size_t bytes_of(uint8_t kind) { return kind == HALF_ ? 2 : 4; }

// ------------------------------------------------------------------ writing
static uint16_t to_half(float x) {
    // Light: never less than none, and no more than a half holds.
    if (!(x > 0.f)) return 0;
    x = leastf(x, 65504.f);
    uint32_t b;
    memcpy(&b, &x, 4);
    if ((int32_t)(b >> 23) - 112 >= 1) { uint32_t h = (b + 0x1000u - (112u << 23)) >> 13; return (uint16_t)(h < 0x7bff ? h : 0x7bff); }
    return (uint16_t)roundf(x * 16777216.f);
}
enum { LINES = 16 };
LIST(Bytes, Blocks);
typedef struct { Mem *m; size_t wide; const V3s *px; Blocks *out; } Writes;
typedef struct { Mem *m; Bytes *to; } More;
static mz_bool more(const void *p, int n, void *of) { const More *w = of; bytes_put(w->m, w->to, p, (size_t)n); return MZ_TRUE; }
static void blocks(void *of, size_t from, size_t to) {
    const Writes *w = of;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        size_t row = w->wide * LINES, n = w->px->n - i * row, half, cap = 0;
        if (n > row) n = row;
        const V3 *px = SPAN(*w->px, i * row, n);
        Bytes raw = {0}, apart = {0}, *small = &AT(*w->out, i);
        SIZED(&own, raw, n * 6); SIZED(&own, apart, n * 6);
        uint8_t *q = raw.p;
        for (size_t y = 0; y < n; y += w->wide) for (int c = 2; c >= 0; c--) for (size_t x = y; x < y + w->wide && x < n; x++, q += 2) { uint16_t h = to_half(px[x].c[c]); q[0] = (uint8_t)h; q[1] = (uint8_t)(h >> 8); }
        // Low and high bytes apart, and each as how much more it is than the last: that is what packs.
        half = raw.n / 2;
        for (size_t k = 0; k < half; k++) { apart.p[k] = raw.p[k * 2]; apart.p[half + k] = raw.p[k * 2 + 1]; }
        for (size_t k = apart.n; k-- > 1;) apart.p[k] = (uint8_t)(apart.p[k] - apart.p[k - 1] + 128);
        More to_ = {w->m, small};
        tdefl_compressor *z = mem_grow(&own, NULL, &cap, 1, sizeof *z);
        // miniz's level 4: 16 tries.
        if (tdefl_init(z, more, &to_, TDEFL_WRITE_ZLIB_HEADER | 16) != TDEFL_STATUS_OKAY || tdefl_compress_buffer(z, apart.p, apart.n, TDEFL_FINISH) != TDEFL_STATUS_DONE) give_up("miniz does not pack");
        // How hard it was packed the second byte says; the Rust's packer says "as usual" there where C's says "fast".
        if (small->n > 1) small->p[1] = 0x9c;
        if (small->n >= raw.n) { small->n = 0; bytes_put(w->m, small, raw.p, raw.n); }
        mem_close(&own);
    }
}
static void say(Mem *m, Bytes *b, const char *name, const char *kind, const void *v, size_t n) {
    bytes_put(m, b, name, strlen(name) + 1); bytes_put(m, b, kind, strlen(kind) + 1);
    bytes_u32(m, b, (uint32_t)n); bytes_put(m, b, v, n);
}
void exr_write(Mem *m, size_t wide, size_t high, const V3s *px, unsigned threads, Bytes *out) {
    static const uint8_t start[8] = {0x76, 0x2f, 0x31, 0x01, 2}, zip = 3, none[8] = {0};
    if (!wide || px->n != wide * high || wide > INT32_MAX || high > INT32_MAX) give_up("a picture of another size than it says");
    Blocks parts = {0};
    SIZED(m, parts, (high + LINES - 1) / LINES);
    share(parts.n, 1, threads, blocks, &(Writes){m, wide, px, &parts});
    uint8_t channels[55] = {0};
    for (int c = 0; c < 3; c++) { uint8_t *q = channels + c * 18; q[0] = (uint8_t)"BGR"[c]; q[2] = 1; q[10] = 1; q[14] = 1; }
    int32_t window[4] = {0, 0, (int32_t)wide - 1, (int32_t)high - 1};
    float one = 1.f;
    bytes_put(m, out, start, 8);
    say(m, out, "channels", "chlist", channels, sizeof channels);
    say(m, out, "compression", "compression", &zip, 1);
    say(m, out, "dataWindow", "box2i", window, 16);
    say(m, out, "displayWindow", "box2i", window, 16);
    say(m, out, "lineOrder", "lineOrder", none, 1);
    say(m, out, "pixelAspectRatio", "float", &one, 4);
    say(m, out, "screenWindowCenter", "v2f", none, 8);
    say(m, out, "screenWindowWidth", "float", &one, 4);
    bytes_put(m, out, none, 1);
    uint64_t at = out->n + parts.n * 8;
    for (size_t i = 0; i < parts.n; i++) { bytes_put(m, out, &at, 8); at += 8 + AT(parts, i).n; }
    for (size_t i = 0; i < parts.n; i++) { Bytes b = AT(parts, i); bytes_u32(m, out, (uint32_t)(i * LINES)); bytes_u32(m, out, (uint32_t)b.n); bytes_put(m, out, b.p, b.n); }
}

// ------------------------------------------------------------------ reading
/// Bytes, read from the front.
typedef struct { const uint8_t *p; size_t n; } Rest;
static const uint8_t *some(Rest *r, size_t n) { if (n > r->n) return NULL; const uint8_t *p = r->p; r->p += n; r->n -= n; return p; }
static bool four(Rest *r, uint32_t *out) { const uint8_t *p = some(r, 4); if (p) memcpy(out, p, 4); return p; }
static bool two(Rest *r, uint16_t *out) { const uint8_t *p = some(r, 2); if (p) memcpy(out, p, 2); return p; }
/// Whether it is text as the Rust has it: whole UTF-8.
static bool utf8(const uint8_t *p, size_t n) {
    for (size_t i = 0; i < n;) {
        uint8_t a = p[i];
        size_t k = a < 0x80 ? 1 : a >= 0xc2 && a < 0xe0 ? 2 : (a & 0xf0) == 0xe0 ? 3 : a >= 0xf0 && a < 0xf5 ? 4 : 0;
        if (!k || k > n - i) return false;
        for (size_t j = 1; j < k; j++) if ((p[i + j] & 0xc0) != 0x80) return false;
        if (k > 2) { uint8_t b = p[i + 1]; if ((a == 0xe0 && b < 0xa0) || (a == 0xed && b > 0x9f) || (a == 0xf0 && b < 0x90) || (a == 0xf4 && b > 0x8f)) return false; }
        i += k;
    }
    return true;
}
/// A name and the nothing that ends it.
static const char *text(Rest *r) {
    const uint8_t *end = r->n ? memchr(r->p, 0, r->n) : NULL;
    if (!end) return NULL;
    size_t n = (size_t)(end - r->p);
    const uint8_t *t = some(r, n + 1);
    return t && utf8(t, n) ? (const char *)t : NULL;
}

/// How a picture is cut up, and into what. `rgb`: which of the channels are red, green and blue; `cut`: across and down, of a tile; of a
/// picture in lines all across.
typedef struct { Channels channels; size_t rgb[3]; uint8_t pack; size_t wide, high; int64_t top; size_t cut[2]; bool tiled; const uint8_t *table; size_t many; } Plan;

static size_t find(const Channels *c, const char *name) {
    for (size_t i = 0; i < c->n; i++) if (!strcmp(c->p[i].name, name)) return i;
    for (size_t i = 0; i < c->n; i++) { const char *dot = strrchr(c->p[i].name, '.'); if (dot && !strcmp(dot + 1, name)) return i; }
    return SIZE_MAX;
}
typedef enum { SHORT_, OTHER, FINE } Head;
/// SHORT_ where it is cut short; OTHER, and why, for what is not read.
static Head head(Mem *m, Rest *r, Plan *o, Wrong *w) {
    uint32_t x, flags, box[4] = {0}, tile[2] = {0};
    #define NEED(ok) do { if (!(ok)) return SHORT_; } while (0)
    #define NOT(...) do { file_wrong(w, __VA_ARGS__); return OTHER; } while (0)
    NEED(four(r, &x) && four(r, &flags));
    if (flags & 0x1800) NOT("an .exr of several parts, or a deep one: save it as one flat picture");
    o->tiled = flags & 0x200;
    bool packed = false, window = false, tiles = false, thin = false;
    for (;;) {
        const char *name = text(r);
        NEED(name);
        if (!*name) break;
        NEED(text(r) && four(r, &x));
        Rest v = {some(r, x), x};
        NEED(v.p);
        if (!strcmp(name, "channels")) for (;;) {
            const char *c = text(&v);
            uint32_t k, a, b;
            if (!c || !*c) break;
            NEED(four(&v, &k) && k <= 2 && four(&v, &x) && four(&v, &a) && four(&v, &b));
            thin |= a != 1 || b != 1;
            PUSH(m, o->channels, (Channel){c, (uint8_t)k});
        } else if (!strcmp(name, "compression")) { const uint8_t *p = some(&v, 1); NEED(p); o->pack = *p; packed = true; }
        else if (!strcmp(name, "dataWindow")) { for (int k = 0; k < 4; k++) NEED(four(&v, &box[k])); window = true; }
        else if (!strcmp(name, "tiles")) { NEED(four(&v, &tile[0]) && four(&v, &tile[1])); tiles = true; }
    }
    NEED(packed && window);
    if (thin) NOT("an .exr with colours at fewer places than its light (YC): save it as RGB");
    static const char *const kinds[4] = {"B44", "B44A", "DWAA", "DWAB"};
    if (o->pack > 5) NOT("an .exr packed as %s, which is not read: save it as ZIP or PIZ", o->pack < 10 ? kinds[o->pack - 6] : "something newer");
    size_t lines = o->pack < 3 ? 1 : o->pack == 4 ? 32 : 16;
    int64_t wide = (int64_t)(int32_t)box[2] - (int32_t)box[0] + 1, high = (int64_t)(int32_t)box[3] - (int32_t)box[1] + 1, all;
    if (wide < 1 || high < 1) NOT("an .exr of %lld by %lld", (long long)wide, (long long)high);
    NEED(!__builtin_mul_overflow(wide, high, &all));
    if (all > 1 << 28) NOT("an .exr of %lld by %lld", (long long)wide, (long long)high);
    // By their own names, or as the first layer that has them; a grey one is all three.
    const Channels *c = &o->channels;
    size_t at[3] = {find(c, "R"), find(c, "G"), find(c, "B")}, grey = find(c, "Y");
    if (at[0] == SIZE_MAX || at[1] == SIZE_MAX || at[2] == SIZE_MAX) {
        if (grey == SIZE_MAX) {
            char list[160] = "";
            for (size_t i = 0, n = 0; i < c->n && n + 1 < sizeof list; i++) { size_t k = strlen(c->p[i].name); if (n + k + 3 > sizeof list) break; if (i) { memcpy(list + n, ", ", 2); n += 2; } memcpy(list + n, c->p[i].name, k + 1); n += k; }
            NOT("an .exr with no R, G and B, only %s", list);
        }
        at[0] = at[1] = at[2] = grey;
    }
    memcpy(o->rgb, at, sizeof at);
    o->wide = (size_t)wide; o->high = (size_t)high; o->top = (int32_t)box[1];
    o->cut[0] = o->wide; o->cut[1] = lines;
    if (o->tiled) { NEED(tiles && tile[0] && tile[1]); o->cut[0] = tile[0]; o->cut[1] = tile[1]; }
    // A piece is unpacked whole, and half a megabyte packed may be gigabytes of one colour.
    size_t w_ = o->cut[0] < o->wide ? o->cut[0] : o->wide, h_ = o->cut[1] < o->high ? o->cut[1] : o->high, row = 0;
    for (size_t i = 0; i < c->n; i++) row += bytes_of(c->p[i].kind) * w_;
    if (w_ * h_ > 1 << 24 || row > ((size_t)1 << 28) / h_) NOT("an .exr in pieces of %zu by %zu with %zu channels, more than is read at once: save it in lines, or in smaller tiles", w_, h_, c->n);
    // Of a tiled one with smaller copies of itself the whole one comes first.
    o->many = ((o->wide - 1) / o->cut[0] + 1) * ((o->high - 1) / o->cut[1] + 1);
    o->table = some(r, o->many * 8);
    NEED(o->table);
    return FINE;
}

static float half(uint16_t h) {
    uint32_t sign = (h & 0x8000u) << 16, e = h >> 10 & 31, k = h & 0x3ffu, b;
    float x;
    if (!e) { x = (float)k * (1.f / 16777216.f); memcpy(&b, &x, 4); b |= sign; } else b = sign | (e == 31 ? 0x7f800000u : (e + 112) << 23) | k << 13;
    memcpy(&x, &b, 4);
    return x;
}
/// Room for the bytes of a block is only made for as many as what is packed can hold.
static bool inflated(Mem *m, const uint8_t *data, size_t n, size_t most_, Bytes *out) {
    size_t is = n, to = most_;
    if (n < SIZE_MAX / 1100 && n * 1032 + 64 < to) to = n * 1032 + 64;
    SIZED(m, *out, to);
    tinfl_decompressor z;
    tinfl_init(&z);
    size_t made = to;
    if (tinfl_decompress(&z, data, &is, out->p, out->p, &made, TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF | TINFL_FLAG_COMPUTE_ADLER32) != TINFL_STATUS_DONE) return false;
    out->n = made;
    return true;
}
static bool runs(Mem *m, const uint8_t *data, size_t n_, size_t most_, Bytes *out) {
    Rest r = {data, n_};
    while (r.n) {
        int n = (int8_t)*some(&r, 1);
        size_t k = (size_t)(n < 0 ? -n : n + 1);
        const uint8_t *p = some(&r, n < 0 ? k : 1);
        if (!p) return false;
        if (n < 0) bytes_put(m, out, p, k); else { uint8_t *to = bytes_more(m, out, k); if (!to) return false; memset(to, *p, k); }
        if (out->n > most_) return false;
    }
    return true;
}
/// Bytes kept as how far each is from the one before, the even ones first and the odd ones after.
static Bytes spread(Mem *m, Bytes v) {
    Bytes o = {0};
    if (!v.p || !v.n) return o;
    SIZED(m, o, v.n);
    for (size_t i = 1; i < v.n; i++) v.p[i] = (uint8_t)(v.p[i] + v.p[i - 1] - 128);
    size_t h = (v.n + 1) / 2;
    for (size_t i = 0; i < v.n; i++) o.p[i] = i % 2 ? v.p[h + i / 2] : v.p[i / 2];
    return o;
}
/// Each number as how far it is from the one to its left, its high bytes together; of a float only three are kept.
static bool pxr24(Mem *m, const Plan *p, Bytes v, size_t w, size_t h, Bytes *out) {
    Rest r = {v.p, v.n};
    for (size_t y = 0; y < h; y++) for (size_t c = 0; c < p->channels.n; c++) {
        uint8_t kind = p->channels.p[c].kind;
        size_t n = kind == HALF_ ? 2 : kind == FLOAT_ ? 3 : 4;
        const uint8_t *part = some(&r, n * w);
        if (!part) return false;
        uint32_t now = 0;
        for (size_t x = 0; x < w; x++) {
            uint32_t a = 0;
            for (size_t k = 0; k < n; k++) a = a << 8 | part[k * w + x];
            now += a << (kind == FLOAT_ ? 8 : 0);
            bytes_put(m, out, &now, bytes_of(kind));
        }
    }
    return true;
}

// ------------------------------------------------------------------ PIZ
/// Bits, the highest of each byte first.
typedef struct { const uint8_t *p; size_t n, at; } Bits;
/// The next `n`, up to 58, with nothing past the end.
static uint64_t peek(const Bits *b, size_t n) {
    size_t first = b->at / 8;
    unsigned __int128 v = 0;
    for (size_t k = 0; k < 9; k++) v = v << 8 | (first + k < b->n ? b->p[first + k] : 0);
    return (uint64_t)(v >> (72 - b->at % 8 - n)) & (((uint64_t)1 << n) - 1);
}
static bool next(Bits *b, size_t n, uint64_t *out) { *out = peek(b, n); b->at += n; return b->at <= b->n * 8; }

typedef struct { uint8_t l; uint32_t s; } Code;
LIST(Code, Codes);
/// Those longer than are looked up at once: by length and code, in order.
typedef struct { uint64_t code; uint32_t s; uint8_t l; } Rare;
LIST(Rare, Rares);
/// Numbers in as many bits as they are rare (Huffman), the last of them a run of the one before.
static bool common(Mem *m, const uint8_t *data, size_t n, size_t many, Shorts *out) {
    if (!n) return many == 0;
    Rest r = {data, n};
    uint32_t first, last, bits, skip;
    if (!four(&r, &first) || !four(&r, &last) || !four(&r, &skip) || !four(&r, &bits) || !four(&r, &skip) || first > last || last > 65536) return false;
    // How many bits each has, six at a time, with runs of those that have none.
    Flags long_ = {0};
    SIZED(m, long_, 65537); FILL(long_, 0);
    Bits b = {r.p, r.n, 0};
    for (size_t i = first; i <= last;) {
        uint64_t l, none = 0;
        if (!next(&b, 6, &l)) return false;
        if (l == 63) { if (!next(&b, 8, &none)) return false; none += 6; } else if (l >= 59) none = l - 57;
        if (!none) AT(long_, i) = (uint8_t)l;
        i += none ? none : 1;
    }
    size_t from = b.at / 8 + (b.at % 8 != 0);
    uint64_t count[59] = {0}, starts[59] = {0}, c = 0;
    for (size_t i = 0; i < long_.n; i++) SPOT(count, long_.p[i])++;
    for (size_t l = 58; l >= 1; l--) { starts[l] = c; c = (c + count[l]) >> 1; }
    // Those of up to so many bits are looked up at once, the few longer ones among those as long.
    enum { SOON = 14 };
    Codes table = {0}; Rares rare = {0};
    SIZED(m, table, 1 << SOON); FILL(table, ((Code){0, 0}));
    size_t begin[60] = {0};
    for (size_t i = 0; i < long_.n; i++) {
        size_t l = long_.p[i];
        if (!l) continue;
        uint64_t code = starts[l]++;
        if (l > SOON) { begin[l]++; continue; }
        size_t up = SOON - l, a = code << up, e = (code + 1) << up;
        if (code >= (uint64_t)1 << SOON || e > table.n) return false;
        for (; a < e; a++) table.p[a] = (Code){(uint8_t)l, (uint32_t)i};
    }
    // The longer ones by length, each length's codes one after another from its first.
    size_t all = 0;
    uint64_t low[60] = {0};
    for (size_t l = SOON + 1; l < 59; l++) { size_t k = begin[l]; low[l] = starts[l] - k; begin[l] = all; all += k; }
    begin[59] = all;
    SIZED(m, rare, all);
    size_t fill[60];
    memcpy(fill, begin, sizeof fill);
    for (size_t i = 0; i < long_.n; i++) { size_t l = long_.p[i]; if (l > SOON) { size_t k = fill[l]++; AT(rare, k) = (Rare){low[l] + (k - begin[l]), (uint32_t)i, (uint8_t)l}; } }
    if (from > r.n || bits > (r.n - from) * 8) return false;
    b = (Bits){r.p + from, r.n - from, 0};
    // No more than eight bits make a run of 255, so what is said to be there can be: room as it comes.
    while (b.at < bits) {
        Code k = AT(table, peek(&b, SOON));
        if (!k.l) for (size_t l = SOON + 1; l < 59; l++) {
            uint64_t v = peek(&b, l) - low[l];
            if (v < begin[l + 1] - begin[l]) { k = (Code){(uint8_t)l, AT(rare, begin[l] + v).s}; break; }
        }
        if (!k.l) return false;
        b.at += k.l;
        if (k.s == last) {
            uint64_t more_;
            if (!next(&b, 8, &more_) || !out->n) return false;
            uint16_t v = out->p[out->n - 1];
            for (size_t i = 0; i < more_; i++) PUSH(m, *out, v);
        } else PUSH(m, *out, (uint16_t)k.s);
        if (out->n > many) return false;
    }
    return out->n == many;
}

static inline void pair(uint16_t *a, uint16_t *b, bool few) {
    if (few) { int32_t l = (int16_t)*a, h = (int16_t)*b, x = l + (h & 1) + (h >> 1); *a = (uint16_t)x; *b = (uint16_t)(x - h); }
    else { uint16_t l = *a, h = *b, x = (uint16_t)(l - (h >> 1)); *a = (uint16_t)(h + x - 0x8000); *b = x; }
}
/// Undoes the waves (Haar's) of numbers across and down that lie `bx` and `by` apart, from the widest to the finest.
static void waves(uint16_t *v, size_t nx, size_t ny, size_t bx, size_t by, bool few) {
    size_t least_ = nx < ny ? nx : ny, p = 1;
    while (p * 2 <= least_) p *= 2;
    for (; p > 1; p /= 2) {
        size_t half_ = p / 2, dx = bx * half_, dy = by * half_;
        for (size_t y = 0; y + p <= ny; y += p) {
            for (size_t x = 0; x + p <= nx; x += p) {
                uint16_t *q = v + x * bx + y * by;
                pair(q, q + dy, few); pair(q + dx, q + dx + dy, few);
                pair(q, q + dx, few); pair(q + dy, q + dx + dy, few);
            }
            if (nx & half_) { uint16_t *q = v + nx / p * p * bx + y * by; pair(q, q + dy, few); }
        }
        if (ny & half_) for (size_t x = 0; x + p <= nx; x += p) { uint16_t *q = v + x * bx + ny / p * p * by; pair(q, q + dx, few); }
    }
}
/// Few numbers instead of many, waves over them, and the most common ones in the fewest bits.
static bool piz(Mem *m, const Plan *p, const uint8_t *data, size_t n_, size_t w, size_t h, Bytes *out) {
    Rest r = {data, n_};
    uint16_t low, high;
    uint8_t there[8192] = {0};
    if (!two(&r, &low) || !two(&r, &high)) return false;
    if (low <= high) { if (high >= sizeof there) return false; const uint8_t *q = some(&r, (size_t)(high - low) + 1); if (!q) return false; memcpy(there + low, q, (size_t)(high - low) + 1); }
    // 0 is always there.
    Shorts names = {0}, v = {0};
    SIZED(m, names, 65536); FILL(names, 0);
    size_t many = 0, words = 0, at = 0;
    for (uint32_t i = 0; i < 65536; i++) if (!i || (there[i >> 3] >> (i & 7) & 1)) names.p[many++] = (uint16_t)i;
    uint32_t long_;
    if (!four(&r, &long_)) return false;
    const uint8_t *q = some(&r, long_);
    for (size_t c = 0; c < p->channels.n; c++) words += bytes_of(p->channels.p[c].kind) / 2 * w * h;
    if (!q || !common(m, q, long_, words, &v)) return false;
    for (size_t c = 0; c < p->channels.n; c++) {
        size_t n = bytes_of(p->channels.p[c].kind) / 2;
        uint16_t *all = SPAN(v, at, n * w * h);
        for (size_t j = 0; j < n; j++) waves(all + j, w, h, n, n * w, many - 1 < 1 << 14);
        at += n * w * h;
    }
    // Channel after channel, and wanted line after line.
    for (size_t y = 0; y < h; y++) {
        at = 0;
        for (size_t c = 0; c < p->channels.n; c++) {
            size_t n = bytes_of(p->channels.p[c].kind) / 2 * w;
            const uint16_t *line = SPAN(v, at + y * n, n);
            for (size_t x = 0; x < n; x++) bytes_put(m, out, &names.p[line[x]], 2);
            at += n * h;
        }
    }
    return true;
}

/// A block that begins at `at`: its first column and row, how wide it is, and its light.
static bool block(Mem *m, const Plan *p, const uint8_t *bytes, size_t n, uint64_t at, size_t o[3], V3s *out) {
    if (at > n) return false;
    Rest r = {bytes + at, n - at};
    size_t x = 0, y;
    uint32_t a, b, c, d;
    if (p->tiled) {
        if (!four(&r, &a) || !four(&r, &b) || !four(&r, &c) || !four(&r, &d) || c || d || __builtin_mul_overflow((size_t)a, p->cut[0], &x) || __builtin_mul_overflow((size_t)b, p->cut[1], &y)) return false;
    } else { if (!four(&r, &a)) return false; int64_t k = (int64_t)(int32_t)a - p->top; if (k < 0) return false; y = (size_t)k; }
    if (x >= p->wide || y >= p->high) return false;
    size_t w = p->cut[0] < p->wide - x ? p->cut[0] : p->wide - x, h = p->cut[1] < p->high - y ? p->cut[1] : p->high - y, row = 0, all;
    if (!four(&r, &a)) return false;
    const uint8_t *data = some(&r, a);
    if (!data) return false;
    for (size_t i = 0; i < p->channels.n; i++) row += bytes_of(p->channels.p[i].kind) * w;
    if (__builtin_mul_overflow(row, h, &all)) return false;
    Bytes plain = {0}, v = {0};
    // What would not get smaller is left as it is.
    if (a == all) plain = (Bytes){(uint8_t *)(uintptr_t)data, a, a};
    else if (p->pack == 1) { if (!runs(m, data, a, all, &v)) return false; plain = spread(m, v); }
    else if (p->pack == 2 || p->pack == 3) { if (!inflated(m, data, a, all, &v)) return false; plain = spread(m, v); }
    else if (p->pack == 4) { if (!piz(m, p, data, a, w, h, &plain)) return false; }
    else if (p->pack == 5) { if (!inflated(m, data, a, all, &v) || !pxr24(m, p, v, w, h, &plain)) return false; }
    else return false;
    if (plain.n != all) return false;
    SIZED(m, *out, w * h);
    for (int k = 0; k < 3; k++) {
        size_t from = 0;
        for (size_t i = 0; i < p->rgb[k]; i++) from += bytes_of(p->channels.p[i].kind) * w;
        uint8_t kind = AT(p->channels, p->rgb[k]).kind;
        for (size_t j = 0; j < h; j++) {
            const uint8_t *q = SPAN(plain, j * row + from, bytes_of(kind) * w);
            for (size_t i = 0; i < w; i++) {
                float l;
                if (kind == HALF_) { uint16_t s; memcpy(&s, q + i * 2, 2); l = half(s); } else if (kind == FLOAT_) memcpy(&l, q + i * 4, 4); else { uint32_t s; memcpy(&s, q + i * 4, 4); l = (float)s; }
                // Light is never less than none, and a sun too bright for its numbers is as bright as they go.
                out->p[j * w + i].c[k] = l > 0.f ? leastf(l, 1e7f) : 0.f;
            }
        }
    }
    o[0] = x; o[1] = y; o[2] = w;
    return true;
}

bool exr_is(const void *bytes, size_t n) { static const uint8_t is[4] = {0x76, 0x2f, 0x31, 0x01}; return n >= 4 && !memcmp(bytes, is, 4); }
bool exr_read(Mem *m, const void *bytes, size_t n, size_t *wide, size_t *high, V3s *px, Wrong *w) {
    Mem own;
    mem_open(&own);
    Rest r = {bytes, n};
    Plan p = {0};
    Head is = head(&own, &r, &p, w);
    bool ok = is == FINE;
    if (is == SHORT_) file_wrong(w, "an .exr that is cut short or broken");
    size_t less = ok ? (p.wide - 1) / WIDEST + 1 : 1, wd = p.wide / less, hd = p.high / less;
    if (ok && !hd) ok = file_wrong(w, "an .exr of %zu by %zu", p.wide, p.high);
    // Each block is seen whole before there is room for the picture: the first says whether there is one at all.
    V3s out = {0};
    float part = 1.f / (float)(less * less);
    for (size_t i = 0; ok && i < p.many; i++) {
        Mem one;
        mem_open(&one);
        uint64_t at;
        size_t o[3];
        V3s light = {0};
        memcpy(&at, p.table + i * 8, 8);
        ok = block(&one, &p, bytes, n, at, o, &light);
        if (!ok) file_wrong(w, "an .exr that is cut short or broken");
        else {
            if (!i) { SIZED(m, out, wd * hd); FILL(out, v3(0.f, 0.f, 0.f)); }
            for (size_t k = 0; k < light.n; k++) {
                size_t x = (o[0] + k % o[2]) / less, y = (o[1] + k / o[2]) / less;
                if (x < wd && y < hd) for (int c = 0; c < 3; c++) AT(out, y * wd + x).c[c] += light.p[k].c[c] * part;
            }
        }
        mem_close(&one);
    }
    mem_close(&own);
    if (!ok) return false;
    *wide = wd; *high = hd; *px = out;
    return true;
}
