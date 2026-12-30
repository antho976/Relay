// Cloth before it falls: src/cloth/pattern.rs in C.
#include "cloth/in.h"
#include "delaunay/delaunay.h"

static const int CUTS[2][2][3] = {{{0, 1, 2}, {0, 2, 3}}, {{0, 1, 3}, {1, 2, 3}}};       // a square in two, its slant by turns

Side3 cloth_sides(const ClothPattern *p, size_t t) {
    if (p->sided) return AT(p->sides, t);
    Flat3 f = AT(p->flat, t);
    return (Side3){{apart2(f.p[0], f.p[1]), apart2(f.p[1], f.p[2]), apart2(f.p[2], f.p[0])}};
}

SideList cloth_sides_of(Mem *m, Tris tris) {
    SideList s = {0};
    Book index = book_of(m, tris.n * 3 / 2);
    Ids of = {0};
    SIZED(m, of, tris.n * 3);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(tris, t).v[k], b = AT(tris, t).v[(k + 1) % 3], *i = book_at(&index, side_key(a, b));
        if (*i == NOT_ONE) { *i = (uint32_t)s.ends.n; PUSH(m, s.ends, (Edge){{low_of(a, b), high_of(a, b)}}); }
        AT(of, t * 3 + (size_t)k) = *i;
    }
    ZEROED(m, s.from, s.ends.n + 1);
    for (size_t c = 0; c < of.n; c++) AT(s.from, AT(of, c) + 1)++;
    for (size_t e = 0; e < s.ends.n; e++) AT(s.from, e + 1) += AT(s.from, e);
    Ids put = COPY_OF(m, s.from);
    SIZED(m, s.faces, of.n);
    for (size_t c = 0; c < of.n; c++) AT(s.faces, AT(put, AT(of, c))++) = (uint32_t)(c / 3);
    return s;
}

static double heron(Side3 s) { double p = (s.l[0] + s.l[1] + s.l[2]) / 2.; return sqrt(most(p * (p - s.l[0]) * (p - s.l[1]) * (p - s.l[2]), 1e-16)); }
static D2 ends_of(Side3 s, int k, double area) {
    double e = s.l[k], b = s.l[(k + 1) % 3], c = s.l[(k + 2) % 3];
    return d2((e * e + c * c - b * b) / (4. * area), (e * e + b * b - c * c) / (4. * area));
}

