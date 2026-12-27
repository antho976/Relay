// The hull about points, quickhull.rs and quickhull_algo.rs of manifold-rust, and signs that are exact: whether four points lie in one
// plane is a question with one answer, however it is worked out.
#include "solid/cut.h"

// ---- exact sums: a number as doubles that do not overlap, the smallest first (Shewchuk)
typedef struct { double p[256]; int n; } Exact;
static void more(Exact *e, double b) {
    double q = b;
    int o = 0;
    for (int i = 0; i < e->n; i++) {
        double x = e->p[i], s = q + x, v = s - q, low = (q - (s - v)) + (x - v);
        q = s;
        if (low != 0.) SPOT(e->p, o++) = low;
    }
    if (q != 0.) SPOT(e->p, o++) = q;
    e->n = o;
}
static int sign_of(const Exact *e) { return e->n ? (e->p[e->n - 1] > 0. ? 1 : -1) : 0; }
/// a less b in two doubles, the first what is left out of the second.
static void less_(double a, double b, double o[2]) { double s = a - b, v = s - a; o[1] = s; o[0] = (a - (s - v)) - (b + v); }
static void product3(Exact *e, const double a[2], const double b[2], const double c[2], double sign) {
    for (int k = 0; k < 8; k++) {
        double x = a[k & 1] * sign, y = b[k >> 1 & 1], z = c[k >> 2], p = x * y, r = fma(x, y, -p), u = p * z, v = r * z;
        if (u != 0.) { more(e, fma(p, z, -u)); more(e, u); }
        if (v != 0.) { more(e, fma(r, z, -v)); more(e, v); }
    }
}
/// How far to scale so that the largest is about one, and no product is too small to be told.
static double to_one(const D3 *p, int n) {
    double m = 0.;
    for (int i = 0; i < n; i++) for (int k = 0; k < 3; k++) m = most(m, fabs(p[i].c[k]));
    int e = 0;
    if (!(m > 0.) || !isfinite(m)) return 1.;
    frexp(m, &e);
    return ldexp(1., e < -1000 ? 1000 : -e);
}
int cut_side(D3 a, D3 b, D3 c, D3 d) {
    D3 u = dsub(b, a), v = dsub(c, a), w = dsub(d, a), x = dcross(v, w);
    double det = ddot(u, x), all = 0.;
    for (int k = 0; k < 3; k++) { int i = (k + 1) % 3, j = (k + 2) % 3; all += (fabs(v.c[i] * w.c[j]) + fabs(v.c[j] * w.c[i])) * fabs(u.c[k]); }
    if (all > 1e-250 && all < 1e250 && fabs(det) > 1e-15 * all) return det > 0. ? 1 : -1;
    D3 p[4] = {a, b, c, d};
    double by = to_one(p, 4), e[3][3][2];
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) less_(p[i + 1].c[k] * by, a.c[k] * by, e[i][k]);
    Exact s = {.n = 0};
    for (int k = 0; k < 3; k++) {
        int i = (k + 1) % 3, j = (k + 2) % 3;
        product3(&s, e[0][k], e[1][i], e[2][j], 1.);
        product3(&s, e[0][k], e[1][j], e[2][i], -1.);
    }
    return sign_of(&s);
}
bool cut_on_line(D3 a, D3 b, D3 c) {
    static const double ONE[2] = {0., 1.};
    D3 p[3] = {a, b, c};
    double by = to_one(p, 3), e[2][3][2];
    for (int i = 0; i < 2; i++) for (int k = 0; k < 3; k++) less_(p[i + 1].c[k] * by, a.c[k] * by, e[i][k]);
    for (int k = 0; k < 3; k++) {
        int i = (k + 1) % 3, j = (k + 2) % 3;
        Exact s = {.n = 0};
        product3(&s, e[0][i], e[1][j], ONE, 1.);
        product3(&s, e[0][j], e[1][i], ONE, -1.);
        if (s.n) return false;
    }
    return true;
}

