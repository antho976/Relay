// Recipes run and built for a call: `build` and `config` of src/service.rs, and what stays in memory between calls (src/cache.rs, `Lru`).
#include "service/in.h"
#include "others/brought.h"
#include "since/since.h"
#include <errno.h>
#include <malloc.h>
#include <stdlib.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

const char *duty_said(Duty *a, const Tree *of, const char *key) { Text t; return jot_word(jot_get(of, key), &t) ? jot_word_of(a->m, t) : NULL; }
bool duty_number(const Tree *of, const char *key, double *out) { return jot_f64(jot_get(of, key), out); }
bool duty_place(const Tree *v, V3 *out) {
    if (v->kind != JSON_LIST || v->n != 3) return false;
    for (size_t k = 0; k < 3; k++) { double x; out->c[k] = jot_f64(jot_at(v, k), &x) ? (float)x : 0.f; }
    return true;
}
Words duty_names(Duty *a, const char *key) {
    Words o = {0};
    const Tree *l = jot_get(a->req, key);
    Text t;
    // One word is a list of one: it was passed over in silence, and more=all said nothing more.
    if (jot_word(l, &t)) PUSH(a->m, o, jot_word_of(a->m, t));
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) if (jot_word(l->p[i].is, &t)) PUSH(a->m, o, jot_word_of(a->m, t));
    return o;
}
bool duty_among(const Words *l, const char *w) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i], w)) return true; return false; }
double duty_round2(double x) { return round(x * 100.) / 100.; }
Tree *duty_span(Mem *m, const RSpan *at) { return check_span(m, at); }
const char *duty_key(Duty *a, const Built *b) {
    char t[65];
    for (int i = 0; i < 32; i++) snprintf(t + 2 * i, 3, "%02x", b->key[i]);
    return jot_word_of(a->m, jot_t(t));
}
bool duty_figure_file(const char *p) {
    return probe_file(p);
}
const RAssetRecipe *duty_asset(const RRecipe *r, const char *name) { for (size_t i = 0; i < r->assets.n; i++) if (recipe_is(r->assets.p[i].name, name)) return &r->assets.p[i]; return NULL; }
const BuiltOne *duty_one(const BuiltOnes *l, const char *name) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].name, name)) return &l->p[i]; return NULL; }

// ---- what is kept
bool kept_get(Service *s, Mem *m, const uint8_t key[32], Bytes *out) {
    bool is = false;
    pthread_mutex_lock(&s->kept_lock);
    for (KeptThing *k = s->kept; k && !is; k = k->after) {
        if (memcmp(k->key, key, 32)) continue;
        *out = (Bytes){0};
        SIZED(m, *out, k->b.n);
        copy(out->p, k->b.p, k->b.n);
        if (k->before) {
            k->before->after = k->after;
            if (k->after) k->after->before = k->before; else s->oldest = k->before;
            k->before = NULL;
            k->after = s->kept;
            s->kept->before = k;
            s->kept = k;
        }
        is = true;
    }
    if (is) s->hits++; else s->misses++;
    pthread_mutex_unlock(&s->kept_lock);
    return is;
}
/// Each thing has its own memory, and stands in it itself.
static void let_go(Service *s, KeptThing *k) {
    if (k->before) k->before->after = k->after; else s->kept = k->after;
    if (k->after) k->after->before = k->before; else s->oldest = k->before;
    s->held -= k->b.n;
    s->entries--;
    Mem own = k->mem;
    mem_close(&own);
}
size_t kept_down(Service *s, size_t bytes, bool all) {
    size_t gone = 0;
    pthread_mutex_lock(&s->kept_lock);
    if (!all || s->held >= bytes) while (gone < bytes && s->oldest) { gone += s->oldest->b.n; let_go(s, s->oldest); }
    pthread_mutex_unlock(&s->kept_lock);
    if (gone) { mem_rest(); malloc_trim(0); }
    return gone;
}
void kept_put(Service *s, const uint8_t key[32], const Bytes *b) {
    if (b->n > s->keep) return;
    pthread_mutex_lock(&s->kept_lock);
    for (KeptThing *k = s->kept; k; k = k->after) if (!memcmp(k->key, key, 32)) { pthread_mutex_unlock(&s->kept_lock); return; }
    Mem own;
    mem_open(&own);
    KeptThing *k = NEW(&own, KeptThing, {0});
    memcpy(k->key, key, 32);
    SIZED(&own, k->b, b->n);
    copy(k->b.p, b->p, b->n);
    k->mem = own;
    k->after = s->kept;
    if (s->kept) s->kept->before = k; else s->oldest = k;
    s->kept = k;
    s->held += b->n;
    s->entries++;
    while (s->held > s->keep && s->oldest != k) let_go(s, s->oldest);
    pthread_mutex_unlock(&s->kept_lock);
}

