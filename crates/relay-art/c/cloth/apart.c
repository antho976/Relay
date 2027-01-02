// Cloth that cannot go through itself: src/cloth/apart.rs in C, where it is told why it is done so.
#include <stdlib.h>
#include <string.h>
#include <immintrin.h>
#include "cloth/cloth.h"

#define NONE UINT32_MAX
static const double LEAST = 1e-4;
enum { MANY = 4096, CELLS = 256 };

typedef struct { uint32_t v[4]; bool face, near, post; double safe; uint32_t of[2]; } Pair;
typedef struct { double d; D3 n; double g[4]; } Meet;
typedef struct { uint32_t i; Meet m; } Met;
/// A box, as wide on each side as two things may be apart and still be looked at, halved: in single precision and a little wider for that.
typedef float P4 __attribute__((vector_size(16), aligned(4)));
typedef struct { P4 lo, hi; } Room;
typedef struct { uint32_t at, n; } Run;
typedef struct { uint32_t c[3]; } Cell;
typedef struct { uint32_t c, part, at, n; } Used;     // a cell with more than one face in it: which one, and where those are in its part's `held`
typedef struct { Cell lo, hi; } Cover;
LIST(Cover, Covers);
LIST(Used, Useds);
LIST(uint64_t, Bits);
/// The cells of rows `from` to `to`, which one thread fills, with the faces that are in any of them. `filled`, `asked`: one bit a cell, a face is in it, and one that is looked at anew is.
typedef struct { size_t from, to; Useds used; Ids held, faces; Bits filled, asked; } Share;
LIST(Share, Shares);
LIST(Pair, Pairs);
LIST(Met, Mets);
LIST(Room, Rooms);
LIST(Run, Runs);
LIST(Pairs, Heaps);
LIST(Pierceds, PierceHeaps);

struct Apart {
    Mem *mem;
    unsigned threads;
    Tris tris;
    Edges edges;
    Tris points_of, edges_of;
    Ids round; Runs round_at;
    Ids one, of_point, of_edge;
    double apart, reach;
    double step;
    size_t still; double off, rub, more;      // from face `still` on nothing moves: how far off that the rest is kept, and how much further is looked
    Pairs pairs;
    D3s at;
    Reals went, face_went, edge_went;
    Mets met;
    Ids soon; double soon_for;
    // What a look or a step needs for itself, kept so it is not asked for again.
    Rooms boxes, edge_boxes, point_boxes;
    Covers covers;                // from which cell to which each face's box is
    Useds used;
    Shares shares;
    Ids put, rows, counts;        // `put`: of each cell there is, all 0 between two looks; `rows`: how many faces begin in each row of cells
    Heaps heaps;
    PierceHeaps cuts;
    Flags old, some, will;
    Reals held_back, by, tops;
    Ids held_by;                          // which of those that met holds a point back, where one does
};

void cloth_weights(D3 p, D3 a, D3 b, D3 c, double out[3]) {
#define GIVE(x, y, z) do { out[0] = (x); out[1] = (y); out[2] = (z); return; } while (0)
    D3 ab = dsub(b, a), ac = dsub(c, a), ap = dsub(p, a);
    double d1 = ddot(ab, ap), d2 = ddot(ac, ap);
    if (d1 <= 0. && d2 <= 0.) GIVE(1., 0., 0.);
    D3 bp = dsub(p, b);
    double d3 = ddot(ab, bp), d4 = ddot(ac, bp);
    if (d3 >= 0. && d4 <= d3) GIVE(0., 1., 0.);
    double vc = d1 * d4 - d3 * d2;
    if (vc <= 0. && d1 >= 0. && d3 <= 0.) { double v = d1 / (d1 - d3); GIVE(1. - v, v, 0.); }
    D3 cp = dsub(p, c);
    double d5 = ddot(ab, cp), d6 = ddot(ac, cp);
    if (d6 >= 0. && d5 <= d6) GIVE(0., 0., 1.);
    double vb = d5 * d2 - d1 * d6;
    if (vb <= 0. && d2 >= 0. && d6 <= 0.) { double w = d2 / (d2 - d6); GIVE(1. - w, 0., w); }
    double va = d3 * d6 - d5 * d4;
    if (va <= 0. && d4 - d3 >= 0. && d5 - d6 >= 0.) { double w = (d4 - d3) / ((d4 - d3) + (d5 - d6)); GIVE(0., 1. - w, w); }
    double k = 1. / (va + vb + vc), v = vb * k, w = vc * k;
    GIVE(1. - v - w, v, w);
#undef GIVE
}

/// Where two lines are nearest, as shares of the way along each.
static void between(D3 p, D3 q, D3 r, D3 s, double out[2]) {
#define GIVE(x, y) do { out[0] = (x); out[1] = (y); return; } while (0)
    D3 d1 = dsub(q, p), d2 = dsub(s, r), w = dsub(p, r);
    double a = ddot(d1, d1), e = ddot(d2, d2), f = ddot(d2, w);
    if (a < 1e-24 && e < 1e-24) GIVE(0., 0.);
    if (a < 1e-24) GIVE(0., within(f / e, 0., 1.));
    double c = ddot(d1, w);
    if (e < 1e-24) GIVE(within(-c / a, 0., 1.), 0.);
    double b = ddot(d1, d2), den = a * e - b * b;
    double at = den > 1e-14 * a * e ? within((b * f - c * e) / den, 0., 1.) : 0.;
    double t = (b * at + f) / e;
    if (t < 0.) GIVE(within(-c / a, 0., 1.), 0.);
    if (t > 1.) GIVE(within((b - c) / a, 0., 1.), 1.);
    GIVE(at, t);
#undef GIVE
}

