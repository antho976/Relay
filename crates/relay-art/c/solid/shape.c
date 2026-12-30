// Each shape call made into a mesh, in the part's own space: bevels by construction (a rounded box, a sheet's rounded rims), UVs as
// the kit lays them, and the faces a bevel made marked as worn. src/shapes.rs.
#include "solid/in.h"

typedef struct { Mem *mem; V3s at; Ids from, corners; V2s uv; Floats wear; } Builder;

static uint32_t put(Builder *b, double x, double y, double z) {
    PUSH(b->mem, b->at, v3((float)x, (float)y, (float)z));
    return (uint32_t)b->at.n - 1;
}
static void face(Builder *b, const uint32_t *v, size_t n, const V2 *uv, bool worn) {
    if (!b->from.n) PUSH(b->mem, b->from, 0);
    for (size_t k = 0; k < n; k++) { PUSH(b->mem, b->corners, v[k]); PUSH(b->mem, b->uv, uv ? uv[k] : (V2){{0.f, 0.f}}); }
    PUSH(b->mem, b->from, (uint32_t)b->corners.n);
    PUSH(b->mem, b->wear, worn ? 1.f : 0.f);
}
static Mesh built(Mem *mem, Builder *b) {
    if (!b->from.n) PUSH(b->mem, b->from, 0);
    Mesh m = mesh_of_faces(mem, b->at, b->from, b->corners);
    set_v2(mem, &m, "uv", BY_CORNER, b->uv);
    set_f32(mem, &m, "wear", BY_FACE, b->wear);
    return m;
}

/// Turned over if it points inward, seen from `o`: for shapes built with one consistent winding.
static void outward(Mem *mem, Mesh *m, V3 o) {
    double sum = 0.;
    for (size_t f = 0; f < faces_of(m); f++) sum += (double)dot(sub(corner_at(m, AT(m->from, f)), o), face_way(m, f));
    if (sum < 0.) mesh_flip(mem, m);
}
static V3 middle(const Mesh *m) {
    Box3 b = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    mesh_box(m, &b);
    return v3((b.lo.c[0] + b.hi.c[0]) / 2.f, (b.lo.c[1] + b.hi.c[1]) / 2.f, (b.lo.c[2] + b.hi.c[2]) / 2.f);
}

static const double QUARTER = 1.57079632679489661923, ROUND = 6.28318530717958647692;

