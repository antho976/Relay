// See join.h.
#include "service/join.h"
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
/// The same model an export has; only one painted smaller than it will be, or whose pictures lie beside it, is made for this picture alone.
static bool asset(void *of, Mem *m, const RAssetRecipe *x, const char *name, uint32_t quick, Bytes *glb, Mesh *own, AskWrong *w) {
    DutyAsk *k = of;
    Made *from = NULL;
    for (size_t i = 0; i < k->runs.n; i++) { const RRecipe *r = k->runs.p[i]->r.recipe; for (size_t j = 0; j < r->assets.n; j++) if (&r->assets.p[j] == x) from = k->runs.p[i]; }
    if (!from || (x->texture && (quick || x->texture->out != TEX_OUT_GLB))) return k->plain.asset(k->plain.of, m, x, name, quick, glb, own, w);
    Words only = {0};
    Made made = *from;
    made.ones = (BuiltOnes){0};                  // a list of its own: the run is kept for the next asset
    PUSH(k->a->m, only, name);
    if (!duty_make(k->a, from->r.file, &only, &made)) { blamed(k, w); return false; }
    const BuiltOne *o = duty_one(&made.ones, name);
    *glb = o ? o->built->glb : (Bytes){0};
    if (own) *own = o ? o->built->mesh : (Mesh){0};
    return true;
}
static bool tile(void *of, Mem *m, const RTile *t, uint32_t most_, AskTile *out) {
    static const PicIs IS[4] = {PIC_COLOR, PIC_NORMAL, PIC_ORM, PIC_GLOW};
    DutyAsk *k = of;
    if (most_ && most_ < t->size) return k->plain.tile(k->plain.of, m, t, most_, out);
    Maps maps;
    bool cached;
    *out = (AskTile){0};
    if (!duty_tile(k->a, t, &maps, &cached)) { k->a->wrong = NULL; return false; }
    for (int i = 0; i < 4; i++) { const Bytes *b = sheet_pic(&maps, IS[i]); if (b) out->maps[i] = *b; }
    const Bytes *g = maps.grained ? sheet_pic(&maps, PIC_GRAIN) : NULL;
    if (g) { out->grain = *g; out->strength = maps.strength; }
    return true;
}
static bool level(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, LevelAll *out, AskWrong *w) { const DutyAsk *k = of; return k->plain.level(k->plain.of, m, root, keep, r, out, w); }
static bool mesh(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, Text name, const Mesh **out, AskWrong *w) { const DutyAsk *k = of; return k->plain.mesh(k->plain.of, m, root, keep, r, name, out, w); }
static bool figure(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, const AskBody *ask, AskFigure *out, AskWrong *w) { const DutyAsk *k = of; return k->plain.figure(k->plain.of, m, root, keep, r, ask, out, w); }
/// ffmpeg writes in a folder of the worktree for a moment, made only once there is a film.
static FilmCame film(void *of, Mem *m, const FilmOf *f, const char *codec, const char *const *how, const char *end, Bytes *out, const char **why) {
    const Duty *a = of;
    const char *dir;
    if (!folder_make(m, a->root, ".relay-art/renders/x", &dir, why)) return FILM_BAD;
    return film_run((void *)(uintptr_t)dir, m, f, codec, how, end, out, why);
}
static bool ends(void *of) { return !duty_goes_on(of); }
DutyAsk *duty_ask(Duty *a) {
    DutyAsk *k = NEW(a->m, DutyAsk, {.a = a, .plain = ask_maker(a->tool), .film = {.of = a, .through = film}});
    k->maker = (AskMaker){.of = k, .shelf = k->plain.shelf, .recipe = recipe, .asset = asset, .tile = tile, .level = level, .mesh = mesh, .over = k->plain.over, .figure = figure, .dressed = k->plain.dressed};
    k->tool = (AskTool){.root = a->root, .maker = &k->maker, .film = &k->film, .threads = a->tool->threads, .stop = {.stop = ends, .of = a}};
    return k;
}
