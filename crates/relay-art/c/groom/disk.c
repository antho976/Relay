// What of src/groom/near.rs lies on the disk. The Rust writes a groom by its fields in postcard; here it is lists as they lie in memory, and
// what a recipe says (its style, its look) as the words `recipe_debug` has for it, which `recipe_read` takes back to the last bit.
#include "groom/near.h"
#include "groom/cards.h"
#include "file/json.h"

enum { ROOMS = 6 };
typedef struct { Box3 room; RecipeKey near; } Looked;
LIST(Looked, Lookeds);

static ShelfKey key_of(const RecipeKey *k) { ShelfKey o; memcpy(o.b, k->c, sizeof o.b); return o; }

// ---- roots field by field: what lies between them in memory is nothing
static void put_roots(Mem *m, Bytes *to, const GroomRoots *r) {
    const uint32_t n = (uint32_t)r->n;
    SHELF_ONE(m, to, n);
    for (size_t i = 0; i < r->n; i++) {
        const GroomRoot *x = &r->p[i];
        const uint8_t loose = (uint8_t)(x->loose | x->under << 1);
        SHELF_ONE(m, to, x->at); SHELF_ONE(m, to, x->by); SHELF_ONE(m, to, loose); SHELF_ONE(m, to, x->w); SHELF_ONE(m, to, x->lock); SHELF_ONE(m, to, x->part); SHELF_ONE(m, to, x->long_); SHELF_ONE(m, to, x->wide);
    }
}
static bool get_roots(Mem *m, ShelfRead *r, GroomRoots *out) {
    uint32_t n;
    if (!SHELF_THAT(r, n)) return false;
    for (uint32_t i = 0; i < n; i++) {
        GroomRoot x = {0};
        uint8_t loose;
        if (!SHELF_THAT(r, x.at) || !SHELF_THAT(r, x.by) || !SHELF_THAT(r, loose) || !SHELF_THAT(r, x.w) || !SHELF_THAT(r, x.lock) || !SHELF_THAT(r, x.part) || !SHELF_THAT(r, x.long_) || !SHELF_THAT(r, x.wide)) return false;
        x.loose = loose & 1;
        x.under = loose >> 1 & 1;
        PUSH(m, *out, x);
    }
    return true;
}
static void put_hangs(Mem *m, Bytes *to, const Hangs *h) {
    const uint32_t n = (uint32_t)h->n;
    SHELF_ONE(m, to, n);
    for (size_t i = 0; i < h->n; i++) for (int k = 0; k < HANGS; k++) { SHELF_ONE(m, to, h->p[i].c[k].bone); SHELF_ONE(m, to, h->p[i].c[k].by); }
}
static bool get_hangs(Mem *m, ShelfRead *r, Hangs *out) {
    uint32_t n;
    if (!SHELF_THAT(r, n)) return false;
    for (uint32_t i = 0; i < n; i++) {
        Hang h = {0};
        for (int k = 0; k < HANGS; k++) if (!SHELF_THAT(r, h.c[k].bone) || !SHELF_THAT(r, h.c[k].by)) return false;
        PUSH(m, *out, h);
    }
    return true;
}
static void put_flag(Mem *m, Bytes *to, bool is) { const uint8_t b = is; SHELF_ONE(m, to, b); }
static bool get_flag(ShelfRead *r, bool *is) { uint8_t b; if (!SHELF_THAT(r, b)) return false; *is = b; return true; }
static void put_words(Mem *m, Bytes *to, const char *t) { shelf_list(m, to, t, strlen(t) + 1, 1); }
static bool get_words(Mem *m, ShelfRead *r, const char **out) {
    void *p = NULL;
    size_t n = 0;
    if (!shelf_next(m, r, 1, &p, &n) || !n || memchr(p, 0, n) != (char *)p + n - 1) return false;
    *out = p;
    return true;
}
static void put_said(Mem *m, Bytes *to, const Way *w, const void *of) { const Text t = recipe_debug(m, w, of); shelf_list(m, to, t.p, t.n, 1); }
static bool get_said(Mem *m, ShelfRead *r, const Way *w, void *out) {
    void *p = NULL;
    size_t n = 0;
    return shelf_next(m, r, 1, &p, &n) && recipe_read(m, w, (Text){p, n}, out);
}

