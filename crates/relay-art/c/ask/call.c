// See call.h.
#include "ask/call.h"
#include "gpu/gpu.h"
#include "ask/thing.h"
#include "far/see.h"
#include "forge/forge.h"
#include "other/blake3/blake3.h"
#include "paint/shelf.h"
#include "render/cover.h"
#include "render/beside.h"
#include "shown/shown.h"
#include "review/cut.h"
#include "solid/hull.h"
#include "forge/forge.h"
#include "view/folder.h"
#include <stdlib.h>
const char *import_over(Mem *m, Bytes *file);                 // model/npz.h

/// Said to the key of a picture, so one drawn by another version is drawn again.
#define DRAWN_BY "render in C 4"
/// The longer side of what an agent is shown, in pixels: about 800 tokens.
enum { SHOWN = 768 };

typedef struct { const char *rel; const RRecipe *is; void *keep, *bodies; } Run;   // keep: what was built of it for its level; bodies: what its figures are made with
LIST(Run, Runs);
typedef struct { const char *of; const Picture *is; } Seen;
LIST(Seen, Seens);
typedef struct { const RTile *of; bool holes; const Tile *is; } Broad;
LIST(Broad, Broads);
typedef struct { const RTile *of; LookTile is; } Had;                                  // two recipes of one picture may have tiles of one name
LIST(Had, Hads);
typedef struct { DrawModel *model; Mem mem; } Heavy;
LIST(Heavy *, Heavies);
/// What was read for one picture, each once, and what it all was, for its key.
typedef struct {
    Mem *m;
    const AskTool *t;
    Star *star;
    const char *rel;
    const RRecipe *recipe;               // NULL: a file is looked at
    Runs runs;
    blake3_hasher seen;
    Seens pictures;
    Broads laid;
    Hads tiles;
    bool small;                          // a draft: what is painted is painted small
    LookKit look;
    SceneTables tables;
    uint32_t shown;                      // all of a figure is seen, on a picture so many pixels long; 0: not all of it
    Notes told;                          // what it is told of that
    bool all;                            // all of each figure is made, whatever of it is seen
    Notes left;                          // the clips of its figures that were not made for it, and whether those would put cloth right
    bool folds;
    bool plain;                          // only its look counts: nobody asks for a part of it by name (ask_thing)
    Heavies heavy;                       // the triangles of the assets in it, which are most of what is held: each in memory of its own
    Doc *no;                             // why there is no picture
} Reader;

static Text text(const char *s) { return (Text){s, strlen(s)}; }
static const char *word(Mem *m, Text t) { return ask_say(m, "%.*s", (int)t.n, t.p); }
static const char *quoted(Reader *r, const char *s) { return word(r->m, opts_quoted(r->star, text(s))); }
static const char *listed(Reader *r, const DrawNames *l) { return l->n ? word(r->m, opts_listed(r->star, l->p, l->n)) : ""; }
static const char *nearest(Reader *r, const char *name, const DrawNames *l) { return star_nearest(r->star, text(name), l->p, l->n); }
static bool fail(Reader *r, const char *why) { r->no = folder_fail(r->m, why); return false; }
static void met(Reader *r, const void *p, size_t n) {
    uint8_t sum[32];
    blake3_hasher one;
    blake3_hasher_init(&one);
    if (n) blake3_hasher_update(&one, p, n);
    blake3_hasher_finalize(&one, sum, sizeof sum);
    blake3_hasher_update(&r->seen, sum, sizeof sum);
}
static const char *hex(Mem *m, blake3_hasher *h) {
    uint8_t sum[32];
    char to[65];
    blake3_hasher_finalize(h, sum, sizeof sum);
    for (size_t i = 0; i < 32; i++) { SPOT(to, i * 2) = "0123456789abcdef"[sum[i] >> 4]; SPOT(to, i * 2 + 1) = "0123456789abcdef"[sum[i] & 15]; }
    to[64] = 0;
    return ask_say(m, "%s", to);
}
static bool bytes_of(Reader *r, const char *rel, Bytes *out, const char **why) {
    if (!folder_read(r->m, r->t->root, rel, out, why)) return false;
    met(r, out->p, out->n);
    return true;
}
/// A recipe that was run, each once.
static bool run_of(Reader *r, const char *rel, const RRecipe **out) {
    for (size_t i = 0; i < r->runs.n; i++) if (!strcmp(r->runs.p[i].rel, rel)) { *out = r->runs.p[i].is; return true; }
    Bytes b;
    const char *why;
    AskWrong w = {0};
    if (!bytes_of(r, rel, &b, &why)) return fail(r, why);
    if (utf8_good(b.p, b.n) != b.n) return fail(r, ask_say(r->m, "%s: stream did not contain valid UTF-8", rel));
    if (!r->t->maker->recipe(r->t->maker->of, r->m, rel, (const char *)b.p, b.n, out, &w)) { r->no = folder_wrong(r->m, rel, w.line, w.col, w.message, w.fix); return false; }
    // The models it reads are part of what it makes; one that is not there is said where it is wanted.
    for (size_t i = 0; i < (*out)->files.n; i++) if (!bytes_of(r, word(r->m, recipe_file_path((*out)->files.p[i].a)), &b, &why)) met(r, NULL, 0);
    PUSH(r->m, r->runs, (Run){rel, *out, NULL, NULL});
    return true;
}

static bool wrongly(Reader *r, const char *rel, const AskWrong *w) { r->no = w->line ? folder_wrong(r->m, rel, w->line, w->col, w->message, w->fix) : folder_fail(r->m, w->message); return false; }
static void **keep_of(Reader *r, const char *rel) { for (size_t i = 0; i < r->runs.n; i++) if (!strcmp(r->runs.p[i].rel, rel)) return &r->runs.p[i].keep; give_up("a recipe that was not run"); }
static void **bodies_of(Reader *r, const char *rel) { for (size_t i = 0; i < r->runs.n; i++) if (!strcmp(r->runs.p[i].rel, rel)) return &r->runs.p[i].bodies; give_up("a recipe that was not run"); }
/// The level of one that was run, or of the same with other eyes in its place.
static bool level_in(Reader *r, const char *rel, const RRecipe *of, LevelAll *out) {
    AskWrong w = {0};
    if (level_plain(of)) { *out = (LevelAll){.placed = of->placed}; return true; }
    if (!r->t->maker->level) return fail(r, "not in C yet: a picture of a place, or of things that were let fall");
    return r->t->maker->level(r->t->maker->of, r->m, r->t->root, keep_of(r, rel), of, out, &w) || wrongly(r, rel, &w);
}
/// (The two "not in C yet" are a test's maker again: service/join.c hands in both.) The mesh of an asset of the recipe that is looked at, as it is finished; NULL where it makes none of that name.
static bool mesh_in(Reader *r, Text name, const Mesh **out) {
    AskWrong w = {0};
    if (!r->t->maker->mesh) return fail(r, "not in C yet: a picture of a place, or of things that were let fall");
    return r->t->maker->mesh(r->t->maker->of, r->m, r->t->root, keep_of(r, r->rel), r->recipe, name, out, &w) || wrongly(r, r->rel, &w);
}

// ---- pictures and tiles
static bool picture(void *of, const char *path, const Picture **out, const char **why) {
    Reader *r = of;
    for (size_t i = 0; i < r->pictures.n; i++) if (!strcmp(r->pictures.p[i].of, path)) { *out = r->pictures.p[i].is; return true; }
    Bytes b;
    size_t cap = 0;
    Picture *p = mem_grow(r->m, NULL, &cap, 1, sizeof *p);
    if (!bytes_of(r, path, &b, why)) return false;
    if (!look_held(r->m, b.p, b.n, r->t->threads, p, why)) { *why = ask_say(r->m, "%s: %s", path, *why); return false; }
    PUSH(r->m, r->pictures, (Seen){path, p});
    *out = p;
    return true;
}
/// `threads`: held tight, for a material; 0: as it is, to be made something of.
static bool unpacked(Mem *m, const Bytes *b, unsigned threads, const Picture **out, const char **why) {
    size_t cap = 0;
    *out = NULL;
    if (!b->n) return true;
    Picture *p = mem_grow(m, NULL, &cap, 1, sizeof *p);
    if (!(threads ? look_held(m, b->p, b->n, threads, p, why) : look_picture(m, b->p, b->n, p, why))) return false;
    *out = p;
    return true;
}
/// The pictures of a tile side by side; the first that will not is told of.
typedef struct { Mem *m; const Bytes *maps; const Picture **out; const char *why[4]; bool bad[4]; unsigned held; } Unpacking;
static void unpack_some(void *of, size_t from, size_t to) { Unpacking *w = of; for (size_t k = from; k < to; k++) SPOT(w->bad, k) = !unpacked(w->m, &w->maps[k], w->held, &w->out[k], &SPOT(w->why, k)); }
static bool unpacked_all(Mem *m, unsigned threads, bool held, const Bytes *maps, const Picture **out, size_t n, const char **why) {
    Unpacking w = {.m = m, .maps = maps, .out = out, .held = held ? threads : 0};
    share(n, 1, threads, unpack_some, &w);
    for (size_t k = 0; k < n; k++) if (SPOT(w.bad, k)) { *why = SPOT(w.why, k); return false; }
    return true;
}
static const RTile *tile_named(const RRecipe *r, const char *name) { for (size_t i = 0; r && i < r->tiles.n; i++) if (recipe_is(r->tiles.p[i].name, name)) return &r->tiles.p[i]; return NULL; }
static bool tile_in(Reader *r, const RTile *t, LookTile *out, const char **why) {
    for (size_t i = 0; i < r->tiles.n; i++) if (r->tiles.p[i].of == t) { *out = r->tiles.p[i].is; return true; }
    AskTile a;
    Mem own;                             // its files go once they are unpacked
    mem_open(&own);
    bool ok = r->t->maker->tile(r->t->maker->of, &own, t, 0, &a);
    if (!ok) *why = "it was stopped";
    *out = (LookTile){.metres = (float)t->metres};
    if (ok) ok = unpacked_all(r->m, r->t->threads, true, a.maps, out->maps, 4, why);
    if (ok && a.grain.n) look_grain(&r->look, a.grain.p, a.grain.n, out->metres, a.strength, &out->grain);
    mem_close(&own);
    if (!ok) return false;
    PUSH(r->m, r->tiles, ((Had){t, *out}));
    return true;
}
/// A tile of the recipe, painted, by its name.
static bool tile(void *of, const char *name, LookTile *out, const char **why) {
    Reader *r = of;
    if (!r->recipe) { *why = ask_say(r->m, "tile %s is of a recipe, and %s is none", quoted(r, name), r->rel); return false; }
    const RTile *t = tile_named(r->recipe, name);
    if (t) return tile_in(r, t, out, why);
    DrawNames all = {0};
    for (size_t i = 0; i < r->recipe->tiles.n; i++) PUSH(r->m, all, word(r->m, r->recipe->tiles.p[i].name));
    const char *near = nearest(r, name, &all), *q = quoted(r, name);
    *why = near ? ask_say(r->m, "%s has no tile %s; did you mean %s?", r->rel, q, quoted(r, near))
        : !all.n ? ask_say(r->m, "%s has no tiles; tex.tile(%s, tex.like(\"stone\"), metres=1) makes one", r->rel, q) : ask_say(r->m, "%s has no tile %s; it has %s", r->rel, q, listed(r, &all));
    return false;
}
/// A tile as a cover or water reads it: small ones of it for what is far off.
static bool wide_tile(Reader *r, const RRecipe *of, Text name, bool holes, const Tile **out, const char **why) {
    const RTile *t = tile_named(of, word(r->m, name));
    const Picture *p[3];
    AskTile a;
    if (!t) { *why = "a cover without its tile"; return false; }
    for (size_t i = 0; i < r->laid.n; i++) if (r->laid.p[i].of == t && r->laid.p[i].holes == holes) { *out = r->laid.p[i].is; return true; }
    Mem own;
    mem_open(&own);
    bool ok = r->t->maker->tile(r->t->maker->of, &own, t, r->small ? 256 : 0, &a);
    if (!ok) *why = "it was stopped";
    if (ok) ok = unpacked_all(&own, r->t->threads, false, a.maps, p, 3, why);
    if (ok && !p[0]) { *why = "a tile without colour"; ok = false; }
    Tile *laid = NULL;
    if (ok) laid = laid_tile(r->m, p[0], p[1], p[2], holes, r->t->threads);
    else *why = ask_say(r->m, "%s", *why);
    mem_close(&own);
    if (!ok) return false;
    laid_tight(r->m, laid, r->t->threads);
    *out = laid;
    PUSH(r->m, r->laid, ((Broad){t, holes, *out}));
    return true;
}
/// Lays a recipe's covers on the materials that have their names.
static bool covered(Reader *r, const RRecipe *of, LookMats *mats, const char **why) {
    static const V3 WHITE = {{1.f, 1.f, 1.f}};
    const float rain = of->place && of->place->rain.is ? (float)of->place->rain.v : 0.f;
    for (size_t i = 0; i < mats->n; i++) {
        Material *a = &mats->p[i].mat;
        const RWater *w = NULL;
        const RCover *c = NULL;
        for (size_t k = 0; k < of->waters.n && !w; k++) if (recipe_is(of->waters.p[k].name, a->name)) w = &of->waters.p[k];
        for (size_t k = 0; k < of->covers.n && !c; k++) if (recipe_is(of->covers.p[k].name, a->name)) c = &of->covers.p[k];
        // What is no cover is wetted as it is: darker as it is rough, and smoother.
        if (rain > 0.f && a->glass <= 0.f && a->emit.c[0] == 0.f && a->emit.c[1] == 0.f && a->emit.c[2] == 0.f && !c && !w) {
            const float k = leastf(rain * 1.6f, 1.f), by = 1.f - 0.42f * k * (1.f - a->metal) * (a->orm_map.of ? 0.7f : a->rough);
            a->color = mul(a->color, by);
            a->rough *= 1.f - 0.52f * k;
        }
        if (w) {
            const Tile *ripples, *white;
            if (!wide_tile(r, of, w->ripples, w->falls && recipe_alike(w->ripples, w->white), &ripples, why) || !wide_tile(r, of, w->white, w->falls, &white, why)) return false;
            a->water = laid_water(r->m, w, ripples, white);
            mats->p[i].guessed = false;
            if (w->falls) { a->holes = HOLES_BLEND; a->over = .5f; a->color_map = a->normal_map = a->orm_map = (MatLaid){0}; }
            else material_tint_over(a, v3((float)w->color.c[0], (float)w->color.c[1], (float)w->color.c[2]), (float)w->clear);
        } else if (c) {
            LIST(const Tile *, Tiles);
            Tiles tiles = {0};
            for (size_t k = 0; k < c->coats.n; k++) { const Tile *one; if (!wide_tile(r, of, c->coats.p[k].tile, false, &one, why)) return false; PUSH(r->m, tiles, one); }
            a->cover = laid_cover(r->m, c, tiles.p, tiles.n);
            a->metal = 0.f;
            mats->p[i].guessed = false;
            a->color_map = a->normal_map = a->orm_map = (MatLaid){0};
        } else if (!a->color_map.of && a->glass <= 0.f) {
            // A tile called T_Bark is what Bark is of, here as in a game.
            const RTile *t = tile_named(of, ask_say(r->m, "T_%s", a->name));
            if (t && t->decal) t = NULL;
            for (size_t k = 0; !t && k < of->tiles.n; k++) if (of->tiles.p[k].decal && !strcmp(decal_mat(r->m, of->tiles.p[k].name), a->name)) t = &of->tiles.p[k];
            LookTile l;
            if (!t) continue;
            if (!tile_in(r, t, &l, why)) return false;
            float by = 1.f / mostf(l.metres, 1e-6f);
            a->color_map = l.maps[0] ? material_laid(l.maps[0], by) : (MatLaid){0};
            a->normal_map = l.maps[1] ? material_laid(l.maps[1], by) : (MatLaid){0};
            a->orm_map = l.maps[2] ? material_laid(l.maps[2], by) : (MatLaid){0};
            // Marks: there where their picture is, and what glows of them does.
            if (t->decal) { a->holes = HOLES_BLEND; if (l.maps[3]) { a->emit_map = material_laid(l.maps[3], by); a->emit = mul(WHITE, 3.f); } }
            a->bump = 1.f;
            a->color = WHITE;
            a->rough = a->metal = 1.f;
            mats->p[i].guessed = false;
            a->grain = l.grain;
            a->grain.by = by;
        }
    }
    return true;
}

