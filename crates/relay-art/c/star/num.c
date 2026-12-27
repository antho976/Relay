// The numbers: whole ones of any size and those with a point, how they are read and how they print.
#include <stdio.h>
#include <stdlib.h>
#include <float.h>
#include "star/in.h"

// ---- whole numbers of any size: 32 bits a place, the lowest first
typedef struct { bool minus; size_t n; const uint32_t *at; uint32_t own[2]; } Whole;
static void whole(Val v, Whole *w) {
    if (v.kind == V_BIG) { *w = (Whole){.minus = v.big->minus, .n = v.big->n, .at = v.big->at}; return; }
    uint64_t u = v.i < 0 ? 0 - (uint64_t)v.i : (uint64_t)v.i;
    w->minus = v.i < 0; w->own[0] = (uint32_t)u; w->own[1] = (uint32_t)(u >> 32);
    w->n = u >> 32 ? 2 : u ? 1 : 0;
    w->at = w->own;
}
Val num_big(Star *s, bool minus, const uint32_t *at, size_t n) {
    while (n && !at[n - 1]) n--;
    if (n <= 2) {
        uint64_t u = (n > 0 ? at[0] : 0) | (n > 1 ? (uint64_t)at[1] << 32 : 0);
        if (u <= INT64_MAX) return star_int(minus ? -(int64_t)u : (int64_t)u);
        if (minus && u == (uint64_t)1 << 63) return star_int(INT64_MIN);
    }
    if (!star_in_afford(s, n, 4)) return WRONG;
    Big *b = star_in_room(s, sizeof *b + n * 4);
    b->minus = minus; b->n = n;
    memcpy(b->at, at, n * 4);
    return val_of(V_BIG, b);
}
static uint32_t *places(Star *s, size_t n) { return star_in_afford(s, n + 1, 4) ? star_in_room(s, (n + 1) * 4) : NULL; }
static int size_cmp(const uint32_t *a, size_t n, const uint32_t *b, size_t m) {
    if (n != m) return n < m ? -1 : 1;
    for (size_t i = n; i-- > 0;) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return 0;
}
static Val whole_add(Star *s, const Whole *a, const Whole *b, bool minus_b) {
    bool bm = b->minus != minus_b;
    size_t n = a->n > b->n ? a->n : b->n;
    uint32_t *o = places(s, n + 1);
    if (!o || !star_in_tock(s, 1 + n / 16)) return WRONG;
    if (a->minus == bm) {
        uint64_t c = 0;
        for (size_t i = 0; i < n; i++) {
            c += (uint64_t)(i < a->n ? a->at[i] : 0) + (i < b->n ? b->at[i] : 0);
            o[i] = (uint32_t)c; c >>= 32;
        }
        o[n] = (uint32_t)c;
        return num_big(s, a->minus, o, n + 1);
    }
    bool turn = size_cmp(a->at, a->n, b->at, b->n) < 0;
    const Whole *x = turn ? b : a, *y = turn ? a : b;
    int64_t c = 0;
    for (size_t i = 0; i < n; i++) {
        c += (int64_t)(i < x->n ? x->at[i] : 0) - (i < y->n ? y->at[i] : 0);
        o[i] = (uint32_t)c; c >>= 32;
    }
    return num_big(s, turn ? bm : a->minus, o, n);
}
static Val whole_mul(Star *s, const Whole *a, const Whole *b) {
    uint32_t *o = places(s, a->n + b->n);
    if (!o) return WRONG;
    for (size_t i = 0; i < a->n; i++) {
        uint64_t c = 0;
        if (!star_in_tock(s, 1 + b->n / 16)) return WRONG;
        for (size_t j = 0; j < b->n; j++) {
            c += (uint64_t)a->at[i] * b->at[j] + o[i + j];
            o[i + j] = (uint32_t)c; c >>= 32;
        }
        o[i + b->n] = (uint32_t)c;
    }
    return num_big(s, a->minus != b->minus, o, a->n + b->n);
}
/// Long division of sizes; `r` has a->n + 1 places, `q` a->n. False: told.
static bool size_div(Star *s, const Whole *a, const Whole *b, uint32_t *q, uint32_t *r) {
    size_t n = b->n;
    if (a->n < n) { memcpy(r, a->at, a->n * 4); return true; }
    if (n == 1) {
        uint64_t c = 0;
        for (size_t i = a->n; i-- > 0;) { c = c << 32 | a->at[i]; q[i] = (uint32_t)(c / b->at[0]); c %= b->at[0]; }
        r[0] = (uint32_t)c;
        return star_in_tock(s, 1 + a->n / 16);
    }
    // Both moved up until the highest bit of the divisor is set: then a guess from two places is at most two too high.
    int up = __builtin_clz(b->at[n - 1]);
    uint32_t *d = places(s, n);
    if (!d) return false;
    for (size_t i = n; i-- > 0;) d[i] = b->at[i] << up | (up && i ? b->at[i - 1] >> (32 - up) : 0);
    r[a->n] = up ? a->at[a->n - 1] >> (32 - up) : 0;
    for (size_t i = a->n; i-- > 0;) r[i] = a->at[i] << up | (up && i ? a->at[i - 1] >> (32 - up) : 0);
    for (size_t j = a->n - n + 1; j-- > 0;) {
        if (!star_in_tock(s, 1 + n / 16)) return false;
        uint64_t top = (uint64_t)r[j + n] << 32 | r[j + n - 1], g = top / d[n - 1], left = top % d[n - 1];
        while (g >> 32 || g * d[n - 2] > (left << 32 | r[j + n - 2])) {
            g--; left += d[n - 1];
            if (left >> 32) break;
        }
        int64_t c = 0; uint64_t carry = 0;
        for (size_t i = 0; i < n; i++) {
            carry += g * d[i];
            c += (int64_t)r[i + j] - (int64_t)(uint32_t)carry;
            r[i + j] = (uint32_t)c; c >>= 32; carry >>= 32;
        }
        c += (int64_t)r[j + n] - (int64_t)carry;
        r[j + n] = (uint32_t)c;
        if (c < 0) {                             // one too high after all
            uint64_t k = 0;
            g--;
            for (size_t i = 0; i < n; i++) { k += (uint64_t)r[i + j] + d[i]; r[i + j] = (uint32_t)k; k >>= 32; }
            r[j + n] += (uint32_t)k;
        }
        q[j] = (uint32_t)g;
    }
    for (size_t i = 0; i < n; i++) r[i] = r[i] >> up | (up ? (uint32_t)((uint64_t)r[i + 1] << (32 - up)) : 0);
    for (size_t i = n; i <= a->n; i++) r[i] = 0;
    return true;
}
static Val whole_div(Star *s, const Whole *a, const Whole *b, bool rest) {
    uint32_t *q = places(s, a->n), *r = places(s, a->n + 1);
    if (!q || !r || !size_div(s, a, b, q, r)) return WRONG;
    Val over = num_big(s, a->minus, r, a->n + 1);
    bool none = over.kind == V_INT && over.i == 0;
    if (wrong(over) || (rest && none)) return over;
    if (rest) return a->minus != b->minus ? num_op(s, OP_ADD, over, num_big(s, b->minus, b->at, b->n)) : over;
    Val v = num_big(s, a->minus != b->minus, q, a->n);
    return wrong(v) || none || a->minus == b->minus ? v : num_op(s, OP_SUB, v, star_int(1));
}
/// One place of a number as if it went on for ever in two's complement.
static uint32_t twos(const Whole *w, size_t i, uint64_t *carry) {
    uint32_t v = i < w->n ? w->at[i] : 0;
    if (!w->minus) return v;
    *carry += (uint32_t)~v;
    v = (uint32_t)*carry; *carry >>= 32;
    return v;
}
static Val whole_bits(Star *s, uint32_t op, const Whole *a, const Whole *b) {
    size_t n = (a->n > b->n ? a->n : b->n) + 1;
    uint32_t *o = places(s, n);
    uint64_t ca = 1, cb = 1;
    if (!o || !star_in_tock(s, 1 + n / 16)) return WRONG;
    for (size_t i = 0; i < n; i++) {
        uint32_t x = twos(a, i, &ca), y = twos(b, i, &cb);
        o[i] = op == OP_BAND ? x & y : op == OP_BOR ? x | y : x ^ y;
    }
    bool minus = o[n - 1] >> 31;
    if (minus) { uint64_t c = 1; for (size_t i = 0; i < n; i++) { c += (uint32_t)~o[i]; o[i] = (uint32_t)c; c >>= 32; } }
    return num_big(s, minus, o, n);
}
static Val whole_up(Star *s, const Whole *a, uint32_t by) {
    size_t far = by / 32, n = a->n + far + 1;
    uint32_t *o = places(s, n), k = by % 32;
    if (!o || !star_in_tock(s, 1 + n / 16)) return WRONG;
    for (size_t i = 0; i < a->n; i++) {
        o[i + far] |= a->at[i] << k;
        if (k) o[i + far + 1] = a->at[i] >> (32 - k);
    }
    return num_big(s, a->minus, o, n);
}
static Val whole_down(Star *s, const Whole *a, uint64_t by) {
    if (by / 32 >= a->n) return star_int(a->minus ? -1 : 0);
    size_t far = (size_t)(by / 32), n = a->n - far;
    uint32_t *o = places(s, n), k = (uint32_t)(by % 32);
    if (!o || !star_in_tock(s, 1 + n / 16)) return WRONG;
    bool lost = false;
    for (size_t i = 0; i < far; i++) lost |= a->at[i] != 0;
    if (k) lost |= (a->at[far] & (((uint32_t)1 << k) - 1)) != 0;
    for (size_t i = 0; i < n; i++) o[i] = a->at[i + far] >> k | (k && i + 1 < n ? a->at[i + far + 1] << (32 - k) : 0);
    Val v = num_big(s, a->minus, o, n);
    return !wrong(v) && a->minus && lost ? num_op(s, OP_SUB, v, star_int(1)) : v;      // down, not towards zero
}

