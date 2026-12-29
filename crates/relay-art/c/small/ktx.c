// A picture as a .ktx2 file: its head, where each of its sizes lies, what its numbers mean, and the blocks; written, and read again.
// (KTX 2.0; Khronos Data Format Specification 1.4; KHR_texture_basisu says which of them a .glb may have.)
#include <math.h>
#include <stdio.h>
#include "small/in.h"

static const uint8_t HEAD[12] = {0xab, 'K', 'T', 'X', ' ', '2', '0', 0xbb, '\r', '\n', 0x1a, '\n'};
enum { SIDE_MOST = 8192, LEVELS = 14, AT_INDEX = 48, AT_LEVELS = 80, MODEL_PLAIN = 1, MODEL_ASTC = 162, MODEL_ETC1S = 163, MODEL_UASTC = 166, PACK_NO = 0, PACK_BASIS = 1, PACK_ZSTD = 2 };
/// Vulkan's numbers for ASTC of these sides, sRGB one more; and for plain bytes.
static uint32_t astc_kind(int side) { return side == 4 ? 157 : side == 5 ? 161 : side == 6 ? 165 : 171; }
enum { PLAIN_NUMBERS = 37, PLAIN_SEEN = 43 };

// ---- smaller copies
static float light_of(float x) { return x <= .04045f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f); }
static float seen_of(float x) { return x <= .0031308f ? x * 12.92f : 1.055f * powf(x, 1.f / 2.4f) - .055f; }
static uint8_t byte_of(float x) { return (uint8_t)slim_in((int)(x * 255.f + .5f), 0, 255); }
/// Half as large each way: colour averaged as light, directions made as long as one again; what is not there gives no colour to what is.
static SlimPic half_of(Mem *m, const SlimPic *of, SlimIs is, bool clear) {
    SlimPic o = {.wide = of->wide > 1 ? of->wide / 2 : 1, .high = of->high > 1 ? of->high / 2 : 1};
    float light[256];
    for (int i = 0; i < 256; i++) light[i] = is == SLIM_COLOR ? light_of((float)i / 255.f) : (float)i / 255.f;
    SIZED(m, o.px, (size_t)o.wide * o.high * 4);
    for (uint32_t y = 0; y < o.high; y++) for (uint32_t x = 0; x < o.wide; x++) {
        float sum[4] = {0.f}, all = 0.f, bare[3] = {0.f};
        for (uint32_t v = 0; v < 2; v++) for (uint32_t u = 0; u < 2; u++) {
            const uint32_t a = 2 * x + u < of->wide ? 2 * x + u : of->wide - 1, b = 2 * y + v < of->high ? 2 * y + v : of->high - 1;
            const uint8_t *p = SPAN(of->px, ((size_t)b * of->wide + a) * 4, 4);
            const float w = clear ? (float)p[3] / 255.f : 1.f;
            for (int k = 0; k < 3; k++) { sum[k] += light[p[k]] * w; bare[k] += light[p[k]]; }
            sum[3] += (float)p[3] / 255.f;
            all += w;
        }
        uint8_t *to = SPAN(o.px, ((size_t)y * o.wide + x) * 4, 4);
        for (int k = 0; k < 3; k++) sum[k] = all > 0.f ? sum[k] / all : bare[k] / 4.f;
        if (is == SLIM_NORMAL) {
            V3 n = v3(sum[0] * 2.f - 1.f, sum[1] * 2.f - 1.f, sum[2] * 2.f - 1.f);
            n = len(n) > 1e-3f ? unit(n) : v3(0.f, 0.f, 1.f);
            for (int k = 0; k < 3; k++) sum[k] = n.c[k] * .5f + .5f;
        } else if (is == SLIM_COLOR) for (int k = 0; k < 3; k++) sum[k] = seen_of(sum[k]);
        for (int k = 0; k < 3; k++) to[k] = byte_of(sum[k]);
        to[3] = byte_of(sum[3] / 4.f);
    }
    return o;
}

