// Numbers as text: the shortest digits that read back the same, the nearest of those (Raffaello Giulietti's Schubfach).
#include "file/json.h"
#include "file/pow10.h"

__extension__ typedef unsigned __int128 U128;

/// The digits of a number and the power of ten of the last.
typedef struct { uint64_t digits; int exp; } Dec;

static uint64_t high_odd(const uint64_t g[2], uint64_t c) {
    U128 low = (U128)g[1] * c, high = (U128)g[0] * c + (uint64_t)(low >> 64);
    return (uint64_t)(high >> 64) | ((uint64_t)high > 1);
}
static uint64_t high_odd32(uint64_t g, uint32_t c) {
    U128 x = (U128)g * c;
    return (uint64_t)(x >> 64) | ((uint32_t)(x >> 32) > 1);
}

/// `c * 2^q`; `closer`: the number below is half as far as the one above.
static Dec shortest(uint64_t c, int q, bool closer, bool wide) {
    int k = (q * 1262611 - (closer ? 524031 : 0)) >> 22, h = q + ((-k * 1741647) >> 19) + 1;
    if (-k < POW10_FIRST || -k > POW10_LAST) give_up("a number past its table");
    const uint64_t *g = POW10[-k - POW10_FIRST];
    uint64_t v[3] = {4 * c - 2 + closer, 4 * c, 4 * c + 2};
    for (int i = 0; i < 3; i++) v[i] = wide ? high_odd(g, v[i] << h) : high_odd32(g[0] + (g[1] != 0), (uint32_t)(v[i] << h));
    uint64_t odd = c & 1, low = v[0] + odd, high = v[2] - odd, s = v[1] / 4;
    if (s >= 10) {
        uint64_t t = s / 10;
        bool under = low <= 40 * t, over = 40 * t + 40 <= high;
        if (under != over) return (Dec){t + over, k + 1};
    }
    bool under = low <= 4 * s, over = 4 * s + 4 <= high;
    if (under != over) return (Dec){s + over, k};
    uint64_t mid = 4 * s + 2;
    return (Dec){s + (v[1] > mid || (v[1] == mid && (s & 1))), k};
}

static size_t text(bool minus, Dec d, int fixed_from, int fixed_to, char *to) {
    char *at = to;
    if (minus) *at++ = '-';
    if (!d.digits) { memcpy(at, "0.0", 3); return (size_t)(at + 3 - to); }
    char digit[20];
    int n = 0;
    while (d.digits % 10 == 0) { d.digits /= 10; d.exp++; }
    for (uint64_t x = d.digits; x; x /= 10) digit[19 - n++] = (char)('0' + x % 10);
    const char *first = digit + 20 - n;
    int e = d.exp + n - 1;   // of the first digit
    if (e < fixed_from || e > fixed_to) {
        *at++ = *first;
        if (n > 1) { *at++ = '.'; memcpy(at, first + 1, (size_t)(n - 1)); at += n - 1; }
        *at++ = 'e';
        *at++ = e < 0 ? '-' : '+';
        unsigned p = (unsigned)(e < 0 ? -e : e);
        if (p >= 100) *at++ = (char)('0' + p / 100);
        if (p >= 10) *at++ = (char)('0' + p / 10 % 10);
        *at++ = (char)('0' + p % 10);
    } else if (e < 0) {
        *at++ = '0';
        *at++ = '.';
        for (int i = -1; i > e; i--) *at++ = '0';
        memcpy(at, first, (size_t)n);
        at += n;
    } else {
        for (int i = 0; i <= e; i++) *at++ = i < n ? first[i] : '0';
        *at++ = '.';
        if (n <= e + 1) *at++ = '0';
        for (int i = e + 1; i < n; i++) *at++ = first[i];
    }
    return (size_t)(at - to);
}

size_t real_text(double x, char to[REAL_ROOM]) {
    uint64_t b;
    memcpy(&b, &x, 8);
    uint64_t c = b & ((1ull << 52) - 1);
    int e = (int)(b >> 52 & 2047);
    Dec d = {0, 0};
    if (e) d = shortest(c | 1ull << 52, e - 1075, !c && e > 1, true);
    else if (c) d = shortest(c, -1074, false, true);
    return text(b >> 63, d, -5, 15, to);
}
size_t real32_text(float x, char to[REAL_ROOM]) {
    uint32_t b;
    memcpy(&b, &x, 4);
    uint32_t c = b & ((1u << 23) - 1);
    int e = (int)(b >> 23 & 255);
    Dec d = {0, 0};
    if (e) d = shortest(c | 1u << 23, e - 150, !c && e > 1, false);
    else if (c) d = shortest(c, -149, false, false);
    return text(b >> 31, d, -6, 12, to);
}
