// `match`, `review`, `brief`, `snap`, what `query` measures of parts, and the brief's hold on an export: src/review (mod.rs, verdict.rs, brief.rs,
// snap.rs, matching.rs). They are answered by c/review; here is where the bodies it looks at come from.
//
// Not in C yet: a body with bones, and a model's file, which the Rust reads as one. Whoever brings figures adds them where `later` stands.
#include "service/join.h"
#include "model/model.h"
#include "review/match.h"
#include "review/measure.h"
#include "review/snap.h"
#include "review/verdict.h"

/// `later`: what one of the bodies asked for could not be in C yet; the parts below pass over a body that is not to be had, which this is not.
typedef struct { Duty *a; Tree *later; } Bodies;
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
/// Whether a figure is among what is asked for: c/review has no body with bones yet.
static bool bones(Duty *a, const Made *of, const Words *only) {
    const RRecipe *r = of->r.recipe;
    for (size_t i = 0; i < r->figures.n; i++) if (!only || !only->n || duty_among(only, jot_word_of(a->m, r->figures.p[i].name))) { duty_do_not_yet(a, "a figure as a body (match, review, brief, snap, parts)"); return true; }
    return false;
}
/// Whether that is so because something is not in C yet: then it is that answer, whatever is made of it.
static bool not_yet(Bodies *k) {
    Text t;
    if (jot_word(jot_get(jot_get(k->a->wrong, "error"), "message"), &t) && jot_starts(t, "not in C yet")) k->later = k->a->wrong;
    return false;
}
/// One thing to look at: an asset of a recipe by its name, the only one when none is said.
static bool one_of(Bodies *k, const char *rel, const char *name, const Built **is, BodyOf *out) {
    Duty *a = k->a;
    Mem *m = a->m;
    Made made;
    Words all = {0}, only = {0};
    if (duty_figure_file(rel)) {
        // One that is not there, or none, is said to be so.
        Bytes b;
        const char *p = service_inside(m, a->root, jot_t(rel), &a->wrong), *why;
        if (!p) return false;
        if ((why = service_read(m, p, false, &b))) return WRONG(a, "%s: %s", rel, why);
        duty_do_not_yet(a, "a model's file as a body (match, review, brief)");
        return not_yet(k);
    }
    if (!duty_recipe(a, rel, &made)) return false;
    const RRecipe *r = made.r.recipe;
    for (size_t i = 0; i < r->assets.n; i++) if (r->assets.p[i].done) PUSH(m, all, jot_word_of(m, r->assets.p[i].name));
    for (size_t i = 0; i < r->figures.n; i++) PUSH(m, all, jot_word_of(m, r->figures.p[i].name));
    if (!name) {
        if (all.n == 1) name = all.p[0];
        else if (r->figures.n == 1) name = jot_word_of(m, r->figures.p[0].name);
        else if (!all.n) return WRONG(a, "%s makes nothing: no asset has done()", rel);
        else {
            const char *l = "";
            for (size_t i = 0; i < all.n; i++) l = jot_fmt(m, "%s%s%s", l, i ? ", " : "", all.p[i]);
            return WRONG(a, "say which with `asset`: %s", l);
        }
    }
    PUSH(m, only, name);
    if (!duty_make(a, rel, &only, &made)) return not_yet(k);
    if (bones(a, &made, &only)) return not_yet(k);
    if (!made.ones.n) return WRONG(a, "%s is not an asset of %s (or has no done())", name, rel);
    *is = made.ones.p[0].built;
    return body_of(a, &made, &made.ones.p[0], out);
}
static bool said_no(Bodies *k, Doc **bad) { *bad = duty_doc(k->a->m, k->a->wrong); k->a->wrong = NULL; return false; }
static bool thing(const void *of, Mem *m, const char *rel, const char *name, BriefBody *out, Doc **bad) {
    Bodies *k = (Bodies *)(uintptr_t)of;
    BodyOf *b = NEW(m, BodyOf, {0});
    const Built *is;
    if (!one_of(k, rel, name, &is, b)) return said_no(k, bad);
    *out = (BriefBody){b, duty_key(k->a, is)};
    return true;
}
static bool prints(const void *of, Mem *m, const char *rel, Text recipe, SnapPrints *out, Doc **bad) {
    Bodies *k = (Bodies *)(uintptr_t)of;
    Made made = {0};
    bytes_put(m, &made.text, recipe.p, recipe.n);
    if (!duty_run(k->a, rel, &made) || !duty_make(k->a, rel, NULL, &made)) return said_no(k, bad);
    if (bones(k->a, &made, NULL)) { not_yet(k); return said_no(k, bad); }
    for (size_t i = 0; i < made.ones.n; i++) {
        BodyOf b;
        if (!body_of(k->a, &made, &made.ones.p[i], &b)) return said_no(k, bad);
        PUSH(m, *out, snap_print(m, &b, duty_key(k->a, made.ones.p[i].built), k->a->tool->threads));
    }
    return true;
}
static Tree *answer(Bodies *k, const Doc *d) {
    if (!k->later) return duty_answer(k->a, d);
    k->a->wrong = k->later;
    return NULL;
}

