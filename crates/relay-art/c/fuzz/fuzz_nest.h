// For targets that read JSON: a number of the text becomes an odd one, or a list or an object of it goes, comes twice or stands where another
// stood, so that what comes of it is still JSON. Bytes changed by themselves break it nearly every time.
#pragma once
#include <stdio.h>
#include "fuzz/fuzz.h"
#include "file/bytes.h"

static uint32_t nest_next(unsigned *seed) { *seed = *seed * 1664525u + 1013904223u; return *seed >> 8; }
static bool nest_digit(uint8_t c) { return (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '+' || c == 'e' || c == 'E'; }
/// `to` in place of `n` bytes from `at` on.
static void nest_put(Mem *m, Bytes *t, size_t at, size_t n, const void *to, size_t many) {
    Bytes o = {0};
    bytes_put(m, &o, t->p, at);
    bytes_put(m, &o, to, many);
    bytes_put(m, &o, t->p + at + n, t->n - at - n);
    *t = o;
}
/// A number of the text, the first from some place on, becomes another: an odd one, one beside it, or one that stands elsewhere.
static void nest_number(Mem *m, Bytes *t, unsigned *seed) {
    size_t at[2], end[2];
    for (int i = 0; i < 2; i++) {
        size_t a = nest_next(seed) % t->n, left = t->n;
        while (left && !(t->p[a] >= '0' && t->p[a] <= '9')) { a = a + 1 == t->n ? 0 : a + 1; left--; }
        if (!left) return;
        while (a && nest_digit(t->p[a - 1])) a--;
        at[i] = end[i] = a;
        while (end[i] < t->n && nest_digit(t->p[end[i]])) end[i]++;
    }
    static const char *const ODD[] = {"0", "1", "2", "3", "4", "7", "16", "255", "256", "65535", "65536", "5120", "5121", "5122", "5123", "5125", "5126", "16777217", "2147483648", "4294967295", "4294967296", "18446744073709551615", "-1", "0.5", "1e-40", "1e30", "1e39", "1e300"};
    char near[32];
    const char *to = near;
    if (nest_next(seed) % 3 == 0) { nest_put(m, t, at[0], end[0] - at[0], t->p + at[1], end[1] - at[1]); return; }
    if (nest_next(seed) % 3 == 0) {
        long x = 0;
        for (size_t i = at[0]; i < end[0] && x < 1000000000 && t->p[i] >= '0' && t->p[i] <= '9'; i++) x = x * 10 + (t->p[i] - '0');
        snprintf(near, sizeof near, "%ld", x + (nest_next(seed) % 2 ? 1 : -1) * (long)(1 + nest_next(seed) % 4));
    } else to = ODD[nest_next(seed) % (sizeof ODD / sizeof *ODD)];
    nest_put(m, t, at[0], end[0] - at[0], to, strlen(to));
}
/// A list or an object of the text, brackets and all: where it begins; `end`: past it. 0 of none.
static size_t nest_thing(const Bytes *t, unsigned *seed, size_t *end) {
    size_t a = nest_next(seed) % t->n, left = t->n, deep = 0;
    while (left && t->p[a] != '{' && t->p[a] != '[') { a = a + 1 == t->n ? 0 : a + 1; left--; }
    *end = a;
    if (!left) return 0;
    do { deep += t->p[*end] == '{' || t->p[*end] == '['; deep -= t->p[*end] == '}' || t->p[*end] == ']'; ++*end; } while (deep && *end < t->n);
    return a;
}
/// One of them goes, comes twice, or stands where another stood.
static void nest_moved(Mem *m, Bytes *t, unsigned *seed) {
    size_t to, end, a = nest_thing(t, seed, &end);
    if (!a) return;
    Bytes it = {0};
    bytes_put(m, &it, t->p + a, end - a);
    switch (nest_next(seed) % 4) {
        case 0: nest_put(m, t, a, end - a, "[]", 2); break;
        case 1: {
            PUSH(m, it, ',');
            for (unsigned many = 1 + nest_next(seed) % 3; many; many--) nest_put(m, t, a, 0, it.p, it.n);
            break;
        }
        default: { size_t b = nest_thing(t, seed, &to); if (b) nest_put(m, t, b, to - b, it.p, it.n); }
    }
}
