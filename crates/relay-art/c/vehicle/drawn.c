#include "delaunay/delaunay.h"
#include "vehicle/shell.h"

double drawn_area(D2s l) { return loop_area2(l) / 2.; }

D2s drawn_reversed(Mem *mem, D2s l) {
    D2s out = {0};
    SIZED(mem, out, l.n);
    for (size_t i = 0; i < l.n; i++) AT(out, i) = AT(l, l.n - 1 - i);
    return out;
}

D2s drawn_round(Mem *mem, D3s p, size_t n) {
    D2s out = {0};
    for (size_t i = 0, m = p.n; i < m; i++) {
        D3 a = AT(p, (i + m - 1) % m), b = AT(p, i), c = AT(p, (i + 1) % m);
        D2 at = d2(b.c[0], b.c[1]), u = d2(a.c[0] - b.c[0], a.c[1] - b.c[1]), v = d2(c.c[0] - b.c[0], c.c[1] - b.c[1]);
        double lu = hypot(u.c[0], u.c[1]), lv = hypot(v.c[0], v.c[1]);
        if (b.c[2] <= 0. || lu < 1e-9 || lv < 1e-9) { PUSH(mem, out, at); continue; }
        u = d2(u.c[0] / lu, u.c[1] / lu);
        v = d2(v.c[0] / lv, v.c[1] / lv);
        double half = acos(within(u.c[0] * v.c[0] + u.c[1] * v.c[1], -1., 1.)) / 2.;
        if (half > 1.55) { PUSH(mem, out, at); continue; }
        double back = least(least(b.c[2] / tan(half), lu * 0.49), lv * 0.49), r = back * tan(half);
        D2 mid = d2(u.c[0] + v.c[0], u.c[1] + v.c[1]);
        double l = hypot(mid.c[0], mid.c[1]), far = r / sin(half);
        D2 o = d2(b.c[0] + mid.c[0] / l * far, b.c[1] + mid.c[1] / l * far);
        D2 s = d2(b.c[0] + u.c[0] * back - o.c[0], b.c[1] + u.c[1] * back - o.c[1]);
        D2 e = d2(b.c[0] + v.c[0] * back - o.c[0], b.c[1] + v.c[1] * back - o.c[1]);
        double a0 = atan2(s.c[1], s.c[0]), d = atan2(e.c[1], e.c[0]) - a0;
        if (d > PI) d -= TAU; else if (d < -PI) d += TAU;
        for (size_t k = 0; k <= n; k++) { double t = a0 + d * (double)k / (double)n; PUSH(mem, out, d2(o.c[0] + r * cos(t), o.c[1] + r * sin(t))); }
    }
    return out;
}

D2s drawn_boxed(Mem *mem, double x0, double y0, double x1, double y1, double r) {
    return drawn_round(mem, THE(D3s, d3(x0, y0, r), d3(x1, y0, r), d3(x1, y1, r), d3(x0, y1, r)), 3);
}
D2s drawn_disc(Mem *mem, double x, double y, double r, size_t n) {
    D2s out = {0};
    for (size_t i = 0; i < n; i++) { double a = TAU * (double)i / (double)n; PUSH(mem, out, d2(x + r * cos(a), y + r * sin(a))); }
    return out;
}
D2s drawn_arc(Mem *mem, double x, double y, double r, double a, double b, size_t n) {
    D2s out = {0};
    for (size_t i = 0; i <= n; i++) { double t = radians(a + (b - a) * (double)i / (double)n); PUSH(mem, out, d2(x + r * cos(t), y + r * sin(t))); }
    return out;
}

D2s drawn_walked(Mem *mem, D2s o, double step) {
    D2s out = {0};
    for (size_t i = 0; i < o.n; i++) {
        D2 a = AT(o, i), b = AT(o, (i + 1) % o.n);
        double l = hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]);
        if (l < 1e-7) continue;
        size_t n = place(most(round(l / step), 1.));
        for (size_t k = 0; k < n; k++) { double t = (double)k / (double)n; PUSH(mem, out, d2(mix(a.c[0], b.c[0], t), mix(a.c[1], b.c[1], t))); }
    }
    return out;
}