ClothSewn cloth_body(Mem *m, const ClothPattern *p, const RFabric *f, double step, double extra) {
    size_t n = p->at.n;
    // Cloth cut to a body bends sharper than one thread by itself: it was worn before.
    double stiff = p->slack && cloth_slack_cut(p->slack) ? 0.6 : 1.;
    ClothSewn b = {.blown = p->aired, .air = p->air, .step = step};
    ZEROED(m, b.mass, n);
    SideList s = cloth_sides_of(m, p->tris);
    for (size_t t = 0; t < p->tris.n; t++) {
        Side3 l = cloth_sides(p, t);
        double h = (l.l[0] + l.l[1] + l.l[2]) / 2., area = sqrt(most(h * (h - l.l[0]) * (h - l.l[1]) * (h - l.l[2]), 0.));
        for (int k = 0; k < 3; k++) AT(b.mass, AT(p->tris, t).v[k]) += area / 3. * f->weight;
    }
    Book drawn = book_of(m, p->drawn.n);
    for (size_t i = 0; i < p->drawn.n; i++) { Edge e = AT(p->drawn, i).e; *book_at(&drawn, side_key(e.v[0], e.v[1])) = (uint32_t)i; }
    for (size_t e = 0; e < s.ends.n; e++) {
        Edge v = AT(s.ends, e);
        uint32_t from = AT(s.from, e), many = AT(s.from, e + 1) - from;
        int side[2] = {0, 0};                         // which of its sides, of the first two
        double rest = -0.;
        for (uint32_t i = 0; i < many; i++) {
            uint32_t t = AT(s.faces, from + i);
            Tri f3 = AT(p->tris, t);
            // One triangle may have an edge twice, when it is none: each time it is another of its sides.
            int k = 0, skip = 0;
            for (uint32_t j = 0; j < i; j++) skip += AT(s.faces, from + j) == t;
            for (int c = 0; c < 3; c++) if (side_key(f3.v[c], f3.v[(c + 1) % 3]) == side_key(v.v[0], v.v[1]) && skip-- == 0) { k = c; break; }
            if (i < 2) side[i] = k;
            rest += cloth_sides(p, t).l[k];
        }
        rest /= (double)many;
        double k;
        // Along the threads as stiff as they are; on the slant they only turn on each other.
        if (p->woven) {
            Flat3 q = AT(p->flat, AT(s.faces, from));
            D2 a = q.p[side[0]], c = q.p[(side[0] + 1) % 3];
            double l = most(apart2(a, c), 1e-12), x = (c.c[0] - a.c[0]) / l, y = (c.c[1] - a.c[1]) / l, z = x * x - y * y, straight = z * z;
            k = f->stretch * straight + f->shear * (1. - straight);
        } else k = f->stretch * 0.5;
        uint32_t d = book_has(&drawn, side_key(v.v[0], v.v[1]));
        rest *= d == NOT_ONE ? 1. : AT(p->drawn, d).by;
        if (many == 1 && extra > 0.) for (int i = 0; i < 2; i++) AT(b.mass, v.v[i]) += rest * 0.5 * step * f->weight * extra;
        PUSH(m, b.ties, (Tie){{v.v[0], v.v[1]}, rest, k});
        if (many == 2) {
            uint32_t t = AT(s.faces, from), u = AT(s.faces, from + 1);
            int j0 = side[0], j1 = side[1];
            Side3 a = cloth_sides(p, t), r = cloth_sides(p, u);
            double a0 = heron(a), a1 = heron(r);
            // In each triangle the edge runs from its first point to the next.
            Tri ft = AT(p->tris, t), fu = AT(p->tris, u);
            uint32_t x0 = ft.v[j0], x1 = ft.v[(j0 + 1) % 3], o0 = ft.v[(j0 + 2) % 3], o1 = fu.v[(j1 + 2) % 3];
            D2 c = ends_of(a, j0, a0), g = ends_of(r, j1, a1);
            if (fu.v[j1] != x0) g = d2(g.c[1], g.c[0]);
            PUSH(m, b.bends, (Bend){{x0, x1, o0, o1}, {c.c[1] + g.c[1], c.c[0] + g.c[0], -c.c[0] - c.c[1], -g.c[0] - g.c[1]}, 3. * f->bend * stiff / (a0 + a1)});
        }
    }
    ZEROED(m, b.held, n);
    for (size_t i = 0; i < p->held.n; i++) AT(b.held, AT(p->held, i)) = 1;
    for (size_t v = 0; v < n; v++) AT(b.mass, v) = most(AT(b.mass, v), 1e-9);
    if (!p->sided && !p->aired && p->held.n) {
        D2s flat = {0};
        ZEROED(m, flat, n);
        for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) AT(flat, AT(p->tris, t).v[k]) = AT(p->flat, t).p[k];
        // Held further apart than it was cut, all of it gives that much. Tethers as long as it was cut would leave the whole of the pull to
        // one row half way.
        Ids some = {0};
        for (size_t i = 0; i < p->held.n; i += (p->held.n + 159) / 160) PUSH(m, some, AT(p->held, i));
        PUSH(m, some, AT(p->held, p->held.n - 1));
        double far = 1.;
        for (size_t i = 0; i < some.n; i++) for (size_t j = i + 1; j < some.n; j++) {
            uint32_t a = AT(some, i), c = AT(some, j);
            double d = apart2(AT(flat, a), AT(flat, c));
            if (d > step * 4.) far = most(far, dlen(dsub(AT(p->at, a), AT(p->at, c))) / d);
        }
        for (size_t v = 0; v < n; v++) {
            if (AT(b.held, v)) continue;
            uint32_t h = AT(p->held, 0);
            double d = apart2(AT(flat, v), AT(flat, h));
            for (size_t i = 1; i < p->held.n; i++) { double e = apart2(AT(flat, v), AT(flat, AT(p->held, i))); if (order64(e, d) < 0) { d = e; h = AT(p->held, i); } }
            PUSH(m, b.tethers, (Tether){(uint32_t)v, h, d * 1.004 * far});
        }
    }
    if (p->slack) {
        Flags arm = {0};
        ZEROED(m, arm, n);
        for (size_t i = 0; i < p->arms.n; i++) AT(arm, AT(p->arms, i)) = 1;
        SIZED(m, b.pull, n);
        for (size_t v = 0; v < n; v++) AT(b.pull, v) = cloth_slack_pull(p->slack, AT(p->at, v), AT(arm, v));
    }
    b.at = COPY_OF(m, p->at);
    b.tris = COPY_OF(m, p->tris);
    return b;
}

