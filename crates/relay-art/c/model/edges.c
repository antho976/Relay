// The edges of a closed body rounded on the mesh itself, each kind of edge as wide as it is told: outward ones, those a cut made, inward ones. Every flat face is cut
// anew within its outline moved in, a strip runs along each rounded edge and a small patch closes each corner, so corners that turn in as a window's do come out
// clean, no triangle is thinner than it must be, and flat faces keep their own way right to their rims ("even", which finish.c weighs).
#include "model/form.h"

/// A directed edge where two flat faces meet, its own face to its left. `w`: how far from it the rounding begins; 0: it stays as it is.
typedef struct { uint32_t from, to, twin, next, prev, face, run; double w; bool gone; } Rim;
LIST(Rim, Rims);
typedef struct { D3 n, at, x, y, sum; double cone; bool cut, gone; float wear; } Facet;      // a flat face, and how its plane lies. `sum`: its way by its size; `cone`: how far what was made one with it turns from it
LIST(Facet, Facets);
typedef struct { uint32_t from, n; } Stretch;
LIST(Stretch, Stretches);
typedef struct {
    Mem *mem;
    Rims rims; Facets facets;
    D3s p;                                  // the body's points, then those that are made
    Reals share;                            // of a run of edges: how much of its width is left
    Flags bad;                              // of a run: too wide for what lies there
    Flags melt;                             // of an edge that stays: in the way of a rounding, and so slight that its two faces can be one
    double sharp;
    Ids start, at;                          // the edges that begin at each point
    Ids first;                              // of each face: one edge of each of its outlines
    Ids first_face;
    Reals along;                            // of an edge that stays: how far from its beginning the roundings of others end on it
    Ids list; Stretches corner;             // of each edge: the places its face goes through where the edge begins, from the edge before to it
    Ids arcs; Stretches arc;                // of each edge: the places of its rounding where it ends, from its own face to the other's
    double tight;                           // what lies nearer than this is in one place
    uint32_t seg;
} Edging;

static D3 dunit(D3 a) { const double l = dlen(a); return l > 1e-300 ? dmul(a, 1. / l) : d3(0., 0., 0.); }
static D3 way_of(const Edging *e, const Rim *r) { return dunit(dsub(AT(e->p, r->to), AT(e->p, r->from))); }
static double wide_of(const Edging *e, const Rim *r) { return r->w > 0. ? r->w * AT(e->share, r->run) : 0.; }
static uint32_t top(Ids up, uint32_t x) { while (AT(up, x) != x) { AT(up, x) = AT(up, AT(up, x)); x = AT(up, x); } return x; }
static uint32_t made(Edging *e, D3 p) { PUSH(e->mem, e->p, p); return (uint32_t)e->p.n - 1; }

