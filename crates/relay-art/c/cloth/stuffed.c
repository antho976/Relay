// Cloth sewn to a form and filled: bags, sacks, cushions, padded straps, toys. The surface of a rough solid, or panels drawn flat, is the cloth; it has
// a little more of it than the form needs, is held short along its seams and cords, and is let fall round what fills it. So its folds are the cloth's own.
#include "cloth/in.h"
#include "tex/noise.h"

Why order_remesh(Mem *mem, const Mesh *m, float edge, float sharp, unsigned threads, Mesh *out);        // model/model.h, whose names clash with recipe.h's

typedef enum { SEAM, CORD, RIM } LineIs;
/// A line of the cloth: `tight`, how much shorter it is than what it goes round, `wide` that of a strap.
typedef struct { const char *name; Ids v; bool closed; LineIs is; double tight, wide; } Line;
LIST(Line, Lines);
/// The cloth as it is made: `piece` of each triangle is the panel it is of.
typedef struct { D3s at; Tris tris; Side3s sides; Flat3s flat; Ids piece; Lines lines; } Soft;
LIST(Ids, IdRows);

/// How hard what is packed pushes out, N a square metre.
static const double PACKED = 3.;

static double squared(double x) { return x * x; }
static Tri3 corners_of(D3s at, Tri v) { return (Tri3){{narrow(AT(at, v.v[0])), narrow(AT(at, v.v[1])), narrow(AT(at, v.v[2]))}}; }
static Bvh tree_of(Mem *m, D3s at, Tris tris, unsigned threads) { Tri3s t = {0}; for (size_t i = 0; i < tris.n; i++) PUSH(m, t, corners_of(at, AT(tris, i))); return bvh_new(m, t, threads); }
static D3 area2(D3s at, Tri v) { return dcross(dsub(AT(at, v.v[1]), AT(at, v.v[0])), dsub(AT(at, v.v[2]), AT(at, v.v[0]))); }
static void box_of(D3s at, D3 *lo, D3 *hi) { *lo = d3(MOST, MOST, MOST); *hi = d3(-MOST, -MOST, -MOST); for (size_t i = 0; i < at.n; i++) { *lo = dleast(*lo, AT(at, i)); *hi = dmost(*hi, AT(at, i)); } }
static double grain(D3 p, double size, uint32_t seed) { return (double)noise_smooth(v3((float)(p.c[0] / size), (float)(p.c[1] / size), (float)(p.c[2] / size)), seed, (Wrap){{0, 0, 0}}); }

// ------------------------------------------------------------------ lines on it

static D3s ways_of(Mem *m, D3s at, Tris tris) {
    D3s n = {0};
    ZEROED(m, n, at.n);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) { D3 *q = &AT(n, AT(tris, t).v[k]); *q = dadd(*q, area2(at, AT(tris, t))); }
    for (size_t i = 0; i < n.n; i++) AT(n, i) = dunit(AT(n, i));
    return n;
}