// ---- blocks
/// The pixels of a block; past the edge the last ones again.
static void block_at(const SlimPic *p, size_t bx, size_t by, int side, uint8_t (*out)[4]) {
    for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) {
        const size_t a = bx * (size_t)side + (size_t)x, b = by * (size_t)side + (size_t)y;
        memcpy(out[y * side + x], SPAN(p->px, ((b < p->high ? b : p->high - 1) * p->wide + (a < p->wide ? a : p->wide - 1)) * 4, 4), 4);
    }
}
typedef struct { const SlimPic *of; const SlimAsk *ask; int side; size_t across; uint8_t *to; } Blocks;
static void blocks_some(void *of, size_t from, size_t to) {
    const Blocks *b = of;
    uint8_t px[64][4];
    for (size_t i = from; i < to; i++) {
        block_at(b->of, i % b->across, i / b->across, b->side, px);
        slim_astc((const uint8_t (*)[4])px, b->side, b->ask->is, b->ask->clear, b->ask->fine, b->to + i * 16);
    }
}
static void put_u64(Mem *m, Bytes *b, uint64_t x) { bytes_u32(m, b, (uint32_t)x); bytes_u32(m, b, (uint32_t)(x >> 32)); }
static void set_u32(Bytes *b, size_t at, uint32_t x) { uint8_t *p = SPAN(*b, at, 4); for (int i = 0; i < 4; i++) p[i] = (uint8_t)(x >> 8 * i); }
static void padded(Mem *m, Bytes *b, size_t by) { while (b->n % by) PUSH(m, *b, (uint8_t)0); }

