// `match`, `review`, `brief`, `snap`, what `query` measures of parts, and the brief's hold on an export: src/review (mod.rs, verdict.rs, brief.rs,
// matching.rs), and c/since. They are answered there; here is where the bodies it looks at come from.
#include "service/body.h"
#include "model/npz.h"
#include "service/join.h"
#include "service/faults.h"
#include "model/model.h"
#include "review/bones.h"
#include "review/match.h"
#include "photo/photo.h"
#include "review/verdict.h"
#include "hairs/hairs.h"
#include "sight/sight.h"
#include "eye/eye.h"
#include "since/since.h"
#include "other/blake3/blake3.h"

/// `rel`, `made`: the recipe that was run last, so that of one recipe each figure is made once a call and what was made of it before still lies there.
typedef struct { Duty *a; const char *rel; Made made; } Bodies;
static bool body_of(Duty *a, const Made *made, const BuiltOne *o, BodyOf *out) {
    Mem *m = a->m;
    const Built *b = o->built;
    Bytes glb;
    if (!duty_file(a, b, &glb)) return false;
    *out = review_asset(m, b->name, &b->mesh, b->mats.p, b->mats.n, duty_asset(made->r.recipe, o->name), made->r.text);
    out->painted = b->painted || b->worn.n;
    review_looks(m, out, glb.p, glb.n, &a->tool->tiles, a->tool->threads);
    return true;
}
static const char *hex(Mem *m, const uint8_t key[32]) { char t[65]; for (int i = 0; i < 32; i++) snprintf(t + 2 * i, 3, "%02x", key[i]); return jot_word_of(m, jot_t(t)); }
static void figure_of(Duty *a, const Made *made, const DutyBody *b, BodyOf *out) {
    *out = review_figure(a->m, b->all.is, b->recipe, made->r.text);
    out->painted = b->bare;
    review_figure_looks(a->m, out, &b->all.maps, &a->tool->tiles, a->tool->threads);
}
/// What a model's file holds, and what it is.
static bool file_of(Duty *a, const char *rel, struct Figure **is, const char **key, BodyOf *out) {
    FigureCall *k = duty_figures(a);
    static const FigWant ALL;
    uint8_t sum[32];
    blake3_hasher h;
    Bytes b;
    struct Figure *f = fig_room(k->own);
    if (!service_figure(k, rel, NULL, &ALL, f, NULL, NULL)) { a->wrong = k->wrong; return false; }
    const char *p = service_inside(a->m, a->root, jot_t(rel), &a->wrong), *why;
    if (!p) return false;
    if ((why = service_read(a->m, p, false, &b)) || (why = import_over(a->m, &b))) return WRONG(a, "%s: %s", rel, service_near(a->m, p, rel, why));
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, b.p, b.n);
    blake3_hasher_finalize(&h, sum, 32);
    *is = f;
    *key = hex(a->m, sum);
    *out = review_figure(a->m, f, NULL, (Text){"", 0});
    review_figure_looks(a->m, out, NULL, &a->tool->tiles, a->tool->threads);
    duty_noted(a, rel, NULL);
    LookReliefs reliefs = {0};
    for (size_t i = 0; i < out->looks.n; i++) PUSH(a->m, reliefs, &out->looks.p[i].normal_map);
    look_by_tangents(a->m, b.p, b.n, reliefs);
    return true;
}
bool duty_file_body(Duty *a, const char *rel, BodyOf *out) { struct Figure *f; const char *key; return file_of(a, rel, &f, &key, out); }
/// One thing to look at: an asset or a figure of a recipe by its name, the only one when none is said, or what a file holds.
static bool one_of(Bodies *k, const char *rel, const char *name, const char **key, BodyOf *out) {
    Duty *a = k->a;
    Mem *m = a->m;
    Words all = {0}, only = {0};
    struct Figure *f;
    if (duty_figure_file(rel)) return file_of(a, rel, &f, key, out);
    if (!k->rel || strcmp(k->rel, rel)) { k->rel = NULL; if (!duty_recipe(a, rel, &k->made)) return false; k->rel = rel; }
    Made made = k->made;
    const RRecipe *r = made.r.recipe;
    made.ones = (BuiltOnes){0};
    for (size_t i = 0; i < r->assets.n; i++) if (r->assets.p[i].done) PUSH(m, all, jot_word_of(m, r->assets.p[i].name));
    for (size_t i = 0; i < r->figures.n; i++) PUSH(m, all, jot_word_of(m, r->figures.p[i].name));
    if (!name) {
        if (all.n == 1) name = all.p[0];
        // The one body, in a recipe that also makes its things.
        else if (r->figures.n == 1) name = jot_word_of(m, r->figures.p[0].name);
        else if (!all.n) return WRONG(a, "%s makes nothing: no asset has done()", rel);
        else {
            const char *l = "";
            for (size_t i = 0; i < all.n; i++) l = jot_fmt(m, "%s%s%s", l, i ? ", " : "", all.p[i]);
            return WRONG(a, "say which with `asset`: %s", l);
        }
    }
    PUSH(m, only, name);
    if (!duty_make(a, rel, &only, &made)) return false;
    for (size_t i = 0; i < r->figures.n; i++) {
        DutyBodies made_ = {0};
        if (!recipe_is(r->figures.p[i].name, name)) continue;
        if (!duty_bodies(a, rel, &made, &only, false, &made_)) return false;
        figure_of(a, &made, &AT(made_, 0), out);
        *key = hex(m, made_.p[0].all.key);
        return true;
    }
    if (!made.ones.n) return WRONG(a, "%s is not an asset of %s (or has no done())", name, rel);
    *key = duty_key(a, made.ones.p[0].built);
    return body_of(a, &made, &made.ones.p[0], out);
}
static bool said_no(Bodies *k, Doc **bad) { *bad = duty_doc(k->a->m, k->a->wrong); k->a->wrong = NULL; return false; }
static bool thing(const void *of, Mem *m, const char *rel, const char *name, BriefBody *out, Doc **bad) {
    Bodies *k = (Bodies *)(uintptr_t)of;
    BodyOf *b = NEW(m, BodyOf, {0});
    const char *key;
    if (!one_of(k, rel, name, &key, b)) return said_no(k, bad);
    *out = (BriefBody){b, key};
    return true;
}
// ---- what a version of a recipe makes, for c/since
/// `root`: where it was made.
typedef struct { const char *root; const Made *made; const BuiltOne *one; const BodyOf *body; } Version;
static bool versions(void *of, Mem *m, const SinceAt *at, SinceThings *out, BodyNames *files, Doc **bad) {
    Bodies *k = of;
    Duty *a = k->a;
    const char *root = a->root;
    Made *made = NEW(m, Made, {0});
    DutyBodies bodies;
    PUSH(m, *files, at->rel);
    // A version is a worktree of its own: all it reads it reads there.
    a->root = duty_figures(a)->root = at->root;
    a->past = true;
    if (duty_figure_file(at->rel)) {
        BodyOf *b = NEW(m, BodyOf, {0});
        struct Figure *f;
        const char *key;
        const bool ok = file_of(a, at->rel, &f, &key, b);
        a->root = duty_figures(a)->root = root;
        a->past = false;
        if (!ok) return said_no(k, bad);
        // Its name may be its file's, which every version has.
        PUSH(m, *out, ((SinceThing){.name = b->name && *b->name ? b->name : at->rel, .key = key, .of = NEW(m, Version, {at->root, NULL, NULL, b})}));
        return true;
    }
    bool ok;
    if (at->has) { bytes_put(m, &made->text, at->text.p, at->text.n); ok = duty_run(a, at->rel, made); } else ok = duty_recipe(a, at->rel, made);
    ok = ok && duty_make(a, at->rel, NULL, made) && duty_bodies(a, at->rel, made, NULL, false, &bodies);
    for (size_t i = 0; ok && i < made->r.recipe->files.n; i++) PUSH(m, *files, jot_word_of(m, made->r.recipe->files.p[i].a));
    for (size_t i = 0; ok && i < made->ones.n; i++) {
        const BuiltOne *o = &made->ones.p[i];
        PUSH(m, *out, ((SinceThing){.name = o->name, .key = duty_key(a, o->built), .recipe = duty_asset(made->r.recipe, o->name), .of = NEW(m, Version, {at->root, made, o, NULL})}));
    }
    for (size_t i = 0; ok && i < bodies.n; i++) {
        BodyOf *b = NEW(m, BodyOf, {0});
        figure_of(a, made, &bodies.p[i], b);
        PUSH(m, *out, ((SinceThing){.name = bodies.p[i].name, .key = hex(m, bodies.p[i].all.key), .of = NEW(m, Version, {at->root, made, NULL, b})}));
    }
    a->root = duty_figures(a)->root = root;
    a->past = false;
    return ok || said_no(k, bad);
}
static bool version_body(void *of, Mem *m, const SinceThing *t, BodyOf *out, Doc **bad) {
    Bodies *k = of;
    const Version *v = t->of;
    const char *root = k->a->root;
    (void)m;
    if (v->body) { *out = *v->body; return true; }
    k->a->root = v->root;
    const bool ok = body_of(k->a, v->made, v->one, out);
    k->a->root = root;
    return ok || said_no(k, bad);
}
/// What was found of a figure as its checks have it, its clips' too.
static void known(Mem *m, const Tree *said, Faults *out) {
    const Tree *l = jot_get(said, "clips");
    Text t;
    verdict_known(m, duty_json(m, jot_get(said, "findings")), NULL, out);
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) verdict_known(m, duty_json(m, jot_get(l->p[i].is, "findings")), jot_word(jot_get(l->p[i].is, "clip"), &t) ? jot_word_of(m, t) : NULL, out);
}

