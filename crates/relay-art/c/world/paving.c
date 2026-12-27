// Paving with lines of another stone let into it: a round floor of rings and rays, or squares in squares, with round drains; each stone cut
// to its place, and none quite level any more. The C of src/world/paving.rs.
#include "world/built.h"

/// A stone of any outline, its upper edge taken off; it lies `high` with a little lean of its own.
static void stone(Works *w, size_t part, D2s of, double high, double thick, double bevel, D2 lean) {
    Mem *m = w->m; size_t n = of.n; double area = -0.;
    if (n < 3) return;
    for (size_t i = 0; i < n; i++) { D2 a = of.p[i], b = of.p[(i + 1) % n]; area += a.c[0] * b.c[1] - b.c[0] * a.c[1]; }
    if (fabs(area) < bevel * bevel * 8.) return;
    double s = copysign(1., area); D2 mid; D2s inset = {0}; V3Rows rings = {0}; Floats us = {0}, vs = {0}; bool edge = w->level == 0 && bevel > 1e-5;
    for (int k = 0; k < 2; k++) { double x = -0.; for (size_t i = 0; i < n; i++) x += of.p[i].c[k]; mid.c[k] = x / (double)n; }
    for (size_t i = 0; i < n; i++) {
        D2 q[3] = {of.p[(i + n - 1) % n], of.p[i], of.p[(i + 1) % n]}, p[2];
        for (int e = 0; e < 2; e++) { double x = q[e + 1].c[0] - q[e].c[0], y = q[e + 1].c[1] - q[e].c[1], l = most(hypot(x, y), 1e-9); p[e] = d2(-y / l * s, x / l * s); }
        double x = p[0].c[0] + p[1].c[0], y = p[0].c[1] + p[1].c[1], l = most(hypot(x, y), 0.5), k = least(2. / l, 2.) / l;
        PUSH(m, inset, d2(q[1].c[0] + x * k * bevel, q[1].c[1] + y * k * bevel));
    }
    for (int j = 0; j < 3; j++) {
        if (j == 1 && !edge) continue;
        D2s row = j == 2 && edge ? inset : of; double z = j == 0 ? high - thick : j == 1 ? high - bevel * 0.8 : high; V3s r = v3s_of(m, n);
        for (size_t i = 0; i < n; i++) { D2 p = row.p[i]; r.p[i] = small(d3(p.c[0], p.c[1], z + (p.c[0] - mid.c[0]) * lean.c[0] + (p.c[1] - mid.c[1]) * lean.c[1])); }
        PUSH(m, rings, r);
    }
    PUSH(m, vs, 0.f);
    for (size_t i = 0; i < n; i++) { D2 a = of.p[i], b = of.p[(i + 1) % n]; PUSH(m, vs, vs.p[i] + (float)hypot(b.c[0] - a.c[0], b.c[1] - a.c[1])); }
    PUSH(m, us, 0.f);
    PUSH(m, us, (float)(thick - bevel));
    if (edge) PUSH(m, us, (float)thick);
    Skin *k = mason_part(w, part); size_t from = k->tris.n;
    skin_rings(m, k, rings.p, rings.n, us, vs, false);
    if (edge) for (size_t i = from + 2 * n; i < k->wear.n; i++) k->wear.p[i] = 1.f;
    skin_cap(m, k, rings.p[0], of, false);
    skin_cap(m, k, LAST(rings), edge ? inset : of, true);
    gothic_right(k, from);
    mason_one(w, part);
}
#define LEVEL d2(0., 0.)
static D2 round_at(double r, double a) { return d2(r * cos(a), r * sin(a)); }
static D2s sector(Mem *m, double r0, double r1, double a0, double a1, double fine) {
    size_t n = within_n(many_of(ceil(r1 * (a1 - a0) / fine)), 1, 24); D2s o = {0};
    for (size_t i = 0; i <= n; i++) PUSH(m, o, round_at(r1, a0 + (a1 - a0) * (double)i / (double)n));
    for (size_t i = n + 1; i-- > 0;) if (r0 > 1e-6 || !i) PUSH(m, o, round_at(r0, a0 + (a1 - a0) * (double)i / (double)n));
    return o;
}

