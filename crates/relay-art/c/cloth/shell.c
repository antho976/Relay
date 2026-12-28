// The shell a garment is cut from: laid round a body, smoothed, cut off at planes, split along seams. The `Shell` of src/cloth/wear.rs in C.
#include <stdlib.h>
#include "cloth/in.h"

const char cloth_SHOULDER[] = "shoulder", cloth_NECK[] = "throat";

static uint32_t root(Ids up, uint32_t x) {
    while (AT(up, x) != x) { AT(up, x) = AT(up, AT(up, x)); x = AT(up, x); }
    return x;
}
static void join(Ids up, uint32_t a, uint32_t b) { a = root(up, a); b = root(up, b); AT(up, high_of(a, b)) = low_of(a, b); }
static Ids count_up(Mem *m, size_t n) { Ids o = {0}; SIZED(m, o, n); for (size_t i = 0; i < n; i++) AT(o, i) = (uint32_t)i; return o; }

Shell garb_copy(Mem *m, const Shell *s) {
    Shell o = *s;
    o.at = COPY_OF(m, s->at);
    o.tris = COPY_OF(m, s->tris);
    o.rim = COPY_OF(m, s->rim);
    return o;
}

/// How much higher a ragged edge is `u` of the way round it: rags as wide as a hand, each its own length and torn slantwise, and here and
/// there a slit far up between two.
typedef struct { double n; uint32_t seed; } Rags;
static double own_of(const Rags *r, double k, uint32_t w) {
    double x = fmod(k, r->n);
    if (x < 0.) x += fabs(r->n);
    return (double)luck(r->seed, x >= 4294967295. ? UINT32_MAX : (uint32_t)place(x), 700 + w);
}
static double rag_edge(const Rags *r, double k) { return k + 0.55 * (own_of(r, k, 0) - 0.5); }
static double slit_by(const Rags *r, double k, double off, double wide_) { double x = own_of(r, k, 3); return x * x * most(1. - off * wide_ / 0.028, 0.); }
static double ragged(double u, double round_, uint32_t seed) {
    Rags r = {within(round(round_ / 0.09), 5., 48.), seed};
    double at = fmod(u, 1.);
    if (at < 0.) at += 1.;
    at *= r.n;
    // The rags are not all as wide.
    double f = floor(at), k = at < rag_edge(&r, f) ? f - 1. : at >= rag_edge(&r, f + 1.) ? f + 1. : f;
    double a = rag_edge(&r, k), b = rag_edge(&r, k + 1.), t = within((at - a) / most(b - a, 1e-6), 0., 1.);
    double slant = 0.45 * (own_of(&r, k, 2) - 0.5) * (2. * t - 1.), wide_ = round_ / r.n;
    return 0.75 * own_of(&r, k, 1) + slant + 0.9 * slit_by(&r, k, at - a, wide_) + 0.9 * slit_by(&r, k + 1., b - at, wide_);
}

// ------------------------------------------------------------------ a surface from a grid

typedef struct { const OuterAsk *ask; D3 lo; double step; size_t n[3]; Floats grid; } Filled;
static D3 grid_place(const Filled *f, size_t i) {
    size_t x = i % f->n[0], y = i / f->n[0] % f->n[1], z = i / f->n[0] / f->n[1];
    return d3(f->lo.c[0] + (double)x * f->step, f->lo.c[1] + (double)y * f->step, f->lo.c[2] + (double)z * f->step);
}
static void fill_grid(void *of, size_t from, size_t to) {
    const Filled *f = of;
    float *g = SPAN(f->grid, from, to - from);
    double clear = 0.;
    for (size_t i = from; i < to; i++) {
        clear = i % f->n[0] ? clear - f->step * 1.000001 : 0.;
        g[i - from] = (float)f->ask->far(f->ask->of, i / f->n[0] / f->n[1], grid_place(f, i), &clear);
    }
}
static void then_grid(void *of, size_t from, size_t to) {
    const Filled *f = of;
    float *g = SPAN(f->grid, from, to - from);
    for (size_t i = from; i < to; i++) g[i - from] = (float)f->ask->then(f->ask->of, grid_place(f, i), (double)g[i - from]);
}

/// Surface nets: a point in each cell the surface passes and a quad across each edge it cuts (src/rig/grow.rs's `net`).
static void net(Mem *m, Floats grid, const size_t n[3], V3 lo, float cell, V3s *pos, Quad4s *quads) {
    #define IX(x, y, z) (((z) * n[1] + (y)) * n[0] + (x))
    Ids point = {0};
    SIZED(m, point, grid.n);
    FILL(point, UINT32_MAX);
    for (size_t z = 0; z + 1 < n[2]; z++) for (size_t y = 0; y + 1 < n[1]; y++) for (size_t x = 0; x + 1 < n[0]; x++) {
        float v[8];
        int inside = 0;
        for (size_t c = 0; c < 8; c++) { v[c] = AT(grid, IX(x + (c & 1), y + (c >> 1 & 1), z + (c >> 2 & 1))); inside += v[c] < 0.f; }
        if (inside == 0 || inside == 8) continue;
        V3 s = v3(0.f, 0.f, 0.f);
        float k = 0.f;
        for (int a = 0; a < 8; a++) for (int axis = 0; axis < 3; axis++) {
            int b = a | 1 << axis;
            if (b == a || (v[a] < 0.f) == (v[b] < 0.f)) continue;
            V3 p = v3((float)(a & 1), (float)(a >> 1 & 1), (float)(a >> 2 & 1)), q = v3((float)(b & 1), (float)(b >> 1 & 1), (float)(b >> 2 & 1));
            s = add(s, lerp(p, q, v[a] / (v[a] - v[b])));
            k += 1.f;
        }
        AT(point, IX(x, y, z)) = (uint32_t)pos->n;
        V3 at = v3(lo.c[0] + (float)x * cell, lo.c[1] + (float)y * cell, lo.c[2] + (float)z * cell);
        PUSH(m, *pos, add(at, mul(s, cell / k)));
    }
    for (size_t z = 1; z + 1 < n[2]; z++) for (size_t y = 1; y + 1 < n[1]; y++) for (size_t x = 1; x + 1 < n[0]; x++) {
        bool a = AT(grid, IX(x, y, z)) < 0.f;
        bool b[3] = {AT(grid, IX(x + 1, y, z)) < 0.f, AT(grid, IX(x, y + 1, z)) < 0.f, AT(grid, IX(x, y, z + 1)) < 0.f};
        size_t c[3][4] = {{IX(x, y - 1, z - 1), IX(x, y, z - 1), IX(x, y, z), IX(x, y - 1, z)}, {IX(x - 1, y, z - 1), IX(x - 1, y, z), IX(x, y, z), IX(x, y, z - 1)}, {IX(x - 1, y - 1, z), IX(x, y - 1, z), IX(x, y, z), IX(x - 1, y, z)}};
        for (int k = 0; k < 3; k++) if (a != b[k]) {
            Quad4 q;
            for (int i = 0; i < 4; i++) q.v[a ? i : 3 - i] = AT(point, c[k][i]);
            PUSH(m, *quads, q);
        }
    }
    #undef IX
}

