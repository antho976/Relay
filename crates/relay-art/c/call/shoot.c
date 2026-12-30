// What is put along lines by hand: `curve()`, a number that changes on the way; `path.at()`, a place on a line and the way out from it; `path.grow()`,
// lines that leave other lines; `solid.strip()`, a thin sheet along a line: leaf, petal, feather, fin, blade of grass, ribbon. Numbers alone
// are worked out here: the meshes are made as all others are.
#include "call/in.h"
#include "call/line.h"
#include "model/skin.h"

#define PI_ 3.14159265358979323846264338327950288
static double radians(double x) { return x * (PI_ / 180.); }

// ---- curve()
/// Through its points, each as far on as `t`, `m` how steep it is there: never beyond two neighbours, so that a thickness stays above zero.
typedef struct { Reals t, v, m; bool even; } Curve;
static double curve_at(const Curve *c, double t) {
    const size_t n = c->t.n;
    if (n == 1 || !(t > c->t.p[0])) return c->v.p[0];
    if (t >= c->t.p[n - 1]) return c->v.p[n - 1];
    size_t i = 1;
    while (i + 1 < n && t >= c->t.p[i]) i++;
    const double a = c->t.p[i - 1], h = c->t.p[i] - a, x = (t - a) / h, y = 1. - x, p = c->v.p[i - 1], q = c->v.p[i];
    if (!c->m.n) return p + (q - p) * x;
    return p * (1. + 2. * x) * y * y + q * (1. + 2. * y) * x * x + h * x * y * (c->m.p[i - 1] * y - c->m.p[i] * x);
}
/// How steep it is at each point: Fritsch and Carlson's, flat at every top and foot.
static void steep(Star *s, Curve *c) {
    const size_t n = c->t.n; Reals d = {0};
    for (size_t i = 0; i + 1 < n; i++) ADD(d, (c->v.p[i + 1] - c->v.p[i]) / (c->t.p[i + 1] - c->t.p[i]));
    for (size_t i = 0; i < n; i++) {
        if (i == 0 || i + 1 == n) { ADD(c->m, d.n ? d.p[i ? i - 1 : 0] : 0.); continue; }
        const double a = d.p[i - 1], b = d.p[i], h = c->t.p[i] - c->t.p[i - 1], k = c->t.p[i + 1] - c->t.p[i];
        ADD(c->m, a * b > 0. ? 3. * (h + k) / ((2. * k + h) / a + (k + 2. * h) / b) : 0.);
    }
}
static Text show_curve(Star *s, Val v) { const Curve *c = v.host->of; return recipe_words(call_say(s, "curve(%zu points)", c->t.n)); }
static Val call_of_curve(Star *s, Val self, const Val *args, size_t n, Val words) {
    (void)words;
    if (n != 1) STOP("a curve() takes one number, how far on: c(.5)");
    const double t = num(s, args[0], "how far on a curve() is asked");
    return BAD ? WRONG_ : star_num(curve_at(self.host->of, t));
}
static const HostType CURVE = {.name = "curve", .show = show_curve, .call = call_of_curve};
/// [v, v, ..] evenly from 0 to 1, or [(t, v), ..]. False: told.
static bool curve_of(Star *s, Val v, const char *what, bool smooth, Curve *out) {
    const Val *p; size_t n = 0;
    *out = (Curve){0};
    if (!star_a_list(s, v, what, &p, &n)) return false;
    if (!n) { star_fail(s, "%s has no point", what); return false; }
    const bool even = numeric(p[0]);
    for (size_t i = 0; i < n && !BAD; i++) {
        if (numeric(p[i]) != even) { star_fail(s, "%s is numbers, spread evenly from 0 to 1, or pairs (how far on, number), not both", what); break; }
        const D2 q = even ? (D2){{n > 1 ? (double)i / (double)(n - 1) : 0., num(s, p[i], what)}} : vec2(s, p[i], what);
        if (BAD) break;
        if (!isfinite(q.c[0]) || !isfinite(q.c[1])) star_fail(s, "%s has a point that is no number", what);
        else if (i && !(q.c[0] > out->t.p[i - 1])) star_fail(s, "%s goes on from point to point: %g comes after %g", what, q.c[0], out->t.p[i - 1]);
        ADD(out->t, q.c[0]); ADD(out->v, q.c[1]);
    }
    if (BAD) return false;
    if (smooth) steep(s, out);
    return true;
}
Val call_curve(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "curve", 1, "points", "smooth");
    Curve *c = NEW(Curve, (Curve){0}); const bool smooth = flag(&b, "smooth", true);
    if (!curve_of(s, got(&b, "points"), "curve() `points`", smooth, c)) return WRONG_;
    return star_host(s, &CURVE, c);
}
Reals call_measured(Star *s, Val v, const char *what, const Reals *at, double usual) {
    Reals o = {0}; Curve c;
    if (BAD) return o;
    const bool list = v.kind == V_LIST || v.kind == V_TUPLE;
    if (list && !curve_of(s, v, what, true, &c)) return o;
    for (size_t i = 0; i < at->n && !BAD; i++) {
        double x = usual;
        if (list) x = curve_at(&c, at->p[i]);
        else if (given(v) && numeric(v)) x = num(s, v, what);
        else if (given(v)) {
            const Val t = star_num(at->p[i]), r = star_call(s, v, &t, 1);
            if (wrong(r)) { star_fail_in(s, "%s: ", what); break; }
            x = num(s, r, what);
        }
        if (!BAD && !isfinite(x)) star_fail(s, "%s gives %g", what, x);
        ADD(o, x);
    }
    if (BAD) o.n = 0;
    return o;
}