void groom_near_pack(Mem *m, Bytes *to, const Groom *g) {
    const uint64_t n = g->n;
    put_words(m, to, g->kind);
    put_words(m, to, g->mat);
    put_said(m, to, recipe_way_RStyle(), &g->style);
    put_said(m, to, recipe_way_RLook(), &g->look);
    SHELF_ONE(m, to, g->seed);
    SHELF_ONE(m, to, g->cm);
    SHELF_ONE(m, to, n);
    SHELF_LIST(m, to, g->guides);
    SHELF_LIST(m, to, g->ground);
    SHELF_LIST(m, to, g->roof);
    put_hangs(m, to, &g->hang);
    put_roots(m, to, &g->roots);
    for (int k = 0; k < 2; k++) put_roots(m, to, &g->locks[k]);
    SHELF_LIST(m, to, g->tie);
    SHELF_LIST(m, to, g->side);
    put_flag(m, to, g->cap);
    if (g->cap) {
        SHELF_LIST(m, to, g->cap->at);
        SHELF_LIST(m, to, g->cap->up);
        SHELF_LIST(m, to, g->cap->much);
        put_hangs(m, to, &g->cap->hang);
        SHELF_LIST(m, to, g->cap->tris);
        SHELF_ONE(m, to, g->cap->mid);
    }
    const uint32_t shapes = (uint32_t)g->stir.n;
    SHELF_ONE(m, to, shapes);
    for (size_t i = 0; i < g->stir.n; i++) { SHELF_ONE(m, to, g->stir.p[i].shape); SHELF_LIST(m, to, g->stir.p[i].by); }
    put_flag(m, to, g->tris.is);
    if (g->tris.is) SHELF_ONE(m, to, g->tris.v);
    SHELF_LIST(m, to, g->free);
    put_flag(m, to, g->swings);
    if (g->swings) { SHELF_ONE(m, to, g->swing.amount); SHELF_ONE(m, to, g->swing.bones); }
    SHELF_ONE(m, to, g->wind);
    put_flag(m, to, g->float_);
    put_flag(m, to, g->varied);
    put_flag(m, to, g->lone);
    SHELF_LIST(m, to, g->tones);
    SHELF_LIST(m, to, g->tips);
    SHELF_LIST(m, to, g->own);
    SHELF_LIST(m, to, g->waves);
    put_roots(m, to, &g->parts);
    put_flag(m, to, g->has_room);
    if (g->has_room) SHELF_ONE(m, to, g->room);
    if (g->cap && g->cap->heads.n) SHELF_LIST(m, to, g->cap->heads);
}
/// Whether each root goes by guides that are there, is of a lock that is and of a part that is.
static bool rooted(const Groom *g, const GroomRoots *r, size_t guides) {
    for (size_t i = 0; i < r->n; i++) {
        const GroomRoot *x = &r->p[i];
        for (int k = 0; k < 3; k++) if (x->by[k] >= guides) return false;
        for (int k = 0; k < 2; k++) if (r != &g->parts && g->locks[k].n && x->lock[k] >= g->locks[k].n) return false;
        if (x->part > g->parts.n) return false;
    }
    return true;
}
/// Whether all in it that says a place of another list says one that is there, and what is by guide or by point is there for each: what was read is
/// asked no more after.
static bool sound(const Groom *g) {
    if (g->n < 2 || g->guides.n % g->n) return false;
    const size_t all = g->guides.n, many = all / g->n, hairs = g->roots.n;
    if (g->ground.n != all || g->roof.n != all || g->hang.n != all || g->tie.n != many || g->side.n != many || g->free.n != many) return false;
    if ((g->own.n && g->own.n != many) || (g->waves.n && g->waves.n != many) || (g->tones.n && g->tones.n != hairs) || (g->tips.n && g->tips.n != hairs)) return false;
    if (!rooted(g, &g->roots, many) || !rooted(g, &g->locks[0], many) || !rooted(g, &g->locks[1], many) || !rooted(g, &g->parts, many)) return false;
    for (size_t i = 0; i < g->stir.n; i++) if (g->stir.p[i].by.n != many) return false;
    const GroomCap *c = g->cap;
    if (!c) return true;
    const size_t n = c->at.n;
    if (c->up.n != n || c->much.n != n || c->hang.n != n) return false;
    for (size_t t = 0; t < c->tris.n; t++) for (int k = 0; k < 3; k++) if (c->tris.p[t].v[k] >= n) return false;
    return true;
}
static bool hung(const Hangs *h, size_t bones) {
    for (size_t i = 0; i < h->n; i++) for (int k = 0; k < HANGS; k++) if (h->p[i].c[k].bone >= bones && h->p[i].c[k].by != 0.f) return false;
    return true;
}
bool groom_near_hung(const Groom *g, size_t bones) { return hung(&g->hang, bones) && (!g->cap || hung(&g->cap->hang, bones)); }
bool groom_near_unpack(Mem *m, const Bytes *from, Groom **out) {
    ShelfRead at = {from->p, from->n}, *r = &at;
    size_t cap = 0;
    Groom *g = mem_grow(m, NULL, &cap, 1, sizeof *g);
    *g = (Groom){0};
    uint64_t n;
    bool has;
    if (!get_words(m, r, &g->kind) || !get_words(m, r, &g->mat) || !get_said(m, r, recipe_way_RStyle(), &g->style) || !get_said(m, r, recipe_way_RLook(), &g->look)) return false;
    if (!SHELF_THAT(r, g->seed) || !SHELF_THAT(r, g->cm) || !SHELF_THAT(r, n) || !SHELF_NEXT(m, r, g->guides) || !SHELF_NEXT(m, r, g->ground) || !SHELF_NEXT(m, r, g->roof)) return false;
    g->n = n;
    if (!get_hangs(m, r, &g->hang) || !get_roots(m, r, &g->roots) || !get_roots(m, r, &g->locks[0]) || !get_roots(m, r, &g->locks[1]) || !SHELF_NEXT(m, r, g->tie) || !SHELF_NEXT(m, r, g->side) || !get_flag(r, &has)) return false;
    GroomCap *has_cap = NULL;                                    // that of more heads than one says at the end where they are
    if (has) {
        cap = 0;
        GroomCap *c = mem_grow(m, NULL, &cap, 1, sizeof *c);
        *c = (GroomCap){0};
        if (!SHELF_NEXT(m, r, c->at) || !SHELF_NEXT(m, r, c->up) || !SHELF_NEXT(m, r, c->much) || !get_hangs(m, r, &c->hang) || !SHELF_NEXT(m, r, c->tris) || !SHELF_THAT(r, c->mid)) return false;
        g->cap = has_cap = c;
    }
    uint32_t shapes;
    if (!SHELF_THAT(r, shapes)) return false;
    for (uint32_t i = 0; i < shapes; i++) {
        GroomShape s = {0};
        if (!SHELF_THAT(r, s.shape) || !SHELF_NEXT(m, r, s.by)) return false;
        PUSH(m, g->stir, s);
    }
    if (!get_flag(r, &g->tris.is) || (g->tris.is && !SHELF_THAT(r, g->tris.v)) || !SHELF_NEXT(m, r, g->free) || !get_flag(r, &g->swings)) return false;
    if (g->swings && (!SHELF_THAT(r, g->swing.amount) || !SHELF_THAT(r, g->swing.bones))) return false;
    if (!SHELF_THAT(r, g->wind) || !get_flag(r, &g->float_) || !get_flag(r, &g->varied) || !get_flag(r, &g->lone) || !SHELF_NEXT(m, r, g->tones) || !SHELF_NEXT(m, r, g->tips) || !SHELF_NEXT(m, r, g->own) || !SHELF_NEXT(m, r, g->waves) || !get_roots(m, r, &g->parts) || !get_flag(r, &g->has_room) || (g->has_room && !SHELF_THAT(r, g->room))) return false;
    if (has_cap && r->n) {
        V3s heads = {0};
        if (!SHELF_NEXT(m, r, heads) || heads.n % 3) return false;
        has_cap->heads = heads;
    }
    *out = g;
    return !r->n && sound(g);
}