// ---- the hull
typedef struct { D3 n; double d, size2; } Plane3;
typedef struct { int32_t edge; Plane3 plane; double far; size_t farthest, asked; bool seen, waits; uint8_t rim; Sizes over; } Side3;     // `over`: the points outside of it
typedef struct { int32_t to, pair, face, next; } Way;
typedef struct { size_t face; int32_t by; } Look;
LIST(Side3, Side3s);
LIST(Way, Ways);
LIST(Look, Looks);
LIST(Sizes, Sizeses);
typedef struct {
    Cut *w;
    double eps, eps2;
    bool flat;
    D3s at;
    size_t own;
    Side3s f;
    Ways h;
    Sizes free_f, free_h, new_f, new_h, seen, rim, line;      // `line`: faces to look from, from `head` on
    size_t head;
    Looks look;
    Sizeses lists, spare;
} Growing;
static Plane3 plane3(D3 n, D3 p) { return (Plane3){n, ddot(dneg(n), p), ddot(n, n)}; }
static D3 normal3(D3 a, D3 b, D3 c) { return dunit(dcross(dsub(a, c), dsub(b, c))); }
static void corners3(Growing *q, size_t f, int32_t v[3]) { Cut *w = q->w; int32_t h = G(q->f, f).edge; for (int i = 0; i < 3; i++) { v[i] = G(q->h, h).to; h = G(q->h, h).next; } }
static void edges3(Growing *q, size_t f, int32_t e[3]) { Cut *w = q->w; e[0] = G(q->f, f).edge; e[1] = G(q->h, e[0]).next; e[2] = G(q->h, e[1]).next; }
static bool over(Growing *q, size_t f, D3 p) {
    Cut *w = q->w;
    int32_t v[3];
    corners3(q, f, v);
    return cut_side(G(q->at, v[0]), G(q->at, v[1]), G(q->at, v[2]), p) > 0;
}
static bool point_over(Growing *q, size_t f, size_t i) {
    Cut *w = q->w;
    Side3 *s = &G(q->f, f);
    D3 p = G(q->at, i);
    double d = ddot(s->plane.n, p) + s->plane.d;
    if (!(d > 0.) || !(d * d > q->eps2 * s->plane.size2) || !over(q, f, p)) return false;
    if (!s->over.p && q->spare.n) { s->over = q->spare.p[--q->spare.n]; s->over.n = 0; }
    PUSH(w->mem, s->over, i);
    if (d > s->far) { s->far = d; s->farthest = i; }
    return true;
}
static void tetra(Growing *q, size_t a, size_t b, size_t c, size_t d) {
    Cut *w = q->w;
    const int32_t v[4] = {(int32_t)a, (int32_t)b, (int32_t)c, (int32_t)d};
    static const int8_t E[12][4] = {{1, 6, 0, 1}, {2, 9, 0, 2}, {0, 3, 0, 0}, {2, 2, 1, 4}, {3, 11, 1, 5}, {0, 7, 1, 3}, {0, 0, 2, 7}, {3, 5, 2, 8}, {1, 10, 2, 6}, {1, 1, 3, 10}, {3, 8, 3, 11}, {2, 4, 3, 9}};
    for (int i = 0; i < 12; i++) PUSH(w->mem, q->h, (Way){v[E[i][0]], E[i][1], E[i][2], E[i][3]});
    for (int i = 0; i < 4; i++) PUSH(w->mem, q->f, (Side3){.edge = i * 3});
}
static void first_four(Growing *q, const size_t ends[6]) {
    Cut *w = q->w;
    size_t n = q->at.n;
    if (n <= 4) {
        while (q->at.n < 4) { D3 p = q->at.p[q->at.n - 1]; PUSH(w->mem, q->at, p); }
        const D3 *p = q->at.p;
        Plane3 t = plane3(normal3(p[0], p[1], p[2]), p[0]);
        bool turn = ddot(t.n, p[3]) + t.d >= 0.;
        tetra(q, turn, !turn, 2, 3);
        return;
    }
    double far = q->eps2;
    size_t a = 0, b = 0, c = SIZE_MAX, d = 0;
    for (int i = 0; i < 6; i++) for (int j = i + 1; j < 6; j++) {
        D3 e = dsub(q->at.p[ends[i]], q->at.p[ends[j]]);
        double x = ddot(e, e);
        if (x > far) { far = x; a = ends[i]; b = ends[j]; }
    }
    if (far == q->eps2) { tetra(q, 0, 1, 2, 3); return; }
    D3 s = q->at.p[a], way = dsub(q->at.p[b], s);
    double k = 1. / ddot(way, way);
    far = q->eps2;
    for (size_t i = 0; i < n; i++) {
        D3 e = dsub(q->at.p[i], s);
        double t = ddot(e, way), x = ddot(e, e) - t * t * k;
        if (x > far) { far = x; c = i; }
    }
    if (far == q->eps2) {
        for (c = 0; c == a || c == b;) c++;
        for (d = c + 1; d == a || d == b;) d++;
        tetra(q, a, b, c, d);
        return;
    }
    D3 p[3] = {q->at.p[a], q->at.p[b], G(q->at, c)}, up = normal3(p[0], p[1], p[2]);
    Plane3 t = plane3(up, p[0]);
    far = q->eps;
    for (size_t i = 0; i < n; i++) {
        double x = fabs(ddot(t.n, q->at.p[i]) + t.d);
        if (x > far) { far = x; d = i; }
    }
    if (far == q->eps) {
        // All in one plane: a point beside it, taken back at the end.
        q->flat = true;
        D3 more_ = dadd(normal3(p[1], p[2], p[0]), q->at.p[0]);
        PUSH(w->mem, q->at, more_);
        d = q->at.n - 1;
    }
    bool turn = ddot(t.n, q->at.p[d]) + t.d >= 0.;
    tetra(q, turn ? b : a, turn ? a : b, c, d);
    for (size_t f = 0; f < 4; f++) {
        int32_t v[3];
        corners3(q, f, v);
        q->f.p[f].plane = plane3(normal3(G(q->at, v[0]), G(q->at, v[1]), G(q->at, v[2])), q->at.p[v[0]]);
    }
    for (size_t i = 0; i < q->own; i++) for (size_t f = 0; f < 4; f++) if (point_over(q, f, i)) break;
}
/// The rim of what a point sees, put in the order it goes round.
static bool rim_round(Growing *q) {
    Cut *w = q->w;
    size_t n = q->rim.n;
    for (size_t i = 0; i + 1 < n; i++) {
        int32_t end = G(q->h, q->rim.p[i]).to;
        size_t j = i + 1;
        while (j < n && G(q->h, G(q->h, q->rim.p[j]).pair).to != end) j++;
        if (j == n) return false;
        size_t x = q->rim.p[i + 1]; q->rim.p[i + 1] = q->rim.p[j]; q->rim.p[j] = x;
    }
    return true;
}
static void grown_to(Growing *q, size_t top, size_t round) {
    Cut *w = q->w;
    Mem *mem = w->mem;
    size_t point = G(q->f, top).farthest;
    D3 p = G(q->at, point);
    q->rim.n = q->seen.n = q->look.n = 0;
    PUSH(mem, q->look, (Look){top, -1});
    while (q->look.n) {
        Look l = q->look.p[--q->look.n];
        Side3 *s = &G(q->f, l.face);
        if (s->asked == round) {
            if (s->seen) continue;
        } else {
            s->asked = round;
            if (over(q, l.face, p)) {
                s->seen = true;
                s->rim = 0;
                PUSH(mem, q->seen, l.face);
                int32_t e[3];
                edges3(q, l.face, e);
                for (int i = 0; i < 3; i++) {
                    int32_t pair = G(q->h, e[i]).pair;
                    if (pair != l.by) PUSH(mem, q->look, (Look){(size_t)G(q->h, pair).face, e[i]});
                }
                continue;
            }
        }
        s->seen = false;
        PUSH(mem, q->rim, (size_t)l.by);
        size_t f = (size_t)G(q->h, l.by).face;
        int32_t e[3];
        edges3(q, f, e);
        G(q->f, f).rim |= (uint8_t)(1 << (e[0] == l.by ? 0 : e[1] == l.by ? 1 : 2));
    }
    size_t n = q->rim.n;
    if (!rim_round(q)) {
        Sizes *o = &G(q->f, top).over;
        size_t i = 0;
        while (i < o->n && o->p[i] != point) i++;
        if (i < o->n) { memmove(o->p + i, o->p + i + 1, (o->n - i - 1) * sizeof *o->p); o->n--; }
        return;
    }
    q->new_f.n = q->new_h.n = q->lists.n = 0;
    for (size_t k = 0; k < q->seen.n; k++) {
        size_t f = q->seen.p[k];
        int32_t e[3];
        edges3(q, f, e);
        Side3 *s = &q->f.p[f];
        for (int j = 0; j < 3; j++) {
            if (s->rim & 1 << j) continue;
            if (q->new_h.n < n * 2) PUSH(mem, q->new_h, (size_t)e[j]);
            else { G(q->h, e[j]).pair = -1; PUSH(mem, q->free_h, (size_t)e[j]); }
        }
        s->edge = -1;
        PUSH(mem, q->free_f, f);
        if (s->over.n) PUSH(mem, q->lists, s->over);
        else if (s->over.p) PUSH(mem, q->spare, s->over);
        s->over = (Sizes){0};
    }
    while (q->new_h.n < n * 2) {
        size_t h = q->h.n;
        if (q->free_h.n) h = q->free_h.p[--q->free_h.n];
        else PUSH(mem, q->h, (Way){0, 0, 0, 0});
        PUSH(mem, q->new_h, h);
    }
    for (size_t i = 0; i < n; i++) {
        size_t ab = q->rim.p[i], ca = q->new_h.p[2 * i], bc = q->new_h.p[2 * i + 1], f = q->f.n;
        int32_t a = G(q->h, G(q->h, ab).pair).to, b = q->h.p[ab].to;
        if (q->free_f.n) {
            f = q->free_f.p[--q->free_f.n];
            Side3 *s = &q->f.p[f];
            s->far = 0.;
            s->seen = s->waits = false;
            s->rim = 0;
        } else PUSH(mem, q->f, (Side3){.edge = -1});
        PUSH(mem, q->new_f, f);
        G(q->h, ab).next = (int32_t)bc;
        G(q->h, bc).next = (int32_t)ca;
        G(q->h, ca).next = (int32_t)ab;
        q->h.p[bc].face = q->h.p[ca].face = q->h.p[ab].face = (int32_t)f;
        q->h.p[ca].to = a;
        q->h.p[bc].to = (int32_t)point;
        q->f.p[f].plane = plane3(normal3(G(q->at, a), G(q->at, b), p), p);
        q->f.p[f].edge = (int32_t)ab;
        q->h.p[ca].pair = (int32_t)q->new_h.p[i ? i * 2 - 1 : 2 * n - 1];
        q->h.p[bc].pair = (int32_t)q->new_h.p[(i + 1) * 2 % (n * 2)];
    }
    for (size_t k = 0; k < q->lists.n; k++) {
        Sizes o = q->lists.p[k];
        for (size_t i = 0; i < o.n; i++) if (o.p[i] != point) for (size_t f = 0; f < q->new_f.n; f++) if (point_over(q, q->new_f.p[f], o.p[i])) break;
        PUSH(mem, q->spare, o);
    }
    for (size_t k = 0; k < q->new_f.n; k++) {
        Side3 *s = &q->f.p[q->new_f.p[k]];
        if (!s->over.n || s->waits) continue;
        PUSH(mem, q->line, q->new_f.p[k]);
        s->waits = true;
    }
}
Solid3 cut_hull(Cut *w, D3s at) {
    Mem *mem = w->mem;
    Solid3 o = cut_none(CUT_FINE);
    if (!at.n) return o;
    if (at.n > INT32_MAX / 6) cut_fell(w);
    Growing q = {.w = w, .own = at.n};
    SIZED(mem, q.at, at.n);
    copy(q.at.p, at.p, at.n * sizeof *at.p);
    size_t ends[6] = {0, 0, 0, 0, 0, 0};
    for (size_t i = 1; i < at.n; i++) for (int k = 0; k < 3; k++) {
        double x = at.p[i].c[k];
        if (x > at.p[ends[k * 2]].c[k]) ends[k * 2] = i;
        else if (x < at.p[ends[k * 2 + 1]].c[k]) ends[k * 2 + 1] = i;
    }
    double size = 0.;
    for (int i = 0; i < 6; i++) { double x = fabs(at.p[ends[i]].c[i / 2]); if (x > size) size = x; }
    q.eps = 0.0000001 * size;
    q.eps2 = q.eps * q.eps;
    first_four(&q, ends);
    for (size_t f = 0; f < 4; f++) if (q.f.p[f].over.n) { PUSH(mem, q.line, f); q.f.p[f].waits = true; }
    for (size_t round = 1; q.head < q.line.n; round++) {
        size_t f = q.line.p[q.head++];
        q.f.p[f].waits = false;
        if (q.f.p[f].over.n && q.f.p[f].edge != -1) grown_to(&q, f, round);
    }
    if (q.flat) q.at.p[q.at.n - 1] = q.at.p[0];

    // What is left of it, with its points and edges counted anew.
    size_t n = q.h.n;
    Ints to = {0}, used = {0};
    Flags done = {0};
    SIZED(mem, to, n);
    FILL(to, 0);
    SIZED(mem, done, n);
    memset(done.p, 0, n);
    for (size_t i = 0; i < n; i++) {
        Way h = q.h.p[i];
        if (h.pair < 0) continue;
        if ((size_t)h.face < q.f.n && q.f.p[h.face].edge == -1) continue;
        if (G(done, h.face)++) { done.p[h.face] = 1; continue; }
        size_t j = o.half.n, e[3] = {i, (size_t)h.next, (size_t)G(q.h, h.next).next};
        for (size_t k = 0; k < 3; k++) { G(to, e[k]) = (int32_t)(j + k); PUSH(mem, o.half, (Half){G(q.h, e[(k + 2) % 3]).to, q.h.p[e[k]].to, q.h.p[e[k]].pair}); }
    }
    SIZED(mem, used, q.at.n);
    FILL(used, -1);
    for (size_t i = 0; i < o.half.n; i++) {
        if (o.half.p[i].pair >= 0) o.half.p[i].pair = G(to, o.half.p[i].pair);
        G(used, o.half.p[i].from) = 0;
    }
    for (size_t i = 0; i < used.n; i++) if (!used.p[i]) { used.p[i] = (int32_t)o.at.n; PUSH(mem, o.at, q.at.p[i]); }
    for (size_t i = 0; i < o.half.n; i++) { o.half.p[i].from = G(used, o.half.p[i].from); o.half.p[i].to = G(used, o.half.p[i].to); }
    if (!o.half.n) return cut_none(CUT_FINE);
    cut_box(&o);
    cut_eps(&o, -1.);
    cut_named(w, &o);
    cut_sort(w, &o);
    cut_flat(w, &o);
    return o;
}