// ---- to and from numbers with a point
double big_num(const Big *b) {
    size_t n = b->n;
    int k = __builtin_clz(b->at[n - 1]);
    uint64_t top = 0; bool more = false;
    for (size_t i = 0; i < 3 && i < n; i++) {
        uint32_t v = b->at[n - 1 - i];
        if (i == 0) top = (uint64_t)v << 32;
        else if (i == 1) { top = (top | v) << k; }
        else { top |= k ? v >> (32 - k) : 0; more |= (uint32_t)((uint64_t)v << k) != 0; }
    }
    if (n == 1) top <<= k;
    for (size_t i = 0; i + 3 < n && !more; i++) more |= b->at[i] != 0;
    int64_t bits = (int64_t)n * 32 - k;
    double d = bits > 1100 ? (double)INFINITY : ldexp((double)(top | more), (int)(bits - 64));
    return b->minus ? -d : d;
}
bool num_of(Val v, double *d) {
    switch (v.kind) {
        case V_INT: *d = (double)v.i; return true;
        case V_NUM: *d = v.d; return true;
        case V_BIG: *d = big_num(v.big); return true;
        default: return false;
    }
}
bool num_32(double d, int32_t *i) {
    if (!(d >= -2147483648. && d <= 2147483647.) || floor(d) != d) return false;
    *i = (int32_t)d;
    return true;
}
Val num_whole(Star *s, double d) {
    if (!isfinite(d)) return UNSET;
    d = trunc(d);
    if (d >= -9e18 && d <= 9e18) return star_int((int64_t)d);
    int e;
    double m = frexp(fabs(d), &e);                                       // e is 64 at least
    uint64_t u = (uint64_t)ldexp(m, 53);
    uint32_t at[2] = {(uint32_t)u, (uint32_t)(u >> 32)};
    Whole w = {.minus = d < 0., .n = 2, .at = at};
    return whole_up(s, &w, (uint32_t)(e - 53));
}
Val num_read(Star *s, Text t, uint32_t base) {
    uint32_t *o = NULL; size_t n = 0, cap = t.n / 6 + 2;
    uint64_t small = 0; size_t i = 0;
    if (!t.n || t.p[0] == '_') return UNSET;
    for (; i < t.n; i++) {
        char c = t.p[i];
        if (c == '_') continue;
        uint32_t v = c >= '0' && c <= '9' ? (uint32_t)(c - '0') : c >= 'a' && c <= 'z' ? (uint32_t)(c - 'a') + 10 : c >= 'A' && c <= 'Z' ? (uint32_t)(c - 'A') + 10 : 99;
        if (v >= base) return UNSET;
        if (!o && small < (uint64_t)1 << 56) { small = small * base + v; continue; }
        if (!o) {
            o = places(s, cap);
            if (!o) return WRONG;
            o[0] = (uint32_t)small; o[1] = (uint32_t)(small >> 32); n = 2;
        }
        // As many digits at once as one place holds.
        uint64_t mul = base, add = v;
        for (; i + 1 < t.n && mul * base <= UINT32_MAX; i++) {
            c = t.p[i + 1];
            if (c == '_') continue;
            v = c >= '0' && c <= '9' ? (uint32_t)(c - '0') : c >= 'a' && c <= 'z' ? (uint32_t)(c - 'a') + 10 : c >= 'A' && c <= 'Z' ? (uint32_t)(c - 'A') + 10 : 99;
            if (v >= base) return UNSET;
            mul *= base; add = add * base + v;
        }
        if (!star_in_tock(s, 1 + n / 16)) return WRONG;
        for (size_t k = 0; k < n; k++) { add += o[k] * mul; o[k] = (uint32_t)add; add >>= 32; }
        if (add) o[n++] = (uint32_t)add;
    }
    return o ? num_big(s, false, o, n) : star_int((int64_t)small);
}
bool read_num(Star *s, Text t, double *d) {
    // What Rust reads as an f64: strtod reads more, such as 0x10 and " 1".
    size_t i = 0, digits = 0;
    if (i < t.n && (t.p[i] == '+' || t.p[i] == '-')) i++;
    char word[9] = {0};
    if (t.n - i < 9) {
        for (size_t k = i; k < t.n; k++) word[k - i] = t.p[k] >= 'A' && t.p[k] <= 'Z' ? (char)(t.p[k] + 32) : t.p[k];
        if (!strcmp(word, "inf") || !strcmp(word, "infinity")) { *d = t.p[0] == '-' ? -(double)INFINITY : (double)INFINITY; return true; }
        if (!strcmp(word, "nan")) { *d = (double)NAN; return true; }
    }
    for (; i < t.n && t.p[i] >= '0' && t.p[i] <= '9'; i++) digits++;
    if (i < t.n && t.p[i] == '.') for (i++; i < t.n && t.p[i] >= '0' && t.p[i] <= '9'; i++) digits++;
    if (!digits) return false;
    if (i < t.n && (t.p[i] == 'e' || t.p[i] == 'E')) {
        i++;
        if (i < t.n && (t.p[i] == '+' || t.p[i] == '-')) i++;
        size_t from = i;
        while (i < t.n && t.p[i] >= '0' && t.p[i] <= '9') i++;
        if (i == from) return false;
    }
    if (i != t.n || !star_in_afford(s, t.n + 1, 1)) return false;
    char *z = star_in_room(s, t.n + 1);
    memcpy(z, t.p, t.n);
    *d = strtod(z, NULL);
    return true;
}

