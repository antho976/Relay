// What hair asked of the body and the clothes it grew on (near.h).
#include "groom/near.h"
#include "file/json.h"
#include "groom/in.h"
#include "human/map.h"
#include "other/blake3/blake3.h"

typedef blake3_hasher Hash;
static RecipeKey ended(const Hash *h) { RecipeKey k; blake3_hasher_finalize(h, k.c, sizeof k.c); return k; }
static void put(Hash *h, const void *p, size_t bytes) { const uint64_t n = bytes; blake3_hasher_update(h, &n, sizeof n); if (bytes) blake3_hasher_update(h, p, bytes); }
#define PUT(h, list) put(h, (list).p, (list).n * sizeof *(list).p)
static uint32_t bits(float x) { uint32_t u; memcpy(&u, &x, sizeof u); return u; }
static void bits3(Mem *m, Ids *to, V3 p) { for (int k = 0; k < 3; k++) PUSH(m, *to, bits(p.c[k])); }
static Ids layer(const Mesh *m, const char *name) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_U32 ? l->data.u32 : (Ids){0}; }
static Ids things_of(const Mesh *m) { const Layer *l = mesh_layer(m, "named"); return layer(m, l && l->data.kind == OF_U32 ? "named" : "mat"); }
static Words names_of(const Figure *f) { return f->named.n ? f->named : f->mats; }
static void put_hangs(Mem *m, Hash *h, Hangs skin) {
    Ids all = {0};
    for (size_t i = 0; i < skin.n; i++) for (int c = 0; c < HANGS; c++) { const Share s = AT(skin, i).c[c]; PUSH(m, all, (uint32_t)s.bone); PUSH(m, all, bits(s.by)); }
    PUT(h, all);
}
/// Points, and lists of numbers after them, in one.
static void put_mesh(Mem *m, Hash *h, const Mesh *x, Ids more) {
    Ids all = {0};
    for (size_t i = 0; i < x->at.n; i++) bits3(m, &all, AT(x->at, i));
    for (size_t i = 0; i < x->corners.n; i++) PUSH(m, all, AT(x->corners, i));
    for (size_t i = 0; i < more.n; i++) PUSH(m, all, AT(more, i));
    PUT(h, all);
}
RecipeKey groom_near_key(Text words, const Figure *f, const Figure *bare) {
    Mem own;
    mem_open(&own);
    Hash h;
    blake3_hasher_init(&h);
    if (words.n) blake3_hasher_update(&h, words.p, words.n);
    put_mesh(&own, &h, &bare->mesh, layer(&bare->mesh, "mat"));
    put_hangs(&own, &h, bare->skin);
    // The bones it may hang on: the head and all it is on.
    size_t j = 0;
    while (j < f->joints.n && strcmp(moved_plain(&own, AT(f->joints, j).name), "head")) j++;
    if (j == f->joints.n) j = NO_BONE;
    while (j != NO_BONE) {
        const Joint *o = &AT(f->joints, j);
        blake3_hasher_update(&h, o->name, strlen(o->name));
        uint32_t x[11] = {(uint32_t)j};
        for (int k = 0; k < 3; k++) { SPOT(x, 1 + k) = bits(o->rest.t.c[k]); SPOT(x, 8 + k) = bits(o->rest.s.c[k]); }
        for (int k = 0; k < 4; k++) SPOT(x, 4 + k) = bits(o->rest.r.c[k]);
        put(&h, x, sizeof x);
        j = o->parent;
    }
    mem_close(&own);
    return ended(&h);
}