static Meet meet(const Pair *p, D3s x) {
    D3 q[4];
    for (int i = 0; i < 4; i++) q[i] = AT(x, p->v[i]);
    Meet m;
    D3 d;
    if (p->face) {
        double g[3];
        cloth_weights(q[0], q[1], q[2], q[3], g);
        m.g[0] = 1.; m.g[1] = g[0]; m.g[2] = g[1]; m.g[3] = g[2];
        d = dsub(q[0], dadd(dadd(dmul(q[1], g[0]), dmul(q[2], g[1])), dmul(q[3], g[2])));
    } else {
        double s[2];
        between(q[0], q[1], q[2], q[3], s);
        m.g[0] = 1. - s[0]; m.g[1] = s[0]; m.g[2] = 1. - s[1]; m.g[3] = s[1];
        d = dsub(dadd(q[0], dmul(dsub(q[1], q[0]), s[0])), dadd(q[2], dmul(dsub(q[3], q[2]), s[1])));
    }
    double l = dlen(d);
    m.d = l;
    m.n = l > 1e-12 ? dmul(d, 1. / l) : d3(0., 0., 0.);
    return m;
}

static int by_id(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }
static uint32_t top(Ids one, uint32_t v) { while (AT(one, v) != v) { AT(one, v) = AT(one, AT(one, v)); v = AT(one, v); } return v; }

Apart *apart_new(Mem *mem, size_t n, Tris tris, Edges seams, double apart, double step, unsigned threads) {
    size_t cap = 0;
    Apart *a = mem_grow(mem, NULL, &cap, 1, sizeof *a);
    a->mem = mem; a->threads = threads; a->tris = tris; a->apart = apart; a->step = step; a->reach = apart + step * 0.3;
    a->still = SIZE_MAX; a->more = a->reach - a->apart;
    SIZED(mem, a->one, n);
    for (size_t v = 0; v < n; v++) AT(a->one, v) = (uint32_t)v;
    for (size_t s = 0; s < seams.n; s++) {
        uint32_t p = top(a->one, AT(seams, s).v[0]), q = top(a->one, AT(seams, s).v[1]);
        AT(a->one, p > q ? p : q) = p < q ? p : q;
    }
    for (size_t v = 0; v < n; v++) AT(a->one, v) = top(a->one, (uint32_t)v);
    // ---- the edges, numbered as they are first met, found again by a table of twice the room
    size_t room = 16;
    while (room < tris.n * 6) room *= 2;
    Ids table = {0};
    SIZED(mem, table, room);
    FILL(table, NONE);
    SIZED(mem, a->points_of, tris.n);
    SIZED(mem, a->edges_of, tris.n);
    Flags had = {0};
    SIZED(mem, had, n);
    SIZED(mem, a->round_at, n);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t p = AT(tris, t).v[k], q = AT(tris, t).v[(k + 1) % 3];
        AT(a->points_of, t).v[k] = AT(a->edges_of, t).v[k] = NONE;
        if (!AT(had, p)) { AT(had, p) = 1; AT(a->points_of, t).v[k] = p; }
        uint32_t lo = p < q ? p : q, hi = p < q ? q : p;
        size_t h = (size_t)((((uint64_t)lo << 32 | hi) * 0x9E3779B97F4A7C15u) >> 20) & (room - 1);
        for (; AT(table, h) != NONE; h = (h + 1) & (room - 1)) {
            Edge e = AT(a->edges, AT(table, h));
            if ((e.v[0] == lo && e.v[1] == hi) || (e.v[0] == hi && e.v[1] == lo)) break;
        }
        if (AT(table, h) == NONE) {
            AT(table, h) = AT(a->edges_of, t).v[k] = (uint32_t)a->edges.n;
            PUSH(mem, a->edges, (Edge){{p, q}});
        }
        AT(a->round_at, AT(a->one, p)).n++;
        AT(a->round_at, AT(a->one, q)).n++;
    }
    // ---- the points a thread from each, in order
    uint32_t sum = 0;
    for (size_t v = 0; v < n; v++) { Run *r = &AT(a->round_at, v); r->at = sum; sum += r->n; r->n = 0; }
    SIZED(mem, a->round, sum);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t p = AT(a->one, AT(tris, t).v[k]), q = AT(a->one, AT(tris, t).v[(k + 1) % 3]);
        Run *r = &AT(a->round_at, p), *s = &AT(a->round_at, q);
        AT(a->round, r->at + r->n++) = q;
        AT(a->round, s->at + s->n++) = p;
    }
    for (size_t v = 0; v < n; v++) {
        Run *r = &AT(a->round_at, v);
        if (r->n < 2) continue;
        qsort(&AT(a->round, r->at), r->n, sizeof(uint32_t), by_id);
        uint32_t m = 1;
        for (uint32_t i = 1; i < r->n; i++) if (AT(a->round, r->at + i) != AT(a->round, r->at + m - 1)) { AT(a->round, r->at + m) = AT(a->round, r->at + i); m++; }
        r->n = m;
    }
    SIZED(mem, a->of_point, n);
    SIZED(mem, a->of_edge, a->edges.n);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t p = AT(a->points_of, t).v[k], e = AT(a->edges_of, t).v[k];
        if (p != NONE) AT(a->of_point, p) = (uint32_t)t;
        if (e != NONE) AT(a->of_edge, e) = (uint32_t)t;
    }
    SIZED(mem, a->went, n);
    SIZED(mem, a->face_went, tris.n);
    SIZED(mem, a->edge_went, a->edges.n);
    return a;
}

void apart_posts(Apart *a, size_t first, double off, double rub) { a->still = first; a->off = off; a->rub = rub; a->reach = most(a->apart, off) + a->more; }
static double off_of(const Apart *a, const Pair *p) { return p->post ? a->off : a->apart; }
static double gone(const Apart *a, const Pair *p) {
    return p->face ? AT(a->went, p->of[0]) + AT(a->face_went, p->of[1]) : AT(a->edge_went, p->of[0]) + AT(a->edge_went, p->of[1]);
}

static bool next_to(const Apart *a, uint32_t v, uint32_t w) {
    Run r = AT(a->round_at, AT(a->one, v));
    uint32_t find = AT(a->one, w), lo = 0, hi = r.n;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2, x = AT(a->round, r.at + mid);
        if (x == find) return true;
        if (x < find) lo = mid + 1; else hi = mid;
    }
    return false;
}

