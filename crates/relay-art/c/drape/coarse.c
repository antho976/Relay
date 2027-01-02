// A cloth as some of its own points: an even sheet whatever the maker's triangles are like, so slivers and fans do no harm and the look costs little.
// Each point belongs to the nearest of those chosen, along the cloth; where three of them meet is a triangle (Valette and others 2008, by hand here).
#include "cloth/in.h"
#include "drape/drape.h"
#include "drape/in.h"

// ------------------------------------------------------------------ points in one place

typedef struct { int64_t c[3]; } Cell3;
static uint64_t cell_key(Cell3 c) { return ((uint64_t)c.c[0] * 0x9E3779B97F4A7C15u ^ (uint64_t)c.c[1] * 0xC2B2AE3D27D4EB4Fu ^ (uint64_t)c.c[2] * 0x165667B19E3779F9u); }
Ids drape_one(Mem *mem, D3s at, double far) {
    Mem own;
    mem_open(&own);
    Ids one = {0}, next = {0};
    Book cells = book_of(&own, at.n);
    SIZED(mem, one, at.n);
    SIZED(&own, next, at.n);
    FILL(next, NOT_ONE);
    const double cell = most(far, 1e-9) * 4.;
    for (size_t i = 0; i < at.n; i++) {
        const D3 p = AT(at, i);
        int64_t lo[3], hi[3];
        uint32_t found = NOT_ONE;
        for (int k = 0; k < 3; k++) { lo[k] = whole(floor((p.c[k] - far) / cell)); hi[k] = whole(floor((p.c[k] + far) / cell)); }
        for (int64_t x = lo[0]; x <= hi[0]; x++) for (int64_t y = lo[1]; y <= hi[1]; y++) for (int64_t z = lo[2]; z <= hi[2]; z++) {
            for (uint32_t q = book_has(&cells, cell_key((Cell3){{x, y, z}})); q != NOT_ONE; q = AT(next, q)) if (q < found && dlen(dsub(AT(at, q), p)) <= far) found = q;
        }
        AT(one, i) = found == NOT_ONE ? (uint32_t)i : found;
        if (found != NOT_ONE) continue;
        uint32_t *head = book_at(&cells, cell_key((Cell3){{whole(floor(p.c[0] / cell)), whole(floor(p.c[1] / cell)), whole(floor(p.c[2] / cell))}}));
        AT(next, i) = *head;
        *head = (uint32_t)i;
    }
    mem_close(&own);
    return one;
}

// ------------------------------------------------------------------ finer, thicker