Why cloth_outer(Mem *m, D3 lo, D3 hi, double step, bool cut, const OuterAsk *ask, unsigned threads, D3s *at, Quad4s *quads) {
    Filled f = {.ask = ask, .lo = lo, .step = step};
    double all = 1.;
    for (int k = 0; k < 3; k++) { f.n[k] = place(ceil((hi.c[k] - lo.c[k]) / step)) + 1; all *= (double)f.n[k]; }
    if (all > 12e6) return cloth_why(m, "a step of %s m is too small for a garment on something %.1f m tall", solid_real(m, step), hi.c[2] - lo.c[2]);
    const size_t *n = f.n;
    Mem s;
    mem_open(&s);
    SIZED(&s, f.grid, n[0] * n[1] * n[2]);
    share(f.grid.n, 4096, threads, fill_grid, &f);
    Flags out = {0};
    LIST(size_t, Todo);
    Todo todo = {0};
    ZEROED(&s, out, f.grid.n);
    for (size_t i = 0; i < out.n; i++) {
        size_t x = i % n[0], y = i / n[0] % n[1];
        bool side = x == 0 || x == n[0] - 1, end = y == 0 || y == n[1] - 1;
        if (cut ? side && end && AT(f.grid, i) > 0.f : side || end) { AT(out, i) = 1; PUSH(&s, todo, i); }
    }
    while (todo.n) {
        size_t i = AT(todo, todo.n - 1), x = i % n[0], y = i / n[0] % n[1], z = i / n[0] / n[1], to[6], many = 0;
        todo.n--;
        if (x > 0) to[many++] = i - 1;
        if (x + 1 < n[0]) to[many++] = i + 1;
        if (y > 0) to[many++] = i - n[0];
        if (y + 1 < n[1]) to[many++] = i + n[0];
        if (z > 0) to[many++] = i - n[0] * n[1];
        if (z + 1 < n[2]) to[many++] = i + n[0] * n[1];
        for (size_t k = 0; k < many; k++) {
            size_t j = SPOT(to, k);
            if (AT(out, j) || !(AT(f.grid, j) > 0.f)) continue;
            if (ask->shut && AT(f.grid, i) + AT(f.grid, j) < (float)step && ask->shut(ask->of, grid_place(&f, i), grid_place(&f, j))) continue;
            AT(out, j) = 1;
            PUSH(&s, todo, j);
        }
    }
    for (size_t i = 0; i < out.n; i++) if (!AT(out, i)) AT(f.grid, i) = -mostf(fabsf(AT(f.grid, i)), 1e-5f);
    // What is cut open once inside and outside are told apart: before, it would let the outside in.
    if (ask->then) share(f.grid.n, 4096, threads, then_grid, &f);
    V3s pos = {0};
    Quad4s q = {0};
    net(&s, f.grid, n, narrow(lo), (float)step, &pos, &q);
    // The pieces worth keeping: those of a fiftieth of the largest or more.
    Ids up = count_up(&s, pos.n), size = {0}, to = {0};
    for (size_t i = 0; i < q.n; i++) for (int k = 1; k < 4; k++) join(up, AT(q, i).v[0], AT(q, i).v[k]);
    ZEROED(&s, size, pos.n);
    size_t largest = 0;
    for (size_t i = 0; i < q.n; i++) AT(size, root(up, AT(q, i).v[0]))++;
    for (size_t i = 0; i < size.n; i++) if (AT(size, i) > largest) largest = AT(size, i);
    SIZED(&s, to, pos.n);
    FILL(to, UINT32_MAX);
    at->n = quads->n = 0;
    for (size_t i = 0; i < q.n; i++) {
        Quad4 v = AT(q, i);
        if ((size_t)AT(size, root(up, v.v[0])) * 50 < largest) continue;
        for (int k = 0; k < 4; k++) {
            uint32_t *w = &AT(to, v.v[k]);
            if (*w == UINT32_MAX) { *w = (uint32_t)at->n; PUSH(m, *at, wide(AT(pos, v.v[k]))); }
            v.v[k] = *w;
        }
        PUSH(m, *quads, v);
    }
    mem_close(&s);
    return NULL;
}

// ------------------------------------------------------------------ smoothing

/// What each has next to it, in the order it was met.
typedef struct { Ids from, v; } Beside;
static Beside beside_of(Mem *m, size_t n, Edges e, Flags take) {
    Beside b = {0};
    ZEROED(m, b.from, n + 1);
    for (size_t i = 0; i < e.n; i++) if (AT(take, i)) for (int k = 0; k < 2; k++) AT(b.from, AT(e, i).v[k] + 1)++;
    for (size_t i = 0; i < n; i++) AT(b.from, i + 1) += AT(b.from, i);
    Ids put = COPY_OF(m, b.from);
    SIZED(m, b.v, AT(b.from, n));
    for (size_t i = 0; i < e.n; i++) if (AT(take, i)) for (int k = 0; k < 2; k++) AT(b.v, AT(put, AT(e, i).v[k])++) = AT(e, i).v[1 - k];
    return b;
}
static uint32_t many_beside(const Beside *b, size_t v) { return AT(b->from, v + 1) - AT(b->from, v); }

typedef struct { D3s was, at; const Beside *near, *rim; Reals much; const ClothWall *wall; double off; Flags border; } Smooth;
static void to_middle(void *of, size_t from, size_t to) {
    const Smooth *s = of;
    D3 *at = SPAN(s->at, from, to - from);
    for (size_t v = from; v < to; v++) {
        D3 p = AT(s->was, v), sum = d3(0., 0., 0.);
        uint32_t rim = many_beside(s->rim, v), n = rim ? rim : many_beside(s->near, v);
        const Beside *b = rim ? s->rim : s->near;
        if (!n || (rim && rim != 2)) { at[v - from] = p; continue; }
        const uint32_t *next = SPAN(b->v, AT(b->from, v), n);
        for (uint32_t i = 0; i < n; i++) sum = dadd(sum, AT(s->was, next[i]));
        double k = 0.5 * AT(s->much, v);
        at[v - from] = dadd(dmul(p, 1. - k), dmul(dmul(sum, 1. / (double)n), k));
    }
}
static void off_wall(void *of, size_t from, size_t to) {
    const Smooth *s = of;
    D3 *at = SPAN(s->at, from, to - from), q, n;
    double d;
    for (size_t v = from; v < to; v++) if (!AT(s->border, v) && cloth_wall_look(s->wall, at[v - from], (float)s->off + 0.03f, &d, &q, &n) && d < s->off) at[v - from] = dadd(at[v - from], dmul(n, s->off - d));
}

/// Points moved to the middle of those round them, and out of the body. An edge, and a seam between two pieces, moves only along itself.
void garb_relax(Mem *mem, Shell *s, const ClothWall *wall, double off, size_t times, const Ids *piece, const ClothGaps *gaps) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    SideList e = cloth_sides_of(m, s->tris);
    size_t n = s->at.n;
    Reals was = {0}, much = {0};
    Flags border = {0}, along = {0}, across = {0};
    ZEROED(m, border, n);
    for (size_t v = 0; v < n; v++) { if (gaps->has_legs) PUSH(m, was, AT(s->at, v).c[0] - gaps->legs.x); PUSH(m, much, cloth_gaps_loose(gaps, AT(s->at, v))); }
    for (size_t i = 0; i < e.ends.n; i++) {
        uint32_t from = AT(e.from, i), many = AT(e.from, i + 1) - from;
        bool seam = many == 2 && piece && AT(*piece, AT(e.faces, from)) != AT(*piece, AT(e.faces, from + 1)), rim = many == 1 || seam;
        PUSH(m, along, rim);
        PUSH(m, across, !rim);
        if (many == 1) for (int k = 0; k < 2; k++) AT(border, AT(e.ends, i).v[k]) = 1;
    }
    Beside near = beside_of(m, n, e.ends, across), rim = beside_of(m, n, e.ends, along);
    Smooth o = {.was = COPY_OF(m, s->at), .at = s->at, .near = &near, .rim = &rim, .much = much, .wall = wall, .off = off, .border = border};
    for (size_t i = 0; i < times; i++) {
        copy(o.was.p, o.at.p, n * sizeof *o.at.p);
        share(n, 512, s->threads, to_middle, &o);
        if (i % 4 == 3 || i + 1 == times) {
            share(n, 256, s->threads, off_wall, &o);
            if (gaps->has_legs) for (size_t v = 0; v < n; v++) cloth_side(&gaps->legs, &AT(s->at, v), AT(was, v), 0.003);
        }
    }
    (void)mem;
    mem_close(&own);
}

