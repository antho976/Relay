// The lines, sections, gears and gratings of a recipe. Every sum in the order of the Rust's (see line.h).
#include "call/line.h"

#define PI_ 3.14159265358979323846264338327950288
#define TAU 6.28318530717958647692528676655900577
static double radians(double x) { return x * (PI_ / 180.); }
D3 line_way(D3 a) { double l = dlen(a); return l > 1e-300 ? dmul(a, 1. / l) : d3(0., 0., 0.); }
static D3 between(D3 a, D3 b, double t) { return d3(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t, a.c[2] + (b.c[2] - a.c[2]) * t); }
V3 line_small(D3 a) { return v3((float)a.c[0], (float)a.c[1], (float)a.c[2]); }
D3 line_turned(D3 v, D3 k, double a) {
    double s = sin(a), c = cos(a);
    return dadd(dadd(dmul(v, c), dmul(dcross(k, v), s)), dmul(k, ddot(k, v) * (1. - c)));
}
/// Any way square to `t`, the most upright one there is.
static D3 upright(D3 t) { D3 up = fabs(t.c[2]) < 0.92 ? d3(0., 0., 1.) : d3(0., 1., 0.); return line_way(dsub(up, dmul(t, ddot(up, t)))); }

// ---- lines
D3s line_clean(Mem *m, const D3s *p) {
    D3s o = {0};
    for (size_t i = 0; i < p->n; i++) if (!o.n || dlen(dsub(p->p[i], o.p[o.n - 1])) > 1e-7) PUSH(m, o, p->p[i]);
    return o;
}
double line_length(const D3s *p, bool closed) {
    double open = -0.;
    for (size_t i = 0; i + 1 < p->n; i++) open += dlen(dsub(p->p[i + 1], p->p[i]));
    return closed && p->n > 1 ? open + dlen(dsub(p->p[0], p->p[p->n - 1])) : open;
}
D3s line_even(Mem *m, const D3s *line, size_t n, bool closed) {
    D3s p = line_clean(m, line), o = {0}; Reals runs = {0};
    if (p.n < 2 || !n) return p;
    if (closed) { D3 first = p.p[0]; PUSH(m, p, first); }
    PUSH(m, runs, 0.);
    for (size_t i = 0; i + 1 < p.n; i++) { double r = runs.p[i] + dlen(dsub(p.p[i + 1], p.p[i])); PUSH(m, runs, r); }
    double total = runs.p[runs.n - 1]; size_t k = 0;
    for (size_t i = 0; i < (closed ? n : n + 1); i++) {
        double s = total * (double)i / (double)n;
        while (k + 2 < runs.n && runs.p[k + 1] < s) k++;
        PUSH(m, o, between(AT(p, k), AT(p, k + 1), within((s - runs.p[k]) / most(runs.p[k + 1] - runs.p[k], 1e-300), 0., 1.)));
    }
    return o;
}
D3s line_spline(Mem *m, const D3s *line, bool closed, size_t each) {
    D3s p = line_clean(m, line), o = {0}; size_t n = p.n;
    if (n < 3 || each < 2) return p;
    for (size_t i = 0; i < (closed ? n : n - 1); i++) {
        D3 q[4]; double t[4] = {0.};
        for (size_t k = 0; k < 4; k++) {
            // Past an end the line goes on as it came.
            if (closed) q[k] = AT(p, (i + k + n - 1) % n);
            else if (i + k == 0) q[k] = dadd(p.p[0], dsub(p.p[0], p.p[1]));
            else if (i + k - 1 >= n) q[k] = dadd(p.p[n - 1], dsub(p.p[n - 1], p.p[n - 2]));
            else q[k] = p.p[i + k - 1];
        }
        for (int k = 1; k < 4; k++) t[k] = t[k - 1] + most(sqrt(dlen(dsub(q[k], q[k - 1]))), 1e-9);
        for (size_t j = 0; j < each; j++) {
            double x = t[1] + (t[2] - t[1]) * (double)j / (double)each;
#define L(a, b, i, k) between(a, b, (x - t[i]) / (t[k] - t[i]))
            D3 a = L(q[0], q[1], 0, 1), b = L(q[1], q[2], 1, 2), c = L(q[2], q[3], 2, 3), d = L(a, b, 0, 2), e = L(b, c, 1, 3);
            PUSH(m, o, L(d, e, 1, 2));
#undef L
        }
    }
    if (!closed) PUSH(m, o, p.p[n - 1]);
    return o;
}
D3s line_fair(Mem *m, const D3s *line, bool closed, size_t each) {
    D3s p = line_clean(m, line), q = {0}, bend = {0}, o = {0}; Reals h = {0}, over = {0};
    if (closed && p.n > 2 && dlen(dsub(p.p[0], p.p[p.n - 1])) <= 1e-7) p.n--;
    size_t n = p.n, past = closed ? 16 : 0;
    if (n < 3 || each < 2) return p;
    // A closed one is a long one that goes round and round: far from its ends no end is felt.
    if (closed) for (size_t i = 0; i < n + 2 * past + 1; i++) PUSH(m, q, AT(p, (i + past * n - past) % n));
    else q = p;
    size_t many = q.n;
    for (size_t i = 0; i + 1 < many; i++) PUSH(m, h, dlen(dsub(q.p[i + 1], q.p[i])));
    // The second derivative at each point, none at the ends: three to a row, solved down and up again.
    for (size_t i = 0; i < many; i++) { PUSH(m, over, 0.); PUSH(m, bend, d3(0., 0., 0.)); }
    for (size_t i = 1; i < many - 1; i++) {
        D3 want = dmul(dsub(dmul(dsub(q.p[i + 1], q.p[i]), 1. / h.p[i]), dmul(dsub(q.p[i], q.p[i - 1]), 1. / h.p[i - 1])), 6.);
        double d = 2. * (h.p[i - 1] + h.p[i]) - h.p[i - 1] * over.p[i - 1];
        over.p[i] = h.p[i] / d;
        bend.p[i] = dmul(dsub(want, dmul(bend.p[i - 1], h.p[i - 1])), 1. / d);
    }
    for (size_t i = many - 1; i-- > 1;) bend.p[i] = dsub(bend.p[i], dmul(bend.p[i + 1], over.p[i]));
    for (size_t i = past; i < past + (closed ? n : n - 1); i++) for (size_t j = 0; j < each; j++) {
        double b = (double)j / (double)each, a = 1. - b, k = AT(h, i) * h.p[i] / 6.;
        PUSH(m, o, dadd(between(q.p[i], q.p[i + 1], b), dadd(dmul(bend.p[i], (a * a * a - a) * k), dmul(bend.p[i + 1], (b * b * b - b) * k))));
    }
    if (!closed) PUSH(m, o, p.p[n - 1]);
    return o;
}
/// Rust's own `atanh`, which is not the C library's.
static double atanh_(double x) { double a = fabs(x); return copysign(0.5 * log1p((2. * a) / (1. - a)), x); }
D3s line_hang(Mem *m, D3 a, D3 b, double slack, size_t n) {
    D3 d = dsub(b, a); D3s fine = {0};
    double h = hypot(d.c[0], d.c[1]), v = d.c[2], l = dlen(d) * (1. + most(slack, 1e-6));
    if (h < dlen(d) * 1e-3) {
        // Straight down and up again.
        PUSH(m, fine, a); PUSH(m, fine, d3(a.c[0], a.c[1], least(a.c[2], b.c[2]) - (l - fabs(v)) / 2.)); PUSH(m, fine, b);
        return line_even(m, &fine, n, false);
    }
    // The curve z = c cosh((x - m) / c) of that length.
    double want = sqrt(l * l - v * v) / h, lo = 1e-6, hi = 60.;
    for (int i = 0; i < 80; i++) { double u = (lo + hi) / 2.; if (sinh(u) / u < want) lo = u; else hi = u; }
    double c = h / (lo + hi), mid = h / 2. - c * atanh_(v / l), zero = c * cosh((0. - mid) / c);
    for (size_t i = 0; i <= n * 4; i++) {
        double x = h * (double)i / (double)(n * 4);
        PUSH(m, fine, d3(a.c[0] + d.c[0] * x / h, a.c[1] + d.c[1] * x / h, a.c[2] + c * cosh((x - mid) / c) - zero));
    }
    return line_even(m, &fine, n, false);
}
D3s line_helix(Mem *m, double r, double r2, double turns, double h, size_t each) {
    size_t n = place(ceil(fabs(turns) * (double)each)); D3s o = {0};
    n = n < 2 ? 2 : n > 200000 ? 200000 : n;
    for (size_t i = 0; i <= n; i++) {
        double t = (double)i / (double)n, a = TAU * turns * t, s = sin(a), c = cos(a), k = r + (r2 - r) * t;
        PUSH(m, o, d3(k * c, k * s, h * t));
    }
    return o;
}