static uint32_t third(Tri v, Edge e) { for (int k = 0; k < 3; k++) if (v.v[k] != e.v[0] && v.v[k] != e.v[1]) return v.v[k]; return v.v[0]; }
/// Edges as lines: each goes on until it closes, ends, or meets others.
static void chained(Mem *m, Edges of, size_t points, Line like, Lines *out) {
    IdRows at = {0};
    Flags done = {0};
    ZEROED(m, at, points);
    ZEROED(m, done, of.n);
    for (size_t i = 0; i < of.n; i++) for (int k = 0; k < 2; k++) PUSH(m, AT(at, AT(of, i).v[k]), (uint32_t)i);
    for (int round_ = 0; round_ < 2; round_++) for (size_t i = 0; i < of.n; i++) for (int k = 0; k < 2; k++) {
        uint32_t from = AT(of, i).v[k], e = (uint32_t)i, v = from;
        // First from where lines meet or end, then what is left: rings.
        if (AT(done, i) || (!round_ && AT(at, from).n == 2)) continue;
        Line l = like;
        l.v = (Ids){0};
        PUSH(m, l.v, v);
        for (;;) {
            AT(done, e) = 1;
            v = AT(of, e).v[0] == v ? AT(of, e).v[1] : AT(of, e).v[0];
            if (v == from) { l.closed = true; break; }
            PUSH(m, l.v, v);
            const Ids *n = &AT(at, v);
            if (n->n != 2) break;
            e = AT(*n, 0) == e ? AT(*n, 1) : AT(*n, 0);
            if (AT(done, e)) break;
        }
        if (l.v.n > 1) PUSH(m, *out, l);
    }
}
/// All round where a plane passes: the points nearest to it are moved onto it, along edges, those of other lines along those.
/// How far past the plane of a line a place is: a height or the like, or square across at the second of its two places, seen from the first.
static double past_(const RSoftLine *l, D3 p) {
    if (l->pts.n < 2) return p.c[l->axis % 3] - l->at;
    return ddot(dunit(dsub(l->pts.p[1], l->pts.p[0])), dsub(p, l->pts.p[1]));
}
/// The points near such a cut that hang together with where it is: across one arm, not the leg beside it.
static Flags local_to(Mem *m, const Soft *s, const RSoftLine *l, double step) {
    Flags in = {0};
    ZEROED(m, in, s->at.n);
    if (l->pts.n < 2) { FILL(in, 1); return in; }
    uint32_t near = 0;
    for (size_t i = 1; i < s->at.n; i++) if (dlen(dsub(AT(s->at, i), l->pts.p[1])) < dlen(dsub(AT(s->at, near), l->pts.p[1]))) near = (uint32_t)i;
    AT(in, near) = 1;
    for (bool more = true; more;) {
        more = false;
        for (size_t t = 0; t < s->tris.n; t++) {
            const Tri v = AT(s->tris, t);
            if (!(AT(in, v.v[0]) | AT(in, v.v[1]) | AT(in, v.v[2]))) continue;
            for (int k = 0; k < 3; k++) if (!AT(in, v.v[k]) && fabs(past_(l, AT(s->at, v.v[k]))) < step * 2.) { AT(in, v.v[k]) = 1; more = true; }
        }
    }
    return in;
}
static bool ringed(Mem *m, Soft *s, const RSoftLine *r, double step, const SideList *e, Flags fixed, Line like, Lines *out) {
    const size_t n = s->at.n;
    Reals f = {0}, by = {0};
    D3s to = {0};
    Edges on = {0};
    const Flags in = local_to(m, s, r, step);
    for (size_t i = 0; i < n; i++) { const double x = past_(r, AT(s->at, i)); PUSH(m, f, fabs(x) < 1e-7 ? 0. : x); PUSH(m, by, MOST); PUSH(m, to, AT(s->at, i)); }
    for (size_t i = 0; i < e->ends.n; i++) {
        const Edge v = AT(e->ends, i);
        const double a = AT(f, v.v[0]), b = AT(f, v.v[1]);
        if (!(a * b < 0.) || !(AT(in, v.v[0]) | AT(in, v.v[1]))) continue;
        const double t = a / (a - b);
        const bool f0 = AT(fixed, v.v[0]), f1 = AT(fixed, v.v[1]);
        const int k = f0 != f1 ? f0 : t > 0.5;
        const uint32_t p = v.v[k];
        const double far = (k ? 1. - t : t) * dlen(dsub(AT(s->at, v.v[1]), AT(s->at, v.v[0]))) - (f0 && f1 ? 1. : 0.);
        if (far < AT(by, p)) { AT(by, p) = far; AT(to, p) = dadd(dmul(AT(s->at, v.v[0]), 1. - t), dmul(AT(s->at, v.v[1]), t)); }
    }
    for (size_t i = 0; i < n; i++) if (AT(by, i) < MOST) { AT(s->at, i) = AT(to, i); AT(f, i) = 0.; }
    for (size_t i = 0; i < e->ends.n; i++) {
        const Edge v = AT(e->ends, i);
        const uint32_t from = AT(e->from, i);
        if (AT(f, v.v[0]) != 0. || AT(f, v.v[1]) != 0. || !AT(in, v.v[0]) || AT(e->from, i + 1) - from != 2) continue;
        const bool up = AT(f, third(AT(s->tris, AT(e->faces, from)), v)) > 0., over = AT(f, third(AT(s->tris, AT(e->faces, from + 1)), v)) > 0.;
        if (up != over) PUSH(m, on, v);
    }
    chained(m, on, n, like, out);
    return on.n > 0;
}
static double off_line(D3 p, D3 a, D3 b, D3 *at) {
    const D3 d = dsub(b, a);
    *at = dadd(a, dmul(d, within(ddot(dsub(p, a), d) / most(ddot(d, d), 1e-18), 0., 1.)));
    return dlen(dsub(p, *at));
}
/// The way along edges from one point to another that keeps nearest to the straight one, put on `v` after its first.
static bool walk(Mem *m, const Soft *s, const SideList *e, const IdRows *at, uint32_t from, uint32_t to, double step, Ids *v) {
    const size_t n = s->at.n;
    const D3 a = AT(s->at, from), b = AT(s->at, to);
    Reals far = {0};
    Ids back = {0}, way = {0};
    Flags done = {0};
    SIZED(m, far, n); FILL(far, MOST);
    SIZED(m, back, n); FILL(back, NOT_ONE);
    ZEROED(m, done, n);
    AT(far, from) = 0.;
    for (;;) {
        uint32_t p = NOT_ONE;
        for (size_t i = 0; i < n; i++) if (!AT(done, i) && AT(far, i) < MOST && (p == NOT_ONE || AT(far, i) < AT(far, p))) p = (uint32_t)i;
        if (p == NOT_ONE) return false;
        if (p == to) break;
        AT(done, p) = 1;
        for (size_t k = 0; k < AT(*at, p).n; k++) {
            const Edge x = AT(e->ends, AT(AT(*at, p), k));
            const uint32_t q = x.v[0] == p ? x.v[1] : x.v[0];
            D3 on;
            const double off = off_line(AT(s->at, q), a, b, &on) / (step * 1.5), l = AT(far, p) + dlen(dsub(AT(s->at, q), AT(s->at, p))) * (1. + off * off);
            if (l < AT(far, q)) { AT(far, q) = l; AT(back, q) = p; }
        }
    }
    for (uint32_t p = to; p != from; p = AT(back, p)) PUSH(m, way, p);
    for (size_t i = way.n; i-- > 0;) PUSH(m, *v, AT(way, i));
    return true;
}
static uint32_t nearest_to(D3s at, D3 p) { uint32_t b = 0; for (size_t i = 1; i < at.n; i++) if (dlen(dsub(AT(at, i), p)) < dlen(dsub(AT(at, b), p))) b = (uint32_t)i; return b; }
/// Along places: their points are brought onto the line, and that onto the form.
static bool drawn(Mem *m, Soft *s, const RSoftLine *r, const SideList *e, Flags fixed, const Bvh *skin, double step, Line like, Lines *out) {
    IdRows at = {0};
    D3s pts = {0};
    ZEROED(m, at, s->at.n);
    for (size_t i = 0; i < e->ends.n; i++) for (int k = 0; k < 2; k++) PUSH(m, AT(at, AT(e->ends, i).v[k]), (uint32_t)i);
    for (size_t i = 0; i < r->pts.n; i++) { Near n; PUSH(m, pts, bvh_nearest(skin, narrow(AT(r->pts, i)), 1e6f, &n) ? wide(n.at) : AT(r->pts, i)); }
    Line l = like;
    l.v = (Ids){0};
    uint32_t v = nearest_to(s->at, AT(pts, 0));
    PUSH(m, l.v, v);
    for (size_t i = 1; i < pts.n; i++) {
        const uint32_t to = nearest_to(s->at, AT(pts, i));
        if (to == v) continue;
        if (!walk(m, s, e, &at, v, to, step, &l.v)) return false;
        v = to;
    }
    if (l.v.n < 2) return false;
    if (l.v.n > 3 && AT(l.v, 0) == AT(l.v, l.v.n - 1)) { l.closed = true; l.v.n--; }
    for (size_t i = 0; i < l.v.n; i++) {
        const uint32_t p = AT(l.v, i);
        D3 best = AT(s->at, p), on;
        double far = MOST;
        Near n;
        if (AT(fixed, p)) continue;
        for (size_t k = 0; k + 1 < pts.n; k++) { const double d = off_line(AT(s->at, p), AT(pts, k), AT(pts, k + 1), &on); if (d < far) { far = d; best = on; } }
        if (far < step * 1.5 && bvh_nearest(skin, narrow(best), 1e6f, &n)) AT(s->at, p) = wide(n.at);
    }
    PUSH(m, *out, l);
    return true;
}
static void fix(Flags fixed, const Lines *l, size_t from) { for (size_t i = from; i < l->n; i++) for (size_t k = 0; k < AT(*l, i).v.n; k++) AT(fixed, AT(AT(*l, i).v, k)) = 1; }
/// Its lines, those that go all round first, for those move most.
static Why lined(Mem *m, const RStuffed *r, Soft *s, const Bvh *skin, double step) {
    const SideList e = cloth_sides_of(m, s->tris);
    Flags fixed = {0};
    Edges sharp = {0};
    ZEROED(m, fixed, s->at.n);
    for (size_t i = 0; i < e.ends.n; i++) {
        const uint32_t from = AT(e.from, i);
        if (AT(e.from, i + 1) - from != 2) continue;
        if (r->edges && ddot(dunit(area2(s->at, AT(s->tris, AT(e.faces, from)))), dunit(area2(s->at, AT(s->tris, AT(e.faces, from + 1))))) < 0.77) PUSH(m, sharp, AT(e.ends, i));
    }
    chained(m, sharp, s->at.n, (Line){.name = "seam", .is = SEAM}, &s->lines);
    fix(fixed, &s->lines, 0);
    const struct { const RSoftLines *of; LineIs is; const char *said; } all[3] = {{&r->open, RIM, "open"}, {&r->seams, SEAM, "seams"}, {&r->cinch, CORD, "cinch"}};
    for (int way = 0; way < 2; way++) for (int k = 0; k < 3; k++) for (size_t i = 0; i < SPOT(all, k).of->n; i++) {
        const RSoftLine *l = &AT(*SPOT(all, k).of, i);
        if ((l->pts.n > 0 && k) != (way == 1)) continue;
        const size_t had = s->lines.n;
        const Line like = {.name = rig_words(m, "%.*s", (int)l->name.n, l->name.p), .is = SPOT(all, k).is, .tight = l->tight, .wide = l->wide};
        if (!(way ? drawn(m, s, l, &e, fixed, skin, step, like, &s->lines) : ringed(m, s, l, step, &e, fixed, like, &s->lines)))
            return !way && l->pts.n ? cloth_why(m, "open %s: the form has no part that is cut across there", rig_quoted(m, like.name)) : way ? cloth_why(m, "%s %s: its places are all at one point of the form", SPOT(all, k).said, rig_quoted(m, like.name)) : cloth_why(m, "%s %s: the form is not at %s = %.3f", SPOT(all, k).said, rig_quoted(m, like.name), l->axis == 0 ? "x" : l->axis == 1 ? "y" : "z", l->at);
        fix(fixed, &s->lines, had);
    }
    return NULL;
}
/// Points that were moved onto lines lie unevenly, and a side of almost no length tears: they are spread again, those of a line along it.
static void spread(Mem *m, Soft *s, const Bvh *skin) {
    const SideList e = cloth_sides_of(m, s->tris);
    const size_t n = s->at.n;
    Ids lines = {0};
    D3s sum = {0};
    Reals many = {0};
    ZEROED(m, lines, n);
    for (size_t i = 0; i < s->lines.n; i++) for (size_t k = 0; k < AT(s->lines, i).v.n; k++) {
        const Line *l = &AT(s->lines, i);
        AT(lines, AT(l->v, k)) += !l->closed && (!k || k + 1 == l->v.n) ? 2 : 1;
    }
    for (int turn = 0; turn < 6; turn++) {
        sum = (D3s){0};
        many = (Reals){0};
        ZEROED(m, sum, n);
        ZEROED(m, many, n);
        #define NEXT(a, b) do { const uint32_t a_ = (a), b_ = (b); AT(sum, a_) = dadd(AT(sum, a_), AT(s->at, b_)); AT(many, a_) += 1.; } while (0)
        for (size_t i = 0; i < e.ends.n; i++) for (int k = 0; k < 2; k++) if (!AT(lines, AT(e.ends, i).v[k])) NEXT(AT(e.ends, i).v[k], AT(e.ends, i).v[!k]);
        for (size_t i = 0; i < s->lines.n; i++) {
            const Line *l = &AT(s->lines, i);
            for (size_t k = 0; k < l->v.n; k++) if (AT(lines, AT(l->v, k)) == 1) { NEXT(AT(l->v, k), AT(l->v, (k + 1) % l->v.n)); NEXT(AT(l->v, k), AT(l->v, (k + l->v.n - 1) % l->v.n)); }
        }
        #undef NEXT
        for (size_t i = 0; i < n; i++) {
            Near on;
            if (!(AT(many, i) > 0.)) continue;
            const D3 to = dadd(dmul(AT(s->at, i), 0.5), dmul(AT(sum, i), 0.5 / AT(many, i)));
            if (bvh_nearest(skin, narrow(to), 1e6f, &on)) AT(s->at, i) = wide(on.at);
        }
    }
}
static uint32_t top_of(Ids up, uint32_t i) { while (AT(up, i) != i) { AT(up, i) = AT(up, AT(up, i)); i = AT(up, i); } return i; }
/// What is past where it is open goes, and points that are of nothing then.
static Why opened(Mem *m, const RStuffed *r, Soft *s) {
    if (!r->open.n) return NULL;
    Tris keep = {0};
    Ids to = {0};
    D3s at = {0};
    // Where a line of it was drawn its points are on the plane, so a triangle is on one side.
    #define BEYOND(t, l) ({ const Tri v_ = AT(s->tris, t); past_(l, AT(s->at, v_.v[0])) + past_(l, AT(s->at, v_.v[1])) + past_(l, AT(s->at, v_.v[2])) > 0.; })
    // The larger part of it stays; between two across the same way, what lies between them.
    Flags past = {0};
    ZEROED(m, past, s->tris.n);
    for (size_t i = 0; i < r->open.n; i++) {
        const RSoftLine *l = &AT(r->open, i);
        size_t many = 0;
        if (l->pts.n) {
            // What hangs together past it, from its rim on.
            Flags on = {0};
            ZEROED(m, on, s->at.n);
            for (size_t k = 0; k < s->lines.n; k++) if (AT(s->lines, k).is == RIM && recipe_is(l->name, AT(s->lines, k).name)) for (size_t v = 0; v < AT(s->lines, k).v.n; v++) if (fabs(past_(l, AT(s->at, AT(AT(s->lines, k).v, v)))) < 1e-6) AT(on, AT(AT(s->lines, k).v, v)) = 1;
            for (bool more = true; more;) {
                more = false;
                for (size_t t = 0; t < s->tris.n; t++) {
                    const Tri v = AT(s->tris, t);
                    if (AT(past, t) || !BEYOND(t, l) || !(AT(on, v.v[0]) | AT(on, v.v[1]) | AT(on, v.v[2]))) continue;
                    AT(past, t) = 1;
                    for (int k = 0; k < 3; k++) AT(on, v.v[k]) = 1;
                    more = true;
                }
            }
            continue;
        }
        bool above = false, under = false;
        for (size_t k = 0; k < r->open.n; k++) if (!AT(r->open, k).pts.n && AT(r->open, k).axis % 3 == l->axis % 3) { above |= AT(r->open, k).at > l->at; under |= AT(r->open, k).at < l->at; }
        for (size_t t = 0; t < s->tris.n; t++) many += BEYOND(t, l);
        const bool upper = above != under ? above : many * 2 >= s->tris.n;
        for (size_t t = 0; t < s->tris.n; t++) if (BEYOND(t, l) != upper) AT(past, t) = 1;
    }
    #undef BEYOND
    // And of what is left the largest piece: a hand beside a hip is no part of a skirt.
    Ids up = {0}, many = {0};
    SIZED(m, up, s->at.n);
    ZEROED(m, many, s->at.n);
    for (size_t i = 0; i < s->at.n; i++) AT(up, i) = (uint32_t)i;
    for (size_t t = 0; t < s->tris.n; t++) if (!AT(past, t)) for (int k = 1; k < 3; k++) { const uint32_t a = top_of(up, AT(s->tris, t).v[0]), b = top_of(up, AT(s->tris, t).v[k]); AT(up, a) = b; }
    uint32_t main_ = 0;
    for (size_t t = 0; t < s->tris.n; t++) if (!AT(past, t)) { const uint32_t a = top_of(up, AT(s->tris, t).v[0]); AT(many, a)++; if (AT(many, a) > AT(many, main_)) main_ = a; }
    for (size_t t = 0; t < s->tris.n; t++) if (!AT(past, t) && top_of(up, AT(s->tris, t).v[0]) == main_) PUSH(m, keep, AT(s->tris, t));
    if (keep.n < 8) return "open= leaves nothing of the form";
    SIZED(m, to, s->at.n);
    FILL(to, NOT_ONE);
    for (size_t t = 0; t < keep.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t *v = &AT(keep, t).v[k], *q = &AT(to, *v);
        if (*q == NOT_ONE) { *q = (uint32_t)at.n; PUSH(m, at, AT(s->at, *v)); }
        *v = *q;
    }
    Lines left = {0};
    for (size_t i = 0; i < s->lines.n; i++) {
        // What of a line is still there, in as many parts.
        const Line l = AT(s->lines, i);
        Edges of = {0};
        for (size_t k = 0; k + (l.closed ? 0 : 1) < l.v.n; k++) { const uint32_t a = AT(to, AT(l.v, k)), b = AT(to, AT(l.v, (k + 1) % l.v.n)); if (a != NOT_ONE && b != NOT_ONE) PUSH(m, of, ((Edge){{a, b}})); }
        Line like = l;
        like.closed = false;
        chained(m, of, at.n, like, &left);
    }
    s->at = at; s->tris = keep; s->lines = left;
    return NULL;
}

