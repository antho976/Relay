// Of a recipe more than its assets: the files of its lands, of its effects and of its place, and in level.json all that is said of those and of
// where each thing stands, as an export's manifest has it. The rest of `export` of src/service.rs is c/service's.
#include "make/in.h"
#include "make/figure.h"
#include "level/made.h"

typedef struct { LevelMade *by; Mem *m, *own; const RRecipe *r; const MakeAsk *ask; const MakeFiles *glbs; LevelFiles files; MakeWrong *wrong; } Whole;

static bool named(const MakeAsk *ask, Text name) { for (size_t i = 0; i < ask->many; i++) if (recipe_is(name, ask->only[i])) return true; return !ask->many; }
static bool bad(Whole *w, const LevelWrong *l) {
    *w->wrong = (MakeWrong){l->at.line, l->at.col, make_word(w->m, l->message), l->fix.n ? make_word(w->m, l->fix) : NULL};
    return false;
}
static const Bytes *glb_of(const Whole *w, const char *name) { const char *file = make_say(w->own, "%s.glb", name); for (size_t i = 0; i < w->glbs->n; i++) if (!strcmp(w->glbs->p[i].name, file)) return &w->glbs->p[i].b; return NULL; }
static bool lights(const PlaceGlows *g) { for (size_t i = 0; i < g->n; i++) for (int k = 0; k < 3; k++) if (g->p[i].light.c[k] != 0.f) return true; return false; }

static bool lands(Whole *w, JsonOut *o) {
    bool any = false;
    for (size_t i = 0; i < w->r->lands.n; i++) {
        const RTextLand *l = &w->r->lands.p[i];
        if (!named(w->ask, l->a)) continue;
        if (!any) { json_key(o, "landscapes"); json_open(o, '['); any = true; }
        const char *why = level_land(w->m, l, level_made_world(w->by), &w->files, o);
        if (why) { *w->wrong = (MakeWrong){0, 0, why, NULL}; return false; }
    }
    if (any) json_close(o, ']');
    return true;
}
/// Whether an effect burns on something of the recipe: only then has all of it to be there.
static bool burns(const REffectRecipe *e) { return json_is(json_get(&e->ask, "kind"), "flame") && json_get(&e->ask, "at")->kind == JSON_TEXT; }
static bool effects(Whole *w, JsonOut *o) {
    LevelThings on = {0};
    bool any = false, fire = false;
    for (size_t i = 0; i < w->r->effects.n; i++) fire |= named(w->ask, w->r->effects.p[i].name) && burns(&w->r->effects.p[i]);
    for (size_t i = 0; fire && i < w->r->assets.n; i++) {
        const RAssetRecipe *a = &w->r->assets.p[i];
        LevelWrong no;
        if (!a->done || !glb_of(w, make_word(w->own, a->name))) continue;
        const LevelBuilt *b = level_asset(w->by, a->name, &no);
        if (!b) return bad(w, &no);
        PUSH(w->own, on, level_thing(w->own, a, b));
        for (size_t k = 0; k < b->pieces.n; k++) {
            const LevelPiece *p = &b->pieces.p[k];
            const Layer *mat = mesh_layer(&p->mesh, "mat");
            LevelThing t = {.name = recipe_words(make_say(w->own, "%.*s_S%02zu", (int)a->name.n, a->name.p, k)), .mesh = &p->mesh, .mats = p->mats};
            if (mat && mat->data.kind == OF_U32) t.slot = mat->data.u32;
            PUSH(w->own, on, t);
        }
    }
    for (size_t i = 0; i < w->r->effects.n; i++) {
        const REffectRecipe *e = &w->r->effects.p[i];
        if (!named(w->ask, e->name)) continue;
        if (!any) { json_key(o, "effects"); json_open(o, '['); any = true; }
        const char *why = level_effect(w->m, e, &on, w->by ? level_made_world(w->by)->threads : 1, &w->files, o);
        if (why) { *w->wrong = (MakeWrong){0, 0, why, NULL}; return false; }
    }
    if (any) json_close(o, ']');
    return true;
}
static void shine(Whole *w, PlaceShines *to, const char *name, const Mesh *mesh, const PlaceGlows *g) { PUSH(w->own, *to, (PlaceShine){recipe_words(name), stead_lamps(w->own, mesh, g, level_made_world(w->by)->threads)}); }
static bool place_(Whole *w, JsonOut *o) {
    LevelAll l; LevelWrong no; PlaceShines all = {0};
    if (!level_make(w->own, w->by, w->r, &l, &no)) return bad(w, &no);
    if (l.placed.n) { json_key(o, "placed"); level_placed(o, &l.placed); }
    if (!w->r->place || w->ask->many) return true;
    for (size_t i = 0; i < w->r->assets.n; i++) {
        const RAssetRecipe *a = &w->r->assets.p[i];
        const char *name = make_word(w->own, a->name);
        const Bytes *glb = a->done ? glb_of(w, name) : NULL;
        if (!glb) continue;
        const PlaceGlows g = level_glows(w->own, glb);
        // What nothing of shines needs no looking at; its pieces are of the same.
        if (!lights(&g)) continue;
        const LevelBuilt *b = level_asset(w->by, a->name, &no);
        if (!b) return bad(w, &no);
        shine(w, &all, name, &b->mesh, &g);
        for (size_t k = 0; k < b->pieces.n; k++) {
            const char *piece = make_say(w->own, "%s_S%02zu", name, k);
            const Bytes *one = glb_of(w, piece);
            if (one) { const PlaceGlows h = level_glows(w->own, one); shine(w, &all, piece, &b->pieces.p[k].mesh, &h); }
        }
    }
    const LevelBuilt *land = level_asset(w->by, w->r->place->land, &no);
    if (!land && no.message.n) return bad(w, &no);
    json_key(o, "scenes");
    json_open(o, '[');
    level_scene(w->m, w->ask->file, w->r, &l, land ? level_low(&land->mesh) : 0.f, &all, NULL, level_made_world(w->by)->threads, &w->files, o);
    json_close(o, ']');
    return true;
}
bool make_whole(MakeTool *t, Mem *m, Mem *own, const RRecipe *r, const MakeAsk *ask, const MakeFiles *glbs, MakeFiles *out, MakeWrong *wrong) {
    if (!r->lands.n && !r->effects.n && !r->placed.n && !r->falls.n && !r->marks.n && !r->place) return true;
    Whole w = {.m = m, .own = own, .r = r, .ask = ask, .glbs = glbs, .wrong = wrong};
    LevelWrong no;
    JsonOut o = json_out(m, true);
    w.by = level_made(own, t, ask->root, r, &no);
    if (!w.by) return bad(&w, &no);
    json_open(&o, '{');
    const bool ok = lands(&w, &o) && effects(&w, &o) && place_(&w, &o);
    level_made_done(w.by);
    if (!ok) return false;
    json_close(&o, '}');
    // Two effects may have the same picture: the first is it.
    for (size_t i = 0; i < w.files.n; i++) {
        bool had = false;
        for (size_t k = 0; k < out->n && !had; k++) had = !strcmp(out->p[k].name, w.files.p[i].name);
        if (!had) PUSH(m, *out, (MakeFile){w.files.p[i].name, w.files.p[i].b});
    }
    if (o.to.n > 3) PUSH(m, *out, (MakeFile){"level.json", o.to});
    return true;
}