// ---- frames down a line, which turn no more than the line does
static D3 square(D3 y, D3 t) { D3 s = dsub(y, dmul(t, ddot(y, t))); return dlen(s) > 1e-6 ? line_way(s) : upright(t); }
static D3 step_way(const D3s *p, size_t i, bool back, bool closed) {
    size_t n = p->n;
    if (closed) i = back ? (i + n - 1) % n : i; else { i = back ? (i ? i - 1 : 0) : i; if (i > n - 2) i = n - 2; }
    return line_way(dsub(AT(*p, (i + 1) % n), p->p[i]));
}
/// `y` carried from one frame to the next by Wang's double reflection: no turn of its own.
static D3 carried(const LineFrame *from, D3 at, D3 t) {
    D3 v = dsub(at, from->at); double c = most(ddot(v, v), 1e-300);
    D3 y = dsub(from->y, dmul(v, 2. / c * ddot(v, from->y))), w = dsub(from->t, dmul(v, 2. / c * ddot(v, from->t))), u = dsub(t, w);
    c = ddot(u, u);
    return square(c > 1e-18 ? dsub(y, dmul(u, 2. / c * ddot(u, y))) : y, t);
}
/// How near straight up a way is, by its z, for it not to say what is up beside it.
#define STEEP 0.8
LineFrames line_frames(Mem *m, const D3s *line, bool closed, const D3 *up) {
    D3s p = line_clean(m, line); LineFrames o = {0}; double run = 0.; size_t n = p.n;
    if (n < 2) return o;
    for (size_t i = 0; i < n; i++) {
        D3 a = step_way(&p, i, true, closed), b = step_way(&p, i, false, closed), t = dlen(dadd(a, b)) > 1e-6 ? line_way(dadd(a, b)) : b;
        D3 y = up ? square(*up, t) : !i ? upright(t) : carried(&o.p[i - 1], p.p[i], t);
        if (i) run += dlen(dsub(p.p[i], p.p[i - 1]));
        double half = within(ddot(a, t), 0.3, 1.);
        LineFrame f = {.at = p.p[i], .t = t, .x = dcross(t, y), .y = y, .run = run, .wider = 1. / half};
        if (half < 0.999999) f.bend = square(dsub(b, a), t);
        PUSH(m, o, f);
    }
    if (closed && !up && n > 2) {
        // What it has turned by once round is taken back a little at each step.
        LineFrame f = o.p[0]; D3 y = carried(&o.p[n - 1], f.at, f.t);
        double off = atan2(ddot(dcross(f.y, y), f.t), ddot(f.y, y)), all = most(line_length(&p, true), 1e-300);
        for (size_t i = 0; i < n; i++) { double a = -off * o.p[i].run / all; o.p[i].x = line_turned(o.p[i].x, o.p[i].t, a); o.p[i].y = line_turned(o.p[i].y, o.p[i].t, a); }
    }
    // A line that starts straight up says nothing of what is up along it. Up is then up where the line runs most level.
    if (!up && fabs(o.p[0].t.c[2]) > STEEP) {
        size_t best = 0;
#define TILT(i) (fabs(o.p[i].t.c[2]) + o.p[i].run * 1e-9)
        for (size_t i = 1; i < n; i++) if (TILT(i) < TILT(best)) best = i;
        const LineFrame level = o.p[best];
        if (fabs(level.t.c[2]) < STEEP) {
            D3 y = square(d3(0., 0., 1.), level.t); double off = atan2(ddot(dcross(level.y, y), level.t), ddot(level.y, y));
            for (size_t i = 0; i < n; i++) { o.p[i].x = line_turned(o.p[i].x, o.p[i].t, off); o.p[i].y = line_turned(o.p[i].y, o.p[i].t, off); }
        }
    }
    return o;
}