D3s drape_ways(Mem *m, D3s at, Tris tris) {
    D3s n = {0};
    ZEROED(m, n, at.n);
    for (size_t t = 0; t < tris.n; t++) {
        const Tri v = AT(tris, t);
        const D3 a = dcross(dsub(AT(at, v.v[1]), AT(at, v.v[0])), dsub(AT(at, v.v[2]), AT(at, v.v[0])));
        for (int k = 0; k < 3; k++) AT(n, v.v[k]) = dadd(AT(n, v.v[k]), a);
    }
    for (size_t i = 0; i < n.n; i++) AT(n, i) = dunit(AT(n, i));
    return n;
}
void drape_finer(Mem *m, D3s *at, Tris *tris, Edges *mid) {
    const SideList s = cloth_sides_of(m, *tris);
    const size_t had = at->n;
    const D3s n = drape_ways(m, *at, *tris);
    Book of = book_of(m, s.ends.n);
    D3s to = {0};
    Tris out = {0};
    SIZED(m, to, had + s.ends.n);
    copy(to.p, at->p, had * sizeof *at->p);
    for (size_t e = 0; e < s.ends.n; e++) {
        const Edge v = AT(s.ends, e);
        const D3 a = AT(*at, v.v[0]), b = AT(*at, v.v[1]), d = dsub(b, a);
        // On the curve that leaves each end square to its way out.
        const D3 na = AT(n, v.v[0]), nb = AT(n, v.v[1]), up = dsub(dmul(nb, ddot(d, nb)), dmul(na, ddot(d, na)));
        AT(to, had + e) = dadd(dmul(dadd(a, b), 0.5), dmul(up, 0.125));
        *book_at(&of, side_key(v.v[0], v.v[1])) = (uint32_t)(had + e);
        PUSH(m, *mid, v);
    }
    for (size_t t = 0; t < tris->n; t++) {
        const Tri v = AT(*tris, t);
        uint32_t e[3];
        for (int k = 0; k < 3; k++) e[k] = book_has(&of, side_key(v.v[k], v.v[(k + 1) % 3]));
        PUSH(m, out, (Tri){{v.v[0], e[0], e[2]}});
        PUSH(m, out, (Tri){{e[0], v.v[1], e[1]}});
        PUSH(m, out, (Tri){{e[2], e[1], v.v[2]}});
        PUSH(m, out, (Tri){{e[0], e[1], e[2]}});
    }
    *at = to;
    *tris = out;
}
static void halfway(Mem *m, Reals *l, Edges mid) { if (l->n) for (size_t i = 0; i < mid.n; i++) PUSH(m, *l, (AT(*l, AT(mid, i).v[0]) + AT(*l, AT(mid, i).v[1])) / 2.); }
static void halfway3(Mem *m, D3s *l, Edges mid) { if (l->n) for (size_t i = 0; i < mid.n; i++) PUSH(m, *l, dmul(dadd(AT(*l, AT(mid, i).v[0]), AT(*l, AT(mid, i).v[1])), 0.5)); }
/// Its triangles in four, and all that was told by point told of the new ones too.
Edges drape_halved(Mem *m, DrapeCloth *c) {
    Edges mid = {0};
    const size_t had = c->at.n;
    drape_finer(m, &c->at, &c->tris, &mid);
    D3s cuts = {0};
    for (size_t t = 0; t + 2 < c->cuts.n; t += 3) {
        D3 a[3], e[3];
        for (size_t k = 0; k < 3; k++) a[k] = AT(c->cuts, t + k);
        for (int k = 0; k < 3; k++) e[k] = dmul(dadd(a[k], a[(k + 1) % 3]), 0.5);
        const D3 four[12] = {a[0], e[0], e[2], e[0], a[1], e[1], e[2], e[1], a[2], e[0], e[1], e[2]};      // as drape_finer has them
        for (size_t k = 0; k < 12; k++) PUSH(m, cuts, four[k]);
    }
    c->cuts = cuts;
    halfway3(m, &c->rest, mid);
    halfway3(m, &c->way, mid);
    Reals *const BY[] = {&c->slack[0], &c->slack[1], &c->stiff, &c->weight, &c->press, &c->packed, &c->hold, &c->crease, &c->along};
    for (size_t i = 0; i < sizeof BY / sizeof *BY; i++) halfway(m, BY[i], mid);
    if (c->pin.n) for (size_t i = 0; i < mid.n; i++) PUSH(m, c->pin, AT(c->pin, AT(mid, i).v[0]) && AT(c->pin, AT(mid, i).v[1]));
    // Two sides whose ends are sewn are sewn in their middles.
    if (c->seams.n) {
        Ids with = {0};
        Book sides = book_of(m, mid.n);
        SIZED(m, with, had);
        FILL(with, NOT_ONE);
        for (size_t i = 0; i < c->seams.n; i++) AT(with, AT(c->seams, i).v[0]) = AT(c->seams, i).v[1];
        for (size_t i = 0; i < mid.n; i++) *book_at(&sides, side_key(AT(mid, i).v[0], AT(mid, i).v[1])) = (uint32_t)(had + i);
        for (size_t i = 0; i < mid.n; i++) {
            const uint32_t a = AT(with, AT(mid, i).v[0]), b = AT(with, AT(mid, i).v[1]);
            if (a == NOT_ONE || b == NOT_ONE || a == b) continue;
            const uint32_t to = book_has(&sides, side_key(a, b));
            if (to != NOT_ONE && to != had + i) PUSH(m, c->seams, (Edge){{(uint32_t)(had + i), to}});
        }
    }
    return mid;
}
size_t drape_thick(Mem *m, D3s *at, Tris *tris, double thick, Ids one, Flags held, unsigned threads, Ids *of, uint32_t *where) {
    const uint32_t n = (uint32_t)at->n;
    const size_t many = tris->n;
    Tris joined = {0}, all = {0};
    D3s to = {0};
    for (size_t t = 0; t < many; t++) { Tri v = AT(*tris, t); for (int k = 0; k < 3; k++) v.v[k] = AT(one, v.v[k]); PUSH(m, joined, v); }
    for (int k = 0; k < 2; k++) for (size_t t = 0; t < many; t++) PUSH(m, *of, (uint32_t)t);
    SIZED(m, all, many * 2);
    for (size_t t = 0; t < many; t++) { const Tri v = AT(*tris, t); AT(all, t) = v; AT(all, many + t) = (Tri){{v.v[0] + n, v.v[2] + n, v.v[1] + n}}; }
    const SideList s = cloth_sides_of(m, joined);
    for (size_t e = 0; e < s.ends.n; e++) {
        if (AT(s.from, e + 1) - AT(s.from, e) != 1) continue;
        const uint32_t t = AT(s.faces, AT(s.from, e));
        const Tri v = AT(joined, t), is = AT(*tris, t);
        for (int k = 0; k < 3; k++) if (side_key(v.v[k], v.v[(k + 1) % 3]) == side_key(AT(s.ends, e).v[0], AT(s.ends, e).v[1])) {
            const uint32_t a = is.v[k], b = is.v[(k + 1) % 3];
            PUSH(m, all, (Tri){{b, a, a + n}});
            PUSH(m, all, (Tri){{b, a + n, b + n}});
            PUSH(m, *of, t);
            PUSH(m, *of, t);
            break;
        }
    }
    const D3s ways = drape_ways(m, *at, joined);
    Edges same = {0};
    Reals part = {0};
    Flags fast = {0};
    SIZED(m, to, at->n * 2);
    SIZED(m, part, n);
    FILL(part, 1.);
    ZEROED(m, fast, n);
    for (uint32_t i = 0; i < n; i++) {
        if (i < held.n && AT(held, i)) AT(fast, AT(one, i)) = 1;
        if (AT(one, i) != i) { PUSH(m, same, ((Edge){{i, AT(one, i)}})); PUSH(m, same, ((Edge){{i + n, AT(one, i) + n}})); }
    }
    Apart *self = apart_new(m, to.n, all, same, 1e-4, thick, threads);
    size_t left = 0;
    enum { TURNS = 16 };
    for (int turn = 0; turn <= TURNS; turn++) {
        for (uint32_t i = 0; i < n; i++) {
            const uint32_t o = AT(one, i);
            const double in = AT(fast, o) && AT(part, o) > 0.1 ? 0. : 0.5;
            const D3 up = dmul(AT(ways, o), thick * AT(part, o));
            AT(to, i) = dadd(AT(*at, i), dmul(up, 1. - in));
            AT(to, i + n) = dsub(AT(*at, i), dmul(up, in));
        }
        Pierceds cuts = apart_through(m, self, to);
        const Edges sides = apart_edges(self);
        left = 0;
        for (size_t i = 0; i < cuts.n; i++) {
            bool own = false;            // where both skins are one a point lies in its own triangles
            for (int k = 0; k < 2; k++) for (int c = 0; c < 3; c++) { const uint32_t p = AT(one, AT(sides, AT(cuts, i).edge).v[k] % n); own |= p == AT(one, AT(all, AT(cuts, i).tri).v[c] % n) && !(AT(part, p) > 0.); }
            if (!own) AT(cuts, left++) = AT(cuts, i);
        }
        if (!left || turn == TURNS) { if (left) *where = AT(all, AT(cuts, left / 2).tri).v[0] % n; break; }
        Flags thin = {0};
        ZEROED(m, thin, n);
        for (size_t i = 0; i < left; i++) {
            for (int k = 0; k < 2; k++) AT(thin, AT(one, AT(sides, AT(cuts, i).edge).v[k] % n)) = 1;
            for (int k = 0; k < 3; k++) AT(thin, AT(one, AT(all, AT(cuts, i).tri).v[k] % n)) = 1;
        }
        for (uint32_t i = 0; i < n; i++) if (AT(thin, i)) AT(part, i) *= turn + 6 < TURNS ? 0.7 : 0.;
        // Folded flat on itself within one triangle there is no side to go to at all: both skins are one there.
        // Thinner by and by on the way there, or its skin would have a step.
        for (int k = 0; k < 2; k++) for (size_t e = 0; e < s.ends.n; e++) {
            const Edge v = AT(s.ends, e);
            for (int c = 0; c < 2; c++) AT(part, v.v[c]) = least(AT(part, v.v[c]), AT(part, v.v[1 - c]) + 0.2);
        }
    }
    *at = to;
    *tris = all;
    return left;
}