// ---- the body as flat faces and the edges between them
static Why faces_and_rims(Edging *e, const Mesh *t, const FormEdges *how, unsigned threads) {
    Mem *mem = e->mem;
    const size_t faces = faces_of(t);
    EdgeMap map = edges_of(mem, t, threads);
    Ids twin = {0}, facet = {0}, left = {0};
    SIZED(mem, twin, t->corners.n);
    for (size_t i = 0; i < map.ends.n; i++) {
        const uint32_t a = AT(map.corners, AT(map.start, i));
        if (edge_kind(&map, t, i) != EDGE_WHOLE) {
            const V3 m = lerp(AT(t->at, AT(map.ends, i).v[0]), AT(t->at, AT(map.ends, i).v[1]), .5f);
            return solid_why(mem, "edges() works on a closed solid, and this one is open or meets itself at (%.4f, %.4f, %.4f): thicken() a sheet, join() what only touches", (double)m.c[0], (double)m.c[1], (double)m.c[2]);
        }
        const uint32_t b = AT(map.corners, AT(map.start, i) + 1);
        AT(twin, a) = b; AT(twin, b) = a;
    }
    // Flat faces, from the largest triangle on: what lies in its plane and touches it.
    Keyeds order = {0}, spare = {0};
    for (size_t f = 0; f < faces; f++) PUSH(mem, order, (Keyed){~rising((double)len(face_way(t, f))), (uint32_t)f});
    sort_keyed(mem, &order, &spare, threads);
    SIZED(mem, facet, faces);
    FILL(facet, UINT32_MAX);
    const Floats *inner = f32s(t, "inner"), *wear = f32s(t, "wear");
    for (size_t i = 0; i < order.n; i++) {
        const uint32_t seed = AT(order, i).v;
        if (AT(facet, seed) != UINT32_MAX) continue;
        Facet o = {.at = wide(corner_at(t, (size_t)seed * 3)), .cut = inner && AT(*inner, seed) > .5f, .wear = wear ? AT(*wear, seed) : 0.f};
        const D3 b = wide(corner_at(t, (size_t)seed * 3 + 1)), c = wide(corner_at(t, (size_t)seed * 3 + 2));
        o.n = dunit(dcross(dsub(b, o.at), dsub(c, o.at)));
        if (!(dlen(o.n) > .5)) return "edges() found a triangle of no size: remesh() it first";
        o.x = dunit(dsub(b, o.at));
        o.y = dcross(o.n, o.x);
        AT(facet, seed) = (uint32_t)e->facets.n;
        left.n = 0;
        PUSH(mem, left, seed);
        while (left.n) {
            const uint32_t f = AT(left, left.n - 1);
            left.n--;
            for (uint32_t k = 0; k < 3; k++) {
                const uint32_t g = AT(twin, f * 3 + k) / 3;
                if (AT(facet, g) != UINT32_MAX) continue;
                bool in = true;
                for (size_t q = 0; q < 3 && in; q++) in = fabs(ddot(dsub(wide(corner_at(t, (size_t)g * 3 + q)), o.at), o.n)) < e->tight;
                const D3 raw = wide(face_way(t, g));
                if (!in || (dlen(raw) > 1e-12 && ddot(dunit(raw), o.n) < .5)) continue;
                AT(facet, g) = (uint32_t)e->facets.n;
                PUSH(mem, left, g);
                o.sum = dadd(o.sum, raw);
            }
        }
        o.sum = dadd(o.sum, wide(face_way(t, seed)));
        PUSH(mem, e->facets, o);
    }
    // The edges between them, each followed by the next round its face.
    Ids rim = {0};
    SIZED(mem, rim, t->corners.n);
    FILL(rim, UINT32_MAX);
    for (uint32_t c = 0; c < t->corners.n; c++) if (AT(facet, c / 3) != AT(facet, AT(twin, c) / 3)) {
        AT(rim, c) = (uint32_t)e->rims.n;
        PUSH(mem, e->rims, (Rim){.from = AT(t->corners, c), .to = AT(t->corners, c - c % 3 + (c + 1) % 3), .face = AT(facet, c / 3)});
    }
    for (uint32_t c = 0; c < t->corners.n; c++) {
        const uint32_t r = AT(rim, c);
        if (r == UINT32_MAX) continue;
        uint32_t n = c - c % 3 + (c + 1) % 3, left_ = (uint32_t)t->corners.n;
        while (AT(rim, n) == UINT32_MAX && left_--) { n = AT(twin, n); n = n - n % 3 + (n + 1) % 3; }
        if (AT(rim, n) == UINT32_MAX) return "edges() lost its way round a corner: remesh() it first";
        Rim *o = &AT(e->rims, r);
        o->twin = AT(rim, AT(twin, c));
        o->next = AT(rim, n);
        AT(e->rims, o->next).prev = r;
    }
    // How wide each is rounded.
    const double least_ = e->sharp = cos(turned_deg64(how->sharp));
    for (size_t i = 0; i < e->rims.n; i++) {
        Rim *r = &AT(e->rims, i);
        const Facet *a = &AT(e->facets, r->face), *b = &AT(e->facets, AT(e->rims, r->twin).face);
        if (ddot(a->n, b->n) > least_) continue;
        const bool outward = ddot(dcross(b->n, way_of(e, r)), a->n) > 0.;
        bool is = true;
        for (int k = 0; k < 3 && how->boxed; k++) for (int q = 0; q < 2; q++) { const double x = AT(e->p, q ? r->to : r->from).c[k]; is = is && x >= how->lo.c[k] - 1e-6 && x <= how->hi.c[k] + 1e-6; }
        for (uint32_t k = 0; k < how->n_but; k++) is = is && ddot(a->n, wide(SPOT(how->but, k))) < .94 && ddot(b->n, wide(SPOT(how->but, k))) < .94;
        if (is) r->w = !outward ? how->in : a->cut || b->cut ? how->cut : how->out;
    }
    return NULL;
}
/// Points that only part a straight edge are left out.
static void straightened(Edging *e, size_t points) {
    Ids many = zeroes_u32(e->mem, points);
    for (size_t i = 0; i < e->rims.n; i++) AT(many, AT(e->rims, i).from)++;
    for (uint32_t i = 0; i < e->rims.n; i++) {
        Rim *x = &AT(e->rims, i);
        while (!x->gone && AT(many, x->to) == 2) {
            const uint32_t j = x->next;
            Rim *y = &AT(e->rims, j), *xt = &AT(e->rims, x->twin), *yt = &AT(e->rims, y->twin);
            const D3 a = AT(e->p, x->from), v = AT(e->p, x->to), b = AT(e->p, y->to), d = dunit(dsub(b, a)), o = dsub(v, a);
            if (j == i || y->next == i || AT(e->rims, y->next).next == i || AT(e->rims, xt->next).next == x->twin || AT(e->rims, AT(e->rims, xt->next).next).next == x->twin) break;
            if (yt->next != x->twin || x->from == y->to || x->w != y->w || !(dlen(dsub(o, dmul(d, ddot(o, d)))) < e->tight * .5) || ddot(dsub(v, a), dsub(b, v)) <= 0.) break;
            x->to = y->to;
            x->next = y->next;
            AT(e->rims, y->next).prev = i;
            // The other way: from b by v to a becomes from b to a, and x's twin is that one.
            xt->from = y->to;
            xt->prev = yt->prev;
            AT(e->rims, yt->prev).next = x->twin;
            y->gone = yt->gone = true;
        }
    }
}
/// Edges that go on into one another are as wide as each other, all the way.
static void runs(Edging *e, size_t points) {
    Mem *mem = e->mem;
    Ids up = {0}, name = {0};
    e->share.n = e->bad.n = 0;
    e->melt = flags(mem, e->rims.n);
    for (uint32_t i = 0; i < e->rims.n; i++) PUSH(mem, up, i);
    e->start = zeroes_u32(mem, points + 1);
    for (size_t i = 0; i < e->rims.n; i++) if (!e->rims.p[i].gone) AT(e->start, e->rims.p[i].from + 1)++;
    for (size_t v = 0; v < points; v++) AT(e->start, v + 1) += AT(e->start, v);
    Ids next = {0};
    for (size_t v = 0; v < points; v++) PUSH(mem, next, AT(e->start, v));
    SIZED(mem, e->at, AT(e->start, points));
    for (uint32_t i = 0; i < e->rims.n; i++) if (!e->rims.p[i].gone) AT(e->at, AT(next, e->rims.p[i].from)++) = i;
    #define ONE(a, b) do { const uint32_t a_ = top(up, a), b_ = top(up, b); AT(up, a_ > b_ ? a_ : b_) = a_ > b_ ? b_ : a_; } while (0)
    for (uint32_t i = 0; i < e->rims.n; i++) if (!e->rims.p[i].gone) ONE(i, e->rims.p[i].twin);
    for (size_t v = 0; v < points; v++) {
        uint32_t two_[2], n = 0;
        for (uint32_t k = AT(e->start, v); k < AT(e->start, v + 1); k++) if (AT(e->rims, AT(e->at, k)).w > 0.) { if (n < 2) two_[n] = AT(e->at, k); n++; }
        if (n == 2 && AT(e->rims, two_[0]).w == AT(e->rims, two_[1]).w && ddot(way_of(e, &AT(e->rims, two_[0])), way_of(e, &AT(e->rims, two_[1]))) < -.5) ONE(two_[0], two_[1]);
    }
    #undef ONE
    SIZED(mem, name, e->rims.n);
    FILL(name, UINT32_MAX);
    for (uint32_t i = 0; i < e->rims.n; i++) {
        const uint32_t t = top(up, i);
        if (AT(name, t) == UINT32_MAX) { AT(name, t) = (uint32_t)e->share.n; PUSH(mem, e->share, 1.); PUSH(mem, e->bad, 0); }
        e->rims.p[i].run = AT(name, t);
    }
}

