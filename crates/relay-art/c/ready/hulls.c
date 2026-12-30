// What a model is bumped into by. It is looked at as cells: those its skin goes through and those the air cannot get to are full. What hangs together is a piece; the piece whose
// hull takes in most air that is far from anything is cut in two, along a face of the model where that serves, until no hull stands further off than it may; then those are
// joined again that can be. The hulls themselves are of the model's own triangles, cut where the pieces were, so that they lie on it and not on the cells.
//
// A model may be open, crossed or doubled: cells do not mind. The ground is shut: a rock without its underside is a rock, and so is a cupboard without a back.
#include <float.h>
#include "base/sort.h"
#include "mesh/bvh.h"
#include "ready/ready.h"
#include "solid/hull.h"

enum { CELLS = 500000, LONGEST = 254, LEAVES = 64, FACES = 12, NODES = 4 * LEAVES + 1024, MOST_FIRST = 512, WAYS = 194 };
typedef struct { uint16_t x0, x1, y, z; } Run;                             // both ends in it
LIST(Run, Runs);
typedef struct {
    size_t n[3];                 // with one empty cell all round
    float cell;
    V3 lo;
    Flags full;                  // 1 skin, 2 inside
    Floats far;                  // of an empty cell: how many cells to the next full one
    Reals air;                   // of a row up to a cell: how much its air counts, the more the further it is from anything
    Ids deep;                    // of a row up to a cell: how many are further off than a hull may stand
    double near;                 // in cells
    unsigned threads;
    V3 ways[WAYS];               // all round, for the ends of a cloud of points
} Cells;
#define WHERE(g, x, y, z) (((size_t)(z) * (g)->n[1] + (size_t)(y)) * (g)->n[0] + (size_t)(x))
static V3 middle(const Cells *g, size_t x, size_t y, size_t z) { return v3(g->lo.c[0] + ((float)x + .5f) * g->cell, g->lo.c[1] + ((float)y + .5f) * g->cell, g->lo.c[2] + ((float)z + .5f) * g->cell); }