// ------------------------------------------------------------------ fewer

typedef struct { double far; uint32_t v; } Wait;
LIST(Wait, Waits);
static bool sooner(const Wait *a, const Wait *b) { return a->far != b->far ? a->far < b->far : a->v < b->v; }
static void put_in(Mem *m, Waits *h, Wait w) {
    PUSH(m, *h, w);
    for (size_t i = h->n - 1; i;) {
        const size_t up = (i - 1) / 2;
        if (!sooner(&AT(*h, i), &AT(*h, up))) break;
        const Wait x = AT(*h, i);
        AT(*h, i) = AT(*h, up);
        AT(*h, up) = x;
        i = up;
    }
}
static Wait taken_out(Waits *h) {
    const Wait first = AT(*h, 0);
    AT(*h, 0) = AT(*h, h->n - 1);
    h->n--;
    for (size_t i = 0;;) {
        size_t low = i;
        for (size_t c = i * 2 + 1; c < i * 2 + 3 && c < h->n; c++) if (sooner(&AT(*h, c), &AT(*h, low))) low = c;
        if (low == i) return first;
        const Wait x = AT(*h, i);
        AT(*h, i) = AT(*h, low);
        AT(*h, low) = x;
        i = low;
    }
}
typedef struct { Mem *m; Ids from, to; Reals far, long_; Ids label; Waits wait, later; double apart; DrapeFew *out; } Spread;
/// One more is chosen, and what is nearer to it than to any before goes over to it.
static void chosen(Spread *s, uint32_t v) {
    if (AT(s->far, v) == 0.) return;
    const uint32_t own = (uint32_t)s->out->from.n;
    PUSH(s->m, s->out->from, v);
    AT(s->far, v) = 0.;
    AT(s->label, v) = own;
    s->wait.n = 0;
    put_in(s->m, &s->wait, (Wait){0., v});
    while (s->wait.n) {
        const Wait w = taken_out(&s->wait);
        if (w.far > AT(s->far, w.v)) continue;
        if (w.far >= s->apart) put_in(s->m, &s->later, w);
        // What is further off is asked again by whichever is chosen next.
        if (w.far > s->apart * 1.5) continue;
        for (uint32_t i = AT(s->from, w.v); i < AT(s->from, w.v + 1); i++) {
            const uint32_t q = AT(s->to, i);
            const double far = w.far + AT(s->long_, i);
            if (!(far < AT(s->far, q))) continue;
            AT(s->far, q) = far;
            AT(s->label, q) = own;
            put_in(s->m, &s->wait, (Wait){far, q});
        }
    }
}
/// How many holes and handles a cloth has, as one number: points less edges and triangles more.
static int64_t shape_of(Mem *m, size_t points, Tris tris, size_t *crowded) {
    const SideList s = cloth_sides_of(m, tris);
    Flags used = {0};
    int64_t n = 0;
    ZEROED(m, used, points);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) AT(used, AT(tris, t).v[k]) = 1;
    for (size_t i = 0; i < points; i++) n += AT(used, i);
    for (size_t e = 0; e < s.ends.n; e++) *crowded += AT(s.from, e + 1) - AT(s.from, e) > 2;
    return n - (int64_t)s.ends.n + (int64_t)tris.n;
}
typedef struct { uint32_t v[3]; int32_t ways; uint32_t first; } Three;
LIST(Three, Threes);
static int by_three(const void *a, const void *b) {
    const Three *x = a, *y = b;
    for (int k = 0; k < 3; k++) if (x->v[k] != y->v[k]) return x->v[k] < y->v[k] ? -1 : 1;
    return (x->first > y->first) - (x->first < y->first);
}
static int by_first(const void *a, const void *b) { const uint32_t x = ((const Three *)a)->first, y = ((const Three *)b)->first; return (x > y) - (x < y); }
bool drape_few(Mem *mem, D3s at, Tris tris, const Ids *lines, size_t many, Edges tied, const DrapeCloth *cut, double apart, DrapeFew *out) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    const SideList e = cloth_sides_of(m, tris);
    Spread s = {.m = m, .apart = apart};
    DrapeFew few = {.apart = apart};
    s.out = &few;
    ZEROED(m, s.from, at.n + 1);
    for (size_t i = 0; i < e.ends.n; i++) for (int k = 0; k < 2; k++) AT(s.from, AT(e.ends, i).v[k] + 1)++;
    for (size_t i = 0; i < at.n; i++) AT(s.from, i + 1) += AT(s.from, i);
    Ids put = COPY_OF(m, s.from);
    SIZED(m, s.to, e.ends.n * 2);
    SIZED(m, s.long_, e.ends.n * 2);
    for (size_t i = 0; i < e.ends.n; i++) for (int k = 0; k < 2; k++) {
        const Edge v = AT(e.ends, i);
        const uint32_t c = AT(put, v.v[k])++;
        AT(s.to, c) = v.v[1 - k];
        double long_ = MOST;
        if (cut) for (uint32_t j = AT(e.from, i); j < AT(e.from, i + 1); j++) for (int q = 0; q < 3; q++) {
            const Tri f = AT(tris, AT(e.faces, j));
            if (side_key(f.v[q], f.v[(q + 1) % 3]) == side_key(v.v[0], v.v[1])) long_ = least(long_, drape_cut_side(cut, AT(e.faces, j), q));
        }
        AT(s.long_, c) = most(cut ? long_ : dlen(dsub(AT(at, v.v[0]), AT(at, v.v[1]))), 1e-12);
    }
    SIZED(m, s.far, at.n);
    FILL(s.far, MOST);
    SIZED(m, s.label, at.n);
    FILL(s.label, NOT_ONE);
    Ids pair = {0};
    SIZED(m, pair, at.n);
    FILL(pair, NOT_ONE);
    for (size_t i = 0; i < tied.n; i++) { const Edge v = AT(tied, i); AT(pair, v.v[0]) = v.v[1]; AT(pair, v.v[1]) = v.v[0]; }
    for (size_t l = 0; l < many; l++) for (size_t i = 0; i < lines[l].n; i++) {
        const uint32_t v = AT(lines[l], i);
        if (AT(s.far, v) < apart * 0.8 && i && i + 1 < lines[l].n) continue;
        if (AT(s.far, v) < apart * 0.3) continue;
        chosen(&s, v);
        if (AT(pair, v) != NOT_ONE) chosen(&s, AT(pair, v));
    }
    Flags used = {0};
    ZEROED(m, used, at.n);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) AT(used, AT(tris, t).v[k]) = 1;
    for (size_t i = 0; i < at.n; i++) {
        if (!AT(used, i)) continue;
        // The nearest of those that are far enough from all, so that they lie close and even.
        while (s.later.n) { const Wait w = taken_out(&s.later); if (w.far == AT(s.far, w.v)) chosen(&s, w.v); }
        if (AT(s.far, i) == MOST) chosen(&s, (uint32_t)i);
    }
    while (s.later.n) { const Wait w = taken_out(&s.later); if (w.far == AT(s.far, w.v)) chosen(&s, w.v); }
    // ---- where three meet
    Threes all = {0};
    for (size_t t = 0; t < tris.n; t++) {
        const Tri v = AT(tris, t);
        uint32_t a = AT(s.label, v.v[0]), b = AT(s.label, v.v[1]), c = AT(s.label, v.v[2]);
        if (a == b || b == c || c == a) continue;
        // The least first and the way round kept, then in order with a word on whether it was turned.
        Three q = {.first = (uint32_t)t, .ways = 1};
        while (a > b || a > c) { const uint32_t x = a; a = b; b = c; c = x; }
        if (b > c) { const uint32_t x = b; b = c; c = x; q.ways = -1; }
        q.v[0] = a; q.v[1] = b; q.v[2] = c;
        PUSH(m, all, q);
    }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_three);
    Threes kept = {0};
    for (size_t i = 0, j; i < all.n; i = j) {
        Three q = AT(all, i);
        for (j = i + 1; j < all.n && !memcmp(AT(all, j).v, q.v, sizeof q.v); j++) q.ways += AT(all, j).ways;
        if (q.ways) PUSH(m, kept, q);
    }
    if (kept.n) qsort(kept.p, kept.n, sizeof *kept.p, by_first);
    Tris to = {0};
    for (size_t i = 0; i < kept.n; i++) { const Three q = AT(kept, i); PUSH(m, to, q.ways > 0 ? ((Tri){{q.v[0], q.v[1], q.v[2]}}) : ((Tri){{q.v[0], q.v[2], q.v[1]}})); }
    size_t crowded = 0, was = 0;
    const bool same = shape_of(m, at.n, tris, &was) == shape_of(m, few.from.n, to, &crowded) && crowded <= was;
    *out = (DrapeFew){.from = COPY_OF(mem, few.from), .label = COPY_OF(mem, s.label), .tris = COPY_OF(mem, to), .apart = apart};
    mem_close(&own);
    return same;
}

