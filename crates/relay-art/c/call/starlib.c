// src/starlib.rs: `Asset` with its shapes, `rr`, `rect`, `arc`, `flat`, `put`, `xf`, `Rng`, `shatter`, and what every other call reads
// its options with.
#include <stdarg.h>
#include <stdio.h>
#include "call/in.h"
#include "call/line.h"
#include "mesh/mesh.h"
#include "call/fish.h"

const Param call_OPTIONS[2] = {{"args", P_REST}, {"kwargs", P_WORDS}};

// ---- values
bool call_tried(Star *s, Val v, double *out, size_t n) {
    if (BAD) return false;
    if (star_a_vec(s, v, "", out, n)) return true;
    star_forgive(s);
    return false;
}
D2s call_points2(Star *s, Val v, const char *what) {
    D2s o = {0}; const Val *p; size_t n = 0;
    if (!star_a_list(s, v, what, &p, &n)) return o;
    LONG(o, n);
    for (size_t i = 0; i < n && !BAD; i++) o.p[i] = vec2(s, p[i], what);
    return o;
}
D3s call_points3(Star *s, Val v, const char *what) {
    D3s o = {0}; const Val *p; size_t n = 0;
    if (!star_a_list(s, v, what, &p, &n)) return o;
    LONG(o, n);
    for (size_t i = 0; i < n && !BAD; i++) o.p[i] = vec3(s, p[i], what);
    return o;
}
const char *call_say(Star *s, const char *how, ...) {
    va_list with, again;
    va_start(with, how); va_copy(again, with);
    int n = vsnprintf(NULL, 0, how, with);
    va_end(with);
    char *t = star_room(s, (size_t)n + 1);
    vsnprintf(t, (size_t)n + 1, how, again);
    va_end(again);
    return t;
}
const char *call_what(Bound *b, const char *n) { return call_say(b->s, "%s() `%s`", b->fname, n); }
Ids call_ints(Bound *b, const char *name) {
    Star *s = b->s; Ids o = {0}; const Val *p; size_t n = 0;
    if (!has(b, name) || !star_a_list(s, got(b, name), call_what(b, name), &p, &n)) return o;
    LONG(o, n);
    for (size_t i = 0; i < n && !BAD; i++) { double x = num(s, p[i], call_what(b, name)); o.p[i] = x >= 4294967295. ? UINT32_MAX : x > 0. ? (uint32_t)x : 0; }
    return o;
}
Xf call_place(Bound *b) {
    if (star_has(b, "m") && has(b, "m")) {
        const Xf *x = held(got(b, "m"), &call_XF);
        if (x) return *x;
        star_fail(b->s, "%s should be made by xf(at, rot)", call_what(b, "m"));
        return xf_none();
    }
    D3 at = three(b, "at", (D3){0}), rot = call_turned3(b->s, three(b, "rot", (D3){0}), "`rot`");
    return xf_at(at, rot);
}
double call_turned(Star *s, double v, const char *what) {
    const double pi = 3.14159265358979323846264338327950288, k = v / (pi / 12.);
    if (!BAD && fabs(v) > 0.1 && fabs(v) < 13. && fabs(k - round(k)) < 1e-9) star_fail(s, "%s is in degrees, and %g is %g degrees in radians; did you mean `%g`?", what, v, round(k) * 15., round(k) * 15.);
    return v;
}
D3 call_turned3(Star *s, D3 v, const char *what) { for (int k = 0; k < 3; k++) call_turned(s, v.c[k], what); return v; }
/// Assets and figures by their names, in lists and dicts too: {"of": f, "clip": "Walk"}. What has none in it is handed back as it is.
static Val named_all(Star *s, Val v, int deep) {
    const Handle *h = held(v, &call_ASSET) ? held(v, &call_ASSET) : held(v, &call_FIGURE); const Val *p; size_t n; bool other = false;
    if (h) return star_text(s, h->name);
    if (deep > 5 || (v.kind != V_LIST && v.kind != V_TUPLE && v.kind != V_DICT) || !star_items(s, v, &p, &n) || n > 4096) return v;
    Val *o = star_room(s, (n + 1) * sizeof *o);
    for (size_t i = 0; i < n && !BAD; i++) { const Val was = v.kind == V_DICT ? star_get(s, v, p[i]) : p[i]; o[i] = named_all(s, was, deep + 1); other |= o[i].kind != was.kind || o[i].any != was.any; }
    if (!other || BAD) return v;
    if (v.kind != V_DICT) return star_list(s, o, n);
    const Val d = star_dict(s);
    for (size_t i = 0; i < n; i++) star_put(s, d, p[i], o[i]);
    return d;
}
Json call_json(Star *s, Val v) {
    Text t; Json j = {0}; JsonWrong w;
    v = named_all(s, v, 0);
    if (BAD || !star_json(s, v, &t)) return j;
    // A list of ten million noughts for a picture's size was 4.6 GB by the time it was told that it is no size.
    if (t.n > 1 << 22) star_fail(s, "that is %i MB of options; they are a dict of a few numbers and words", (int64_t)(t.n >> 20));
    else if (!json_read(store(s)->m, t.p, t.n, &j, &w)) star_fail(s, "%s", call_say(s, "%s", w.why));
    return j;
}
uint64_t call_seed(Text t) { uint64_t h = 0xcbf29ce484222325; for (size_t i = 0; i < t.n; i++) h = (h ^ (uint8_t)t.p[i]) * 0x100000001b3; return h; }
Text call_named(Star *s, Val v, const char *what) {
    const Handle *h = held(v, &call_ASSET);
    if (h) return h->name;
    if (!is_text(v)) star_fail(s, "%s is an asset or its name, not %y `%v`", what, v, v);
    return said(v);
}

// ---- an asset, and a part more of it
static Text show_asset(Star *s, Val v) { const Handle *h = v.host->of; Text t = show(s, recipe_way_Text(), &h->name); return recipe_words(call_say(s, "Asset(%.*s)", (int)t.n, t.p)); }
static Val attr_asset(Star *s, Val v, Text name) { return recipe_is(name, "name") ? star_text(s, ((const Handle *)v.host->of)->name) : (Val){0}; }
static bool same_asset(Val a, Val b) { const Handle *x = held(a, &call_ASSET), *y = held(b, &call_ASSET); return x && y && recipe_alike(x->name, y->name); }
static bool hash_asset(Val v, uint64_t *h) { *h = call_seed(((const Handle *)v.host->of)->name); return true; }
RAssetRecipe *call_asset(Star *s, Val self) { const Handle *h = held(self, &call_ASSET); if (!h) give_up("a call of an asset on what is none"); return &AT(store(s)->recipe.assets, h->index); }

bool call_add_part(Star *s, Val self, Bound *b, RShape shape, Text mat, Xf xf, RUv usual) {
    RPart p = {.shape = shape, .mat = mat, .xf = xf, .uv = usual, .uvscale = 1., .offset = true};
    Text grain = star_has(b, "grain") ? text(b, "grain", "x") : T("x");
    if (star_has(b, "uv")) {
        Text uv = text(b, "uv", usual == UV_BOX ? "box" : "kept");
        if (recipe_is(uv, "box")) p.uv = UV_BOX;
        else if (recipe_is(uv, "kept") || recipe_is(uv, "wrap")) p.uv = UV_KEPT;
        else star_fail(s, "uv should be \"box\" or \"wrap\", not %q", uv);
    }
    if (!strcmp(b->fname, "add") && star_has(b, "inside")) p.inside = maybe_text(b, "inside");
    if (recipe_is(grain, "x")) p.grain = 0; else if (recipe_is(grain, "y")) p.grain = 1; else if (recipe_is(grain, "z")) p.grain = 2;
    else star_fail(s, "grain should be \"x\", \"y\" or \"z\", not %q", grain);
    if (star_has(b, "uvscale")) p.uvscale = real(b, "uvscale", 1.);
    if (star_has(b, "wear_all")) p.wear_all = real(b, "wear_all", 0.);
    if (star_has(b, "offset")) p.offset = flag(b, "offset", true);
    p.span = here(s);
    if (BAD) return false;
    RAssetRecipe *a = call_asset(s, self);
    if (a->done) { star_fail(s, "%t is already done(); start another Asset", a->name); return false; }
    ADD(a->parts, p);
    return true;
}