/// The one body of a match, made once for whichever part answers.
typedef struct { Bodies k; bool is; const char *rel, *name; BriefBody made; } One;
static bool once(const void *of, Mem *m, const char *rel, const char *name, BriefBody *out, Doc **bad) {
    One *o = (One *)(uintptr_t)of;
    if (!o->is || strcmp(o->rel, rel) || strcmp(o->name ? o->name : "", name ? name : "")) { if (!thing(&o->k, m, rel, name, &o->made, bad)) return false; o->is = true; o->rel = rel; o->name = name; }
    *out = o->made;
    return true;
}
bool duty_body(Duty *a, const char *rel, const char *name, BodyOf *out) { Bodies k = {.a = a}; const char *key; return one_of(&k, rel, name, &key, out); }
/// The asset a look is of, to be made once more for its close-ups.
typedef struct { Duty *a; Made made; const RAssetRecipe *of; } Drafted;
enum { WHOLE = 220, FIND = 130, REST = 200, CLOSE = 500 };      // how many times finer than the asset is long: whole; to find what near names; what a close look sees none of; close up without frames
static bool closer(void *of, const SolidClose *close, const Mesh **out) {
    Drafted *d = of;
    Mesh *mesh = NEW(d->a->m, Mesh, {0});
    Words mats;
    MakeWrong w;
    *out = mesh;
    return built_draft(d->a->tool, d->a->m, &d->made.r, d->a->root, d->of, REST, close, mesh, &mats, &w) && mesh->corners.n;
}
/// What a look at the form alone wants of a recipe's asset, made in a second and not in minutes. False with nothing wrong: it is another kind of thing, and is made as ever.
static bool draft_of(Duty *a, const char *rel, BodyOf *out, Drafted *all) {
    Mem *m = a->m;
    #define made all->made
    const char *name = duty_said(a, a->req, "asset");
    if (duty_figure_file(rel) || !duty_recipe(a, rel, &made)) return false;
    const RRecipe *r = made.r.recipe;
    const RAssetRecipe *is = NULL;
    size_t n = 0;
    for (size_t i = 0; i < r->assets.n; i++) if (r->assets.p[i].done && (!name || recipe_is(r->assets.p[i].name, name))) { is = &r->assets.p[i]; n++; }
    if (n != 1 || !is->parts.n || (!name && r->figures.n)) return false;
    // One that is painted is looked at as it will be, triangles and all; over a photograph it is the outline that is asked for, again and again.
    const bool traced = sight_on_photo(duty_json(m, a->req));
    if (is->texture && !traced) return false;
    Mesh *mesh = NEW(m, Mesh, {0});
    Words mats;
    MakeWrong w;
    const bool close = jot_get(a->req, "near")->kind != JSON_NULL;
    if (!built_draft(a->tool, m, &made.r, a->root, is, !close ? WHOLE : traced ? FIND : CLOSE, NULL, mesh, &mats, &w)) { a->wrong = duty_told(m, rel, &w); return false; }
    *out = review_asset(m, jot_word_of(m, is->name), mesh, mats.p, mats.n, is, made.r.text);
    for (size_t i = 0; i < mats.n; i++) { Material g = material_plain(); g.name = mats.p[i]; PUSH(m, out->looks, g); }
    all->of = is;
    duty_noted(a, rel, &made.r);
    #undef made
    return true;
}
bool duty_do_form(Duty *a, const char *rel, Tree **out) {
    const Json *req = duty_json(a->m, a->req);
    Drafted of = {.a = a};
    BodyOf form;
    *out = NULL;
    if (!sight_only_form(req) || !draft_of(a, rel, &form, &of)) return a->wrong != NULL;
    Star *s = star_open(a->m, NULL);
    Tree *v = duty_answer(a, sight_on_photo(req) ? sight_traced(a->m, s, a->root, req, &form, of.of, &(SightFiner){&of, closer}, NULL, a->tool->threads) : sight_call(a->m, s, a->root, req, &form, NULL, a->tool->threads));
    // How many triangles a draft has says nothing of the asset.
    if (v && jot_there(v, "tris")) jot_out(v, "tris");
    *out = v;
    return true;
}
/// Those that lie beside a file: a game shows them near by, so the lit pictures do.
typedef struct { SightHairs is; HairsShot shot; DrawKit kit; SceneTables tables; } Combed;
static bool drawn(void *of, Mem *m, const SeeCam *cam, const size_t size[2], SeeLight light, SeePhoto *out, const char **why) { return hairs_photo(m, of, cam, size, light, out, why); }
static bool real_hairs(Duty *a, const char *rel, const BodyOf *b, Combed *c, const SightHairs **out) {
    Mem *m = a->m;
    HairsFile f;
    const char *why = NULL;
    const Tree *which = jot_get(a->req, "hair");
    const bool strips = jot_is(which, "strips"), is = hairs_beside(m, a->root, rel, &f, &why);
    *out = NULL;
    if (!jot_none(which) && !strips && !jot_is(which, "real")) { (void)WRONG(a, "%s", HAIRS_WHICH); return false; }
    if (!is && !why) return true;
    DrawModel *bare = NEW(m, DrawModel, {.name = b->name, .mesh = *b->mesh});
    for (size_t i = 0; i < b->mats.n; i++) PUSH(m, bare->mats, b->mats.p[i]);
    // At a moment of a clip each goes with the skin under it. What is wrong with the asking sight_call says.
    const ReviewWhen when = review_when(m, b, duty_json(m, a->req));
    ReviewStand stand;
    const char *no;
    const bool moved = when.clip && review_stand(m, star_open(m, NULL), b, when, a->tool->threads, &stand, &no);
    const DrawModel *with = is ? hairs_on(m, a->root, bare, &f, (HairsHow){.now = moved ? stand.mesh : NULL, .threads = a->tool->threads}, &why) : NULL;
    scene_tables(&c->tables);
    c->kit = (DrawKit){.star = star_open(m, NULL), .tables = &c->tables, .threads = a->tool->threads, .stop = duty_ask(a)->tool.stop, .shelf = &a->tool->tiles};
    c->shot = (HairsShot){.kit = &c->kit, .model = with, .mats = b->looks};
    c->is = (SightHairs){.of = &c->shot, .draw = with && !strips ? drawn : NULL, .said = hairs_said(m, with, why, strips, true), .both = with != NULL, .ends = hairs_ends(m, with)};
    *out = &c->is;
    return true;
}
Tree *duty_do_sight(Duty *a) {
    const bool moved = !jot_none(jot_get(a->req, "clip")) || !jot_none(jot_get(a->req, "time"));
    if (moved && sight_for_faults(duty_json(a->m, a->req))) return WRONG(a, "overlay=\"faults\" shows each fault at its own moment by itself: leave out clip and time");
    if (moved && sight_on_photo(duty_json(a->m, a->req))) return WRONG(a, "beside a photograph it is shown at rest: leave out clip and time");
    if (sight_for_faults(duty_json(a->m, a->req))) return duty_do_faults(a);
    One o = {.k = {.a = a}};
    BriefBody made;
    Doc *bad;
    const char *rel = duty_said(a, a->req, "path");
    if (!rel) rel = duty_said(a, a->req, "recipe");
    if (!rel) return WRONG(a, "view needs path: a .glb, an .fbx or a recipe");
    const Json *req = duty_json(a->m, a->req);
    const bool traced = sight_on_photo(req);
    const RAssetRecipe *of = NULL;
    Tree *form;
    if (duty_do_form(a, rel, &form)) return form;
    if (!once(&o, a->m, rel, duty_said(a, a->req, "asset"), &made, &bad)) return duty_answer(a, bad);
    Combed combed = {0};
    const SightHairs *hairs;
    if (!real_hairs(a, rel, made.body, &combed, &hairs)) return NULL;
    if (traced) {
        if (o.k.rel && made.body && made.body->name) of = duty_asset(o.k.made.r.recipe, made.body->name);
        return duty_answer(a, sight_traced(a->m, star_open(a->m, NULL), a->root, req, made.body, of, NULL, hairs, a->tool->threads));
    }
    Tree *v = duty_answer(a, sight_call(a->m, star_open(a->m, NULL), a->root, duty_json(a->m, a->req), made.body, hairs, a->tool->threads));
    if (v && !moved) duty_great(a, rel, v);
    return v;
}
Tree *duty_do_match(Duty *a) {
    One o = {.k = {.a = a}};
    const MatchMaker by = {&o, once};
    Star *s = star_open(a->m, NULL);
    const Json *req = duty_json(a->m, a->req);
    Doc *d = photo_call(a->m, s, a->root, req, &by, a->tool->threads);
    return duty_answer(a, d ? d : match_call(a->m, s, a->root, req, &by, a->tool->threads));
}
Tree *duty_do_brief(Duty *a) { Bodies k = {.a = a}; return duty_answer(a, brief_call(a->m, star_open(a->m, NULL), a->root, duty_json(a->m, a->req), &(BriefMaker){&k, thing}, a->tool->threads)); }
Tree *duty_do_snap(Duty *a) { Bodies k = {.a = a}; return duty_answer(a, since_call(a->m, star_open(a->m, NULL), a->root, duty_json(a->m, a->req), &(SinceMaker){&k, versions, version_body}, a->tool->threads)); }
Tree *duty_do_eye(Duty *a) {
    Bodies k = {.a = a};
    BriefBody made;
    Doc *bad;
    const char *rel = duty_said(a, a->req, "path"), *name = duty_said(a, a->req, "asset");
    if (!rel) rel = duty_said(a, a->req, "recipe");
    if (!rel) return WRONG(a, "eye needs path: a recipe, or a .glb");
    if (!name) name = duty_said(a, a->req, "figure");
    if (!thing(&k, a->m, rel, name, &made, &bad)) return duty_answer(a, bad);
    return duty_answer(a, glance_call(a->m, star_open(a->m, NULL), a->root, rel, made.body, jot_yes(jot_get(a->req, "numbers")), jot_yes(jot_get(a->req, "inline")), a->tool->threads));
}
Tree *duty_since(Duty *a, const char *rel, const char *with) { Bodies k = {.a = a}; return duty_answer(a, since_look(a->m, star_open(a->m, NULL), a->root, rel, with, &(SinceMaker){&k, versions, version_body}, a->tool->threads)); }

