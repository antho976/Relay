// The leather of a glove: the surface of its form, cut where it ends, with pieces sewn on it. The C of `Sheet` of src/rig/glove.rs.
#include "glove/in.h"

typedef struct { const Shape *f; Floats grid; const size_t *n; V3 lo; float cell; } Gridding;
static void grid_some(void *of, size_t from, size_t to) {
    const Gridding *w = of;
    const size_t *n = w->n;
    for (size_t i = from; i < to; i++) AT(w->grid, i) = glove_form(w->f, v3(w->lo.c[0] + (float)(i % n[0]) * w->cell, w->lo.c[1] + (float)(i / n[0] % n[1]) * w->cell, w->lo.c[2] + (float)(i / n[0] / n[1]) * w->cell));
}
typedef struct { const Shape *f; V3s was, now; Ids from, near; } Evening;
static void even_some(void *of, size_t from, size_t to) {
    const Evening *w = of;
    for (size_t i = from; i < to; i++) {
        V3 sum = v3(0.f, 0.f, 0.f);
        const uint32_t a = AT(w->from, i), b = AT(w->from, i + 1);
        for (uint32_t j = a; j < b; j++) sum = add(sum, AT(w->was, AT(w->near, j)));
        AT(w->now, i) = glove_onto(w->f, lerp(AT(w->was, i), mul(sum, 1.f / (float)(b > a ? b - a : 1)), 0.6f)).at;
    }
}
static int by_ends(const void *a, const void *b) {
    const Edge *x = a, *y = b;
    if (x->v[0] != y->v[0]) return x->v[0] < y->v[0] ? -1 : 1;
    return x->v[1] < y->v[1] ? -1 : x->v[1] > y->v[1];
}
static void take(V3 *lo, V3 *hi, V3 p, float r) { for (int k = 0; k < 3; k++) { lo->c[k] = leastf(lo->c[k], p.c[k] - r); hi->c[k] = mostf(hi->c[k], p.c[k] + r); } }
bool glove_sheet(Mem *m, const Shape *f, float low, unsigned threads, Sheet *out, const char **why) {
    const Laid *l = f->l;
    const Design *d = f->d;
    const float cell = d->cell;
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < 5 + f->many; i++) {
        const Tube *t = i < 5 ? &SPOT(l->tubes, i) : &SPOT(f->more, i - 5);
        for (int j = 0; t->is && j < TUBE; j++) take(&lo, &hi, t->at[j], t->r[j] + d->thick + 0.003f * l->k);
    }
    for (int i = 0; i <= 12; i++) for (int a = 0; a < 24; a++) take(&lo, &hi, glove_round(l, low + (l->limb.to - low) * (float)i / 12.f, (float)a / 24.f * TAU_, d->thick + d->flare), 0.004f * l->k);
    lo = v3(lo.c[0] - cell, low, lo.c[2] - cell);
    size_t n[3];
    for (int k = 0; k < 3; k++) n[k] = place((double)ceilf((hi.c[k] - lo.c[k]) / cell)) + 3;
    if ((double)n[0] * (double)n[1] * (double)n[2] > 6e6) { *why = "its hand is too large for its fingers to be made"; return false; }
    Mem own;
    mem_open(&own);
    Gridding w = {.f = f, .n = n, .lo = lo, .cell = cell};
    SIZED(&own, w.grid, n[0] * n[1] * n[2]);
    share(w.grid.n, 512, threads, grid_some, &w);
    V3s at = {0};
    Quads quads = {0};
    grow_net(&own, w.grid, n, lo, cell, &at, &quads, threads);
    grow_whole(&own, &at, &quads, (V3s){0});
    if (!quads.n) { *why = "no skin is on its hand"; mem_close(&own); return false; }
    Edges ends = {0};
    for (size_t i = 0; i < quads.n; i++) for (int k = 0; k < 4; k++) { const uint32_t a = AT(quads, i).v[k], b = AT(quads, i).v[(k + 1) % 4]; PUSH(&own, ends, ((Edge){{a, b}})); PUSH(&own, ends, ((Edge){{b, a}})); }
    qsort(ends.p, ends.n, sizeof(Edge), by_ends);
    Evening e = {.f = f, .was = at};
    SIZED(&own, e.from, at.n + 1);
    SIZED(&own, e.now, at.n);
    for (size_t i = 0; i < ends.n; i++) {
        const Edge x = AT(ends, i);
        if (i && !by_ends(&x, &AT(ends, i - 1))) continue;
        AT(e.from, x.v[0] + 1)++;
        PUSH(&own, e.near, x.v[1]);
    }
    for (size_t i = 0; i < at.n; i++) AT(e.from, i + 1) += AT(e.from, i);
    for (int times = 0; times < 3; times++) {
        share(at.n, 64, threads, even_some, &e);
        const V3s was = e.was;
        e.was = e.now;
        e.now = was;
    }
    *out = (Sheet){0};
    SIZED(m, out->at, at.n);
    copy(out->at.p, e.was.p, at.n * sizeof(V3));
    SIZED(m, out->up, at.n);
    // Each quad cut where that folds it least.
    for (size_t i = 0; i < quads.n; i++) {
        const uint32_t *q = AT(quads, i).v;
#define P(k) AT(out->at, q[k])
        const bool cut = len(sub(P(0), P(2))) <= len(sub(P(1), P(3)));
#undef P
        PUSH(m, out->tris, cut ? ((Tri){{q[0], q[1], q[2]}}) : ((Tri){{q[0], q[1], q[3]}}));
        PUSH(m, out->tris, cut ? ((Tri){{q[0], q[2], q[3]}}) : ((Tri){{q[1], q[2], q[3]}}));
    }
    SIZED(m, out->of, out->tris.n);
    FILL(out->of, FIT_UPPER);
    mem_close(&own);
    return true;
}