typedef struct { D2 at; double half; } Spot;
LIST(Spot, Spots);
typedef struct { Works *w; const RPaving *p; double fine, gap; } Floor;
/// One slab: a little up or down, a little askew, now and then gone.
static void slab(const Floor *l, D2s of) {
    double a = l->p->age, gone = NEXT(l->w->d), high = FROM(l->w->d, -1., 0.4), x = FROM(l->w->d, -1., 1.), y = FROM(l->w->d, -1., 1.), k = 0.002 + 0.028 * a, s = most(l->p->slab, 0.2);
    if (!(gone < a * a * 0.22)) stone(l->w, 0, of, high * k, l->p->size.c[2], 0.006 + 0.012 * a, d2(x * k * 0.55 / s, y * k * 0.55 / s));
}
static void line(const Floor *l, D2s of) { double a = l->p->age, gone = NEXT(l->w->d); if (!(gone < a * a * 0.10)) stone(l->w, 1, of, -(0.002 + 0.006 * a), l->p->size.c[2], 0.002, LEVEL); }
static void round_line(const Floor *l, double r0, double r1) { size_t n = upper_n(many_of(ceil(TAU64 * r1 / (l->p->slab * 2.))), 8); for (size_t i = 0; i < n; i++) line(l, sector(l->w->m, r0, r1, TAU64 * (double)i / (double)n, TAU64 * (double)(i + 1) / (double)n, l->fine)); }
/// How far off its middle line a square's edge is at an angle.
static double squared(double t) { return cos(t - round(t / (TAU64 / 4.)) * (TAU64 / 4.)); }
static D3 let_in(const void *of, D3 p) { const D2 *c = of; return d3(c->c[0] + p.c[0], c->c[1] + p.c[2], -0.012 - p.c[1]); }
/// A slab with a round hole and a carved grate in it, over a dark shaft.
static void drain(const Floor *l, Spot s) {
    Works *w = l->w; Mem *m = w->m; D2 c = s.at; double half = s.half, r = half * 0.80, thick = l->p->size.c[2], bar = r * 0.055; D2s deep = {0};
    // Four quarters round the hole.
    for (int q = 0; q < 4; q++) {
        double a = TAU64 * (double)q / 4.; D2s of = {0};
        for (int k = 0; k < 3; k++) { double t = a + TAU64 / 8. * (const double[]){0.01, 1., 1.99}[k], e = squared(t); PUSH(m, of, d2(c.c[0] + (half - 0.006) / e * cos(t), c.c[1] + (half - 0.006) / e * sin(t))); }
        for (int i = 8; i >= 0; i--) { double t = a + TAU64 / 4. * (0.005 + 0.99 * (double)i / 8.); PUSH(m, of, d2(c.c[0] + r * cos(t), c.c[1] + r * sin(t))); }
        stone(w, 0, of, -0.002, thick, 0.008, LEVEL);
    }
    gothic_rose(&(Draw){w, 3, 3, {let_in, &c}, (size_t[]){12, 7, 4, 4}[w->level < 3 ? w->level : 3]}, d2(0., 0.), r - bar * 1.4, 8, bar * 1.2, bar, bar * 1.2);
    // The dark it drains into.
    for (int i = 0; i < 24; i++) { double t = TAU64 * (double)i / 24.; PUSH(m, deep, d2(c.c[0] + r * 1.02 * cos(t), c.c[1] + r * 1.02 * sin(t))); }
    stone(w, 1, deep, -thick * 0.85, thick * 0.12, 0., LEVEL);
}

