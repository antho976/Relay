// A closed part with a round hole or a bend in it, as convex pieces. The boxes of hull.c lie between the planes its flat sides are in: a plate with a round hatch has two
// such planes and was one box, hatch and all, and a row of rings has none and became nothing. Here a grid cuts it, each cell keeps the hull of what is in it, and
// neighbours that are convex together are one.
#include "solid/celled.h"
#include "solid/hull.h"
#include "solid/in.h"

static bool crossed(void *of, const Met *m) { (void)m; bool *o = of; *o = !*o; return true; }
static bool holds(const Celled *c, V3 p) {
    bool o = false;
    for (int k = 0; k < 3; k++) if (p.c[k] < c->box.lo.c[k] || p.c[k] > c->box.hi.c[k]) return false;
    wide_passes(c->tree, 0, p, v3(1.f, .0131f, .0071f), c->far, crossed, &o);
    return o;
}
typedef struct { V3 n; float d; } Side_;
LIST(Side_, Sides_);
typedef struct { Box3 box; size_t from, to; } Piece_;
double celled_wrong(const Celled *part, const Celled *all, size_t n, const Mesh *pieces, size_t many) {
    enum { TRIES = 1500, ENOUGH = 150, MOST = 12000 };
    Mem own;
    mem_open(&own);
    Sides_ side = {0};
    LIST(Piece_, Pieces_);
    Pieces_ near = {0};
    for (size_t b = 0; b < many; b++) {
        Piece_ one = {.box = {pieces[b].at.p[0], pieces[b].at.p[0]}, .from = side.n};
        for (size_t i = 0; i < pieces[b].at.n; i++) for (int k = 0; k < 3; k++) { const float x = pieces[b].at.p[i].c[k]; one.box.lo.c[k] = leastf(one.box.lo.c[k], x); one.box.hi.c[k] = mostf(one.box.hi.c[k], x); }
        const Mesh t = mesh_triangulate(&own, &pieces[b]);
        for (size_t f = 0; f + 2 < t.corners.n; f += 3) {
            const V3 a = AT(t.at, t.corners.p[f]), n_ = cross(sub(AT(t.at, t.corners.p[f + 1]), a), sub(AT(t.at, t.corners.p[f + 2]), a));
            PUSH(&own, side, ((Side_){n_, dot(n_, a)}));
        }
        one.to = side.n;
        bool meets = true;
        for (int k = 0; k < 3; k++) meets &= one.box.lo.c[k] <= part->box.hi.c[k] && part->box.lo.c[k] <= one.box.hi.c[k];
        if (meets) PUSH(&own, near, one);
    }
    size_t in = 0, bare = 0, over = 0;
    for (uint32_t i = 0; i < MOST && (i < TRIES || in < ENOUGH); i++) {
        V3 p;
        for (int k = 0; k < 3; k++) p.c[k] = part->box.lo.c[k] + (part->box.hi.c[k] - part->box.lo.c[k]) * (float)(mixed(i * 3 + (uint32_t)k + 1) & 0xffffff) / 16777216.f;
        bool of = holds(part, p), held = false;
        for (size_t b = 0; b < near.n && !held; b++) {
            held = true;
            for (int k = 0; k < 3; k++) held &= near.p[b].box.lo.c[k] <= p.c[k] && p.c[k] <= near.p[b].box.hi.c[k];
            for (size_t f = near.p[b].from; held && f < near.p[b].to; f++) held = dot(side.p[f].n, p) <= side.p[f].d;
        }
        in += of;
        bare += of && !held;
        if (of || !held) continue;
        for (size_t k = 0; k < n && !of; k++) of = holds(&all[k], p);
        over += !of;
    }
    mem_close(&own);
    return in ? (double)(bare + over) / (double)in : 1.;
}

