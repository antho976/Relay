// src/star_beast.rs in C: an animal or a monster asked for in a call.
#include "call/flesh.h"
#include "bird/bird.h"
#include "call/figure.h"
#include "beast/beast.h"

const char *const call_BEAST[18] = {"kind", "height", "bulk", "muscle", "age", "legs", "neck", "head", "muzzle", "ears", "tail", "claws", "fur", "hair", "horns", "wings", "tris", "seed"};

static double *slider(RBeastRecipe *r, const char *n) {
    double *all[] = {&r->bulk, &r->muscle, &r->age, &r->legs, &r->neck, &r->head, &r->muzzle, &r->ears, &r->tail, &r->claws, &r->horns, &r->wings};
    static const char *const NAMES[] = {"bulk", "muscle", "age", "legs", "neck", "head", "muzzle", "ears", "tail", "claws", "horns", "wings"};
    for (size_t i = 0; i < COUNT(NAMES); i++) if (!strcmp(n, NAMES[i])) return all[i];
    return &r->fur;
}
void call_beast(Bound *b, RBeastRecipe *out) {
    Star *s = b->s;
    Text kind = text(b, "kind", "");
    if (BAD) return;
    RBeastRecipe r = {0};
    char *word = star_room(s, kind.n + 1);
    copy(word, kind.p, kind.n);
    if (memchr(word, 0, kind.n) || !beast_of(word, &r)) {
        const char *all[BEAST_ALL];
        for (size_t i = 0; i < BEAST_ALL; i++) all[i] = beast_EVERY[i]->name;
        const char *near = star_nearest(s, kind, all, BEAST_ALL);
        RBirdRecipe bird;
        if (bird_of(word, &bird)) star_fail(s, "a %q is a bird and not a beast(): f.bird(%q)", kind, kind);
        else if (near) star_fail(s, "beast() has no kind %q; did you mean %q?", kind, recipe_words(near));
        else star_fail(s, "beast() has no kind %q; there are %t", kind, call_listed(s, all, BEAST_ALL));
        return;
    }
    r.kind = kind;
    for (size_t i = 0; i < BEAST_BODY && !BAD; i++) {
        const BodySlider *of = &beast_BODY[i];
        if (!has(b, of->name)) continue;
        double v = real(b, of->name, 0.);
        if (BAD) return;
        if (!among(v, of->least, of->most)) star_fail(s, "beast() `%s` is from %g to %g, not %g (%s)", of->name, of->least, of->most, v, !strcmp(of->name, "age") ? "0 is a young one, .4 the usual, 1 an old one" : of->most <= 1. ? "0.5 is the usual" : "1 is the kind's usual");
        *slider(&r, of->name) = v;
    }
    call_guise_beast(b, &r);
    r.height = real(b, "height", r.height);
    if (!BAD && !among(r.height, 0.02, 30.)) star_fail(s, "beast() `height` is at the withers, in metres, from .02 to 30: %g is not", r.height);
    double tris = real(b, "tris", (double)r.tris);
    if (BAD) return;
    r.tris = (uint32_t)within(tris, 0., 300000.);
    if (r.tris < 6000) star_fail(s, "beast() `tris` is 6000 at least: a mouth, two eyes and four feet need them. For fewer, done(lods=[.3]) thins the whole");
    r.seed = count(b, "seed", 1, 0);
    Text hair = text(b, "hair", call_guise_locks(s) ? "solid" : "strands");
    if (BAD) return;
    r.solid = recipe_is(hair, "solid");
    if (!r.solid && !recipe_is(hair, "strands")) star_fail(s, "beast() `hair` is \"strands\", grown as it is painted, or \"solid\", locks of mesh as a drawn game has, not %q", hair);
    if (!BAD) *out = r;
}

