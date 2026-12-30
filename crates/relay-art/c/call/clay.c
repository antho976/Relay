// `solid.clay()`, and what is done to any solid as to clay: balls, limbs, flaps and bodies melted in, lines and strokes drawn on, and what
// only moves it. Each gives a new solid, as all that is done to solids does; c/clay makes them.
#include "call/figure.h"
#include "rough/rough.h"

/// The clay a solid is; one that is none becomes clay with that body in it.
static RClay clay_of(Star *s, Val self) {
    const RShape *of = self.host->of;
    if (of->is == SHAPE_SOLID && of->solid->is == SOLID_MODEL && of->solid->model->is == OP_CLAY) return of->solid->model->clay;
    RClay c = {.unit = 1.};
    RClayStep in = {.is = CLAY_IS_MELD, .join = {true, 0.}};
    ADD(in.of, *of);
    ADD(c.steps, in);
    return c;
}
static Val done(Star *s, const RClay *c, const RClayStep *more, size_t n) {
    if (BAD) return WRONG_;
    // The list of the clay it comes from stays as it is.
    RClay o = *c;
    o.steps = (RClaySteps){0};
    LONG(o.steps, c->steps.n + n);
    for (size_t i = 0; i < c->steps.n; i++) o.steps.p[i] = c->steps.p[i];
    for (size_t i = 0; i < n; i++) o.steps.p[c->steps.n + i] = more[i];
    return call_model(s, (ROp){.is = OP_CLAY, .clay = o});
}
/// A clay seen by a photograph's camera has five ways: right, up, towards who looks, where the lens was, and (f, axis, 0): its focal length in pixels and across which axis the middle plane lies. Its `at` is the middle of
/// the picture in pixels, and how far off the plane is that the depth begins at; its unit is what a pixel is wide there.
static bool photo(const RClay *c) { return c->seen && c->ways.n == 5; }
/// Which way a pixel looks, as long as brings it one farther from the lens.
static D3 sight(const RClay *c, const double *p) {
    const double f = c->ways.p[4].c[0];
    return dsub(dadd(dmul(c->ways.p[0], (p[0] - c->at.c[0]) / f), dmul(c->ways.p[1], (c->at.c[1] - p[1]) / f)), c->ways.p[2]);
}
static size_t middle(const RClay *c) { return photo(c) && c->ways.p[4].c[1] > 0. ? 1 : 0; }
/// How much wider a pixel is at a place than in the plane the depth begins at.
static double nearer(const RClay *c, D3 at) { return photo(c) ? most(ddot(dsub(c->ways.p[3], at), c->ways.p[2]), 1e-3 * c->at.c[2]) / c->at.c[2] : 1.; }
static D3 way(const RClay *c, size_t k) { return c->ways.n >= 3 ? c->ways.p[k] : d3(k == 0 ? 1. : 0., k == 1 ? 1. : 0., k == 2 ? 1. : 0.); }
/// Which way the thing's upright middle plane faces, where depths count from that (upright=True): a fourth way, or the sign in a photograph's fifth.
static bool upright(const RClay *c) { return photo(c) ? c->ways.p[4].c[2] != 0. : c->ways.n == 4; }
/// Of a photograph the fourth is where its lens was.
static D3s ways(Star *s, const RClay *c) { D3s o = {0}; if (c->ways.n >= 3) for (size_t k = 0; k < (photo(c) ? 4 : 3); k++) ADD(o, c->ways.p[k]); return o; }
/// A place as it was written: on a picture right, down and towards who looks, else x, y, z. On a photograph it lies under its pixel however near the lens was.
static D3 placed(const RClay *c, const double *p) {
    if (!c->seen) return d3(p[0] * c->unit, p[1] * c->unit, p[2] * c->unit);
    if (photo(c)) { const double far = c->at.c[2] - p[2] * c->unit; return dadd(c->ways.p[3], dmul(sight(c, p), far)); }
    D3 a = dmul(way(c, 0), (p[0] - c->at.c[0]) * c->unit), b = dmul(way(c, 1), (c->at.c[1] - p[1]) * c->unit), d = dmul(way(c, 2), (p[2] - c->at.c[2]) * c->unit);
    return dadd(dadd(a, b), d);
}
/// The same under upright=True, with its depth: as far as it says before the middle plane, and still under its pixel.
static D3 deep_placed(Star *s, const RClay *c, const double *p, const char *what) {
    if (!upright(c)) return placed(c, p);
    if (!photo(c)) {
        const double q[3] = {p[0], p[1], c->at.c[2]}; const D3 on = placed(c, q), n = c->ways.p[3];
        return dadd(on, dmul(way(c, 2), ((p[2] - c->at.c[2]) * c->unit - ddot(on, n)) / ddot(way(c, 2), n)));
    }
    const size_t k = middle(c); const D3 to = sight(c, p); const double from = c->ways.p[3].c[k];
    if (!(fabs(to.c[k]) > .15)) { star_fail(s, "%s: from there nobody sees how deep the middle plane is: this photograph is no side view, leave upright= out", what); return (D3){0}; }
    return dadd(c->ways.p[3], dmul(to, ((from < 0. ? -p[2] : p[2]) * c->unit - from) / to.c[k]));
}
// ---- the photographs whose cameras match found by points
/// What is kept of a photograph: NULL told.
const Json *call_photo(Star *s, Text name) {
    const Text t = store(s)->help->photos;
    Json *all = NEW(Json, (Json){0}); JsonWrong w; Text there = {0};
    if (!t.n) { star_fail(s, "no photograph's camera is known: match with reference=.. and points=.. by name finds it and keeps it in art.photos.json (art_spec topic photo)"); return NULL; }
    if (!json_read(store(s)->m, t.p, t.n, all, &w) || all->kind != JSON_OBJECT) { star_fail(s, "art.photos.json cannot be read: %s", all->kind == JSON_OBJECT ? "it is spoilt" : "it is no object"); return NULL; }
    for (size_t i = 0; i < all->n; i++) {
        const JsonPair *p = &all->pairs[i];
        if (p->len == name.n && !memcmp(p->key, name.p, name.n) && p->is.kind == JSON_OBJECT) return &p->is;
        there = recipe_words(call_say(s, "%.*s%s%.*s", (int)there.n, there.n ? there.p : "", i ? ", " : "", (int)p->len, p->key));
    }
    star_fail(s, "no photograph %q in art.photos.json; there are %t", name, there);
    return NULL;
}
static bool kept_v3(const Json *j, D3 *out) {
    for (size_t k = 0; k < 3; k++) if (j->kind != JSON_LIST || j->n != 3 || !json_f64(json_at(j, k), &out->c[k]) || !(fabs(out->c[k]) < 1e6)) return false;
    return true;
}
/// The clay's camera of what is kept; its points are found again by the photograph's name, which `at` is too small for: they lie behind the ways.
void call_photo_eye(Star *s, const Json *j, RClay *c) {
    static const char *const WAYS[] = {"right", "up", "back", "from"};
    double f, away, mid[2]; bool ok = json_f64(json_get(j, "f"), &f) && f > 1. && f < 1e9 && json_f64(json_get(j, "away"), &away) && away > 1e-6 && away < 1e6;
    for (size_t k = 0; k < 2 && ok; k++) ok = json_f64(json_at(json_get(j, "c"), k), &mid[k]) && fabs(mid[k]) < 1e6;
    for (size_t k = 0; k < 4 && ok; k++) { D3 v; ok = kept_v3(json_get(j, WAYS[k]), &v) && (k == 3 || fabs(dlen(v) - 1.) < 1e-3); if (ok) ADD(c->ways, v); }
    if (!ok) { star_fail(s, "art.photos.json has no camera of this photograph: match with points=.. finds it again"); return; }
    ADD(c->ways, d3(f, json_is(json_get(j, "mid"), "y") ? 1. : 0., 0.));
    c->seen = true;
    c->at = d3(mid[0], mid[1], away);
    c->unit = away / f;
}
/// The points named in the photograph this clay is seen by, or NULL.
static const Json *points_of(Star *s, const RClay *c) {
    const CallStore *in = store(s);
    // The photograph of this camera: its name is not kept in the clay, its lens's place is.
    Json *all = NEW(Json, (Json){0}); JsonWrong w; D3 at;
    if (photo(c) && in->help->photos.n && json_read(in->m, in->help->photos.p, in->help->photos.n, all, &w) && all->kind == JSON_OBJECT)
        for (size_t i = 0; i < all->n; i++) if (kept_v3(json_get(&all->pairs[i].is, "from"), &at) && !memcmp(&at, &c->ways.p[3], sizeof at)) return json_get(&all->pairs[i].is, "points");
    return NULL;
}
/// Where a point that was named in the photographs lies: of the one this clay is seen by. False: told, or `name` is none.
static bool named(Star *s, const RClay *c, Text name, const char *what, D3 *out) {
    const Json *points = points_of(s, c); Text there = {0};
    if (!points) { star_fail(s, "%s: %q is a point's name, which clay has when it is seen by a photograph: solid.clay(seen=\"photo:..\")", what, name); return false; }
    if (kept_v3(json_get_n(points, name.p, name.n), out)) return true;
    for (size_t i = 0; points->kind == JSON_OBJECT && i < points->n; i++) there = recipe_words(call_say(s, "%.*s%s%.*s", (int)there.n, there.n ? there.p : "", i ? ", " : "", (int)points->pairs[i].len, points->pairs[i].key));
    star_fail(s, "%s: no point %q was named in the photographs; there are %t", what, name, there);
    return false;
}
/// How deep a place is that says so by a word: as a point that has a name, or "mid", on the middle plane; and so many pixels nearer or farther: "mid+40".
static double deep_as(Star *s, const RClay *c, Text word, const double *p, const char *what) {
    D3 at; double more = 0.;
    const Json *points = points_of(s, c);
    // A name may itself have such an end.
    if (!points || json_get_n(points, word.p, word.n)->kind == JSON_NULL) for (size_t i = word.n; i-- > 1;) if (word.p[i] == '+' || word.p[i] == '-') {
        double x = 0., place_ = 1.; bool dot_ = false, ok = i + 1 < word.n && word.n - i < 14;
        for (size_t k = i + 1; k < word.n && ok; k++) if (word.p[k] != ' ' || k > i + 1) {
            if (word.p[k] == '.' && !dot_) dot_ = true;
            else if (word.p[k] < '0' || word.p[k] > '9') ok = false;
            else { x = x * 10. + (word.p[k] - '0'); if (dot_) place_ *= 10.; }
        }
        if (ok) { more = (word.p[i] == '-' ? -x : x) / place_; word.n = i; while (word.n > 1 && word.p[word.n - 1] == ' ') word.n--; }
        break;
    }
    if (recipe_is(word, "mid")) {
        const D3 to = sight(c, p); const size_t k = middle(c); const double by = -c->ways.p[3].c[k] / (fabs(to.c[k]) > 1e-12 ? to.c[k] : 1e-12);
        if (!(fabs(to.c[k]) > .15) || !(by > 0.) || fabs(by / c->at.c[2] - 1.) > .9) { star_fail(s, "%s: from there nobody sees how deep the middle plane is: say the depth in pixels, or the name of a point as deep", what); return 0.; }
        return (c->at.c[2] - by) / c->unit + more;
    }
    if (!named(s, c, word, what, &at)) return 0.;
    return (c->at.c[2] - ddot(dsub(c->ways.p[3], at), c->ways.p[2])) / c->unit + more;
}