// ---- the look: every two faces near each other by their boxes, and what of them is
typedef struct {
    Apart *a;
    D3s x;
    bool part;      // of `some` faces only
    bool cuts;      // edges that go through faces are looked for, not what is near
    double half, cell;
    D3 lo;
    size_t size[3];
} Looking;

/// The boxes of points are made first, and those of what is between them of theirs.
static Room round_points(const Apart *a, const uint32_t *v, int n) {
    Room r = AT(a->point_boxes, v[0]);
    for (int i = 1; i < n; i++) {
        const Room *p = &AT(a->point_boxes, v[i]);
        r.lo = _mm_min_ps(r.lo, p->lo);
        r.hi = _mm_max_ps(r.hi, p->hi);
    }
    return r;
}
static bool clear_of(const Room *a, const Room *b) { return _mm_movemask_ps(_mm_or_ps(_mm_cmpgt_ps(a->lo, b->hi), _mm_cmpgt_ps(b->lo, a->hi))) != 0; }
static void box_points(void *of, size_t from, size_t to) {
    Looking *l = of;
    for (size_t v = from; v < to; v++) {
        const D3 p = AT(l->x, v);
        double big = 0.;
        for (int k = 0; k < 3; k++) big = most(big, fabs(p.c[k]));
        const float more = (float)(l->half + big * 2.5e-7 + 1e-9);
        const P4 at = {(float)p.c[0], (float)p.c[1], (float)p.c[2], 0.f}, by = {more, more, more, 0.f};
        AT(l->a->point_boxes, v) = (Room){at - by, at + by};
    }
}

static void box_faces(void *of, size_t from, size_t to) {
    Looking *l = of;
    for (size_t t = from; t < to; t++) {
        AT(l->a->boxes, t) = round_points(l->a, AT(l->a->tris, t).v, 3);
    }
}
static void box_edges(void *of, size_t from, size_t to) {
    Looking *l = of;
    for (size_t e = from; e < to; e++) AT(l->a->edge_boxes, e) = round_points(l->a, AT(l->a->edges, e).v, 2);
}

static Cell cell_of(const Looking *l, P4 p) {
    Cell out;
    for (int k = 0; k < 3; k++) { size_t c = place(((double)p[k] - l->lo.c[k]) / l->cell); out.c[k] = (uint32_t)(c < l->size[k] - 1 ? c : l->size[k] - 1); }
    return out;
}
static void covered(void *of, size_t from, size_t to) {
    Looking *l = of;
    for (size_t t = from; t < to; t++) { const Room r = AT(l->a->boxes, t); AT(l->a->covers, t) = (Cover){cell_of(l, r.lo), cell_of(l, r.hi)}; }
}
static inline size_t key(const Looking *l, size_t i, size_t j, size_t k) { return (i * l->size[1] + j) * l->size[2] + k; }

static void keep(const Looking *l, Pair p, int first, Pairs *out) {
    Apart *a = l->a;
    double d = meet(&p, l->x).d;
    if (!(d < (p.post ? a->off + a->more : a->apart + a->step * 0.3))) return;
    for (int i = 0; i < first && !p.near; i++) for (int j = first; j < 4 && !p.near; j++) p.near = next_to(a, p.v[i], p.v[j]);
    p.safe = (l->part ? gone(a, &p) : 0.) + d - off_of(a, &p);
    PUSH(a->mem, *out, p);
}

static void two_faces(const Looking *l, uint32_t s, uint32_t t, Pairs *out) {
    Apart *a = l->a;
    const bool post = s >= a->still || t >= a->still;
    for (int turn = 0; turn < 2; turn++) {
        uint32_t f = turn ? t : s, o = turn ? s : t;
        Tri own = AT(a->points_of, f), face = AT(a->tris, o);
        if (own.v[0] == NONE && own.v[1] == NONE && own.v[2] == NONE) continue;
        const Room *room = &AT(a->boxes, o);
        for (int i = 0; i < 3; i++) {
            uint32_t v = own.v[i];
            if (v == NONE) continue;
            if (clear_of(&AT(a->point_boxes, v), room)) continue;
            const uint32_t one = AT(a->one, v);
            if (AT(a->one, face.v[0]) == one || AT(a->one, face.v[1]) == one || AT(a->one, face.v[2]) == one) continue;
            keep(l, (Pair){{v, face.v[0], face.v[1], face.v[2]}, true, false, post, 0., {v, o}}, 1, out);
        }
    }
    Tri es = AT(a->edges_of, s), et = AT(a->edges_of, t);
    // An edge that is clear of the other face is clear of its edges.
    const Room *whole = &AT(a->boxes, s), *other = &AT(a->boxes, t);
    for (int k = 0; k < 3; k++) {
        if (es.v[k] != NONE && clear_of(&AT(a->edge_boxes, es.v[k]), other)) es.v[k] = NONE;
        if (et.v[k] != NONE && clear_of(&AT(a->edge_boxes, et.v[k]), whole)) et.v[k] = NONE;
    }
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
        uint32_t e = es.v[i], o = et.v[j];
        if (e == NONE || o == NONE || clear_of(&AT(a->edge_boxes, e), &AT(a->edge_boxes, o))) continue;
        Edge p = AT(a->edges, e), q = AT(a->edges, o);
        uint32_t p0 = AT(a->one, p.v[0]), p1 = AT(a->one, p.v[1]), q0 = AT(a->one, q.v[0]), q1 = AT(a->one, q.v[1]);
        if (p0 == q0 || p0 == q1 || p1 == q0 || p1 == q1) continue;
        keep(l, (Pair){{p.v[0], p.v[1], q.v[0], q.v[1]}, false, false, post, 0., {e, o}}, 2, out);
    }
}

bool cloth_pierces(D3 p, D3 q, D3 a, D3 b, D3 c, double *s) {
    D3 n = dcross(dsub(b, a), dsub(c, a));
    double h = ddot(dsub(p, a), n), k = ddot(dsub(q, a), n);
    if (h * k >= 0.) return false;
    double at = h / (h - k);
    D3 m = dadd(p, dmul(dsub(q, p), at));
    if (!(ddot(dcross(dsub(b, a), dsub(m, a)), n) >= 0. && ddot(dcross(dsub(c, b), dsub(m, b)), n) >= 0. && ddot(dcross(dsub(a, c), dsub(m, c)), n) >= 0.)) return false;
    *s = at;
    return true;
}