// ---- sections
const char *const line_SECTIONS[21] = {"round", "square", "diamond", "hexagon", "half_round", "angle", "channel", "tee", "i_beam", "rail", "blade", "strap", "ogee", "cove", "ovolo", "bead", "skirting", "crown", "architrave", "step", "gutter"};
double line_area2(const D2s *p) {
    double sum = -0.;
    for (size_t i = 0; i < p->n; i++) { const double *a = p->p[i].c, *b = p->p[(i + 1) % p->n].c; sum += a[0] * b[1] - b[0] * a[1]; }
    return sum;
}
#define PUT(x, y) PUSH(m, p, (D2){{x, y}})
/// `many` of the points of a round part cut in `n`.
static void rounded(Mem *m, D2s *to, double cx, double cy, double rx, double ry, double from, double by, size_t n, size_t many) {
    for (size_t i = 0; i < many; i++) { double t = radians(from + (by - from) * (double)i / (double)n); PUSH(m, *to, (D2){{cx + rx * cos(t), cy + ry * sin(t)}}); }
}
#define ROUND(cx, cy, rx, ry, from, to, n) rounded(m, &p, cx, cy, rx, ry, from, to, n, (n) + 1)
/// Mouldings are drawn up from the foot by how far they stand out, then turned over to the left.
static D2s moulding(Mem *m, const D2s *drawn, double w, double h) {
    D2s all = {0}, p = {0};
    PUSH(m, all, (D2){{0., 0.}});
    for (size_t i = 0; i < drawn->n; i++) PUSH(m, all, (D2){{-drawn->p[i].c[0] * w, drawn->p[i].c[1] * h}});
    PUSH(m, all, (D2){{0., h}});
    for (size_t i = 0; i < all.n; i++) if (!p.n || !(fabs(all.p[i].c[0] - p.p[p.n - 1].c[0]) + fabs(all.p[i].c[1] - p.p[p.n - 1].c[1]) < 1e-9)) PUSH(m, p, all.p[i]);
    for (size_t i = 0, k = p.n; i + 1 < k; i++) { D2 x = p.p[i]; p.p[i] = p.p[--k]; p.p[k] = x; }
    return p;
}
D2s line_section(Mem *m, const char *name, double w, double h, size_t seg) {
    double a = w / 2., b = h / 2., t = least(w, h) * 0.16; size_t q = seg / 4 > 2 ? seg / 4 : 2; D2s p = {0};
#define IS(x) (!strcmp(name, x))
#define LAID(...) do { const D2 l_[] = {__VA_ARGS__}; for (size_t i_ = 0; i_ < sizeof l_ / sizeof *l_; i_++) PUSH(m, p, l_[i_]); } while (0)
    if (IS("round")) { size_t n = seg > 3 ? seg : 3; rounded(m, &p, 0., 0., a, b, 0., 360., n, n); return p; }
    if (IS("square")) { LAID({{-a, -b}}, {{a, -b}}, {{a, b}}, {{-a, b}}); return p; }
    if (IS("strap")) { double c = least(b * 0.7, a * 0.2); LAID({{-a + c, -b}}, {{a - c, -b}}, {{a, -b + c}}, {{a, b - c}}, {{a - c, b}}, {{-a + c, b}}, {{-a, b - c}}, {{-a, -b + c}}); return p; }
    if (IS("diamond")) { LAID({{0., -b}}, {{a, 0.}}, {{0., b}}, {{-a, 0.}}); return p; }
    if (IS("hexagon")) { rounded(m, &p, 0., 0., a, b, 0., 360., 6, 6); return p; }
    if (IS("half_round")) { size_t n = seg > 4 ? seg : 4; ROUND(0., -b, a, h, 0., 180., n); return p; }
    if (IS("blade")) {
        LAID({{-a, 0.}}, {{-a * 0.55, -b * 0.82}}, {{-a * 0.16, -b}}, {{-a * 0.1, -b * 0.55}}, {{a * 0.1, -b * 0.55}}, {{a * 0.16, -b}}, {{a * 0.55, -b * 0.82}}, {{a, 0.}}, {{a * 0.55, b * 0.82}}, {{a * 0.16, b}}, {{a * 0.1, b * 0.55}},
            {{-a * 0.1, b * 0.55}}, {{-a * 0.16, b}}, {{-a * 0.55, b * 0.82}});
        return p;
    }
    if (IS("angle")) { LAID({{-a, -b}}, {{a, -b}}, {{a, -b + t}}, {{-a + t, -b + t}}, {{-a + t, b}}, {{-a, b}}); return p; }
    if (IS("channel")) { LAID({{-a, -b}}, {{a, -b}}, {{a, b}}, {{a - t, b}}, {{a - t, -b + t}}, {{-a + t, -b + t}}, {{-a + t, b}}, {{-a, b}}); return p; }
    if (IS("tee")) { LAID({{-t / 2., -b}}, {{t / 2., -b}}, {{t / 2., b - t}}, {{a, b - t}}, {{a, b}}, {{-a, b}}, {{-a, b - t}}, {{-t / 2., b - t}}); return p; }
    if (IS("i_beam")) { LAID({{-a, -b}}, {{a, -b}}, {{a, -b + t}}, {{t / 2., -b + t}}, {{t / 2., b - t}}, {{a, b - t}}, {{a, b}}, {{-a, b}}, {{-a, b - t}}, {{-t / 2., b - t}}, {{-t / 2., -b + t}}, {{-a, -b + t}}); return p; }
    if (IS("rail")) {
        // A hand rail: a flat foot, hollows for the fingers, a round top.
        LAID({{-a * 0.55, -b}}, {{a * 0.55, -b}}, {{a * 0.55, -b * 0.55}});
        ROUND(a * 0.62, -b * 0.18, a * 0.2, b * 0.28, 250., 180., q);
        ROUND(0., b * 0.12, a, b * 0.88, 0., 180., q * 4);
        ROUND(-a * 0.62, -b * 0.18, a * 0.2, b * 0.28, 0., -70., q);
        PUT(-a * 0.55, -b * 0.55);
        return p;
    }
    if (IS("gutter")) { size_t n = seg > 6 ? seg : 6; ROUND(0., b, a, h, 180., 360., n); ROUND(0., b, a * 0.88, h * 0.88, 360., 180., n); return p; }
    if (IS("ogee")) {
        LAID({{1., 0.}}, {{1., 0.14}});
        for (size_t i = 0; i <= q * 2; i++) { double u = (double)i / (double)(q * 2); PUT(0.94 - 0.74 * (u - sin(TAU * u) / TAU * 0.9), 0.18 + 0.68 * u); }
        LAID({{0.2, 0.9}}, {{0.13, 0.9}}, {{0.13, 1.}});
    } else if (IS("cove")) { LAID({{1., 0.}}, {{1., 0.12}}); ROUND(1., 1. - 0.12, 0.84, 0.76, 270., 180., q * 2); PUT(0.16, 1.); }
    else if (IS("ovolo")) { LAID({{1., 0.}}, {{1., 0.12}}); ROUND(0.12, 0.16, 0.8, 0.72, 0., 90., q * 2); PUT(0.12, 1.); }
    else if (IS("bead")) ROUND(0., 0.5, 1., 0.5, -90., 90., q * 4);
    else if (IS("step")) LAID({{1., 0.}}, {{1., 0.34}}, {{0.66, 0.34}}, {{0.66, 0.67}}, {{0.33, 0.67}}, {{0.33, 1.}});
    else if (IS("skirting")) {
        LAID({{1., 0.}}, {{1., 0.62}}, {{0.86, 0.64}});
        for (size_t i = 0; i <= q * 2; i++) { double u = (double)i / (double)(q * 2); PUT(0.86 - 0.5 * (u - sin(TAU * u) / TAU), 0.66 + 0.24 * u); }
        ROUND(0.18, 0.95, 0.18, 0.05, -60., 90., q);
    } else if (IS("crown")) {
        LAID({{0.14, 0.}}, {{0.16, 0.08}}, {{0.24, 0.1}});
        for (size_t i = 0; i <= q * 3; i++) { double u = (double)i / (double)(q * 3); PUT(0.24 + 0.6 * (u + sin(TAU * u) / TAU * 0.8), 0.14 + 0.66 * u); }
        LAID({{0.88, 0.84}}, {{1., 0.84}}, {{1., 1.}});
    } else if (IS("architrave")) {
        LAID({{0.55, 0.}}, {{0.55, 0.3}}, {{0.68, 0.33}}, {{0.68, 0.62}}, {{0.8, 0.65}});
        ROUND(0.8, 0.78, 0.2, 0.1, -90., 90., q * 2);
        LAID({{0.8, 0.9}}, {{0.7, 0.92}}, {{0.7, 1.}});
    } else return p;
    return moulding(m, &p, w, h);
}