Tree *duty_do_match(Duty *a) { Bodies k = {a, NULL}; return answer(&k, match_call(a->m, star_open(a->m, NULL), a->root, duty_json(a->m, a->req), &(MatchMaker){&k, thing}, a->tool->threads)); }
Tree *duty_do_brief(Duty *a) { Bodies k = {a, NULL}; return answer(&k, brief_call(a->m, star_open(a->m, NULL), a->root, duty_json(a->m, a->req), &(BriefMaker){&k, thing}, a->tool->threads)); }
Tree *duty_do_snap(Duty *a) { Bodies k = {a, NULL}; return answer(&k, snap_call(a->m, star_open(a->m, NULL), a->root, duty_json(a->m, a->req), &(SnapMaker){&k, prints})); }
Tree *duty_since(Duty *a, const char *rel, const char *with) {
    static const BodyNames NONE_;
    Bodies k = {a, NULL};
    return answer(&k, snap_since(a->m, star_open(a->m, NULL), a->root, rel, with, &NONE_, &(SnapMaker){&k, prints}));
}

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
    if (duty_figure_file(rel)) { Bodies k = {a, NULL}; const Built *is; BodyOf b; one_of(&k, rel, NULL, &is, &b); return NULL; }
    if (!duty_config(a, &cfg) || !duty_made(a, rel, &only, &made) || bones(a, &made, &only)) return NULL;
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
        verdict_known(m, duty_json(m, check_findings(m, &c.findings)), &found);
        PUSH(m, all, ((VerdictOf){b, found, cost}));
        PUSH(m, bodies, ((BriefBody){b, duty_key(a, o->built)}));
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
    Bodies k = {a, NULL};
    BodyOf b;
    const Built *is;
    const char *own = NULL, *named = duty_said(a, q, "asset"), *why = NULL;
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
            if (k.later) return NULL;
            if (!one_of(&k, rel, NULL, &is, &b)) { a->wrong = k.later ? k.later : first; return NULL; }
        }
    } else if (!one_of(&k, rel, named, &is, &b)) return NULL;
    a->wrong = NULL;
    Doc *d = measure_ask(m, star_open(m, NULL), &b, duty_json(m, q), a->tool->threads, &why);
    return d ? duty_answer(a, d) : WRONG(a, "%s", why ? why : "nothing asked");
}

bool duty_brief(Duty *a, const char *rel, const Words *only, Flaws *out) {
    Mem *m = a->m;
    Bytes b;
    JsonWrong w;
    if (service_read(m, jot_fmt(m, "%s/art.brief.json", a->root), false, &b)) return true;
    const Tree *all = jot_read(m, (Text){(const char *)b.p, b.n}, &w);
    if (!all || all->kind != JSON_OBJECT) return WRONG(a, "art.brief.json is not JSON as art_brief writes it: mend it by hand or take it from git");
    const Tree *of = jot_get(all, rel);
    if (of->kind != JSON_OBJECT) return true;
    Bodies k = {a, NULL};
    BriefBodies made = {0};
    BriefStand st;
    Doc *bad = NULL;
    for (size_t i = 0; i < of->n; i++) {
        const char *n = jot_word_of(m, of->p[i].key);
        BriefBody x;
        if (only->n && !duty_among(only, n)) continue;
        if (thing(&k, m, rel, n, &x, &bad)) PUSH(m, made, x);
        else if (k.later) { a->wrong = k.later; return false; }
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
