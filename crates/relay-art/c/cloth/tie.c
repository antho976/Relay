// What those that are laid on a body are tied by: a neckcloth's knot and its two ends, an apron's waistband, the bow behind and the strap of its
// bib. The second half of src/cloth/worn.rs in C.
#include "cloth/make.h"

static const double PI = 3.14159265358979323846264338327950288;

/// Off whatever is before it.
static D3 before(const Bvh *body, D3 q, double off) {
    Hit h;
    return bvh_ray(body, thin3(d3(q.c[0], q.c[1] - 0.12, q.c[2])), v3(0.f, 1.f, 0.f), 0.30f, &h) ? d3(q.c[0], least(q.c[1], q.c[1] - 0.12 + (double)h.t - off), q.c[2]) : q;
}
static Bvh tree_of(Mem *m, const Mesh *mesh, Mesh *tris, unsigned threads) { *tris = mesh_triangulate(m, mesh); return bvh_new(m, mesh_tri3s(m, tris->at, tris->corners), threads); }
static double flat_end(const ClothPattern *p) { double far = 0.; for (size_t t = 0; t < p->flat.n; t++) for (int c = 0; c < 3; c++) far = most(far, AT(p->flat, t).p[c].c[0]); return far; }

/// How a neckcloth ends: a knot under the chin and its two ends, falling in folds on the breast, or short and pointed those of a kerchief.
Why cloth_neck_ends(Mem *m, const RWear *w, const ClothPattern *p, const Figure *f, double t, unsigned threads, Mesh *out) {
    enum { ROWS = 14, COLS = 16 };
    if (!f) return "a neckcloth is put on a Figure: on=f";
    WornOn s;
    PLACED(cloth_seen(m, f, &s));
    Mesh skin;
    Bvh body = tree_of(m, &f->mesh, &skin, threads);
    double k = s.k;
    bool high = recipe_is(w->kind, "neckcloth"), any = false;
    D3 at = d3(0., 0., 0.);
    for (size_t i = 0; i < p->lines.n && !any; i++) if (named(AT(p->lines, i).name, "hem")) { any = true; at = AT(p->at, AT(AT(p->lines, i).v, 0)); }
    if (!any) return "nothing is wound here";
    TrimMade o = {.m = m, .off = (float)flat_end(p) + 0.05f, .threads = threads};
    static const V3 FRONT = {{0.f, -1.f, 0.f}};
    D3 knot = before(&body, dadd(at, d3(0., -0.004 * k, 0.006 * k)), 0.010 * k);
    static const double FALLS[2][2][4] = {{{0.55, 0.085, 0.020, 0.006}, {-0.62, 0.075, 0.019, 0.007}}, {{0.004, 0.112, 0.030, 0.006}, {-0.006, 0.084, 0.026, 0.015}}};
    for (int n = 0; n < 2; n++) {
        const double *fall = FALLS[high][n], side = fall[0], long_ = fall[1], wide_ = fall[2], off = fall[3];
        TrimLines g = {0};
        for (int j = 0; j <= ROWS; j++) {
            double v = (double)j / (double)ROWS;
            double half = k * wide_ * (high ? 0.28 + 0.72 * pow(v, 0.8) : 0.45 + 0.75 * least(v * 1.5, 1.) - 1.15 * pow(most(v - 0.62, 0.) / 0.38, 1.3));
            D3 mid = dadd(knot, d3(side * long_ * v * k, 0., -long_ * v * k * (high ? 1. : 0.8)));
            V3s row = {0};
            for (int i = 0; i <= COLS; i++) {
                double x = (double)i / (double)COLS * 2. - 1.;
                double fold = high ? 0.009 * (0.5 + 0.5 * sin(x * 8.6 + (double)n * 1.7 + 0.7 * sin(v * 3.))) * (0.5 + 0.5 * v) : 0.004 * (0.5 + 0.5 * sin(x * 3.4 + 2. * v));
                D3 q = dadd(mid, d3(x * half, 0., high ? -0.006 * k * cos(x * 8.6 + (double)n * 1.7) * v : 0.012 * x * signum(side) * k * v));
                PUSH(m, row, thin3(dadd(before(&body, d3(q.c[0], q.c[1] + 0.05, q.c[2]), (off + 0.002) * k), d3(0., -fold * k, 0.))));
            }
            PUSH(m, g, row);
        }
        trim_grid(&o, &g, (float)t, FRONT);
    }
    double r = (high ? 0.017 : 0.0135) * k;
    TrimLines turn = {0};
    for (int i = 0; i <= 16; i++) {
        double a = ((double)i / 16. - 0.5) * PI * 1.3;
        V3s row = {0};
        for (int j = 0; j < 9; j++) {
            double x = (double)j / 4. - 1., b = 1. - 0.35 * x * x;
            PUSH(m, row, thin3(dadd(knot, d3(x * r * 1.15, -(most(cos(a), -0.3) * r * 1.0 + 0.002 * sin(x * 7. + a * 2.) * k) * b - 0.003 * k, sin(a) * r * 1.05 * b))));
        }
        PUSH(m, turn, row);
    }
    trim_grid(&o, &turn, (float)t, FRONT);
    *out = o.mesh;
    return NULL;
}

