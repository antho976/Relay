// Lines, frames along them, and what runs along a line: a section swept, rope, plaits, chain, screw threads. src/model/curve.rs in C.
#include "model/in.h"

D3 frame_turned(D3 v, D3 k, double a) {
    double s = sin(a), c = cos(a);
    return dadd(dadd(dmul(v, c), dmul(dcross(k, v), s)), dmul(k, ddot(k, v) * (1. - c)));
}
D3 frame_upright(D3 t) {
    D3 up = fabs(t.c[2]) < 0.92 ? d3(0., 0., 1.) : d3(0., 1., 0.);
    return dway(dsub(up, dmul(t, ddot(up, t))));
}

// ---- lines
D3s curve_clean(Mem *mem, D3s p) {
    D3s out = {0};
    for (size_t i = 0; i < p.n; i++) { D3 q = AT(p, i); if (!out.n || dlen(dsub(q, AT(out, out.n - 1))) > 1e-7) PUSH(mem, out, q); }
    return out;
}
double curve_long(D3s p, bool closed) {
    double open = -0.;
    for (size_t i = 1; i < p.n; i++) open += dlen(dsub(AT(p, i), AT(p, i - 1)));
    return closed && p.n > 1 ? open + dlen(dsub(AT(p, 0), AT(p, p.n - 1))) : open;
}
D3s curve_even(Mem *mem, D3s of, size_t n, bool closed) {
    D3s p = curve_clean(mem, of), out = {0};
    if (p.n < 2 || n == 0) return p;
    if (closed) { D3 first = AT(p, 0); PUSH(mem, p, first); }
    Reals runs = {0};
    PUSH(mem, runs, 0.);
    for (size_t i = 1; i < p.n; i++) { double r = AT(runs, i - 1) + dlen(dsub(AT(p, i), AT(p, i - 1))); PUSH(mem, runs, r); }
    double total = AT(runs, runs.n - 1);
    size_t k = 0, many = closed ? n : n + 1;
    SIZED(mem, out, many);
    for (size_t i = 0; i < many; i++) {
        double s = total * (double)i / (double)n;
        while (k + 2 < runs.n && AT(runs, k + 1) < s) k++;
        AT(out, i) = dbetween(AT(p, k), AT(p, k + 1), within((s - AT(runs, k)) / most(AT(runs, k + 1) - AT(runs, k), 1e-300), 0., 1.));
    }
    return out;
}
D3s curve_spline(Mem *mem, D3s of, bool closed, size_t each) {
    D3s p = curve_clean(mem, of), out = {0};
    size_t n = p.n;
    if (n < 3 || each < 2) return p;
    for (size_t i = 0; i < (closed ? n : n - 1); i++) {
        D3 q[4];
        for (size_t k = 0; k < 4; k++) {             // the point before, this one and the two after
            size_t at = i + k;                       // one more than which
            if (closed) q[k] = AT(p, (at + n - 1) % n);
            else if (at == 0) q[k] = dadd(AT(p, 0), dsub(AT(p, 0), AT(p, 1)));      // past an end the line goes on as it came
            else if (at > n) q[k] = dadd(AT(p, n - 1), dsub(AT(p, n - 1), AT(p, n - 2)));
            else q[k] = AT(p, at - 1);
        }
        double t[4] = {0.};
        for (int k = 1; k < 4; k++) t[k] = t[k - 1] + most(sqrt(dlen(dsub(q[k], q[k - 1]))), 1e-9);
        for (size_t j = 0; j < each; j++) {
            double x = t[1] + (t[2] - t[1]) * (double)j / (double)each;
#define ON(a, b, ta, tb) dbetween(a, b, (x - (ta)) / ((tb) - (ta)))
            D3 a1 = ON(q[0], q[1], t[0], t[1]), a2 = ON(q[1], q[2], t[1], t[2]), a3 = ON(q[2], q[3], t[2], t[3]);
            D3 b1 = ON(a1, a2, t[0], t[2]), b2 = ON(a2, a3, t[1], t[3]), at = ON(b1, b2, t[1], t[2]);
#undef ON
            PUSH(mem, out, at);
        }
    }
    if (!closed) PUSH(mem, out, AT(p, n - 1));
    return out;
}
D2s curve_eased(Mem *mem, D2s p, double sharp) {
    // What nobody sees as a corner, degrees; how much of the outline's size an arc may take off; what no picture shows, metres.
    const double FINE = 9., OFF = 0.012, SEEN = 0.00025;
    D2s out = {0};
    if (p.n < 3) { for (size_t i = 0; i < p.n; i++) PUSH(mem, out, AT(p, i)); return out; }
    double lo[2] = {1.7976931348623157e308, 1.7976931348623157e308}, hi[2] = {-1.7976931348623157e308, -1.7976931348623157e308};
    for (size_t i = 0; i < p.n; i++) for (int k = 0; k < 2; k++) { lo[k] = least(lo[k], AT(p, i).c[k]); hi[k] = most(hi[k], AT(p, i).c[k]); }
    double size = hypot(hi[0] - lo[0], hi[1] - lo[1]);
    PUSH(mem, out, AT(p, 0));
    for (size_t i = 1; i + 1 < p.n; i++) {
        D2 a = AT(p, i - 1), b = AT(p, i), c = AT(p, i + 1), u = d2(b.c[0] - a.c[0], b.c[1] - a.c[1]), v = d2(c.c[0] - b.c[0], c.c[1] - b.c[1]);
        double l = hypot(u.c[0], u.c[1]), m = hypot(v.c[0], v.c[1]), turn = atan2(u.c[0] * v.c[1] - u.c[1] * v.c[0], u.c[0] * v.c[0] + u.c[1] * v.c[1]), by = degrees(fabs(turn));
        if (least(l, m) < 1e-7 || !(FINE <= by && by <= sharp)) { PUSH(mem, out, b); continue; }
        double t = least(least(l, m) * 0.5, size * OFF / tan(fabs(turn) / 4.));
        if (t * tan(fabs(turn) / 4.) < SEEN) { PUSH(mem, out, b); continue; }
        double r = t / tan(fabs(turn) / 2.), s = copysign(1., turn);
        // From where the arc begins, by how far round it is.
        D2 d = d2(u.c[0] / l, u.c[1] / l), n = d2(-u.c[1] / l * s, u.c[0] / l * s), from = d2(b.c[0] - d.c[0] * t, b.c[1] - d.c[1] * t);
        size_t steps = upper_n(place(ceil(by / FINE)), 2);
        for (size_t j = 0; j <= steps; j++) {
            double w = fabs(turn) * (double)j / (double)steps, sn = sin(w), cs = cos(w);
            D2 q = d2(from.c[0] + (d.c[0] * sn + n.c[0] * (1. - cs)) * r, from.c[1] + (d.c[1] * sn + n.c[1] * (1. - cs)) * r), o = AT(out, out.n - 1);
            if (hypot(o.c[0] - q.c[0], o.c[1] - q.c[1]) > 1e-7) PUSH(mem, out, d2(most(q.c[0], 0.), q.c[1]));
        }
    }
    PUSH(mem, out, AT(p, p.n - 1));
    return out;
}
D3s curve_fair(Mem *mem, D3s of, bool closed, size_t each) {
    D3s p = curve_clean(mem, of), q = {0}, bend = {0}, out = {0};
    if (closed && p.n > 2 && dlen(dsub(AT(p, 0), AT(p, p.n - 1))) <= 1e-7) p.n--;
    size_t n = p.n;
    if (n < 3 || each < 2) return p;
    // A closed one is a long one that goes round and round: far from its ends no end is felt.
    size_t past = closed ? 16 : 0;
    if (closed) for (size_t i = 0; i < n + 2 * past + 1; i++) { D3 a = AT(p, (i + past * n - past) % n); PUSH(mem, q, a); }
    else q = p;
    size_t m = q.n;
    Reals h = {0}, over = {0};
    for (size_t i = 1; i < m; i++) PUSH(mem, h, dlen(dsub(AT(q, i), AT(q, i - 1))));
    for (size_t i = 0; i < m; i++) { PUSH(mem, over, 0.); PUSH(mem, bend, d3(0., 0., 0.)); }
    // The second derivative at each point, none at the ends: three to a row, solved down and up again.
    for (size_t i = 1; i + 1 < m; i++) {
        double a = AT(h, i - 1), b = AT(h, i);
        D3 want = dmul(dsub(dmul(dsub(AT(q, i + 1), AT(q, i)), 1. / b), dmul(dsub(AT(q, i), AT(q, i - 1)), 1. / a)), 6.);
        double d = 2. * (a + b) - a * AT(over, i - 1);
        AT(over, i) = b / d;
        AT(bend, i) = dmul(dsub(want, dmul(AT(bend, i - 1), a)), 1. / d);
    }
    for (size_t i = m - 2; i >= 1; i--) AT(bend, i) = dsub(AT(bend, i), dmul(AT(bend, i + 1), AT(over, i)));
    for (size_t i = past; i < past + (closed ? n : n - 1); i++) for (size_t j = 0; j < each; j++) {
        double b = (double)j / (double)each, a = 1. - b, k = AT(h, i) * AT(h, i) / 6.;
        D3 at = dadd(dbetween(AT(q, i), AT(q, i + 1), b), dadd(dmul(AT(bend, i), (a * a * a - a) * k), dmul(AT(bend, i + 1), (b * b * b - b) * k)));
        PUSH(mem, out, at);
    }
    if (!closed) PUSH(mem, out, AT(p, n - 1));
    return out;
}
/// As the library of the Rust (1.100) has it, which does not ask that of C.
static double atanh_(double x) { return 0.5 * log1p(2. * x / (1. - x)); }
D3s curve_hang(Mem *mem, D3 a, D3 b, double slack, size_t n) {
    D3 d = dsub(b, a);
    double h = hypot(d.c[0], d.c[1]), v = d.c[2], l = dlen(d) * (1. + most(slack, 1e-6));
    D3s fine = {0};
    if (h < dlen(d) * 1e-3) {                        // straight down and up again
        double low = least(a.c[2], b.c[2]) - (l - fabs(v)) / 2.;
        PUSH(mem, fine, a); PUSH(mem, fine, d3(a.c[0], a.c[1], low)); PUSH(mem, fine, b);
        return curve_even(mem, fine, n, false);
    }
    // The curve z = c cosh((x - m) / c) of that length.
    double want = sqrt(l * l - v * v) / h, lo = 1e-6, hi = 60.;
    for (int i = 0; i < 80; i++) { double u = (lo + hi) / 2.; if (sinh(u) / u < want) lo = u; else hi = u; }
    double c = h / (lo + hi), m = h / 2. - c * atanh_(v / l), z0 = c * cosh((0. - m) / c);
    for (size_t i = 0; i <= n * 4; i++) {
        double x = h * (double)i / (double)(n * 4);
        PUSH(mem, fine, d3(a.c[0] + d.c[0] * x / h, a.c[1] + d.c[1] * x / h, a.c[2] + c * cosh((x - m) / c) - z0));
    }
    return curve_even(mem, fine, n, false);
}
D3s curve_helix(Mem *mem, double r, double r2, double turns, double h, size_t each) {
    size_t n = within_n(place(ceil(fabs(turns) * (double)each)), 2, 200000);
    D3s out = {0};
    for (size_t i = 0; i <= n; i++) {
        double t = (double)i / (double)n, a = TAU64 * turns * t, w = r + (r2 - r) * t;
        PUSH(mem, out, d3(w * cos(a), w * sin(a), h * t));
    }
    return out;
}