// ---- art.toml
bool duty_config(Duty *a, CheckConfig *out) {
    Bytes text;
    *out = check_plain();
    bool is;
    const char *why = service_read_if(a->m, jot_fmt(a->m, "%s/art.toml", a->root), true, &text, &is);
    if (!is) return true;
    // Else a model would pass by the plain rules that the project's own refuse.
    if (why) { a->wrong = service_fail(a->m, "art.toml: %s", why); return false; }
    why = check_config(a->m, (Text){(const char *)text.p, text.n}, out);
    if (why) { a->wrong = service_fail(a->m, "%s", why); return false; }
    return true;
}

// ---- a recipe
bool duty_goes_on(void *of) { const Duty *a = of; return service_goes_on(a->s, a->job); }
static bool had(void *of, Mem *m, const uint8_t key[32], Bytes *out) { return kept_get(((Duty *)of)->s, m, key, out); }
static void keep(void *of, const uint8_t key[32], const Bytes *b) { kept_put(((Duty *)of)->s, key, b); }
static uint64_t begins(void *of, const char *asset) { Duty *a = of; return service_doing(a->s, a->job, a->job ? a->job->file : "", asset); }
static void ends(void *of, uint64_t id) { service_done(((Duty *)of)->s, id); }
Tree *duty_told(Mem *m, const char *file, const MakeWrong *w) {
    Tree *v = jot_object(m), *e = jot_object(m);
    RSpan at = {.file = jot_t(w->line ? file : ""), .line = w->line, .col = w->col};
    jot_set(m, v, "ok", jot_bool(m, false));
    jot_set(m, e, "at", check_span(m, &at));
    jot_set(m, e, "message", jot_words(m, jot_t(w->message)));
    jot_set(m, e, "fix", w->fix ? jot_words(m, jot_t(w->fix)) : jot_null(m));
    jot_set(m, v, "error", e);
    return v;
}
const char *duty_no_recipe(Mem *m, const char *rel, const char *path) {
    static const char *const MODELS[] = {".glb", ".gltf", ".fbx", ".obj", ".ply", ".stl", ".npz"}, *const PICTURES[] = {".png", ".jpg", ".jpeg", ".webp"};
    const char *dot = strrchr(rel, '.');
    struct stat s;
    if (!stat(path, &s) && S_ISDIR(s.st_mode)) return "it is a folder; a recipe is one .star file in it";
    for (size_t i = 0; dot && i < sizeof MODELS / sizeof *MODELS; i++) if (!strcasecmp(dot, MODELS[i])) return jot_fmt(m, "it is a model's file, not a recipe: check, view, render, rig and convert take it as it is, and a recipe takes it in with solid.file(\"%s\")", rel);
    for (size_t i = 0; dot && i < sizeof PICTURES / sizeof *PICTURES; i++) if (!strcasecmp(dot, PICTURES[i])) return jot_fmt(m, "it is a picture, not a recipe: art_spec(\"photo\") says how to make one after it");
    if (dot && !strcasecmp(dot, ".py")) return "it is Python, not a recipe: a recipe is a .star file, and what numpy makes comes in by solid.file(\"in/mesh.npz\")";
    return NULL;
}
bool duty_recipe(Duty *a, const char *rel, Made *out) {
    *out = (Made){0};
    const char *p = service_inside(a->m, a->root, jot_t(rel), &a->wrong), *why;
    if (!p) return false;
    if ((why = duty_no_recipe(a->m, rel, p)) || (why = brought_no(a->m, rel)) || (why = service_read(a->m, p, true, &out->text))) return WRONG(a, "%s: %s", rel, service_near(a->m, p, rel, why));
    return duty_run(a, rel, out);
}
bool duty_run(Duty *a, const char *rel, Made *out) {
    PUSH(a->m, out->text, 0);
    out->text.n--;
    Text text = {(const char *)out->text.p, out->text.n};
    double begun = service_clock();
    // Should this stop the program, its text is at hand for whoever tells of it (guard.h).
    if (a->s->note && !ftruncate(a->s->note, 0)) (void)!pwrite(a->s->note, text.p, text.n, 0);
    MakeWrong w = {0};
    if (!built_read(a->tool, a->m, rel, text.p, text.n, &out->r, &w)) { a->wrong = duty_told(a->m, rel, &w); return false; }
    out->eval_ms = (service_clock() - begun) * 1e3;
    return true;
}