static void through_faces(const Looking *l, uint32_t s, uint32_t t, Pierceds *out) {
    Apart *a = l->a;
    for (int turn = 0; turn < 2; turn++) {
        uint32_t f = turn ? t : s, o = turn ? s : t;
        Tri face = AT(a->tris, o);
        for (int i = 0; i < 3; i++) {
            uint32_t e = AT(a->edges_of, f).v[i];
            if (e == NONE) continue;
            Edge v = AT(a->edges, e);
            uint32_t p = AT(a->one, v.v[0]), q = AT(a->one, v.v[1]);
            bool same = false;
            for (int k = 0; k < 3; k++) { uint32_t w = AT(a->one, face.v[k]); same |= w == p || w == q; }
            double at;
            if (!same && cloth_pierces(AT(l->x, v.v[0]), AT(l->x, v.v[1]), AT(l->x, face.v[0]), AT(l->x, face.v[1]), AT(l->x, face.v[2]), &at)) PUSH(a->mem, *out, (Pierced){e, o, at});
        }
    }
}

/// The boxes of the faces in one cell, a number of each side by side, and the first cell of each: BESIDE of them are held against one at once.
enum { BESIDE = 8, IN_ONE = 256 };
typedef struct { float lo[3][IN_ONE], hi[3][IN_ONE]; } Beside;
static inline unsigned near_ones(const Beside *b, const Room *p, size_t from) {
#ifdef __AVX__
    __m256 off = _mm256_setzero_ps();
    for (int k = 0; k < 3; k++) {
        off = _mm256_or_ps(off, _mm256_cmp_ps(_mm256_set1_ps(p->lo[k]), _mm256_loadu_ps(&SPOT(b->hi[k], from)), _CMP_GT_OQ));
        off = _mm256_or_ps(off, _mm256_cmp_ps(_mm256_loadu_ps(&SPOT(b->lo[k], from)), _mm256_set1_ps(p->hi[k]), _CMP_GT_OQ));
    }
    return ~(unsigned)_mm256_movemask_ps(off) & 0xffu;
#else
    unsigned on = 0;
    for (size_t i = 0; i < BESIDE; i++) {
        bool off = false;
        for (int k = 0; k < 3; k++) off |= p->lo[k] > SPOT(b->hi[k], from + i) || SPOT(b->lo[k], from + i) > p->hi[k];
        on |= (unsigned)!off << i;
    }
    return on;
#endif
}
static void in_cells(void *of, size_t from, size_t to) {
    Looking *l = of;
    Apart *a = l->a;
    Pairs *out = l->cuts ? NULL : &AT(a->heaps, from / CELLS);
    Pierceds *cuts = l->cuts ? &AT(a->cuts, from / CELLS) : NULL;
    if (out) out->n = 0; else cuts->n = 0;
    Beside b;
    for (size_t u = from; u < to; u++) {
        const Used w = AT(a->used, u);
        const uint32_t *faces = SPAN(AT(a->shares, w.part).held, w.at, w.n);
        const bool few = w.n <= IN_ONE;
        for (size_t i = 0; i < w.n && few; i++) { const Room *p = &AT(a->boxes, faces[i]); for (int k = 0; k < 3; k++) { b.lo[k][i] = p->lo[k]; b.hi[k][i] = p->hi[k]; } }
        for (size_t i = w.n; i < w.n + BESIDE && i < IN_ONE && few; i++) for (int k = 0; k < 3; k++) { b.lo[k][i] = INFINITY; b.hi[k][i] = -INFINITY; }
        for (size_t i = 0; i < w.n; i++) {
            const uint32_t s = faces[i];
            // Of a part: each of its faces against all, and two of them once.
            if (l->part && !AT(a->some, s)) continue;
            const bool still = s >= a->still;                  // those come last in every cell
            const Cell *g = &AT(a->covers, s).lo;
            const Room *p = &AT(a->boxes, s);
            for (size_t j = l->part ? 0 : i + 1; j < w.n;) {
                // Those of the next few whose boxes touch its own, one after another.
                const size_t first = j - j % BESIDE, next = first + BESIDE;
                unsigned on = few ? near_ones(&b, p, first) >> (j - first) << (j - first) : 0;
                for (size_t k = j; k < next && k < w.n && !few; k++) on |= (unsigned)!clear_of(p, &AT(a->boxes, faces[k])) << (k - first);
                j = next;
                for (; on; on &= on - 1) {
                    const size_t k = first + (size_t)__builtin_ctz(on);
                    if (k >= w.n) break;
                    const uint32_t t = faces[k];
                    if (still && t >= a->still) { j = w.n; break; }
                    if (k <= i && (k == i || AT(a->some, t))) continue;
                    // Of all the cells both are in, only the first.
                    const Cell *h = &AT(a->covers, t).lo;
                    #define LATER(k) (g->c[k] > h->c[k] ? g->c[k] : h->c[k])
                    if (key(l, LATER(0), LATER(1), LATER(2)) != w.c) continue;
                    #undef LATER
                    if (out) two_faces(l, s, t, out); else through_faces(l, s, t, cuts);
                }
            }
        }
    }
}

static D3 mean(D3s x) {
    D3 s = d3(0., 0., 0.);
    for (size_t i = 0; i < x.n; i++) s = dadd(s, AT(x, i));
    return dmul(s, 1. / (double)(x.n ? x.n : 1));
}