// ---- where the outlines of the faces go once their edges are rounded
static void too_wide(Edging *e, uint32_t v) { for (uint32_t k = AT(e->start, v); k < AT(e->start, v + 1); k++) { const Rim *r = &AT(e->rims, AT(e->at, k)); if (r->w > 0.) AT(e->bad, r->run) = 1; } }
static bool slight(const Edging *e, const Rim *r) {
    if (r->w > 0. || r->gone) return false;
    const Facet *a = &AT(e->facets, r->face), *b = &AT(e->facets, AT(e->rims, r->twin).face);
    return a == b || (ddot(a->n, b->n) > e->sharp && a->cone + b->cone + acos(within(ddot(a->n, b->n), -1., 1.)) < .7);
}
static void too_wide_at(Edging *e, const Rim *r) {
    if (slight(e, r)) { AT(e->melt, (size_t)(r - e->rims.p)) = 1; return; }
    if (wide_of(e, r) > 0.) AT(e->bad, r->run) = 1; else { too_wide(e, r->from); too_wide(e, r->to); }
}

/// The two faces at an edge made one, which a rounding then goes over: a facet of a round wall is often narrower than it.
static bool melted(Edging *e) {
    bool any = false;
    for (uint32_t i = 0; i < e->rims.n; i++) {
        Rim *r = &AT(e->rims, i);
        if (!AT(e->melt, i) || !slight(e, r)) continue;
        Rim *t = &AT(e->rims, r->twin);
        const uint32_t a = r->face, b = t->face, in = r->prev, on = r->next, back = t->prev, off = t->next;
        if (on == r->twin && off == i) continue;            // an edge by itself, which nothing hangs on
        if (a != b) {
            Facet *f = &AT(e->facets, a), *g = &AT(e->facets, b);
            const D3 sum = dadd(f->sum, g->sum), n = dunit(sum);
            const double cone = most(f->cone + acos(within(ddot(n, f->n), -1., 1.)), g->cone + acos(within(ddot(n, g->n), -1., 1.)));
            if (dlen(g->sum) > dlen(f->sum)) { f->cut = g->cut; f->wear = g->wear; }
            f->sum = sum; f->n = n; f->cone = cone;
            f->x = dunit(dsub(f->x, dmul(n, ddot(f->x, n))));
            f->y = dcross(n, f->x);
            g->gone = true;
            for (size_t k = 0; k < e->rims.n; k++) if (e->rims.p[k].face == b) e->rims.p[k].face = a;
        }
        if (off != i) { AT(e->rims, in).next = off; AT(e->rims, off).prev = in; }
        if (on != r->twin) { AT(e->rims, back).next = on; AT(e->rims, on).prev = back; }
        r->gone = t->gone = any = true;
    }
    return any;
}