// ------------------------------------------------------------------ its panels, laid flat

/// Triangles that hang together other than over an edge of `cut`; `of`: only those.
static IdRows apart_by(Mem *m, const Soft *s, const SideList *e, const Book *cut, Ids of) {
    Ids up = {0}, row = {0};
    Flags in = {0};
    IdRows out = {0};
    ZEROED(m, in, s->tris.n);
    SIZED(m, up, s->tris.n);
    SIZED(m, row, s->tris.n);
    for (size_t i = 0; i < s->tris.n; i++) { AT(up, i) = (uint32_t)i; AT(row, i) = NOT_ONE; }
    for (size_t i = 0; i < of.n; i++) AT(in, AT(of, i)) = 1;
    for (size_t i = 0; i < e->ends.n; i++) {
        const uint32_t from = AT(e->from, i);
        const Edge v = AT(e->ends, i);
        if (AT(e->from, i + 1) - from != 2 || book_has(cut, side_key(v.v[0], v.v[1])) != NOT_ONE) continue;
        const uint32_t a = AT(e->faces, from), b = AT(e->faces, from + 1);
        if (AT(in, a) && AT(in, b)) AT(up, top_of(up, a)) = top_of(up, b);
    }
    for (size_t i = 0; i < of.n; i++) {
        const uint32_t t = AT(of, i);
        uint32_t *r = &AT(row, top_of(up, t));
        if (*r == NOT_ONE) { const Ids none = {0}; *r = (uint32_t)out.n; PUSH(m, out, none); }
        PUSH(m, AT(out, *r), t);
    }
    return out;
}
/// One panel laid flat, or, where that would stretch it, in halves. A cut made for this alone is no seam.
static void laid_flat(Mem *m, Soft *s, const SideList *e, const Book *cut, Ids of, int deep, double *x, uint32_t *piece, unsigned threads) {
    D3 n = d3(0., 0., 0.), mid = n, lo, hi;
    double all = 0., flat = 0., down = 0., off = 0.;
    D3s pts = {0};
    for (size_t i = 0; i < of.n; i++) { const Tri v = AT(s->tris, AT(of, i)); const D3 a = area2(s->at, v); n = dadd(n, a); all += dlen(a) / 2.; for (int k = 0; k < 3; k++) PUSH(m, pts, AT(s->at, v.v[k])); }
    box_of(pts, &lo, &hi);
    mid = dmul(dadd(lo, hi), 0.5);
    const bool round_ = dlen(n) / 2. < all * 0.55;
    Flat3s got = {0};
    if (!round_ || deep >= 4) {
        // Seen from outside, its upper edge up; of a top, its back.
        n = dunit(n);
        const D3 up = dunit(dsub(fabs(n.c[2]) > 0.9 ? d3(0., 1., 0.) : d3(0., 0., 1.), dmul(n, fabs(n.c[2]) > 0.9 ? n.c[1] : n.c[2]))), right = dcross(up, n);
        Shell sh = {.tris = s->tris, .threads = threads};
        for (size_t i = 0; i < s->at.n; i++) { const D3 p = AT(s->at, i); PUSH(m, sh.at, d3(ddot(p, right), -ddot(p, n), ddot(p, up))); }
        got = garb_lay(m, &sh, of, NULL, d2(1., 0.));
        // A piece that hangs together by a point or two may fly apart as it is laid: it is as it is seen, then.
        const double far = dlen(dsub(hi, lo)) * 20.;
        bool flew = got.n != of.n;
        for (size_t i = 0; i < got.n; i++) for (int k = 0; k < 3; k++) for (int c = 0; c < 2; c++) flew |= !(fabs(AT(got, i).p[k].c[c] - AT(got, 0).p[0].c[c]) < far);
        if (flew) {
            got = (Flat3s){0};
            for (size_t i = 0; i < of.n; i++) { Flat3 f; for (int k = 0; k < 3; k++) { const D3 p = AT(sh.at, AT(s->tris, AT(of, i)).v[k]); f.p[k] = d2(p.c[0], p.c[2]); } PUSH(m, got, f); }
        }
        for (size_t i = 0; i < got.n; i++) {
            const D2 *p = AT(got, i).p;
            const double a = ((p[1].c[0] - p[0].c[0]) * (p[2].c[1] - p[0].c[1]) - (p[1].c[1] - p[0].c[1]) * (p[2].c[0] - p[0].c[0])) / 2., was = dlen(area2(s->at, AT(s->tris, AT(of, i)))) / 2.;
            flat += a; down += a < 0. ? -a : 0.; off += fabs(a - was);
        }
        (void)flat;
    }
    if (deep < 4 && (round_ || down > all * 0.01 || off > all * 0.2)) {
        const D3 wide_ = dsub(hi, lo);
        // Before from behind; what is long, across.
        int ax = wide_.c[1] <= wide_.c[0] ? 1 : 0;
        if (!round_) ax = wide_.c[2] >= wide_.c[0] && wide_.c[2] >= wide_.c[1] ? 2 : wide_.c[0] >= wide_.c[1] ? 0 : 1;
        Ids half[2] = {{0}, {0}};
        for (size_t i = 0; i < of.n; i++) { const Tri v = AT(s->tris, AT(of, i)); double c = 0.; for (int k = 0; k < 3; k++) c += AT(s->at, v.v[k]).c[ax]; PUSH(m, SPOT(half, c / 3. > mid.c[ax]), AT(of, i)); }
        if (half[0].n && half[1].n) {
            for (int k = 0; k < 2; k++) { const IdRows parts = apart_by(m, s, e, cut, SPOT(half, k)); for (size_t i = 0; i < parts.n; i++) laid_flat(m, s, e, cut, AT(parts, i), deep + 1, x, piece, threads); }
            return;
        }
        // All of it on one side: it is laid as it is.
        if (!got.n) { laid_flat(m, s, e, cut, of, 4, x, piece, threads); return; }
    }
    double l = MOST, r = -MOST, foot = MOST;
    for (size_t i = 0; i < got.n; i++) for (int k = 0; k < 3; k++) { const D2 p = AT(got, i).p[k]; l = least(l, p.c[0]); r = most(r, p.c[0]); foot = least(foot, p.c[1]); }
    for (size_t i = 0; i < got.n; i++) {
        Flat3 f = AT(got, i);
        for (int k = 0; k < 3; k++) f.p[k] = d2(f.p[k].c[0] - l + *x, f.p[k].c[1] - foot);
        AT(s->flat, AT(of, i)) = f;
        AT(s->piece, AT(of, i)) = *piece;
    }
    *x += r - l + 0.03;
    ++*piece;
}
static void panels_of(Mem *m, Soft *s, unsigned threads) {
    const SideList e = cloth_sides_of(m, s->tris);
    Book cut = book_of(m, s->at.n);
    Ids all = {0};
    double x = 0.;
    uint32_t piece = 0;
    for (size_t i = 0; i < s->lines.n; i++) if (AT(s->lines, i).is != CORD) { const Line l = AT(s->lines, i); for (size_t k = 0; k + (l.closed ? 0 : 1) < l.v.n; k++) *book_at(&cut, side_key(AT(l.v, k), AT(l.v, (k + 1) % l.v.n))) = 1; }
    for (size_t t = 0; t < s->tris.n; t++) PUSH(m, all, (uint32_t)t);
    ZEROED(m, s->flat, s->tris.n);
    ZEROED(m, s->piece, s->tris.n);
    const IdRows parts = apart_by(m, s, &e, &cut, all);
    for (size_t i = 0; i < parts.n; i++) laid_flat(m, s, &e, &cut, AT(parts, i), 0, &x, &piece, threads);
}

