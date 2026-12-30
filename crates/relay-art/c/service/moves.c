// `rig`, `film` of a figure and `convert`, as calls: figure.c answers them, here is where a recipe's figure comes from (`made` of src/service.rs).
//
// Not the Rust, on purpose: a file's figure is read anew for each call. A recipe's lies on the shelf (make_figure_all). Each is made in this program,
// not in one of its own.
#include "service/in.h"
#include "make/figure.h"
#include "service/figure.h"
#include "service/onefile.h"

/// `needs`: what the figure given was made with. It lies there, and goes when the call is over.
typedef struct { Duty *a; FigureCall call; Mem own; Made recipe; MakeNeeds needs; bool open; } Mover;
static void over(Mover *k) { if (k->open) make_needs_done(&k->needs); k->open = false; }
static bool made(void *of, const char *rel, const char *name, const FigWant *want, struct Figure *out, FigMaps *maps, FigNotes *unmade, Tree **wrong) {
    Mover *k = of;
    Duty *a = k->a;
    Mem *m = a->m;
    Words all = {0};
    over(k);
    // The second time, of the same recipe: only more of it.
    if (!k->recipe.r.recipe && !duty_recipe(a, rel, &k->recipe)) { *wrong = a->wrong; return false; }
    const RRecipe *r = k->recipe.r.recipe;
    for (size_t i = 0; i < r->figures.n; i++) PUSH(m, all, jot_word_of(m, r->figures.p[i].name));
    if (!name && all.n == 1) name = all.p[0];
    else if (!name || !duty_among(&all, name)) {
        const char *l = "";
        for (size_t i = 0; i < all.n; i++) l = jot_fmt(m, "%s%s%s", l, i ? ", " : "", all.p[i]);
        *wrong = all.n ? service_fail(m, "name one with figure: %s", l) : service_fail(m, "%s makes no Figure, only %s, and what has no bones has no clips and no pose; view, render and export take its assets by name", rel, r->assets.n ? jot_word_of(m, r->assets.p[0].name) : "nothing at all");
        return false;
    }
    make_needs(&k->needs, a->tool, a->tool->threads);
    k->open = true;
    RSpan at = {0};
    MakeWrong w = {0};
    const uint64_t id = service_doing(a->s, a->job, a->job ? a->job->file : "", jot_fmt(m, "%s: its body and what it wears", name));
    Why bad = make_files(a->tool, &k->needs.mem, a->root, &r->files, &k->needs.files, &at);
    if (bad) w = (MakeWrong){at.line, at.col, bad, NULL};
    else make_cloths(&k->needs, &k->recipe.r.said);
    const bool ok = !bad && make_figure(&k->needs, &k->own, &k->recipe.r.said, name, want, out, maps, unmade, &w);
    service_done(a->s, id);
    if (!ok) *wrong = duty_told(m, rel, &w);
    return ok;
}
static Tree *moved(Duty *a, Tree *(*by)(FigureCall *k)) {
    Mover *k = NEW(a->m, Mover, {.a = a});
    mem_open(&k->own);
    k->call = (FigureCall){.m = a->m, .own = &k->own, .req = a->req, .root = a->root, .threads = a->tool->threads, .shelf = &a->tool->shelf, .of = k, .made = made, .film = {.through = film_run}};
    Tree *v = by(&k->call);
    if (!v) a->wrong = k->call.wrong;
    over(k);
    mem_close(&k->own);
    return v;
}
Tree *duty_do_rig(Duty *a) { return moved(a, service_rig); }
Tree *duty_film_figure(Duty *a) { return moved(a, service_film); }
Tree *duty_do_trace(Duty *a) { return moved(a, service_trace); }
Tree *duty_do_convert(Duty *a) {
    const char *rel = duty_said(a, a->req, "path");
    Made made = {0};
    return rel && duty_one_file_is(a, rel, &made) ? duty_one_file(a, rel, &made) : moved(a, service_convert);
}