enum { SHARES = 16 };
static void filled(void *of, size_t from, size_t to) {
    const Looking *l = of;
    Apart *a = l->a;
    for (size_t part = from; part < to; part++) {
        Share *q = &AT(a->shares, part);
        const size_t wide = l->size[1], deep = l->size[2], first = q->from * deep, words = ((q->to - q->from) * deep + 63) / 64;
        q->used.n = 0;
        q->held.n = 0;
        // Few of the cells have anything in them: only those are gone over, by a bit of each.
        SIZED(a->mem, q->filled, words);
        FILL(q->filled, 0);
        if (l->part) { SIZED(a->mem, q->asked, words); FILL(q->asked, 0); }
        #define EACH_CELL(t, run) do { \
            const Cover *v_ = &AT(a->covers, t); \
            const size_t j0_ = v_->lo.c[1], j1_ = v_->hi.c[1]; \
            if (v_->lo.c[0] * wide + j0_ >= q->to || v_->hi.c[0] * wide + j1_ < q->from) break; \
            for (size_t i_ = v_->lo.c[0]; i_ <= v_->hi.c[0]; i_++) for (size_t r_ = i_ * wide + j0_; r_ <= i_ * wide + j1_; r_++) { \
                if (r_ < q->from || r_ >= q->to) continue; \
                for (size_t c = r_ * deep + v_->lo.c[2]; c <= r_ * deep + v_->hi.c[2]; c++) { run } \
            } \
        } while (0)
        // Of a part only the cells with any of it: in the others nothing is asked, and most of the rest of the faces are in none of those.
        if (l->part) for (size_t t = 0; t < a->covers.n; t++) if (AT(a->some, t)) EACH_CELL(t, { const size_t b = c - first; AT(q->asked, b / 64) |= 1ull << b % 64; });
        SIZED(a->mem, q->faces, a->covers.n);
        size_t many_ = 0;
        for (size_t t = 0; t < a->covers.n; t++) {
            bool in = false;
            EACH_CELL(t, {
                const size_t b = c - first;
                if (l->part && !(AT(q->asked, b / 64) >> b % 64 & 1)) continue;
                AT(a->put, c)++;
                AT(q->filled, b / 64) |= 1ull << b % 64;
                in = true;
            });
            if (in) AT(q->faces, many_++) = (uint32_t)t;
        }
        q->faces.n = many_;
        uint32_t sum = 0;
        for (size_t w = 0; w < words; w++) for (uint64_t left = AT(q->filled, w); left; left &= left - 1) {
            const size_t b = w * 64 + (size_t)__builtin_ctzll(left);
            uint32_t *put = &AT(a->put, first + b);
            const uint32_t many = *put;
            if (many < 2) { *put = NONE; continue; }
            PUSH(a->mem, q->used, ((Used){(uint32_t)(first + b), (uint32_t)part, sum, many}));
            *put = sum;
            sum += many;
        }
        SIZED(a->mem, q->held, sum);
        for (size_t i = 0; i < many_; i++) {
            const uint32_t t = AT(q->faces, i);
            EACH_CELL(t, {
                const size_t b = c - first;
                uint32_t *put = &AT(a->put, c);
                if (*put == NONE || (l->part && !(AT(q->asked, b / 64) >> b % 64 & 1))) continue;
                AT(q->held, *put) = t;
                ++*put;
            });
        }
        #undef EACH_CELL
        for (size_t w = 0; w < words; w++) for (uint64_t left = AT(q->filled, w); left; left &= left - 1) AT(a->put, first + w * 64 + (size_t)__builtin_ctzll(left)) = 0;
    }
}
/// Every face with its box put in the cells it is in, and the cells there is more than one in told in `used`.
static bool in_boxes(Looking *of) {
    Looking l = *of;
    Apart *a = l.a;
    Mem *mem = a->mem;
    SIZED(mem, a->point_boxes, l.x.n);
    share(l.x.n, MANY, a->threads, box_points, &l);
    SIZED(mem, a->boxes, a->tris.n);
    share(a->tris.n, MANY, a->threads, box_faces, &l);
    a->used.n = 0;
    if (a->boxes.n) {
        D3 hi = d3(-1.7976931348623157e308, -1.7976931348623157e308, -1.7976931348623157e308);
        l.lo = dmul(hi, -1.);
        double wide = 0., all = 1.;
        for (size_t t = 0; t < a->boxes.n; t++) {
            Room r = AT(a->boxes, t);
            double w = 0.;
            for (int k = 0; k < 3; k++) { l.lo.c[k] = least(l.lo.c[k], (double)r.lo[k]); hi.c[k] = most(hi.c[k], (double)r.hi[k]); w = most(w, (double)(r.hi[k] - r.lo[k])); }
            wide += w;
        }
        for (int k = 0; k < 3; k++) all *= hi.c[k] - l.lo.c[k] + 1e-6;
        double n = (double)a->boxes.n;
        l.cell = most(wide / n * 1.1, cbrt(all / (n * 24. + 4096.)));
        size_t cells = 1;
        for (int k = 0; k < 3; k++) {
            l.size[k] = place((hi.c[k] - l.lo.c[k]) / l.cell) + 1;
            // Nothing that is a cloth has so many: what has burst may.
            if (!(l.cell > 0.) || !(l.cell < 1e6) || l.size[k] > 1u << 30 || __builtin_mul_overflow(cells, l.size[k], &cells) || cells > 1u << 30) return false;
        }
        SIZED(mem, a->covers, a->boxes.n);
        share(a->boxes.n, MANY, a->threads, covered, &l);
        const size_t had = a->put.n, rows = l.size[0] * l.size[1];
        if (had < cells) { SIZED(mem, a->put, cells); memset(a->put.p + had, 0, (cells - had) * sizeof *a->put.p); }
        // Each thread has some rows of cells to itself, with about as many faces in them as the others have: whichever way they are cut, the list is the same.
        SIZED(mem, a->rows, rows);
        FILL(a->rows, 0);
        for (size_t t = 0; t < a->covers.n; t++) { const Cell *q = &AT(a->covers, t).lo; AT(a->rows, q->c[0] * l.size[1] + q->c[1])++; }
        const size_t parts = a->threads < 2 || a->boxes.n < MANY ? 1 : a->threads < SHARES ? a->threads : SHARES;
        while (a->shares.n < SHARES) PUSH(mem, a->shares, (Share){0});
        size_t row = 0, sum = 0;
        for (size_t i = 0; i < parts; i++) {
            Share *q = &AT(a->shares, i);
            q->from = row;
            while (row < rows && (i + 1 == parts || sum < a->boxes.n * (i + 1) / parts)) sum += AT(a->rows, row++);
            q->to = row;
        }
        share(parts, 1, a->threads, filled, &l);
        for (size_t i = 0; i < parts; i++) {
            const Useds one = AT(a->shares, i).used;
            const size_t n = a->used.n;
            SIZED(mem, a->used, n + one.n);
            if (one.n) memcpy(&AT(a->used, n), one.p, one.n * sizeof *one.p);
        }
    }
    *of = l;
    return true;
}

