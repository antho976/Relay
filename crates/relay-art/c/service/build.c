// `build` and `check`: a line for each model with what is wrong with it. src/service.rs, `duty_do_build`, `duty_do_check`, `line`.
#include "service/body.h"
#include "mats/check.h"
#include "model/model.h"
#include "service/effect.h"
#include "solid/sculpt.h"

/// A recipe's checks, one line per asset that passes.
static Tree *line(Mem *m, const BuiltOne *o, const CheckSaid *c) {
    Tree *v = jot_object(m);
    jot_set(m, v, "asset", jot_words(m, jot_t(o->name)));
    jot_set(m, v, "ok", jot_bool(m, c->ok));
    jot_set(m, v, "tris", jot_whole(m, (int64_t)c->tris));
    jot_set(m, v, "cached", jot_bool(m, o->cached));
    jot_set(m, v, "ms", jot_real(m, duty_round2(o->ms)));
    if (o->built->far.n) { Tree *l = jot_list(m); for (size_t i = 0; i < o->built->far.n; i++) jot_push(m, l, jot_whole(m, (int64_t)o->built->far.p[i].tris)); jot_set(m, v, "lods", l); }
    if (o->built->painted) jot_set(m, v, "texture", duty_maps_told(m, &o->built->maps));
    if (c->findings.n) jot_set(m, v, "findings", check_findings(m, &c->findings));
    return v;
}
/// Cut shapes with repeating tiles only, of a size one walks up to.
static bool bare(const RRecipe *r, const BuiltOne *o, const CheckRules *rules) {
    const Built *b = o->built;
    float size = 0.f;
    for (int k = 0; k < 3; k++) size = mostf(size, b->report.hi.c[k] - b->report.lo.c[k]);
    if (o->is_piece || b->painted || b->worn.n || net_marked(&b->mesh) || !(size >= 0.05f && size < 4.f) || (rules->has_close && !rules->close) || !strncmp(o->name, "SM_Near", 7)) return false;
    // Nobody sculpts grass, or water, or what came by itself.
    for (size_t i = 0; i < r->assets.n; i++) {
        const RAssetRecipe *a = &r->assets.p[i];
        if (!recipe_is(a->name, o->name)) continue;
        bool grown = true;
        for (size_t k = 0; k < a->parts.n; k++) grown &= recipe_grown(&a->parts.p[k].shape) != NULL;
        if (grown) return false;
    }
    return true;
}
/// What a figure's triangles cost, and what its pictures are and are not.
static void painted(Mem *m, Tree *v, const DutyBody *b, const CheckRules *rules) {
    Tree *much = service_budget(m, b->all.is, rules->name, rules->budget), *found = jot_there(v, "findings");
    if (much && found && found->kind == JSON_LIST) jot_push(m, found, much);
    if (!b->bare) return;
    jot_set(m, v, "texture", duty_maps_told(m, b->bare));
    // Its own skin's name is nobody's in the recipe, and needs none to say what it is.
    JsonOut o = json_out(m, false);
    recipe_json(&o, recipe_way_RFigureRecipe(), b->recipe);
    const Text text = {(const char *)o.to.p, o.to.n};
    RStuffs told = {0};
    for (size_t i = 0; i < b->all.worn.n; i++) PUSH(m, told, b->all.worn.p[i]);
    for (size_t i = 0; i <= b->bare->others.n; i++) {
        const char *n = i ? b->bare->others.p[i - 1].material : b->bare->material;
        if (jot_find(text, jot_fmt(m, "\"%s\"", n)) == SIZE_MAX) PUSH(m, told, ((RStuff){.name = jot_t(n)}));
    }
    const CheckFindings l = check_maps(m, b->bare, rules, false, &told);
    if (l.n) jot_set(m, v, "texture_findings", check_findings(m, &l));
}
static Tree *build(Duty *a, const char *rel) {
    Mem *m = a->m;
    CheckConfig cfg;
    Made made;
    Words only = duty_names(a, "assets"), rough = {0};
    if (!duty_config(a, &cfg) || !duty_made(a, rel, &only, &made)) return NULL;
    const RRecipe *r = made.r.recipe;
    Tree *lines = jot_list(m);
    Flaws faults = {0};
    int64_t failed = 0;
    for (size_t i = 0; i < made.ones.n; i++) {
        const BuiltOne *o = &made.ones.p[i];
        const CheckRules *rules = check_rules(&cfg, o->name);
        CheckSaid c = check_asset(m, o->built, duty_asset(r, o->name), rules, a->tool->threads);
        Tree *v = line(m, o, &c);
        jot_push(m, lines, v);
        failed += !c.ok;
        flaw_in(m, o->name, NULL, jot_get(v, "findings"), &faults);
        if (bare(r, o, rules)) PUSH(m, rough, o->name);
    }
    DutyBodies bodies;
    Tree *figures = jot_list(m);
    if (!duty_bodies(a, rel, &made, &only, false, &bodies)) return NULL;
    for (size_t i = 0; i < bodies.n; i++) {
        const DutyBody *b = &bodies.p[i];
        Tree *v = duty_measured(a, b);
        // The tree is for `rig`: here it would be said again at each build.
        jot_drop(v, "tree");
        jot_set(m, v, "cached", jot_bool(m, false));
        jot_set(m, v, "ms", jot_real(m, duty_round2(b->ms)));
        painted(m, v, b, check_rules(&cfg, b->name));
        jot_push(m, figures, v);
        failed += !duty_sound(v);
        duty_figure_faults(a, v, &faults);
    }
    flaw_worst_first(m, &faults);
    Tree *v = jot_object(m);
    jot_set(m, v, "recipe", jot_words(m, jot_t(rel)));
    jot_set(m, v, "eval_ms", jot_real(m, duty_round2(made.eval_ms)));
    jot_set(m, v, "failed", jot_whole(m, failed));
    // Before the lesser findings of each model, among which one that ruins the scene was once overlooked.
    if (faults.n) { Tree *l = jot_list(m); for (size_t i = 0; i < faults.n; i++) jot_push(m, l, jot_words(m, jot_t(flaw_line(m, &faults.p[i])))); jot_set(m, v, "fails", l); }
    const char *hint = duty_body_hint(a, rel, &bodies);
    if (hint) jot_set(m, v, "skill", jot_words(m, jot_t(hint)));
    // Once a build, not once a model: which are props a player may walk up to, only the agent knows.
    if (rough.n) {
        const char *l = "";
        for (size_t i = 0; i < rough.n && i < 3; i++) l = jot_fmt(m, "%s%s%s", l, i ? ", " : "", rough.p[i]);
        jot_set(m, v, "unfinished", jot_say(m, "%s%s: cut shapes with repeating tiles only. One that is seen close wants sculpting and its own pictures: art_spec(\"sculpt\"); art.toml close = false says a class is not", l, rough.n > 3 ? jot_fmt(m, " and %zu more", rough.n - 3) : ""));
    }
    jot_set(m, v, "assets", lines);
    if (figures->n) jot_set(m, v, "figures", figures);
    Tree *tiles = jot_list(m), *effects = jot_list(m);
    for (size_t i = 0; i < r->tiles.n; i++) {
        const RTile *t = &r->tiles.p[i];
        const char *name = jot_word_of(m, t->name);
        if (only.n && !duty_among(&only, name)) continue;
        Maps x;
        bool cached;
        if (!duty_tile(a, t, &x, &cached)) return NULL;
        Tree *o = jot_object(m);
        jot_set(m, o, "tile", jot_words(m, t->name));
        jot_set(m, o, "metres", jot_real(m, t->metres));
        jot_set(m, o, "cached", jot_bool(m, cached));
        jot_set(m, o, "size", jot_whole(m, x.size));
        jot_set(m, o, "px_per_m", jot_real32(m, x.said.px_per_m));
        jot_set(m, o, "mean", jot_real32(m, x.said.mean));
        jot_set(m, o, "memory_mb", jot_real32(m, x.said.memory_mb));
        jot_set(m, o, "paint_ms", jot_real32(m, x.said.paint_ms));
        static const RStuffs NOTHING;
        CheckFindings found = check_maps(m, &x, check_rules(&cfg, name), true, &NOTHING);
        if (found.n) jot_set(m, o, "findings", check_findings(m, &found));
        if (x.said.notes.n) { Tree *l = jot_list(m); for (size_t k = 0; k < x.said.notes.n; k++) jot_push(m, l, jot_words(m, jot_t(x.said.notes.p[k]))); jot_set(m, o, "notes", l); }
        jot_push(m, tiles, o);
    }
    if (tiles->n) jot_set(m, v, "tiles", tiles);
    for (size_t i = 0; i < r->effects.n; i++) {
        const REffectRecipe *e = &r->effects.p[i];
        const char *why;
        if (only.n && !duty_among(&only, jot_word_of(m, e->name))) continue;
        Tree *f = service_effect(m, &e->ask, e->name, &why);
        if (!f || !f->n) continue;
        Tree *o = jot_object(m);
        jot_set(m, o, "effect", jot_words(m, e->name));
        jot_set(m, o, "findings", f);
        jot_push(m, effects, o);
    }
    if (effects->n) jot_set(m, v, "effects", effects);
    if ((r->falls.n || r->place) && !only.n) {
        const LevelAll *level;
        Tree *place = jot_list(m), *physics = jot_list(m);
        if (!duty_level(a, rel, &made, &level, NULL)) return NULL;
        for (size_t i = 0; i < level->of.said.n; i++) {
            JsonWrong w;
            Tree *s = jot_read(m, level->of.said.p[i], &w);
            if (!s) give_up("what a level says is no JSON");
            jot_push(m, jot_there(s, "strew") || jot_there(s, "put") ? place : physics, s);
        }
        if (r->falls.n) jot_set(m, v, "physics", physics);
        if (place->n) jot_set(m, v, "place", place);
    }
    if (r->warnings.n) {
        Tree *l = jot_list(m);
        for (size_t i = 0; i < r->warnings.n; i++) {
            const RWarning *w = &r->warnings.p[i];
            Tree *o = jot_object(m);
            jot_set(m, o, "at", duty_span(m, &w->at));
            jot_set(m, o, "message", jot_words(m, w->message));
            jot_set(m, o, "fix", jot_words(m, w->fix));
            jot_push(m, l, o);
        }
        jot_set(m, v, "warnings", l);
    }
    if (r->printed.n) { Tree *l = jot_list(m); for (size_t i = 0; i < r->printed.n; i++) jot_push(m, l, jot_words(m, r->printed.p[i])); jot_set(m, v, "printed", l); }
    return v;
}
Tree *duty_do_build(Duty *a) { const char *rel = duty_said(a, a->req, "recipe"); return rel ? build(a, rel) : WRONG(a, "build needs recipe"); }