// ---- printing
/// The same for a number of everyday size, worked out in long doubles: ten times as fast. False where those are not exact enough to say.
static bool quickly(double d, char *out, size_t *n, int *e) {
#if LDBL_MANT_DIG >= 64
    static const long double TEN[] = {1e0L, 1e1L, 1e2L, 1e3L, 1e4L, 1e5L, 1e6L, 1e7L, 1e8L, 1e9L, 1e10L, 1e11L, 1e12L, 1e13L, 1e14L, 1e15L, 1e16L, 1e17L, 1e18L, 1e19L, 1e20L, 1e21L, 1e22L, 1e23L, 1e24L, 1e25L, 1e26L, 1e27L};
    int two;
    if (d == 0.) { out[0] = '0'; *n = 1; *e = 0; return true; }
    if (!(d >= 1e-9 && d < 1e16)) return false;
    bool edge = frexp(d, &two) == .5;                                   // numbers lie closer below a power of two
    int ten = (int)floor((two - 1) * 0.30102999566398120);
    if (ten + 1 >= 0 ? d >= (double)TEN[ten + 1] : (long double)d * TEN[-ten - 1] >= 1.L) ten++;
    int k = 16 - ten;
    if (k < 0 || k > 27) return false;
    long double all = d * TEN[k], half = ldexpl(TEN[k], two - 54);      // seventeen digits before the point, and how far off still reads back
    if (all < 1e16L || all >= 1e17L) return false;
    for (int less = 2; less >= 0; less--) {
        long double part = all / TEN[less], whole = rintl(part), off = fabsl(whole * TEN[less] - all);
        if (fabsl(fabsl(part - whole) - .5L) < .02L || (less && fabsl(off - half) < .02L)) return false;
        if (edge && less && off > half / 2.L - .02L) return false;
        if (less && off > half) continue;
        if (edge && !less) return false;
        char t[24]; size_t m = 0;
        for (uint64_t u = (uint64_t)whole; u; u /= 10) t[m++] = (char)('0' + u % 10);
        *e = ten + (int)m - (17 - less);
        for (size_t i = 0; i < m; i++) out[i] = t[m - 1 - i];
        while (m > 1 && out[m - 1] == '0') m--;
        *n = m;
        return true;
    }
#else
    (void)d; (void)out; (void)n; (void)e;
#endif
    return false;
}
/// The fewest digits that read back as the same number; the point stands after the first and *e places on.
static size_t shortest(double d, char *out, int *e) {
    char t[40]; size_t quick;
    if (quickly(d, out, &quick, e)) return quick;
    double edge = frexp(d, &(int){0});
    // Fifteen digits always come back from a number of everyday size: what reads back with fewer is there with noughts after it.
    for (int n = edge == .5 || d < 1e-290 ? 1 : 15; n <= 17; n++) {
        snprintf(t, sizeof t, "%.*e", n - 1, d);
        bool ok = strtod(t, NULL) == d;
        if (!ok && edge == .5) {
            // Below a power of two numbers lie closer: the next above may read back where the nearest does not.
            int k = n == 1 ? 0 : n;
            char u[40];
            memcpy(u, t, sizeof u);
            while (k > 0 && (u[k] == '9' || u[k] == '.')) { if (u[k] == '9') u[k] = '0'; k--; }
            if (u[k] != '9') {
                u[k]++;
                if (strtod(u, NULL) == d) { ok = true; memcpy(t, u, sizeof t); }
            }
        }
        if (!ok && n < 17) continue;
        out[0] = t[0];
        if (n > 1) memcpy(out + 1, t + 2, (size_t)n - 1);
        *e = atoi(strchr(t, 'e') + 1);
        size_t have = (size_t)n;
        while (have > 1 && out[have - 1] == '0') have--;
        return have;
    }
    return 0;
}
/// A double with an odd M over 2^q has q decimals and ends in 5: M * 5^q goes by 20 as M does by 4.
bool star_tie_below(double d, int64_t decimals) {
    int e; double m = frexp(fabs(d), &e);
    if (!(m > 0.) || !isfinite(d)) return false;
    uint64_t odd = (uint64_t)ldexp(m, 53); int zeros = __builtin_ctzll(odd);
    return 53 - e - zeros == decimals + 1 && decimals >= 0 && (odd >> zeros) % 4 == 1;
}
void put_short(Buf *b, double d) { put_digits(b, d, true); }
void put_digits(Buf *b, double d, bool upper) {
    if (isnan(d)) { put_s(b, "NaN"); return; }
    if (signbit(d)) { put_c(b, '-'); d = -d; }
    if (isinf(d)) { put_s(b, "inf"); return; }
    char t[24];
    if (d < 9007199254740992. && floor(d) == d) {
        size_t at = sizeof t; uint64_t u = (uint64_t)d;
        do t[--at] = (char)('0' + u % 10); while (u /= 10);
        star_in_put(b, t + at, sizeof t - at);
        return;
    }
    int e;
    size_t n = shortest(d, t, &e);
    if (upper && star_tie_below(d, (int64_t)n - 1 - e)) t[n - 1]++;
    if (e < 0) { put_s(b, "0."); for (int i = -1; i > e; i--) put_c(b, '0'); star_in_put(b, t, n); return; }
    for (size_t i = 0; i < n || i <= (size_t)e; i++) {
        if (i == (size_t)e + 1) put_c(b, '.');
        put_c(b, i < n ? t[i] : '0');
    }
}
static bool put_odd(Buf *b, double d) {
    if (isfinite(d)) return false;
    put_s(b, isnan(d) ? "nan" : d < 0. ? "-inf" : "+inf");
    return true;
}
void put_fixed(Buf *b, double d) {
    char t[400];
    if (put_odd(b, d)) return;
    snprintf(t, sizeof t, "%.6f", d);
    put_s(b, t);
}
void put_sci(Buf *b, double d, char e, bool strip) {
    if (put_odd(b, d)) return;
    int ex = d == 0. ? 0 : (int)floor(log10(fabs(d)));
    double norm = d == 0. ? 0. : fabs(d) / pow(10., ex);
    char t[40];
    if (signbit(d)) put_c(b, '-');
    snprintf(t, sizeof t, "%.0f", trunc(norm));
    put_s(b, t);
    double tail = round((norm - trunc(norm)) * 1e6);
    // 1.9999999999e10 prints as 1e+10: the Rust loses the ten that its rounding carries over.
    uint64_t u = tail > 0. ? (uint64_t)tail % 1000000 : 0;
    if (u || !strip) {
        snprintf(t, sizeof t, ".%06llu", (unsigned long long)u);
        size_t n = strlen(t);
        while (strip && t[n - 1] == '0') n--;
        star_in_put(b, t, n);
    }
    snprintf(t, sizeof t, "%c%+03d", e, ex);
    put_s(b, t);
}
void put_num(Buf *b, double d, char e) {
    if (put_odd(b, d)) return;
    int ex = d == 0. ? 0 : (int)floor(log10(fabs(d)));
    if (ex >= 6 || ex <= -6) put_sci(b, d, e, true);
    else { put_short(b, d); if (floor(d) == d) put_s(b, ".0"); }
}
void put_int(Buf *b, Val v, uint32_t base, bool upper) {
    char t[72]; size_t at = sizeof t;
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    if (v.kind == V_INT) {
        uint64_t u = v.i < 0 ? 0 - (uint64_t)v.i : (uint64_t)v.i;
        do { t[--at] = digits[u % base]; u /= base; } while (u);
        if (v.i < 0 && base == 10) t[--at] = '-';
        star_in_put(b, t + at, sizeof t - at);
        return;
    }
    // As many digits at a time as one place holds, from the last.
    uint32_t step = base, each = 1; size_t n = v.big->n;
    while ((uint64_t)step * base <= UINT32_MAX) { step *= base; each++; }
    if (!star_in_afford(b->s, n, 24)) return;
    uint32_t *left = star_in_room(b->s, n * 4);
    size_t cap = n * 32 / (base == 10 ? 3 : base == 16 ? 4 : 3) + 2, to = cap;
    char *o = star_in_room(b->s, cap);
    memcpy(left, v.big->at, n * 4);
    while (n) {
        uint64_t c = 0;
        if (!star_in_tock(b->s, 1 + n / 16)) return;
        for (size_t i = n; i-- > 0;) { c = c << 32 | left[i]; left[i] = (uint32_t)(c / step); c %= step; }
        while (n && !left[n - 1]) n--;
        for (uint32_t k = 0; k < each && (n || c); k++) { o[--to] = digits[c % base]; c /= base; }
    }
    if (v.big->minus && base == 10) o[--to] = '-';
    star_in_put(b, o + to, cap - to);
}

