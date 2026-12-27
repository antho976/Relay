// Places told by their bits, each with the number it was given, from 0 in the order they came; and which of them hang together.
#pragma once
#include "forge/lists.h"

typedef struct { uint32_t c[3]; } SpotKey;
typedef struct { Ids slot; struct { SpotKey *p; size_t n, cap; } keys; } SpotsOf;
static inline SpotsOf spots_new(Mem *m, size_t many) { SpotsOf o = {0}; size_t room = 16; while (room < many * 2) room *= 2; SIZED(m, o.slot, room); FILL(o.slot, UINT32_MAX); return o; }
static inline uint32_t *spots_slot(SpotsOf *o, SpotKey k) {
    size_t mask = o->slot.n - 1; uint64_t h = 0xcbf29ce484222325u;
    for (int i = 0; i < 3; i++) h = (h ^ k.c[i]) * 0x9e3779b97f4a7c15u;
    size_t at = (size_t)(h >> 20) & mask;
    while (o->slot.p[at] != UINT32_MAX && memcmp(&AT(o->keys, o->slot.p[at]), &k, sizeof k)) at = (at + 1) & mask;
    return &o->slot.p[at];
}
static inline SpotKey spots_key(V3 p) { SpotKey k; for (int i = 0; i < 3; i++) { float x = p.c[i] + 0.f; memcpy(&k.c[i], &x, 4); } return k; }
/// Its number; UINT32_MAX for one that is not there.
static inline uint32_t spots_seek(SpotsOf *o, V3 p) { return *spots_slot(o, spots_key(p)); }
/// Its number, a new one if it is not there. No more than `many` of them are to be put in.
static inline uint32_t spots_put(Mem *m, SpotsOf *o, V3 p) {
    SpotKey k = spots_key(p); uint32_t *s = spots_slot(o, k);
    if (*s == UINT32_MAX) { *s = (uint32_t)o->keys.n; PUSH(m, o->keys, k); }
    return *s;
}
static inline uint32_t spots_root(Ids up, uint32_t a) { while (AT(up, a) != a) { up.p[a] = up.p[up.p[a]]; a = up.p[a]; } return a; }
static inline void spots_join(Ids up, uint32_t a, uint32_t b) { a = spots_root(up, a); b = spots_root(up, b); if (a < b) up.p[b] = a; else up.p[a] = b; }