// ---- shapes that an asset and `solid` read alike
static double third(D3 a) { return sqrt(a.c[0] * a.c[0] + a.c[1] * a.c[1] + a.c[2] * a.c[2]); }
D3s call_bend(Star *s, const D3s *p, double bend) {
    if (bend <= 0. || p->n < 3) return *p;
    D3s q = {0};
    ADD(q, p->p[0]);
    for (size_t w = 0; w + 2 < p->n; w++) {
        D3 a = p->p[w], c = p->p[w + 1], d = p->p[w + 2], i = dsub(a, c), o = dsub(d, c), from, to;
        double l = least(least(bend, third(i) * 0.49), third(o) * 0.49), li = most(third(i), 1e-12), lo = most(third(o), 1e-12);
        for (int k = 0; k < 3; k++) { from.c[k] = c.c[k] + i.c[k] / li * l; to.c[k] = c.c[k] + o.c[k] / lo * l; }
        for (int j = 0; j <= 8; j++) {
            double t = j / 8., u = 1. - t; D3 at;
            for (int k = 0; k < 3; k++) at.c[k] = from.c[k] * (u * u) + c.c[k] * 2. * t * u + to.c[k] * t * t;
            ADD(q, at);
        }
    }
    ADD(q, p->p[p->n - 1]);
    return q;
}
/// `model::curve::eased`: corners of an outline that nobody means, turned as small arcs.
static D2s eased(Star *s, const D2s *p, double sharp) {
    const double FINE = 9., OFF = 0.012, SEEN = 0.00025, DEG = 180. / 3.14159265358979323846264338327950288;
    if (p->n < 3) return *p;
    D2 lo = p->p[0], hi = p->p[0]; D2s out = {0};
    for (size_t i = 0; i < p->n; i++) for (int k = 0; k < 2; k++) { lo.c[k] = least(lo.c[k], p->p[i].c[k]); hi.c[k] = most(hi.c[k], p->p[i].c[k]); }
    double size = hypot(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1]);
    ADD(out, p->p[0]);
    for (size_t w = 0; w + 2 < p->n; w++) {
        const double *a = p->p[w].c, *b = p->p[w + 1].c, *c = p->p[w + 2].c;
        double u[2] = {b[0] - a[0], b[1] - a[1]}, v[2] = {c[0] - b[0], c[1] - b[1]}, l = hypot(u[0], u[1]), m = hypot(v[0], v[1]);
        double turn = atan2(u[0] * v[1] - u[1] * v[0], u[0] * v[0] + u[1] * v[1]), much = fabs(turn);
        if (least(l, m) < 1e-7 || !among(much * DEG, FINE, sharp)) { ADD(out, p->p[w + 1]); continue; }
        double t = least(least(l, m) * 0.5, size * OFF / tan(much / 4.));
        if (t * tan(much / 4.) < SEEN) { ADD(out, p->p[w + 1]); continue; }
        double r = t / tan(much / 2.), way = copysign(1., turn), d[2] = {u[0] / l, u[1] / l}, n[2] = {-u[1] / l * way, u[0] / l * way}, from[2] = {b[0] - d[0] * t, b[1] - d[1] * t};
        size_t steps = place(ceil(much * DEG / FINE));
        if (steps < 2) steps = 2;
        for (size_t i = 0; i <= steps; i++) {
            double at = much * (double)i / (double)steps, sn = sin(at), cs = cos(at), q[2] = {from[0] + (d[0] * sn + n[0] * (1. - cs)) * r, from[1] + (d[1] * sn + n[1] * (1. - cs)) * r};
            const double *o = out.p[out.n - 1].c;
            if (hypot(o[0] - q[0], o[1] - q[1]) > 1e-7) ADD(out, (D2){{most(q[0], 0.), q[1]}});
        }
    }
    ADD(out, p->p[p->n - 1]);
    return out;
}
/// The outline of a turned thing `wall` thick from the line of its outer side: that line, and back beside it. Inside is where the axis and the top are, for a line drawn from the foot up;
/// a wall below 0 goes the other way. Where the inner line would run back upon itself, in a corner narrower than the wall, those points go.
static D2s walled(Star *s, const D2s *line, double wall) {
    D2s p = {0}, in = {0}, out = {0};
    for (size_t i = 0; i < line->n; i++) if (!p.n || hypot(line->p[i].c[0] - p.p[p.n - 1].c[0], line->p[i].c[1] - p.p[p.n - 1].c[1]) > 1e-9) ADD(p, line->p[i]);
    if (p.n < 2) { star_fail(s, "lathe() `wall` needs an outline of two places or more"); return p; }
    double widest = 0., size = 0.;
    for (size_t i = 0; i < p.n; i++) { widest = most(widest, p.p[i].c[0]); size = most(size, fabs(p.p[i].c[1] - p.p[0].c[1])); }
    if (hypot(p.p[0].c[0] - p.p[p.n - 1].c[0], p.p[0].c[1] - p.p[p.n - 1].c[1]) < 1e-9) { star_fail(s, "lathe() `wall` is for the line of the outer side alone, from the foot up to the rim; this outline is closed already"); return p; }
    if (fabs(wall) >= most(widest, size)) { star_fail(s, "lathe() `wall` of %g is as thick as the whole is large, %g: metres", wall, most(widest, size)); return p; }
    // Drawn from the foot up the inside lies at its left; drawn down, at its right.
    const double up = p.p[p.n - 1].c[1] - p.p[0].c[1], side = fabs(up) > 1e-9 ? copysign(1., up) : copysign(1., p.p[p.n - 1].c[0] - p.p[0].c[0]), by = wall * side;
    D2s kept = p;
    for (int again = 0; again < 64; again++) {
        in = (D2s){0};
        for (size_t i = 0; i < kept.n; i++) {
            const D2 at = kept.p[i]; double n[2] = {0., 0.}, a[2] = {0., 0.}, b[2] = {0., 0.};
            const bool had = i > 0, has_ = i + 1 < kept.n;
            if (had) { const double x = at.c[0] - kept.p[i - 1].c[0], z = at.c[1] - kept.p[i - 1].c[1], l = hypot(x, z); a[0] = -z / l; a[1] = x / l; }
            if (has_) { const double x = kept.p[i + 1].c[0] - at.c[0], z = kept.p[i + 1].c[1] - at.c[1], l = hypot(x, z); b[0] = -z / l; b[1] = x / l; }
            for (int k = 0; k < 2; k++) n[k] = had && has_ ? a[k] + b[k] : had ? a[k] : b[k];
            const double l = hypot(n[0], n[1]), with = had && has_ ? most(l / 2., 0.35) : 1.;     // a corner's own place, not further than some three walls
            for (int k = 0; k < 2; k++) n[k] = l > 1e-9 ? n[k] / l / with : 0.;
            D2 q = {{most(at.c[0] + n[0] * by, 0.), at.c[1] + n[1] * by}};
            // On the axis it stays there, as deep as the wall is.
            if (at.c[0] < 1e-9 && (!had || !has_)) q = (D2){{0., at.c[1] + (had ? a[1] : b[1]) * by}};
            ADD(in, q);
        }
        size_t back = SIZE_MAX;
        for (size_t i = 0; i + 1 < kept.n && back == SIZE_MAX; i++) {
            const double x = kept.p[i + 1].c[0] - kept.p[i].c[0], z = kept.p[i + 1].c[1] - kept.p[i].c[1], u = in.p[i + 1].c[0] - in.p[i].c[0], w = in.p[i + 1].c[1] - in.p[i].c[1];
            if (x * u + z * w <= 0. && kept.n > 2) back = i;
        }
        if (back == SIZE_MAX) break;
        // The end of that step that is no end of the line goes; both ends, and the line is as it is.
        const size_t gone = back + 2 < kept.n ? back + 1 : back > 0 ? back : SIZE_MAX;
        if (gone == SIZE_MAX) break;
        D2s less = {0};
        for (size_t i = 0; i < kept.n; i++) if (i != gone) ADD(less, kept.p[i]);
        kept = less;
    }
    for (size_t i = 0; i < p.n; i++) ADD(out, p.p[i]);
    for (size_t i = in.n; i--;) ADD(out, in.p[i]);
    // A pipe, open at both ends, closes by coming back to where it began.
    if (p.p[0].c[0] > 1e-9 || in.p[0].c[0] > 1e-9) ADD(out, p.p[0]);
    if (by < 0.) for (size_t i = 0, k = out.n; i + 1 < k; i++) { const D2 x = out.p[i]; out.p[i] = out.p[--k]; out.p[k] = x; }
    return out;
}
static void warn(Star *s, RSpan at, Text message, const char *fix) { ADD(store(s)->recipe.warnings, (RWarning){at, message, recipe_words(fix)}); }
RShape call_sheet(Bound *b) {
    Star *s = b->s; RShapeSheet o = {0}; const Val *p; size_t n = 0;
    o.outer = call_points2(s, got(b, "outer"), "sheet() `outer`");
    if (o.outer.n < 3) star_fail(s, "sheet() `outer` needs three points or more, has %i", (int64_t)o.outer.n);
    D2 at;
    if (!BAD && o.outer.n <= 4096 && loops_cross(&o.outer, 1, &at)) warn(s, here(s), recipe_words(call_say(s, "sheet() `outer` goes through itself near (%.4g, %.4g): it will not close, and cannot be cut or joined", at.c[0], at.c[1])), "leave out the points past the crossing, or make it of two outlines");
    if (has(b, "holes") && star_a_list(s, got(b, "holes"), "sheet() `holes`", &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(o.holes, call_points2(s, p[i], "sheet() hole"));
    o.t = real(b, "t", 0.);
    if (o.t <= 0.) star_fail(s, "sheet() `t` should be above zero, is %g", o.t);
    o.bev = most(real(b, "bev", 0.0015), 0.);
    o.seg = count(b, "seg", 2, 1);
    return (RShape){.is = SHAPE_SHEET, .sheet = o};
}
RShape call_lathe(Bound *b) {
    Star *s = b->s; RShapeLathe o = {0};
    o.prof = call_points2(s, got(b, "prof"), "lathe() `prof`");
    if (o.prof.n < 2) star_fail(s, "lathe() `prof` needs two points or more");
    double wide_ = 0., least_ = 0.;
    for (size_t i = 0; i < o.prof.n; i++) { wide_ = most(wide_, o.prof.p[i].c[0]); least_ = least(least_, o.prof.p[i].c[0]); }
    if (!BAD && least_ < -1e-9) star_fail(s, "lathe() `prof` is (radius, height) points, and has a radius of %g", least_);
    else if (!BAD && wide_ <= 0.) star_fail(s, "lathe() `prof` is (radius, height) points, and none has a radius above 0");
    o.rim = call_ints(b, "rim");
    const double wall = star_has(b, "wall") ? real(b, "wall", 0.) : 0.;
    if (wall != 0. && o.rim.n) star_fail(s, "lathe() `rim` counts the points of an outline drawn whole: with `wall` they are other ones");
    double sharp = real(b, "sharp", 40.);
    if (!among(sharp, 0., 90.)) star_fail(s, "lathe() `sharp` is degrees, 0 to 90, not %g: corners of its outline that turn by more stay corners", sharp);
    // `rim` counts the points as they were given.
    if (!BAD && !o.rim.n) o.prof = eased(s, &o.prof, sharp);
    if (!BAD && wall != 0.) o.prof = walled(s, &o.prof, wall);
    o.seg = count(b, "seg", 40, 3);
    o.inside = flag(b, "inside", false);
    return (RShape){.is = SHAPE_LATHE, .lathe = o};
}
RShape call_tube(Bound *b) {
    Star *s = b->s; RShapeTube o = {0};
    D3s raw = call_points3(s, got(b, "pts"), "tube() `pts`");
    if (raw.n < 2) star_fail(s, "tube() `pts` needs two points or more");
    double bend = real(b, "bend", 0.);
    Val r = got(b, "r");
    if (BAD) return (RShape){0};
    o.pts = call_bend(s, &raw, bend);
    size_t n = o.pts.n;
    LONG(o.radii, n);
    double same = numeric(r) ? num(s, r, "tube() `r`") : 0.;
    for (size_t i = 0; i < n; i++) {
        if (numeric(r)) { o.radii.p[i] = same; continue; }
        Val t = star_num((double)i / (double)((n > 2 ? n : 2) - 1)), v = star_call(s, r, &t, 1);
        if (wrong(v)) { star_fail_in(s, "tube() `r`: "); return (RShape){0}; }
        o.radii.p[i] = num(s, v, "tube() `r(t)`");
        if (BAD) return (RShape){0};
    }
    double thick = 0., goes = 0.;
    for (size_t i = 0; i < n; i++) { thick = most(thick, o.radii.p[i]); for (int k = 0; k < 3; k++) goes = most(goes, fabs(o.pts.p[i].c[k] - o.pts.p[0].c[k])); }
    if (thick <= 0.) star_fail(s, "tube() `r` should be above zero, is %g", numeric(r) ? same : thick);
    if (goes == 0.) star_fail(s, "tube() `pts` are all one place: %t", show(s, recipe_way_D3(), &o.pts.p[0]));
    o.seg = count(b, "seg", 12, 3);
    o.cap = flag(b, "cap", true);
    o.closed = flag(b, "closed", false);
    return (RShape){.is = SHAPE_TUBE, .tube = o};
}
RShape call_loft(Bound *b) {
    Star *s = b->s; RShapeLoft o = {.cap = {{true, true}}}; const Val *p; size_t n = 0;
    star_a_list(s, got(b, "loops"), "loft() `loops`", &p, &n);
    for (size_t i = 0; i < n && !BAD; i++) ADD(o.loops, call_points3(s, p[i], "loft() loop"));
    if (o.loops.n < 2) star_fail(s, "loft() needs two loops or more");
    for (size_t i = 0; i < o.loops.n && !BAD; i++) if (o.loops.p[i].n != o.loops.p[0].n || o.loops.p[i].n < 3)
        star_fail(s, "loft() loops should all have the same number of points, three or more: loop %i has %i, loop 0 has %i", (int64_t)i, (int64_t)o.loops.p[i].n, (int64_t)o.loops.p[0].n);
    if (has(b, "cap") && star_a_list(s, got(b, "cap"), "loft() `cap`", &p, &n)) {
        if (n != 2) star_fail(s, "loft() `cap` should be two booleans");
        else for (size_t i = 0; i < 2; i++) o.cap.c[i] = star_true(p[i]);
    }
    o.wear = call_ints(b, "wear");
    return (RShape){.is = SHAPE_LOFT, .loft = o};
}

// ---- the calls of an asset
static double shortest(D3 z) { return least(least(least(1.7976931348623157e308, z.c[0]), z.c[1]), z.c[2]); }
static bool flat_box(D3 z) { return z.c[0] <= 0. || z.c[1] <= 0. || z.c[2] <= 0.; }
CALL(do_box) {
    UNUSED_;
    OPTIONS(b, "box", 1, "size", "at", "mat", "bev", "seg", "rot", "m", "grain", "uv", "wear_all", "offset", "uvscale");
    D3 size = three(&b, "size", d3(1., 1., 1.));
    if (BAD) return WRONG_;
    if (flat_box(size)) STOP("box() size should be above zero on every axis, is %t", show(s, recipe_way_D3(), &size));
    double bev = real(&b, "bev", 0.0015);
    uint32_t seg = count_both(&b, "seg", 2, 1, 64);
    RShape shape = {.is = SHAPE_BOX, .box = {size, most(least(bev, shortest(size) * 0.45), 0.), seg}};
    Xf xf = call_place(&b);
    return call_add_part(s, self, &b, shape, text(&b, "mat", "BlackSteel"), xf, UV_BOX) ? self : WRONG_;
}
CALL(do_span) {
    UNUSED_;
    OPTIONS(b, "span", 3, "a", "b", "mat", "bev", "seg", "rot", "grain", "uv", "wear_all", "offset", "uvscale");
    D3 p = three(&b, "a", (D3){0}), q = three(&b, "b", (D3){0}), size, at;
    for (int k = 0; k < 3; k++) { size.c[k] = fabs(q.c[k] - p.c[k]); at.c[k] = (p.c[k] + q.c[k]) / 2.; }
    if (BAD) return WRONG_;
    if (flat_box(size)) STOP("span() corners should differ on every axis: %t and %t", show(s, recipe_way_D3(), &p), show(s, recipe_way_D3(), &q));
    double bev = real(&b, "bev", 0.0015);
    uint32_t seg = count_both(&b, "seg", 2, 1, 64);
    RShape shape = {.is = SHAPE_BOX, .box = {size, most(least(bev, shortest(size) * 0.45), 0.), seg}};
    Xf xf = xf_at(at, three(&b, "rot", (D3){0}));
    return call_add_part(s, self, &b, shape, text(&b, "mat", "BlackSteel"), xf, UV_BOX) ? self : WRONG_;
}
CALL(do_sheet) {
    UNUSED_;
    OPTIONS(b, "sheet", 4, "outer", "holes", "t", "mat", "at", "rot", "m", "bev", "seg", "back", "grain", "uv", "wear_all", "offset", "uvscale");
    RShape shape = call_sheet(&b); Xf xf = call_place(&b);
    return call_add_part(s, self, &b, shape, text(&b, "mat", ""), xf, UV_BOX) ? self : WRONG_;
}
CALL(do_lathe) {
    UNUSED_;
    OPTIONS(b, "lathe", 2, "prof", "mat", "at", "rot", "m", "seg", "wall", "rim", "uv", "inside", "grain", "wear_all", "offset", "uvscale", "sharp");
    RShape shape = call_lathe(&b); Xf xf = call_place(&b);
    return call_add_part(s, self, &b, shape, text(&b, "mat", ""), xf, UV_BOX) ? self : WRONG_;
}
CALL(do_tube) {
    UNUSED_;
    OPTIONS(b, "tube", 3, "pts", "r", "mat", "seg", "bend", "at", "rot", "m", "cap", "closed", "grain", "wear_all", "offset", "uvscale");
    RShape shape = call_tube(&b); Xf xf = call_place(&b);
    return call_add_part(s, self, &b, shape, text(&b, "mat", ""), xf, UV_KEPT) ? self : WRONG_;
}
CALL(do_loft) {
    UNUSED_;
    OPTIONS(b, "loft", 2, "loops", "mat", "cap", "wear", "at", "rot", "m", "grain", "uv", "wear_all", "offset", "uvscale");
    RShape shape = call_loft(&b); Xf xf = call_place(&b);
    return call_add_part(s, self, &b, shape, text(&b, "mat", ""), xf, UV_BOX) ? self : WRONG_;
}
CALL(do_bolt) {
    UNUSED_;
    OPTIONS(b, "bolt", 1, "at", "rot", "r", "mat", "m");
    double r = real(&b, "r", 0.004); RShapeLathe o = {.seg = 14};
    const D2 prof[5] = {{{0., 0.0026}}, {{r * 0.55, 0.0025}}, {{r * 0.9, 0.0016}}, {{r, 0.0004}}, {{r, 0.}}};
    for (int i = 0; i < 5; i++) ADD(o.prof, prof[i]);
    Xf xf = call_place(&b);
    return call_add_part(s, self, &b, (RShape){.is = SHAPE_LATHE, .lathe = o}, text(&b, "mat", "Steel"), xf, UV_BOX) ? self : WRONG_;
}
/// A solid worked on (`solid.box(..).cut(..)`), in its place.
CALL(do_add) {
    UNUSED_;
    int whole_ = call_added(s, self, a);          // a kit of the world or of a room puts its own parts there
    if (whole_) return whole_ > 0 ? self : WRONG_;
    OPTIONS(b, "add", 2, "shape", "mat", "at", "rot", "m", "inside", "grain", "uv", "wear_all", "offset", "uvscale");
    RShape shape = call_shape(s, got(&b, "shape"), "add() `shape`");
    Xf xf = call_place(&b);
    if (BAD) return WRONG_;
    RUv uv = recipe_uv(&shape);
    return call_add_part(s, self, &b, shape, text(&b, "mat", ""), xf, uv) ? self : WRONG_;
}
/// Whether something was let run on what else there is.
static bool spilt(const RPart *p) { return p->shape.is == SHAPE_SOLID && p->shape.solid->is == SOLID_SPILL; }
static RShapes beds(Star *s, const RParts *parts, size_t n) {
    RShapes o = {0};
    for (size_t i = 0; i < n; i++) { const RPart *p = &AT(*parts, i); if (!spilt(p)) ADD(o, solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {p->shape, p->xf}})); }
    return o;
}
CALL(do_spill) {
    UNUSED_;
    OPTIONS(b, "spill", 2, "mat", "at", "runs", "wide", "long", "pool", "seed", "grain", "uv", "wear_all", "offset", "uvscale");
    RSpill how;
    how.at = vec3(s, got(&b, "at"), "spill() `at`");
    how.runs = count(&b, "runs", 5, 0);
    if (how.runs > 60) how.runs = 60;
    how.wide = real(&b, "wide", 0.025); how.long_ = real(&b, "long", 1.); how.pool = within(real(&b, "pool", 1.), 0., 20.); how.seed = count(&b, "seed", 1, 0);
    if (!among(how.wide, 0.002, 2.) || !among(how.long_, 0., 50.)) star_fail(s, "spill() `wide` is how wide a run is in metres, .002 to 2, and `long` how far it gets, 0 to 50, not %g and %g", how.wide, how.long_);
    if (BAD) return WRONG_;
    const RAssetRecipe *to = call_asset(s, self);
    RShapes on = beds(s, &to->parts, to->parts.n);
    if (!on.n) STOP("spill() lies on what the asset has already: add() that first");
    RShape shape = solid_of(s, (RSolid){.is = SOLID_SPILL, .spill = {on, how}});
    return call_add_part(s, self, &b, shape, text(&b, "mat", "Blood"), xf_none(), recipe_uv(&shape)) ? self : WRONG_;
}
CALL(do_ply) {
    UNUSED_;
    OPTIONS(b, "ply", 5, "w", "d", "t", "mat", "bend", "k", "n", "at", "rot", "m", "edge", "grain", "uv", "wear_all", "offset", "uvscale");
    double w = real(&b, "w", 1.), d = real(&b, "d", 1.), t = real(&b, "t", 0.01), k = within(real(&b, "k", 0.3), 0., 0.95);
    uint32_t n = count_both(&b, "n", 18, 2, 256);
    Val bend = got(&b, "bend");
    double slip = least(0.0012, t * 0.25);
    if (BAD) return WRONG_;
    uint32_t across = n + 1, many = across * across;
    RShapeMesh faces = {0}, edge = {0};
    LONG(faces.positions, 2 * (size_t)many);
    for (uint32_t j = 0; j <= n; j++) for (uint32_t i = 0; i <= n; i++) {
        double u = 2. * i / n - 1., v = 2. * j / n - 1., x = u * sqrt(1. - k * v * v) * w / 2., y = v * sqrt(1. - k * u * u) * d / 2.;
        Val z = star_call(s, bend, (const Val[]){star_num(x), star_num(y)}, 2);
        if (wrong(z)) return star_fail_in(s, "ply() `bend`: ");
        double h = num(s, z, "ply() `bend(x, y)`");
        if (BAD) return WRONG_;
        double half = t / 2. - (most(fabs(u), fabs(v)) > 0.999 ? slip : 0.);
        AT(faces.positions, j * across + i) = v3((float)x, (float)y, (float)(h + 1. * half));
        AT(faces.positions, many + j * across + i) = v3((float)x, (float)y, (float)(h + -1. * half));
    }
    for (uint32_t j = 0; j < n; j++) for (uint32_t i = 0; i < n; i++) {
        uint32_t q[4] = {j * across + i, j * across + i + 1, (j + 1) * across + i + 1, (j + 1) * across + i};
        ADD(faces.tris, (Tri){{q[0], q[1], q[2]}}); ADD(faces.tris, (Tri){{q[0], q[2], q[3]}});
        ADD(faces.tris, (Tri){{q[2] + many, q[1] + many, q[0] + many}}); ADD(faces.tris, (Tri){{q[3] + many, q[2] + many, q[0] + many}});
    }
    uint32_t round = 4 * n;
    LONG(edge.positions, 2 * (size_t)round);
    for (uint32_t i = 0; i < round; i++) {
        uint32_t side = i / n, on = i % n, at = side == 0 ? on : side == 1 ? on * across + n : side == 2 ? n * across + n - on : (n - on) * across;
        AT(edge.positions, i) = AT(faces.positions, many + at); AT(edge.positions, round + i) = AT(faces.positions, at);
        uint32_t j = (i + 1) % round;
        ADD(edge.tris, (Tri){{i, j, round + j}}); ADD(edge.tris, (Tri){{i, round + j, round + i}});
    }
    Xf xf = call_place(&b);
    if (!call_add_part(s, self, &b, (RShape){.is = SHAPE_MESH, .mesh = faces}, text(&b, "mat", ""), xf, UV_BOX)) return WRONG_;
    return call_add_part(s, self, &b, (RShape){.is = SHAPE_MESH, .mesh = edge}, text(&b, "edge", "PlyEdge"), xf, UV_BOX) ? self : WRONG_;
}
CALL(do_hull) {
    UNUSED_;
    OPTIONS(b, "hull", 1, "size", "at", "rot", "m");
    RHullBox h;
    h.size = three(&b, "size", d3(1., 1., 1.));
    h.xf = call_place(&b);
    if (BAD) return WRONG_;
    ADD(call_asset(s, self)->hulls, h);
    return self;
}
CALL(do_socket) {
    UNUSED_;
    OPTIONS(b, "socket", 2, "name", "at", "rot");
    RSocket o = {.name = text(&b, "name", ""), .at = three(&b, "at", d3(0., 0., 0.)), .rot = three(&b, "rot", d3(0., 0., 0.))}; RSockets *all = &call_asset(s, self)->sockets;
    if (BAD) return WRONG_;
    if (!star_plain_name(o.name, "_")) STOP("socket() `name` is letters, digits and _, not %q", o.name);
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, o.name)) STOP("there is already a socket named %t", o.name);
    ADD(*all, o);
    return self;
}
CALL(do_clear_hulls) { UNUSED_; call_asset(s, self)->hulls.n = 0; return self; }
CALL(do_used) {
    UNUSED_;
    OPTIONS(b, "used", 1, "at", "r", "much");
    D3s line = {0}, points = {0}; D3 one;
    if (call_tried(s, got(&b, "at"), one.c, 3)) ADD(line, one); else line = call_points3(s, got(&b, "at"), "used() `at`, a point or points of a line,");
    double r = real(&b, "r", 0.04), much = real(&b, "much", 1.);
    if (!among(r, 0.001, 2.)) star_fail(s, "used() `r` is from 0.001 to 2 metres, not %g", r);
    if (!among(much, 0., 1.)) star_fail(s, "used() `much` is from 0 to 1, not %g", much);
    if (!line.n) star_fail(s, "used() `at` is a point, or points of a line it is held along");
    if (BAD) return WRONG_;
    // Near enough to one another that it is a line and no row of spots.
    ADD(points, AT(line, 0));
    for (size_t w = 0; w + 1 < line.n; w++) {
        const double *p = line.p[w].c, *q = line.p[w + 1].c; double sum = 0.;
        for (int k = 0; k < 3; k++) sum += (q[k] - p[k]) * (q[k] - p[k]);
        double n = most(ceil(sqrt(sum) / (r * 0.4)), 1.);
        if ((double)points.n + n > 2000.) STOP("used(): a line so long with r=%g is more than 2000 spots: a larger r, or part of it", r);
        for (size_t i = 1; i <= place(n); i++) { D3 at; for (int k = 0; k < 3; k++) at.c[k] = p[k] + (q[k] - p[k]) * (double)i / n; ADD(points, at); }
    }
    RAssetRecipe *to = call_asset(s, self);
    if (to->done) STOP("%t is done(): call used() before it", to->name);
    RFields f = {0};
    ADD(f, (RField){.is = FIELD_NEAR, .near = {points, r}}); ADD(f, (RField){.is = FIELD_NUM, .num = much});
    ADD(to->used, (RField){.is = FIELD_OP, .op = {FIELD_HOW_MUL, f}});
    return self;
}
CALL(do_texture) {
    UNUSED_;
    RTexture *t = call_texture(s, a);
    if (!t) return WRONG_;
    RAssetRecipe *to = call_asset(s, self);
    if (to->done || to->texture) STOP("%t is already %s", to->name, to->done ? "done(): call texture() before it" : "textured: one call names all its materials");
    to->texture = t;
    return self;
}

