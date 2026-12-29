// For targets whose bytes are a text: now and then a number or a word of it becomes an odd one, which bytes changed by themselves hardly ever do.
#pragma once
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
#ifndef OWN_CHANGES         // a target that says itself how its bytes are changed
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most, unsigned seed) { return text_changed(p, n, most, seed); }
#endif