// ------------------------------------------------------------------ rings and planes

static bool crosses(Reals of, Tri t) { bool a = AT(of, t.v[0]) > 0., b = AT(of, t.v[1]) > 0., c = AT(of, t.v[2]) > 0.; return a != b || b != c; }

/// The triangles a plane passes, those of the ring nearest `at` only. False: it passes none.
static bool ring_of(Mem *m, const Shell *s, Reals of, D3 at, const SideList *e, Flags *out) {
    Ids up = count_up(m, s->tris.n), box = {0};
    for (size_t i = 0; i < e->ends.n; i++) {
        Edge v = AT(e->ends, i);
        uint32_t from = AT(e->from, i);
        if ((AT(of, v.v[0]) > 0.) != (AT(of, v.v[1]) > 0.) && AT(e->from, i + 1) - from == 2) join(up, AT(e->faces, from), AT(e->faces, from + 1));
    }
    // The middle of each ring by its box: points are not spread evenly round it.
    typedef struct { D3 lo, hi; uint32_t of; } Round;
    LIST(Round, Rounds);
    Rounds all = {0};
    SIZED(m, box, s->tris.n);
    FILL(box, NOT_ONE);
    for (size_t t = 0; t < s->tris.n; t++) if (crosses(of, AT(s->tris, t))) {
        uint32_t r = root(up, (uint32_t)t), *b = &AT(box, r);
        if (*b == NOT_ONE) { *b = (uint32_t)all.n; PUSH(m, all, (Round){d3(MOST, MOST, MOST), d3(-MOST, -MOST, -MOST), r}); }
        Round *o = &AT(all, *b);
        for (int k = 0; k < 3; k++) { D3 p = AT(s->at, AT(s->tris, t).v[k]); o->lo = dleast(o->lo, p); o->hi = dmost(o->hi, p); }
    }
    if (!all.n) return false;
    uint32_t first = 0;
    double best = 0.;
    for (size_t i = 0; i < all.n; i++) {
        Round o = AT(all, i);
        double d = dlen(dsub(dmul(dadd(o.lo, o.hi), 0.5), at));
        int c = i ? order64(d, best) : -1;
        if (c < 0 || (c == 0 && o.of < first)) { best = d; first = o.of; }
    }
    SIZED(m, *out, s->tris.n);
    for (size_t t = 0; t < s->tris.n; t++) AT(*out, t) = crosses(of, AT(s->tris, t)) && root(up, (uint32_t)t) == first;
    return true;
}
static Reals past_plane(Mem *m, const Shell *s, const CutRing *r) {
    Reals of = {0};
    SIZED(m, of, s->at.n);
    for (size_t v = 0; v < s->at.n; v++) AT(of, v) = ddot(dsub(AT(s->at, v), r->at), r->way);
    return of;
}

/// How far it is round where a plane meets the shell nearest `r->at`, and the middle of that. `e`: the shell's sides.
static bool way_round(const Shell *s, const CutRing *r, const SideList *e, double *round_, D3 *mid) {
    Mem own;
    mem_open(&own);
    Reals of = past_plane(&own, s, r);
    Flags ring = {0};
    bool any = ring_of(&own, s, of, r->at, e, &ring);
    double long_ = 0.;
    D3 middle = d3(0., 0., 0.);
    if (any) for (size_t t = 0; t < s->tris.n; t++) if (AT(ring, t)) {
        D3 on[3];
        int n = 0;
        for (int k = 0; k < 3; k++) {
            uint32_t a = AT(s->tris, t).v[k], b = AT(s->tris, t).v[(k + 1) % 3];
            if ((AT(of, a) > 0.) == (AT(of, b) > 0.)) continue;
            double x = AT(of, a) / (AT(of, a) - AT(of, b));
            on[n++] = dadd(dmul(AT(s->at, a), 1. - x), dmul(AT(s->at, b), x));
        }
        if (n != 2) continue;
        double l = dlen(dsub(on[0], on[1]));
        long_ += l;
        middle = dadd(middle, dmul(dadd(on[0], on[1]), l / 2.));
    }
    mem_close(&own);
    if (!any || !(long_ > 0.)) return false;
    *round_ = long_;
    *mid = dmul(middle, 1. / long_);
    return true;
}

/// The point between `a` and `b` where `of` is zero, made once for both sides of an edge.
static uint32_t between(Mem *m, Shell *s, Reals of, Book *new, uint32_t a, uint32_t b) {
    uint32_t *v = book_at(new, side_key(a, b));
    if (*v != NOT_ONE) return *v;
    *v = (uint32_t)s->at.n;
    double k = AT(of, a) / (AT(of, a) - AT(of, b));
    D3 p = dadd(dmul(AT(s->at, a), 1. - k), dmul(AT(s->at, b), k));
    const char *x = AT(s->rim, a), *y = AT(s->rim, b);
    PUSH(m, s->at, p);
    PUSH(m, s->rim, x && named(x, y) ? x : NULL);
    return *v;
}