// ---- where hands rub: `Layer::used`
static RField rubbed(Star *s, const RField *f, const void *by) {
    if (f->is != FIELD_MARK || !recipe_is(f->mark, "use")) return *f;
    RFields of = {0}; const RField *also = by;
    ADD(of, *f); ADD(of, *also);
    return (RField){.is = FIELD_OP, .op = {FIELD_HOW_MAX, of}};
}
static RLayers rubbed_layers(Star *s, const RLayers *l, const RField *by) { return call_layers_with(s, l, rubbed, by); }

// ---- done
/// What runs over sculpted stone lies on it as the game gets it, thinned: so each sculpted part's share of the triangles is said here.
static void settled(Star *s, RParts *parts, RU32Opt tris) {
    bool any = false; uint32_t many = 0, taken = 0; RU32Opt own;
    for (size_t i = 0; i < parts->n; i++) {
        const RShape *p = &parts->p[i].shape;
        any |= spilt(&parts->p[i]);
        if (!recipe_fine(p, &own)) continue;
        if (!recipe_said(p)) many++; else if (own.is) taken += own.v;
    }
    if (!any) return;
    uint32_t all = tris.is ? tris.v - tris.v / 5 : 24000 * many + taken, each = (all > taken ? all - taken : 0) / (many ? many : 1);
    if (each < 2000) each = 2000;
    for (size_t i = 0; i < parts->n; i++) {
        RShape *p = &parts->p[i].shape;
        if (recipe_fine(p, &own) && !recipe_said(p)) *p = solid_of(s, (RSolid){.is = SOLID_FEWER, .fewer = {*p, each, 0.}});
    }
    for (size_t i = 0; i < parts->n; i++) if (spilt(&parts->p[i])) {
        RSolid o = *parts->p[i].shape.solid;
        o.spill.on = beds(s, parts, i);
        parts->p[i].shape = solid_of(s, o);
    }
}
static Text joined(Star *s, Text a, const char *more) { return recipe_words(call_say(s, "%.*s%s", (int)a.n, a.p, more)); }
CALL(do_done) {
    UNUSED_;
    static const struct { const char *word; uint32_t is; } HOW[] = {{"hull", COLLIDE_HULL}, {"boxes", COLLIDE_BOXES}, {"mesh", COLLIDE_MESH}, {"box", COLLIDE_BOX}, {"ball", COLLIDE_BALL}, {"sphere", COLLIDE_BALL}, {"capsule", COLLIDE_CAPSULE}, {"convex", COLLIDE_CONVEX}, {"none", COLLIDE_NO}};
    OPTIONS(b, "done", 0, "collide", "ao", "sharp", "lods", "shatter", "tris", "hulls", "full");
    // None is what it says here, and not "nothing said": no body to bump into.
    const bool no_body = b.v[0].kind == V_NONE;
    bool told = no_body || has(&b, "collide"); RDone d = {0}; const Val *p; size_t n = 0, k = 0;
    Text word = text(&b, "collide", no_body ? "none" : "hull");
    while (k < COUNT(HOW) && !recipe_is(word, HOW[k].word)) k++;
    if (k == COUNT(HOW)) STOP("done() `collide` should be \"hull\" (one round it all), \"convex\" (up to hulls=8 that follow it), \"box\", \"ball\", \"capsule\", \"boxes\" (your own hull() boxes), \"mesh\" or \"none\", not %q", word);
    d.collide.is = HOW[k].is;
    if (d.collide.is == COLLIDE_CONVEX) { uint32_t c = count(&b, "hulls", 8, 1); d.collide.convex = (uint8_t)(c > 64 ? 64 : c); }
    Val lods = got(&b, "lods");
    bool auto_ = is_text(lods) && recipe_is(said(lods), "auto");
    if (given(lods) && !auto_) star_a_list(s, lods, "done() `lods`, shares of the triangles such as [.5, .2] or \"auto\",", &p, &n);
    if (has(&b, "shatter")) {
        d.shatter = held(got(&b, "shatter"), &call_SHATTER);
        if (!d.shatter) star_fail(s, "done() `shatter` should be made by shatter(n, ...)");
    }
    d.ao = most(real(&b, "ao", 0.10), 0.);
    d.sharp = real(&b, "sharp", 50.);
    for (size_t i = 0; i < n && !BAD; i++) ADD(d.lods, num(s, p[i], "done() `lods`"));
    if (has(&b, "tris")) {
        double t = num(s, got(&b, "tris"), "done() `tris`");
        if (among(t, 100., 2e6)) d.tris = (RU32Opt){true, (uint32_t)t}; else star_fail(s, "done() `tris` is from 100 to 2,000,000, not %g", t);
    }
    d.full = flag(&b, "full", false);
    if (BAD) return WRONG_;
    for (size_t i = 0; i < d.lods.n; i++) if (d.lods.p[i] <= 0. || d.lods.p[i] >= 1.) STOP("done() `lods` are shares of the triangles, such as [.5, .2]");
    // How many triangles there are to share out is known when it is built: 0 stands for that.
    if (auto_) { d.lods = (Reals){0}; ADD(d.lods, 0.); }
    RAssetRecipe *to = call_asset(s, self); RSpan span = here(s);
    // A building nothing is said of is one that can be walked into.
    for (size_t i = 0; i < to->parts.n && !told; i++) if (recipe_open(&to->parts.p[i].shape)) { d.collide.is = COLLIDE_MESH; break; }
    // Soft ground is walked on as if it were even; on a land, that is what is walked on. Of all else this says nothing.
    bool even = to->parts.n > 0 && !told && !to->hulls.n, there = false;
    for (size_t i = 0; i < to->parts.n && even; i++) {
        const RGrown *g = recipe_grown(&to->parts.p[i].shape);
        even = g && g->what.is == GROWN_KIND_GROUND;
        there = even && g->what.ground->on;
    }
    if (even) d.collide.is = there ? COLLIDE_NO : COLLIDE_BOXES;
    if (even && !there) for (size_t i = 0; i < to->parts.n; i++) {
        const RGrown *g = recipe_grown(&to->parts.p[i].shape); const Xf low = xf_at(d3(0., 0., -0.1), d3(0., 0., 0.));
        if (!g->part) ADD(to->hulls, (RHullBox){d3(g->what.ground->size.c[0], g->what.ground->size.c[1], 0.2), xf_after(&to->parts.p[i].xf, &low)});
    }
    // Nobody bumps into a shoal.
    for (size_t i = 0; i < to->parts.n && !told; i++) if (call_is_shoal(&to->parts.p[i].shape)) { d.collide.is = COLLIDE_NO; break; }
    // So few triangles a fish are not to be counted.
    for (size_t i = 0; i < to->parts.n && !has(&b, "sharp"); i++) if (call_is_shoal(&to->parts.p[i].shape)) d.sharp = 115.;
    for (size_t i = 0; i < to->parts.n && !given(lods); i++) if (call_is_shoal(&to->parts.p[i].shape)) { ADD(d.lods, 0.); break; }
    if (to->done) STOP("%t is already done()", to->name);
    if (d.collide.is == COLLIDE_BOXES && !to->hulls.n) warn(s, span, joined(s, to->name, " has collide=\"boxes\" but no hull() boxes, so it gets no collision"), "add a.hull(size, at) before done(), or use collide=\"hull\"");
    if (!has(&b, "ao")) for (size_t i = 0; i < to->parts.n; i++) d.ao = most(d.ao, recipe_shade(&to->parts.p[i].shape));
    if (!to->parts.n) warn(s, span, joined(s, to->name, " has no parts"), "add shapes before done()");
    // What is sculpted shares out how fine it is.
    uint32_t fine = 0; RU32Opt own; bool grown = to->parts.n > 0, tree = false, ground = false;
    for (size_t i = 0; i < to->parts.n; i++) {
        const RShape *p_ = &to->parts.p[i].shape;
        fine += recipe_fine(p_, &own);
        grown = grown && recipe_grown(p_);
        tree = tree || recipe_leafy(p_);
        const RGrown *g = recipe_grown(p_); ground = ground || (g && g->what.is == GROWN_KIND_GROUND);
    }
    if (fine > 1) for (size_t i = 0; i < to->parts.n; i++) to->parts.p[i].shape = recipe_shared(store(s)->m, &to->parts.p[i].shape, fine);
    settled(s, &to->parts, d.tris);
    // Whether a file is so fine that it is thinned is known once it is read (make/own.c), and said then.
    bool filed = false;
    for (size_t i = 0; i < to->parts.n; i++) filed |= recipe_filed(&to->parts.p[i].shape);
    if (d.tris.is && !fine && !filed && !ground) warn(s, span, joined(s, to->name, " has nothing sculpted for done(tris=) to thin"),
        grown && tree ? "world.tree(.., tris=N) grows it with so many, or done(lods=\"auto\") again with less on it for far away"
        : grown ? "done(lods=\"auto\") makes sparser ones for far away; of a kit, kit.solid(\"Wood\").fewer(tris=N) thins one part"
        : "leave tris= out: a prop keeps what its solids are made with; .fewer(tris=) thins one solid, done(lods=\"auto\") makes sparser ones for far away (ground says it to world.terrain(tris=))");
    if (to->used.n && to->texture) {
        RField by = to->used.p[0];
        for (size_t i = 1; i < to->used.n; i++) { RFields f = {0}; ADD(f, by); ADD(f, to->used.p[i]); by = (RField){.is = FIELD_OP, .op = {FIELD_HOW_MAX, f}}; }
        RTexture *t = NEW(RTexture, *to->texture);
        t->mats = (RTextMats){0};
        for (size_t i = 0; i < to->texture->mats.n; i++) { RTextMat m = to->texture->mats.p[i]; m.b.layers = rubbed_layers(s, &m.b.layers, &by); ADD(t->mats, m); }
        t->over = rubbed_layers(s, &t->over, &by);
        to->texture = t;
    }
    to->used.n = 0;
    to->done = NEW(RDone, d);
    return self;
}
const Native call_ASSETS[] = {TAKES("box", do_box), TAKES("span", do_span), TAKES("sheet", do_sheet), TAKES("lathe", do_lathe), TAKES("tube", do_tube), TAKES("loft", do_loft), TAKES("bolt", do_bolt), TAKES("add", do_add),
    TAKES("spill", do_spill), TAKES("ply", do_ply), TAKES("hull", do_hull), TAKES("socket", do_socket), {"clear_hulls", do_clear_hulls, NULL, 0, NULL, NULL}, TAKES("used", do_used), TAKES("texture", do_texture), TAKES("done", do_done), TAKES("stages", call_stages)};