// ------------------------------------------------------------------ what is packed in it

/// A line pressed into it, so deep, and flat so wide.
typedef struct { D3 a, b; double deep, flat, wide; } Dent;
LIST(Dent, Dents);
/// What is packed: soft by `by` all over, more and less in lumps of `size`, and standing out by `out` between its dents.
typedef struct { double by, lumps, size, out; uint32_t seed; Dents dents; } Pack;
/// How far in it is at a place; less than none where it stands out.
static double gives(const Pack *g, D3 p) {
    double deep = 0., near = 0.;
    for (size_t i = 0; i < g->dents.n; i++) {
        const Dent *e = &AT(g->dents, i);
        D3 on;
        const double far = most(off_line(p, e->a, e->b, &on) - e->flat, 0.), off = far / most(e->wide, 1e-6), out = far / most(g->size * 0.5, 1e-6);
        if (off < 3.) deep = most(deep, e->deep * exp(-off * off));
        if (out < 3.) near = most(near, exp(-out * out));
    }
    return g->by * (1. + g->lumps * (grain(p, g->size, g->seed) + 0.6 * grain(p, g->size * 0.4, g->seed + 1))) + deep - g->out * (1. - near);
}
/// How far to each side of its middle a strap holds the cloth down: past its edge, for the cloth stands up beside it.
static double under_(const Line *l, double step) { return l->wide > 0. ? l->wide * 0.6 + step * 0.5 : 0.; }
/// The dents its cords, seams and what is drawn in make.
static void dented(Mem *m, const Soft *s, const RStuffed *r, double size, double step, Dents *out) {
    for (size_t i = 0; i < s->lines.n; i++) {
        const Line *l = &AT(s->lines, i);
        if (l->is == RIM) continue;
        double round_ = 0.;
        const size_t n = l->v.n, many = l->closed ? n : n - 1;
        for (size_t k = 0; k < many; k++) round_ += dlen(dsub(AT(s->at, AT(l->v, (k + 1) % n)), AT(s->at, AT(l->v, k))));
        const double deep = l->is == SEAM ? r->give * 0.8 : l->tight * round_ / TAU * 1.6 + r->give;
        for (size_t k = 0; k < many; k++) PUSH(m, *out, ((Dent){AT(s->at, AT(l->v, k)), AT(s->at, AT(l->v, (k + 1) % n)), deep, under_(l, step), l->is == SEAM ? size * 0.03 : size * 0.06}));
    }
    for (size_t i = 0; i < r->pull.n; i++) {
        const RSoftPull *q = &AT(r->pull, i);
        const double deep = q->to.is ? dlen(dsub(q->to.v, q->at)) : q->deep;
        PUSH(m, *out, ((Dent){q->at, q->at, deep * 1.5 + r->give, q->r, most(deep * 1.5, size * 0.05)}));
    }
}
static void moved(D3s at, Tris tris, const Pack *g, Mem *m) { const D3s ways = ways_of(m, at, tris); for (size_t i = 0; i < at.n; i++) AT(at, i) = dadd(AT(at, i), dmul(AT(ways, i), -gives(g, AT(at, i)))); }