static bool known(const RRecipe *r, const char *n) {
    for (size_t i = 0; i < r->assets.n; i++) {
        Text t = r->assets.p[i].name;
        if (recipe_is(t, n)) return true;
        size_t k = strlen(n);
        if (k < t.n + 4 || memcmp(n, t.p, t.n) || n[t.n] != '_' || n[t.n + 1] != 'S') continue;
        bool all = true;
        for (size_t at = t.n + 2; at < k; at++) all &= n[at] >= '0' && n[at] <= '9';
        if (all) return true;
    }
    for (size_t i = 0; i < r->figures.n; i++) if (recipe_is(r->figures.p[i].name, n)) return true;
    for (size_t i = 0; i < r->tiles.n; i++) if (recipe_is(r->tiles.p[i].name, n)) return true;
    for (size_t i = 0; i < r->effects.n; i++) if (recipe_is(r->effects.p[i].name, n)) return true;
    return false;
}
/// Names asked for that the recipe has nothing of: an error that lists what it has, for a name that builds nothing must not answer ok.
static bool unknown(Duty *a, const RRecipe *r, const Words *only) {
    Mem *m = a->m;
    Words missing = {0}, have = {0};
    for (size_t i = 0; i < only->n; i++) if (!known(r, only->p[i])) PUSH(m, missing, only->p[i]);
    if (!missing.n) {
        for (size_t i = 0; i < r->assets.n; i++) {
            const char *n = jot_word_of(m, r->assets.p[i].name);
            if (!r->assets.p[i].done && duty_among(only, n)) { a->wrong = service_fail(m, "%s has no done(), so it is never built: end it with .done()", n); return true; }
        }
        return false;
    }
    for (size_t i = 0; i < r->assets.n; i++) PUSH(m, have, jot_word_of(m, r->assets.p[i].name));
    for (size_t i = 0; i < r->figures.n; i++) PUSH(m, have, jot_word_of(m, r->figures.p[i].name));
    for (size_t i = 0; i < r->tiles.n; i++) PUSH(m, have, jot_word_of(m, r->tiles.p[i].name));
    for (size_t i = 0; i < r->effects.n; i++) PUSH(m, have, jot_word_of(m, r->effects.p[i].name));
    const char *near = NULL, *all = "", *has = "";
    for (size_t i = 0; i < missing.n && !near; i++) near = service_nearest(m, jot_t(missing.p[i]), have.p, have.n);
    for (size_t i = 0; i < missing.n; i++) all = jot_fmt(m, "%s%s%s", all, i ? ", " : "", jot_quoted(m, jot_t(missing.p[i])));
    for (size_t i = 0; i < have.n; i++) has = jot_fmt(m, "%s%s%s", has, i ? ", " : "", have.p[i]);
    a->wrong = near ? service_fail(m, "the recipe has nothing named %s; did you mean %s?", all, jot_quoted(m, jot_t(near))) : service_fail(m, "the recipe has nothing named %s; it has %s", all, have.n ? has : "nothing");
    return true;
}
bool duty_made(Duty *a, const char *rel, const Words *only, Made *out) { return duty_recipe(a, rel, out) && duty_make(a, rel, only, out); }
bool duty_texels(Duty *a, const char *rel, const char *name, SheetTexels *to) {
    BuiltHow how = {.of = a, .go_on = duty_goes_on, .begins = begins, .ends = ends, .texels = to};
    MakeWrong w;
    Made made;
    BuiltOnes ones;
    Words only = {0};
    PUSH(a->m, only, name);
    if (!duty_recipe(a, rel, &made)) return false;
    const bool all = built_make(a->tool, a->m, &made.r, a->root, only.p, only.n, &how, &ones, &w);
    if (to->of.n) return true;
    if (!all) { a->wrong = duty_told(a->m, rel, &w); return false; }
    const RRecipe *all_ = made.r.recipe;
    for (size_t i = 0; i < all_->figures.n; i++) if (recipe_is(all_->figures.p[i].name, name)) return WRONG(a, "%s is a figure: texels are of an Asset", name);
    return unknown(a, made.r.recipe, &only) ? false : WRONG(a, "%s has no texture(): its places in a picture are of one, a.texture({\"Bronze\": tex.layer(color=\"#808080\")}, size=2048)", name);
}
void duty_noted(Duty *a, const char *rel, const BuiltRecipe *r) {
    BodyNames files = {0};
    if (a->past) return;
    if (r) {
        // Written anew while it was made: what lies there now was not made yet.
        Bytes b;
        const char *p = service_inside(a->m, a->root, jot_t(rel), &(Tree *){NULL});
        if (!p || service_read(a->m, p, true, &b) || b.n != r->text.n || (b.n && memcmp(b.p, r->text.p, b.n))) return;
    }
    PUSH(a->m, files, rel);
    for (size_t i = 0; r && i < r->recipe->files.n; i++) PUSH(a->m, files, jot_word_of(a->m, r->recipe->files.p[i].a));
    since_note(a->root, rel, &files);
}
bool duty_make(Duty *a, const char *rel, const Words *only, Made *out) {
    BuiltHow how = {.of = a, .go_on = duty_goes_on, .had = had, .keep = keep, .begins = begins, .ends = ends, .said_only = a->said_only};
    MakeWrong w;
    static const Words ALL;
    if (!only) only = &ALL;
    if (!built_make(a->tool, a->m, &out->r, a->root, only->p, only->n, &how, &out->ones, &w)) { a->wrong = duty_told(a->m, rel, &w); return false; }
    // What the place is laid by and what is checked after wants the room, and asks for no scan.
    scan_rest(a->tool->kit.scans);
    if (unknown(a, out->r.recipe, only)) return false;
    duty_noted(a, rel, &out->r);
    return true;
}