const size_t call_N_ASSETS = COUNT(call_ASSETS);
const HostType call_ASSET = {.name = "Asset", .methods = call_ASSETS, .n = COUNT(call_ASSETS), .attr = attr_asset, .show = show_asset, .same = same_asset, .hash = hash_asset};

// ---- xf and Rng
static Text show_xf(Star *s, Val v) { Text t = show(s, recipe_way_Xf(), v.host->of); return recipe_words(call_say(s, "xf%.*s", (int)t.n - 2, t.p + 2)); }
CALL(do_point) {
    UNUSED_;
    D3 p = vec3(s, a[0], "point"); const Xf *x = self.host->of; Val o[3];
    if (BAD) return WRONG_;
    for (int r = 0; r < 3; r++) o[r] = star_num(x->m[r][0] * p.c[0] + x->m[r][1] * p.c[1] + x->m[r][2] * p.c[2] + x->m[r][3]);
    return star_tuple(s, o, 3);
}
static Val new_xf(Star *s, Xf x) { return star_host(s, &call_XF, NEW(Xf, x)); }
CALL(do_then_after) {
    UNUSED_;
    const Xf *in = held(a[0], &call_XF);
    if (!in) STOP("inner should be an xf");
    return new_xf(s, xf_after(self.host->of, in));
}
static const Param P[] = {{"p", P_ANY}}, INNER[] = {{"inner", P_ANY}}, AB[] = {{"a", P_ANY}, {"b", P_ANY}}, MU[] = {{"mu", P_ANY}, {"sigma", P_ANY}}, IJ[] = {{"a", P_INT}, {"b", P_INT}}, ITEMS[] = {{"items", P_ANY}};
static const Native ON_XF[] = {{"point", do_point, PARAMS(P), NULL, NULL}, {"then_after", do_then_after, PARAMS(INNER), NULL, NULL}};
/// Where its middle is and which way its x, y and z look: `out`, its z, is what tex.stamp(at, dir=) and the like ask for.
static Val attr_xf(Star *s, Val v, Text name) {
    static const char *const NAMES[] = {"x", "y", "z", "at", "out"};
    const Xf *x = v.host->of; size_t k = 0;
    while (k < COUNT(NAMES) && !recipe_is(name, NAMES[k])) k++;
    if (k == COUNT(NAMES)) return (Val){0};
    if (k == 4) k = 2;
    return star_tuple(s, (const Val[]){star_num(x->m[0][k]), star_num(x->m[1][k]), star_num(x->m[2][k])}, 3);
}
const HostType call_XF = {.name = "xf", .methods = ON_XF, .n = COUNT(ON_XF), .attr = attr_xf, .show = show_xf};