// ------------------------------------------------------------------ all of it as the few have it

typedef struct { D3s at; const DrapeFew *few; Ids from, of; D3s ways, own; DrapeHolds out; } Holding;
static void nearest_of(const Holding *h, uint32_t l, D3 p, double *best, DrapeHold *o) {
    for (uint32_t k = AT(h->from, l); k < AT(h->from, l + 1); k++) {
        const Tri v = AT(h->few->tris, AT(h->of, k));
        const D3 a = AT(h->own, v.v[0]), b = AT(h->own, v.v[1]), c = AT(h->own, v.v[2]);
        double w[3];
        cloth_weights(p, a, b, c, w);
        const double far = dlen(dsub(p, dadd(dadd(dmul(a, w[0]), dmul(b, w[1])), dmul(c, w[2]))));
        if (!(far < *best)) continue;
        *best = far;
        *o = (DrapeHold){{v.v[0], v.v[1], v.v[2]}, {w[0], w[1], w[2]}};
    }
}
static void held_by(void *of, size_t from, size_t to) {
    const Holding *h = of;
    for (size_t i = from; i < to; i++) {
        const uint32_t l = AT(h->few->label, i);
        DrapeHold *o = &AT(h->out, i);
        *o = (DrapeHold){{l, l, l}, {1., 0., 0.}};
        if (l == NOT_ONE) continue;
        double best = MOST;
        // Its own triangles, and where it lies off them all those beside them: by an edge it may lie on the far side of the next.
        nearest_of(h, l, AT(h->at, i), &best, o);
        if (best > h->few->apart * 0.02) for (uint32_t k = AT(h->from, l); k < AT(h->from, l + 1); k++) for (int c = 0; c < 3; c++) {
            const uint32_t v = AT(h->few->tris, AT(h->of, k)).v[c];
            if (v != l) nearest_of(h, v, AT(h->at, i), &best, o);
        }
    }
}
static D3s picked(Mem *m, D3s at, Ids which) { D3s o = {0}; SIZED(m, o, which.n); for (size_t i = 0; i < which.n; i++) AT(o, i) = AT(at, AT(which, i)); return o; }
DrapeHolds drape_holds(Mem *mem, D3s at, const DrapeFew *few, unsigned threads) {
    Mem own;
    mem_open(&own);
    Holding h = {.at = at, .few = few};
    h.own = picked(&own, at, few->from);
    ZEROED(&own, h.from, few->from.n + 1);
    for (size_t t = 0; t < few->tris.n; t++) for (int k = 0; k < 3; k++) AT(h.from, AT(few->tris, t).v[k] + 1)++;
    for (size_t i = 0; i < few->from.n; i++) AT(h.from, i + 1) += AT(h.from, i);
    Ids put = COPY_OF(&own, h.from);
    SIZED(&own, h.of, few->tris.n * 3);
    for (size_t t = 0; t < few->tris.n; t++) for (int k = 0; k < 3; k++) AT(h.of, AT(put, AT(few->tris, t).v[k])++) = (uint32_t)t;
    SIZED(mem, h.out, at.n);
    share(at.n, 1024, threads, held_by, &h);
    mem_close(&own);
    return h.out;
}