/// Triangles split along where `of` is zero, those of `only`. Points near it go onto it first, so no slivers are left. `keep` follows the
/// triangles; `of` grows with the points.
static void divide(Mem *m, Shell *s, Reals *of, Flags only, Ids *keep) {
    Mem own;
    mem_open(&own);
    Reals near = {0};
    Ids to = {0};
    size_t n = s->at.n;
    SIZED(&own, near, n);
    SIZED(&own, to, n);
    FILL(to, NOT_ONE);
    for (size_t t = 0; t < s->tris.n; t++) if (AT(only, t)) for (int k = 0; k < 3; k++) {
        uint32_t x = AT(s->tris, t).v[k], y = AT(s->tris, t).v[(k + 1) % 3], a = low_of(x, y), b = high_of(x, y);
        double p = AT(*of, a), q = AT(*of, b);
        if (!(p * q < 0.)) continue;
        double u = p / (p - q);
        for (int i = 0; i < 2; i++) {
            uint32_t v = i ? b : a, w = i ? a : b;
            double by = i ? 1. - u : u;
            if (by < 0.36 && (AT(to, v) == NOT_ONE || by < AT(near, v) || (by == AT(near, v) && w < AT(to, v)))) { AT(to, v) = w; AT(near, v) = by; }
        }
    }
    D3s was = COPY_OF(&own, s->at);
    for (size_t v = 0; v < n; v++) {
        uint32_t w = AT(to, v);
        if (w == NOT_ONE || (AT(s->rim, v) && !AT(s->rim, w))) continue;
        AT(s->at, v) = dadd(dmul(AT(was, v), 1. - AT(near, v)), dmul(AT(was, w), AT(near, v)));
        AT(*of, v) = 0.;
    }
    Book new = book_of(&own, 64);
    Tris old = s->tris;
    Ids kept = *keep;
    s->tris = (Tris){0};
    *keep = (Ids){0};
    #define PUT(a, b, c) do { PUSH(m, s->tris, (Tri){{a, b, c}}); PUSH(m, *keep, AT(kept, i)); } while (0)
    for (size_t i = 0; i < old.n; i++) {
        Tri t = AT(old, i);
        double x[3];
        bool under = false, over = false;
        for (int k = 0; k < 3; k++) { x[k] = AT(*of, t.v[k]); under |= x[k] < 0.; over |= x[k] > 0.; }
        if (!AT(only, i) || !under || !over) { PUT(t.v[0], t.v[1], t.v[2]); continue; }
        int z = 0;
        while (z < 3 && x[z] != 0.) z++;
        if (z < 3) {
            uint32_t a = t.v[z], b = t.v[(z + 1) % 3], c = t.v[(z + 2) % 3], d = between(m, s, *of, &new, b, c);
            PUT(a, b, d);
            PUT(a, d, c);
        } else {
            // One corner alone on its side.
            z = 0;
            for (int k = 0; k < 3; k++) if (x[k] * x[(k + 1) % 3] < 0. && x[k] * x[(k + 2) % 3] < 0.) { z = k; break; }
            uint32_t a = t.v[z], b = t.v[(z + 1) % 3], c = t.v[(z + 2) % 3], d = between(m, s, *of, &new, a, b), e = between(m, s, *of, &new, a, c);
            PUT(a, d, e);
            PUT(d, b, c);
            PUT(d, c, e);
        }
    }
    #undef PUT
    // One beside them that was left whole has a point on its side now: cut there too, or there is a slit.
    for (int turn = 0; turn < 3; turn++) {
        size_t many = s->tris.n;
        for (size_t i = 0; i < many; i++) {
            Tri *t = &AT(s->tris, i);
            for (int k = 0; k < 3; k++) {
                uint32_t v = book_has(&new, side_key(t->v[k], t->v[(k + 1) % 3]));
                if (v == NOT_ONE) continue;
                Tri more = {{v, t->v[(k + 1) % 3], t->v[(k + 2) % 3]}};
                uint32_t own_ = AT(*keep, i);
                t->v[(k + 1) % 3] = v;
                PUSH(m, s->tris, more);
                PUSH(m, *keep, own_);
                break;
            }
        }
        if (s->tris.n == many) break;
    }
    while (of->n < s->at.n) PUSH(m, *of, 0.);
    mem_close(&own);
}

/// Whether what of a triangle is furthest from the plane is past it.
static bool is_up(Reals of, Tri t) { double a = 0.; for (int k = 0; k < 3; k++) { double b = AT(of, t.v[k]); if (fabs(b) > fabs(a)) a = b; } return a > 0.; }

/// Split at the plane of a ring; for each triangle whether it is past it, all the way on, and for each point whether it is on the ring.
Why garb_past(Mem *mem, Shell *s, const CutRing *c, Ids *piece, Flags *past, Flags *on) {
    // Torn no higher than leaves most of it: a third of the way to where it is held.
    bool hem = named(c->name, "hem"), low = false;
    double round_ = 0.;
    D3 mid = d3(0., 0., 0.);
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    SideList e = cloth_sides_of(m, s->tris);
    if (s->torn > 0. && (hem || named(c->name, "cuff"))) low = way_round(s, c, &e, &round_, &mid);
    D3 y = dunit(dcross(c->way, fabs(dunit(c->way).c[0]) < 0.8 ? d3(1., 0., 0.) : d3(0., 1., 0.))), x = dunit(dcross(y, c->way));
    Reals of = {0};
    for (size_t v = 0; v < s->at.n; v++) {
        D3 p = AT(s->at, v);
        double tail = 0., rags = 0.;
        if (hem && s->tails > 0.) {
            double a = p.c[0] - c->at.c[0], b = (p.c[1] - c->at.c[1]) * 1.4, r = a / most(hypot(a, b), 1e-6), r2 = r * r;
            tail = s->tails * (r2 * r2 - 0.4);
        }
        if (low) { D3 d = dsub(p, mid); rags = s->torn * least(0.05 + 0.05 * round_, 0.16) * ragged(atan2(ddot(d, y), ddot(d, x)) / TAU, round_, s->seed); }
        PUSH(mem, of, ddot(dsub(p, c->at), c->way) + tail + rags);       // it grows with the points, in `divide`, which is given `mem`
    }
    Flags ring = {0};
    if (!ring_of(m, s, of, c->at, &e, &ring)) {
        double lo = MOST, hi = -MOST;
        for (size_t v = 0; v < s->at.n; v++) { lo = least(lo, AT(s->at, v).c[2]); hi = most(hi, AT(s->at, v).c[2]); }
        mem_close(&own);
        return cloth_why(mem, "the %s cut at (%.2f, %.2f, %.2f) meets nothing of the garment, which is from %.2f to %.2f high there", c->name, c->at.c[0], c->at.c[1], c->at.c[2], lo, hi);
    }
    Ids both = {0};
    for (size_t t = 0; t < s->tris.n; t++) PUSH(mem, both, AT(*piece, t) << 1 | AT(ring, t));
    divide(mem, s, &of, ring, &both);
    // From the triangles past it, on over every edge but the ring's own. A point put on the ring takes triangles in that the plane did not pass.
    size_t n = s->tris.n;
    on->n = past->n = piece->n = 0;
    ZEROED(mem, *on, s->at.n);
    ZEROED(mem, *past, n);
    for (size_t t = 0; t < n; t++) {
        PUSH(mem, *piece, AT(both, t) >> 1);
        if (AT(both, t) & 1) for (int k = 0; k < 3; k++) if (AT(of, AT(s->tris, t).v[k]) == 0.) AT(*on, AT(s->tris, t).v[k]) = 1;
    }
    e = cloth_sides_of(m, s->tris);
    Edges next = {0};
    Flags take = {0};
    for (size_t i = 0; i < e.ends.n; i++) {
        uint32_t from = AT(e.from, i);
        if (AT(e.from, i + 1) - from != 2) continue;
        uint32_t a = AT(e.faces, from), b = AT(e.faces, from + 1);
        if (AT(*on, AT(e.ends, i).v[0]) && AT(*on, AT(e.ends, i).v[1]) && is_up(of, AT(s->tris, a)) != is_up(of, AT(s->tris, b))) continue;
        PUSH(m, next, (Edge){{a, b}});
        PUSH(m, take, 1);
    }
    Beside near = beside_of(m, n, next, take);
    Ids todo = {0};
    for (size_t t = 0; t < n; t++) if ((AT(both, t) & 1) && is_up(of, AT(s->tris, t))) { PUSH(m, todo, (uint32_t)t); AT(*past, t) = 1; }
    while (todo.n) {
        uint32_t t = AT(todo, todo.n - 1);
        todo.n--;
        for (uint32_t i = AT(near.from, t); i < AT(near.from, t + 1); i++) { uint32_t v = AT(near.v, i); if (!AT(*past, v)) { AT(*past, v) = 1; PUSH(m, todo, v); } }
    }
    bool joined = false;
    for (size_t t = 0; t < n && !joined; t++) joined = (AT(both, t) & 1) && AT(*past, t) && !is_up(of, AT(s->tris, t));
    mem_close(&own);
    if (joined) return cloth_why(mem, "the %s cut at (%.2f, %.2f, %.2f) does not go all the way round: what is past it is joined to the rest some other way. Do the hands touch the body, or the legs each other? Move the cut, or use a smaller step", c->name, c->at.c[0], c->at.c[1], c->at.c[2]);
    return NULL;
}

