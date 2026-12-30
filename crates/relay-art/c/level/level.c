// See level.h.
#include "level/level.h"
#include "ask/ask.h"
#include "level/fall.h"
#include "paint/walk.h"
#include "place/in.h"
#include <time.h>

// ---- one again in another memory, with nothing in it that points out of there
static Text text_of(Mem *m, Text t) { Bytes b = {0}; bytes_put(m, &b, t.p, t.n); bytes_put(m, &b, "", 1); return (Text){(const char *)b.p, t.n}; }
static Json json_of(Mem *m, const Json *j) {
    JsonOut o = json_out(m, false); Json out; JsonWrong w;
    json_put(&o, j);
    if (!json_read(m, o.to.p, o.to.n, &out, &w)) give_up("JSON that is none once it is written");
    return out;
}
static LevelAll again(Mem *m, const LevelAll *l) {
    LevelAll o = *l;
    o.placed = (RPlaceds){0}; o.of.placed = (PlacePlaceds){0}; o.of.strewn = (PlaceStrewns){0}; o.of.said = (RTexts){0}; o.of.spray = (PlaceSprays){0};
    for (size_t i = 0; i < l->placed.n; i++) { RPlaced p = l->placed.p[i]; p.mesh = text_of(m, p.mesh); p.kind = text_of(m, p.kind); p.props = json_of(m, &p.props); p.span.file = text_of(m, p.span.file); PUSH(m, o.placed, p); }
    for (size_t i = 0; i < l->of.strewn.n; i++) {
        const PlaceStrewn *s = &l->of.strewn.p[i]; PlaceStrewn n = {.mesh = text_of(m, s->mesh)};
        SIZED(m, n.twins, s->twins.n);
        copy(n.twins.p, s->twins.p, s->twins.n * sizeof *n.twins.p);
        PUSH(m, o.of.strewn, n);
    }
    for (size_t i = 0; i < l->of.said.n; i++) PUSH(m, o.of.said, text_of(m, l->of.said.p[i]));
    for (size_t i = 0; i < l->of.spray.n; i++) PUSH(m, o.of.spray, l->of.spray.p[i]);
    o.marks = (DecalLots){0};
    for (size_t i = 0; i < l->marks.n; i++) {
        const DecalLot *s = &l->marks.p[i]; DecalLot n = {.sheet = text_of(m, s->sheet)};
        SIZED(m, n.laid, s->laid.n); SIZED(m, n.at, s->at.n); SIZED(m, n.normal, s->normal.n); SIZED(m, n.uv, s->uv.n);
        copy(n.laid.p, s->laid.p, s->laid.n * sizeof *n.laid.p); copy(n.at.p, s->at.p, s->at.n * sizeof *n.at.p); copy(n.normal.p, s->normal.p, s->normal.n * sizeof *n.normal.p); copy(n.uv.p, s->uv.p, s->uv.n * sizeof *n.uv.p);
        PUSH(m, o.marks, n);
    }
    return o;
}

// ---- those asked for last
void level_keep(LevelKept *k) { *k = (LevelKept){0}; if (pthread_mutex_init(&k->lock, NULL)) give_up("no lock to be had"); }
void level_forget(LevelKept *k) {
    for (size_t i = 0; i < LEVEL_KEPT; i++) if (k->had[i].is) mem_close(&k->had[i].mem);
    pthread_mutex_destroy(&k->lock);
}
static bool had(LevelKept *k, const uint8_t key[32], Mem *m, LevelAll *out) {
    bool is = false;
    pthread_mutex_lock(&k->lock);
    for (size_t i = 0; i < LEVEL_KEPT && !is; i++) if (k->had[i].is && !memcmp(k->had[i].key, key, 32)) { *out = again(m, k->had[i].is); k->had[i].when = ++k->asked; is = true; }
    pthread_mutex_unlock(&k->lock);
    return is;
}
static void put(LevelKept *k, const uint8_t key[32], const LevelAll *l) {
    size_t at = 0, cap = 0;
    pthread_mutex_lock(&k->lock);
    // Where there is none, or the one nobody asked for the longest; the same, if somebody else was as slow.
    for (size_t i = 0; i < LEVEL_KEPT; i++) { if (k->had[i].is && !memcmp(k->had[i].key, key, 32)) { at = i; break; } if (k->had[i].when < k->had[at].when) at = i; }
    if (k->had[at].is) mem_close(&k->had[at].mem);
    mem_open(&k->had[at].mem);
    LevelAll *one = mem_grow(&k->had[at].mem, NULL, &cap, 1, sizeof *one);
    *one = again(&k->had[at].mem, l);
    copy(k->had[at].key, key, 32);
    k->had[at].is = one;
    k->had[at].when = ++k->asked;
    pthread_mutex_unlock(&k->lock);
}