// ---- frames
D3 frame_put(const Frame *f, double x, double y) {
    D3 s = dadd(dmul(f->x, x), dmul(f->y, y));
    return dadd(f->at, dadd(s, dmul(f->bend, ddot(s, f->bend) * (f->much - 1.))));
}
static D3 squared(D3 y, D3 t) { D3 s = dsub(y, dmul(t, ddot(y, t))); return dlen(s) > 1e-6 ? dway(s) : frame_upright(t); }
/// Wang's double reflection: what was up at `last` is this at a place `at` on, going `t`: no turn of its own.
static D3 carried(const Frame *last, D3 at, D3 t) {
    D3 v = dsub(at, last->at);
    double c = most(ddot(v, v), 1e-300);
    D3 y = dsub(last->y, dmul(v, 2. / c * ddot(v, last->y))), w = dsub(last->t, dmul(v, 2. / c * ddot(v, last->t))), u = dsub(t, w);
    c = ddot(u, u);
    return squared(c > 1e-18 ? dsub(y, dmul(u, 2. / c * ddot(u, y))) : y, t);
}
/// How near straight up a way is, by its z, for it not to say what is up beside it.
#define STEEP 0.8
Frames curve_frames(Mem *mem, D3s of, bool closed, const D3 *up) {
    D3s p = curve_clean(mem, of);
    size_t n = p.n;
    Frames out = {0};
    if (n < 2) return out;
    double run = 0.;
    for (size_t i = 0; i < n; i++) {
        size_t s[2] = {closed ? (i + n - 1) % n : i ? i - 1 : 0, closed ? i : lower_n(i, n - 2)};
        D3 a = dway(dsub(AT(p, (s[0] + 1) % n), AT(p, s[0]))), b = dway(dsub(AT(p, (s[1] + 1) % n), AT(p, s[1]))), at = AT(p, i);
        D3 t = dlen(dadd(a, b)) > 1e-6 ? dway(dadd(a, b)) : b;
        D3 y = up ? squared(*up, t) : i == 0 ? frame_upright(t) : carried(&AT(out, i - 1), at, t);
        if (i > 0) run += dlen(dsub(at, AT(p, i - 1)));
        double half = within(ddot(a, t), 0.3, 1.);
        PUSH(mem, out, (Frame){at, t, dcross(t, y), y, run, half < 0.999999 ? squared(dsub(b, a), t) : d3(0., 0., 0.), 1. / half});
    }
    if (closed && !up && n > 2) {
        // What it has turned by once round is taken back a little at each step.
        Frame f = AT(out, 0), l = AT(out, n - 1);
        D3 y = carried(&l, f.at, f.t);
        double off = atan2(ddot(dcross(f.y, y), f.t), ddot(f.y, y)), all = most(curve_long(p, true), 1e-300);
        for (size_t i = 0; i < n; i++) { Frame *g = &AT(out, i); double a = -off * g->run / all; g->x = frame_turned(g->x, g->t, a); g->y = frame_turned(g->y, g->t, a); }
    }
    // A line that starts straight up says nothing of what is up along it: a strap over a box stood on its edge for the hair by which
    // its first step leaned. Up is then up where the line runs most level.
    if (!up && fabs(AT(out, 0).t.c[2]) > STEEP) {
        Frame level = AT(out, 0);
        uint64_t best = rising(fabs(level.t.c[2]) + level.run * 1e-9);
        for (size_t i = 1; i < n; i++) { Frame g = AT(out, i); uint64_t k = rising(fabs(g.t.c[2]) + g.run * 1e-9); if (k < best) { best = k; level = g; } }
        if (fabs(level.t.c[2]) < STEEP) {
            D3 y = squared(d3(0., 0., 1.), level.t);
            double off = atan2(ddot(dcross(level.y, y), level.t), ddot(level.y, y));
            for (size_t i = 0; i < n; i++) { Frame *g = &AT(out, i); g->x = frame_turned(g->x, g->t, off); g->y = frame_turned(g->y, g->t, off); }
        }
    }
    return out;
}