// ------------------------------------------------------------------ where a neckline and a sleeve's seam go

/// How far along `axis` from `r->at` the ring nearest it goes.
static double highest(const Shell *s, const CutRing *r, D3 axis, const SideList *e) {
    Mem own;
    mem_open(&own);
    Reals of = past_plane(&own, s, r);
    Flags ring = {0};
    double top = -MOST;
    if (ring_of(&own, s, of, r->at, e, &ring)) for (size_t t = 0; t < s->tris.n; t++) if (AT(ring, t)) for (int k = 0; k < 3; k++) top = most(top, ddot(dsub(AT(s->at, AT(s->tris, t).v[k]), r->at), axis));
    mem_close(&own);
    return top;
}
static double top_near(const ClothWall *wall, const CutRing *c, D3 axis, double off) {
    Tri3s t = cloth_wall_tris(wall);
    double top = -MOST;
    for (size_t i = 0; i < t.n; i++) for (int k = 0; k < 3; k++) {
        D3 d = dsub(wide(AT(t, i).p[k]), c->at);
        double h = ddot(d, axis);
        if (dlen(dsub(d, dmul(axis, h))) < off) top = most(top, h);
    }
    return top;
}
static CutRing neck_at(const CutRing *c, double t, D3 way) { return (CutRing){"neck", dadd(c->at, dmul(c->way, t)), way, {{0., 0., 0.}}}; }

/// Where a neckline goes: at the foot of the neck, where it begins to widen into the shoulders, lower in front; `up` it from there, a share of
/// the neck, or below it. On a body that ends before its head does, no higher than where it ends.
Why garb_neck(Mem *m, const Shell *s, const CutRing *c, double up, ClothWall *wall, double broad, double ease, CutRing *out) {
    // `c->way` is the whole neck here, from its lowest bone to the head.
    double long_ = dlen(c->way);
    D3 axis = dunit(c->way);
    // A head is well past the bone at its foot; a neck cut off is not.
    bool whole_ = top_near(wall, c, axis, broad * 0.3) >= long_ + broad * 0.3;
    // Not of the shoulders beside it.
    double top = top_near(wall, c, axis, broad * 0.1);
    const ClothRings *ends = cloth_wall_ends(wall);
    const D3s *rim = NULL;
    double near = 0.;
    if (!whole_) for (size_t i = 0; i < ends->n; i++) {
        double d = dlen(dsub(middle_of(AT(*ends, i)), c->at));
        if (d < broad && (!rim || order64(d, near) < 0)) { rim = &AT(*ends, i); near = d; }
    }
    // Lower in front, or as an open end already is.
    double lean = 0.5 - 0.4 * within(up, 0., 1.);
    if (rim) {
        D3 mid = middle_of(*rim);
        double a = 0., b = 1e-9;
        for (size_t i = 0; i < rim->n; i++) { D3 d = dsub(AT(*rim, i), mid); a += d.c[1] * d.c[2]; b += d.c[1] * d.c[1]; }
        lean = within(a / b, 0., 0.5);
    }
    D3 way = dunit(d3(0., -lean, 1.));
    double along = ddot(c->way, way), end = MOST;
    // Under all of an open end; of a closed one, not over it.
    if (rim && along > 0.) {
        double x = MOST;
        for (size_t i = 0; i < rim->n; i++) x = least(x, ddot(dsub(AT(*rim, i), c->at), way));
        end = x / along - 0.004 / long_;
    }
    int from = -10;
    if (!whole_) { double x = most(floor(least(top / long_, end) / 0.05), -40.); int i = (int)within(x, -40., 1e6) - 12; if (i < from) from = i; }
    typedef struct { double t, l; } At;
    LIST(At, Ats_);
    Ats_ round_ = {0};
    Mem own;
    mem_open(&own);
    SideList e = cloth_sides_of(&own, s->tris);
    for (int i = from; i <= 21; i++) {
        double t = i <= 20 ? i * 0.05 : end, l;
        if (i <= 20 ? !(t < end) : !(end < 1.)) continue;
        CutRing r = neck_at(c, t, way);
        D3 mid;
        if (!way_round(s, &r, &e, &l, &mid)) continue;
        if (!whole_ && !(l > broad * 0.6 && (rim || highest(s, &r, axis, &e) + t * long_ < top - ease - 0.005))) continue;
        PUSH(&own, round_, (At){t, l});
    }
    double low = MOST;
    for (size_t i = 0; i < round_.n; i++) low = least(low, AT(round_, i).l);
    size_t thin = 0;
    while (thin < round_.n && !(AT(round_, thin).l <= low * 1.001)) thin++;
    if (thin == round_.n) {
        mem_close(&own);
        bool ends_ = top > -long_ * 2.;
        D3 p = ends_ ? dadd(c->at, dmul(axis, top - 0.02)) : c->at;
        return cloth_why(m, "there is no neck to cut a neckline at: %s at (%.2f, %.2f, %.2f). Say where the garment ends there, a point inside the body and the way out: cuts=[(\"neck\", (x, y, z), (0, -0.3, 1))]; its other ends stay as they are",
            ends_ ? "this body ends" : "nothing of this body is by the foot of its neck,", p.c[0], p.c[1], p.c[2]);
    }
    double foot = 0., last = AT(round_, round_.n - 1).t;
    for (size_t i = thin + 1; i-- > 0 && AT(round_, i).l < low * 1.35;) foot = AT(round_, i).t;
    mem_close(&own);
    // Nothing of the neck is left where it is as wide as the shoulders: the garment ends where the body does.
    if (!whole_ && low > broad * 1.5) foot = last;
    *out = neck_at(c, whole_ ? foot + up : least(foot + up, last), way);
    return NULL;
}

static size_t nearest_tri(const Shell *s, D3 to) {
    size_t best = NO_BONE;
    double d = 0.;
    for (size_t t = 0; t < s->tris.n; t++) { double l = dlen(dsub(garb_centre(s, t), to)); if (!t || order64(l, d) < 0) { best = t; d = l; } }
    return best;
}

