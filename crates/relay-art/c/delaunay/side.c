// On which side of a line a point is, for certain (Shewchuk): the plain sum where it is sure, longer and longer ones where not.
#include "delaunay/delaunay.h"

static const double EPS = 0.000000000000000111022302462515650;
typedef struct { double x, tail; } Two;       // a number and what was lost of it
typedef struct { double p[16]; size_t n; } Sum;   // numbers that together are one, the least first

static Two halves(double a) { double c = 134217729. * a, big = c - a, hi = c - big; return (Two){hi, a - hi}; }
static Two times(double a, double b) {
    double x = a * b;
    Two p = halves(a), q = halves(b);
    double e = x - p.x * q.x;
    e = e - p.tail * q.x;
    e = e - p.x * q.tail;
    return (Two){x, p.tail * q.tail - e};
}
static double less_tail(double a, double b, double x) { double bv = a - x, av = x + bv, br = bv - b, ar = a - av; return ar + br; }
static Two less(double a, double b) { double x = a - b; return (Two){x, less_tail(a, b, x)}; }
static Two plus(double a, double b) { double x = a + b, bv = x - a, av = x - bv, br = b - bv, ar = a - av; return (Two){x, ar + br}; }
static Two plus_lower(double a, double b) { double x = a + b, bv = x - a; return (Two){x, b - bv}; }

static Sum difference(Two a, Two b) {
    Two i = less(a.tail, b.tail), j = plus(a.x, i.x), k = less(j.tail, b.x), l = plus(j.x, k.x);
    return (Sum){{i.tail, k.tail, l.tail, l.x}, 4};
}

static Sum together(const Sum *e, const Sum *f) {
    Sum h = {{0.}, 0};
    size_t i = 0, j = 0;
    double q = 0.;
    for (size_t step = 0; i < e->n || j < f->n; step++) {
        bool first = j >= f->n;
        if (i < e->n && j < f->n) { double en = SPOT(e->p, i), fn = SPOT(f->p, j); first = (fn > en) == (fn > -en); }
        double now = first ? SPOT(e->p, i) : SPOT(f->p, j);
        // The second is known to be no less than the first only while both have some left.
        bool both = i < e->n && j < f->n;
        if (first) i++; else j++;
        if (!step) { q = now; continue; }
        Two t = step == 1 && both ? plus_lower(now, q) : plus(q, now);
        q = t.x;
        if (t.tail != 0.) SPOT(h.p, h.n++) = t.tail;
    }
    if (q != 0. || !h.n) SPOT(h.p, h.n++) = q;
    return h;
}

static double surely(D2 a, D2 b, D2 c, double size) {
    double acx = a.c[0] - c.c[0], bcx = b.c[0] - c.c[0], acy = a.c[1] - c.c[1], bcy = b.c[1] - c.c[1];
    Sum all = difference(times(acx, bcy), times(acy, bcx));
    double det = all.p[0];
    for (int i = 1; i < 4; i++) det += all.p[i];
    double bound = (2. + 12. * EPS) * EPS * size;
    if (det >= bound || -det >= bound) return det;
    double acxt = less_tail(a.c[0], c.c[0], acx), bcxt = less_tail(b.c[0], c.c[0], bcx);
    double acyt = less_tail(a.c[1], c.c[1], acy), bcyt = less_tail(b.c[1], c.c[1], bcy);
    if (acxt == 0. && acyt == 0. && bcxt == 0. && bcyt == 0.) return det;
    bound = (9. + 64. * EPS) * EPS * EPS * size + (3. + 8. * EPS) * EPS * fabs(det);
    det += (acx * bcyt + bcy * acxt) - (acy * bcxt + bcx * acyt);
    if (det >= bound || -det >= bound) return det;
    Sum u = difference(times(acxt, bcy), times(acyt, bcx));
    all = together(&all, &u);
    u = difference(times(acx, bcyt), times(acy, bcxt));
    all = together(&all, &u);
    u = difference(times(acxt, bcyt), times(acyt, bcxt));
    all = together(&all, &u);
    return SPOT(all.p, all.n - 1);
}

double delaunay_side(D2 a, D2 b, D2 c) {
    double l = (a.c[0] - c.c[0]) * (b.c[1] - c.c[1]), r = (a.c[1] - c.c[1]) * (b.c[0] - c.c[0]);
    double det = l - r, size = fabs(l + r), bound = 3.3306690621773722e-16 * size;
    return det >= bound || -det >= bound ? det : surely(a, b, c, size);
}
