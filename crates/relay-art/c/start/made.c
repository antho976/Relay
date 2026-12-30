#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "start/made.h"

static const char BOOK[] = {
#embed "made_base.star"
    ,
#embed "made_vessel.star"
    ,
#embed "made_blade.star"
    ,
#embed "made_case.star"
    ,
#embed "made_machine.star"
    ,
#embed "made_room.star"
    ,
#embed "made_house.star"
    ,
#embed "made_craft.star"
    ,
#embed "made_worn.star"
};
Text start_book(void) { return (Text){BOOK, sizeof BOOK}; }
#define KEY(v, word) star_get(s, v, star_text(s, T(word)))

static StarBook *book(Star *s) {
    CallStore *of = store(s);
    if (!of->starts && !BAD) { const Text t = start_book(); of->starts = star_book(s, "start", t.p, t.n); }
    return of->starts;
}
static Val in_book(Star *s, const char *list, Text name) { return BAD || !book(s) ? (Val){0} : star_get(s, star_book_has(book(s), list), star_text(s, name)); }
static Text low(Star *s, Text t) { char *p = star_room(s, t.n + 1); for (size_t i = 0; i < t.n; i++) p[i] = t.p[i] >= 'A' && t.p[i] <= 'Z' ? (char)(t.p[i] + 32) : t.p[i] == '_' ? ' ' : t.p[i]; return (Text){p, t.n}; }
static const char *ended(Star *s, Text t) { return call_say(s, "%.*s", (int)t.n, t.p); }
/// The kind that is meant: its own name, or another word for it. Nothing: it is none of these.
static Text meant(Star *s, Text kind) {
    const Text is = low(s, kind); const Val other = in_book(s, "ALIAS", is);
    return given(in_book(s, "KINDS", is)) ? is : given(other) ? said(other) : T("");
}
bool start_has_made(Star *s, Text kind) { return meant(s, kind).n > 0; }
static size_t keys_of(Star *s, const char *list, const char **to) {
    const Val *p; size_t n = 0;
    if (BAD || !book(s) || !star_items(s, star_book_has(book(s), list), &p, &n)) return 0;
    for (size_t i = 0; to && i < n; i++) to[i] = ended(s, said(p[i]));
    return n;
}
const char *const *start_made_kinds(Star *s, size_t *n) {
    const char **all = star_room(s, (keys_of(s, "KINDS", NULL) + 1) * sizeof *all);
    *n = keys_of(s, "KINDS", all);
    return all;
}
static const char *words_of(Star *s, Val list) {
    const Val *p; size_t n = 0; const char *o = "";
    if (star_a_list(s, list, "start", &p, &n)) for (size_t i = 0; i < n; i++) o = call_say(s, "%s%s%.*s", o, i ? ", " : "", (int)said(p[i]).n, said(p[i]).p);
    return o;
}
static double number(Val v) { return v.kind == V_INT ? (double)v.i : v.kind == V_BOOL ? (double)v.b : v.d; }

/// One slider: {name, usual, least, most} or {name, usual, (words)}. What was said of it, or its usual; told where it cannot be.
static Val slider(Bound *b, const char *kind, const Val as_, const Val *l, size_t n) {
    Star *s = b->s; const char *name = ended(s, said(l[0])); const Val v = got(b, name);
    if (!given(v)) { const Val u = given(as_) ? star_get(s, as_, l[0]) : as_; return given(u) ? u : l[1]; }
    if (n == 3) {
        const Val *p; size_t many = 0;
        if (!star_a_list(s, l[2], "start", &p, &many)) return WRONG_;
        for (size_t i = 0; i < many; i++) if (is_text(v) && recipe_alike(said(v), said(p[i]))) return v;
        return star_fail(s, "start() `%s` of a %s is one of %s, not %v; left out it is %v", name, kind, words_of(s, l[2]), v, l[1]);
    }
    const double x = num(s, v, call_say(s, "start() `%s`", name)), lo = number(l[2]), hi = number(l[3]);
    if (!BAD && !among(x, lo, hi)) return star_fail(s, "start() `%s` of a %s is from %g to %g, not %g; left out it is %g", name, kind, lo, hi, x, number(l[1]));
    if (!BAD && l[1].kind == V_INT && x != trunc(x)) return star_fail(s, "start() `%s` of a %s is how many, not %g", name, kind, x);
    return l[1].kind == V_INT ? star_int((int64_t)x) : star_num(x);
}
static D3 way_of(Star *s, Val v) { D3 w = vec3(s, v, "start"); const double l = dlen(w); return l > 1e-12 ? dmul(w, 1. / l) : d3(0., 0., 1.); }