/// Of the corner where edge `i` begins: its own place, where one of its two edges is rounded; how far along the one that stays that is, below 0 when it is not on it.
typedef struct { double wo, wi, s, sine; D3 a, b, p; } Turned;
static Turned turned_at(const Edging *e, uint32_t i) {
    const Rim *out = &AT(e->rims, i), *in = &AT(e->rims, out->prev);
    const D3 n = AT(e->facets, out->face).n, v = AT(e->p, out->from);
    Turned t = {.wo = wide_of(e, out), .wi = wide_of(e, in), .s = -1., .a = way_of(e, out), .b = dmul(way_of(e, in), -1.)};
    const D3 d_o = dcross(n, t.a), d_i = dcross(t.b, n);
    t.sine = ddot(n, dcross(t.a, t.b));
    const double cosine = ddot(t.a, t.b);
    t.p = v;
    if (t.wo > 0. && t.wi > 0.) {
        if (fabs(t.sine) > .05) t.p = dadd(v, dmul(dadd(dmul(t.a, t.wi), dmul(t.b, t.wo)), 1. / t.sine));
        else if (cosine < 0.) t.p = dadd(v, dmul(dunit(dadd(d_o, d_i)), (t.wo + t.wi) / 2.));
        else t.p = dadd(v, dmul(dunit(dadd(t.a, t.b)), (t.sine > 0. ? 20. : -1.) * (t.wo + t.wi) / 2.));
    } else if (t.wo > 0. || t.wi > 0.) {
        const double w = t.wo > 0. ? t.wo : t.wi;
        const bool on = t.sine > (cosine < 0. ? .35 : .05);
        if (on) { t.s = w / t.sine; t.p = dadd(v, dmul(t.wo > 0. ? t.b : t.a, t.s)); }
        else t.p = dadd(v, dmul(t.wo > 0. ? d_o : d_i, w));
    }
    return t;
}
static void laid(Edging *e, uint32_t id, size_t from) { if (e->list.n == from || AT(e->list, e->list.n - 1) != id) PUSH(e->mem, e->list, id); }
static void corners(Edging *e) {
    Mem *mem = e->mem;
    e->list.n = 0;
    SIZED(mem, e->corner, e->rims.n);
    SIZED(mem, e->along, e->rims.n);
    FILL(e->along, 0.);
    for (uint32_t i = 0; i < e->rims.n; i++) {
        if (e->rims.p[i].gone) continue;
        const Turned t = turned_at(e, i);
        // An edge that stays is met from both its faces: the farther counts.
        if (t.s > 0.) { double *to = &AT(e->along, t.wo > 0. ? AT(e->rims, e->rims.p[i].prev).twin : i); *to = most(*to, t.s); }
    }
    Ids mark = {0};                         // the point on each edge that stays, where it begins
    SIZED(mem, mark, e->rims.n);
    for (uint32_t i = 0; i < e->rims.n; i++) {
        const Rim *r = &e->rims.p[i];
        if (r->gone) continue;
        const double z = AT(e->along, i), all = dlen(dsub(AT(e->p, r->to), AT(e->p, r->from)));
        if (wide_of(e, r) <= 0. && (z > 0. || AT(e->along, r->twin) > 0.) && z + AT(e->along, r->twin) > all * .98) too_wide_at(e, r);
        AT(mark, i) = z > e->tight * .05 ? made(e, dadd(AT(e->p, r->from), dmul(way_of(e, r), z))) : r->from;
    }
    for (uint32_t i = 0; i < e->rims.n; i++) {
        const Rim *r = &e->rims.p[i];
        const size_t from = e->list.n;
        if (r->gone) { AT(e->corner, i) = (Stretch){0}; continue; }
        const Turned t = turned_at(e, i);
        const uint32_t v = r->from, before = AT(mark, AT(e->rims, r->prev).twin), after = AT(mark, i);
        if (t.wo > 0. && t.wi > 0.) laid(e, made(e, t.p), from);
        else if (t.wi > 0.) {
            const bool same = t.s > 0. && fabs(t.s - AT(e->along, i)) <= e->tight * .05;
            laid(e, same ? after : made(e, t.p), from);
            if (t.s < 0.) laid(e, v, from);
            laid(e, after, from);
        } else if (t.wo > 0.) {
            const bool same = t.s > 0. && fabs(t.s - AT(e->along, AT(e->rims, r->prev).twin)) <= e->tight * .05;
            laid(e, before, from);
            if (t.s < 0.) laid(e, v, from);
            laid(e, same ? before : made(e, t.p), from);
        } else {
            laid(e, before, from);
            if (!(t.sine > 1e-3) || (before == v && after == v)) laid(e, v, from);
            laid(e, after, from);
        }
        AT(e->corner, i) = (Stretch){(uint32_t)from, (uint32_t)(e->list.n - from)};
    }
}
static uint32_t *begins(Edging *e, uint32_t i) { const Stretch s = AT(e->corner, i); return &AT(e->list, s.from + s.n - 1); }       // where edge i's own line begins
static uint32_t *ends(Edging *e, uint32_t i) { return &AT(e->list, AT(e->corner, AT(e->rims, i).next).from); }
static bool turned_back(Edging *e, uint32_t i) {
    const Rim *r = &AT(e->rims, i);
    const uint32_t a = *begins(e, i), b = *ends(e, i);
    return a != b && ddot(dsub(AT(e->p, b), AT(e->p, a)), way_of(e, r)) <= e->tight * .1;
}
/// Short edges that a rounding is wider than, as those of a small arc: their neighbours meet instead.
static void met(Edging *e, uint32_t first) {
    Ids round_ = {0};
    uint32_t i = first;
    do { PUSH(e->mem, round_, i); i = AT(e->rims, i).next; } while (i != first);
    const size_t n = round_.n;
    #define R(k) AT(round_, ((k) + n) % n)
    for (size_t tries = 0; tries < 2 * n; tries++) {
        size_t k = 0;
        while (k < n && !turned_back(e, R(k))) k++;
        if (k == n) return;
        // The whole stretch of them, with those that were made one before.
        size_t a = k, b = k;
        #define SHORT(q) (turned_back(e, R(q)) || (wide_of(e, &AT(e->rims, R(q))) > 0. && *begins(e, R(q)) == *ends(e, R(q))))
        while (b - a + 3 < n && SHORT(b + 1)) b++;
        while (b - a + 3 < n && SHORT(a + n - 1)) { a += n - 1; b += n; }
        #undef SHORT
        const Rim *g = &AT(e->rims, R(a + n - 1)), *q = &AT(e->rims, R(b + 1));
        bool all = wide_of(e, g) > 0. && wide_of(e, q) > 0. && b - a + 3 <= n;
        for (size_t j = a; j <= b; j++) all = all && wide_of(e, &AT(e->rims, R(j))) > 0.;
        const D3 nrm = AT(e->facets, g->face).n, dg = dcross(nrm, way_of(e, g)), dq = dcross(nrm, way_of(e, q)), o = AT(e->p, g->from);
        const double det = ddot(nrm, dcross(dg, dq)), cg = wide_of(e, g), cq = ddot(dsub(AT(e->p, q->from), o), dq) + wide_of(e, q);
        if (!all || fabs(det) < .05) { if (slight(e, g)) too_wide_at(e, g); if (slight(e, q)) too_wide_at(e, q); for (size_t j = a; j <= b; j++) { too_wide_at(e, &AT(e->rims, R(j))); too_wide(e, AT(e->rims, R(j)).from); too_wide(e, AT(e->rims, R(j)).to); } return; }
        // x . dg = cg and x . dq = cq, in the face's plane.
        const uint32_t x = made(e, dadd(o, dmul(dadd(dmul(dcross(dq, nrm), cg), dmul(dcross(nrm, dg), cq)), 1. / det)));
        for (size_t j = a; j <= b + 1; j++) *begins(e, R(j)) = x;
    }
    too_wide(e, AT(e->rims, first).from);
    #undef R
}