typedef struct { D2 way; double from, high; } Wave;
static Wave wave(uint32_t seed, uint32_t i, double long_, double high) {
    uint32_t g = seed << 6 | i;
    double a = solid_random("rumple", g, 0) * TAU, k = TAU / (long_ * (0.7 + 0.6 * solid_random("rumple", g, 1)));
    return (Wave){d2(cos(a) * k, sin(a) * k), solid_random("rumple", g, 2) * TAU, high * (0.6 + 0.8 * solid_random("rumple", g, 3))};
}
static double waves(const Wave *w, int n, double x, double y) {
    double s = -0.;
    for (int i = 0; i < n; i++) s += w[i].high * sin(w[i].way.c[0] * x + w[i].way.c[1] * y + w[i].from);
    return s;
}

void cloth_rumple(ClothPattern *p, double by, uint64_t seed) {
    D2 lo = d2(MOST, MOST), hi = d2(-MOST, -MOST);
    for (size_t i = 0; i < p->at.n; i++) for (int k = 0; k < 2; k++) { double x = AT(p->at, i).c[k]; lo.c[k] = least(lo.c[k], x); hi.c[k] = most(hi.c[k], x); }
    double size = most(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1]);
    // Folds of a hand's width and more, and slower pushes along the cloth.
    Wave folds[9], pushes[6];
    for (uint32_t i = 0; i < 9; i++) { double l = most(size * 0.16, 0.12) * (1. + (double)i * 0.22); folds[i] = wave((uint32_t)seed, i, l, 0.028 * l * by); }
    for (uint32_t i = 9; i < 15; i++) { double l = size * 0.7; pushes[i - 9] = wave((uint32_t)seed, i, l, 0.012 * l * by); }
    // What the waves use up of its length.
    double steep = -0.;
    for (int i = 0; i < 9; i++) steep += folds[i].high * folds[i].high * (folds[i].way.c[0] * folds[i].way.c[0] + folds[i].way.c[1] * folds[i].way.c[1]) / 2.;
    double less = 1. - steep / 4., low = MOST;
    for (size_t i = 0; i < p->at.n; i++) {
        D3 *q = &AT(p->at, i);
        double x = q->c[0], y = q->c[1];
        *q = d3(x * less + waves(pushes, 3, x, y), y * less + waves(pushes + 3, 3, x, y), q->c[2] + waves(folds, 9, x, y));
        low = least(low, q->c[2]);
    }
    for (size_t i = 0; i < p->at.n; i++) AT(p->at, i).c[2] -= low;
}

static double off_even(uint64_t i, uint64_t k) {
    uint64_t z = (i * 3 + k) * 0x9E3779B97F4A7C15u;
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9u;
    z ^= z >> 27;
    return (double)(z >> 11) / 9007199254740992. - 0.5;
}
void cloth_uneven(Mem *m, ClothPattern *p, double by) {
    Flags held = {0};
    ZEROED(m, held, p->at.n);
    for (size_t i = 0; i < p->held.n; i++) if (AT(p->held, i) < held.n) AT(held, AT(p->held, i)) = 1;
    for (size_t i = 0; i < p->at.n; i++) if (!AT(held, i)) AT(p->at, i) = dadd(AT(p->at, i), d3(off_even(i, 0) * by, off_even(i, 1) * by, off_even(i, 2) * by));
}