// ---- the model as cells
/// Whether a triangle goes through a box of half a side `h` about `mid`: no way of the thirteen parts them.
static bool through(const V3 p[3], V3 mid, float h) {
    V3 q[3], e[3];
    for (int k = 0; k < 3; k++) q[k] = sub(p[k], mid);
    for (int k = 0; k < 3; k++) e[k] = sub(q[(k + 1) % 3], q[k]);
    for (int a = 0; a < 3; a++) if (leastf(q[0].c[a], leastf(q[1].c[a], q[2].c[a])) > h || mostf(q[0].c[a], mostf(q[1].c[a], q[2].c[a])) < -h) return false;
    const V3 n = cross(e[0], e[1]);
    if (fabsf(dot(n, q[0])) > h * (fabsf(n.c[0]) + fabsf(n.c[1]) + fabsf(n.c[2]))) return false;
    for (int a = 0; a < 3; a++) for (int k = 0; k < 3; k++) {
        const int b = (a + 1) % 3, c = (a + 2) % 3;
        const float x = q[k].c[c] * e[k].c[b] - q[k].c[b] * e[k].c[c], y = q[(k + 2) % 3].c[c] * e[k].c[b] - q[(k + 2) % 3].c[b] * e[k].c[c], r = h * (fabsf(e[k].c[b]) + fabsf(e[k].c[c]));
        if (leastf(x, y) > r || mostf(x, y) < -r) return false;
    }
    return true;
}
static size_t cell_of(const Cells *g, float x, int k) { const double i = floor((double)(x - g->lo.c[k]) / (double)g->cell); return i <= 0. ? 0 : (size_t)least(i, (double)g->n[k] - 1.); }
static void skin(Cells *g, V3s at, Tris tris) {
    const float h = g->cell * .5f * 1.0001f;
    for (size_t t = 0; t < tris.n; t++) {
        V3 p[3];
        for (int k = 0; k < 3; k++) p[k] = AT(at, tris.p[t].v[k]);
        const V3 lo = lower(p[0], lower(p[1], p[2])), hi = upper(p[0], upper(p[1], p[2]));
        size_t a[3], b[3];
        for (int k = 0; k < 3; k++) { a[k] = cell_of(g, lo.c[k], k); b[k] = cell_of(g, hi.c[k], k); }
        const bool one = a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
        for (size_t z = a[2]; z <= b[2]; z++) for (size_t y = a[1]; y <= b[1]; y++) for (size_t x = a[0]; x <= b[0]; x++) {
            uint8_t *is = &AT(g->full, WHERE(g, x, y, z));
            if (!*is && (one || through(p, middle(g, x, y, z), h))) *is = 1;
        }
    }
}
/// What closes a model that nobody meant to be open: where its skin ends in a ring that looks down, as under a rock, or in the side of its box, as the back of what stands at a wall
/// does, unless one looks through it to the other side. A cup that is a sheet looks up, and stays open. `out`: triangles over those rings, with points of their own behind `at`.
static void shut_over(Mem *own, V3s *at, const Mesh *one, const EdgeMap *e, V3 lo, V3 hi, Tris *out) {
    typedef struct { Ids at; D3 way, mid; double long_; int side; } Ring;
    LIST(Ring, Rings);
    Rings rings = {0};
    Ids next = {0};
    const float near = .02f * mostf(hi.c[0] - lo.c[0], mostf(hi.c[1] - lo.c[1], hi.c[2] - lo.c[2]));
    const size_t n = one->at.n;
    SIZED(own, next, n);
    FILL(next, UINT32_MAX);
    // Against the way its triangle goes, so that what is laid over it goes on as that does.
    for (size_t i = 0; i < e->ends.n; i++) if (edge_kind(e, one, i) == EDGE_OPEN) {
        const uint32_t c = AT(e->corners, AT(e->start, i)), f = AT(e->corner_face, c), last = AT(one->from, f + 1);
        next.p[AT(one->corners, c + 1 < last ? c + 1 : AT(one->from, f))] = AT(one->corners, c);
    }
    for (size_t i = 0; i < n; i++) {
        Ring r = {.side = -1};
        for (uint32_t v = (uint32_t)i; next.p[v] != UINT32_MAX;) { PUSH(own, r.at, v); const uint32_t to = next.p[v]; next.p[v] = UINT32_MAX; v = to; if (v == i) { r.side = 6; break; } }
        if (r.side < 0 || r.at.n < 3) continue;
        for (size_t k = 0; k < r.at.n; k++) r.mid = dadd(r.mid, wide(at->p[r.at.p[k]]));
        r.mid = dmul(r.mid, 1. / (double)r.at.n);
        for (size_t k = 0; k < r.at.n; k++) { const D3 a = dsub(wide(at->p[r.at.p[k]]), r.mid), b = dsub(wide(at->p[r.at.p[(k + 1) % r.at.n]]), r.mid); r.way = dadd(r.way, dmul(dcross(a, b), .5)); }
        const double big = dlen(r.way);
        for (int s = 0; s < 4; s++) {
            bool all = fabs(r.way.c[s / 2]) > .8 * big && (r.way.c[s / 2] > 0.) == (s % 2 == 1);
            for (size_t k = 0; k < r.at.n && all; k++) all = fabsf(at->p[r.at.p[k]].c[s / 2] - (s % 2 ? hi : lo).c[s / 2]) < near;
            if (all && big > .25 * (double)(hi.c[(s / 2 + 1) % 3] - lo.c[(s / 2 + 1) % 3]) * (double)(hi.c[(s / 2 + 2) % 3] - lo.c[(s / 2 + 2) % 3])) r.side = s;
        }
        if (r.way.c[2] < -.7 * big && big > 0.) r.side = 5;
        if (r.side < 6) PUSH(own, rings, r);
    }
    for (size_t i = 0; i < rings.n; i++) {
        const Ring *r = &rings.p[i];
        bool through_ = false;
        for (size_t k = 0; k < rings.n; k++) through_ |= r->side < 4 && rings.p[k].side == (r->side ^ 1);
        if (through_) continue;
        const uint32_t mid = (uint32_t)at->n;
        PUSH(own, *at, v3((float)r->mid.c[0], (float)r->mid.c[1], (float)r->mid.c[2]));
        for (size_t k = 0; k < r->at.n; k++) PUSH(own, *out, ((Tri){{mid, r->at.p[k], r->at.p[(k + 1) % r->at.n]}}));
    }
}
/// Air comes in from all sides but the ground; what it does not get to is inside.
static void inside(Mem *own, Cells *g) {
    Ids open = {0};
    Flags seen = {0};
    const size_t *n = g->n, all = g->full.n;
    SIZED(own, seen, all);
    FILL(seen, 0);
#define OPEN(x, y, z) do { const size_t to_ = WHERE(g, x, y, z); if (!AT(g->full, to_) && !seen.p[to_]) { seen.p[to_] = 1; PUSH(own, open, (uint32_t)to_); } } while (0)
    for (size_t z = 1; z < n[2]; z++) for (size_t y = 0; y < n[1]; y++) for (size_t x = 0; x < n[0]; x++) {
        if (x && y && x + 1 < n[0] && y + 1 < n[1] && z + 1 < n[2]) { x = n[0] - 2; continue; }
        OPEN(x, y, z);
    }
    while (open.n) {
        const size_t i = open.p[--open.n], x = i % n[0], y = i / n[0] % n[1], z = i / (n[0] * n[1]);
        // No way under it.
        if (x) OPEN(x - 1, y, z);
        if (x + 1 < n[0]) OPEN(x + 1, y, z);
        if (y) OPEN(x, y - 1, z);
        if (y + 1 < n[1]) OPEN(x, y + 1, z);
        if (z > 1) OPEN(x, y, z - 1);
        if (z + 1 < n[2]) OPEN(x, y, z + 1);
    }
#undef OPEN
    for (size_t z = 1; z + 1 < n[2]; z++) for (size_t y = 1; y + 1 < n[1]; y++) for (size_t x = 1; x + 1 < n[0]; x++) { const size_t i = WHERE(g, x, y, z); if (!g->full.p[i] && !seen.p[i]) g->full.p[i] = 2; }
    LET_GO(own, seen);
    LET_GO(own, open);
}
/// One row of squares of how far, each the least of those of the row and how far that is off (Felzenszwalb and Huttenlocher).
static void lowest(const float *f, float *d, size_t n, uint32_t *v, float *z) {
    size_t k = 0;
    v[0] = 0; z[0] = -FLT_MAX; z[1] = FLT_MAX;
    for (size_t q = 1; q < n; q++) {
        float s;
        for (;;) {
            const float a = (float)v[k], b = (float)q;
            s = ((f[q] + b * b) - (f[v[k]] + a * a)) / (2.f * b - 2.f * a);
            if (s > z[k] || !k) break;
            k--;
        }
        if (s > z[k]) k++;
        v[k] = (uint32_t)q; z[k] = k ? s : -FLT_MAX; z[k + 1] = FLT_MAX;
    }
    k = 0;
    for (size_t q = 0; q < n; q++) { while (z[k + 1] < (float)q) k++; const float a = (float)q - (float)v[k]; d[q] = a * a + f[v[k]]; }
}
typedef struct { Cells *g; int axis; } Pass;
static void passes(void *of, size_t from, size_t to) {
    const Pass *w = of;
    Cells *g = w->g;
    const size_t n = g->n[w->axis], step = w->axis == 0 ? 1 : w->axis == 1 ? g->n[0] : g->n[0] * g->n[1], other = w->axis == 0 ? g->n[1] : g->n[0];
    float f[LONGEST + 2], d[LONGEST + 2], z[LONGEST + 3];
    uint32_t v[LONGEST + 2];
    if (n > LONGEST + 2) give_up("more cells in a row than there is room for");
    for (size_t i = from; i < to; i++) {
        const size_t a = i % other, b = i / other, at = w->axis == 0 ? WHERE(g, 0, a, b) : w->axis == 1 ? WHERE(g, a, 0, b) : WHERE(g, a, b, 0);
        if (at + (n - 1) * step >= g->far.n) give_up("a row of cells past the last");
        float *p = g->far.p + at;
        for (size_t k = 0; k < n; k++) f[k] = p[k * step];
        lowest(f, d, n, v, z);
        for (size_t k = 0; k < n; k++) p[k * step] = d[k];
    }
}
static const char *cells_of(Mem *m, V3s at, Tris tris, double near, unsigned threads, Cells *g) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = mul(lo, -1.f);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) { const V3 p = AT(at, tris.p[t].v[k]); for (int c = 0; c < 3; c++) if (!isfinite(p.c[c]) || fabsf(p.c[c]) > 1e7f) return "a point of it is nowhere"; lo = lower(lo, p); hi = upper(hi, p); }
    if (!tris.n) return "it has no triangle";
    const V3 s = sub(hi, lo);
    const double big = (double)mostf(s.c[0], mostf(s.c[1], s.c[2]));
    if (!(big > 1e-6)) return "it is no larger than a point";
    double cell = most(big / (LONGEST - 4), cbrt(most((double)s.c[0], big * .004) * most((double)s.c[1], big * .004) * most((double)s.c[2], big * .004) / (double)CELLS));
    *g = (Cells){.threads = threads};
    for (int i = 0; i < WAYS; i++) {
        const double z = 1. - (2. * i + 1.) / (WAYS - 26), r = sqrt(most(1. - z * z, 0.)), a = 2.39996322972865332 * i;
        const int q = i - (WAYS - 26), k = q + (q >= 13);                       // the last 26: axes, edges and corners of a cube
        g->ways[i] = q < 0 ? v3((float)(r * cos(a)), (float)(r * sin(a)), (float)z) : unit(v3((float)(k % 3 - 1), (float)(k / 3 % 3 - 1), (float)(k / 9 - 1)));
    }
    for (;; cell *= 1.05) {
        size_t all = 1;
        for (int k = 0; k < 3; k++) { g->n[k] = (size_t)ceil((double)s.c[k] / cell + .5) + 2; all *= g->n[k]; }
        if (all <= CELLS + CELLS / 4 && g->n[0] <= LONGEST && g->n[1] <= LONGEST && g->n[2] <= LONGEST) break;
    }
    g->cell = (float)cell;
    // The model in the middle of its cells, but on the ground: there it begins with one.
    for (int k = 0; k < 3; k++) g->lo.c[k] = k == 2 ? lo.c[2] - g->cell * 1.001f : (lo.c[k] + hi.c[k]) * .5f - (float)g->n[k] * g->cell * .5f;
    SIZED(m, g->full, g->n[0] * g->n[1] * g->n[2]);
    FILL(g->full, 0);
    skin(g, at, tris);
    Mem own;
    mem_open(&own);
    // Rings of edges with one triangle alone, of points that are one where they lie on one another.
    const Mesh bare = mesh_of_tris(&own, at, tris), one = mesh_weld(&own, &bare, (float)(big * 1e-6), threads);
    const EdgeMap e = edges_of(&own, &one, threads);
    V3s more = {0};
    Tris over = {0};
    for (size_t i = 0; i < one.at.n; i++) PUSH(&own, more, one.at.p[i]);
    shut_over(&own, &more, &one, &e, lo, hi, &over);
    skin(g, more, over);
    inside(&own, g);
    mem_close(&own);
    SIZED(m, g->far, g->full.n);
    for (size_t i = 0; i < g->far.n; i++) g->far.p[i] = g->full.p[i] ? 0.f : 1e12f;
    for (int k = 0; k < 3; k++) share(k == 0 ? g->n[1] * g->n[2] : k == 1 ? g->n[0] * g->n[2] : g->n[0] * g->n[1], 256, threads, passes, &(Pass){g, k});
    // By itself: a twentieth of its size, but no more than a third of what somebody gets through sideways, nor less than what the cells show.
    g->near = most((near > 0. ? near : least(big * .05, .15)) / cell, 1.6);
    SIZED(m, g->air, g->full.n);
    SIZED(m, g->deep, g->full.n);
    for (size_t row = 0; row < g->full.n; row += g->n[0]) {
        double air = 0.;
        uint32_t deep = 0;
        for (size_t x = 0; x < g->n[0]; x++) {
            // The skin lies somewhere in its cell: half a one is nobody's.
            const double d = g->full.p[row + x] ? 0. : most(sqrt((double)g->far.p[row + x]) - .5, 0.), by = d / g->near;
            air += by * by;
            deep += d > g->near;
            g->air.p[row + x] = air;
            g->deep.p[row + x] = deep;
            g->far.p[row + x] = (float)d;
        }
    }
    return NULL;
}