// ---- the things
static bool same_text(const char *a, const char *b) { return a == b || (a && b && !strcmp(a, b)); }
static bool same_worn(const Without *a, const Without *b) {
    bool same = a->is == b->is && a->names.n == b->names.n;
    for (size_t i = 0; same && i < a->names.n; i++) same = !strcmp(a->names.p[i], b->names.p[i]);
    return same;
}
typedef struct { ThingAsk ask; Xf put; Twins many; const DecalLot *marks; } Stand;  // many: where it is, there many times; marks: it is no thing but what lies on them
LIST(Stand, Stands);
typedef struct { const char *of, *figure; MaybeOn cards; const DrawModel *model, *combed; const struct Figure *made; LookMats mats; Without without; } Dressed;
LIST(Dressed, Dresseds);
static DrawNames made_by(Reader *r, const RRecipe *of) {
    DrawNames all = {0};
    for (size_t i = 0; i < of->assets.n; i++) if (of->assets.p[i].done) PUSH(r->m, all, word(r->m, of->assets.p[i].name));
    for (size_t i = 0; i < of->figures.n; i++) PUSH(r->m, all, word(r->m, of->figures.p[i].name));
    return all;
}
/// Whether a name is that of a piece: `SM_Rock_S03` of `SM_Rock`.
static bool piece(const char *name, Text of) {
    size_t k = 0;
    if (strncmp(name, of.p, of.n) || strncmp(name + of.n, "_S", 2)) return false;
    for (const char *p = name + of.n + 2; *p; p++, k++) if (*p < '0' || *p > '9') return false;
    return k >= 2;
}
/// `unknown` of src/service.rs, and of what is made by that name which asset, if it is one.
bool ask_known(Mem *m, Star *s, const RRecipe *of, const char *name, const RAssetRecipe **out, const char **why) {
    DrawNames have = {0};
    bool is = false;
    *out = NULL;
    for (size_t i = 0; i < of->assets.n; i++) {
        const RAssetRecipe *a = &of->assets.p[i];
        PUSH(m, have, word(m, a->name));
        if (!*out && (recipe_is(a->name, name) || piece(name, a->name))) { *out = a; is = true; }
    }
    for (size_t i = 0; i < of->figures.n; i++) { PUSH(m, have, word(m, of->figures.p[i].name)); is |= recipe_is(of->figures.p[i].name, name); }
    for (size_t i = 0; i < of->tiles.n; i++) { PUSH(m, have, word(m, of->tiles.p[i].name)); is |= recipe_is(of->tiles.p[i].name, name); }
    for (size_t i = 0; i < of->effects.n; i++) { PUSH(m, have, word(m, of->effects.p[i].name)); is |= recipe_is(of->effects.p[i].name, name); }
    if (is) {
        for (size_t i = 0; i < of->assets.n; i++) if (!of->assets.p[i].done && recipe_is(of->assets.p[i].name, name)) { *why = ask_say(m, "%s has no done(), so it is never built: end it with .done()", name); return false; }
        return true;
    }
    const char *near = star_nearest(s, text(name), have.p, have.n), *q = word(m, opts_quoted(s, text(name)));
    *why = ask_say(m, "the recipe has nothing named %s%s; it has %s", q, near ? ask_say(m, "; did you mean %s?", word(m, opts_quoted(s, text(near)))) : "", have.n ? word(m, opts_listed(s, have.p, have.n)) : "nothing");
    return false;
}
static bool known(Reader *r, const RRecipe *of, const char *name, const RAssetRecipe **out) { const char *why; return ask_known(r->m, r->star, of, name, out, &why) || fail(r, why); }
/// Gives a painted asset's faces the names of what the recipe made them of: its file has but the one material they were painted on, and
/// `at="Wick"` is still to be found.
static void named_again(Mem *m, DrawModel *f, const Mesh *own, const RAssetRecipe *a) {
    const Layer *part = mesh_layer(own, "part");
    DrawNames names = {0};
    Ids of = {0};
    if (!part || part->data.kind != OF_U32) return;
    for (size_t i = 0; i < a->parts.n; i++) for (int in = 0; in < 2; in++) {
        const RPart *p = &a->parts.p[i];
        if (in && !p->inside.is) continue;
        const char *n = word(m, in ? p->inside.v : p->mat);
        size_t k = 0;
        while (k < names.n && strcmp(names.p[k], n)) k++;
        if (k == names.n) PUSH(m, names, n);
    }
    for (size_t t = 0; t < part->data.u32.n; t++) {
        size_t p = part->data.u32.p[t], k = 0;
        while (p < a->parts.n && k + 1 < names.n && !recipe_is(a->parts.p[p].mat, names.p[k])) k++;
        PUSH(m, of, p < a->parts.n ? (uint32_t)k : UINT32_MAX);
    }
    viewed_named(m, f, own, of, names);
}
/// A figure as it is drawn: with the strips that stand for its hair in a game, and once more with the hair itself.
static void bodied(Reader *r, const ThingAsk *t, const ShownFigure *f, bool draft, Dressed *out, Notes *notes) {
    const bool combed = f->combed && (draft || !t->cards.is || !t->cards.on);
    out->mats = look_of(&r->look, &f->look, f->whole->mats.p, f->whole->mats.n, notes);
    // What the build says of joints and hands that hold nothing, one who only looks at pictures hears too.
    for (size_t i = 0; i < f->grips.n; i++) PUSH(r->m, *notes, f->grips.p[i]);
    out->model = f->whole;
    out->combed = combed ? f->combed : NULL;
    out->made = f->made;
    // By the strand alone where that is asked for, or it has no strips.
    if (combed && ((t->cards.is && !t->cards.on) || !f->hairy)) { out->model = f->combed; out->combed = NULL; }
}
static bool a_file(Reader *r, const ThingAsk *t, const char *name, const Bytes *b, Dressed *out, Notes *notes) {
    static const uint8_t NONE[32];
    ShownFigure f;
    uint8_t key[32];
    const char *why;
    if (!shown_file(r->m, b->p, b->n, name, r->t->threads, &f, &why)) return fail(r, ask_say(r->m, "%s: %s", t->of, why));
    // The real hairs beside it are its hair by the strand, as a figure of a recipe has that.
    if (r->t->hairs && !(t->cards.is && t->cards.on)) {
        why = NULL;
        f.combed = (DrawModel *)(uintptr_t)r->t->hairs(r->m, r->t, t, f.whole, key, &why);
        if (f.combed) f.hairy = true;
        // Others are another picture; one without any has the key it always had.
        if (memcmp(key, NONE, sizeof key)) met(r, key, sizeof key);
        if (why) PUSH(r->m, *notes, ask_say(r->m, "%s: its hair is strips here: %s", t->of, why));
    }
    bodied(r, t, &f, false, out, notes);
    LookReliefs reliefs = {0};
    for (size_t i = 0; i < out->mats.n; i++) PUSH(r->m, reliefs, &out->mats.p[i].mat.normal_map);
    look_by_tangents(r->m, b->p, b->n, reliefs);
    return true;
}
static bool a_figure(Reader *r, const ThingAsk *t, const RRecipe *of, const char *rel, const char *name, const FigWant *want, Dressed *out, Notes *notes) {
    Mem *m = r->m;
    const AskBody ask = {name, r->small, r->shown, r->all ? (FigWant){0} : *want};
    AskFigure made;
    AskWrong w = {0};
    ShownFigure f;
    const char *why;
    if (!r->t->maker->figure) return fail(r, "not in C yet: a figure in a picture");           // a test's maker: ask_maker and service/join.c have all of it
    if (t->without.is) of = shown_whole(m, of, name);
    if (!r->t->maker->figure(r->t->maker->of, m, r->t->root, bodies_of(r, rel), of, &ask, &made, &w)) return wrongly(r, rel, &w);
    for (size_t i = 0; i < made.unmade.n; i++) {
        bool had = false;
        for (size_t k = 0; k < r->left.n; k++) had |= !strcmp(r->left.p[k], made.unmade.p[i]);
        if (!had) PUSH(m, r->left, made.unmade.p[i]);
    }
    if (made.draft) PUSH(m, r->told, ask_say(m, "%s is a draft: cloth that had to fall anew fell as a coarser sheet, so its folds are not the ones it will have, nothing is mended where it comes through in a pose, and its hair hangs still. Without draft it is made whole", name));
    if (r->shown && !r->small && made.maps.n && made.maps.p[0].size < made.asked)
        PUSH(m, r->told, ask_say(m, "%s is painted at %u px here, all that a picture of this size can show of its %u: a nearer or larger one, and its file, have it whole", name, made.maps.p[0].size, made.asked));
    if (t->without.names.n && !(made.is = (struct Figure *)(uintptr_t)shown_without(m, made.is, &t->without.names, &why))) return fail(r, why);
    if (!shown_figure(m, made.is, &made.maps, name, r->t->threads, &f, &why)) return fail(r, why);
    r->folds |= made.unmade.n && f.folds;
    bodied(r, t, &f, made.draft, out, notes);
    return true;
}
/// The model asked for, and what it is made of. An asset or a figure by its name, or a file. `want`: what of a figure is seen.
static bool model_of(Reader *r, const ThingAsk *t, const FigWant *want, Dressed *to, Notes *notes) {
    size_t cap = 0;
    DrawModel *out = mem_grow(r->m, NULL, &cap, 1, sizeof *out);
    LookMats *mats = &to->mats;
    const char *why = NULL, *rel = r->rel, *name = t->of, *file = strrchr(t->of, '/');
    Bytes b = {0};
    Look look;
    Notes unsaid = {0};
    if (folder_figure(t->of)) {
        if (t->without.is) return fail(r, ask_say(r->m, "%s is a file: `without` leaves off what a figure of a recipe has on; of a file, mats={\"Coat\": {\"alpha\": 0}} hides a material", t->of));
        if (!bytes_of(r, t->of, &b, &why)) return fail(r, why);
        if ((why = import_over(r->m, &b))) return fail(r, ask_say(r->m, "%s: %s", t->of, why));
        file = file ? file + 1 : t->of;
        name = ask_say(r->m, "%.*s", (int)(strlen(file) - 4), file);
        return a_file(r, t, name, &b, to, notes);
    } else {
        size_t n = strlen(t->of);
        if (n > 5 && !strcmp(t->of + n - 5, ".star")) {
            if (!t->figure) return fail(r, ask_say(r->m, "%s: say which asset or figure of it with `figure`", t->of));
            rel = t->of;
            name = t->figure;
        } else if (folder_figure(r->rel)) return fail(r, ask_say(r->m, "%s is not a file; `of` names a .glb, an .fbx, or a .star with `figure`", quoted(r, t->of)));
        const RRecipe *of;
        const RAssetRecipe *a;
        AskWrong w = {0};
        if (!run_of(r, rel, &of) || !known(r, of, name, &a)) return false;
        for (size_t i = 0; i < of->figures.n; i++) if (recipe_is(of->figures.p[i].name, name)) return a_figure(r, t, of, rel, name, want, to, notes);
        if (t->without.is) return fail(r, ask_say(r->m, "%s is no figure: `without` leaves off what a figure of a recipe has on", t->of));
        to->model = out;
        bool again = !r->plain && a && a->texture && recipe_is(a->name, name);
        const bool stands = a && a->stand && recipe_is(a->name, name);
        Mesh own = {0};
        // Of what it is made of only what is drawn stays: no file, no picture in its packed form.
        Mem made;
        mem_open(&made);
        if (a && !r->t->maker->asset(r->t->maker->of, &made, r->t->root, of, a, name, r->small ? 1024 : 0, &b, again || stands ? &own : NULL, &w)) {
            MEM_KEEP(r->m, &made, MEM_ROOT(w));
            r->no = w.line ? folder_wrong(r->m, rel, w.line, w.col, w.message, w.fix) : folder_fail(r->m, w.message);
            return false;
        }
        if (!b.n) {
            mem_close(&made);
            DrawNames all = made_by(r, of);
            const char *near = nearest(r, name, &all);
            return fail(r, near ? ask_say(r->m, "%s makes no %s; did you mean %s?", rel, quoted(r, name), quoted(r, near)) : ask_say(r->m, "%s makes no %s; it makes %s", rel, quoted(r, name), listed(r, &all)));
        }
        LookKit kit;                         // of its own: the pictures it unpacks go with `made`
        look_kit(&kit, &made, r->look.shelf, r->look.threads);
        Notes said = {0};
        if (!viewed_read_by(&made, b.p, b.n, name, r->t->threads, out, &look, &unsaid, &why)) { MEM_KEEP(r->m, &made, MEM_ROOT(why)); return fail(r, why); }
        if (again) named_again(&made, out, &own, a);
        AfarFacts far;
        if (stands && afar_facts(a, &own, &far)) { size_t one = 0; AfarFacts *f = mem_grow(&made, NULL, &one, 1, sizeof *f); *f = far; out->stand = f; }
        *mats = look_of(&kit, &look, out->mats.p, out->mats.n, &said);
        // What is laid on a painted thing with nothing to hold it is seen in no picture of it.
        ForgeLooks loose = {0};
        if (again && !a->scenic && !a->itself && !strchr(t->of, '.')) loose = unheld_looks(&made, &own, &a->parts, r->t->threads);
        for (size_t i = 0; i < loose.n; i++) PUSH(&made, said, ask_say(&made, "%s: %s. %s", name, loose.p[i].message, loose.p[i].fix));
        if (!r->plain && !out->stand) {
            cap = 0;
            Heavy *h = mem_grow(r->m, NULL, &cap, 1, sizeof *h);
            const MemRoot mesh_[] = {MEM_ROOT(out->mesh)};
            h->model = out;
            mem_open(&h->mem);
            mem_part(&h->mem, &made, mesh_, 1);
            PUSH(r->m, r->heavy, h);
        }
        MEM_KEEP(r->m, &made, MEM_ROOT(*out), MEM_ROOT(*mats), MEM_ROOT(said));
        for (size_t i = 0; i < said.n; i++) PUSH(r->m, *notes, said.p[i]);
        return true;
    }
}
/// What an ask says of materials, laid over what they are: `"*"` first, then each by its name.
/// A stuff that nothing is known of is drawn plain and grey, which looks as if it had been meant.
static void unknown(Reader *r, const char *of, const char *like) {
    if (!like || look_knows(r->m, like)) return;
    const char *t = ask_say(r->m, "%s: nothing is known of \"%s\", so it is drawn plain and grey: say a colour, or a stuff such as oak, steel, leather or concrete", of, like);
    for (size_t i = 0; i < r->told.n; i++) if (!strcmp(r->told.p[i], t)) return;
    PUSH(r->m, r->told, t);
}
static bool dress(Reader *r, LookMats *mats, const NamedMats *says, Flags *used) {
    LookFrom from = {r, picture, tile};
    for (int pass = 0; pass < 2; pass++) for (size_t i = 0; i < says->n; i++) {
        const NamedMat *s = &says->p[i];
        if (!strcmp(s->name, "*") == (pass == 1)) continue;
        for (size_t k = 0; k < mats->n; k++) {
            const char *why;
            LookMat was = mats->p[k];
            if (pass && strcmp(was.mat.name, s->name)) continue;
            if (!look_onto(r->m, &s->mat, &was, &from, &mats->p[k], &why)) return fail(r, why);
            unknown(r, s->name, s->mat.like);
            AT(*used, i) = true;
        }
    }
    return true;
}
static int by_name(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }
static bool no_mat(Reader *r, const char *name, DrawNames all) {
    r->left = (Notes){0};                    // its clips would have none of that name either
    DrawNames once = {0};
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_name);
    for (size_t i = 0; i < all.n; i++) if (!i || strcmp(all.p[i], all.p[i - 1])) PUSH(r->m, once, all.p[i]);
    const char *near = nearest(r, name, &once);
    return fail(r, near ? ask_say(r->m, "nothing in the picture is made of %s; did you mean %s?", quoted(r, name), quoted(r, near)) : ask_say(r->m, "nothing in the picture is made of %s; there are %s", quoted(r, name), listed(r, &once)));
}
static Flags unused(Mem *m, size_t n) { Flags f = {0}; SIZED(m, f, n); FILL(f, false); return f; }
static bool hull(Mem *m, V3s points, V3s *at, Tris *tris) { Hull h; if (!hull_sound(m, points, &h)) return false; *at = h.at; *tris = h.tris; return true; }

