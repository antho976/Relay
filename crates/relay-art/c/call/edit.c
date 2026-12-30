// `s.edit()`: a solid worked on by its faces, edges and points, as by hand in Blender (c/edit). A call chooses some of them, by a word, a name an
// earlier step gave, their place or the way they look, and says what is done with them; it is written down as one step more and done when the shape is made.
#include "call/in.h"

static const HostType EDITED;
static const REdit *edit(Val self) { return &((const RShape *)self.host->of)->solid->model->edit; }
static Text show_edit(Star *s, Val v) { return recipe_words(call_say(s, "edit(%zu steps)", edit(v)->steps.n)); }
static Val edited(Star *s, REdit o) {
    if (BAD) return WRONG_;
    const RShape shape = solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_EDIT, .edit = o})});
    return call_bearable(s, recipe_way_RShape(), &shape) ? star_host(s, &EDITED, NEW(RShape, shape)) : WRONG_;
}
Val call_on_edit(CALL_ARGS) { UNUSED_; return self.host->type == &EDITED ? self : edited(s, (REdit){.of = *(const RShape *)self.host->of}); }

// ---- what is chosen
/// What every step takes besides its own, to choose by place among what was named.
#define WHERE "within", "near", "facing", "along", "but", "loop", "ring", "grow"
#define HOW "a word (\"top\", \"sharp\", \"open\", \"edges\" ..), a name that a step gave, a list of those, or the numbers of .list()"
static const struct { const char *name; double way[3]; } WAYS[] = {{"up", {0., 0., 1.}}, {"down", {0., 0., -1.}}, {"x", {1., 0., 0.}}, {"-x", {-1., 0., 0.}}, {"y", {0., 1., 0.}}, {"-y", {0., -1., 0.}}, {"z", {0., 0., 1.}}, {"-z", {0., 0., -1.}}};
/// (x, y, z), or "x", "-x", "up" ..
static D3 way(Star *s, Val v, const char *what) {
    if (is_text(v)) {
        for (size_t i = 0; i < COUNT(WAYS); i++) if (recipe_is(said(v), WAYS[i].name)) return d3(WAYS[i].way[0], WAYS[i].way[1], WAYS[i].way[2]);
        star_fail(s, "%s is \"x\", \"-x\", \"y\", \"-y\", \"up\", \"down\" or (x, y, z), not %q", what, said(v));
        return (D3){0};
    }
    const D3 o = vec3(s, v, what);
    if (!BAD && !(dlen(o) > 1e-12)) star_fail(s, "%s is a direction, not (0, 0, 0)", what);
    return o;
}
/// One place, or a list of them.
static D3s places(Star *s, Val v, const char *what) { double one[3]; D3s o = {0}; if (call_tried(s, v, one, 3)) ADD(o, d3(one[0], one[1], one[2])); else { o = call_points3(s, v, what); if (!BAD && !o.n) star_fail(s, "%s is no place at all: (x, y, z), or a list of them", what); } return o; }
static void words(Bound *b, const char *n, Val v, RTexts *of, Ids *ids) {
    Star *s = b->s; const Val *p; size_t many = 0; const char *what = call_what(b, n);
    if (is_text(v)) { ADD(*of, said(v)); return; }
    if (v.kind == V_INT) { p = &v; many = 1; }
    else if (v.kind == V_LIST) { if (!star_items(s, v, &p, &many)) return; if (!many) star_fail(s, "%s is an empty list: %s", what, HOW); }
    else { star_fail(s, "%s is what is worked on, %s, not %y `%v`; places go in near=, within= and facing=", what, HOW, v, v); return; }
    for (size_t i = 0; i < many && !BAD; i++) {
        if (is_text(p[i])) ADD(*of, said(p[i]));
        else if (p[i].kind == V_INT && p[i].i >= 0 && p[i].i < UINT32_MAX) ADD(*ids, (uint32_t)p[i].i);
        else star_fail(s, "%s is %s, not %y `%v` in it", what, HOW, p[i], p[i]);
    }
    if (of->n && ids->n) star_fail(s, "%s is names or numbers, not both in one list", what);
}
static REditChoice choice(Bound *b, const char *n, const char *usual) {
    Star *s = b->s; REditChoice o = {0};
    if (has(b, n)) words(b, n, got(b, n), &o.of, &o.ids); else ADD(o.of, recipe_words(usual));
    if (!star_has(b, "near") || BAD) return o;
    if (has(b, "but")) { Ids none = {0}; words(b, "but", got(b, "but"), &o.but, &none); if (none.n) star_fail(s, "%s is words and names, no numbers", call_what(b, "but")); }
    if (has(b, "within")) {
        const D3s c = call_points3(s, got(b, "within"), call_what(b, "within"));
        if (!BAD && c.n != 2) star_fail(s, "%s is two corners of a box, ((x, y, z), (x, y, z))", call_what(b, "within"));
        if (BAD) return o;
        o.boxed = true;
        for (int k = 0; k < 3; k++) { o.lo.c[k] = least(c.p[0].c[k], c.p[1].c[k]); o.hi.c[k] = most(c.p[0].c[k], c.p[1].c[k]); }
    }
    if (has(b, "near")) o.near = places(s, got(b, "near"), call_what(b, "near"));
    if (has(b, "facing")) {
        Val v = got(b, "facing"); const Val *p; size_t many = 0; double all[3];
        o.faces = true; o.lean = 30.;
        // ("up", 60) or ((0, 0, 1), 60): with how far off it may look.
        if ((v.kind == V_TUPLE || v.kind == V_LIST) && !call_tried(s, v, all, 3) && star_items(s, v, &p, &many) && many == 2) {
            v = p[0]; o.lean = call_turned(s, num(s, p[1], "the degrees of `facing`"), "`facing`");
            if (!among(o.lean, 0., 180.)) star_fail(s, "%s may be off by 0 to 180 degrees, not %g", call_what(b, "facing"), o.lean);
        }
        o.facing = way(s, v, call_what(b, "facing"));
    }
    if (has(b, "along")) { o.runs = true; o.along = way(s, got(b, "along"), call_what(b, "along")); }
    o.loop = flag(b, "loop", false); o.ring = flag(b, "ring", false);
    o.grow = count(b, "grow", 0, 0);
    if (o.grow > 200) o.grow = 200;
    return o;
}