// ---- pictures
static bool tile(Duty *a, const RTile *t, uint32_t most_, Maps *out, bool *cached) {
    Mem own;
    MakeTool *tool = a->tool;
    mem_open(&own);
    JsonOut j = json_out(&own, false);
    recipe_json(&j, recipe_way_RTile(), t);
    ShelfKey key = shelf_key("a tile", 6);
    key = shelf_key_with(&key, j.to.p, j.to.n);
    // A small one for a picture is another thing, and costs next to no room.
    const bool small = most_ && most_ < t->size;
    if (small) key = shelf_key_with(&key, &most_, sizeof most_);
    Bytes there;
    *cached = kept_get(a->s, &own, key.b, &there) && built_maps_back(a->m, there.p, there.n, out);
    // From the disk it is not "cached": the Rust says so of what this process has in memory only.
    Shelf *shelf = &tool->shelf;
    bool ok = true;
    if (!*cached && shelf->dir && shelf_get(&own, shelf, "tile", &key, &there) && built_maps_back(a->m, there.p, there.n, out)) kept_put(a->s, key.b, &there);
    else if (!*cached) {
        const double begun = service_clock();
        const char *name = jot_word_of(a->m, t->name);
        uint64_t id = service_doing(a->s, a->job, a->job ? a->job->file : "", name);
        ok = make_tile(tool, a->m, &own, t, name, most_, out);
        if (ok) make_guise_tile(a->m, t, tool->threads, out);
        service_done(a->s, id);
        if (ok) {
            Bytes b = {0};
            built_maps_write(&own, &b, out);
            kept_put(a->s, key.b, &b);
            if (shelf->dir && (small || (service_clock() - begun) * 1e3 >= shelf->worth)) shelf_put(shelf, "tile", &key, &b);
        }
    }
    mem_close(&own);
    if (ok) out->over = t->decal != NULL;                                // what is kept of a tile does not say it
    return ok;
}
bool duty_tile(Duty *a, const RTile *t, Maps *out, bool *cached) { return duty_tile_small(a, t, 0, out, cached); }
bool duty_tile_small(Duty *a, const RTile *t, uint32_t most_, Maps *out, bool *cached) { return tile(a, t, most_, out, cached) || WRONG(a, "it was stopped"); }
typedef struct { Duty *a; TileOnes *l; Flags ok; } Tiling;
static void tiles_some(void *of, size_t from, size_t to) {
    Tiling *q = of;
    for (size_t i = from; i < to; i++) { TileOne *o = &AT(*q->l, i); AT(q->ok, i) = tile(q->a, o->t, 0, o->maps, &o->cached); }
}
bool duty_tiles(Duty *a, const RRecipe *r, const Words *only, TileOnes *out) {
    // Of 2048 px each takes some hundreds of MB while it is made.
    enum { AT_ONCE = 4 };
    *out = (TileOnes){0};
    for (size_t i = 0; i < r->tiles.n; i++) {
        const char *name = jot_word_of(a->m, r->tiles.p[i].name);
        if (!only->n || duty_among(only, name)) PUSH(a->m, *out, ((TileOne){&r->tiles.p[i], name, NEW(a->m, Maps, {0}), false}));
    }
    Tiling q = {.a = a, .l = out};
    SIZED(a->m, q.ok, out->n);
    share(out->n, 1, a->tool->threads < AT_ONCE ? a->tool->threads : AT_ONCE, tiles_some, &q);
    for (size_t i = 0; i < out->n; i++) if (!q.ok.p[i]) return WRONG(a, "it was stopped");
    return true;
}
typedef struct { Duty *a; const Made *of; const CheckConfig *cfg; CheckSaids out; } Checking;
static void checks_some(void *of, size_t from, size_t to) {
    Checking *q = of;
    for (size_t i = from; i < to; i++) {
        const BuiltOne *o = &AT(q->of->ones, i);
        AT(q->out, i) = check_asset(q->a->m, o->built, duty_asset(q->of->r.recipe, o->name), check_rules(q->cfg, o->name), q->a->tool->threads);
    }
}
CheckSaids duty_checked(Duty *a, const Made *of, const CheckConfig *cfg) {
    Checking q = {.a = a, .of = of, .cfg = cfg};
    SIZED(a->m, q.out, of->ones.n);
    share(of->ones.n, 1, a->tool->threads, checks_some, &q);
    return q.out;
}
static Tree *words(Mem *m, const Words *w) { Tree *l = jot_list(m); for (size_t i = 0; i < w->n; i++) jot_push(m, l, jot_words(m, jot_t(w->p[i]))); return l; }
static Tree *brief(Mem *m, const Said *s) {
    Tree *v = jot_object(m);
    jot_set(m, v, "size", jot_whole(m, s->size));
    jot_set(m, v, "coverage", jot_real32(m, s->coverage));
    jot_set(m, v, "worst_stretch", jot_real32(m, s->worst_stretch));
    jot_set(m, v, "px_per_m", jot_real32(m, s->px_per_m));
    if (s->overlaps) jot_set(m, v, "overlaps", jot_whole(m, (int64_t)s->overlaps));
    if (s->has_high) jot_set(m, v, "missed", jot_real32(m, s->missed));
    if (s->outside) jot_set(m, v, "outside", jot_whole(m, (int64_t)s->outside));
    if (s->unpainted.n) jot_set(m, v, "unpainted", words(m, &s->unpainted));
    jot_set(m, v, "memory_mb", jot_real32(m, s->memory_mb));
    if (s->notes.n) jot_set(m, v, "notes", words(m, &s->notes));
    return v;
}
Tree *duty_maps_told(Mem *m, const Maps *x) {
    Tree *v = brief(m, &x->said);
    if (x->others.n) {
        Tree *sets = jot_object(m);
        double sum = (double)x->said.memory_mb;
        for (size_t i = 0; i < x->others.n; i++) { const Maps *o = &x->others.p[i]; jot_set(m, sets, o->material, brief(m, &o->said)); sum += (double)o->said.memory_mb; }
        jot_set(m, v, "material", jot_words(m, jot_t(x->material)));
        jot_set(m, v, "sets", sets);
        jot_set(m, v, "memory_mb_all", jot_real(m, duty_round2(sum)));
    }
    return v;
}