/// Where a tailor sets a sleeve in: of the planes over the shoulder the one whose way round is shortest, for that one goes through the armpit
/// and not through the chest or the arm. The `elbow` is past it, and less than half of the garment.
Why garb_shoulder(Mem *m, const Shell *s, const CutRing *c, D3 elbow, CutRing *out) {
    size_t first = nearest_tri(s, elbow);
    D3 arm = first == NO_BONE ? elbow : garb_centre(s, first), mid;
    bool any = false;
    double best = 0.;
    Mem own;
    mem_open(&own);
    SideList e = cloth_sides_of(&own, s->tris);
    for (int far = 0; far < 4; far++) for (int turn = -8; turn <= 5; turn++) {
        double a = turn * dto_radians(5.), round_;
        CutRing r = {cloth_SHOULDER, dadd(dadd(c->at, dmul(c->way, far * 0.012)), d3(0., 0., 0.04)), d3(c->way.c[0] * cos(a), 0., sin(a)), {{0., 0., 0.}}};
        if (!way_round(s, &r, &e, &round_, &mid)) continue;
        double long_ = round_ + far * 0.03;
        if (any && !(long_ < best)) continue;
        Mem try;
        mem_open(&try);
        Shell trial = garb_copy(&try, s);
        trial.tails = trial.torn = 0.;
        Ids piece = {0};
        ZEROED(&try, piece, s->tris.n);
        Flags past = {0}, on = {0};
        if (!garb_past(&try, &trial, &r, &piece, &past, &on)) {
            size_t t = nearest_tri(&trial, arm), many = 0;
            for (size_t i = 0; i < past.n; i++) many += AT(past, i);
            if (t != NO_BONE && AT(past, t) && many * 2 < past.n) { any = true; best = long_; *out = r; }
        }
        mem_close(&try);
    }
    mem_close(&own);
    return any ? NULL : cloth_why(m, "no way was found round the shoulder at (%.2f, %.2f, %.2f): the arm and the chest are one there. What was put on the arm before it, a plate or a sleeve, may join them: put this on first. Or the arms touch the body: hold them further out, or a smaller step=", c->at.c[0], c->at.c[1], c->at.c[2]);
}

// ------------------------------------------------------------------ cutting

static void keep_tris(Shell *s, Flags out) {
    size_t n = 0;
    for (size_t t = 0; t < s->tris.n; t++) if (!AT(out, t)) { AT(s->tris, n) = AT(s->tris, t); n++; }
    s->tris.n = n;
}
/// Without the scraps a cut leaves where the shell lay in a fold there: a few triangles joined to the rest along an edge that two others share.
static void flaps(Shell *s) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    SideList e = cloth_sides_of(m, s->tris);
    Ids odd = {0};
    Edges two = {0};
    Flags take = {0}, out = {0};
    for (size_t i = 0; i < e.ends.n; i++) {
        uint32_t from = AT(e.from, i), to = AT(e.from, i + 1);
        if (to - from > 2) for (uint32_t k = from; k < to; k++) PUSH(m, odd, AT(e.faces, k));
        if (to - from == 2) { PUSH(m, two, (Edge){{AT(e.faces, from), AT(e.faces, from + 1)}}); PUSH(m, take, 1); }
    }
    if (odd.n) {
        Beside near = beside_of(m, s->tris.n, two, take);
        ZEROED(m, out, s->tris.n);
        Ids piece = {0};
        for (size_t o = 0; o < odd.n; o++) {
            piece.n = 0;
            PUSH(m, piece, AT(odd, o));
            for (size_t i = 0; i < piece.n && piece.n <= 60; i++) {
                uint32_t t = AT(piece, i);
                for (uint32_t k = AT(near.from, t); k < AT(near.from, t + 1); k++) {
                    bool has = false;
                    for (size_t j = 0; j < piece.n && !has; j++) has = AT(piece, j) == AT(near.v, k);
                    if (!has) PUSH(m, piece, AT(near.v, k));
                }
            }
            if (piece.n <= 60) for (size_t i = 0; i < piece.n; i++) AT(out, AT(piece, i)) = 1;
        }
        keep_tris(s, out);
    }
    mem_close(&own);
}

Why garb_cut(Mem *m, Shell *s, const CutRing *c) {
    // Where the plane grazes a fold or a point of the shell, one a thread's breadth beside it goes round clean.
    static const double BY[6] = {0.0008, -0.0008, 0.0017, -0.0017, 0.003, -0.003};
    Mem own;
    mem_open(&own);
    Shell was = garb_copy(&own, s);
    Ids piece = {0};
    Flags past = {0}, on = {0};
    ZEROED(m, piece, s->tris.n);
    Why why = garb_past(m, s, c, &piece, &past, &on);
    for (int i = 0; i < 6 && why; i++) {
        *s = garb_copy(m, &was);
        CutRing beside = *c;
        beside.at = dadd(c->at, dmul(dunit(c->way), BY[i]));
        piece = (Ids){0};
        ZEROED(m, piece, s->tris.n);
        if (!garb_past(m, s, &beside, &piece, &past, &on)) why = NULL;
    }
    mem_close(&own);
    if (why) return why;
    for (size_t v = 0; v < on.n; v++) if (AT(on, v) && !AT(s->rim, v)) AT(s->rim, v) = c->name;
    keep_tris(s, past);
    if (!s->tris.n) return cloth_why(m, "the %s cut leaves nothing: its way is the side that goes, turn it round", c->name);
    flaps(s);
    return NULL;
}

/// Only the piece with the most triangles: a hand's shell past a cut cuff is none of it.
void garb_largest(Mem *m, Shell *s) {
    Ids up = count_up(m, s->at.n), size = {0};
    for (size_t t = 0; t < s->tris.n; t++) for (int k = 1; k < 3; k++) join(up, AT(s->tris, t).v[0], AT(s->tris, t).v[k]);
    ZEROED(m, size, s->at.n);
    for (size_t t = 0; t < s->tris.n; t++) AT(size, root(up, AT(s->tris, t).v[0]))++;
    uint32_t largest = 0;
    for (size_t i = 0; i < size.n; i++) if (AT(size, i) > AT(size, largest)) largest = (uint32_t)i;
    Flags out = {0};
    for (size_t t = 0; t < s->tris.n; t++) PUSH(m, out, root(up, AT(s->tris, t).v[0]) != largest);
    keep_tris(s, out);
}

/// The points in use, in the order they are used.
void garb_compact(Mem *m, Shell *s) {
    Ids to = {0};
    D3s at = {0};
    RimNames rim = {0};
    SIZED(m, to, s->at.n);
    FILL(to, NOT_ONE);
    for (size_t t = 0; t < s->tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t *v = &AT(s->tris, t).v[k];
        if (AT(to, *v) == NOT_ONE) { AT(to, *v) = (uint32_t)at.n; PUSH(m, at, AT(s->at, *v)); PUSH(m, rim, AT(s->rim, *v)); }
        *v = AT(to, *v);
    }
    s->at = at;
    s->rim = rim;
}

/// Split along where `of` is zero, in one piece or everywhere.
void garb_split(Mem *m, Shell *s, Reals of, Ids *piece, int64_t only) {
    Flags on = {0};
    for (size_t t = 0; t < piece->n; t++) PUSH(m, on, only < 0 || (int64_t)AT(*piece, t) == only);
    divide(m, s, &of, on, piece);
}

/// Where a neckline as wide as the shoulders is lowest, and halfway between its front and its back: above that there is a back and no front.
bool garb_bare(const Shell *s, double broad, double out[2]) {
    D3 lo = d3(MOST, MOST, MOST), hi = d3(-MOST, -MOST, -MOST);
    for (size_t v = 0; v < s->at.n; v++) if (named(AT(s->rim, v), "neck")) { lo = dleast(lo, AT(s->at, v)); hi = dmost(hi, AT(s->at, v)); }
    out[0] = lo.c[2];
    out[1] = (lo.c[1] + hi.c[1]) / 2.;
    return broad > 0. && hi.c[0] - lo.c[0] > broad * 0.75;
}

