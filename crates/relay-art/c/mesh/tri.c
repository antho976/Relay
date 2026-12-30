// Faces cut into triangles: src/tri.rs of crates/relay-mesh, and the crate earcutr 0.5.0 (ISC licence, a port of mapbox's earcut)
// that it stands on, step by step: which ears are cut, and in what order, is part of the answer.
#include "mesh/mesh.h"

// ---- the outline as rings of nodes in one list; node 0 is none, and is written to as if it were one
typedef struct { uint32_t v, prev, next, before, after; int32_t z; bool lone; D2 at; } Node;
LIST(Node, Nodes);
typedef struct { Mem *own, *mem; Nodes n; double per; D2 lo, hi; bool hashed; Tris out; } Cut;
#define N(i) AT(c->n, i)

static bool same(D2 a, D2 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1]; }
static double area(D2 p, D2 q, D2 r) { return (q.c[1] - p.c[1]) * (r.c[0] - q.c[0]) - (q.c[0] - p.c[0]) * (r.c[1] - q.c[1]); }
static bool holds(D2 a, D2 b, D2 d, D2 p) {
    return (d.c[0] - p.c[0]) * (a.c[1] - p.c[1]) - (a.c[0] - p.c[0]) * (d.c[1] - p.c[1]) >= 0.
        && (a.c[0] - p.c[0]) * (b.c[1] - p.c[1]) - (b.c[0] - p.c[0]) * (a.c[1] - p.c[1]) >= 0.
        && (b.c[0] - p.c[0]) * (d.c[1] - p.c[1]) - (d.c[0] - p.c[0]) * (b.c[1] - p.c[1]) >= 0.;
}
static double area_at(Cut *c, uint32_t i) { return area(N(N(i).prev).at, N(i).at, N(N(i).next).at); }

/// How far along a curve through all of the outline's box a place is. False: it is no place in it.
static bool curve(D2 p, double per, int32_t *out) {
    double x = p.c[0] * per, y = p.c[1] * per;
    if (!(x >= -9223372036854775808. && x < 9223372036854775808. && y >= -9223372036854775808. && y < 9223372036854775808.)) return false;
    uint64_t xy = (uint64_t)(int64_t)x << 32 | (uint64_t)(int64_t)y;
    xy = (xy | xy << 8) & 0x00FF00FF00FF00FFu;
    xy = (xy | xy << 4) & 0x0F0F0F0F0F0F0F0Fu;
    xy = (xy | xy << 2) & 0x3333333333333333u;
    xy = (xy | xy << 1) & 0x5555555555555555u;
    *out = (int32_t)(uint32_t)(xy >> 32 | xy << 1);
    return true;
}

static uint32_t put_node(Cut *c, uint32_t v, D2 at, uint32_t last) {
    uint32_t i = (uint32_t)c->n.n;
    Node p = {.v = v, .at = at, .prev = i, .next = i};
    if (last) { p.next = N(last).next; p.prev = last; N(p.next).prev = i; N(last).next = i; }
    PUSH(c->own, c->n, p);
    return i;
}
static void drop(Cut *c, uint32_t i) {
    Node p = N(i);
    N(p.prev).next = p.next;
    N(p.next).prev = p.prev;
    N(p.before).after = p.after;
    N(p.after).before = p.before;
}
static void take(Cut *c, uint32_t a, uint32_t b, uint32_t d) { Tri t = {{N(a).v, N(b).v, N(d).v}}; PUSH(c->mem, c->out, t); }