typedef struct { const Mesh *m; Box3 room; uint8_t *in; } Looking;
static bool in_room(const Box3 *room, V3 lo, V3 hi) { for (int k = 0; k < 3; k++) if (!(lo.c[k] <= room->hi.c[k] && hi.c[k] >= room->lo.c[k])) return false; return true; }
static void look_some(void *of, size_t from, size_t to) {
    const Looking *w = of;
    for (size_t t = from; t < to; t++) {
        const uint32_t *v = SPAN(w->m->corners, t * 3, 3);
        const V3 a = AT(w->m->at, v[0]), b = AT(w->m->at, v[1]), c = AT(w->m->at, v[2]);
        V3 lo, hi;
        for (int k = 0; k < 3; k++) { lo.c[k] = leastf(leastf(a.c[k], b.c[k]), c.c[k]); hi.c[k] = mostf(mostf(a.c[k], b.c[k]), c.c[k]); }
        w->in[t] = in_room(&w->room, lo, hi);
    }
}
RecipeKey groom_near_within(const Figure *f, Box3 room, unsigned threads) {
    Mem own;
    mem_open(&own);
    const Mesh *x = &f->mesh;
    const Ids part = layer(x, "part"), slot = things_of(x);
    const Words names = names_of(f);
    Flags in = {0};
    SIZED(&own, in, x->corners.n / 3);
    share(in.n, 4096, threads, look_some, &(Looking){x, room, in.p});
    Hash h;
    blake3_hasher_init(&h);
    // Things by the order they are met in: their numbers go up and down with what is worn elsewhere.
    Map3 things = {0};
    uint32_t many = 0;
    for (size_t t = 0; t < in.n; t++) {
        if (!AT(in, t)) continue;
        const uint32_t p = t < part.n ? AT(part, t) : 0, s = t < slot.n ? AT(slot, t) : 0;
        uint32_t n = map_get(&things, p, s, 0);
        if (n == UINT32_MAX) { n = many; many++; map_set(&own, &things, p, s, 0, n); }
        uint32_t is[11] = {n, s < names.n && groom_hairy(AT(names, s))};
        for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) SPOT(is, 2 + c * 3 + k) = bits(AT(x->at, AT(x->corners, t * 3 + (size_t)c)).c[k]);
        put(&h, is, sizeof is);
    }
    // Points by themselves too, for what stirs with a face goes by the nearest.
    Ids nth = {0};
    SIZED(&own, nth, x->at.n);
    FILL(nth, UINT32_MAX);
    uint32_t n = 0;
    for (size_t v = 0; v < x->at.n; v++) {
        const V3 p = AT(x->at, v);
        if (!in_room(&room, p, p)) continue;
        AT(nth, v) = n;
        n++;
        put(&h, &p, sizeof p);
    }
    for (size_t k = 0; k < f->morphs.n; k++) {
        const MoveList moves = AT(f->morphs, k).moves;
        for (size_t i = 0; i < moves.n; i++) {
            const Move *d = &AT(moves, i);
            if (d->v >= nth.n || AT(nth, d->v) == UINT32_MAX) continue;
            const uint32_t is[5] = {(uint32_t)k, AT(nth, d->v), bits(d->by.c[0]), bits(d->by.c[1]), bits(d->by.c[2])};
            put(&h, is, sizeof is);
        }
    }
    mem_close(&own);
    return ended(&h);
}
RecipeKey groom_near_on(const RecipeKey *what, const Figure *f) {
    Mem own;
    mem_open(&own);
    Hash h;
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, what->c, sizeof what->c);
    put_mesh(&own, &h, &f->mesh, (Ids){0});
    const Ids part = layer(&f->mesh, "part"), slot = things_of(&f->mesh);
    PUT(&h, part);
    PUT(&h, slot);
    JsonOut o = json_out(&own, false);
    json_open(&o, '[');
    const Words names = names_of(f);
    for (size_t i = 0; i < names.n; i++) json_say(&o, AT(names, i));
    json_close(&o, ']');
    blake3_hasher_update(&h, o.to.p, o.to.n);
    for (size_t k = 0; k < f->morphs.n; k++) {
        const MoveList moves = AT(f->morphs, k).moves;
        Ids all = {0};
        for (size_t i = 0; i < moves.n; i++) { const Move *d = &AT(moves, i); PUSH(&own, all, d->v); bits3(&own, &all, d->by); }
        PUT(&h, all);
    }
    put_hangs(&own, &h, f->skin);
    mem_close(&own);
    return ended(&h);
}
RecipeKey groom_near_named(const RecipeKey *of, const RecipeKey *near) {
    Hash h;
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, of->c, sizeof of->c);
    blake3_hasher_update(&h, near->c, sizeof near->c);
    return ended(&h);
}
const GroomBefore *groom_near_again(GroomBefores kept, const Figure *f, unsigned threads) {
    for (size_t i = 0; i < kept.n; i++) {
        const GroomBefore *k = &AT(kept, i);
        if (!k->groom->has_room) continue;
        const RecipeKey now = groom_near_within(f, k->groom->room, threads);
        if (!memcmp(now.c, k->near.c, sizeof now.c)) return k;
    }
    return NULL;
}
