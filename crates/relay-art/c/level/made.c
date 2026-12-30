// See made.h.
#include "make/in.h"
#include "level/made.h"

/// Each has a `Mem` of its own, or none where it was built elsewhere (`level_has`). `out`: somebody was handed it.
typedef struct { const RAssetRecipe *of; const LevelBuilt *is; Mem *own; bool out; } Had;
LIST(Had, Hads);
struct LevelMade { Mem *m; MakeTool *tool; const RRecipe *r; MakeNeeds needs; WorldNeeds world; Hads had; LevelFrom from; void *from_of; };

void *level_kept_new(Mem *m) { LevelKept *k = NEW(m, LevelKept, {0}); level_keep(k); return k; }
void level_kept_done(void *kept) { level_forget(kept); }

LevelMade *level_made(Mem *m, MakeTool *t, const char *root, const RRecipe *r, LevelWrong *wrong) {
    LevelMade *b = NEW(m, LevelMade, {.m = m, .tool = t, .r = r});
    RSpan at = {0};
    *wrong = (LevelWrong){0};
    make_needs(&b->needs, t, t->threads);
    Why why = make_files(t, m, root, &r->files, &b->needs.files, &at);
    if (!why) why = make_own(t, call_store_of(r)->m, root, r, NULL, &b->needs.files, &at);
    if (why) { *wrong = (LevelWrong){at, recipe_words(why), {0}}; level_made_done(b); return NULL; }
    make_cloths(&b->needs, call_store_of(r));
    b->world = make_world(&b->needs, t->threads);
    return b;
}
static void gone(Had *h) { if (h->own) mem_close(h->own); }
void level_made_done(LevelMade *b) {
    if (!b) return;
    for (size_t i = 0; i < b->had.n; i++) gone(&b->had.p[i]);
    b->had.n = 0;
    make_needs_done(&b->needs);
}
void level_from(LevelMade *b, LevelFrom from, void *of) { b->from = from; b->from_of = of; }
void level_rest(LevelMade *b) {
    size_t n = 0;
    for (size_t i = 0; i < b->had.n; i++) {
        Had *h = &b->had.p[i];
        if (h->own && !h->out && !(b->r->place && recipe_alike(h->of->name, b->r->place->land))) gone(h); else b->had.p[n++] = *h;
    }
    b->had.n = n;
}
const WorldNeeds *level_made_world(const LevelMade *b) { return &b->world; }

static RTexts texts(Mem *m, const Words *w) { RTexts t = {0}; for (size_t i = 0; i < w->n; i++) PUSH(m, t, recipe_words(make_say(m, "%s", w->p[i]))); return t; }
static Had *had(LevelMade *b, const RAssetRecipe *a, LevelWrong *wrong) {
    for (size_t i = 0; i < b->had.n; i++) if (b->had.p[i].of == a) return &b->had.p[i];
    LevelBuilt o = {0}; RSpan at = {0}; Why why = NULL;
    Mem *own = NEW(b->m, Mem, {0});
    mem_open(own);
    if (!b->from || !b->from(b->from_of, own, a, &o)) {
        MakeBuilt is;
        o = (LevelBuilt){0};
        why = make_built(b->tool, own, a, &b->needs, &is, &at);
        if (why) *wrong = (LevelWrong){at, recipe_words(make_say(b->m, "%s", why)), {0}};
        else {
            o = (LevelBuilt){.mesh = is.mesh, .mats = texts(own, &is.mats)};
            for (size_t i = 0; i < is.pieces.n; i++) { const MakePiece *p = &is.pieces.p[i]; PUSH(own, o.pieces, ((LevelPiece){p->mesh, texts(own, &p->mats), p->at})); }
        }
    }
    if (why) { mem_close(own); return NULL; }
    // Its pictures and all it was made of go at once: only the mesh is asked for.
    MEM_SIFT(own, MEM_ROOT(o));
    PUSH(b->m, b->had, ((Had){a, NEW(own, LevelBuilt, o), own, false}));
    return &b->had.p[b->had.n - 1];
}
static const LevelBuilt *built(void *of, const RAssetRecipe *a, LevelWrong *wrong) { const Had *h = had(of, a, wrong); return h ? h->is : NULL; }
void level_has(LevelMade *b, const RAssetRecipe *a, const LevelBuilt *is) { PUSH(b->m, b->had, ((Had){a, NEW(b->m, LevelBuilt, *is), NULL, false})); }
const LevelBuilt *level_asset(LevelMade *b, Text name, LevelWrong *wrong) {
    *wrong = (LevelWrong){0};
    for (size_t i = 0; i < b->r->assets.n; i++) {
        if (!b->r->assets.p[i].done || !recipe_alike(b->r->assets.p[i].name, name)) continue;
        Had *h = had(b, &b->r->assets.p[i], wrong);
        if (h) h->out = true;
        return h ? h->is : NULL;
    }
    return NULL;
}
static void key(void *of, const RAssetRecipe *a, uint8_t out[32]) {
    LevelMade *b = of; Mem own;
    mem_open(&own);
    ShelfKey k = make_key(&own, a, &b->needs.files);
    copy(out, k.b, 32);
    mem_close(&own);
}
bool level_make(Mem *m, LevelMade *b, const RRecipe *r, LevelAll *out, LevelWrong *wrong) {
    const LevelNeeds n = {.of = b, .built = built, .key = key, .world = &b->world, .threads = b->tool->threads, .kept = b->tool->levels, .shelf = &b->tool->shelf};
    return level_of(m, r, &n, out, wrong);
}