/// A loop of points as a ring, the outer one this way round and the holes the other. False: there is none.
static bool ring(Cut *c, D2s at, size_t from, size_t to, bool clockwise, uint32_t *out, uint32_t *leftmost) {
    if (from > at.n || to > at.n || to < 1 || to - 1 < from) return false;
    double sum = 0., least_x = 1.7976931348623157e308;
    for (size_t i = from, j = to - 1; i < to; j = i++) sum += (at.p[j].c[0] - at.p[i].c[0]) * (at.p[i].c[1] + at.p[j].c[1]);
    uint32_t last = 0, left = 0;
    bool on = clockwise == (sum > 0.);
    for (size_t k = 0; k < to - from; k++) {
        size_t i = on ? k : to - from - 1 - k;
        D2 p = at.p[from + i];
        last = put_node(c, (uint32_t)(from + i), p, last);
        if (least_x > p.c[0]) { least_x = p.c[0]; left = last; }
        if (c->hashed) {
            // Not from + i: so it is in the crate, and a hole's box is that of as many points of the outer loop.
            D2 q = at.p[i];
            c->lo.c[1] = least(q.c[1], c->lo.c[1]);
            c->hi.c[0] = most(q.c[0], c->hi.c[0]);
            c->hi.c[1] = most(q.c[1], c->hi.c[1]);
        }
    }
    c->lo.c[0] = least(least_x, c->lo.c[0]);
    // No point of it is left of anything: they are no numbers. The Rust stops here with a crash.
    if (!left) return false;
    if (same(N(last).at, N(N(last).next).at)) { drop(c, last); last = N(last).next; }
    *out = last; *leftmost = left;
    return true;
}

#define ROUND UINT32_MAX
/// Points that repeat or lie on a line go, from `start` to `end`, or once ROUND.
static uint32_t tidy(Cut *c, uint32_t start, uint32_t end) {
    if (end == ROUND) end = start;
    if (end >= c->n.n || start >= c->n.n) return 0;
    for (uint32_t p = start;;) {
        bool again = false;
        if (!N(p).lone && (same(N(p).at, N(N(p).next).at) || area_at(c, p) == 0.)) {
            drop(c, p);
            p = end = N(p).prev;
            if (p == N(p).next) return end;
            again = true;
        } else {
            if (p == N(p).next) return 0;
            p = N(p).next;
        }
        if (!again && p == end) return end;
    }
}

static bool inside_at(Cut *c, uint32_t a, D2 b) {
    D2 at = N(a).at, p = N(N(a).prev).at, n = N(N(a).next).at;
    if (area(p, at, n) < 0.) return area(at, b, n) >= 0. && area(at, p, b) >= 0.;
    return area(at, b, p) < 0. || area(at, n, b) < 0.;
}
static bool over(D2 p1, D2 q1, D2 p2, D2 q2) {
    if ((same(p1, p2) && same(q1, q2)) || (same(p1, q2) && same(q1, p2))) return true;
    return (area(p1, q1, p2) > 0.) != (area(p1, q1, q2) > 0.) && (area(p2, q2, p1) > 0.) != (area(p2, q2, q1) > 0.);
}
static bool may_split(Cut *c, uint32_t a, uint32_t b) {
    Node x = N(a), y = N(b);
    if (N(x.next).v == y.v || N(x.prev).v == y.v) return false;
    uint32_t p = a;
    do {
        uint32_t n = N(p).next, pv = N(p).v, nv = N(n).v;
        if (pv != x.v && nv != x.v && pv != y.v && nv != y.v && over(N(p).at, N(n).at, x.at, y.at)) return false;
        p = n;
    } while (p != a);
    if (!inside_at(c, a, y.at) || !inside_at(c, b, x.at)) return false;
    double mx = (x.at.c[0] + y.at.c[0]) / 2., my = (x.at.c[1] + y.at.c[1]) / 2.;
    bool in = false;
    p = a;
    do {
        uint32_t n = N(p).next;
        D2 u = N(p).at, w = N(n).at;
        if ((u.c[1] > my) != (w.c[1] > my) && w.c[1] != u.c[1] && mx < (w.c[0] - u.c[0]) * (my - u.c[1]) / (w.c[1] - u.c[1]) + u.c[0]) in = !in;
        p = n;
    } while (p != a);
    return in;
}

/// A bridge from `a` to `b`: one ring becomes two, or two become one. The new node at `b`.
static uint32_t bridge(Cut *c, uint32_t a, uint32_t b) {
    uint32_t i = (uint32_t)c->n.n, j = i + 1, an = N(a).next, bp = N(b).prev;
    Node x = {.v = N(a).v, .at = N(a).at}, y = {.v = N(b).v, .at = N(b).at};
    N(a).next = b;
    N(b).prev = a;
    x.next = an;
    N(an).prev = i;
    y.next = i;
    x.prev = j;
    N(bp).next = j;
    y.prev = bp;
    PUSH(c->own, c->n, x);
    PUSH(c->own, c->n, y);
    return j;
}