typedef struct { float x; V3 p; } Onto;
LIST(Onto, Ontos);
/// Cuts it along where `g` is 0; how much it is at each point, 0 for those on the line, in `own`.
static Floats cut(Mem *m, Mem *own, Sheet *s, Cut g) {
    Floats d = {0};
    Ontos to = {0};
    for (size_t i = 0; i < s->at.n; i++) { const float x = g.at(g.of, AT(s->at, i)); PUSH(own, d, x); }
    SIZED(own, to, d.n);
    for (size_t i = 0; i < to.n; i++) AT(to, i).x = 2.f;
    // A point beside the line goes onto it, or there would be slivers.
    for (size_t t = 0; t < s->tris.n; t++) for (int k = 0; k < 3; k++) {
        const uint32_t a = AT(s->tris, t).v[k], b = AT(s->tris, t).v[(k + 1) % 3];
        const float p = AT(d, a), q = AT(d, b);
        if (p * q >= 0.f) continue;
        const float x = p / (p - q), y = 1.f - x;
        if (x < 0.28f && x < AT(to, a).x) AT(to, a) = (Onto){x, lerp(AT(s->at, a), AT(s->at, b), x)};
        if (y < 0.28f && y < AT(to, b).x) AT(to, b) = (Onto){y, lerp(AT(s->at, b), AT(s->at, a), y)};
    }
    for (size_t i = 0; i < to.n; i++) if (AT(to, i).x < 1.f) { AT(s->at, i) = AT(to, i).p; AT(d, i) = 0.f; }
    Map3 made = {0};
    const Tris tris = s->tris;
    const FittedOfs of = s->of;
    s->tris = (Tris){0};
    s->of = (FittedOfs){0};
    for (size_t t = 0; t < tris.n; t++) {
        const uint32_t *v = AT(tris, t).v;
        const FittedOf o = AT(of, t);
        const float x[3] = {AT(d, v[0]), AT(d, v[1]), AT(d, v[2])};
        if ((x[0] >= 0.f && x[1] >= 0.f && x[2] >= 0.f) || (x[0] <= 0.f && x[1] <= 0.f && x[2] <= 0.f)) { PUSH(m, s->tris, AT(tris, t)); PUSH(m, s->of, o); continue; }
        uint32_t both[2][6];
        size_t n[2] = {0, 0};
#define TO(e, p) do { SPOT(both[e], n[e]) = (p); n[e]++; } while (0)
        for (int k = 0; k < 3; k++) {
            const uint32_t a = v[k], b = v[(k + 1) % 3];
            const float p = x[k], q = x[(k + 1) % 3];
            if (p >= 0.f) TO(0, a);
            if (p <= 0.f) TO(1, a);
            if (p * q >= 0.f) continue;
            uint32_t w = map_get(&made, a < b ? a : b, a < b ? b : a, 0);
            if (w == UINT32_MAX) {
                w = (uint32_t)s->at.n;
                const V3 c = lerp(AT(s->at, a), AT(s->at, b), p / (p - q));
                PUSH(m, s->at, c);
                PUSH(m, s->up, 0.f);
                PUSH(own, d, 0.f);
                map_set(own, &made, a < b ? a : b, a < b ? b : a, 0, w);
            }
            TO(0, w);
            TO(1, w);
        }
#undef TO
        for (int e = 0; e < 2; e++) for (size_t k = 2; k < n[e]; k++) { PUSH(m, s->tris, ((Tri){{both[e][0], SPOT(both[e], k - 1), SPOT(both[e], k)}})); PUSH(m, s->of, o); }
    }
    return d;
}
/// Which side of a line it was cut along each triangle is on.
static Flags sides(Mem *own, const Sheet *s, Floats d) {
    Flags on = {0};
    for (size_t t = 0; t < s->tris.n; t++) {
        float far = 0.f;
        for (int k = 0; k < 3; k++) { const float x = AT(d, AT(s->tris, t).v[k]); if (fabsf(x) > fabsf(far)) far = x; }
        PUSH(own, on, far > 0.f);
    }
    return on;
}
Rings glove_keep(Mem *m, Sheet *s, Cut g) {
    Mem own;
    mem_open(&own);
    const Floats d = cut(m, &own, s, g);
    const Flags on = sides(&own, s, d);
    size_t n = 0;
    for (size_t t = 0; t < on.n; t++) if (AT(on, t)) { AT(s->tris, n) = AT(s->tris, t); AT(s->of, n) = AT(s->of, t); n++; }
    s->tris.n = s->of.n = n;
    Map3 there = {0};
    LIST(Ids, Ways);
    Ways next = {0};
    Ids stands = {0};                                                    // where in the ring that is gone along a point stands
    SIZED(&own, next, s->at.n);
    FILL(next, ((Ids){0}));
    SIZED(&own, stands, s->at.n);
    FILL(stands, UINT32_MAX);
    for (int back = 0; back < 2; back++) for (size_t t = 0; t < n; t++) for (int k = 0; k < 3; k++) {
        const uint32_t a = AT(s->tris, t).v[k], b = AT(s->tris, t).v[(k + 1) % 3];
        if (!back) map_set(&own, &there, a, b, 0, 1);
        else if (map_get(&there, b, a, 0) == UINT32_MAX) PUSH(&own, AT(next, a), b);
    }
    // Where an edge touches itself two ways go on from one point. Each is gone along once, and a point that is come to again ends a ring there: so all of
    // the edge is in some ring, and no ring crosses itself.
    Rings rings = {0};
    for (uint32_t a = 0; a < next.n; a++) while (AT(next, a).n) {
        Ids way = {0};
        PUSH(&own, way, a);
        AT(stands, a) = 0;
        for (uint32_t at = a; AT(next, at).n;) {
            const uint32_t b = AT(AT(next, at), AT(next, at).n - 1);
            AT(next, at).n--;
            if (AT(stands, b) == UINT32_MAX) { AT(stands, b) = (uint32_t)way.n; PUSH(&own, way, b); at = b; continue; }
            const uint32_t from = AT(stands, b);
            Ids ring = {0};
            for (size_t i = from; i < way.n; i++) { PUSH(m, ring, AT(way, i)); AT(stands, AT(way, i)) = UINT32_MAX; }
            if (ring.n > 5) PUSH(m, rings, ring);
            way.n = from;
            if (!from) break;
            PUSH(&own, way, b);
            AT(stands, b) = from;
            at = b;
        }
        for (size_t i = 0; i < way.n; i++) AT(stands, AT(way, i)) = UINT32_MAX;
        // One that comes to no end where it began is of a sheet with an edge three triangles share.
        if (way.n > 5) { Ids ring = {0}; for (size_t i = 0; i < way.n; i++) PUSH(m, ring, AT(way, i)); PUSH(m, rings, ring); }
    }
    mem_close(&own);
    return rings;
}
void glove_piece(Mem *m, Sheet *s, Cut g, float high, FittedOf of) {
    Mem own;
    mem_open(&own);
    const Floats d = cut(m, &own, s, g);
    const Flags on = sides(&own, s, d);
    bool some = false, others = false;
    for (size_t t = 0; t < on.n; t++) { if (AT(on, t)) some = true; else others = true; }
    if (!some || !others) { mem_close(&own); return; }
    const size_t many = s->at.n;
    Map3 whose = {0};
    for (size_t t = 0; t < on.n; t++) for (int k = 0; k < 3; k++) map_set(&own, &whose, AT(s->tris, t).v[k], AT(s->tris, t).v[(k + 1) % 3], 0, AT(on, t));
    Edges line = {0};
    Flags shared = {0};
    SIZED(&own, shared, many);
    for (size_t i = 0; i < whose.slots.n; i++) {
        const MapSlot *e = &AT(whose.slots, i);
        if (e->v != 1 || map_get(&whose, e->k[1], e->k[0], 0) != 0) continue;
        PUSH(&own, line, ((Edge){{e->k[0], e->k[1]}}));
        AT(shared, e->k[0]) = AT(shared, e->k[1]) = true;
    }
    if (line.n) qsort(line.p, line.n, sizeof(Edge), by_ends);
    Ids twin = {0};
    SIZED(&own, twin, many);
    FILL(twin, UINT32_MAX);
    for (size_t t = 0; t < on.n; t++) {
        if (!AT(on, t)) continue;
        for (int k = 0; k < 3; k++) {
            const uint32_t v = AT(s->tris, t).v[k];
            if (AT(twin, v) == UINT32_MAX) {
                const float h = AT(s->up, v) + high;
                if (AT(shared, v)) { const V3 p = AT(s->at, v); AT(twin, v) = (uint32_t)s->at.n; PUSH(m, s->at, p); PUSH(m, s->up, h); }
                else { AT(twin, v) = v; AT(s->up, v) = h; }
            }
            AT(s->tris, t).v[k] = AT(twin, v);
        }
        AT(s->of, t) = of;
    }
    for (size_t i = 0; i < line.n; i++) {
        const uint32_t a = AT(line, i).v[0], b = AT(line, i).v[1], c = AT(twin, a), e = AT(twin, b);
        PUSH(m, s->tris, ((Tri){{a, b, c}}));
        PUSH(m, s->tris, ((Tri){{b, e, c}}));
        PUSH(m, s->of, of);
        PUSH(m, s->of, of);
    }
    mem_close(&own);
}

