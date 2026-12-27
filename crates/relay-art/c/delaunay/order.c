// The Rust's `sort_unstable_by` (core of 1.100) for places with a distance, step by step, for where like ones end up is part of the
// answer: few are sorted by insertion, others parted round a middle one of three (or of three of three), and by a heap when that
// does not get on.
#include "delaunay/delaunay.h"

static int64_t key(double x) { int64_t b; memcpy(&b, &x, 8); return b ^ (int64_t)((uint64_t)(b >> 63) >> 1); }
#define LESS(a, b) (key((a).d) < key((b).d))

static Fars cut(Fars f, size_t from, size_t to) {
    if (from > to || to > f.n) give_up("a part of a list that is not in it");
    return (Fars){f.p + from, to - from, to - from};
}
static void swap(Fars f, size_t i, size_t j) { Far t = AT(f, i); AT(f, i) = AT(f, j); AT(f, j) = t; }
/// Like ones keep their order.
static void insertion(Fars f) {
    for (size_t i = 1; i < f.n; i++) {
        Far x = AT(f, i);
        size_t j = i;
        for (; j && LESS(x, AT(f, j - 1)); j--) AT(f, j) = AT(f, j - 1);
        AT(f, j) = x;
    }
}
static size_t median3(Fars f, size_t a, size_t b, size_t c) {
    bool x = LESS(AT(f, a), AT(f, b)), y = LESS(AT(f, a), AT(f, c));
    if (x != y) return a;
    return LESS(AT(f, b), AT(f, c)) != x ? c : b;
}
static size_t median3s(Fars f, size_t a, size_t b, size_t c, size_t n) {
    if (n * 8 >= 64) {
        size_t e = n / 8;
        a = median3s(f, a, a + e * 4, a + e * 7, e);
        b = median3s(f, b, b + e * 4, b + e * 7, e);
        c = median3s(f, c, c + e * 4, c + e * 7, e);
    }
    return median3(f, a, b, c);
}
/// Those below the pivot to the front (or, `same`, those no higher), and the pivot behind them: where it is then.
static size_t part(Fars f, size_t pivot, bool same) {
    swap(f, 0, pivot);
    Far p = AT(f, 0);
    size_t n = f.n - 1, low = 0, gap = 0;
    if (n) {
        Far *v = &AT(f, 1), held = v[0];
        for (size_t right = 1; right <= n; right++) {
            Far now = right < n ? v[right] : held;
            bool lower_ = same ? !LESS(p, now) : LESS(now, p);
            v[gap] = v[low];
            v[low] = now;
            gap = right;
            low += lower_;
        }
    }
    swap(f, 0, low);
    return low;
}
static void heap(Fars f) {
    for (size_t i = f.n + f.n / 2; i--;) {
        size_t at = 0, n = i < f.n ? i : f.n;
        if (i >= f.n) at = i - f.n; else swap(f, 0, i);
        for (;;) {
            size_t child = 2 * at + 1;
            if (child >= n) break;
            if (child + 1 < n) child += LESS(AT(f, child), AT(f, child + 1));
            if (!LESS(AT(f, at), AT(f, child))) break;
            swap(f, at, child);
            at = child;
        }
    }
}
static void quick(Fars f, const Far *above, unsigned left) {
    for (;;) {
        if (f.n <= 32) { insertion(f); return; }
        if (!left--) { heap(f); return; }
        size_t e = f.n / 8, pivot = f.n < 64 ? median3(f, 0, e * 4, e * 7) : median3s(f, 0, e * 4, e * 7, e);
        if (above && !LESS(*above, AT(f, pivot))) { f = cut(f, part(f, pivot, true) + 1, f.n); above = NULL; continue; }
        size_t low = part(f, pivot, false);
        quick(cut(f, 0, low), above, left);
        above = &AT(f, low);
        f = cut(f, low + 1, f.n);
    }
}

void delaunay_sort(Fars f) {
    if (f.n < 2) return;
    if (f.n <= 20) { insertion(f); return; }
    size_t run = 2;
    bool down = LESS(AT(f, 1), AT(f, 0));
    while (run < f.n && LESS(AT(f, run), AT(f, run - 1)) == down) run++;
    if (run == f.n) { if (down) for (size_t i = 0; i < f.n / 2; i++) swap(f, i, f.n - 1 - i); return; }
    quick(f, NULL, 2 * (63u - (unsigned)__builtin_clzll(f.n | 1)));
}
