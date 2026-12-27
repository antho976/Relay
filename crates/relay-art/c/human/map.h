// A table of numbers by three others: an edge's two ends, a small cell of space, a place bit for bit.
#pragma once
#include "base/vec.h"

typedef struct { uint32_t k[3], v; } MapSlot;                       // v UINT32_MAX: nothing there
LIST(MapSlot, MapSlots);
typedef struct { MapSlots slots; size_t n; } Map3;

static inline size_t map_at(const Map3 *t, const uint32_t k[3]) {
    uint64_t h = (uint64_t)k[0] * 0x9e3779b97f4a7c15u;
    h = (h ^ (h >> 29) ^ k[1]) * 0xbf58476d1ce4e5b9u;
    h = (h ^ (h >> 32) ^ k[2]) * 0x94d049bb133111ebu;
    size_t mask = t->slots.n - 1, i = (size_t)(h ^ (h >> 31)) & mask;
    for (;; i = (i + 1) & mask) {
        const MapSlot *s = &AT(t->slots, i);
        if (s->v == UINT32_MAX || (s->k[0] == k[0] && s->k[1] == k[1] && s->k[2] == k[2])) return i;
    }
}
/// UINT32_MAX for none.
static inline uint32_t map_get(const Map3 *t, uint32_t a, uint32_t b, uint32_t c) {
    if (!t->slots.n) return UINT32_MAX;
    uint32_t k[3] = {a, b, c};
    return AT(t->slots, map_at(t, k)).v;
}
/// Puts `v` there, in place of what was; what was is answered, UINT32_MAX for nothing. `v` itself is never UINT32_MAX.
static inline uint32_t map_set(Mem *m, Map3 *t, uint32_t a, uint32_t b, uint32_t c, uint32_t v) {
    if (v == UINT32_MAX) give_up("a number a table cannot hold");
    if (t->n * 2 >= t->slots.n) {
        MapSlots old = t->slots;
        t->slots = (MapSlots){0};
        SIZED(m, t->slots, old.n ? old.n * 2 : 64);
        FILL(t->slots, ((MapSlot){{0, 0, 0}, UINT32_MAX}));
        for (size_t i = 0; i < old.n; i++) if (AT(old, i).v != UINT32_MAX) AT(t->slots, map_at(t, AT(old, i).k)) = AT(old, i);
    }
    uint32_t k[3] = {a, b, c};
    MapSlot *s = &AT(t->slots, map_at(t, k));
    uint32_t was = s->v;
    if (was == UINT32_MAX) t->n++;
    *s = (MapSlot){{a, b, c}, v};
    return was;
}
/// Room for so many before the first is put there.
static inline void map_room(Mem *m, Map3 *t, size_t many) {
    size_t n = 64;
    while (n <= many * 2) n *= 2;
    if (t->n || t->slots.n >= n) return;
    SIZED(m, t->slots, n);
    FILL(t->slots, ((MapSlot){{0, 0, 0}, UINT32_MAX}));
}
static inline void map_key(V3 p, uint32_t k[3]) { memcpy(k, &p, sizeof p); }
static inline uint32_t map_get3(const Map3 *t, V3 p) { uint32_t k[3]; map_key(p, k); return map_get(t, k[0], k[1], k[2]); }
static inline uint32_t map_set3(Mem *m, Map3 *t, V3 p, uint32_t v) { uint32_t k[3]; map_key(p, k); return map_set(m, t, k[0], k[1], k[2], v); }