bool ask_effect(Mem *m, Star *s, const RRecipe *r, const char *rel, const char *name, FxAsk *out, const char **why) {
    DrawNames all = {0};
    for (size_t i = 0; r && i < r->effects.n; i++) {
        const REffectRecipe *e = &r->effects.p[i];
        if (recipe_is(e->name, name)) {
            if (fx_read(s, &e->ask, text(name), out)) return true;
            *why = word(m, star_wrong(s)->why);
            return false;
        }
        PUSH(m, all, word(m, e->name));
    }
    const char *near = star_nearest(s, text(name), all.p, all.n), *q = word(m, opts_quoted(s, text(name)));
    *why = near ? ask_say(m, "%s has no effect %s; did you mean %s?", rel, q, word(m, opts_quoted(s, text(near))))
        : !all.n ? ask_say(m, "%s has no effects; effect(%s, \"orb\", at=\"hand_r\") makes one", rel, q) : ask_say(m, "%s has no effect %s; it has %s", rel, q, word(m, opts_listed(s, all.p, all.n)));
    return false;
}
static bool an_effect(Reader *r, const char *name, FxAsks *fx) {
    FxAsk a;
    const char *why;
    if (!ask_effect(r->m, r->star, r->recipe, r->rel, name, &a, &why)) return fail(r, why);
    PUSH(r->m, *fx, a);
    return true;
}