/// The node of the outer ring a hole's leftmost point sees (David Eberly's way); 0 when it sees none.
static uint32_t seen_from(Cut *c, uint32_t hole, uint32_t outer) {
    D2 h = N(hole).at;
    double hx = h.c[0], hy = h.c[1], qx = -INFINITY;
    uint32_t m = 0, p = outer;
    bool any = false;
    do {
        uint32_t n = N(p).next;
        D2 a = N(p).at, b = N(n).at;
        if (hy <= a.c[1] && hy >= b.c[1] && b.c[1] != a.c[1]) {
            double x = a.c[0] + (hy - a.c[1]) * (b.c[0] - a.c[0]) / (b.c[1] - a.c[1]);
            if (x <= hx && qx < x) {
                qx = x;
                if (qx == hx && hy == a.c[1]) return p;
                if (qx == hx && hy == b.c[1]) return n;
                m = a.c[0] < b.c[0] ? p : n;
                any = true;
            }
        }
        p = n;
    } while (p != outer);
    if (!any) return 0;
    if (hx == qx) return N(m).prev;
    D2 mp = N(m).at, n1 = {{hy < mp.c[1] ? hx : qx, hy}}, n2 = {{hy < mp.c[1] ? qx : hx, hy}};
    double flattest = 1.7976931348623157e308 / 2.;
    uint32_t stop = m;
    // From the one after it round to it; a ring of one is looked at once.
    p = N(m).next;
    do {
        D2 a = N(p).at;
        if (hx > a.c[0] && a.c[0] >= mp.c[0] && holds(n1, mp, n2, a)) {
            double t = fabs(hy - a.c[1]) / (hx - a.c[0]);
            if ((t < flattest || (t == flattest && a.c[0] > N(m).at.c[0])) && inside_at(c, p, h)) { m = p; flattest = t; }
        }
        p = N(p).next;
    } while (p != stop);
    return m;
}

/// The ring in the order of the curve: Simon Tatham's merge sort of a linked list.
static bool along_curve(Cut *c, uint32_t start) {
    uint32_t p = start;
    do {
        if (!N(p).z && !curve(N(p).at, c->per, &N(p).z)) return false;
        N(p).before = N(p).prev;
        N(p).after = N(p).next;
        p = N(p).next;
    } while (p != start);
    N(N(start).before).after = 0;
    N(start).before = 0;
    uint32_t list = start;
    for (size_t in = 1;; in *= 2) {
        uint32_t tail = 0;
        size_t merges = 0;
        p = list;
        list = 0;
        while (p) {
            merges++;
            uint32_t q = p, e;
            size_t ps = 0, qs = in;
            while (q && ps < in) { ps++; q = N(q).after; }
            while (ps || (qs && q)) {
                if (ps && (!qs || !q || N(p).z <= N(q).z)) { e = p; p = N(p).after; ps--; } else { e = q; q = N(q).after; qs--; }
                if (tail) N(tail).after = e; else list = e;
                N(e).before = tail;
                tail = e;
            }
            p = q;
        }
        N(tail).after = 0;
        if (merges <= 1) return true;
    }
}

