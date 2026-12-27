// Cloth that went through itself, taken apart again by what makes the line shorter along which it cuts itself: src/cloth/untangle.rs in C,
// where it is told why.
#include "cloth/in.h"

/// An edge that goes through a triangle: its ends and how far along it, the triangle's points and the share of each.
typedef struct { Edge edge; double s; Tri tri; double g[3]; D3 way; } Cut;
LIST(Cut, Cuts);
typedef struct { Apart *apart; Edges across; } Sides;     // each edge with the points across from it, the same twice at a border

static Sides sides_of(Mem *m, size_t n, Tris tris, unsigned threads) {
    Sides s = {.apart = apart_new(m, n, tris, (Edges){0}, 1e-3, 1e-2, threads)};
    Edges e = apart_edges(s.apart);
    Book at = book_of(m, e.n);
    for (size_t i = 0; i < e.n; i++) *book_at(&at, side_key(AT(e, i).v[0], AT(e, i).v[1])) = (uint32_t)i;
    ZEROED(m, s.across, e.n);
    for (size_t i = 0; i < e.n; i++) AT(s.across, i).v[0] = AT(s.across, i).v[1] = NOT_ONE;
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        Tri f = AT(tris, t);
        uint32_t c = f.v[(k + 2) % 3];
        Edge *o = &AT(s.across, book_has(&at, side_key(f.v[k], f.v[(k + 1) % 3])));
        if (o->v[0] == NOT_ONE) *o = (Edge){{c, c}}; else o->v[1] = c;
    }
    return s;
}

static bool cut_at(const Sides *s, D3s x, Tris tris, const Pierced *c, Cut *out) {
    Edges all = apart_edges(s->apart);
    Edge e = AT(all, c->edge), across = AT(s->across, c->edge);
    Tri t = AT(tris, c->tri);
    D3 p = AT(x, e.v[0]), d = dsub(AT(x, e.v[1]), p), a = AT(x, t.v[0]), b = AT(x, t.v[1]), r = AT(x, t.v[2]);
    D3 at = dadd(p, dmul(d, c->s)), n = dunit(dcross(dsub(b, a), dsub(r, a))), along = dunit(d), way = d3(0., 0., 0.);
    double through = ddot(along, n);
    if (fabs(through) < 0.2) through = copysign(0.2, through);
    for (int k = 0; k < 2; k++) {
        if (k == 1 && across.v[1] == across.v[0]) continue;
        D3 o = AT(x, across.v[k]), line = dcross(n, dcross(d, dsub(o, p)));
        if (dlen(line) < 1e-14) continue;
        line = dunit(line);
        if (ddot(line, dsub(o, at)) < 0.) line = dmul(line, -1.);
        way = dadd(way, dsub(line, dmul(n, 2. * ddot(along, line) / through)));
    }
    *out = (Cut){.edge = e, .s = c->s, .tri = t, .way = way};
    cloth_weights(at, a, b, r, out->g);
    // Of a triangle drawn out to a line there is no telling.
    bool sound = true;
    for (int k = 0; k < 3; k++) sound &= isfinite(out->g[k]) && isfinite(way.c[k]);
    return sound;
}

static Cuts cuts_of(Mem *m, const Sides *s, D3s x, Tris tris) {
    Cuts o = {0};
    Cut c;
    Pierceds p = apart_through(m, s->apart, x);
    for (size_t i = 0; i < p.n; i++) if (cut_at(s, x, tris, &AT(p, i), &c)) PUSH(m, o, c);
    return o;
}