/// Numbers of one item, as many as there are; `least_` to `most_`. 0: told.
static size_t row_of(Star *s, const RClay *c, Val v, const char *what, const char *like, size_t least_, size_t most_, double *out) {
    const Val *p; size_t n = 0;
    bool list = v.kind == V_TUPLE || v.kind == V_LIST;
    if (!list || !star_items(s, v, &p, &n) || n < least_ || n > most_) { star_fail(s, "%s should be %s, not `%v`", what, like, v); return 0; }
    // Of a photograph the third may be a word.
    for (size_t i = 0; i < n && i < most_; i++) out[i] = c && i == 2 && photo(c) && is_text(p[i]) ? deep_as(s, c, said(p[i]), out, what) : num(s, p[i], what);
    return BAD ? 0 : n;
}
static size_t row(Star *s, Val v, const char *what, const char *like, size_t least_, size_t most_, double *out) { return row_of(s, NULL, v, what, like, least_, most_, out); }
/// One place, with the numbers behind it (`more` at most) where it takes some: written out, or a point's name alone. `flat`: with no depth it is only a pixel.
static size_t spot(Star *s, const RClay *c, Val v, const char *what, const char *like, size_t least_, size_t most_, bool flat, double *x, D3 *at) {
    const Val *p; size_t n = 0;
    if (c->seen && photo(c) && is_text(v) && least_ <= 3) { x[2] = 0.; return named(s, c, said(v), what, at) ? 3 : 0; }
    // A name in the place of x, y and depth: ("ear_l", 12).
    if (photo(c) && (v.kind == V_TUPLE || v.kind == V_LIST) && star_items(s, v, &p, &n) && n && is_text(p[0])) {
        if (n + 2 < least_ || n + 2 > most_) { star_fail(s, "%s should be %s, or a point's name in the place of (x, y, depth), not `%v`", what, like, v); return 0; }
        if (!named(s, c, said(p[0]), what, at)) return 0;
        for (size_t i = 1; i < n; i++) x[i + 2] = num(s, p[i], what);
        return BAD ? 0 : n + 2;
    }
    n = row_of(s, c, v, what, like, least_, most_, x);
    // A word for its depth has said it from the middle already.
    const bool word = photo(c) && n > 2 && star_items(s, v, &p, &n) && is_text(p[2]);
    *at = BAD ? (D3){0} : flat || word ? placed(c, x) : deep_placed(s, c, x, what);
    return n;
}
static bool has_no_depth(Star *s, Val v) { const Val *p; size_t n = 0; return (v.kind == V_TUPLE || v.kind == V_LIST) && star_items(s, v, &p, &n) && n == 2; }
static D3s spots(Star *s, const RClay *c, Val v, const char *what, bool *flat) {
    D3s o = {0}; const Val *p; size_t n = 0;
    if (!star_a_list(s, v, what, &p, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) {
        double x[3] = {0., 0., 0.};
        D3 at = {0};
        size_t got_ = spot(s, c, p[i], what, c->seen ? "places (x, y) or (x, y, depth)" : "places (x, y, z)", c->seen ? 2 : 3, 3, flat && has_no_depth(s, p[i]), x, &at);
        if (got_ == 2 && flat) *flat = true;
        ADD(o, at);
    }
    return o;
}
static D3 one_spot(Bound *b, const RClay *c, const char *n) {
    double x[3] = {0., 0., 0.};
    D3 at = {0};
    spot(b->s, c, got(b, n), call_what(b, n), c->seen ? "a place (x, y) or (x, y, depth)" : "a place (x, y, z)", c->seen ? 2 : 3, 3, false, x, &at);
    return at;
}
/// A number, or two it lies between.
static RD2Opt ranged(Bound *b, const RClay *c, const char *n, double lo, double hi, double unit, double least_) {
    (void)c;
    Star *s = b->s; double z[2] = {lo, hi};
    if (has(b, n)) { Val v = got(b, n); if (numeric(v)) z[0] = z[1] = num(s, v, call_what(b, n)); else row(s, v, call_what(b, n), "a number or two it lies between", 2, 2, z); }
    if (!BAD && !(z[0] > least_ && z[1] > least_)) star_fail(s, "%s should be above %g, is (%g, %g)", call_what(b, n), least_, z[0], z[1]);
    return (RD2Opt){true, {{z[0] * unit, z[1] * unit}}};
}
/// mark=, which all that put something on take, and join= and cut=.
static void common(Bound *b, const RClay *c, RClayStep *o, bool joins, bool cuts) {
    Star *s = b->s;
    if (joins && has(b, "join")) { double j = real(b, "join", 0.); if (!(j >= 0.)) star_fail(s, "%s is how wide it melts in, 0 or more, not %g", call_what(b, "join"), j); o->join = (RRealOpt){true, j * c->unit}; }
    if (cuts && flag(b, "cut", false)) o->how = 1;
    if (has(b, "mark")) {
        o->mark = text(b, "mark", "");
        RTexts *all = &store(s)->marks; bool there = !o->mark.n;
        for (size_t i = 0; i < all->n; i++) there = there || recipe_alike(all->p[i], o->mark);
        if (!there) ADD(*all, o->mark);
        size_t many = 0;
        for (size_t i = 0; i < c->steps.n; i++) { bool first = c->steps.p[i].mark.n && !recipe_alike(c->steps.p[i].mark, o->mark); for (size_t k = 0; k < i; k++) first = first && !recipe_alike(c->steps.p[k].mark, c->steps.p[i].mark); many += first; }
        if (many >= 12) star_fail(s, "one body has at most 12 marks: %q is one more", o->mark);
    }
}
/// What both= says: an axis its mirror image lies over the middle along, or a plane halfway between two places that are each other's image.
typedef struct { bool is; int axis; D3 at, n; } Mirror;
static D3 over(const Mirror *m, D3 p, bool way_) {
    if (m->axis >= 0) { p.c[m->axis] = -p.c[m->axis]; return p; }
    return dsub(p, dmul(m->n, 2. * ddot(way_ ? p : dsub(p, m->at), m->n)));
}
static Mirror mirror_of(Bound *b, const RClay *c) {
    Star *s = b->s; Val v = got(b, "both"); Mirror m = {.axis = -1}; const char *what = call_what(b, "both");
    if (!given(v) || (v.kind == V_BOOL && !v.i)) return m;
    m.is = true;
    if (v.kind == V_BOOL) { D3 to = way(c, 2); m.axis = !c->seen || photo(c) ? (int)middle(c) : fabs(to.c[0]) > 0.9 ? 0 : fabs(to.c[1]) > 0.9 ? 1 : fabs(to.c[2]) > 0.9 ? 2 : -1; }
    else if (is_text(v)) { for (int k = 0; k < 3; k++) if (recipe_is(said(v), (const char *const[]){"x", "y", "z"}[k])) m.axis = k; }
    else if (v.kind == V_TUPLE || v.kind == V_LIST) {
        D3s two = spots(s, c, v, what, NULL);
        if (BAD) return m;
        if (two.n != 2) { star_fail(s, "%s takes two places that are each other's mirror image, both eyes, not %i", what, (int64_t)two.n); return m; }
        const D3 d = dsub(two.p[1], two.p[0]);
        if (!(dlen(d) > 1e-9)) { star_fail(s, "%s: its two places are the same", what); return m; }
        m.n = dmul(d, 1. / dlen(d)); m.at = dmul(dadd(two.p[0], two.p[1]), .5);
        return m;
    }
    if (m.axis < 0) star_fail(s, "%s is True, \"x\", \"y\" or \"z\", which way its mirror image lies over the middle, or for a turned head two places that are each other's image: both=((x, y, depth), (x, y, depth))", what);
    return m;
}
/// Puts it in, and with `both` its mirror image too.
static Val put_in(Bound *b, const RClay *c, const RClayStep *o) {
    Star *s = b->s; const Mirror by = mirror_of(b, c);
    if (BAD) return WRONG_;
    if (!by.is) return done(s, c, o, 1);
    RClayStep two[2] = {*o, *o}; RClayStep *m = &two[1];
    D3s w = {0};
    for (size_t k = 0; k < 3; k++) ADD(w, over(&by, o->ways.n >= 3 ? o->ways.p[k] : way(c, k), true));
    if (o->ways.n == 4) ADD(w, over(&by, o->ways.p[3], false));
    m->ways = w;
    #define OVER(list) do { D3s l = {0}; for (size_t i = 0; i < o->list.n; i++) ADD(l, over(&by, o->list.p[i], false)); m->list = l; } while (0)
    OVER(at); OVER(more);
    #undef OVER
    // A turned section turns the other way.
    if (o->is == CLAY_IS_LIMB) { D3s l = {0}; for (size_t i = 0; i < o->by.n; i++) ADD(l, d3(o->by.p[i].c[0], o->by.p[i].c[1], -o->by.p[i].c[2])); m->by = l; }
    return done(s, c, two, 2);
}

Val call_clay(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "solid.clay", 0, "unit", "seen", "at", "tilt", "fine", "upright");
    static const char *const SEEN[] = {"front", "back", "left", "right", "top"};
    RClay c = {.unit = call_above(&b, "unit", 1.), .fine = has(&b, "fine") ? call_above(&b, "fine", 1.) : 0.};
    if (has(&b, "seen") && is_text(got(&b, "seen")) && said(got(&b, "seen")).n > 6 && !memcmp(said(got(&b, "seen")).p, "photo:", 6)) {
        Text t = said(got(&b, "seen"));
        const Json *j = call_photo(s, (Text){t.p + 6, t.n - 6});
        if (!j) return WRONG_;
        call_photo_eye(s, j, &c);
        if (has(&b, "at") || has(&b, "tilt") || has(&b, "unit")) star_fail(s, "solid.clay() `at`, `tilt` and `unit` are the photograph's own here: places are its pixels");
    } else if (has(&b, "seen")) {
        Text t = call_one_of(&b, "seen", "front", SEEN, COUNT(SEEN));
        // Whoever faces -Y has its left at +X.
        D3 x = d3(1., 0., 0.), z = d3(0., 0., 1.);
        if (recipe_is(t, "back")) x = d3(-1., 0., 0.);
        if (recipe_is(t, "left")) x = d3(0., 1., 0.);
        if (recipe_is(t, "right")) x = d3(0., -1., 0.);
        if (recipe_is(t, "top")) z = d3(0., 1., 0.);
        D3 to = dcross(x, z);
        double a = real(&b, "tilt", 0.) * M_PI / 180.;
        // A camera that looks down a little sees up lean away from it.
        D3 up = dsub(dmul(z, cos(a)), dmul(to, sin(a))), near = dadd(dmul(to, cos(a)), dmul(z, sin(a)));
        c.seen = true;
        ADD(c.ways, x); ADD(c.ways, up); ADD(c.ways, near);
        double p[3] = {0., 0., 0.};
        if (has(&b, "at")) row(s, got(&b, "at"), "solid.clay() `at`", "(x, y) or (x, y, depth): the place on the picture that is (0, 0, 0)", 2, 3, p);
        c.at = d3(p[0], p[1], p[2]);
    } else if (has(&b, "at") || has(&b, "tilt")) star_fail(s, "solid.clay() `at` and `tilt` are of a picture: say which side it shows, seen=\"front\"");
    if (flag(&b, "upright", false) && !BAD) {
        // A word of the picture's three has its plane by itself; a photograph has it where match found it.
        if (!c.seen) STOP("solid.clay() `upright` is of a picture: depths count from the thing's middle plane however the camera was tilted; say which side it shows, seen=\"right\"");
        if (photo(&c)) c.ways.p[4].c[2] = 1.; else { D3 n = {0}; size_t k = 0; for (size_t i = 1; i < 3; i++) if (fabs(c.ways.p[2].c[i]) > fabs(c.ways.p[2].c[k])) k = i; n.c[k] = c.ways.p[2].c[k] < 0. ? -1. : 1.; ADD(c.ways, n); }
    }
    return done(s, &c, NULL, 0);
}
/// The clay it is, or becomes, from here on drawn on in the pixels of one of the pictures it was made from.
Val call_on_over(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "over", 1, "name");
    const Text name = text(&b, "name", "");
    if (BAD) return WRONG_;
    RClay c = clay_of(s, self);
    return call_hewn_eye(s, self.host->of, name, &c) ? done(s, &c, NULL, 0) : WRONG_;
}
Val call_on_ball(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "ball", 2, "at", "r", "rot", "join", "cut", "mark", "both");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_BALL}; Val v = got(&b, "r"); double r[3];
    ADD(o.at, one_spot(&b, &c, "at"));
    if (numeric(v)) r[0] = r[1] = r[2] = num(s, v, "ball() `r`"); else row(s, v, "ball() `r`", c.seen ? "a radius, or three: across, up, in depth" : "a radius, or three: x, y, z", 3, 3, r);
    if (!BAD && !(r[0] > 0. && r[1] > 0. && r[2] > 0.)) star_fail(s, "ball() `r` should be above zero");
    const double by = o.at.n ? c.unit * nearer(&c, o.at.p[0]) : c.unit;
    ADD(o.by, d3(r[0] * by, r[1] * by, r[2] * by));
    o.ways = ways(s, &c);
    if (has(&b, "rot")) {
        // One number turns it in the picture, three about its own ways.
        Val t = got(&b, "rot"); double a[3] = {0., 0., 0.}; D3 w[3];
        if (numeric(t)) a[2] = num(s, t, "ball() `rot`"); else row(s, t, "ball() `rot`", "degrees, or three: about right, up and depth", 3, 3, a);
        for (size_t k = 0; k < 3; k++) w[k] = way(&c, k);
        for (size_t k = 0; k < 3; k++) { double cs = cos(a[k] * M_PI / 180.), sn = sin(a[k] * M_PI / 180.); size_t i = (k + 1) % 3, j = (k + 2) % 3; D3 p = dadd(dmul(w[i], cs), dmul(w[j], sn)), q = dsub(dmul(w[j], cs), dmul(w[i], sn)); w[i] = p; w[j] = q; }
        o.ways = (D3s){0};
        for (size_t k = 0; k < 3; k++) ADD(o.ways, w[k]);
    }
    common(&b, &c, &o, true, true);
    return BAD ? WRONG_ : put_in(&b, &c, &o);
}
Val call_on_limb(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "limb", 1, "pts", "join", "cut", "mark", "both", "up", "strands", "deep", "seed");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_LIMB}; const Val *p; size_t n = 0;
    if (!star_items(s, got(&b, "pts"), &p, &n)) return WRONG_;
    if (n < 2) STOP("limb() takes two places or more, each with how thick it is there: [(x, y, z, r), ..]");
    for (size_t i = 0; i < n && !BAD; i++) {
        double x[6] = {0.};
        D3 at = {0};
        size_t k = spot(s, &c, p[i], "limb() `pts`", c.seen ? "(x, y, depth, r) or (x, y, depth, r across, r in depth, degrees turned)" : "(x, y, z, r) or (x, y, z, r across, r towards up=, degrees turned)", 4, 6, false, x, &at);
        if (k == 4) x[4] = x[3];
        if (!BAD && !(x[3] > 0. && x[4] > 0.)) star_fail(s, "limb() place %i is %g thick: above zero", (int64_t)i + 1, least(x[3], x[4]));
        const double by = c.unit * nearer(&c, at);
        ADD(o.at, at); ADD(o.by, d3(x[3] * by, x[4] * by, x[5]));
    }
    for (size_t i = 1; i < o.at.n && !BAD; i++) if (dlen(dsub(o.at.p[i], o.at.p[i - 1])) < 1e-9) star_fail(s, "limb() places %i and %i are the same", (int64_t)i, (int64_t)i + 1);
    o.ways = ways(s, &c);
    if (has(&b, "up")) { D3 up = three(&b, "up", d3(0., 0., 1.)); if (!(dlen(up) > 0.)) star_fail(s, "limb() `up` is no way"); o.ways = (D3s){0}; ADD(o.ways, way(&c, 0)); ADD(o.ways, way(&c, 1)); ADD(o.ways, dmul(up, 1. / most(dlen(up), 1e-30))); }
    o.strands = has(&b, "strands") ? count(&b, "strands", 0, 2) : 0; if (o.strands > 400) star_fail(s, "limb() `strands` are 400 at most");
    if (has(&b, "deep")) o.deep = call_above(&b, "deep", 1.) * c.unit;
    o.seed = call_seeded(&b);
    common(&b, &c, &o, true, true);
    return BAD ? WRONG_ : put_in(&b, &c, &o);
}
Val call_on_flap(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "flap", 2, "outline", "t", "bulge", "join", "cut", "mark", "both");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_FLAP, .thick = call_above(&b, "t", 1.) * c.unit};
    o.at = spots(s, &c, got(&b, "outline"), "flap() `outline`", NULL);
    if (!BAD && (o.at.n < 3 || o.at.n > 200)) star_fail(s, "flap() `outline` takes 3 to 200 places round it");
    if (has(&b, "bulge")) o.more = spots(s, &c, got(&b, "bulge"), "flap() `bulge`", NULL);
    o.ways = ways(s, &c);
    // Without a picture it lies the way its outline does.
    if (!c.seen && !BAD) {
        D3 n = {0}, x;
        for (size_t i = 0; i < o.at.n; i++) n = dadd(n, dcross(dsub(o.at.p[i], o.at.p[0]), dsub(o.at.p[(i + 1) % o.at.n], o.at.p[0])));
        if (!(dlen(n) > 0.)) STOP("flap() `outline` has no inside: its places lie on one line");
        n = dmul(n, 1. / dlen(n)); x = dcross(fabs(n.c[2]) < 0.9 ? d3(0., 0., 1.) : d3(0., 1., 0.), n); x = dmul(x, 1. / dlen(x));
        o.ways = (D3s){0}; ADD(o.ways, x); ADD(o.ways, dcross(n, x)); ADD(o.ways, n);
    }
    common(&b, &c, &o, true, true);
    // Thinner than the points of a clay whose `fine` is said stand apart it is there in places and in others not: a comb.
    if (!BAD && c.fine > 0. && !o.how && o.thick < 0.9 * c.fine)
        ADD(store(s)->recipe.warnings, (RWarning){here(s), recipe_words(call_say(s, "flap() is %.3g m thick, and solid.clay(fine=%g) sets points %g m apart: it comes out as a comb, full of holes", o.thick, c.fine, c.fine)),
            recipe_words(call_say(s, "t=%.3g, or fine=%.2g", ceil(1.5 * c.fine / c.unit * 1e3 - 1e-6) / 1e3, o.thick / 1.5))});
    return BAD ? WRONG_ : put_in(&b, &c, &o);
}
// ---- where a body went that is melded in: far off it is lost, and no picture says so
typedef struct { D3 lo, hi; bool any; } Taking;
static void room_in(Taking *r, D3 p, double by) { for (size_t k = 0; k < 3; k++) { r->lo.c[k] = r->any ? least(r->lo.c[k], p.c[k] - by) : p.c[k] - by; r->hi.c[k] = r->any ? most(r->hi.c[k], p.c[k] + by) : p.c[k] + by; } r->any = true; }
/// About how much room clay takes, by its places; false where that is not known before it is made.
static bool room_of(Star *s, const RClay *c, const Xf *lies, int deep, Taking *out);
static bool shape_room(Star *s, const RShape *of, const Xf *lies, int deep, Taking *out) {
    const RShape *o = of; Xf on = *lies; D3 at[2];
    while (o->is == SHAPE_SOLID && o->solid->is == SOLID_MOVED) { on = xf_after(&on, &o->solid->moved.xf); o = &o->solid->moved.of; }
    if (o->is == SHAPE_SOLID && o->solid->is == SOLID_MODEL && o->solid->model->is == OP_CLAY) return deep < 4 && room_of(s, &o->solid->model->clay, &on, deep + 1, out);
    // Others only where they are made in no time.
    if (o->is == SHAPE_MESH) { for (size_t i = 0; i < o->mesh.positions.n; i++) { V3 p = xf_point(&on, o->mesh.positions.p[i]); room_in(out, d3((double)p.c[0], (double)p.c[1], (double)p.c[2]), 0.); } return out->any; }
    if (o->is == SHAPE_SOLID || !store(s)->help->bounds || !store(s)->help->bounds(s, o, at)) return false;
    for (int i = 0; i < 8; i++) { V3 p = xf_point(&on, v3((float)at[i & 1].c[0], (float)at[i >> 1 & 1].c[1], (float)at[i >> 2].c[2])); room_in(out, d3((double)p.c[0], (double)p.c[1], (double)p.c[2]), 0.); }
    return true;
}
static bool room_of(Star *s, const RClay *c, const Xf *lies, int deep, Taking *out) {
    const double by = cbrt(fabs(xf_size(lies)));
    for (size_t i = 0; i < c->steps.n; i++) {
        const RClayStep *o = &c->steps.p[i];
        if (o->how) continue;
        if (o->is == CLAY_IS_MELD) { for (size_t k = 0; k < o->of.n; k++) if (!shape_room(s, &o->of.p[k], lies, deep, out)) return false; }
        else if (o->is <= CLAY_IS_FLAP) for (size_t k = 0; k < o->at.n; k++) {
            const V3 p = xf_point(lies, v3((float)o->at.p[k].c[0], (float)o->at.p[k].c[1], (float)o->at.p[k].c[2]));
            const double r = o->is == CLAY_IS_FLAP ? o->thick : most(o->by.p[k].c[0], o->is == CLAY_IS_BALL ? most(o->by.p[k].c[1], o->by.p[k].c[2]) : o->by.p[k].c[1]);
            room_in(out, d3((double)p.c[0], (double)p.c[1], (double)p.c[2]), r * by);
        }
    }
    return out->any;
}
static void apart(Star *s, const RClay *c, const RClayStep *o, bool at) {
    Taking rest = {0}; const Xf none = xf_none();
    if (!c->steps.n || o->how == 2 || !room_of(s, c, &none, 0, &rest)) return;
    for (size_t i = 0; i < o->of.n; i++) {
        Taking r = {0}; double off = 0.;
        if (!shape_room(s, &o->of.p[i], &none, 0, &r)) continue;
        for (size_t k = 0; k < 3; k++) { const double d = most(0., most(r.lo.c[k] - rest.hi.c[k], rest.lo.c[k] - r.hi.c[k])); off += d * d; }
        off = sqrt(off);
        if (off <= most(o->join.is ? o->join.v : 0., 0.01 * dlen(dsub(rest.hi, rest.lo)))) { room_in(&rest, r.lo, 0.); room_in(&rest, r.hi, 0.); continue; }
        #define P(p) p.c[0], p.c[1], p.c[2]
        ADD(store(s)->recipe.warnings, (RWarning){here(s), recipe_words(call_say(s, "meld() %s: the body lies %.3g m off all there is so far; it is from (%.3g, %.3g, %.3g) to (%.3g, %.3g, %.3g) m, the rest from (%.3g, %.3g, %.3g) to (%.3g, %.3g, %.3g)",
            o->how ? "cuts nothing" : "touches nothing", off, P(r.lo), P(r.hi), P(rest.lo), P(rest.hi))),
            recipe_words(c->seen && at ? "`at` is a place of this clay's picture, (x, y, depth) in its pixels; a place in metres: meld(body.move((x, y, z)))" : "`at` moves it")});
        #undef P
        return;
    }
}
Val call_on_meld(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "meld", 1, "of", "at", "rot", "m", "join", "cut", "keep", "mark");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_MELD, .of = call_some(s, got(&b, "of"), "meld() `of`")};
    // `at` as places are written in this clay; `rot` about the solid's own (0, 0, 0).
    Xf xf, none = xf_none();
    if (has(&b, "m")) xf = call_place(&b); else { D3 rot = three(&b, "rot", (D3){0}); xf = xf_at(has(&b, "at") ? one_spot(&b, &c, "at") : (D3){0}, rot); }
    common(&b, &c, &o, true, true);
    if (flag(&b, "keep", false)) o.how = 2;
    if (BAD) return WRONG_;
    if (!recipe_same(recipe_way_Xf(), &xf, &none)) for (size_t i = 0; i < o.of.n; i++) o.of.p[i] = solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {o.of.p[i], xf}});
    apart(s, &c, &o, has(&b, "at"));
    return done(s, &c, &o, 1);
}
// What is narrower than the points stand apart comes out as blocks, and nothing else would tell.
static void shows(Star *s, const RClay *c, const char *what, double narrow) {
    if (!BAD && c->fine > 0. && narrow < 0.9 * c->fine)
        star_fail(s, "%s %g m to each side at its narrowest, and solid.clay(fine=%g) sets points %g m apart: it would come out as blocks. fine=%g shows it; without fine= it is chosen for the narrowest stroke", what, narrow, c->fine, c->fine, most(floor(narrow / 1.8 * 1e5) / 1e5, 1e-5));
}
/// draw() and swell(): lines on the skin, thin ones or broad soft forms.
static Val drawn(Bound *b, Val self, bool soft) {
    Star *s = b->s; RClay c = clay_of(s, self); const Val *p; size_t n = 0; const double taper = call_share(b, "taper", soft ? 0.35 : 0.5); const char *me = soft ? "swell()" : "draw()";
    if (!star_items(s, got(b, "lines"), &p, &n)) return WRONG_;
    if (!n) STOP("%s takes places a line goes through, or a list of (wide, high, places)", me);
    bool one = false;
    { const Val *q; size_t m = 0; if ((p[0].kind == V_TUPLE || p[0].kind == V_LIST) && star_items(s, p[0], &q, &m) && m && numeric(q[0]) && !(m >= 3 && !numeric(q[2]) && !is_text(q[2]))) one = true; }
    // One of them alone, not in a list.
    if (n >= 3 && numeric(p[0]) && !numeric(p[2])) one = true;
    Val whole = got(b, "lines"); const Val *l = one ? &whole : p; Val out = self;
    RClayStep base = {.is = soft ? CLAY_IS_SWELL : CLAY_IS_DRAW, .taper = taper, .ways = ways(s, &c)};
    common(b, &c, &base, false, false);
    for (size_t i = 0; i < (one ? 1 : n) && !BAD; i++) {
        RClayStep o = base; double w = 0., h = 0.; Val at = l[i], side = {0}; const Val *q; size_t m = 0; bool flat = false, deep = false;
        if (!star_items(s, at, &q, &m)) return WRONG_;
        if (m > 3 && numeric(q[0]) && !numeric(q[2]) && !soft) STOP("draw() line %i has %i items, not (wide, high, places): a step, one side of a line higher, is swell()", (int64_t)i + 1, (int64_t)m);
        if ((m == 3 || m == 4) && numeric(q[0]) && !numeric(q[2])) { if (m == 4) side = q[3]; w = num(s, q[0], soft ? "swell() wide" : "draw() wide"); h = num(s, q[1], soft ? "swell() high" : "draw() high"); at = q[2]; }
        else { if (!has(b, "wide") || !has(b, "high")) STOP(soft ? "swell() takes [(wide, high, places), ..]: how far to each side it fades out, how high its middle stands, below 0 for a hollow, and where it runs; a fourth, a place beside the line, makes a step of it whose higher side that is" : "draw() needs how wide a line is to each side and how high it stands out, below 0 for a groove: draw(places, wide=.004, high=-.002)"); }
        if (has(b, "wide")) { double x = real(b, "wide", 0.); if (!(w > 0.)) w = x; }
        if (has(b, "high")) { double x = real(b, "high", 0.); if (h == 0.) h = x; }
        if (!BAD && !(w > 0.)) star_fail(s, "%s `wide` should be above zero, is %g", me, w);
        if (!BAD && fabs(h) > w * 0.9) star_fail(s, "%s line %i is %g wide to each side and %g high: at most 0.9 of its width; a limb() stands out farther", me, (int64_t)i + 1, w, h);
        shows(s, &c, soft ? "swell() is" : "draw() is", w * c.unit);
        o.at = spots(s, &c, at, soft ? "swell() places" : "draw() places", &flat);
        if (!BAD && !o.at.n) star_fail(s, "%s line %i has no places", me, (int64_t)i + 1);
        o.cast = flat;
        if (soft && m == 4) {
            const D3s to = spots(s, &c, star_tuple(s, &side, 1), "swell(): the place on a step's higher side", &deep);
            if (BAD) return WRONG_;
            // A place is found as the line is: with its depth said, or as it is seen.
            if (deep != flat) STOP("swell() line %i has %s, and the place on its higher side %s: write both alike", (int64_t)i + 1, flat ? "places (x, y)" : "depths", deep ? "is (x, y)" : "has a depth");
            o.more = to;
        }
        o.wide = (RD2Opt){true, {{w * c.unit, w * c.unit}}}; o.high = (RD2Opt){true, {{h * c.unit, h * c.unit}}};
        o.n = (uint32_t)i + 1;
        if (BAD) return WRONG_;
        out = put_in(b, &c, &o);
        if (BAD) return WRONG_;
        c = ((const RShape *)out.host->of)->solid->model->clay;
    }
    return BAD ? WRONG_ : out;
}
Val call_on_draw(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "draw", 1, "lines", "wide", "high", "taper", "mark", "both");
    return drawn(&b, self, false);
}
Val call_on_swell(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "swell", 1, "lines", "wide", "high", "taper", "mark", "both");
    return drawn(&b, self, true);
}
static Val strewn(Bound *b, Val self, bool tufts) {
    Star *s = b->s; RClay c = clay_of(s, self); RClayStep o = {.is = tufts ? CLAY_IS_TUFTS : CLAY_IS_STROKES}; const Val *p; size_t n = 0;
    double u = c.unit; Val l = got(b, "long");
    o.wide = ranged(b, &c, "wide", 0., 0., u, 0.); o.high = ranged(b, &c, "high", 0., 0., u, tufts ? 0. : -1e30);
    // Pits: 0, or 0 to 0.
    const Val *two; size_t both = 0;
    if (!tufts && !numeric(l) && has(b, "long") && (!star_items(s, l, &two, &both) || both != 2 || !numeric(two[0]) || !numeric(two[1]) || num(s, two[0], "long") != 0. || num(s, two[1], "long") != 0.)) both = 0;
    if (both || (numeric(l) && !tufts && num(s, l, "long") == 0.)) o.long_ = (RD2Opt){true, {{0., 0.}}}; else o.long_ = ranged(b, &c, "long", 0., 0., u, 0.);
    if (!BAD && !tufts && most(fabs(o.high.v.c[0]), fabs(o.high.v.c[1])) > 0.9 * least(o.wide.v.c[0], o.wide.v.c[1])) star_fail(s, "strokes() up to %g high or deep and as narrow as %g to each side: at most 0.9 of the narrowest; tufts() stand out", most(fabs(o.high.v.c[0]), fabs(o.high.v.c[1])) / u, least(o.wide.v.c[0], o.wide.v.c[1]) / u);
    shows(s, &c, tufts ? "tufts() are" : "strokes() are", least(o.wide.v.c[0], o.wide.v.c[1]));
    if (has(b, "n")) { double many = real(b, "n", 1.); if (!among(many, 1., 400000.) || floor(many) != many) star_fail(s, "%s should be a whole number from 1 to 400000, not %g", call_what(b, "n"), many); else o.n = (uint32_t)many; }
    // On a picture down is more, as for places.
    #define WAY(y) (c.seen ? dsub(dadd(dmul(way(&c, 0), y[0]), dmul(way(&c, 2), y[2])), dmul(way(&c, 1), y[1])) : d3(y[0], y[1], y[2]))
    if (has(b, "along")) {
        Val a = got(b, "along"); double z[3];
        if (call_tried(s, a, z, 3)) { ADD(o.at, d3(0., 0., 0.)); ADD(o.by, WAY(z)); }
        else {
            if (!star_a_list(s, a, call_what(b, "along"), &p, &n)) return WRONG_;
            for (size_t i = 0; i < n && !BAD; i++) {
                const Val *q; size_t m = 0;
                if (!star_a_list(s, p[i], call_what(b, "along"), &q, &m)) return WRONG_;
                if (m != 2) STOP("%s is one way (x, y, z), or [(place, way or the place it goes to), ..] with ways as places are written", call_what(b, "along"));
                double x[3] = {0.}, y[3] = {0.};
                D3 at = {0};
                spot(s, &c, q[0], "along: a place", "(x, y, z)", c.seen ? 2 : 3, 3, false, x, &at);
                size_t k = row(s, q[1], "along: a way", "(x, y, z)", c.seen ? 2 : 3, 3, y);
                (void)k;
                D3 to = WAY(y);
                if (!BAD && !(dlen(to) > 0.)) star_fail(s, "along: way %i is none", (int64_t)i + 1);
                ADD(o.at, at); ADD(o.by, to);
            }
        }
    }
    o.spread = real_from(b, "spread", 20., 0., 180.); o.curl = real(b, "curl", 0.); o.patchy = call_share(b, "patchy", 0.); o.seed = call_seeded(b);
    if (has(b, "within")) {
        bool flat = false;
        D3s w = spots(s, &c, got(b, "within"), call_what(b, "within"), &flat);
        if (!BAD && w.n != 2) star_fail(s, "%s is two corners of a box", call_what(b, "within"));
        if (!BAD) {
            D3 lo, hi;
            for (size_t k = 0; k < 3; k++) { lo.c[k] = least(w.p[0].c[k], w.p[1].c[k]); hi.c[k] = most(w.p[0].c[k], w.p[1].c[k]); if (c.seen && fabs(way(&c, 2).c[k]) > 0.9 && (hi.c[k] - lo.c[k] < 1e-9 || (flat && photo(&c)))) { lo.c[k] = -1e6; hi.c[k] = 1e6; } }
            ADD(o.within, lo); ADD(o.within, hi);
        }
    }
    if (has(b, "where")) ADD(o.where, call_on_skin(s, got(b, "where"), call_what(b, "where")));
    if (tufts) { o.lift = real_from(b, "lift", 0.25, 0., 2.); o.strands = has(b, "strands") ? count(b, "strands", 0, 2) : 0; if (o.strands > 400) star_fail(s, "tufts() `strands` are 400 at most"); if (has(b, "deep")) o.deep = call_above(b, "deep", 1.) * u; }
    common(b, &c, &o, tufts, false);
    return BAD ? WRONG_ : done(s, &c, &o, 1);
}
Val call_on_strokes(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "strokes", 3, "wide", "high", "long", "n", "along", "spread", "curl", "patchy", "within", "where", "seed", "mark");
    return strewn(&b, self, false);
}
Val call_on_tufts(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "tufts", 3, "wide", "high", "long", "n", "along", "spread", "curl", "patchy", "within", "where", "seed", "mark", "lift", "strands", "deep", "join");
    return strewn(&b, self, true);
}
/// soften() and pull() with both=: the mirror image of every place too, in one step, or the second would undo what the first held still. What is seen on
/// a picture is looked for there as in a mirror: its plane stands in `within`, and 2 in `more`.
static Val moving(Bound *b, const RClay *c, RClayStep *o) {
    Star *s = b->s; const Mirror by = mirror_of(b, c); const size_t n = o->at.n; const bool pull = o->is == CLAY_IS_PULL;
    if (BAD) return WRONG_;
    if (by.is) for (size_t i = 0; i < n; i++) {
        const D3 at = over(&by, o->at.p[i], false); const bool flat = o->cast && o->more.p[i].c[0] > 0.;
        if (!flat && dlen(dsub(at, o->at.p[i])) < 1e-6) continue;
        ADD(o->at, at); ADD(o->by, pull ? over(&by, o->by.p[i], false) : o->by.p[i]); ADD(o->more, d3(flat ? 2. : 0., 0., 0.));
    }
    if (o->cast) o->ways = ways(s, c); else o->more = (D3s){0};
    if (by.is && o->cast) { D3 n_ = by.n; if (by.axis >= 0) n_.c[by.axis] = 1.; ADD(o->within, by.at); ADD(o->within, n_); }
    return done(s, c, o, 1);
}
Val call_on_soften(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "soften", 1, "at", "by", "both");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_SOFTEN}; const Val *p; size_t n = 0; const double by = has(&b, "by") ? call_above(&b, "by", 1.) * c.unit : 0.;
    if (!star_items(s, got(&b, "at"), &p, &n)) return WRONG_;
    if (!n) STOP("soften() takes places with how far round each: [(x, y, z, r), ..]");
    for (size_t i = 0; i < n && !BAD; i++) {
        double x[4] = {0.}; D3 at = {0}; const Val *q; size_t m = 0;
        // (x, y, r): on the skin seen there.
        const bool flat = c.seen && (p[i].kind == V_TUPLE || p[i].kind == V_LIST) && star_items(s, p[i], &q, &m) && m == 3 && !is_text(q[0]);
        if (flat) { row(s, p[i], "soften() `at`", "(x, y, r)", 3, 3, x); x[3] = x[2]; x[2] = 0.; at = placed(&c, x); }
        else spot(s, &c, p[i], "soften() `at`", c.seen ? "(x, y, r) or (x, y, depth, r)" : "(x, y, z, r)", 4, 4, false, x, &at);
        if (!BAD && !(x[3] > 0.)) star_fail(s, "soften() place %i reaches %g: above zero", (int64_t)i + 1, x[3]);
        const double r = x[3] * c.unit * nearer(&c, at);
        ADD(o.at, at); ADD(o.by, d3(r, by > 0. ? by : r / 3., 0.)); ADD(o.more, d3(flat, 0., 0.));
        o.cast |= flat;
    }
    return moving(&b, &c, &o);
}
Val call_on_pull(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "pull", 1, "pairs", "reach", "both");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_PULL, .reach = has(&b, "reach") ? call_above(&b, "reach", 1.) * c.unit : 0.}; const Val *p; size_t n = 0;
    if (!star_items(s, got(&b, "pairs"), &p, &n)) return WRONG_;
    if (!n || n > 1000) STOP("pull() takes 1 to 1000 pairs of places: [((x, y, z), (where it goes)), ..]; a pair of the same place holds it still");
    for (size_t i = 0; i < n && !BAD; i++) {
        bool flat = false;
        D3s two = spots(s, &c, p[i], "pull(): a pair", &flat);
        if (!BAD && two.n != 2) star_fail(s, "pull() pair %i has %i places, not 2", (int64_t)i + 1, (int64_t)two.n);
        if (BAD || !two.p) break;
        ADD(o.at, two.p[0]); ADD(o.by, two.p[1]); ADD(o.more, d3(flat, 0., 0.));
        o.cast |= flat;
    }
    return moving(&b, &c, &o);
}
/// set(): a part of a form, an eye, a paw, a leg, grown into what is there: on the skin at a place, looking to another, or by its joints.
Val call_on_set(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "set", 2, "part", "at", "to", "up", "size", "both");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_SET}; const Val v = got(&b, "part"), at = got(&b, "at");
    const RShape *body = held(v, &call_SOLID);
    const RForm *f = body ? call_part_of(body) : NULL;
    if (!f) STOP("set() `part` is a part of a form: solid.form(\"hound\", part=\"eye\"), or a nose, muzzle, ear, paw, hoof, foot, foreleg or hindleg; a whole body goes in by meld()");
    if (!given(at)) STOP("set() `at` is missing: where it goes");
    const char *part = call_ended(s, f->part);
    const double size = has(&b, "size") ? call_above(&b, "size", 1.) : 0.;
    if (rough_on_skin(part)) {
        const Text what = f->part;
        if (!has(&b, "to")) STOP("set() a %q takes `to`: %s", what, strcmp(part, "ear") ? "the nose, which its inner corner points to" : "where its tip is");
        // A pixel alone is found on the skin as it is seen.
        o.cast = c.seen && has_no_depth(s, at);
        double x[3] = {0.}; D3 on = {0};
        spot(s, &c, at, "set() `at`", c.seen ? "a place (x, y) or (x, y, depth)" : "a place (x, y, z)", c.seen ? 2 : 3, 3, o.cast, x, &on);
        ADD(o.at, on);
        o.n = o.cast && has_no_depth(s, got(&b, "to"));
        spot(s, &c, got(&b, "to"), "set() `to`", c.seen ? "a place (x, y) or (x, y, depth)" : "a place (x, y, z)", c.seen ? 2 : 3, 3, o.n, x, &on);
        ADD(o.more, on);
        if (has(&b, "up")) { const D3 up = one_spot(&b, &c, "up"); ADD(o.more, up); }
        o.thick = size * c.unit * (BAD ? 1. : nearer(&c, o.at.p[0]));
        ADD(o.of, *body);
        o.ways = ways(s, &c);
        return BAD ? WRONG_ : put_in(&b, &c, &o);
    }
    RForm on = *f; size_t most_; const size_t least_ = rough_joints(part, &most_);
    const Val *p = NULL; size_t n = 0;
    const bool many = (at.kind == V_LIST || at.kind == V_TUPLE) && star_items(s, at, &p, &n) && n && (p[0].kind == V_TUPLE || p[0].kind == V_LIST || (is_text(p[0]) && n > 1 && is_text(p[1])));
    if (many) on.pts = spots(s, &c, at, "set() `at`", NULL); else { const D3 a = one_spot(&b, &c, "at"); ADD(on.pts, a); }
    if (has(&b, "to")) { const D3 a = one_spot(&b, &c, "to"); ADD(on.pts, a); }
    if (BAD) return WRONG_;
    if (on.pts.n < least_ || on.pts.n > most_) {
        if (most_ > 2) STOP("set() a %q goes by its joints: at=[%s], 3 or 4 places, not %i", f->part, strcmp(part, "foreleg") ? "hip, knee, hock, toes" : "shoulder, elbow, wrist, toes", (int64_t)on.pts.n);
        const bool head = !strcmp(part, "nose") || !strcmp(part, "muzzle");
        STOP("set() a %q takes `at`, %s, and `to`, %s", f->part, head ? "where it leaves the brow" : "the joint over it", head ? "the tip of the nose" : "the end of its toes on the ground");
    }
    for (size_t i = 1; i < on.pts.n; i++) if (dlen(dsub(on.pts.p[i], on.pts.p[i - 1])) < 1e-6) STOP("set() places %i and %i are the same", (int64_t)i, (int64_t)i + 1);
    if (has(&b, "up")) { const D3 up = one_spot(&b, &c, "up"); on.up = dsub(up, on.pts.p[0]); if (!(dlen(on.up) > 1e-9)) STOP("set() `up` is a place over `at`"); }
    on.size = size * c.unit * nearer(&c, on.pts.p[0]);
    const Mirror by = mirror_of(&b, &c);
    if (BAD) return WRONG_;
    o.at = on.pts;
    const RShape one = solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_FORM, .form = on})});
    ADD(o.of, one);
    if (!by.is) return done(s, &c, &o, 1);
    // Its other one is the same, as a mirror has it.
    RClayStep two[2] = {o, o};
    Xf over_ = xf_none();
    const D3 zero = over(&by, (D3){0}, false);
    for (size_t k = 0; k < 3; k++) { D3 e = {0}; e.c[k] = 1.; const D3 to = over(&by, e, true); for (size_t r = 0; r < 3; r++) over_.m[r][k] = to.c[r]; over_.m[k][3] = zero.c[k]; }
    two[1].at = (D3s){0}; two[1].of = (RShapes){0};
    for (size_t i = 0; i < o.at.n; i++) ADD(two[1].at, over(&by, o.at.p[i], false));
    const RShape other = solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {one, over_}});
    ADD(two[1].of, other);
    return done(s, &c, two, 2);
}

