// Which points lie in one place, bit for bit: a table of places, each with a number of its own, counted from 0 as they are first met.
#pragma once
#include "base/vec.h"

typedef struct { uint32_t c[3]; } SpotKey;
typedef struct { Ids slot; V3s at; size_t mask; } SpotTable;       // slot: which spot is there and one, 0 for none; at: the spots

static inline size_t spot_hash(const SpotKey *k) {
    uint64_t h = (uint64_t)k->c[0] * 0x9e3779b97f4a7c15u;
    h = (h ^ (h >> 29) ^ k->c[1]) * 0xbf58476d1ce4e5b9u;
    h = (h ^ (h >> 32) ^ k->c[2]) * 0x94d049bb133111ebu;
    return (size_t)(h ^ (h >> 31));
}
/// Room for `most` spots.
static inline SpotTable spots_new(Mem *m, size_t most_) {
    SpotTable t = {0};
    size_t n = 16;
    while (n < most_ * 2) n *= 2;
    SIZED(m, t.slot, n);
    FILL(t.slot, 0);
    t.mask = n - 1;
    return t;
}
/// The number of the spot at a place, or UINT32_MAX; with `m`, one that is not there is put there.
static inline uint32_t spots_of(Mem *m, SpotTable *t, V3 p) {
    SpotKey k;
    memcpy(&k, &p, sizeof k);
    for (size_t i = spot_hash(&k) & t->mask;; i = (i + 1) & t->mask) {
        uint32_t s = AT(t->slot, i);
        if (!s) {
            if (!m) return UINT32_MAX;
            if ((t->at.n + 1) * 2 > t->mask + 1) give_up("more spots than there is room for");
            PUSH(m, t->at, p);
            AT(t->slot, i) = (uint32_t)t->at.n;
            return (uint32_t)t->at.n - 1;
        }
        if (!memcmp(&AT(t->at, s - 1), &p, sizeof p)) return s - 1;
    }
}