// ---- on the shelf: another process laid it again, seconds long where much falls, though nothing in it had changed
static void text_io(Io *o, Text *t) {
    Bytes b = {0};
    if (o->to) { shelf_list(o->m, o->to, t->p, t->n, 1); return; }
    LIST_IO(o, b);
    PUSH(o->m, b, 0);                       // read to its end by some
    *t = (Text){(const char *)b.p, b.n - 1};
}
static void json_io(Io *o, Json *j) {
    Bytes b = {0};
    JsonWrong w;
    if (o->to) { JsonOut t = json_out(o->m, false); json_put(&t, j); shelf_list(o->m, o->to, t.to.p, t.to.n, 1); return; }
    LIST_IO(o, b);
    if (o->ok) o->ok = json_read(o->m, b.p, b.n, j, &w);
}
/// All that `again` copies.
static void level_io(Io *o, LevelAll *l) {
    PlaceLaid *p = &l->of;
    const bool in = !o->to;
    size_t n = many_io(o, l->placed.n);
    for (size_t i = 0; i < n && o->ok; i++) {
        RPlaced one = {0};
        if (!in) one = AT(l->placed, i);
        text_io(o, &one.mesh); text_io(o, &one.kind); text_io(o, &one.span.file);
        ONE_IO(o, one.at); ONE_IO(o, one.rot); ONE_IO(o, one.span.line); ONE_IO(o, one.span.col);
        json_io(o, &one.props);
        if (in && o->ok) PUSH(o->m, l->placed, one);
    }
    n = many_io(o, p->strewn.n);
    for (size_t i = 0; i < n && o->ok; i++) {
        PlaceStrewn s = {0};
        if (!in) s = AT(p->strewn, i);
        text_io(o, &s.mesh);
        LIST_IO(o, s.twins);
        if (in && o->ok) PUSH(o->m, p->strewn, s);
    }
    n = many_io(o, p->said.n);
    for (size_t i = 0; i < n && o->ok; i++) { Text t = {0}; if (!in) t = AT(p->said, i); text_io(o, &t); if (in && o->ok) PUSH(o->m, p->said, t); }
    LIST_IO(o, p->spray);
    flag_io(o, &p->seen); ONE_IO(o, p->eye); ONE_IO(o, p->look); ONE_IO(o, p->lens);
    flag_io(o, &p->sun.is); ONE_IO(o, p->sun.v);
    flag_io(o, &p->open.is); ONE_IO(o, p->open.v);
    n = many_io(o, l->marks.n);
    for (size_t i = 0; i < n && o->ok; i++) {
        DecalLot s = {0};
        if (!in) s = AT(l->marks, i);
        text_io(o, &s.sheet);
        LIST_IO(o, s.laid); LIST_IO(o, s.at); LIST_IO(o, s.normal); LIST_IO(o, s.uv);
        if (in && o->ok && (s.normal.n != s.at.n || s.uv.n != s.at.n || s.at.n % 3)) o->ok = false;
        if (in && o->ok) PUSH(o->m, l->marks, s);
    }
}
static bool lies(Mem *m, const Shelf *s, const uint8_t key[32], LevelAll *out) {
    ShelfKey k;
    Bytes b;
    copy(k.b, key, 32);
    if (!s || !s->dir || !shelf_get(m, s, "level", &k, &b)) return false;
    Io o = {.m = m, .from = {b.p, b.n}, .ok = true};
    level_io(&o, out);
    if (!o.ok || o.from.n) { *out = (LevelAll){0}; return false; }
    return true;
}
static double clock_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec * 1e-6; }
static void lay_down(Shelf *s, const uint8_t key[32], const LevelAll *l, double began) {
    if (!s || !s->dir || clock_ms() - began < s->worth) return;
    Mem own;
    Bytes b = {0};
    ShelfKey k;
    LevelAll one = *l;
    mem_open(&own);
    Io o = {.m = &own, .to = &b, .ok = true};
    level_io(&o, &one);
    copy(k.b, key, 32);
    if (b.n <= SHELF_MOST / 2) shelf_put(s, "level", &k, &b);
    mem_close(&own);
}