// ---- what a step takes besides
static const char *const TAKEN[] = {"all", "faces", "edges", "points", "sides", "top", "bottom", "front", "back", "x", "-x", "y", "-y", "z", "-z", "sharp", "open", "last"};
static void naming(Bound *b, REditStep *o) {
    Star *s = b->s;
    if (!has(b, "name")) return;
    o->name = text(b, "name", "");
    if (!o->name.n || o->name.n > 60 || memchr(o->name.p, '.', o->name.n) || memchr(o->name.p, 0, o->name.n)) star_fail(s, "%s is a word of its own, without a dot: \"neck\", then \"neck.side\" and \"neck.rim\" are of it; not %q", call_what(b, "name"), o->name);
    for (size_t i = 0; i < COUNT(TAKEN) && !BAD; i++) if (recipe_is(o->name, TAKEN[i])) star_fail(s, "%s: %q chooses by itself already; another word", call_what(b, "name"), o->name);
}
/// The steps there were and one more. An edit is written as a chain of calls, each of which gives the whole of it: as long as nobody else went on from the
/// same place they are one list, whose next place is free while its step has no name; or two thousand steps were two gigabytes.
static void longer(Star *s, const REditSteps *was, REditStep o, REditSteps *out) {
    *out = *was;
    if (was->n == was->cap || was->p[was->n].is.n) {
        *out = (REditSteps){0};
        LONG(*out, was->n < 4 ? 8 : was->n * 2);
        FILL(*out, (REditStep){0});
        copy(out->p, was->p, was->n * sizeof *was->p);
        out->n = was->n; out->cap = was->n < 4 ? 8 : was->n * 2;
    }
    out->p[out->n++] = o;
}
static Val step(Bound *b, Val self, const char *is, REditStep o) {
    Star *s = b->s;
    if (BAD) return WRONG_;
    const REdit *was = edit(self); REdit now = {.of = was->of};
    if (was->steps.n >= 2000) STOP("over %i steps in one edit: put bodies together with add()", (int64_t)2000);
    o.is = recipe_words(is); o.line = here(s).line;
    longer(s, &was->steps, o, &now.steps);
    return edited(s, now);
}
static uint32_t few(Bound *b, const char *n, uint32_t usual, uint32_t most_) { const uint32_t k = count(b, n, usual, 1); if (k > most_) star_fail(b->s, "%s is up to %i, not %i", call_what(b, n), (int64_t)most_, (int64_t)k); return k; }
static RD3Opt a_way(Bound *b, const char *n) { return has(b, n) ? (RD3Opt){true, way(b->s, got(b, n), call_what(b, n))} : (RD3Opt){0}; }
static RD3Opt a_place(Bound *b, const char *n) { return has(b, n) ? (RD3Opt){true, vec3(b->s, got(b, n), call_what(b, n))} : (RD3Opt){0}; }
static Reals numbers(Bound *b, const char *n, double usual) {
    Reals o = {0}; const Val *p; size_t many = 0; Star *s = b->s; const Val v = got(b, n);
    if (!has(b, n)) { ADD(o, usual); return o; }
    if (numeric(v)) { ADD(o, num(s, v, call_what(b, n))); return o; }
    if ((v.kind != V_LIST && v.kind != V_TUPLE) || !star_items(s, v, &p, &many) || !many) { star_fail(s, "%s is a number or a list of them, not %y `%v`", call_what(b, n), v, v); return o; }
    for (size_t i = 0; i < many && !BAD; i++) ADD(o, num(s, p[i], call_what(b, n)));
    return o;
}
/// Where to, with `scale`, as move() of a solid has it.
static RXfOpt put(Bound *b) {
    Star *s = b->s; D3 by = d3(1., 1., 1.);
    if (has(b, "scale")) { const Val v = got(b, "scale"); if (numeric(v)) { const double x = num(s, v, call_what(b, "scale")); by = d3(x, x, x); } else by = vec3(s, v, call_what(b, "scale")); }
    const Xf at = call_place(b), size = xf_scale(by);
    return (RXfOpt){true, xf_after(&at, &size)};
}