/// What no recipe can ask for and no memory holds: the Rust runs out of it there. Asked of a piece's two sides before it is laid.
Why cloth_too_large(Mem *m, double w, double h, double step) {
    const double n = most(w / step, 2.) * most(h / step, 2.);
    return n < 4e6 && w < 1e4 && h < 1e4 ? NULL : cloth_why(m, "%s by %s m of cloth is more points %s m apart than cloth is worked with: use a larger step", solid_real(m, w), solid_real(m, h), solid_real(m, step));
}
ClothPattern cloth_rect(Mem *m, double w, double h, double step, size_t many[2]) {
    size_t nx = place(round(w / step)), ny = place(round(h / step));
    if (nx < 2) nx = 2;
    if (ny < 2) ny = 2;
    if (nx > 1u << 20 || ny > 1u << 20 || (nx + 1) * (ny + 1) > 1u << 30) give_up("a cloth of more points than there is room for");
    many[0] = nx; many[1] = ny;
    ClothPattern p = {.woven = true};
#define X(i) (w * (double)(i) / (double)nx)
#define Y(j) (h * (double)(j) / (double)ny)
#define P(i, j) ((uint32_t)((j) * (nx + 1) + (i)))
    for (size_t j = 0; j <= ny; j++) for (size_t i = 0; i <= nx; i++) PUSH(m, p.at, d3(X(i), Y(j), 0.));
    for (size_t j = 0; j < ny; j++) for (size_t i = 0; i < nx; i++) {
        size_t q[4][2] = {{i, j}, {i + 1, j}, {i + 1, j + 1}, {i, j + 1}};
        for (int c = 0; c < 2; c++) {
            const int *k = CUTS[(i + j) % 2][c];
            Tri t; Flat3 f;
            for (int e = 0; e < 3; e++) { t.v[e] = P(q[k[e]][0], q[k[e]][1]); f.p[e] = d2(X(q[k[e]][0]), Y(q[k[e]][1])); }
            PUSH(m, p.tris, t);
            PUSH(m, p.flat, f);
        }
    }
    Ids l[4] = {0};
    for (size_t i = 0; i <= nx; i++) { PUSH(m, l[0], P(i, 0)); PUSH(m, l[2], P(i, ny)); }
    for (size_t j = 0; j <= ny; j++) { PUSH(m, l[1], P(nx, j)); PUSH(m, l[3], P(0, j)); }
#undef X
#undef Y
#undef P
    static const char *const NAMES[4] = {"bottom", "right", "top", "left"};
    for (int k = 0; k < 4; k++) add_line(m, &p, NAMES[k], l[k], false);
    return p;
}

/// A loop walked in even steps, its sharp corners kept.
static D2s walked(Mem *m, D2s o, double step) {
    size_t n = o.n;
    D2s out = {0}, line = {0};
    Ids keep = {0};
    if (!n) return out;
    for (size_t i = 0; i < n; i++) {
        D2 a = AT(o, (i + n - 1) % n), b = AT(o, i), c = AT(o, (i + 1) % n), p = d2(b.c[0] - a.c[0], b.c[1] - a.c[1]), q = d2(c.c[0] - b.c[0], c.c[1] - b.c[1]);
        if (fabs(atan2(p.c[0] * q.c[1] - p.c[1] * q.c[0], p.c[0] * q.c[0] + p.c[1] * q.c[1])) > 0.6) PUSH(m, keep, (uint32_t)i);
    }
    if (!keep.n) PUSH(m, keep, 0);
    for (size_t k = 0; k < keep.n; k++) {
        size_t i = AT(keep, k), to = AT(keep, (k + 1) % keep.n);
        line.n = 0;
        PUSH(m, line, AT(o, i));
        do { i = (i + 1) % n; PUSH(m, line, AT(o, i)); } while (i != to);
        double long_ = -0.;
        for (size_t s = 0; s + 1 < line.n; s++) long_ += apart2(AT(line, s), AT(line, s + 1));
        size_t many = place(round(long_ / step));
        if (many < 1) many = 1;
        if (many > 1u << 28) give_up("an outline of more points than there is room for");
        for (size_t s = 0; s < many; s++) {
            double d = long_ * (double)s / (double)many;
            for (size_t w = 0; w + 1 < line.n; w++) {
                D2 a = AT(line, w), b = AT(line, w + 1);
                double l = apart2(a, b);
                if (d <= l || l == 0.) {
                    double t = l > 0. ? d / l : 0.;
                    PUSH(m, out, d2(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t));
                    break;
                }
                d -= l;
            }
        }
    }
    return out;
}