/// A box with its edges cut off flat: a point on each side of every corner, six sides, twelve strips and eight small corners.
static void a_cut_box(Builder *b, const double h[3], double r) {
    uint32_t id[8][3];
    for (int i = 0; i < 8; i++) for (int a = 0; a < 3; a++) {
        double p[3];
        for (int k = 0; k < 3; k++) p[k] = (i >> k & 1 ? 1. : -1.) * (k == a ? h[k] : most(h[k] - r, 0.));
        id[i][a] = put(b, p[0], p[1], p[2]);
    }
    for (int a = 0; a < 3; a++) {
        const int u = (a + 1) % 3, v = (a + 2) % 3;
        for (int way = 0; way < 2; way++) {
            const int o = way << a;
            const uint32_t side[4] = {id[o][a], id[o | 1 << (way ? u : v)][a], id[o | 1 << u | 1 << v][a], id[o | 1 << (way ? v : u)][a]};
            face(b, side, 4, NULL, false);
        }
        // Along `a`, between the sides of `u` and `v`.
        for (int c = 0; c < 4; c++) {
            const int from = (c & 1) << u | (c >> 1) << v, to = from | 1 << a;
            const bool turn = (c & 1) == (c >> 1);
            const uint32_t strip[4] = {id[from][u], id[from][v], id[to][v], id[to][u]}, back[4] = {id[from][u], id[to][u], id[to][v], id[from][v]};
            face(b, turn ? strip : back, 4, NULL, true);
        }
    }
    for (int i = 0; i < 8; i++) {
        const bool turn = (i & 1) ^ (i >> 1 & 1) ^ (i >> 2 & 1);
        const uint32_t three_[3] = {id[i][0], id[i][turn ? 1 : 2], id[i][turn ? 2 : 1]};
        face(b, three_, 3, NULL, true);
    }
}
/// Each face is a grid; points on the rounding lie at `inner corner + r * direction`, so it is exact and faces meet where they should.
static void a_box(Builder *b, const ShapeBox *s) {
    double h[3], r = s->bev;
    for (int k = 0; k < 3; k++) h[k] = s->size.c[k] / 2.;
    if (r <= 0.) {
        static const uint32_t sides[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
        for (int i = 0; i < 8; i++) put(b, i & 1 ? h[0] : -h[0], i >> 1 & 1 ? h[1] : -h[1], i >> 2 & 1 ? h[2] : -h[2]);
        for (int f = 0; f < 6; f++) face(b, sides[f], 4, NULL, false);
        return;
    }
    if (s->seg == 1) { a_cut_box(b, h, r); return; }
    uint32_t n = s->seg + s->seg % 2, half = n / 2;
    // Along one axis of a face: the side, and the tangent of the angle onto the rounding.
    Reals side = {0}, tangent = {0};
    for (uint32_t j = half + 1; j-- > 0;) { PUSH(b->mem, side, -1.); PUSH(b->mem, tangent, tan((double)j * QUARTER / (double)n)); }
    for (uint32_t j = 0; j <= half; j++) { PUSH(b->mem, side, 1.); PUSH(b->mem, tangent, tan((double)j * QUARTER / (double)n)); }
    double c[3];
    for (int k = 0; k < 3; k++) c[k] = most(h[k] - r, 0.);
    size_t m = side.n;
    Ids ids = {0};
    SIZED(b->mem, ids, m * m);
    for (int a = 0; a < 3; a++) for (int turn = 0; turn < 2; turn++) {
        double way = turn ? -1. : 1.;
        int u = turn ? (a + 2) % 3 : (a + 1) % 3, v = turn ? (a + 1) % 3 : (a + 2) % 3;
        for (size_t j = 0; j < m; j++) for (size_t i = 0; i < m; i++) {
            double d[3], p[3];
            d[a] = way;
            d[u] = AT(side, i) * AT(tangent, i);
            d[v] = AT(side, j) * AT(tangent, j);
            double l = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            p[a] = way * c[a] + r * d[a] / l;
            p[u] = AT(side, i) * c[u] + r * d[u] / l;
            p[v] = AT(side, j) * c[v] + r * d[v] / l;
            AT(ids, j * m + i) = put(b, p[0], p[1], p[2]);
        }
        for (size_t j = 0; j + 1 < m; j++) for (size_t i = 0; i + 1 < m; i++) {
            uint32_t q[4] = {AT(ids, j * m + i), AT(ids, j * m + i + 1), AT(ids, (j + 1) * m + i + 1), AT(ids, (j + 1) * m + i)};
            face(b, q, 4, NULL, !(i == half && j == half));       // the cell between the two steps of nothing is the flat face
        }
    }
}

/// The loop moved `d` to its left, corners mitred.
static D2s moved_left(Mem *mem, D2s lp, double d) {
    D2s out = {0};
    size_t n = lp.n;
    SIZED(mem, out, n);
    if (d == 0.) { copy(out.p, lp.p, n * sizeof *lp.p); return out; }
    for (size_t i = 0; i < n; i++) {
        D2 p[3] = {AT(lp, (i + n - 1) % n), AT(lp, i), AT(lp, (i + 1) % n)}, left[2];
        for (int e = 0; e < 2; e++) {
            double dx = p[e + 1].c[0] - p[e].c[0], dy = p[e + 1].c[1] - p[e].c[1], l = most(hypot(dx, dy), 1e-12);
            left[e] = (D2){{-dy / l, dx / l}};
        }
        double s[2] = {left[0].c[0] + left[1].c[0], left[0].c[1] + left[1].c[1]};
        double k = 1. + left[0].c[0] * left[1].c[0] + left[0].c[1] * left[1].c[1];
        k = most(k, 0.125);                                         // one that nearly doubles back is mitred no further than 4 widths
        AT(out, i) = (D2){{p[1].c[0] + s[0] * d / k, p[1].c[1] + s[1] * d / k}};
    }
    return out;
}

/// Without repeated points, a last one that repeats the first among them.
static D2s cleaned(Mem *mem, D2s lp) {
    D2s out = {0};
    for (size_t i = 0; i < lp.n; i++) {
        D2 p = AT(lp, i);
        if (out.n) { D2 q = AT(out, out.n - 1); if (!(hypot(q.c[0] - p.c[0], q.c[1] - p.c[1]) > 1e-9)) continue; }
        PUSH(mem, out, p);
    }
    while (out.n > 1) {
        D2 a = AT(out, 0), z = AT(out, out.n - 1);
        if (!(hypot(a.c[0] - z.c[0], a.c[1] - z.c[1]) <= 1e-9)) break;
        out.n--;
    }
    return out;
}
/// Without the sides so short that `d` further in their ends would have passed each other, which folds the face over itself and leaves it open:
/// the two ends are made one, half way. As where two round corners of `rr()` all but meet.
static D2s unfolded(Mem *mem, D2s lp, double d) {
    for (bool again = d > 0.; again && lp.n > 3;) {
        again = false;
        D2s in = moved_left(mem, lp, d), out = {0};
        for (size_t i = 0; i < lp.n; i++) {
            size_t j = (i + 1) % lp.n;
            D2 a = AT(lp, i), b = AT(lp, j), p = AT(in, i), q = AT(in, j);
            double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1];
            bool passed = !again && hypot(x, y) < d && x * (q.c[0] - p.c[0]) + y * (q.c[1] - p.c[1]) <= 0.;
            if (!passed) { PUSH(mem, out, a); continue; }
            again = true;
            D2 half = {{(a.c[0] + b.c[0]) / 2., (a.c[1] + b.c[1]) / 2.}};
            if (j) { PUSH(mem, out, half); i++; } else AT(out, 0) = half;
        }
        if (again) lp = out;
    }
    return lp;
}
static void turn_back(D2s l) { for (size_t i = 0; i < l.n / 2; i++) { D2 t = AT(l, i); AT(l, i) = AT(l, l.n - 1 - i); AT(l, l.n - 1 - i) = t; } }

