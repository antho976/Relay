// What is sewn on a cloth along one of its edges: flat shapes in a row, a ribbon, studs and beads. Each flat one is cut out of the cloth itself,
// by where the cloth's own flat pattern has it, and lifted off that by its thickness: it goes over every fold the way the cloth does and never
// through one. src/cloth/row.rs in C.
#include "cloth/make.h"

enum { MOST_OF = 4000 };                                    // of them on one cloth
static const double CELL = 0.02;
static D2 less(D2 a, D2 b) { return d2(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
static D2 gone_by(D2 a, D2 b, double k) { return d2(a.c[0] + b.c[0] * k, a.c[1] + b.c[1] * k); }
static double long_of(D2 a) { return hypot(a.c[0], a.c[1]); }
static D2 one_of(D2 a) { double l = most(long_of(a), 1e-12); return d2(a.c[0] / l, a.c[1] / l); }
static double turn_of(D2 a, D2 b, D2 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
static double degrees(double a) { return a * (3.14159265358979323846264338327950288 / 180.); }
static int by_real(const void *a, const void *b) { return order64(*(const double *)a, *(const double *)b); }
static const char *as_text(Mem *m, Text t) { return cloth_why(m, "%.*s", (int)t.n, t.n ? t.p : ""); }

/// An edge of the cloth on the flat pattern: each run of it is on one piece, its points and which way the cloth is.
typedef struct { D2s at, into; Reals far; bool closed; } Run;
LIST(Run, Runs);
static double run_long(const Run *r) { return AT(r->far, r->far.n - 1); }
static Why runs_of(Mem *m, const ClothPattern *p, Text name, Runs *out) {
    Book of = book_of(m, p->tris.n * 3);
    for (size_t t = 0; t < p->tris.n; t++) for (size_t k = 0; k < 3; k++) { const uint32_t *v = AT(p->tris, t).v; *book_at(&of, way_key(v[k], v[(k + 1) % 3])) = (uint32_t)(t * 3 + k); }
    for (size_t e = 0; e < p->lines.n; e++) {
        const ClothLine l = AT(p->lines, e);
        if (!recipe_is(name, l.name) || l.v.n < 2) continue;
        const size_t n = l.v.n, sides = l.closed ? n : n - 1;
        Run run = {0};
        for (size_t i = 0; i < sides; i++) {
            // Each side of it, in the pattern: its two ends and into the cloth.
            const uint32_t a = AT(l.v, i), b = AT(l.v, (i + 1) % n);
            uint32_t is = book_has(&of, way_key(a, b));
            const bool back = is == NOT_ONE;
            if (back) is = book_has(&of, way_key(b, a));
            if (is == NOT_ONE) { if (run.at.n) PUSH(m, *out, run); run = (Run){0}; continue; }
            const Flat3 f = AT(p->flat, is / 3);
            const uint32_t k = is % 3;
            const D2 x = f.p[back ? (k + 1) % 3 : k], y = f.p[back ? k : (k + 1) % 3], z = f.p[(k + 2) % 3], d = one_of(less(y, x));
            D2 in = d2(-d.c[1], d.c[0]);
            if (in.c[0] * (z.c[0] - x.c[0]) + in.c[1] * (z.c[1] - x.c[1]) < 0.) in = d2(-in.c[0], -in.c[1]);
            if (run.at.n && long_of(less(AT(run.at, run.at.n - 1), x)) > 1e-4) { PUSH(m, *out, run); run = (Run){0}; }
            if (long_of(less(y, x)) < 1e-9) continue;
            if (!run.at.n) { PUSH(m, run.at, x); PUSH(m, run.into, in); PUSH(m, run.far, 0.); }
            // At a corner, half way between the two.
            const size_t at = run.into.n - 1;
            if (at > 0 || run.at.n > 1) { D2 j = one_of(gone_by(AT(run.into, at), in, 1.)); double c = most(j.c[0] * in.c[0] + j.c[1] * in.c[1], 0.35); AT(run.into, at) = d2(j.c[0] / c, j.c[1] / c); }
            const double far = AT(run.far, at) + long_of(less(y, x));
            PUSH(m, run.at, y);
            PUSH(m, run.into, in);
            PUSH(m, run.far, far);
        }
        if (run.at.n) PUSH(m, *out, run);
    }
    if (!out->n) return cloth_why(m, "this cloth has no edge named %s; it has %s", rig_quoted(m, as_text(m, name)), cloth_line_names(m, p));
    for (size_t i = 0; i < out->n; i++) { Run *r = &AT(*out, i); r->closed = long_of(less(AT(r->at, 0), AT(r->at, r->at.n - 1))) < 1e-4; }
    return NULL;
}
/// A place so far along it, and the way into the cloth there.
static D2 run_on(const Run *r, double d, D2 *into) {
    size_t lo = 0, hi = r->far.n;
    while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (AT(r->far, mid) <= d) lo = mid + 1; else hi = mid; }
    const size_t k = lo < 1 ? 1 : lo > r->far.n - 1 ? r->far.n - 1 : lo;
    const double t = within((d - AT(r->far, k - 1)) / (AT(r->far, k) - AT(r->far, k - 1)), 0., 1.);
    *into = one_of(gone_by(AT(r->into, k - 1), less(AT(r->into, k), AT(r->into, k - 1)), t));
    return gone_by(AT(r->at, k - 1), less(AT(r->at, k), AT(r->at, k - 1)), t);
}

// ------------------------------------------------------------------ the flat cloth's triangles found by place

LIST(Ids, Cells);
typedef struct { Mem *m; const RowOn *on; V3s n; V2s uv; Tris tris; Book by; Cells cells; } Ground;
typedef struct { D2 p[3]; } Corners;
typedef struct { double w[3]; } Weighs;
static int32_t whole32(double x) { return x != x ? 0 : x <= -2147483648. ? INT32_MIN : x >= 2147483647. ? INT32_MAX : (int32_t)x; }
static uint64_t cell_key(int32_t i, int32_t j) { return way_key((uint32_t)i, (uint32_t)j); }
/// The cells a triangle may be in, from the first to the last.
static void cells_of(const Corners *c, int32_t lo[2], int32_t hi[2]) {
    for (int k = 0; k < 2; k++) {
        lo[k] = whole32(floor(least(least(c->p[0].c[k], c->p[1].c[k]), c->p[2].c[k]) / CELL));
        hi[k] = whole32(floor(most(most(c->p[0].c[k], c->p[1].c[k]), c->p[2].c[k]) / CELL));
    }
}
static Corners corners_of(const Ground *g, uint32_t t) { Corners c; for (size_t k = 0; k < 3; k++) { V2 u = AT(g->uv, (size_t)t * 3 + k); c.p[k] = d2((double)u.c[0], (double)u.c[1]); } return c; }
static Why ground_of(Mem *m, const RowOn *on, Ground *g) {
    *g = (Ground){.m = m, .on = on, .n = rig_smooth_normals(m, on->sheet), .uv = uv_of(on->sheet), .by = book_of(m, 256)};
    for (size_t f = 0; f + 2 < on->sheet->corners.n; f += 3) PUSH(m, g->tris, ((Tri){{AT(on->sheet->corners, f), AT(on->sheet->corners, f + 1), AT(on->sheet->corners, f + 2)}}));
    if (g->uv.n < g->tris.n * 3) return "this cloth has no flat pattern";
    for (uint32_t t = 0; t < g->tris.n; t++) {
        const Corners c = corners_of(g, t);
        int32_t lo[2], hi[2];
        cells_of(&c, lo, hi);
        for (int64_t i = lo[0]; i <= hi[0]; i++) for (int64_t j = lo[1]; j <= hi[1]; j++) {
            uint32_t *at = book_at(&g->by, cell_key((int32_t)i, (int32_t)j));
            if (*at == NOT_ONE) { *at = (uint32_t)g->cells.n; PUSH(m, g->cells, (Ids){0}); }
            Ids *l = &AT(g->cells, *at);
            PUSH(m, *l, t);
        }
    }
    return NULL;
}
static Weighs shares_of(const Ground *g, uint32_t t, D2 q) {
    const Corners c = corners_of(g, t);
    const double whole_ = turn_of(c.p[0], c.p[1], c.p[2]);
    return (Weighs){{turn_of(q, c.p[1], c.p[2]) / whole_, turn_of(c.p[0], q, c.p[2]) / whole_, turn_of(c.p[0], c.p[1], q) / whole_}};
}
static bool find_at(const Ground *g, D2 q, uint32_t *t) {
    const uint32_t c = book_has(&g->by, cell_key(whole32(floor(q.c[0] / CELL)), whole32(floor(q.c[1] / CELL))));
    if (c == NOT_ONE) return false;
    const Ids l = AT(g->cells, c);
    for (size_t i = 0; i < l.n; i++) { const Weighs s = shares_of(g, AT(l, i), q); if (s.w[0] > -1e-4 && s.w[1] > -1e-4 && s.w[2] > -1e-4) { *t = AT(l, i); return true; } }
    return false;
}
/// Where a flat place is, the way out there, and how far the cloth's own side is.
static V3 place_at(const Ground *g, uint32_t t, D2 q, V3 *out, float *half) {
    const Weighs s = shares_of(g, t, q);
    const Tri v = AT(g->tris, t);
    V3 at = v3(0.f, 0.f, 0.f), n = at;
    float h = -0.f;
    for (int k = 0; k < 3; k++) { const float by = (float)within(s.w[k], 0., 1.); at = add(at, mul(AT(g->on->sheet->at, v.v[k]), by)); n = add(n, mul(AT(g->n, v.v[k]), by)); h += AT(g->on->half, v.v[k]) * by; }
    *out = unit(n);
    *half = h;
    return at;
}
/// Whether the pattern is seen from its outer side there: a thing's right is then its right.
static bool faces_out(const Ground *g, uint32_t t) { const Corners c = corners_of(g, t); return turn_of(c.p[0], c.p[1], c.p[2]) > 0.; }

static Corners against(const Corners *c) { return turn_of(c->p[0], c->p[1], c->p[2]) < 0. ? (Corners){{c->p[0], c->p[2], c->p[1]}} : *c; }
/// What two flat triangles have in common, the corners in turn the way the second goes (against the clock).
static size_t clipped(const Corners *s_, const Corners *by_, D2 out[12]) {
    const Corners s = against(s_), by = against(by_);
    size_t n = 3;
    for (int i = 0; i < 3; i++) out[i] = s.p[i];
    for (int k = 0; k < 3; k++) {
        const D2 a = by.p[k], b = by.p[(k + 1) % 3];
        const double l = most(long_of(less(b, a)), 1e-12);
        D2 was[12];
        const size_t many = n;
        for (size_t i = 0; i < many; i++) was[i] = out[i];
        n = 0;
        for (size_t i = 0; i < many; i++) {
            const D2 p = was[i], q = was[(i + 1) % many];
            double d = turn_of(a, b, p) / l, e = turn_of(a, b, q) / l;
            if (fabs(d) < 1e-9) d = 0.;
            if (fabs(e) < 1e-9) e = 0.;
            if (d >= 0. && n < 12) out[n++] = p;
            if (d * e < 0. && n < 12) out[n++] = gone_by(p, less(q, p), d / (d - e));
        }
        if (n < 3) return 0;
    }
    return n;
}
/// Flat triangles laid on it, each corner with how high it stands, as one patch.
typedef struct { D2 p; double high; } Stand;
typedef struct { Stand c[3]; } Stand3;
LIST(Stand3, Stand3s);
static TrimPatch patch_of(const Ground *g, Stand3s of) {
    Mem *m = g->m;
    TrimPatch p = {0};
    Book met = book_of(m, 256);
    for (size_t i = 0; i < of.n; i++) {
        const Stand3 s = AT(of, i);
        const Corners c = {{s.c[0].p, s.c[1].p, s.c[2].p}};
        const double whole_ = turn_of(c.p[0], c.p[1], c.p[2]);
        if (fabs(whole_) < 1e-12) continue;
        Ids near = {0};
        int32_t lo[2], hi[2];
        cells_of(&c, lo, hi);
        for (int64_t x = lo[0]; x <= hi[0]; x++) for (int64_t y = lo[1]; y <= hi[1]; y++) { uint32_t at = book_has(&g->by, cell_key((int32_t)x, (int32_t)y)); if (at != NOT_ONE) APPEND(m, near, AT(g->cells, at)); }
        id_set(&near);
        for (size_t j = 0; j < near.n; j++) {
            const uint32_t t = AT(near, j);
            const Corners own = corners_of(g, t);
            D2 cut[12];
            const size_t n = clipped(&c, &own, cut);
            if (n < 3) continue;
            uint32_t id[12];
            for (size_t k = 0; k < n; k++) {
                const D2 q = cut[k];
                uint32_t *is = book_at(&met, cell_key(whole32(round(q.c[0] * 5e4)), whole32(round(q.c[1] * 5e4))));
                if (*is == NOT_ONE) {
                    *is = (uint32_t)p.at.n;
                    V3 out;
                    float half;
                    const V3 at = place_at(g, t, q, &out, &half);
                    const double by[3] = {turn_of(q, c.p[1], c.p[2]) / whole_, turn_of(c.p[0], q, c.p[2]) / whole_, turn_of(c.p[0], c.p[1], q) / whole_};
                    double high = -0.;
                    for (int e = 0; e < 3; e++) high += s.c[e].high * by[e];
                    PUSH(m, p.at, at);
                    PUSH(m, p.n, out);
                    PUSH(m, p.base, half);
                    PUSH(m, p.high, (float)high);
                    PUSH(m, p.rim, 0);
                }
                id[k] = *is;
            }
            const bool turned = !faces_out(g, t);
            for (size_t k = 2; k < n; k++) {
                const size_t a = turned ? k : k - 1, b = turned ? k - 1 : k;
                if (id[0] == id[a] || id[a] == id[b] || id[0] == id[b]) continue;
                #define FLAT(q) {{(float)(q).c[0], (float)(q).c[1]}}
                PUSH(m, p.tris, ((Tri){{id[0], id[a], id[b]}}));
                PUSH(m, p.uv, ((Uv3){{FLAT(cut[0]), FLAT(cut[a]), FLAT(cut[b])}}));
                #undef FLAT
            }
        }
    }
    return p;
}

/// A shape's outline in triangles, its rim lower than its middle, a turned edge; `t`: how thick it is.
static Stand3s filled(Mem *m, D2s line, double rim, double t) {
    D2s l = COPY_OF(m, line), inner = {0};
    Stand3s o = {0};
    if (loop_area2(l) < 0.) TURNED(l);
    const size_t n = l.n;
    for (size_t i = 0; i < n; i++) {
        const D2 a = AT(l, (i + n - 1) % n), b = AT(l, i), c = AT(l, (i + 1) % n), d = one_of(less(b, a)), e = one_of(less(c, b)), in = d2(-d.c[1], d.c[0]), k = d2(-e.c[1], e.c[0]), j = one_of(gone_by(in, k, 1.));
        PUSH(m, inner, gone_by(b, j, rim / most(j.c[0] * in.c[0] + j.c[1] * in.c[1], 0.3)));
    }
    // Too narrow for a rim: flat to its edge.
    bool sound = loop_area2(inner) > 0.;
    for (size_t i = 0; i < n && sound; i++) { const D2 a = less(AT(l, (i + 1) % n), AT(l, i)), b = less(AT(inner, (i + 1) % n), AT(inner, i)); sound = a.c[0] * b.c[0] + a.c[1] * b.c[1] > 0.; }
    if (sound) for (size_t i = 0; i < n; i++) {
        const size_t j = (i + 1) % n;
        const Stand a = {AT(l, i), 0.45 * t}, b = {AT(l, j), 0.45 * t}, c = {AT(inner, j), 1. * t}, d = {AT(inner, i), 1. * t};
        PUSH(m, o, ((Stand3){{a, b, c}}));
        PUSH(m, o, ((Stand3){{a, c, d}}));
    }
    const D2s in = sound ? inner : l;
    const double high = (sound ? 1. : 0.6) * t;
    const Tris all = mesh_polygon(m, in, (Ids){0});
    for (size_t i = 0; i < all.n; i++) { const uint32_t *v = AT(all, i).v; PUSH(m, o, ((Stand3){{{AT(in, v[0]), high}, {AT(in, v[1]), high}, {AT(in, v[2]), high}}})); }
    return o;
}

/// Which way a way on the flat cloth goes in space, on one triangle.
static V3 way_at(const Ground *g, uint32_t t, D2 d) {
    const Corners c = corners_of(g, t);
    const D2 mid = d2((c.p[0].c[0] + c.p[1].c[0] + c.p[2].c[0]) / 3., (c.p[0].c[1] + c.p[1].c[1] + c.p[2].c[1]) / 3.);
    const Weighs a = shares_of(g, t, mid), b = shares_of(g, t, gone_by(mid, d, 1.));
    const Tri v = AT(g->tris, t);
    V3 s = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < 3; k++) s = add(s, mul(AT(g->on->sheet->at, v.v[k]), (float)(b.w[k] - a.w[k])));
    return s;
}
typedef struct { D2 p, into; } RowSpot;
LIST(RowSpot, RowSpots);
/// Where each pleat's own face is along a run, in order.
static Reals pleats_on(Mem *m, const Run *r, D2s faces) {
    Reals f = {0};
    for (size_t i = 0; i < faces.n; i++) {
        const D2 q = AT(faces, i);
        double best = 0., at = 0.;
        for (size_t k = 0; k + 1 < r->at.n; k++) {
            const D2 a = AT(r->at, k), e = less(AT(r->at, k + 1), a);
            const double t = within(((q.c[0] - a.c[0]) * e.c[0] + (q.c[1] - a.c[1]) * e.c[1]) / (e.c[0] * e.c[0] + e.c[1] * e.c[1]), 0., 1.), d = long_of(less(q, gone_by(a, e, t)));
            if (!k || order64(d, best) < 0) { best = d; at = AT(r->far, k) + t * long_of(e); }
        }
        if (r->at.n > 1 && best < 0.03) PUSH(m, f, at);
    }
    if (f.n > 1) qsort(f.p, f.n, sizeof *f.p, by_real);
    return f;
}
static D2 spin(D2 x, double a) { const double s = sin(degrees(a)), c = cos(degrees(a)); return d2(x.c[0] * c - x.c[1] * s, x.c[0] * s + x.c[1] * c); }
static Why things(Mem *m, const RSewnRow *r, const Mesh *solid, const RowOn *on, const Ground *g, Mesh *out) {
    Runs all = {0};
    PLACED(runs_of(m, on->pattern, r->along, &all));
    const double size = r->size;
    if (r->solid && !solid) return "a row of solids needs the solid";
    if (!(size > 0.)) return "things sewn on in a row have a size";
    // ---- where: on each pleat's own face when it is pressed in pleats, else evenly
    RowSpots at = {0};
    double whole_ = -0.;
    for (size_t i = 0; i < all.n; i++) whole_ += run_long(&AT(all, i));
    for (size_t i = 0; i < all.n; i++) {
        const Run *run = &AT(all, i);
        const double l = run_long(run);
        const Reals faces = r->n > 0 || r->every > 0. ? (Reals){0} : pleats_on(m, run, on->pattern->faces);
        RowSpot s;
        if (faces.n) {
            // Each other one, when they are wider than what shows of a pleat.
            const size_t want = place(ceil(size * 1.05 / (l / (double)faces.n))), step = want ? want : 1;
            for (size_t k = 0; k < faces.n; k += step) { s.p = run_on(run, AT(faces, k), &s.into); PUSH(m, at, s); }
            continue;
        }
        size_t n = r->n > 0 ? place(round((double)r->n * l / whole_)) : place(round(l / (r->every > 0. ? r->every : size * 2.)));
        if (!n && l > size) n = 1;
        if (n > MOST_OF || n * all.n > MOST_OF) return cloth_why(m, "%zu in a row are more than there may be on one cloth (%d): every=%.4f or wider", n, MOST_OF, l / (double)MOST_OF);
        for (size_t k = 0; k < n; k++) { s.p = run_on(run, ((double)k + 0.5) / (double)n * l, &s.into); PUSH(m, at, s); }
    }
    const double up = r->up + (solid ? 0. : size / 2.);
    bool any = false;
    for (size_t i = 0; i < at.n; i++) {
        const D2 into = AT(at, i).into, q = gone_by(AT(at, i).p, into, up);
        uint32_t t;
        if (!find_at(g, q, &t)) continue;
        any = true;
        if (solid) {
            V3 z;
            float half;
            const V3 o = place_at(g, t, q, &z, &half);
            // The cloth's way up there, from its own triangle.
            V3 y = way_at(g, t, into);
            y = unit(sub(y, mul(z, dot(y, z))));
            const V3 x = cross(y, z);
            Mesh s = mesh_copy(m, solid);
            for (size_t v = 0; v < s.at.n; v++) {
                V3 p = AT(s.at, v);
                const D2 w = spin(d2((double)p.c[0], (double)p.c[1]), r->turn);
                AT(s.at, v) = add(add(o, mul(z, half)), add(add(mul(x, (float)w.c[0]), mul(y, (float)w.c[1])), mul(z, p.c[2])));
            }
            cloth_joined(m, out, &s);
            continue;
        }
        // Its own right and up on the flat cloth.
        const D2 right = faces_out(g, t) ? d2(into.c[1], -into.c[0]) : d2(-into.c[1], into.c[0]);
        D2s laid = {0};
        for (size_t k = 0; k < r->outline.n; k++) { const D2 v = spin(AT(r->outline, k), r->turn); PUSH(m, laid, gone_by(gone_by(q, right, v.c[0] * size / 2.), into, v.c[1] * size / 2.)); }
        const double thick = r->t > 0. ? r->t : most((double)on->t, 0.0014);
        const TrimPatch p = patch_of(g, filled(m, laid, within(size * 0.05, 0.0006, 0.0016), thick));
        if (!p.tris.n) continue;
        const Mesh s = trim_mesh(m, &p, (float)thick);
        cloth_joined(m, out, &s);
    }
    if (solid ? !any : !trim_any(out)) return cloth_why(m, "there is no cloth %.3f m up from its %s to sew them on", up, as_text(m, r->along));
    return NULL;
}
/// A ribbon along an edge, from `up` above it to `w` more.
static Why ribbon(Mem *m, const REdging *e, const RowOn *on, const Ground *g, Mesh *out) {
    const double t = e->t > 0. ? e->t : most((double)on->t, 0.0012) * 0.8, soft = least(e->w * 0.18, 0.0016), across[4][2] = {{e->up, 0.45}, {e->up + soft, 1.}, {e->up + e->w - soft, 1.}, {e->up + e->w, 0.45}};
    Runs all = {0};
    PLACED(runs_of(m, on->pattern, e->along, &all));
    for (size_t i = 0; i < all.n; i++) {
        const Run *r = &AT(all, i);
        const size_t n = r->at.n;
        Stand3s tris = {0};
        const D2 ends = one_of(gone_by(AT(r->into, 0), AT(r->into, n - 1), 1.));
        for (size_t k = 0; k + 1 < n; k++) for (int w = 0; w < 3; w++) {
            #define SIDE(k, w) ((Stand){gone_by(AT(r->at, k), r->closed && (!(k) || (k) == n - 1) ? ends : AT(r->into, k), across[w][0]), across[w][1] * t})
            const Stand a = SIDE(k, w), b = SIDE(k + 1, w), c = SIDE(k + 1, w + 1), d = SIDE(k, w + 1);
            #undef SIDE
            PUSH(m, tris, ((Stand3){{a, b, c}}));
            PUSH(m, tris, ((Stand3){{a, c, d}}));
        }
        const TrimPatch p = patch_of(g, tris);
        if (!p.tris.n) continue;
        const Mesh s = trim_mesh(m, &p, (float)t);
        cloth_joined(m, out, &s);
    }
    return trim_any(out) ? NULL : cloth_why(m, "there is no cloth above its %s for a ribbon %s m wide", as_text(m, e->along), solid_real(m, e->w));
}

/// The lines of a strap along the middle of a flat strip: on the inner side of it, and the way out.
static Why girth(Mem *m, const RGirth *e, const RowOn *on, const Ground *g, const ClothMake *a, Mesh *out) {
    static const double OVER[6] = {0.06, 0.2, 0.35, 0.65, 0.8, 0.94};
    LIST(ClothStrap, Straps);
    Straps lines = {0};
    Runs all = {0};
    PLACED(runs_of(m, on->pattern, (Text){"hem", 3}, &all));
    for (size_t i = 0; i < all.n; i++) {
        const Run *r = &AT(all, i);
        const size_t want = place(run_long(r) / 0.004), n = want < 24 ? 24 : want > 900 ? 900 : want;
        Floats lift = {0}, high = {0};
        V3s line = {0}, ways = {0};
        for (size_t k = 0; k <= n; k++) {
            D2 into, p = run_on(r, run_long(r) * (double)k / (double)n, &into), q = gone_by(p, into, e->w / 2.);
            uint32_t t;
            if (!find_at(g, q, &t)) continue;
            V3 o;
            float half, top = 0.f;
            const V3 at = place_at(g, t, q, &o, &half), mid = sub(at, mul(o, half));
            // Over the edge of a band it is as high as the strip is anywhere across it.
            for (int x = 0; x < 6; x++) {
                const D2 b = gone_by(p, into, e->w * OVER[x]);
                if (!find_at(g, b, &t)) continue;
                V3 way;
                const V3 there = place_at(g, t, b, &way, &half);
                top = mostf(top, dot(sub(sub(there, mul(way, half)), mid), o));
            }
            PUSH(m, lift, leastf(top, 0.012f));
            PUSH(m, line, mid);
            PUSH(m, ways, o);
        }
        if (line.n < n / 2) return "there is no place for a strap along it";
        // The highest near by, evened out: it goes up to it and down again.
        for (size_t k = 0; k < lift.n; k++) { float o = 0.f; for (size_t j = k > 3 ? k - 3 : 0; j < lift.n && j < k + 4; j++) o = mostf(o, AT(lift, j)); PUSH(m, high, o); }
        for (size_t k = 0; k < line.n; k++) { float s = -0.f; size_t from = k > 3 ? k - 3 : 0, j = from; for (; j < high.n && j < k + 4; j++) s += AT(high, j); AT(line, k) = add(AT(line, k), mul(AT(ways, k), s / (float)(j - from))); }
        float at = 0.4f;
        if (r->closed) {
            line.n--;
            ways.n--;
            const size_t many = line.n;
            V3 mid = v3(0.f, 0.f, 0.f);
            for (size_t k = 0; k < many; k++) mid = add(mid, AT(line, k));
            mid = mul(mid, 1.f / (float)many);
            // The buckle on a limb a little to its outer side; the two ends meet across from it.
            const float turn = (float)(e->buckle.is ? e->buckle.v : 0.) * (mid.c[0] < -0.03f ? -1.f : 1.f) * (PIF / 180.f), s = sinf(turn), c = cosf(turn);
            size_t k = 0;
            float best = 0.f;
            for (size_t v = 0; v < many; v++) { const V3 d = sub(AT(line, v), mid); const float far = d.c[0] * s - d.c[1] * c; if (!v || order64((double)far, (double)best) > 0) { best = far; k = v; } }
            V3s l = {0}, w = {0};
            for (size_t v = 0; v <= many; v++) { PUSH(m, l, AT(line, (v + (k + many / 2) % many) % many)); PUSH(m, w, AT(ways, (v + (k + many / 2) % many) % many)); }
            line = l;
            ways = w;
            at = 0.5f;
        }
        // Drawn tight it lies straight over what is uneven under it: out over a hollow, never in; and turns no more sharply than leather does.
        V3s was = COPY_OF(m, line), were = COPY_OF(m, ways);
        for (int turn = 0; turn < 14; turn++) {
            copy(was.p, line.p, was.n * sizeof *was.p);
            copy(were.p, ways.p, were.n * sizeof *were.p);
            for (size_t k = 1; k + 1 < line.n; k++) {
                AT(ways, k) = unit(add(add(AT(were, k - 1), AT(were, k)), AT(were, k + 1)));
                const float to = dot(sub(mul(add(AT(was, k - 1), AT(was, k + 1)), 0.5f), AT(was, k)), AT(were, k));
                AT(line, k) = add(AT(was, k), mul(AT(were, k), mostf(to, 0.f)));
            }
        }
        PUSH(m, lines, ((ClothStrap){line, ways, at, r->closed}));
    }
    if (!a->strap) return "not in C yet: a strap's leather, buckle and thread";       // handed in by fig/fallen.c, always
    PLACED(a->strap(a->of, m, e, lines.p, lines.n, out));
    *out = mesh_copy(m, out);                               // whoever made it may hold it
    if (!faces_of(out)) return "the strap is too short for its width";
    Ids worn = {0};
    for (size_t f = 0; f < faces_of(out); f++) PUSH(m, worn, 1);
    Data d = {.kind = OF_U32, .u32 = worn};
    (void)mesh_set(m, out, "worn", BY_FACE, &d);
    return NULL;
}
Why cloth_row(Mem *m, const ClothMake *a, const RowOn *on, Mesh *out) {
    const RExtra *e = a->c->extra;
    Ground g;
    *out = (Mesh){0};
    PLACED(ground_of(m, on, &g));
    return e->is == EXTRA_ROW ? things(m, e->row, a->solid, on, &g, out) : e->is == EXTRA_RIBBON ? ribbon(m, &e->ribbon, on, &g, out) : girth(m, &e->strap, on, &g, a, out);
}

// ------------------------------------------------------------------ outlines by name, from -1 to 1, for what is sewn on: those of `tex.stamp`, and these

const char *const cloth_SHAPES[5] = {"star4", "petal", "leaf", "scale", "drop"};
static const D2 PETAL[] = {{{0., -1.}}, {{0.3, -0.62}}, {{0.55, -0.1}}, {{0.56, 0.35}}, {{0.4, 0.72}}, {{0.18, 0.93}}, {{0., 1.}}}, LEAF[] = {{{0., -1.}}, {{0.22, -0.7}}, {{0.4, -0.25}}, {{0.42, 0.1}}, {{0.3, 0.48}}, {{0.12, 0.8}}, {{0., 1.}}},
    SCALE[] = {{{0., -1.}}, {{0.34, -0.86}}, {{0.66, -0.5}}, {{0.8, 0.}}, {{0.8, 1.}}}, DROP[] = {{{0., -1.}}, {{0.35, -0.9}}, {{0.58, -0.6}}, {{0.6, -0.25}}, {{0.42, 0.2}}, {{0.16, 0.65}}, {{0., 1.}}};
bool cloth_shape(Mem *m, Text name, D2s *out) {
    *out = (D2s){0};
    #define HALF(of) do { size_t n_ = sizeof of / sizeof *of; for (size_t i = 0; i < n_; i++) PUSH(m, *out, of[i]); for (size_t i = n_; i-- > 0;) if (of[i].c[0] != 0.) PUSH(m, *out, d2(-of[i].c[0], of[i].c[1])); return true; } while (0)
    if (recipe_is(name, "petal")) HALF(PETAL);
    if (recipe_is(name, "leaf")) HALF(LEAF);
    if (recipe_is(name, "scale")) HALF(SCALE);
    if (recipe_is(name, "drop")) HALF(DROP);
    #undef HALF
    const bool star = recipe_is(name, "star4");
    if (!star && !recipe_is(name, "disc")) return false;
    const int n = star ? 40 : 28;
    for (int i = 0; i < n; i++) {
        const double a = (double)i / (double)n * TAU, c = cos(a), s = sin(a);
        // Four long points, the sides between them drawn in.
        const double k = star ? pow(pow(fabs(c), 0.62) + pow(fabs(s), 0.62), -1. / 0.62) : 1.;
        PUSH(m, *out, star ? d2(c * k, s * k) : d2(c, s));
    }
    return true;
}