/// Where the side seam runs on a piece: at each height the middle of where it is widest; up to a neckline that is `bare`, between the front
/// and the back of that.
SideSeam garb_side(Mem *m, const Shell *s, Ids piece, uint32_t one, const double *bare) {
    double lo = MOST, hi = -MOST;
    for (size_t t = 0; t < s->tris.n; t++) if (AT(piece, t) == one) { double z = garb_centre(s, t).c[2]; lo = least(lo, z); hi = most(hi, z); }
    size_t n = place(ceil((hi - lo) / 0.03));
    if (n < 1) n = 1;
    typedef struct { double x[2], y[2]; } Ends;
    LIST(Ends, EndsList);
    EndsList ends = {0};
    for (size_t i = 0; i <= n; i++) PUSH(m, ends, (Ends){{MOST, -MOST}, {0., 0.}});
    for (size_t t = 0; t < s->tris.n; t++) if (AT(piece, t) == one) {
        D3 p = garb_centre(s, t);
        size_t i = place((p.c[2] - lo) / 0.03);
        Ends *e = &AT(ends, i < n ? i : n);
        if (p.c[0] < e->x[0]) { e->x[0] = p.c[0]; e->y[0] = p.c[1]; }
        if (p.c[0] > e->x[1]) { e->x[1] = p.c[0]; e->y[1] = p.c[1]; }
    }
    Reals y = {0};
    for (size_t i = 0; i <= n; i++) { Ends e = AT(ends, i); PUSH(m, y, e.x[0] < e.x[1] ? (e.y[0] + e.y[1]) / 2. : (double)NAN); }
    for (size_t i = 1; i < y.n; i++) if (AT(y, i) != AT(y, i)) AT(y, i) = AT(y, i - 1);
    for (size_t i = y.n - 1; i-- > 0;) if (AT(y, i) != AT(y, i)) AT(y, i) = AT(y, i + 1);
    Reals was = COPY_OF(m, y);
    for (int turn = 0; turn < 12; turn++) {
        copy(was.p, y.p, y.n * sizeof *y.p);
        for (size_t i = 0; i < y.n; i++) AT(y, i) = (AT(was, i ? i - 1 : 0) + 2. * AT(was, i) + AT(was, i + 1 < y.n ? i + 1 : y.n - 1)) / 4.;
    }
    if (bare) for (size_t i = 0; i < y.n; i++) AT(y, i) += (bare[1] - AT(y, i)) * within((lo + ((double)i + 0.5) * 0.03 - bare[0]) / 0.06 + 1., 0., 1.);
    return (SideSeam){lo, y};
}
double garb_side_at(const SideSeam *s, double z) {
    size_t n = s->y.n;
    double k = within((z - s->lo) / 0.03 - 0.5, 0., (double)(n - 1));
    size_t i = place(k) < n - 1 ? place(k) : n - 1, j = i + 1 < n ? i + 1 : n - 1;
    return AT(s->y, i) + (AT(s->y, j) - AT(s->y, i)) * (k - (double)i);
}

typedef struct { double l; uint32_t go, stay, faces; } Short;
static int by_length(const void *a, const void *b) {
    const Short *x = a, *y = b;
    int o = order64(x->l, y->l);
    return o ? o : x->go != y->go ? (x->go > y->go) - (x->go < y->go) : (x->stay > y->stay) - (x->stay < y->stay);
}
/// Which pieces a point is on: more than 256 there never are.
typedef struct { uint64_t c[4]; } PieceSet;
LIST(PieceSet, PieceSets);
LIST(Short, Shorts);
static int many_of(PieceSet a) { return __builtin_popcountll(a.c[0]) + __builtin_popcountll(a.c[1]) + __builtin_popcountll(a.c[2]) + __builtin_popcountll(a.c[3]); }
static bool within_set(PieceSet a, PieceSet b) { return !((a.c[0] & ~b.c[0]) | (a.c[1] & ~b.c[1]) | (a.c[2] & ~b.c[2]) | (a.c[3] & ~b.c[3])); }

/// Points too near each other made one, and holes a triangle wide closed: cutting leaves both, and a thread of no length never comes to rest.
void garb_tidy(Mem *mem, Shell *s, Ids *piece, double least_) {
    for (int turn = 0; turn < 12; turn++) {
        Mem own;
        mem_open(&own);
        Mem *m = &own;
        SideList e = cloth_sides_of(m, s->tris);
        // What a point must stay on: the edge of the garment, a seam, or neither.
        size_t n = s->at.n;
        Flags rank_ = {0}, kind = {0}, all = {0}, busy = {0};
        PieceSets pieces = {0};
        ZEROED(m, rank_, n);
        ZEROED(m, pieces, n);
        ZEROED(m, busy, n);
        for (size_t i = 0; i < e.ends.n; i++) {
            uint32_t from = AT(e.from, i), to = AT(e.from, i + 1);
            uint8_t k = to - from != 2 ? 2 : AT(*piece, AT(e.faces, from)) != AT(*piece, AT(e.faces, from + 1));
            PUSH(m, kind, k);
            PUSH(m, all, 1);
            for (int c = 0; c < 2; c++) {
                uint32_t v = AT(e.ends, i).v[c];
                if (k > AT(rank_, v)) AT(rank_, v) = k;
                for (uint32_t t = from; t < to; t++) { uint32_t p = AT(*piece, AT(e.faces, t)) & 255; AT(pieces, v).c[p >> 6] |= 1ull << (p & 63); }
            }
        }
        Beside near = beside_of(m, n, e.ends, all);
        Shorts short_ = {0};
        for (size_t i = 0; i < e.ends.n; i++) {
            uint32_t a = AT(e.ends, i).v[0], b = AT(e.ends, i).v[1];
            double l = dlen(dsub(AT(s->at, a), AT(s->at, b)));
            if (l >= least_) continue;
            // The one that goes is on no more than the one that stays, and slides along what it is on.
            uint8_t ra = AT(rank_, a), rb = AT(rank_, b);
            bool first = ra != rb ? ra < rb : many_of(AT(pieces, a)) <= many_of(AT(pieces, b));
            uint32_t go = first ? a : b, stay = first ? b : a;
            if (AT(rank_, go) == 0 || (AT(kind, i) == AT(rank_, go) && within_set(AT(pieces, go), AT(pieces, stay)))) PUSH(m, short_, (Short){l, go, stay, AT(e.from, i + 1) - AT(e.from, i)});
        }
        if (short_.n > 1) qsort(short_.p, short_.n, sizeof *short_.p, by_length);
        Ids to = count_up(m, n);
        bool any = false;
        for (size_t i = 0; i < short_.n; i++) {
            Short o = AT(short_, i);
            uint32_t v[2] = {o.go, o.stay};
            bool taken = AT(busy, o.go) || AT(busy, o.stay);
            for (int c = 0; c < 2 && !taken; c++) for (uint32_t k = AT(near.from, v[c]); k < AT(near.from, v[c] + 1) && !taken; k++) taken = AT(busy, AT(near.v, k));
            if (taken) continue;
            // Only where they share as many points as triangles, or the cloth would be pinched.
            uint32_t shared = 0;
            for (uint32_t k = AT(near.from, o.go); k < AT(near.from, o.go + 1); k++) for (uint32_t j = AT(near.from, o.stay); j < AT(near.from, o.stay + 1); j++) shared += AT(near.v, k) == AT(near.v, j);
            if (shared != o.faces) continue;
            for (int c = 0; c < 2; c++) { AT(busy, v[c]) = 1; for (uint32_t k = AT(near.from, v[c]); k < AT(near.from, v[c] + 1); k++) AT(busy, AT(near.v, k)) = 1; }
            AT(to, o.go) = o.stay;
            any = true;
        }
        if (any) {
            size_t k = 0;
            for (size_t t = 0; t < s->tris.n; t++) {
                Tri v = AT(s->tris, t);
                for (int c = 0; c < 3; c++) v.v[c] = AT(to, v.v[c]);
                if (v.v[0] == v.v[1] || v.v[1] == v.v[2] || v.v[2] == v.v[0]) continue;
                AT(s->tris, k) = v;
                AT(*piece, k) = AT(*piece, t);
                k++;
            }
            s->tris.n = piece->n = k;
        }
        mem_close(&own);
        if (!any) break;
    }
    ClothLines edges = cloth_borders(mem, s->tris, s->rim);
    for (size_t i = 0; i < edges.n; i++) {
        ClothLine l = AT(edges, i);
        if (!l.closed || l.v.n != 3) continue;
        uint32_t a = AT(l.v, 0), b = AT(l.v, 1);
        size_t of = 0;
        for (size_t t = 0; t < s->tris.n; t++) {
            Tri v = AT(s->tris, t);
            if ((v.v[0] == a || v.v[1] == a || v.v[2] == a) && (v.v[0] == b || v.v[1] == b || v.v[2] == b)) { of = t; break; }
        }
        uint32_t p = AT(*piece, of);
        PUSH(mem, s->tris, (Tri){{b, a, AT(l.v, 2)}});
        PUSH(mem, *piece, p);
    }
    garb_compact(mem, s);
}