// ---- gears and gratings
static double involute(double base, double r) { double c = acos(within(base / r, -1., 1.)); return tan(c) - c; }
D2s line_gear(Mem *m, uint32_t teeth, double module, bool inside) {
    double n = teeth > 4 ? teeth : 4, pitch = n * module / 2., base = pitch * cos(radians(20.)), top = inside ? pitch + 1.2 * module : pitch + module, foot = inside ? pitch - module : pitch - 1.25 * module;
    double half = 1.57079632679489661923132169163975144 / n + involute(base, pitch), start = most(foot, base), one[7][2]; size_t k = 0; D2s o = {0};
    if (foot < base) { one[k][0] = foot; one[k++][1] = half * 1.02; }
    for (int i = 0; i <= 5; i++) { double r = start + (top - start) * i / 5.; one[k][0] = r; one[k++][1] = most(half - involute(base, r), 0.12 / n); }
    for (size_t t = 0; t < place(n); t++) {
        double mid = TAU * (double)t / n;
        for (size_t i = 0; i < 2 * k; i++) { const double *q = one[i < k ? i : 2 * k - 1 - i]; double a = i < k ? mid - q[1] : mid + q[1]; PUSH(m, o, (D2){{q[0] * cos(a), q[0] * sin(a)}}); }
    }
    return o;
}
static D2s ring(Mem *m, double cx, double cy, double r, size_t n, double from) {
    D2s o = {0};
    for (size_t i = 0; i < n; i++) { double a = radians(from + 360. * (double)i / (double)n); PUSH(m, o, (D2){{cx + r * cos(a), cy + r * sin(a)}}); }
    return o;
}
static bool fits(const D2s *p, double w, double h) { for (size_t i = 0; i < p->n; i++) if (!(fabs(p->p[i].c[0]) <= w + 1e-9 && fabs(p->p[i].c[1]) <= h + 1e-9)) return false; return true; }
LineLoops line_holes(Mem *m, const char *how, double w, double h, double cell, double wall, double rim) {
    LineLoops o = {0}; double iw = w / 2. - rim, ih = h / 2. - rim; bool hex = (!strcmp(how, "hex"));
    if (hex || (!strcmp(how, "round"))) {
        double dy = cell * 0.8660254, r = hex ? (cell - wall) / 2. / 0.8660254 : (cell - wall) / 2.; int64_t nx = whole(ceil(iw / cell)) + 1, ny = whole(ceil(ih / dy)) + 1;
        for (int64_t j = -ny; j <= ny; j++) for (int64_t i = -nx; i <= nx; i++) {
            D2s p = ring(m, ((double)i + (j % 2 ? 0.5 : 0.)) * cell, (double)j * dy, r, hex ? 6 : 16, hex ? 30. : 0.);
            if (fits(&p, iw, ih)) PUSH(m, o, p);
        }
    } else if ((!strcmp(how, "slots"))) {
        int64_t n = whole(most(floor((2. * ih + wall) / cell), 1.)); double t = (cell - wall) / 2.;
        for (int64_t j = 0; j < n; j++) {
            double y = ((double)j - (double)(n - 1) / 2.) * cell; D2s p = {0};
            for (int i = 0; i <= 6; i++) { double a = radians(-90. + 30. * i); PUT(iw - t + t * cos(a), y + t * sin(a)); }
            for (int i = 0; i <= 6; i++) { double a = radians(90. + 30. * i); PUT(-iw + t + t * cos(a), y + t * sin(a)); }
            PUSH(m, o, p);
        }
    } else {
        // Squares along the sides, or on their points.
        const double R2 = 1.41421356237309504880168872420969808; bool point = (!strcmp(how, "diamond")); double r = (cell - wall) / 2. * R2, step = point ? cell * R2 : cell;
        if (point) {
            int64_t nx = whole(ceil(iw / step)) * 2 + 2, ny = whole(ceil(ih / step)) * 2 + 2;
            for (int64_t j = -ny; j <= ny; j++) for (int64_t i = -nx; i <= nx; i++) if ((i + j) % 2 == 0) {
                D2s p = ring(m, (double)i * step / 2., (double)j * step / 2., r, 4, 0.);
                if (fits(&p, iw, ih)) PUSH(m, o, p);
            }
        } else {
            int64_t nx = whole(most(floor((2. * iw + wall) / step), 1.)), ny = whole(most(floor((2. * ih + wall) / step), 1.));
            for (int64_t j = 0; j < ny; j++) for (int64_t i = 0; i < nx; i++) PUSH(m, o, ring(m, ((double)i - (double)(nx - 1) / 2.) * step, ((double)j - (double)(ny - 1) / 2.) * step, r, 4, 45.));
        }
    }
    return o;
}
