// How a .glb is changed at random: by its text and its numbers each on their own, with the lengths put right again. Changed as mere bytes it is
// "cut short" nearly every time, and nothing behind that is ever reached.
#pragma once
#include <stdio.h>
#include "fuzz/fuzz.h"
#include "file/bytes.h"

static uint32_t glb_word(const uint8_t *p) { uint32_t x; memcpy(&x, p, 4); return x; }
static uint32_t glb_next(unsigned *seed) { *seed = *seed * 1664525u + 1013904223u; return *seed >> 8; }
static bool glb_digit(uint8_t c) { return (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '+' || c == 'e' || c == 'E'; }
/// `to` in place of `n` bytes from `at` on.
static void glb_put(Mem *m, Bytes *t, size_t at, size_t n, const void *to, size_t many) {
    Bytes o = {0};
    bytes_put(m, &o, t->p, at);
    bytes_put(m, &o, to, many);
    bytes_put(m, &o, t->p + at + n, t->n - at - n);
    *t = o;
}
/// A number of the text, the first from some place on, becomes another: an odd one, one beside it, or one that stands elsewhere.
static void glb_number(Mem *m, Bytes *t, unsigned *seed) {
    size_t at[2], end[2];
    for (int i = 0; i < 2; i++) {
        size_t a = glb_next(seed) % t->n, left = t->n;
        while (left && !(t->p[a] >= '0' && t->p[a] <= '9')) { a = a + 1 == t->n ? 0 : a + 1; left--; }
        if (!left) return;
        while (a && glb_digit(t->p[a - 1])) a--;
        at[i] = end[i] = a;
        while (end[i] < t->n && glb_digit(t->p[end[i]])) end[i]++;
    }
    static const char *const ODD[] = {"0", "1", "2", "3", "4", "7", "16", "255", "256", "65535", "65536", "5120", "5121", "5122", "5123", "5125", "5126", "16777217", "2147483648", "4294967295", "4294967296", "18446744073709551615", "-1", "0.5", "1e-40", "1e30", "1e39", "1e300"};
    char near[32];
    const char *to = near;
    if (glb_next(seed) % 3 == 0) { glb_put(m, t, at[0], end[0] - at[0], t->p + at[1], end[1] - at[1]); return; }
    if (glb_next(seed) % 3 == 0) {
        long x = 0;
        for (size_t i = at[0]; i < end[0] && x < 1000000000 && t->p[i] >= '0' && t->p[i] <= '9'; i++) x = x * 10 + (t->p[i] - '0');
        snprintf(near, sizeof near, "%ld", x + (glb_next(seed) % 2 ? 1 : -1) * (long)(1 + glb_next(seed) % 4));
    } else to = ODD[glb_next(seed) % (sizeof ODD / sizeof *ODD)];
    glb_put(m, t, at[0], end[0] - at[0], to, strlen(to));
}
/// A list or an object of the text, brackets and all: where it begins; `end`: past it. 0 of none.
static size_t glb_thing(const Bytes *t, unsigned *seed, size_t *end) {
    size_t a = glb_next(seed) % t->n, left = t->n, deep = 0;
    while (left && t->p[a] != '{' && t->p[a] != '[') { a = a + 1 == t->n ? 0 : a + 1; left--; }
    *end = a;
    if (!left) return 0;
    do { deep += t->p[*end] == '{' || t->p[*end] == '['; deep -= t->p[*end] == '}' || t->p[*end] == ']'; ++*end; } while (deep && *end < t->n);
    return a;
}
/// One of them goes, comes twice, or stands where another stood.
static void glb_moved(Mem *m, Bytes *t, unsigned *seed) {
    size_t to, end, a = glb_thing(t, seed, &end);
    if (!a) return;
    Bytes it = {0};
    bytes_put(m, &it, t->p + a, end - a);
    switch (glb_next(seed) % 4) {
        case 0: glb_put(m, t, a, end - a, "[]", 2); break;
        case 1: {
            PUSH(m, it, ',');
            for (unsigned many = 1 + glb_next(seed) % 3; many; many--) glb_put(m, t, a, 0, it.p, it.n);
            break;
        }
        default: { size_t b = glb_thing(t, seed, &to); if (b) glb_put(m, t, b, to - b, it.p, it.n); }
    }
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (n < 28 || memcmp(p, "glTF", 4) || seed % 16 == 0) return LLVMFuzzerMutate(p, n, most_);
    size_t long_ = glb_word(p + 12);
    if (!long_ || long_ > n - 28) return LLVMFuzzerMutate(p, n, most_);
    unsigned dice = seed;
    Mem m;
    mem_open(&m);
    Bytes text = {0}, bin = {0}, out = {0};
    bytes_put(&m, &text, p + 20, long_);
    bytes_put(&m, &bin, p + 28 + long_, n - 28 - long_);
    while (text.n > 1 && text.p[text.n - 1] == ' ') text.n--;
    for (unsigned times = 1 + glb_next(&dice) % 3; times; times--) switch (glb_next(&dice) % 8) {
        case 0: case 1: case 2: glb_number(&m, &text, &dice); break;
        case 3: case 4: glb_moved(&m, &text, &dice); break;
        case 5: {
            const size_t had = bin.n, room = had + 64;
            SIZED(&m, bin, room);
            bin.n = LLVMFuzzerMutate(bin.p, had, room);
            break;
        }
        default: {
            const size_t had = text.n, room = had + 256;
            SIZED(&m, text, room);
            text.n = LLVMFuzzerMutate(text.p, had, room);
            if (!text.n) PUSH(&m, text, ' ');
        }
    }
    while (text.n % 4) PUSH(&m, text, ' ');
    while (bin.n % 4) PUSH(&m, bin, 0);
    bytes_put(&m, &out, "glTF", 4);
    bytes_u32(&m, &out, 2);
    bytes_u32(&m, &out, (uint32_t)(28 + text.n + bin.n));
    bytes_u32(&m, &out, (uint32_t)text.n);
    bytes_put(&m, &out, "JSON", 4);
    bytes_put(&m, &out, text.p, text.n);
    bytes_u32(&m, &out, (uint32_t)bin.n);
    bytes_put(&m, &out, "BIN", 4);
    bytes_put(&m, &out, bin.p, bin.n);
    n = out.n <= most_ ? out.n : 0;
    copy(p, out.p, n);
    mem_close(&m);
    return n ? n : LLVMFuzzerMutate(p, 28, most_);
}