Tree *duty_do_review(Duty *a) {
    Mem *m = a->m;
    Star *star = star_open(m, NULL);
    const Json *req = duty_json(m, a->req);
    const char *rel = duty_said(a, a->req, "path"), *platform = duty_said(a, a->req, "platform"), *one, *why;
    const FaultOn *on = NULL;
    unsigned threads = a->tool->threads;
    Leaves leaves;
    CheckConfig cfg;
    Made made;
    if (!rel) rel = duty_said(a, a->req, "recipe");
    if (!rel) return WRONG(a, "review needs path: a recipe, or a .glb");
    if (platform && !(on = fault_on(m, star, platform, &why))) return WRONG(a, "%s", why);
    Words only = duty_names(a, "assets");
    if ((one = duty_said(a, a->req, "asset")) || (one = duty_said(a, a->req, "figure"))) PUSH(m, only, one);
    if (!leave_read(m, star, req, &leaves, &why)) return WRONG(a, "%s", why);
    if (duty_figure_file(rel)) {
        struct Figure *f;
        BodyOf b;
        Doc *cost;
        if (!file_of(a, rel, &f, &one, &b)) return NULL;
        Faults found = fault_look(m, &b, NULL, 0, on, threads, &cost);
        Tree *probed;
        if (!duty_probe_found(a, rel, &probed)) return NULL;
        known(m, service_figure_said(duty_figures(a), f, false), &found);
        verdict_known(m, duty_json(m, probed), NULL, &found);
        return duty_answer(a, verdict_of(m, a->root, rel, true, &(VerdictOf){&b, found, cost}, 1, &leaves, NULL, jot_yes(jot_get(a->req, "inline")), threads));
    }
    if (!duty_config(a, &cfg) || !duty_made(a, rel, &only, &made)) return NULL;
    LIST(VerdictOf, Seens);
    Seens all = {0};
    BriefBodies bodies = {0};
    for (size_t i = 0; i < made.ones.n; i++) {
        const BuiltOne *o = &made.ones.p[i];
        BodyOf *b = NEW(m, BodyOf, {0});
        Meshes far = {0};
        Doc *cost;
        if (!duty_goes_on(a)) return WRONG(a, "it was stopped");
        if (!body_of(a, &made, o, b)) return NULL;
        for (size_t n = 0; n < o->built->far.n; n++) {
            Imported f;
            if (!import_glb(m, o->built->far.p[n].glb.p, o->built->far.p[n].glb.n, (Named){o->name, strlen(o->name)}, &f)) PUSH(m, far, f.mesh);
        }
        Faults found = fault_look(m, b, far.p, far.n, on, threads, &cost);
        CheckSaid c = check_asset(m, o->built, duty_asset(made.r.recipe, o->name), check_rules(&cfg, o->name), threads);
        verdict_known(m, duty_json(m, check_findings(m, &c.findings)), NULL, &found);
        PUSH(m, all, ((VerdictOf){b, found, cost}));
        PUSH(m, bodies, ((BriefBody){b, duty_key(a, o->built)}));
    }
    DutyBodies figures;
    if (!duty_bodies(a, rel, &made, &only, false, &figures)) return NULL;
    for (size_t i = 0; i < figures.n; i++) {
        const DutyBody *o = &figures.p[i];
        BodyOf *b = NEW(m, BodyOf, {0});
        Meshes far = {0};
        Doc *cost;
        if (!duty_goes_on(a)) return WRONG(a, "it was stopped");
        figure_of(a, &made, o, b);
        for (size_t n = 0; n < o->all.many; n++) PUSH(m, far, *service_far(&o->all, n));
        Faults found = fault_look(m, b, far.p, far.n, on, threads, &cost);
        known(m, duty_measured(a, o), &found);
        PUSH(m, all, ((VerdictOf){b, found, cost}));
        PUSH(m, bodies, ((BriefBody){b, hex(m, o->all.key)}));
    }
    // The brief's own demands, of what is reviewed whole.
    BriefStand st = {0};
    VerdictBrief brief;
    Doc *bad = NULL;
    if (all.n && !brief_of(m, star, a->root, rel, &bodies, threads, &st, &bad)) return duty_answer(a, bad);
    if (st.any) brief = (VerdictBrief){st.open.n, brief_said(m, &st)};
    return duty_answer(a, verdict_of(m, a->root, rel, false, all.p, all.n, &leaves, st.any ? &brief : NULL, jot_yes(jot_get(a->req, "inline")), threads));
}