/// A sheet's outline and its holes, ready for a rim of `bev`; its face so far in, and the triangles that is cut into.
typedef struct { Flats loops; D2s flat; Ids holes; Tris tris; } Cap;
static Cap cap_of(Mem *mem, const ShapeSheet *s, double bev) {
    Cap o = {0};
    const D2s first = cleaned(mem, s->outer);
    if (loop_area2(first) < 0.) turn_back(first);
    PUSH(mem, o.loops, unfolded(mem, first, bev));
    for (size_t h = 0; h < s->holes.n; h++) {
        D2s l = cleaned(mem, AT(s->holes, h));
        if (l.n < 3) continue;
        if (loop_area2(l) > 0.) turn_back(l);
        PUSH(mem, o.loops, unfolded(mem, l, bev));
    }
    for (size_t l = 0; l < o.loops.n; l++) {
        if (l) PUSH(mem, o.holes, (uint32_t)o.flat.n);
        const D2s in = moved_left(mem, AT(o.loops, l), bev);
        for (size_t i = 0; i < in.n; i++) PUSH(mem, o.flat, AT(in, i));
    }
    o.tris = mesh_polygon(mem, o.flat, o.holes);
    return o;
}
static double turns(const Cap *c, Tri v) { const D2 p = AT(c->flat, v.v[0]), q = AT(c->flat, v.v[1]), r = AT(c->flat, v.v[2]); return (q.c[0] - p.c[0]) * (r.c[1] - p.c[1]) - (r.c[0] - p.c[0]) * (q.c[1] - p.c[1]); }
static uint64_t flat_side(uint32_t a, uint32_t b) { return a < b ? (uint64_t)a << 32 | b : (uint64_t)b << 32 | a; }
/// Whether its triangles have every side of its loops once and every other side twice, there and back. `at`: a side that is not so.
static bool cap_closes(Mem *mem, const Cap *c, D2 *at) {
    Keyeds sides = {0}, spare = {0};
    for (size_t f = 0; f < c->tris.n; f++) {
        Tri v = c->tris.p[f];
        if (!(turns(c, v) > 0.)) { const uint32_t x = v.v[1]; v.v[1] = v.v[2]; v.v[2] = x; }
        for (int k = 0; k < 3; k++) PUSH(mem, sides, ((Keyed){flat_side(v.v[k], v.v[(k + 1) % 3]), v.v[k] < v.v[(k + 1) % 3]}));
    }
    // A loop's own sides, as whatever lies beyond them runs them.
    for (size_t l = 0, from = 0; l < c->loops.n; from += c->loops.p[l++].n) for (size_t i = 0, n = c->loops.p[l].n; i < n; i++) {
        const uint32_t a = (uint32_t)(from + i), b = (uint32_t)(from + (i + 1) % n);
        PUSH(mem, sides, ((Keyed){flat_side(a, b), b < a}));
    }
    if (sides.n) sort_keyed(mem, &sides, &spare, 1);
    for (size_t i = 0; i < sides.n; i += 2) {
        if (i + 1 < sides.n && sides.p[i].key == sides.p[i + 1].key && sides.p[i].v != sides.p[i + 1].v && (i + 2 == sides.n || sides.p[i + 2].key != sides.p[i].key)) continue;
        const D2 a = AT(c->flat, (uint32_t)(sides.p[i].key >> 32)), b = AT(c->flat, (uint32_t)sides.p[i].key);
        *at = (D2){{(a.c[0] + b.c[0]) / 2., (a.c[1] + b.c[1]) / 2.}};
        return false;
    }
    return c->tris.n > 0;
}
static bool closes_at(const ShapeSheet *s, double bev, D2 *at) {
    Mem own;
    mem_open(&own);
    const Cap c = cap_of(&own, s, bev);
    const bool is = cap_closes(&own, &c, at);
    mem_close(&own);
    return is;
}
double solid_sheet_rim(D2s outer, const D2s *holes, size_t n, double t, double bev, D2 *at) {
    const ShapeSheet own = {.outer = outer, .holes = {(D2s *)(uintptr_t)holes, n, n}, .t = t, .bev = bev, .seg = 1}, *s = &own;
    const double want = most(least(s->bev, s->t * 0.49), 0.);
    if (closes_at(s, want, at)) return want;
    D2 there = *at;
    if (want == 0. || !closes_at(s, 0., &there)) { *at = there; return -1.; }
    double lo = 0., hi = want;
    for (int i = 0; i < 12; i++) { const double mid = (lo + hi) / 2.; if (closes_at(s, mid, &there)) lo = mid; else hi = mid; }
    // A little less: at that width itself the two sides lie on each other.
    return closes_at(s, lo * .9, &there) ? lo * .9 : lo;
}