static bool in_loops(D2 p, ClothLoops loops) {
    bool odd = false;
    for (size_t k = 0; k < loops.n; k++) {
        D2s l = AT(loops, k);
        for (size_t i = 0; i < l.n; i++) {
            D2 a = AT(l, i), b = AT(l, (i + 1) % l.n);
            if ((a.c[1] > p.c[1]) != (b.c[1] > p.c[1]) && p.c[0] < (b.c[0] - a.c[0]) * (p.c[1] - a.c[1]) / (b.c[1] - a.c[1]) + a.c[0]) odd = !odd;
        }
    }
    return odd;
}

static double from_loops(D2 p, ClothLoops loops) {
    double far = MOST;
    for (size_t k = 0; k < loops.n; k++) {
        D2s l = AT(loops, k);
        for (size_t i = 0; i < l.n; i++) {
            D2 a = AT(l, i), b = AT(l, (i + 1) % l.n), d = d2(b.c[0] - a.c[0], b.c[1] - a.c[1]);
            double t = within(((p.c[0] - a.c[0]) * d.c[0] + (p.c[1] - a.c[1]) * d.c[1]) / most(d.c[0] * d.c[0] + d.c[1] * d.c[1], 1e-18), 0., 1.);
            far = least(far, apart2(p, d2(a.c[0] + d.c[0] * t, a.c[1] + d.c[1] * t)));
        }
    }
    return far;
}
static double shaken(size_t i, size_t j, double s, double step) { double z = sin((double)(i * 127 + j * 311) * s) * 43758.5453; return (z - floor(z) - 0.5) * step * 0.12; }