typedef struct { D3s at, sewn; Reals side; double middle, wide_, far; } Aside;
static void draw_aside(void *of, size_t from, size_t to) {
    const Aside *a = of;
    for (size_t v = from; v < to; v++) {
        double s = AT(a->side, v), off = MOST;
        if (s == 0.) continue;
        D3 *p = &AT(a->at, v);
        double d = fabs(p->c[0] - a->middle);
        for (size_t i = 0; i < a->sewn.n; i++) off = least(off, dlen(dsub(AT(a->sewn, i), *p)));
        p->c[0] += s * a->wide_ / 2. * least(most(1. - d / a->far, 0.), off / most(off + d, 1e-9) * 1.2);
    }
}
/// The seam between two pieces undone, its edges drawn `wide_` apart.
void garb_open(Mem *m, Shell *s, D3 middle, double wide_, Ids piece, const uint32_t of[2]) {
    #define IN(p) ((p) == of[0] || (p) == of[1])
    size_t count = s->at.n;
    Flags on = {0}, sewn = {0};
    ZEROED(m, on, count);
    SideList e = cloth_sides_of(m, s->tris);
    for (size_t i = 0; i < e.ends.n; i++) {
        uint32_t from = AT(e.from, i);
        if (AT(e.from, i + 1) - from != 2) continue;
        uint32_t p = AT(piece, AT(e.faces, from)), q = AT(piece, AT(e.faces, from + 1));
        if ((p == of[0] && q == of[1]) || (p == of[1] && q == of[0])) for (int k = 0; k < 2; k++) AT(on, AT(e.ends, i).v[k]) = 1;
    }
    // A hood sewn on over it holds the two together there.
    for (size_t t = 0; t < s->tris.n; t++) if (!IN(AT(piece, t))) for (int k = 0; k < 3; k++) AT(on, AT(s->tris, t).v[k]) = 0;
    Ids twin = {0};
    SIZED(m, twin, count);
    FILL(twin, NOT_ONE);
    for (size_t v = 0; v < count; v++) if (AT(on, v)) {
        D3 p = AT(s->at, v);
        AT(twin, v) = (uint32_t)s->at.n;
        PUSH(m, s->at, p);
        PUSH(m, s->rim, "front");
        AT(s->rim, v) = "front";
    }
    for (size_t t = 0; t < s->tris.n; t++) if (AT(piece, t) == of[1]) for (int k = 0; k < 3; k++) { uint32_t *v = &AT(s->tris, t).v[k]; if (*v < count && AT(on, *v)) *v = AT(twin, *v); }
    // Drawn aside, less the further from the edge, and not at all where it is sewn to a sleeve or the back.
    Aside a = {.at = s->at, .middle = middle.c[0], .wide_ = wide_, .far = wide_ * 2.5 + 0.02};
    ZEROED(m, a.side, s->at.n);
    ZEROED(m, sewn, s->at.n);
    for (size_t t = 0; t < s->tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t p = AT(piece, t), v = AT(s->tris, t).v[k];
        if (IN(p)) AT(a.side, v) = p == of[1] ? 1. : -1.;
        AT(sewn, v) |= IN(p) ? 2 : 1;
    }
    for (size_t v = 0; v < s->at.n; v++) if (AT(sewn, v) == 3) PUSH(m, a.sewn, AT(s->at, v));
    share(s->at.n, 64, s->threads, draw_aside, &a);
    #undef IN
}

/// The borders as lines of points, each under the name of the cut that made it.
ClothLines cloth_borders(Mem *m, Tris tris, RimNames rim) {
    SideList e = cloth_sides_of(m, tris);
    Ids next = {0};
    Flags seen = {0};
    SIZED(m, next, rim.n);
    FILL(next, NOT_ONE);
    ZEROED(m, seen, rim.n);
    for (size_t i = 0; i < e.ends.n; i++) {
        uint32_t from = AT(e.from, i);
        if (AT(e.from, i + 1) - from != 1) continue;
        Tri v = AT(tris, AT(e.faces, from));
        for (int k = 0; k < 3; k++) if (side_key(v.v[k], v.v[(k + 1) % 3]) == side_key(AT(e.ends, i).v[0], AT(e.ends, i).v[1])) { AT(next, v.v[k]) = v.v[(k + 1) % 3]; break; }
    }
    ClothLines out = {0};
    #define NAME(v) (AT(rim, v) ? AT(rim, v) : "hem")
    for (uint32_t f = 0; f < next.n; f++) {
        if (AT(next, f) == NOT_ONE || AT(seen, f)) continue;
        Ids l = {0};
        for (uint32_t v = f; v != NOT_ONE && !AT(seen, v); v = AT(next, v)) { AT(seen, v) = 1; PUSH(m, l, v); }
        // One border goes by several names where the front is open: cut where it changes.
        size_t n = l.n, first = 0;
        while (first < n && named(NAME(AT(l, first)), NAME(AT(l, (first + n - 1) % n)))) first++;
        if (first == n) { PUSH(m, out, (ClothLine){NAME(f), l, true}); continue; }
        #define ROUND(i) AT(l, ((i) + first) % n)
        for (size_t i = 0; i < n;) {
            size_t j = i;
            const char *own = NAME(ROUND(i));
            while (j + 1 < n && named(NAME(ROUND(j + 1)), own)) j++;
            Ids part = {0};
            // Edges meet at the front's points.
            bool meets = !named(own, "front");
            if (meets) PUSH(m, part, ROUND(i + n - 1));
            for (size_t k = i; k <= j; k++) PUSH(m, part, ROUND(k));
            if (meets) PUSH(m, part, ROUND(j + 1));
            PUSH(m, out, (ClothLine){own, part, false});
            i = j + 1;
        }
        #undef ROUND
    }
    #undef NAME
    return out;
}