// ------------------------------------------------------------------ what an apron is tied by

/// A band along a line of places: how wide and thick, which way is out at each.
static Mesh band(Mem *m, D3s line, D3s out, double wide_, double t, double off) {
    size_t n = line.n;
    V3s at = {0};
    Reals far = {0};
    double run = 0.;
    for (size_t i = 0; i < n; i++) { if (i) run += dlen(dsub(AT(line, i), AT(line, i - 1))); PUSH(m, far, run); }
    static const double CORNER[4][2] = {{-0.5, 0.5}, {0.5, 0.5}, {0.5, -0.5}, {-0.5, -0.5}};
    for (size_t i = 0; i < n; i++) {
        D3 along = dunit(dsub(AT(line, i + 1 < n ? i + 1 : n - 1), AT(line, i ? i - 1 : 0))), o = dunit(dsub(AT(out, i), dmul(along, ddot(AT(out, i), along)))), side = dcross(along, o);
        for (int c = 0; c < 4; c++) PUSH(m, at, thin3(dadd(AT(line, i), dadd(dmul(side, CORNER[c][0] * wide_), dmul(o, CORNER[c][1] * t)))));
    }
    Tris tris = {0};
    V2s uv = {0};
    Flags rim = {0};
    const double across[5] = {0., wide_, wide_ + t, 2. * wide_ + t, 2. * (wide_ + t)};
    static const int CUT[2][3] = {{0, 1, 2}, {0, 2, 3}};
    #define UV(x, y) ((V2){{(float)(x), (float)(y)}})
    for (size_t i = 0; i + 1 < n; i++) for (size_t k = 0; k < 4; k++) {
        const size_t q[4] = {i * 4 + k, i * 4 + (k + 1) % 4, (i + 1) * 4 + (k + 1) % 4, (i + 1) * 4 + k};
        const V2 u[4] = {UV(off + across[k], AT(far, i)), UV(off + across[k + 1], AT(far, i)), UV(off + across[k + 1], AT(far, i + 1)), UV(off + across[k], AT(far, i + 1))};
        for (int c = 0; c < 2; c++) {
            Tri v;
            for (int e = 0; e < 3; e++) { v.v[e] = (uint32_t)q[CUT[c][e]]; PUSH(m, uv, u[CUT[c][e]]); }
            PUSH(m, tris, v);
            PUSH(m, rim, k % 2 == 1);
        }
    }
    for (int end = 0; end < 2; end++) for (int c = 0; c < 2; c++) {
        size_t i = end ? n - 1 : 0;
        const int v[3] = {CUT[c][0], CUT[c][end ? 1 : 2], CUT[c][end ? 2 : 1]};
        PUSH(m, tris, ((Tri){{(uint32_t)i * 4 + (uint32_t)v[0], (uint32_t)i * 4 + (uint32_t)v[1], (uint32_t)i * 4 + (uint32_t)v[2]}}));
        for (int e = 0; e < 3; e++) PUSH(m, uv, UV(off + (double)v[e] * t, AT(far, i)));
        PUSH(m, rim, 1);
    }
    #undef UV
    Mesh o = mesh_of_tris(m, at, tris);
    Floats wear = {0}, soft = {0}, work = {0};
    for (size_t i = 0; i < rim.n; i++) { bool r = AT(rim, i); PUSH(m, wear, r ? 1.f : 0.f); PUSH(m, soft, r ? 2.f : 1.f); PUSH(m, work, r ? 0.f : PATCH + 0.0025f); }
    cloth_uv(m, &o, uv);
    cloth_by_face(m, &o, "wear", wear);
    cloth_all_faces(m, &o, "inner", 0.f);
    cloth_by_face(m, &o, "soft", soft);
    cloth_by_face(m, &o, SEWN, work);
    cloth_on_it(m, &o, 1);
    return o;
}
/// The line of an apron's band round the waist, over its own edge in front and on what is worn behind, and which way is out there.
static Why girdle(Mem *m, const WornOn *s, const ClothPattern *p, double t, WornRound *ring, D3s *line, D3s *way) {
    double k = s->k, tape = within(t, 0.0012, 0.003), x = cloth_middle(s), waist = cloth_waist(s);
    D2s all = COPY_OF(m, cloth_seen_round(m, s, waist, 0.02 * k));
    for (size_t i = 0; i < p->lines.n; i++) {
        ClothLine l = AT(p->lines, i);
        if (named(l.name, "waist")) for (size_t j = 0; j < l.v.n; j++) { D3 q = AT(p->at, AT(l.v, j)); PUSH(m, all, d2(q.c[0], q.c[1])); }
    }
    if (!cloth_ring(m, cloth_hull(m, all), x, t / 2. + tape / 2. + 0.0035, ring)) return "there is no waist to tie an apron round";
    for (int i = 0; i <= 120; i++) {
        D2 o, q = cloth_ring_at(ring, ring->long_ * (double)i / 120., &o);
        // Behind it rises a little, as a thing tied there does.
        double back = 0.5 - 0.5 * cos(TAU * (double)i / 120.);
        PUSH(m, *line, d3(q.c[0], q.c[1], waist + 0.004 + 0.012 * k * back));
        PUSH(m, *way, d3(o.c[0], o.c[1], 0.));
    }
    return NULL;
}
/// That band as a strip, for what is under it to be drawn in by. False: there is none.
bool cloth_girt(Mem *m, const ClothPattern *p, const Figure *f, double t, V3s *at, Tris *tris) {
    WornOn s;
    WornRound ring;
    D3s line = {0}, way = {0};
    if (!f || cloth_seen(m, f, &s) || girdle(m, &s, p, t, &ring, &line, &way)) return false;
    for (size_t i = 0; i < line.n; i++) { PUSH(m, *at, thin3(dadd(AT(line, i), d3(0., 0., -0.015 * s.k)))); PUSH(m, *at, thin3(dadd(AT(line, i), d3(0., 0., 0.015 * s.k)))); }
    // Its line goes round from the front to the left: out is on the right of that way, seen from above.
    D3 a = AT(line, 0), b = AT(line, line.n / 4);
    bool turn = a.c[0] * b.c[1] - a.c[1] * b.c[0] > 0.;
    for (uint32_t i = 0; i + 1 < line.n; i++) {
        const Tri two[2] = {{{2 * i, 2 * i + 2, 2 * i + 3}}, {{2 * i, 2 * i + 3, 2 * i + 1}}};
        for (int k = 0; k < 2; k++) PUSH(m, *tris, turn ? two[k] : ((Tri){{two[k].v[0], two[k].v[2], two[k].v[1]}}));
    }
    return true;
}