static double dice(Val self) {     // splitmix64
    uint64_t *state = self.host->of, z = *state += 0x9E3779B97F4A7C15;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EB;
    z ^= z >> 31;
    return (double)(z >> 11) / 9007199254740992.;
}
static Text show_rng(Star *s, Val v) { (void)s; (void)v; return T("Rng"); }
CALL(do_random) { UNUSED_; (void)s; return star_num(dice(self)); }
CALL(do_uniform) { UNUSED_; double x = num(s, a[0], "a"), y = num(s, a[1], "b"); return BAD ? WRONG_ : star_num(x + (y - x) * dice(self)); }
CALL(do_gauss) {
    UNUSED_;
    double u = most(dice(self), 1e-300), v = dice(self), mu = num(s, a[0], "mu"), sigma = num(s, a[1], "sigma");
    return BAD ? WRONG_ : star_num(mu + sigma * sqrt(-2. * log(u)) * cos(6.28318530717958647692528676655900577 * v));
}
CALL(do_randint) {
    UNUSED_;
    int32_t from = (int32_t)a[0].i, to = (int32_t)a[1].i;
    if (to < from) STOP("randint() needs a <= b");
    int32_t wide_ = (int32_t)((uint32_t)to - (uint32_t)from + 1u);
    return star_int((int32_t)((uint32_t)from + (uint32_t)(int32_t)((double)wide_ * dice(self))));
}
CALL(do_choice) {
    UNUSED_;
    const Val *p; size_t n = 0;
    if (!star_a_list(s, a[0], "choice()", &p, &n)) return WRONG_;
    if (!n) STOP("choice() of an empty list");
    size_t k = place((double)n * dice(self));
    return p[k < n ? k : n - 1];
}
static const Native ON_RNG[] = {{"random", do_random, NULL, 0, NULL, NULL}, {"uniform", do_uniform, PARAMS(AB), NULL, NULL}, {"gauss", do_gauss, PARAMS(MU), NULL, NULL}, {"randint", do_randint, PARAMS(IJ), NULL, NULL}, {"choice", do_choice, PARAMS(ITEMS), NULL, NULL}};
const HostType call_RNG = {.name = "Rng", .methods = ON_RNG, .n = COUNT(ON_RNG), .show = show_rng};
static Text show_shatter(Star *s, Val v) { return recipe_words(call_say(s, "shatter(%u)", ((const RShatter *)v.host->of)->n)); }
const HostType call_SHATTER = {.name = "shatter", .show = show_shatter};

