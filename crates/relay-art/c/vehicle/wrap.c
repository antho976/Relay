#include "vehicle/shell.h"

Lattice lattice_new(Mem *mem, Rings rows, bool first, bool last) {
    Lattice k = {AT(rows, 0).n, rows.n, {0}, {first, last}};
    for (size_t j = 0; j < rows.n; j++) APPEND(mem, k.p, AT(rows, j));
    return k;
}

static D3 mirrored(D3 p) { return d3(-p.c[0], p.c[1], p.c[2]); }
/// A point of its grid; past an edge as much further as the one inside it is back.
static D3 beside(const Lattice *k, int64_t i, int64_t j) {
    int64_t w = (int64_t)k->w, h = (int64_t)k->h;
    if (j < 0) return dsub(dmul(beside(k, i, 0), 2.), beside(k, i, -j));
    if (j >= h) return dsub(dmul(beside(k, i, h - 1), 2.), beside(k, i, 2 * (h - 1) - j));
    if (i < 0) return k->halves[0] ? mirrored(beside(k, -i, j)) : dsub(dmul(beside(k, 0, j), 2.), beside(k, -i, j));
    if (i >= w) return k->halves[1] ? mirrored(beside(k, 2 * (w - 1) - i, j)) : dsub(dmul(beside(k, w - 1, j), 2.), beside(k, 2 * (w - 1) - i, j));
    return AT(k->p, j * w + i);
}

static void spline(double t, double out[4]) {
    double a = 1. - t, b = t * t;
    out[0] = a * a * a / 6.;
    out[1] = (3. * b * t - 6. * b + 4.) / 6.;
    out[2] = (-3. * b * t + 3. * b + 3. * t + 1.) / 6.;
    out[3] = b * t / 6.;
}

D3 lattice_at(const Lattice *k, double u, double v) {
    if (k->w < 2 || k->h < 2) give_up("a surface of less than two rows");
    double i = within(floor(u), 0., (double)k->w - 2.), j = within(floor(v), 0., (double)k->h - 2.), a[4], b[4];
    spline(u - i, a);
    spline(v - j, b);
    D3 out = d3(0., 0., 0.);
    int64_t i0 = whole(i), j0 = whole(j);
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) out = dmad(out, beside(k, i0 + x - 1, j0 + y - 1), a[x] * b[y]);
    return out;
}

enum { FINE = 16 };

Wrap wrap_new(Mem *mem, Lattice net, double u, double v) {
    Wrap k = {.net = net};
    for (int way = 0; way < 2; way++) {
        size_t n = way ? net.h : net.w;
        Reals far = {0};
        PUSH(mem, far, 0.);
        for (size_t i = 1; i <= (n - 1) * FINE; i++) {
            double x = (double)i / (double)FINE, was = (double)(i - 1) / (double)FINE;
            double d = dlen(way ? dsub(lattice_at(&net, u, x), lattice_at(&net, u, was)) : dsub(lattice_at(&net, x, v), lattice_at(&net, was, v)));
            PUSH(mem, far, AT(far, i - 1) + most(d, 1e-6));
        }
        if (way) k.b = far; else k.s = far;
    }
    return k;
}

static double column_at(Reals l, double x) {
    size_t lo = 0, hi = l.n;
    while (lo < hi) { size_t m = (lo + hi) / 2; if (AT(l, m) <= x) lo = m + 1; else hi = m; }
    size_t k = lo < 1 ? 1 : lo > l.n - 1 ? l.n - 1 : lo;
    return ((double)k - 1. + (x - AT(l, k - 1)) / (AT(l, k) - AT(l, k - 1))) / (double)FINE;
}
static double metres_to(Reals l, double u) {
    double x = within(u * (double)FINE, 0., (double)l.n - 1.);
    size_t k = place(floor(x));
    if (k > l.n - 2) k = l.n - 2;
    return mix(AT(l, k), AT(l, k + 1), x - (double)k);
}
D3 wrap_at(const Wrap *k, D2 q) { return lattice_at(&k->net, column_at(k->s, q.c[0]), column_at(k->b, q.c[1])); }
double wrap_col(const Wrap *k, double u) { return metres_to(k->s, u); }
double wrap_row(const Wrap *k, double v) { return metres_to(k->b, v); }

static D3 at_wrap(const void *of, D2 q) { return wrap_at(of, q); }
D3 wrap_out(const Wrap *k, D2 q) { return surf_way((Surf){at_wrap, k}, q); }

