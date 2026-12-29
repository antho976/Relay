// `solid.form()`: an animal, a person, a head, a hand, a skull to go on from in clay (c/rough makes them), and `.place()`, where a named place
// of one is.
#include "call/figure.h"
#include "rough/rough.h"

#define SLIDERS "bulk", "muscle", "age", "legs", "neck", "head", "muzzle", "ears", "tail", "claws", "fur", "horns", "wings", "broad", "stop", "hang", "lips", "masc", "weight", "arms", "shoulders", "hips", "hands", "feet", "hunch", "beak", "crest", "fins"
static const char *const SETS[] = {SLIDERS};
static Text joined(Star *s, RoughNames w) { return call_listed(s, w.p, w.n); }
/// A float as it was written.
static double plain(float x) { return round((double)x * 1e4) / 1e4; }
/// One of these words, else told, with the nearest.
static bool one_of(Star *s, const char *what, Text said, RoughNames all, const char *kind) {
    for (size_t i = 0; i < all.n; i++) if (recipe_is(said, AT(all, i))) return true;
    const char *near = star_nearest(s, said, all.p, all.n);
    if (!all.n) star_fail(s, "solid.form() a %s has no %s=", kind, what);
    else if (near) star_fail(s, "solid.form() `%s` of a %s is %t, not %q; did you mean %q?", what, kind, joined(s, all), said, recipe_words(near));
    else star_fail(s, "solid.form() `%s` of a %s is %t, not %q", what, kind, joined(s, all), said);
    return false;
}
static RoughAsk asked(Star *s, const RForm *f) {
    RoughAsk o = {.kind = call_ended(s, f->kind), .part = call_ended(s, f->part), .pose = call_ended(s, f->pose), .like = call_ended(s, f->like), .height = (float)f->height, .jaw = (float)f->jaw, .seed = f->seed};
    for (size_t i = 0; i < f->sets.n; i++) ADD(o.sets, ((RoughSet){call_ended(s, AT(f->sets, i).a), (float)AT(f->sets, i).b}));
    for (size_t i = 0; i < f->turns.n; i++) { D3 t = AT(f->turns, i).b; ADD(o.turns, ((RoughTurn){call_ended(s, AT(f->turns, i).a), v3((float)t.c[0], (float)t.c[1], (float)t.c[2])})); }
    return o;
}
static void turns(Bound *b, const char *kind, RForm *f) {
    Star *s = b->s; Val v = got(b, "turn"); const Val *p; size_t n = 0;
    if (!given(v)) return;
    if (v.kind != V_DICT || !star_items(s, v, &p, &n)) { if (!BAD) star_fail(s, "solid.form() `turn` is a dict of bones, each with its degrees about x, y, z: {\"head\": (0, 0, 30)}"); return; }
    const RoughNames all = rough_bones(store(s)->m, kind);
    for (size_t i = 0; i < n && !BAD; i++) {
        if (!is_text(p[i])) { star_fail(s, "solid.form() `turn` is of bones by name, not `%v`", p[i]); return; }
        if (!one_of(s, "turn", said(p[i]), all, kind)) return;
        ADD(f->turns, ((RFormTurn){said(p[i]), vec3(s, star_get(s, v, p[i]), "solid.form() `turn`")}));
    }
}
Val call_form(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "solid.form", 1, "kind", "pose", "part", "height", "jaw", "turn", "like", "seed", SLIDERS, "at", "rot", "m");
    Mem *m = store(s)->m; RForm f = {.kind = text(&b, "kind", ""), .pose = text(&b, "pose", "stand"), .part = text(&b, "part", ""), .like = text(&b, "like", "")};
    if (BAD) return WRONG_;
    const char *kind = call_ended(s, f.kind);
    if (memchr(kind, 0, f.kind.n) || !rough_is(kind)) {
        const char *near = star_nearest(s, f.kind, rough_KINDS, rough_MANY);
        if (near) STOP("solid.form() has no %q; did you mean %q?", f.kind, recipe_words(near));
        STOP("solid.form() has no %q; there are %t", f.kind, call_listed(s, rough_KINDS, rough_MANY));
    }
    if (!one_of(s, "pose", f.pose, rough_poses(m, kind), kind) || (f.part.n && !one_of(s, "part", f.part, rough_parts(m, kind), kind))) return WRONG_;
    f.height = has(&b, "height") ? call_above(&b, "height", 1.) : 0.;
    f.jaw = call_share(&b, "jaw", 0.);
    f.seed = count(&b, "seed", 0, 0);
    if (f.height > 100.) star_fail(s, "solid.form() `height` is in metres: %g is past the 100 there may be", f.height);
    const RoughSliders all = rough_sliders(m, kind);
    for (size_t i = 0; i < COUNT(SETS) && !BAD; i++) {
        size_t k = 0;
        if (!has(&b, SETS[i])) continue;
        while (k < all.n && strcmp(AT(all, k).name, SETS[i]) != 0) k++;
        if (k == all.n) {
            const char *t = "";
            for (size_t j = 0; j < all.n; j++) t = call_say(s, "%s%s%s", t, j ? ", " : "", AT(all, j).name);
            STOP("solid.form() a %s has no %s=; it has %s", kind, SETS[i], t);
        }
        const RoughSlider *l = &AT(all, k); double v = real(&b, SETS[i], 0.);
        if (!BAD && !((float)v >= l->least && (float)v <= l->most)) star_fail(s, "solid.form() `%s` of a %s is from %g to %g, not %g; left out it is %g", l->name, kind, plain(l->least), plain(l->most), v, plain(l->usual));
        ADD(f.sets, ((RFormSet){recipe_words(l->name), v}));
    }
    if (f.like.n) {
        const char *why = NULL;
        if (strcmp(kind, "human") != 0) STOP("solid.form() `like` is a person in words; a %s takes numbers", kind);
        f.like = star_lower(s, f.like);
        if (!rough_like(m, call_ended(s, f.like), (RoughNear){call_near(s).of, call_near(s).near}, &why)) {
            // Told of a figure, where these words are its `face`.
            static const char FACE[] = "human() `face`";
            const bool face = !strncmp(why, FACE, sizeof FACE - 1);
            STOP("%s%s", face ? "solid.form() `like`" : "", face ? why + sizeof FACE - 1 : why);
        }
    }
    turns(&b, kind, &f);
    if (BAD) return WRONG_;
    // A stance that these measures do not reach is told here, not when it is made.
    RoughAsk ask = asked(s, &f); RoughSpots spots = {0}; const char *why = NULL;
    if (!rough_spots(m, &ask, &spots, &why)) STOP("solid.form(): %s", why);
    // What paint finds by name.
    static const char *const MARKS[] = {"eye", "claw", "horn", "teeth"};
    for (size_t k = 0; k < COUNT(MARKS); k++) {
        RTexts *known = &store(s)->marks; bool there = false;
        for (size_t i = 0; i < known->n; i++) there = there || recipe_is(known->p[i], MARKS[k]);
        if (!there) ADD(*known, recipe_words(MARKS[k]));
    }
    return call_set(s, solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_FORM, .form = f})}), &b);
}