// ---- sections. Bars are round their middle; mouldings have their back on the line and stand out to its left, which is into a room
//      drawn counter-clockwise.
const char *const CURVE_SECTIONS[21] = {"round", "square", "diamond", "hexagon", "half_round", "angle", "channel", "tee", "i_beam", "rail", "blade", "strap", "ogee", "cove", "ovolo", "bead", "skirting", "crown", "architrave", "step", "gutter"};
/// `many` of the n + 1 points of an arc from one angle to another, in degrees.
static void arc(Mem *mem, D2s *out, double cx, double cy, double rx, double ry, double from, double to, size_t n, size_t many) {
    for (size_t i = 0; i < many; i++) { double t = turned_deg64(from + (to - from) * (double)i / (double)n); PUSH(mem, *out, d2(cx + rx * cos(t), cy + ry * sin(t))); }
}
#define ARC(cx, cy, rx, ry, from, to, n) arc(mem, &p, cx, cy, rx, ry, from, to, n, (n) + 1)
#define POINTS(...) do { const D2 pts_[] = {__VA_ARGS__}; for (size_t i_ = 0; i_ < sizeof pts_ / sizeof *pts_; i_++) PUSH(mem, p, pts_[i_]); } while (0)
#define P(x, y) {{x, y}}
/// A moulding, drawn up from the foot by how far it stands out, turned over to the left.
static D2s moulding(Mem *mem, D2s of, double w, double h) {
    D2s p = {0}, out = {0};
    PUSH(mem, p, d2(0., 0.));
    for (size_t i = 0; i <= of.n; i++) {
        D2 a = i < of.n ? d2(-AT(of, i).c[0] * w, AT(of, i).c[1] * h) : d2(0., h), b = AT(p, p.n - 1);
        if (!(fabs(a.c[0] - b.c[0]) + fabs(a.c[1] - b.c[1]) < 1e-9)) PUSH(mem, p, a);
    }
    for (size_t i = p.n; i-- > 0;) PUSH(mem, out, AT(p, i));
    return out;
}
D2s curve_section(Mem *mem, const char *name, double w, double h, size_t seg) {
    double a = w / 2., b = h / 2., t = least(w, h) * 0.16;
    size_t q = upper_n(seg / 4, 2);
    D2s p = {0};
#define IS(word) (!strcmp(name, word))
    if (IS("round")) arc(mem, &p, 0., 0., a, b, 0., 360., upper_n(seg, 3), upper_n(seg, 3));
    else if (IS("square")) POINTS(P(-a, -b), P(a, -b), P(a, b), P(-a, b));
    else if (IS("strap")) { double c = least(b * 0.7, a * 0.2); POINTS(P(-a + c, -b), P(a - c, -b), P(a, -b + c), P(a, b - c), P(a - c, b), P(-a + c, b), P(-a, b - c), P(-a, -b + c)); }
    else if (IS("diamond")) POINTS(P(0., -b), P(a, 0.), P(0., b), P(-a, 0.));
    else if (IS("hexagon")) arc(mem, &p, 0., 0., a, b, 0., 360., 6, 6);
    else if (IS("half_round")) ARC(0., -b, a, h, 0., 180., upper_n(seg, 4));
    else if (IS("blade")) POINTS(P(-a, 0.), P(-a * 0.55, -b * 0.82), P(-a * 0.16, -b), P(-a * 0.1, -b * 0.55), P(a * 0.1, -b * 0.55), P(a * 0.16, -b), P(a * 0.55, -b * 0.82), P(a, 0.), P(a * 0.55, b * 0.82), P(a * 0.16, b), P(a * 0.1, b * 0.55), P(-a * 0.1, b * 0.55), P(-a * 0.16, b), P(-a * 0.55, b * 0.82));
    else if (IS("angle")) POINTS(P(-a, -b), P(a, -b), P(a, -b + t), P(-a + t, -b + t), P(-a + t, b), P(-a, b));
    else if (IS("channel")) POINTS(P(-a, -b), P(a, -b), P(a, b), P(a - t, b), P(a - t, -b + t), P(-a + t, -b + t), P(-a + t, b), P(-a, b));
    else if (IS("tee")) POINTS(P(-t / 2., -b), P(t / 2., -b), P(t / 2., b - t), P(a, b - t), P(a, b), P(-a, b), P(-a, b - t), P(-t / 2., b - t));
    else if (IS("i_beam")) POINTS(P(-a, -b), P(a, -b), P(a, -b + t), P(t / 2., -b + t), P(t / 2., b - t), P(a, b - t), P(a, b), P(-a, b), P(-a, b - t), P(-t / 2., b - t), P(-t / 2., -b + t), P(-a, -b + t));
    else if (IS("rail")) {                           // a hand rail: a flat foot, hollows for the fingers, a round top
        POINTS(P(-a * 0.55, -b), P(a * 0.55, -b), P(a * 0.55, -b * 0.55));
        ARC(a * 0.62, -b * 0.18, a * 0.2, b * 0.28, 250., 180., q);
        ARC(0., b * 0.12, a, b * 0.88, 0., 180., q * 4);
        ARC(-a * 0.62, -b * 0.18, a * 0.2, b * 0.28, 0., -70., q);
        POINTS(P(-a * 0.55, -b * 0.55));
    }
    else if (IS("gutter")) { ARC(0., b, a, h, 180., 360., upper_n(seg, 6)); ARC(0., b, a * 0.88, h * 0.88, 360., 180., upper_n(seg, 6)); }
    else {
        if (IS("ogee")) {
            POINTS(P(1., 0.), P(1., 0.14));
            for (size_t i = 0; i <= q * 2; i++) { double u = (double)i / (double)(q * 2); PUSH(mem, p, d2(0.94 - 0.74 * (u - sin(TAU64 * u) / TAU64 * 0.9), 0.18 + 0.68 * u)); }
            POINTS(P(0.2, 0.9), P(0.13, 0.9), P(0.13, 1.));
        }
        else if (IS("cove")) { POINTS(P(1., 0.), P(1., 0.12)); ARC(1., 1. - 0.12, 0.84, 0.76, 270., 180., q * 2); POINTS(P(0.16, 1.)); }
        else if (IS("ovolo")) { POINTS(P(1., 0.), P(1., 0.12)); ARC(0.12, 0.16, 0.8, 0.72, 0., 90., q * 2); POINTS(P(0.12, 1.)); }
        else if (IS("bead")) ARC(0., 0.5, 1., 0.5, -90., 90., q * 4);
        else if (IS("step")) POINTS(P(1., 0.), P(1., 0.34), P(0.66, 0.34), P(0.66, 0.67), P(0.33, 0.67), P(0.33, 1.));
        else if (IS("skirting")) {
            POINTS(P(1., 0.), P(1., 0.62), P(0.86, 0.64));
            for (size_t i = 0; i <= q * 2; i++) { double u = (double)i / (double)(q * 2); PUSH(mem, p, d2(0.86 - 0.5 * (u - sin(TAU64 * u) / TAU64), 0.66 + 0.24 * u)); }
            ARC(0.18, 0.95, 0.18, 0.05, -60., 90., q);
        }
        else if (IS("crown")) {
            POINTS(P(0.14, 0.), P(0.16, 0.08), P(0.24, 0.1));
            for (size_t i = 0; i <= q * 3; i++) { double u = (double)i / (double)(q * 3); PUSH(mem, p, d2(0.24 + 0.6 * (u + sin(TAU64 * u) / TAU64 * 0.8), 0.14 + 0.66 * u)); }
            POINTS(P(0.88, 0.84), P(1., 0.84), P(1., 1.));
        }
        else if (IS("architrave")) {
            POINTS(P(0.55, 0.), P(0.55, 0.3), P(0.68, 0.33), P(0.68, 0.62), P(0.8, 0.65));
            ARC(0.8, 0.78, 0.2, 0.1, -90., 90., q * 2);
            POINTS(P(0.8, 0.9), P(0.7, 0.92), P(0.7, 1.));
        }
        else return p;
        return moulding(mem, p, w, h);
    }
#undef IS
    return p;
}

