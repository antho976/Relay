// Smoke that was made once and is wanted again.
#include "effect/keep.h"
#include <math.h>

void effect_keep_open(EffectKeep *k, Shelf *shelf, size_t most) {
    *k = (EffectKeep){.shelf = shelf, .most = most};
    if (pthread_mutex_init(&k->lock, NULL)) give_up("no lock could be made");
}
static void gone(EffectKeep *k, EffectKept *s) {
    mem_close(&s->mem);
    k->bytes -= s->bytes;
    s->is = false;
}
void effect_keep_close(EffectKeep *k) {
    for (size_t i = 0; i < EFFECT_KEEP_SLOTS; i++) if (k->slots[i].is) gone(k, &k->slots[i]);
    pthread_mutex_destroy(&k->lock);
}
static EffectKept *slot_of(EffectKeep *k, const uint8_t key[32]) {
    for (size_t i = 0; i < EFFECT_KEEP_SLOTS; i++) if (k->slots[i].is && !memcmp(k->slots[i].key, key, 32)) return &k->slots[i];
    return NULL;
}
static bool had(void *of, const uint8_t key[32], Mem *mem, Cloud *out) {
    EffectKeep *k = of;
    pthread_mutex_lock(&k->lock);
    EffectKept *s = slot_of(k, key);
    if (s) { s->used = ++k->now; *out = cloud_copy(mem, &s->cloud); }
    pthread_mutex_unlock(&k->lock);
    return s;
}
static void put(void *of, const uint8_t key[32], const Cloud *c) {
    EffectKeep *k = of;
    size_t n = cloud_bytes(c);
    if (n > k->most) return;
    pthread_mutex_lock(&k->lock);
    EffectKept *to = slot_of(k, key);
    if (to) gone(k, to);
    // Room for it: what was used longest ago goes, until there is a slot and it fits.
    for (;;) {
        EffectKept *last = NULL;
        to = NULL;
        for (size_t i = 0; i < EFFECT_KEEP_SLOTS; i++) {
            EffectKept *s = &k->slots[i];
            if (!s->is) to = s;
            else if (!last || s->used < last->used) last = s;
        }
        if ((to && k->bytes + n <= k->most) || !last) break;
        gone(k, last);
    }
    if (!to) give_up("a keep with no slots");
    mem_open(&to->mem);
    memcpy(to->key, key, 32);
    to->cloud = cloud_copy(&to->mem, c);
    to->bytes = n;
    to->used = ++k->now;
    to->is = true;
    k->bytes += n;
    pthread_mutex_unlock(&k->lock);
}
static void sign(void *of, const void *bytes, size_t n, uint8_t key[32]) {
    (void)of;
    ShelfKey k = shelf_key(bytes, n);
    memcpy(key, k.b, 32);
}
static ShelfKey key_of(const uint8_t key[32]) { ShelfKey k; memcpy(k.b, key, 32); return k; }

// ---- on the disk: its numbers, then its three lists
typedef struct { uint64_t n[3], wide[3]; V3 lo; float step; uint64_t lost; } Head;
static bool had_disk(void *of, const uint8_t key[32], Mem *mem, Cloud *out) {
    EffectKeep *k = of;
    ShelfKey name = key_of(key);
    Bytes b = {0};
    if (!k->shelf || !shelf_get(mem, k->shelf, "smoke", &name, &b)) return false;
    ShelfRead r = {b.p, b.n};
    Head h;
    Cloud c = {0};
    if (!SHELF_THAT(&r, h) || !SHELF_NEXT(mem, &r, c.thick) || !SHELF_NEXT(mem, &r, c.heat) || !SHELF_NEXT(mem, &r, c.blocks)) return false;
    uint64_t all = 1, blocks = 1;
    for (int i = 0; i < 3; i++) {
        // Of a cloud so large there is no file.
        if (h.n[i] > SHELF_MOST || h.wide[i] > SHELF_MOST || all > SHELF_MOST || blocks > SHELF_MOST) return false;
        c.n[i] = (size_t)h.n[i];
        c.wide[i] = (size_t)h.wide[i];
        // Its blocks are as many as its places say (cloud_blocked): a ray looks a block up by the place it is at.
        if (!h.n[i] || h.wide[i] != (h.n[i] + CLOUD_BLOCK - 1) / CLOUD_BLOCK || !isfinite(h.lo.c[i])) return false;
        all *= h.n[i];
        blocks *= h.wide[i];
    }
    // A ray goes on by steps of this: of none it never ends.
    if (!(h.step > 0.f) || !isfinite(h.step)) return false;
    if (c.thick.n != all || (c.heat.n && c.heat.n != all) || c.blocks.n != blocks) return false;
    c.lo = h.lo;
    c.step = h.step;
    c.lost = h.lost;
    *out = c;
    return true;
}
static void put_disk(void *of, const uint8_t key[32], const Cloud *c, double seconds) {
    EffectKeep *k = of;
    if (!k->shelf || !k->shelf->dir || seconds * 1000. < k->shelf->worth) return;
    ShelfKey name = key_of(key);
    Mem own;
    mem_open(&own);
    Bytes b = {0};
    Head h = {.n = {c->n[0], c->n[1], c->n[2]}, .wide = {c->wide[0], c->wide[1], c->wide[2]}, .lo = c->lo, .step = c->step, .lost = c->lost};
    SHELF_ONE(&own, &b, h);
    SHELF_LIST(&own, &b, c->thick);
    SHELF_LIST(&own, &b, c->heat);
    SHELF_LIST(&own, &b, c->blocks);
    shelf_put(k->shelf, "smoke", &name, &b);
    mem_close(&own);
}
PlumeKeep effect_keep(EffectKeep *k) { return (PlumeKeep){k, sign, had, put, had_disk, put_disk}; }
