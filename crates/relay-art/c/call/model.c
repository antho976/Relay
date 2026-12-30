// src/star_model.rs: the rest of `solid.*`, and `path.*`: copies, sweeps, rope, chain, threads, letters, cages, panels and mending. Lines
// and lambdas are worked out here (call/line.h); meshes are not.
#include "call/in.h"
#include "call/line.h"

#define TAU 6.28318530717958647692528676655900577
#define PI_ 3.14159265358979323846264338327950288
static D2 d2(double x, double y) { return (D2){{x, y}}; }
static Mem *mem(Star *s) { return store(s)->m; }
static double radians(double x) { return x * (PI_ / 180.); }
static double degrees(double x) { return x * (180. / PI_); }

double call_above(Bound *b, const char *n, double usual) {
    double v = real(b, n, usual);
    if (!(v > 0. && isfinite(v))) star_fail(b->s, "%s should be above zero, is %g", call_what(b, n), v);
    return v;
}
RRealOpt call_maybe(Bound *b, const char *n) { return has(b, n) ? (RRealOpt){true, call_above(b, n, 1.)} : (RRealOpt){0}; }
static RU32Opt maybe_many(Bound *b, const char *n) { RRealOpt t = call_maybe(b, n); return t.is ? (RU32Opt){true, t.v >= 4294967295. ? UINT32_MAX : t.v > 0. ? (uint32_t)t.v : 0} : (RU32Opt){0}; }
Text call_one_of(Bound *b, const char *name, const char *or, const char *const *all, size_t n) {
    Star *s = b->s; Text v = text(b, name, or);
    if (BAD) return v;
    for (size_t i = 0; i < n; i++) if (recipe_is(v, all[i])) return v;
    const char *near = star_nearest(s, v, all, n);
    if (near) star_fail(s, "%s has no %q; did you mean %q?", call_what(b, name), v, recipe_words(near)); else star_fail(s, "%s is one of %t, not %q", call_what(b, name), call_listed(s, all, n), v);
    return v;
}
#define ONE_OF(b, name, or, ...) call_one_of(b, name, or, (const char *const[]){__VA_ARGS__}, COUNT(((const char *const[]){__VA_ARGS__})))
static uint8_t axis_of(Bound *b, const char *n, const char *or) { Text t = ONE_OF(b, n, or, "x", "y", "z"); return recipe_is(t, "x") ? 0 : recipe_is(t, "y") ? 1 : 2; }
/// How many sides were asked for; 0 for as many as its length lets it have.
static uint32_t sides(Bound *b, uint32_t least_) { if (!has(b, "seg")) return 0; uint32_t n = count(b, "seg", 8, least_); return n > 32 ? 32 : n; }

/// Points in space, or flat on the ground.
D3s call_line(Star *s, Val v, const char *what) {
    D3s p = {0}; const Val *q, *in; size_t n = 0, k; bool good = true;
    if (!star_a_list(s, v, what, &q, &n)) return p;
    for (size_t i = 0; i < n && !BAD; i++) {
        if (!star_a_list(s, q[i], what, &in, &k)) return p;
        D3 at = {0};
        if (k == 2) { D2 f = vec2(s, q[i], what); at = d3(f.c[0], f.c[1], 0.); } else at = vec3(s, q[i], what);
        good = good && isfinite(at.c[0]) && isfinite(at.c[1]) && isfinite(at.c[2]);
        ADD(p, at);
    }
    if (!good) star_fail(s, "%s has a point that is no number", what);
    if (BAD) return p;
    D3s c = line_clean(mem(s), &p);
    if (c.n < 2) star_fail(s, "%s needs two points or more that differ, such as [(0, 0, 0), (1, 0, 0)] or path.spline(..)", what);
    return c;
}
static D3s path_of(Bound *b, const char *n) { Val v = got(b, n); return call_line(b->s, given(v) ? v : star_none(), call_what(b, n)); }
static RD3Opt up_of(Bound *b) {
    if (!has(b, "up")) return (RD3Opt){0};
    D3 u = vec3(b->s, got(b, "up"), call_what(b, "up"));
    if (!(dlen(u) > 1e-9)) star_fail(b->s, "%s should be a way, such as (0, 0, 1)", call_what(b, "up"));
    return (RD3Opt){true, line_way(u)};
}
typedef struct { Val *p; size_t n, cap; } Vals;
/// A number, or a function of 0 to 1 along it, at each of some places.
static Vals along(Bound *b, const char *name, const Reals *at, double usual) {
    Star *s = b->s; Vals o = {0}; Val v = got(b, name);
    bool same = !given(v) || numeric(v) || v.kind == V_TUPLE || v.kind == V_LIST;
    if (BAD) return o;
    LONG(o, at->n);
    for (size_t i = 0; i < at->n; i++) {
        if (same) { o.p[i] = given(v) ? v : star_num(usual); continue; }
        Val t = star_num(at->p[i]);
        o.p[i] = star_call(s, v, &t, 1);
        if (wrong(o.p[i])) { star_fail_in(s, "%s: ", call_what(b, name)); o.n = 0; return o; }
    }
    return o;
}
static Reals numbers(Bound *b, const char *name, const Reals *at, double usual) {
    Star *s = b->s; const char *what = call_what(b, name); Vals v = along(b, name, at, usual); Reals o = {0};
    for (size_t i = 0; i < v.n && !BAD; i++) { double x = num(s, v.p[i], what); if (!isfinite(x)) star_fail(s, "%s gives %g", what, x); ADD(o, x); }
    return o;
}
D2 call_pair(Star *s, Val v, const char *what) { if (numeric(v)) { double n = num(s, v, what); return (D2){{n, n}}; } return vec2(s, v, what); }

static RSide side_of(Bound *b, const char *usual) {
    static const char *const NAMES[] = {"top", "bottom", "front", "back", "sides", "all", "x", "-x", "y", "-y", "z", "-z"};
    static const float WAYS[12][3] = {{0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, 1, 0}, {0}, {0}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    Val v = got(b, "side");
    if (given(v) && !is_text(v)) {
        D3 w = vec3(b->s, v, call_what(b, "side"));
        if (dlen(w) < 1e-9) star_fail(b->s, "%s should be a way, such as (0, -1, 0)", call_what(b, "side"));
        return (RSide){.is = SIDE_WAY, .way = line_small(line_way(w))};
    }
    Text t = call_one_of(b, "side", usual, NAMES, COUNT(NAMES)); size_t i = 0;
    while (i + 1 < COUNT(NAMES) && !recipe_is(t, NAMES[i])) i++;
    return i == 4 ? (RSide){.is = SIDE_SIDES} : i == 5 ? (RSide){.is = SIDE_ALL} : (RSide){.is = SIDE_WAY, .way = v3(WAYS[i][0], WAYS[i][1], WAYS[i][2])};
}
static RD32Opt within_of(Bound *b) {
    RD32Opt o = {0};
    if (!has(b, "within")) return o;
    D3s c = call_points3(b->s, got(b, "within"), call_what(b, "within"));
    if (c.n != 2) star_fail(b->s, "%s is two corners of a box", call_what(b, "within"));
    if (star_failed(b->s)) return o;
    o.is = true;
    for (int k = 0; k < 3; k++) { o.v.c[0].c[k] = least(c.p[0].c[k], c.p[1].c[k]); o.v.c[1].c[k] = most(c.p[0].c[k], c.p[1].c[k]); }
    return o;
}
RShapes call_some(Star *s, Val v, const char *what) {
    RShapes o = {0}; const Val *p; size_t n = 0;
    if (v.kind != V_LIST && v.kind != V_TUPLE) { ADD(o, call_shape(s, v, what)); return o; }
    if (!star_a_list(s, v, what, &p, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) ADD(o, call_shape(s, p[i], what));
    if (!n) star_fail(s, "%s is an empty list", what);
    return o;
}
static RShape me(Val self) { return *(const RShape *)self.host->of; }
static RShapes only(Star *s, RShape a) { RShapes o = {0}; ADD(o, a); return o; }
static RShape model(Star *s, ROp op) { return solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, op)}); }
static RShape moved(Star *s, RShape of, Xf by) { return solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {of, by}}); }
static RShape mixed(Star *s, RShape of, const char *how, RShape with) { return solid_of(s, (RSolid){.is = SOLID_MIX, .mix = {of, recipe_words(how), only(s, with)}}); }
static RShape copies(Star *s, RShapes of, RU32Xfs at) { return model(s, (ROp){.is = OP_COPIES, .copies = {of, at}}); }
/// Each once, as it is.
static RU32Xfs as_they_are(Star *s, size_t n) { RU32Xfs at = {0}; for (size_t i = 0; i < n; i++) ADD(at, (RU32Xf){(uint32_t)i, xf_none()}); return at; }
static RShape lathe(Star *s, const D2 *p, size_t n, uint32_t seg) { return lathe_of(s, p, n, seg); }
#define LATHE(seg, ...) lathe(s, (const D2[]){__VA_ARGS__}, COUNT(((const D2[]){__VA_ARGS__})), seg)