static bool blocks(Cut *c, uint32_t a, uint32_t b, uint32_t d, uint32_t p) {
    return p != a && p != d && holds(N(a).at, N(b).at, N(d).at, N(p).at) && area_at(c, p) >= 0.;
}
/// Whether the corner at `b` can be cut off: 1, or 0; -1 when the curve does not hold it.
static int ear(Cut *c, uint32_t a, uint32_t b, uint32_t d) {
    D2 u = N(a).at, v = N(b).at, w = N(d).at;
    if (area(u, v, w) >= 0.) return 0;
    if (!c->hashed) {
        for (uint32_t p = N(d).next; ; p = N(p).next) {
            // The first is looked at even where it is the last too.
            if (holds(u, v, w, N(p).at) && area_at(c, p) >= 0.) return 0;
            if (N(p).next == a) return 1;
        }
    }
    D2 lo, hi;
    for (int k = 0; k < 2; k++) { hi.c[k] = most(u.c[k], most(v.c[k], w.c[k])); lo.c[k] = least(u.c[k], least(v.c[k], w.c[k])); }
    int32_t from, to;
    if (!curve(lo, c->per, &from) || !curve(hi, c->per, &to)) return -1;
    uint32_t p = N(b).before, n = N(b).after;
    while (p && N(p).z >= from && n && N(n).z <= to) {
        if (blocks(c, a, b, d, p)) return 0;
        p = N(p).before;
        if (blocks(c, a, b, d, n)) return 0;
        n = N(n).after;
    }
    for (; p && N(p).z >= from; p = N(p).before) if (blocks(c, a, b, d, p)) return 0;
    for (; n && N(n).z <= to; n = N(n).after) if (blocks(c, a, b, d, n)) return 0;
    return 1;
}

static uint32_t mend_crossings(Cut *c, uint32_t start) {
    uint32_t p = start;
    do {
        uint32_t a = N(p).prev, n = N(p).next, b = N(n).next;
        if (!same(N(a).at, N(b).at) && over(N(a).at, N(p).at, N(n).at, N(b).at) && inside_at(c, a, N(b).at) && inside_at(c, b, N(a).at)) {
            take(c, a, p, b);
            drop(c, p);
            drop(c, N(p).next);
            p = start = b;
        }
        p = N(p).next;
    } while (p != start);
    return p;
}

/// Cuts ears until none is left; what then is still there is tidied, mended and split, in that order. False: given up.
static bool cut_ears(Cut *c, uint32_t e, bool hashed) {
    for (int pass = 0; pass < 3; pass++) {
        if (!pass && hashed && !along_curve(c, e)) return false;
        uint32_t stop = e, prev = 0, next = N(e).next;
        while (stop != next) {
            prev = N(e).prev;
            next = N(e).next;
            c->hashed = hashed;
            int is = ear(c, prev, e, next);
            if (is < 0) return false;
            if (is) { take(c, prev, e, next); drop(c, e); e = N(next).next; stop = e; } else e = next;
        }
        if (prev == next) return true;
        if (pass == 0) e = tidy(c, next, ROUND);
        else if (pass == 1) e = mend_crossings(c, next);
        else {
            uint32_t a = next;
            do {
                for (uint32_t b = N(N(a).next).next; b != N(a).prev; b = N(b).next) {
                    if (N(a).v == N(b).v || !may_split(c, a, b)) continue;
                    uint32_t d = bridge(c, a, b);
                    uint32_t an = N(a).next, dn = N(d).next;
                    a = tidy(c, a, an);
                    d = tidy(c, d, dn);
                    // From here on with the curve, as the crate does, whether or not the outline was large enough for one.
                    return cut_ears(c, a, true) && cut_ears(c, d, true);
                }
                a = N(a).next;
            } while (a != next);
        }
    }
    return true;
}

typedef struct { uint32_t node; double x; } Left;
LIST(Left, Lefts);

static bool cut_all(Cut *c, D2s at, Ids holes) {
    if (!at.n) return !holes.n;
    size_t outer_n = holes.n ? AT(holes, 0) : at.n;
    if (outer_n > at.n || !outer_n) return false;
    c->hashed = at.n * 2 >= 80;
    c->lo = (D2){{1.7976931348623157e308, 1.7976931348623157e308}};
    c->hi = (D2){{-1.7976931348623157e308, -1.7976931348623157e308}};
    PUSH(c->own, c->n, (Node){0});
    uint32_t outer, left;
    if (!ring(c, at, 0, outer_n, true, &outer, &left)) return false;
    Lefts queue = {0};
    for (size_t h = 0; h < holes.n; h++) {
        uint32_t list;
        if (!ring(c, at, AT(holes, h), h + 1 < holes.n ? AT(holes, h + 1) : at.n, false, &list, &left)) return false;
        if (list == N(list).next) N(list).lone = true;
        Left q = {left, N(left).at.c[0]};
        // From left to right; those as far left as each other as they came.
        size_t i = queue.n;
        PUSH(c->own, queue, q);
        for (; i && AT(queue, i - 1).x > q.x; i--) AT(queue, i) = AT(queue, i - 1);
        AT(queue, i) = q;
    }
    for (size_t h = 0; h < queue.n; h++) {
        uint32_t hole = AT(queue, h).node, from = seen_from(c, hole, outer), b = bridge(c, from, hole);
        tidy(c, b, N(b).next);
        outer = tidy(c, outer, N(outer).next);
    }
    bool hashed = c->hashed;
    if (hashed) {
        double size = most(c->hi.c[0] - c->lo.c[0], c->hi.c[1] - c->lo.c[1]);
        c->per = size == 0. ? 0. : 32767. / size;
        for (size_t i = 0; i < c->n.n; i++) for (int k = 0; k < 2; k++) c->n.p[i].at.c[k] -= c->lo.c[k];
    }
    return cut_ears(c, outer, hashed);
}