// ---- what is said
static const char *number(Mem *m, double x) {
    char t[REAL_ROOM];
    size_t n = real_text(x, t);
    if (n > 2 && !memcmp(t + n - 2, ".0", 2)) n -= 2;
    return ask_say(m, "%.*s", (int)n, t);
}
Doc *ask_number32(Mem *m, float x) {
    char t[REAL_ROOM];
    Doc *d = stuff_doc_whole(m, 0);
    d->n = real32_text(x, t);
    d->text = ask_say(m, "%.*s", (int)d->n, t);
    return d;
}
static const char *number32(Mem *m, float x) {
    char t[REAL_ROOM];
    size_t n = real32_text(x, t);
    if (n > 2 && !memcmp(t + n - 2, ".0", 2)) n -= 2;
    return ask_say(m, "%.*s", (int)n, t);
}
static void set(Mem *m, Doc *d, const char *k, Doc *is) { stuff_doc_set(m, d, k, is); }
static void set_text(Mem *m, Doc *d, const char *k, const char *t) { stuff_doc_set(m, d, k, stuff_doc_text(m, t)); }
/// Taken out with the rest left in their order.
static void drop(Doc *d, const char *key) {
    for (size_t i = 0; i < d->of.n; i++) if (d->of.p[i].len == strlen(key) && !memcmp(d->of.p[i].key, key, d->of.p[i].len)) { memmove(d->of.p + i, d->of.p + i + 1, (d->of.n - i - 1) * sizeof *d->of.p); d->of.n--; return; }
}
typedef struct { const LookMat *is; const char *of; } Guess;
LIST(Guess, Guesses);
static const char *guessed(Mem *m, Reader *r, const Guesses *g) {
    const char *who = "", *as = "";
    for (size_t i = 0; i < g->n && i < 3; i++) {
        const Material *a = &g->p[i].is->mat;
        char c[8];
        look_hex(a->color, c);
        const char *said = a->glass > 0.f ? "{\"glass\": 1}" : ask_say(m, "{\"color\": \"%.7s\", \"rough\": %s, \"metal\": %s}", c, number(m, draw_round(a->rough, 100.f)), number(m, draw_round(a->metal, 100.f)));
        who = ask_say(m, "%s%s%s of %s", who, i ? ", " : "", a->name, g->p[i].of);
        as = ask_say(m, "%s%s%s: %s", as, i ? ", " : "", quoted(r, a->name), said);
    }
    return ask_say(m, "not painted, so drawn as their names sound: %s%s. As these are now: mats={%s}", who, g->n > 3 ? ask_say(m, " and %zu more", g->n - 3) : "", as);
}
/// A name that a file may have.
static const char *plain(Mem *m, const char *s) {
    Bytes b = {0};
    for (const char *p = s; *p;) {
        size_t n = 1;
        while ((p[n] & 0xc0) == 0x80) n++;
        if (star_plain_name((Text){p, n}, "_-.")) bytes_put(m, &b, p, n); else bytes_put(m, &b, "_", 1);
        p += n;
    }
    size_t from = 0;
    while (from < b.n && b.p[from] == '.') from++;
    while (b.n > from && b.p[b.n - 1] == '.') b.n--;
    return ask_say(m, "%.*s", (int)(b.n - from), b.n ? (const char *)b.p + from : "");
}
/// `Path::file_stem`.
static const char *stem(Mem *m, const char *path) {
    size_t n = strlen(path);
    while (n && path[n - 1] == '/') n--;
    size_t from = n;
    while (from && path[from - 1] != '/') from--;
    if (n == from || (n - from == 2 && !memcmp(path + from, "..", 2))) return "render";
    for (size_t i = n; i > from + 1; i--) if (path[i - 1] == '.') { n = i - 1; break; }
    return ask_say(m, "%.*s", (int)(n - from), path + from);
}

// ---- pictures to look at
Bytes ask_shown(Mem *m, const Print *p, size_t most_, unsigned threads, size_t size[2]) {
    float k = leastf((float)most_ / (float)(p->size[0] > p->size[1] ? p->size[0] : p->size[1]), 1.f);
    size_t to[2];
    for (int i = 0; i < 2; i++) { to[i] = place((double)roundf((float)p->size[i] * k)); if (!to[i]) to[i] = 1; }
    Print s = *p;
    if (k < 1.f) s = print_smaller(m, p, to[0], to[1], threads);
    else { s.px = (RenderPixels){0}; SIZED(m, s.px, p->px.n); copy(s.px.p, p->px.p, p->px.n * sizeof *p->px.p); }
    for (size_t i = 0; i < s.px.n; i++) {
        float *c = s.px.p[i].c, left = 1.f - withinf(c[3], 0.f, 1.f);
        for (int j = 0; j < 3; j++) c[j] += .18f * left;
        c[3] = 1.f;
    }
    size[0] = s.size[0];
    size[1] = s.size[1];
    return print_png(m, &s, false, true, threads);
}
static size_t in(int64_t x, size_t n) { return x < 0 ? 0 : (size_t)x >= n ? n - 1 : (size_t)x; }
static RenderPixel plate_at(const PlateOf *p, int64_t x, int64_t y) {
    const uint8_t *c = AT(p->px, in(y, p->h) * p->w + in(x, p->w)).c;
    RenderPixel o;
    float a = (float)c[3] / 255.f;
    for (int k = 0; k < 3; k++) o.c[k] = material_to_linear((float)c[k] / 255.f) * a;
    o.c[3] = a;
    return o;
}
bool ask_paired(Mem *m, const void *with, size_t n, const float part[4], const Print *print, unsigned threads, Print *out, const char **why) {
    size_t w = print->size[0], h = print->size[1], gap = w / 128 > 2 ? w / 128 : 2, side = place((double)ceilf(mostf((float)w / (part[2] - part[0]), (float)h / (part[3] - part[1]))));
    PlateOf p;
    // Read no finer than it is shown, so that it does not glitter.
    if (!snap_read(m, with, n, side < 16 ? 16 : side > 16384 ? 16384 : side, threads, &p, why)) return false;
    *out = print_empty(m, w * 2 + gap, h);
    for (size_t y = 0; y < h; y++) {
        for (size_t x = 0; x < w; x++) {
            float u = (part[0] + (part[2] - part[0]) * ((float)x + .5f) / (float)w) * (float)p.w - .5f, v = (part[1] + (part[3] - part[1]) * ((float)y + .5f) / (float)h) * (float)p.h - .5f;
            int64_t i = (int64_t)floorf(u), j = (int64_t)floorf(v);
            float s = u - floorf(u), t = v - floorf(v);
            RenderPixel c[4] = {plate_at(&p, i, j), plate_at(&p, i + 1, j), plate_at(&p, i, j + 1), plate_at(&p, i + 1, j + 1)};
            for (int k = 0; k < 4; k++) AT(out->px, y * out->size[0] + x).c[k] = (c[0].c[k] * (1.f - s) + c[1].c[k] * s) * (1.f - t) + (c[2].c[k] * (1.f - s) + c[3].c[k] * s) * t;
        }
        copy(&AT(out->px, y * out->size[0] + w + gap), SPAN(print->px, y * w, w), w * sizeof *print->px.p);
    }
    return true;
}
bool ask_together(Mem *m, const Bytes *all, size_t n, unsigned threads, Bytes *png, size_t size[2], const char **why) {
    size_t cols = 1, high = 0;
    while (cols < n && cols * cols < n) cols++;
    // Each as large as it is shown alone, as far as what looks at it takes: one of four was half as large, and a sheet of one's own was made instead.
    size_t wide_ = cols > 2 ? SHOWN * 2 / cols : SHOWN;
    LIST(PlateOf, Plates);
    Plates p = {0};
    LIST(size_t, Sizes);
    Sizes rows = {0};
    for (size_t i = 0; i < n; i++) { PlateOf one; if (!snap_read(m, all[i].p, all[i].n, wide_, threads, &one, why)) return false; PUSH(m, p, one); }
    size_t widest = 1;
    for (size_t i = 0; i < n; i++) if (p.p[i].w > widest) widest = p.p[i].w;
    if (widest < wide_) wide_ = widest;
    for (size_t i = 0; i < n; i++) { if (i % cols == 0) PUSH(m, rows, 4); if (p.p[i].h + 4 > rows.p[rows.n - 1]) rows.p[rows.n - 1] = p.p[i].h + 4; }
    for (size_t i = 0; i < rows.n; i++) high += rows.p[i];
    size[0] = cols * (wide_ + 4);
    size[1] = high;
    Bytes px = {0};
    SIZED(m, px, size[0] * size[1] * 3);
    FILL(px, 90);
    size_t top = 0;
    for (size_t i = 0; i < n; i++) {
        const PlateOf *a = &p.p[i];
        for (size_t y = 0; y < a->h; y++) for (size_t x = 0; x < a->w && x < wide_; x++) for (size_t k = 0; k < 3; k++) AT(px, ((top + y) * size[0] + i % cols * (wide_ + 4) + x) * 3 + k) = AT(a->px, y * a->w + x).c[k];
        if (i % cols == cols - 1) top += rows.p[i / cols];
    }
    *png = film_png(m, px.p, size);
    return true;
}