/// Three ways square to each other, as columns.
typedef struct { D3 x, y, n; } Stand;
LIST(Stand, Stands);
static D3 stood(const Stand *s, D3 d) { return d3(ddot(d, s->x), ddot(d, s->y), ddot(d, s->n)); }
static D3 laid(const Stand *s, D3 q) { return dadd(dadd(dmul(s->x, q.c[0]), dmul(s->y, q.c[1])), dmul(s->n, q.c[2])); }
static D3 square_to(D3 d, D3 n) { return dsub(d, dmul(n, ddot(d, n))); }
typedef struct { D3s at, was, now, to, lay[2], next; const DrapeFew *few; DrapeHolds holds; Stands from, till; Ids first, beside; Flags pin; } Goes;
/// A place on a triangle, lifted most of the way to where the planes through its corners have it (Boubekeur and Alexa 2008).
static D3 spot_on(D3s at, Stands s, const DrapeHold *h) {
    D3 q = d3(0., 0., 0.), up = d3(0., 0., 0.);
    for (int k = 0; k < 3; k++) q = dadd(q, dmul(AT(at, h->v[k]), h->w[k]));
    for (int k = 0; k < 3; k++) { const D3 n = AT(s, h->v[k]).n; up = dadd(up, dmul(n, h->w[k] * ddot(dsub(AT(at, h->v[k]), q), n))); }
    return dadd(q, dmul(up, 0.7));
}
static void lies_on(void *of, size_t from, size_t to) {
    const Goes *g = of;
    for (size_t i = from; i < to; i++) {
        const DrapeHold h = AT(g->holds, i);
        const bool none = h.v[0] == NOT_ONE || AT(g->pin, i);        // what is pinned lies as it did, and what is round it is drawn even with it
        AT(g->lay[0], i) = none ? AT(g->at, i) : spot_on(g->was, g->from, &h);
        AT(g->lay[1], i) = none ? AT(g->at, i) : spot_on(g->now, g->till, &h);
    }
}
static void evened(void *of, size_t from, size_t to) {
    const Goes *g = of;
    for (size_t i = from; i < to; i++) {
        const uint32_t a = AT(g->first, i), b = AT(g->first, i + 1);
        D3 s = d3(0., 0., 0.);
        for (uint32_t k = a; k < b; k++) s = dadd(s, AT(g->lay[0], AT(g->beside, k)));
        AT(g->next, i) = a == b || AT(g->pin, i) ? AT(g->lay[0], i) : dadd(dmul(AT(g->lay[0], i), 0.5), dmul(s, 0.5 / (double)(b - a)));
    }
}
static void goes_along(void *of, size_t from, size_t to) {
    const Goes *g = of;
    for (size_t i = from; i < to; i++) {
        const DrapeHold h = AT(g->holds, i);
        if (h.v[0] == NOT_ONE || AT(g->pin, i)) { AT(g->to, i) = AT(g->at, i); continue; }
        // What it is off the few's cloth turns with it.
        const D3 off = dsub(AT(g->at, i), AT(g->lay[0], i));
        D3 by = d3(0., 0., 0.);
        for (int k = 0; k < 3; k++) by = dadd(by, dmul(laid(&AT(g->till, h.v[k]), stood(&AT(g->from, h.v[k]), off)), h.w[k]));
        AT(g->to, i) = dadd(AT(g->lay[1], i), by);
    }
}
D3s drape_moved(Mem *mem, D3s at, Tris tris, const DrapeFew *few, DrapeHolds holds, D3s now, Flags pin, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    Goes g = {.at = at, .few = few, .holds = holds, .now = now, .pin = pin};
    g.was = picked(m, at, few->from);
    const size_t n = few->from.n;
    const D3s na = drape_ways(m, g.was, few->tris), nb = drape_ways(m, now, few->tris);
    ZEROED(m, g.from, n);
    ZEROED(m, g.till, n);
    typedef struct { double c, s; } Turn;
    LIST(Turn, Turns);
    Turns turn = {0};
    ZEROED(m, turn, n);
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 2; k++) {
        const D3 w = k ? AT(nb, i) : AT(na, i), z = dlen(w) > 0.5 ? w : d3(0., 0., 1.), x = dunit(dcross(fabs(z.c[2]) < 0.9 ? d3(0., 0., 1.) : d3(1., 0., 0.), z));
        *(k ? &AT(g.till, i) : &AT(g.from, i)) = (Stand){x, dcross(z, x), z};
    }
    // How far the cloth has turned round its own way out at each, by all its threads there.
    for (size_t t = 0; t < few->tris.n; t++) for (int k = 0; k < 3; k++) for (int back = 0; back < 2; back++) {
        uint32_t a = AT(few->tris, t).v[k], b = AT(few->tris, t).v[(k + 1) % 3];
        if (back) { const uint32_t x = a; a = b; b = x; }
        const Stand *p = &AT(g.from, a), *q = &AT(g.till, a);
        const D3 d = stood(p, square_to(dsub(AT(g.was, b), AT(g.was, a)), p->n)), e = stood(q, square_to(dsub(AT(now, b), AT(now, a)), q->n));
        AT(turn, a).c += d.c[0] * e.c[0] + d.c[1] * e.c[1];
        AT(turn, a).s += d.c[0] * e.c[1] - d.c[1] * e.c[0];
    }
    for (size_t i = 0; i < n; i++) {
        const double l = hypot(AT(turn, i).c, AT(turn, i).s), c = l > 1e-30 ? AT(turn, i).c / l : 1., s = l > 1e-30 ? AT(turn, i).s / l : 0.;
        Stand *q = &AT(g.till, i);
        const D3 x = dadd(dmul(q->x, c), dmul(q->y, s)), y = dsub(dmul(q->y, c), dmul(q->x, s));
        q->x = x;
        q->y = y;
    }
    for (int k = 0; k < 2; k++) SIZED(m, g.lay[k], at.n);
    SIZED(m, g.next, at.n);
    share(at.n, 4096, threads, lies_on, &g);
    // The few's flat triangles made round over those of the cloth, as it was and as it is alike: so what has not moved comes out as it went in.
    const SideList s = cloth_sides_of(m, tris);
    ZEROED(m, g.first, at.n + 1);
    for (size_t e = 0; e < s.ends.n; e++) for (int k = 0; k < 2; k++) AT(g.first, AT(s.ends, e).v[k] + 1)++;
    for (size_t i = 0; i < at.n; i++) AT(g.first, i + 1) += AT(g.first, i);
    Ids put = COPY_OF(m, g.first);
    SIZED(m, g.beside, s.ends.n * 2);
    for (size_t e = 0; e < s.ends.n; e++) for (int k = 0; k < 2; k++) AT(g.beside, AT(put, AT(s.ends, e).v[k])++) = AT(s.ends, e).v[1 - k];
    const double each = (double)at.n / (double)(n ? n : 1);
    const int times = (int)within(ceil(each * 0.6), 1., 40.);
    for (int k = 0; k < 2; k++) {
        Goes one = g;
        one.lay[0] = g.lay[k];
        for (int turn = 0; turn < times; turn++) { share(at.n, 4096, threads, evened, &one); const D3s x = one.lay[0]; one.lay[0] = one.next; one.next = x; }
        g.lay[k] = one.lay[0];
        g.next = one.next;
    }
    SIZED(mem, g.to, at.n);
    share(at.n, 4096, threads, goes_along, &g);
    mem_close(&own);
    return g.to;
}
