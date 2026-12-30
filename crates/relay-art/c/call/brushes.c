// `s.sculpt()`: a sculptor's brushes on any solid, one stroke or a table of them (solid/brushes.c does them).
#include "call/in.h"

typedef struct { const char *name; uint32_t is; double by, taper, fall; const char *unit; double lo, hi; } Kind;      // what is usual: by as a share of r where `unit` is "r"
static const Kind KINDS[] = {
    {"build", SCULPT_IS_BUILD, .25, .3, 0., "r", -2., 2.}, {"layer", SCULPT_IS_LAYER, .12, 0., .8, "r", -2., 2.}, {"inflate", SCULPT_IS_INFLATE, .25, .3, 0., "r", -2., 2.}, {"crease", SCULPT_IS_CREASE, -.3, .4, -1., "r", -1.5, 1.5},
    {"pinch", SCULPT_IS_PINCH, .5, .3, 0., "a share", -1., 1.}, {"flat", SCULPT_IS_FLAT, 1., 0., .5, "a share", 0., 1.}, {"trim", SCULPT_IS_TRIM, .15, 0., .9, "r", 0., 2.}, {"smooth", SCULPT_IS_SMOOTH, 1., 0., 0., "a share", 0., 1.},
    {"polish", SCULPT_IS_POLISH, .5, 0., .3, "a share", 0., 1.}, {"move", SCULPT_IS_MOVE, 0., 0., 0., NULL, 0., 0.}, {"hook", SCULPT_IS_HOOK, 0., 0., .5, NULL, 0., 0.}, {"twist", SCULPT_IS_TWIST, 45., 0., .3, "degrees", -1440., 1440.},
    {"stamp", SCULPT_IS_STAMP, .1, 0., .85, "r", -2., 2.}};
static const char *const SIDES[] = {"front", "back", "left", "right", "top", "below"}, *const FALLS[] = {"soft", "flat", "sharp", "round"};
static const char *const HAS[] = {"how", "at", "r", "by", "fall", "taper", "way", "both", "where", "relief", "turn", "every", "n", "times", "mark", "seen", "fine", "seed"};

