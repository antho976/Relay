// A piece of a garment's shell laid flat, each triangle turned but hardly stretched (as rigid as possible, Liu 2008), and drawn to a shape
// asked for: `lay` and `drawn_onto` of src/cloth/wear.rs in C.
#include "cloth/in.h"

static const double PI = 3.14159265358979323846264338327950288;
/// A triangle on its own plane, and what its sides weigh by the angle across from each.
typedef struct { D2 q[3]; double w[3]; } Own;
LIST(Own, Owns);
/// What each point is tied to and how strongly, and all of that together.
typedef struct { size_t n; Tris tris; Owns own; Ids from, many, to; Reals w, full; } Net;

static D2 minus(D2 a, D2 b) { return d2(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
static double area_of(D2s x, Tri t) { D2 a = AT(x, t.v[0]), b = AT(x, t.v[1]), c = AT(x, t.v[2]); return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }

static void weighed(const Net *n, D2s v, D2s out) {
    for (size_t i = 0; i < n->n; i++) {
        double x = AT(n->full, i) * AT(v, i).c[0] * (1. + 1e-9), y = AT(n->full, i) * AT(v, i).c[1] * (1. + 1e-9);
        size_t many = AT(n->many, i);
        const uint32_t *to = SPAN(n->to, AT(n->from, i), many);
        const double *w = SPAN(n->w, AT(n->from, i), many);
        for (size_t k = 0; k < many; k++) { D2 o = AT(v, to[k]); x -= w[k] * o.c[0]; y -= w[k] * o.c[1]; }
        AT(out, i) = d2(x, y);
    }
}
static D2 sum_of(D2s a, D2s b) { D2 s = d2(0., 0.); for (size_t i = 0; i < a.n; i++) for (int k = 0; k < 2; k++) s.c[k] += AT(a, i).c[k] * AT(b, i).c[k]; return s; }

typedef struct { D2s ax, r, d, z; } Steps;
/// Conjugate gradients from where it is, `held` points staying (NULL: none).
static void solve(const Net *n, Steps *o, D2s x, D2s b, const Flags *held, size_t turns) {
    #define HELD(i) (held && AT(*held, i))
    weighed(n, x, o->ax);
    for (size_t i = 0; i < n->n; i++) {
        D2 r = HELD(i) ? d2(0., 0.) : minus(AT(b, i), AT(o->ax, i));
        AT(o->r, i) = r;
        AT(o->d, i) = d2(r.c[0] / AT(n->full, i), r.c[1] / AT(n->full, i));
    }
    D2 rz = sum_of(o->r, o->d);
    for (size_t turn = 0; turn < turns; turn++) {
        weighed(n, o->d, o->ax);
        if (held) for (size_t i = 0; i < n->n; i++) if (HELD(i)) AT(o->ax, i) = d2(0., 0.);
        D2 da = sum_of(o->d, o->ax), k;
        for (int c = 0; c < 2; c++) k.c[c] = da.c[c] > 1e-24 ? rz.c[c] / da.c[c] : 0.;
        for (size_t i = 0; i < n->n; i++) {
            D2 *p = &AT(x, i), *r = &AT(o->r, i), d = AT(o->d, i), a = AT(o->ax, i);
            double f = AT(n->full, i);
            for (int c = 0; c < 2; c++) { p->c[c] = p->c[c] + k.c[c] * d.c[c]; r->c[c] = r->c[c] - k.c[c] * a.c[c]; }
            AT(o->z, i) = d2(r->c[0] / f, r->c[1] / f);
        }
        D2 now = sum_of(o->r, o->z);
        if (now.c[0] + now.c[1] < 1e-18) break;
        for (int c = 0; c < 2; c++) k.c[c] = rz.c[c] > 1e-24 ? now.c[c] / rz.c[c] : 0.;
        rz = now;
        for (size_t i = 0; i < n->n; i++) for (int c = 0; c < 2; c++) AT(o->d, i).c[c] = AT(o->z, i).c[c] + k.c[c] * AT(o->d, i).c[c];
    }
    #undef HELD
}
static void ease(const Net *n, Steps *o, D2s x, D2s b) {
    for (int turn = 0; turn < 60; turn++) {
        for (size_t i = 0; i < b.n; i++) AT(b, i) = d2(0., 0.);
        for (size_t t = 0; t < n->tris.n; t++) {
            Tri v = AT(n->tris, t);
            const Own *w = &AT(n->own, t);
            // The turn that takes the triangle nearest to where it lies.
            double c = 0., z = 0.;
            for (int k = 0; k < 3; k++) {
                int j = (k + 1) % 3;
                D2 u = minus(w->q[k], w->q[j]), p = minus(AT(x, v.v[k]), AT(x, v.v[j]));
                c += w->w[k] * (u.c[0] * p.c[0] + u.c[1] * p.c[1]);
                z += w->w[k] * (u.c[0] * p.c[1] - u.c[1] * p.c[0]);
            }
            double l = most(hypot(c, z), 1e-30);
            c = c / l;
            z = z / l;
            for (int k = 0; k < 3; k++) {
                int j = (k + 1) % 3;
                D2 u = minus(w->q[k], w->q[j]), *p = &AT(b, v.v[k]), *q;
                double r0 = w->w[k] * (c * u.c[0] - z * u.c[1]), r1 = w->w[k] * (z * u.c[0] + c * u.c[1]);
                *p = d2(p->c[0] + r0, p->c[1] + r1);
                q = &AT(b, v.v[j]);
                *q = d2(q->c[0] - r0, q->c[1] - r1);
            }
        }
        solve(n, o, x, b, NULL, 40);
    }
}
/// The share of it that lies face down.
static double turned_over(const Net *n, D2s x) {
    double down = 0., all = 0.;
    for (size_t t = 0; t < n->tris.n; t++) { double s = area_of(x, AT(n->tris, t)); down += most(-s, 0.); all += fabs(s); }
    return down / most(all, 1e-12);
}

/// The longest edge of a flat piece laid on a circle about as large as it is, and which points those are. False: the piece has no edge.
static bool disc(Mem *m, const Net *n, D2s out, Flags held) {
    Book sides = book_of(m, n->tris.n * 3);
    for (size_t t = 0; t < n->tris.n; t++) for (int k = 0; k < 3; k++) *book_at(&sides, way_key(AT(n->tris, t).v[k], AT(n->tris, t).v[(k + 1) % 3])) = 1;
    Ids next = {0};
    Reals far = {0};
    SIZED(m, next, n->n);
    SIZED(m, far, n->n);
    FILL(next, NOT_ONE);
    for (size_t t = 0; t < n->tris.n; t++) for (int k = 0; k < 3; k++) {
        int j = (k + 1) % 3;
        Tri v = AT(n->tris, t);
        if (book_has(&sides, way_key(v.v[j], v.v[k])) != NOT_ONE) continue;
        AT(next, v.v[k]) = v.v[j];
        AT(far, v.v[k]) = hypot2(AT(n->own, t).q[k], AT(n->own, t).q[j]);
    }
    typedef struct { uint32_t v; double d; } On;
    LIST(On, Ons);
    Ons best = {0};
    double longest = 0.;
    for (size_t i = 0; i < next.n; i++) {
        Ons l = {0};
        double run = 0.;
        for (uint32_t at = (uint32_t)i; AT(next, at) != NOT_ONE;) {
            uint32_t to = AT(next, at);
            AT(next, at) = NOT_ONE;
            PUSH(m, l, (On){at, run});
            run += AT(far, at);
            at = to;
        }
        if (run > longest) { longest = run; best = l; }
    }
    if (best.n < 3) return false;
    double all = -0.;
    for (size_t t = 0; t < n->own.n; t++) all += AT(n->own, t).q[1].c[0] * AT(n->own, t).q[2].c[1] / 2.;
    double r = sqrt(all / PI);
    for (size_t i = 0; i < best.n; i++) { double a = AT(best, i).d / longest * TAU; AT(out, AT(best, i).v) = d2(cos(a) * r, sin(a) * r); AT(held, AT(best, i).v) = 1; }
    return true;
}

/// Round the arm from its top, and down along it.
static D2 unrolled(const D3 *arm, D3 p) {
    double best = MOST, run = 0.;
    D2 at = d2(0., 0.);
    for (int i = 0; i < 2; i++) {
        D3 d = dsub(arm[i + 1], arm[i]);
        double l = dlen(d);
        D3 way = dmul(d, 1. / l);
        double t = ddot(dsub(p, arm[i]), way);
        D3 q = dsub(p, dadd(arm[i], dmul(way, within(t, i ? 0. : -1., i ? l + 1. : l))));
        if (dlen(q) < best) {
            D3 up = dunit(dsub(d3(0., 0., 1.), dmul(way, way.c[2]))), side = dcross(way, up);
            best = dlen(q);
            at = d2(atan2(ddot(q, side), ddot(q, up)), -run - t);
        }
        run += l;
    }
    return at;
}
static double off_arm(const D3 *arm, D3 p) {
    double best = MOST;
    for (int i = 0; i < 2; i++) {
        D3 d = dsub(arm[i + 1], arm[i]);
        double t = within(ddot(dsub(p, arm[i]), d) / ddot(d, d), 0., 1.);
        best = least(best, dlen(dsub(p, dadd(arm[i], dmul(d, t)))));
    }
    return best;
}
static D2 mid_of(D2s x) { D2 s = d2(0., 0.); for (size_t i = 0; i < x.n; i++) for (int k = 0; k < 2; k++) s.c[k] += AT(x, i).c[k]; return d2(s.c[0] / (double)x.n, s.c[1] / (double)x.n); }
static double cot_at(const D2 *q, int k) {
    D2 u = minus(q[(k + 1) % 3], q[k]), v = minus(q[(k + 2) % 3], q[k]);
    return within((u.c[0] * v.c[0] + u.c[1] * v.c[1]) / most(fabs(u.c[0] * v.c[1] - u.c[1] * v.c[0]), 1e-12), 0.05, 10.);
}

/// Triangles `of` the shell laid flat: seen from the front, the back or the side (`from`: which way is to the right), or unrolled round an
/// arm (`roll`, its three joints; NULL: not).
Flat3s shell_lay(Mem *mem, const Shell *s, Ids of, const D3 *roll, D2 from) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    // Points of this piece; one on the line a sleeve is unrolled from is there twice.
    Book index = book_of(m, of.n);
    D2s x = {0};
    Net n = {0};
    double far = -0.;
    for (size_t i = 0; i < of.n; i++) {
        Tri v = AT(s->tris, AT(of, i)), t;
        D2 p[3];
        bool over[3] = {false, false, false};
        for (int k = 0; k < 3; k++) { D3 q = AT(s->at, v.v[k]); p[k] = roll ? unrolled(roll, q) : d2(q.c[0] * from.c[0] + q.c[1] * from.c[1], q.c[2]); }
        if (roll && most(most(most(-MOST, p[0].c[0]), p[1].c[0]), p[2].c[0]) - least(least(least(MOST, p[0].c[0]), p[1].c[0]), p[2].c[0]) > PI)
            for (int k = 0; k < 3; k++) if (p[k].c[0] < 0.) { p[k].c[0] += TAU; over[k] = true; }
        for (int k = 0; k < 3; k++) {
            uint32_t *w = book_at(&index, (uint64_t)v.v[k] << 1 | over[k]);
            if (*w == NOT_ONE) { *w = (uint32_t)x.n; PUSH(m, x, p[k]); }
            t.v[k] = *w;
            if (roll) far += off_arm(roll, AT(s->at, v.v[k]));
        }
        PUSH(m, n.tris, t);
    }
    // From an angle to a length, with the sleeve's own thickness.
    if (roll) { double r = far / (double)(of.n * 3); for (size_t i = 0; i < x.n; i++) AT(x, i).c[0] *= r; }
    double all = -0.;
    for (size_t t = 0; t < n.tris.n; t++) all += area_of(x, AT(n.tris, t));
    if (all < 0.) for (size_t i = 0; i < x.n; i++) AT(x, i).c[0] = -AT(x, i).c[0];
    n.n = x.n;
    for (size_t i = 0; i < of.n; i++) {
        Tri v = AT(s->tris, AT(of, i));
        D3 a = AT(s->at, v.v[0]), e = dsub(AT(s->at, v.v[1]), a), f = dsub(AT(s->at, v.v[2]), a);
        double l = most(dlen(e), 1e-9);
        Own o = {{d2(0., 0.), d2(l, 0.), d2(ddot(e, f) / l, dlen(dcross(e, f)) / l)}, {0.}};
        // The weight of the edge from k is the angle across from it.
        for (int k = 0; k < 3; k++) o.w[k] = cot_at(o.q, (k + 2) % 3);
        PUSH(m, n.own, o);
    }
    ZEROED(m, n.from, n.n + 1);
    ZEROED(m, n.many, n.n);
    ZEROED(m, n.full, n.n);
    for (size_t t = 0; t < n.tris.n; t++) for (int k = 0; k < 3; k++) AT(n.from, AT(n.tris, t).v[k] + 1) += 2;
    for (size_t i = 0; i < n.n; i++) AT(n.from, i + 1) += AT(n.from, i);
    ZEROED(m, n.to, n.tris.n * 6);
    ZEROED(m, n.w, n.tris.n * 6);
    for (size_t t = 0; t < n.tris.n; t++) for (int k = 0; k < 3; k++) for (int back = 0; back < 2; back++) {
        Tri v = AT(n.tris, t);
        uint32_t a = v.v[back ? (k + 1) % 3 : k], b = v.v[back ? k : (k + 1) % 3], i = AT(n.from, a), end = i + AT(n.many, a);
        double w = AT(n.own, t).w[k];
        while (i < end && AT(n.to, i) != b) i++;
        if (i == end) { AT(n.to, i) = b; AT(n.w, i) = w; AT(n.many, a)++; } else AT(n.w, i) += w;
        AT(n.full, a) += w;
    }
    Steps room = {0};
    D2s seen = COPY_OF(m, x), b = {0};
    SIZED(m, b, n.n);
    SIZED(m, room.ax, n.n);
    SIZED(m, room.r, n.n);
    SIZED(m, room.d, n.n);
    SIZED(m, room.z, n.n);
    ease(&n, &room, x, b);
    if (turned_over(&n, x) > 2e-3) {
        // Folded where the piece went round out of sight: from its rim on a circle instead, where nothing lies on anything.
        D2s flat = {0};
        Flags held = {0};
        ZEROED(m, flat, n.n);
        ZEROED(m, held, n.n);
        if (disc(m, &n, flat, held)) {
            for (size_t i = 0; i < b.n; i++) AT(b, i) = d2(0., 0.);
            solve(&n, &room, flat, b, &held, 800);
            ease(&n, &room, flat, b);
            if (turned_over(&n, flat) < turned_over(&n, x)) {
                // The same way up as it was seen.
                D2 a = mid_of(flat), c_ = mid_of(seen);
                double c = 0., z = 0.;
                for (size_t i = 0; i < n.n; i++) { D2 u = minus(AT(flat, i), a), v = minus(AT(seen, i), c_); c = c + u.c[0] * v.c[0] + u.c[1] * v.c[1]; z = z + u.c[0] * v.c[1] - u.c[1] * v.c[0]; }
                double l = most(hypot(c, z), 1e-30);
                for (size_t i = 0; i < n.n; i++) { D2 u = minus(AT(flat, i), a); AT(x, i) = d2((c * u.c[0] - z * u.c[1]) / l, (z * u.c[0] + c * u.c[1]) / l); }
            }
        }
    }
    Flat3s out = {0};
    for (size_t t = 0; t < n.tris.n; t++) { Tri v = AT(n.tris, t); PUSH(mem, out, (Flat3){{AT(x, v.v[0]), AT(x, v.v[1]), AT(x, v.v[2])}}); }
    mem_close(&own);
    return out;
}

/// A piece as laid flat made the shape of one drawn: row by row up it, its width where it is across the drawn one's there, and its height
/// that of the drawn one.
void cloth_drawn_onto(Flat3s laid, D2s drawn) {
    enum { ROWS = 24 };
    D2 lo = d2(MOST, MOST), hi = d2(-MOST, -MOST), dlo = lo, dhi = hi;
    for (size_t t = 0; t < laid.n; t++) for (int c = 0; c < 3; c++) for (int k = 0; k < 2; k++) { double x = AT(laid, t).p[c].c[k]; lo.c[k] = least(lo.c[k], x); hi.c[k] = most(hi.c[k], x); }
    for (size_t i = 0; i < drawn.n; i++) for (int k = 0; k < 2; k++) { double x = AT(drawn, i).c[k]; dlo.c[k] = least(dlo.c[k], x); dhi.c[k] = most(dhi.c[k], x); }
    double high = hi.c[1] - lo.c[1];
    if (high < 1e-6 || dhi.c[1] - dlo.c[1] < 1e-6) return;
    // Across the laid piece at each of a few heights, evened out.
    double left[ROWS], right[ROWS];
    for (int i = 0; i < ROWS; i++) { left[i] = MOST; right[i] = -MOST; }
    for (size_t t = 0; t < laid.n; t++) for (int c = 0; c < 3; c++) {
        D2 p = AT(laid, t).p[c];
        size_t r = place(within((p.c[1] - lo.c[1]) / high * 24., 0., 24. - 1e-9));
        SPOT(left, r) = least(SPOT(left, r), p.c[0]);
        SPOT(right, r) = most(SPOT(right, r), p.c[0]);
    }
    for (int i = 0; i < ROWS; i++) if (left[i] > right[i]) {
        int best = -1, off = ROWS;
        for (int j = 0; j < ROWS; j++) { int d = j > i ? j - i : i - j; if (left[j] <= right[j] && d < off) { best = j; off = d; } }
        left[i] = best < 0 ? lo.c[0] : left[best];
        right[i] = best < 0 ? hi.c[0] : right[best];
    }
    for (size_t t = 0; t < laid.n; t++) for (int c = 0; c < 3; c++) {
        D2 *p = &AT(laid, t).p[c];
        double u = (p->c[1] - lo.c[1]) / high, y = dlo.c[1] + u * (dhi.c[1] - dlo.c[1]);
        double f = within((p->c[1] - lo.c[1]) / high * 24. - 0.5, 0., 23.), x = f - trunc(f);
        size_t i = place(floor(f)), j = i + 1 < ROWS ? i + 1 : ROWS - 1;
        double a = SPOT(left, i) + (SPOT(left, j) - SPOT(left, i)) * x, b = SPOT(right, i) + (SPOT(right, j) - SPOT(right, i)) * x;
        double s = b - a > 1e-9 ? (p->c[0] - a) / (b - a) : 0.5, e0 = MOST, e1 = -MOST, h = within(y, dlo.c[1] + 1e-9, dhi.c[1] - 1e-9);
        // Across the drawn one at a height: its leftmost and rightmost there.
        for (size_t k = 0; k < drawn.n; k++) {
            D2 g = AT(drawn, k), q = AT(drawn, (k + 1) % drawn.n);
            if (!((g.c[1] - h) * (q.c[1] - h) <= 0. && g.c[1] != q.c[1])) continue;
            double z = g.c[0] + (q.c[0] - g.c[0]) * (h - g.c[1]) / (q.c[1] - g.c[1]);
            e0 = least(e0, z);
            e1 = most(e1, z);
        }
        if (e0 > e1) { e0 = dlo.c[0]; e1 = dhi.c[0]; }
        *p = d2(e0 + (e1 - e0) * s, y);
    }
}