Tree *duty_measure(Duty *a, const char *rel, const Tree *q) {
    static const char *const OWN[] = {"sizes", "parts", "sym"};
    Mem *m = a->m;
    Bodies k = {.a = a};
    BodyOf b;
    const char *is, *own = NULL, *named = duty_said(a, q, "asset"), *why = NULL;
    // `{"parts": "SK_X"}` and `{"sizes": "SK_X"}` name the thing where the others say `asset`.
    for (int i = 0; i < 3 && !own; i++) own = duty_said(a, q, OWN[i]);
    if (own && (!strcmp(own, "all") || !strcmp(own, "true"))) own = NULL;
    if (!named) named = duty_said(a, q, "figure");
    if (!named && own) {
        if (one_of(&k, rel, own, &is, &b)) {
            Tree *whole = jot_copy(m, q);
            for (int i = 0; i < 3; i++) if (jot_there(whole, OWN[i])) jot_set(m, whole, OWN[i], jot_bool(m, true));
            q = whole;
        } else {
            Tree *first = a->wrong;
            if (!one_of(&k, rel, NULL, &is, &b)) { a->wrong = first; return NULL; }
        }
    } else if (!one_of(&k, rel, named, &is, &b)) return NULL;
    a->wrong = NULL;
    Doc *d = measure_ask(m, star_open(m, NULL), &b, duty_json(m, q), a->tool->threads, &why);
    return d ? duty_answer(a, d) : WRONG(a, "%s", why ? why : "nothing asked");
}