static void a_sheet(Builder *b, const ShapeSheet *s) {
    Mem *mem = b->mem;
    D2 at = {{0., 0.}};
    const double t = s->t, fits = solid_sheet_rim(s->outer, s->holes.p, s->holes.n, t, s->bev, &at), bev = fits < 0. ? most(least(s->bev, t * 0.49), 0.) : fits;
    const Cap cap = cap_of(mem, s, bev);
    const Flats loops = cap.loops;
    // The rim cut across: how far in, and how high, from the bottom face's edge round to the top's.
    D2s prof = {0};
    if (bev > 0.) {
        for (uint32_t j = 0; j <= s->seg; j++) { double a = (double)j / (double)s->seg * QUARTER; PUSH(mem, prof, (D2){{bev * (1. - sin(a)), bev * (1. - cos(a))}}); }
        for (uint32_t j = 0; j <= s->seg; j++) { double a = (double)j / (double)s->seg * QUARTER; PUSH(mem, prof, (D2){{bev * (1. - cos(a)), t - bev + bev * sin(a)}}); }
    } else { PUSH(mem, prof, (D2){{0., 0.}}); PUSH(mem, prof, (D2){{0., t}}); }
    // The points of all rings follow each other: ring k, then loop l.
    Ids starts = {0};
    uint32_t round = 0;
    for (size_t l = 0; l < loops.n; l++) { PUSH(mem, starts, round); round += (uint32_t)AT(loops, l).n; }
    for (size_t k = 0; k < prof.n; k++) for (size_t l = 0; l < loops.n; l++) {
        D2s ring = moved_left(mem, AT(loops, l), AT(prof, k).c[0]);
        for (size_t i = 0; i < ring.n; i++) put(b, AT(ring, i).c[0], AT(ring, i).c[1], AT(prof, k).c[1]);
    }
    for (size_t k = 0; k + 1 < prof.n; k++) for (size_t l = 0; l < loops.n; l++) {
        uint32_t n = (uint32_t)AT(loops, l).n, a = (uint32_t)k * round + AT(starts, l), c = a + round;
        for (uint32_t i = 0; i < n; i++) {
            uint32_t j = (i + 1) % n, q[4] = {a + i, a + j, c + j, c + i};
            face(b, q, 4, NULL, bev > 0. && k != s->seg);
        }
    }
    // Caps, cut into triangles with their holes.
    // All are cut the same way round. One with its points as good as in a line can't say which way that is: it goes by the others.
    double way = 0.;
    for (size_t f = 0; f < cap.tris.n; f++) way += turns(&cap, AT(cap.tris, f));
    for (int up = 0; up < 2; up++) {
        uint32_t ring = up ? (uint32_t)(prof.n - 1) * round : 0;
        for (size_t f = 0; f < cap.tris.n; f++) {
            Tri v = AT(cap.tris, f);
            const D2 p = AT(cap.flat, v.v[0]), q = AT(cap.flat, v.v[1]), r = AT(cap.flat, v.v[2]);
            const double on = turns(&cap, v), wide = hypot(q.c[0] - p.c[0], q.c[1] - p.c[1]) * hypot(r.c[0] - p.c[0], r.c[1] - p.c[1]);
            bool ccw = fabs(on) > wide * 1e-9 ? on > 0. : way > 0.;
            uint32_t w[3] = {ring + v.v[0], ring + v.v[1], ring + v.v[2]};
            if (ccw != (bool)up) { uint32_t x = w[1]; w[1] = w[2]; w[2] = x; }
            face(b, w, 3, NULL, false);
        }
    }
}

