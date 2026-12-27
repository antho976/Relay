// Which things are the same, by three whole numbers each: a table asked in the order things come, so no answer hangs on how it is made.
#pragma once
#include "base/vec.h"

typedef struct { uint32_t k[3], v; } Entry;
typedef struct { Entry *p; size_t mask, used; Mem *m; } Table;

/// Room for `most` keys.
static inline Table table_new(Mem *m, size_t most) {
    size_t n = 16, cap = 0;
    while (n < most * 2) n *= 2;
    Table t = {.mask = n - 1, .m = m};
    t.p = mem_grow(m, NULL, &cap, n, sizeof(Entry));
    for (size_t i = 0; i < n; i++) t.p[i].v = UINT32_MAX;
    return t;
}
/// What is kept under a key; where nothing is, `v` from now on. UINT32_MAX is no value.
static inline uint32_t *table_at(Table *t, uint32_t a, uint32_t b, uint32_t c, uint32_t v) {
    uint64_t h = (a * 0x9e3779b97f4a7c15u ^ b) * 0xd6e8feb86659fd93u;
    h = ((h ^ h >> 32) ^ c) * 0x9e3779b97f4a7c15u;
    for (size_t i = (size_t)(h ^ h >> 32) & t->mask;; i = (i + 1) & t->mask) {
        Entry *e = &t->p[i];
        if (e->v == UINT32_MAX) {
            if (++t->used * 4 > (t->mask + 1) * 3) give_up("a table with more in it than was said");
            *e = (Entry){{a, b, c}, v};
            return &e->v;
        }
        if (e->k[0] == a && e->k[1] == b && e->k[2] == c) return &e->v;
    }
}
static inline uint32_t table_bits(float x) { uint32_t b; x = x + 0.f; memcpy(&b, &x, 4); return b; }
