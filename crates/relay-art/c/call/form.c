// `solid.form()`: an animal, a person, a head, a hand, a skull to go on from in clay (c/rough makes them), and `.place()`, where a named place
// of one is.
#include <stdlib.h>
#include "call/figure.h"
#include "call/start.h"
#include "rough/rough.h"

#define SLIDERS "bulk", "muscle", "age", "legs", "neck", "head", "muzzle", "ears", "tail", "claws", "horns", "wings", "broad", "stop", "hang", "lips", "masc", "weight", "arms", "shoulders", "hips", "hands", "feet", "beak", "fins", "open", "drill", "deep", "tall", "nose", "spread", "hind", "stout", "low"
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
    RoughAsk o = {.kind = call_ended(s, f->kind), .part = call_ended(s, f->part), .pose = call_ended(s, f->pose), .like = call_ended(s, f->like), .height = (float)f->height, .jaw = (float)f->jaw, .seed = f->seed, .reach = (float)f->reach, .free = f->free_};
    for (size_t i = 0; i < f->sets.n; i++) ADD(o.sets, ((RoughSet){call_ended(s, AT(f->sets, i).a), (float)AT(f->sets, i).b}));
    for (size_t i = 0; i < f->turns.n; i++) { D3 t = AT(f->turns, i).b; ADD(o.turns, ((RoughTurn){call_ended(s, AT(f->turns, i).a), v3((float)t.c[0], (float)t.c[1], (float)t.c[2])})); }
    for (size_t i = 0; i < f->from.n; i++) { const D3 a = AT(f->from, i), b = AT(f->to, i); ADD(o.pulls, ((RoughPull){v3((float)a.c[0], (float)a.c[1], (float)a.c[2]), v3((float)b.c[0], (float)b.c[1], (float)b.c[2])})); }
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