typedef struct { uint32_t first, n; } Ring;
LIST(Ring, RingsOf);

static Mesh a_lathe(Mem *mem, Builder *b, const ShapeLathe *s) {
    uint32_t seg = s->seg;
    RingsOf rings = {0};
    double rmax = 0., run = 0., low = 1.7976931348623157e308, high = -1.7976931348623157e308;
    for (size_t j = 0; j < s->prof.n; j++) {
        double r = AT(s->prof, j).c[0], z = AT(s->prof, j).c[1];
        Ring ring = {(uint32_t)b->at.n, r < 1e-6 ? 1 : seg};
        if (r < 1e-6) put(b, 0., 0., z);
        else for (uint32_t i = 0; i < seg; i++) { double a = ROUND * (double)i / (double)seg; put(b, r * cos(a), r * sin(a), z); }
        PUSH(b->mem, rings, ring);
        rmax = most(rmax, r); low = least(low, z); high = most(high, z);
    }
    for (size_t j = 0; j + 1 < rings.n; j++) {
        Ring a = AT(rings, j), c = AT(rings, j + 1);
        double step = hypot(AT(s->prof, j + 1).c[0] - AT(s->prof, j).c[0], AT(s->prof, j + 1).c[1] - AT(s->prof, j).c[1]);
        bool worn = false;
        for (size_t k = 0; k < s->rim.n; k++) worn |= AT(s->rim, k) == j;
        for (uint32_t i = 0; i < seg; i++) {
            uint32_t next = (i + 1) % seg, v[4], n = 4;
            if (a.n == 1 && c.n > 1) { v[0] = a.first; v[1] = c.first + next; v[2] = c.first + i; n = 3; }
            else if (c.n == 1 && a.n > 1) { v[0] = a.first + i; v[1] = a.first + next; v[2] = c.first; n = 3; }
            else if (a.n == 1 && c.n == 1) continue;
            else { v[0] = a.first + i; v[1] = a.first + next; v[2] = c.first + next; v[3] = c.first + i; }
            // u round the axis (i or i + 1), v along the outline.
            V2 uv[4];
            for (uint32_t k = 0; k < n; k++) {
                bool in = v[k] >= c.first && v[k] - c.first < c.n;
                uint32_t at = v[k] == a.first + i % a.n || v[k] == c.first + i % c.n ? i : i + 1;
                uv[k] = (V2){{(float)((double)at / (double)seg * ROUND * rmax), (float)(run + (in ? step : 0.))}};
            }
            face(b, v, n, uv, worn);
        }
        run += step;
    }
    Mesh m = built(mem, b);
    outward(mem, &m, v3(0.f, 0.f, (float)(low - (high - low) - rmax)));      // seen from the axis below it, outward is away
    if (s->inside) mesh_flip(mem, &m);
    return m;
}

