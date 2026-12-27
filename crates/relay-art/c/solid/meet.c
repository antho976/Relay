// Two closed bodies joined, cut or kept in one another: boolean3.rs with its kernels, boolean_result.rs with what puts the result
// together, and boolean_flat_components.rs of manifold-rust. Every question of nearer or farther is settled one way for a tie, by which
// way the surface faces, so no point ever lies on both sides.
#include <stdlib.h>
#include "solid/cut.h"

typedef struct { Pairs pq; Ints x; D3s at; } Meets;         // an edge of one and a face of the other: [P's, Q's], which way, and where
typedef struct { double x, y, z, w; } D4;
static const D2 NONE2 = {{NAN, NAN}};
static double signed_(bool plus, double x) { return plus ? x : -x; }
static bool before(double p, double q, double way) { return p == q ? way < 0. : p < q; }
/// Keeps the two that differ of what is met one after the other: the place of this one among them, or -1.
static int kept(int *had, bool side) {
    if (*had == 0) { *had = side ? 2 : 1; return 0; }
    if (*had == 3 || *had == (side ? 2 : 1)) return -1;
    *had = 3;
    return 1;
}
static D2 on_edge(D3 l, D3 r, double x) {
    double dl = x - l.c[0], dr = x - r.c[0];
    bool left = fabs(dl) < fabs(dr);
    D3 d = dsub(r, l);
    double t = (left ? dl : dr) / d.c[0];
    if (!isfinite(t) || !isfinite(d.c[1]) || !isfinite(d.c[2])) return (D2){{l.c[1], l.c[2]}};
    return (D2){{t * d.c[1] + (left ? l.c[1] : r.c[1]), t * d.c[2] + (left ? l.c[2] : r.c[2])}};
}
static D4 crossing(D3 al, D3 ar, D3 bl, D3 br) {
    double dl = bl.c[1] - al.c[1], dr = br.c[1] - ar.c[1];
    bool left = fabs(dl) < fabs(dr);
    double t = (left ? dl : dr) / (dl - dr);
    if (!isfinite(t)) t = 0.;
    double ady = ar.c[1] - al.c[1], bdy = br.c[1] - bl.c[1];
    bool a = fabs(ady) < fabs(bdy);
    return (D4){t * (ar.c[0] - al.c[0]) + (left ? al.c[0] : ar.c[0]), t * (a ? ady : bdy) + (left ? (a ? al.c[1] : bl.c[1]) : a ? ar.c[1] : br.c[1]),
        t * (ar.c[2] - al.c[2]) + (left ? al.c[2] : ar.c[2]), t * (br.c[2] - bl.c[2]) + (left ? bl.c[2] : br.c[2])};
}
typedef struct { Cut *w; const Solid3 *p, *q; bool grow; } Two;     // `grow`: what touches is one
/// A point of `a` over an edge of `b`: whether its shadow falls on it, and where.
static int point_edge(const Two *t, size_t v, size_t e, const Solid3 *a, const Solid3 *b, bool forward, D2 *at) {
    Cut *w = t->w;
    Half h = G(b->half, e);
    D3 p = G(a->at, v), s = G(b->at, h.from), f = G(b->at, h.to);
    double pn = G(a->normal, v).c[0], sn = G(b->normal, h.from).c[0], fn = G(b->normal, h.to).c[0];
    int s01 = forward ? before(p.c[0], f.c[0], signed_(t->grow, pn) - fn) - before(p.c[0], s.c[0], signed_(t->grow, pn) - sn)
        : before(s.c[0], p.c[0], signed_(t->grow, sn) - pn) - before(f.c[0], p.c[0], signed_(t->grow, fn) - pn);
    *at = NONE2;
    if (!s01) return 0;
    *at = on_edge(s, f, p.c[0]);
    double way = G(b->flat, e / 3).c[1] + G(b->flat, (size_t)h.pair / 3).c[1];
    return (forward ? before(p.c[1], at->c[0], -way) : before(at->c[0], p.c[1], signed_(t->grow, way))) ? s01 : 0;
}
static int edge_edge(const Two *t, size_t p1, size_t q1, D4 *at) {
    Cut *w = t->w;
    Half hp = G(t->p->half, p1), hq = G(t->q->half, q1);
    int s = 0, had = 0;
    D3 p[2] = {{{0., 0., 0.}}, {{0., 0., 0.}}}, q[2] = {{{0., 0., 0.}}, {{0., 0., 0.}}};
    D2 yz;
    *at = (D4){NAN, NAN, NAN, NAN};
    for (int i = 0; i < 2; i++) {
        size_t v = (size_t)(i ? hp.to : hp.from);
        int x = point_edge(t, v, q1, t->p, t->q, true, &yz);
        if (!isfinite(yz.c[0])) continue;
        s += i ? x : -x;
        int k = kept(&had, x != 0);
        if (k >= 0) { p[k] = t->p->at.p[v]; q[k] = d3(p[k].c[0], yz.c[0], yz.c[1]); }
    }
    for (int i = 0; i < 2; i++) {
        size_t v = (size_t)(i ? hq.to : hq.from);
        int x = point_edge(t, v, p1, t->q, t->p, false, &yz);
        if (!isfinite(yz.c[0])) continue;
        s += i ? x : -x;
        int k = kept(&had, x != 0);
        if (k >= 0) { q[k] = t->q->at.p[v]; p[k] = d3(q[k].c[0], yz.c[0], yz.c[1]); }
    }
    if (!s || had != 3) return 0;
    *at = crossing(p[0], p[1], q[0], q[1]);
    double wp = G(t->p->flat, p1 / 3).c[2] + G(t->p->flat, (size_t)hp.pair / 3).c[2], wq = G(t->q->flat, q1 / 3).c[2] + G(t->q->flat, (size_t)hq.pair / 3).c[2];
    return before(at->z, at->w, signed_(t->grow, wp) - wq) ? s : 0;
}
static int point_face(const Two *t, size_t v, size_t f, const Solid3 *a, const Solid3 *b, bool forward, double *z) {
    Cut *w = t->w;
    int s = 0, had = 0;
    D3 at[2] = {{{0., 0., 0.}}, {{0., 0., 0.}}};
    for (size_t i = 0; i < 3; i++) {
        Half h = G(b->half, f * 3 + i);
        D2 yz;
        int x = point_edge(t, v, ahead(h) ? f * 3 + i : (size_t)h.pair, a, b, forward, &yz);
        if (!isfinite(yz.c[0])) continue;
        s += forward == ahead(h) ? -x : x;
        int k = kept(&had, x != 0);
        if (k >= 0) at[k] = d3(yz.c[0], yz.c[1], yz.c[1]);
    }
    *z = NAN;
    if (!s || had != 3) return 0;
    D3 p = G(a->at, v);
    *z = on_edge(at[0], at[1], p.c[1]).c[1];
    double way = G(b->flat, f).c[2];
    return (forward ? before(p.c[2], *z, -way) : before(*z, p.c[2], signed_(t->grow, way))) ? s : 0;
}
static int edge_face(const Two *t, size_t e, size_t f, const Solid3 *a, const Solid3 *b, bool forward, D3 *at) {
    Cut *w = t->w;
    Half h = G(a->half, e);
    int s = 0, had = 0;
    D3 l[2] = {{{0., 0., 0.}}, {{0., 0., 0.}}}, r[2] = {{{0., 0., 0.}}, {{0., 0., 0.}}};       // each x z y
    *at = d3(NAN, NAN, NAN);
    for (int i = 0; i < 2; i++) {
        size_t v = (size_t)(i ? h.to : h.from);
        double z;
        int x = point_face(t, v, f, a, b, forward, &z);
        if (!isfinite(z)) continue;
        s += (v == (size_t)h.from) == forward ? x : -x;
        int k = kept(&had, x != 0);
        if (k < 0) continue;
        D3 p = a->at.p[v];
        l[k] = d3(p.c[0], p.c[2], p.c[1]);
        r[k] = d3(p.c[0], z, p.c[1]);
    }
    for (size_t i = 0; i < 3; i++) {
        Half g = G(b->half, f * 3 + i);
        size_t b1 = ahead(g) ? f * 3 + i : (size_t)g.pair;
        D4 x4;
        int x = forward ? edge_edge(t, e, b1, &x4) : edge_edge(t, b1, e, &x4);
        if (!isfinite(x4.x)) continue;
        s -= ahead(g) ? x : -x;
        int k = kept(&had, x != 0);
        if (k < 0) continue;
        l[k] = d3(x4.x, forward ? x4.z : x4.w, x4.y);
        r[k] = d3(x4.x, forward ? x4.w : x4.z, x4.y);
    }
    if (!s || had != 3) return 0;
    D4 x = crossing(l[0], l[1], r[0], r[1]);
    *at = d3(x.x, x.z, x.y);
    return s;
}