// ---- one picture, sheet or film
LIST(const struct Figure *, Bodies);                  // one a thing of the picture: the figure it was made as; NULL for what is none
typedef struct { const char *path; Bytes b; } File;
LIST(File, Files);
typedef struct { Reader *r; Givens given; Bodies bodies; FxAsks fx; const Material *floor; bool fresh; double asked; Text said; bool more; } Set;      // more: another picture is taken of it after this one
static bool written(Reader *r, const Files *files, const char *kept, const char *key, Doc *v) {
    Mem *m = r->m;
    const char *why;
    Doc *all = stuff_doc_list(m), *k = stuff_doc_object(m);
    for (size_t i = 0; i < files->n; i++) {
        const File *f = &files->p[i];
        Doc *one = stuff_doc_list(m);
        blake3_hasher h;
        if (!folder_write(m, r->t->root, f->path, f->b.p, f->b.n, &why)) return fail(r, why);
        blake3_hasher_init(&h);
        blake3_hasher_update(&h, f->b.p, f->b.n);
        stuff_doc_add(m, one, stuff_doc_text(m, f->path));
        stuff_doc_add(m, one, stuff_doc_text(m, hex(m, &h)));
        stuff_doc_add(m, all, one);
    }
    set_text(m, k, "key", key);
    set(m, k, "files", all);
    set(m, k, "answer", v);
    Bytes b = folder_text(m, k);
    if (!folder_write(m, r->t->root, kept, b.p, b.n, &why)) return fail(r, why);
    return true;
}
/// What was said of the same picture before, when all of its files are as they were written.
static Doc *same_as(Reader *r, const char *kept, const char *key) {
    Mem *m = r->m;
    const char *why;
    Bytes b;
    Json j;
    JsonWrong w;
    if (!folder_read(m, r->t->root, kept, &b, &why) || !json_read(m, b.p, b.n, &j, &w) || !json_is(json_get(&j, "key"), key) || json_get(&j, "files")->kind != JSON_LIST || json_get(&j, "answer")->kind != JSON_OBJECT) return NULL;
    const Json *files = json_get(&j, "files");
    for (size_t i = 0; i < files->n; i++) {
        const Json *p = json_at(&files->list[i], 0), *is = json_at(&files->list[i], 1);
        blake3_hasher h;
        Bytes f;
        if (p->kind != JSON_TEXT || !folder_read(m, r->t->root, word(m, (Text){p->text, p->n}), &f, &why)) return NULL;
        blake3_hasher_init(&h);
        if (f.n) blake3_hasher_update(&h, f.p, f.n);
        if (!json_is(is, hex(m, &h))) return NULL;
    }
    Doc *v = stuff_doc(m, json_get(&j, "answer"));
    set(m, v, "cached", stuff_doc_true(m, true));
    return v;
}
static size_t tokens(const size_t size[2]) { return (size[0] * size[1] + 749) / 750; }
static void noted(Mem *m, Doc *v, const Notes *notes, const char *more) {
    if (!notes->n && !more) return;
    Doc *all = stuff_doc_get(v, "notes");
    if (!stuff_doc_is(all, JSON_LIST)) { all = stuff_doc_list(m); set(m, v, "notes", all); }
    for (size_t i = 0; i < notes->n; i++) stuff_doc_add(m, all, stuff_doc_text(m, notes->p[i]));
    if (more) stuff_doc_add(m, all, stuff_doc_text(m, more));
}
static void told(Mem *m, Doc *v, const Doc *report) { for (size_t i = 0; i < report->of.n; i++) stuff_doc_set(m, v, word(m, (Text){report->of.p[i].key, report->of.p[i].len}), report->of.p[i].is); }
static size_t from_rgba(const Print *p) { return p->size[0] * p->size[1]; }
/// A film, and eight of its pictures side by side to look at.
static Doc *filmed(Reader *r, const DrawOut *d, const Ask *ask, const char *name, const char *out, const char *kept, const char *key, Notes notes) {
    static const uint8_t GREY[3] = {118, 118, 118};
    Mem *m = r->m;
    LIST(const uint8_t *, Frames);
    Frames frames = {0};
    // A film has nothing behind it but what is drawn there: where nothing is, the grey a picture is shown on.
    for (size_t i = 0; i < d->film.n; i++) { Bytes b = print_rgba8(m, &d->film.p[i], r->t->threads); PUSH(m, frames, film_flat(m, b.p, from_rgba(&d->film.p[i]), GREY, r->t->threads).p); }
    FilmOf f = {frames.p, frames.n, {d->print.size[0], d->print.size[1]}, ask->video.fps};
    FilmMade e = film_encode(m, &f, ask->video.webm, r->t->film, r->t->threads);
    const char *dot_ = strrchr(out, '.'), *path = ask_say(m, "%.*s%s", (int)(dot_ ? (size_t)(dot_ - out) : strlen(out)), out, e.end), *see = ask_say(m, ".relay-art/views/%s.film.png", name);
    size_t size[2];
    Bytes strip = film_strip(m, &f, 8, SHOWN * 4 / 3, size);
    Doc *v = stuff_doc_object(m);
    set_text(m, v, "name", name);
    set_text(m, v, "path", path);
    set(m, v, "width", stuff_doc_whole(m, d->print.size[0]));
    set(m, v, "height", stuff_doc_whole(m, d->print.size[1]));
    set(m, v, "fps", ask_number32(m, ask->video.fps));
    set(m, v, "bytes", stuff_doc_whole(m, e.bytes.n));
    set_text(m, v, "preview", see);
    set(m, v, "tokens", stuff_doc_whole(m, tokens(size)));
    told(m, v, d->report);
    if (e.note) PUSH(m, notes, e.note);
    noted(m, v, &notes, ask->back == BACK_CLEAR && !ask->mood.has_behind ? "a film has no clear pixels, so nothing is grey: background says a colour or a mood" : NULL);
    Files files = {0};
    PUSH(m, files, (File){path, e.bytes});
    PUSH(m, files, (File){see, film_png(m, strip.p, size)});
    return written(r, &files, kept, key, v) ? v : NULL;
}
static void shapes(Reader *r, Files *files, const RenderRelief *a, const Ask *ask, const char *out, const char *end, const char *to[2]) {
    Bytes b[2];
    sprite_files(r->m, a, ask->deep, ask->relief == RELIEF_UNREAL, b);
    for (int k = 0; k < 2; k++) { to[k] = folder_beside(r->m, out, ask_say(r->m, "%s%s", end, k ? ".depth.png" : ".normal.png")); PUSH(r->m, *files, (File){to[k], b[k]}); }
}
/// What a sheet is and where its cells lie, as a file; in the answer without the cells, and with the times they are of.
static void sheeted(Reader *r, Files *files, Doc *s, const char *out, Doc *v) {
    Mem *m = r->m;
    const char *file = strrchr(out, '/'), *path = folder_beside(m, out, ".json");
    set_text(m, s, "image", file ? file + 1 : out);
    PUSH(m, *files, (File){path, folder_text(m, s)});
    Doc *times = stuff_doc_list(m), *cells = stuff_doc_get(s, "cells");
    for (size_t i = 0; cells && i < cells->of.n; i++) {
        const Doc *t = stuff_doc_get(cells->of.p[i].is, "time");
        bool had = !t;
        for (size_t k = 0; k < times->of.n && !had; k++) { const Doc *o = times->of.p[k].is; had = o->kind == t->kind && o->n == t->n && !memcmp(o->text, t->text, t->n); }
        if (!had) stuff_doc_add(m, times, stuff_doc_copy(m, t));
    }
    stuff_doc_take(s, "cells");
    if (times->of.n > 1) set(m, s, "times", times);
    set_text(m, v, "sheet", path);
    set(m, v, "cells", s);
}
static bool surround(Reader *r, const Ask *ask, World *out, bool *is) {
    const char *why;
    Bytes b;
    Wrong w;
    *is = ask->has_env;
    if (!*is) return true;
    if (ask->env.kind != ENV_FILE) { *out = ask_world(r->m, &ask->env); return true; }
    if (!bytes_of(r, ask->env.path, &b, &why)) return fail(r, why);
    if (!world_read(r->m, b.p, b.n, out, &w)) return fail(r, ask_say(r->m, "%s: %s", ask->env.path, w.why));
    world_turn(out, ask->env.turn, ask->env.power);
    return true;
}
/// What is broken in the bodies as they stand in it; of a strip or a film, in the whole of its clips.
static Notes broken_in(const Set *s, const Ask *ask) {
    Reader *r = s->r;
    Mem *m = r->m;
    typedef struct { const struct Figure *f; const char *clip; } Shown;
    LIST(Shown, Showns);
    Showns had = {0};
    Notes all = {0};
    const char *why;
    for (size_t i = 0; i < s->given.n; i++) {
        const Given *g = &s->given.p[i];
        int clip = -1;
        // Only a figure's: a thing that stands still has a body too, of another kind.
        if (g->beside || !g->ask.seen || !AT(s->bodies, i) || !draw_clip(m, NULL, g, ask, &clip, &why)) continue;
        Notes l;
        if (ask->has_sheet || ask->has_video) {
            const struct Figure *f = AT(s->bodies, i);
            if (clip < 0) continue;
            const char *name = g->model->clips.p[clip].name;
            size_t k = 0;
            while (k < had.n && (had.p[k].f != f || strcmp(had.p[k].clip, name))) k++;
            if (k < had.n) continue;
            PUSH(m, had, ((Shown){f, name}));
            l = shown_faults(m, f, name, r->t->threads);
        } else l = shown_broken(m, g->model, clip, g->ask.time, r->t->threads);
        for (size_t k = 0; k < l.n; k++) PUSH(m, all, l.p[k]);
    }
    return all;
}
/// In which order things are said, and what was taken out of the ask, is nothing to the picture.
static int by_key(const void *a, const void *b) { return strcmp(((const DocPart *)a)->key, ((const DocPart *)b)->key); }
/// What was read is in it already: the texts of the recipes, and every file. `by`: who drew it.
static const char *key_by(const Set *s, const char *name, const char *out, const char *by) {
    blake3_hasher h = s->r->seen;
    blake3_hasher_update(&h, DRAWN_BY, sizeof DRAWN_BY);
    // Of another build of the program it is another picture, as all that lies on the shelf is: who mends the renderer looked at what the one before had drawn.
    const uint64_t build = shelf_build();
    blake3_hasher_update(&h, &build, sizeof build);
    blake3_hasher_update(&h, by, strlen(by) + 1);
    blake3_hasher_update(&h, name, strlen(name) + 1);
    blake3_hasher_update(&h, out, strlen(out) + 1);
    blake3_hasher_update(&h, s->said.p, s->said.n);
    return hex(s->r->m, &h);
}
/// The scene has all the triangles of a mesh, or of all of them for NULL: the model's own go.
static void lighter(void *of, const Mesh *mesh) {
    Reader *r = of;
    size_t left = 0;
    for (size_t i = 0; i < r->heavy.n; i++) {
        Heavy *h = r->heavy.p[i];
        if (mesh && h->model->mesh.at.p != mesh->at.p) { r->heavy.p[left++] = h; continue; }
        viewed_bare(h->model);
        mem_close(&h->mem);
    }
    r->heavy.n = left;
}
static Doc *taken(Set *s, const Ask *ask, const char *name, Notes notes) {
    Reader *r = s->r;
    Mem *m = r->m;
    const char *why;
    Bytes with = {0};
    // A look at a part does not take the whole picture's place.
    if (!ask_whole(ask)) name = ask_say(m, "%s.crop", name);
    if (ask->beside && !bytes_of(r, ask->beside, &with, &why)) { fail(r, why); return NULL; }
    const char *out = ask->out ? ask->out : ask_say(m, ".relay-art/renders/%s.%s", name, ask->has_video ? "mp4" : "png"), *kept = ask_say(m, ".relay-art/renders/%s.last.json", name), *real;
    if (!folder_inside(m, r->t->root, out, &real, &why)) { fail(r, why); return NULL; }
    // A sheet's cells go beside it into a .json: no file of another kind is written over for that.
    if (ask->has_sheet && ask->out && !folder_ours(m, r->t->root, folder_beside(m, out, ".json"), "image", &why)) { fail(r, why); return NULL; }
    World world;
    bool lit;
    if (!surround(r, ask, &world, &lit)) return NULL;
    // One the processor drew is as good as the card's: only one that was asked of it alone is not taken for the other.
    const char *keys[2] = {key_by(s, name, out, "processor"), key_by(s, name, out, GPU_CARD)};
    for (int by = ask->gpu; !s->fresh && by >= 0; by--) { Doc *v = same_as(r, kept, keys[by]); if (v) return v; }

    double asked = s->asked, now = shoot_now(), made = now - asked;
    s->asked = now;
    if (r->t->maker->rest) r->t->maker->rest(r->t->maker->of);
    DrawKit kit = {.star = r->star, .tables = &r->tables, .threads = r->t->threads, .stop = r->t->stop, .shelf = r->t->maker->shelf, .measure = r->t->measure, .over = s->more ? NULL : lighter, .of = r};
    DrawOut d;
    if (!draw_ask(m, &kit, s->given.p, s->given.n, s->fx.p, s->fx.n, ask, lit ? &world : NULL, s->floor, &d, &why)) { fail(r, why); return NULL; }
    Doc *found = stuff_doc_get(d.report, "findings");
    if (stuff_doc_is(found, JSON_LIST)) { const Notes l = broken_in(s, ask); for (size_t i = 0; i < l.n; i++) stuff_doc_add(m, found, stuff_doc_text(m, l.p[i])); }
    const Doc *who = stuff_doc_get(d.report, "drawn_by");
    const char *key = keys[who->n >= strlen(GPU_CARD) && !memcmp(who->text, GPU_CARD, strlen(GPU_CARD))];
    Text slow;
    if (took_said(m, &d.took, shoot_now() - asked, made, NULL, 0, ask->draft, &slow)) set_text(m, d.report, "time", word(m, slow));
    took_close(&d.took);
    s->asked = shoot_now();
    if (ask->has_video) return filmed(r, &d, ask, name, out, kept, key, notes);
    size_t size[2], most_ = SHOWN;
    Print pair = d.print;
    if (ask->beside) {
        if (!ask_paired(m, with.p, with.n, ask->part, &d.print, r->t->threads, &pair, &why)) { fail(r, ask_say(m, "%s: %s", ask->beside, why)); return NULL; }
        most_ = SHOWN * 7 / 4;
    }
    unsigned threads = r->t->threads;
    Bytes small = ask_shown(m, &pair, most_, threads, size);
    Files files = {0};
    PUSH(m, files, (File){out, print_png(m, &d.print, ask->deep, ask->draft, threads)});
    Doc *v = stuff_doc_object(m), *more = stuff_doc_list(m);
    set_text(m, v, "name", name);
    set_text(m, v, "path", out);
    set(m, v, "width", stuff_doc_whole(m, d.print.size[0]));
    set(m, v, "height", stuff_doc_whole(m, d.print.size[1]));
    if (d.has_glow) { const char *p = folder_beside(m, out, ".glow.png"); PUSH(m, files, (File){p, print_png(m, &d.glow, ask->deep, false, threads)}); set_text(m, v, "glow", p); }
    const char *to[2];
    if (d.has_relief) { shapes(r, &files, &d.relief, ask, out, "", to); set_text(m, v, "normal", to[0]); set_text(m, v, "depth", to[1]); }
    for (size_t i = 0; i < ask->sizes.n && !d.sheet; i++) {
        uint32_t w = ask->sizes.p[i];
        if (w >= ask->size[0]) continue;
        size_t high = place((double)mostf(roundf((float)w * (float)ask->size[1] / (float)ask->size[0]), 1.f));
        Print p = print_smaller(m, &d.print, w, high, threads);
        const char *path = folder_beside(m, out, ask_say(m, "_%u.png", w));
        PUSH(m, files, (File){path, print_png(m, &p, ask->deep, false, threads)});
        stuff_doc_add(m, more, stuff_doc_text(m, path));
        if (!d.has_relief) continue;
        RenderRelief one = sprite_smaller(m, &d.relief, w, high, threads);
        shapes(r, &files, &one, ask, out, ask_say(m, "_%u", w), to);
        stuff_doc_add(m, more, stuff_doc_text(m, to[0]));
        stuff_doc_add(m, more, stuff_doc_text(m, to[1]));
    }
    if (more->of.n) set(m, v, "sizes", more);
    if (d.sheet) sheeted(r, &files, d.sheet, out, v);
    const char *see = ask_say(m, ".relay-art/views/%s.render.png", name);
    PUSH(m, files, (File){see, small});
    set_text(m, v, "preview", see);
    set(m, v, "tokens", stuff_doc_whole(m, tokens(size)));
    told(m, v, d.report);
    noted(m, v, &notes, NULL);
    return written(r, &files, kept, key, v) ? v : NULL;
}

