// See join.h.
#include "service/join.h"
#include "hairs/hairs.h"
#include "level/made.h"
#include "sheet2d/set.h"
#include "view/folder.h"

const Json *duty_json(Mem *m, const Tree *t) {
    // A key that a JSON may have anywhere but first, where it says a number (file/json.c): it comes first once the daemon has taken `cache` out.
    static const char NUMBER[] = "$serde_json::private::Number";
    if (t->kind == JSON_OBJECT && t->n && jot_alike(t->p[0].key, jot_t(NUMBER))) { Tree *c = jot_copy(m, t); jot_drop(c, NUMBER); jot_set(m, c, NUMBER, jot_null(m)); t = c; }
    Text x = jot_text(m, t, false);
    Json *j = NEW(m, Json, {0});
    JsonWrong w;
    if (!json_read(m, x.p, x.n, j, &w)) give_up("what was just written is no JSON");
    return j;
}
Tree *duty_tree(Mem *m, const Doc *d) {
    Bytes b = folder_text(m, d);
    JsonWrong w;
    Tree *t = jot_read(m, (Text){(const char *)b.p, b.n}, &w);
    if (!t) give_up("what was just written is no JSON");
    return t;
}
Doc *duty_doc(Mem *m, const Tree *t) { return stuff_doc(m, duty_json(m, t)); }
Tree *duty_answer(Duty *a, const Doc *d) {
    Tree *t = duty_tree(a->m, d);
    if (!jot_no(jot_get(t, "ok"))) return t;
    a->wrong = t;
    return NULL;
}