Why cloth_outline(Mem *m, D2s outer, const D2s *holes, size_t many, double step, ClothPattern *out, size_t *n) {
    ClothLoops loops = {0};
    PUSH(m, loops, walked(m, outer, step));
    for (size_t h = 0; h < many; h++) PUSH(m, loops, walked(m, holes[h], step));
    return cloth_within(m, loops, step, out, n);
}
/// The same with its edges walked already: their points are its first.
Why cloth_within(Mem *m, ClothLoops loops, double step, ClothPattern *out, size_t *n) {
    D2s *first = &AT(loops, 0);
    double area = -0.;
    for (size_t i = 0; i < first->n; i++) { D2 a = AT(*first, i), b = AT(*first, (i + 1) % first->n); area += a.c[0] * b.c[1] - b.c[0] * a.c[1]; }
    if (area < 0.) TURNED(*first);
    D2s pts = {0};
    for (size_t k = 0; k < loops.n; k++) APPEND(m, pts, AT(loops, k));
    D2 lo = d2(MOST, MOST), hi = d2(-MOST, -MOST);
    for (size_t i = 0; i < pts.n; i++) for (int k = 0; k < 2; k++) { double x = AT(pts, i).c[k]; lo.c[k] = least(lo.c[k], x); hi.c[k] = most(hi.c[k], x); }
    size_t nx = place(most(round((hi.c[0] - lo.c[0]) / step), 1.)), ny = place(most(round((hi.c[1] - lo.c[1]) / step), 1.));
    for (size_t j = 1; pts.n && j < ny; j++) for (size_t i = 1; i < nx; i++) {
        // Off the grid by a little, so no way of cutting the squares is favoured.
        D2 p = d2(lo.c[0] + (hi.c[0] - lo.c[0]) * (double)i / (double)nx + shaken(i, j, 12.9898, step), lo.c[1] + (hi.c[1] - lo.c[1]) * (double)j / (double)ny + shaken(i, j, 78.233, step));
        if (in_loops(p, loops) && from_loops(p, loops) > step * 0.6) PUSH(m, pts, p);
    }
    Tris d = delaunay_of(m, pts);
    ClothPattern p = {.woven = true};
    for (size_t i = 0; i < d.n; i++) {
        Tri t = AT(d, i);
        D2 a = AT(pts, t.v[0]), b = AT(pts, t.v[1]), c = AT(pts, t.v[2]);
        double two = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]);
        if (fabs(two) < step * step * 1e-3 || !in_loops(d2((a.c[0] + b.c[0] + c.c[0]) / 3., (a.c[1] + b.c[1] + c.c[1]) / 3.), loops)) continue;
        if (two < 0.) { uint32_t x = t.v[1]; t.v[1] = t.v[2]; t.v[2] = x; }
        PUSH(m, p.tris, t);
        PUSH(m, p.flat, (Flat3){{AT(pts, t.v[0]), AT(pts, t.v[1]), AT(pts, t.v[2])}});
    }
    if (!p.tris.n) return cloth_why(m, "the outline is too small for a step of %s m", solid_real(m, step));
    for (size_t i = 0; i < pts.n; i++) PUSH(m, p.at, d3(AT(pts, i).c[0], AT(pts, i).c[1], 0.));
    uint32_t from = 0;
    for (size_t k = 0; k < loops.n; k++) {
        Ids l = {0};
        for (size_t i = 0; i < AT(loops, k).n; i++) PUSH(m, l, from++);
        add_line(m, &p, k ? "hole" : "hem", l, true);
    }
    *n = AT(loops, 0).n;
    *out = p;
    return NULL;
}

ClothPattern cloth_pillow(Mem *m, double w, double h, double step, double fill, double pucker) {
    size_t many[2];
    ClothPattern one = cloth_rect(m, w, h, step, many), p = {.woven = true};
    size_t nx = many[0], ny = many[1];
    Ids to = {0};
    SIZED(m, to, one.at.n);
    double high = step * 0.35;
#define RIM(v) ((v) % (nx + 1) == 0 || (v) / (nx + 1) == 0 || (v) % (nx + 1) == nx || (v) / (nx + 1) == ny)
    for (size_t v = 0; v < one.at.n; v++) { D3 q = AT(one.at, v); PUSH(m, p.at, d3(q.c[0] - w / 2., q.c[1] - h / 2., RIM(v) ? 0. : high)); }
    for (size_t v = 0; v < one.at.n; v++) {
        D3 q = AT(one.at, v);
        if (RIM(v)) { AT(to, v) = (uint32_t)v; continue; }
        AT(to, v) = (uint32_t)p.at.n;
        PUSH(m, p.at, d3(q.c[0] - w / 2., q.c[1] - h / 2., -high));
    }
#undef RIM
    APPEND(m, p.tris, one.tris);
    APPEND(m, p.flat, one.flat);
    for (size_t t = 0; t < one.tris.n; t++) {
        Tri f = AT(one.tris, t);
        Flat3 q = AT(one.flat, t);
        PUSH(m, p.tris, (Tri){{AT(to, f.v[0]), AT(to, f.v[2]), AT(to, f.v[1])}});
        PUSH(m, p.flat, (Flat3){{d2(q.p[0].c[0] + w + 0.03, q.p[0].c[1]), d2(q.p[2].c[0] + w + 0.03, q.p[2].c[1]), d2(q.p[1].c[0] + w + 0.03, q.p[1].c[1])}});
    }
    Ids seam = {0};
    for (size_t k = 0; k < 4; k++) {
        Ids l = COPY_OF(m, AT(one.lines, k).v);
        if (k > 1) TURNED(l);
        l.n--;
        APPEND(m, seam, l);
    }
    for (size_t i = 0; i < seam.n; i++) PUSH(m, p.drawn, (ClothDrawn){{{AT(seam, i), AT(seam, (i + 1) % seam.n)}}, 1. - pucker});
    add_line(m, &p, "seam", seam, true);
    // What two sheets of that size hold blown up tight (the teabag problem; Robin 2004).
    double a = least(w, h), b = most(w, h);
    p.aired = true;
    p.air = fill * (a * a * a) * (b / (3.14159265358979323846 * a) - 0.142 * (1. - pow(10., -b / a)));
    return p;
}