// ---- the steps
CALL(do_pick) {
    UNUSED_;
    OPTIONS(b, "pick", 2, "what", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "all")};
    naming(&b, &o);
    return step(&b, self, "pick", o);
}
CALL(do_mark) {
    UNUSED_;
    OPTIONS(b, "mark", 2, "what", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "all")};
    naming(&b, &o);
    RTexts *all = &store(s)->marks; bool there = !o.name.n;
    for (size_t i = 0; i < all->n; i++) there = there || recipe_alike(all->p[i], o.name);
    if (!there) ADD(*all, o.name);
    return step(&b, self, "mark", o);
}
CALL(do_inside) {
    UNUSED_;
    OPTIONS(b, "inside", 1, "what", "on", WHERE);
    return step(&b, self, "inside", (REditStep){.what = choice(&b, "what", "all"), .by = flag(&b, "on", true) ? 1. : 0.});
}
CALL(do_extrude) {
    UNUSED_;
    OPTIONS(b, "extrude", 1, "what", "by", "to", "way", "size", "turn", "n", "each", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "all"), .by = real(&b, "by", 0.), .way = a_way(&b, "way"), .size = real(&b, "size", 1.), .turn = call_turned(s, real(&b, "turn", 0.), "extrude() `turn`"), .n = few(&b, "n", 1, 400), .each = flag(&b, "each", false)};
    if (has(&b, "to")) o.path = places(s, got(&b, "to"), "extrude() `to`");
    if (!BAD && !has(&b, "by") == !o.path.n) STOP("extrude() goes by= so many metres out of the faces, or to= a place or through several");
    if (!BAD && o.path.n && o.way.is) STOP("extrude() `way` is for by=; to= says its way itself");
    if (!BAD && !(o.size >= 0.)) STOP("extrude() `size` is how large its end is against its beginning, 0 a point, not %g", o.size);
    naming(&b, &o);
    return step(&b, self, "extrude", o);
}
CALL(do_inset) {
    UNUSED_;
    OPTIONS(b, "inset", 2, "what", "by", "deep", "each", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "all"), .by = call_above(&b, "by", 0.), .deep = real(&b, "deep", 0.), .each = flag(&b, "each", false)};
    naming(&b, &o);
    return step(&b, self, "inset", o);
}
CALL(do_bevel) {
    UNUSED_;
    OPTIONS(b, "bevel", 2, "what", "r", "seg", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "sharp"), .by = call_above(&b, "r", 0.), .n = few(&b, "seg", 2, 16)};
    naming(&b, &o);
    return step(&b, self, "bevel", o);
}
CALL(do_loop) {
    UNUSED_;
    OPTIONS(b, "loop", 0, "what", "at", "n", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "edges"), .at = numbers(&b, "at", .5)};
    if (has(&b, "n")) {
        if (has(&b, "at")) star_fail(s, "loop() takes at=, where along the edge from 0 to 1, or n=, so many evenly");
        const uint32_t n = few(&b, "n", 1, 400); o.at = (Reals){0};
        for (uint32_t i = 1; i <= n; i++) ADD(o.at, (double)i / (double)(n + 1));
    }
    for (size_t i = 0; i < o.at.n && !BAD; i++) if (!(o.at.p[i] > 0. && o.at.p[i] < 1.)) star_fail(s, "loop() `at` is how far along the edge it crosses, between 0 and 1, not %g; slice(at=) cuts at a height in metres", o.at.p[i]);
    if (o.at.n > 400) star_fail(s, "loop() `at` is up to %i places, not %i", (int64_t)400, (int64_t)o.at.n);
    if (!has(&b, "what") && !has(&b, "near")) star_fail(s, "loop() needs an edge that it goes through: near=(x, y, z), or a name");
    naming(&b, &o);
    return step(&b, self, "loop", o);
}
CALL(do_slice) {
    UNUSED_;
    OPTIONS(b, "slice", 1, "at", "way", "what", "name", WHERE);
    REditStep o = {.at = numbers(&b, "at", 0.), .way = a_way(&b, "way"), .what = choice(&b, "what", "all")};
    if (!o.way.is) o.way = (RD3Opt){true, d3(0., 0., 1.)};
    naming(&b, &o);
    return step(&b, self, "slice", o);
}
CALL(do_bridge) {
    UNUSED_;
    OPTIONS(b, "bridge", 2, "a", "b", "seg", "round", "twist", "name");
    REditStep o = {.what = choice(&b, "a", ""), .to = choice(&b, "b", ""), .n = few(&b, "seg", 1, 400), .round = real(&b, "round", 0.)};
    const double twist = real(&b, "twist", 0.);
    if (!among(twist, -100., 100.) || twist != floor(twist)) star_fail(s, "bridge() `twist` is by how many points its far end is turned, -100 to 100, not %g", twist); else o.twist = (int8_t)twist;
    naming(&b, &o);
    return step(&b, self, "bridge", o);
}
CALL(do_slide) {
    UNUSED_;
    OPTIONS(b, "slide", 3, "what", "way", "by", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "edges"), .way = a_way(&b, "way"), .by = call_above(&b, "by", 0.)};
    naming(&b, &o);
    return step(&b, self, "slide", o);
}
CALL(do_move) {
    UNUSED_;
    OPTIONS(b, "move", 1, "what", "at", "rot", "scale", "by", "about", "soft", "each", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "all"), .xf = put(&b), .by = real(&b, "by", 0.), .about = a_place(&b, "about"), .soft = has(&b, "soft") ? call_above(&b, "soft", 0.) : 0., .each = flag(&b, "each", false)};
    if (!BAD && !has(&b, "at") && !has(&b, "rot") && !has(&b, "scale") && !has(&b, "by")) STOP("move() needs at=, how far it goes, by=, so far out of the skin, rot= or scale=");
    naming(&b, &o);
    return step(&b, self, "move", o);
}
CALL(do_flatten) {
    UNUSED_;
    OPTIONS(b, "flatten", 1, "what", "way", "at", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "all"), .way = a_way(&b, "way")};
    if (has(&b, "at")) { if (!o.way.is) star_fail(s, "flatten() `at` is how high along way=: say that too"); ADD(o.at, real(&b, "at", 0.)); }
    naming(&b, &o);
    return step(&b, self, "flatten", o);
}
CALL(do_round) {
    UNUSED_;
    OPTIONS(b, "round", 1, "what", "r", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "all"), .size = has(&b, "r") ? call_above(&b, "r", 0.) : 0.};
    naming(&b, &o);
    return step(&b, self, "round", o);
}
static Val warped(Star *s, Val self, const Val *a, const char *how) {
    static const char *const N[] = {"what", "amount", "axis", "start", "end", "name", WHERE};
    BOUND(b);
    if (!star_bind(s, &b, how, N, COUNT(N), 2, a[0], a[1])) return WRONG_;
    REditStep o = {.what = choice(&b, "what", "all"), .by = real(&b, "amount", 0.), .axis = call_axis(&b, "axis", !strcmp(how, "bend") ? "x" : "z"), .from = maybe(&b, "start"), .until = maybe(&b, "end")};
    if (strcmp(how, "taper")) call_turned(s, o.by, call_say(s, "%s() `amount`", how));
    else if (o.by < 0.) star_fail(s, "taper() `amount` is how wide its far end is against its near one: .5 half, 0 a point, not %g", o.by);
    if (!strcmp(how, "bend") && (o.by == 0. || fabs(o.by) > 360.)) star_fail(s, "bend() is by up to 360 degrees and not 0, is %g", o.by);
    naming(&b, &o);
    return step(&b, self, how, o);
}
CALL(do_bend) { UNUSED_; return warped(s, self, a, "bend"); }
CALL(do_twist) { UNUSED_; return warped(s, self, a, "twist"); }
CALL(do_taper) { UNUSED_; return warped(s, self, a, "taper"); }
CALL(do_dissolve) { UNUSED_; OPTIONS(b, "dissolve", 1, "what", WHERE); return step(&b, self, "dissolve", (REditStep){.what = choice(&b, "what", "edges")}); }
CALL(do_delete) { UNUSED_; OPTIONS(b, "delete", 1, "what", WHERE); return step(&b, self, "delete", (REditStep){.what = choice(&b, "what", "all")}); }
CALL(do_take) { UNUSED_; OPTIONS(b, "take", 1, "what", WHERE); return step(&b, self, "take", (REditStep){.what = choice(&b, "what", "all")}); }
CALL(do_fill) {
    UNUSED_;
    OPTIONS(b, "fill", 0, "what", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "open")};
    naming(&b, &o);
    return step(&b, self, "fill", o);
}
CALL(do_merge) {
    UNUSED_;
    OPTIONS(b, "merge", 1, "what", "at", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "points"), .about = a_place(&b, "at")};
    naming(&b, &o);
    return step(&b, self, "merge", o);
}
CALL(do_weld) { UNUSED_; OPTIONS(b, "weld", 0, "r", "what", WHERE); return step(&b, self, "weld", (REditStep){.what = choice(&b, "what", "points"), .by = call_above(&b, "r", 1e-4)}); }
CALL(do_crease) { UNUSED_; OPTIONS(b, "crease", 1, "what", "by", WHERE); return step(&b, self, "crease", (REditStep){.what = choice(&b, "what", "edges"), .by = call_share(&b, "by", 1.)}); }
CALL(do_smooth) { UNUSED_; OPTIONS(b, "smooth", 0, "steps"); REditStep o = {.n = few(&b, "steps", 1, 5)}; ADD(o.what.of, T("all")); return step(&b, self, "smooth", o); }
CALL(do_split) {
    UNUSED_;
    OPTIONS(b, "split", 0, "what", "n", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "all"), .n = few(&b, "n", 2, 64)};
    if (o.n < 2) star_fail(s, "split() `n` is how many each edge becomes, 2 or more, not %i", (int64_t)o.n);
    naming(&b, &o);
    return step(&b, self, "split", o);
}
CALL(do_mirror) {
    UNUSED_;
    OPTIONS(b, "mirror", 0, "axis", "at", "keep");
    const Text keep = call_one_of(&b, "keep", "+", (const char *const[]){"+", "-"}, 2);
    REditStep o = {.axis = call_axis(&b, "axis", "x"), .above = recipe_is(keep, "+")};
    ADD(o.at, real(&b, "at", 0.));
    return step(&b, self, "mirror", o);
}
CALL(do_array) {
    UNUSED_;
    OPTIONS(b, "array", 2, "what", "n", "at", "rot", "scale", "name", WHERE);
    REditStep o = {.what = choice(&b, "what", "all"), .n = few(&b, "n", 2, 100000), .xf = put(&b)};
    const Xf none = xf_none();
    if (!BAD && recipe_same(recipe_way_Xf(), &o.xf.v, &none)) STOP("array() needs what is between one and the next: at=(.2, 0, 0), or rot=(0, 0, 30) round the middle");
    naming(&b, &o);
    return step(&b, self, "array", o);
}
CALL(do_add) {
    UNUSED_;
    OPTIONS(b, "add", 1, "other", "at", "rot", "m", "name");
    REditStep o = {.xf = {true, call_place(&b)}};
    ADD(o.with, call_shape(s, got(&b, "other"), "add() `other`"));
    if (!BAD && xf_size(&o.xf.v) < 0.) STOP("add() `m` turns it inside out: mirror() it first");
    naming(&b, &o);
    return step(&b, self, "add", o);
}

