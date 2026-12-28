// Files that hold sums and lengths of their own parts, PNG, .glb and WebP, changed so that they are still files of that kind: a byte changed by itself
// is only ever refused for the sum it is under, and what lies behind that is never reached. For the targets that read such: `file_changed`.
#pragma once
#include "fuzz/fuzz_text.h"
#include "file/png.h"
#include "other/miniz_ask.h"
enum { FILE_ROOM = 1 << 17, FILE_PARTS = 64 };
static uint32_t file_be(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void file_put_be(uint8_t *p, size_t x) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(x >> (24 - 8 * i)); }
static uint32_t file_le(const uint8_t *p) { uint32_t x; memcpy(&x, p, 4); return x; }
static void file_put_le(uint8_t *p, size_t x) { const uint32_t y = (uint32_t)x; memcpy(p, &y, 4); }
static const uint8_t FILE_SIGN[8] = {137, 80, 78, 71, 13, 10, 26, 10};
static uint32_t file_dice(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static size_t file_mutated(uint8_t *p, size_t n, size_t most) { return LLVMFuzzerMutate && most ? LLVMFuzzerMutate(p, n, most) : n; }

/// Gives the parts of each PNG in there the sum they ought to have.
static void file_mend(uint8_t *p, size_t n) {
    static Crc sums;
    if (!sums.t[0][1]) crc_open(&sums);
    for (size_t i = 0; i + 8 < n; i++) {
        if (p[i] != 137 || memcmp(p + i, FILE_SIGN, 8)) continue;
        for (size_t at = i + 8; n - at >= 12;) {
            const size_t k = file_be(p + at);
            if (k > n - at - 12) break;
            file_put_be(p + at + 8 + k, file_crc(&sums, 0, p + at + 4, k + 4));
            at += k + 12;
        }
    }
}
typedef struct { char what[4]; const uint8_t *p; size_t n; } FilePart;
static size_t file_png_put(uint8_t *to, size_t n, size_t most, const char *what, const uint8_t *p, size_t k) {
    if (most - n < 12 || most - n - 12 < k) return n;
    file_put_be(to + n, k);
    memcpy(to + n + 4, what, 4);
    copy(to + n + 8, p, k);
    return n + k + 12;
}
/// How many bytes its rows take, each with its filter; `mark` writes where they begin.
static size_t file_rows(const uint8_t *head, uint8_t *raw, uint32_t *s) {
    static const uint8_t PASS[7][4] = {{0, 0, 8, 8}, {4, 0, 8, 8}, {0, 4, 4, 8}, {2, 0, 4, 4}, {0, 2, 2, 4}, {1, 0, 2, 2}, {0, 1, 1, 2}};
    const uint32_t w = file_be(head), h = file_be(head + 4);
    size_t all = 0;
    for (int k = 0; k < (head[12] ? 7 : 1); k++) {
        const uint32_t x = head[12] ? PASS[k][0] : 0, y = head[12] ? PASS[k][1] : 0, dx = head[12] ? PASS[k][2] : 1, dy = head[12] ? PASS[k][3] : 1;
        if (w <= x || h <= y) continue;
        const size_t row = (((size_t)(w - x - 1) / dx + 1) * png_channels(head[9]) * head[8] + 7) / 8 + 1;
        for (size_t r = 0; r < (h - y - 1) / dy + 1; r++, all += row) if (all < FILE_ROOM) raw[all] = file_dice(s) % 64 ? (uint8_t)(raw[all] % 5) : raw[all];
    }
    return all;
}
static size_t file_png(uint8_t *p, size_t n, size_t most, uint32_t s) {
    static uint8_t own[FILE_ROOM], raw[FILE_ROOM], packed[FILE_ROOM], out[FILE_ROOM];
    static const uint8_t KINDS[15][2] = {{0, 1}, {0, 2}, {0, 4}, {0, 8}, {0, 16}, {2, 8}, {2, 16}, {3, 1}, {3, 2}, {3, 4}, {3, 8}, {4, 8}, {4, 16}, {6, 8}, {6, 16}};
    FilePart part[FILE_PARTS];
    size_t many = 0, held = 0;
    if (n > sizeof own || most > sizeof out) return file_mutated(p, n, most);
    memcpy(own, p, n);
    for (size_t at = 8; n - at >= 12 && many < FILE_PARTS;) {
        const size_t k = file_be(own + at);
        if (k > n - at - 12) break;
        SPOT(part, many) = (FilePart){.p = own + at + 8, .n = k};
        memcpy(SPOT(part, many++).what, own + at + 4, 4);
        at += k + 12;
    }
    const unsigned how = file_dice(&s) % 8;
    if (!many || how < 2) { n = file_mutated(p, n, most); if (how) file_mend(p, n); return n; }
    size_t which = file_dice(&s) % many;
    if (how < 4) {                      // one part, as long as it then is
        FilePart *a = &SPOT(part, which);
        copy(raw, a->p, a->n);
        a->n = file_mutated(raw, a->n, most - n + a->n);
        a->p = raw;
    } else if (how == 4) {              // one more, one less, or two that changed places
        const size_t other = file_dice(&s) % many;
        const FilePart a = SPOT(part, which);
        if (file_dice(&s) % 3 == 0) { SPOT(part, which) = SPOT(part, other); SPOT(part, other) = a; }
        else if (file_dice(&s) % 2 && many < FILE_PARTS) { memmove(part + other + 1, part + other, (many - other) * sizeof *part); SPOT(part, other) = a; many++; }
        else { memmove(part + which, part + which + 1, (many - which - 1) * sizeof *part); many--; }
    } else if (!memcmp(part[0].what, "IHDR", 4) && part[0].n == 13) {   // its pixels, packed anew; and now and then as another kind or size
        uint8_t *head = own + 16, *mine = packed;
        size_t first = many, put = 0, k = 0;
        for (size_t i = 0; i < many; i++) if (!memcmp(part[i].what, "IDAT", 4)) { if (first == many) first = i; if (sizeof packed - held >= part[i].n) { copy(mine + held, part[i].p, part[i].n); held += part[i].n; } }
        if (first == many) return file_mutated(p, n, most);
        k = tinfl_decompress_mem_to_mem(raw, sizeof raw / 2, packed, held, TINFL_FLAG_PARSE_ZLIB_HEADER);
        if (k > sizeof raw / 2) k = 0;
        if (how > 5) {
            const uint8_t *kind = SPOT(KINDS, file_dice(&s) % 15);
            head[9] = kind[0]; head[8] = kind[1]; head[12] = file_dice(&s) & 1;
            if (file_dice(&s) & 1) { file_put_be(head, file_dice(&s) % 40 + 1); file_put_be(head + 4, file_dice(&s) % 24 + 1); }
        } else k = file_mutated(raw, k, sizeof raw / 2);
        if (file_be(head) < 4096 && file_be(head + 4) < 4096) {
            const size_t want = file_rows(head, raw, &s);
            if (want < sizeof raw / 2 && file_dice(&s) % 8) { for (; k < want; k++) raw[k] = (uint8_t)(file_dice(&s) % 3 ? 0 : file_dice(&s)); (void)file_rows(head, raw, &s); k = want; }
        }
        static tdefl_compressor z;
        size_t in = k, room = sizeof packed;
        static const mz_uint HOW[5] = {TDEFL_FORCE_ALL_RAW_BLOCKS, 128, 1, TDEFL_FORCE_ALL_STATIC_BLOCKS | 32, TDEFL_RLE_MATCHES | 8};
        if (tdefl_init(&z, NULL, NULL, (int)(TDEFL_WRITE_ZLIB_HEADER | SPOT(HOW, file_dice(&s) % 5))) != TDEFL_STATUS_OKAY || tdefl_compress(&z, raw, &in, packed, &room, TDEFL_FINISH) != TDEFL_STATUS_DONE) return file_mutated(p, n, most);
        for (size_t i = 0; i < many; i++) if (i <= first || memcmp(part[i].what, "IDAT", 4)) part[put++] = part[i];
        many = put;
        part[first] = (FilePart){{'I', 'D', 'A', 'T'}, packed, room};
        if (file_dice(&s) & 1 && many < FILE_PARTS) {      // in two
            const size_t cut = file_dice(&s) % (room + 1);
            memmove(part + first + 1, part + first, (many - first) * sizeof *part);
            part[first].n = cut; part[first + 1].p += cut; part[first + 1].n -= cut; many++;
        }
    }
    memcpy(out, FILE_SIGN, 8);
    size_t to = 8;
    for (size_t i = 0; i < many; i++) to = file_png_put(out, to, most, part[i].what, part[i].p, part[i].n);
    file_mend(out, to);
    memcpy(p, out, to);
    return to;
}
static size_t file_glb(uint8_t *p, size_t n, size_t most, uint32_t s) {
    static uint8_t own[FILE_ROOM], text[FILE_ROOM];
    const size_t j = file_le(p + 12), how = file_dice(&s) % 8;
    if (j > n - 20 || n > sizeof own || most > sizeof own || !how) return file_mutated(p, n, most);
    memcpy(own, p, n);
    const bool bin = n - 20 - j >= 8;
    size_t of = j, rest = n - 20 - j, to = 20;
    memcpy(text, own + 20, j);
    // Its words, or else its numbers; the lengths go along, so that both are found again.
    if (how < 5 || !bin) {
        const size_t room = (most - 20 - rest) & ~(size_t)3;
        if (room < j) return file_mutated(p, n, most);
        of = text_changed(text, j, room < j + 600 ? room : j + 600, file_dice(&s));
        while (of % 4) text[of++] = ' ';
    }
    memcpy(p + to, text, of);
    to += of;
    copy(p + to, own + 20 + j, rest);
    if (bin && how >= 5) {
        const size_t k = rest - 8, now_ = how == 5 ? file_mutated(p + to + 8, k, most - to - 8) : k;
        if (how > 5 && k) for (uint32_t i = file_dice(&s) % 4 + 1; i; i--) p[to + 8 + file_dice(&s) % k] = (uint8_t)file_dice(&s);
        rest = now_ + 8;
        file_mend(p + to, rest);
    }
    if (bin) file_put_le(p + to, rest - 8);
    file_put_le(p + 8, to + rest);
    file_put_le(p + 12, of);
    return to + rest;
}
/// In place of LLVMFuzzerMutate, whatever kind of file it is.
static inline size_t file_changed(uint8_t *p, size_t n, size_t most, unsigned seed) {
    if (n > 20 && !memcmp(p, "glTF", 4)) return file_glb(p, n, most, seed);
    if (n > 20 && !memcmp(p, FILE_SIGN, 8)) return file_png(p, n, most, seed);
    n = file_mutated(p, n, most);
    // A WebP of one part, or of any whose first is all there is.
    if (n > 20 && !memcmp(p, "RIFF", 4) && seed % 4) { file_put_le(p + 4, n - 8); if (seed % 3 && memcmp(p + 12, "VP8X", 4)) file_put_le(p + 16, n - 20); }
    return n;
}