// ---- the ask
static double shrunk(double n, double top) { return most(round(n * least(512. / top, 1.)), 16.); }
/// A draft of a picture the recipe has a size for is a small one all the same.
static void smaller(Mem *m, Doc *said) {
    Doc *was = stuff_doc_get(said, "size");
    double n, top = 1.;
    if (stuff_doc_is(was, JSON_NUMBER)) { if (!stuff_doc_f64(was, &n)) n = 512.; set(m, said, "size", stuff_doc_real(m, shrunk(n, n))); }
    if (!stuff_doc_is(was, JSON_LIST)) return;
    Doc *now = stuff_doc_list(m);
    for (size_t i = 0; i < was->of.n; i++) if (stuff_doc_f64(was->of.p[i].is, &n)) top = most(top, n);
    for (size_t i = 0; i < was->of.n; i++) if (stuff_doc_f64(was->of.p[i].is, &n)) stuff_doc_add(m, now, stuff_doc_real(m, shrunk(n, top)));
    set(m, said, "size", now);
}
static const char *text_in(Mem *m, const Json *j, const char *k) { const Json *t = json_get(j, k); return t->kind == JSON_TEXT ? word(m, (Text){t->text, t->n}) : NULL; }
/// What of the recipe's renders is meant, and with what of the call's own laid over it; false when none can be.
static bool ask_of(Reader *r, const Json *req, Doc *own, const char *named, const char **pick, Doc **out) {
    Mem *m = r->m;
    DrawNames there = {0};
    const RRenderRecipe *is = NULL;
    for (size_t i = 0; r->recipe && i < r->recipe->renders.n; i++) PUSH(m, there, word(m, r->recipe->renders.p[i].name));
    // A set is made of the recipe's things and not of one of its pictures, unless that is a set too.
    const bool set_ = stuff_doc_get(own, "set") != NULL;
    bool of = stuff_doc_get(own, "of") != NULL, had = false;
    for (size_t i = 0; named && i < there.n; i++) had |= !strcmp(there.p[i], named);
    *pick = NULL;
    if (named && had) *pick = named;
    else if (named && !of && !set_ && there.n) {
        const char *near = nearest(r, named, &there);
        return fail(r, near ? ask_say(m, "%s has no render %s; did you mean %s?", r->rel, quoted(r, named), quoted(r, near)) : ask_say(m, "%s has no render %s; it has %s", r->rel, quoted(r, named), listed(r, &there)));
    } else if (set_) { for (size_t i = 0; !named && !of && i < there.n; i++) if (json_get(&r->recipe->renders.p[i].ask, "set")->kind != JSON_NULL) { if (*pick) return fail(r, ask_say(m, "name one with name: %s", listed(r, &there))); *pick = there.p[i]; }
    } else if (!named && !of && there.n == 1) *pick = there.p[0];
    else if (!named && !of && there.n > 1) return fail(r, ask_say(m, "name one with name: %s", listed(r, &there)));
    for (size_t i = 0; *pick && i < there.n && !is; i++) if (!strcmp(there.p[i], *pick)) is = &r->recipe->renders.p[i];
    *out = is ? stuff_doc(m, &is->ask) : stuff_doc_object(m);
    if (json_get(req, "draft")->kind == JSON_TRUE && json_get(req, "size")->kind == JSON_NULL && !stuff_doc_get(own, "size")) smaller(m, *out);
    for (size_t i = 0; i < own->of.n; i++) stuff_doc_set(m, *out, word(m, (Text){own->of.p[i].key, own->of.p[i].len}), own->of.p[i].is);
    return true;
}
/// All of a level: each thing where it is, and those of `crowds` where all of them are. `file`: the recipe it is of, when it is another.
static void all_placed(Reader *r, const LevelAll *l, const ThingAsk *as, const char *file, Ask *ask, Stands *things, Stands *crowds) {
    for (size_t i = 0; i < l->placed.n + l->of.strewn.n; i++) {
        const RPlaced *p = i < l->placed.n ? &l->placed.p[i] : NULL;
        const PlaceStrewn *s = p ? NULL : &l->of.strewn.p[i - l->placed.n];
        const char *mesh = word(r->m, p ? p->mesh : s->mesh);
        ThingAsk t = file ? *as : ask_plain(mesh);
        if (file) t.figure = mesh;
        if (p) PUSH(r->m, *things, ((Stand){.ask = t, .put = xf_at(p->at, p->rot), .many = {0}})); else PUSH(r->m, *crowds, ((Stand){.ask = t, .put = xf_none(), .many = s->twins}));
    }
    // Marks last: none is what a camera turns round, or a floor is laid under.
    for (size_t i = 0; i < l->marks.n; i++) if (l->marks.p[i].at.n) PUSH(r->m, *crowds, ((Stand){.ask = ask_plain(word(r->m, l->marks.p[i].sheet)), .put = xf_none(), .marks = &l->marks.p[i]}));
    ask->spray = (SprayAsks){0};
    for (size_t i = 0; i < l->of.spray.n; i++) PUSH(r->m, ask->spray, (SprayAsk){l->of.spray.p[i].at, l->of.spray.p[i].r, l->of.spray.p[i].much});
}
/// How a place is looked at: by its own eye or not, under its own sky or not, and the mesh of its ground where a camera stands on it.
typedef struct { bool own_sky, free, lens; const Mesh *land; Notes notes; } Vale;
/// Each camera of a picture of a place out of its ground, and the level as those see it.
static bool stood(Reader *r, Ask *ask, Vale *v, LevelAll *l) {
    Mem *m = r->m;
    const uint32_t whole_[2] = {(uint32_t)place((double)roundf(ask->whole[0])), (uint32_t)place((double)roundf(ask->whole[1]))};
    RPlaceEyes eyes = {0};
    const char *all = NULL;
    for (size_t i = 0; i < (ask->cameras.n ? ask->cameras.n : 1); i++) {
        EyeAsk *e = ask->cameras.n ? &ask->cameras.p[i] : &ask->camera;
        LevelOn on = {.is = e->on_said, .named = e->on_said && e->on.of, .at = e->on.at, .near = e->near};
        const char *note;
        RPlaceEye eye;
        if (on.named) {
            const Mesh *of;
            Box3 box;
            on.name = text(e->on.of);
            if (!mesh_in(r, on.name, &of)) return false;
            if (of && e->on.at.c[0] == 0.f && e->on.at.c[1] == 0.f && e->on.at.c[2] == 0.f && mesh_box(of, &box)) { on.boxed = true; on.lo = box.lo; on.hi = box.hi; }
        }
        if (level_settle(m, &e->view, &on, l, v->land, whole_, &eye, &note)) PUSH(m, eyes, eye);
        if (e->on_said && !on.is) { e->on_said = false; e->on = (MoodSpot){0}; e->near = (MaybeF){0}; }
        if (note && ask->cameras.n) note = ask_say(m, "camera %s: %s", quoted(r, e->name), note);
        if (note) all = all ? ask_say(m, "%s; %s", all, note) : note;
    }
    if (all) PUSH(m, v->notes, all);
    RRecipe now;
    // Grass stands thick where these pictures are taken from.
    return !eyes.n || !level_seen_from(m, r->recipe, &eyes, &now) || level_in(r, r->rel, &now, l);
}
static V3 slim(D3 p) { return v3((float)p.c[0], (float)p.c[1], (float)p.c[2]); }
/// A picture of all that the recipe puts somewhere.
static bool whole_place(Reader *r, Ask *ask, Vale *v, LevelAll *l, Stands *things, Stands *crowds) {
    Mem *m = r->m;
    if (v->land && !stood(r, ask, v, l)) return false;
    all_placed(r, l, NULL, NULL, ask, things, crowds);
    if (l->of.sun.is && v->own_sky && ask->has_sky) {
        const float *to = l->of.sun.v;
        PUSH(m, v->notes, ask_say(m, "a hill hid the sun from all that is before the eye: it stands at sun=(%s, %s) and not at (%s, %s); p.sky(hold=True) leaves it", number32(m, to[0]), number32(m, to[1]), number32(m, ask->sky.sun[0]), number32(m, ask->sky.sun[1])));
        ask->sky.sun[0] = to[0];
        ask->sky.sun[1] = to[1];
    }
    if (!v->free) return true;
    for (size_t i = 0; i < l->of.said.n; i++) {
        Json j;
        JsonWrong w;
        if (!json_read(m, l->of.said.p[i].p, l->of.said.p[i].n, &j, &w)) give_up("what is told of a level is no JSON");
        const Json *note = json_get(&j, "note");
        // `put` said as null is said all the same.
        bool put = false;
        for (size_t k = 0; j.kind == JSON_OBJECT && k < j.n; k++) put |= j.pairs[k].len == 3 && !memcmp(j.pairs[k].key, "put", 3);
        if (put && note->kind == JSON_TEXT) PUSH(m, v->notes, word(m, (Text){note->text, note->n}));
    }
    if (l->of.seen) {
        ask->camera.view.from = (MaybeV3){true, slim(l->of.eye)};
        ask->camera.view.to = (MaybeV3){true, slim(l->of.look)};
        if (v->lens) ask->camera.view.lens = (float)l->of.lens;
    }
    return true;
}
/// What is in it.
static bool things_of(Reader *r, Ask *ask, FxAsks *fx, Vale *v, Stands *things, Stands *crowds) {
    Mem *m = r->m;
    for (size_t i = 0; i < ask->effects.n; i++) {
        const FxSaid *e = &ask->effects.p[i];
        if (!e->named) PUSH(m, *fx, e->ask); else if (!an_effect(r, word(m, e->name), fx)) return false;
    }
    for (size_t i = 0; i < ask->of.n; i++) {
        const ThingAsk *t = &ask->of.p[i];
        const RRecipe *other;
        bool is = false;
        for (size_t k = 0; r->recipe && k < r->recipe->effects.n; k++) is |= recipe_is(r->recipe->effects.p[k].name, t->of);
        if (is) { if (!an_effect(r, t->of, fx)) return false; continue; }
        size_t n = strlen(t->of);
        if (n < 5 || strcmp(t->of + n - 5, ".star") || t->figure) { PUSH(m, *things, ((Stand){.ask = *t, .put = xf_none(), .many = {0}})); continue; }
        // Another recipe whole: all it puts somewhere, or the one thing it makes.
        if (!run_of(r, t->of, &other)) return false;
        LevelAll l;
        if (!level_in(r, t->of, other, &l)) return false;
        if (l.placed.n) { all_placed(r, &l, t, t->of, ask, things, crowds); continue; }
        DrawNames all = made_by(r, other);
        if (all.n != 1) return fail(r, ask_say(m, "%s puts nothing anywhere: say which of it, {\"of\": %s, \"figure\": %s}; it makes %s", t->of, quoted(r, t->of), quoted(r, all.n ? all.p[0] : "SM_X"), listed(r, &all)));
        ThingAsk one = *t;
        one.figure = all.p[0];
        PUSH(m, *things, ((Stand){.ask = one, .put = xf_none(), .many = {0}}));
    }
    // Fire is brighter than a screen, as a sky is: with the tone that keeps a product's colours it is pink.
    for (size_t i = 0; i < fx->n && ask->own_tone; i++) if (fx->p[i].kind == FX_ORB || (fx->p[i].fiery && (fx->p[i].kind == FX_FLAME || fx->p[i].kind == FX_EXPLOSION || fx->p[i].kind == FX_MUZZLE))) ask->tone = TONE_ACES;
    for (size_t i = 0; i < ask->mood.smoke.n && ask->own_tone; i++) {
        const SmokeAsk *s = &ask->mood.smoke.p[i];
        if (!s->burns && s->glow > 0.f && (!strcmp(s->kind, "fire") || !strcmp(s->kind, "torch") || !strcmp(s->kind, "explosion"))) ask->tone = TONE_ACES;
    }
    if (things->n || fx->n > ask->effects.n) return true;
    if (!r->recipe) { PUSH(m, *things, ((Stand){.ask = ask_plain(r->rel), .put = xf_none(), .many = {0}})); return true; }
    LevelAll l;
    if (!level_in(r, r->rel, r->recipe, &l)) return false;
    if (l.placed.n) return whole_place(r, ask, v, &l, things, crowds);
    DrawNames all = made_by(r, r->recipe);
    if (all.n == 1) PUSH(m, *things, ((Stand){.ask = ask_plain(all.p[0]), .put = xf_none(), .many = {0}}));
    // Effects said on the spot are something to see by themselves.
    else if (fx->n) return true;
    else return fail(r, all.n ? ask_say(m, "say what of with `of`: %s", listed(r, &all)) : "this recipe makes nothing to show yet: an Asset, a Figure or an effect(..)");
    return true;
}
/// Each read once, in its place, and what the ask says of what it is made of laid over it.
/// What is seen of each figure of a picture, by what is asked of all that show it.
static FigWant wanted_of(Reader *r, const Ask *ask, const Stands *things, const ThingAsk *t) {
    // A sheet or a film whose clip is not said looks for the one there is.
    const char *clip = ask->has_sheet && ask->sheet.clip ? ask->sheet.clip : ask->has_video ? ask->video.clip : NULL;
    const bool moves = !clip && ((ask->has_sheet && ask->sheet.frames > 1) || (ask->has_video && !ask->video.turn.is));
    DrawNames in = {0};
    for (size_t i = 0; i < things->n; i++) {
        const ThingAsk *o = &things->p[i].ask;
        const char *is = o->clip ? o->clip : clip;
        bool had = false;
        if (strcmp(o->of, t->of) || !same_text(o->figure, t->figure)) continue;
        if (!o->clip && moves) return (FigWant){0};
        for (size_t k = 0; is && k < in.n; k++) had |= !strcmp(in.p[k], is);
        if (is && !had) PUSH(r->m, in, is);
    }
    return (FigWant){.still = !in.n, .clips = in.p, .many = in.n};
}
/// What its clips have round them.
static bool rounded(Reader *r, const Ask *ask, Givens *given, Flags *used) {
    Mem *m = r->m;
    Givens round = {0};
    const char *why;
    for (size_t i = 0; i < given->n; i++) {
        const Given *g = &given->p[i];
        int clip = -1;
        if (!g->ask.scene || !g->model->body) continue;
        if (!draw_clip(m, NULL, g, ask, &clip, &why)) return fail(r, why);
        if (clip < 0) continue;
        Box3s there = {0};
        for (size_t k = 0; k < given->n + round.n; k++) {
            const Given *o = k < given->n ? &given->p[k] : &round.p[k - given->n];
            if (k == i || o->model->joints.n >= 3) continue;
            const Xf put = draw_place(o, &(DrawCell){0});
            PUSH(m, there, around_box(&o->model->mesh.at, &put));
        }
        const Givens more = shown_round(m, g, clip, &there, r->t->threads);
        for (size_t k = 0; k < more.n; k++) PUSH(m, round, more.p[k]);
    }
    for (size_t i = 0; i < round.n; i++) {
        Given g = round.p[i];
        LookMats mats = {0};
        for (size_t k = 0; k < g.mats.n; k++) PUSH(m, mats, ((LookMat){.mat = g.mats.p[k]}));
        if (!dress(r, &mats, &ask->mats, used)) return false;
        for (size_t k = 0; k < mats.n; k++) { g.mats.p[k] = mats.p[k].mat; material_ready(m, &g.mats.p[k], r->t->threads); }
        PUSH(m, *given, g);
    }
    return true;
}
/// The skin that marks of one sheet cover, as something to be drawn, of the material that has the sheet's name.
static DrawModel *marks_of(Mem *m, const DecalLot *l, LookMats *mats) {
    size_t cap = 0;
    DrawModel *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    const char *name = word(m, l->sheet), *bare = decal_mat(m, l->sheet);
    *o = (DrawModel){.name = name, .mesh = decal_skin(m, l, 0., 0.f), .thing = true};
    PUSH(m, o->mats, bare);
    PUSH(m, *mats, ((LookMat){.mat = material_plain()}));
    mats->p[0].mat.name = bare;
    return o;
}
static bool set_out(Reader *r, const Ask *ask, const Stands *things, Set *set, Notes *notes) {
    Givens *given = &set->given;
    Mem *m = r->m;
    Dresseds read = {0};
    Flags used = unused(m, ask->mats.n);
    Guesses guess = {0}, once = {0};
    const char *why = NULL;
    for (size_t i = 0; i < things->n; i++) {
        ThingAsk t = things->p[i].ask;
        Xf put = things->p[i].put;
        size_t at = 0;
        while (at < read.n && !(!strcmp(read.p[at].of, t.of) && same_text(read.p[at].figure, t.figure) && same_worn(&read.p[at].without, &t.without) && read.p[at].cards.is == t.cards.is && (!t.cards.is || read.p[at].cards.on == t.cards.on))) at++;
        if (at == read.n && things->p[i].marks) {
            Dressed d = {.of = t.of};
            d.model = marks_of(m, things->p[i].marks, &d.mats);
            if (!covered(r, r->recipe, &d.mats, &why)) return fail(r, why);
            PUSH(m, read, d);
        } else if (at == read.n) {
            const size_t n = strlen(t.of);
            const FigWant want = wanted_of(r, ask, things, &t);
            Dressed d = {.of = t.of, .figure = t.figure, .cards = t.cards, .without = t.without};
            if (!model_of(r, &t, &want, &d, notes)) return false;
            const RRecipe *of = folder_figure(t.of) ? NULL : r->recipe;
            if (n > 5 && !strcmp(t.of + n - 5, ".star") && !run_of(r, t.of, &of)) return false;
            if (of && !covered(r, of, &d.mats, &why)) return fail(r, why);
            PUSH(m, read, d);
        }
        const DrawModel *a = read.p[at].model;
        LookMats mats = {0};
        SIZED(m, mats, read.p[at].mats.n);
        copy(mats.p, read.p[at].mats.p, mats.n * sizeof *mats.p);
        Flags own = unused(m, t.mats.n);
        if (!dress(r, &mats, &ask->mats, &used) || !dress(r, &mats, &t.mats, &own)) return false;
        for (size_t k = 0; k < own.n; k++) if (!own.p[k]) { DrawNames all = {0}; for (size_t j = 0; j < mats.n; j++) PUSH(m, all, mats.p[j].mat.name); return no_mat(r, t.mats.p[k].name, all); }
        // What was made to stand, stands; what somebody turned over is asked whether it would stay so.
        if (t.rest) {
            Xf down;
            if (!a->thing) return fail(r, ask_say(m, "%s: rest is for an asset; a figure lies down by a clip", t.of));
            if (!lain_down(&a->mesh, &put, t.rot, hull, &down)) return fail(r, ask_say(m, "%s: it has no side to lie on", t.of));
            put = down;
            t.rot = v3(0.f, 0.f, 0.f);
        } else if (a->thing && !things->p[i].many.n && ask->floor.kind != FLOOR_NONE && (t.rot.c[0] != 0.f || t.rot.c[1] != 0.f)) {
            RestSaid w;
            float up = t.at.c[2] - ask->floor_z.x;
            if (lain_wrong(&a->mesh, &put, t.rot, t.scale, ask->floor_z.is ? &up : NULL, hull, &w)) PUSH(m, *notes, ask_say(m, "%s %s: \"rest\": true lays it down", t.figure ? t.figure : t.of, w.c));
        }
        Given g = {.model = a, .combed = read.p[at].combed, .ask = t, .put = put, .many = things->p[i].many};
        for (size_t k = 0; k < mats.n; k++) {
            if (mats.p[k].guessed) PUSH(m, guess, (Guess){&mats.p[k], t.figure ? t.figure : t.of});
            Material x = mats.p[k].mat;
            if (x.live.how != LIVE_NONE && !(dot(x.emit, x.emit) > 0.f)) PUSH(m, *notes, ask_say(m, "material(%s) has live= and no light to change: give it glow=\"#ffd9a0\", or like=\"neon\"", quoted(r, x.name)));
            material_ready(m, &x, r->t->threads);
            PUSH(m, g.mats, x);
        }
        PUSH(m, *given, g);
        PUSH(m, set->bodies, read.p[at].made);
    }
    if (!rounded(r, ask, given, &used)) return false;
    for (size_t i = 0; i < used.n; i++) if (!used.p[i]) {
        DrawNames all = {0};
        for (size_t k = 0; k < given->n; k++) for (size_t j = 0; j < given->p[k].mats.n; j++) PUSH(m, all, given->p[k].mats.p[j].name);
        return no_mat(r, ask->mats.p[i].name, all);
    }
    // By their names, the first of each: a few, so put in one by one.
    for (size_t i = 0; i < guess.n; i++) {
        const char *name = guess.p[i].is->mat.name;
        size_t k = 0;
        while (k < once.n && strcmp(once.p[k].is->mat.name, name) < 0) k++;
        if (k < once.n && !strcmp(once.p[k].is->mat.name, name)) continue;
        PUSH(m, once, guess.p[i]);
        for (size_t j = once.n - 1; j > k; j--) once.p[j] = once.p[j - 1];
        once.p[k] = guess.p[i];
    }
    if (once.n) PUSH(m, *notes, guessed(m, r, &once));
    return true;
}
static Doc *several(Set *s, Ask *ask, const char *name, const Notes *notes) {
    Reader *r = s->r;
    Mem *m = r->m;
    const char *whole = ask->out ? ask->out : ask_say(m, ".relay-art/renders/%s.png", name), *why;
    LIST(Bytes, Views);
    Views views = {0};
    Doc *all = stuff_doc_list(m), *v = stuff_doc_object(m);
    for (size_t i = 0; i < ask->cameras.n; i++) {
        Ask one = *ask;
        const EyeAsk *e = &ask->cameras.p[i];
        one.camera = *e;
        one.cameras = (EyeAsks){0};
        one.out = folder_beside(m, whole, ask_say(m, ".%s.png", e->name));
        s->more = i + 1 < ask->cameras.n;
        Doc *o = taken(s, &one, ask_say(m, "%s.%s", name, e->name), (Notes){0});
        if (!o) return NULL;
        const Doc *p = stuff_doc_get(o, "preview");
        Bytes b;
        if (stuff_doc_is(p, JSON_TEXT)) {
            if (!folder_read(m, r->t->root, word(m, (Text){p->text, p->n}), &b, &why)) { fail(r, why); return NULL; }
            PUSH(m, views, b);
        }
        drop(o, "preview");
        drop(o, "tokens");
        drop(o, "name");
        set_text(m, o, "camera", e->name);
        stuff_doc_add(m, all, o);
    }
    Bytes sheet;
    size_t size[2];
    if (!ask_together(m, views.p, views.n, r->t->threads, &sheet, size, &why)) { fail(r, why); return NULL; }
    const char *see = ask_say(m, ".relay-art/views/%s.render.png", name);
    if (!folder_write(m, r->t->root, see, sheet.p, sheet.n, &why)) { fail(r, why); return NULL; }
    const char *in = "";
    for (size_t i = 0; i < ask->cameras.n; i++) in = ask_say(m, "%s%s%s", in, i ? ", " : "", ask->cameras.p[i].name);
    set_text(m, v, "name", name);
    set_text(m, v, "preview", see);
    set_text(m, v, "preview_shows", ask_say(m, "all %zu in one picture, by rows: %s", ask->cameras.n, in));
    set(m, v, "tokens", stuff_doc_whole(m, tokens(size)));
    set(m, v, "pictures", all);
    noted(m, v, notes, NULL);
    return v;
}
/// What a place says of a picture of it, before the ask is read: its own sky unless other light is said, one that is said with its sun by the
/// place's eye too, and its ground under a camera that is told where to stand.
static bool before(Reader *r, Doc *said, Vale *v) {
    static const char *const LIGHT[] = {"light", "env", "sky", "mood"};
    Mem *m = r->m;
    const RPlace *p = r->recipe ? r->recipe->place : NULL;
    const bool of = stuff_doc_get(said, "of") != NULL;
    bool lit = false;
    for (size_t i = 0; i < sizeof LIGHT / sizeof *LIGHT; i++) lit |= stuff_doc_get(said, LIGHT[i]) != NULL;
    Doc *sky = stuff_doc_get(said, "sky");
    if (p && !lit) { if (p->sky.is && !of) { set(m, said, "sky", stuff_doc(m, &p->sky.v)); v->own_sky = true; } }
    else if (p && sky && p->eye) {
        if (sky->kind == JSON_TEXT) { Doc *o = stuff_doc_object(m); set(m, o, "kind", sky); set(m, said, "sky", o); sky = o; }
        if (sky->kind == JSON_OBJECT && !stuff_doc_get(sky, "ahead")) set(m, sky, "ahead", stuff_doc_real(m, level_ahead(p->eye)));
    }
    // A camera that is not told where to stand is the place's own eye.
    const Doc *c = stuff_doc_get(said, "camera");
    v->free = !c || c->kind == JSON_NULL || (c->kind == JSON_OBJECT && !level_stands(c));
    v->lens = !stuff_doc_get(c, "lens");
    if (!p || v->free || of) return true;
    // A picture of it from somewhere else stands on its ground.
    if (!mesh_in(r, p->land, &v->land)) return false;
    if (p->eye) level_own_eye(m, said, p->eye);
    if (v->land) level_on_ground(m, said, v->land, p->eye ? within(p->eye->up, 0.1, 3.) : 1.7);
    return true;
}
static bool all_seen(const EyeAsk *c) { return !c->view.from.is && !c->on_said && !c->near.is && !c->view.across.is && c->view.fill <= 1.f; }
static Doc *render(Reader *r, const Json *req, double asked) {
    static const char *const NOT[] = {"op", "root", "path", "recipe", "id", "name", "fresh"};
    Mem *m = r->m;
    const char *pick, *why, *named = text_in(m, req, "name");
    r->rel = text_in(m, req, "path");
    if (!r->rel) r->rel = text_in(m, req, "recipe");
    if (!r->rel) { fail(r, "render needs path: a recipe, a .glb or an .fbx"); return NULL; }
    Doc *own = stuff_doc(m, req), *said;
    for (size_t i = 0; i < sizeof NOT / sizeof *NOT; i++) stuff_doc_take(own, NOT[i]);
    if (!folder_figure(r->rel) && !run_of(r, r->rel, &r->recipe)) return NULL;
    if (!ask_of(r, req, own, named, &pick, &said)) return NULL;
    if (stuff_doc_get(said, "set") && stuff_doc_get(said, "set")->kind != JSON_NULL) {
        if (!r->t->set) { fail(r, "a set of pictures is not made here"); return NULL; }
        return r->t->set(m, r->t, r->rel, pick ? pick : named, said, json_get(req, "fresh")->kind == JSON_TRUE);
    }
    // A place's own sky and its eye stand for what is not said.
    Vale vale = {0};
    if (!before(r, said, &vale)) return NULL;
    Bytes b = folder_text(m, said);
    Json *j;
    size_t cap = 0;
    JsonWrong w;
    Ask ask;
    j = mem_grow(m, NULL, &cap, 1, sizeof *j);
    if (!json_read(m, b.p, b.n, j, &w)) give_up("an ask that is no JSON once it is written");
    if (!ask_read(r->star, j, &ask)) { fail(r, word(m, star_wrong(r->star)->why)); return NULL; }
    r->small = ask.draft;
    // From where all of one figure is seen, and by every camera: of a nearer one or a film the paint is seen as large as it is.
    if (ask.of.n == 1 && !ask.has_video && !ask.has_sheet && ask_whole(&ask) && all_seen(&ask.camera)) {
        bool all = true;
        for (size_t i = 0; i < ask.cameras.n; i++) all &= all_seen(&ask.cameras.p[i]);
        if (all) r->shown = ask.size[0] > ask.size[1] ? ask.size[0] : ask.size[1];
    }
    // Who is to draw it is no part of what it is.
    stuff_doc_take(said, "gpu");
    if (said->of.n > 1) qsort(said->of.p, said->of.n, sizeof *said->of.p, by_key);
    b = folder_text(m, said);

    Set s = {.r = r, .fresh = json_get(req, "fresh")->kind == JSON_TRUE, .asked = asked, .said = {(const char *)b.p, b.n}};
    Stands things = {0}, crowds = {0};
    if (!things_of(r, &ask, &s.fx, &vale, &things, &crowds)) return NULL;
    Notes notes = vale.notes;
    if (r->recipe) {
        LIST(const ThingAsk *, Asked);
        Asked l = {0};
        for (size_t i = 0; i < things.n; i++) PUSH(m, l, &things.p[i].ask);
        if (!ask_early(m, r->star, r->recipe, r->rel, l.p, l.n, &ask, &why)) { fail(r, why); return NULL; }
    }
    const char *first = things.n ? things.p[0].ask.of : ask.of.n ? ask.of.p[0].of : "effects";
    for (size_t i = 0; i < crowds.n; i++) PUSH(m, things, crowds.p[i]);
    if (!set_out(r, &ask, &things, &s, &notes)) return NULL;
    LookMat floor;
    if (ask.floor.kind == FLOOR_SOLID) {
        // The name of a tile of the recipe is that tile: it was taken for a stuff nothing is known of, and gave a white floor.
        MatAsk a = ask.floor.mat;
        LookMat was = {.mat = material_plain()};
        LookFrom from = {r, picture, tile};
        was.mat.name = "floor";
        if (a.like && !a.tile && (!strncmp(a.like, "T_", 2) || tile_named(r->recipe, a.like))) { a.tile = a.like; a.like = NULL; }
        if (!look_onto(m, &a, &was, &from, &floor, &why)) { fail(r, why); return NULL; }
        unknown(r, "floor", a.like);
        material_ready(m, &floor.mat, r->t->threads);
        s.floor = &floor.mat;
    }
    for (size_t i = 0; i < r->told.n; i++) PUSH(m, notes, r->told.p[i]);
    const char *name = pick ? pick : named;
    if (!name) name = ask.has_sheet ? ask_say(m, "%s.sheet", stem(m, first)) : stem(m, first);
    name = plain(m, name);
    // One that the call names itself, or the recipe's as it stands there, has that name; any other asks for a picture of its own.
    const char *mark = pick || !named ? folder_mark(m, req, NULL) : "";
    if (*mark && !ask.out) for (int i = 0; i < 2; i++) folder_few(m, r->t->root, i ? ".relay-art/views" : ".relay-art/renders", name);
    if (!ask.out) name = ask_say(m, "%s%s", name, mark);
    return ask.cameras.n ? several(&s, &ask, name, &notes) : taken(&s, &ask, name, notes);
}
/// `all`: with every clip of its figures, once something was wrong that may only be so because some were left out.
static Doc *rendered(Mem *m, const AskTool *t, const Json *req, double asked, bool all, bool *again) {
    size_t cap = 0;
    Reader *r = mem_grow(m, NULL, &cap, 1, sizeof *r);
    r->m = m;
    r->t = t;
    r->all = all;
    r->star = star_open(m, NULL);
    blake3_hasher_init(&r->seen);
    look_kit(&r->look, m, t->maker->shelf, t->threads);
    scene_tables(&r->tables);
    Doc *v = render(r, req, asked);
    for (size_t i = 0; i < r->runs.n; i++) {
        if (r->runs.p[i].keep) t->maker->over(r->runs.p[i].keep);
        if (r->runs.p[i].bodies) t->maker->dressed(r->runs.p[i].bodies);
    }
    *again = !v && r->left.n && !t->measure;
    lighter(r, NULL);
    if (v && r->left.n) {
        const char *clips = r->left.p[0];
        for (size_t i = 1; i < r->left.n; i++) clips = ask_say(m, "%s, %s", clips, r->left.p[i]);
        set_text(m, v, "not_looked_at", ask_say(m, "clips %s: not made for this, so not judged; build makes them all%s", clips, r->folds ? ", and may put right what comes through cloth here" : ""));
    }
    return v ? v : r->no;
}
Doc *ask_render(Mem *m, const AskTool *t, const Json *req) {
    const double asked = shoot_now();
    bool again;
    Doc *v = rendered(m, t, req, asked, false, &again);
    return again ? rendered(m, t, req, asked, true, &again) : v;
}