static Val scattered(Bound *b, RShapes of) {
    Star *s = b->s; RScatter o = {.of = of}; Val v = got(b, "on");
    o.on = call_shape(s, given(v) ? v : star_none(), call_what(b, "on"));
    o.scale = has(b, "scale") ? call_pair(s, got(b, "scale"), call_what(b, "scale")) : (D2){{0.8, 1.2}};
    if (o.scale.c[0] <= 0. || o.scale.c[1] < o.scale.c[0]) star_fail(s, "%s is the least and the most, such as (.7, 1.3)", call_what(b, "scale"));
    v = got(b, "slope");
    o.slope = !given(v) ? (D2){{0., 180.}} : numeric(v) ? (D2){{0., num(s, v, "")}} : vec2(s, v, call_what(b, "slope"));
    if (has(b, "n")) {
        double n = num(s, got(b, "n"), call_what(b, "n"));
        if (!among(n, 1., 400000.)) star_fail(s, "%s is from 1 to 400,000, not %g", call_what(b, "n"), n); else o.n = (RU32Opt){true, (uint32_t)n};
    }
    o.density = call_maybe(b, "density");
    o.gap = call_maybe(b, "gap");
    if (has(b, "by")) o.by = NEW(RField, call_on_skin(s, got(b, "by"), call_what(b, "by")));
    o.seed = call_seeded(b);
    o.align = call_share(b, "align", 1.);
    o.turn = real(b, "turn", 360.);
    o.lean = within(real(b, "lean", 0.), 0., 90.);
    o.sink = real(b, "sink", 0.);
    o.overlap = flag(b, "overlap", false);
    return call_model(s, (ROp){.is = OP_SCATTER, .scatter = o});
}

static const char *const RIVETS[] = {"dome", "flat", "cone", "pyramid", "nail", "hex", "screw"};
static RShape rivet(Star *s, double r, Text how) {
    double z = -r * 0.3;
    if (recipe_is(how, "flat")) return LATHE(16, {{0., z}}, {{r * 0.92, z}}, {{r, 0.}}, {{r, r * 0.22}}, {{r * 0.86, r * 0.32}}, {{0., r * 0.34}});
    if (recipe_is(how, "cone")) return LATHE(16, {{0., z}}, {{r, z}}, {{r, 0.}}, {{r * 0.9, r * 0.12}}, {{r * 0.12, r * 1.25}}, {{0., r * 1.3}});
    if (recipe_is(how, "pyramid")) return moved(s, LATHE(4, {{0., z}}, {{r * 1.2, z}}, {{r * 1.2, r * 0.1}}, {{0., r * 0.95}}), xf_turn(2, 45.));
    if (recipe_is(how, "nail")) return LATHE(8, {{0., z}}, {{r, z}}, {{r, r * 0.1}}, {{r * 0.82, r * 0.3}}, {{r * 0.4, r * 0.38}}, {{0., r * 0.36}});
    if (recipe_is(how, "hex")) return LATHE(6, {{0., z}}, {{r, z}}, {{r, r * 0.5}}, {{r * 0.88, r * 0.62}}, {{0., r * 0.62}});
    if (recipe_is(how, "screw")) {
        RShape head = LATHE(20, {{0., z}}, {{r * 0.9, z}}, {{r, 0.}}, {{r * 0.94, r * 0.22}}, {{r * 0.7, r * 0.4}}, {{0., r * 0.48}});
        RShape slot = moved(s, (RShape){.is = SHAPE_BOX, .box = {d3(r * 1.5, r * 0.26, r * 0.7), 0., 1}}, xf_move(d3(0., 0., r * 0.55)));
        return copies(s, only(s, mixed(s, head, "cut", slot)), as_they_are(s, 1));
    }
    return LATHE(14, {{0., z}}, {{r, z}}, {{r, r * 0.06}}, {{r * 0.92, r * 0.34}}, {{r * 0.7, r * 0.58}}, {{r * 0.38, r * 0.7}}, {{0., r * 0.74}});
}

