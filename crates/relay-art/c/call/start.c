// `start("hand", curl=.6)`: a half-made shape to go on from (c/start lays it down; of what is made its other half, start/made.h), with places on it by
// name (seats.c), and `.set()` of one on another, or of any solid on any other, by which two become one body with one skin.
#include "call/start.h"
#include "call/figure.h"
#include "start/made.h"

// ---- which there are
static const char *plain(Star *s, double x) { return call_say(s, "%g", fabs(x) < 1e-9 ? 0. : x); }
static const StartKind *kind_of(Star *s, Text name, size_t *form) {
    const StartKind *k = start_kind_of(star_lower(s, name), form); size_t made = 0, n = 0, many;
    if (k) return k;
    const char *const *others = start_made_kinds(s, &made), **all = star_room(s, (made + 400) * sizeof *all);
    for (size_t i = 0; (k = start_nth(i)) && n < 400; i++) all[n++] = k->name;
    for (size_t i = 0; i < made; i++) all[n++] = others[i];
    many = n;
    for (size_t i = 0; (k = start_nth(i)); i++) for (size_t j = 0; j < COUNT(k->also) && k->also[j] && n < made + 400; j++) all[n++] = k->also[j];
    const char *near = star_nearest(s, name, all, n);
    if (near) star_fail(s, "start() has no %q; did you mean %q? There are %t", name, recipe_words(near), call_listed(s, all, many));
    else star_fail(s, "start() has no %q; there are %t. Anything else that lives begins as \"body\", with others set on it", name, call_listed(s, all, many));
    return NULL;
}
const char *const call_START[] = {"kind", "form", "size", START_SLID, "at", "rot", "m"};
Val call_start(CALL_ARGS) {
    const Val *p; size_t n_ = 0; BOUND(b);
    if (!star_items(s, a[0], &p, &n_)) return WRONG_;
    size_t named = START_FORMS;
    const Val first = n_ ? p[0] : star_get(s, a[1], star_text(s, T("kind")));
    // What is made has options of its own: a wing with to= or sweep= is an aeroplane's, any other is a bird's.
    bool of_made = is_text(first) && !start_kind_of(star_lower(s, said(first)), &named);
    if (!star_items(s, a[1], &p, &n_)) return WRONG_;
    for (size_t i = 0; i < n_ && is_text(first) && !of_made; i++) { size_t k = 0; while (k < COUNT(call_START) && !recipe_is(said(p[i]), call_START[k])) k++; of_made = k == COUNT(call_START); }
    if (of_made && start_has_made(s, said(first))) return start_made(s, self, a, of);
    if (!star_bind(s, &b, "start", call_START, COUNT(call_START), 1, a[0], a[1])) return WRONG_;
    const Text name = text(&b, "kind", ""); const StartKind *k = BAD ? NULL : kind_of(s, name, &named);
    if (!k) return WRONG_;
    const Text form = text(&b, "form", ""); StartAsk ask = {.kind = k};
    if (k->forms[0]) {
        size_t n = 0;
        while (n < START_FORMS && k->forms[n]) n++;
        ask.form = form.n ? start_form(k, star_lower(s, form)) : named < START_FORMS ? named : 0;
        if (ask.form == START_FORMS) STOP("start() `form` of a %s is %t, not %q", k->name, call_listed(s, k->forms, n), form);
    } else if (has(&b, "form") && form.n) STOP("start() a %s has no form=", k->name);
    start_usual(&ask);
    static const char *const SLID[] = {START_SLID};
    for (size_t i = 0; i < COUNT(SLID) && !BAD; i++) {
        size_t j = 0;
        if (!has(&b, SLID[i])) continue;
        while (j < START_SLIDERS && k->sliders[j].name && strcmp(k->sliders[j].name, SLID[i]) != 0) j++;
        if (j == START_SLIDERS || !k->sliders[j].name) {
            const char *t = "";
            for (j = 0; j < START_SLIDERS && k->sliders[j].name; j++) t = call_say(s, "%s%s%s (%s to %s)", t, j ? ", " : "", k->sliders[j].name, plain(s, k->sliders[j].least), plain(s, k->sliders[j].most));
            STOP("start() a %s has no %s=; it has %s", k->name, SLID[i], t);
        }
        const double x = real(&b, SLID[i], 0.);
        if (!BAD && !among(x, k->sliders[j].least, k->sliders[j].most)) star_fail(s, "start() `%s` of a %s is from %s to %s, not %g; left out it is %s", SLID[i], k->name, plain(s, k->sliders[j].least), plain(s, k->sliders[j].most), x, plain(s, start_slid(&k->sliders[j], ask.form)));
        ask.set[j] = x;
    }
    double usual = start_long(k, ask.form), size = has(&b, "size") ? call_above(&b, "size", 1.) : 0.;
    if (!BAD && has(&b, "size") && !among(size, 1e-4, 1e3)) star_fail(s, "start() `size` is in metres, 0.0001 to 1000, not %g", size);
    if (BAD) return WRONG_;
    StartWork w;
    if (!start_lay(store(s)->m, &ask, &w)) STOP("start(): %s", w.why);
    // Brought to its size, clay as clay: its steps go on from there.
    if (w.size > 0.) usual = w.size;
    if (!(size > 0.)) size = usual;
    const double by = size / usual; const RClay c = start_scaled(store(s)->m, &w.shape.solid->model->clay, by);
    CallSeats seats = {.root = k->root, .named = k->name, .size = size};
    for (size_t i = 0; i < w.spots.n; i++) { const StartSpot *q = &w.spots.p[i]; ADD(seats, ((CallSeat){.name = q->name, .at = start_way(dmul(q->at, by), q->out, q->front, 1.), .wide = {{q->r * by, q->r * by}}})); }
    const Val o = call_seated(s, solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_CLAY, .clay = c})}), &seats);
    return BAD ? WRONG_ : call_set(s, *(const RShape *)o.host->of, &b);
}