// ---- places as a clay has them, for brushes.c
RClay call_clay_eye(const RShape *of) {
    while (of->is == SHAPE_SOLID && of->solid->is == SOLID_SCULPT) of = &of->solid->sculpt->of;
    RClay c = {.unit = 1.};
    if (of->is == SHAPE_SOLID && of->solid->is == SOLID_MODEL && of->solid->model->is == OP_CLAY) { c = of->solid->model->clay; c.steps = (RClaySteps){0}; }
    return c;
}
bool call_clay_spot(Star *s, const RClay *c, Val v, const char *what, D3 *at, bool *flat) {
    double x[3] = {0., 0., 0.};
    *flat = c->seen && has_no_depth(s, v);
    return spot(s, c, v, what, c->seen ? "a place (x, y) or (x, y, depth)" : "a place (x, y, z)", c->seen ? 2 : 3, 3, *flat, x, at) > 0;
}
bool call_clay_mirror(Bound *b, const RClay *c, D3 *at, D3 *n) {
    const Mirror m = mirror_of(b, c);
    *at = m.at; *n = m.n;
    if (m.axis >= 0) n->c[m.axis] = 1.;
    return m.is && !star_failed(b->s);
}
double call_clay_wide(const RClay *c, D3 at) { return c->unit * nearer(c, at); }