// ---- a section run along a line
static size_t pick(size_t i, size_t n, size_t frames) { return n == frames ? i : n > 1 ? i * (n - 1) / upper_n(frames - 1, 1) : 0; }
Why curve_sweep(Mem *mem, const Sweep *s, Mesh *out) {
    Frames f = curve_frames(mem, s->path, s->closed, s->has_up ? &s->up : NULL);
    if (f.n < 2) return "sweep() needs a path of two points or more that differ";
    if (!s->sections.n || !AT(s->sections, 0).n) return "sweep() needs a section of one point or more";
    D2s sec = AT(s->sections, 0);
    LIST(V3s, Loops3);
    Loops3 rings = {0};
    size_t wide_ = 0;
    for (size_t i = 0; i < f.n; i++) {
        Frame at = AT(f, i);
        D2s own = AT(s->sections, pick(i, s->sections.n, f.n));
        if (own.n != sec.n) return "sweep() needs sections of as many points each";
        D2 size = s->scale.n ? AT(s->scale, pick(i, s->scale.n, f.n)) : d2(1., 1.);
        V3s r = {0};
        if (most(fabs(size.c[0]), fabs(size.c[1])) < 1e-5) PUSH(mem, r, small(at.at));
        else {
            double turn = turned_deg64(s->twist.n ? AT(s->twist, pick(i, s->twist.n, f.n)) : 0.), sn = sin(turn), cs = cos(turn);
            for (size_t j = 0; j < own.n; j++) { double x = AT(own, j).c[0] * size.c[0], y = AT(own, j).c[1] * size.c[1]; PUSH(mem, r, small(frame_put(&at, x * cs - y * sn, x * sn + y * cs))); }
        }
        wide_ = upper_n(wide_, r.n);
        PUSH(mem, rings, r);
    }
    Floats us = {0}, vs = {0};
    double mean = -0., round = 0.;
    for (size_t i = 0; i < s->scale.n; i++) mean += (fabs(AT(s->scale, i).c[0]) + fabs(AT(s->scale, i).c[1])) / 2.;
    mean /= (double)upper_n(s->scale.n, 1);
    if (!s->scale.n) mean = 1.;
    PUSH(mem, vs, (float)(round * mean));
    for (size_t i = 0; i < sec.n; i++) { D2 a = AT(sec, i), b = AT(sec, (i + 1) % sec.n); round = round + hypot(a.c[0] - b.c[0], a.c[1] - b.c[1]); PUSH(mem, vs, (float)(round * mean)); }
    for (size_t i = 0; i < f.n; i++) PUSH(mem, us, (float)AT(f, i).run);
    if (s->closed) PUSH(mem, us, (float)curve_long(s->path, true));
    Skin k = {0};
    skin_rings(mem, &k, rings.p, rings.n, us, vs, s->closed);
    if (!s->closed) {
        if (s->cap[0]) skin_cap(mem, &k, AT(rings, 0), sec, false);
        if (s->cap[1]) skin_cap(mem, &k, AT(rings, rings.n - 1), AT(s->sections, s->sections.n - 1), true);
    }
    *out = skin_mesh(mem, &k);
    return NULL;
}

