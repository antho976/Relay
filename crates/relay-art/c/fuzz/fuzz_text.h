// For targets whose bytes are a text: now and then a number or a word of it becomes an odd one, which bytes changed by themselves hardly ever do.
#pragma once
#include <stdio.h>
#include <string.h>
#include "fuzz/fuzz.h"
#if __has_attribute(weak)
__attribute__((weak)) size_t LLVMFuzzerMutate(uint8_t *p, size_t n, size_t most);        // not there when a find is played
#endif
static bool part_of_word(uint8_t c) { return (c >= '0' && c <= '9') || c == '.' || c == '_' || ((c | 32) >= 'a' && (c | 32) <= 'z'); }
/// One word or number of it becomes another of `odd`; what no such change fits is changed as libFuzzer does it.
static size_t text_odd(uint8_t *p, size_t n, size_t most, unsigned seed, const char *const *odd, size_t many) {
    if (!n) return LLVMFuzzerMutate(p, n, most);
    size_t from = seed % n;
    while (from && !part_of_word(p[from])) from--;
    while (from && part_of_word(p[from - 1])) from--;
    size_t to = from;
    while (to < n && part_of_word(p[to])) to++;
    const char *with = odd[seed / n % many];
    size_t k = strlen(with);
    if (n - (to - from) + k > most) return LLVMFuzzerMutate(p, n, most);
    memmove(p + from + k, p + to, n - to);
    memcpy(p + from, with, k);
    return n - (to - from) + k;
}
static const char *const TEXT_ODD[] = {"0", "-0.0", "-1", "1", "2", "3", ".5", "1e-9", "1e-300", "1e300", "1e18", "1e9", "4294967295", "4294967296", "2147483647", "2147483648", "-2147483649", "9223372036854775807", "9223372036854775808", "65535", "65536",
        "100000", "float(\"nan\")", "float(\"inf\")", "-float(\"inf\")", "None", "True", "[]", "()", "{}", "\"\"", "\"x\"", "(0, 0, 0)", "(1, 1, 1)", "[0] * 100000", "[(0, 0, 0)] * 3", "(0, 0)"};
static inline size_t text_changed(uint8_t *p, size_t n, size_t most, unsigned seed) { return seed % 3 ? LLVMFuzzerMutate(p, n, most) : text_odd(p, n, most, seed / 3, TEXT_ODD, sizeof TEXT_ODD / sizeof *TEXT_ODD); }
/// A text of calls that is well stays one far more often than by the above: a number becomes one beside it or an odd one, a word another word of the text or of
/// `words`, an option goes, a line comes twice. For targets that make something of it, whose every run is dear.
static inline size_t text_said(uint8_t *p, size_t n, size_t most, unsigned seed, const char *const *words, size_t many) {
    static const char *const NUMBERS[] = {"0", "-1", "1", "2", "3", ".5", ".1", ".01", "-.5", "7", "12", "90", "180", "-360", "1e-6", "1e6", "1e9", "1e-30", "64", "255", "1000", "4096", "65536", "1e300", "-1e9", "2147483648", "None", "True", "\"\"", "()", "[]"};
    static uint8_t own[1 << 16];
    unsigned dice = seed * 2654435761u + 77u;
#define DICE(k) ((dice = dice * 1664525u + 1013904223u) >> 8) % (unsigned)(k)
    if (!n || n > sizeof own || seed % 8 == 0) return text_changed(p, n, most, seed / 8);
    const unsigned how = DICE(8);
    size_t from = DICE(n), left = n;
#define NEXT(is) do { while (left && !(is)) { from = from + 1 == n ? 0 : from + 1; left--; } if (!left) return text_changed(p, n, most, seed / 8); } while (0)
    size_t to; const char *with; char near[32];
    if (how < 4) {                                                          // a number, whole
        NEXT(p[from] >= '0' && p[from] <= '9' && (!from || !part_of_word(p[from - 1]) || (p[from - 1] >= '0' && p[from - 1] <= '9') || p[from - 1] == '.'));
        while (from && (p[from - 1] == '.' || (p[from - 1] >= '0' && p[from - 1] <= '9'))) from--;
        for (to = from; to < n && part_of_word(p[to]); to++) {}
        double x = 0.;
        if (to - from < sizeof near) { memcpy(near, p + from, to - from); near[to - from] = 0; x = strtod(near, NULL); }
        static const double BY[] = {-1., 2., .5, 10., .1, 1.1, .9, 3., 0.7, 100.};
        x = how == 0 ? x + (DICE(2) ? 1. : -1.) : x * BY[DICE(10)];
        snprintf(near, sizeof near, "%.4g", x);
        with = how == 3 ? NUMBERS[DICE(sizeof NUMBERS / sizeof *NUMBERS)] : near;
    } else if (how < 6) {                                                   // a word in quotes, for one of the text's own or of those that are given
        size_t a[2], b[2];
        for (int i = 0; i < 2; i++) {
            from = DICE(n); left = n;
            NEXT(p[from] == '"');
            for (to = from + 1; to < n && p[to] != '"' && p[to] != '\n'; to++) {}
            a[i] = from; b[i] = to < n ? to + 1 : n;
        }
        from = a[0]; to = b[0];
        if (many && DICE(3)) with = words[DICE(many)];
        else { memcpy(own, p + a[1], b[1] - a[1]); own[b[1] - a[1]] = 0; with = (const char *)own; }
    } else if (how == 6) {                                                  // an option with what it is given
        NEXT(p[from] == ',');
        int deep = 0;
        for (to = from + 1; to < n && (deep || (p[to] != ',' && p[to] != ')')) && p[to] != '\n'; to++) deep += (p[to] == '(' || p[to] == '[' || p[to] == '{') - (p[to] == ')' || p[to] == ']' || p[to] == '}');
        with = "";
    } else {                                                                // one line, or one call of a row, again behind itself
        while (from && p[from - 1] != '\n') from--;
        for (to = from; to < n && p[to] != '\n'; to++) {}
        if (to - from + 2 > sizeof own || n + to - from + 1 > most) return n;
        own[0] = '\n'; memcpy(own + 1, p + from, to - from); own[to - from + 1] = 0;
        with = (const char *)own; from = to;
    }
#undef NEXT
#undef DICE
    const size_t k = strlen(with);
    if (n - (to - from) + k > most) return n;
    memmove(p + from + k, p + to, n - to);
    memcpy(p + from, with, k);
    return n - (to - from) + k;
}
#ifndef OWN_CHANGES         // a target that says itself how its bytes are changed
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most, unsigned seed) { return text_changed(p, n, most, seed); }
#endif