static bool look(Apart *a, D3s x, bool part) {
    Mem *mem = a->mem;
    Looking l = {.a = a, .x = x, .part = part, .half = a->reach * 0.5};
    if (!in_boxes(&l)) return false;
    SIZED(mem, a->edge_boxes, a->edges.n);
    share(a->edges.n, MANY, a->threads, box_edges, &l);
    size_t heaps = a->used.n ? (a->used.n - 1) / CELLS + 1 : 0;
    while (a->heaps.n < heaps) PUSH(mem, a->heaps, (Pairs){0});     // never fewer: the lists in it are kept to be filled again
    share(a->used.n, CELLS, a->threads, in_cells, &l);
    D3 whole = mean(x);
    a->soon_for = 0.;
    size_t left = 0;
    if (part) for (size_t i = 0; i < a->pairs.n; i++) {
        Pair p = AT(a->pairs, i);
        uint32_t s = p.face ? AT(a->of_point, p.of[0]) : AT(a->of_edge, p.of[0]), t = p.face ? p.of[1] : AT(a->of_edge, p.of[1]);
        if (!AT(a->some, s) && !AT(a->some, t)) AT(a->pairs, left++) = p;
    }
    size_t sum = left;
    for (size_t h = 0; h < heaps; h++) sum += AT(a->heaps, h).n;
    SIZED(mem, a->pairs, sum);
    for (size_t h = 0; h < heaps; h++) {
        Pairs found = AT(a->heaps, h);
        if (found.n) memcpy(&AT(a->pairs, left), found.p, found.n * sizeof *found.p);
        left += found.n;
    }
    if (!part) {
        SIZED(mem, a->at, x.n);
        for (size_t v = 0; v < x.n; v++) AT(a->at, v) = dsub(AT(x, v), whole);
        FILL(a->went, 0.);
        FILL(a->face_went, 0.);
        FILL(a->edge_went, 0.);
    } else for (size_t t = 0; t < a->tris.n; t++) if (AT(a->some, t)) for (int k = 0; k < 3; k++) {
        uint32_t v = AT(a->tris, t).v[k];
        AT(a->at, v) = dsub(AT(x, v), whole);
    }
    return true;
}

// ---- where a step begins
static void who_soon(void *of, size_t from, size_t to) {
    Apart *a = of;
    for (size_t i = from; i < to; i++) { const Pair *p = &AT(a->pairs, i); AT(a->will, i) = p->safe - gone(a, p) <= a->soon_for; }
}
typedef struct { Apart *a; D3s x; D3 whole; double far; } Starting;
/// Which points have moved too far for what was found to hold, and which are on their way to it; `counts`: whether any of a piece has.
static void who_moved(void *of, size_t from, size_t to) {
    const Starting *s = of;
    Apart *a = s->a;
    const double far = s->far;
    bool any = false;
    for (size_t v = from; v < to; v++) {
        D3 d = dsub(dsub(AT(s->x, v), s->whole), AT(a->at, v));
        double l = ddot(d, d);
        any |= l > far * far;
        AT(a->old, v) = l > far * far * 0.2;
    }
    AT(a->counts, from / MANY) = any;
}
/// Their faces, and how many.
static void whose_moved(void *of, size_t from, size_t to) {
    Apart *a = of;
    uint32_t n = 0;
    for (size_t t = from; t < to; t++) {
        Tri f = AT(a->tris, t);
        n += AT(a->some, t) = AT(a->old, f.v[0]) | AT(a->old, f.v[1]) | AT(a->old, f.v[2]);
    }
    AT(a->counts, from / MANY) = n;
}
static size_t counted_in(const Apart *a) { size_t n = 0; for (size_t i = 0; i < a->counts.n; i++) n += AT(a->counts, i); return n; }
static void who_meets(void *of, size_t from, size_t to) {
    Starting *s = of;
    Apart *a = s->a;
    uint32_t n = 0;
    // Each pair is in the list once, so no two threads write one's `safe`; those that meet go to the head of this piece's own part.
    for (size_t j = from; j < to; j++) {
        uint32_t i = AT(a->soon, j);
        Pair *p = &AT(a->pairs, i);
        double now = gone(a, p);
        if (now < p->safe) continue;
        Meet m = meet(p, s->x);
        const double off = off_of(a, p);
        p->safe = now + m.d - off;
        if (m.d < off) AT(a->met, from + n++) = (Met){i, m};
    }
    AT(a->counts, from / MANY) = n;
}

bool apart_start(Apart *a, D3s x) {
    double far = a->more * 0.48;                      // two that go to each other as far as that are not yet too near
    D3 whole = mean(x);
    if (a->at.n != x.n) { if (!look(a, x, false)) return false; }
    else {
        SIZED(a->mem, a->old, x.n);
        SIZED(a->mem, a->counts, (x.n + MANY - 1) / MANY);
        share(x.n, MANY, a->threads, who_moved, &(Starting){a, x, whole, far});
        if (counted_in(a)) {
            SIZED(a->mem, a->some, a->tris.n);
            SIZED(a->mem, a->counts, (a->tris.n + MANY - 1) / MANY);
            share(a->tris.n, MANY, a->threads, whose_moved, a);
            const size_t n = counted_in(a);
            if (!look(a, x, n < a->tris.n / 2)) return false;
        }
    }
    if (a->soon_for <= 0.) {
        a->soon_for = a->more * 0.2;
        SIZED(a->mem, a->will, a->pairs.n);
        share(a->pairs.n, MANY * 4, a->threads, who_soon, a);
        a->soon.n = 0;
        for (size_t i = 0; i < a->pairs.n; i++) if (AT(a->will, i)) PUSH(a->mem, a->soon, (uint32_t)i);
    }
    a->met.n = 0;
    size_t parts = a->soon.n ? (a->soon.n - 1) / MANY + 1 : 0, n = 0;
    if (!parts) return true;
    SIZED(a->mem, a->met, a->soon.n);
    SIZED(a->mem, a->counts, parts);
    Starting s = {.a = a, .x = x};
    share(a->soon.n, MANY, a->threads, who_meets, &s);
    for (size_t h = 0; h < parts; h++) for (size_t j = 0; j < AT(a->counts, h); j++) AT(a->met, n++) = AT(a->met, h * MANY + j);
    a->met.n = n;
    return true;
}