void call_beast_bones(Star *s, const RBeastRecipe *r, RSpan at, RBoneRecipes *out) {
    SkelBones all = {0};
    const char *why = NULL;
    if (!beast_bones(store(s)->m, r, &all, &why)) { star_fail(s, "%s", why); return; }
    for (size_t i = 0; i < all.n; i++) {
        SkelBone b = AT(all, i);
        RBoneRecipe one = {.name = recipe_words(b.name), .at = {.is = SPOT_AT, .at = d3((double)b.at.c[0], (double)b.at.c[1], (double)b.at.c[2])}, .span = at};
        if (b.on) one.parent = (RTextOpt){true, recipe_words(b.on)};
        ADD(*out, one);
    }
}

static bool word_of(Star *s, const char *what, Text w, const char *const *all, size_t n) {
    for (size_t i = 0; i < n; i++) if (recipe_is(w, all[i])) return true;
    const char *near = BAD ? NULL : star_nearest(s, w, all, n);
    if (near) star_fail(s, "body() has no %s %q; did you mean %q?", what, w, recipe_words(near));
    else star_fail(s, "body() has no %s %q; there are %t", what, w, call_listed(s, all, n));
    return false;
}
static RD3Opt dyed(Bound *b, const char *n) { return has(b, n) ? (RD3Opt){true, call_color(b->s, got(b, n), call_say(b->s, "body() `%s`", n))} : (RD3Opt){0}; }
void call_beast_looks(Bound *b, const RBeastRecipe *r, LooksPelt *out) {
    static const char *const PERSON[] = {"skin", "hair", "lips", "brows", "blush", "stubble", "freckles", "scalp", "under", "top"};
    Star *s = b->s;
    for (size_t i = 0; i < COUNT(PERSON); i++) if (has(b, PERSON[i])) { star_fail(s, "body() `%s` is a person's; a beast has coat, pattern, eyes, nose, mane, horn, marks, rough, seed", PERSON[i]); return; }
    LooksPelt k = {0};
    const char *const *coats = looks_coats(r->kind);
    size_t n = 0;
    while (coats[n]) n++;
    if (has(b, "coat")) {
        Val v = got(b, "coat");
        Text w = said(v);
        if (is_text(v) && !(w.n && w.p[0] == '#')) {
            bool known = false;
            for (size_t i = 0; i < n; i++) known = known || recipe_is(w, coats[i]);
            if (!known) { star_fail(s, "body() has no coat %q for a %t; there are %t, or a colour like \"#8a5a30\"", w, r->kind, call_listed(s, coats, n)); return; }
            k.coat = w;
        } else k.dye = (RD3Opt){true, call_color(s, v, "body() `coat`")};
    }
    if (has(b, "pattern")) {
        k.pattern = text(b, "pattern", "");
        if (BAD || !word_of(s, "pattern", k.pattern, looks_patterns, COUNT(looks_patterns))) return;
    }
    if (has(b, "marks")) {
        Val v = got(b, "marks");
        if (is_text(v)) ADD(k.marks, said(v));
        else {
            const Val *p;
            size_t many = 0;
            if (!star_a_list(s, v, call_what(b, "marks"), &p, &many)) return;
            for (size_t i = 0; i < many; i++) {
                if (!is_text(p[i])) { star_fail(s, "%s should be names", call_what(b, "marks")); return; }
                ADD(k.marks, said(p[i]));
            }
        }
    }
    for (size_t i = 0; i < k.marks.n && !BAD; i++) if (!word_of(s, "mark", AT(k.marks, i), looks_beast_marks, COUNT(looks_beast_marks))) return;
    if (has(b, "rough")) {
        k.rough = (RRealOpt){true, real(b, "rough", 0.5)};
        if (!BAD && !among(k.rough.v, 0., 1.)) star_fail(s, "body() `rough` is from 0 to 1, not %g", k.rough.v);
    }
    k.eyes = dyed(b, "eyes");
    k.nose = dyed(b, "nose");
    k.mane = dyed(b, "mane");
    k.horn = dyed(b, "horn");
    k.seed = count(b, "seed", 1, 0);
    if (!BAD) *out = k;
}