// ------------------------------------------------------------------ how much cloth there is

/// Each side as long as the form there and what there is to spare: more here than there, more along a seam or a cord beside it, and none in those.
static void cut_long(Mem *m, const RClothFall *f, Soft *s, double reach, double step) {
    const RStuffed *r = f->cut.stuffed;
    const SideList e = cloth_sides_of(m, s->tris);
    Reals rest = {0};
    Book is = book_of(m, s->at.n);
    for (size_t i = 0; i < s->lines.n; i++) { const Line l = AT(s->lines, i); for (size_t k = 0; k + (l.closed ? 0 : 1) < l.v.n; k++) *book_at(&is, side_key(AT(l.v, k), AT(l.v, (k + 1) % l.v.n))) = (uint32_t)i; }
    const uint32_t seed = (uint32_t)f->seed * 7u;
    for (size_t i = 0; i < e.ends.n; i++) {
        const Edge v = AT(e.ends, i);
        const D3 a = AT(s->at, v.v[0]), b = AT(s->at, v.v[1]), d = dsub(b, a), p = dmul(dadd(a, b), 0.5);
        const double l = most(dlen(d), 1e-9);
        const uint32_t own = book_has(&is, side_key(v.v[0], v.v[1]));
        if (own != NOT_ONE) { const Line *x = &AT(s->lines, own); const double k = x->is == CORD ? 1. - x->tight : 1. + f->slack * 0.25 - x->tight; PUSH(m, rest, l * k); continue; }
        // What is drawn in takes cloth from round it.
        double drawn_ = 0.;
        for (size_t j = 0; j < r->pull.n; j++) {
            const RSoftPull *q = &AT(r->pull, j);
            const double deep = q->to.is ? dlen(dsub(q->to.v, q->at)) : fabs(q->deep), wide_ = most(deep * 2.5, 1e-6);
            drawn_ = most(drawn_, 0.35 * exp(-squared(dlen(dsub(p, q->at)) / wide_)));
        }
        const double spare = drawn_ + f->slack * most(1. + 1.1 * grain(p, reach * 3., seed + 3), 0.1);
        double along = 1. + spare, across = 1. + spare, much = 0.;
        D3 way = dmul(d, 1. / l);
        for (size_t j = 0; j < s->lines.n; j++) {
            const Line *x = &AT(s->lines, j);
            double far = MOST;
            D3 on, t = way;
            for (size_t k = 0; k + (x->closed ? 0 : 1) < x->v.n; k++) {
                const D3 c = AT(s->at, AT(x->v, k)), g = AT(s->at, AT(x->v, (k + 1) % x->v.n));
                const double o = off_line(p, c, g, &on);
                if (o < far) { far = o; t = dunit(dsub(g, c)); }
            }
            const double flat = under_(x, step);
            const bool under = x->is == CORD && far < flat;
            const double by = exp(-squared(most(far - flat, 0.) / reach)) * (x->is == RIM ? 0.3 : 1.);
            if (!under && by * (1. + x->tight * 4.) <= much) continue;
            much = by * (1. + x->tight * 4.);
            way = t;
            along = under ? 1. - x->tight : 1. + spare + (r->gather * most(1. + grain(p, reach, seed + 5), 0.2) + x->tight * 0.3) * by;
            if (under) { much = MOST; across = 1. + spare * 0.3; }
        }
        const double u = ddot(d, way), w = most(l * l - u * u, 0.);
        PUSH(m, rest, sqrt(u * u * along * along + w * across * across));
    }
    Book at = book_of(m, e.ends.n);
    for (size_t i = 0; i < e.ends.n; i++) *book_at(&at, side_key(AT(e.ends, i).v[0], AT(e.ends, i).v[1])) = (uint32_t)i;
    s->sides = (Side3s){0};
    for (size_t t = 0; t < s->tris.n; t++) {
        const Tri v = AT(s->tris, t);
        Side3 o;
        for (int k = 0; k < 3; k++) o.l[k] = AT(rest, book_has(&at, side_key(v.v[k], v.v[(k + 1) % 3])));
        // Three sides that are a triangle still.
        for (int k = 0; k < 3; k++) o.l[k] = least(o.l[k], (o.l[(k + 1) % 3] + o.l[(k + 2) % 3]) * 0.97);
        PUSH(m, s->sides, o);
    }
}
/// Each triangle in four.
static Soft halved(Mem *m, const Soft *s) {
    Soft o = {.at = COPY_OF(m, s->at)};
    Book mid = book_of(m, s->tris.n * 2);
    #define MID(a, b) ({ uint32_t a_ = (a), b_ = (b), *q_ = book_at(&mid, side_key(a_, b_)); if (*q_ == NOT_ONE) { *q_ = (uint32_t)o.at.n; PUSH(m, o.at, dmul(dadd(AT(s->at, a_), AT(s->at, b_)), 0.5)); } *q_; })
    for (size_t t = 0; t < s->tris.n; t++) {
        const Tri v = AT(s->tris, t);
        const Side3 l = AT(s->sides, t);
        const Flat3 f = AT(s->flat, t);
        uint32_t q[3];
        D2 g[3];
        for (int k = 0; k < 3; k++) { q[k] = MID(v.v[k], v.v[(k + 1) % 3]); g[k] = d2((f.p[k].c[0] + f.p[(k + 1) % 3].c[0]) / 2., (f.p[k].c[1] + f.p[(k + 1) % 3].c[1]) / 2.); }
        for (int k = 0; k < 3; k++) {
            const int j = (k + 2) % 3;
            PUSH(m, o.tris, ((Tri){{v.v[k], q[k], q[j]}}));
            PUSH(m, o.sides, ((Side3){{l.l[k] / 2., l.l[(k + 1) % 3] / 2., l.l[j] / 2.}}));
            PUSH(m, o.flat, ((Flat3){{f.p[k], g[k], g[j]}}));
            PUSH(m, o.piece, AT(s->piece, t));
        }
        PUSH(m, o.tris, ((Tri){{q[0], q[1], q[2]}}));
        PUSH(m, o.sides, ((Side3){{l.l[2] / 2., l.l[0] / 2., l.l[1] / 2.}}));
        PUSH(m, o.flat, ((Flat3){{g[0], g[1], g[2]}}));
        PUSH(m, o.piece, AT(s->piece, t));
    }
    for (size_t i = 0; i < s->lines.n; i++) {
        Line l = AT(s->lines, i);
        const Ids was = l.v;
        l.v = (Ids){0};
        for (size_t k = 0; k < was.n; k++) { PUSH(m, l.v, AT(was, k)); if (l.closed || k + 1 < was.n) PUSH(m, l.v, MID(AT(was, k), AT(was, (k + 1) % was.n))); }
        PUSH(m, o.lines, l);
    }
    #undef MID
    return o;
}