void apart_push(Apart *a, D3s was, D3s x, Reals w, double rub) {
    for (size_t j = 0; j < a->met.n; j++) {
        const Pair *p = &AT(a->pairs, AT(a->met, j).i);
        if (p->near) continue;
        Meet m = meet(p, x);
        const double off = off_of(a, p), rubs = p->post ? a->rub : rub;
        if (m.d >= off || m.d < 1e-12) continue;
        int k = p->face ? 1 : 2;
        double all = 0.;
        for (int i = 0; i < 4; i++) all += m.g[i] * m.g[i] * AT(w, p->v[i]);
        if (all < 1e-12) continue;
        double much = least((off - m.d) * 0.5, off * 0.25) / all;
        D3 slide = d3(0., 0., 0.);
        for (int i = 0; i < 4; i++) slide = dadd(slide, dmul(dsub(AT(x, p->v[i]), AT(was, p->v[i])), m.g[i] * (i < k ? 1. : -1.)));
        slide = dsub(slide, dmul(m.n, ddot(slide, m.n)));
        double l = dlen(slide);
        D3 by = dadd(dmul(m.n, much), l > 1e-12 ? dmul(slide, -least(rubs * much * all / l, 1.) / all) : d3(0., 0., 0.));
        for (int i = 0; i < 4; i++) { D3 *q = &AT(x, p->v[i]); *q = dadd(*q, dmul(by, m.g[i] * (i < k ? 1. : -1.) * AT(w, p->v[i]))); }
    }
}

/// How far point `i` of a pair is from the plane at its own part's nearest place, away from the other.
static double from_plane(const Pair *p, const Meet *m, int k, int i, D3s was, D3s x) {
    D3 c = d3(0., 0., 0.);
    for (int j = i < k ? 0 : k; j < (i < k ? k : 4); j++) c = dadd(c, dmul(AT(was, p->v[j]), m->g[j]));
    return ddot(dsub(AT(x, p->v[i]), c), m->n) * (i < k ? 1. : -1.);
}

static void faces_went(void *of, size_t from, size_t to) {
    Apart *a = of;
    for (size_t t = from; t < to; t++) { const Tri f = AT(a->tris, t); AT(a->face_went, t) += most(most(AT(a->by, f.v[0]), AT(a->by, f.v[1])), AT(a->by, f.v[2])); }
}
static void edges_went(void *of, size_t from, size_t to) {
    Apart *a = of;
    for (size_t e = from; e < to; e++) { const Edge f = AT(a->edges, e); AT(a->edge_went, e) += most(AT(a->by, f.v[0]), AT(a->by, f.v[1])); }
}
typedef struct { Apart *a; D3s was, x; D3 all; double far; } Stopping;
static void no_further(void *of, size_t from, size_t to) {
    const Stopping *s = of;
    for (size_t v = from; v < to; v++) {
        D3 d = dsub(AT(s->x, v), AT(s->was, v));
        double l = dlen(d);
        if (l > s->far) AT(s->x, v) = dadd(AT(s->was, v), dmul(d, s->far / l));
    }
}
/// How far each has gone but for what all of it did; the furthest of a piece in `tops`.
static void points_went(void *of, size_t from, size_t to) {
    const Stopping *s = of;
    Apart *a = s->a;
    double top = 0.;
    for (size_t v = from; v < to; v++) {
        double by = dlen(dsub(dsub(AT(s->x, v), AT(s->was, v)), s->all)) * 1.000001;
        AT(a->by, v) = by;
        AT(a->went, v) += by;
        top = most(top, by);
    }
    AT(a->tops, from / MANY) = top;
}
void apart_stop(Apart *a, D3s was, D3s x) {
    double far = (a->still < SIZE_MAX ? least(a->apart, a->off) : a->apart) * 0.45;
    Stopping stop = {.a = a, .was = was, .x = x, .far = far};
    share(x.n, MANY, a->threads, no_further, &stop);
    SIZED(a->mem, a->held_back, x.n);
    FILL(a->held_back, 1.);
    SIZED(a->mem, a->held_by, x.n);
    for (size_t j = 0; j < a->met.n; j++) {
        const Meet *m = &AT(a->met, j).m;
        const Pair *p = &AT(a->pairs, AT(a->met, j).i);
        int k = p->face ? 1 : 2;
        double to[4], ab[2] = {0., 0.};
        for (int i = 0; i < 4; i++) { to[i] = from_plane(p, m, k, i, was, x); ab[i >= k] = most(ab[i >= k], -to[i]); }
        double room = m->d - least(m->d, LEAST);
        if (ab[0] + ab[1] <= room) continue;
        for (int i = 0; i < 4; i++) {
            double may = room * ab[i >= k] / (ab[0] + ab[1]);
            if (-to[i] <= may) continue;
            double from = most(from_plane(p, m, k, i, was, was), 0.);
            double *s = &AT(a->held_back, p->v[i]);
            const double to_ = within((from + may) / (from - to[i]), 0., 1.);
            if (to_ < *s) { *s = to_; AT(a->held_by, p->v[i]) = (uint32_t)j; }
        }
    }
    D3 m = d3(0., 0., 0.);
    for (size_t v = 0; v < x.n; v++) {
        double s = AT(a->held_back, v);
        if (s < 1.) AT(x, v) = dadd(AT(was, v), dmul(dsub(AT(x, v), AT(was, v)), s));
        m = dadd(m, dsub(AT(x, v), AT(was, v)));
    }
    // ---- how far each has gone, but for what all of it did
    stop.all = dmul(m, 1. / (double)(x.n ? x.n : 1));
    SIZED(a->mem, a->by, x.n);
    SIZED(a->mem, a->tops, (x.n + MANY - 1) / MANY);
    share(x.n, MANY, a->threads, points_went, &stop);
    double top = 0.;
    for (size_t i = 0; i < a->tops.n; i++) top = most(top, AT(a->tops, i));
    a->soon_for -= top * 2.;
    share(a->tris.n, MANY, a->threads, faces_went, a);
    share(a->edges.n, MANY * 2, a->threads, edges_went, a);
}

