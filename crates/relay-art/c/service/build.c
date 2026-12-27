// `build` and `check`: a line for each model with what is wrong with it. src/service.rs, `op_build`, `op_check`, `line`.
#include "service/in.h"
#include "mats/check.h"
#include "model/model.h"
#include "service/effect.h"
#include "solid/sculpt.h"

/// A recipe's checks, one line per asset that passes.
static Tree *line(Mem *m, const BuiltOne *o, const CheckSaid *c) {
    Tree *v = tree_object(m);
    tree_set(m, v, "asset", tree_words(m, tree_t(o->name)));
    tree_set(m, v, "ok", tree_bool(m, c->ok));
    tree_set(m, v, "tris", tree_whole(m, (int64_t)c->tris));
    tree_set(m, v, "cached", tree_bool(m, o->cached));
    tree_set(m, v, "ms", tree_real(m, ask_round2(o->ms)));
    if (o->built->far.n) { Tree *l = tree_list(m); for (size_t i = 0; i < o->built->far.n; i++) tree_push(m, l, tree_whole(m, (int64_t)o->built->far.p[i].tris)); tree_set(m, v, "lods", l); }
    if (o->built->painted) tree_set(m, v, "texture", ask_maps_told(m, &o->built->maps));
    if (c->findings.n) tree_set(m, v, "findings", check_findings(m, &c->findings));
    return v;
}
/// Cut shapes with repeating tiles only, of a size one walks up to.
static bool bare(const RRecipe *r, const BuiltOne *o, const CheckRules *rules) {
    const Built *b = o->built;
    float size = 0.f;
    for (int k = 0; k < 3; k++) size = fmaxf(size, b->report.hi.c[k] - b->report.lo.c[k]);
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
static Tree *build(Ask *a, const char *rel) {
    Mem *m = a->m;
    CheckConfig cfg;
    Made made;
    Words only = ask_names(a, "assets"), rough = {0};
    if (!ask_config(a, &cfg) || !ask_made(a, rel, &only, &made)) return NULL;
    const RRecipe *r = made.r.recipe;
    Tree *lines = tree_list(m);
    Faults faults = {0};
    int64_t failed = 0;
    for (size_t i = 0; i < made.ones.n; i++) {
        const BuiltOne *o = &made.ones.p[i];
        const CheckRules *rules = check_rules(&cfg, o->name);
        CheckSaid c = check_asset(m, o->built, ask_asset(r, o->name), rules, a->tool->threads);
        Tree *v = line(m, o, &c);
        tree_push(m, lines, v);
        failed += !c.ok;
        fault_in(m, o->name, NULL, tree_get(v, "findings"), &faults);
        if (bare(r, o, rules)) PUSH(m, rough, o->name);
    }
    if (ask_later_in(a, &made, &only, !only.n)) return NULL;
    fault_worst_first(m, &faults);
    Tree *v = tree_object(m);
    tree_set(m, v, "recipe", tree_words(m, tree_t(rel)));
    tree_set(m, v, "eval_ms", tree_real(m, ask_round2(made.eval_ms)));
    tree_set(m, v, "failed", tree_whole(m, failed));
    // Before the lesser findings of each model, among which one that ruins the scene was once overlooked.
    if (faults.n) { Tree *l = tree_list(m); for (size_t i = 0; i < faults.n; i++) tree_push(m, l, tree_words(m, tree_t(fault_line(m, &faults.p[i])))); tree_set(m, v, "fails", l); }
    // Once a build, not once a model: which are props a player may walk up to, only the agent knows.
    if (rough.n) {
        const char *l = "";
        for (size_t i = 0; i < rough.n && i < 3; i++) l = tree_fmt(m, "%s%s%s", l, i ? ", " : "", rough.p[i]);
        tree_set(m, v, "unfinished", tree_say(m, "%s%s: cut shapes with repeating tiles only. One that is seen close wants sculpting and its own pictures: art_spec(\"sculpt\"); art.toml close = false says a class is not", l, rough.n > 3 ? tree_fmt(m, " and %zu more", rough.n - 3) : ""));
    }
    tree_set(m, v, "assets", lines);
    Tree *tiles = tree_list(m), *effects = tree_list(m);
    for (size_t i = 0; i < r->tiles.n; i++) {
        const RTile *t = &r->tiles.p[i];
        const char *name = tree_word_of(m, t->name);
        if (only.n && !ask_among(&only, name)) continue;
        Maps x;
        bool cached;
        if (!ask_tile(a, t, &x, &cached)) return NULL;
        Tree *o = tree_object(m);
        tree_set(m, o, "tile", tree_words(m, t->name));
        tree_set(m, o, "metres", tree_real(m, t->metres));
        tree_set(m, o, "cached", tree_bool(m, cached));
        tree_set(m, o, "size", tree_whole(m, x.size));
        tree_set(m, o, "px_per_m", tree_real32(m, x.said.px_per_m));
        tree_set(m, o, "mean", tree_real32(m, x.said.mean));
        tree_set(m, o, "memory_mb", tree_real32(m, x.said.memory_mb));
        tree_set(m, o, "paint_ms", tree_real32(m, x.said.paint_ms));
        static const RStuffs NOTHING;
        CheckFindings found = check_maps(m, &x, check_rules(&cfg, name), true, &NOTHING);
        if (found.n) tree_set(m, o, "findings", check_findings(m, &found));
        if (x.said.notes.n) { Tree *l = tree_list(m); for (size_t k = 0; k < x.said.notes.n; k++) tree_push(m, l, tree_words(m, tree_t(x.said.notes.p[k]))); tree_set(m, o, "notes", l); }
        tree_push(m, tiles, o);
    }
    if (tiles->n) tree_set(m, v, "tiles", tiles);
    for (size_t i = 0; i < r->effects.n; i++) {
        const REffectRecipe *e = &r->effects.p[i];
        const char *why;
        if (only.n && !ask_among(&only, tree_word_of(m, e->name))) continue;
        Tree *f = service_effect(m, &e->ask, e->name, &why);
        if (!f || !f->n) continue;
        Tree *o = tree_object(m);
        tree_set(m, o, "effect", tree_words(m, e->name));
        tree_set(m, o, "findings", f);
        tree_push(m, effects, o);
    }
    if (effects->n) tree_set(m, v, "effects", effects);
    if (r->warnings.n) {
        Tree *l = tree_list(m);
        for (size_t i = 0; i < r->warnings.n; i++) {
            const RWarning *w = &r->warnings.p[i];
            Tree *o = tree_object(m);
            tree_set(m, o, "at", ask_span(m, &w->at));
            tree_set(m, o, "message", tree_words(m, w->message));
            tree_set(m, o, "fix", tree_words(m, w->fix));
            tree_push(m, l, o);
        }
        tree_set(m, v, "warnings", l);
    }
    if (r->printed.n) { Tree *l = tree_list(m); for (size_t i = 0; i < r->printed.n; i++) tree_push(m, l, tree_words(m, r->printed.p[i])); tree_set(m, v, "printed", l); }
    return v;
}
Tree *op_build(Ask *a) { const char *rel = ask_said(a, a->req, "recipe"); return rel ? build(a, rel) : WRONG(a, "build needs recipe"); }

/// What src/rig/glb.rs refuses of a .glb before its mesh is read, and whether it has more than that mesh: bones, clips, or several things, which make
/// it a figure. NULL: it is one still thing.
static const char *still(Mem *m, const Bytes *b, bool *moves) {
    *moves = false;
    if (b->n < 20 || memcmp(b->p, "glTF", 4)) return "not a .glb";
    uint32_t n = (uint32_t)b->p[12] | (uint32_t)b->p[13] << 8 | (uint32_t)b->p[14] << 16 | (uint32_t)b->p[15] << 24;
    if (n > b->n - 20) return "cut short";
    Json d;
    JsonWrong w;
    if (!json_read(m, b->p + 20, n, &d, &w)) return tree_word_of(m, tree_t(w.why));
    const Json *l = json_get(&d, "extensionsRequired");
    for (size_t i = 0; l && l->kind == JSON_LIST && i < l->n; i++) {
        const Json *x = &l->list[i];
        Text t = {x->text, x->n};
        if (x->kind == JSON_TEXT && (tree_find(t, "draco") != SIZE_MAX || tree_find(t, "meshopt") != SIZE_MAX)) return tree_fmt(m, "it is packed with %.*s: export it without mesh compression", TREE_T(t));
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
        many += !(name && name->kind == JSON_TEXT && tree_starts((Text){name->text, name->n}, "UCX_"));
    }
    *moves = (skins && skins->kind == JSON_LIST && skins->n) || (clips && clips->kind == JSON_LIST && clips->n) || many > 1;
    return NULL;
}
/// A .glb from elsewhere, by the rules of its name.
static Tree *glb(Ask *a, const char *rel) {
    Mem *m = a->m;
    Bytes b;
    CheckConfig cfg;
    Imported f;
    const char *p = service_inside(m, a->root, tree_t(rel), &a->wrong), *why;
    if (!p) return NULL;
    size_t n = strlen(rel);
    if ((why = service_read(m, p, false, &b))) return WRONG(a, "%s: %s", rel, why);
    if (!strcasecmp(rel + n - 4, ".fbx")) return op_not_yet(a, "a model that is no .glb");
    bool moves;
    if ((why = still(m, &b, &moves))) return WRONG(a, "%s: %s", rel, why);
    if (moves) return op_not_yet(a, "a file with bones or clips");
    const char *stem = strrchr(p, '/') + 1, *dot = strrchr(stem, '.');
    why = import_glb(m, b.p, b.n, (Named){stem, dot && dot != stem ? (size_t)(dot - stem) : strlen(stem)}, &f);
    if (why) return WRONG(a, "%s", why);
    Built *o = NEW(m, Built, {.name = tree_word_of(m, (Text){f.name.p, f.name.n}), .mesh = f.mesh, .collision = f.collision});
    for (size_t i = 0; i < f.mats.n; i++) PUSH(m, o->mats, tree_word_of(m, (Text){f.mats.p[i].p, f.mats.p[i].n}));
    Mesh welded = mesh_weld(m, &f.mesh, 1e-6f, a->tool->threads);
    o->report = mesh_report(&welded, a->tool->threads);
    if (!ask_config(a, &cfg)) return NULL;
    const CheckRules *rules = check_rules(&cfg, o->name);
    CheckSaid c = check_asset(m, o, NULL, rules, a->tool->threads);
    CheckFindings more = check_file(m, b.p, b.n, rules);
    for (size_t i = 0; i < more.n; i++) PUSH(m, c.findings, more.p[i]);
    c.ok = true;
    for (size_t i = 0; i < c.findings.n; i++) c.ok &= !c.findings.p[i].error;
    Tree *v = tree_object(m), *l = tree_list(m);
    tree_push(m, l, check_tree(m, &c));
    tree_set(m, v, "path", tree_words(m, tree_t(rel)));
    tree_set(m, v, "assets", l);
    return v;
}
Tree *op_check(Ask *a) {
    const char *rel = ask_said(a, a->req, "path");
    if (!rel) rel = ask_said(a, a->req, "recipe");
    if (!rel) return WRONG(a, "check needs path");
    return ask_figure_file(rel) ? glb(a, rel) : build(a, rel);
}