static D3 one_long(D3 a) { double l = most(sqrt(a.c[0] * a.c[0] + a.c[1] * a.c[1] + a.c[2] * a.c[2]), 1e-300); return d3(a.c[0] / l, a.c[1] / l, a.c[2] / l); }
static D3 across(D3 v) {
    double x = fabs(v.c[0]), y = fabs(v.c[1]), z = fabs(v.c[2]);
    if (x >= y && x >= z) return d3(-v.c[1] - v.c[2], v.c[0], v.c[0]);
    if (y >= z) return d3(v.c[1], -v.c[0] - v.c[2], v.c[1]);
    return d3(v.c[2], v.c[2], -v.c[0] - v.c[1]);
}

/// Rings carried along the path without twisting, quads between them, flat caps.
static Mesh a_tube(Mem *mem, Builder *b, const ShapeTube *s) {
    size_t many = s->pts.n;
    uint32_t seg = s->seg;
    Reals run = {0};
    PUSH(b->mem, run, 0.);
    D3 n = d3(0., 0., 0.);
    for (size_t i = 0; i < many; i++) {
        D3 p = AT(s->pts, i);
        D3 q = AT(s->pts, s->closed ? (i + 1) % many : i + 1 < many ? i + 1 : many - 1), o = AT(s->pts, s->closed ? (i + many - 1) % many : i ? i - 1 : 0);
        D3 t = one_long(dsub(q, o));
        n = i ? one_long(dsub(n, dmul(t, ddot(n, t)))) : one_long(across(t));
        D3 w = dcross(t, n);
        double rad = i < s->radii.n ? AT(s->radii, i) : AT(s->radii, 0);
        for (uint32_t j = 0; j < seg; j++) {
            double a = ROUND * (double)j / (double)seg, c = cos(a), z = sin(a), x[3];
            for (int k = 0; k < 3; k++) x[k] = p.c[k] + (n.c[k] * c + w.c[k] * z) * rad;
            put(b, x[0], x[1], x[2]);
        }
        if (i) { D3 d = dsub(p, AT(s->pts, i - 1)); double sofar = AT(run, i - 1); PUSH(b->mem, run, sofar + sqrt(ddot(d, d))); }
    }
    double mid = s->radii.n > 1 ? AT(s->radii, s->radii.n / 2) : AT(s->radii, 0);
    for (size_t i = 0; i < (s->closed ? many : many - 1); i++) {
        uint32_t a = (uint32_t)i * seg, c = (uint32_t)((i + 1) % many) * seg;
        D3 back = dsub(AT(s->pts, 0), AT(s->pts, many - 1));
        double to = i + 1 < run.n ? AT(run, i + 1) : AT(run, i) + sqrt(ddot(back, back));
        for (uint32_t j = 0; j < seg; j++) {
            uint32_t k = (j + 1) % seg, q[4] = {a + j, a + k, c + k, c + j};
            float v0 = (float)((double)j / (double)seg * ROUND * mid), v1 = (float)((double)(j + 1) / (double)seg * ROUND * mid), u0 = (float)AT(run, i), u1 = (float)to;
            V2 uv[4] = {{{u0, v0}}, {{u0, v1}}, {{u1, v1}}, {{u1, v0}}};
            face(b, q, 4, uv, false);
        }
    }
    bool shut = s->cap && !s->closed;
    if (shut) for (int end = 0; end < 2; end++) {
        Ids v = {0};
        for (uint32_t j = 0; j < seg; j++) PUSH(b->mem, v, end ? (uint32_t)(many - 1) * seg + j : seg - 1 - j);
        face(b, v.p, v.n, NULL, false);
    }
    Mesh m = built(mem, b);
    if (shut) { outward(mem, &m, middle(&m)); return m; }
    // An open one: outward from its own path.
    float v = 0.f;
    D3 p = AT(s->pts, 0);
    V3 axis = v3((float)p.c[0], (float)p.c[1], (float)p.c[2]);
    for (size_t f = 0; f < faces_of(&m) && f < seg; f++) v += dot(sub(corner_at(&m, AT(m.from, f)), axis), face_way(&m, f));
    if (v < 0.f) mesh_flip(mem, &m);
    return m;
}