// ---- as photographs have it
/// One photograph and the places named in it: the ones that are `said`, or those match was given.
static void shown(Star *s, Val photo_, Val said_, const RoughNames *all, const char *kind, RoughEyes *eyes, RoughSeens *seen, RoughNames *none) {
    const Text t = said(photo_);
    if (!is_text(photo_) || t.n < 7 || memcmp(t.p, "photo:", 6)) { star_fail(s, "solid.form() `seen` is \"photo:<name>\", a list of them, or {\"photo:<name>\": {\"nose\": (x, y), ..}}, not `%v`", photo_); return; }
    const Json *j = call_photo(s, (Text){t.p + 6, t.n - 6});
    if (!j) return;
    RClay c = {0};
    call_photo_eye(s, j, &c);
    if (BAD) return;
    const D3 *w = c.ways.p;
    const size_t eye = eyes->n;
    ADD(*eyes, ((RoughEye){.name = call_ended(s, (Text){t.p + 6, t.n - 6}), .right = w[0], .up = w[1], .back = w[2], .from = w[3], .f = w[4].c[0], .c = {c.at.c[0], c.at.c[1]}, .away = c.at.c[2]}));
    if (given(said_)) {
        const Val *p; size_t n = 0;
        if (said_.kind != V_DICT) { star_fail(s, "solid.form() `seen` of %q is places of the form with their pixels there, {\"nose\": (x, y), ..}, not `%v`", t, said_); return; }
        if (!star_items(s, said_, &p, &n)) return;
        for (size_t i = 0; i < n && !BAD; i++) {
            size_t k = 0;
            if (!is_text(p[i])) { star_fail(s, "solid.form() `seen` is of places by name, not `%v`", p[i]); return; }
            while (k < all->n && !recipe_is(said(p[i]), AT(*all, k))) k++;
            if (k == all->n) {
                const char *near = star_nearest(s, said(p[i]), all->p, all->n);
                if (near) star_fail(s, "solid.form() `seen`: a %s has no place %q; did you mean %q? It has %t", kind, said(p[i]), recipe_words(near), joined(s, *all));
                else star_fail(s, "solid.form() `seen`: a %s has no place %q; it has %t", kind, said(p[i]), joined(s, *all));
                return;
            }
            const D2 at = vec2(s, star_get(s, said_, p[i]), "solid.form() `seen`");
            if (!BAD && !(fabs(at.c[0]) < 1e5 && fabs(at.c[1]) < 1e5)) star_fail(s, "solid.form() `seen`: %q is no pixel, (%g, %g)", said(p[i]), at.c[0], at.c[1]);
            ADD(*seen, ((RoughSeen){AT(*all, k), eye, {at.c[0], at.c[1]}}));
        }
        return;
    }
    const Json *points = json_get(j, "seen");
    if (points->kind != JSON_OBJECT) { star_fail(s, "art.photos.json does not say where in %q the points are: match it again, or name them here: seen={%q: {\"nose\": (x, y), ..}}", t, t); return; }
    for (size_t i = 0; i < points->n; i++) {
        const JsonPair *p = &points->pairs[i];
        const Text name = {p->key, p->len};
        double at[2];
        size_t k = 0;
        if (p->is.kind != JSON_LIST || p->is.n != 2 || !json_f64(json_at(&p->is, 0), &at[0]) || !json_f64(json_at(&p->is, 1), &at[1]) || !(fabs(at[0]) < 1e5) || !(fabs(at[1]) < 1e5)) { star_fail(s, "art.photos.json is spoilt where it has %q of %q: match it again", name, t); return; }
        while (k < all->n && !recipe_is(name, AT(*all, k))) k++;
        if (k == all->n) { const char *no = call_ended(s, name); bool there = false; for (size_t q = 0; q < none->n; q++) there = there || !strcmp(AT(*none, q), no); if (!there) ADD(*none, no); continue; }
        ADD(*seen, ((RoughSeen){AT(*all, k), eye, {at[0], at[1]}}));
    }
}
/// The form that fits, and a line that says how near it comes.
static bool fitted(Star *s, RForm *f, Val v, bool poses, Xf *lies) {
    Mem *m = store(s)->m;
    const char *kind = call_ended(s, f->kind), *why = "";
    RoughAsk ask = asked(s, f);
    RoughSpots spots = {0}; RoughNames all = {0}, none = {0}; RoughEyes eyes = {0}; RoughSeens seen = {0}; RoughFit is;
    if (!rough_spots(m, &ask, &spots, &why)) { star_fail(s, "solid.form(): %s", why); return false; }
    for (size_t i = 0; i < spots.n; i++) ADD(all, AT(spots, i).name);
    if (is_text(v)) shown(s, v, (Val){0}, &all, kind, &eyes, &seen, &none);
    else {
        const Val *p; size_t n = 0;
        if (v.kind != V_DICT && v.kind != V_LIST && v.kind != V_TUPLE) star_fail(s, "solid.form() `seen` is \"photo:<name>\", a list of them, or {\"photo:<name>\": {\"nose\": (x, y), ..}}, not `%v`", v);
        else if (star_items(s, v, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) {
            for (size_t k = 0; k < i; k++) if (is_text(p[i]) && is_text(p[k]) && recipe_alike(said(p[i]), said(p[k]))) { star_fail(s, "solid.form() `seen` has %q twice", said(p[i])); return false; }
            shown(s, p[i], v.kind == V_DICT ? star_get(s, v, p[i]) : (Val){0}, &all, kind, &eyes, &seen, &none);
        }
    }
    if (BAD) return false;
    if (seen.n < ROUGH_FEWEST) { star_fail(s, "solid.form() `seen`: %s of a %s; it takes %s, and 8 to 25 do well. It has %t", call_say(s, "%d of the points are places", (int)seen.n), kind, call_say(s, "%d", (int)ROUGH_FEWEST), joined(s, all)); return false; }
    if (!rough_fit(m, &ask, poses, &eyes, &seen, store(s)->help->threads ? store(s)->help->threads : 1, &is, &why)) { star_fail(s, "solid.form() `seen`: %s", why); return false; }
    const RoughAsk *o = &is.ask;
    f->pose = recipe_words(o->pose);
    f->height = strtod(call_say(s, "%.6g", (double)o->height), NULL);
    f->sets = (RFormSets){0}; f->turns = (RFormTurns){0};
    for (size_t i = 0; i < o->sets.n; i++) ADD(f->sets, ((RFormSet){recipe_words(AT(o->sets, i).name), plain(AT(o->sets, i).v)}));
    for (size_t i = 0; i < o->turns.n; i++) { const V3 t = AT(o->turns, i).by; ADD(f->turns, ((RFormTurn){recipe_words(AT(o->turns, i).bone), d3(plain(t.c[0]), plain(t.c[1]), plain(t.c[2]))})); }
    for (size_t i = 0; i < o->pulls.n; i++) { const RoughPull *p = &AT(o->pulls, i); ADD(f->from, d3((double)p->at.c[0], (double)p->at.c[1], (double)p->at.c[2])); ADD(f->to, d3((double)p->to.c[0], (double)p->to.c[1], (double)p->to.c[2])); }
    f->reach = (double)o->reach;
    f->free_ = o->free;
    *lies = xf_at(is.at, is.turn);
    // What came of it.
    #define MORE(...) t = call_say(s, "%s" __VA_ARGS__)
    const char *t = call_say(s, "form %s by %d points: pose=\"%s\" height=%.4g", kind, (int)seen.n, o->pose, (double)o->height);
    for (size_t i = 0; i < o->sets.n; i++) MORE(" %s=%g", t, AT(o->sets, i).name, plain(AT(o->sets, i).v));
    if (is.alike.n) MORE(" (as near: %.*s; say pose= if you see it)", t, (int)joined(s, is.alike).n, joined(s, is.alike).p);
    MORE(". Its bones bent, places were %.1f px (%.3g mm) off", t, is.mean, is.metres * 1e3);
    size_t n = 0, odd = 0, left = 0;
    for (size_t i = 0; i < is.offs.n && n < 4; i++) { const RoughOff *q = &AT(is.offs, i); if (!q->odd && q->px >= 2.) MORE("%s %s %.0f px (%.2g mm)", t, n++ ? "," : ", most", AT(seen, q->seen).name, q->px, q->metres * 1e3); }
    MORE("; then pulled there", t);
    for (size_t i = 0; i < is.offs.n; i++) { const RoughOff *q = &AT(is.offs, i); if (!q->odd && q->left >= 2.5 && left < 4) MORE("%s %s %.0f px", t, left++ ? "," : ", but for", AT(seen, q->seen).name, q->left); }
    for (size_t i = 0; i < is.offs.n; i++) {
        const RoughOff *q = &AT(is.offs, i);
        const RoughSeen *p = &AT(seen, q->seen);
        if (q->odd) MORE("%s %s%s%s (%.0f, %.0f), the rest has it at (%.0f, %.0f)", t, odd++ ? ";" : ". Misread, and left out:", p->name, eyes.n > 1 ? " in " : "", eyes.n > 1 ? AT(eyes, p->eye).name : "", p->at[0], p->at[1], q->by[0], q->by[1]);
    }
    for (size_t i = 0; i < is.strained.n; i++) {
        const RoughStrain *q = &AT(is.strained, i);
        MORE("%s %s %.0f deg%s%s%s%s", t, i ? "," : ". Bent far by its points (are these read right, and _l and _r?):", q->bone, q->degrees, q->by[0] ? " by " : "", q->by[0] ? q->by[0] : "", q->by[1] ? " and " : "", q->by[1] ? q->by[1] : "");
    }
    if (is.lifted.n) MORE(". Off the ground: %.*s; the other feet stand on it", t, (int)joined(s, is.lifted).n, joined(s, is.lifted).p);
    if (is.far.n) MORE(". %.*s lie on the side that looks away: are _l and _r, the thing's own left and right, the wrong way round?", t, (int)joined(s, is.far).n, joined(s, is.far).p);
    if (none.n) MORE(". No places of a %s: %.*s", t, kind, (int)joined(s, none).n, joined(s, none).p);
    #undef MORE
    ADD(store(s)->recipe.printed, recipe_words(t));
    return true;
}
Val call_form(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "solid.form", 1, "kind", "pose", "part", "height", "jaw", "turn", "like", "seed", "seen", SLIDERS, "at", "rot", "m");
    Mem *m = store(s)->m; RForm f = {.kind = text(&b, "kind", ""), .pose = text(&b, "pose", "stand"), .part = text(&b, "part", ""), .like = text(&b, "like", "")}; Xf laid = xf_none();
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
    const char *part = call_ended(s, f.part);
    const RoughSliders all = rough_sliders_of(m, kind, part);
    const bool piece = rough_set_in(kind, part);
    const char *of_ = piece ? call_say(s, "%s's %s", kind, part) : kind;
    for (size_t i = 0; i < COUNT(SETS) && !BAD; i++) {
        size_t k = 0;
        if (!has(&b, SETS[i])) continue;
        while (k < all.n && strcmp(AT(all, k).name, SETS[i]) != 0) k++;
        if (k == all.n) {
            const char *t = "";
            for (size_t j = 0; j < all.n; j++) t = call_say(s, "%s%s%s", t, j ? ", " : "", AT(all, j).name);
            STOP("solid.form() a %s has no %s=; it has %s", of_, SETS[i], t);
        }
        const RoughSlider *l = &AT(all, k); double v = real(&b, SETS[i], 0.);
        if (!BAD && !((float)v >= l->least && (float)v <= l->most)) star_fail(s, "solid.form() `%s` of a %s is from %g to %g, not %g; left out it is %g", l->name, of_, plain(l->least), plain(l->most), v, plain(l->usual));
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
    if (piece) { static const char *const NOT[] = {"seen", "turn", "pose", "jaw", "like"}; for (size_t i = 0; i < COUNT(NOT); i++) if (has(&b, NOT[i])) STOP("solid.form() `%s` is of a whole form, not of a %s; clay.set(it, at, to) lays it where a photograph has it", NOT[i], of_); }
    if (has(&b, "seen")) {
        static const char *const ITS[] = {"height", "at", "rot", "m"};
        for (size_t i = 0; i < COUNT(ITS); i++) if (has(&b, ITS[i])) STOP("solid.form() `%s` is the photographs' own with seen=: it lies where match has the thing, as large as its size= says; .move(at, rot) comes after", ITS[i]);
        if (!fitted(s, &f, got(&b, "seen"), !has(&b, "pose"), &laid)) return WRONG_;
    }
    // A stance that these measures do not reach is told here, not when it is made.
    RoughAsk ask = asked(s, &f); RoughSpots spots = {0}; const char *why = NULL;
    if (!rough_spots(m, &ask, &spots, &why)) STOP("solid.form(): %s", why);
    // What paint finds by name.
    static const char *const MARKS[] = {"eye", "claw", "horn", "teeth", "nose", "ear"};
    for (size_t k = 0; k < (piece ? COUNT(MARKS) : 4); k++) {
        RTexts *known = &store(s)->marks; bool there = false;
        for (size_t i = 0; i < known->n; i++) there = there || recipe_is(known->p[i], MARKS[k]);
        if (!there) ADD(*known, recipe_words(MARKS[k]));
    }
    const RShape form = solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_FORM, .form = f})});
    return has(&b, "seen") ? STEP(SOLID_MOVED, moved, form, laid) : call_set(s, form, &b);
}