/// What of a stone lies outside a round floor, its edge led along it. Gives whether anything does.
static bool outside(Mem *m, D2s *q, double r) {
    double far = 0., area = -0.; bool met = false; D2s out = {0};
    for (size_t i = 0; i < q->n; i++) far = most(far, hypot(q->p[i].c[0], q->p[i].c[1]));
    if (far <= r) return false;
    for (size_t i = 0; i < q->n; i++) for (int k = 0; k < 12; k++) {
        D2 a = q->p[i], b = q->p[(i + 1) % q->n], p; double t = (double)k / 12., l;
        p = d2(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t);
        l = hypot(p.c[0], p.c[1]);
        if (l < r) { met = true; l = most(l, 1e-6); p = d2(p.c[0] / l * r, p.c[1] / l * r); } else if (k && !met) continue;
        if (!out.n || hypot(LAST(out).c[0] - p.c[0], LAST(out).c[1] - p.c[1]) > 0.02) PUSH(m, out, p);
    }
    if (!met) return true;
    for (size_t i = 0; i < out.n; i++) { D2 a = out.p[i], b = out.p[(i + 1) % out.n]; area += a.c[0] * b.c[1] - b.c[0] * a.c[1]; }
    *q = out;
    return area / 2. > 0.05;
}
static bool clear(D2s q, Spots spots) {
    double lo[2] = {1.7976931348623157e308, 1.7976931348623157e308}, hi[2] = {-1.7976931348623157e308, -1.7976931348623157e308};
    for (size_t i = 0; i < q.n; i++) for (int k = 0; k < 2; k++) { lo[k] = least(lo[k], q.p[i].c[k]); hi[k] = most(hi[k], q.p[i].c[k]); }
    for (size_t i = 0; i < spots.n; i++) { D2 c = spots.p[i].at; double h = spots.p[i].half; if (hi[0] > c.c[0] - h && lo[0] < c.c[0] + h && hi[1] > c.c[1] - h && lo[1] < c.c[1] + h) return false; }
    return true;
}
/// Stones in rows over all of it: what of each lies outside the round floor `r` (0: there is none), and none where a drain is.
static void rows(const Floor *l, D2 half, double r, Spots spots) {
    Mem *m = l->w->m; double gap = l->gap, tall = half.c[1] - -half.c[1]; size_t n = many_of(most(round(tall / (l->p->slab * 0.62)), 1.)); double step = tall / (double)n;
    for (size_t j = 0; j < n; j++) {
        double y0 = -half.c[1] + (double)j * step, y1 = -half.c[1] + (double)(j + 1) * step, x = -half.c[0]; bool first = true;
        while (x < half.c[0] - 1e-6) {
            double w = l->p->slab * FROM(l->w->d, 0.7, 1.35);
            if (first && j % 2) w *= 0.55;
            first = false;
            if (half.c[0] - x - w < l->p->slab * 0.4) w = half.c[0] - x;
            D2s q = D2S(d2(x + gap / 2., y0 + gap / 2.), d2(x + w - gap / 2., y0 + gap / 2.), d2(x + w - gap / 2., y1 - gap / 2.), d2(x + gap / 2., y1 - gap / 2.));
            if (r > 0. ? outside(m, &q, r) : clear(q, spots)) slab(l, q);
            x += w;
        }
    }
}

