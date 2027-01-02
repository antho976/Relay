// `view`, `render`, `effect`, `grain`, `film` of an effect, and the picture of a `diff`: src/service.rs (`op_view`, `op_diff`),
// src/render/calls.rs, src/effect/mod.rs, src/tex/grain.rs. They are drawn by c/ask and c/view; here is where what they draw comes from.
#include "service/join.h"
#include "service/body.h"
#include "ask/thing.h"
#include "ask/viewed.h"
#include "onlook/onlook.h"
#include "photo/photo.h"
#include "sight/sight.h"
#include "stuff/grain.h"
#include "view/asset.h"
#include "view/folder.h"

Tree *duty_do_view(Duty *a) {
    Mem *m = a->m;
    const char *rel = duty_said(a, a->req, "recipe"), *name = duty_said(a, a->req, "asset"), *why;
    const Json *req = duty_json(m, a->req);
    if (json_get(req, "more")->kind != JSON_NULL && !sight_for_faults(req)) return WRONG(a, "more names checks to see, such as [\"hole\"]; it goes with overlay=\"faults\"");
    if (sight_is(req) || (rel && duty_figure_file(rel))) return duty_do_sight(a);
    Tree *form;
    if (rel && name && duty_do_form(a, rel, &form)) return form;
    if (!rel) return WRONG(a, "view needs path (a .glb, an .fbx), or recipe and asset");
    if (!name) return WRONG(a, "view needs asset");
    DutyAsk *k = duty_ask(a);
    FxAsk fx;
    Doc *no;
    bool is;
    ViewAsk ask;
    Made made;
    Words only = {0};
    if (!ask_named(m, &k->tool, star_open(m, NULL), rel, name, &is, &fx, &no)) return duty_answer(a, no);
    if (is) return duty_answer(a, ask_look(m, &k->tool, rel, &fx, req, false));
    if ((why = view_ask(req, &ask))) return WRONG(a, "%s", why);
    ask.mark = folder_mark(m, req, "overlay");
    PUSH(m, only, name);
    if (!duty_made(a, rel, &only, &made)) return NULL;
    const RRecipe *r = made.r.recipe;
    unsigned threads = a->tool->threads;
    for (size_t i = 0; i < r->tiles.n; i++) {
        Maps maps;
        bool cached;
        if (!recipe_is(r->tiles.p[i].name, name)) continue;
        return duty_tile(a, &r->tiles.p[i], &maps, &cached) ? duty_answer(a, view_tile(m, a->root, threads, &ask, name, r->tiles.p[i].metres, &maps)) : NULL;
    }
    for (size_t i = 0; i < r->figures.n; i++) {
        DutyBodies l;
        if (!recipe_is(r->figures.p[i].name, name)) continue;
        if (!duty_bodies(a, rel, &made, &only, true, &l)) return NULL;
        return duty_answer(a, ask_view_body(m, a->root, threads, &ask, rel, name, &l.p[0].all, l.p[0].maps, &l.p[0].unmade));
    }
    if (!made.ones.n) return WRONG(a, "%s is not an asset of %s", name, rel);
    return duty_answer(a, ask_view_built(m, a->root, threads, &ask, name, made.ones.p[0].built));
}
Tree *duty_beside(Duty *a, const Built *x, const Built *y, uint32_t size) {
    Mem *m = a->m;
    const Built *of[2] = {x, y};
    ViewSheet s[2], both;
    const char *rel = jot_fmt(m, ".relay-art/views/%s.diff%s.png", x->name, folder_mark(m, duty_json(m, a->req), NULL)), *why;
    for (int i = 0; i < 2; i++) if (!view_picture(m, &of[i]->mesh, of[i]->mats.p, of[i]->mats.n, VIEW_MATERIALS, VIEW_SHEET, size, 35.f, 25.f, a->tool->threads, &s[i])) return WRONG(a, "%s has no triangles that can be drawn", x->name);
    float share = view_compare(m, &s[0], &s[1], &both);
    Bytes png = view_png(m, &both, a->tool->threads);
    if (!folder_write(m, a->root, rel, png.p, png.n, &why)) return WRONG(a, "%s", why);
    folder_few(m, a->root, ".relay-art/views", jot_fmt(m, "%s.diff", x->name));
    Tree *v = jot_object(m);
    jot_set(m, v, "path", jot_words(m, jot_t(rel)));
    jot_set(m, v, "changed_pixels", jot_real(m, duty_round2((double)share * 100.) / 100.));
    jot_set(m, v, "tokens", jot_whole(m, view_tokens(both.wide, both.high)));
    return v;
}