const RForm *call_part_of(const RShape *o) {
    if (o->is != SHAPE_SOLID || o->solid->is != SOLID_MODEL || o->solid->model->is != OP_FORM) return NULL;
    const RForm *f = &o->solid->model->form;
    char kind[16] = "", part[16] = "";
    if (f->kind.n >= sizeof kind || f->part.n >= sizeof part) return NULL;
    copy(kind, f->kind.p, f->kind.n); copy(part, f->part.p, f->part.n);
    return rough_set_in(kind, part) ? f : NULL;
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
bool call_form_place(Star *s, const RShape *o, Text name, D3 *at) {
    Xf lies = xf_none(); const RForm *f = form_in(o, &lies, 0); RoughSpots all = {0}; const char *why = NULL;
    if (!f) return false;
    RoughAsk ask = asked(s, f);
    if (rough_spots(store(s)->m, &ask, &all, &why)) for (size_t i = 0; i < all.n; i++) if (recipe_is(name, AT(all, i).name)) { const V3 p = xf_point(&lies, AT(all, i).at); *at = d3((double)p.c[0], (double)p.c[1], (double)p.c[2]); return true; }
    return false;
}
Val call_on_place(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "place", 1, "name", "by");
    const Text name = text(&b, "name", ""); const D3 by = three(&b, "by", (D3){0}); Xf lies = xf_none();
    const RForm *f = form_in(self.host->of, &lies, 0);
    if (BAD) return WRONG_;
    if (!f) {
        CallSeat o;
        if (!call_seat(s, self.host->of, name, "place()", &o)) return WRONG_;
        return star_tuple(s, (const Val[]){star_num(o.at.m[0][3] + by.c[0]), star_num(o.at.m[1][3] + by.c[1]), star_num(o.at.m[2][3] + by.c[2])}, 3);
    }
    RoughAsk ask = asked(s, f); RoughSpots all = {0}; const char *why = NULL; RoughNames names = {0};
    if (!rough_spots(store(s)->m, &ask, &all, &why)) STOP("place(): %s", why);
    for (size_t i = 0; i < all.n; i++) {
        const RoughSpot *p = &AT(all, i);
        if (recipe_is(name, p->name)) { const V3 at = xf_point(&lies, p->at); return star_tuple(s, (const Val[]){star_num((double)at.c[0] + by.c[0]), star_num((double)at.c[1] + by.c[1]), star_num((double)at.c[2] + by.c[2])}, 3); }
        ADD(names, p->name);
    }
    // Beside a form there may be more in it that has places.
    RTexts more = {0}; CallSeat o;
    call_seat_names(s, self.host->of, &more);
    if (more.n) {
        if (!call_seat(s, self.host->of, name, "place()", &o)) return WRONG_;
        return star_tuple(s, (const Val[]){star_num(o.at.m[0][3] + by.c[0]), star_num(o.at.m[1][3] + by.c[1]), star_num(o.at.m[2][3] + by.c[2])}, 3);
    }
    const char *near = star_nearest(s, name, names.p, names.n);
    if (near) STOP("place() a %s has no %q; did you mean %q? It has %t", ask.kind, name, recipe_words(near), joined(s, names));
    STOP("place() a %s has no %q; it has %t", ask.kind, name, joined(s, names));
}