void curve_bar(Mem *mem, Skin *k, const Bar *f, const double *r, size_t n, size_t seg, Floats us, float v0, bool caps, bool closed) {
    V3s *rings = NULL;
    size_t cap = 0;
    rings = mem_grow(mem, rings, &cap, n, sizeof *rings);
    double mid = -0.;
    for (size_t i = 0; i < n; i++) {
        V3s l = {0};
        SIZED(mem, l, seg);
        for (size_t j = 0; j < seg; j++) { double a = TAU64 * (double)j / (double)seg, s = sin(a), c = cos(a); AT(l, j) = small(dadd(f[i].at, dadd(dmul(f[i].x, c * r[i]), dmul(f[i].y, s * r[i])))); }
        rings[i] = l;
        mid += r[i];
    }
    mid /= (double)upper_n(n, 1);
    Floats vs = {0};
    for (size_t j = 0; j <= seg; j++) PUSH(mem, vs, v0 + (float)(TAU64 * mid * (double)j / (double)seg));
    bool was = k->soft;
    k->soft = true;
    skin_rings(mem, k, rings, n, us, vs, closed);
    k->soft = was;
    if (caps && !closed) {
        D2s flat = {0};
        for (size_t j = 0; j < seg; j++) { double a = TAU64 * (double)j / (double)seg; PUSH(mem, flat, d2(cos(a) * mid, sin(a) * mid)); }
        skin_cap(mem, k, rings[0], flat, false);
        skin_cap(mem, k, rings[n - 1], flat, true);
    }
}

