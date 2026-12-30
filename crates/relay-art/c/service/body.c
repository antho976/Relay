// See body.h.
//
// Not the Rust, on purpose: figures are made one after another, each on all threads. What took long is kept whole on the shelf (make/figure.c),
// for the Rust keeps its body, its clips and what swings each by itself.
#include "service/body.h"
#include "groom/maps.h"
#include "view/folder.h"
#include <dirent.h>

/// What a recipe's figures were made with. A figure still reads there while it is looked at.
typedef struct Needed { MakeNeeds is; struct Needed *before; } Needed;
/// What was made in a call, until it is over.
struct DutyMore { Mem own; FigureCall call; const RRecipe *of; Needed *needs, *past; bool still; DutyBodies bodies; Tree **said; const RRecipe *laid; LevelMade *by; LevelAll level; };
static struct DutyMore *more(Duty *a) {
    if (a->more) return a->more;
    struct DutyMore *k = a->more = NEW(a->m, struct DutyMore, {0});
    mem_open(&k->own);
    k->call = (FigureCall){.m = a->m, .own = &k->own, .req = a->req, .root = a->root, .threads = a->tool->threads, .shelf = &a->tool->shelf};
    return k;
}
/// `later`: another recipe's come next, to be laid beside these, which stay until the call is over.
static void forgotten(struct DutyMore *k, bool later) {
    if (k->needs && later) { k->needs->before = k->past; k->past = k->needs; } else if (k->needs) make_needs_done(&k->needs->is);
    k->needs = NULL;
    k->bodies = (DutyBodies){0};
}
void duty_over(Duty *a) {
    struct DutyMore *k = a->more;
    if (!k) return;
    forgotten(k, false);
    for (; k->past; k->past = k->past->before) make_needs_done(&k->past->is);
    level_made_done(k->by);
    mem_close(&k->own);
    a->more = NULL;
}
bool duty_alone(Duty *a, int which, const char *rel, int *held) {
    const char *why;
    if (!folder_hold_while(a->m, a->root, rel, duty_goes_on, a, held, &why)) return WRONG(a, "%s", why ? why : "it was stopped");
    service_lock(a->s, which);
    return true;
}
void duty_alone_done(Duty *a, int which, int held) { service_unlock(a->s, which); folder_let(held); }
FigureCall *duty_figures(Duty *a) { return &more(a)->call; }