/// A side of the sheet that a line crosses, and the ones it goes on to from there.
typedef struct { Edge e; Ids next; bool gone; } Cross;
LIST(Cross, Crosses);
typedef struct { Edge e; uint32_t at; } CrossAt;
LIST(CrossAt, CrossAts);
static int by_edge(const void *a, const void *b) { return by_ends(&((const CrossAt *)a)->e, &((const CrossAt *)b)->e); }
static uint32_t crossing(Mem *m, Map3 *by, Crosses *all, Edge e) {
    uint32_t i = map_get(by, e.v[0], e.v[1], 0);
    if (i != UINT32_MAX) return i;
    i = (uint32_t)all->n;
    PUSH(m, *all, (Cross){.e = e});
    map_set(m, by, e.v[0], e.v[1], 0, i);
    return i;
}
Rows glove_lines(Mem *m, const Sheet *s, Cut g) {
    Mem own;
    mem_open(&own);
    Floats d = {0};
    for (size_t i = 0; i < s->at.n; i++) { const float x = g.at(g.of, AT(s->at, i)); PUSH(&own, d, x == 0.f ? 1e-9f : x); }
    Map3 by = {0};
    Crosses all = {0};
    for (size_t t = 0; t < s->tris.n; t++) {
        Edge e[3];
        size_t n = 0;
        for (int k = 0; k < 3; k++) {
            const uint32_t a = AT(s->tris, t).v[k], b = AT(s->tris, t).v[(k + 1) % 3];
            if (AT(d, a) * AT(d, b) < 0.f) { SPOT(e, n) = a < b ? (Edge){{a, b}} : (Edge){{b, a}}; n++; }
        }
        if (n != 2) continue;
        const uint32_t x = crossing(&own, &by, &all, e[0]), y = crossing(&own, &by, &all, e[1]);
        PUSH(&own, AT(all, x).next, y);
        PUSH(&own, AT(all, y).next, x);
    }
    CrossAts order = {0};
    for (uint32_t i = 0; i < all.n; i++) PUSH(&own, order, (CrossAt){AT(all, i).e, i});
    if (order.n) qsort(order.p, order.n, sizeof(CrossAt), by_edge);
#define PLACE(i) ({ const Edge e_ = AT(all, i).e; const float x_ = AT(d, e_.v[0]), y_ = AT(d, e_.v[1]); lerp(AT(s->at, e_.v[0]), AT(s->at, e_.v[1]), x_ / (x_ - y_)); })
    Rows out = {0};
    // From an end where there is one, else round.
    for (int round_ = 0; round_ < 2; round_++) for (size_t k = 0; k < order.n; k++) {
        uint32_t at = AT(order, k).at;
        if (AT(all, at).gone || (!round_ && AT(all, at).next.n != 1)) continue;
        V3s way = {0};
        PUSH(m, way, PLACE(at));
        for (;;) {
            AT(all, at).gone = true;
            const Ids next = AT(all, at).next;
            size_t i = 0;
            while (i < next.n && AT(all, AT(next, i)).gone) i++;
            if (i == next.n) break;
            at = AT(next, i);
            PUSH(m, way, PLACE(at));
        }
        if (way.n > 4) PUSH(m, out, way);
    }
    // Evened out: it went from edge to edge.
    for (size_t w = 0; w < out.n; w++) for (int times = 0; times < 3; times++) {
        V3s way = AT(out, w), was = {0};
        SIZED(&own, was, way.n);
        copy(was.p, way.p, way.n * sizeof(V3));
        for (size_t i = 1; i + 1 < way.n; i++) AT(way, i) = lerp(AT(was, i), lerp(AT(was, i - 1), AT(was, i + 1), 0.5f), 0.5f);
    }
    mem_close(&own);
    return out;
}