// ---- rope
Why curve_rope(Mem *mem, const Rope *s, Mesh *out) {
    double whole_ = curve_long(curve_clean(mem, s->path), s->closed);
    if (whole_ < s->r * 0.1) return "the rope's path has no length";
    size_t n = upper_n(s->strands, 2), half = n / 2;
    double per = s->how == ROPE_LAID ? 14. : s->how == ROPE_FLAT ? 18. : (double)(6 * upper_n(n / 2, 2));
    // A strand's own thickness, and how far from the middle it runs.
    bool core = s->how == ROPE_LAID && n >= 6;
    double round_ = (double)(core ? n - 1 : n), rs, rc;
    if (s->how == ROPE_LAID) { double x = sin(PI64 / round_), r = s->r * x / (1. + x); rs = r * 1.06; rc = s->r - r; }
    else if (s->how == ROPE_FLAT) rs = rc = s->r * 0.5;
    else { double r = s->r * sin(PI64 / (double)upper_n(half, 2)) * 0.62; rs = least(r, s->r * 0.36); rc = s->r - rs * 1.6; }
    uint32_t seg = s->seg;
    if (!seg && s->how == ROPE_LAID) {
        // By how thick it is: its outline nowhere farther from round than .3 mm, half a pixel of a screen at half a metre; of a long one, seen whole, .6. Each strand that
        // comes round has the same rings as the one before it: with eight for three of them every bump was cut otherwise, and it looked hewn.
        const double bumps = round_ <= 6. ? round_ : 3.;
        for (int i = 0; i < 2; i++) {
            const double off = i ? .0006 : .0003;
            seg = (uint32_t)within(ceil(PI64 / acos(1. - least(off / rs, .6))), 7., i ? 7. : 10.);      // with fewer a side turns by 60 degrees and more to the next, and shaded round it smears
            per = bumps * most(ceil(within(PI64 / acos(1. - least(off / s->r, .6)), i ? 9. : 12., i ? 9. : 18.) / bumps - 1e-6), 2.);
            if (whole_ / s->pitch * per * (double)((uint32_t)n * seg * 2) < 9000.) break;
        }
    } else if (!seg) {                               // a long one is seen whole, so its strands are plainer
        static const struct { double k; uint32_t seg; } HOW[3] = {{1., 8}, {0.72, 7}, {0.5, 7}};
        int i = 0;
        while (i < 2 && !(whole_ / s->pitch * (per * HOW[i].k) * (double)((uint32_t)n * HOW[i].seg * 2) < 9000.)) i++;
        per *= HOW[i].k;
        seg = HOW[i].seg;
    }
    double turns = s->closed ? most(round(whole_ / s->pitch), 1.) : whole_ / s->pitch, asked = most(ceil(turns * per), 4.);
    if (asked * (double)n * (double)seg > 3e6) return solid_why(mem, "a rope %.1f m long and %.1f cm thick has %zu million triangles in strands: make it thicker, or use solid.tube with a picture of rope for what is far", whole_, s->r * 200., place(asked) * n * seg * 2 / 1000000);
    size_t steps = place(asked);
    // Smooth through the corners a path has, then even steps.
    D3s line = curve_even(mem, s->path.n > 2 && s->path.n < 64 ? curve_spline(mem, s->path, s->closed, 12) : s->path, steps, s->closed);
    Frames f = curve_frames(mem, line, s->closed, NULL);
    if (f.n < 2) return "the rope's path has no length";
    double total = most(curve_long(line, s->closed), 1e-9);
    Skin k = {0};
    Floats us = {0};
    for (size_t j = 0; j < f.n; j++) PUSH(mem, us, (float)AT(f, j).run);
    if (s->closed) PUSH(mem, us, (float)total);
    size_t m = f.n;
    D3s mid = {0};
    Bars own = {0};
    Reals thick = {0};
    SIZED(mem, mid, m); SIZED(mem, own, m); SIZED(mem, thick, m);
    FILL(thick, rs);
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < m; j++) {
            const Frame *fr = &AT(f, j);
            double t = turns * fr->run / total, x = 0., y = 0.;
            if (s->how == ROPE_LAID) { if (!(core && i == n - 1)) { double a = TAU64 * (t + (double)i / round_); x = rc * cos(a); y = rc * sin(a); } }
            else if (s->how == ROPE_FLAT) { double a = TAU64 * (t + (double)i / (double)n); x = s->r * 1.05 * sin(a); y = rs * 0.92 * sin(2. * a); }
            else {
                double h = (double)upper_n(half, 1), side = i < half ? 1. : -1., a = TAU64 * (side * t + (double)(i < half ? i : i - half) / h), r = rc + side * rs * 0.62 * cos(PI64 * 2. * t * h);
                x = r * cos(a); y = r * sin(a);
            }
            AT(mid, j) = dadd(fr->at, dadd(dmul(fr->x, x), dmul(fr->y, y)));
        }
        for (size_t j = 0; j < m; j++) {
            D3 a = AT(mid, s->closed ? (j + m - 1) % m : j ? j - 1 : 0), b = AT(mid, s->closed ? (j + 1) % m : lower_n(j + 1, m - 1)), here = AT(mid, j);
            D3 t = dway(dsub(b, a)), off = dsub(here, AT(f, j).at);
            // Flat side to the middle, so that nothing turns by itself. A laid one's strands are round: their sides run along them, for a side that went round the
            // rope with its strand was wrung between two rings as far as it is wide, and folded to a right angle along its diagonal.
            D3 y = s->how == ROPE_LAID || s->how == ROPE_FLAT || dlen(off) < rs * 0.01 ? AT(f, j).y : dway(off);
            y = dway(dsub(y, dmul(t, ddot(y, t))));
            AT(own, j) = (Bar){here, dmul(dcross(t, y), s->how == ROPE_LAID ? 1. : 1.08), y};       // strands press each other flat a little
        }
        curve_bar(mem, &k, own.p, thick.p, m, upper_n(seg, 3), us, (float)i * 0.37f * (float)rs, true, s->closed);
    }
    if (s->bound && !s->closed) {
        double t = s->r * 0.16, thin[20];
        Floats along = {0};
        for (int q = 0; q <= 20; q++) PUSH(mem, along, (float)((double)q / 20. * TAU64 * s->r));
        for (int q = 0; q < 20; q++) thin[q] = t;
        for (int end = 0; end < 2; end++) {
            Frame c = AT(f, end ? f.n - 1 : 0);
            for (int j = 0; j < 8; j++) {
                D3 at = dadd(c.at, dmul(c.t, (end ? -1. : 1.) * (t + (double)j * t * 1.9)));
                Bar ring[20];
                for (int q = 0; q < 20; q++) { double a = TAU64 * (double)q / 20.; D3 o = dadd(dmul(c.x, cos(a)), dmul(c.y, sin(a))); ring[q] = (Bar){dadd(at, dmul(o, s->r * 0.99)), c.t, o}; }
                curve_bar(mem, &k, ring, thin, 20, 6, along, 0.f, false, true);
            }
        }
    }
    *out = skin_mesh(mem, &k);
    return NULL;
}