// ---- faces cut anew
typedef struct { D2s at; Ids id, of, holes; } Outlines;      // `of`: which edge each side comes from
static D2 flat_of(const Facet *f, D3 p) { const D3 d = dsub(p, f->at); return d2(ddot(d, f->x), ddot(d, f->y)); }
static double side_of(D2 a, D2 b, D2 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
static bool crosses(D2 a, D2 b, D2 c, D2 d) {
    for (int k = 0; k < 2; k++) if (most(a.c[k], b.c[k]) < least(c.c[k], d.c[k]) || most(c.c[k], d.c[k]) < least(a.c[k], b.c[k])) return false;
    const double p = side_of(a, b, c), q = side_of(a, b, d), r = side_of(c, d, a), s = side_of(c, d, b);
    return ((p > 0.) != (q > 0.)) && ((r > 0.) != (s > 0.));
}
static Outlines outlines(Edging *e, Mem *own, uint32_t face) {
    typedef struct { uint32_t from, to; double area; } Loop;
    LIST(Loop, Loops);
    Outlines all = {0}, o = {0};
    Loops loops = {0};
    const Facet *f = &AT(e->facets, face);
    for (uint32_t k = AT(e->first_face, face); k < AT(e->first_face, face + 1); k++) {
        const uint32_t from = (uint32_t)all.at.n, first = AT(e->first, k);
        uint32_t i = first;
        do {
            const Stretch s = AT(e->corner, i);
            for (uint32_t q = 0; q < s.n; q++) {
                const uint32_t id = AT(e->list, s.from + q);
                if (all.id.n > from && AT(all.id, all.id.n - 1) == id) { AT(all.of, all.of.n - 1) = i; continue; }
                PUSH(own, all.id, id); PUSH(own, all.of, i); PUSH(own, all.at, flat_of(f, AT(e->p, id)));
            }
            i = AT(e->rims, i).next;
        } while (i != first);
        while (all.id.n > from + 1 && AT(all.id, all.id.n - 1) == AT(all.id, from)) { all.id.n--; all.of.n--; all.at.n--; }
        D2s one = {0};
        for (size_t q = from; q < all.at.n; q++) PUSH(own, one, AT(all.at, q));
        PUSH(own, loops, ((Loop){from, (uint32_t)all.at.n, loop_area2(one)}));
    }
    size_t large = 0;
    for (size_t k = 1; k < loops.n; k++) if (AT(loops, k).area > AT(loops, large).area) large = k;
    for (size_t k = 0; k < loops.n; k++) {
        const Loop l = AT(loops, k ? k - (k <= large) : large);
        if (k) { if (l.to - l.from < 3) continue; PUSH(own, o.holes, (uint32_t)o.at.n); }
        for (uint32_t q = l.from; q < l.to; q++) { PUSH(own, o.at, AT(all.at, q)); PUSH(own, o.id, AT(all.id, q)); PUSH(own, o.of, AT(all.of, q)); }
    }
    return o;
}
/// Long thin triangles turned into better ones, as long as there are any: no point within another's circle.
static void evened(Mem *own, const Outlines *o, Tris *t) {
    for (int pass = 0; pass < 12; pass++) {
        Seen seen;
        seen_open(&seen, own, t->n * 2);
        Flags done = flags(own, t->n);
        bool any = false;
        for (uint32_t i = 0; i < t->n; i++) for (uint32_t k = 0; k < 3; k++) {
            if (AT(done, i)) break;
            const uint32_t a = AT(*t, i).v[k], b = AT(*t, i).v[(k + 1) % 3], c = AT(*t, i).v[(k + 2) % 3];
            uint32_t *was = solid_seen(&seen, pair_of(a, b));
            if (*was == UINT32_MAX) { *was = i * 3 + k; continue; }
            const uint32_t j = *was / 3, q = *was % 3;
            if (AT(done, j) || j == i || AT(*t, j).v[q] != b) continue;
            const uint32_t d = AT(*t, j).v[(q + 2) % 3];
            const D2 pa = AT(o->at, a), pb = AT(o->at, b), pc = AT(o->at, c), pd = AT(o->at, d);
            if (!(side_of(pc, pa, pd) > 0.) || !(side_of(pd, pb, pc) > 0.)) continue;
            // The angles at c and d together more than a half turn.
            #define COS_SIN(at, x, y, co, si) const double co = (x.c[0] - at.c[0]) * (y.c[0] - at.c[0]) + (x.c[1] - at.c[1]) * (y.c[1] - at.c[1]), si = fabs(side_of(at, x, y))
            COS_SIN(pc, pa, pb, c0, s0);
            COS_SIN(pd, pa, pb, c1, s1);
            #undef COS_SIN
            if (!(s0 * c1 + c0 * s1 < -1e-9 * (fabs(c0 * c1) + s0 * s1))) continue;
            AT(*t, i) = (Tri){{c, a, d}};
            AT(*t, j) = (Tri){{d, b, c}};
            AT(done, i) = AT(done, j) = 1;
            any = true;
        }
        if (!any) return;
    }
}
typedef struct { Tris tris; } Cut;
LIST(Cut, Cuts);
typedef struct { Edging *e; Cuts cut; Flags wrong; Ids sides; } Cutting;
/// A face within its new outline; what of it crosses itself is told by the edges that are too wide.
static bool cut_face(Edging *e, uint32_t face, Tris *out) {
    Mem own;
    mem_open(&own);
    const Outlines o = outlines(e, &own, face);
    const size_t n = o.at.n;
    bool well = n >= 3;
    // Where each side ends: the next place, or the first of its outline.
    Ids next = {0};
    for (size_t i = 0, h = 0, from = 0; i < n; i++) {
        const bool last = i + 1 == (h < o.holes.n ? AT(o.holes, h) : n);
        PUSH(&own, next, (uint32_t)(last ? from : i + 1));
        if (last) { from = i + 1; h++; }
    }
    if (n < 20000) for (size_t i = 0; i < n; i++) for (size_t j = i + 1; j < n; j++) {
        const uint32_t a = AT(o.id, i), b = AT(o.id, AT(next, i)), c = AT(o.id, j), d = AT(o.id, AT(next, j));
        if (a == c || a == d || b == c || b == d || !crosses(AT(o.at, i), AT(o.at, AT(next, i)), AT(o.at, j), AT(o.at, AT(next, j)))) continue;
        too_wide_at(e, &AT(e->rims, AT(o.of, i))); too_wide_at(e, &AT(e->rims, AT(o.of, j)));
        well = false;
    }
    Tris t = {0};
    if (well) {
        D2s first = {0};
        for (size_t i = 0; i < (o.holes.n ? AT(o.holes, 0) : n); i++) PUSH(&own, first, AT(o.at, i));
        well = loop_area2(first) > 0.;
        if (well) t = mesh_polygon(&own, o.at, o.holes);
        double area = 0., want = 0.;
        for (size_t i = 0; i < t.n; i++) area += fabs(side_of(AT(o.at, t.p[i].v[0]), AT(o.at, t.p[i].v[1]), AT(o.at, t.p[i].v[2])));
        for (size_t i = 0; i < n; i++) { const D2 p = AT(o.at, i), q = AT(o.at, AT(next, i)); want += p.c[0] * q.c[1] - p.c[1] * q.c[0]; }
        well = well && t.n == n - 2 + 2 * o.holes.n && fabs(area - want) <= 1e-6 * fabs(want) + e->tight * e->tight;
        if (!well) for (size_t i = 0; i < n; i++) too_wide_at(e, &AT(e->rims, AT(o.of, i)));
    }
    if (well) {
        for (size_t i = 0; i < t.n; i++) if (side_of(AT(o.at, t.p[i].v[0]), AT(o.at, t.p[i].v[1]), AT(o.at, t.p[i].v[2])) < 0.) { const uint32_t x = t.p[i].v[1]; t.p[i].v[1] = t.p[i].v[2]; t.p[i].v[2] = x; }
        evened(&own, &o, &t);
        out->n = 0;
        for (size_t i = 0; i < t.n; i++) PUSH(e->mem, *out, ((Tri){{AT(o.id, t.p[i].v[0]), AT(o.id, t.p[i].v[1]), AT(o.id, t.p[i].v[2])}}));
    }
    mem_close(&own);
    return well;
}

// ---- strips along the edges, patches at the corners
typedef struct { Mem *mem; Tris tris; Floats inner, wear, even; } Laid;
static void put_tri(Laid *o, uint32_t a, uint32_t b, uint32_t c, float inner, float wear, float even) {
    if (a == b || b == c || c == a) return;
    PUSH(o->mem, o->tris, ((Tri){{a, b, c}}));
    PUSH(o->mem, o->inner, inner); PUSH(o->mem, o->wear, wear); PUSH(o->mem, o->even, even);
}
static bool outward_of(const Edging *e, const Rim *r) { return ddot(dcross(AT(e->facets, AT(e->rims, r->twin).face).n, way_of(e, r)), AT(e->facets, r->face).n) > 0.; }
/// How round it is: a circle's arc from the one face to the other, its middle drawn this much to where the faces would meet.
static double draws(const Edging *e, const Rim *r) {
    const D3 w = way_of(e, r), a = dcross(AT(e->facets, r->face).n, w), b = dcross(w, AT(e->facets, AT(e->rims, r->twin).face).n);
    return sin(acos(within(ddot(a, b), -1., 1.)) / 2.);
}
static Stretch arc_of(Edging *e, uint32_t p, uint32_t q, D3 to, double w) {
    const Stretch s = {(uint32_t)e->arcs.n, e->seg + 1};
    const D3 a = AT(e->p, p), b = AT(e->p, q);
    PUSH(e->mem, e->arcs, p);
    for (uint32_t k = 1; k < e->seg; k++) {
        const double t = (double)k / (double)e->seg, x = (1. - t) * (1. - t), y = 2. * t * (1. - t) * w, z = t * t;
        PUSH(e->mem, e->arcs, p == q ? p : made(e, dmul(dadd(dadd(dmul(a, x), dmul(to, y)), dmul(b, z)), 1. / (x + y + z))));
    }
    PUSH(e->mem, e->arcs, q);
    return s;
}
static void corner_closed(Edging *e, Mem *own, uint32_t first, Flags *seen, Laid *o) {
    // Round the point, counter-clockwise from outside: each face's places, then over the edge to the next face.
    Ids loop = {0}, over = {0}, different = {0};
    const uint32_t v = AT(e->rims, first).from;
    uint32_t i = first;
    double w = 0.;
    size_t out = 0;
    do {
        AT(*seen, i) = 1;
        const uint32_t in = AT(e->rims, i).prev;
        const Stretch s = AT(e->corner, i);
        for (uint32_t k = 0; k < s.n; k++) { const uint32_t id = AT(e->list, s.from + k); size_t q = 0; while (q < different.n && AT(different, q) != id) q++; if (q == different.n) PUSH(own, different, id); }
        if (wide_of(e, &AT(e->rims, in)) > 0.) { PUSH(own, over, in); w += draws(e, &AT(e->rims, in)); out += outward_of(e, &AT(e->rims, in)); }
        i = AT(e->rims, in).twin;
    } while (i != first);
    if (over.n) w /= (double)over.n;
    const D3 at = AT(e->p, v);
    if (over.n == 2 && different.n == 2) {
        // A mitre: one arc, which both edges end in.
        const uint32_t a = AT(over, 0), b = AT(over, 1);
        const Stretch s = arc_of(e, *ends(e, a), *begins(e, AT(e->rims, a).twin), at, w);
        AT(e->arc, a) = s;
        AT(e->arc, b) = (Stretch){(uint32_t)e->arcs.n, s.n};
        for (uint32_t k = s.n; k-- > 0;) { const uint32_t id = AT(e->arcs, s.from + k); PUSH(e->mem, e->arcs, id); }
        return;
    }
    for (size_t k = 0; k < over.n; k++) {
        const uint32_t in = AT(over, k), p = *ends(e, in), q = *begins(e, AT(e->rims, in).twin);
        const D3 d = way_of(e, &AT(e->rims, in));
        const double s = (ddot(dsub(AT(e->p, p), at), d) + ddot(dsub(AT(e->p, q), at), d)) / 2.;
        AT(e->arc, in) = arc_of(e, p, q, dadd(at, dmul(d, s)), draws(e, &AT(e->rims, in)));
    }
    if (different.n < 3 && !over.n) return;
    bool sharp = false;
    D3 mid = d3(0., 0., 0.);
    size_t many = 0;
    do {
        const uint32_t in = AT(e->rims, i).prev;
        const Stretch s = AT(e->corner, i), a = AT(e->arc, in);
        for (uint32_t k = s.n; k-- > 0;) { const uint32_t id = AT(e->list, s.from + k); if (!loop.n || AT(loop, loop.n - 1) != id) { PUSH(own, loop, id); mid = dadd(mid, AT(e->p, id)); many++; } sharp |= id == v; }
        if (wide_of(e, &AT(e->rims, in)) > 0.) for (uint32_t k = 1; k < a.n; k++) { const uint32_t id = AT(e->arcs, a.from + k); if (AT(loop, loop.n - 1) != id) PUSH(own, loop, id); }
        i = AT(e->rims, in).twin;
    } while (i != first);
    while (loop.n > 1 && AT(loop, 0) == AT(loop, loop.n - 1)) loop.n--;
    if (loop.n < 3) return;
    const float worn = over.n && out == over.n ? 1.f : 0.f;
    uint32_t hub = sharp ? v : AT(loop, 0);
    if (!sharp && over.n > 1 && loop.n > 3) {
        const double pull = .884 * w / (1. + w) * (out == over.n || !out ? 1. : .5);
        mid = dmul(mid, 1. / (double)many);
        hub = made(e, dadd(mid, dmul(dsub(at, mid), pull)));
    }
    for (size_t k = 0; k < loop.n; k++) put_tri(o, hub, AT(loop, k), AT(loop, (k + 1) % loop.n), 0.f, worn, 0.f);
}

static void outlined(Edging *e) {
    Mem *mem = e->mem;
    Flags seen = flags(mem, e->rims.n);
    Keyeds order = {0}, spare = {0};
    for (uint32_t i = 0; i < e->rims.n; i++) {
        if (e->rims.p[i].gone || AT(seen, i)) continue;
        uint32_t k = i;
        do { AT(seen, k) = 1; k = AT(e->rims, k).next; } while (k != i);
        PUSH(mem, order, ((Keyed){two(e->rims.p[i].face, i), i}));
    }
    sort_keyed(mem, &order, &spare, 1);
    e->first.n = e->first_face.n = 0;
    for (size_t i = 0; i < order.n; i++) { while (e->first_face.n <= AT(order, i).key >> 32) PUSH(mem, e->first_face, (uint32_t)i); PUSH(mem, e->first, AT(order, i).v); }
    while (e->first_face.n <= e->facets.n) PUSH(mem, e->first_face, (uint32_t)order.n);
}

Why form_edges(Mem *mem, const FormEdges *how, const Mesh *m, unsigned threads, Mesh *out) {
    Mem own;
    mem_open(&own);
    Mesh whole_ = mesh_weld(&own, m, 1e-6f, threads), tri = mesh_triangulate(&own, &whole_), t = skin_unslivered(&own, &tri);
    t = mesh_compact(&own, &t);
    Box3 b;
    Edging e = {.mem = &own, .seg = how->seg};
    Why bad = mesh_box(&t, &b) && faces_of(&t) ? NULL : "edges() has nothing to work on";
    if (!bad && !(isfinite(len(sub(b.hi, b.lo))) && len(sub(b.hi, b.lo)) < 1e6f)) bad = "edges() cannot work on what has no size, or one past all measure";
    const size_t points = t.at.n;
    Tris *cut = NULL;
    if (!bad) {
        e.tight = most(2e-6, (double)len(sub(b.hi, b.lo)) * 2e-6);
        for (size_t i = 0; i < points; i++) PUSH(&own, e.p, wide(AT(t.at, i)));
        bad = faces_and_rims(&e, &t, how, threads);
    }
    if (!bad) {
        bool any = false;
        straightened(&e, points);
        runs(&e, points);
        for (size_t i = 0; i < e.rims.n; i++) any |= !e.rims.p[i].gone && e.rims.p[i].w > 0.;
        if (!any) bad = solid_why(&own, "edges() found no edge to round that turns by more than %s degrees%s", solid_real(&own, how->sharp), how->boxed ? " in that box" : how->n_but ? " and is none of but='s" : "");
    }
    // As wide as asked where there is room; where there is not, narrower, all along that edge.
    for (int tries = 0; !bad; tries++) {
        // The outlines of each face, one edge of each.
        if (!tries) outlined(&e);
        if (!cut) { size_t cap = 0; cut = mem_grow(&own, NULL, &cap, e.facets.n, sizeof *cut); }
        bool well = true, any = false;
        e.p.n = points;
        FILL(e.bad, 0);
        FILL(e.melt, 0);
        corners(&e);
        for (size_t k = 0; k < e.first.n; k++) met(&e, AT(e.first, k));
        for (size_t i = 0; i < e.bad.n; i++) well &= !e.bad.p[i];
        for (size_t i = 0; i < e.melt.n; i++) well &= !e.melt.p[i];
        for (uint32_t f = 0; f < e.facets.n && well; f++) well = AT(e.first_face, f) == AT(e.first_face, f + 1) || cut_face(&e, f, &cut[f]);
        if (well) break;
        // One face said so: the others are asked too, so that all that is too wide is narrowed at once.
        for (uint32_t f = 0; f < e.facets.n; f++) if (AT(e.first_face, f) != AT(e.first_face, f + 1)) cut_face(&e, f, &cut[f]);
        if (melted(&e)) {
            straightened(&e, points);
            runs(&e, points);
            outlined(&e);
            continue;
        }
        for (size_t i = 0; i < e.bad.n; i++) if (e.bad.p[i]) { double *w = &AT(e.share, i); any |= *w > 0.; *w = *w > .1 ? *w * .8 : 0.; }
        if (!any || tries > 600) bad = "edges() cannot follow the faces of this solid: remesh() or mend() it first";
    }
    if (!bad) {
        Laid o = {.mem = &own};
        for (uint32_t f = 0; f < e.facets.n; f++) if (!AT(e.facets, f).gone) for (size_t i = 0; i < cut[f].n; i++) put_tri(&o, cut[f].p[i].v[0], cut[f].p[i].v[1], cut[f].p[i].v[2], AT(e.facets, f).cut ? 1.f : 0.f, AT(e.facets, f).wear, 1.f);
        SIZED(&own, e.arc, e.rims.n);
        FILL(e.arc, ((Stretch){0}));
        Flags seen = flags(&own, e.rims.n);
        for (uint32_t i = 0; i < e.rims.n; i++) if (!e.rims.p[i].gone && !AT(seen, i)) { Mem one; mem_open(&one); corner_closed(&e, &one, i, &seen, &o); mem_close(&one); }
        for (uint32_t i = 0; i < e.rims.n; i++) {
            const Rim *r = &e.rims.p[i];
            if (r->gone || r->twin < i || !(wide_of(&e, r) > 0.)) continue;
            const Stretch u = AT(e.arc, i), v = AT(e.arc, r->twin);
            const float inner = AT(e.facets, r->face).cut && AT(e.facets, AT(e.rims, r->twin).face).cut ? 1.f : 0.f, worn = outward_of(&e, r) ? 1.f : 0.f;
            for (uint32_t k = 0; k + 1 < u.n && k + 1 < v.n; k++) {
                const uint32_t a = AT(e.arcs, u.from + k), c = AT(e.arcs, u.from + k + 1), d = AT(e.arcs, v.from + v.n - 1 - k), g = AT(e.arcs, v.from + v.n - 2 - k);
                // By the shorter way across.
                if (dlen(dsub(AT(e.p, a), AT(e.p, g))) <= dlen(dsub(AT(e.p, d), AT(e.p, c)))) { put_tri(&o, a, d, g, inner, worn, 0.f); put_tri(&o, a, g, c, inner, worn, 0.f); }
                else { put_tri(&o, a, d, c, inner, worn, 0.f); put_tri(&o, d, g, c, inner, worn, 0.f); }
            }
        }
        V3s at = {0};
        for (size_t i = 0; i < e.p.n; i++) PUSH(&own, at, small(AT(e.p, i)));
        Mesh all = mesh_of_tris(&own, at, o.tris);
        set_f32(&own, &all, "wear", BY_FACE, o.wear); set_f32(&own, &all, "inner", BY_FACE, o.inner); set_f32(&own, &all, "even", BY_FACE, o.even);
        *out = mesh_compact(mem, &all);
        solid_box_uv(mem, out, 0, 1., d2(0., 0.));
        if (net_marked(m)) net_carry(mem, &m, 1, out, .02f, threads);
    }
    if (bad) bad = solid_why(mem, "%s", bad);
    mem_close(&own);
    return bad;
}