static void rings_put(const Floor *l, D2 half) {
    Mem *m = l->w->m; const RPaving *p = l->p; double line_ = p->line, wide_ = p->slab, gap = l->gap, all = least(half.c[0], half.c[1]), edge = line_ * 1.6, r = wide_ * 0.75;
    // The middle: a drain if there is one, else a star of two stones.
    if (p->drains) for (int i = 0; i < 8; i++) {
        // From the drain's square frame out to the first ring.
        double a = TAU64 * (double)i / 8., b = TAU64 * (double)(i + 1) / 8.; D2s q = {0};
        for (int j = 0; j <= 6; j++) PUSH(m, q, round_at(r, a + (b - a) * (0.01 + 0.98 * (double)j / 6.)));
        for (int j = 6; j >= 0; j--) { double t = a + (b - a) * (0.01 + 0.98 * (double)j / 6.), e = squared(t); PUSH(m, q, d2(r * 0.72 / e * cos(t), r * 0.72 / e * sin(t))); }
        slab(l, q);
    } else for (int i = 0; i < 16; i++) (i % 2 ? line : slab)(l, D2S(d2(0., 0.), round_at(r, TAU64 * (double)i / 16.), round_at(r, TAU64 * (double)(i + 1) / 16.)));
    Spot middle = {d2(0., 0.), r * 0.72};
    for (size_t k = 0; r < all - 0.05; k++) {
        round_line(l, r, r + edge);
        r += edge;
        if (r >= all - 0.05) break;
        // Bands of slabs with thin rings between them; rays cross every third.
        double w = least((const double[]){wide_, wide_ * 0.45, wide_ * 1.25}[k % 3], all - r), r1;
        if (all - r - w < wide_ * 0.4) w = all - r;
        r1 = r + w;
        if (k % 3 == 2) for (int i = 0; i < 16; i++) {
            double h = line_ / 2. / r, a = TAU64 * (double)i / 16., t = TAU64 / 16. - 2. * h; size_t each = many_of(most(round((TAU64 * r1 / 16.) / (wide_ * 1.3)), 1.));
            line(l, sector(m, r, r1, a - h, a + h, 9.));
            for (size_t j = 0; j < each; j++) { double b = a + h + t * (double)j / (double)each, c = a + h + t * (double)(j + 1) / (double)each; slab(l, sector(m, r, r1, b + gap / 2. / r, c - gap / 2. / r, l->fine)); }
        } else {
            // A ring of stones: so many round it, a gap between each two.
            size_t n = upper_n(many_of(round(TAU64 * (r + r1) / 2. / (wide_ * 1.25))), 8); double mid = (r + r1) / 2., turn = (double)k * 0.37;
            for (size_t i = 0; i < n; i++) slab(l, sector(m, r, r1, turn + TAU64 * (double)i / (double)n + gap / 2. / mid, turn + TAU64 * (double)(i + 1) / (double)n - gap / 2. / mid, l->fine));
        }
        r = r1;
    }
    // What the round floor leaves of the square.
    if (most(half.c[0], half.c[1]) > all + 0.05 || least(half.c[0], half.c[1]) >= all - 1e-6) {
        round_line(l, all, all + edge);
        rows(l, half, all + edge, (Spots){0});
    }
    if (p->drains) drain(l, middle);
}