// ---- chain
/// A link lying along x, flat in xy.
static void link_of(Mem *mem, const Chain *s, Skin *k) {
    double w = s->wire / 2., l = s->link[0] / 2. - w, b = s->link[1] / 2. - w, r = s->how == LINK_SQUARE ? b * 0.35 : least(b, l);
    size_t seg = upper_n(s->seg, 4), bow = upper_n(seg * 3 / 4, 5);
    static const double AT_[4][3] = {{1., 1., 0.}, {-1., 1., 90.}, {-1., -1., 180.}, {1., -1., 270.}};
    D3s p = {0};
    for (int q = 0; q < 4; q++) for (size_t i = 0; i <= bow; i++) {
        double a = turned_deg64(AT_[q][2] + 90. * (double)i / (double)bow);
        PUSH(mem, p, d3(AT_[q][0] * (l - r) + r * cos(a), AT_[q][1] * (b - r) + r * sin(a), 0.));
    }
    p = curve_clean(mem, p);
    while (p.n > 3 && dlen(dsub(AT(p, 0), AT(p, p.n - 1))) < 1e-7) p.n--;
    D3 up = d3(0., 0., 1.);
    Frames f = curve_frames(mem, p, true, &up);
    Bars own = {0};
    Reals thick = {0};
    Floats us = {0};
    for (size_t i = 0; i < f.n; i++) { Frame g = AT(f, i); PUSH(mem, own, (Bar){g.at, g.x, g.y}); PUSH(mem, thick, w); PUSH(mem, us, (float)g.run); }
    PUSH(mem, us, (float)curve_long(p, true));
    if (own.n) curve_bar(mem, k, own.p, thick.p, own.n, seg, us, 0.f, false, true);
    if (s->how == LINK_STUD) {
        Bar g[7];
        double t[7];
        Floats on = {0};
        for (int i = 0; i <= 6; i++) {
            double x = fabs((double)i / 3. - 1.);
            g[i] = (Bar){d3(0., -b + 2. * b * ((double)i / 6.), 0.), d3(1., 0., 0.), d3(0., 0., 1.)};
            t[i] = w * (0.72 + 0.5 * (x * x));
            PUSH(mem, on, (float)(2. * b * (double)i / 6.));
        }
        curve_bar(mem, k, g, t, 7, seg, on, 0.f, true, false);
    }
}
/// The joints lie on the path, each `step` from the last as the crow flies: at most `n` of them after the first; answers how far the
/// last is from the path's end, or -1 where the path is too short for them.
static double march(Mem *mem, D3s all, size_t n, double step, D3s *out) {
    size_t k = 0;
    double t = 0.;
    D3 at = AT(all, 0);
    out->n = 0;
    PUSH(mem, *out, at);
    while (out->n <= n) {
        bool found = false;                          // the next crossing of the ball round the last joint
        while (k + 1 < all.n) {
            D3 a = AT(all, k), b = AT(all, k + 1), d = dsub(b, a), f = dsub(a, at);
            double qa = ddot(d, d), qb = 2. * ddot(f, d), qc = ddot(f, f) - step * step, disc = qb * qb - 4. * qa * qc;
            if (qa > 0. && disc >= 0.) {
                double x = (-qb + sqrt(disc)) / (2. * qa);
                if (x >= t - 1e-12 && x <= 1.) { at = dbetween(a, b, x); t = x; found = true; break; }
            }
            k++;
            t = 0.;
        }
        if (!found) break;
        PUSH(mem, *out, at);
    }
    return out->n <= n ? -1. : dlen(dsub(AT(all, all.n - 1), at)) + 1e-9;
}
typedef struct { D3 at, t, y, z; } Laid;
static V3 laid(void *to, V3 p) { const Laid *l = to; return small(dadd(l->at, dadd(dmul(l->t, (double)p.c[0]), dadd(dmul(l->y, (double)p.c[1]), dmul(l->z, (double)p.c[2]))))); }
Why curve_chain(Mem *mem, const Chain *of, Mesh *out) {
    Chain s = *of;
    D3s line = curve_clean(mem, s.path.n > 2 && s.path.n < 64 ? curve_spline(mem, s.path, s.closed, 12) : s.path), joints = {0}, mids = {0};
    if (!line.n) return "the chain's path is shorter than one link";
    double whole_ = curve_long(line, s.closed);
    // From where one link's inside ends to where the next one's does, with a hair of room.
    double step = s.link[0] - 2. * s.wire * 1.015;
    size_t n = place(most(round(whole_ / step), 1.));
    if (s.closed) n = upper_n(n / 2 * 2, 4);
    if (!s.seg) s.seg = n <= 30 ? 8 : 7;
    if ((double)n * s.seg * s.seg * 6. > 6e6) return solid_why(mem, "a chain of %zu links has too many triangles; use larger links", n);
    // The links are made that hair longer or shorter with which the last joint is at the path's end.
    if (s.closed) { D3 first = AT(line, 0); PUSH(mem, line, first); }
    double lo = step * 0.5, hi = step * 1.6;
    for (int i = 0; i < 40; i++) { double x = (lo + hi) / 2.; if (march(mem, line, n, x, &joints) < 0.) hi = x; else lo = x; }
    double by = lo / step;
    march(mem, line, n, lo, &joints);
    s.wire *= by; s.link[0] *= by; s.link[1] *= by;
    Skin one = {0}, k = {0};
    link_of(mem, &s, &one);
    for (size_t i = 1; i < joints.n; i++) PUSH(mem, mids, dmul(dadd(AT(joints, i - 1), AT(joints, i)), 0.5));
    if (!mids.n) return "the chain's path is shorter than one link";
    Frames f = {0};
    if (mids.n > 1) f = curve_frames(mem, mids, s.closed, NULL);
    else { D3 t = dway(dsub(AT(joints, 1), AT(joints, 0))), y = frame_upright(t); PUSH(mem, f, (Frame){AT(mids, 0), t, dcross(t, y), y, 0., d3(0., 0., 0.), 1.}); }
    for (size_t i = 0; i + 1 < joints.n && i < f.n; i++) {
        Frame g = AT(f, i);
        D3 t = dway(dsub(AT(joints, i + 1), AT(joints, i))), y = dway(dsub(g.y, dmul(t, ddot(g.y, t))));
        y = frame_turned(y, t, turned_deg64(s.turn * (double)i + 45.));
        Laid l = {g.at, t, y, dcross(t, y)};
        skin_copy(mem, &k, &one, laid, &l);
    }
    *out = skin_mesh(mem, &k);
    return NULL;
}