static double run_area2(D2s at, size_t from, size_t to) {
    double sum = 0.;
    for (size_t i = from; i < to; i++) { const D2 a = AT(at, i), b = AT(at, i + 1 < to ? i + 1 : from); sum += a.c[0] * b.c[1] - b.c[0] * a.c[1]; }
    return fabs(sum);
}
/// Whether the triangles cover as much as the outline is large without its holes: more, and some lie over others.
static bool covers(D2s at, Ids holes, Tris tris) {
    double want = run_area2(at, 0, holes.n ? AT(holes, 0) : at.n), got = 0.;
    for (size_t h = 0; h < holes.n; h++) want -= run_area2(at, AT(holes, h), h + 1 < holes.n ? AT(holes, h + 1) : at.n);
    for (size_t i = 0; i < tris.n; i++) { const Tri t = AT(tris, i); got += fabs(area(AT(at, t.v[0]), AT(at, t.v[1]), AT(at, t.v[2]))); }
    return want > 0. && fabs(got - want) <= want * 1e-6;
}
static Tris cut_turned(Mem *mem, D2s at, Ids holes, double by) {
    Mem own;
    mem_open(&own);
    Cut c = {.own = &own, .mem = mem};
    D2s is = at;
    if (by != 0.) {
        const double u = cos(by), v = sin(by);
        is = (D2s){0};
        SIZED(&own, is, at.n);
        for (size_t i = 0; i < at.n; i++) { const D2 p = AT(at, i); AT(is, i) = (D2){{p.c[0] * u - p.c[1] * v, p.c[0] * v + p.c[1] * u}}; }
    }
    if (!cut_all(&c, is, holes)) c.out.n = 0;
    mem_close(&own);
    return c.out;
}
Tris mesh_polygon(Mem *mem, D2s at, Ids holes) {
    if (at.n >= UINT32_MAX / 4) give_up("an outline of more points than a number can tell");
    const Tris out = cut_turned(mem, at, holes, 0.);
    // Holes in rows have points as far left as each other's, and a bridge may then run through one. Turned a little none are; what
    // crosses itself is no better for it, and stays as it was cut.
    if (!out.n || !holes.n || covers(at, holes, out)) return out;
    for (int way = 1; way < 4; way++) {
        const Tris again = cut_turned(mem, at, holes, way * 0.2718281828);
        if (covers(at, holes, again)) return again;
    }
    return out;
}

double loop_area2(D2s at) {
    double sum = -0.;
    for (size_t i = 0; i < at.n; i++) { D2 a = at.p[i], b = at.p[i + 1 < at.n ? i + 1 : 0]; sum += a.c[0] * b.c[1] - b.c[0] * a.c[1]; }
    return sum;
}

// ---- the faces of a mesh
static float apart2(V3 a, V3 b) { V3 d = sub(a, b); return dot(d, d); }
static bool up(V3 x, V3 y, V3 z, V3 way) { return dot(cross(sub(y, x), sub(z, x)), way) > 0.f; }

