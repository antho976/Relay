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
    // One digit less, if a number that short lies within; else the nearest of the two either side. Both are worked out and one is
    // picked without a jump: which it is changes from number to number.
    uint64_t t = s / 10, mid = 4 * s + 2;
    bool under = low <= 40 * t, over = 40 * t + 40 <= high, brief = (s >= 10) & (under != over);
    bool near_under = low <= 4 * s, near_over = 4 * s + 4 <= high, differ = near_under != near_over, up = (differ & near_over) | ((near_under == near_over) & ((v[1] > mid) | ((v[1] == mid) & (s & 1))));
    uint64_t one = t + over, two = s + up, mask = -(uint64_t)brief;
    return (Dec){(one & mask) | (two & ~mask), k + brief};
}

/// Eight digits as eight bytes, the first the lowest: by halves, quarters and eighths, all at once.
static uint64_t eight(uint32_t x) {
    uint64_t v = x / 10000 | (uint64_t)(x % 10000) << 32;
    uint64_t t = v * 10486 >> 20 & 0x7F0000007Fu;
    v = t | (v - t * 100) << 16;
    t = v * 103 >> 10 & 0x000F000F000F000Fu;
    return t | (v - t * 10) << 8;
}

static size_t text(bool minus, Dec d, int fixed_from, int fixed_to, char to[REAL_ROOM]) {
    // Written with room to spare, by whole registers: how long a number is changes from one to the next, and a loop that has to
    // guess it is slow.
    char *at = to;
    *at = '-';
    at += minus;
    if (!d.digits) { memcpy(at, "0.0", 3); return 3 + (size_t)minus; }
    char digit[48];
    memset(digit, '0', sizeof digit);
    uint32_t low = (uint32_t)(d.digits % 100000000), top = (uint32_t)(d.digits / 100000000 / 100000000);
    uint64_t half[2] = {eight((uint32_t)(d.digits / 100000000 % 100000000)), eight(low)}, zeros = 0x3030303030303030u;
    // The first and the last that is not 0, of 17.
    size_t from = top ? 0 : half[0] ? 1 + (size_t)__builtin_ctzll(half[0]) / 8 : 9 + (size_t)__builtin_ctzll(half[1]) / 8;
    size_t last = half[1] ? 16 - (size_t)__builtin_clzll(half[1]) / 8 : half[0] ? 8 - (size_t)__builtin_clzll(half[0]) / 8 : 0;
    digit[0] = (char)('0' + top);
    half[0] |= zeros;
    half[1] |= zeros;
    memcpy(digit + 1, half, 16);
    const char *first = digit + from;
    int n = (int)(last - from) + 1, e = d.exp + 16 - (int)from;   // how many digits, and the power of the first
    if (e < fixed_from || e > fixed_to) {
        *at++ = *first;
        if (n > 1) { *at = '.'; memcpy(at + 1, first + 1, 16); at += n; }
        *at++ = 'e';
        *at++ = e < 0 ? '-' : '+';
        unsigned p = (unsigned)(e < 0 ? -e : e);
        if (p >= 100) *at++ = (char)('0' + p / 100);
        if (p >= 10) *at++ = (char)('0' + p / 10 % 10);
        *at++ = (char)('0' + p % 10);
    } else if (e < 0) {
        memcpy(at, "0.000000", 8);
        at += 1 - e;
        memcpy(at, first, 17);
        at += n;
    } else {
        memcpy(at, first, 16);
        at += e + 1;
        *at++ = '.';
        memcpy(at, first + e + 1, 16);
        at += n > e + 1 ? n - e - 1 : 1;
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