// ---- one set on another
const RClay *call_start_clay(const RShape *o) {
    while (o->is == SHAPE_SOLID && o->solid->is == SOLID_MOVED) o = &o->solid->moved.of;
    return o->is == SHAPE_SOLID && o->solid->is == SOLID_MODEL && o->solid->model->is == OP_CLAY && o->solid->model->clay.fine < 0. ? &o->solid->model->clay : NULL;
}
/// Of what is turned and moved, no more.
static Xf undone(const Xf *x) {
    Xf o = xf_none();
    for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) o.m[r][c] = x->m[c][r]; o.m[r][3] = -(x->m[0][r] * x->m[0][3] + x->m[1][r] * x->m[1][3] + x->m[2][r] * x->m[2][3]); }
    return o;
}
static D3 col(const Xf *x, int k) { return d3(x->m[0][k], x->m[1][k], x->m[2][k]); }
static double thick_(const CallSeat *p) { const double a = p->wide.c[0], b = p->wide.c[1]; return a > 0. && b > 0. ? sqrt(a * b) : most(a, b); }
/// A place in a set(): a name, or a place as clay takes it; `skin`: the nearest on the skin, and the way off that. False: told.
static bool where_(Bound *b, const RClay *c, const RShape *me, const char *n, bool both, bool skin, CallSeat *out) {
    Star *s = b->s; const Val v = got(b, n); D3 at; const char *who = call_what(b, n);
    if (is_text(v) && !c->seen) {
        const Text t = said(v);
        if (call_seat_there(s, me, t, who, out)) return true;
        if (both && !BAD && call_seat_there(s, me, recipe_words(call_say(s, "left %.*s", (int)t.n, t.p)), who, out)) return true;
        if (BAD) return false;
        if (!call_form_place(s, me, t, &at)) return call_seat(s, me, t, who, out);
    } else at = call_clay_spot(b, c, n);
    if (BAD) return false;
    *out = (CallSeat){.name = "", .at = xf_move(at)};
    if (!skin) return true;
    Xf on;
    if (!store(s)->help->skin) { call_later(s, "solid.set"); return false; }
    if (!store(s)->help->skin(s, me, at, &on)) return false;
    out->at = start_way(col(&on, 3), col(&on, 2), d3(0., -1., 0.), 1.);
    return true;
}
Val call_set_on(Bound *b, Val self) {
    Star *s = b->s; const RShape *me = held(self, &call_SOLID), *part = held(got(b, "part"), &call_SOLID);
    if (!me || !part) STOP("set() `part` is a solid: start(\"horn\"), a part of solid.form(), or anything you made");
    // A ready form has no root to grow from: its feet are nowhere in its middle.
    if (part->is == SHAPE_SOLID && part->solid->is == SOLID_MODEL && part->solid->model->is == OP_FORM && !part->solid->model->form.part.n) STOP("set() `part` is a whole solid.form(), which has no place it grows from: a whole body goes in by meld(), or begin with start(), which can be set");
    if (!given(got(b, "at"))) STOP("set() `at` is missing: a place by name, or (x, y, z)");
    RClay c = call_clay_of(s, self); CallSeats its, mine; CallSeat at, to; const bool both = flag(b, "both", false);
    call_seats_all(s, part, &its);
    call_seats_all(s, me, &mine);
    if (BAD || !where_(b, &c, me, "at", both, true, &at)) return WRONG_;
    D3 way = col(&at.at, 2), front = dmul(col(&at.at, 1), -1.); const D3 on = col(&at.at, 3);
    if (has(b, "to")) { if (!where_(b, &c, me, "to", both, false, &to)) return WRONG_; way = dsub(col(&to.at, 3), on); if (!(dlen(way) > 1e-9)) STOP("set() `to` is where `at` is: it is a place it grows towards"); }
    if (has(b, "up")) { if (!where_(b, &c, me, "up", both, false, &to)) return WRONG_; front = dsub(on, col(&to.at, 3)); }
    // Where it grows from, as it lies: its root, which looks out of it, or (0, 0, 0).
    CallSeat from = {.at = xf_none()}; bool rooted = false;
    for (size_t i = 0; its.root && i < its.n && !rooted; i++) if ((rooted = !strcmp(its.p[i].name, its.root))) from = its.p[i];
    const double r = thick_(&from); double large = 1.;
    if (has(b, "size")) {
        const double want = call_above(b, "size", 1.) * c.unit; D3 box[2]; double long_ = its.size;
        if (BAD) return WRONG_;
        if (!(long_ > 0.)) { if (!store(s)->help->bounds) return call_later(s, "solid.set"); if (!store(s)->help->bounds(s, part, box)) return WRONG_; const D3 d = dsub(box[1], box[0]); long_ = most(d.c[0], most(d.c[1], d.c[2])); }
        large = want / most(long_, 1e-9);
    } else if (r > 0. && thick_(&at) > 0.) large = thick_(&at) / r;
    const Xf was = rooted ? start_way(col(&from.at, 3), dmul(col(&from.at, 2), -1.), dmul(col(&from.at, 1), -1.), 1.) : xf_none(), spin = xf_turn(2, real(b, "turn", 0.)), back = undone(&was);
    Xf lies = xf_after(&spin, &back);
    way = dmul(way, 1. / most(dlen(way), 1e-12));
    for (int k = 0; k < 3; k++) lies.m[k][3] *= large;
    const Xf there = start_way(dsub(on, dmul(way, r * large * .35)), way, front, 1.);
    lies = xf_after(&there, &lies);
    // What it is called here: "horn tip", and of a second horn "horn2 tip".
    const char *named = has(b, "name") ? call_ended(s, text(b, "name", "")) : its.named ? its.named : "part", *word = named;
    for (int i = 2; i < 100 && !has(b, "name"); i++) {
        bool is = false; const size_t n = strlen(word);
        for (size_t k = 0; k < mine.n; k++) { const char *t = mine.p[k].name; t += !strncmp(t, "left ", 5) ? 5 : !strncmp(t, "right ", 6) ? 6 : 0; is |= !strncmp(t, word, n) && t[n] == ' '; }
        if (!is) break;
        word = call_say(s, "%s%d", named, i);
    }
    RClayStep o = {.is = CLAY_IS_MELD, .spread = 1., .join = {r > 0. || its.size > 0., (r > 0. ? r * large : its.size * large * .08) * .5}}, two[2];
    if (has(b, "join")) { const double j = real(b, "join", 0.); if (!(j >= 0.)) star_fail(s, "set() `join` is how wide it melts in, 0 or more, not %g", j); o.join = (RRealOpt){true, j * c.unit}; }
    call_clay_marked(b, &c, &o);
    if (BAD) return WRONG_;
    const RShape one = start_larger(store(s)->m, part, large); const Xf over = xf_scale(d3(-1., 1., 1.)), other = xf_after(&over, &lies); const bool left = on.c[0] >= 0.;
    for (int i = 0; i < (both ? 2 : 1); i++) {
        CallSeats seats = {.whole = true};
        for (size_t k = 0; k < its.n; k++) {
            CallSeat q = its.p[k];
            if (rooted && !strcmp(q.name, its.root)) continue;
            q.name = call_say(s, "%s%s%s", both ? (i == 0) == left ? "left " : "right " : "", word[0] ? call_say(s, "%s ", word) : "", q.name);
            for (int a = 0; a < 3; a++) q.at.m[a][3] *= large;
            q.wide.c[0] *= large; q.wide.c[1] *= large;
            ADD(seats, q);
        }
        const Val v = call_seated(s, one, &seats);
        if (BAD) return WRONG_;
        two[i] = o; two[i].of = (RShapes){0};
        ADD(two[i].of, solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {*(const RShape *)v.host->of, i ? other : lies}}));
    }
    // As fine as the finer of the two, but not without end; about as fine as any clay with what is not a start, whose walls may be thin: a quick picture has them too.
    const RClay *in = call_start_clay(&one);
    // Both together may be far larger than what was there: a flower's stalk as wide as a head is.
    const bool plain_ = !(fabs(c.fine) > 0.) && c.steps.n == 1 && c.steps.p[0].is == CLAY_IS_MELD && !call_start_clay(me);
    if (c.fine < 0. || (plain_ && in)) {
        const double was = call_clay_long(s, &c), comes = in ? call_clay_long(s, in) : its.size * large, known = most(was, comes), has_ = c.fine < 0. ? -c.fine : known > 0. ? known / 650. : -in->fine, long_ = known > 0. ? known : 420. * has_;
        c.fine = -(in ? most(least(has_, -in->fine), long_ / 1000.) : least(has_, long_ / 650.));
    }
    return call_clay_done(s, &c, two, both ? 2 : 1);
}