const char *slim_ktx(Mem *m, const SlimPic *of, const SlimAsk *ask, Bytes *out) {
    const bool etc = ask->how == SLIM_ETC1S, astc = ask->how == SLIM_ASTC;
    const int side = astc ? ask->side : 4;
    if (ask->how == SLIM_PLAIN || (side != 4 && side != 5 && side != 6 && side != 8)) return "a picture is packed as ETC1S, UASTC or ASTC of 4, 5, 6 or 8 pixels a side";
    if (!of->wide || !of->high || of->wide > SIDE_MOST || of->high > SIDE_MOST || of->px.n != (size_t)of->wide * of->high * 4) return "a picture to be packed has sides of 4 to 8192 pixels";
    if (!astc && (of->wide % 4 || of->high % 4)) return "a picture to be packed has sides that are multiples of four";
    Mem own;
    mem_open(&own);
    SlimPic pics[LEVELS] = {*of};
    uint32_t levels = 1;
    while (!ask->one && (pics[levels - 1].wide > 1 || pics[levels - 1].high > 1)) { pics[levels] = half_of(&own, &pics[levels - 1], ask->is, ask->clear); levels++; }
    Bytes data[LEVELS] = {{0}}, all = {0}, b = {0};
    size_t whole_[LEVELS] = {0};
    if (etc) {
        const int parts = ask->clear ? 2 : 1;
        SlimSlices slices = {0};
        Bytes px = {0}, ends, shapes, tables, told = {0};
        size_t blocks = 0, each[LEVELS * 2];
        for (uint32_t l = 0; l < levels; l++) for (int k = 0; k < parts; k++) {
            const size_t w = (pics[l].wide + 3) / 4, h = (pics[l].high + 3) / 4;
            PUSH(&own, slices, ((SlimSlice){w, h, blocks}));
            for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
                uint8_t p[64][4], *to = bytes_more(&own, &px, 48);
                block_at(&pics[l], x, y, 4, p);
                for (int i = 0; i < 16; i++) for (int c = 0; c < 3; c++) to[i * 3 + c] = k ? p[i][3] : p[i][c];
            }
            blocks += w * h;
        }
        SlimEtc of_;
        slim_etc1s(&own, px.p, blocks, slices, ask->is, ask->fine, ask->threads, &of_);
        slim_basis(&own, &of_, slices, &ends, &shapes, &tables, &told, each);
        // What all sizes share, before them: how many ends and patterns, where each slice lies in its size, then the lists themselves.
        uint8_t *n = bytes_more(&own, &all, 4);
        n[0] = (uint8_t)of_.ends.n; n[1] = (uint8_t)(of_.ends.n >> 8); n[2] = (uint8_t)of_.shapes.n; n[3] = (uint8_t)(of_.shapes.n >> 8);
        bytes_u32(&own, &all, (uint32_t)ends.n);
        bytes_u32(&own, &all, (uint32_t)shapes.n);
        bytes_u32(&own, &all, (uint32_t)tables.n);
        bytes_u32(&own, &all, 0);
        size_t at = 0;
        for (uint32_t l = 0; l < levels; l++) {
            const size_t a = each[l * (uint32_t)parts], c = parts == 2 ? each[l * 2 + 1] : 0;
            bytes_put(&own, &data[l], told.p + at, a + c);
            at += a + c;
            bytes_u32(&own, &all, 0);
            bytes_u32(&own, &all, 0);
            bytes_u32(&own, &all, (uint32_t)a);
            bytes_u32(&own, &all, c ? (uint32_t)a : 0);
            bytes_u32(&own, &all, (uint32_t)c);
        }
        bytes_put(&own, &all, ends.p, ends.n);
        bytes_put(&own, &all, shapes.p, shapes.n);
        bytes_put(&own, &all, tables.p, tables.n);
    } else for (uint32_t l = 0; l < levels; l++) {
        const size_t w = (pics[l].wide + (uint32_t)side - 1) / (uint32_t)side, h = (pics[l].high + (uint32_t)side - 1) / (uint32_t)side;
        Bytes is = {0};
        SIZED(&own, is, w * h * 16);
        if (astc) share(w * h, 64, ask->threads, blocks_some, &(Blocks){&pics[l], ask, side, w, is.p});
        else {
            Bytes px = {0};
            SIZED(&own, px, w * h * 64);
            for (size_t i = 0; i < w * h; i++) block_at(&pics[l], i % w, i / w, 4, (uint8_t (*)[4])(px.p + i * 64));
            slim_uastc((const uint8_t (*)[4])px.p, w * h, ask->is, ask->clear, ask->fine, ask->threads, is.p);
        }
        whole_[l] = is.n;
        if (astc) data[l] = is; else slim_squeeze(&own, is.p, is.n, &data[l]);
    }
    const bool seen = ask->is == SLIM_COLOR;
    const uint32_t parts = etc && ask->clear ? 2 : 1, told_ = 28 + 16 * parts;
    bytes_put(&own, &b, HEAD, sizeof HEAD);
    const uint32_t head[] = {astc ? astc_kind(side) + seen : 0, 1, of->wide, of->high, 0, 0, 1, levels, etc ? PACK_BASIS : astc ? PACK_NO : PACK_ZSTD};
    for (size_t i = 0; i < sizeof head / sizeof *head; i++) bytes_u32(&own, &b, head[i]);
    for (int i = 0; i < 8; i++) bytes_u32(&own, &b, 0);
    for (uint32_t l = 0; l < levels; l++) for (int i = 0; i < 3; i++) put_u64(&own, &b, 0);
    // What its numbers mean.
    set_u32(&b, AT_INDEX, (uint32_t)b.n);
    set_u32(&b, AT_INDEX + 4, told_);
    bytes_u32(&own, &b, told_);
    bytes_u32(&own, &b, 0);
    bytes_u32(&own, &b, 2 | (told_ - 4) << 16);
    bytes_u32(&own, &b, (etc ? MODEL_ETC1S : astc ? MODEL_ASTC : MODEL_UASTC) | (seen ? 1u : 0u) << 8 | (seen ? 2u : 1u) << 16);
    bytes_u32(&own, &b, (uint32_t)(side - 1) | (uint32_t)(side - 1) << 8);
    bytes_u32(&own, &b, etc ? parts == 2 ? 8 | 8 << 8 : 8 : 16);
    bytes_u32(&own, &b, 0);
    for (uint32_t k = 0; k < parts; k++) {
        const uint32_t channel = etc ? k ? 15 : 0 : astc ? 0 : ask->clear ? 3 : 0;
        bytes_u32(&own, &b, k * 64 | (etc ? 63u : 127u) << 16 | channel << 24 | (k && seen ? 1u << 28 : 0));
        bytes_u32(&own, &b, 0);
        bytes_u32(&own, &b, 0);
        bytes_u32(&own, &b, UINT32_MAX);
    }
    static const char BY[] = "KTXwriter\0relay-art";
    set_u32(&b, AT_INDEX + 8, (uint32_t)b.n);
    const size_t words = b.n;
    bytes_u32(&own, &b, sizeof BY);
    bytes_put(&own, &b, BY, sizeof BY);
    padded(&own, &b, 4);
    set_u32(&b, AT_INDEX + 12, (uint32_t)(b.n - words));
    if (all.n) {
        padded(&own, &b, 8);
        set_u32(&b, AT_INDEX + 16, (uint32_t)b.n);
        set_u32(&b, AT_INDEX + 24, (uint32_t)all.n);
        bytes_put(&own, &b, all.p, all.n);
    }
    // The smallest first, so that who reads the file as it comes has something to show soon.
    for (uint32_t l = levels; l--;) {
        if (astc) padded(&own, &b, 16);
        set_u32(&b, AT_LEVELS + l * 24, (uint32_t)b.n);
        set_u32(&b, AT_LEVELS + l * 24 + 8, (uint32_t)data[l].n);
        set_u32(&b, AT_LEVELS + l * 24 + 16, (uint32_t)whole_[l]);
        bytes_put(&own, &b, data[l].p, data[l].n);
    }
    bytes_put(m, out, b.p, b.n);
    mem_close(&own);
    return NULL;
}