// ---- the level
typedef struct { const RTexts *names; const LevelBuilts *built; } Have;
static const LevelBuilt *find(const Have *h, Text name) { for (size_t i = 0; i < h->names->n; i++) if (recipe_alike(h->names->p[i], name)) return h->built->p[i]; return NULL; }
static bool built(void *of, Text name, PlaceBuilt *out) {
    const LevelBuilt *b = find(of, name);
    Box3 box;
    if (!b) return false;
    if (!mesh_box(&b->mesh, &box)) box = (Box3){0};
    *out = (PlaceBuilt){&b->mesh, b->mats, box.lo, box.hi};
    return true;
}
bool level_sky(Mem *m, const RPlace *p, SkyAsk *out) {
    if (!p->sky.is) return false;
    Star *s = star_open(m, NULL);
    // The call that said it has read it already.
    if (!ask_sky(s, &p->sky.v, out)) give_up("a place's sky that is none");
    return true;
}
/// Whether a name is that of a piece of an asset, SM_Vase_S03, and which.
static bool piece_of(Text t, const RAssetRecipe *a, size_t *at) {
    const size_t l = a->name.n;
    if (!a->done || !a->done->shatter || t.n < l + 4 || t.n > l + 6 || memcmp(t.p, a->name.p, l) || t.p[l] != '_' || t.p[l + 1] != 'S') return false;
    *at = 0;
    for (size_t c = l + 2; c < t.n; c++) { if (t.p[c] < '0' || t.p[c] > '9') return false; *at = *at * 10 + (size_t)(t.p[c] - '0'); }
    return true;
}
static bool among(const RTexts *l, Text t) { for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i], t)) return true; return false; }
static void hash(blake3_hasher *h, Text t) { const uint64_t n = t.n; blake3_hasher_update(h, &n, sizeof n); if (t.n) blake3_hasher_update(h, t.p, t.n); }
static void key_of(Mem *m, const RRecipe *r, const RTexts *names, const LevelNeeds *n, uint8_t out[32]) {
    blake3_hasher k;
    blake3_hasher_init(&k);
    hash(&k, call_json_text(m, recipe_way_RPlaceds(), &r->placed));
    hash(&k, call_json_text(m, recipe_way_RFalls(), &r->falls));
    // Where each was said is in what is told of it, and in what is wrong with it.
    hash(&k, recipe_debug(m, recipe_way_RFalls(), &r->falls));
    for (size_t i = 0; i < r->placed.n; i++) hash(&k, recipe_debug(m, recipe_way_RSpan(), &r->placed.p[i].span));
    if (r->place) hash(&k, recipe_debug(m, recipe_way_RPlace(), r->place));
    for (size_t i = 0; i < names->n; i++) hash(&k, names->p[i]);
    for (size_t i = 0; i < r->assets.n; i++) {
        const RAssetRecipe *a = &r->assets.p[i];
        uint8_t own[32];
        // Whether it is there at all is in what is said of a place, whoever asks for it.
        hash(&k, a->name);
        bool in = among(names, a->name); size_t at;
        for (size_t k = 0; k < names->n && !in; k++) in = piece_of(names->p[k], a, &at);
        if (!a->done || !in) continue;
        n->key(n->of, a, own);
        blake3_hasher_update(&k, own, 32);
        hash(&k, recipe_debug(m, recipe_way_RCollide(), &a->done->collide));
    }
    // Marks: as each was said, and how its sheet is cut.
    if (r->marks.n) hash(&k, recipe_debug(m, recipe_way_RMarks(), &r->marks));
    for (size_t i = 0; r->marks.n && i < r->tiles.n; i++) if (r->tiles.p[i].decal) { hash(&k, r->tiles.p[i].name); hash(&k, recipe_debug(m, recipe_way_RDecal(), r->tiles.p[i].decal)); }
    const RCover *turf = r->place ? stead_turf(r, r->place) : NULL;
    if (turf) hash(&k, recipe_debug(m, recipe_way_RCover(), turf));
    blake3_hasher_finalize(&k, out, 32);
}
static void once(Mem *m, RTexts *to, Text t) { if (!among(to, t)) PUSH(m, *to, t); }

