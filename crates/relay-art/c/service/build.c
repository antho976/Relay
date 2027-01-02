// `build` and `check`: a line for each model with what is wrong with it. src/service.rs, `duty_do_build`, `duty_do_check`, `line`.
#include "service/body.h"
#include "mats/check.h"
#include "model/model.h"
#include "service/effect.h"
#include "solid/sculpt.h"
#include "photo/photo.h"
#include <strings.h>

/// A recipe's checks, one line per asset that passes.
static Tree *line(Mem *m, const BuiltOne *o, const CheckRules *rules, const CheckSaid *c) {
    const V3 size = sub(o->built->report.hi, o->built->report.lo);
    Tree *v = jot_object(m);
    jot_set(m, v, "asset", jot_words(m, jot_t(o->name)));
    jot_set(m, v, "ok", jot_bool(m, c->ok));
    jot_set(m, v, "tris", jot_whole(m, (int64_t)c->tris));
    const float *most_ = rules->size_max;
    // Within what its class allows (a land goes past it and may), and still as large as a house: whether it was meant so only who wrote it knows.
    if (c->ok && c->tris && !strcmp(rules->name, "default") && mostf(size.c[0], mostf(size.c[1], size.c[2])) > 10.f && size.c[0] <= most_[0] && size.c[1] <= most_[1] && size.c[2] <= most_[2])
        jot_set(m, v, "large", jot_say(m, "%.3g x %.3g x %.3g m", (double)size.c[0], (double)size.c[1], (double)size.c[2]));
    if (o->built->spent.n) jot_set(m, v, "thinned", jot_words(m, jot_t(o->built->spent.p[0])));
    jot_set(m, v, "cached", jot_bool(m, o->cached));
    jot_set(m, v, "ms", jot_real(m, duty_round2(o->ms)));
    if (o->built->far.n) { Tree *l = jot_list(m); for (size_t i = 0; i < o->built->far.n; i++) jot_push(m, l, jot_whole(m, (int64_t)o->built->far.p[i].tris)); jot_set(m, v, "lods", l); }
    if (o->built->cloth.n) { Tree *l = jot_list(m); for (size_t i = 0; i < o->built->cloth.n; i++) { const ClothTold *c = &o->built->cloth.p[i]; jot_push(m, l, service_cloth_said(m, c->points, c->seconds, c->settled, c->speed_mm, c->stretch, c->inside_mm, c->crossings)); } jot_set(m, v, "cloth", l); }
    if (o->built->painted) jot_set(m, v, "texture", duty_maps_told(m, &o->built->maps));
    if (c->findings.n) jot_set(m, v, "findings", check_findings(m, &c->findings));
    return v;
}
/// Made point by point in the maker's own code, here or in a file: it is as it was meant, whatever it looks like.
static bool by_hand(const RShape *s) {
    if (recipe_filed(s)) return true;
    while (s && s->is == R_SHAPE_SOLID) s = recipe_under(s);
    return s && s->is == R_SHAPE_MESH;
}
/// Cut shapes with repeating tiles only, of a size one walks up to.
static bool bare(const RRecipe *r, const BuiltOne *o, const CheckRules *rules) {
    const Built *b = o->built;
    float size = 0.f;
    for (int k = 0; k < 3; k++) size = mostf(size, b->report.hi.c[k] - b->report.lo.c[k]);
    if (o->is_piece || b->painted || b->worn.n || net_marked(&b->mesh) || !(size >= 0.05f && size < 4.f) || (rules->has_close && !rules->close) || !strncmp(o->name, "SM_Near", 7)) return false;
    // Nobody sculpts grass, or water, or what came by itself. And who brings a mesh of their own, or says what its materials are, knows what it wants.
    for (size_t i = 0; i < r->assets.n; i++) {
        const RAssetRecipe *a = &r->assets.p[i];
        if (!recipe_is(a->name, o->name)) continue;
        bool grown = true, own = a->stuffs.n > 0;
        for (size_t k = 0; k < a->parts.n; k++) { const RShape *s = &a->parts.p[k].shape; grown &= recipe_grown(s) != NULL; own |= by_hand(s); }
        if (grown || own) return false;
    }
    return true;
}
/// What a figure's triangles cost, and what its pictures are and are not.
static void painted(Mem *m, Tree *v, const DutyBody *b, const CheckRules *rules) {
    Tree *much = service_budget(m, b->all.is, rules->name, rules->budget), *found = jot_there(v, "findings");
    if (much && found && found->kind == JSON_LIST) jot_push(m, found, much);
    if (!b->bare) return;
    jot_set(m, v, "texture", duty_maps_told(m, b->bare));
    // Its own skin's name is nobody's in the recipe, and needs none to say what it is; nor do the head, the eyes and what else of its own stays without paint.
    JsonOut o = json_out(m, false);
    recipe_json(&o, recipe_way_RFigureRecipe(), b->recipe);
    const Text text = {(const char *)o.to.p, o.to.n};
    RStuffs told = {0};
    for (size_t i = 0; i < b->all.worn.n; i++) PUSH(m, told, b->all.worn.p[i]);
    for (size_t i = 0; i <= b->bare->others.n; i++) {
        const Words *left = i ? &b->bare->others.p[i - 1].said.unpainted : &b->bare->said.unpainted;
        for (size_t k = 0; k < left->n; k++)
            if (jot_find(text, jot_fmt(m, "\"%s\"", left->p[k])) == SIZE_MAX) PUSH(m, told, ((RStuff){.name = jot_t(left->p[k])}));
    }
    CheckFindings l = check_maps(m, b->bare, rules, false, &told);
    if (l.n) {
        const FigureMesh is = service_mesh(b->all.is);
        Words mats = {0};
        for (size_t i = 0; i < is.many; i++) PUSH(m, mats, is.mats[i]);
        check_drawn(m, &l, is.mesh, &mats, b->bare);
    }
    if (l.n) jot_set(m, v, "texture_findings", check_findings(m, &l));
}
Tree *duty_figure_said(Duty *a, const DutyBody *b, const CheckRules *rules) { Tree *v = duty_measured(a, b); painted(a->m, v, b, rules); return v; }
/// What the recipe itself was told of, under "warnings".
void duty_warned(Mem *m, const RRecipe *r, Tree *v) {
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
}
static Tree *build(Duty *a, const char *rel) {
    Mem *m = a->m;
    CheckConfig cfg;
    Made made;
    Words only = duty_names(a, "assets"), rough = {0};
    a->said_only = true;
    if (!duty_config(a, &cfg) || !duty_made(a, rel, &only, &made)) return NULL;
    const RRecipe *r = made.r.recipe;
    Tree *lines = jot_list(m);
    Flaws faults = {0};
    int64_t failed = 0;
    const CheckSaids said = duty_checked(a, &made, &cfg);
    for (size_t i = 0; i < made.ones.n; i++) {
        const BuiltOne *o = &made.ones.p[i];
        const CheckRules *rules = check_rules(&cfg, o->name);
        const CheckSaid c = AT(said, i);
        Tree *v = line(m, o, rules, &c);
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
        jot_out(v, "tree");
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
    TileOnes painted_ = {0};
    if (!duty_tiles(a, r, &only, &painted_)) return NULL;
    for (size_t i = 0; i < painted_.n; i++) {
        const RTile *t = painted_.p[i].t;
        const char *name = painted_.p[i].name;
        const Maps x = *painted_.p[i].maps;
        const bool cached = painted_.p[i].cached;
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
    // Where one works after a photograph, how to see it there without a build.
    for (size_t i = 0; i < made.ones.n; i++) if (photo_by_clay(duty_asset(r, made.ones.p[i].name), NULL, 1e9, 1e9, NULL, &(PhotoClay){0})) {
        jot_set(m, v, "on_photo", jot_say(m, "art_view asset=\"%s\" photo=\"<its photo>\": the outline on it, in seconds, no build needed", made.ones.p[i].name));
        break;
    }
    duty_warned(m, r, v);
    if (r->printed.n) { Tree *l = jot_list(m); for (size_t i = 0; i < r->printed.n; i++) jot_push(m, l, jot_words(m, r->printed.p[i])); jot_set(m, v, "printed", l); }
    return v;
}
Tree *duty_do_build(Duty *a) { const char *rel = duty_said(a, a->req, "recipe"); return rel ? build(a, rel) : WRONG(a, "build needs recipe"); }

/// Nothing in what was found of a file is an error.
static bool sound(const Tree *v) {
    const Tree *l = jot_get(v, "findings");
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) { const Tree *x = jot_at(l, i); if (x->kind == JSON_TEXT && x->text.n > 6 && !memcmp(x->text.p, "ERROR ", 6)) return false; }
    return true;
}
Tree *duty_do_check(Duty *a) {
    const char *rel = duty_said(a, a->req, "path");
    if (!rel) rel = duty_said(a, a->req, "recipe");
    if (!rel) return WRONG(a, "check needs path");
    if (duty_figure_file(rel)) {
        Tree *v = duty_probed(a, rel), *more;
        const size_t n = strlen(rel);
        // What no check can judge is laid before whoever asked for one, once for each new file.
        if (v && n > 4 && !strcasecmp(rel + n - 4, ".glb") && jot_get(a->req, "sheets")->kind != JSON_FALSE && (more = duty_sheets(a, rel, sound(v)))) for (size_t i = 0; i < more->n; i++) jot_set_text(a->m, v, more->p[i].key, more->p[i].is);
        return v;
    }
    static const char *const FILES[] = {"beside", "size", "more", "high", "px"};
    for (int i = 0; i < 5; i++) if (jot_get(a->req, FILES[i])->kind != JSON_NULL) return WRONG(a, "%s is asked of a model's file (.glb, .gltf); export the recipe and check what it wrote", FILES[i]);
    return build(a, rel);
}