static uint64_t draws(Duty *a) { return service_doing(a->s, a->job, a->job ? a->job->file : "", "draws a picture"); }
Tree *duty_do_render(Duty *a) {
    const char *why;
    // (Where it is plain what moves, duty_meant has laid it there.)
    if (!jot_none(jot_get(a->req, "clip")) || !jot_none(jot_get(a->req, "time"))) return WRONG(a, "render takes a clip and its time with what moves: of={\"of\": \"SK_Guard\", \"clip\": \"Walk\", \"time\": 1.2}");
    const Json *req = photo_stood(a->m, a->root, duty_json(a->m, a->req), &why);
    if (!req) return WRONG(a, "%s", why);
    uint64_t id = draws(a);
    Tree *v = duty_answer(a, ask_render(a->m, &duty_ask(a)->tool, req));
    service_done(a->s, id);
    return v;
}
Tree *duty_do_look(Duty *a) {
    const OnlookWith with = {.root = a->root, .shelf = &a->tool->tiles, .threads = a->tool->threads, .stop = duty_ask(a)->tool.stop};
    uint64_t id = draws(a);
    Tree *v = duty_answer(a, onlook_call(a->m, a->s->looks, &with, duty_json(a->m, a->req)));
    service_done(a->s, id);
    return v;
}
Tree *duty_sheets(Duty *a, const char *rel, bool clean) {
    const OnlookWith with = {.root = a->root, .shelf = &a->tool->tiles, .threads = a->tool->threads, .stop = duty_ask(a)->tool.stop};
    Tree *q = jot_object(a->m);
    jot_set(a->m, q, "path", jot_words(a->m, jot_t(rel)));
    jot_set(a->m, q, "sheets", jot_words(a->m, jot_t("new")));
    jot_set(a->m, q, "clean", jot_bool(a->m, clean));
    // A file that cannot be drawn has been told of by the check itself.
    Doc *d = onlook_call(a->m, a->s->looks, &with, duty_json(a->m, q));
    return stuff_doc_get(d, "error") ? NULL : duty_answer(a, d);
}
Tree *duty_do_film(Duty *a) {
    Mem *m = a->m;
    const char *rel = duty_said(a, a->req, "path");
    DutyAsk *k = duty_ask(a);
    FxAsk fx;
    Doc *no;
    bool is;
    if (!rel) return WRONG(a, "film needs path: a .glb, an .fbx or a recipe");
    if (!ask_named(m, &k->tool, star_open(m, NULL), rel, duty_said(a, a->req, "figure"), &is, &fx, &no)) return duty_answer(a, no);
    if (!is) return duty_film_figure(a);
    uint64_t id = draws(a);
    Tree *v = duty_answer(a, ask_look(m, &k->tool, rel, &fx, duty_json(m, a->req), true));
    service_done(a->s, id);
    return v;
}
Tree *duty_do_effect(Duty *a) {
    Mem *m = a->m;
    Tree *t = duty_answer(a, ask_smoke(m, &duty_ask(a)->tool, duty_json(m, a->req))), *v = jot_object(m);
    if (!t) return NULL;
    jot_set(m, v, "ok", jot_bool(m, true));
    for (size_t i = 0; i < t->n; i++) jot_set_text(m, v, t->p[i].key, t->p[i].is);
    return v;
}

Tree *duty_do_grain(Duty *a) {
    Mem *m = a->m;
    double begun = service_clock();
    const char *dir = duty_said(a, a->req, "dir"), *why;
    GrainShelf *shelf = &a->tool->tiles;
    MakeFiles f = {0};
    Bytes b = {0};
    Wrong w = {{0}};
    if (!dir) return WRONG(a, "grain needs dir, inside the worktree");
    size_t n = strlen(dir);
    while (n && dir[n - 1] == '/') n--;
    dir = jot_fmt(m, "%.*s", (int)n, dir);
    if (!service_inside(m, a->root, jot_t(dir), &a->wrong)) return NULL;
    uint64_t all = 0;
    for (uint32_t i = 1; i <= GRAIN_TILES; i++) all |= (uint64_t)1 << i;
    grain_ready(shelf, all, a->tool->threads);
    for (uint32_t i = 1; jot_yes(jot_get(a->req, "pictures")) && i <= GRAIN_TILES; i++) {
        char name[64];
        b = (Bytes){0};
        grain_png_name(i, name);
        if (!grain_png(m, grain_drawn(shelf, i), &b, &w)) return WRONG(a, "%s: %s", name, w.why);
        PUSH(m, f, ((MakeFile){jot_word_of(m, jot_t(name)), b}));
    }
    b = (Bytes){0};
    grain_array(m, shelf, a->tool->threads, &b);
    PUSH(m, f, ((MakeFile){"T_ArtGrain.dds", b}));
    uint8_t none[64];
    b = (Bytes){0};
    for (size_t i = 0; i < sizeof none; i++) none[i] = i % 4 == 3 ? 255 : 0;
    if (!png_write(m, &(PngAsk){.wide = 4, .high = 4, .kind = PNG_RGBA, .bits = 8, .how = PNG_QUICK}, none, sizeof none, &b, &w)) return WRONG(a, "T_ArtGrain_None.png: %s", w.why);
    PUSH(m, f, ((MakeFile){"T_ArtGrain_None.png", b}));
    b = (Bytes){0};
    grain_list(m, shelf, &b);
    PUSH(m, f, ((MakeFile){"grain.json", b}));
    for (size_t i = 0; i < f.n; i++) {
        const char *to = service_inside(m, a->root, jot_t(jot_fmt(m, "%s/%s", dir, f.p[i].name)), &a->wrong);
        if (!to) return NULL;
        if ((why = service_write(m, to, f.p[i].b.p, f.p[i].b.n))) return WRONG(a, "%s: %s", f.p[i].name, why);
    }
    Tree *v = jot_object(m);
    jot_set(m, v, "ok", jot_bool(m, true));
    jot_set(m, v, "dir", jot_words(m, jot_t(dir)));
    jot_set(m, v, "tiles", jot_whole(m, GRAIN_TILES));
    jot_set(m, v, "library", jot_whole(m, GRAIN_LIBRARY));
    jot_set(m, v, "ms", jot_whole(m, (int64_t)((service_clock() - begun) * 1e3)));
    return v;
}