static void frame(const Floor *l, D2 c, D2 h, double wide_, bool dark) {
    static const double WAY[5][2] = {{-1., -1.}, {1., -1.}, {1., 1.}, {-1., 1.}, {-1., -1.}}; Mem *m = l->w->m; D2 b = d2(h.c[0] - wide_, h.c[1] - wide_);
    for (int i = 0; i < 4; i++) {
        const double *p = WAY[i], *q = WAY[i + 1];
        (dark ? line : slab)(l, D2S(d2(c.c[0] + p[0] * h.c[0], c.c[1] + p[1] * h.c[1]), d2(c.c[0] + q[0] * h.c[0], c.c[1] + q[1] * h.c[1]), d2(c.c[0] + q[0] * b.c[0], c.c[1] + q[1] * b.c[1]), d2(c.c[0] + p[0] * b.c[0], c.c[1] + p[1] * b.c[1])));
    }
}
static D2 less(D2 h, double by) { return d2(h.c[0] - by, h.c[1] - by); }
/// Great squares, a frame of dark lines round each and another within; every so many a drain.
static void squares_put(const Floor *l, D2 half) {
    Mem *m = l->w->m; const RPaving *p = l->p; double big = p->slab * 3.2, line_ = p->line, wide_ = p->slab, gap = l->gap, step[2]; size_t n[2], left = p->drains, every;
    for (int k = 0; k < 2; k++) { n[k] = many_of(most(round(2. * half.c[k] / big), 1.)); step[k] = 2. * half.c[k] / (double)n[k]; }
    every = upper_n(n[0] * n[1] / upper_n(p->drains, 1), 1);
    for (size_t j = 0; j < n[1]; j++) for (size_t i = 0; i < n[0]; i++) {
        D2 c = d2(-half.c[0] + ((double)i + 0.5) * step[0], -half.c[1] + ((double)j + 0.5) * step[1]), h = d2(step[0] / 2., step[1] / 2.); size_t k = i + j * n[0];
        frame(l, c, h, line_, true);
        h = less(h, line_);
        frame(l, c, h, wide_ * 0.42, false);
        h = less(h, wide_ * 0.42);
        frame(l, c, h, line_ * 0.6, true);
        h = less(h, line_ * 0.6);
        double small_ = least(h.c[0], h.c[1]);
        if (left && k % every == every / 2) {
            // Four stones round a drain.
            double d = small_ * 0.52; const double AROUND[4][4] = {{-h.c[0], -h.c[1], h.c[0], -d}, {-h.c[0], d, h.c[0], h.c[1]}, {-h.c[0], -d, -d, d}, {d, -d, h.c[0], d}};
            left--;
            drain(l, (Spot){c, d});
            for (int q = 0; q < 4; q++) {
                const double *a = AROUND[q]; double x0 = c.c[0] + a[0] + gap / 2., y0 = c.c[1] + a[1] + gap / 2., x1 = c.c[0] + a[2] - gap / 2., y1 = c.c[1] + a[3] - gap / 2.;
                slab(l, D2S(d2(x0, y0), d2(x1, y0), d2(x1, y1), d2(x0, y1)));
            }
        } else if ((i + j) % 2 == 0) {
            // A square on its corner, dark lines round it.
            const D2 e[4] = {d2(0., -h.c[1]), d2(h.c[0], 0.), d2(0., h.c[1]), d2(-h.c[0], 0.)}; D2 a[4], b[4]; double in = 1. - line_ * 1.3 / small_;
            for (int q = 0; q < 4; q++) { a[q] = d2(c.c[0] + e[q].c[0] * 1., c.c[1] + e[q].c[1] * 1.); b[q] = d2(c.c[0] + e[q].c[0] * in, c.c[1] + e[q].c[1] * in); }
            for (int q = 0; q < 4; q++) { int r = (q + 1) % 4; line(l, D2S(a[q], a[r], b[r], b[q])); }
            slab(l, (D2s){b, 4, 0});
            for (int q = 0; q < 4; q++) { int r = (q + 1) % 4; slab(l, D2S(a[q], d2(c.c[0] + e[q].c[0] + e[r].c[0], c.c[1] + e[q].c[1] + e[r].c[1]), a[r])); }
        } else {
            size_t many[2];
            for (int q = 0; q < 2; q++) many[q] = many_of(most(round(2. * h.c[q] / wide_), 1.));
            for (size_t y = 0; y < many[1]; y++) for (size_t x = 0; x < many[0]; x++) {
                double at[2][2];
                for (int q = 0; q < 2; q++) for (int s = 0; s < 2; s++) at[q][s] = c.c[q] - h.c[q] + 2. * h.c[q] * (double)((q ? y : x) + (size_t)s) / (double)many[q] + (s ? -1. : 1.) * gap / 2.;
                slab(l, D2S(d2(at[0][0], at[1][0]), d2(at[0][1], at[1][0]), d2(at[0][1], at[1][1]), d2(at[0][0], at[1][1])));
            }
        }
    }
}

Mesh paving_mesh(Mem *m, const RPaving *p, uint8_t part, uint8_t level) {
    Works w = mason_new(m, p->seed, 0x9A7E, level, 4); D2 half = d2(p->size.c[0] / 2., p->size.c[1] / 2.); double thick = p->size.c[2];
    w.apart = 4e-4;
    Floor l = {&w, p, (const double[]){0.16, 0.4, 0.9, 1.6}[level < 3 ? level : 3] * most(p->slab, 0.3), 0.008 + 0.010 * p->age};
    if (IS(p->kind, "rings")) rings_put(&l, half);
    else if (IS(p->kind, "squares")) squares_put(&l, half);
    else {
        Spots spots = {0};
        for (uint32_t i = 0; i < p->drains; i++) PUSH(m, spots, (Spot){d2(-half.c[0] + p->size.c[0] * ((double)i + 0.5) / (double)p->drains, 0.), p->slab * 0.45});
        rows(&l, half, 0., spots);
        for (size_t i = 0; i < spots.n; i++) drain(&l, spots.p[i]);
    }
    // What it lies in shows in the joints, and where a slab is gone.
    stone(&w, 2, D2S(d2(-half.c[0], -half.c[1]), d2(half.c[0], -half.c[1]), d2(half.c[0], half.c[1]), d2(-half.c[0], half.c[1])), -0.014 - 0.012 * p->age, thick * 0.72, 0., LEVEL);
    return mason_lent(&w, part);
}