/// The rooms one groom grew in, and what was there: the last first.
static Lookeds rooms_of(Mem *m, const Shelf *s, const RecipeKey *of) {
    const ShelfKey key = key_of(of);
    Bytes b;
    Lookeds all = {0};
    if (!shelf_get(m, s, "rooms", &key, &b)) return all;
    ShelfRead r = {b.p, b.n};
    if (!SHELF_NEXT(m, &r, all) || r.n) return (Lookeds){0};
    return all;
}
void groom_near_write(Shelf *s, const GroomBefore *g) {
    if (!g->groom->has_room) return;
    Mem own;
    mem_open(&own);
    const RecipeKey name = groom_near_named(&g->of, &g->near);
    const ShelfKey hair = key_of(&name), key = key_of(&g->of);
    Bytes b = {0}, rooms = {0};
    groom_near_pack(&own, &b, g->groom);
    shelf_put(s, "hair", &hair, &b);
    const Lookeds was = rooms_of(&own, s, &g->of);
    Lookeds all = {0};
    PUSH(&own, all, (Looked){g->groom->room, g->near});
    for (size_t i = 0; i < was.n && all.n < ROOMS; i++) if (memcmp(was.p[i].near.c, g->near.c, sizeof g->near.c)) PUSH(&own, all, was.p[i]);
    SHELF_LIST(&own, &rooms, all);
    shelf_put(s, "rooms", &key, &rooms);
    mem_close(&own);
}
bool groom_near_read(Mem *m, const Shelf *s, const RecipeKey *of, const Figure *f, unsigned threads, GroomBefore *out) {
    Mem own;
    mem_open(&own);
    const Lookeds all = rooms_of(&own, s, of);
    bool is = false;
    for (size_t i = 0; i < all.n; i++) {
        const RecipeKey now = groom_near_within(f, all.p[i].room, threads);
        if (memcmp(now.c, all.p[i].near.c, sizeof now.c)) continue;
        const RecipeKey name = groom_near_named(of, &now);
        const ShelfKey key = key_of(&name);
        Bytes b;
        Groom *g;
        // The first that fits is the one, whether its hair is there still or not.
        is = shelf_get(m, s, "hair", &key, &b) && groom_near_unpack(m, &b, &g) && groom_near_hung(g, f->joints.n);
        if (is) *out = (GroomBefore){*of, now, g};
        break;
    }
    mem_close(&own);
    return is;
}

