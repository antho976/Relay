#include "base/sort.h"
#include <string.h>

// By eleven bits at a time from the lowest, over again until the highest that differ. The list is in as many parts as there
// are threads; each knows from the counts where its own of each digit go, so all write at once and none in another's place.
enum { BITS = 11, WAYS = 1 << BITS, PARTS = 16, ALONE = 1 << 15 };
typedef struct { const Keyed *from; Keyed *to; size_t n, part; int shift; uint64_t any, all; uint32_t (*at)[WAYS]; uint64_t (*seen)[2]; } Pass;

static void differ(void *of, size_t from, size_t to) {
    Pass *s = of;
    for (size_t k = from; k < to; k++) {
        uint64_t any = 0, all = UINT64_MAX;
        size_t end = (k + 1) * s->part < s->n ? (k + 1) * s->part : s->n;
        for (size_t i = k * s->part; i < end; i++) { any |= s->from[i].key; all &= s->from[i].key; }
        s->seen[k][0] = any; s->seen[k][1] = all;
    }
}
static void tally(void *of, size_t from, size_t to) {
    Pass *s = of;
    for (size_t k = from; k < to; k++) {
        uint32_t *at = s->at[k];
        memset(at, 0, sizeof s->at[k]);
        size_t end = (k + 1) * s->part < s->n ? (k + 1) * s->part : s->n;
        for (size_t i = k * s->part; i < end; i++) at[s->from[i].key >> s->shift & (WAYS - 1)]++;
    }
}
static void deal(void *of, size_t from, size_t to) {
    Pass *s = of;
    for (size_t k = from; k < to; k++) {
        uint32_t *at = s->at[k];
        size_t end = (k + 1) * s->part < s->n ? (k + 1) * s->part : s->n;
        for (size_t i = k * s->part; i < end; i++) s->to[at[s->from[i].key >> s->shift & (WAYS - 1)]++] = s->from[i];
    }
}

void sort_keyed(Mem *m, Keyeds *a, Keyeds *spare, unsigned threads) {
    size_t n = a->n;
    if (n < 2) return;
    if (n >= UINT32_MAX) give_up("more to sort than a number can tell");
    if (n <= 32) {
        for (size_t i = 1; i < n; i++) {
            Keyed x = a->p[i];
            size_t j = i;
            for (; j && a->p[j - 1].key > x.key; j--) a->p[j] = a->p[j - 1];
            a->p[j] = x;
        }
        return;
    }
    SIZED(m, *spare, n);
    size_t parts = n < ALONE || threads < 2 ? 1 : threads < PARTS ? threads : PARTS, cap = 0, cap2 = 0;
    Mem own;
    mem_open(&own);
    Pass s = {.from = a->p, .to = spare->p, .n = n, .part = (n - 1) / parts + 1};
    parts = (n - 1) / s.part + 1;
    s.at = mem_grow(&own, NULL, &cap, parts, sizeof *s.at);
    s.seen = mem_grow(&own, NULL, &cap2, parts, sizeof *s.seen);
    share(parts, 1, threads, differ, &s);
    uint64_t any = 0, all = UINT64_MAX;
    for (size_t k = 0; k < parts; k++) { any |= s.seen[k][0]; all &= s.seen[k][1]; }
    uint64_t mixed = any & ~all;
    for (int shift = 0; shift < 64; ) {
        if (!(mixed >> shift)) break;
        // The next bit that is not the same in all.
        shift += __builtin_ctzll(mixed >> shift);
        s.shift = shift;
        share(parts, 1, threads, tally, &s);
        uint32_t sum = 0;
        for (size_t w = 0; w < WAYS; w++) for (size_t k = 0; k < parts; k++) { uint32_t c = s.at[k][w]; s.at[k][w] = sum; sum += c; }
        share(parts, 1, threads, deal, &s);
        s.from = s.to;
        s.to = s.from == a->p ? spare->p : a->p;
        shift += BITS;
    }
    mem_close(&own);
    if (s.from != a->p) { Keyeds t = *a; *a = *spare; *spare = t; }
}

static void sink(uint64_t *p, size_t i, size_t n) {
    uint64_t x = p[i];
    for (size_t k; (k = 2 * i + 1) < n; i = k) {
        if (k + 1 < n && p[k + 1] > p[k]) k++;
        if (p[k] <= x) break;
        p[i] = p[k];
    }
    p[i] = x;
}
void sort_numbers(uint64_t *p, size_t n) {
    if (n <= 32) {
        for (size_t i = 1; i < n; i++) {
            uint64_t x = p[i];
            size_t j = i;
            for (; j && p[j - 1] > x; j--) p[j] = p[j - 1];
            p[j] = x;
        }
        return;
    }
    for (size_t i = n / 2; i--;) sink(p, i, n);
    for (size_t end = n - 1; end; end--) { uint64_t x = p[0]; p[0] = p[end]; p[end] = x; sink(p, 0, end); }
}