typedef struct { Mem *m; Bvh body; V3s normal; Mesh skin, out; double off, t; } Tied;
/// The way out of what is worn at a place, and how far out of that it is.
static bool look(const Tied *o, D3 q, D3 *n, double *d) {
    Near c;
    if (!bvh_nearest(&o->body, thin3(q), 0.08f, &c)) return false;
    D3 sum = d3(0., 0., 0.);
    for (size_t k = 0; k < 3; k++) sum = dadd(sum, wide(AT(o->normal, AT(o->skin.corners, (size_t)c.tri * 3 + k))));
    *n = dunit(sum);
    *d = ddot(dsub(q, wide(c.at)), *n);
    return true;
}
static void put(Tied *o, D3s line, D3s way, double wide_, double t) {
    Mesh one = band(o->m, line, way, wide_, t, o->off);
    o->off += 2. * (wide_ + t) + 0.02;
    cloth_joined(o->m, &o->out, &one);
}
typedef struct { D3 at, left, o; } Bow;
static D3 on_bow(const Tied *t, const Bow *b, double x, double z, double high) {
    D3 c = dadd(dadd(b->at, dmul(b->left, x)), dadd(d3(0., 0., z), dmul(b->o, high))), n;
    double d;
    // On what is there, however that curves away.
    if (look(t, c, &n, &d)) c = dadd(c, dmul(dunit(d3(n.c[0], n.c[1], 0.)), high + t->t * 0.5 + 0.002 - d));
    return c;
}
/// As many points, evenly along it: src/groom/comb.rs's `even`.
static D3s even(Mem *m, const V3 *p, size_t many, size_t n) {
    Floats sum = {0};
    D3s o = {0};
    float run = 0.f;
    for (size_t i = 0; i < many; i++) { if (i) run = run + len(sub(p[i], p[i - 1])); PUSH(m, sum, run); }
    for (size_t k = 0; k < n; k++) {
        float x = run * (float)k / (float)(n - 1);
        size_t i = 0;
        while (i < many && AT(sum, i) < x) i++;
        i = i < 1 ? 1 : i > many - 1 ? many - 1 : i;
        PUSH(m, o, wide(lerp(p[i - 1], p[i], withinf((x - AT(sum, i - 1)) / mostf(AT(sum, i) - AT(sum, i - 1), 1e-9f), 0.f, 1.f))));
    }
    return o;
}
static D3 sunk(D3 q, D3 to, double k) { return dadd(q, dadd(dmul(d3(0., 0., -1.), 0.022 * k), dmul(dunit(d3(to.c[0] - q.c[0], 0., 0.)), 0.014 * k))); }
/// An apron's waistband and the ties that go on from it round the back to a bow, and the strap of its bib round the neck.
Why cloth_tied(Mem *m, const RWear *w, const ClothPattern *p, const Figure *f, double t, unsigned threads, Mesh *out) {
    (void)w;
    if (!f) return "an apron is put on a Figure: on=f";
    WornOn s;
    PLACED(cloth_seen(m, f, &s));
    Tied o = {.m = m, .t = t};
    o.body = tree_of(m, &f->mesh, &o.skin, threads);
    o.normal = rig_smooth_normals(m, &f->mesh);
    o.off = flat_end(p) + 0.05;
    double k = s.k, tape = within(t, 0.0012, 0.003), waist = cloth_waist(&s);
    WornRound ring;
    D3s line = {0}, way = {0};
    PLACED(girdle(m, &s, p, t, &ring, &line, &way));
    put(&o, line, way, 0.030 * k, tape);
    // ---- the bow behind: two loops, two ends and the knot
    D2 out2, q = cloth_ring_at(&ring, ring.long_ / 2., &out2);
    Bow b = {.at = d3(q.c[0], q.c[1], waist + 0.016 * k), .o = dunit(d3(out2.c[0], out2.c[1], 0.))};
    b.left = dcross(d3(0., 0., 1.), b.o);
    for (int e = 0; e < 2; e++) {
        double side = e ? -1. : 1., long_ = e ? 0.92 : 1.;
        D3s loop = {0}, on = {0}, end = {0}, to = {0};
        for (int i = 0; i <= 22; i++) {
            // Out along the lower side and back over the upper, drooping by its weight.
            double a = (double)i / 22. * TAU, r = (1. - cos(a)) / 2.;
            PUSH(m, loop, on_bow(&o, &b, side * (0.004 + 0.075 * long_ * r) * k, (-0.040 * pow(r, 1.3) + 0.013 * sin(a)) * k, (0.004 + 0.012 * r * (1. + 0.7 * sin(a))) * k));
            PUSH(m, on, dunit(dadd(dmul(b.o, 1.), d3(0., 0., 1.1 * sin(a)))));
        }
        put(&o, loop, on, 0.024 * k, tape);
        // Short, and the lower the further off: the skirt under it stands out over the seat more than what this was laid on, pressed flat.
        for (int i = 0; i <= 16; i++) {
            double v = (double)i / 16.;
            PUSH(m, end, on_bow(&o, &b, side * (0.006 + 0.032 * long_ * eased(v * 1.3)) * k, -0.085 * long_ * v * k, (0.004 + 0.016 * v + 0.004 * sin(v * 5. + side)) * k));
            PUSH(m, to, dadd(b.o, dmul(b.left, 0.25 * sin((double)i * 0.45 + side))));
        }
        put(&o, end, to, 0.024 * k, tape);
    }
    D3s knot = {0}, over = {0};
    for (int i = 0; i <= 8; i++) {
        double a = ((double)i / 8. - 0.5) * PI * 1.1;
        PUSH(m, knot, dadd(b.at, dadd(d3(0., 0., 0.017 * k * sin(a)), dmul(b.o, (0.002 + 0.013 * cos(a)) * k))));
        PUSH(m, over, dadd(d3(0., 0., sin(a)), dmul(b.o, cos(a))));
    }
    put(&o, knot, over, 0.020 * k, tape * 1.6);
    // ---- the bib's strap: from one corner of it round the neck to the other
    const ClothLine *top = NULL;
    for (size_t i = 0; i < p->lines.n && !top; i++) if (named(AT(p->lines, i).name, "neck")) top = &AT(p->lines, i);
    if (top) {
        D3 a = AT(p->at, AT(top->v, 0)), c = AT(p->at, AT(top->v, top->v.n - 1)), n;
        if (!(a.c[0] > c.c[0])) { D3 x = a; a = c; c = x; }
        double lift = t / 2. + tape / 2. + 0.0014, d;
        // Thrown wide over the shoulders and round behind, then drawn tight as a string is, never into what is there.
        #define FAR(x, y, z) thin3(d3(s.neck.c[0] + (x) * k, s.neck.c[1] + (y) * k, s.neck.c[2] + (z) * k))
        const V3 thrown[11] = {thin3(a), thin3(d3(a.c[0], a.c[1] - 0.05 * k, a.c[2] + 0.06 * k)), FAR(0.10, -0.12, 0.09), FAR(0.10, 0.03, 0.12), FAR(0.07, 0.13, 0.07), FAR(0., 0.16, 0.05),
            FAR(-0.07, 0.13, 0.07), FAR(-0.10, 0.03, 0.12), FAR(-0.10, -0.12, 0.09), thin3(d3(c.c[0], c.c[1] - 0.05 * k, c.c[2] + 0.06 * k)), thin3(c)};
        #undef FAR
        D3s l = even(m, thrown, 11, 60), was = COPY_OF(m, l), at = {0}, out_ = {0};
        for (int turn = 0; turn < 2500; turn++) {
            copy(was.p, l.p, l.n * sizeof *l.p);
            for (size_t i = 1; i + 1 < l.n; i++) {
                D3 e = dadd(AT(was, i), dmul(dsub(dmul(dadd(AT(was, i - 1), AT(was, i + 1)), 0.5), AT(was, i)), 0.8));
                if (look(&o, e, &n, &d) && d < lift) e = dadd(e, dmul(n, least(lift - d, 0.004)));
                AT(l, i) = e;
            }
        }
        for (size_t i = 0; i < l.n; i++) AT(was, i) = look(&o, AT(l, i), &n, &d) ? n : d3(0., -1., 0.);
        D3s to = COPY_OF(m, was);
        for (int turn = 0; turn < 4; turn++) { copy(was.p, to.p, to.n * sizeof *to.p); for (size_t i = 1; i + 1 < to.n; i++) AT(to, i) = dunit(dadd(dmul(AT(was, i), 2.), dadd(AT(was, i - 1), AT(was, i + 1)))); }
        PUSH(m, at, sunk(a, c, k));
        PUSH(m, out_, AT(to, 0));
        APPEND(m, at, l);
        APPEND(m, out_, to);
        PUSH(m, at, sunk(c, a, k));
        PUSH(m, out_, AT(to, to.n - 1));
        put(&o, at, out_, 0.024 * k, tape);
    }
    *out = o.out;
    return NULL;
}