// ---- what there is, for a recipe that goes on from it
static Val triple(Star *s, D3 v) { return star_tuple(s, (const Val[]){star_num(v.c[0]), star_num(v.c[1]), star_num(v.c[2])}, 3); }
static bool chosen(Bound *b, Val self, bool each, CallChosen *out) {
    Star *s = b->s;
    const REditChoice what = choice(b, "what", "faces");
    if (BAD) return false;
    if (!store(s)->help->chosen) { call_later(s, "edit.list"); return false; }
    return store(s)->help->chosen(s, self.host->of, &what, each, out);
}
CALL(do_list) {
    UNUSED_;
    OPTIONS(b, "list", 1, "what", WHERE);
    CallChosen all = {0};
    if (!chosen(&b, self, false, &all)) return WRONG_;
    Val *v = star_room(s, (all.seen.n + 1) * sizeof *v);
    for (size_t i = 0; i < all.seen.n; i++) {
        const CallSeen *x = &all.seen.p[i];
        v[i] = star_dict(s);
        star_put(s, v[i], star_text(s, T("id")), star_int(x->id));
        star_put(s, v[i], star_text(s, T("at")), triple(s, x->at));
        star_put(s, v[i], star_text(s, T("way")), triple(s, x->way));
        if (all.kind < 2) star_put(s, v[i], star_text(s, T("size")), star_num(x->size));
        if (all.kind < 1) star_put(s, v[i], star_text(s, T("sides")), star_int(x->n));
    }
    return star_list(s, v, all.seen.n);
}
CALL(do_at) {
    UNUSED_;
    OPTIONS(b, "at", 1, "what", "each", WHERE);
    CallChosen all = {0}; const bool each = flag(&b, "each", false);
    if (!chosen(&b, self, each, &all)) return WRONG_;
    if (!each) return all.places.n ? star_host(s, &call_XF, NEW(Xf, all.places.p[0])) : star_none();
    Val *v = star_room(s, (all.places.n + 1) * sizeof *v);
    for (size_t i = 0; i < all.places.n; i++) v[i] = star_host(s, &call_XF, NEW(Xf, all.places.p[i]));
    return star_list(s, v, all.places.n);
}

static const Native ON_EDIT[] = {TAKES("pick", do_pick), TAKES("extrude", do_extrude), TAKES("inset", do_inset), TAKES("bevel", do_bevel), TAKES("loop", do_loop), TAKES("slice", do_slice), TAKES("bridge", do_bridge), TAKES("slide", do_slide),
    TAKES("move", do_move), TAKES("flatten", do_flatten), TAKES("round", do_round), TAKES("bend", do_bend), TAKES("twist", do_twist), TAKES("taper", do_taper), TAKES("dissolve", do_dissolve), TAKES("delete", do_delete), TAKES("take", do_take),
    TAKES("fill", do_fill), TAKES("merge", do_merge), TAKES("weld", do_weld), TAKES("crease", do_crease), TAKES("smooth", do_smooth), TAKES("split", do_split), TAKES("mirror", do_mirror), TAKES("array", do_array), TAKES("add", do_add),
    TAKES("inside", do_inside), TAKES("mark", do_mark), TAKES("list", do_list), TAKES("at", do_at)};
static const HostType EDITED = {.name = "edit", .methods = ON_EDIT, .n = COUNT(ON_EDIT), .show = show_edit, .as = &call_SOLID, .alone = true};