static Mesh a_loft(Mem *mem, Builder *b, const ShapeLoft *s) {
    size_t n = AT(s->loops, 0).n;
    Ids first = {0};
    for (size_t l = 0; l < s->loops.n; l++) {
        PUSH(b->mem, first, (uint32_t)b->at.n);
        D3s r = AT(s->loops, l);
        for (size_t i = 0; i < r.n; i++) put(b, r.p[i].c[0], r.p[i].c[1], r.p[i].c[2]);
    }
    for (size_t i = 0; i + 1 < s->loops.n; i++) {
        bool worn = false;
        for (size_t k = 0; k < s->wear.n; k++) worn |= AT(s->wear, k) == i;
        uint32_t a = AT(first, i), c = AT(first, i + 1);
        for (size_t j = 0; j < n; j++) {
            uint32_t k = (uint32_t)((j + 1) % n), q[4] = {a + (uint32_t)j, a + k, c + k, c + (uint32_t)j};
            face(b, q, 4, NULL, worn);
        }
    }
    for (int end = 0; end < 2; end++) if (s->cap[end]) {
        size_t l = end ? s->loops.n - 1 : 0, many = AT(s->loops, l).n;
        Ids v = {0};
        for (size_t j = 0; j < many; j++) PUSH(b->mem, v, AT(first, l) + (uint32_t)(end ? j : many - 1 - j));
        face(b, v.p, v.n, NULL, false);
    }
    Mesh m = built(mem, b);
    if (s->cap[0] && s->cap[1]) outward(mem, &m, middle(&m));
    // One that comes back to where it began is closed too, and has an inside.
    const D3s x = AT(s->loops, 0), y = AT(s->loops, s->loops.n - 1);
    bool round = !s->cap[0] && !s->cap[1] && s->loops.n > 3;
    for (size_t i = 0; i < n && round; i++) round = dlen(d3(x.p[i].c[0] - y.p[i].c[0], x.p[i].c[1] - y.p[i].c[1], x.p[i].c[2] - y.p[i].c[2])) < 1e-6;
    if (round) outward(mem, &m, middle(&m));
    return m;
}

/// Why its numbers do not make one: what the Rust would stop at.
static const char *wrong(const Shape *s) {
    enum { STEPS = 1 << 20 };
    switch (s->is) {
        case SHAPE_BOX: return s->box.bev > 0. && s->box.seg > 4096 ? "a box's edges have more steps than can be made" : s->box.bev > 0. && !s->box.seg ? "a box's rounding has no steps" : NULL;
        case SHAPE_SHEET: return !s->sheet.outer.n ? "a sheet has no outline" : s->sheet.seg > STEPS ? "a sheet's rim has more steps than can be made" : NULL;
        case SHAPE_LATHE: return !s->lathe.prof.n ? "a lathe has no outline" : !s->lathe.seg || s->lathe.seg > STEPS ? "a lathe is turned in no number of steps that can be made" : NULL;
        case SHAPE_TUBE: return !s->tube.pts.n || !s->tube.radii.n ? "a tube has no path or no radius" : !s->tube.seg || s->tube.seg > STEPS ? "a tube has no number of sides that can be made" : NULL;
        case SHAPE_LOFT:
            if (!s->loft.loops.n || !s->loft.loops.p[0].n) return "a loft has no loops, or none with a point";
            for (size_t l = 1; l < s->loft.loops.n; l++) if (AT(s->loft.loops, l).n != AT(s->loft.loops, 0).n) return "a loft's loops are not of one length";
            return NULL;
        case SHAPE_MESH:
            if (s->mesh.has_uvs && s->mesh.uvs.n < s->mesh.at.n) return "a mesh has not a UV for each point";
            for (size_t f = 0; f < s->mesh.tris.n; f++) for (int k = 0; k < 3; k++) if (AT(s->mesh.tris, f).v[k] >= s->mesh.at.n) return "a mesh has a corner at a point that is not there";
            return NULL;
        default: return NULL;
    }
}