bool drawn_within(D2 p, Outlines loops) {
    bool odd = false;
    for (size_t k = 0; k < loops.n; k++) {
        D2s l = AT(loops, k);
        const D2 *at = SPAN(l, 0, l.n);
        for (size_t i = 0; i < l.n; i++) {
            D2 a = at[i], b = at[i + 1 < l.n ? i + 1 : 0];
            if ((a.c[1] > p.c[1]) != (b.c[1] > p.c[1]) && p.c[0] < (b.c[0] - a.c[0]) * (p.c[1] - a.c[1]) / (b.c[1] - a.c[1]) + a.c[0]) odd = !odd;
        }
    }
    return odd;
}

D3s drawn_curve(Mem *mem, D3s p, size_t per) {
    D3s out = {0};
    for (size_t i = 0; i + 1 < p.n; i++) {
        D3 a = AT(p, i ? i - 1 : 0), b = AT(p, i), c = AT(p, i + 1), d = AT(p, i + 2 < p.n ? i + 2 : p.n - 1), q;
        for (size_t k = 0; k < per; k++) {
            double t = (double)k / (double)per;
            for (int x = 0; x < 3; x++) q.c[x] = b.c[x] + 0.5 * t * (c.c[x] - a.c[x] + t * (2. * a.c[x] - 5. * b.c[x] + 4. * c.c[x] - d.c[x] + t * (3. * (b.c[x] - c.c[x]) + d.c[x] - a.c[x])));
            PUSH(mem, out, q);
        }
    }
    PUSH(mem, out, LAST(p));
    return out;
}

// ---- cut into triangles
static double far_from(D2 p, Outlines loops) {
    double far = 1.7976931348623157e308;
    for (size_t k = 0; k < loops.n; k++) for (size_t i = 0, n = AT(loops, k).n; i < n; i++) {
        D2 a = AT(AT(loops, k), i), b = AT(AT(loops, k), i + 1 < n ? i + 1 : 0), d = d2(b.c[0] - a.c[0], b.c[1] - a.c[1]);
        double t = within(((p.c[0] - a.c[0]) * d.c[0] + (p.c[1] - a.c[1]) * d.c[1]) / most(d.c[0] * d.c[0] + d.c[1] * d.c[1], 1e-18), 0., 1.);
        far = least(far, hypot(p.c[0] - a.c[0] - d.c[0] * t, p.c[1] - a.c[1] - d.c[1] * t));
    }
    return far;
}

static double turn_of(D2 a, D2 b, D2 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
/// An outline without the little loops it makes where it goes over itself, as one drawn in by more than its corners are round does.
D2s drawn_uncrossed(Mem *mem, D2s o) {
    for (int round = 0; round < 32; round++) {
        size_t n = o.n, i = 0, j = 0;
        bool found = false;
        for (i = 0; i < n && !found; i++) for (j = i + 2; j < n && !found; j++) {
            if (!i && j == n - 1) continue;
            D2 a = AT(o, i), b = AT(o, i + 1), c = AT(o, j), d = AT(o, (j + 1) % n);
            if (most(a.c[0], b.c[0]) < least(c.c[0], d.c[0]) || most(c.c[0], d.c[0]) < least(a.c[0], b.c[0])) continue;
            found = turn_of(a, b, c) * turn_of(a, b, d) < 0. && turn_of(c, d, a) * turn_of(c, d, b) < 0.;
        }
        if (!found) break;
        i--, j--;
        D2 a = AT(o, i), b = AT(o, i + 1), c = AT(o, j), d = AT(o, (j + 1) % n);
        double t = turn_of(c, d, a) / (turn_of(c, d, a) - turn_of(c, d, b));
        D2 at = d2(mix(a.c[0], b.c[0], t), mix(a.c[1], b.c[1], t));
        D2s in = KEPT(mem, D2s, at), out = KEPT(mem, D2s, at);
        for (size_t k = i + 1; k <= j; k++) PUSH(mem, in, AT(o, k));
        for (size_t k = 0; k < n - (j - i); k++) PUSH(mem, out, AT(o, (j + 1 + k) % n));
        o = fabs(drawn_area(in)) > fabs(drawn_area(out)) ? in : out;
    }
    return o;
}

/// For each point the higher points it shares a side of a triangle with: those of point v from `from[v]` on.
typedef struct { Ids from, to; } Sides;
static Sides sides_of(Mem *mem, Tris tris, size_t n) {
    Sides s = {0};
    Ids next = {0};
    SIZED(mem, s.from, n + 1);
    FILL(s.from, 0);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(tris, t).v[k], b = AT(tris, t).v[(k + 1) % 3];
        AT(s.from, (a < b ? a : b) + 1)++;
    }
    for (size_t v = 0; v < n; v++) AT(s.from, v + 1) += AT(s.from, v);
    SIZED(mem, s.to, tris.n * 3);
    SIZED(mem, next, n + 1);
    copy(next.p, s.from.p, (n + 1) * sizeof *next.p);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(tris, t).v[k], b = AT(tris, t).v[(k + 1) % 3];
        uint32_t at = AT(next, a < b ? a : b)++;
        AT(s.to, at) = a < b ? b : a;
    }
    return s;
}
static bool is_side(const Sides *s, uint32_t a, uint32_t b) {
    if (a > b) { uint32_t t = a; a = b; b = t; }
    for (uint32_t i = AT(s->from, a); i < AT(s->from, a + 1); i++) if (AT(s->to, i) == b) return true;
    return false;
}