/// What a kind says of its measures, no number longer than it is any good: four figures of it.
static Text brief(Star *s, Text t) {
    char *p = star_room(s, t.n + 1); size_t n = 0; int figures = 0; bool dot_ = false;
    for (size_t i = 0; i < t.n; i++) {
        const char c = t.p[i]; const bool digit = c >= '0' && c <= '9';
        if (c == '.' && i + 1 < t.n && t.p[i + 1] >= '0' && t.p[i + 1] <= '9') dot_ = true; else if (!digit) { figures = 0; dot_ = false; }
        if (digit && (c != '0' || figures)) figures++;
        if (!digit || !dot_ || figures <= 4) p[n++] = c;
    }
    return (Text){p, n};
}
Val start_made(CALL_ARGS) {
    UNUSED_;
    // The kind first: what else there is to say hangs on it.
    const Val *p, *l; size_t n = 0, many = 0, k = 0;
    if (!star_items(s, a[0], &p, &n)) return WRONG_;
    const Val first = n ? p[0] : star_get(s, a[1], star_text(s, T("kind")));
    if (!is_text(first)) STOP("start() begins with what it is, as start(\"bottle\")");
    const Text is = meant(s, said(first));
    if (BAD) return WRONG_;
    if (!is.n) {
        size_t all_n; const char *const *all = start_made_kinds(s, &all_n), *near = star_nearest(s, low(s, said(first)), all, all_n);
        if (near) STOP("start() has no %q; did you mean %q? There are %t", said(first), recipe_words(near), call_listed(s, all, all_n));
        STOP("start() has no %q; there are %t", said(first), call_listed(s, all, all_n));
    }
    const char *kind = ended(s, is); const Val of_ = in_book(s, "KINDS", is), as_ = in_book(s, "AS", low(s, said(first))), words = star_dict(s);
    const Val *takes; size_t n_takes = 0;
    if (!star_a_list(s, KEY(of_, "s"), "start", &l, &many) || !star_a_list(s, KEY(of_, "takes"), "start", &takes, &n_takes)) return WRONG_;
    static const char *const ALL[] = {"kind", "size", "to", "wall", "part", "at", "rot", "m"};
    const char **names = star_room(s, (COUNT(ALL) + many + n_takes) * sizeof *names); size_t n_names = 0;
    const bool wall = given(KEY(of_, "wall")) && KEY(of_, "wall").kind != V_NONE, parts = star_true(KEY(of_, "parts"));
    for (size_t i = 0; i < COUNT(ALL); i++) if ((wall || strcmp(ALL[i], "wall") != 0) && (parts || strcmp(ALL[i], "part") != 0)) names[n_names++] = ALL[i];
    for (size_t i = 0; i < n_takes; i++) names[n_names++] = ended(s, said(takes[i]));
    for (size_t i = 0; i < many; i++) { const Val *q; size_t m = 0; if (!star_a_list(s, l[i], "start", &q, &m) || m < 3) return WRONG_; names[n_names++] = ended(s, said(q[0])); }
    BOUND(b);
    if (!star_bind(s, &b, "start", names, n_names, 1, a[0], a[1])) return WRONG_;
    for (size_t i = 0; i < many && !BAD; i++) { const Val *q; size_t m = 0; if (star_a_list(s, l[i], "start", &q, &m)) star_put(s, words, q[0], slider(&b, kind, as_, q, m)); }
    for (size_t i = 0; i < n_takes && !BAD; i++) {
        const Val v = got(&b, names[n_names - many - n_takes + i]); Val line = star_none();
        const bool flat = recipe_is(said(takes[i]), "profile");
        if (given(v)) {
            const D3s c = call_line(s, v, call_say(s, "start() `%.*s`", (int)said(takes[i]).n, said(takes[i]).p)); Val *q = star_room(s, (c.n + 1) * sizeof *q);
            for (size_t j = 0; j < c.n; j++) q[j] = star_tuple(s, (const Val[]){star_num(c.p[j].c[0]), star_num(c.p[j].c[1]), star_num(c.p[j].c[2])}, flat ? 2 : 3);
            for (size_t j = 0; flat && j < c.n; j++) if (c.p[j].c[0] < 0.) star_fail(s, "start() `profile` is (r, z) from the axis out: r is not below 0, as %g is", c.p[j].c[0]);
            line = star_list(s, q, c.n);
        }
        star_put(s, words, takes[i], line);
    }
    // How large, and where it hangs.
    Val size = got(&b, "size"), wide = star_none(); const Val to = got(&b, "to"); Xf on = xf_none();
    if (given(size)) {
        if (numeric(size)) { if (!(num(s, size, "start() `size`") > 0.)) star_fail(s, "start() `size` is its longest side, or (x, y, z), in metres above 0, not %v", size); }
        else { const D3 z = vec3(s, size, "start() `size`"); if (!BAD && !(least(least(z.c[0], z.c[1]), z.c[2]) > 0.)) star_fail(s, "start() `size` is (x, y, z) in metres, each above 0, not %v", size); }
        if (!BAD && !numeric(size)) { const D3 z = vec3(s, size, ""); size = star_tuple(s, (const Val[]){star_num(z.c[0]), star_num(z.c[1]), star_num(z.c[2])}, 3); } else if (!BAD) size = star_num(num(s, size, ""));
        double most_ = 0.; if (!BAD) { if (size.kind == V_NUM) most_ = size.d; else { const D3 z = vec3(s, size, ""); most_ = most(most(z.c[0], z.c[1]), z.c[2]); } }
        if (most_ > 1000.) star_fail(s, "start() `size` is in metres: %g is past the 1000 there may be", most_);
    }
    if (given(to)) {
        const Xf *x = held(to, &call_XF);
        if (x) on = *x;
        else {
            const Val *q = NULL; size_t m = 0; CallSeat seat;
            if ((to.kind == V_TUPLE || to.kind == V_LIST) && !star_items(s, to, &q, &m)) return WRONG_;
            if (m != 2 || !held(q[0], &call_SOLID) || !is_text(q[1])) STOP("start() `to` is where it hangs: (a solid, the name of a place on it), as (jar, \"mouth\"), or jar.seat(\"mouth\"), not `%v`", to);
            if (!call_seat(s, q[0].host->of, said(q[1]), "start() `to`", &seat)) return WRONG_;
            on = seat.at;
            if (seat.wide.c[0] > 0. || seat.wide.c[1] > 0.) wide = star_tuple(s, (const Val[]){star_num(seat.wide.c[0] * 2.), star_num(seat.wide.c[1] * 2.)}, 2);
        }
    }
    star_put(s, words, star_text(s, T("size")), given(size) ? size : star_none());
    star_put(s, words, star_text(s, T("wide")), wide);
    const Val usual = given(as_) ? KEY(as_, "size") : as_;
    star_put(s, words, star_text(s, T("usual")), given(usual) ? usual : star_none());
    if (wall) {
        const double t = has(&b, "wall") ? call_above(&b, "wall", 1.) : 0.;
        star_put(s, words, star_text(s, T("wall")), t > 0. ? star_num(t) : star_none());
    }
    Text part = {0};
    if (parts && has(&b, "part")) {
        const Val *q; size_t m = 0; bool there = false;
        part = text(&b, "part", "");
        if (!star_a_list(s, KEY(of_, "parts"), "start", &q, &m)) return WRONG_;
        for (size_t i = 0; i < m; i++) there = there || recipe_alike(said(q[i]), part);
        if (!there) star_fail(s, "start() `part` of a %s is one of %s, not %q", kind, words_of(s, KEY(of_, "parts")), part);
    }
    star_put(s, words, star_text(s, T("part")), part.n ? star_text(s, part) : star_none());
    const Xf own = call_place(&b);
    if (BAD) return WRONG_;
    const Val asked[] = {star_text(s, is), words}, g = star_book_call(s, book(s), "made_", asked, 2);
    if (BAD) return WRONG_;
    if (is_text(g)) return star_fail(s, "start() a %s: %t", kind, brief(s, said(g)));
    const RShape shape = call_shape(s, KEY(g, "of"), "start"); CallSeats seats = {0};
    if (!star_a_list(s, KEY(g, "seats"), "start", &p, &n)) return WRONG_;
    for (size_t i = 0; i < n && !BAD; i++) {
        if (!star_a_list(s, p[i], "start", &l, &k) || k != 5) return WRONG_;
        CallSeat one = {.name = ended(s, said(l[0])), .at = xf_none(), .wide = vec2(s, l[4], "start")}; const D3 at = vec3(s, l[1], "start"), z = way_of(s, l[2]);
        D3 y = way_of(s, l[3]); y = dsub(y, dmul(z, ddot(y, z)));
        if (!(dlen(y) > 1e-6)) { y = fabs(z.c[2]) < .9 ? d3(0., 0., 1.) : d3(0., 1., 0.); y = dsub(y, dmul(z, ddot(y, z))); }
        y = dmul(y, 1. / dlen(y)); const D3 x = dcross(y, z);
        for (int r = 0; r < 3; r++) { one.at.m[r][0] = x.c[r]; one.at.m[r][1] = y.c[r]; one.at.m[r][2] = z.c[r]; one.at.m[r][3] = at.c[r]; }
        ADD(seats, one);
    }
    const Val made = call_seated(s, shape, &seats); const Xf all = xf_after(&on, &own), none = xf_none();
    if (BAD || recipe_same(recipe_way_Xf(), &all, &none)) return made;
    return STEP(SOLID_MOVED, moved, *(const RShape *)made.host->of, all);
}