/// Which faces of a sheet cut another part of it, or are cut by one.
Flags cloth_crossed(Mem *m, V3s at, Tris tris, unsigned threads) {
    Flags out = {0};
    ZEROED(m, out, tris.n);
    Mem own;
    mem_open(&own);
    D3s x = {0};
    SIZED(&own, x, at.n);
    for (size_t v = 0; v < at.n; v++) AT(x, v) = wide(AT(at, v));
    Sides s = sides_of(&own, x.n, tris, threads);
    Cuts cuts = cuts_of(&own, &s, x, tris);
    Book edges = book_of(&own, cuts.n);
    // A triangle is told by its three points in their order, as the Rust's set of them does: those alike are found by their first two.
    Book faces = book_of(&own, cuts.n);
    Ids next = {0};
    for (size_t i = 0; i < cuts.n; i++) {
        const Cut *c = &AT(cuts, i);
        *book_at(&edges, side_key(c->edge.v[0], c->edge.v[1])) = 0;
        uint32_t *h = book_at(&faces, way_key(c->tri.v[0], c->tri.v[1]));
        PUSH(&own, next, *h);
        *h = (uint32_t)i;
    }
    for (size_t t = 0; t < tris.n; t++) {
        Tri f = AT(tris, t);
        bool cut = false;
        for (uint32_t i = book_has(&faces, way_key(f.v[0], f.v[1])); i != NOT_ONE && !cut; i = AT(next, i)) cut = AT(cuts, i).tri.v[2] == f.v[2];
        for (int k = 0; k < 3 && !cut; k++) cut = book_has(&edges, side_key(f.v[k], f.v[(k + 1) % 3])) != NOT_ONE;
        AT(out, t) = cut;
    }
    mem_close(&own);
    return out;
}

/// How much of a sheet cuts another part of it, or is cut by one: square metres.
float cloth_through(Mem *m, V3s at, Tris tris, unsigned threads) {
    Flags is = cloth_crossed(m, at, tris, threads);
    float s = -0.f;
    for (size_t t = 0; t < tris.n; t++) if (AT(is, t)) {
        V3 a = AT(at, AT(tris, t).v[0]), b = AT(at, AT(tris, t).v[1]), c = AT(at, AT(tris, t).v[2]);
        s += len(cross(sub(b, a), sub(c, a))) / 2.f;
    }
    return s;
}

static void go(D3s by, Reals of, Flags loose, uint32_t v, D3 d, double k) { AT(by, v) = dadd(AT(by, v), dmul(d, k)); AT(of, v) += k; AT(loose, v) = 1; }
/// Each end of what cuts moved the way that makes the cut shorter, no further than about `far`; `held` stay, when it says so.
static void shorter(Mem *m, Cuts cuts, D3s x, double far, Flags held, Flags loose) {
    D3s by = {0};
    Reals of = {0};
    SIZED(m, by, x.n);
    FILL(by, d3(0., 0., 0.));
    ZEROED(m, of, x.n);
    for (size_t i = 0; i < cuts.n; i++) {
        const Cut *c = &AT(cuts, i);
        double l = dlen(c->way);
        D3 d = dmul(c->way, far / sqrt(l * l + 0.25) * 0.5);
        go(by, of, loose, c->edge.v[0], d, 1. - c->s);
        go(by, of, loose, c->edge.v[1], d, c->s);
        for (int k = 0; k < 3; k++) go(by, of, loose, c->tri.v[k], dmul(d, -1.), c->g[k]);
    }
    // What many of them ask of one point is the mean of it.
    for (size_t v = 0; v < x.n; v++) if (AT(of, v) > 0. && !(v < held.n && AT(held, v))) AT(x, v) = dadd(AT(x, v), dmul(AT(by, v), 1. / most(AT(of, v), 0.35)));
}

struct ClothKept {
    Mem *mem;
    Tris tris;
    Sides sides;
    ClothLayers *layers;
    Flags lost;                                       // what is through: no side of it is known
    double step;
    bool met;                                         // whether any of it came near another since it was last looked through
};

ClothKept *cloth_kept(Mem *m, D3s x, Tris tris, double apart, double step, unsigned threads) {
    ClothKept *k = ONE(m, ClothKept);
    k->mem = m; k->tris = COPY_OF(m, tris); k->step = step; k->met = true;
    k->sides = sides_of(m, x.n, k->tris, threads);
    k->layers = cloth_layers(m, x, k->tris, apart, step, threads);
    ZEROED(m, k->lost, x.n);
    return k;
}

/// Holds what came too near off again. Whether anything did.
bool cloth_kept_hold(ClothKept *k, D3s x) {
    bool near = cloth_layers_part(k->layers, x, k->lost) > 0;
    k->met |= near;
    return near;
}