// ---- threads: a screw's along z from 0 to `h`, `r` its outside, or, `inside`, a nut's
Why curve_thread(Mem *mem, const Thread *s, Mesh *out) {
    // Foot, rise, top and fall of one turn, by share of the pitch.
    static const double TURN[4][2] = {{0., 0.}, {0.375, 1.}, {0.5, 1.}, {0.875, 0.}};
    size_t n = upper_n(s->seg, 8);
    double asked = ceil(s->h / s->pitch);
    if (!(asked < 2e7 / 4. / (double)n)) return "a thread of more turns than there is room for";
    int64_t turns = whole(asked) + 1;
    // A row of points from the thread's one end to the other for each place round it; the ends run out.
    Skin k = {0};
    Reals z_ = {0};
    size_t m = 0;
    for (size_t i = 0; i < n; i++) {
        double a = (double)i / (double)n, sn = sin(TAU64 * a), cs = cos(TAU64 * a);
        for (int64_t t = -1; t < turns; t++) for (int q = 0; q < 4; q++) {
            double z = ((double)t + a + TURN[q][0]) * s->pitch, up = TURN[q][1];
            double ends = within(least(z / (s->pitch * 0.9), (s->h - z) / (s->pitch * 0.9)), 0., 1.);
            up = s->inside ? 1. - (1. - up) * ends : up * ends;
            double r = s->r - s->deep + s->deep * up;
            D3 p = d3(r * cs, r * sn, within(z, 0., s->h));
            skin_point(mem, &k, small(p));
            PUSH(mem, z_, p.c[2]);
        }
        if (!i) m = k.p.n;
    }
    if (!m) return "a thread of no length";
    for (size_t i = 0; i < n; i++) {
        size_t i2 = (i + 1) % n;
        for (size_t j = 0; j + 1 < m; j++) {
            uint32_t v[4];
            V2 u[4];
            for (size_t c = 0; c < 4; c++) {
                size_t far = c == 1 || c == 2, row = far ? i2 : i, col = j + (c >= 2), to = far && i2 == 0 ? lower_n(col + 4, m - 1) : col;
                // Rings go up the axis, each a slanted loop: going past the seam the same height is one turn, four points, back.
                size_t at = s->inside ? 3 - c : c;
                v[at] = (uint32_t)(row * m + to);
                u[at] = uv2((float)(TAU64 * s->r * (double)(i + far) / (double)n), (float)AT(z_, row * m + lower_n(col, m - 1)));
            }
            skin_quad(mem, &k, v, u);
        }
    }
    if (!s->inside) for (int up = 0; up < 2; up++) {
        uint32_t c = skin_point(mem, &k, v3(0.f, 0.f, up ? (float)s->h : 0.f));
        for (size_t i = 0; i < n; i++) {
            uint32_t j = up ? (uint32_t)m - 1 : 0, a = (uint32_t)(i * m) + j, b = (uint32_t)((i + 1) % n * m) + j;
            skin_tri(mem, &k, up ? (uint32_t[]){a, b, c} : (uint32_t[]){b, a, c}, (V2[]){uv2(0.f, 0.f), uv2(0.f, 0.f), uv2(0.f, 0.f)});
        }
    }
    Mesh made = skin_mesh(mem, &k);
    *out = mesh_weld(mem, &made, 1e-7f, 1);
    return NULL;
}