/// What src/rig/glb.rs refuses of a .glb before its mesh is read, and whether it has more than that mesh: bones, clips, or several things, which make
/// it a figure. NULL: it is one still thing.
static const char *still(Mem *m, const Bytes *b, bool *moves) {
    *moves = false;
    if (b->n < 20 || memcmp(b->p, "glTF", 4)) return "not a .glb";
    uint32_t n = (uint32_t)b->p[12] | (uint32_t)b->p[13] << 8 | (uint32_t)b->p[14] << 16 | (uint32_t)b->p[15] << 24;
    if (n > b->n - 20) return "cut short";
    Json d;
    JsonWrong w;
    if (!json_read(m, b->p + 20, n, &d, &w)) return jot_word_of(m, jot_t(w.why));
    const Json *l = json_get(&d, "extensionsRequired");
    for (size_t i = 0; l && l->kind == JSON_LIST && i < l->n; i++) {
        const Json *x = &l->list[i];
        Text t = {x->text, x->n};
        if (x->kind == JSON_TEXT && (jot_find(t, "draco") != SIZE_MAX || jot_find(t, "meshopt") != SIZE_MAX)) return jot_fmt(m, "it is packed with %.*s: export it without mesh compression", TREE_T(t));
    }
    const Json *own = json_get(&d, "asset"), *made = own ? json_get(own, "generator") : NULL;
    l = json_get(&d, "images");
    for (size_t i = 0; l && l->kind == JSON_LIST && i < l->n; i++) { const Json *v = json_get(&l->list[i], "bufferView"); uint64_t k; if ((!v || !json_u64(v, &k)) && !(made && json_is(made, "relay-art"))) return "its pictures are in other files: export it as one .glb"; }
    const Json *skins = json_get(&d, "skins"), *clips = json_get(&d, "animations"), *nodes = json_get(&d, "nodes"), *meshes = json_get(&d, "meshes");
    size_t many = 0;
    for (size_t i = 0; nodes && nodes->kind == JSON_LIST && i < nodes->n; i++) {
        const Json *k = json_get(&nodes->list[i], "mesh"), *mesh, *name;
        uint64_t at;
        if (!k || !json_u64(k, &at)) continue;
        mesh = meshes ? json_at(meshes, at) : NULL;
        name = mesh ? json_get(mesh, "name") : NULL;
        if (!name || name->kind != JSON_TEXT) name = json_get(&nodes->list[i], "name");
        many += !(name && name->kind == JSON_TEXT && jot_starts((Text){name->text, name->n}, "UCX_"));
    }
    *moves = (skins && skins->kind == JSON_LIST && skins->n) || (clips && clips->kind == JSON_LIST && clips->n) || many > 1;
    return NULL;
}
/// A .glb from elsewhere, by the rules of its name.
static Tree *glb(Duty *a, const char *rel) {
    Mem *m = a->m;
    Bytes b;
    CheckConfig cfg;
    Imported f;
    const char *p = service_inside(m, a->root, jot_t(rel), &a->wrong), *why;
    if (!p) return NULL;
    size_t n = strlen(rel);
    if ((why = service_read(m, p, false, &b))) return WRONG(a, "%s: %s", rel, why);
    bool moves = !strcasecmp(rel + n - 4, ".fbx");
    if (!moves && (why = still(m, &b, &moves))) return WRONG(a, "%s: %s", rel, why);
    if (moves) {
        FigureCall *k = duty_figures(a);
        Tree *v = service_file_said(k, rel);
        if (!v) a->wrong = k->wrong;
        return v;
    }
    const char *stem = strrchr(p, '/') + 1, *dot = strrchr(stem, '.');
    why = import_glb(m, b.p, b.n, (Named){stem, dot && dot != stem ? (size_t)(dot - stem) : strlen(stem)}, &f);
    if (why) return WRONG(a, "%s", why);
    Built *o = NEW(m, Built, {.name = jot_word_of(m, (Text){f.name.p, f.name.n}), .mesh = f.mesh, .collision = f.collision});
    for (size_t i = 0; i < f.mats.n; i++) PUSH(m, o->mats, jot_word_of(m, (Text){f.mats.p[i].p, f.mats.p[i].n}));
    Mesh welded = mesh_weld(m, &f.mesh, 1e-6f, a->tool->threads);
    o->report = mesh_report(&welded, a->tool->threads);
    if (!duty_config(a, &cfg)) return NULL;
    const CheckRules *rules = check_rules(&cfg, o->name);
    CheckSaid c = check_asset(m, o, NULL, rules, a->tool->threads);
    CheckFindings more = check_file(m, b.p, b.n, rules);
    for (size_t i = 0; i < more.n; i++) PUSH(m, c.findings, more.p[i]);
    c.ok = true;
    for (size_t i = 0; i < c.findings.n; i++) c.ok &= !c.findings.p[i].error;
    Tree *v = jot_object(m), *l = jot_list(m);
    jot_push(m, l, check_tree(m, &c));
    jot_set(m, v, "path", jot_words(m, jot_t(rel)));
    jot_set(m, v, "assets", l);
    return v;
}
Tree *duty_do_check(Duty *a) {
    const char *rel = duty_said(a, a->req, "path");
    if (!rel) rel = duty_said(a, a->req, "recipe");
    if (!rel) return WRONG(a, "check needs path");
    return duty_figure_file(rel) ? glb(a, rel) : build(a, rel);
}