// ---- on a solid
Val call_on_array(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "array", 2, "n", "step", "rot", "scale");
    RU32Xfs at = {0}; Val many = got(&b, "n");
    // A grid when it counts three ways.
    if (!numeric(many)) {
        D3 n = vec3(s, many, call_what(&b, "n")); double all = 1. * n.c[0] * n.c[1] * n.c[2]; bool good = !(all > 200000.);
        for (int k = 0; k < 3; k++) good = good && !(n.c[k] < 1. || n.c[k] - trunc(n.c[k]) != 0.);
        if (!good) star_fail(s, "array() `n` is how many, or how many along x, y and z such as (4, 3, 1)");
        D3 z = three(&b, "step", d3(1., 1., 1.));
        if (BAD) return WRONG_;
        uint32_t x = (uint32_t)place(n.c[0]), y = (uint32_t)place(n.c[1]), up = (uint32_t)place(n.c[2]);
        for (uint32_t k = 0; k < up; k++) for (uint32_t j = 0; j < y; j++) for (uint32_t i = 0; i < x; i++) ADD(at, (RU32Xf){0, xf_move(d3(i * z.c[0], j * z.c[1], k * z.c[2]))});
        return call_solid(s, copies(s, only(s, me(self)), at));
    }
    uint32_t n = count(&b, "n", 2, 1);
    double scale = call_above(&b, "scale", 1.);
    D3 step = three(&b, "step", d3(1., 0., 0.)), rot = call_turned3(s, three(&b, "rot", d3(0., 0., 0.)), "array() `rot`");
    if (!BAD && n > 1 && scale == 1. && dlen(step) + dlen(rot) == 0.) star_fail(s, "array() `step` is 0 on every axis: all copies would lie in one place");
    if (BAD) return WRONG_;
    Xf move = xf_at(step, rot), size = xf_scale(d3(scale, scale, scale)), one = xf_after(&move, &size), x = xf_none();
    for (uint32_t i = 0; i < n; i++) { ADD(at, (RU32Xf){0, x}); x = xf_after(&x, &one); }
    return call_solid(s, copies(s, only(s, me(self)), at));
}
Val call_on_add(CALL_ARGS) {
    UNUSED_;
    RShape o = me(self); RShapes all = {0}; const Val *p; size_t n = 0; const Xf none = xf_none();
    // Added to one after another in a loop, they are one list and not a list in a list in a list.
    const ROpCopies *c = o.is == SHAPE_SOLID && o.solid->is == SOLID_MODEL && o.solid->model->is == OP_COPIES ? &o.solid->model->copies : NULL;
    bool list = c && c->at.n == c->of.n;
    for (size_t i = 0; list && i < c->at.n; i++) list = c->at.p[i].a == i && recipe_same(recipe_way_Xf(), &c->at.p[i].b, &none);
    if (list) for (size_t i = 0; i < c->of.n; i++) ADD(all, c->of.p[i]); else ADD(all, o);
    if (!star_items(s, a[0], &p, &n)) return WRONG_;
    for (size_t i = 0; i < n && !BAD; i++) ADD(all, call_shape(s, p[i], "add()"));
    return BAD ? WRONG_ : call_solid(s, copies(s, all, as_they_are(s, all.n)));
}
Val call_on_around(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "around", 1, "n", "axis", "r", "turn", "rise", "face");
    uint32_t n = count(&b, "n", 6, 1); int k = axis_of(&b, "axis", "z"); double r = real(&b, "r", 0.), turn = call_turned(s, real(&b, "turn", 360.), "around() `turn`"), rise = real(&b, "rise", 0.);
    double gaps = fabs(fabs(turn) - 360.) < 1e-9 && rise == 0. ? n : n > 2 ? n - 1 : 1;
    bool face = flag(&b, "face", true); RU32Xfs at = {0}; D3 out = {0};
    if (BAD) return WRONG_;
    out.c[k == 0 ? 1 : 0] = r;
    for (uint32_t i = 0; i < n; i++) {
        double t = turn * i / gaps; D3 up = {0};
        up.c[k] = rise * i / gaps;
        Xf round = xf_turn(k, t), off = xf_move(out), x = xf_after(&round, &off), back = xf_turn(k, -t), high = xf_move(up);
        if (!face) x = xf_after(&x, &back);
        ADD(at, (RU32Xf){0, xf_after(&high, &x)});
    }
    return call_solid(s, copies(s, only(s, me(self)), at));
}
/// Frames at `n` even places of a line, both ends among them unless it is closed.
static LineFrames stations(Star *s, const D3s *p, size_t n, bool closed, const RD3Opt *up) {
    size_t gaps = closed ? n : n > 2 ? n - 1 : 1, k = (240 + gaps - 1) / gaps; LineFrames o = {0};
    D3s e = line_even(mem(s), p, gaps * k, closed);
    LineFrames f = line_frames(mem(s), &e, closed, up->is ? &up->v : NULL);
    for (size_t i = 0; i < n; i++) if (i * k < f.n) ADD(o, f.p[i * k]);
    return o;
}
Val call_on_along(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "along", 1, "path", "n", "every", "twist", "scale", "up", "closed", "face");
    D3s p = path_of(&b, "path"); bool closed = flag(&b, "closed", false), some_ = has(&b, "n"); RRealOpt every = call_maybe(&b, "every"); double n = 0.;
    if (BAD) return WRONG_;
    if (some_) n = count(&b, "n", 2, 1);
    else if (every.is) n = most(round(line_length(&p, closed) / every.v), 1.) + (closed ? 0. : 1.);
    else STOP("along() needs `n` or `every`");
    if (n > 100000.) STOP("along() would make %g copies; make `every` larger", n);
    RD3Opt up = up_of(&b);
    if (BAD) return WRONG_;
    LineFrames f = stations(s, &p, place(n), closed, &up); Reals at = {0}; RU32Xfs put = {0};
    for (size_t i = 0; i < f.n; i++) ADD(at, (double)i / (double)((f.n > 2 ? f.n : 2) - 1));
    Reals scale = numbers(&b, "scale", &at, 1.), twist = numbers(&b, "twist", &at, 0.); bool face = flag(&b, "face", true);
    for (size_t i = 0; i < scale.n; i++) if (scale.p[i] <= 0.) { star_fail(s, "along() `scale` should stay above zero"); break; }
    if (BAD) return WRONG_;
    for (size_t i = 0; i < f.n; i++) {
        D3 x = d3(1., 0., 0.), y = d3(0., 1., 0.), z = d3(0., 0., 1.); double k = AT(scale, i), t = radians(AT(twist, i)); Xf m;
        if (face) { x = f.p[i].t; y = dmul(f.p[i].x, -1.); z = f.p[i].y; }
        y = line_turned(y, x, t); z = line_turned(z, x, t);
        for (int r = 0; r < 3; r++) { m.m[r][0] = x.c[r] * k; m.m[r][1] = y.c[r] * k; m.m[r][2] = z.c[r] * k; m.m[r][3] = f.p[i].at.c[r]; }
        ADD(put, (RU32Xf){0, m});
    }
    return call_solid(s, copies(s, only(s, me(self)), put));
}
Val call_on_scatter(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "scatter", 1, "on", "n", "density", "gap", "by", "seed", "align", "turn", "lean", "scale", "sink", "slope", "overlap");
    return scattered(&b, only(s, me(self)));
}
/// One side alone, for what is done to one face.
static V3 one_side(Bound *b, const char *usual) {
    const RSide o = side_of(b, usual);
    if (o.is != SIDE_WAY) star_fail(b->s, "%s is one side: \"top\" \"bottom\" \"front\" \"back\" \"x\" \"-x\", or a way", call_what(b, "side"));
    return o.way;
}
/// Where on a side: (a, b) on its own two axes, (x, y, z) on the solid, or a list of either; nothing: its middle.
static D3s spots_on(Bound *b, bool *near) {
    Star *s = b->s; D3s o = {0}; const Val v = got(b, "at"), *p; size_t n = 0; double x[3];
    if (!given(v)) return o;
    if (call_tried(s, v, x, 2)) { ADD(o, d3(x[0], x[1], 0.)); return o; }
    if (call_tried(s, v, x, 3)) { ADD(o, d3(x[0], x[1], x[2])); *near = true; return o; }
    if (!star_a_list(s, v, call_what(b, "at"), &p, &n)) return o;
    size_t flat = 0;
    for (size_t i = 0; i < n && !BAD; i++) {
        if (call_tried(s, p[i], x, 2)) { flat++; ADD(o, d3(x[0], x[1], 0.)); } else { const D3 q = vec3(s, p[i], call_what(b, "at")); ADD(o, q); }
    }
    if (!BAD && (!n || (flat && flat != n))) star_fail(s, "%s is places of two numbers each, on the side's own axes, or of three each, on the solid", call_what(b, "at"));
    if (n > 400) star_fail(s, "%s has %i places; 400 at most", call_what(b, "at"), (int64_t)n);
    *near = !flat;
    for (size_t i = 0; i < o.n; i++) if (!(fabs(o.p[i].c[0]) + fabs(o.p[i].c[1]) + fabs(o.p[i].c[2]) < 1e6)) star_fail(s, "%s has a place that is no number", call_what(b, "at"));
    return o;
}
/// A number: how wide a round one is; (wide, high); (wide, high, corner radius); or an outline.
static D2s stamp(Bound *b) {
    Star *s = b->s; const Val v = got(b, "shape"); const char *what = call_what(b, "shape"); D2s o = {0}; double x[3] = {0};
    if (numeric(v)) {
        const double d = num(s, v, what);
        if (!(d > 0. && d < 1e4)) star_fail(s, "%s should be above zero, is %g", what, d);
        for (int i = 0; i < 24; i++) ADD(o, d2(cos(TAU * i / 24.) * d / 2., sin(TAU * i / 24.) * d / 2.));
        return o;
    }
    if (call_tried(s, v, x, 3) || call_tried(s, v, x, 2)) {
        if (!call_tried(s, v, x, 3)) x[2] = 0.;
        if (!(x[0] > 0. && x[1] > 0. && x[0] < 1e4 && x[1] < 1e4)) { star_fail(s, "%s is (wide, high), both above zero", what); return o; }
        x[2] = within(x[2], 0., least(x[0], x[1]) / 2. * .999);
        if (x[2] > 0.) return call_rr(s, x[0], x[1], x[2], 5, 0., 0.);
        ADD(o, d2(-x[0] / 2., -x[1] / 2.)); ADD(o, d2(x[0] / 2., -x[1] / 2.)); ADD(o, d2(x[0] / 2., x[1] / 2.)); ADD(o, d2(-x[0] / 2., x[1] / 2.));
        return o;
    }
    o = call_points2(s, v, what);
    if (o.n < 3) star_fail(s, "%s is a number for a round one, (wide, high), (wide, high, corner radius), or an outline of three points or more", what);
    for (size_t i = 0; i < o.n; i++) if (!(fabs(o.p[i].c[0]) + fabs(o.p[i].c[1]) < 1e4)) { star_fail(s, "%s has a point that is no number", what); break; }
    return o;
}
static double leaning(Bound *b, const char *n, double usual) {
    const double d = real(b, n, usual);
    if (!(d >= -60. && d <= 60.)) star_fail(b->s, "%s is degrees from -60 to 60, is %g", call_what(b, n), d);
    return d;
}
static Val pressed(Bound *b, Val self, double deep) {
    RPress o = {.of = me(self), .outline = stamp(b), .deep = deep};
    o.at = spots_on(b, &o.near); o.way = one_side(b, "front"); o.turn = real(b, "turn", 0.); o.draft = leaning(b, "draft", 0.);
    return call_model(b->s, (ROp){.is = OP_PRESS, .press = o});
}
Val call_on_pocket(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "pocket", 1, "shape", "deep", "at", "side", "turn", "draft");
    const RRealOpt deep = call_maybe(&b, "deep");
    return pressed(&b, self, deep.is ? deep.v : 0.);
}
Val call_on_pad(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "pad", 2, "shape", "high", "at", "side", "turn", "draft");
    return pressed(&b, self, -call_above(&b, "high", .002));
}
/// The body with a seat turned out for each, and the screws that lie in them.
Val call_on_screws(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "screws", 2, "at", "r", "side", "how", "turn");
    const double r = call_above(&b, "r", .003), turn = real(&b, "turn", 20.); bool near = false; const D3s at = spots_on(&b, &near); const V3 way = one_side(&b, "front");
    const Text how = ONE_OF(&b, "how", "hex", "hex", "cross", "slot");
    if (BAD) return WRONG_;
    if (!at.n) STOP("screws() `at` is where each lies, such as [(-.02, .03), (.02, .03)]");
    RPress seat = {.of = me(self), .at = at, .near = near, .way = way, .deep = r * .5, .draft = 45.};
    for (int i = 0; i < 24; i++) ADD(seat.outline, d2(cos(TAU * i / 24.) * r * 1.05, sin(TAU * i / 24.) * r * 1.05));
    // Its head lies a little under the face, a hair narrower than its seat, its foot in the solid.
    RShape head = LATHE(24, {{0., r * -.56}}, {{r * .5, r * -.56}}, {{r * .97, r * -.1}}, {{r * .93, r * -.06}}, {{0., r * -.06}}), tool;
    if (recipe_is(how, "hex")) tool = LATHE(6, {{0., r * -.38}}, {{r * .5, r * -.38}}, {{r * .5, r * .2}}, {{0., r * .2}});
    else {
        tool = moved(s, (RShape){.is = SHAPE_BOX, .box = {d3(recipe_is(how, "slot") ? r * 2.2 : r * 1.2, r * .24, r * .6), 0., 1}}, xf_move(d3(0., 0., 0.)));
        if (recipe_is(how, "cross")) tool = mixed(s, tool, "join", (RShape){.is = SHAPE_BOX, .box = {d3(r * .24, r * 1.2, r * .6), 0., 1}});
    }
    head = mixed(s, head, "cut", tool);
    const Val body = call_model(s, (ROp){.is = OP_PRESS, .press = seat}), heads = call_model(s, (ROp){.is = OP_SEATS, .seats = {.of = head, .on = me(self), .at = at, .near = near, .way = way, .turn = turn}});
    if (BAD) return WRONG_;
    return star_tuple(s, (const Val[]){body, heads}, 2);
}
Val call_on_edges(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "edges", 0, "r", "cut", "inner", "but", "seg", "sharp", "within");
    REdges o = {.of = me(self), .r = real(&b, "r", .002)};
    o.cut = real(&b, "cut", o.r); o.inner = real(&b, "inner", 0.); o.seg = count(&b, "seg", 2, 1); o.sharp = real(&b, "sharp", 35.); o.within = within_of(&b);
    if (o.seg > 8) o.seg = 8;
    if (!(o.r >= 0. && o.cut >= 0. && o.inner >= 0. && o.r + o.cut + o.inner > 0. && o.r + o.cut + o.inner < 1e4)) star_fail(s, "edges() `r`, `cut` and `inner` are widths in metres, 0 to leave such edges sharp, and one of them above it");
    if (!(o.sharp >= 5. && o.sharp < 180.)) star_fail(s, "%s is the least turn that is an edge, 5 to 180 degrees, is %g", call_what(&b, "sharp"), o.sharp);
    if (has(&b, "but")) {
        const Val v = got(&b, "but"), *p = &v; size_t n = 1;
        if (!is_text(v) && !star_a_list(s, v, call_what(&b, "but"), &p, &n)) return WRONG_;
        if (n > 6) STOP("edges() `but` is six sides at most");
        for (size_t i = 0; i < n; i++) {
            static const char *const NAMES[] = {"top", "bottom", "front", "back", "x", "-x", "y", "-y", "z", "-z"};
            static const double WAYS[10][3] = {{0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, 1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
            size_t k = 0;
            if (is_text(p[i])) while (k < COUNT(NAMES) && !recipe_is(said(p[i]), NAMES[k])) k++; else k = COUNT(NAMES);
            if (k == COUNT(NAMES)) STOP("edges() `but` is sides whose rims stay sharp, of %t", call_listed(s, NAMES, COUNT(NAMES)));
            ADD(o.but, d3(WAYS[k][0], WAYS[k][1], WAYS[k][2]));
        }
    }
    return call_model(s, (ROp){.is = OP_EDGES, .edges = o});
}
Val call_on_hollow(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "hollow", 1, "wall", "open");
    ROpHollow o = {.of = me(self), .wall = call_above(&b, "wall", .002)};
    static const char *const NAMES[] = {"top", "bottom", "front", "back", "x", "-x", "shut"};
    static const double WAYS[6][3] = {{0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, 1, 0}, {1, 0, 0}, {-1, 0, 0}};
    const Text t = call_one_of(&b, "open", "top", NAMES, COUNT(NAMES));
    for (size_t i = 0; i < 6; i++) if (recipe_is(t, NAMES[i])) o.open = (RD3Opt){true, d3(WAYS[i][0], WAYS[i][1], WAYS[i][2])};
    return call_model(s, (ROp){.is = OP_HOLLOW, .hollow = o});
}
Val call_on_draft(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "draft", 1, "deg", "side");
    return call_model(s, (ROp){.is = OP_LEAN, .lean = {me(self), leaning(&b, "deg", 2.), one_side(&b, "front")}});
}
Val call_on_rivets(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "rivets", 1, "every", "r", "inset", "side", "how", "head", "fill", "corners", "within");
    RStuds o = {.on = me(self), .every = call_above(&b, "every", 0.05)}; double r = call_above(&b, "r", o.every * 0.12);
    if (has(&b, "head")) o.of = call_shape(s, got(&b, "head"), call_what(&b, "head")); else o.of = rivet(s, r, call_one_of(&b, "how", "dome", RIVETS, COUNT(RIVETS)));
    o.side = side_of(&b, "all"); o.inset = most(real(&b, "inset", r * 2.2), 0.); o.fill = flag(&b, "fill", false); o.corners = flag(&b, "corners", false); o.within = within_of(&b);
    return call_model(s, (ROp){.is = OP_STUDS, .studs = o});
}
Val call_on_lattice(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "lattice", 1, "fn", "n");
    Val v = got(&b, "n"), f = got(&b, "fn"); D3 many = d3(4., 4., 4.); RLattice o = {.of = me(self)};
    if (given(v)) { if (numeric(v)) { double x = num(s, v, ""); many = d3(x, x, x); } else many = vec3(s, v, call_what(&b, "n")); }
    for (int k = 0; k < 3; k++) if (many.c[k] - trunc(many.c[k]) != 0. || !among(many.c[k], 2., 16.)) star_fail(s, "lattice() `n` is from 2 to 16 points a side");
    if (BAD) return WRONG_;
    for (int k = 0; k < 3; k++) o.n.v[k] = (uint32_t)many.c[k];
    for (uint32_t k = 0; k < o.n.v[2]; k++) for (uint32_t j = 0; j < o.n.v[1]; j++) for (uint32_t i = 0; i < o.n.v[0]; i++) {
        Val r = star_call(s, f, (const Val[]){star_num((double)i / (o.n.v[0] - 1)), star_num((double)j / (o.n.v[1] - 1)), star_num((double)k / (o.n.v[2] - 1))}, 3); D3 by = {0};
        if (wrong(r)) return star_fail_in(s, "lattice() `fn`: ");
        if (r.kind != V_NONE) by = vec3(s, r, "lattice() `fn(x, y, z)`");
        if (BAD) return WRONG_;
        if (!isfinite(by.c[0]) || !isfinite(by.c[1]) || !isfinite(by.c[2])) STOP("lattice() `fn` gives something that is no number");
        ADD(o.push, line_small(by));
    }
    return call_model(s, (ROp){.is = OP_LATTICE, .lattice = o});
}
Val call_on_follow(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "follow", 1, "path", "axis", "fit", "closed", "up");
    RFollow o = {.of = me(self), .path = path_of(&b, "path")}; o.closed = flag(&b, "closed", false);
    if (BAD) return WRONG_;
    if (o.path.n < 200) o.path = line_even(mem(s), &o.path, 240, o.closed);
    o.axis = axis_of(&b, "axis", "x"); o.up = up_of(&b); o.fit = flag(&b, "fit", o.closed);
    return call_model(s, (ROp){.is = OP_FOLLOW, .follow = o});
}
Val call_on_wrap(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "wrap", 1, "on", "way", "offset");
    RWrap o = {.of = me(self)};
    if (has(&b, "way")) {
        D3 w = vec3(s, got(&b, "way"), call_what(&b, "way"));
        if (!(dlen(w) > 1e-9)) star_fail(s, "wrap() `way` is the way it is laid, such as (0, 0, -1)");
        o.way = (RV3Opt){true, line_small(line_way(w))};
    }
    o.on = call_shape(s, got(&b, "on"), call_what(&b, "on")); o.off = real(&b, "offset", 0.);
    return call_model(s, (ROp){.is = OP_WRAP, .wrap = o});
}
Val call_on_inset(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "inset", 2, "by", "deep", "side", "bev", "within");
    RPanel o = {.of = me(self), .deep = real(&b, "deep", 0.01)};
    if (o.deep == 0. || !isfinite(o.deep)) star_fail(s, "inset() `deep` should not be zero; less than zero stands out");
    o.side = side_of(&b, "all"); o.inset = most(real(&b, "by", 0.), 0.); o.bev = most(real(&b, "bev", 0.), 0.); o.within = within_of(&b);
    return call_model(s, (ROp){.is = OP_PANEL, .panel = o});
}
Val call_on_extrude(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "extrude", 1, "by", "side", "inset", "bev", "within");
    RPanel o = {.of = me(self), .deep = -real(&b, "by", 0.)};
    if (o.deep == 0. || !isfinite(o.deep)) star_fail(s, "extrude() `by` should not be zero");
    o.side = side_of(&b, "top"); o.inset = most(real(&b, "inset", 0.), 0.); o.bev = most(real(&b, "bev", 0.), 0.); o.within = within_of(&b);
    return call_model(s, (ROp){.is = OP_PANEL, .panel = o});
}
Val call_on_grooves(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "grooves", 0, "every", "axis", "at", "w", "deep");
    RGrooves o = {.of = me(self)}; Val v = got(&b, "at"); const Val *p; size_t n = 0;
    if (given(v)) { if (numeric(v)) ADD(o.at, num(s, v, "")); else if (star_a_list(s, v, call_what(&b, "at"), &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(o.at, num(s, p[i], call_what(&b, "at"))); }
    o.every = call_maybe(&b, "every");
    if (!o.every.is && !o.at.n) star_fail(s, "grooves() needs `every` or `at`");
    o.w = call_above(&b, "w", 0.004); o.axis = axis_of(&b, "axis", "z"); o.deep = call_above(&b, "deep", o.w);
    return call_model(s, (ROp){.is = OP_GROOVES, .grooves = o});
}
Val call_on_greeble(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "greeble", 1, "size", "high", "side", "inset", "share", "seed", "within");
    RGreeble o = {.on = me(self), .size = call_above(&b, "size", 0.1)};
    o.side = side_of(&b, "top"); o.high = call_above(&b, "high", o.size * 0.25); o.inset = most(real(&b, "inset", o.size * 0.1), 0.); o.share = call_share(&b, "share", 0.85); o.seed = call_seeded(&b); o.within = within_of(&b);
    return call_model(s, (ROp){.is = OP_GREEBLE, .greeble = o});
}
static Val fused(Bound *b, RFuse o, const char *cell) { o.cell = call_maybe(b, cell); o.tris = maybe_many(b, "tris"); return call_model(b->s, (ROp){.is = OP_FUSE, .fuse = o}); }
Val call_on_blend(CALL_ARGS) {
    UNUSED_;
    static const char *const N[] = {"r", "fine", "tris"};
    BOUND(b);
    if (!star_bind(s, &b, "blend", N, COUNT(N), 0, star_tuple(s, NULL, 0), a[1])) return WRONG_;
    RFuse o = {.of = only(s, me(self))}; const Val *p; size_t n = 0;
    if (!star_items(s, a[0], &p, &n)) return WRONG_;
    for (size_t i = 0; i < n && !BAD; i++) { RShapes l = call_some(s, p[i], "what blend() takes"); for (size_t k = 0; k < l.n; k++) ADD(o.of, l.p[k]); }
    if (o.of.n < 2) star_fail(s, "blend() needs another solid; one alone is made one skin by remesh(voxel=..)");
    o.r = call_above(&b, "r", 0.05);
    return fused(&b, o, "fine");
}
Val call_on_offset(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "offset", 1, "by", "fine", "tris");
    double grow = real(&b, "by", 0.);
    if (grow == 0. || !isfinite(grow)) star_fail(s, "offset() `by` should not be zero");
    return fused(&b, (RFuse){.of = only(s, me(self)), .grow = grow}, "fine");
}
Val call_on_remesh(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "remesh", 0, "edge", "sharp", "voxel", "tris");
    if (has(&b, "voxel")) return fused(&b, (RFuse){.of = only(s, me(self))}, "voxel");
    RRealOpt edge = call_maybe(&b, "edge"); double sharp = within(real(&b, "sharp", 35.), 1., 180.);
    return call_model(s, (ROp){.is = OP_REMESH, .remesh = {me(self), edge.is ? edge.v : 0., sharp}});
}
Val call_on_mend(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "mend", 0, "weld", "loose", "close");
    RMend o = {.of = me(self), .weld = most(real(&b, "weld", 0.), 0.)}; o.loose = call_share(&b, "loose", 0.02); o.close = flag(&b, "close", true);
    return call_model(s, (ROp){.is = OP_MEND, .mend = o});
}
Val call_on_fit(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "fit", 0, "size", "height", "pivot", "up");
    RFit o = {.of = me(self), .size = call_maybe(&b, "size")}; o.height = call_maybe(&b, "height");
    o.pivot = ONE_OF(&b, "pivot", "base", "base", "centre", "center", "corner", "keep");
    if (recipe_is(o.pivot, "center")) o.pivot = T("centre");
    o.up = ONE_OF(&b, "up", "z", "z", "y", "-y", "x", "-x", "-z");
    return call_model(s, (ROp){.is = OP_FIT, .fit = o});
}
Val call_on_trim(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "trim", 2, "v0", "v1", "along");
    double from = real(&b, "v0", 0.), to = real(&b, "v1", 1.);
    if (from == to) star_fail(s, "trim() needs a band with a width, such as trim(0, .25)");
    if (!BAD && (from < -1e-9 || to < -1e-9 || from > 1. + 1e-9 || to > 1. + 1e-9)) star_fail(s, "trim() `v0` and `v1` are shares of the picture's height, 0 to 1, not %g and %g", from, to);
    return call_model(s, (ROp){.is = OP_TRIM, .trim = {me(self), {{from, to}}, axis_of(&b, "along", "x")}});
}
static Val point3(Star *s, D3 p) { return star_tuple(s, (const Val[]){star_num(p.c[0]), star_num(p.c[1]), star_num(p.c[2])}, 3); }
Val call_on_bounds(CALL_ARGS) {
    UNUSED_;
    D3 c[2]; RShape o = me(self);
    if (!store(s)->help->bounds) return call_later(s, "solid.bounds");
    if (!store(s)->help->bounds(s, &o, c)) return WRONG_;
    return star_tuple(s, (const Val[]){point3(s, c[0]), point3(s, c[1])}, 2);
}
Val call_on_on(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "on", 1, "at", "way");
    D3 from = vec3(s, got(&b, "at"), "on() `at`"), way = three(&b, "way", d3(0., 0., -1.)); RShape o = me(self); Xf at;
    if (!BAD && !(dlen(way) > 1e-12)) star_fail(s, "on() `way` is the direction to look in, such as (0, 1, 0), not (0, 0, 0)");
    if (BAD) return WRONG_;
    if (!store(s)->help->on) return call_later(s, "solid.on");
    return store(s)->help->on(s, &o, from, way, &at) ? star_host(s, &call_XF, NEW(Xf, at)) : WRONG_;
}