static bool a_row(Val v) { return v.kind == V_LIST || v.kind == V_TUPLE; }
const Val *call_lines_given(Star *s, const Val *a, size_t *n) {
    const Val *by, *lines, *line, *place; size_t many = 0, k = 0, d = 0;
    if (BAD || !a_row(a[0]) || !star_items(s, a[0], &by, &many) || !many || !a_row(by[0]) || !star_items(s, by[0], &lines, n) || !*n) return NULL;
    if (!a_row(lines[0]) || !star_items(s, lines[0], &line, &k) || !k || !a_row(line[0]) || !star_items(s, line[0], &place, &d)) return NULL;
    return lines;
}

// ---- a way to look
static D3 square_to(D3 y, D3 z) { const D3 o = dsub(y, dmul(z, ddot(y, z))); return dlen(o) > 1e-6 ? line_way(o) : line_way(dsub(fabs(z.c[1]) < .9 ? d3(0., 1., 0.) : d3(1., 0., 0.), dmul(z, fabs(z.c[1]) < .9 ? z.c[1] : z.c[0]))); }
static Xf framed(D3 at, D3 y, D3 z, double k) {
    const D3 x = dcross(y, z); Xf m;
    for (int r = 0; r < 3; r++) { m.m[r][0] = x.c[r] * k; m.m[r][1] = y.c[r] * k; m.m[r][2] = z.c[r] * k; m.m[r][3] = at.c[r]; }
    return m;
}
Xf call_aimed(D3 at, D3 to, const D3 *up, double turn) {
    const D3 z = line_way(to), y = square_to(up ? *up : fabs(z.c[2]) < .92 ? d3(0., 0., 1.) : d3(0., 1., 0.), z);
    return framed(at, line_turned(y, z, radians(turn)), z, 1.);
}