bool duty_brief(Duty *a, const char *rel, const Made *by, const Words *only, Flaws *out) {
    Mem *m = a->m;
    Bytes b;
    JsonWrong w;
    bool is;
    const char *why = service_read_if(m, jot_fmt(m, "%s/art.brief.json", a->root), false, &b, &is);
    if (!is) return true;
    if (why) return WRONG(a, "art.brief.json: %s", why);
    const Tree *all = jot_read(m, (Text){(const char *)b.p, b.n}, &w);
    if (!all || all->kind != JSON_OBJECT) return WRONG(a, "art.brief.json is not JSON as art_brief writes it: mend it by hand or take it from git");
    const Tree *of = jot_get(all, rel);
    if (of->kind != JSON_OBJECT) return true;
    Bodies k = {a, rel, *by};
    BriefBodies made = {0};
    BriefStand st;
    Doc *bad = NULL;
    for (size_t i = 0; i < of->n; i++) {
        const char *n = jot_word_of(m, of->p[i].key);
        BriefBody x;
        if (only->n && !duty_among(only, n)) continue;
        if (thing(&k, m, rel, n, &x, &bad)) PUSH(m, made, x);
    }
    if (!brief_of(m, star_open(m, NULL), a->root, rel, &made, a->tool->threads, &st, &bad)) { a->wrong = duty_tree(m, bad); return false; }
    for (size_t i = 0; i < st.open.n; i++) {
        const BriefOpen *o = &st.open.p[i];
        if (only->n && !duty_among(only, o->of)) continue;
        Tree *f = jot_object(m);
        jot_set(m, f, "check", jot_words(m, jot_t("brief")));
        jot_set(m, f, "severity", jot_words(m, jot_t("error")));
        jot_set(m, f, "message", jot_say(m, "the brief asks for %s", o->must));
        jot_set(m, f, "fix", jot_words(m, jot_t(o->fix)));
        PUSH(m, *out, ((Flaw){.name = o->of, .found = f}));
    }
    return true;
}
