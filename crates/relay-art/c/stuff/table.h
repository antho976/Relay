// Which things are the same, by three whole numbers each: a table asked in the order things come, so no answer hangs on how it is made.
#pragma once
#include "base/vec.h"

typedef struct { uint64_t k[3]; uint32_t v; } Entry;
typedef struct { Entry *p; size_t mask, used; Mem *m; } Table;

/// Room for `most_` keys to begin with.
static inline Table table_new(Mem *m, size_t most_) {
    size_t n = 16, cap = 0;
    while (n < most_ * 2) n *= 2;
    Table t = {.mask = n - 1, .m = m};
    t.p = mem_grow(m, NULL, &cap, n, sizeof(Entry));
    for (size_t i = 0; i < n; i++) t.p[i].v = UINT32_MAX;
    return t;
}
static inline Entry *table_spot(const Table *t, uint64_t a, uint64_t b, uint64_t c) {
    uint64_t h = (a * 0x9e3779b97f4a7c15u ^ b) * 0xd6e8feb86659fd93u;
    h = ((h ^ h >> 32) ^ c) * 0x9e3779b97f4a7c15u;
    for (size_t i = (size_t)(h ^ h >> 32) & t->mask;; i = (i + 1) & t->mask) {
        Entry *e = &t->p[i];
        if (e->v == UINT32_MAX || (e->k[0] == a && e->k[1] == b && e->k[2] == c)) return e;
    }
}
/// What is kept under a key, UINT32_MAX for nothing.
static inline uint32_t table_get(const Table *t, uint64_t a, uint64_t b, uint64_t c) { return t->p ? table_spot(t, a, b, c)->v : UINT32_MAX; }
/// The same; where nothing is, `v` from now on, which may not be UINT32_MAX. Good until the next one is asked for.
static inline uint32_t *table_at(Table *t, uint64_t a, uint64_t b, uint64_t c, uint32_t v) {
    Entry *e = table_spot(t, a, b, c);
    if (e->v != UINT32_MAX) return &e->v;
    if ((t->used + 1) * 4 > (t->mask + 1) * 3) {
        Table more = table_new(t->m, t->mask + 1);
        for (size_t i = 0; i <= t->mask; i++) if (t->p[i].v != UINT32_MAX) *table_spot(&more, t->p[i].k[0], t->p[i].k[1], t->p[i].k[2]) = t->p[i];
        more.used = t->used;
        mem_drop(t->m, t->p);
        *t = more;
        e = table_spot(t, a, b, c);
    }
    t->used++;
    *e = (Entry){{a, b, c}, v};
    return &e->v;
}
static inline uint32_t table_bits(float x) { uint32_t b; x = x + 0.f; memcpy(&b, &x, 4); return b; }
/// A place to a twentieth of a millimetre: points there are one point.
static inline uint32_t *table_place(Table *t, V3 p, uint32_t v) {
    uint64_t k[3];
    for (int i = 0; i < 3; i++) k[i] = (uint64_t)whole(round((double)p.c[i] * 2e4));
    return table_at(t, k[0], k[1], k[2], v);
}