static D2s rounded_rect(Mem *m, double w, double h, double r, uint32_t seg) {     // starlib::rr_points round the origin
    static const double S[4][2] = {{1., 1.}, {-1., 1.}, {-1., -1.}, {1., -1.}};
    D2s p = {0};
    r = least(least(r, w / 2. - 1e-5), h / 2. - 1e-5);
    for (int k = 0; k < 4; k++) for (uint32_t i = 0; i <= seg; i++) {
        double a = HALF_PI * ((double)k + (double)i / (double)seg);
        PUSH(m, p, d2(0. + S[k][0] * (w / 2. - r) + r * cos(a), 0. + S[k][1] * (h / 2. - r) + r * sin(a)));
    }
    return p;
}

double cloth_volume(D3s x, Tris tris) {
    double s = -0.;
    for (size_t t = 0; t < tris.n; t++) { Tri f = AT(tris, t); s += ddot(AT(x, f.v[0]), dcross(AT(x, f.v[1]), AT(x, f.v[2]))); }
    return s / 6.;
}

Why cloth_cushion(Mem *m, double w, double d, double h, double r, double step, double fill, double pucker, ClothPattern *out) {
    ClothPattern one, p = {.woven = true};
    size_t round_;
    Why bad = cloth_outline(m, rounded_rect(m, w, d, most(r, 1e-3), 8), NULL, 0, step, &one, &round_);
    if (bad) return bad;
    uint32_t count = (uint32_t)one.at.n, n = (uint32_t)round_;
    for (int s = 0; s < 2; s++) for (size_t v = 0; v < count; v++) { D3 q = AT(one.at, v); PUSH(m, p.at, d3(q.c[0], q.c[1], s ? -h / 2. : h / 2.)); }
    for (size_t t = 0; t < one.tris.n; t++) {
        Tri f = AT(one.tris, t);
        Flat3 q = AT(one.flat, t);
        PUSH(m, p.tris, f);
        PUSH(m, p.tris, (Tri){{f.v[0] + count, f.v[2] + count, f.v[1] + count}});
        PUSH(m, p.flat, q);
        PUSH(m, p.flat, (Flat3){{d2(q.p[0].c[0] + w + 0.03, q.p[0].c[1]), d2(q.p[2].c[0] + w + 0.03, q.p[2].c[1]), d2(q.p[1].c[0] + w + 0.03, q.p[1].c[1])}});
    }
    size_t rows = place(round(h / step));
    if (rows < 2) rows = 2;
    // The band, row by row down from the top seam.
    Ids up = {0};
    for (uint32_t i = 0; i < n; i++) PUSH(m, up, i);
    Reals run = {0};
    double at = 0.;
    for (uint32_t i = 0; i <= n; i++) {
        D3 a = AT(one.at, i % n), b = AT(one.at, (i + 1) % n);
        PUSH(m, run, at);
        at += apart2(d2(a.c[0], a.c[1]), d2(b.c[0], b.c[1]));
    }
    for (size_t j = 1; j <= rows; j++) {
        double z = h / 2. - h * (double)j / (double)rows;
        Ids down = {0};
        for (uint32_t i = 0; i < n; i++) {
            if (j == rows) { PUSH(m, down, count + i); continue; }
            D3 q = AT(one.at, i);
            PUSH(m, down, (uint32_t)p.at.n);
            PUSH(m, p.at, d3(q.c[0], q.c[1], z));
        }
        double y0 = d + 0.03 + h - h * (double)j / (double)rows, y1 = d + 0.03 + h - h * (double)(j - 1) / (double)rows;
        for (uint32_t i = 0; i < n; i++) {
            uint32_t k = (i + 1) % n, q[4] = {AT(down, i), AT(down, k), AT(up, k), AT(up, i)};
            double a = AT(run, i), b = AT(run, i + 1);
            D2 f[4] = {d2(a, y0), d2(b, y0), d2(b, y1), d2(a, y1)};
            for (int c = 0; c < 2; c++) {
                const int *e = CUTS[(i + j) % 2][c];
                PUSH(m, p.tris, (Tri){{q[e[0]], q[e[1]], q[e[2]]}});
                PUSH(m, p.flat, (Flat3){{f[e[0]], f[e[1]], f[e[2]]}});
            }
        }
        up = down;
    }
    for (int s = 0; s < 2; s++) {
        Ids seam = {0};
        for (uint32_t i = 0; i < n; i++) PUSH(m, seam, (s ? count : 0) + i);
        for (uint32_t i = 0; i < n; i++) PUSH(m, p.drawn, (ClothDrawn){{{AT(seam, i), AT(seam, (i + 1) % n)}}, 1. - pucker});
        add_line(m, &p, "seam", seam, true);
    }
    p.aired = true;
    p.air = cloth_volume(p.at, p.tris) * fill;
    *out = p;
    return NULL;
}