// ---- pieces
typedef struct { D3 n; double d; } Side;                                   // n . p <= d is within; places in cells
LIST(Side, Sides);
/// `leaf`: which end of the tree of cuts it is; `in`: which piece it is of now.
typedef struct { Runs runs; V3s at; double air; size_t deep, many; uint32_t node; } Piece;
LIST(Piece, Pieces);
/// A cut and what came of it on each side of it; a piece that was not cut has neither. The first has no cut and all there is on one side.
typedef struct { bool cut; Side by; Ids side[2]; uint32_t under; } Knot;
LIST(Knot, Knots);

static int by_place(const V2 *a, const V2 *b) { return a->c[0] < b->c[0] || (a->c[0] == b->c[0] && a->c[1] < b->c[1]); }
/// The corners of what lies in one plane, with those of its row ends that no other lies outside of.
static void flat_hull(Mem *own, V2s *of, V2s *spare, float z, V3s *out) {
    // Rows come from below up, so its points are sorted already, but for the two ends of a row that is cut in pieces.
    for (size_t i = 1; i < of->n; i++) for (size_t k = i; k && by_place(&of->p[k], &of->p[k - 1]); k--) { const V2 x = of->p[k]; of->p[k] = of->p[k - 1]; of->p[k - 1] = x; }
    for (int side = 0; side < 2; side++) {
        spare->n = 0;
        for (size_t i = 0; i < of->n; i++) {
            const V2 p = of->p[side ? of->n - 1 - i : i];
            while (spare->n > 1) {
                const V2 a = spare->p[spare->n - 2], b = spare->p[spare->n - 1];
                if ((b.c[0] - a.c[0]) * (p.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (p.c[0] - a.c[0]) > 0.f) break;
                spare->n--;
            }
            PUSH(own, *spare, p);
        }
        for (size_t i = 0; i + 1 < spare->n || (i < spare->n && of->n == 1); i++) PUSH(own, *out, v3(spare->p[i].c[1], spare->p[i].c[0], z));
    }
}
/// The points its hull is made by: a little about the middle of each cell at an end, so that what is one cell thick has a hull too.
static V3s ends_of(Mem *own, const Runs *l) {
    static const float OFF = .3f;
    V3s out = {0};
    V2s flat = {0}, spare = {0};
    for (size_t i = 0, to; i < l->n; i = to) {
        flat.n = 0;
        for (to = i; to < l->n && l->p[to].z == l->p[i].z; to++) {
            const Run *r = &l->p[to];
            // Of a row only its first and its last end.
            const bool first = to == i || l->p[to - 1].y != r->y, last = to + 1 == l->n || l->p[to + 1].z != r->z || l->p[to + 1].y != r->y;
            for (int s = -1; s < 2; s += 2) {
                if (first) PUSH(own, flat, ((V2){{(float)r->y + OFF * (float)s, (float)r->x0 - OFF}}));
                if (last) PUSH(own, flat, ((V2){{(float)r->y + OFF * (float)s, (float)r->x1 + OFF}}));
            }
        }
        const size_t from = out.n;
        flat_hull(own, &flat, &spare, (float)l->p[i].z - OFF, &out);
        for (size_t k = from, n = out.n; k < n; k++) PUSH(own, out, v3(out.p[k].c[0], out.p[k].c[1], (float)l->p[i].z + OFF));
    }
    return out;
}
static void sides_of(Mem *own, const Hull *h, Sides *out) {
    D3 mid = d3(0., 0., 0.);
    for (size_t i = 0; i < h->at.n; i++) mid = dadd(mid, wide(h->at.p[i]));
    mid = dmul(mid, 1. / (double)(h->at.n ? h->at.n : 1));
    for (size_t t = 0; t < h->tris.n; t++) {
        const D3 a = wide(AT(h->at, h->tris.p[t].v[0])), b = wide(AT(h->at, h->tris.p[t].v[1])), c = wide(AT(h->at, h->tris.p[t].v[2]));
        D3 n = dcross(dsub(b, a), dsub(c, a));
        const double l = dlen(n);
        if (!(l > 1e-12)) continue;
        n = dmul(n, 1. / l);
        double d = ddot(n, a);
        if (ddot(n, mid) > d) { n = dmul(n, -1.); d = -d; }
        PUSH(own, *out, ((Side){n, d}));
    }
}
/// Of the row of cells at y and z those whose middles are within all sides: false for none.
static bool row_in(const Sides *s, double y, double z, size_t n, size_t *from, size_t *to) {
    double lo = 0., hi = (double)n - 1.;
    for (size_t i = 0; i < s->n && lo <= hi; i++) {
        const D3 *w = &s->p[i].n;
        const double r = s->p[i].d - w->c[1] * y - w->c[2] * z;
        if (w->c[0] > 1e-9) hi = least(hi, r / w->c[0]);
        else if (w->c[0] < -1e-9) lo = most(lo, r / w->c[0]);
        else if (r < 0.) return false;
    }
    if (!(lo <= hi)) return false;
    *from = (size_t)ceil(lo);
    *to = (size_t)floor(hi);
    return *from <= *to && *to < n;
}
static double air_in(const Cells *g, const Hull *h, size_t *deep) {
    Mem own;
    mem_open(&own);
    Sides s = {0};
    sides_of(&own, h, &s);
    V3 lo = h->at.p[0], hi = lo;
    for (size_t i = 0; i < h->at.n; i++) { lo = lower(lo, h->at.p[i]); hi = upper(hi, h->at.p[i]); }
    double air = 0.;
    *deep = 0;
    for (size_t z = place((double)lo.c[2]); z <= place((double)hi.c[2]) && z < g->n[2]; z++) for (size_t y = place((double)lo.c[1]); y <= place((double)hi.c[1]) && y < g->n[1]; y++) {
        size_t a, b;
        if (!row_in(&s, (double)y, (double)z, g->n[0], &a, &b)) continue;
        const size_t row = WHERE(g, 0, y, z);
        air += AT(g->air, row + b) - (a ? AT(g->air, row + a - 1) : 0.);
        *deep += AT(g->deep, row + b) - (a ? AT(g->deep, row + a - 1) : 0u);
    }
    mem_close(&own);
    return air;
}
/// What its hull costs, and that hull's corners in place of its own points.
static void weighed(Mem *m, const Cells *g, V3s of, V3s *at, double *air, size_t *deep) {
    Mem own;
    mem_open(&own);
    // Of many points those that lie furthest out in some two hundred ways: a hundredth less than all of them hold, and a hundred times as soon.
    if (of.n > WAYS) {
        V3s some = {0};
        Flags in = {0};
        float along[256] = {0};
        SIZED(&own, in, of.n);
        FILL(in, 0);
        for (int w = 0; w < WAYS; w++) {
            const V3 a = g->ways[w];
            float top_ = -FLT_MAX;
            size_t best = 0;
            for (size_t from = 0; from < of.n; from += 256) {
                const size_t n = of.n - from < 256 ? of.n - from : 256;
                const V3 *p = of.p + from;
                for (size_t i = 0; i < n; i++) along[i] = p[i].c[0] * a.c[0] + p[i].c[1] * a.c[1] + p[i].c[2] * a.c[2];
                for (size_t i = 0; i < n; i++) if (along[i] > top_) { top_ = along[i]; best = from + i; }
            }
            if (!in.p[best]) { in.p[best] = 1; PUSH(&own, some, of.p[best]); }
        }
        of = some;
    }
    Hull h;
    *at = (V3s){0};
    *air = 0.;
    *deep = 0;
    if (hull_sound(&own, of, &h) && h.at.n) { *air = air_in(g, &h, deep); for (size_t i = 0; i < h.at.n; i++) PUSH(m, *at, h.at.p[i]); }
    else for (size_t i = 0; i < of.n; i++) PUSH(m, *at, of.p[i]);
    mem_close(&own);
}
static size_t cells_in(const Runs *l) { size_t n = 0; for (size_t i = 0; i < l->n; i++) n += (size_t)(l->p[i].x1 - l->p[i].x0) + 1; return n; }
static uint32_t top(Ids *l, uint32_t i) { while (AT(*l, i) != i) { l->p[i] = l->p[l->p[i]]; i = l->p[i]; } return i; }
/// What of some rows hangs together, corners too; each in the order of its rows.
static void apart(Mem *m, const Cells *g, const Runs *l, Pieces *out) {
    Mem own;
    mem_open(&own);
    Ids of = {0}, row = {0}, slot = {0};
    const size_t rows = g->n[1] * g->n[2], first = out->n;
    SIZED(&own, of, l->n);
    for (size_t i = 0; i < l->n; i++) of.p[i] = (uint32_t)i;
    SIZED(&own, row, rows + 1);
    for (size_t r = 0, i = 0; r <= rows; r++) { while (i < l->n && (size_t)l->p[i].z * g->n[1] + l->p[i].y < r) i++; row.p[r] = (uint32_t)i; }
    static const int BESIDE[4][2] = {{-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
    for (size_t i = 0; i < l->n; i++) for (int k = 0; k < 4; k++) {
        const Run *a = &l->p[i];
        const long y = (long)a->y + BESIDE[k][0], z = (long)a->z + BESIDE[k][1];
        if (y < 0 || z < 0 || y >= (long)g->n[1]) continue;
        const size_t r = (size_t)z * g->n[1] + (size_t)y;
        for (size_t j = AT(row, r); j < AT(row, r + 1); j++) {
            const Run *b = &AT(*l, j);
            if (b->x0 > a->x1 + 1) break;
            if (b->x1 + 1 < a->x0) continue;
            const uint32_t p = top(&of, (uint32_t)i), q = top(&of, (uint32_t)j);
            if (p != q) of.p[p > q ? p : q] = p < q ? p : q;
        }
    }
    SIZED(&own, slot, l->n);
    FILL(slot, UINT32_MAX);
    for (size_t i = 0; i < l->n; i++) {
        const uint32_t t = top(&of, (uint32_t)i);
        if (slot.p[t] == UINT32_MAX) { slot.p[t] = (uint32_t)(out->n - first); PUSH(m, *out, ((Piece){0})); }
        PUSH(m, out->p[first + slot.p[t]].runs, l->p[i]);
    }
    for (size_t i = first; i < out->n; i++) out->p[i].many = cells_in(&out->p[i].runs);
    mem_close(&own);
}
/// The rows of each side of a cut.
static void halves(Mem *own, const Runs *l, const Side *by, Runs out[2]) {
    for (size_t i = 0; i < l->n; i++) {
        const Run r = l->p[i];
        const double x = by->n.c[0], c = by->d - by->n.c[1] * (double)r.y - by->n.c[2] * (double)r.z;
        if (fabs(x) < 1e-9) { PUSH(own, out[c < 0.], r); continue; }
        const double at = c / x;                                          // up to there it is within where x > 0, from there on where it is less
        const int low = x > 0. ? 0 : 1;
        if (at < (double)r.x0) PUSH(own, out[!low], r);
        else if (at >= (double)r.x1) PUSH(own, out[low], r);
        else { const uint16_t last = (uint16_t)floor(at); PUSH(own, out[low], ((Run){r.x0, last, r.y, r.z})); PUSH(own, out[!low], ((Run){(uint16_t)(last + 1), r.x1, r.y, r.z})); }
    }
}
typedef struct { const Cells *g; const Piece *of; const Sides *all; Reals air; } Trying;
static void tried(void *of, size_t from, size_t to) {
    Trying *w = of;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        Runs half[2] = {0};
        halves(&own, &w->of->runs, &w->all->p[i], half);
        double air = 0.;
        if (!half[0].n || !half[1].n) air = INFINITY;
        for (int s = 0; s < 2 && isfinite(air); s++) {
            Pieces l = {0};
            apart(&own, w->g, &half[s], &l);
            for (size_t k = 0; k < l.n; k++) {
                V3s at;
                double a;
                size_t deep;
                weighed(&own, w->g, ends_of(&own, &l.p[k].runs), &at, &a, &deep);
                // Each more is one more to bump into.
                air += a + (deep ? 1. : 0.);
            }
        }
        // A ring in halves has as much air in it as before, and only its quarters have less: so of cuts that gain little the one through its middle is taken.
        const double a = (double)cells_in(&half[0]), b = (double)cells_in(&half[1]);
        w->air.p[i] = air + .1 * w->of->air * fabs(a - b) / (a + b);
        mem_close(&own);
    }
}
/// Where a piece may be cut: across each axis where it grows or shrinks most from one slice to the next, at its quarters, and along the model's own faces.
static Sides cuts_of(Mem *own, const Cells *g, const Piece *p, const Sides *faces) {
    Sides out = {0};
    Ids many[3] = {0};
    size_t lo[3] = {SIZE_MAX, SIZE_MAX, SIZE_MAX}, hi[3] = {0, 0, 0};
    for (int k = 0; k < 3; k++) { SIZED(own, many[k], g->n[k] + 1); FILL(many[k], 0); }
    for (size_t i = 0; i < p->runs.n; i++) {
        const Run *r = &p->runs.p[i];
        const uint32_t n = (uint32_t)(r->x1 - r->x0) + 1;
        AT(many[1], r->y) += n;
        AT(many[2], r->z) += n;
        for (size_t x = r->x0; x <= r->x1; x++) AT(many[0], x)++;
    }
    for (int k = 0; k < 3; k++) {
        for (size_t i = 0; i < g->n[k]; i++) if (many[k].p[i]) { if (lo[k] == SIZE_MAX) lo[k] = i; hi[k] = i; }
        if (lo[k] == SIZE_MAX || lo[k] == hi[k]) continue;
        Flags done = {0};
        SIZED(own, done, g->n[k] + 1);
        FILL(done, 0);
        D3 way = d3(k == 0, k == 1, k == 2);
        for (int tries = 0; tries < 9; tries++) {
            size_t best = SIZE_MAX;
            uint32_t most_ = 0;
            for (size_t i = lo[k]; i < hi[k]; i++) {
                const uint32_t a = many[k].p[i], b = many[k].p[i + 1], d = a > b ? a - b : b - a;
                if (!done.p[i] && d > most_) { most_ = d; best = i; }
            }
            if (best == SIZE_MAX) break;
            for (size_t i = best > lo[k] ? best - 1 : best; i <= best + 1; i++) done.p[i] = 1;
            PUSH(own, out, ((Side){way, (double)best + .5}));
        }
        for (size_t q = 1; q < 4; q++) { const size_t i = lo[k] + (hi[k] - lo[k]) * q / 4; if (i < hi[k] && !done.p[i]) { done.p[i] = 1; PUSH(own, out, ((Side){way, (double)i + .5})); } }
    }
    for (size_t i = 0; i < faces->n; i++) PUSH(own, out, faces->p[i]);
    // And slantwise between two axes: what is round is parted as a cake.
    if (lo[0] == SIZE_MAX) return out;
    for (int k = 0; k < 3; k++) for (int turned = -1; turned < 2; turned += 2) for (int q = 1; q < 4; q++) {
        D3 way = d3(0., 0., 0.), a = d3((double)lo[0], (double)lo[1], (double)lo[2]), b = d3((double)hi[0], (double)hi[1], (double)hi[2]);
        way.c[(k + 1) % 3] = .70710678118654752;
        way.c[(k + 2) % 3] = .70710678118654752 * turned;
        if (turned < 0) { const double x = a.c[(k + 2) % 3]; a.c[(k + 2) % 3] = b.c[(k + 2) % 3]; b.c[(k + 2) % 3] = x; }
        PUSH(own, out, ((Side){way, ddot(way, dadd(dmul(a, 1. - q * .25), dmul(b, q * .25)))}));
    }
    return out;
}
/// The planes that most of its skin lies in, but for those across an axis.
static Sides faces_of_it(Mem *m, const Cells *g, V3s at, Tris tris) {
    Mem own;
    mem_open(&own);
    Keyeds l = {0}, spare = {0};
    LIST(Side, All);
    All all = {0};
    Reals area = {0};
    Sides out = {0};
    for (size_t t = 0; t < tris.n; t++) {
        const D3 a = wide(at.p[tris.p[t].v[0]]), b = wide(at.p[tris.p[t].v[1]]), c = wide(at.p[tris.p[t].v[2]]);
        D3 n = dcross(dsub(b, a), dsub(c, a));
        const double two_ = dlen(n);
        // Small ones are of something round.
        if (!(two_ > 40. * (double)g->cell * (double)g->cell)) continue;
        n = dmul(n, 1. / two_);
        int k = 0;
        for (int i = 1; i < 3; i++) if (fabs(n.c[i]) > fabs(n.c[k])) k = i;
        if (n.c[k] < 0.) n = dmul(n, -1.);
        if (n.c[k] > .9998) continue;
        // In cells, whose middles are whole numbers.
        const D3 p = dsub(dmul(dsub(a, wide(g->lo)), 1. / (double)g->cell), d3(.5, .5, .5));
        const double d = ddot(n, p);
        uint64_t key = 0;
        for (int i = 0; i < 3; i++) key = key * 401 + (uint64_t)lround((n.c[i] + 1.) * 100.);
        key = key * 4096 + (uint64_t)(lround(d) + 2048);
        PUSH(&own, l, ((Keyed){key, (uint32_t)all.n}));
        PUSH(&own, all, ((Side){n, d}));
        PUSH(&own, area, two_);
    }
    sort_keyed(&own, &l, &spare, 1);
    Reals sum = {0};
    Ids first = {0};
    for (size_t i = 0; i < l.n; i++) { if (!i || l.p[i].key != l.p[i - 1].key) { PUSH(&own, sum, 0.); PUSH(&own, first, l.p[i].v); } sum.p[sum.n - 1] += area.p[l.p[i].v]; }
    for (int k = 0; k < FACES; k++) {
        size_t best = SIZE_MAX;
        for (size_t i = 0; i < sum.n; i++) if (sum.p[i] > 0. && (best == SIZE_MAX || sum.p[i] > sum.p[best])) best = i;
        if (best == SIZE_MAX) break;
        sum.p[best] = 0.;
        PUSH(m, out, all.p[first.p[best]]);
    }
    mem_close(&own);
    return out;
}
/// Its pieces at the end of each cut, and which node of the tree of cuts each is.
static void parted(Mem *m, const Cells *g, const Sides *faces, Pieces *out, Knots *tree) {
    Runs all = {0};
    for (size_t z = 0; z < g->n[2]; z++) for (size_t y = 0; y < g->n[1]; y++) for (size_t x = 0; x < g->n[0]; x++) {
        const size_t row = WHERE(g, 0, y, z);
        if (!g->full.p[row + x]) continue;
        const size_t from = x;
        while (x + 1 < g->n[0] && g->full.p[row + x + 1]) x++;
        PUSH(m, all, ((Run){(uint16_t)from, (uint16_t)x, (uint16_t)y, (uint16_t)z}));
    }
    PUSH(m, *tree, ((Knot){.under = UINT32_MAX}));
    Pieces l = {0};
    apart(m, g, &all, &l);
    // What is too small to be felt is left out: a screw that lies by itself, a leaf.
    size_t largest = 0;
    for (size_t i = 0; i < l.n; i++) largest = l.p[i].many > largest ? l.p[i].many : largest;
    for (size_t i = 0; i < l.n && out->n < MOST_FIRST; i++) {
        Piece *p = &l.p[i];
        if (p->many < largest / 400) {
            uint16_t lo[3] = {UINT16_MAX, UINT16_MAX, UINT16_MAX}, hi[3] = {0};
            size_t wide_ = 0;
            for (size_t r = 0; r < p->runs.n; r++) { const Run *q = &p->runs.p[r]; const uint16_t a[3] = {q->x0, q->y, q->z}, b[3] = {q->x1, q->y, q->z}; for (int k = 0; k < 3; k++) { if (a[k] < lo[k]) lo[k] = a[k]; if (b[k] > hi[k]) hi[k] = b[k]; } }
            for (int k = 0; k < 3; k++) if ((size_t)(hi[k] - lo[k] + 1) > wide_) wide_ = (size_t)(hi[k] - lo[k] + 1);
            size_t all_ = 0;
            for (int k = 0; k < 3; k++) if (g->n[k] > all_) all_ = g->n[k];
            if (wide_ * 40 < all_) continue;
        }
        weighed(m, g, ends_of(m, &p->runs), &p->at, &p->air, &p->deep);
        p->node = (uint32_t)tree->n;
        PUSH(m, tree->p[0].side[0], p->node);
        PUSH(m, *tree, ((Knot){.under = 0}));
        PUSH(m, *out, *p);
    }
    while (out->n < LEAVES) {
        size_t worst = SIZE_MAX;
        for (size_t i = 0; i < out->n; i++) if (out->p[i].deep > 1 && (worst == SIZE_MAX || out->p[i].air > out->p[worst].air)) worst = i;
        if (worst == SIZE_MAX) break;
        Mem own;
        mem_open(&own);
        const Piece was = out->p[worst];
        const Sides cuts = cuts_of(&own, g, &was, faces);
        Trying w = {.g = g, .of = &was, .all = &cuts};
        SIZED(&own, w.air, cuts.n);
        share(cuts.n, 1, g->threads, tried, &w);
        size_t best = SIZE_MAX;
        for (size_t i = 0; i < cuts.n; i++) if (isfinite(w.air.p[i]) && (best == SIZE_MAX || w.air.p[i] < w.air.p[best])) best = i;
        if (best == SIZE_MAX) { out->p[worst].deep = 0; mem_close(&own); continue; }
        const Side by = cuts.p[best];
        Runs half[2] = {0};
        halves(&own, &was.runs, &by, half);
        tree->p[was.node].cut = true;
        tree->p[was.node].by = by;
        bool first = true;
        for (int s = 0; s < 2; s++) {
            Pieces two_ = {0};
            apart(m, g, &half[s], &two_);
            for (size_t k = 0; k < two_.n; k++) {
                Piece *p = &two_.p[k];
                weighed(m, g, ends_of(&own, &p->runs), &p->at, &p->air, &p->deep);
                p->node = (uint32_t)tree->n;
                PUSH(m, tree->p[was.node].side[s], p->node);
                PUSH(m, *tree, ((Knot){.under = was.node}));
                if (first) out->p[worst] = *p; else PUSH(m, *out, *p);
                first = false;
            }
        }
        mem_close(&own);
    }
}
/// Pairs joined again: as long as one hull stands off no further than it may, and then until there are no more than `most_`. `in`: of each piece, which it became.
typedef struct { V3s at; double air; size_t deep; bool gone; } Joined;
LIST(Joined, Joineds);
typedef struct { const Cells *g; const Joineds *l; size_t one; Reals air; Ids deep; } Pairs;
static void paired(void *of, size_t from, size_t to) {
    Pairs *w = of;
    for (size_t i = from; i < to; i++) {
        w->air.p[i] = INFINITY;
        w->deep.p[i] = 0;
        if (i == w->one || w->l->p[i].gone) continue;
        Mem own;
        mem_open(&own);
        V3s both = {0}, at;
        const V3s *x = &w->l->p[w->one].at, *y = &w->l->p[i].at;
        for (size_t k = 0; k < x->n; k++) PUSH(&own, both, x->p[k]);
        for (size_t k = 0; k < y->n; k++) PUSH(&own, both, y->p[k]);
        double air;
        size_t deep;
        weighed(&own, w->g, both, &at, &air, &deep);
        w->air.p[i] = air - w->l->p[w->one].air - w->l->p[i].air;
        w->deep.p[i] = (uint32_t)deep;
        mem_close(&own);
    }
}
static size_t joined(Mem *m, const Cells *g, const Pieces *of, size_t most_, Ids *in) {
    Mem own;
    mem_open(&own);
    Joineds l = {0};
    const size_t n = of->n;
    size_t left = n;
    for (size_t i = 0; i < n; i++) { V3s at = {0}; for (size_t k = 0; k < of->p[i].at.n; k++) PUSH(&own, at, of->p[i].at.p[k]); PUSH(&own, l, ((Joined){at, of->p[i].air, of->p[i].deep, false})); PUSH(m, *in, (uint32_t)i); }
    // What each pair would cost; one row and one column of it change with each that is joined.
    Reals air = {0};
    Ids deep = {0};
    SIZED(&own, air, n * n);
    SIZED(&own, deep, n * n);
    Pairs w = {.g = g, .l = &l};
    SIZED(&own, w.air, n);
    SIZED(&own, w.deep, n);
    for (size_t i = 0; i < n; i++) { w.one = i; share(n, 1, g->threads, paired, &w); for (size_t k = 0; k < n; k++) { air.p[i * n + k] = w.air.p[k]; deep.p[i * n + k] = w.deep.p[k]; } }
    while (left > 1) {
        size_t best = SIZE_MAX;
        // Where there may be no more, those first that shut nothing.
        for (int all = 0; all < 2 && best == SIZE_MAX; all++) {
            if (all && left <= most_) break;
            for (size_t i = 0; i < n; i++) if (!l.p[i].gone) for (size_t k = i + 1; k < n; k++) {
                if (l.p[k].gone || !isfinite(air.p[i * n + k]) || (!all && deep.p[i * n + k] > 1 && deep.p[i * n + k] > l.p[i].deep && deep.p[i * n + k] > l.p[k].deep)) continue;
                if (best == SIZE_MAX || air.p[i * n + k] < air.p[best]) best = i * n + k;
            }
        }
        if (best == SIZE_MAX) break;
        const size_t a = best / n, b = best % n;
        V3s both = {0};
        for (size_t k = 0; k < l.p[a].at.n; k++) PUSH(&own, both, l.p[a].at.p[k]);
        for (size_t k = 0; k < l.p[b].at.n; k++) PUSH(&own, both, l.p[b].at.p[k]);
        weighed(&own, g, both, &l.p[a].at, &l.p[a].air, &l.p[a].deep);
        l.p[b].gone = true;
        left--;
        for (size_t i = 0; i < n; i++) if (in->p[i] == b) in->p[i] = (uint32_t)a;
        w.one = a;
        share(n, 1, g->threads, paired, &w);
        for (size_t k = 0; k < n; k++) { air.p[a * n + k] = air.p[k * n + a] = w.air.p[k]; deep.p[a * n + k] = deep.p[k * n + a] = w.deep.p[k]; }
    }
    // Numbered anew, the largest first: 0, 1, 2 ..
    Ids slot = {0};
    size_t k = 0;
    SIZED(&own, slot, n);
    FILL(slot, UINT32_MAX);
    for (; k < left; k++) {
        size_t best = SIZE_MAX, many_ = 0;
        for (size_t i = 0; i < n; i++) if (!l.p[i].gone && slot.p[i] == UINT32_MAX) { size_t c = 0; for (size_t j = 0; j < n; j++) if (in->p[j] == i) c += of->p[j].many; if (best == SIZE_MAX || c > many_) { best = i; many_ = c; } }
        if (best == SIZE_MAX) break;
        slot.p[best] = (uint32_t)k;
    }
    for (size_t i = 0; i < n; i++) in->p[i] = AT(slot, in->p[i]);
    mem_close(&own);
    return left;
}

// ---- hulls of the model's own skin
typedef struct { Mem *own; const Cells *g; const Knots *tree; Ids leaf, group; V3s *to; } Down;
typedef struct { D3 p[12]; int n; } Poly;
static Poly clipped(const Poly *of, const Side *by, bool other) {
    Poly o = {.n = 0};
    const double s = other ? -1. : 1.;
    for (int i = 0; i < of->n; i++) {
        const D3 a = of->p[i], b = of->p[(i + 1) % of->n];
        const double x = s * (ddot(by->n, a) - by->d), y = s * (ddot(by->n, b) - by->d);
        if (x <= 0. && o.n < 12) o.p[o.n++] = a;
        if ((x < 0. && y > 0.) || (x > 0. && y < 0.)) { const double t = x / (x - y); if (o.n < 12) o.p[o.n++] = dadd(a, dmul(dsub(b, a), t)); }
    }
    return o;
}
/// Which of some nodes a place is of: by the cell nearest to it that hangs under one of them.
static uint32_t among(const Down *w, const Ids *of, D3 p, int far) {
    uint32_t best = UINT32_MAX;
    double near = INFINITY;
    for (int r = 0; r <= far && best == UINT32_MAX; r++) for (int i = 0; i < (2 * r + 1) * (2 * r + 1) * (2 * r + 1); i++) {
        const long q[3] = {lround(p.c[0]) + i % (2 * r + 1) - r, lround(p.c[1]) + i / (2 * r + 1) % (2 * r + 1) - r, lround(p.c[2]) + i / ((2 * r + 1) * (2 * r + 1)) - r};
        if (q[0] < 0 || q[1] < 0 || q[2] < 0 || q[0] >= (long)w->g->n[0] || q[1] >= (long)w->g->n[1] || q[2] >= (long)w->g->n[2]) continue;
        uint32_t node = AT(w->leaf, WHERE(w->g, q[0], q[1], q[2]));
        const D3 off = dsub(d3((double)q[0], (double)q[1], (double)q[2]), p);
        if (node == UINT32_MAX || ddot(off, off) >= near) continue;
        for (; node != UINT32_MAX; node = AT(*w->tree, node).under) {
            bool is = false;
            for (size_t k = 0; k < of->n && !is; k++) is = of->p[k] == node;
            if (is) break;
        }
        if (node != UINT32_MAX) { best = node; near = ddot(off, off); }
    }
    return best;
}
static void goes_down(Down *w, uint32_t node, const Poly *p) {
    const Knot *k = &AT(*w->tree, node);
    if (p->n < 3) return;
    if (!k->cut && node) {
        const uint32_t g = AT(w->group, node);
        if (g == UINT32_MAX) return;
        for (int i = 0; i < p->n; i++) PUSH(w->own, w->to[g], v3((float)p->p[i].c[0], (float)p->p[i].c[1], (float)p->p[i].c[2]));
        return;
    }
    for (int s = 0; s < (node ? 2 : 1); s++) {
        const Poly q = node ? clipped(p, &k->by, s) : *p;
        if (q.n < 3) continue;
        // What goes past a cut by less than a cell may be in no cell of this side: there it is a rag of what lies on the other, and no part of what is here.
        D3 mid = d3(0., 0., 0.), far = q.p[0];
        double off = -1.;
        for (int i = 0; i < q.n; i++) { const double d = node ? fabs(ddot(k->by.n, q.p[i]) - k->by.d) : 0.; if (d > off) { off = d; far = q.p[i]; } mid = dadd(mid, q.p[i]); }
        uint32_t to = among(w, &k->side[s], dmul(mid, 1. / q.n), 0);
        if (to == UINT32_MAX) to = among(w, &k->side[s], far, 0);
        if (to == UINT32_MAX && (!node || off > .9)) to = among(w, &k->side[s], far, 2);
        if (to != UINT32_MAX) goes_down(w, to, &q);
    }
}
/// How far a place is out of a hull; below 0 in it.
static double out_of(const Sides *s, D3 p) { double d = -INFINITY; for (size_t i = 0; i < s->n; i++) d = most(d, ddot(s->p[i].n, p) - s->p[i].d); return s->n ? d : INFINITY; }
/// Of very many places those that lie furthest out some way, a thousand of them all round: the others are within a thousandth of what these hold.
static V3s outer(Mem *m, V3s at) {
    enum { ROUND = 1200 };
    if (at.n < 3 * ROUND) return at;
    V3s out = {0};
    uint32_t last = UINT32_MAX;
    for (int w = 0; w < ROUND; w++) {
        const double z = 1. - (2. * w + 1.) / (double)ROUND, r = sqrt(most(1. - z * z, 0.)), a = w * 2.399963229728653;
        const V3 way = v3((float)(r * cos(a)), (float)(r * sin(a)), (float)z);
        uint32_t best = 0;
        float far = -INFINITY;
        for (size_t i = 0; i < at.n; i++) { const float d = dot(at.p[i], way); if (d > far) { far = d; best = (uint32_t)i; } }
        if (best != last) PUSH(m, out, at.p[best]);
        last = best;
    }
    return out;
}
/// A hull of fewer corners: from its ends on, always the corner that stands out most.
static bool plainer(Mem *m, V3s points, size_t corners, double near, ReadyHull *out) {
    Mem own;
    mem_open(&own);
    Hull full, h = {0};
    bool good = hull_sound(&own, outer(&own, points), &full);
    if (good && full.at.n > corners) {
        V3s some = {0};
        Flags in = {0};
        SIZED(&own, in, full.at.n);
        FILL(in, 0);
        for (int k = 0; k < 8 && some.n < corners; k++) {
            const V3 way = k < 6 ? v3(k / 2 == 0 ? (k % 2 ? 1.f : -1.f) : .01f, k / 2 == 1 ? (k % 2 ? 1.f : -1.f) : .02f, k / 2 == 2 ? (k % 2 ? 1.f : -1.f) : .03f) : k == 6 ? v3(1.f, 1.f, 1.f) : v3(-1.f, -1.f, 1.f);
            size_t best = 0;
            for (size_t i = 1; i < full.at.n; i++) if (dot(full.at.p[i], way) > dot(full.at.p[best], way)) best = i;
            if (!in.p[best]) { in.p[best] = 1; PUSH(&own, some, full.at.p[best]); }
        }
        for (;;) {
            Sides s = {0};
            size_t best = SIZE_MAX;
            double most_ = near;
            const bool is = hull_plain(&own, some, &h);
            if (is) sides_of(&own, &h, &s);
            for (size_t i = 0; i < full.at.n; i++) if (!in.p[i]) { const double d = is ? out_of(&s, wide(full.at.p[i])) : 1.; if (d > most_) { most_ = d; best = i; } }
            if (best == SIZE_MAX || some.n >= corners) {
                good = is;
                // What is round lies as far within as without, and goes past no end of it.
                if (is && best != SIZE_MAX) {
                    V3 lo = full.at.p[0], hi = lo, mid;
                    float r = 0.f;
                    V3s wider = {0};
                    for (size_t i = 0; i < full.at.n; i++) { lo = lower(lo, full.at.p[i]); hi = upper(hi, full.at.p[i]); }
                    mid = mul(add(lo, hi), .5f);
                    for (size_t i = 0; i < some.n; i++) r += len(sub(some.p[i], mid)) / (float)some.n;
                    const float by = 1.f + .5f * (float)most_ / mostf(r, 1e-6f);
                    for (size_t i = 0; i < some.n; i++) PUSH(&own, wider, lower(hi, upper(lo, add(mid, mul(sub(some.p[i], mid), by)))));
                    Hull w;
                    if (hull_plain(&own, wider, &w)) h = w;
                }
                break;
            }
            in.p[best] = 1;
            PUSH(&own, some, full.at.p[best]);
        }
        if (!good) { h = full; good = true; }
    } else h = full;
    if (good) { *out = (ReadyHull){0}; for (size_t i = 0; i < h.at.n; i++) PUSH(m, out->at, h.at.p[i]); for (size_t i = 0; i < h.tris.n; i++) PUSH(m, out->tris, h.tris.p[i]); }
    mem_close(&own);
    return good;
}
/// What is flat is given a thickness: nothing holds what is none.
static V3s thick(Mem *own, V3s at, float by) {
    D3 mid = d3(0., 0., 0.), way = d3(0., 0., 1.);
    double c[3][3] = {{0.}};
    V3s out = {0};
    for (size_t i = 0; i < at.n; i++) mid = dadd(mid, wide(at.p[i]));
    mid = dmul(mid, 1. / (double)(at.n ? at.n : 1));
    for (size_t i = 0; i < at.n; i++) { const D3 p = dsub(wide(at.p[i]), mid); for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) c[a][b] += p.c[a] * p.c[b]; }
    // The way it goes least: of the inverse, near enough, the way it goes most.
    const double add_ = (c[0][0] + c[1][1] + c[2][2]) * 1e-7 + 1e-30;
    for (int k = 0; k < 3; k++) c[k][k] += add_;
    double inv[3][3];
    for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) inv[b][a] = c[(a + 1) % 3][(b + 1) % 3] * c[(a + 2) % 3][(b + 2) % 3] - c[(a + 1) % 3][(b + 2) % 3] * c[(a + 2) % 3][(b + 1) % 3];
    way = d3(.31, .62, .72);
    for (int k = 0; k < 40; k++) {
        const D3 q = d3(inv[0][0] * way.c[0] + inv[0][1] * way.c[1] + inv[0][2] * way.c[2], inv[1][0] * way.c[0] + inv[1][1] * way.c[1] + inv[1][2] * way.c[2], inv[2][0] * way.c[0] + inv[2][1] * way.c[1] + inv[2][2] * way.c[2]);
        const double l = dlen(q);
        if (!(l > 0.) || !isfinite(l)) break;
        way = dmul(q, 1. / l);
    }
    for (size_t i = 0; i < at.n; i++) for (int s = -1; s < 2; s += 2) PUSH(own, out, add(at.p[i], mul(v3((float)way.c[0], (float)way.c[1], (float)way.c[2]), by * (float)s)));
    return out;
}
static double held_by(const ReadyHull *h) {
    double v = 0.;
    for (size_t t = 0; t < h->tris.n; t++) v += ddot(wide(AT(h->at, h->tris.p[t].v[0])), dcross(wide(AT(h->at, h->tris.p[t].v[1])), wide(AT(h->at, h->tris.p[t].v[2])))) / 6.;
    return v;
}
bool ready_hull_of(Mem *m, V3s at, ReadyHull *out) {
    Hull h;
    if (!hull_sound(m, at, &h)) return false;
    *out = (ReadyHull){h.at, h.tris};
    return held_by(out) > 0.;
}