typedef struct { const Lattice *net; int a, b; D2 to; Which on; } Sight;
static double off(const Sight *s, D3 p) { double x = p.c[s->a] - s->to.c[0], y = p.c[s->b] - s->to.c[1]; return x * x + y * y; }
/// How far what one sees at `u`, `v` is from what is looked for; a part that is not meant is far.
static double far(const Sight *s, double u, double v) { D3 p = lattice_at(s->net, u, v); return off(s, p) + (s->on.f(s->on.of, p) ? 0. : 100.); }

D2 wrap_seen(const Wrap *k, int a, int b, D2 to, Which on) {
    Sight s = {&k->net, a, b, to, on};
    const Lattice *net = &k->net;
    double w = (double)(net->w - 1), h = (double)(net->h - 1), best = 1.7976931348623157e308, u0 = 0., v0 = 0.;
    for (size_t i = 0; i <= (net->w - 1) * 4; i++) for (size_t j = 0; j <= (net->h - 1) * 4; j++) {
        double u = (double)i / 4., v = (double)j / 4., d = far(&s, u, v);
        if (d < best) { best = d; u0 = u; v0 = v; }
    }
    double u = u0, v = v0;
    for (int go = 0; go < 24; go++) {
        const double e = 1e-4, more = 1e-7;
        D3 p = lattice_at(net, u, v), pu = lattice_at(net, least(u + e, w), v), pv = lattice_at(net, u, least(v + e, h));
        D3 qu = lattice_at(net, least(u + e, w) - e, v), qv = lattice_at(net, u, least(v + e, h) - e);
        double j00 = (pu.c[a] - qu.c[a]) / e, j01 = (pv.c[a] - qv.c[a]) / e, j10 = (pu.c[b] - qu.c[b]) / e, j11 = (pv.c[b] - qv.c[b]) / e;
        double r0 = to.c[0] - p.c[a], r1 = to.c[1] - p.c[b];
        double aa = j00 * j00 + j10 * j10 + more, ab = j00 * j01 + j10 * j11, bb = j01 * j01 + j11 * j11 + more;
        double x = j00 * r0 + j10 * r1, y = j01 * r0 + j11 * r1, d = aa * bb - ab * ab;
        double du = (x * bb - y * ab) / d, dv = (y * aa - x * ab) / d, much = most(most(fabs(du), fabs(dv)) / 0.5, 1.);
        u = within(u + du / much, 0., w);
        v = within(v + dv / much, 0., h);
        if (fabs(du) + fabs(dv) < 1e-9) break;
    }
    // Asked for a place just past its edge it is the nearest one on it, not one far along.
    if (off(&s, lattice_at(net, u, v)) > 1e-4) {
        static const double WAYS[8][2] = {{1., 0.}, {-1., 0.}, {0., 1.}, {0., -1.}, {0.7, 0.7}, {-0.7, 0.7}, {0.7, -0.7}, {-0.7, -0.7}};
        double found_u = u, found_v = v, d = best, step = 0.25;
        u = u0;
        v = v0;
        while (step > 1e-5) {
            double near = INFINITY, nu = u, nv = v;
            for (int i = 0; i < 8; i++) {
                double x = within(u + WAYS[i][0] * step, 0., w), y = within(v + WAYS[i][1] * step, 0., h), z = far(&s, x, y);
                if (z < near) { near = z; nu = x; nv = y; }
            }
            if (!(near < d)) { step /= 2.; continue; }
            u = nu;
            v = nv;
            d = near;
        }
        if (far(&s, found_u, found_v) < d) { u = found_u; v = found_v; }
    }
    return d2(wrap_col(k, u), wrap_row(k, v));
}

static bool to_the_left(const void *of, D3 p) { (void)of; return p.c[0] > 0.02; }
D2s wrap_side(Mem *mem, const Wrap *k, D2s l, double step) {
    D2s out = drawn_walked(mem, l, step);
    for (size_t i = 0; i < out.n; i++) { D2 q = wrap_seen(k, 1, 2, AT(out, i), (Which){to_the_left, NULL}); AT(out, i) = q; }
    return out;
}

D3 surf_way(Surf s, D2 q) {
    const double e = 4e-4;
    double x = q.c[0], y = q.c[1];
    return dunit(dcross(dsub(surf_at(s, d2(x + e, y)), surf_at(s, d2(x - e, y))), dsub(surf_at(s, d2(x, y + e)), surf_at(s, d2(x, y - e)))));
}