// ---- figures
bool duty_bodies(Duty *a, const char *rel, const Made *of, const Words *only, bool still, DutyBodies *out) {
    Mem *m = a->m;
    const RRecipe *r = of->r.recipe;
    struct DutyMore *k = more(a);
    *out = (DutyBodies){0};
    if (k->of != r || k->still != still) forgotten(k, a->past);
    k->of = r;
    k->still = still;
    for (size_t i = 0; i < r->figures.n; i++) {
        const RFigureRecipe *f = &r->figures.p[i];
        const char *name = jot_word_of(m, f->name);
        if (only && only->n && !duty_among(only, name)) continue;
        size_t at = 0;
        while (at < k->bodies.n && k->bodies.p[at].recipe != f) at++;
        if (at < k->bodies.n) { PUSH(m, *out, k->bodies.p[at]); continue; }
        MakeWrong w = {0};
        RSpan span = {0};
        Why bad = NULL;
        if (!k->needs) {
            k->needs = NEW(&k->own, Needed, {0});
            make_needs(&k->needs->is, a->tool, a->tool->threads);
            bad = make_files(a->tool, &k->needs->is.mem, a->root, &r->files, &k->needs->is.files, &span);
            if (bad) { w = (MakeWrong){span.line, span.col, bad, NULL}; a->wrong = duty_told(m, rel, &w); forgotten(k, false); return false; }
            make_cloths(&k->needs->is, &of->r.said);
        }
        if (!duty_goes_on(a)) return WRONG(a, "it was stopped");
        const double begun = service_clock();
        const uint64_t id = service_doing(a->s, a->job, a->job ? a->job->file : "", jot_fmt(m, "%s: its body and what it wears", name));
        const FigWant want = {.still = still};
        DutyBody b = {.name = name, .recipe = f};
        const bool ok = make_figure_all(&k->needs->is, &k->own, f, &want, &b.all, &b.unmade, &w);
        service_done(a->s, id);
        if (!ok) { a->wrong = duty_told(m, rel, &w); return false; }
        const FigureMesh is = service_mesh(b.all.is);
        Words hairy = {0};
        for (size_t h = 0; h < is.hair; h++) PUSH(m, hairy, is.hairy[h]);
        b.maps = groom_maps_drawn(&k->own, &b.all.maps);
        b.bare = groom_maps_bare(&k->own, b.maps, hairy);
        b.hair_mb = groom_maps_mb(b.maps, hairy);
        b.ms = (service_clock() - begun) * 1e3;
        PUSH(&k->own, k->bodies, b);
        PUSH(m, *out, b);
    }
    return true;
}
Tree *duty_measured(Duty *a, const DutyBody *b) {
    // What was found of it once is found of it again in whatever process: for a clip of many frames that takes longer than all else.
    Shelf *shelf = &a->tool->shelf;
    ShelfKey key;
    Bytes there;
    JsonWrong w;
    memcpy(key.b, b->all.key, sizeof key.b);
    if (shelf->dir && shelf_get(a->m, shelf, "said", &key, &there)) { Tree *had = jot_read(a->m, (Text){(const char *)there.p, there.n}, &w); if (had) return had; }
    const double begun = service_clock();
    const uint64_t id = service_doing(a->s, a->job, "", jot_fmt(a->m, "%s: its checks and its clips measured", b->name));
    Tree *v = service_measured(&more(a)->call, &b->all, b->hair_mb);
    service_done(a->s, id);
    if (shelf->dir && (service_clock() - begun) * 1e3 >= shelf->worth) {
        const Text t = jot_text(a->m, v, false);
        shelf_put(shelf, "said", &key, &(Bytes){(uint8_t *)(uintptr_t)t.p, t.n, t.n});
    }
    return v;
}
bool duty_sound(const Tree *v) {
    const Tree *l = jot_get(v, "clips");
    bool ok = jot_yes(jot_get(v, "rig_ok"));
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) { const Tree *c = jot_get(l->p[i].is, "ok"); ok &= c->kind != JSON_FALSE; }
    return ok;
}
void duty_figure_faults(Duty *a, const Tree *v, Flaws *out) {
    Text t = {"", 0};
    jot_word(jot_get(v, "figure"), &t);
    const char *name = jot_word_of(a->m, t);
    const Tree *l = jot_get(v, "clips");
    flaw_in(a->m, name, NULL, jot_get(v, "findings"), out);
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) flaw_in(a->m, name, jot_word(jot_get(l->p[i].is, "clip"), &t) ? jot_word_of(a->m, t) : NULL, jot_get(l->p[i].is, "findings"), out);
}
static bool holds_project(Mem *m, const char *dir, bool deeper) {
    DIR *d = opendir(dir);
    bool is = false;
    for (struct dirent *e; d && !is && (e = readdir(d));) {
        const Text n = jot_t(e->d_name);
        if (n.n > 9 && jot_ends(n, ".uproject")) is = true;
        else if (deeper && n.p[0] != '.' && e->d_type == DT_DIR) is = holds_project(m, jot_fmt(m, "%s/%s", dir, e->d_name), false);
    }
    if (d) closedir(d);
    return is;
}
const char *duty_body_hint(Duty *a, const char *rel, const DutyBodies *made) {
    Service *s = a->s;
    const char *key = jot_fmt(a->m, "%s/%s", a->root, rel);
    if (!made->n || !holds_project(a->m, a->root, true)) return NULL;
    bool held = false, told = false;
    size_t clips = 0;
    for (size_t i = 0; i < made->n; i++) clips += service_moves(a->m, made->p[i].all.is, &held);
    if (!held && !clips) return NULL;
    pthread_mutex_lock(&s->lock);
    for (size_t i = 0; i < s->hinted.n; i++) told |= !strcmp(s->hinted.p[i], key);
    if (!told) PUSH(&s->said, s->hinted, jot_word_of(&s->said, jot_t(key)));
    pthread_mutex_unlock(&s->lock);
    return told ? NULL : jot_fmt(a->m, "%s: load the unreal-animation skill first, if this project has it. Its scripts/grasp.py closes a hand on the real mesh; finger angles typed by hand miss it.", held ? "Something is in a hand here" : "This moves a body");
}

// ---- the level
static RTexts texts(Mem *m, const Words *w) { RTexts t = {0}; for (size_t i = 0; i < w->n; i++) PUSH(m, t, recipe_words(w->p[i])); return t; }
static bool no_level(Duty *a, const char *rel, const LevelWrong *w) {
    const MakeWrong l = {w->at.line, w->at.col, jot_word_of(a->m, w->message), w->fix.n ? jot_word_of(a->m, w->fix) : NULL};
    a->wrong = duty_told(a->m, rel, &l);
    return false;
}
bool duty_level(Duty *a, const char *rel, const Made *of, const LevelAll **out, LevelMade **by) {
    const RRecipe *r = of->r.recipe;
    struct DutyMore *k = more(a);
    LevelWrong no = {0};
    *out = &k->level;
    if (k->laid != r) {
        level_made_done(k->by);
        k->laid = NULL;
        k->level = (LevelAll){0};
        if (!(k->by = level_made(&k->own, a->tool, a->root, r, &no))) return no_level(a, rel, &no);
        // What this call built already is not built again.
        for (size_t i = 0; i < of->ones.n; i++) {
            const BuiltOne *o = &of->ones.p[i];
            const RAssetRecipe *is = o->is_piece ? NULL : duty_asset(r, o->name);
            if (!is || !is->done) continue;
            LevelBuilt b = {.mesh = o->built->mesh, .mats = texts(&k->own, &o->built->mats)};
            for (size_t p = 0; p < o->built->pieces.n; p++) { const BuiltPiece *x = &o->built->pieces.p[p]; PUSH(&k->own, b.pieces, ((LevelPiece){x->is->mesh, texts(&k->own, &x->is->mats), x->at})); }
            level_has(k->by, is, &b);
        }
        if (!level_make(&k->own, k->by, r, &k->level, &no)) return no_level(a, rel, &no);
        k->laid = r;
    }
    if (by) *by = k->by;
    return true;
}