bool apart_held(const Apart *a, uint32_t v) {
    if (v >= a->held_back.n || !(AT(a->held_back, v) < 0.5)) return false;
    return !AT(a->pairs, AT(a->met, AT(a->held_by, v)).i).post;
}
Edges apart_edges(const Apart *a) { return a->edges; }

/// Every edge that goes through a face.
Pierceds apart_through(Mem *m, Apart *a, D3s x) {
    Pierceds o = {0};
    Looking l = {.a = a, .x = x, .cuts = true};
    if (!in_boxes(&l)) return o;
    size_t heaps = a->used.n ? (a->used.n - 1) / CELLS + 1 : 0;
    while (a->cuts.n < heaps) PUSH(a->mem, a->cuts, (Pierceds){0});
    share(a->used.n, CELLS, a->threads, in_cells, &l);
    for (size_t h = 0; h < heaps; h++) for (size_t i = 0; i < AT(a->cuts, h).n; i++) PUSH(m, o, AT(AT(a->cuts, h), i));
    return o;
}

void apart_go(Apart *a, D3s x, D3s to, size_t times) {
    D3s next = {0};
    for (size_t turn = 0; turn < times; turn++) {
        if (!apart_start(a, x)) return;
        SIZED(a->mem, next, to.n);
        copy(next.p, to.p, to.n * sizeof *to.p);
        apart_stop(a, x, next);
        double far = 0.;
        bool there = true;
        for (size_t v = 0; v < x.n; v++) {
            D3 n = AT(next, v), d = dsub(n, AT(x, v)), t = AT(to, v);
            far = most(far, ddot(d, d));
            there &= n.c[0] == t.c[0] && n.c[1] == t.c[1] && n.c[2] == t.c[2];
            AT(x, v) = n;
        }
        if (there || far < 1e-12) break;
    }
}

size_t apart_flat(Apart *a, D3s x, Flags held) {
    Mem own;
    mem_open(&own);
    Pierceds cuts = apart_through(&own, a, x);
    size_t count = cuts.n, n = x.n;
    D3s was = {0}, sum = {0};
    Flags wide_ = {0}, near = {0}, last = {0};
    Reals many = {0};
    SIZED(&own, was, n);
    copy(was.p, x.p, n * sizeof *x.p);
    SIZED(&own, wide_, n);
    FILL(wide_, 0);
    SIZED(&own, near, n);
    SIZED(&own, last, n);
    SIZED(&own, sum, n);
    SIZED(&own, many, n);
    for (uint8_t turn = 0; turn < 60 && cuts.n; turn++) {
        uint8_t far = (uint8_t)(2 + turn / 6), furthest = 0;
        for (size_t i = 0; i < cuts.n; i++) {
            Edge e = AT(a->edges, AT(cuts, i).edge);
            Tri t = AT(a->tris, AT(cuts, i).tri);
            uint32_t v[5] = {e.v[0], e.v[1], t.v[0], t.v[1], t.v[2]};
            for (int k = 0; k < 5; k++) if (AT(wide_, v[k]) < far) AT(wide_, v[k]) = far;
        }
        // As many threads round about as it says.
        for (size_t v = 0; v < n; v++) { AT(near, v) = AT(wide_, v); if (AT(near, v) > furthest) furthest = AT(near, v); }
        for (uint8_t k = 0; k < furthest; k++) {
            copy(last.p, near.p, n);
            for (size_t e = 0; e < a->edges.n; e++) {
                uint32_t p = AT(a->edges, e).v[0], q = AT(a->edges, e).v[1];
                uint8_t lp = AT(last, p), lq = AT(last, q);
                if (lq && AT(near, p) < lq - 1) AT(near, p) = (uint8_t)(lq - 1);
                if (lp && AT(near, q) < lp - 1) AT(near, q) = (uint8_t)(lp - 1);
            }
        }
        for (int k = 0; k < 3; k++) {
            FILL(sum, d3(0., 0., 0.));
            FILL(many, 0.);
            for (size_t e = 0; e < a->edges.n; e++) {
                uint32_t p = AT(a->edges, e).v[0], q = AT(a->edges, e).v[1];
                if (!AT(near, p) && !AT(near, q)) continue;
                AT(sum, p) = dadd(AT(sum, p), AT(x, q));
                AT(sum, q) = dadd(AT(sum, q), AT(x, p));
                AT(many, p) += 1.;
                AT(many, q) += 1.;
            }
            for (size_t v = 0; v < n; v++) if (AT(near, v) && AT(many, v) > 0. && !(v < held.n && AT(held, v)) && AT(a->one, v) == v) AT(x, v) = dadd(dmul(AT(x, v), 0.5), dmul(AT(sum, v), 0.5 / AT(many, v)));
            for (size_t v = 0; v < n; v++) { uint32_t o = AT(a->one, v); if (o != v && AT(near, v)) AT(x, v) = AT(x, o); }
        }
        cuts = apart_through(&own, a, x);
    }
    size_t left = cuts.n;
    if (left && left >= count) { copy(x.p, was.p, n * sizeof *x.p); left = count; }
    mem_close(&own);
    return left;
}
