// For targets whose bytes are a .glb: its JSON and its numbers are changed each by itself, and how long they are is said right again. Bytes changed
// anywhere break those lengths or the JSON nearly every time, and then nothing behind the first look at a file is ever reached.
#pragma once
#define FUZZ_OWN_CHANGES
#include "fuzz/fuzz_text.h"
static uint32_t model_u32(const uint8_t *p) { uint32_t x; memcpy(&x, p, 4); return x; }
static void model_put(uint8_t *p, size_t x) { const uint32_t y = (uint32_t)x; memcpy(p, &y, 4); }
/// One number of four bytes becomes an odd one, or another of the file.
static void model_number(uint8_t *p, size_t n, unsigned seed) {
    static const uint32_t ODD[] = {0, 0x80000000u, 0x3F800000u, 0xBF800000u, 0x7FC00000u, 0x7F800000u, 0x7F7FFFFFu, 0x4E6E6B28u, 0x4E6E6B27u, 1, 2, 0x00800000u, 0x358637BDu, 0x33D6BF95u, 0xFFFFFFFFu, 0x3F000000u, 0x322BCC77u, 0xC2C80000u};
    const size_t many = n / 4, at = seed % many * 4;
    seed /= 7;
    if (seed % 2) memmove(p + at, p + (seed / 2) % many * 4, 4); else memcpy(p + at, &ODD[seed / 2 % (sizeof ODD / sizeof *ODD)], 4);
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most, unsigned seed) {
    static const char *const ODD[] = {"0", "1", "2", "3", "4", "5", "6", "7", "-1", "0.5", "1e-9", "1e300", "1e9", "4294967295", "4294967296", "18446744073709551615", "5120", "5121", "5122", "5123", "5125", "5126", "null", "true", "[]", "{}", "[0]", "[0,0,0]",
        "[1,1,1,1]", "[[0]]", "SCALAR", "VEC2", "VEC3", "VEC4", "MAT4", "POSITION", "NORMAL", "TEXCOORD_0", "TEXCOORD_1", "TANGENT", "COLOR_0", "JOINTS_0", "WEIGHTS_0", "MASK", "BLEND", "UCX_A"};
    enum { ODDS = sizeof ODD / sizeof *ODD };
    const unsigned how = seed % 8;
    seed /= 8;
    if (n && p[0] == '{') return how < 4 ? text_odd(p, n, most, seed, ODD, ODDS) : LLVMFuzzerMutate(p, n, most);
    if (!how || n < 28 || memcmp(p, "glTF", 4) || model_u32(p + 12) > n - 28) return LLVMFuzzerMutate(p, n, most);
    const size_t text = model_u32(p + 12), bin = n - 28 - text;
    if (how < 4 && bin >= 4) { for (unsigned k = 0; k < how; k++) model_number(p + 28 + text, bin, seed * 2654435761u >> (k * 3)); return n; }
    uint8_t *was = malloc(most + 4);
    if (!was) return n;
    memcpy(was, p + 20, text);
    const size_t room = most - 28 - bin > 4 ? most - 28 - bin - 3 : 0;
    size_t now = text > room ? 0 : how < 7 ? text_odd(was, text, room, seed, ODD, ODDS) : LLVMFuzzerMutate(was, text, room);
    if (now) {
        while (now % 4) was[now++] = ' ';
        memmove(p + 28 + now, p + 28 + text, bin);
        memcpy(p + 20, was, now);
        model_put(p + 12, now);
        model_put(p + 20 + now, bin);
        model_put(p + 24 + now, 0x004E4942);
        n = 28 + now + bin;
        model_put(p + 8, n);
    }
    free(was);
    return n;
}