// ---- lines whose points say how thick they are, too
typedef struct { D3s at; Reals r; } Stem;                        // r: empty where it is not said
LIST(Stem, Stems);
static Stem stem_of(Star *s, Val v, const char *what) {
    Stem o = {0}; const Val *p, *q; size_t n = 0, k = 0;
    if (!star_a_list(s, v, what, &p, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) {
        if (!star_a_list(s, p[i], what, &q, &k)) return o;
        if (k != 3 && k < 4) { star_fail(s, "%s is places (x, y, z), or (x, y, z, how thick)", what); return o; }
        double x[4] = {0.};
        for (size_t j = 0; j < 4 && j < k; j++) { x[j] = num(s, q[j], what); if (!BAD && !isfinite(x[j])) star_fail(s, "%s has a point that is no number", what); }
        if (BAD) return o;
        if (o.at.n && dlen(dsub(d3(x[0], x[1], x[2]), o.at.p[o.at.n - 1])) < 1e-12) continue;
        if (k >= 4 && o.r.n == o.at.n) ADD(o.r, x[3]);
        ADD(o.at, d3(x[0], x[1], x[2]));
    }
    if (!BAD && o.at.n < 2) star_fail(s, "%s needs two places or more that differ, such as [(0, 0, 0), (0, 0, 1)] or path.spline(..)", what);
    if (o.r.n != o.at.n) o.r.n = 0;
    return o;
}
/// Where it is a share `t` of its length on: the place, the way it goes, what is up there, and how thick.
typedef struct { D3 at, way, up; double r; } Spot;
typedef struct { const Stem *of; LineFrames f; double long_; } Walk;
static Walk walk_on(Star *s, const Stem *of, const D3 *up) { Walk w = {of, line_frames(store(s)->m, &of->at, false, up), 0.}; w.long_ = w.f.n ? w.f.p[w.f.n - 1].run : 0.; return w; }
static Spot spot_on(const Walk *w, double t) {
    const LineFrames *f = &w->f; const double run = within(t, 0., 1.) * w->long_; size_t i = 1;
    while (i + 1 < f->n && f->p[i].run < run) i++;
    const LineFrame *a = &f->p[i - 1], *b = &f->p[i]; const double k = within((run - a->run) / most(b->run - a->run, 1e-300), 0., 1.);
    const D3 way = line_way(dadd(dmul(a->t, 1. - k), dmul(b->t, k)));
    return (Spot){dadd(dmul(a->at, 1. - k), dmul(b->at, k)), way, square_to(dadd(dmul(a->y, 1. - k), dmul(b->y, k)), way), w->of->r.n ? w->of->r.p[i - 1] * (1. - k) + w->of->r.p[i] * k : 0.};
}
/// `out` degrees off the line's own way, to the side that is `turn` degrees round it; y looks on along the line.
static void leave(const Spot *p, double out, double turn, D3 *side, D3 *z, D3 *y) {
    *side = line_turned(p->up, p->way, radians(turn));
    const double c = cos(radians(out)), n = sin(radians(out));
    *z = line_way(dadd(dmul(p->way, c), dmul(*side, n)));
    *y = line_way(dsub(dmul(p->way, n), dmul(*side, c)));
}
CALL(do_at) {
    UNUSED_;
    OPTIONS(b, "path.at", 2, "path", "t", "out", "turn", "off", "up", "scale");
    const Stem line = stem_of(s, got(&b, "path"), "path.at() `path`"); const double t = real(&b, "t", 0.), out = call_turned(s, real(&b, "out", 0.), "path.at() `out`"), turn = call_turned(s, real(&b, "turn", 0.), "path.at() `turn`"), off = real(&b, "off", 0.), k = call_above(&b, "scale", 1.);
    D3 up = {0};
    if (has(&b, "up")) { up = three(&b, "up", d3(0., 0., 1.)); if (!BAD && !(dlen(up) > 1e-9)) star_fail(s, "path.at() `up` is no way"); }
    if (!BAD && !among(t, -1e-9, 1. + 1e-9)) star_fail(s, "path.at() `t` is a share of the line's length, 0 to 1, not %g", t);
    if (BAD) return WRONG_;
    const Walk w = walk_on(s, &line, has(&b, "up") ? &up : NULL); const Spot p = spot_on(&w, t); D3 side, z, y;
    leave(&p, out, turn, &side, &z, &y);
    return star_host(s, &call_XF, NEW(Xf, framed(dadd(p.at, dmul(side, off)), y, z, k)));
}
CALL(do_grow) {
    UNUSED_;
    OPTIONS(b, "path.grow", 1, "path", "n", "long", "r", "out", "turn", "start", "end", "rise", "wild", "tip", "steps", "seed");
    Stems from = {0}; const Val v = got(&b, "path"), *p, *q, *in; size_t many = 0, k = 0, d = 0; const char *what = "path.grow() `path`";
    // One line, or a list of them: what grew may grow on.
    if (!star_a_list(s, v, what, &p, &many)) return WRONG_;
    const bool lines = many && star_items(s, p[0], &q, &k) && k && !numeric(q[0]) && star_items(s, q[0], &in, &d);
    if (BAD) return WRONG_;
    if (lines) for (size_t i = 0; i < many && !BAD; i++) ADD(from, stem_of(s, p[i], what)); else ADD(from, stem_of(s, v, what));
    const uint32_t n = count(&b, "n", 6, 1), steps = count(&b, "steps", 5, 2);
    const double start = real(&b, "start", .25), end = real(&b, "end", 1.), turn = call_turned(s, real(&b, "turn", 137.5), "path.grow() `turn`"), rise = real(&b, "rise", 0.), wild = call_share(&b, "wild", .3), tip = call_share(&b, "tip", .15);
    if (!BAD && !(among(start, 0., 1.) && among(end, start, 1.))) star_fail(s, "path.grow() `start` and `end` are shares of the line's length, 0 to 1, not %g and %g", start, end);
    if (!BAD && !among(rise, -5., 5.)) star_fail(s, "path.grow() `rise` is how much they turn up on their way, -5 (down) to 5, not %g", rise);
    if (!BAD && (steps > 64 || (double)n * (double)from.n > 20000.)) star_fail(s, "path.grow() makes at most 20000 lines of 64 steps, not %g of %g", (double)n * (double)from.n, (double)steps);
    if (BAD || !star_afford(s, (size_t)n * from.n * (steps + 1), 5 * sizeof(Val))) return WRONG_;
    Reals at = {0};
    for (uint32_t i = 0; i < n; i++) ADD(at, n > 1 ? start + (end - start) * i / (n - 1) : (start + end) / 2.);
    const Reals out = call_measured(s, got(&b, "out"), "path.grow() `out`", &at, 50.), far = call_measured(s, got(&b, "long"), "path.grow() `long`", &at, 0.), thick = call_measured(s, got(&b, "r"), "path.grow() `r`", &at, 0.);
    for (uint32_t i = 0; i < n && !BAD; i++) {
        if (has(&b, "long") && !(far.p[i] > 0.)) star_fail(s, "path.grow() `long` should stay above zero, is %g at %g", far.p[i], at.p[i]);
        if (has(&b, "r") && !(thick.p[i] > 0.)) star_fail(s, "path.grow() `r` should stay above zero, is %g at %g", thick.p[i], at.p[i]);
    }
    if (BAD) return WRONG_;
    Val *all = star_room(s, ((size_t)n * from.n + 1) * sizeof *all); size_t made = 0; Rolls dice = rolls_new(call_seeded(&b), 0x6A09);
    for (size_t l = 0; l < from.n; l++) {
        const Walk w = walk_on(s, &AT(from, l), NULL); const double first = l ? rolls_from(&dice, 0., 360.) : 0.;
        for (uint32_t i = 0; i < n; i++) {
            const Spot o = spot_on(&w, at.p[i]); D3 side, z, y;
            const double a = rolls_from(&dice, -25., 25.) * wild, c = rolls_from(&dice, -18., 18.) * wild, longer = 1. + rolls_from(&dice, -.5, .5) * wild;
            leave(&o, out.p[i] + c, first + turn * i + a, &side, &z, &y);
            const double long_ = (has(&b, "long") ? far.p[i] : w.long_ * .4 * (1. - .6 * at.p[i])) * longer, r = has(&b, "r") ? thick.p[i] : o.r > 0. ? o.r * .62 : long_ * .035, step = long_ / steps;
            D3 to = o.at; Val *on = star_room(s, (steps + 1) * sizeof *on);
            for (uint32_t j = 0; j <= steps; j++) {
                on[j] = star_tuple(s, (const Val[]){star_num(to.c[0]), star_num(to.c[1]), star_num(to.c[2]), star_num(r * (1. - (1. - tip) * j / steps))}, 4);
                to = dadd(to, dmul(z, step));
                D3 off; for (int e = 0; e < 3; e++) off.c[e] = rolls_from(&dice, -.55, .55) * wild;
                const D3 bent = dadd(dadd(z, off), d3(0., 0., rise / steps));
                if (dlen(bent) > 1e-6) z = line_way(bent);
            }
            all[made++] = star_list(s, on, steps + 1);
        }
    }
    return BAD ? WRONG_ : star_list(s, all, made);
}

// ---- solid.strip()
CALL(do_strip) {
    UNUSED_;
    OPTIONS(b, "solid.strip", 2, "path", "wide", "fold", "cup", "twist", "wave", "n", "across", "up", "at", "rot", "m");
    D3s line = call_line(s, got(&b, "path"), "solid.strip() `path`"); const uint32_t n = count(&b, "n", 12, 1), across = count(&b, "across", 4, 1); D3 up = {0}; D2 wave = {0};
    if (has(&b, "up")) { up = three(&b, "up", d3(0., 1., 0.)); if (!BAD && !(dlen(up) > 1e-9)) star_fail(s, "solid.strip() `up` is no way"); }
    if (has(&b, "wave")) { wave = vec2(s, got(&b, "wave"), "solid.strip() `wave`, (how many, metres high),"); if (!BAD && !among(wave.c[0], 0., n / 2.)) star_fail(s, "solid.strip() `wave` has %g waves, and `n`=%i steps show at most %g", wave.c[0], (int64_t)n, n / 2.); }
    if (!BAD && (n > 512 || across > 64)) star_fail(s, "solid.strip() is at most 512 steps long and 64 across, not %i and %i", (int64_t)n, (int64_t)across);
    if (BAD) return WRONG_;
    const D3s even = line_even(store(s)->m, &line, n, false); const LineFrames f = line_frames(store(s)->m, &even, false, has(&b, "up") ? &up : NULL); Reals at = {0};
    const double total = most(line_length(&even, false), 1e-300);
    for (size_t i = 0; i < f.n; i++) ADD(at, f.p[i].run / total);
    const Reals wide = call_measured(s, got(&b, "wide"), "solid.strip() `wide`", &at, 0.), fold = call_measured(s, got(&b, "fold"), "solid.strip() `fold`", &at, 0.), cup = call_measured(s, got(&b, "cup"), "solid.strip() `cup`", &at, 0.), twist = call_measured(s, got(&b, "twist"), "solid.strip() `twist`", &at, 0.);
    double widest = 0.;
    for (size_t i = 0; i < wide.n && !BAD; i++) { if (wide.p[i] < -1e-9) star_fail(s, "solid.strip() `wide` should not be less than zero, is %g at %g", wide.p[i], at.p[i]); widest = most(widest, wide.p[i]); }
    if (!BAD && !(widest > 0.)) star_fail(s, "solid.strip() `wide` is nowhere above zero");
    if (BAD) return WRONG_;
    // One number is how far it has turned by the end, as a sweep's is.
    const bool by_end = has(&b, "twist") && numeric(got(&b, "twist"));
    // tex.mark() knows them from here on.
    static const char *const ITS[] = {"along", "across"}; RTexts *all = &store(s)->marks;
    for (size_t k = 0; k < COUNT(ITS); k++) {
        bool there = false;
        for (size_t i = 0; i < all->n; i++) there |= recipe_is(all->p[i], ITS[k]);
        if (!there) ADD(*all, recipe_words(ITS[k]));
    }
    RShapeMesh o = {.uvs = {.is = true}, .strip = true}; Ids row = {0};
    for (size_t i = 0; i < f.n; i++) {
        const LineFrame *p = &f.p[i]; const double t = at.p[i], half = wide.p[i] / 2., lift = radians(fold.p[i]), round = radians(cup.p[i]), a = radians(by_end ? twist.p[i] * t : twist.p[i]); const D3 y = line_turned(p->y, p->t, a), x = dcross(y, p->t);
        const bool one = half < widest * 1e-4;
        ADD(row, (uint32_t)o.positions.n);
        for (uint32_t k = 0; k <= (one ? 0 : across); k++) {
            const double u = one ? 0. : 2. * k / across - 1., e = fabs(u), side = u < 0. ? -1. : 1.;
            const double out = fabs(round) > 1e-6 ? (sin(lift + round * e) - sin(lift)) / round : cos(lift) * e, high = fabs(round) > 1e-6 ? (cos(lift) - cos(lift + round * e)) / round : sin(lift) * e;
            const D3 q = dadd(dadd(p->at, dmul(x, out * half * side)), dmul(y, high * half + wave.c[1] * e * e * sin(2. * PI_ * wave.c[0] * t + (u < 0. ? 1.9 : 0.))));
            ADD(o.positions, v3((float)q.c[0], (float)q.c[1], (float)q.c[2])); ADD(o.uvs.v, ((V2){{(float)((u + 1.) / 2.), (float)t}}));
        }
    }
    ADD(row, (uint32_t)o.positions.n);
    for (size_t i = 0; i + 1 < f.n; i++) {
        const uint32_t a = row.p[i], c = row.p[i + 1], na = c - a, nc = row.p[i + 2] - c;
        for (uint32_t k = 0; k < across; k++) {
            const uint32_t p = na > 1 ? a + k : a, q = na > 1 ? a + k + 1 : a, u = nc > 1 ? c + k : c, w = nc > 1 ? c + k + 1 : c;
            if (p != q) ADD(o.tris, (Tri){{p, w, q}});
            if (u != w) ADD(o.tris, (Tri){{p, u, w}});
        }
    }
    return call_set(s, (RShape){.is = SHAPE_MESH, .mesh = o}, &b);
}

const Native call_SHOOTS[] = {TAKES("at", do_at), TAKES("grow", do_grow)};
const Native call_STRIPS[] = {TAKES("strip", do_strip)};
const size_t call_N_SHOOTS = COUNT(call_SHOOTS), call_N_STRIPS = COUNT(call_STRIPS);