static bool fallen(Mem *m, const RRecipe *r, RPlaceds stood, const Have *h, unsigned threads, RPlaceds *out, RTexts *said, LevelWrong *wrong) {
    LIST(FallThing, FallThings);
    FallThings all = {0};
    for (size_t i = 0; i < h->names->n; i++) {
        const LevelBuilt *b = h->built->p[i];
        LIST(FallPiece, FallPieces);
        FallPieces pieces = {0};
        FallThing t = {.name = h->names->p[i]};
        if (!b) continue;
        for (size_t k = 0; k < b->pieces.n; k++) { const LevelPiece *p = &b->pieces.p[k]; PUSH(m, pieces, (FallPiece){&p->mesh, &p->mats, p->at}); }
        for (size_t k = 0; k < r->assets.n; k++) { const RAssetRecipe *a = &r->assets.p[k]; if (recipe_alike(a->name, t.name)) { t.level = a->done && (a->done->collide.is == COLLIDE_MESH || a->done->collide.is == COLLIDE_NO); break; } }
        t.mesh = &b->mesh; t.mats = &b->mats; t.pieces = pieces.p; t.n = pieces.n;
        PUSH(m, all, t);
    }
    const char *why = NULL, *fix = NULL;
    if (level_let_fall(m, stood, r->falls, all.p, all.n, threads, out, said, &wrong->at, &why, &fix)) return true;
    wrong->message = recipe_words(why);
    wrong->fix = fix ? recipe_words(fix) : (Text){0};
    return false;
}
/// Without the line round what is drawn: it stands off from what it goes round, and a mark lies on what is under it.
static Mesh unlined(Mem *m, const LevelBuilt *b) {
    const Layer *slots = mesh_layer(&b->mesh, "mat");
    Flags own = {0};
    if (slots && slots->data.kind != OF_U32) slots = NULL;
    for (size_t f = 0; slots && f < faces_of(&b->mesh); f++) { const uint32_t s = AT(slots->data.u32, f); PUSH(m, own, s >= b->mats.n || !recipe_is(b->mats.p[s], "M_Ink")); }
    for (size_t f = 0; f < own.n; f++) if (!own.p[f]) return mesh_keep(m, &b->mesh, own);
    return b->mesh;
}
/// What was thrown on all that stands there, once it does.
static bool marked(Mem *m, const RRecipe *r, const LevelNeeds *n, const Have *h, LevelAll *out, LevelWrong *wrong) {
    DecalOns there = {0};
    DecalWrong no = {0};
    LIST(Mesh, Meshes);
    Meshes bare = {0};
    SIZED(m, bare, h->names->n);
    for (size_t i = 0; i < bare.n; i++) bare.p[i] = h->built->p[i] ? unlined(m, h->built->p[i]) : (Mesh){0};
    for (size_t i = 0; i < out->placed.n; i++) {
        const RPlaced *p = &out->placed.p[i];
        for (size_t k = 0; k < bare.n; k++) if (h->built->p[k] && recipe_alike(h->names->p[k], p->mesh)) { PUSH(m, there, ((DecalOn){p->mesh, &bare.p[k], xf_at(p->at, p->rot)})); break; }
    }
    if (decal_lie(m, r, &there, n->threads, &out->marks, &out->of.said, &no)) return true;
    *wrong = (LevelWrong){no.at, no.message, no.fix};
    return false;
}
static bool laid(Mem *m, const RRecipe *r, const LevelNeeds *n, const Have *h, LevelAll *out, LevelWrong *wrong) {
    RPlaceds all = {0}; RTexts said = {0};
    if (r->place) {
        SkyAsk sky;
        const bool is = level_sky(m, r->place, &sky);
        const PlaceNeeds needs = {.of = (void *)h, .built = built, .sky = is ? &sky : NULL, .world = n->world, .threads = n->threads};
        if (!stead_lay(m, r, &needs, &out->of, wrong)) return false;
        for (size_t i = 0; i < out->of.placed.n; i++) { const PlacePlaced *p = &out->of.placed.p[i]; PUSH(m, all, (RPlaced){.mesh = p->mesh, .at = p->at, .rot = p->rot, .kind = p->kind, .props = p->props, .span = p->span}); }
        out->of.placed = (PlacePlaceds){0};
    }
    for (size_t i = 0; i < r->placed.n; i++) PUSH(m, all, r->placed.p[i]);
    if (!r->falls.n) { out->placed = all; return !r->marks.n || marked(m, r, n, h, out, wrong); }
    if (!fallen(m, r, all, h, n->threads, &out->placed, &said, wrong)) return false;
    for (size_t i = 0; i < said.n; i++) PUSH(m, out->of.said, said.p[i]);
    return !r->marks.n || marked(m, r, n, h, out, wrong);
}
/// What it is laid by, a tree of every thing that stands there above all, goes once it is.
static bool level_in(Mem *m, const RRecipe *r, const LevelNeeds *n, const Have *h, LevelAll *out, LevelWrong *wrong) {
    Mem own;
    mem_open(&own);
    const bool ok = laid(&own, r, n, h, out, wrong);
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*wrong));
    return ok;
}
bool level_of(Mem *m, const RRecipe *r, const LevelNeeds *n, LevelAll *out, LevelWrong *wrong) {
    *out = (LevelAll){0};
    *wrong = (LevelWrong){0};
    if (level_plain(r)) { out->placed = r->placed; return true; }
    RTexts names = {0}, more = {0}; LevelBuilts got = {0};
    for (size_t i = 0; i < r->placed.n; i++) once(m, &names, r->placed.p[i].mesh);
    for (size_t i = 0; i < r->falls.n; i++) { const RFall *f = &r->falls.p[i]; for (size_t k = 0; k < f->things.n; k++) once(m, &names, f->things.p[k]); if (f->on.is) once(m, &names, f->on.v); }
    if (r->place) more = stead_asks(m, r->place);
    for (size_t i = 0; i < more.n; i++) once(m, &names, more.p[i]);
    uint8_t key[32];
    if (n->kept) {
        key_of(m, r, &names, n, key);
        if (had(n->kept, key, m, out)) return true;
        if (lies(m, n->shelf, key, out)) { put(n->kept, key, out); return true; }
    }
    const double began = clock_ms();
    SIZED(m, got, names.n);
    FILL(got, NULL);
    for (size_t i = 0; i < r->assets.n; i++) {
        const RAssetRecipe *a = &r->assets.p[i];
        for (size_t k = 0; k < names.n && a->done; k++) if (!got.p[k] && recipe_alike(names.p[k], a->name) && !(got.p[k] = n->built(n->of, a, wrong))) return false;
    }
    // A piece of what shatter() broke, by its own name.
    for (size_t k = 0; k < names.n; k++) for (size_t i = 0; i < r->assets.n && !got.p[k]; i++) {
        const RAssetRecipe *a = &r->assets.p[i]; size_t at;
        if (!piece_of(names.p[k], a, &at)) continue;
        const LevelBuilt *of = n->built(n->of, a, wrong);
        if (!of) return false;
        if (at >= of->pieces.n) continue;
        size_t cap = 0; LevelBuilt *one = mem_grow(m, NULL, &cap, 1, sizeof *one);
        *one = (LevelBuilt){.mesh = of->pieces.p[at].mesh, .mats = of->pieces.p[at].mats};
        got.p[k] = one;
    }
    const Have h = {&names, &got};
    if (!level_in(m, r, n, &h, out, wrong)) return false;
    if (n->kept) { put(n->kept, key, out); lay_down(n->shelf, key, out, began); }
    return true;
}

LevelItems level_items(Mem *m, const Text *made, size_t n, const LevelAll *l) {
    LevelItems out = {0};
    if (!l->placed.n) for (size_t i = 0; i < n; i++) PUSH(m, out, (LevelItem){i, xf_none(), NULL});
    for (size_t i = 0; i < l->placed.n; i++) {
        const RPlaced *p = &l->placed.p[i];
        for (size_t k = 0; k < n; k++) if (recipe_alike(made[k], p->mesh)) { PUSH(m, out, (LevelItem){k, xf_at(p->at, p->rot), p}); break; }
    }
    return out;
}