typedef struct { const Two *t; const Solid3 *a, *b; bool forward; size_t e; int sum; Meets *out; } Asking;
static void met_face(Cut *w, void *of, size_t f) {
    Asking *a = of;
    D3 at;
    int x = edge_face(a->t, a->e, f, a->a, a->b, a->forward, &at);
    if (!isfinite(at.c[0])) return;
    int32_t e = (int32_t)a->e, g = (int32_t)f;
    PUSH(w->mem, a->out->pq, a->forward ? (Pair){{e, g}} : (Pair){{g, e}});
    PUSH(w->mem, a->out->x, x);
    PUSH(w->mem, a->out->at, at);
}
/// Where the edges of one go through the faces of the other, by edge and then by face.
static Meets meets(const Two *t, bool forward) {
    Cut *w = t->w;
    Meets got = {0}, o = {0};
    Asking a = {.t = t, .a = forward ? t->p : t->q, .b = forward ? t->q : t->p, .forward = forward, .out = &got};
    for (a.e = 0; a.e < a.a->half.n; a.e++) {
        Half h = a.a->half.p[a.e];
        if (!ahead(h)) continue;
        Room r = room_two(G(a.a->at, h.from), G(a.a->at, h.to));
        cut_seek(w, &a.b->tree, &r, met_face, &a);
    }
    Keyeds e = {0}, spare = {0};
    size_t n = got.pq.n;
    if (n > INT32_MAX) cut_fell(w);
    SIZED(w->mem, e, n);
    for (size_t i = 0; i < n; i++) e.p[i] = (Keyed){two((uint32_t)got.pq.p[i].v[forward ? 0 : 1], (uint32_t)got.pq.p[i].v[forward ? 1 : 0]), (uint32_t)i};
    sort_keyed(w->mem, &e, &spare, 1);
    SIZED(w->mem, o.pq, n);
    SIZED(w->mem, o.x, n);
    SIZED(w->mem, o.at, n);
    for (size_t i = 0; i < n; i++) { o.pq.p[i] = got.pq.p[e.p[i].v]; o.x.p[i] = got.x.p[e.p[i].v]; o.at.p[i] = got.at.p[e.p[i].v]; }
    return o;
}
static void under_face(Cut *w, void *of, size_t f) {
    (void)w;
    Asking *a = of;
    double z;
    int x = point_face(a->t, a->e, f, a->a, a->b, a->forward, &z);
    if (isfinite(z)) a->sum += a->forward ? x : -x;
}
/// How often each point of one is inside the other: asked once for all that hang together by edges that meet nothing.
static Ints inside(const Two *t, const Meets *m, bool forward) {
    Cut *w = t->w;
    Asking a = {.t = t, .a = forward ? t->p : t->q, .b = forward ? t->q : t->p, .forward = forward};
    size_t n = a.a->at.n;
    Flags broken = {0};
    SIZED(w->mem, broken, a.a->half.n);
    memset(broken.p, 0, broken.n);
    for (size_t i = 0; i < m->pq.n; i++) G(broken, m->pq.p[i].v[forward ? 0 : 1]) = 1;
    Sets s = cut_sets(w->mem, n);
    for (size_t i = 0; i < a.a->half.n; i++) { Half h = a.a->half.p[i]; if (ahead(h) && !broken.p[i]) cut_unite(w, &s, (uint32_t)h.from, (uint32_t)h.to); }
    Ints o = {0};
    SIZED(w->mem, o, n);
    for (size_t v = 0; v < n; v++) {
        o.p[v] = 0;
        if (cut_root(w, &s, (uint32_t)v) != v) continue;
        D3 p = a.a->at.p[v];
        Room r = {{{p.c[0], p.c[1], -INFINITY}}, {{p.c[0], p.c[1], INFINITY}}};
        a.e = v;
        a.sum = 0;
        cut_seek(w, &a.b->tree, &r, under_face, &a);
        o.p[v] = a.sum;
    }
    for (size_t v = 0; v < n; v++) o.p[v] = o.p[cut_root(w, &s, (uint32_t)v)];
    return o;
}