/// The form a solid is, or the first that went into its clay, and how it lies.
static const RForm *form_in(const RShape *o, Xf *lies, int deep) {
    while (o->is == SHAPE_SOLID && o->solid->is == SOLID_MOVED) { *lies = xf_after(lies, &o->solid->moved.xf); o = &o->solid->moved.of; }
    if (o->is != SHAPE_SOLID || o->solid->is != SOLID_MODEL) return NULL;
    const ROp *p = o->solid->model;
    if (p->is == OP_FORM) return &p->form;
    if (p->is != OP_CLAY || deep > 4) return NULL;
    for (size_t i = 0; i < p->clay.steps.n; i++) for (size_t k = 0; k < p->clay.steps.p[i].of.n; k++) {
        Xf at = *lies;
        const RForm *f = form_in(&p->clay.steps.p[i].of.p[k], &at, deep + 1);
        if (f) { *lies = at; return f; }
    }
    return NULL;
}
Val call_on_place(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "place", 1, "name", "by");
    const Text name = text(&b, "name", ""); const D3 by = three(&b, "by", (D3){0}); Xf lies = xf_none();
    const RForm *f = form_in(self.host->of, &lies, 0);
    if (BAD) return WRONG_;
    if (!f) STOP("place() is where a named place of a solid.form() is; there is none in this solid");
    RoughAsk ask = asked(s, f); RoughSpots all = {0}; const char *why = NULL; RoughNames names = {0};
    if (!rough_spots(store(s)->m, &ask, &all, &why)) STOP("place(): %s", why);
    for (size_t i = 0; i < all.n; i++) {
        const RoughSpot *p = &AT(all, i);
        if (recipe_is(name, p->name)) { const V3 at = xf_point(&lies, p->at); return star_tuple(s, (const Val[]){star_num((double)at.c[0] + by.c[0]), star_num((double)at.c[1] + by.c[1]), star_num((double)at.c[2] + by.c[2])}, 3); }
        ADD(names, p->name);
    }
    const char *near = star_nearest(s, name, names.p, names.n);
    if (near) STOP("place() a %s has no %q; did you mean %q? It has %t", ask.kind, name, recipe_words(near), joined(s, names));
    STOP("place() a %s has no %q; it has %t", ask.kind, name, joined(s, names));
}