/// What is wrong, as an answer has it, in the words c/ask takes it in.
static void blamed(DutyAsk *k, AskWrong *w) {
    Mem *m = k->a->m;
    const Tree *e = jot_get(k->a->wrong, "error"), *at = jot_get(e, "at");
    Text t;
    uint64_t n;
    *w = (AskWrong){0};
    if (jot_u64(jot_get(at, "line"), &n)) w->line = (uint32_t)n;
    if (jot_u64(jot_get(at, "col"), &n)) w->col = (uint32_t)n;
    w->message = jot_word(jot_get(e, "message"), &t) ? jot_word_of(m, t) : "it was stopped";
    if (jot_word(jot_get(e, "fix"), &t)) w->fix = jot_word_of(m, t);
    k->a->wrong = NULL;
}
static bool recipe(void *of, Mem *m, const char *rel, const char *text, size_t n, const RRecipe **out, AskWrong *w) {
    DutyAsk *k = of;
    (void)m;
    // One call reads it for its effects and again for the rest.
    for (size_t i = 0; i < k->runs.n; i++) {
        const Made *r = k->runs.p[i];
        if (!strcmp(r->r.file, rel) && r->text.n == n && !memcmp(r->text.p, text, n)) { *out = r->r.recipe; return true; }
    }
    Made *r = NEW(k->a->m, Made, {0});
    bytes_put(k->a->m, &r->text, text, n);
    if (!duty_run(k->a, rel, r)) { blamed(k, w); return false; }
    PUSH(k->a->m, k->runs, r);
    *out = r->r.recipe;
    return true;
}
/// The run an asset is of; NULL: of none that was run here.
static const Made *run_of(const DutyAsk *k, const RAssetRecipe *x) {
    for (size_t i = 0; i < k->runs.n; i++) { const RRecipe *r = k->runs.p[i]->r.recipe; for (size_t j = 0; j < r->assets.n; j++) if (&r->assets.p[j] == x) return k->runs.p[i]; }
    return NULL;
}
/// Whether a draft of it wears the pictures it will have: they are small already, or it was laid out whole before (make/kept.c).
static bool worn_whole(const DutyAsk *k, const char *root, const RTextSpans *files, const RAssetRecipe *x, uint32_t quick) {
    if (make_as_painted(x->texture, quick)) return true;
    Mem own;
    MakeReads reads = {0};
    RSpan at = {0};
    mem_open(&own);
    const bool is = !make_files((MakeTool *)k->plain.of, &own, root, files, &reads, &at) && make_sized(&((MakeTool *)k->plain.of)->shelf, x, &reads);
    mem_close(&own);
    return is;
}
/// The same model an export has; only one painted smaller than it will be, or whose pictures lie beside it, is made for this picture alone.
static bool asset(void *of, Mem *m, const char *root, const RRecipe *r, const RAssetRecipe *x, const char *name, uint32_t quick, Bytes *glb, Mesh *own, AskWrong *w) {
    DutyAsk *k = of;
    const Made *from = run_of(k, x);
    if (!from || (x->texture && (x->texture->out != TEX_OUT_GLB || (quick && !worn_whole(k, root, &r->files, x, quick))))) return k->plain.asset(k->plain.of, m, root, r, x, name, quick, glb, own, w);
    Words only = {0};
    Made made = *from;
    made.ones = (BuiltOnes){0};                  // a list of its own: the run is kept for the next asset
    PUSH(m, only, name);
    const bool piece = x->texture && !recipe_is(x->name, name);
    if (piece) PUSH(m, only, jot_word_of(m, x->name));
    // Who asks says how long it stays: a place has more assets than there is room for all their files at once.
    Duty in = *k->a;
    in.m = m;
    if (!duty_make(&in, from->r.file, &only, &made)) { k->a->wrong = in.wrong; blamed(k, w); return false; }
    const BuiltOne *o = duty_one(&made.ones, name);
    *glb = o ? o->built->glb : (Bytes){0};
    // Whose pictures lie beside it for the game: here they go in it.
    if (o && x->stand && !duty_file(&in, o->built, glb)) { k->a->wrong = in.wrong; blamed(k, w); return false; }
    // Nor are a piece's its own: they are in the file of what it broke off.
    const BuiltOne *all = o && piece ? duty_one(&made.ones, jot_word_of(m, x->name)) : NULL;
    if (all && all->built->painted) {
        Built worn = *o->built;
        worn.painted = true;
        worn.maps = all->built->maps;
        worn.maps.out = OUT_PNG;
        if (!duty_file(&in, &worn, glb)) { k->a->wrong = in.wrong; blamed(k, w); return false; }
    }
    if (own) *own = o ? o->built->mesh : (Mesh){0};
    return true;
}
static bool tile(void *of, Mem *m, const RTile *t, uint32_t most_, AskTile *out) {
    static const PicIs IS[4] = {PIC_COLOR, PIC_NORMAL, PIC_ORM, PIC_GLOW};
    DutyAsk *k = of;
    Maps maps;
    bool cached;
    *out = (AskTile){0};
    Duty in = *k->a;
    in.m = m;
    if (!duty_tile_small(&in, t, most_, &maps, &cached)) return false;
    for (int i = 0; i < 4; i++) { const Bytes *b = sheet_pic(&maps, IS[i]); if (b) out->maps[i] = *b; }
    const Bytes *g = maps.grained ? sheet_pic(&maps, PIC_GRAIN) : NULL;
    if (g) { out->grain = *g; out->strength = maps.strength; }
    return true;
}
static RTexts texts(Mem *m, const Words *w) { RTexts t = {0}; for (size_t i = 0; i < w->n; i++) PUSH(m, t, recipe_words(w->p[i])); return t; }
/// A place is laid with the same models that its picture is of: each is built once and kept (`kept_put`), and not once for either.
static bool same(void *of, Mem *m, const RAssetRecipe *x, LevelBuilt *out) {
    DutyAsk *k = of;
    const Made *from = run_of(k, x);
    if (!from) return false;
    Made made = *from;
    Words only = {0};
    Duty in = *k->a;
    made.ones = (BuiltOnes){0};
    in.m = m;
    PUSH(m, only, jot_word_of(m, x->name));
    if (!duty_make(&in, from->r.file, &only, &made)) return false;
    const BuiltOne *o = duty_one(&made.ones, only.p[0]);
    if (!o) return false;
    *out = (LevelBuilt){.mesh = o->built->mesh, .mats = texts(m, &o->built->mats)};
    for (size_t i = 0; i < o->built->pieces.n; i++) { const BuiltPiece *p = &o->built->pieces.p[i]; PUSH(m, out->pieces, ((LevelPiece){p->is->mesh, texts(m, &p->is->mats), p->at})); }
    return true;
}
static void with_same(DutyAsk *k, Mem *m, const char *root, void **keep, const RRecipe *r) {
    LevelWrong no;
    // What is wrong with it is said when it is asked for in the plain way.
    if (!*keep && (*keep = level_made(m, k->a->tool, root, r, &no))) level_from(*keep, same, k);
}
static void all_made(void *of) { const DutyAsk *k = of; k->plain.rest(k->plain.of); }
static bool level(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, LevelAll *out, AskWrong *w) { DutyAsk *k = of; with_same(k, m, root, keep, r); return k->plain.level(k->plain.of, m, root, keep, r, out, w); }
static bool mesh(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, Text name, const Mesh **out, AskWrong *w) { DutyAsk *k = of; with_same(k, m, root, keep, r); return k->plain.mesh(k->plain.of, m, root, keep, r, name, out, w); }
static bool figure(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, const AskBody *ask, AskFigure *out, AskWrong *w) { const DutyAsk *k = of; return k->plain.figure(k->plain.of, m, root, keep, r, ask, out, w); }
/// ffmpeg writes in a folder of the worktree for a moment, made only once there is a film.
static FilmCame film(void *of, Mem *m, const FilmOf *f, const char *codec, const char *const *how, const char *end, Bytes *out, const char **why) {
    const Duty *a = of;
    const char *dir;
    if (!folder_make(m, a->root, ".relay-art/renders/x", &dir, why)) return FILM_BAD;
    return film_run((void *)(uintptr_t)dir, m, f, codec, how, end, out, why);
}
static bool ends(void *of) { return !duty_goes_on(of); }
static const DrawModel *hairs(Mem *m, const AskTool *t, const ThingAsk *file, const DrawModel *bare, uint8_t key[32], const char **why) {
    HairsFile f;
    const bool is = hairs_beside(m, t->root, file->of, &f, why);
    copy(key, f.key, sizeof f.key);
    if (!is) return NULL;
    // Who gives the strips another look, or takes them away, wants to see that.
    for (size_t i = 0; i < file->mats.n; i++) for (size_t s = 0; s < f.strips.n; s++) if (!strcmp(file->mats.p[i].name, "*") || !strcmp(file->mats.p[i].name, f.strips.p[s])) return NULL;
    return hairs_on(m, t->root, bare, &f, (HairsHow){.moves = true, .threads = t->threads}, why);
}
DutyAsk *duty_ask(Duty *a) {
    DutyAsk *k = NEW(a->m, DutyAsk, {.a = a, .plain = ask_maker(a->tool), .film = {.of = a, .through = film}});
    k->maker = (AskMaker){.of = k, .shelf = k->plain.shelf, .recipe = recipe, .asset = asset, .tile = tile, .level = level, .mesh = mesh, .over = k->plain.over, .figure = figure, .dressed = k->plain.dressed, .rest = all_made};
    k->tool = (AskTool){.root = a->root, .maker = &k->maker, .film = &k->film, .kept = &a->tool->shelf, .threads = a->tool->threads, .stop = {.stop = ends, .of = a}, .set = deck_made, .hairs = hairs};
    return k;
}