// ---- the result put together
/// Of each count how often it is in the result, below 0 turned round, and where the first of them goes.
typedef struct { Ints n, at; } Laid;
static bool laid(Cut *w, const Ints *in, int32_t *end, bool one, bool plus, Laid *o) {
    SIZED(w->mem, o->n, in->n);
    SIZED(w->mem, o->at, in->n);
    for (size_t i = 0; i < in->n; i++) {
        int64_t k = (one ? 1 : 0) + (plus ? (int64_t)in->p[i] : -(int64_t)in->p[i]), next = *end + (k < 0 ? -k : k);
        if (next > INT32_MAX) return false;
        o->n.p[i] = (int32_t)k;
        o->at.p[i] = *end;
        *end = (int32_t)next;
    }
    return true;
}
typedef struct { double pos; int32_t v, hit; bool start; } Mark;        // a point along an edge, and whether what is kept begins there
typedef struct { uint64_t of; Mark mark; } Marked;
LIST(Mark, Marks);
LIST(Marked, Markeds);
static bool sooner(const Mark *a, const Mark *b) { return a->pos < b->pos || (!(a->pos > b->pos) && a->hit < b->hit); }
static void in_order(Mark *p, Mark *room, size_t n) {
    if (n <= 12) {
        for (size_t i = 1; i < n; i++) {
            Mark x = p[i];
            size_t j = i;
            for (; j && sooner(&x, &p[j - 1]); j--) p[j] = p[j - 1];
            p[j] = x;
        }
        return;
    }
    size_t m = n / 2, a = 0, b = m, o = 0;
    in_order(p, room, m);
    in_order(p + m, room, n - m);
    memcpy(room, p, m * sizeof *p);
    while (a < m && b < n) p[o++] = sooner(&p[b], &room[a]) ? p[b++] : room[a++];
    memcpy(p + o, room + a, (m - a) * sizeof *p);
}
typedef struct { Cut *w; Solid3 *out; Ints next; Whences whence; Marks run, room; } Making;      // `next`: where the next edge of each face goes
static void edge_in(Making *m, int32_t from, int32_t to, int32_t left, int32_t right, Whence l, Whence r) {
    Cut *w = m->w;
    int32_t a = G(m->next, left)++, b = G(m->next, right)++;
    G(m->out->half, a) = (Half){from, to, b};
    G(m->whence, a) = l;
    G(m->out->half, b) = (Half){to, from, a};
    G(m->whence, b) = r;
}
/// The points of `run` along an edge two by two: from one where it begins to one where it ends.
static void run_paired(Making *m, int32_t left, int32_t right, Whence l, Whence r) {
    Cut *w = m->w;
    size_t n = m->run.n, first = 0, last = n;
    if (n % 2) cut_fell(w);
    Mark *p = m->run.p;
    // Beginnings to the front by changing places from both ends, as C++'s partition does it: it says which of two alike is first.
    while (first != last) {
        while (first != last && p[first].start) first++;
        if (first == last) break;
        do last--; while (first != last && !p[last].start);
        if (first == last) break;
        Mark x = p[first]; p[first] = p[last]; p[last] = x;
        first++;
    }
    SIZED(w->mem, m->room, n);
    in_order(p, m->room.p, n / 2);
    in_order(p + n / 2, m->room.p, n - n / 2);
    for (size_t i = 0; i < n / 2; i++) edge_in(m, p[i].v, p[i + n / 2].v, left, right, l, r);
}
static void marks_in(Cut *w, const Meets *m, const Laid *x, const Solid3 *of, bool forward, size_t offset, Markeds *own, Markeds *new_) {
    for (size_t i = 0; i < m->pq.n; i++) {
        uint32_t e = (uint32_t)m->pq.p[i].v[forward ? 0 : 1], f = (uint32_t)m->pq.p[i].v[forward ? 1 : 0], right = (uint32_t)(G(of->half, e).pair / 3), left = e / 3;
        int32_t k = x->n.p[i], many = abs(k);
        bool way = k < 0;
        Mark mark = {.v = x->at.p[i], .hit = (int32_t)(i + offset)};
#define IN(list, key, begins) for (int32_t j = 0; j < many; j++) { Mark y = mark; y.v += j; y.start = begins; PUSH(w->mem, list, (Marked){key, y}); }
        IN(*own, e, way)
        IN(*new_, forward ? two(right, f) : two(f, right), way ^ !forward)
        IN(*new_, forward ? two(left, f) : two(f, left), way ^ forward)
#undef IN
    }
}
static void grouped(Cut *w, Markeds *l) {
    Keyeds e = {0}, spare = {0};
    Markeds o = {0};
    SIZED(w->mem, e, l->n);
    SIZED(w->mem, o, l->n);
    for (size_t i = 0; i < l->n; i++) e.p[i] = (Keyed){l->p[i].of, (uint32_t)i};
    sort_keyed(w->mem, &e, &spare, 1);
    for (size_t i = 0; i < l->n; i++) o.p[i] = l->p[e.p[i].v];
    *l = o;
}
/// The next run of marks with one key, from `at` on, in `run` by what they hit; false at the end.
static bool next_run(Making *m, const Markeds *l, size_t *at, uint64_t *key) {
    if (*at >= l->n) return false;
    *key = l->p[*at].of;
    m->run.n = 0;
    for (; *at < l->n && l->p[*at].of == *key; ++*at) PUSH(m->w->mem, m->run, l->p[*at].mark);
    SIZED(m->w->mem, m->room, m->run.n);
    in_order(m->run.p, m->room.p, m->run.n);
    return true;
}
static void parts_in(Making *m, const Markeds *l, const Solid3 *of, const Laid *point, const Ints *to_face, size_t offset, int32_t which, Flags *whole) {
    Cut *w = m->w;
    uint64_t e;
    for (size_t at = 0; next_run(m, l, &at, &e);) {
        Half h = G(of->half, e);
        G(*whole, e) = 0;
        G(*whole, h.pair) = 0;
        D3 way = dsub(G(of->at, h.to), G(of->at, h.from));
        for (size_t i = 0; i < m->run.n; i++) m->run.p[i].pos = ddot(G(m->out->at, m->run.p[i].v), way);
        for (int end = 0; end < 2; end++) {
            int32_t v = end ? h.to : h.from, k = G(point->n, v), first = point->at.p[v];
            if (!k) continue;
            double pos = ddot(G(m->out->at, first), way);
            for (int32_t j = 0; j < abs(k); j++) PUSH(w->mem, m->run, (Mark){pos, first + j, INT32_MAX, end ? k < 0 : k > 0});
        }
        int32_t left = (int32_t)(e / 3), right = h.pair / 3;
        run_paired(m, G(*to_face, offset + (size_t)left), G(*to_face, offset + (size_t)right), (Whence){which, -1, left, -1}, (Whence){which, -1, right, -1});
    }
}
static void new_in(Making *m, const Markeds *l, const Ints *to_face, size_t of_p) {
    Cut *w = m->w;
    uint64_t key;
    for (size_t at = 0; next_run(m, l, &at, &key);) {
        Room r = NO_ROOM;
        for (size_t i = 0; i < m->run.n; i++) room_add(&r, G(m->out->at, m->run.p[i].v));
        D3 d = dsub(r.hi, r.lo);
        int k = d.c[0] > d.c[1] && d.c[0] > d.c[2] ? 0 : d.c[1] > d.c[2] ? 1 : 2;
        for (size_t i = 0; i < m->run.n; i++) m->run.p[i].pos = m->out->at.p[m->run.p[i].v].c[k];
        int32_t p = (int32_t)(key >> 32), q = (int32_t)(uint32_t)key;
        run_paired(m, G(*to_face, p), G(*to_face, of_p + (size_t)q), (Whence){0, -1, p, -1}, (Whence){1, -1, q, -1});
    }
}
static void whole_in(Making *m, const Solid3 *of, const Laid *point, const Ints *to_face, size_t offset, int32_t which, const Flags *whole) {
    Cut *w = m->w;
    for (size_t e = 0; e < of->half.n; e++) {
        Half h = of->half.p[e];
        if (!whole->p[e] || !ahead(h)) continue;
        int32_t k = G(point->n, h.from), left = (int32_t)(e / 3), right = h.pair / 3;
        if (!k) continue;
        int32_t a = G(point->at, k < 0 ? h.to : h.from), b = G(point->at, k < 0 ? h.from : h.to);
        for (int32_t i = 0; i < abs(k); i++) edge_in(m, a + i, b + i, G(*to_face, offset + (size_t)left), G(*to_face, offset + (size_t)right), (Whence){which, -1, left, -1}, (Whence){which, -1, right, -1});
    }
}