// ------------------------------------------------------------------ let fall

/// The form in triangles all as large.
static Why evened(Mem *m, const Mesh *form, double step, unsigned threads, Soft *s) {
    Mesh even;
    const Why why = order_remesh(m, form, (float)step, 38.f, threads, &even);
    if (why) return why;
    const Mesh was = mesh_triangulate(m, &even);
    for (size_t i = 0; i < was.at.n; i++) PUSH(m, s->at, wide(AT(was.at, i)));
    for (size_t t = 0; t + 2 < was.corners.n; t += 3) PUSH(m, s->tris, ((Tri){{AT(was.corners, t), AT(was.corners, t + 1), AT(was.corners, t + 2)}}));
    return NULL;
}
/// Places drawn elsewhere: each point near one is sewn to a point that is held there.
static void pulled(Mem *m, const RStuffed *r, D3s form, D3s normal, double step, ClothPattern *p, Edges *seams) {
    const size_t n = form.n;
    for (size_t i = 0; i < r->pull.n; i++) {
        const RSoftPull *q = &AT(r->pull, i);
        const uint32_t near = nearest_to(form, q->at);
        const D3 c = AT(form, near), by = q->to.is ? dsub(q->to.v, c) : dmul(AT(normal, near), -q->deep);
        for (size_t v = 0; v < n; v++) if (v == near || dlen(dsub(AT(form, v), c)) < most(q->r, step * 0.3)) {
            PUSH(m, *seams, ((Edge){{(uint32_t)v, (uint32_t)p->at.n}}));
            PUSH(m, p->held, (uint32_t)p->at.n);
            PUSH(m, p->at, dadd(AT(form, v), by));
        }
    }
}
LIST(ClothWall *, Walls);
/// The straps that go all round it, as what the cloth lies under: a band on its line as it is so far, its flat side square to the plane it goes in.
static void strapped(Mem *m, const Soft *s, D3s at, double step, unsigned threads, Walls *out) {
    const D3s ways = ways_of(m, at, s->tris);
    for (size_t i = 0; i < s->lines.n; i++) {
        const Line *l = &AT(s->lines, i);
        const size_t n = l->v.n;
        if (l->is != CORD || !(l->wide > 0.) || !l->closed || n < 6) continue;
        D3 round_ = d3(0., 0., 0.);
        for (size_t k = 1; k + 1 < n; k++) round_ = dadd(round_, dcross(dsub(AT(at, AT(l->v, k)), AT(at, AT(l->v, 0))), dsub(AT(at, AT(l->v, k + 1)), AT(at, AT(l->v, 0)))));
        round_ = dunit(round_);
        D3s band = {0};
        V3s corners = {0};
        Tris tris = {0};
        for (size_t k = 0; k < n; k++) {
            D3 way = d3(0., 0., 0.), c = way;
            for (int j = -6; j <= 6; j++) {
                const uint32_t v = AT(l->v, (k + n * 6 + (size_t)(j + 6) - 6) % n);
                way = dadd(way, AT(ways, v));
                if (j >= -2 && j <= 2) c = dadd(c, dmul(AT(at, v), 0.2));
            }
            way = dunit(dsub(way, dmul(round_, ddot(way, round_))));
            const double half = l->wide * 0.5 + step * 0.25, thick = most(l->wide, step * 4.);
            for (int j = 0; j < 4; j++) PUSH(m, band, dadd(dadd(c, dmul(round_, j == 0 || j == 3 ? -half : half)), dmul(way, j < 2 ? 0. : thick)));
        }
        for (uint32_t k = 0; k < n; k++) for (uint32_t j = 0; j < 4; j++) {
            const uint32_t a = k * 4 + j, b = k * 4 + (j + 1) % 4, up = (uint32_t)((k + 1) % n) * 4, c = up + (j + 1) % 4, d = up + j;
            PUSH(m, tris, ((Tri){{a, b, c}}));
            PUSH(m, tris, ((Tri){{a, c, d}}));
        }
        if (cloth_volume(band, tris) < 0.) for (size_t t = 0; t < tris.n; t++) { Tri *v = &AT(tris, t); *v = (Tri){{v->v[0], v->v[2], v->v[1]}}; }
        for (size_t k = 0; k < band.n; k++) PUSH(m, corners, narrow(AT(band, k)));
        const Mesh of = mesh_of_tris(m, corners, tris);
        PUSH(m, *out, cloth_wall(m, &of, threads));
    }
}