typedef struct { V3s at; double volume; size_t cell[2][3]; bool gone; } Cell_;
LIST(Cell_, Cells_);
/// What of a triangle lies in a box, its corners added.
static void clipped(const Tri3 *t, V3 lo, V3 hi, Mem *m, V3s *out) {
    V3 a[16], b[16];
    size_t n = 3;
    for (int i = 0; i < 3; i++) a[i] = t->p[i];
    for (int side = 0; side < 6 && n; side++) {
        const int k = side / 2;
        const float at = side % 2 ? hi.c[k] : lo.c[k], way = side % 2 ? -1.f : 1.f;
        size_t to = 0;
        for (size_t i = 0; i < n; i++) {
            const V3 p = a[i], q = a[(i + 1) % n];
            const float x = (p.c[k] - at) * way, y = (q.c[k] - at) * way;
            if (x >= 0.f) b[to++] = p;
            if ((x > 0.f && y < 0.f) || (x < 0.f && y > 0.f)) { V3 c = add(p, mul(sub(q, p), x / (x - y))); c.c[k] = at; b[to++] = c; }
        }
        n = to;
        for (size_t i = 0; i < n; i++) a[i] = b[i];
    }
    for (size_t i = 0; i < n; i++) PUSH(m, *out, a[i]);
}
/// The hulls with `n` cells along its longest side; how much of space they hold is added to `volume`.
static Cells_ cut_so(Mem *own, const Celled *c, size_t n) {
    Cells_ out = {0};
    const V3 e = sub(c->box.hi, c->box.lo);
    const float large = mostf(e.c[0], mostf(e.c[1], e.c[2])), side = large / (float)n;
    if (!(large > 0.f) || !isfinite(large) || !isfinite(c->far)) return out;
    size_t many[3];
    V3 step;
    for (int k = 0; k < 3; k++) { many[k] = (size_t)ceilf(e.c[k] / side - .3f); many[k] += !many[k]; step.c[k] = e.c[k] / (float)many[k]; }
    LIST(V3s, Heaps);
    Heaps heap = {0};
    SIZED(own, heap, many[0] * many[1] * many[2]);
    FILL(heap, (V3s){0});
    for (size_t t = 0; t < c->tris->n; t++) {
        const Tri3 *q = &c->tris->p[t];
        size_t from[3], to[3];
        for (int k = 0; k < 3; k++) {
            const float lo = leastf(q->p[0].c[k], leastf(q->p[1].c[k], q->p[2].c[k])), hi = mostf(q->p[0].c[k], mostf(q->p[1].c[k], q->p[2].c[k]));
            from[k] = place((double)withinf((lo - c->box.lo.c[k]) / step.c[k] - 1e-3f, 0.f, (float)many[k] - 1.f));
            to[k] = place((double)withinf((hi - c->box.lo.c[k]) / step.c[k] + 1e-3f, 0.f, (float)many[k] - 1.f));
        }
        for (size_t z = from[2]; z <= to[2]; z++) for (size_t y = from[1]; y <= to[1]; y++) for (size_t x = from[0]; x <= to[0]; x++) {
            const size_t i[3] = {x, y, z};
            V3 lo, hi;
            for (int k = 0; k < 3; k++) { lo.c[k] = c->box.lo.c[k] + step.c[k] * (float)i[k]; hi.c[k] = i[k] + 1 == many[k] ? c->box.hi.c[k] : c->box.lo.c[k] + step.c[k] * (float)(i[k] + 1); }
            clipped(q, lo, hi, own, &AT(heap, (z * many[1] + y) * many[0] + x));
        }
    }
    for (size_t i = 0; i < heap.n; i++) {
        const size_t at[3] = {i % many[0], i / many[0] % many[1], i / (many[0] * many[1])};
        Cell_ one = {.at = heap.p[i]};
        for (int q = 0; q < 8; q++) {
            V3 p, in;
            for (int k = 0; k < 3; k++) { const size_t j = at[k] + (size_t)(q >> k & 1); p.c[k] = j == many[k] ? c->box.hi.c[k] : c->box.lo.c[k] + step.c[k] * (float)j; in.c[k] = p.c[k] + step.c[k] * (q >> k & 1 ? -1e-3f : 1e-3f); }
            if (holds(c, in)) PUSH(own, one.at, p);
        }
        Hull h;
        if (one.at.n < 4 || !hull_sound(own, one.at, &h)) continue;
        one.at = h.at;
        one.volume = hull_room(&h);
        for (int k = 0; k < 3; k++) one.cell[0][k] = one.cell[1][k] = at[k];
        if (one.volume > 1e-5 * (double)(step.c[0] * step.c[1] * step.c[2])) PUSH(own, out, one);
    }
    // Two that fill nothing more together than each by itself are one: along x, then y, then z, again until none is.
    for (bool any = true; any;) {
        any = false;
        for (int k = 0; k < 3; k++) for (size_t i = 0; i < out.n; i++) for (size_t j = 0; j < out.n; j++) {
            Cell_ *a = &out.p[i], *b = &out.p[j];
            if (i == j || a->gone || b->gone || b->cell[0][k] != a->cell[1][k] + 1) continue;
            bool beside = true;
            for (int q = 0; q < 3; q++) beside &= q == k || (a->cell[0][q] <= b->cell[1][q] && b->cell[0][q] <= a->cell[1][q]);
            if (!beside) continue;
            V3s both = {0};
            for (size_t q = 0; q < a->at.n; q++) PUSH(own, both, a->at.p[q]);
            for (size_t q = 0; q < b->at.n; q++) PUSH(own, both, b->at.p[q]);
            Hull h;
            if (!hull_sound(own, both, &h) || hull_room(&h) > (a->volume + b->volume) * 1.02) continue;
            a->at = h.at;
            a->volume = hull_room(&h);
            for (int q = 0; q < 3; q++) { a->cell[0][q] = a->cell[0][q] < b->cell[0][q] ? a->cell[0][q] : b->cell[0][q]; a->cell[1][q] = a->cell[1][q] > b->cell[1][q] ? a->cell[1][q] : b->cell[1][q]; }
            b->gone = true;
            any = true;
        }
    }
    size_t to = 0;
    for (size_t i = 0; i < out.n; i++) if (!out.p[i].gone) out.p[to++] = out.p[i];
    out.n = to;
    return out;
}
Mesh *celled_pieces(Mem *mem, const Celled *part, size_t most_, size_t *n) {
    static const size_t TRY[] = {12, 9, 7, 6, 5, 4, 3, 2};
    Mem own;
    mem_open(&own);
    LIST(Mesh, Pieces_);
    Pieces_ out = {0};
    Cells_ best = {0};
    double solid = 0., off = 1e300;
    for (size_t t = 0; t < part->tris->n; t++) { const V3 *p = part->tris->p[t].p; solid += ddot(wide(p[0]), dcross(wide(p[1]), wide(p[2]))) / 6.; }
    for (size_t i = 0; i < sizeof TRY / sizeof *TRY; i++) {
        const Cells_ c = cut_so(&own, part, TRY[i]);
        double all = 0.;
        for (size_t k = 0; k < c.n; k++) all += c.p[k].volume;
        const double wrong = fabs(all / most(solid, 1e-30) - 1.);
        // One that is within the count goes before one that is not, whatever they fill.
        const bool fits = c.n <= most_, had = best.n && best.n <= most_;
        if (c.n && (fits != had ? fits : wrong < off)) { best = c; off = wrong; }
    }
    for (size_t i = 0; i < best.n && i < most_; i++) {
        Hull h;
        if (hull_game(&own, best.p[i].at, &h)) PUSH(mem, out, mesh_of_tris(mem, h.at, h.tris));
    }
    mem_close(&own);
    *n = out.n;
    return out.p;
}