// ---- pieces with no thickness are taken away
static double farthest(D3 v) { return isnan(v.c[0]) || isnan(v.c[1]) || isnan(v.c[2]) ? NAN : most(most(fabs(v.c[0]), fabs(v.c[1])), fabs(v.c[2])); }
static bool scaled(D3 *v, double *m) {
    *m = farthest(*v);
    if (!(*m > 0.) || !isfinite(*m)) return false;
    *v = dper(*v, *m);
    return true;
}
static D3 corner3(Cut *w, const Solid3 *s, size_t f, size_t i) { return G(s->at, G(s->half, f * 3 + i).from); }
static bool edges_scaled(Cut *w, const Solid3 *s, size_t f, D3 e[2], double m[2]) {
    D3 v = corner3(w, s, f, 0);
    e[0] = dsub(corner3(w, s, f, 1), v);
    e[1] = dsub(corner3(w, s, f, 2), v);
    return scaled(&e[0], &m[0]) && scaled(&e[1], &m[1]);
}
static void flat_gone(Cut *w, Solid3 *s, int32_t first_new) {
    size_t n = tris_of(s), many = 0;
    Mem *mem = w->mem;
    Ids of = {0};
    Sizes next = {0};
    SIZED(mem, of, n);
    FILL(of, UINT32_MAX);
    for (size_t seed = 0; seed < n; seed++) {
        if (of.p[seed] != UINT32_MAX || s->half.p[seed * 3].pair < 0) continue;
        of.p[seed] = (uint32_t)many;
        PUSH(mem, next, seed);
        while (next.n) {
            size_t f = next.p[--next.n];
            for (size_t i = 0; i < 3; i++) {
                int32_t pair = s->half.p[f * 3 + i].pair;
                if (pair < 0 || G(of, pair / 3) != UINT32_MAX) continue;
                of.p[pair / 3] = (uint32_t)many;
                PUSH(mem, next, (size_t)pair / 3);
            }
        }
        many++;
    }
    if (!many) return;
    Reals large = {0};
    Ids best = {0};
    SIZED(mem, large, many);
    SIZED(mem, best, many);
    FILL(large, -1.);
    FILL(best, UINT32_MAX);
    for (size_t f = 0; f < n; f++) {
        if (of.p[f] == UINT32_MAX) continue;
        D3 e[2];
        double m[2], l;
        if (edges_scaled(w, s, f, e, m)) l = dlen(dcross(e[0], e[1])) * m[0] * m[1];
        else l = isfinite(farthest(dsub(corner3(w, s, f, 1), corner3(w, s, f, 0)))) && isfinite(farthest(dsub(corner3(w, s, f, 2), corner3(w, s, f, 0)))) ? 0. : NAN;
        if (l > large.p[of.p[f]]) { large.p[of.p[f]] = l; best.p[of.p[f]] = (uint32_t)f; }
    }
    Flags flat = {0}, plane = {0};
    D3s from = {0}, up = {0};
    SIZED(mem, flat, many);
    SIZED(mem, plane, many);
    SIZED(mem, from, many);
    SIZED(mem, up, many);
    for (size_t c = 0; c < many; c++) {
        flat.p[c] = best.p[c] != UINT32_MAX;
        plane.p[c] = 0;
        if (!flat.p[c]) continue;
        D3 e[2];
        double m[2];
        from.p[c] = corner3(w, s, best.p[c], 0);
        if (!edges_scaled(w, s, best.p[c], e, m)) continue;
        D3 u = dcross(e[0], e[1]);
        if (!scaled(&u, &m[0])) continue;
        up.p[c] = dper(u, dlen(u));
        plane.p[c] = 1;
    }
    for (size_t f = 0; f < n; f++) {
        uint32_t c = of.p[f];
        if (c == UINT32_MAX) continue;
        for (size_t i = 0; i < 3 && flat.p[c]; i++) {
            int32_t v = s->half.p[f * 3 + i].from;
            D3 d = dsub(G(s->at, v), from.p[c]);
            double m, far;
            if (plane.p[c]) far = fabs(ddot(d, up.p[c]));
            else if (scaled(&d, &m)) far = m * dlen(d);
            else far = m == 0. ? 0. : NAN;
            if (isnan(far) || far > (first_new == 0 || v < first_new ? s->eps : s->tol)) flat.p[c] = 0;
        }
    }
    for (size_t f = 0; f < n; f++) if (of.p[f] != UINT32_MAX && flat.p[of.p[f]]) for (size_t i = 0; i < 3; i++) s->half.p[f * 3 + i] = (Half){-1, -1, -1};
}