// ---- reckoning
int num_cmp(Val a, Val b) {
    if (a.kind == V_INT && b.kind == V_INT) return (a.i > b.i) - (a.i < b.i);
    if (is_int(a) && is_int(b)) {
        Whole x, y;
        whole(a, &x); whole(b, &y);
        if (x.minus != y.minus) return x.minus ? -1 : 1;
        int c = size_cmp(x.at, x.n, y.at, y.n);
        return x.minus ? -c : c;
    }
    double x = 0., y = 0.;
    num_of(a, &x); num_of(b, &y);
    // Every nan is the same, and more than all else.
    if (isnan(x) || isnan(y)) return (isnan(x) != 0) - (isnan(y) != 0);
    return (x > y) - (x < y);
}
bool num_same(Val a, Val b) { return num_cmp(a, b) == 0; }
uint64_t num_hash(Val v) {
    double d = 0.; int32_t i; uint64_t u;
    num_of(v, &d);
    if (num_32(d, &i)) return (uint64_t)(int64_t)i;
    if (isnan(d)) return 0;
    memcpy(&u, &d, 8);
    return u;
}
Val num_minus(Star *s, Val a) {
    if (a.kind == V_NUM) return star_num(-a.d);
    if (a.kind == V_INT && a.i != INT64_MIN) return star_int(-a.i);
    Whole w;
    whole(a, &w);
    return num_big(s, !w.minus, w.at, w.n);
}
Val num_bnot(Star *s, Val a) {
    if (a.kind == V_INT) return star_int(~a.i);
    Val v = num_minus(s, a);
    return wrong(v) ? v : num_op(s, OP_SUB, v, star_int(1));
}
static Val shift(Star *s, bool up, Val a, Val b) {
    // The Rust's own quirk: a small number moved less than 32 places stays small, whatever falls off its end.
    if (in_32(a) && b.kind == V_INT && b.i >= 0 && b.i < 32)
        return star_int(up ? (int64_t)(int32_t)((uint32_t)a.i << b.i) : (int64_t)((int32_t)a.i >> b.i));
    if (b.kind == V_INT ? b.i < 0 : b.big->minus) return star_fail(s, up ? "Negative left shift" : "Negative right shift");
    if ((a.kind == V_INT && a.i == 0) || (b.kind == V_INT && b.i == 0)) return a;
    Whole w;
    whole(a, &w);
    if (up) return b.kind == V_BIG || b.i > 100000 ? star_fail(s, "Integer overflow computing left shift") : whole_up(s, &w, (uint32_t)b.i);
    return b.kind == V_BIG ? star_int(w.minus ? -1 : 0) : whole_down(s, &w, (uint64_t)b.i);
}
Val num_op(Star *s, uint32_t op, Val a, Val b) {
    if (a.kind == V_INT && b.kind == V_INT) {
        int64_t o, x = a.i, y = b.i;
        switch (op) {
            case OP_ADD: if (!__builtin_add_overflow(x, y, &o)) return star_int(o); break;
            case OP_SUB: if (!__builtin_sub_overflow(x, y, &o)) return star_int(o); break;
            case OP_MUL: if (!__builtin_mul_overflow(x, y, &o)) return star_int(o); break;
            case OP_FLOOR: if (y && !(x == INT64_MIN && y == -1)) { o = x / y; return star_int(x % y && (x < 0) != (y < 0) ? o - 1 : o); } break;
            case OP_MOD: if (y == -1) return star_int(0); if (y) { o = x % y; return star_int(o && (o < 0) != (y < 0) ? o + y : o); } break;
            case OP_BAND: return star_int(x & y);
            case OP_BOR: return star_int(x | y);
            case OP_BXOR: return star_int(x ^ y);
            default: break;
        }
    }
    double x = 0., y = 0.;
    if (op == OP_DIV) {
        num_of(a, &x); num_of(b, &y);
        if (y != 0.) return star_num(x / y);
        Buf t = {.s = s};
        if (a.kind == V_NUM) put_short(&t, a.d); else put_int(&t, a, 10, false);
        put_s(&t, " / ");
        if (b.kind == V_NUM) put_short(&t, b.d); else put_int(&t, b, 10, false);
        return star_fail(s, "float division by zero: %t", buf_text(&t));
    }
    if (is_int(a) && is_int(b)) {
        if (op == OP_SHL || op == OP_SHR) return shift(s, op == OP_SHL, a, b);
        Whole v, w;
        whole(a, &v); whole(b, &w);
        switch (op) {
            case OP_ADD: return whole_add(s, &v, &w, false);
            case OP_SUB: return whole_add(s, &v, &w, true);
            case OP_MUL: return whole_mul(s, &v, &w);
            case OP_FLOOR: return w.n ? whole_div(s, &v, &w, false) : star_fail(s, "Floor division by zero: %v // %v", a, b);
            case OP_MOD: return w.n ? whole_div(s, &v, &w, true) : star_fail(s, "Modulo by zero: %v %% %v", a, b);
            case OP_BAND: case OP_BOR: case OP_BXOR: return whole_bits(s, op, &v, &w);
            default: return UNSET;
        }
    }
    num_of(a, &x); num_of(b, &y);
    switch (op) {
        case OP_ADD: return star_num(x + y);
        case OP_SUB: return star_num(x - y);
        case OP_MUL: return star_num(x * y);
        case OP_FLOOR: return y == 0. ? star_fail(s, "Cannot divide by zero") : star_num(floor(x / y));
        case OP_MOD: {
            if (y == 0.) return star_fail(s, "Cannot divide by zero");
            double r = fmod(x, y);
            if (r == 0.) return star_num(0.);
            return star_num(isnan(r) || signbit(y) != signbit(r) ? r + y : r);
        }
        default: return UNSET;
    }
}