/// A few turns of what makes the lines along which it cuts itself shorter. Whether there were any.
bool cloth_kept_part(ClothKept *k, D3s x, size_t turns) {
    if (!k->met) return false;
    k->met = false;
    bool any = false;
    for (size_t turn = 0; turn < turns; turn++) {
        Mem own;
        mem_open(&own);
        Cuts cuts = cuts_of(&own, &k->sides, x, k->tris);
        bool had = false, some = cuts.n > 0;
        for (size_t v = 0; v < k->lost.n; v++) had |= AT(k->lost, v);
        if (some || had) {
            any = true;
            k->met = some;
            FILL(k->lost, 0);
            shorter(&own, cuts, x, k->step * 0.2, (Flags){0}, k->lost);
            cloth_layers_anew(k->layers, x);
        }
        mem_close(&own);
        if (!some) break;
    }
    return any;
}

typedef struct { ClothSewn *b; const ClothOn *r; } Clearing;
static void clear_of(void *of, size_t from, size_t to) {
    Clearing *c = of;
    for (size_t v = from; v < to; v++) {
        if (AT(c->b->held, v)) continue;
        D3 *p = &AT(c->b->at, v), at, way;
        double d;
        for (size_t w = 0; w < c->r->walls.n; w++) if (cloth_wall_look(c->r->walls.p[w], *p, 0.03f, &d, &at, &way) && d < c->r->gap) *p = dadd(*p, dmul(way, c->r->gap - d));
        if (c->r->floored) p->c[2] = most(p->c[2], c->r->floor + c->r->gap);
    }
}

/// Takes a cloth apart where it goes through itself, clear of its `walls`, its threads as long as they are. How many places are left; as it
/// was when none of it helped.
size_t cloth_untangle(ClothSewn *b, const ClothOn *r, size_t was) {
    Mem all;
    mem_open(&all);
    size_t n = b->at.n, best = was, since = 0;
    Sides sides = sides_of(&all, n, b->tris, r->threads);
    Reals w = {0};
    SIZED(&all, w, n);
    for (size_t v = 0; v < n; v++) AT(w, v) = AT(b->held, v) ? 0. : 1. / AT(b->mass, v);
    double apart = r->apart > 0. ? r->apart : r->gap;
    D3s kept = COPY_OF(&all, b->at), round_ = COPY_OF(&all, b->at);
    for (int turn = 0; turn < 160; turn++) {
        Mem own;
        mem_open(&own);
        Cuts cuts = cuts_of(&own, &sides, b->at, b->tris);
        if (cuts.n < best) { best = cuts.n; copy(kept.p, b->at.p, n * sizeof *kept.p); since = 0; } else since++;
        if (!cuts.n || since > 40) { mem_close(&own); break; }
        // Each as far as a few of its turns take it.
        Flags loose = COPY_OF(&own, b->held);
        copy(round_.p, b->at.p, n * sizeof *round_.p);
        shorter(&own, cuts, b->at, b->step * 0.35, b->held, loose);
        // The threads take the rest of it along.
        for (int k = 0; k < 6; k++) for (size_t i = 0; i < b->ties.n; i++) {
            const Tie *t = &AT(b->ties, i);
            uint32_t p = t->v[0], q = t->v[1];
            D3 d = dsub(AT(b->at, p), AT(b->at, q));
            double s = AT(w, p) + AT(w, q), l = dlen(d);
            if (s == 0. || l < 1e-12) continue;
            D3 by = dmul(d, (t->rest - l) / (s * l) * 0.9);
            AT(b->at, p) = dadd(AT(b->at, p), dmul(by, AT(w, p)));
            AT(b->at, q) = dsub(AT(b->at, q), dmul(by, AT(w, q)));
        }
        // What is well apart stays so; by a cut nothing yet knows its side.
        if (turn % 2 == 0) cloth_layers_part(cloth_layers(&own, round_, b->tris, apart * 0.7, b->step, r->threads), b->at, loose);
        Clearing c = {b, r};
        share(n, 1024, r->threads, clear_of, &c);
        mem_close(&own);
    }
    copy(b->at.p, kept.p, n * sizeof *kept.p);
    mem_close(&all);
    return best;
}