// ---- things for who takes pictures of its own (c/far)
struct AskThings { Reader r; };
AskThings *ask_things(Mem *m, const AskTool *t, const RRecipe *of, void *bodies) {
    size_t cap = 0;
    AskThings *a = mem_grow(m, NULL, &cap, 1, sizeof *a);
    a->r = (Reader){.m = m, .t = t, .all = false, .plain = true, .star = star_open(m, NULL), .rel = "the recipe", .recipe = of};
    blake3_hasher_init(&a->r.seen);
    look_kit(&a->r.look, m, t->maker->shelf, t->threads);
    scene_tables(&a->r.tables);
    PUSH(m, a->r.runs, (Run){a->r.rel, of, NULL, bodies});
    return a;
}
const SceneTables *ask_tables(const AskThings *a) { return &a->r.tables; }
bool ask_thing(AskThings *a, const char *name, const char *clip, const DrawModel **model, Materials *mats, const char **why) {
    Reader *r = &a->r;
    const ThingAsk t = {.of = name, .scale = 1.f, .seen = true, .cards = {true, true}};
    const char *const clips[] = {clip};
    const FigWant want = clip ? (FigWant){.clips = clips, .many = 1} : (FigWant){.still = true};
    Dressed d = {.of = name};
    Notes unsaid = {0};
    r->no = NULL;
    if (!model_of(r, &t, &want, &d, &unsaid) || !covered(r, r->recipe, &d.mats, why)) {
        const Doc *e = r->no ? stuff_doc_get(r->no, "error") : NULL, *w = stuff_doc_get(e, "message");
        if (w && w->kind == JSON_TEXT) *why = word(r->m, (Text){w->text, w->n}); else if (e && e->kind == JSON_TEXT) *why = word(r->m, (Text){e->text, e->n});
        return false;
    }
    *model = d.model;
    *mats = (Materials){0};
    for (size_t i = 0; i < d.mats.n; i++) { Material x = d.mats.p[i].mat; material_ready(r->m, &x, r->t->threads); PUSH(r->m, *mats, x); }
    return true;
}