// ---- solid.*
static D2s section_of(Star *s, Val v) {
    D2s p = call_points2(s, v, "solid.sweep() `section`"), o = {0};
    for (size_t i = 0; i < p.n && !BAD; i++) if (!i || p.p[i].c[0] != p.p[i - 1].c[0] || p.p[i].c[1] != p.p[i - 1].c[1]) ADD(o, p.p[i]);
    if (o.n > 1 && o.p[0].c[0] == o.p[o.n - 1].c[0] && o.p[0].c[1] == o.p[o.n - 1].c[1]) o.n--;
    if (o.n < 3) star_fail(s, "solid.sweep() `section` needs three points or more");
    return o;
}
CALL(do_sweep) {
    UNUSED_;
    OPTIONS(b, "solid.sweep", 2, "section", "path", "size", "scale", "twist", "bend", "closed", "cap", "up", "seg", "at", "rot", "m");
    RSweep o = {.path = path_of(&b, "path")}; o.closed = flag(&b, "closed", false);
    double bend = real(&b, "bend", 0.);
    if (BAD) return WRONG_;
    if (bend > 0.) {
        D3s p = {0}; const D3 *q = o.path.p; size_t n = o.path.n;
        if (o.closed) { D3 mid; for (int k = 0; k < 3; k++) mid.c[k] = q[n - 1].c[k] + (q[0].c[k] - q[n - 1].c[k]) * 0.5; ADD(p, mid); for (size_t i = 0; i < n; i++) ADD(p, q[i]); ADD(p, mid); } else p = o.path;
        D3s bent = call_bend(s, &p, bend);
        o.path = line_clean(mem(s), &bent);
        if (o.closed && o.path.n) o.path.n--;
    }
    Val v = got(&b, "section"), scale = got(&b, "scale"), twist = got(&b, "twist"); bool run_of = !strcmp(star_type(v), "function");
    // What changes on the way needs places to change at.
    if (((given(scale) && !numeric(scale)) || given(twist) || run_of) && o.path.n < 24) o.path = line_even(mem(s), &o.path, 48, o.closed);
    double total = most(line_length(&o.path, o.closed), 1e-12), run = 0.; Reals at = {0};
    for (size_t i = 0; i < o.path.n; i++) { if (i) run += dlen(dsub(o.path.p[i], o.path.p[i - 1])); ADD(at, run / total); }
    if (is_text(v)) {
        Text name = call_one_of(&b, "section", "", line_SECTIONS, COUNT(line_SECTIONS));
        // Of a named one alone: with points of one's own it is not looked at, which is an error (`unread`).
        D2 size = has(&b, "size") ? call_pair(s, got(&b, "size"), call_what(&b, "size")) : (D2){{0.05, 0.05}};
        if (size.c[0] <= 0. || size.c[1] <= 0.) star_fail(s, "solid.sweep() `size` should be above zero");
        uint32_t seg = count(&b, "seg", 16, 3);
        if (BAD) return WRONG_;
        ADD(o.sections, line_section(mem(s), call_say(s, "%.*s", (int)name.n, name.p), size.c[0], size.c[1], seg));
    } else if (run_of) { Vals l = along(&b, "section", &at, 0.); for (size_t i = 0; i < l.n && !BAD; i++) ADD(o.sections, section_of(s, l.p[i])); }
    else ADD(o.sections, section_of(s, v));
    for (size_t i = 0; i < o.sections.n && !BAD; i++) if (o.sections.p[i].n != o.sections.p[0].n) star_fail(s, "solid.sweep() `section(t)` should give the same number of points all the way");
    if (BAD) return WRONG_;
    if (o.sections.n && line_area2(&o.sections.p[0]) < 0.) for (size_t i = 0; i < o.sections.n; i++) { D2s *p = &o.sections.p[i]; for (size_t k = 0, e = p->n; k + 1 < e; k++) { D2 x = p->p[k]; p->p[k] = p->p[--e]; p->p[e] = x; } }
    if (given(scale)) { Vals l = along(&b, "scale", &at, 1.); for (size_t i = 0; i < l.n && !BAD; i++) ADD(o.scale, call_pair(s, l.p[i], "solid.sweep() `scale`")); } else ADD(o.scale, (D2){{1., 1.}});
    for (size_t i = 0; i < o.scale.n; i++) for (int k = 0; k < 2; k++) if (!isfinite(o.scale.p[i].c[k]) || o.scale.p[i].c[k] < 0.) star_fail(s, "solid.sweep() `scale` should not be less than zero");
    o.twist = numbers(&b, "twist", &at, 0.);
    // One number is how far it has turned by the end.
    if (given(twist) && numeric(twist)) for (size_t i = 0; i < o.twist.n; i++) o.twist.p[i] *= AT(at, i);
    Val cap = got(&b, "cap"); const Val *p; size_t n = 0;
    o.cap = (RBool2){{true, true}};
    if (cap.kind == V_BOOL) o.cap = (RBool2){{cap.b, cap.b}};
    else if (given(cap) && star_a_list(s, cap, call_what(&b, "cap"), &p, &n)) { if (n == 2) o.cap = (RBool2){{star_true(p[0]), star_true(p[1])}}; else star_fail(s, "solid.sweep() `cap` is True, False or two of them"); }
    o.up = up_of(&b);
    return call_set(s, model(s, (ROp){.is = OP_SWEEP, .sweep = o}), &b);
}
CALL(do_rope) {
    UNUSED_;
    OPTIONS(b, "solid.rope", 2, "path", "r", "strands", "pitch", "closed", "seg", "bound");
    RRope o = {.how = T("laid"), .r = call_above(&b, "r", 0.01)};
    o.path = path_of(&b, "path"); o.strands = count(&b, "strands", 3, 2); if (o.strands > 24) o.strands = 24;
    o.pitch = call_above(&b, "pitch", o.r * 7.); o.closed = flag(&b, "closed", false); o.seg = sides(&b, 3); o.bound = flag(&b, "bound", false);
    return call_model(s, (ROp){.is = OP_ROPE, .rope = o});
}
CALL(do_braid) {
    UNUSED_;
    OPTIONS(b, "solid.braid", 2, "path", "r", "strands", "pitch", "closed", "seg", "bound");
    RRope o = {.r = call_above(&b, "r", 0.01)}; uint32_t n = o.strands = count(&b, "strands", 3, 3);
    if (n != 3 && (n % 2 == 1 || n > 32)) star_fail(s, "solid.braid() `strands` is 3 (flat), or 4, 6, 8 .. 32 (round), not %i", (int64_t)n);
    o.how = n == 3 ? T("flat") : T("round");
    o.path = path_of(&b, "path"); o.pitch = call_above(&b, "pitch", n == 3 ? o.r * 5.6 : o.r * 6.); o.closed = flag(&b, "closed", false); o.seg = sides(&b, 3); o.bound = flag(&b, "bound", false);
    return call_model(s, (ROp){.is = OP_ROPE, .rope = o});
}
CALL(do_chain) {
    UNUSED_;
    OPTIONS(b, "solid.chain", 2, "path", "wire", "length", "width", "how", "turn", "closed", "seg");
    RChain o = {.wire = call_above(&b, "wire", 0.005)}; double w = o.wire;
    o.how = ONE_OF(&b, "how", "oval", "oval", "round", "square", "stud");
    bool round = recipe_is(o.how, "round");
    o.link.c[0] = call_above(&b, "length", w * (round ? 5.6 : 5.)); o.link.c[1] = call_above(&b, "width", w * (round ? 5.6 : recipe_is(o.how, "stud") ? 3.9 : 3.5));
    if (o.link.c[0] < w * 3.4 || o.link.c[1] < w * 3.1) star_fail(s, "%s", call_say(s, "solid.chain() links should be longer than 3.4 and wider than 3.1 times the wire (%.4f and %.4f m), or the next would not go through", w * 3.4, w * 3.1));
    o.path = path_of(&b, "path"); o.turn = real(&b, "turn", 90.);
    double goes = 0.;
    for (size_t i = 0; i + 1 < o.path.n; i++) { D3 d; for (int k = 0; k < 3; k++) d.c[k] = o.path.p[i + 1].c[k] - o.path.p[i].c[k]; goes += dlen(d); }
    if (!BAD && goes < o.link.c[0]) star_fail(s, "solid.chain(): one link of %g m wire is %g m long, and the path only %s", w, o.link.c[0], call_say(s, "%.3g", goes));
    o.closed = flag(&b, "closed", false); o.seg = sides(&b, 4);
    return call_model(s, (ROp){.is = OP_CHAIN, .chain = o});
}
CALL(do_spring) {
    UNUSED_;
    OPTIONS(b, "solid.spring", 2, "r", "h", "turns", "wire", "r2", "seg", "at", "rot", "m");
    double r = call_above(&b, "r", 0.02), h = call_above(&b, "h", 0.1), turns = call_above(&b, "turns", 8.), wire = call_above(&b, "wire", r * 0.16);
    if (wire * turns > h * 1.02) star_fail(s, "solid.spring() cannot be %g m high: %g turns of %g m wire lie %s m high touching", h, turns, wire, call_say(s, "%.3f", wire * turns));
    double r2 = call_above(&b, "r2", r); size_t n = place(turns * 24.);
    if (!BAD && wire / 2. >= least(r, r2)) star_fail(s, "solid.spring() `wire` is %g m thick, more than twice its radius of %g: nothing is left inside", wire, least(r, r2));
    RShapeTube o = {.cap = true};
    if (n > 20000) n = 20000;
    if (BAD) return WRONG_;
    // Close for the first and the last turn, then open.
    double close = turns > 3. && h > wire * turns * 1.2 ? 1. : 0., free_ = (h - wire - 2. * close * wire) / most(turns - 2. * close, 1e-9);
    for (size_t i = 0; i <= n; i++) {
        double t = turns * (double)i / (double)n, z = wire / 2. + (t < close ? t * wire : t > turns - close ? h - wire - (turns - t) * wire : close * wire + (t - close) * free_), k = r + (r2 - r) * (double)i / (double)n;
        ADD(o.pts, d3(k * cos(TAU * t), k * sin(TAU * t), z)); ADD(o.radii, wire / 2.);
    }
    o.seg = count(&b, "seg", 10, 3);
    return call_set(s, (RShape){.is = SHAPE_TUBE, .tube = o}, &b);
}
/// From one turn of a thread `h` long to the next. A bolt's and a nut's are bounded as one by itself is: a thousandth of a millimetre was minutes and gigabytes.
static double pitch_of(Bound *b, double r, double h) {
    double o = call_above(b, "pitch", r * 0.3);
    if (h / o > 2000.) star_fail(b->s, "%s of %g makes %s turns; that is a job for a picture", call_what(b, "pitch"), o, call_say(b->s, "%.0f", h / o));
    return o;
}
static RShape thread(Bound *b, double r, double h) {
    Star *s = b->s; RThread o = {.r = r, .h = h, .pitch = pitch_of(b, r, h)};
    o.deep = call_above(b, "deep", o.pitch * 0.55);
    if (o.deep >= r * 0.9) star_fail(s, "%s should be less than its radius", call_what(b, "deep"));
    o.seg = count(b, "seg", 24, 8);
    return model(s, (ROp){.is = OP_THREAD, .thread = o});
}
CALL(do_thread) {
    UNUSED_;
    OPTIONS(b, "solid.thread", 2, "r", "h", "pitch", "deep", "seg", "at", "rot", "m");
    double r = call_above(&b, "r", 0.01), h = call_above(&b, "h", 0.05); RShape o = thread(&b, r, h);
    return call_set(s, o, &b);
}
CALL(do_bolt) {
    UNUSED_;
    OPTIONS(b, "solid.bolt", 2, "r", "l", "head", "thread", "pitch", "seg", "at", "rot", "m");
    double r = call_above(&b, "r", 0.005), l = call_above(&b, "l", 0.04); uint32_t seg = count(&b, "seg", 24, 8);
    double cut = real(&b, "thread", most(l * 0.6, least(r * 5., l * 0.9)));
    Text how = ONE_OF(&b, "head", "hex", "hex", "square", "round", "socket", "eye");
    if (BAD) return WRONG_;
    cut = within(cut, 0., l * 0.97);
    double hr = r * 1.8, hh = r * 1.3; RShapes all = {0};
    if (recipe_is(how, "round")) ADD(all, LATHE(seg, {{0., -hh}}, {{hr * 0.5, -hh * 0.94}}, {{hr * 0.86, -hh * 0.62}}, {{hr, -hh * 0.16}}, {{hr, 0.}}, {{0., 0.}}));
    else if (recipe_is(how, "socket")) ADD(all, LATHE(seg, {{0., -hh * 0.45}}, {{r * 0.8, -hh * 0.45}}, {{r * 0.8, -hh * 1.5}}, {{hr * 0.88, -hh * 1.5}}, {{hr * 0.93, -hh * 1.42}}, {{hr * 0.93, 0.}}, {{0., 0.}}));
    else if (recipe_is(how, "eye")) {
        RShapeTube t = {.seg = 12, .closed = true};
        for (int i = 0; i < 24; i++) { double a_ = TAU * i / 24.; ADD(t.pts, d3(r * 2.4 * cos(a_), 0., r * 2.4 * sin(a_))); ADD(t.radii, r * 0.8); }
        ADD(all, moved(s, (RShape){.is = SHAPE_TUBE, .tube = t}, xf_move(d3(0., 0., -r * 2.6))));
    } else {
        // Six or four sides with the corners turned off on the outer face.
        uint32_t n = recipe_is(how, "square") ? 4 : 6; double k = hr / cos(PI_ / n);
        RShape body = LATHE(n, {{0., -hh}}, {{k, -hh}}, {{k, 0.}}, {{0., 0.}}), round = LATHE(seg > 24 ? seg : 24, {{0., -hh * 1.01}}, {{hr * 0.96, -hh * 1.01}}, {{hr * 1.3, -hh * 0.62}}, {{hr * 1.3, hh * 0.1}}, {{0., hh * 0.1}});
        ADD(all, mixed(s, body, "keep", round));
    }
    double foot = l - cut, deep = r * 0.17;
    ADD(all, LATHE(seg, {{0., -hh * 0.3}}, {{r, -hh * 0.3}}, {{r, most(foot - deep, 0.)}}, {{(r - deep) * 0.97, most(foot, deep)}}, {{(r - deep) * 0.97, least(foot + r * 0.1, l)}}, {{0., least(foot + r * 0.1, l)}}));
    RU32Xfs at = as_they_are(s, 2);
    if (cut > 0.) {
        double pitch = pitch_of(&b, r, cut);
        ADD(all, model(s, (ROp){.is = OP_THREAD, .thread = {r, cut, pitch, deep, seg, false}}));
        ADD(at, (RU32Xf){2, xf_move(d3(0., 0., foot))});
    }
    return call_set(s, copies(s, all, at), &b);
}
CALL(do_nut) {
    UNUSED_;
    OPTIONS(b, "solid.nut", 1, "r", "h", "sides", "pitch", "seg", "at", "rot", "m");
    double r = call_above(&b, "r", 0.005), h = call_above(&b, "h", r * 1.6); uint32_t n = count(&b, "sides", 6, 3), seg = count(&b, "seg", 24, 8);
    if (n > 12) n = 12;
    double hr = r * 1.8, k = hr / cos(PI_ / n), pitch = pitch_of(&b, r, h * 1.5);
    if (BAD) return WRONG_;
    RShape body = LATHE(n, {{0., 0.}}, {{k, 0.}}, {{k, h}}, {{0., h}}), round = LATHE(seg > 24 ? seg : 24, {{0., -h * 0.01}}, {{hr * 0.97, -h * 0.01}}, {{hr * 1.3, h * 0.2}}, {{hr * 1.3, h * 0.8}}, {{hr * 0.97, h * 1.01}}, {{0., h * 1.01}});
    RShape bore = moved(s, model(s, (ROp){.is = OP_THREAD, .thread = {r * 1.02, h * 1.5, pitch, r * 0.17, seg, false}}), xf_move(d3(0., 0., -h * 0.25)));
    return call_set(s, mixed(s, mixed(s, body, "keep", round), "cut", bore), &b);
}
CALL(do_rivet) {
    UNUSED_;
    OPTIONS(b, "solid.rivet", 1, "r", "how", "at", "rot", "m");
    double r = call_above(&b, "r", 0.005); Text how = call_one_of(&b, "how", "dome", RIVETS, COUNT(RIVETS));
    return call_set(s, rivet(s, r, how), &b);
}
static D2s circle(Star *s, double r, size_t n) { D2s o = {0}; for (size_t i = 0; i < n; i++) { double a = TAU * (double)i / (double)n; ADD(o, (D2){{r * cos(a), r * sin(a)}}); } return o; }
static RShape sheet(D2s outer, RD2sList holes, double t, double bev) { return (RShape){.is = SHAPE_SHEET, .sheet = {outer, holes, t, bev, 1}}; }
CALL(do_gear) {
    UNUSED_;
    OPTIONS(b, "solid.gear", 2, "teeth", "module", "t", "hole", "spokes", "helix", "ring", "bev", "at", "rot", "m");
    uint32_t n = count(&b, "teeth", 20, 6); double m = call_above(&b, "module", 0.005);
    if (n > 400) n = 400;
    double r = n * m / 2., t = call_above(&b, "t", r * 0.3), bev = most(real(&b, "bev", m * 0.08), 0.); RD2sList holes = {0};
    bool ring = flag(&b, "ring", false);
    if (BAD) return WRONG_;
    if (ring) { ADD(holes, line_gear(mem(s), n, m, true)); return call_set(s, sheet(circle(s, r + m * 4., 96), holes, t, bev), &b); }
    double hole = most(real(&b, "hole", r * 0.2), 0.);
    if (hole >= r - m * 2.) star_fail(s, "solid.gear() `hole` of %g leaves nothing of a gear %s m in radius", hole, call_say(s, "%.4f", r));
    if (hole > 0.) ADD(holes, circle(s, hole, 32));
    uint32_t spokes = count(&b, "spokes", 0, 0);
    if (spokes > 16) spokes = 16;
    // Windows between a hub and a rim.
    double from = most(hole, r * 0.12) * 1.7, to = r - m * 3.2;
    if (spokes > 1 && to > from * 1.15) for (uint32_t k = 0; k < spokes; k++) {
        double mid = TAU * (k + 0.5) / spokes, half = TAU / spokes / 2., w = r * 0.075; D2s one = {0};
        for (int back = 0; back < 2; back++) for (int i = 0; i <= 8; i++) {
            double q = back ? from : to, u = back ? 1. - i / 4. : i / 4. - 1., x = mid + u * (half - least(w / q, half * 0.8));
            ADD(one, (D2){{q * cos(x), q * sin(x)}});
        }
        ADD(holes, one);
    }
    RShape g = sheet(line_gear(mem(s), n, m, false), holes, t, bev); double helix = real(&b, "helix", 0.);
    // The teeth slant by so many degrees at the rim.
    if (helix != 0.) g = solid_of(s, (RSolid){.is = SOLID_WARP, .warp = {.of = g, .how = T("twist"), .amount = degrees(t * tan(radians(within(helix, -60., 60.))) / r), .axis = 2}});
    return call_set(s, g, &b);
}
CALL(do_grille) {
    UNUSED_;
    OPTIONS(b, "solid.grille", 3, "w", "h", "cell", "wall", "t", "how", "rim", "bev", "at", "rot", "m");
    double w = call_above(&b, "w", 1.), h = call_above(&b, "h", 1.), cell = call_above(&b, "cell", 0.05), wall = call_above(&b, "wall", cell * 0.18);
    if (wall >= cell * 0.95) star_fail(s, "solid.grille() `wall` should be less than `cell`");
    if (w * h / (cell * cell) > 40000.) star_fail(s, "solid.grille() would have over 40,000 holes; make `cell` larger, or paint them");
    double t = call_above(&b, "t", wall); Text how = ONE_OF(&b, "how", "hex", "hex", "square", "round", "diamond", "slots"); double rim = most(real(&b, "rim", wall * 1.5), wall * 0.2);
    if (BAD) return WRONG_;
    LineLoops l = line_holes(mem(s), call_say(s, "%.*s", (int)how.n, how.p), w, h, cell, wall, rim); RD2sList holes = {l.p, l.n, l.cap}; D2s outer = {0};
    if (!l.n) STOP("solid.grille() has no room for a hole of %g m within its rim", cell);
    ADD(outer, (D2){{-w / 2., -h / 2.}}); ADD(outer, (D2){{w / 2., -h / 2.}}); ADD(outer, (D2){{w / 2., h / 2.}}); ADD(outer, (D2){{-w / 2., h / 2.}});
    double bev = most(real(&b, "bev", 0.), 0.);
    return call_set(s, model(s, (ROp){.is = OP_FLAT, .flat = sheet(outer, holes, t, bev)}), &b);
}
/// Shapes as slabs `t` thick from z = 0 up, one solid.
static RShape slab(Star *s, const CallRegions *r, double t, double bev) {
    RShapes of = {0};
    for (size_t i = 0; i < r->n; i++) ADD(of, sheet(r->p[i].outer, r->p[i].holes, t, bev));
    return of.n == 1 ? of.p[0] : copies(s, of, as_they_are(s, of.n));
}
static double far(D2 a, D2 b) { return hypot(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
/// A glass tube bent along an outline: `r` thick, its middle `z` off the board, no corner sharper than glass bends.
static void bent(Star *s, RShapes *to, const D2s *l, double r, double z) {
    D2s p = {0}; RShapeTube o = {.seg = 10, .closed = true};
    for (size_t i = 0; i < l->n; i++) if (!p.n || far(p.p[p.n - 1], l->p[i]) > r * 0.9) ADD(p, l->p[i]);
    while (p.n > 1 && far(p.p[0], p.p[p.n - 1]) <= r * 0.9) p.n--;
    if (p.n < 3) return;
    for (size_t i = 0, n = p.n; i < n; i++) {
        D2 a = p.p[(i + n - 1) % n], b = p.p[i], c = p.p[(i + 1) % n], f, t; double d = far(a, b), e = far(b, c);
        double turn = ((b.c[0] - a.c[0]) * (c.c[0] - b.c[0]) + (b.c[1] - a.c[1]) * (c.c[1] - b.c[1])) / (d * e);
        if (turn > 0.93) { ADD(o.pts, d3(b.c[0], b.c[1], z)); continue; }
        double g = least(2.4 * r / d, 0.45), h = least(2.4 * r / e, 0.45);
        for (int k = 0; k < 2; k++) { f.c[k] = b.c[k] + (a.c[k] - b.c[k]) * g; t.c[k] = b.c[k] + (c.c[k] - b.c[k]) * h; }
        for (int j = 0; j <= 4; j++) {
            double u = j / 4., at[2];
            for (int k = 0; k < 2; k++) at[k] = f.c[k] * (1. - u) * (1. - u) + 2. * b.c[k] * u * (1. - u) + t.c[k] * u * u;
            ADD(o.pts, d3(at[0], at[1], z));
        }
    }
    for (size_t i = 0; i < o.pts.n; i++) ADD(o.radii, r);
    ADD(*to, (RShape){.is = SHAPE_TUBE, .tube = o});
}
CALL(do_text) {
    UNUSED_;
    static const char *const FONTS[] = {"serif", "sans", "runes"};
    OPTIONS(b, "solid.text", 2, "text", "size", "t", "font", "align", "spacing", "wide", "mid", "bev", "tube", "at", "rot", "m");
    double size = call_above(&b, "size", 0.1); Text align = ONE_OF(&b, "align", "centre", "left", "centre", "center", "right"), said_ = text(&b, "text", ""), font = call_one_of(&b, "font", "serif", FONTS, 3);
    double spacing = call_above(&b, "spacing", 1.), wide_ = call_above(&b, "wide", 0.11); CallRegions r = {0}; const CallHelp *help = store(s)->help;
    if (BAD) return WRONG_;
    if (!help->text) return call_later(s, "solid.text");
    if (!help->text(s, said_, size, font, spacing, recipe_is(align, "left") ? 0. : recipe_is(align, "right") ? 1. : 0.5, wide_, &r)) return star_fail_in(s, "solid.text(): ");
    // One letter or figure alone is the mark of a key or a dial, and is put at the middle of it; words stand on their line.
    bool mid = flag(&b, "mid", star_one_letter(said_));
    if (mid) for (size_t i = 0; i < r.n; i++) {
        for (size_t k = 0; k < r.p[i].outer.n; k++) r.p[i].outer.p[k].c[1] -= size / 2.;
        for (size_t h = 0; h < r.p[i].holes.n; h++) for (size_t k = 0; k < r.p[i].holes.p[h].n; k++) r.p[i].holes.p[h].p[k].c[1] -= size / 2.;
    }
    if (has(&b, "tube")) {
        double tube = call_above(&b, "tube", 0.01); RShapes glass = {0};
        if (tube > size * 0.08) star_fail(s, "solid.text() `tube` is how thick the glass is, its radius: letters %g m high take up to %s", size, call_say(s, "%.3f", size * 0.08));
        if (!r.n) star_fail(s, "solid.text() has no letters to bend a tube along");
        double z = call_above(&b, "t", tube * 2.5);
        if (BAD) return WRONG_;
        for (size_t i = 0; i < r.n; i++) { bent(s, &glass, &r.p[i].outer, tube, z); for (size_t h = 0; h < r.p[i].holes.n; h++) bent(s, &glass, &r.p[i].holes.p[h], tube, z); }
        return call_set(s, copies(s, glass, as_they_are(s, glass.n)), &b);
    }
    double t = call_above(&b, "t", size * 0.12), bev = most(real(&b, "bev", 0.), 0.);
    return call_set(s, slab(s, &r, t, bev), &b);
}
CALL(do_svg) {
    UNUSED_;
    OPTIONS(b, "solid.svg", 2, "d", "size", "t", "bev", "at", "rot", "m");
    double size = call_above(&b, "size", 1.); Text d = text(&b, "d", ""); RD2sList l = {0}; CallRegions r = {0}; const CallHelp *help = store(s)->help;
    if (BAD) return WRONG_;
    if (!help->svg || !help->regions) return call_later(s, "solid.svg");
    if (!help->svg(s, d, (RRealOpt){true, size}, &l)) return star_fail_in(s, "solid.svg(): ");
    if (!help->regions(s, l, &r)) return WRONG_;
    if (!r.n) STOP("solid.svg(): the path encloses nothing");
    double t = call_above(&b, "t", size * 0.05), bev = most(real(&b, "bev", 0.), 0.);
    return call_set(s, slab(s, &r, t, bev), &b);
}
CALL(do_strewn) {
    UNUSED_;
    OPTIONS(b, "solid.scatter", 2, "of", "on", "n", "density", "gap", "by", "seed", "align", "turn", "lean", "scale", "sink", "slope", "overlap");
    RShapes of_ = call_some(s, got(&b, "of"), call_what(&b, "of"));
    return scattered(&b, of_);
}
CALL(do_melted) {
    UNUSED_;
    OPTIONS(b, "solid.blend", 1, "of", "r", "fine", "tris");
    RFuse o = {.of = call_some(s, got(&b, "of"), call_what(&b, "of"))}; o.r = call_above(&b, "r", 0.05);
    return fused(&b, o, "fine");
}

// ---- path.*: lines for tube, sweep, rope, chain, along and follow
static Val told(Star *s, const D3s *p) {
    if (BAD || !star_afford(s, p->n, 96)) return WRONG_;
    Val *o = star_room(s, p->n * sizeof *o);
    for (size_t i = 0; i < p->n; i++) o[i] = point3(s, p->p[i]);
    return star_list(s, o, p->n);
}
static Val told_at(Bound *b, D3s p) {
    Xf x = call_place(b);
    for (size_t i = 0; i < p.n; i++) { D3 q = p.p[i]; for (int r = 0; r < 3; r++) p.p[i].c[r] = x.m[r][0] * q.c[0] + x.m[r][1] * q.c[1] + x.m[r][2] * q.c[2] + x.m[r][3]; }
    return told(b->s, &p);
}
CALL(do_spline) {
    UNUSED_;
    OPTIONS(b, "path.spline", 1, "pts", "n", "closed", "fair");
    D3s p = path_of(&b, "pts"); bool closed = flag(&b, "closed", false); size_t each = p.n * 8, n = count(&b, "n", each < 16 ? 16 : each > 4096 ? 4096 : (uint32_t)each, 1); bool fair = flag(&b, "fair", false);
    if (BAD) return WRONG_;
    each = n * 4 / p.n; each = each < 8 ? 8 : each > 64 ? 64 : each;
    D3s l = (fair ? line_fair : line_spline)(mem(s), &p, closed, each), e = line_even(mem(s), &l, n, closed);
    return told(s, &e);
}
CALL(do_arc) {
    UNUSED_;
    OPTIONS(b, "path.arc", 3, "r", "a0", "a1", "n", "at", "rot");
    double r = call_above(&b, "r", 1.), from = call_turned(s, real(&b, "a0", 0.), "path.arc() `a0`"), to = call_turned(s, real(&b, "a1", 90.), "path.arc() `a1`"); uint32_t n = count(&b, "n", call_whole(ceil(fabs(to - from) / 7.5), 2., 4096.), 1); D3s p = {0};
    if (!BAD && !isfinite(to - from)) star_fail(s, "path.arc() goes from `a0` to `a1` in degrees, not from %g to %g", from, to);
    if (BAD) return WRONG_;
    for (uint32_t i = 0; i <= n; i++) { double t = radians(from + (to - from) * i / n); ADD(p, d3(r * cos(t), r * sin(t), 0.)); }
    return told_at(&b, p);
}
CALL(do_circle) {
    UNUSED_;
    OPTIONS(b, "path.circle", 1, "r", "n", "at", "rot");
    D2 r = call_pair(s, got(&b, "r"), call_what(&b, "r")); uint32_t n = count(&b, "n", 48, 3); D3s p = {0};
    if (BAD) return WRONG_;
    for (uint32_t i = 0; i < n; i++) { double t = TAU * i / n; ADD(p, d3(r.c[0] * cos(t), r.c[1] * sin(t), 0.)); }
    return told_at(&b, p);
}
CALL(do_helix) {
    UNUSED_;
    OPTIONS(b, "path.helix", 3, "r", "h", "turns", "r2", "n", "at", "rot");
    double r = real(&b, "r", 1.), r2 = real(&b, "r2", r), turns = within(real(&b, "turns", 1.), -2000., 2000.), h = real(&b, "h", 1.); uint32_t n = count(&b, "n", 24, 4);
    return BAD ? WRONG_ : told_at(&b, line_helix(mem(s), r, r2, turns, h, n));
}
CALL(do_hang) {
    UNUSED_;
    OPTIONS(b, "path.hang", 2, "a", "b", "slack", "n");
    D3 p = three(&b, "a", d3(0., 0., 0.)), q = three(&b, "b", d3(0., 0., 0.)); double slack = real(&b, "slack", 0.1);
    if (dlen(dsub(p, q)) < 1e-9) star_fail(s, "path.hang() needs two ends that differ");
    if (!among(slack, 0., 20.)) star_fail(s, "path.hang() `slack` is a share of the straight way, 0 to 20, not %g", slack);
    uint32_t n = count(&b, "n", 64, 2);
    if (BAD) return WRONG_;
    D3s l = line_hang(mem(s), p, q, slack, n);
    return told(s, &l);
}
CALL(do_even) {
    UNUSED_;
    OPTIONS(b, "path.even", 1, "pts", "n", "every", "closed");
    D3s p = path_of(&b, "pts"); bool closed = flag(&b, "closed", false); RRealOpt every = call_maybe(&b, "every"); size_t n = every.is ? 0 : count(&b, "n", 32, 1);
    if (BAD) return WRONG_;
    if (every.is) n = place(within(round(line_length(&p, closed) / every.v), 1., 100000.));
    D3s l = line_even(mem(s), &p, n, closed);
    return told(s, &l);
}
CALL(do_round) {
    UNUSED_;
    OPTIONS(b, "path.round", 2, "pts", "r");
    D3s p = path_of(&b, "pts"); double r = call_above(&b, "r", 0.1);
    if (BAD) return WRONG_;
    D3s l = call_bend(s, &p, r), c = line_clean(mem(s), &l);
    return told(s, &c);
}
CALL(do_length) {
    UNUSED_;
    OPTIONS(b, "path.length", 1, "pts", "closed");
    D3s p = path_of(&b, "pts"); bool closed = flag(&b, "closed", false);
    return BAD ? WRONG_ : star_num(line_length(&p, closed));
}
CALL(do_outlines) {
    UNUSED_;
    OPTIONS(b, "path.svg", 1, "d", "size");
    Text d = text(&b, "d", ""); RRealOpt size = call_maybe(&b, "size"); RD2sList l = {0};
    if (BAD) return WRONG_;
    if (!store(s)->help->svg) return call_later(s, "path.svg");
    if (!store(s)->help->svg(s, d, size, &l)) return star_fail_in(s, "path.svg(): ");
    Val *o = star_room(s, l.n * sizeof *o);
    for (size_t i = 0; i < l.n; i++) {
        size_t n = l.p[i].n; Val *in = star_room(s, n * sizeof *in);
        for (size_t k = 0; k < n; k++) in[k] = star_tuple(s, (const Val[]){star_num(l.p[i].p[k].c[0]), star_num(l.p[i].p[k].c[1])}, 2);
        o[i] = star_list(s, in, n);
    }
    return star_list(s, o, l.n);
}

const Native call_MODELS[] = {TAKES("sweep", do_sweep), TAKES("rope", do_rope), TAKES("braid", do_braid), TAKES("chain", do_chain), TAKES("spring", do_spring), TAKES("thread", do_thread), TAKES("bolt", do_bolt), TAKES("nut", do_nut),
    TAKES("rivet", do_rivet), TAKES("gear", do_gear), TAKES("grille", do_grille), TAKES("text", do_text), TAKES("svg", do_svg), TAKES("scatter", do_strewn), TAKES("blend", do_melted)};
const size_t call_N_MODELS = COUNT(call_MODELS);
const Native call_PATHS[] = {TAKES("spline", do_spline), TAKES("arc", do_arc), TAKES("circle", do_circle), TAKES("helix", do_helix), TAKES("hang", do_hang), TAKES("even", do_even), TAKES("round", do_round), TAKES("length", do_length), TAKES("svg", do_outlines)};
const size_t call_N_PATHS = COUNT(call_PATHS);