static Solid3 worked(Cut *w, const Solid3 *p, const Solid3 *q, BodyOp op) {
    Mem *mem = w->mem;
    Two t = {w, p, q, op == BODY_JOIN};
    size_t np = tris_of(p), nq = tris_of(q);
    Meets pq = {0}, qp = {0};
    Ints in_q = {0}, in_p = {0};
    if (room_meets(&p->box, &q->box)) {
        pq = meets(&t, true);
        qp = meets(&t, false);
        in_q = inside(&t, &pq, true);
        in_p = inside(&t, &qp, false);
    } else {
        SIZED(mem, in_q, p->at.n);
        FILL(in_q, 0);
        SIZED(mem, in_p, q->at.n);
        FILL(in_p, 0);
    }
    bool keep = op == BODY_KEEP, turn_q = op == BODY_CUT;
    int32_t end = 0, old = 0;
    Laid lp = {0}, lq = {0}, lpq = {0}, lqp = {0};
    if (!laid(w, &in_q, &end, !keep, keep, &lp) || !laid(w, &in_p, &end, op == BODY_JOIN, keep, &lq)) return cut_none(CUT_TOO_LARGE);
    old = end;
    if (!laid(w, &pq.x, &end, false, keep, &lpq) || !laid(w, &qp.x, &end, false, keep, &lqp)) return cut_none(CUT_TOO_LARGE);
    Solid3 o = cut_none(CUT_FINE);
    if (!end) return o;
    o.eps = most(p->eps, q->eps);
    o.tol = most(p->tol, q->tol);
    SIZED(mem, o.at, (size_t)end);
    const Laid *l[4] = {&lp, &lq, &lpq, &lqp};
    const D3s *at[4] = {&p->at, &q->at, &pq.at, &qp.at};
    for (int k = 0; k < 4; k++) for (size_t v = 0; v < l[k]->n.n; v++) for (int32_t i = 0; i < abs(l[k]->n.p[v]); i++) G(o.at, l[k]->at.p[v] + i) = G(*at[k], v);

    Markeds own_p = {0}, own_q = {0}, both = {0};
    marks_in(w, &pq, &lpq, p, true, 0, &own_p, &both);
    marks_in(w, &qp, &lqp, q, false, pq.pq.n, &own_q, &both);
    grouped(w, &own_p);
    grouped(w, &own_q);
    grouped(w, &both);

    // How many sides each face has now; one with none is gone.
    Ints sides = {0}, to_face = {0}, ends = {0};
    SIZED(mem, sides, np + nq);
    FILL(sides, 0);
    for (size_t e = 0; e < p->half.n; e++) sides.p[e / 3] += abs(G(lp.n, p->half.p[e].from));
    for (size_t e = 0; e < q->half.n; e++) sides.p[np + e / 3] += abs(G(lq.n, q->half.p[e].from));
    for (size_t i = 0; i < pq.pq.n; i++) {
        size_t e = (size_t)pq.pq.p[i].v[0];
        int32_t k = abs(lpq.n.p[i]);
        G(sides, np + (size_t)pq.pq.p[i].v[1]) += k;
        G(sides, e / 3) += k;
        G(sides, p->half.p[e].pair / 3) += k;
    }
    for (size_t i = 0; i < qp.pq.n; i++) {
        size_t e = (size_t)qp.pq.p[i].v[1];
        int32_t k = abs(lqp.n.p[i]);
        G(sides, qp.pq.p[i].v[0]) += k;
        G(sides, np + e / 3) += k;
        G(sides, np + (size_t)q->half.p[e].pair / 3) += k;
    }
    SIZED(mem, to_face, np + nq);
    PUSH(mem, ends, 0);
    int64_t all = 0;
    for (size_t f = 0; f < np + nq; f++) {
        to_face.p[f] = (int32_t)ends.n - 1;
        if (sides.p[f] <= 0) continue;
        all += sides.p[f];
        if (all > INT32_MAX) cut_fell(w);
        PUSH(mem, ends, (int32_t)all);
        PUSH(mem, o.flat, f < np ? G(p->flat, f) : turn_q ? dneg(G(q->flat, f - np)) : G(q->flat, f - np));
    }
    SIZED(mem, o.half, (size_t)all);
    FILL(o.half, ((Half){-1, -1, -1}));

    Making m = {.w = w, .out = &o};
    SIZED(mem, m.next, ends.n);
    copy(m.next.p, ends.p, ends.n * sizeof *ends.p);
    SIZED(mem, m.whence, (size_t)all / 2 * 2);
    FILL(m.whence, ((Whence){0, -1, -1, -1}));
    Flags whole_p = {0}, whole_q = {0};
    SIZED(mem, whole_p, p->half.n);
    FILL(whole_p, 1);
    SIZED(mem, whole_q, q->half.n);
    FILL(whole_q, 1);
    parts_in(&m, &own_p, p, &lp, &to_face, 0, 0, &whole_p);
    parts_in(&m, &own_q, q, &lq, &to_face, np, 1, &whole_q);
    new_in(&m, &both, &to_face, np);
    whole_in(&m, p, &lp, &to_face, 0, 0, &whole_p);
    whole_in(&m, q, &lq, &to_face, np, 1, &whole_q);
    cut_faces(w, &o, &ends, &m.whence);

    int32_t shift = cut_ids(w, (uint32_t)q->origins.n);
    for (size_t f = 0; f < o.whence.n; f++) {
        Whence *x = &o.whence.p[f];
        bool of_q = x->mesh != 0;
        const Whences *from = of_q ? &q->whence : &p->whence;
        if (x->face < 0 || (size_t)x->face >= from->n) continue;
        *x = from->p[x->face];
        if (of_q) x->mesh += shift;
    }
    for (size_t i = 0; i < p->origins.n; i++) PUSH(mem, o.origins, p->origins.p[i]);
    for (size_t i = 0; i < q->origins.n; i++) PUSH(mem, o.origins, (Origin){q->origins.p[i].mesh + shift, q->origins.p[i].first});
    cut_tidy(w, &o, old);
    flat_gone(w, &o, old);
    cut_unused(w, &o);
    cut_box(&o);
    cut_sort(w, &o);
    cut_renamed(w, &o);
    if (!cut_strict(w, &o)) cut_emptied(&o, CUT_NOT_MANIFOLD);
    return o;
}
/// Two that do not touch, as one body.
static Solid3 beside(Cut *w, const Solid3 *a, const Solid3 *b) {
    Mem *mem = w->mem;
    const Solid3 *of[2] = {a, b};
    Solid3 o = cut_none(CUT_FINE);
    Tris tri = {0};
    int32_t id = 1;
    for (int k = 0; k < 2; k++) {
        const Solid3 *s = of[k];
        int32_t points = (int32_t)o.at.n, faces = (int32_t)tri.n;
        size_t n = tris_of(s);
        for (size_t i = 0; i < s->at.n; i++) PUSH(mem, o.at, s->at.p[i]);
        for (size_t f = 0; f < n; f++) {
            Tri t;
            for (size_t i = 0; i < 3; i++) t.v[i] = (uint32_t)(s->half.p[f * 3 + i].from + points);
            PUSH(mem, tri, t);
            D3 up = d3(0., 0., 1.);
            if (s->flat.n == n) up = s->flat.p[f];
            else if (s->half.p[f * 3].from >= 0) {
                D3 p = corner3(w, s, f, 0), u = dunit(dcross(dsub(corner3(w, s, f, 1), p), dsub(corner3(w, s, f, 2), p)));
                if (!isnan(u.c[0])) up = u;
            }
            PUSH(mem, o.flat, up);
        }
        for (size_t f = 0; f < s->whence.n; f++) {
            Whence x = s->whence.p[f];
            for (size_t i = 0; i < s->origins.n; i++) if (s->origins.p[i].mesh == x.mesh) { x.mesh = id + (int32_t)i; break; }
            x.flat += faces;
            PUSH(mem, o.whence, x);
        }
        for (size_t i = 0; i < s->origins.n; i++) PUSH(mem, o.origins, (Origin){id++, s->origins.p[i].first});
    }
    cut_edges(w, &o, tri.p, tri.n);
    cut_box(&o);
    cut_eps(&o, -1.);
    cut_split(w, &o);
    cut_short(w, &o, 0);
    cut_normals(w, &o);
    cut_sort(w, &o);
    cut_renamed(w, &o);
    cut_flat(w, &o);
    o.eps = most(most(o.eps, a->eps), b->eps);
    o.tol = most(most(o.tol, a->tol), b->tol);
    return o;
}
Solid3 cut_two(Cut *w, const Solid3 *a, const Solid3 *b, BodyOp op) {
    if (a->soup || b->soup) return cut_none(CUT_NOT_MANIFOLD);
    if (!a->half.n) return op == BODY_JOIN ? cut_copy(w->mem, b) : cut_none(CUT_FINE);
    if (!b->half.n) return op == BODY_KEEP ? cut_none(CUT_FINE) : cut_copy(w->mem, a);
    if (!room_meets(&a->box, &b->box)) {
        if (op == BODY_JOIN) return beside(w, a, b);
        if (op == BODY_KEEP) return cut_none(CUT_FINE);
    }
    return worked(w, a, b, op);
}