Tris drawn_parted(Mem *mem, Outlines *loops, double step, D2s *all) {
    D2 lo = d2(1.7976931348623157e308, 1.7976931348623157e308), hi = d2(-1.7976931348623157e308, -1.7976931348623157e308);
    D2s edge = AT(*loops, 0), inner = {0};
    for (size_t i = 0; i < edge.n; i++) for (int k = 0; k < 2; k++) { double x = AT(edge, i).c[k]; lo.c[k] = least(lo.c[k], x); hi.c[k] = most(hi.c[k], x); }
    size_t nx = place(most(round((hi.c[0] - lo.c[0]) / step), 1.)), ny = place(most(round((hi.c[1] - lo.c[1]) / step), 1.));
    if (isfinite(step)) for (size_t j = 1; j < ny; j++) for (size_t i = 1; i < nx; i++) {
        D2 p = d2(lo.c[0] + (hi.c[0] - lo.c[0]) * (double)i / (double)nx + (j % 2 ? step * 0.02 : 0.), lo.c[1] + (hi.c[1] - lo.c[1]) * (double)j / (double)ny);
        if (drawn_within(p, *loops) && far_from(p, *loops) > step * 0.45) PUSH(mem, inner, p);
    }
    Tris tris = {0}, keep = {0};
    for (int round = 0; round < 14; round++) {
        *all = (D2s){0};
        for (size_t l = 0; l < loops->n; l++) APPEND(mem, *all, AT(*loops, l));
        APPEND(mem, *all, inner);
        tris = delaunay_of(mem, *all);
        // A side that is no side of a triangle is parted until it is.
        Sides sides = sides_of(mem, tris, all->n);
        uint32_t first = 0;
        bool more = false;
        for (size_t k = 0; k < loops->n; k++) {
            D2s l = AT(*loops, k), to = {0};
            uint32_t n = (uint32_t)l.n;
            for (uint32_t i = 0; i < n; i++) {
                D2 p = AT(l, i), q = AT(l, (i + 1) % n);
                PUSH(mem, to, p);
                if (is_side(&sides, first + i, first + (i + 1) % n) || round == 13) continue;
                PUSH(mem, to, d2((p.c[0] + q.c[0]) / 2., (p.c[1] + q.c[1]) / 2.));
                more = true;
            }
            first += n;
            AT(*loops, k) = to;
        }
        if (!more) break;
    }
    for (size_t i = 0; i < tris.n; i++) {
        Tri t = AT(tris, i);
        D2 a = AT(*all, t.v[0]), b = AT(*all, t.v[1]), c = AT(*all, t.v[2]);
        double two = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]);
        if (fabs(two) < 1e-11 || !drawn_within(d2((a.c[0] + b.c[0] + c.c[0]) / 3., (a.c[1] + b.c[1] + c.c[1]) / 3.), *loops)) continue;
        if (two < 0.) t = (Tri){{t.v[0], t.v[2], t.v[1]}};
        PUSH(mem, keep, t);
    }
    return keep;
}