// ---- how they lie
static void lie(const Cells *g, V3s at, Tris tris, const ReadyHulls *of, ReadyLies *o) {
    Mem own;
    mem_open(&own);
    LIST(Sides, All);
    All all = {0};
    Flags had = {0};
    *o = (ReadyLies){.near = g->near * (double)g->cell, .cell = (double)g->cell};
    SIZED(&own, had, g->full.n);
    FILL(had, 0);
    double most_ = 0.;
    size_t shut = 0, spot = SIZE_MAX;
    for (size_t i = 0; i < of->n; i++) {
        Hull h = {0};
        Sides s = {0}, real = {0};
        for (size_t k = 0; k < of->p[i].at.n; k++) PUSH(&own, h.at, sub(mul(sub(of->p[i].at.p[k], g->lo), 1.f / g->cell), v3(.5f, .5f, .5f)));
        h.tris = of->p[i].tris;
        if (h.at.n) sides_of(&own, &h, &s);
        const Hull as = {of->p[i].at, of->p[i].tris};
        if (h.at.n) sides_of(&own, &as, &real);
        PUSH(&own, all, real);
        for (size_t z = 0; z < g->n[2] && s.n; z++) for (size_t y = 0; y < g->n[1]; y++) {
            size_t a, b;
            if (!row_in(&s, (double)y, (double)z, g->n[0], &a, &b)) continue;
            for (size_t x = a, r = WHERE(g, 0, y, z); x <= b; x++) {
                const double d = (double)AT(g->far, r + x);
                if (d > most_) { most_ = d; spot = r + x; o->out_of = i; }
                if (d > g->near && !had.p[r + x]) { had.p[r + x] = 1; shut++; }
            }
        }
    }
    o->shut = (double)shut * (double)g->cell * (double)g->cell * (double)g->cell * 1000.;
    Tri3s l = {0};
    for (size_t t = 0; t < tris.n; t++) PUSH(&own, l, ((Tri3){{at.p[tris.p[t].v[0]], at.p[tris.p[t].v[1]], at.p[tris.p[t].v[2]]}}));
    if (spot != SIZE_MAX) {
        const Bvh b = bvh_on(&own, l, g->threads);
        Near q;
        o->out_at = middle(g, spot % g->n[0], spot / g->n[0] % g->n[1], spot / (g->n[0] * g->n[1]));
        o->out = bvh_nearest(&b, o->out_at, FLT_MAX, &q) ? (double)q.d : 0.;
    }
    const size_t step = tris.n / 60000 + 1;
    for (size_t t = 0; t < tris.n; t += step) for (int k = 0; k < 4; k++) {
        const V3 p = k < 3 ? l.p[t].p[k] : mul(add(l.p[t].p[0], add(l.p[t].p[1], l.p[t].p[2])), 1.f / 3.f);
        double d = INFINITY;
        for (size_t i = 0; i < all.n && d > o->bare; i++) d = least(d, out_of(&all.p[i], wide(p)));
        if (d > o->bare && isfinite(d)) { o->bare = d; o->bare_at = p; }
    }
    mem_close(&own);
}
bool ready_hulls_lie(Mem *m, V3s at, Tris tris, const ReadyHulls *of, const ReadyBump *ask, ReadyLies *out) {
    Mem own;
    mem_open(&own);
    Cells g;
    (void)m;
    const bool good = !cells_of(&own, at, tris, ask->near, ask->threads, &g);
    *out = (ReadyLies){0};
    if (good) lie(&g, at, tris, of, out);
    mem_close(&own);
    return good;
}
const char *ready_hulls(Mem *m, V3s at, Tris tris, const ReadyBump *ask, ReadyHulls *out, ReadyLies *lies) {
    Mem own;
    mem_open(&own);
    Cells g;
    *out = (ReadyHulls){0};
    *lies = (ReadyLies){0};
    const char *why = cells_of(&own, at, tris, ask->near, ask->threads, &g);
    if (!why) {
        const Sides faces = faces_of_it(&own, &g, at, tris);
        Pieces l = {0};
        Knots tree = {0};
        Ids in = {0};
        parted(&own, &g, &faces, &l, &tree);
        const size_t n = joined(&own, &g, &l, ask->most ? ask->most : READY_PIECES, &in);
        Down w = {.own = &own, .g = &g, .tree = &tree};
        SIZED(&own, w.leaf, g.full.n);
        FILL(w.leaf, UINT32_MAX);
        SIZED(&own, w.group, tree.n);
        FILL(w.group, UINT32_MAX);
        for (size_t i = 0; i < l.n; i++) {
            AT(w.group, l.p[i].node) = in.p[i];
            for (size_t r = 0; r < l.p[i].runs.n; r++) { const Run *q = &l.p[i].runs.p[r]; for (size_t x = q->x0; x <= q->x1; x++) AT(w.leaf, WHERE(&g, x, q->y, q->z)) = l.p[i].node; }
        }
        size_t cap = 0;
        w.to = mem_grow(&own, NULL, &cap, n + 1, sizeof *w.to);
        for (size_t t = 0; t < tris.n; t++) {
            Poly p = {.n = 3};
            for (int k = 0; k < 3; k++) p.p[k] = dsub(dmul(dsub(wide(at.p[tris.p[t].v[k]]), wide(g.lo)), 1. / (double)g.cell), d3(.5, .5, .5));
            goes_down(&w, 0, &p);
        }
        const float thin = (float)within((double)(g.cell * (float)g.n[0]) * .002, .001, .005);
        for (size_t i = 0; i < n; i++) {
            V3s p = {0};
            ReadyHull h;
            for (size_t k = 0; k < w.to[i].n; k++) PUSH(&own, p, add(g.lo, mul(add(w.to[i].p[k], v3(.5f, .5f, .5f)), g.cell)));
            if (p.n < 3) continue;
            const size_t corners = ask->corners ? ask->corners : 32;
            bool good = plainer(&own, p, corners, .1 * g.near * (double)g.cell, &h);
            if (good) { double wide_ = 0.; for (size_t k = 0; k < h.at.n; k++) wide_ = most(wide_, (double)len(sub(h.at.p[k], h.at.p[0]))); good = held_by(&h) > wide_ * wide_ * (double)thin * .1; }
            if (!good) good = plainer(&own, thick(&own, p, thin), corners, .1 * g.near * (double)g.cell, &h);
            if (!good || !(held_by(&h) > 0.)) continue;
            ReadyHull o = {0};
            for (size_t k = 0; k < h.at.n; k++) PUSH(m, o.at, h.at.p[k]);
            for (size_t k = 0; k < h.tris.n; k++) PUSH(m, o.tris, h.tris.p[k]);
            PUSH(m, *out, o);
        }
        if (!out->n) why = "nothing of it is large enough to be bumped into";
        else lie(&g, at, tris, out, lies);
    }
    mem_close(&own);
    return why;
}