/// Its cords drawn in to the body they go round.
static void belted(Mem *m, Soft *s, const Mesh *body, double off, unsigned threads) {
    const Mesh of = mesh_triangulate(m, body);
    const Bvh at = bvh_new(m, mesh_tri3s(m, of.at, of.corners), threads);
    for (size_t i = 0; i < s->lines.n; i++) if (AT(s->lines, i).is == CORD) for (size_t k = 0; k < AT(s->lines, i).v.n; k++) {
        D3 *p = &AT(s->at, AT(AT(s->lines, i).v, k));
        Near n;
        if (bvh_nearest(&at, narrow(*p), 1e6f, &n) && dlen(dsub(*p, wide(n.at))) > off) *p = dadd(wide(n.at), dmul(dunit(dsub(*p, wide(n.at))), off));
    }
}
Why cloth_stuffed(Mem *mem, const ClothFalls *o, ClothFallen *out) {
    const RClothFall *f = o->f;
    const RStuffed *r = f->cut.stuffed;
    const unsigned threads = o->ask.threads;
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    Why why = NULL;
    Soft s = {0};
    D3 lo, hi;
    const double coarse = f->step * 2.;
    if (!o->form) { why = "panels are not sewn yet"; goto done; }
    if (!cloth_shut(m, o->form, threads)) { why = "the form is not closed: a solid with an inside is stuffed; open= cuts it open"; goto done; }
    if ((why = evened(m, o->form, coarse, threads, &s))) goto done;
    if (s.tris.n < 60 || s.tris.n > 40000) { why = cloth_why(m, "%zu triangles of cloth at first is %s: step= a %s one than %s m", s.tris.n, s.tris.n < 60 ? "too few to fold" : "more than is worked with", s.tris.n < 60 ? "smaller" : "larger", solid_real(m, f->step)); goto done; }
    box_of(s.at, &lo, &hi);
    const D3 wide_ = dsub(hi, lo);
    const double size = (wide_.c[0] + wide_.c[1] + wide_.c[2]) / 3., reach = within(size * 0.12, coarse * 1.5, 0.08), volume = cloth_volume(s.at, s.tris);
    const Bvh skin = tree_of(m, s.at, s.tris, threads);
    if ((why = lined(m, r, &s, &skin, coarse))) goto done;
    if ((why = opened(m, r, &s))) goto done;
    spread(m, &s, &skin);
    if (r->worn && o->n_inside) belted(m, &s, &o->inside[0], f->gap + 0.002, threads);
    panels_of(m, &s, threads);
    // ---- what it lies on: what is packed in it, what is hard in it, and what is under it
    Walls list = {0};
    if (r->fill == SOFT_PACKED || r->fill == SOFT_WOOL) {
        Pack pack = {.by = r->give, .lumps = r->lumps, .size = size * 0.33, .out = r->plump, .seed = (uint32_t)f->seed + 11};
        Soft core = {0};
        V3s at = {0};
        dented(m, &s, r, size, coarse, &pack.dents);
        if ((why = evened(m, o->form, most(f->step, size * 0.012), threads, &core))) goto done;
        moved(core.at, core.tris, &pack, m);
        for (size_t i = 0; i < core.at.n; i++) PUSH(m, at, narrow(AT(core.at, i)));
        const Mesh in = mesh_of_tris(m, at, core.tris);
        PUSH(m, list, cloth_wall(m, &in, threads));
        // It is cut for what presses out.
        pack.by = 0.;
        for (size_t i = 0; i < pack.dents.n; i++) AT(pack.dents, i).deep = 0.;
        moved(s.at, s.tris, &pack, m);
    }
    cut_long(m, f, &s, reach, coarse);
    const size_t soft = list.n;
    for (size_t i = 0; i < o->n_inside; i++) PUSH(m, list, cloth_wall(m, &o->inside[i], threads));
    for (size_t i = 0; i < o->n; i++) PUSH(m, list, cloth_wall(m, &o->on[i], threads));
    const ClothWalls walls = {COPY_OF(m, list).p, list.n};
    ClothPattern p = {0};
    ClothSewn b = {0};
    ClothRule rule = {0};
    ClothFell fell = {0};
    ClothRings none = {0};
    D3s form = COPY_OF(m, s.at);
    size_t n = 0;
    for (int level = 0; level < 2; level++) {
        if (level) {
            Soft first = s, fine;
            first.at = form;
            form = halved(m, &first).at;
            fine = halved(m, &s);
            s = fine;
        }
        const double step = level ? f->step : coarse;
        Edges seams = {0};
        n = s.at.n;
        p = (ClothPattern){.at = COPY_OF(m, s.at), .tris = s.tris, .flat = s.flat, .sided = true, .sides = s.sides};
        for (size_t i = 0; i < s.lines.n; i++) add_line(m, &p, AT(s.lines, i).name, AT(s.lines, i).v, AT(s.lines, i).closed);
        for (size_t i = 0; i < f->pin.n; i++) if ((why = cloth_pinned(m, f, &AT(f->pin, i), &p))) goto done;
        // A belt holds what is worn where it is.
        if (r->worn) for (size_t i = 0; i < s.lines.n; i++) if (AT(s.lines, i).is == CORD) for (size_t k = 0; k < AT(s.lines, i).v.n; k++) PUSH(m, p.held, AT(AT(s.lines, i).v, k));
        id_set(&p.held);
        if (!level) cloth_uneven(m, &p, step * 0.06);
        pulled(m, r, form, ways_of(m, form, s.tris), step, &p, &seams);
        RClothFall g = *f;
        g.step = step;
        b = cloth_body(m, &p, &f->fabric, step, 1.);
        b.seams = seams;
        // Across a seam it is folded, not bent.
        Book sewn = book_of(m, n);
        for (size_t i = 0; i < s.lines.n; i++) if (AT(s.lines, i).is == SEAM) { const Line l = AT(s.lines, i); for (size_t k = 0; k + (l.closed ? 0 : 1) < l.v.n; k++) *book_at(&sewn, side_key(AT(l.v, k), AT(l.v, (k + 1) % l.v.n))) = 1; }
        for (size_t i = 0; i < b.bends.n; i++) if (book_has(&sewn, side_key(AT(b.bends, i).v[0], AT(b.bends, i).v[1])) != NOT_ONE) AT(b.bends, i).k = 0.;
        if (level) strapped(m, &s, p.at, step, threads, &list);
        rule = cloth_rules_of(&g, (ClothWalls){list.p, list.n}, threads);
        // What flows comes to rest by itself: it rubs.
        if (r->fill == SOFT_GRAIN) rule.air += 2.5;
        // ---- what fills it
        const double fills = volume * r->full;
        if (r->fill == SOFT_AIR || r->fill == SOFT_GRAIN) {
            const double each = r->weight * fills / (double)n;
            SIZED(m, b.pull, p.at.n);
            for (size_t i = 0; i < p.at.n; i++) {
                const double was = AT(b.mass, i), now = i < n ? was + each : was;
                // A filling that flows pushes the cloth by itself; its weight is in that.
                AT(b.pull, i) = d3(0., 0., r->fill == SOFT_GRAIN ? -was / now : -1.);
                AT(b.mass, i) = now;
            }
        }
        // What would sink, or slip off what is in it, stands where its form stood.
        if ((r->fill == SOFT_GRAIN || (soft && r->open.n)) && !rule.on.floored && !o->n && !f->pin.n && !r->pull.n) { rule.on.floored = true; rule.on.floor = lo.c[2] - rule.on.gap; }
        if (r->fill == SOFT_AIR) { b.blown = true; b.air = fills; }
        if (r->fill == SOFT_GRAIN) {
            b.sink = r->weight * 9.81 * f->gravity;
            b.filled = fills;
        }
        b.press = r->fill == SOFT_PACKED ? PACKED : r->fill == SOFT_WOOL ? PACKED * 2. : 0.;
        if (level) { rule.from = most(rule.time - 1., rule.time * 0.5); rule.time = rule.from + 1.; }
        (void)cloth_freed(&b, &rule.on);
        if ((why = cloth_falls(m, o, &b, &rule, 0, &none, &fell))) goto done;
        if (!level) { s.at.n = 0; for (size_t i = 0; i < n; i++) PUSH(m, s.at, AT(b.at, i)); }
    }
    // The points that only held others are done with.
    b.at.n = p.at.n = b.held.n = b.mass.n = n;
    p.held = (Ids){0};
    for (size_t i = 0; i < b.seams.n; i++) { AT(b.held, AT(b.seams, i).v[0]) = 1; PUSH(m, p.held, AT(b.seams, i).v[0]); }
    for (size_t i = 0; i < n; i++) if (AT(b.held, i)) PUSH(m, p.held, (uint32_t)i);
    id_set(&p.held);
    b.seams.n = 0;
    // What is packed is not seen: only what is hard is kept out of.
    const ClothWalls hard = {walls.p + soft, walls.n - soft};
    rule.on.walls = hard;
    cloth_touched(m, mem, o, hard, &p, &b, &rule, &fell, out);
    // Its names were made here.
    for (size_t i = 0; i < out->pattern.lines.n; i++) AT(out->pattern.lines, i).name = rig_words(mem, "%s", AT(out->pattern.lines, i).name);
    // It is one skin round what fills it, or a cloth with a rim.
    out->pattern.aired = r->open.n == 0;
done:
    if (why) why = cloth_why(mem, "%s", why);
    mem_close(&own);
    return why;
}