// ---- what stands alone
bool call_no_name(Text n) { return !n.n || memchr(n.p, '/', n.n) || memchr(n.p, '\\', n.n) || memchr(n.p, '.', n.n); }
bool call_taken(Star *s, Text name) {
    const RRecipe *r = &store(s)->recipe;
    for (size_t i = 0; i < r->figures.n; i++) if (recipe_alike(r->figures.p[i].name, name)) return true;
    for (size_t i = 0; i < r->assets.n; i++) if (recipe_alike(r->assets.p[i].name, name)) return true;
    return false;
}
CALL(do_Asset) {
    UNUSED_;
    Text name = said(a[0]); RAssetRecipes *all = &store(s)->recipe.assets;
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, name)) { RSpan at = all->p[i].span; STOP("an asset named %q was already started at %t:%i:%i", name, at.file, (int64_t)at.line, (int64_t)at.col); }
    if (call_no_name(name)) STOP("an asset name is a file name: letters, digits and _ (%q)", name);
    ADD(*all, (RAssetRecipe){.name = name, .span = here(s)});
    return star_host(s, &call_ASSET, NEW(Handle, (Handle){all->n - 1, name}));
}
static Val pair(Star *s, double x, double y) { return star_tuple(s, (const Val[]){star_num(x), star_num(y)}, 2); }
static Val listed(Star *s, Val *p, size_t n) { return BAD ? WRONG_ : star_list(s, p, n); }
D2s call_rr(Star *s, double w, double h, double r, uint32_t seg, double cx, double cy) {
    static const double SIDE[4][2] = {{1., 1.}, {-1., 1.}, {-1., -1.}, {1., -1.}};
    D2s p = {0};
    if (!star_afford(s, 4 * ((size_t)seg + 1), 64)) return p;
    r = least(least(r, w / 2. - 1e-5), h / 2. - 1e-5);
    for (int k = 0; k < 4; k++) for (uint32_t i = 0; i <= seg; i++) {
        double t = 1.57079632679489661923132169163975144 * (k + (double)i / seg);
        ADD(p, (D2){{cx + SIDE[k][0] * (w / 2. - r) + r * cos(t), cy + SIDE[k][1] * (h / 2. - r) + r * sin(t)}});
    }
    return p;
}
CALL(do_rr) {
    UNUSED_;
    double w = num(s, a[0], "rr() w"), h = num(s, a[1], "rr() h"), r = num(s, a[2], "rr() r");
    double cx = !given(a[4]) || a[4].kind == V_NONE ? 0. : num(s, a[4], "rr() cx"), cy = !given(a[5]) || a[5].kind == V_NONE ? 0. : num(s, a[5], "rr() cy");
    int64_t seg = given(a[3]) ? a[3].i : 8;
    if (BAD) return WRONG_;
    D2s p = call_rr(s, w, h, r, seg < 1 ? 1 : (uint32_t)seg, cx, cy);
    Val *o = star_room(s, p.n * sizeof *o);
    for (size_t i = 0; i < p.n; i++) o[i] = pair(s, p.p[i].c[0], p.p[i].c[1]);
    return listed(s, o, p.n);
}
CALL(do_rect) {
    UNUSED_;
    double x = num(s, a[0], "x1"), y = num(s, a[1], "y1"), z = num(s, a[2], "x2"), w = num(s, a[3], "y2");
    return listed(s, (Val[]){pair(s, x, y), pair(s, z, y), pair(s, z, w), pair(s, x, w)}, 4);
}
CALL(do_arc) {
    UNUSED_;
    double cx = num(s, a[0], "cx"), cy = num(s, a[1], "cy"), r = num(s, a[2], "r"), from = call_turned(s, num(s, a[3], "a0"), "arc() `a0`"), to = call_turned(s, num(s, a[4], "a1"), "arc() `a1`");
    int64_t n = given(a[5]) && a[5].i > 1 ? a[5].i : given(a[5]) ? 1 : 8;
    if (BAD || !star_afford(s, (size_t)n + 1, 80)) return WRONG_;
    Val *o = star_room(s, ((size_t)n + 1) * sizeof *o);
    for (int64_t i = 0; i <= n; i++) { double t = (from + (to - from) * (double)i / (double)n) * (3.14159265358979323846264338327950288 / 180.); o[i] = pair(s, cx + r * cos(t), cy + r * sin(t)); }
    return listed(s, o, (size_t)n + 1);
}
CALL(do_flat) {
    UNUSED_;
    double z = num(s, a[1], "flat() z"); D2s p = call_points2(s, a[0], "flat() outline");
    if (BAD) return WRONG_;
    Val *o = star_room(s, p.n * sizeof *o);
    for (size_t i = 0; i < p.n; i++) o[i] = star_tuple(s, (const Val[]){star_num(p.p[i].c[0]), star_num(p.p[i].c[1]), star_num(z)}, 3);
    return listed(s, o, p.n);
}
static bool none(Val v) { return !given(v) || v.kind == V_NONE; }
/// The axes of a thing whose x, y or z look the ways said (a way of (0, 0, 0) is one not said): the first said of x, z and y looks exactly
/// there, another as near as it can, and with none beside it z is as upright as it can be (or y, where z is the one said).
static Xf ways_xf(Star *s, D3 at, const D3 way[3]) {
    static const int FIRST[] = {0, 2, 1};
    static const char *const AXES[] = {"x", "y", "z"};
    int main_ = -1, side = -1;
    for (size_t i = 0; i < COUNT(FIRST); i++) if (dlen(way[FIRST[i]]) > 1e-12) { if (main_ < 0) main_ = FIRST[i]; else if (side < 0) side = FIRST[i]; }
    if (main_ < 0) { star_fail(s, "xf() `x`, `y`, `z` are the ways its axes look, such as z=(0, 1, 0), not (0, 0, 0)"); return xf_none(); }
    D3 ax[3] = {{{0.}}}, near;
    ax[main_] = line_way(way[main_]);
    if (side >= 0) near = way[side];
    else { side = main_ == 2 ? 1 : 2; near = fabs(ax[main_].c[2]) < 0.92 ? d3(0., 0., 1.) : d3(0., 1., 0.); }
    near = dsub(near, dmul(ax[main_], ddot(ax[main_], near)));
    if (dlen(near) <= 1e-9 * dlen(way[side])) star_fail(s, "xf() `%s` and `%s` look along one line, which says nothing of the way it is turned", AXES[main_], AXES[side]);
    ax[side] = line_way(near);
    const int last = 3 - main_ - side;
    ax[last] = dcross(ax[(last + 1) % 3], ax[(last + 2) % 3]);
    Xf o = xf_move(at);
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) o.m[r][c] = ax[c].c[r];
    return o;
}
CALL(do_xf) {
    UNUSED_;
    D3 at = none(a[0]) ? (D3){0} : vec3(s, a[0], "xf() at"), rot = none(a[1]) ? (D3){0} : call_turned3(s, vec3(s, a[1], "xf() rot"), "xf() `rot`"), way[3] = {{{0.}}};
    static const char *const SAYS[] = {"xf() x", "xf() y", "xf() z"};
    bool ways = false;
    for (int k = 0; k < 3; k++) if (!none(a[2 + k])) { ways = true; way[k] = vec3(s, a[2 + k], SAYS[k]); }
    if (ways && !none(a[1])) star_fail(s, "xf() takes `rot`, or the ways its axes look (`x`, `y`, `z`), not both");
    if (BAD) return WRONG_;
    const Xf o = ways ? ways_xf(s, at, way) : xf_at(at, rot);
    return BAD ? WRONG_ : new_xf(s, o);
}
CALL(do_Rng) { UNUSED_; return star_host(s, &call_RNG, NEW(uint64_t, call_seed(said(a[0])))); }
CALL(do_shatter) {
    UNUSED_;
    if (a[0].i < 2 || a[0].i > 100) STOP("shatter() makes 2 to 100 pieces, not %i", a[0].i);
    D3 along = none(a[2]) ? d3(1., 1., 1.) : vec3(s, a[2], "shatter() along");
    RD3Opt hit = {0};
    if (!none(a[4])) hit = (RD3Opt){true, vec3(s, a[4], "shatter() at")};
    if (BAD) return WRONG_;
    return star_host(s, &call_SHATTER, NEW(RShatter, (RShatter){(uint32_t)a[0].i, given(a[1]) ? (uint64_t)a[1].i : 1, along, given(a[3]) ? said(a[3]) : T("Fracture"), hit}));
}
static double to_tenths(double x) { return round(x * 1e4) / 1e4; }
/// What was given by name, as JSON.
static Json words(Star *s, Val dict, const char *who) {
    size_t n; const Val *keys; Json all = {.kind = JSON_OBJECT};
    if (!star_items(s, dict, &keys, &n)) return all;
    JsonPair *p = star_room(s, n * sizeof *p);
    for (size_t i = 0; i < n && !BAD; i++) {
        Text k = said(keys[i]);
        p[i] = (JsonPair){k.p, k.n, call_json(s, star_get(s, dict, keys[i]))};
        if (BAD) star_fail_in(s, "%s `%t` cannot be written out: ", who, k);
    }
    all.n = n; all.pairs = p;
    return all;
}
/// What a picture or an effect is asked for, as JSON: `first` before the rest. Assets go in by their names.
static Json asked(Star *s, Val dict, const char *who, JsonPair *first) {
    size_t n = 0, k = 0; const Val *keys; Json all = {.kind = JSON_OBJECT};
    if (!star_items(s, dict, &keys, &n)) return all;
    JsonPair *p = star_room(s, (n + 1) * sizeof *p);
    if (first) p[k++] = *first;
    for (size_t i = 0; i < n; i++) {
        Text key = said(keys[i]); Val v = star_get(s, dict, keys[i]); const Handle *h = held(v, &call_ASSET); Json to = {0};
        if (h) to = (Json){.kind = JSON_TEXT, .n = h->name.n, .text = h->name.p}; else to = call_json(s, v);
        if (BAD) {
            Text why = recipe_words(call_say(s, "%.*s", (int)star_wrong(s)->why.n, star_wrong(s)->why.p));
            star_forgive(s);
            star_fail(s, "%s `%t` cannot be written out: %t (assets and figures go in by their names)", who, key, why);
            return all;
        }
        p[k++] = (JsonPair){key.p, key.n, to};
    }
    all.n = k; all.pairs = p;
    return all;
}
static Text written(Star *s, const Json *j) { JsonOut o = json_out(store(s)->m, false); json_put(&o, j); return (Text){(const char *)o.to.p, o.to.n}; }
CALL(do_render) {
    UNUSED_;
    RRenderRecipe r = {.name = said(a[0]), .ask = asked(s, a[1], "render()", NULL), .span = here(s)}; RRenderRecipes *all = &store(s)->recipe.renders;
    if (BAD) return WRONG_;
    if (!store(s)->help->render) return call_later(s, "render");
    if (!store(s)->help->render(s, written(s, &r.ask))) return WRONG_;
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, r.name)) STOP("two renders are named %q: each needs its own name", r.name);
    ADD(*all, r);
    return star_none();
}
/// What is left of a thing an effect bursts, each an asset of its own: from the thing's body, its first part, as it is painted, and burnt.
static void shards(Star *s, Text of, Text effect, RSpan span) {
    static const char *const LEFT[] = {"Torn", "Lid", "Scrap1", "Scrap2", "Scrap3"};
    RAssetRecipes *all = &store(s)->recipe.assets; const RAssetRecipe *found = NULL; size_t had = all->n;
    for (size_t i = 0; i < had && !found; i++) if (recipe_alike(all->p[i].name, of) && all->p[i].done) found = &all->p[i];
    if (!found) { star_fail(s, "effect(%q) `bursts` names an asset that is done before it, such as a drum, not %q", effect, of); return; }
    if (!store(s)->help->burnt) { call_later(s, "effect"); return; }
    const RAssetRecipe whole = *found; Text bare = of;
    static const char *const HEAD[] = {"SM_", "SK_", "S_", "M_"};
    for (int i = 0; i < 4 && bare.n == of.n; i++) { size_t k = strlen(HEAD[i]); if (of.n >= k && !memcmp(of.p, HEAD[i], k)) bare = (Text){of.p + k, of.n - k}; }
    for (uint32_t i = 0; i < 5; i++) {
        RAssetRecipe one = whole; bool there = false;
        one.name = recipe_words(call_say(s, "SM_%.*s_%s", (int)bare.n, bare.p, LEFT[i]));
        for (size_t k = 0; k < had; k++) there |= recipe_alike(all->p[k].name, one.name);
        if (there) continue;
        one.parts = (RParts){0}; one.hulls = (RHullBoxs){0};
        if (whole.parts.n) { RPart p = whole.parts.p[0]; p.shape = solid_of(s, (RSolid){.is = SOLID_BURST, .burst = {p.shape, {.open = 95., .petals = 7, .start = 0.30, .seed = 3, .piece = i}}}); ADD(one.parts, p); }
        if (whole.texture) {
            RTexture t = *whole.texture; RLayers burnt = {0};
            t.mats = (RTextMats){0}; t.over = (RLayers){0};
            for (size_t k = 0; k < whole.texture->mats.n; k++) if (one.parts.n && recipe_alike(whole.texture->mats.p[k].a, one.parts.p[0].mat)) ADD(t.mats, whole.texture->mats.p[k]);
            for (size_t k = 0; k < whole.texture->over.n; k++) ADD(t.over, whole.texture->over.p[k]);
            store(s)->help->burnt(s, i * 31 + 5, &burnt);
            for (size_t k = 0; k < burnt.n; k++) ADD(t.over, burnt.p[k]);
            if (i && t.size > 1024) t.size = 1024;
            one.texture = NEW(RTexture, t);
        }
        RDone d = *whole.done;
        d.shatter = NULL; d.collide = (RCollide){.is = COLLIDE_HULL};
        one.done = NEW(RDone, d); one.span = span;
        ADD(*all, one);
    }
}
CALL(do_effect) {
    UNUSED_;
    Text kind = said(a[1]); JsonPair first = {"kind", 4, {.kind = JSON_TEXT, .n = kind.n, .text = kind.p}};
    REffectRecipe e = {.name = said(a[0]), .ask = asked(s, a[2], "effect()", &first), .span = here(s)}; REffectRecipes *all = &store(s)->recipe.effects; bool there = call_taken(s, e.name);
    if (BAD) return WRONG_;
    if (!store(s)->help->effect) return call_later(s, "effect");
    if (!store(s)->help->effect(s, written(s, &e.ask), e.name)) return WRONG_;
    for (size_t i = 0; i < all->n; i++) there |= recipe_alike(all->p[i].name, e.name);
    if (there) STOP("two things are named %q: an effect needs its own name", e.name);
    const Json *bursts = json_get(&e.ask, "bursts");
    if (bursts && bursts->kind == JSON_TEXT) shards(s, (Text){bursts->text, bursts->n}, e.name, e.span);
    if (BAD) return WRONG_;
    ADD(*all, e);
    return star_none();
}
CALL(do_put) {
    UNUSED_;
    if (call_is_decal(s, a[0])) return call_marked(s, a);
    if (!given(a[1])) STOP("Missing parameter `at` for call to `put`");
    RPlaced p = {.kind = given(a[3]) ? said(a[3]) : T("Static")};
    const Handle *whole = held(a[0], &call_FIGURE);
    p.mesh = whole ? whole->name : call_named(s, a[0], "put() mesh");
    p.at = vec3(s, a[1], "put() at");
    if (!none(a[4])) p.rot = vec3(s, a[4], "put() rot"); else if (!none(a[2])) p.rot.c[2] = num(s, a[2], "put() yaw");
    if (BAD) return WRONG_;
    p.props = words(s, a[5], "put()");
    if (BAD) return WRONG_;
    call_turned3(s, p.rot, none(a[4]) ? "put() `yaw`" : "put() `rot`");
    // Whatever else is said is handed on to the engine by its name; these are no such thing.
    for (size_t i = 0; i < p.props.n; i++) {
        const Text k = {p.props.pairs[i].key, p.props.pairs[i].len};
        if (recipe_is(k, "rotation") || recipe_is(k, "position")) star_fail(s, "put() has no option `%t`; it takes mesh, at, yaw, kind, rot; did you mean `%s`?", k, *k.p == 'r' ? "rot" : "at");
    }
    if (BAD) return WRONG_;
    for (int k = 0; k < 3; k++) p.at.c[k] = to_tenths(p.at.c[k]);
    p.span = here(s);
    ADD(store(s)->recipe.placed, p);
    return star_none();
}
CALL(do_material) {
    UNUSED_;
    RStuff new; RStuffs *all = &store(s)->stuffs;
    if (!call_stuff(s, a, &new)) return WRONG_;
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, new.name)) { RSpan at = all->p[i].span; STOP("material(%q) was said already at %t:%i:%i", new.name, at.file, (int64_t)at.line, (int64_t)at.col); }
    ADD(*all, new);
    return star_none();
}
CALL(do_print) {
    UNUSED_;
    const Val *p; size_t n; Bytes line = {0}; Mem *m = store(s)->m;
    line.p = mem_grow(m, NULL, &line.cap, 16, 1);
    if (!star_items(s, a[0], &p, &n)) return WRONG_;
    for (size_t i = 0; i < n; i++) { Text t = star_str(s, p[i]); if (i) bytes_put(m, &line, " ", 1); bytes_put(m, &line, t.p, t.n); }
    if (BAD) return WRONG_;
    ADD(store(s)->recipe.printed, (Text){(const char *)line.p, line.n});
    return star_none();
}
static const Param NAME[] = {{"name", P_TEXT}}, SEED[] = {{"seed", P_TEXT}}, RR[] = {{"w", P_ANY}, {"h", P_ANY}, {"r", P_ANY}, {"seg", P_INT | P_OPT}, {"cx", P_ANY | P_OPT}, {"cy", P_ANY | P_OPT}},
    RECT[] = {{"x1", P_ANY}, {"y1", P_ANY}, {"x2", P_ANY}, {"y2", P_ANY}}, ARC[] = {{"cx", P_ANY}, {"cy", P_ANY}, {"r", P_ANY}, {"a0", P_ANY}, {"a1", P_ANY}, {"n", P_INT | P_OPT}},
    FLAT[] = {{"outline", P_ANY}, {"z", P_ANY}}, XF[] = {{"at", P_ANY | P_OPT}, {"rot", P_ANY | P_OPT}, {"x", P_ANY | P_OPT}, {"y", P_ANY | P_OPT}, {"z", P_ANY | P_OPT}}, SHATTER[] = {{"n", P_INT}, {"seed", P_INT | P_OPT}, {"along", P_ANY | P_OPT}, {"mat", P_TEXT | P_OPT}, {"at", P_ANY | P_OPT}},
    PUT[] = {{"mesh", P_ANY}, {"at", P_ANY | P_OPT}, {"yaw", P_ANY | P_OPT}, {"kind", P_TEXT | P_OPT}, {"rot", P_ANY | P_OPT}, {"props", P_WORDS}}, REST[] = {{"args", P_REST}}, RENDER[] = {{"name", P_TEXT}, {"ask", P_WORDS}}, EFFECT[] = {{"name", P_TEXT}, {"kind", P_TEXT}, {"ask", P_WORDS}};
const Native call_ALONES[] = {{"render", do_render, PARAMS(RENDER), NULL, NULL}, {"effect", do_effect, PARAMS(EFFECT), NULL, NULL}, {"Asset", do_Asset, PARAMS(NAME), NULL, NULL}, {"rr", do_rr, PARAMS(RR), NULL, NULL}, {"rect", do_rect, PARAMS(RECT), NULL, NULL}, {"arc", do_arc, PARAMS(ARC), NULL, NULL}, {"flat", do_flat, PARAMS(FLAT), NULL, NULL},
    {"xf", do_xf, PARAMS(XF), NULL, NULL}, {"Rng", do_Rng, PARAMS(SEED), NULL, NULL}, {"shatter", do_shatter, PARAMS(SHATTER), NULL, NULL}, {"put", do_put, PARAMS(PUT), NULL, NULL}, TAKES("look", call_do_look), TAKES("material", do_material), {"print", do_print, PARAMS(REST), NULL, NULL}};
const size_t call_N_ALONES = COUNT(call_ALONES);