/// `its`: whose the mesh is, when nobody asks for it any more: each of its lists goes as soon as it was read.
static Mesh cut_up(Mem *mem, const Mesh *m, Mem *its) {
    Mem own;
    mem_open(&own);
    Ids corners = {0}, faces = {0};
    size_t tris = mesh_tris(m);
    SIZED(&own, corners, tris * 3); corners.n = 0;
    SIZED(&own, faces, tris); faces.n = 0;
    D2s flat = {0};
#define TRI(a, b, d) do { PUSH(&own, corners, first + (a)); PUSH(&own, corners, first + (b)); PUSH(&own, corners, first + (d)); PUSH(&own, faces, (uint32_t)f); } while (0)
    for (size_t f = 0; f < faces_of(m); f++) {
        uint32_t first = AT(m->from, f), n = AT(m->from, f + 1) - first;
        if (n < 3) continue;
        if (n == 3) { TRI(0, 1, 2); continue; }
        V3 way = face_way(m, f);
        if (n == 4) {
            V3 a = AT(m->at, AT(m->corners, first)), b = AT(m->at, AT(m->corners, first + 1)), c = AT(m->at, AT(m->corners, first + 2)), d = AT(m->at, AT(m->corners, first + 3));
            // The shorter way across, unless that folds it.
            bool ac = up(a, b, c, way) && up(a, c, d, way), bd = up(a, b, d, way) && up(b, c, d, way);
            if (ac && bd ? apart2(a, c) <= apart2(b, d) : ac || !bd) { TRI(0, 1, 2); TRI(0, 2, 3); } else { TRI(0, 1, 3); TRI(1, 2, 3); }
            continue;
        }
        // Flat on the plane it mostly lies in.
        int axis = 0;
        for (int k = 1; k < 3; k++) if (rank(fabsf(way.c[k])) >= rank(fabsf(way.c[axis]))) axis = k;
        int u = (axis + 1) % 3, v = (axis + 2) % 3;
        SIZED(&own, flat, n);
        for (uint32_t c = 0; c < n; c++) {
            V3 p = AT(m->at, AT(m->corners, first + c));
            AT(flat, c) = (D2){{way.c[axis] < 0.f ? -(double)p.c[u] : (double)p.c[u], (double)p.c[v]}};
        }
        size_t before = faces.n;
        Tris cut = mesh_polygon(&own, flat, (Ids){0});
        for (size_t t = 0; t < cut.n; t++) {
            Tri x = cut.p[t];
            D2 a = AT(flat, x.v[0]), b = AT(flat, x.v[1]), c = AT(flat, x.v[2]);
            bool over_ = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (c.c[0] - a.c[0]) * (b.c[1] - a.c[1]) < 0.;
            TRI(x.v[0], x.v[over_ ? 2 : 1], x.v[over_ ? 1 : 2]);
        }
        // Folded onto itself: a fan, then.
        if (faces.n == before) for (uint32_t i = 1; i < n - 1; i++) TRI(0, i, i + 1);
    }
#undef TRI
    Mesh o = {0};
    if (its) { mem_hand(mem, its, m->at.p); o.at = m->at; }
    else { SIZED(mem, o.at, m->at.n); copy(o.at.p, m->at.p, m->at.n * sizeof *o.at.p); }
    SIZED(mem, o.from, faces.n + 1);
    for (size_t f = 0; f <= faces.n; f++) o.from.p[f] = (uint32_t)f * 3;
    SIZED(mem, o.corners, corners.n);
    for (size_t c = 0; c < corners.n; c++) o.corners.p[c] = AT(m->corners, corners.p[c]);
    if (its) mem_drop(its, m->corners.p);
    if (its) o.layers = layers_pick_last(mem, its, m, faces, corners);
    else {
        Ids all = {0};
        if (m->layers.n) { SIZED(&own, all, m->at.n); for (size_t v = 0; v < all.n; v++) all.p[v] = (uint32_t)v; }
        o.layers = layers_pick(mem, m, all, faces, corners);
    }
    mem_close(&own);
    return o;
}
Mesh mesh_triangulate(Mem *mem, const Mesh *m) { return cut_up(mem, m, NULL); }
Mesh mesh_triangulate_last(Mem *mem, Mem *its, Mesh *m) {
    Mesh o = cut_up(mem, m, its);
    *m = (Mesh){0};
    return o;
}
