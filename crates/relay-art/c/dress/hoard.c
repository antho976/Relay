// Pieces of a figure under what they were made from (hoard.h).
#include "dress/hoard.h"

#define SMALL ((size_t)16 << 10)

HoardAsk hoard_ask(const char *what) { HoardAsk a; blake3_hasher_init(&a.h); hoard_say(&a, what, strlen(what)); return a; }
void hoard_say(HoardAsk *a, const void *p, size_t bytes) {
    const uint64_t n = bytes;
    blake3_hasher_update(&a->h, &n, sizeof n);
    if (bytes) blake3_hasher_update(&a->h, p, bytes);
}
void hoard_skin(HoardAsk *a, Hangs skin, Ids to) {
    enum { MANY = 64 };
    struct { uint32_t bone; float by; } some[MANY][HANGS];
    for (size_t from = 0; from < skin.n; from += MANY) {
        const size_t many = skin.n - from < MANY ? skin.n - from : MANY;
        for (size_t v = 0; v < many; v++) for (int i = 0; i < HANGS; i++) {
            const Share x = skin.p[from + v].c[i];
            some[v][i].bone = x.by == 0.f ? UINT32_MAX : to.n ? AT(to, x.bone) : x.bone;
            some[v][i].by = x.by;
        }
        hoard_say(a, some, many * sizeof *some);
    }
}
void hoard_moves(HoardAsk *a, MoveList l) { HOARD_LIST(a, l); }
HoardKey hoard_key(const HoardAsk *a) { HoardKey k; blake3_hasher_finalize(&a->h, k.b, sizeof k.b); return k; }

static uint64_t first_of(const HoardKey *k) { uint64_t x; memcpy(&x, k->b, sizeof x); return x; }
static size_t place_of(const Hoard *h, const HoardKey *key) {
    const uint64_t first = first_of(key);
    for (size_t i = 0; i < h->firsts.n; i++) if (h->firsts.p[i] == first && !memcmp(AT(h->all, i).key.b, key->b, sizeof key->b)) return i;
    return SIZE_MAX;
}
static void put_in(Hoard *h, const HoardKey *key, const uint8_t *p, size_t n, bool asked) {
    PUSH(&h->mem, h->all, ((HoardPiece){*key, p, n, asked}));
    PUSH(&h->mem, h->firsts, first_of(key));
}
void hoard_open(Hoard *h, Bytes was) {
    *h = (Hoard){0};
    mem_open(&h->mem);
    if (pthread_mutex_init(&h->lock, NULL)) give_up("no lock");
    Bytes own = {0};
    bytes_put(&h->mem, &own, was.p, was.n);
    ShelfRead r = {own.p, own.n};
    HoardKey key;
    uint64_t n;
    while (shelf_that(&r, &key, sizeof key) && shelf_that(&r, &n, sizeof n) && n <= r.n) {
        if (place_of(h, &key) == SIZE_MAX) put_in(h, &key, r.p, (size_t)n, false);
        r.p += n;
        r.n -= (size_t)n;
    }
}
void hoard_close(Hoard *h) {
    pthread_mutex_destroy(&h->lock);
    mem_close(&h->mem);
}
bool hoard_had(Hoard *h, const HoardKey *key, ShelfRead *out) {
    if (!h) return false;
    pthread_mutex_lock(&h->lock);
    const size_t i = place_of(h, key);
    const bool is = i != SIZE_MAX;
    if (is) { HoardPiece *x = &AT(h->all, i); x->asked = true; *out = (ShelfRead){x->p, x->n}; }
    pthread_mutex_unlock(&h->lock);
    return is;
}
void hoard_keep(Hoard *h, const HoardKey *key, const Bytes *is) {
    if (!h) return;
    pthread_mutex_lock(&h->lock);
    if (place_of(h, key) == SIZE_MAX) {
        Bytes own = {0};
        bytes_put(&h->mem, &own, is->p, is->n);
        put_in(h, key, own.p, own.n, true);
        h->grew = true;
    }
    pthread_mutex_unlock(&h->lock);
}
bool hoard_grew(Hoard *h) {
    if (!h) return false;
    pthread_mutex_lock(&h->lock);
    const bool is = h->grew;
    pthread_mutex_unlock(&h->lock);
    return is;
}
bool hoard_fill(Mem *m, Bytes *to, const void *of) {
    const Hoard *h = of;
    size_t left = HOARD_CAP;
    // What was not asked for this time is of a figure as it was before: a change that is taken back finds it. What was asked for last lies first
    // then, so the oldest goes; and the small first of all, for a lock's way through a clip takes little room and long to find.
    for (int turn = 0; turn < 4; turn++) for (size_t i = 0; i < h->all.n; i++) {
        const HoardPiece *x = &h->all.p[i];
        const uint64_t n = x->n;
        if (x->asked != (turn < 2) || (x->n < SMALL) != (turn % 2 == 0) || x->n + sizeof x->key + sizeof n > left) continue;
        SHELF_ONE(m, to, x->key);
        SHELF_ONE(m, to, n);
        bytes_put(m, to, x->p, x->n);
        left -= x->n + sizeof x->key + sizeof n;
    }
    return true;
}