static bool many_of(Val v) { return v.kind == V_TUPLE || v.kind == V_LIST; }
/// How deep lists lie in it: 0 a number or a word, 1 a place, 2 a line of them, 3 lines.
static int depth(Star *s, Val v) {
    const Val *p; size_t n = 0; int o = 0;
    while (many_of(v) && o < 4 && star_items(s, v, &p, &n)) { o++; if (!n) break; v = p[0]; }
    return o;
}
typedef struct { RClay eye; int side; } View;         // side: -1 as the clay has its places, else one of SIDES, and two numbers are the metres seen there
static bool place_of(Star *s, const View *w, Val v, const char *what, D3 *at, bool *flat) {
    const Val *p; size_t n = 0;
    if (w->side >= 0 && many_of(v) && star_items(s, v, &p, &n) && n == 2) {
        const double x = num(s, p[0], what), y = num(s, p[1], what);
        *at = w->side < 2 ? d3(x, 0., y) : w->side < 4 ? d3(0., x, y) : d3(x, y, 0.);
        *flat = true;
        return !BAD;
    }
    if (w->side >= 0) { *flat = false; *at = vec3(s, v, what); return !BAD; }
    if (!w->eye.seen && many_of(v) && star_items(s, v, &p, &n) && n == 2) { star_fail(s, "%s: `%v` has two numbers: a place is (x, y, z), or (x, z) with seen=\"front\"", what, v); return false; }
    return call_clay_spot(s, &w->eye, v, what, at, flat);
}
static double share_or(Star *s, Bound *b, const char *n, double usual, double lo, double hi) {
    const double x = real(b, n, usual);
    if (!BAD && !among(x, lo, hi)) star_fail(s, "%s is from %g to %g, not %g", call_what(b, n), call_plain(lo), call_plain(hi), x);
    return x;
}
/// One stroke, all it says read. False: told.
static bool stroke(Bound *b, const RShape *of, RStepBrush *o) {
    Star *s = b->s; const Kind *k = NULL; const Text how = text(b, "how", ""); const char *all[COUNT(KINDS)];
    if (BAD) return false;
    for (size_t i = 0; i < COUNT(KINDS); i++) { all[i] = KINDS[i].name; if (recipe_is(how, KINDS[i].name)) k = &KINDS[i]; }
    if (!k) {
        const char *near = star_nearest(s, how, all, COUNT(all));
        if (near) star_fail(s, "sculpt() has no brush %q; did you mean %q? There are %t", how, recipe_words(near), call_listed(s, all, COUNT(all))); else star_fail(s, "sculpt() has no brush %q; there are %t", how, call_listed(s, all, COUNT(all)));
        return false;
    }
    *o = (RStepBrush){.how = (RSculptIs)k->is, .times = count(b, "times", 1, 1), .seed = call_seeded(b), .line = here(s).line};
    #define SAID(...) do { star_fail(s, __VA_ARGS__); return false; } while (0)
    if (o->times > 50) SAID("sculpt() `times` is 50 at most");
    View w = {.eye = call_clay_eye(of), .side = -1};
    if (has(b, "seen")) {
        const Text t = call_one_of(b, "seen", "front", SIDES, COUNT(SIDES));
        for (int i = 0; i < 6; i++) if (recipe_is(t, SIDES[i])) w.side = i;
        w.eye = (RClay){.unit = 1.};
        static const double TO[6][3] = {{0., -1., 0.}, {0., 1., 0.}, {1., 0., 0.}, {-1., 0., 0.}, {0., 0., 1.}, {0., 0., -1.}};
        if (!BAD) o->to = d3(TO[w.side][0], TO[w.side][1], TO[w.side][2]);
    } else if (w.eye.seen && w.eye.ways.n >= 3) { o->to = w.eye.ways.p[2]; if (w.eye.ways.n == 5) o->eye = (RD3Opt){true, w.eye.ways.p[3]}; }
    // Where.
    const Val at = got(b, "at"); const char *what = call_say(s, "sculpt(\"%s\") `at`", k->name);
    if (has(b, "where")) { const RField f = call_on_skin(s, got(b, "where"), call_what(b, "where")); ADD(o->where, f); }
    if (given(at) && is_text(at)) {
        // Over all that a mark of that name is on.
        const RTexts *marks = &store(s)->marks; bool there = false;
        for (size_t i = 0; i < marks->n; i++) there = there || recipe_alike(marks->p[i], said(at));
        if (!there) SAID("%s: no mark %q was made; a brush leaves one with mark=%q", what, said(at), said(at));
        const RField mark = {.is = FIELD_MARK, .mark = said(at)};
        if (o->where.n) { RFields both = {0}; ADD(both, o->where.p[0]); ADD(both, mark); o->where.p[0] = (RField){.is = FIELD_OP, .op = {FIELD_HOW_MUL, both}}; } else ADD(o->where, mark);
    } else if (given(at) && at.kind != V_NONE) {
        const int deep = depth(s, at); const Val *lines, *p; size_t many = 0, n = 0;
        if (BAD) return false;
        if (deep < 1 || deep > 3) SAID("%s is a place (x, y, z), a line [place, place, ..], several lines [[place, ..], [place, ..]], or a mark's name, not `%v`", what, at);
        if (deep == 3) { if (!star_items(s, at, &lines, &many)) return false; } else { lines = &at; many = 1; }
        for (size_t i = 0; i < many && !BAD; i++) {
            if (deep > 1) { if (!star_items(s, lines[i], &p, &n)) return false; } else { p = &at; n = 1; }
            if (!n) SAID("%s: line %i has no places", what, (int64_t)i + 1);
            if (deep == 3 && depth(s, lines[i]) == 1) { p = &lines[i]; n = 1; }          // a dab among lines
            for (size_t j = 0; j < n; j++) { D3 q; bool flat; if (!place_of(s, &w, p[j], what, &q, &flat)) return false; ADD(o->at, q); ADD(o->flat, (uint32_t)flat); }
            ADD(o->ends, (uint32_t)o->at.n);
            if ((k->is == SCULPT_IS_MOVE || k->is == SCULPT_IS_HOOK) && n < 2) SAID("sculpt(\"%s\") takes [from, to], or a way of more places: line %i has one", k->name, (int64_t)i + 1);
        }
    }
    if (BAD) return false;
    if (has(b, "n")) { if (o->at.n) SAID("sculpt() `n` strews dabs over the whole skin, or where where= is: it goes with no places"); o->n = count(b, "n", 1, 1); if (o->n > 20000) SAID("sculpt() `n` is 20000 at most"); }
    if (!o->at.n && !o->n && (k->is == SCULPT_IS_CREASE || k->is == SCULPT_IS_PINCH || k->is == SCULPT_IS_FLAT || k->is == SCULPT_IS_TRIM || k->is >= SCULPT_IS_MOVE)) SAID("sculpt(\"%s\") needs `at`: a place, a line [place, place, ..], or n= dabs strewn%s", k->name, k->is == SCULPT_IS_STAMP ? "; a field over all of it is .push(field)" : "");
    if (o->n && (k->is == SCULPT_IS_MOVE || k->is == SCULPT_IS_HOOK)) SAID("sculpt(\"%s\") goes from a place to another: it is not strewn", k->name);
    // How wide, how much.
    const double wide = o->at.n ? call_clay_wide(&w.eye, o->at.p[0]) : w.eye.unit;
    double r[2] = {0., 0.};
    if (!has(b, "r")) SAID("sculpt(\"%s\") needs `r`: how far to each side it goes, in metres%s", k->name, k->is == SCULPT_IS_HOOK ? ", or (at its root, at its tip)" : "");
    if (numeric(got(b, "r"))) r[0] = r[1] = num(s, got(b, "r"), "sculpt() `r`"); else { const D2 two = vec2(s, got(b, "r"), "sculpt() `r`: a number, or (at its start, at its end)"); r[0] = two.c[0]; r[1] = two.c[1]; }
    if (BAD) return false;
    if (!(r[0] > 0.) || !(r[1] > 0. || (k->is == SCULPT_IS_HOOK && r[1] >= 0.))) SAID("sculpt() `r` should be above zero, is (%g, %g)", r[0], r[1]);
    if (k->is == SCULPT_IS_HOOK && numeric(got(b, "r"))) r[1] = r[0] * .3;
    o->r = (D2){{r[0] * wide, r[1] * wide}};
    const double big = most(r[0], r[1]); const bool metres = k->unit && *k->unit == 'r';
    o->by = has(b, "by") ? real(b, "by", 0.) : k->by * (metres ? big : 1.);
    if (!k->unit && has(b, "by")) SAID("sculpt(\"%s\") has no `by`: %s", k->name, k->is == SCULPT_IS_MOVE ? "it goes as far as from its first place to its last" : "it goes to the end of its line, as thick as r=(root, tip)");
    if (!BAD && k->unit && !among(o->by, k->lo * (metres ? big : 1.), k->hi * (metres ? big : 1.) * (1. + 1e-9))) {
        if (metres) SAID("sculpt(\"%s\") `by` is %g, and r is %g: from %g to %g times r%s", k->name, o->by, big, k->lo, k->hi, k->is == SCULPT_IS_TRIM ? "" : "; \"hook\" draws out farther");
        SAID("sculpt(\"%s\") `by` is %s from %g to %g, not %g", k->name, recipe_words(k->unit).p, k->lo, k->hi, o->by);
    }
    if (metres) o->by *= wide;
    o->fall = k->fall;
    if (has(b, "fall")) {
        if (numeric(got(b, "fall"))) o->fall = call_share(b, "fall", 0.); else { const Text t = call_one_of(b, "fall", "soft", FALLS, COUNT(FALLS)); o->fall = recipe_is(t, "soft") ? 0. : recipe_is(t, "flat") ? .8 : recipe_is(t, "sharp") ? -1. : -2.; }
    }
    o->taper = share_or(s, b, "taper", has(b, "every") ? 0. : k->taper, 0., .5);
    if (has(b, "every")) { if (!o->at.n) SAID("sculpt() `every` sets dabs along a line: `at` is missing"); o->every = call_above(b, "every", 1.) * wide; }
    o->turn = real(b, "turn", 0.);
    if (has(b, "fine")) o->fine = call_above(b, "fine", 1.) * w.eye.unit;
    if (has(b, "way")) { const D3 t = three(b, "way", d3(0., 0., 1.)); if (!BAD && !(dlen(t) > 0.)) SAID("sculpt() `way` is no way"); o->way = (RD3Opt){true, t}; }
    if (has(b, "relief")) { if (k->is != SCULPT_IS_STAMP) SAID("sculpt() `relief` is the \"stamp\"'s"); const RField f = call_on_skin(s, got(b, "relief"), "sculpt() `relief`"); ADD(o->relief, f); }
    if (k->is == SCULPT_IS_STAMP && !o->relief.n) SAID("sculpt(\"stamp\") needs `relief`: any field, laid flat with (0, 0, 0) at the place, x right and y up: tex.stamp((0, 0, 0), .02, \"star\", up=(0, 1, 0)), tex.noise(..)");
    D3 on, n;
    if (call_clay_mirror(b, &w.eye, &on, &n)) { ADD(o->mirror, on); ADD(o->mirror, n); }
    if (has(b, "mark")) {
        o->mark = text(b, "mark", "");
        RTexts *marks = &store(s)->marks; bool there = !o->mark.n;
        for (size_t i = 0; i < marks->n; i++) there = there || recipe_alike(marks->p[i], o->mark);
        if (!there) ADD(*marks, o->mark);
    }
    #undef SAID
    return !BAD;
}
Val call_on_sculpt(CALL_ARGS) {
    (void)of;
    const RShape me = *(const RShape *)self.host->of; const Val *args, *rows; size_t many = 0, n = 0;
    if (!star_items(s, a[0], &args, &many)) return WRONG_;
    if (!many || args[0].kind != V_LIST) {
        BOUND(b); RStepBrush one;
        if (!star_bind(s, &b, "sculpt", HAS, COUNT(HAS), 1, a[0], a[1]) || !stroke(&b, &me, &one)) return WRONG_;
        return call_sculpted(s, self, &(RStep){.is = STEP_BRUSH, .brush = one}, 1);
    }
    // A table: a row a stroke, (how, at, r, by), and behind it a dict of what else it has; what is said behind the table goes for all.
    if (many > 1) STOP("sculpt([(how, at, r, by), ..]) takes one table; what goes for all its rows follows by name");
    if (!star_items(s, args[0], &rows, &n)) return WRONG_;
    RSteps steps = {0};
    for (size_t i = 0; i < n; i++) {
        const Val *c, *key; size_t cells = 0, keys = 0; Val words = a[1];
        if (rows[i].kind != V_TUPLE || !star_items(s, rows[i], &c, &cells) || !cells) STOP("sculpt() row %i should be (how, at, r, by) and, if it has more, a dict behind: {\"fall\": \"sharp\"}, not `%v`", (int64_t)i + 1, rows[i]);
        if (c[cells - 1].kind == V_DICT) {
            words = star_dict(s);
            for (int both = 0; both < 2; both++) {
                const Val from = both ? c[cells - 1] : a[1];
                if (from.kind != V_DICT) continue;
                if (!star_items(s, from, &key, &keys)) return WRONG_;
                for (size_t k = 0; k < keys; k++) if (!star_put(s, words, key[k], star_get(s, from, key[k]))) return WRONG_;
            }
            cells--;
        }
        BOUND(b); RStepBrush one;
        if (!star_bind(s, &b, "sculpt", HAS, COUNT(HAS), 1, star_tuple(s, c, cells), words) || !stroke(&b, &me, &one)) return star_fail_in(s, "row %i: ", (int64_t)i + 1);
        one.row = (uint32_t)i + 1;
        ADD(steps, (RStep){.is = STEP_BRUSH, .brush = one});
    }
    return n ? call_sculpted(s, self, steps.p, steps.n) : self;
}