// ---- read
#define SHORT "the .ktx2 is cut short"
#define UNKNOWN "the .ktx2 is of a kind that is not read here: ETC1S, UASTC, ASTC and plain bytes are"
/// A stretch of the file that a number and a length name.
static const uint8_t *stretch(const uint8_t *p, size_t n, uint64_t at, uint64_t many) { return at > n || many > n - at ? NULL : p + at; }
static uint64_t u64_at(const uint8_t *p) { return (uint64_t)slim_u32(p) | (uint64_t)slim_u32(p + 4) << 32; }
typedef struct { const uint8_t *from; int side; bool uastc, seen; size_t across; SlimPic *to; } Shown;
static void put_block(SlimPic *to, size_t bx, size_t by, int side, const uint8_t (*px)[4]) {
    for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) {
        const size_t a = bx * (size_t)side + (size_t)x, b = by * (size_t)side + (size_t)y;
        if (a < to->wide && b < to->high) memcpy(SPAN(to->px, (b * to->wide + a) * 4, 4), px[y * side + x], 4);
    }
}
static void shown_some(void *of, size_t from, size_t to) {
    const Shown *s = of;
    uint8_t px[64][4];
    for (size_t i = from; i < to; i++) {
        const bool ok = s->uastc ? slim_uastc_shown(s->from + i * 16, px) : slim_astc_shown(s->from + i * 16, s->side, s->seen, px);
        // What a card shows of a block that is none.
        if (!ok) for (int k = 0; k < 64; k++) { px[k][0] = px[k][2] = px[k][3] = 255; px[k][1] = 0; }
        put_block(s->to, i % s->across, i / s->across, s->side, (const uint8_t (*)[4])px);
    }
}
const char *slim_unktx(Mem *m, const uint8_t *p, size_t n, uint32_t level, SlimPic *out, SlimTold *told) {
    *out = (SlimPic){0};
    if (n < AT_LEVELS || memcmp(p, HEAD, sizeof HEAD)) return "it is no .ktx2 file";
    const uint32_t kind = slim_u32(p + 12), wide = slim_u32(p + 20), high = slim_u32(p + 24), packed = slim_u32(p + 44);
    uint32_t levels = slim_u32(p + 40);
    if (!levels) levels = 1;
    if (!wide || !high || wide > SIDE_MOST || high > SIDE_MOST || slim_u32(p + 28) || slim_u32(p + 32) > 1 || slim_u32(p + 36) != 1) return "the .ktx2 is not one flat picture of up to 8192 pixels a side";
    if (levels > LEVELS || (wide > high ? wide : high) >> (levels - 1) == 0 || level >= levels) return "the .ktx2 has no picture of that size";
    if (n < AT_LEVELS + (size_t)levels * 24) return SHORT;
    const uint8_t *d = stretch(p, n, slim_u32(p + AT_INDEX), 44);
    if (!d || slim_u32(d) < 44) return SHORT;
    const uint32_t model = slim_u32(d + 12) & 255, channel = slim_u32(d + 28) >> 24 & 15;
    const bool seen = (slim_u32(d + 12) >> 16 & 255) == 2, plain = model == MODEL_PLAIN && (kind == PLAIN_NUMBERS || kind == PLAIN_SEEN);
    const uint32_t across = (slim_u32(d + 16) & 255) + 1, down = (slim_u32(d + 16) >> 8 & 255) + 1;
    const int side = plain ? 1 : (int)across;
    if (!plain && model != MODEL_ETC1S && model != MODEL_UASTC && model != MODEL_ASTC) return UNKNOWN;
    if (!plain && (across != down || (side != 4 && (model != MODEL_ASTC || (side != 5 && side != 6 && side != 8))))) return UNKNOWN;
    if ((model == MODEL_ETC1S) != (packed == PACK_BASIS) || packed > PACK_ZSTD) return UNKNOWN;
    const uint8_t *l = p + AT_LEVELS + (size_t)level * 24;
    const uint64_t size = u64_at(l + 8);
    const uint8_t *data = stretch(p, n, u64_at(l), size);
    if (!data) return SHORT;
    out->wide = wide >> level ? wide >> level : 1;
    out->high = high >> level ? high >> level : 1;
    const size_t w = (out->wide + (uint32_t)side - 1) / (uint32_t)side, h = (out->high + (uint32_t)side - 1) / (uint32_t)side;
    const bool two = model == MODEL_ETC1S && slim_u32(d) >= 60;
    if (told) {
        *told = (SlimTold){.how = plain ? SLIM_PLAIN : model == MODEL_ETC1S ? SLIM_ETC1S : model == MODEL_UASTC ? SLIM_UASTC : SLIM_ASTC, .wide = wide, .high = high, .levels = levels, .side = (uint32_t)side, .seen = seen,
            .clear = plain || model == MODEL_ASTC || two || (model == MODEL_UASTC && (channel == 3 || channel == 5))};
        for (uint32_t k = 0; k < levels; k++) {
            const size_t a = wide >> k ? wide >> k : 1, b = high >> k ? high >> k : 1;
            told->card += ((a + (size_t)side - 1) / (size_t)side) * ((b + (size_t)side - 1) / (size_t)side) * (plain ? 4 : model == MODEL_ETC1S && !two ? 8 : 16);
        }
    }
    // A picture may say in a few bytes that it is one block throughout: 256 MB is the most that comes of one.
    if (model == MODEL_ETC1S) {
        const uint64_t at = u64_at(p + AT_INDEX + 16), many = u64_at(p + AT_INDEX + 24);
        const uint8_t *g = stretch(p, n, at, many);
        if (!g || many < 20 + (uint64_t)levels * 20) return SHORT;
        const uint64_t e = slim_u32(g + 4), s = slim_u32(g + 8), t = slim_u32(g + 12);
        const uint8_t *lists = g + 20 + (size_t)levels * 20, *im = g + 20 + (size_t)level * 20;
        if (e + s + t > many - 20 - (uint64_t)levels * 20) return SHORT;
        const uint8_t *slice[2] = {stretch(data, size, slim_u32(im + 4), slim_u32(im + 8)), stretch(data, size, slim_u32(im + 12), slim_u32(im + 16))};
        if (!slice[0] || !slice[1]) return SHORT;
        SlimHeard by;
        const char *why = slim_basis_begin(m, lists, e, (size_t)(g[0] | g[1] << 8), lists + e, s, (size_t)(g[2] | g[3] << 8), lists + e + s, t, &by);
        if (why) return why;
        SIZED(m, out->px, (size_t)out->wide * out->high * 4);
        for (int k = 0; k < (two && slim_u32(im + 16) ? 2 : 1); k++) {
            Ids end = {0}, shape = {0};
            why = slim_basis_slice(m, &by, slice[k], slim_u32(im + 8 + 8 * k), w, h, &end, &shape);
            if (why) return why;
            for (size_t i = 0; i < w * h; i++) {
                uint8_t c[16][3];
                slim_etc_shown(AT(by.ends, end.p[i]), AT(by.shapes, shape.p[i]), c);
                for (size_t y = 0; y < 4; y++) for (size_t x = 0; x < 4; x++) {
                    const size_t a = i % w * 4 + x, b = i / w * 4 + y;
                    if (a >= out->wide || b >= out->high) continue;
                    uint8_t *to = SPAN(out->px, (b * out->wide + a) * 4, 4);
                    if (k) to[3] = c[y * 4 + x][0]; else { memcpy(to, c[y * 4 + x], 3); to[3] = 255; }
                }
            }
        }
        return NULL;
    }
    const size_t want = w * h * (plain ? 4 : 16);
    Bytes open = {0};
    if (packed == PACK_ZSTD) {
        const char *why = slim_unsqueeze(m, data, size, want, &open);
        if (why) return why;
        data = open.p;
        if (open.n < want) return SHORT;
    } else if (size < want) return SHORT;
    SIZED(m, out->px, (size_t)out->wide * out->high * 4);
    if (plain) { memcpy(out->px.p, data, want); return NULL; }
    share(w * h, 256, 4, shown_some, &(Shown){data, side, model == MODEL_UASTC, seen, w, out});
    return NULL;
}
