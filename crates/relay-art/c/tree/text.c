// Texts and numbers as the Rust prints them (tree.h).
#define _GNU_SOURCE
#include "tree/tree.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "star/in.h"

const char *jot_word_of(Mem *m, Text t) { size_t cap = 0; char *p = mem_grow(m, NULL, &cap, t.n + 1, 1); copy(p, t.p, t.n); return p; }
bool jot_starts(Text t, const char *with) { size_t n = strlen(with); return t.n >= n && !memcmp(t.p, with, n); }
bool jot_ends(Text t, const char *with) { size_t n = strlen(with); return t.n >= n && !memcmp(t.p + t.n - n, with, n); }
size_t jot_find(Text in, const char *what) {
    size_t n = strlen(what);
    if (!n) return 0;
    if (in.n < n) return SIZE_MAX;
    const char *at = memmem(in.p, in.n, what, n);
    return at ? (size_t)(at - in.p) : SIZE_MAX;
}
uint32_t jot_letter(Text t, size_t at, size_t *n) {
    size_t left = t.n - at, good = 1;
    uint8_t c = (uint8_t)t.p[at];
    if (c >= 0x80) { good = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC2 ? 2 : 0; if (!good || good > left || utf8_good((const uint8_t *)t.p + at, good) != good) { *n = 1; return 0xFFFD; } }
    *n = good;
    if (good == 1) return c;
    uint32_t x = c & (0x7Fu >> good);
    for (size_t i = 1; i < good; i++) x = x << 6 | ((uint8_t)t.p[at + i] & 0x3Fu);
    return x;
}
bool jot_white(uint32_t c) {
    return (c >= 9 && c <= 13) || c == 32 || c == 0x85 || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}
Text jot_trim(Text t) {
    size_t n;
    while (t.n && jot_white(jot_letter(t, 0, &n))) { t.p += n; t.n -= n; }
    while (t.n) {
        size_t at = t.n - 1;
        while (at && t.n - at < 4 && ((uint8_t)t.p[at] & 0xC0) == 0x80) at--;
        if (!jot_white(jot_letter(t, at, &n)) || at + n != t.n) break;
        t.n = at;
    }
    return t;
}

/// Digits that `real_text` wrote, set out anew: `debug` as `{:?}` has them, else as `{}`.
static const char *laid(Mem *m, const char *from, size_t n, bool debug, double size) {
    char digits[40], out[420];
    size_t many = 0, at = 0, w = 0;
    int point = 0, by = 0;
    bool minus = n && from[0] == '-', seen = false;
    for (at = minus; at < n && from[at] != 'e'; at++) { if (from[at] == '.') { seen = true; continue; } if (many < sizeof digits) digits[many++] = from[at]; if (!seen) point++; }
    // Up to `n` and no further: what is there has no zero at its end.
    if (at++ < n) {
        const bool less = at < n && from[at] == '-';
        for (at += less || (at < n && from[at] == '+'); at < n; at++) by = by * 10 + (from[at] - '0');
        if (less) by = -by;
    }
    point += by;
    size_t skip = 0;
    while (skip + 1 < many && digits[skip] == '0') { skip++; point--; }
    while (many > skip + 1 && digits[many - 1] == '0') many--;
    const char *d = digits + skip;
    many -= skip;
    if (minus) out[w++] = '-';
    if (many == 1 && d[0] == '0') { out[w++] = '0'; if (debug) { out[w++] = '.'; out[w++] = '0'; } return jot_word_of(m, (Text){out, w}); }
    if (debug && (size >= 1e16 || size < 1e-4)) {
        out[w++] = d[0];
        if (many > 1) { out[w++] = '.'; copy(out + w, d + 1, many - 1); w += many - 1; }
        w += (size_t)snprintf(out + w, 12, "e%d", point - 1);
        return jot_word_of(m, (Text){out, w});
    }
    if (point <= 0) { out[w++] = '0'; out[w++] = '.'; for (int i = point; i < 0; i++) out[w++] = '0'; }
    for (int i = 0; i < (int)many; i++) { if (i == point && i > 0) out[w++] = '.'; out[w++] = d[i]; }
    for (int i = (int)many; i < point; i++) out[w++] = '0';
    if (debug && point >= (int)many) { out[w++] = '.'; out[w++] = '0'; }
    return jot_word_of(m, (Text){out, w});
}
static const char *no_number(double x) { return x != x ? "NaN" : x > 0. ? "inf" : "-inf"; }
static const char *of32(Mem *m, float x, bool debug) { char t[REAL_ROOM]; if (!isfinite(x)) return no_number((double)x); size_t n = real32_text(x, t); return laid(m, t, n, debug, fabs((double)x)); }
static const char *of64(Mem *m, double x, bool debug) { char t[REAL_ROOM]; if (!isfinite(x)) return no_number(x); size_t n = real_text(x, t); return laid(m, t, n, debug, fabs(x)); }
const char *jot_f32(Mem *m, float x) { return of32(m, x, false); }
const char *jot_d32(Mem *m, float x) {
    // Where `{:?}` changes to an exponent is said in an f32 of its own.
    char t[REAL_ROOM];
    if (!isfinite(x)) return no_number((double)x);
    size_t n = real32_text(x, t);
    float size = fabsf(x);
    return laid(m, t, n, true, size >= 1e16f ? 1e16 : size != 0.f && size < 1e-4f ? 0. : 1.);
}
const char *jot_r64(Mem *m, double x) { return of64(m, x, false); }
const char *jot_d64(Mem *m, double x) { return of64(m, x, true); }
const char *jot_d32s(Mem *m, const float *p, size_t n) {
    Bytes b = {0};
    bytes_put(m, &b, "[", 1);
    for (size_t i = 0; i < n; i++) { const char *t = jot_d32(m, p[i]); if (i) bytes_put(m, &b, ", ", 2); bytes_put(m, &b, t, strlen(t)); }
    bytes_put(m, &b, "]", 2);
    return (const char *)b.p;
}
const char *jot_fix(Mem *m, double x, int digits) { return isfinite(x) ? jot_fmt(m, "%.*f", digits, x) : no_number(x); }
const char *jot_quoted(Mem *m, Text t) {
    Bytes b = {0};
    bytes_put(m, &b, "\"", 1);
    for (size_t at = 0, n; at < t.n; at += n) {
        uint32_t c = jot_letter(t, at, &n);
        const char *how = c == '"' ? "\\\"" : c == '\\' ? "\\\\" : c == '\n' ? "\\n" : c == '\r' ? "\\r" : c == '\t' ? "\\t" : c == 0 ? "\\0" : c != '\'' && star_escaped(c) ? jot_fmt(m, "\\u{%x}", c) : NULL;
        if (how) bytes_put(m, &b, how, strlen(how)); else bytes_put(m, &b, t.p + at, n);
    }
    bytes_put(m, &b, "\"", 2);
    return (const char *)b.p;
}