Why solid_basic(Mem *mem, const Shape *s, Mesh *out) {
    const char *bad = wrong(s);
    if (bad) return bad;
    Mem own;
    mem_open(&own);
    Builder b = {.mem = &own};
    switch (s->is) {
        case SHAPE_BOX: a_box(&b, &s->box); *out = built(mem, &b); break;
        case SHAPE_SHEET: a_sheet(&b, &s->sheet); *out = built(mem, &b); break;
        case SHAPE_LATHE: *out = a_lathe(mem, &b, &s->lathe); break;
        case SHAPE_TUBE: *out = a_tube(mem, &b, &s->tube); break;
        case SHAPE_LOFT: *out = a_loft(mem, &b, &s->loft); break;
        case SHAPE_MESH:
            SIZED(&own, b.at, s->mesh.at.n);
            copy(b.at.p, s->mesh.at.p, b.at.n * sizeof *b.at.p);
            for (size_t f = 0; f < s->mesh.tris.n; f++) {
                const uint32_t *v = AT(s->mesh.tris, f).v;
                V2 uv[3];
                if (s->mesh.has_uvs) for (int k = 0; k < 3; k++) uv[k] = AT(s->mesh.uvs, v[k]);
                face(&b, v, 3, s->mesh.has_uvs ? uv : NULL, false);
            }
            *out = built(mem, &b);
            break;
        default: bad = "a shape of no known kind";
    }
    mem_close(&own);
    return bad;
}

// ---- a part of an asset
/// Numbers of a part's own: from the asset's name and the part's place, so it keeps them when others change.
double solid_random(const char *asset, uint32_t index, uint32_t which) {
    uint64_t h = 0xcbf29ce484222325u;
    for (const unsigned char *c = (const unsigned char *)asset; *c; c++) h = (h ^ *c) * 0x0100000001b3u;
    return (double)(stirred(h ^ ((uint64_t)index << 20 | which) * 0x9E3779B97F4A7C15u) >> 11) / 9007199254740992.;
}

/// The axis a face looks along most: of two alike the first.
size_t solid_side(V3 n) {
    float x = fabsf(n.c[0]), y = fabsf(n.c[1]), z = fabsf(n.c[2]);
    return x >= y && x >= z ? 0 : y >= z ? 1 : 2;
}

void solid_box_uv(Mem *mem, Mesh *m, size_t grain, double uvscale, D2 off) {
    V2s uv = {0};
    SIZED(mem, uv, m->corners.n);
    for (size_t f = 0; f < faces_of(m); f++) {
        size_t a = solid_side(unit(face_way(m, f))), u = a == 0 ? 1 : 0, v = a == 2 ? 1 : 2;
        if (v == grain) { v = u; u = grain; }
        for (size_t c = AT(m->from, f); c < AT(m->from, f + 1); c++) {
            V3 p = corner_at(m, c);
            AT(uv, c) = (V2){{(float)((double)p.c[u] * uvscale + off.c[0]), (float)((double)p.c[v] * uvscale + off.c[1])}};
        }
    }
    set_v2(mem, m, "uv", BY_CORNER, uv);
}

static bool not_phase(const char *n) { return strcmp(n, "phase") != 0; }
static bool not_inner(const char *n) { return strcmp(n, "inner") != 0; }

void solid_placed(Mem *mem, Mesh *m, const Placing *p, const char *asset, uint32_t index, uint32_t slot, uint32_t inner) {
    size_t n = faces_of(m);
    D2 off = {{0., 0.}};
    if (p->offset) off = (D2){{solid_random(asset, index, 1) * 3., solid_random(asset, index, 2) * 3.}};
    Floats *w = f32s(m, "wear");
    if (p->wear_all > 0. && w) for (size_t i = 0; i < w->n; i++) w->p[i] = mostf(w->p[i], (float)p->wear_all);
    if (p->box_uv) solid_box_uv(mem, m, p->grain, p->uvscale, off);
    Ids part = {0}, mat = {0};
    Floats rand = {0};
    SIZED(mem, part, n); FILL(part, index);
    SIZED(mem, rand, n); FILL(rand, (float)solid_random(asset, index, 0));
    set_u32(mem, m, "part", BY_FACE, part);
    set_f32(mem, m, "rand", BY_FACE, rand);
    // Leaves have each a number of their own.
    Floats *own = f32s(m, "phase");
    if (own && own->n == n) { set_f32(mem, m, "rand", BY_FACE, *own); solid_layers(m, not_phase); }
    const Floats *in = f32s(m, "inner");
    SIZED(mem, mat, n);
    for (size_t f = 0; f < n; f++) mat.p[f] = in && AT(*in, f) > 0.5f ? inner : slot;
    set_u32(mem, m, "mat", BY_FACE, mat);
    solid_layers(m, not_inner);
    if (p->sharp > 0.) { Floats keen = {0}; SIZED(mem, keen, n); FILL(keen, (float)p->sharp); set_f32(mem, m, "keen", BY_FACE, keen); }
    mesh_move(mem, m, &p->xf);
}