// ---- strips and pictures
static void put_piece(Mem *m, Bytes *to, const GroomPiece *p) {
    SHELF_LIST(m, to, p->at); SHELF_LIST(m, to, p->up); SHELF_LIST(m, to, p->side); SHELF_LIST(m, to, p->uv);
    put_hangs(m, to, &p->hang);
    SHELF_LIST(m, to, p->tris); SHELF_LIST(m, to, p->stir); SHELF_LIST(m, to, p->open); SHELF_LIST(m, to, p->tone);
}
/// What is by point is there for each or for none, and nothing asks for a point that is not there.
static bool get_piece(Mem *m, ShelfRead *r, GroomPiece *p) {
    if (!SHELF_NEXT(m, r, p->at) || !SHELF_NEXT(m, r, p->up) || !SHELF_NEXT(m, r, p->side) || !SHELF_NEXT(m, r, p->uv) || !get_hangs(m, r, &p->hang)) return false;
    if (!SHELF_NEXT(m, r, p->tris) || !SHELF_NEXT(m, r, p->stir) || !SHELF_NEXT(m, r, p->open) || !SHELF_NEXT(m, r, p->tone)) return false;
    const size_t n = p->at.n;
    if (p->up.n != n || p->side.n != n || p->uv.n != n || p->hang.n != n || (p->open.n && p->open.n != n) || (p->tone.n && p->tone.n != n)) return false;
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) if (p->tris.p[t].v[k] >= n) return false;
    for (size_t i = 0; i < p->stir.n; i++) if (p->stir.p[i].v >= n) return false;
    return true;
}
bool groom_cards_pack(Mem *m, Bytes *to, const void *of) {
    const GroomCardsList *all = of;
    const uint32_t n = (uint32_t)all->n;
    SHELF_ONE(m, to, n);
    for (size_t i = 0; i < all->n; i++) {
        const GroomCards *c = &all->p[i];
        const uint32_t lods = (uint32_t)c->lods.n, files = (uint32_t)c->files.n;
        const uint64_t drawings = c->drawings;
        JsonOut said_ = json_out(m, false);
        put_words(m, to, c->mat);
        SHELF_ONE(m, to, lods);
        for (size_t k = 0; k < c->lods.n; k++) put_piece(m, to, &c->lods.p[k]);
        SHELF_ONE(m, to, files);
        for (size_t k = 0; k < c->files.n; k++) { SHELF_ONE(m, to, c->files.p[k].is); SHELF_LIST(m, to, c->files.p[k].png); }
        SHELF_ONE(m, to, c->size); SHELF_ONE(m, to, drawings);
        json_put(&said_, &c->said);
        shelf_list(m, to, said_.to.p, said_.to.n, 1);
        const uint32_t notes = (uint32_t)c->notes.n;
        SHELF_ONE(m, to, notes);
        for (size_t k = 0; k < c->notes.n; k++) put_words(m, to, c->notes.p[k]);
    }
    return true;
}
bool groom_cards_unpack(Mem *m, const Bytes *from, GroomCardsList *out) {
    ShelfRead at = {from->p, from->n}, *r = &at;
    uint32_t n, lods, files, notes;
    *out = (GroomCardsList){0};
    if (!SHELF_THAT(r, n)) return false;
    for (uint32_t i = 0; i < n; i++) {
        GroomCards c = {0};
        uint64_t drawings;
        Bytes said_ = {0};
        JsonWrong w;
        if (!get_words(m, r, &c.mat) || !SHELF_THAT(r, lods) || !lods) return false;
        for (uint32_t k = 0; k < lods; k++) { GroomPiece p = {0}; if (!get_piece(m, r, &p)) return false; PUSH(m, c.lods, p); }
        if (!SHELF_THAT(r, files)) return false;
        for (uint32_t k = 0; k < files; k++) { GroomPic p = {0}; if (!SHELF_THAT(r, p.is) || p.is > GROOM_GLOW || !SHELF_NEXT(m, r, p.png)) return false; PUSH(m, c.files, p); }
        if (!SHELF_THAT(r, c.size) || !SHELF_THAT(r, drawings) || !SHELF_NEXT(m, r, said_) || !json_read(m, said_.p, said_.n, &c.said, &w)) return false;
        c.drawings = (size_t)drawings;
        if (!SHELF_THAT(r, notes)) return false;
        for (uint32_t k = 0; k < notes; k++) { const char *one; if (!get_words(m, r, &one)) return false; PUSH(m, c.notes, one); }
        PUSH(m, *out, c);
    }
    return !r->n;
}