typedef struct { double r[6], span; uint32_t folds; } Rail;
static D2 on_rail(const Rail *c, double t, double k, double deep) {
    const double *r = c->r;
    double ph = (double)c->folds * TAU * (t + (0.030 * sin(t * 8.5 + r[0]) + 0.014 * sin(t * 21. + r[1])) * 5. / (double)(c->folds > 5 ? c->folds : 5));
    double amp = deep * (1. + 0.35 * sin(t * 11. + r[2]) + 0.2 * sin(t * 27. + r[3]));
    return d2((t - 0.5) * c->span, amp * (sin(ph + 0.55 * k * sin(t * 9. + r[4])) + 0.2 * sin(2. * ph + r[5] + k)));
}

ClothPattern cloth_curtain(Mem *m, double w, double h, double span, uint32_t folds, double step, uint64_t seed) {
    size_t many[2];
    ClothPattern p = cloth_rect(m, w, h, step, many);
    size_t nx = many[0], ny = many[1];
    Rail c = {.span = span, .folds = folds};
    for (uint32_t k = 0; k < 6; k++) c.r[k] = solid_random("curtain", (uint32_t)seed, k) * TAU;
    // As deep as uses up the cloth there is.
    double a = 0., b = w;
    for (int turn = 0; turn < 40; turn++) {
        double mid = (a + b) / 2., l = -0.;
        for (int i = 0; i < 512; i++) l += apart2(on_rail(&c, (double)i / 512., 0., mid), on_rail(&c, (double)(i + 1) / 512., 0., mid));
        if (l < w) a = mid; else b = mid;
    }
    // Points along the line as far apart as on the cloth.
    size_t parts = nx * 24;
    Reals run = {0};
    SIZED(m, run, parts + 1);
    for (size_t j = 0; j <= ny; j++) {
        double k = 1. - (double)j / (double)ny;
        AT(run, 0) = 0.;
        for (size_t i = 0; i < parts; i++) AT(run, i + 1) = AT(run, i) + apart2(on_rail(&c, (double)i / (double)parts, k, a), on_rail(&c, (double)(i + 1) / (double)parts, k, a));
        size_t at = 0;
        for (size_t i = 0; i <= nx; i++) {
            double want = AT(run, parts) * (double)i / (double)nx;
            while (at + 1 < parts && AT(run, at + 1) < want) at++;
            double t = ((double)at + (want - AT(run, at)) / most(AT(run, at + 1) - AT(run, at), 1e-12)) / (double)parts;
            D2 q = on_rail(&c, within(t, 0., 1.), k, a);
            AT(p.at, j * (nx + 1) + i) = d3(q.c[0] * (1. + 0.06 * k), q.c[1], -h * k);
        }
    }
    p.held = COPY_OF(m, AT(p.lines, 2).v);
    return p;
}
