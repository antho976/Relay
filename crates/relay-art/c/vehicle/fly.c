// What flies has much in common: bodies skinned with plates, wings, the marks on them (fly.h). Legs, propellers and cockpits are in flygear.c.
#include <stdlib.h>
#include <float.h>
#include "vehicle/fly.h"

/// The same at every making: a number from 0 to 1 for a place.
static double dice(size_t a, size_t b, size_t c) {
    uint64_t h = (((uint64_t)a * 0x9E3779B97F4A7C15u) ^ ((uint64_t)b * 0xC2B2AE3D27D4EB4Fu)) ^ ((uint64_t)c * 0x165667B19E3779F9u);
    h ^= h >> 31;
    h *= 0x9FB21C651E98DF25u;
    h ^= h >> 28;
    return (double)(h >> 11) / (double)((uint64_t)1 << 53);
}

// ---- a body
static const double ROUND = 16.;
FlyBody fly_body(Mem *mem, FlyRows l) {
    Rings rows = {0};
    size_t wide = 0;
    for (size_t j = 0; j < l.n; j++) {
        FlyRow r = AT(l, j);
        double zm = mix(r.low, r.top, r.mid);
        D3s ring = {0};
        for (size_t i = 0; i <= (size_t)ROUND; i++) {
            double a = PI * (double)i / ROUND, s = most(sin(a), 0.), k = cos(a), e = 2. / (k >= 0. ? r.up : r.down);
            PUSH(mem, ring, d3(i == 0 || i == (size_t)ROUND ? 0. : r.half * pow(s, e), r.y, k >= 0. ? zm + (r.top - zm) * pow(k, e) : zm - (zm - r.low) * pow(-k, e)));
        }
        PUSH(mem, rows, ring);
        if (r.top - r.low > AT(l, wide).top - AT(l, wide).low) wide = j;
    }
    FlyBody b = {.w = wrap_new(mem, lattice_new(mem, rows, true, true), ROUND / 2., (double)wide)};
    b.half = wrap_long(&b.w);
    return b;
}
static D3 body_at(const void *of, D2 q) {
    const FlyBody *k = of;
    bool right = q.c[0] < 0. || q.c[0] > k->half;
    D3 p = wrap_at(&k->w, d2(q.c[0] < 0. ? -q.c[0] : q.c[0] > k->half ? 2. * k->half - q.c[0] : q.c[0], q.c[1]));
    return right ? d3(-p.c[0], p.c[1], p.c[2]) : p;
}
Surf fly_on(const FlyBody *b) { return (Surf){body_at, b}; }
double fly_along(const FlyBody *k, double y) {
    double a = 0., b = wrap_high(&k->w);
    for (int i = 0; i < 40; i++) { double m = (a + b) / 2.; if (wrap_at(&k->w, d2(k->half * 0.5, m)).c[1] < y) a = m; else b = m; }
    return (a + b) / 2.;
}
/// Its rings lie each at one `y`, so what is left is one number to find.
D2 fly_side(const FlyBody *k, double y, double z) {
    double v = fly_along(k, y), a = 0., b = k->half;
    for (int i = 0; i < 40; i++) { double m = (a + b) / 2.; if (wrap_at(&k->w, d2(m, v)).c[2] > z) a = m; else b = m; }
    return d2((a + b) / 2., v);
}
D2 fly_top(const FlyBody *k, double x, double y) {
    double v = fly_along(k, y), a = 0., b = k->half * 0.5;
    for (int i = 0; i < 40; i++) { double m = (a + b) / 2.; if (wrap_at(&k->w, d2(m, v)).c[0] < fabs(x)) a = m; else b = m; }
    return d2(x < 0. ? -(a + b) / 2. : (a + b) / 2., v);
}
double fly_ridge(const FlyBody *k, double y) { return wrap_at(&k->w, d2(0., fly_along(k, y))).c[2]; }
D2s fly_side_drawn(Mem *mem, const FlyBody *b, D2s yz, double step) {
    D2s out = {0}, l = drawn_walked(mem, yz, step);
    EACH(D2, p, l) PUSH(mem, out, fly_side(b, p.c[0], p.c[1]));
    return out;
}
D2s fly_right(Mem *mem, D2s o) { D2s out = {0}; EACH(D2, p, o) PUSH(mem, out, d2(-p.c[0], p.c[1])); return out; }

// ---- plates
static D2 middle(D2s o) {
    D2 lo = d2(DBL_MAX, DBL_MAX), hi = d2(-DBL_MAX, -DBL_MAX);
    EACH(D2, p, o) for (int k = 0; k < 2; k++) { lo.c[k] = least(lo.c[k], p.c[k]); hi.c[k] = most(hi.c[k], p.c[k]); }
    return d2((lo.c[0] + hi.c[0]) / 2., (lo.c[1] + hi.c[1]) / 2.);
}
static bool lies_in(D2 p, double u0, double v0, double u1, double v1) { return p.c[0] > u0 && p.c[0] < u1 && p.c[1] > v0 && p.c[1] < v1; }
/// One plate with its openings and what is painted in it.
static void plate(Craft *b, const char *bone, Surf s, D2s o, double u0, double v0, double u1, double v1, Stuff m, const FlyPlates *p, Lay l) {
    Mem *mem = b->mem;
    Outlines holes = {0};
    EACH(D2s, h, p->holes) if (lies_in(middle(h), u0, v0, u1, v1)) PUSH(mem, holes, AGAIN(mem, h));
    size_t first = holes.n;
    for (size_t i = 0; i < p->marks.n; i++) if (AT(p->marks, i).in < 0 && lies_in(middle(AT(p->marks, i).o), u0, v0, u1, v1)) PUSH(mem, holes, AGAIN(mem, AT(p->marks, i).o));
    l.flush = holes.n - first;
    shell_panel(craft_on(b, bone, m), s, o, holes, l);
    for (size_t i = 0; i < p->marks.n; i++) {
        FlyMark k = AT(p->marks, i);
        if (!lies_in(middle(k.o), u0, v0, u1, v1)) continue;
        Outlines inner = {0};
        for (size_t j = 0; j < p->marks.n; j++) if (AT(p->marks, j).in == (int)i) PUSH(mem, inner, AGAIN(mem, AT(p->marks, j).o));
        shell_panel(craft_on(b, bone, k.of), s, k.o, inner, (Lay){.step = l.step, .out = l.out, .flip = l.flip});
    }
}
void fly_plates(Craft *b, const char *bone, Surf s, const FlyPlates *p) {
    for (size_t i = 0; i + 1 < p->u.n; i++) for (size_t j = 0, e; j + 1 < p->v.n; j = e) {
        Stuff m = p->of.f(p->of.of, i, j);
        e = j + 1;
        if (m == NO_STUFF) continue;
        while (e + 1 < p->v.n && e < j + 3 && dice(p->seed, i, e) > 0.58 && p->of.f(p->of.of, i, e) == m) e++;
        double u0 = AT(p->u, i), u1 = AT(p->u, i + 1), v0 = AT(p->v, j), v1 = AT(p->v, e);
        Lay l = craft_lay(b, p->step);
        l.gap = p->gap; l.r = p->gap * 0.9; l.deep = p->deep; l.shut = p->shut; l.flip = p->flip;
        plate(b, bone, s, drawn_boxed(b->mem, u0, v0, u1, v1, p->gap * 4.), u0, v0, u1, v1, m, p, l);
    }
}

typedef struct { const FlyPlates *p; size_t strip; } Strip;
static Stuff of_strip(const void *of, size_t i, size_t j) { (void)i; const Strip *k = of; return k->p->of.f(k->p->of.of, k->strip, j); }
void fly_skin(Craft *b, const char *bone, const FlyBody *k, FlyPlates p, double under, double lined) {
    Mem *mem = b->mem;
    Surf s = fly_on(k);
    size_t n = p.u.n;                                    // its strips are one more: the back, those beside, the belly
    double h = k->half;
    Outlines all = {0};
    EACH(D2s, o, p.holes) {
        PUSH(mem, all, o);
        // One that lies over its middle is there once.
        double lo = DBL_MAX, hi = -DBL_MAX;
        EACH(D2, q, o) { lo = least(lo, q.c[0]); hi = most(hi, q.c[0]); }
        if (lo > 0. && hi < h) PUSH(mem, all, fly_right(mem, o));
    }
    p.holes = all;
    const FlyPlates said = p;
    for (size_t i = 0; i <= n; i++) FOR(double, side, 1., -1.) {
        if (side < 0. && (i == 0 || i == n)) continue;
        double a = i == 0 ? -AT(said.u, 0) * h : i == n ? AT(said.u, n - 1) * h : AT(said.u, i - 1) * h;
        double e = i == 0 ? AT(said.u, 0) * h : i == n ? (2. - AT(said.u, n - 1)) * h : AT(said.u, i) * h;
        Strip strip = {&said, i};
        p.u = side > 0. ? KEPT(mem, Reals, a, e) : KEPT(mem, Reals, -e, -a);
        p.of = (Choice){of_strip, &strip};
        p.seed = said.seed * 31 + i;
        fly_plates(b, bone, s, &p);
    }
    if (!(under > 0.)) return;
    // What is left before its first line and behind its last: two caps of one piece.
    size_t round = craft_sides(b, 28, 4);
    for (int end = 0; end < 2; end++) {
        double from = end ? LAST(said.v) : AT(said.v, 0), to = end ? wrap_high(&k->w) : 0.;
        // Where most of it is left something else covers it.
        if (fabs(to - from) < 0.012 || fabs(to - from) > 0.3 * wrap_high(&k->w)) continue;
        Rings r = {0};
        for (int j = 0; j <= 4; j++) {
            double v = end ? mix(from + 0.002, to, (double)j / 4.) : mix(to, from - 0.002, (double)j / 4.);
            D3s ring = {0};
            for (size_t i = 0; i < round; i++) PUSH(mem, ring, surf_at(s, d2(2. * h * ((double)i + 0.5) / (double)round, v)));
            PUSH(mem, r, ring);
        }
        shell_loft(craft_on(b, bone, said.of.f(said.of.of, 1, end ? said.v.n - 2 : 0)), r, true, !end, end);
    }
    // A dark skin under them, so that a gap reads as one, and under that one seen from within. Where there are no plates they are open. In two
    // pieces, parted along the last line, which no opening crosses.
    double v0 = AT(p.v, 0), v1 = LAST(p.v), c = AT(said.u, n - 1) * h, shy = 0.004;
    for (size_t j = 0, e; j + 1 < p.v.n; j = e) {
        for (e = j; e + 1 < p.v.n && said.of.f(said.of.of, 0, e) == NO_STUFF; e++) {}
        if (e == j) { e++; continue; }
        // What has no plate begins at its back: one hole over all of that.
        size_t to = 1;
        while (to < n && said.of.f(said.of.of, to, j) == NO_STUFF) to++;
        double u = AT(said.u, to - 1) * h;
        PUSH(mem, all, drawn_boxed(mem, -u + shy, AT(p.v, j) + shy, u - shy, AT(p.v, e) - shy, 0.02));
    }
    Lay l = {.step = least(craft_step(b, p.step * 2.2), h / 9.), .out = -under};
    for (int belly = 0; belly < 2; belly++) for (int in = 0; in < (lined > 0. ? 2 : 1); in++) {
        double a = belly ? c : -c, e = belly ? 2. * h - c : c;
        Outlines holes = {0};
        EACH(D2s, o, all) if (lies_in(middle(o), a, v0, e, v1)) PUSH(mem, holes, AGAIN(mem, o));
        D2s part = KEPT(mem, D2s, {{a, v0}}, {{e, v0}}, {{e, v1}}, {{a, v1}});
        if (in) shell_panel(craft_on(b, bone, CABIN), s, part, holes, (Lay){.step = l.step, .out = under + lined, .flip = true});
        else shell_panel(craft_on(b, bone, TRIM), s, part, holes, l);
    }
    // And what one sees of the wall's thickness in an opening.
    if (lined > 0.) EACH(D2s, o, p.holes) {
        D2s l2 = drawn_walked(mem, o, 0.10 * b->coarse);
        if (drawn_area(l2) < 0.) TURNED_ROUND(l2);
        D3s near = {0}, far = {0};
        EACH(D2, q, l2) { D3 at = surf_at(s, q), w = surf_way(s, q); PUSH(mem, near, dmad(at, w, -0.006)); PUSH(mem, far, dmad(at, w, -under - lined - 0.003)); }
        shell_loft(craft_on(b, bone, TRIM), THE(Rings, near, far), true, false, false);
    }
}

// ---- marks
/// Figures without a hole in them, as wide as 0.62 of their height.
static D2s figure(Mem *mem, char c) {
    switch (c) {
    case '1': return KEPT(mem, D2s, {{0.40, 0.}}, {{0.66, 0.}}, {{0.66, 1.}}, {{0.46, 1.}}, {{0.14, 0.80}}, {{0.14, 0.60}}, {{0.40, 0.73}});
    case '2': return KEPT(mem, D2s, {{0., 0.}}, {{1., 0.}}, {{1., 0.18}}, {{0.36, 0.18}}, {{0.94, 0.52}}, {{1., 0.64}}, {{1., 0.86}}, {{0.86, 1.}}, {{0.14, 1.}}, {{0., 0.86}}, {{0., 0.68}}, {{0.26, 0.68}},
        {{0.26, 0.76}}, {{0.34, 0.82}}, {{0.66, 0.82}}, {{0.74, 0.76}}, {{0.74, 0.66}}, {{0., 0.22}});
    case '3': return KEPT(mem, D2s, {{0., 0.14}}, {{0.14, 0.}}, {{0.86, 0.}}, {{1., 0.14}}, {{1., 0.42}}, {{0.90, 0.51}}, {{1., 0.60}}, {{1., 0.86}}, {{0.86, 1.}}, {{0.14, 1.}}, {{0., 0.86}}, {{0., 0.72}}, {{0.26, 0.72}},
        {{0.26, 0.82}}, {{0.74, 0.82}}, {{0.74, 0.60}}, {{0.38, 0.60}}, {{0.38, 0.42}}, {{0.74, 0.42}}, {{0.74, 0.18}}, {{0.26, 0.18}}, {{0.26, 0.28}}, {{0., 0.28}});
    case '5': return KEPT(mem, D2s, {{0., 0.14}}, {{0.14, 0.}}, {{0.86, 0.}}, {{1., 0.14}}, {{1., 0.50}}, {{0.86, 0.64}}, {{0.26, 0.64}}, {{0.26, 0.82}}, {{0.94, 0.82}}, {{0.94, 1.}}, {{0., 1.}}, {{0., 0.46}}, {{0.74, 0.46}},
        {{0.74, 0.18}}, {{0.26, 0.18}}, {{0.26, 0.27}}, {{0., 0.27}});
    default: return KEPT(mem, D2s, {{0.22, 0.}}, {{0.50, 0.}}, {{1., 0.82}}, {{1., 1.}}, {{0., 1.}}, {{0., 0.82}}, {{0.70, 0.82}});   // 7
    }
}
/// Beside a body its first way goes down and its second to the back: read from the left, letters go to the back, from the right to the front.
FlyMarks fly_number(Mem *mem, FlyMarks to, D2 at, double high, const char *digits, bool left, Stuff of) {
    size_t n = strlen(digits);
    double wide = high * 0.62, pitch = wide * 1.28;
    for (size_t i = 0; i < n; i++) {
        D2s o = {0}, l = figure(mem, digits[i]);
        double x0 = ((double)i - ((double)n - 1.) / 2.) * pitch - wide / 2.;
        EACH(D2, p, l) { double x = x0 + p.c[0] * wide, z = (p.c[1] - 0.5) * high; PUSH(mem, o, left ? d2(at.c[0] - z, at.c[1] + x) : d2(-at.c[0] + z, at.c[1] - x)); }
        PUSH(mem, to, ((FlyMark){o, of, -1}));
    }
    return to;
}
FlyMarks fly_rings(Mem *mem, FlyMarks to, D2 at, double r, Stuff outer, Stuff mid, Stuff inner) {
    int first = (int)to.n;
    PUSH(mem, to, ((FlyMark){drawn_disc(mem, at.c[0], at.c[1], r, 28), outer, -1}));
    PUSH(mem, to, ((FlyMark){drawn_disc(mem, at.c[0], at.c[1], r * 0.68, 24), mid, first}));
    if (inner != NO_STUFF) PUSH(mem, to, ((FlyMark){drawn_disc(mem, at.c[0], at.c[1], r * 0.36, 18), inner, first + 1}));
    return to;
}

FlyMarks fly_wing_rings(Mem *mem, const FlyWing *w, double u, double v, double r, Stuff outer, Stuff mid, Stuff inner) {
    FlyMarks m = fly_rings(mem, (FlyMarks){0}, d2(u, v * w->chord), r, outer, mid, inner);
    // Its own breadth there is not the middling one that places are told by.
    double k = w->chord / dlen(dsub(fly_wing_at(w, u, 1., 0.), fly_wing_at(w, u, 0., 0.)));
    EACH(FlyMark, x, m) for (size_t i = 0; i < x.o.n; i++) { double *y = &AT(x.o, i).c[1]; *y = v * w->chord + (*y - v * w->chord) * k; }
    return m;
}

void fly_glaze(Craft *b, const char *bone, const FlyBody *k, D2s hole, double seal, bool pair) {
    car_glaze(b, bone, fly_on(k), AGAIN(b->mem, hole), seal, 0.12);
    if (pair) car_glaze(b, bone, fly_on(k), fly_right(b->mem, hole), seal, 0.12);
}
void fly_bay(Craft *b, const char *bone, Surf s, D2s o, D3 up, double deep, Stuff of) {
    Mem *mem = b->mem;
    o = drawn_walked(mem, o, 0.12 * b->coarse);
    D3s ring = {0}, far = {0};
    EACH(D2, q, o) { D3 p = surf_at(s, q); PUSH(mem, ring, dmad(p, up, 0.004)); PUSH(mem, far, dmad(p, up, deep)); }
    // Seen from outside its walls look inward: rings go up counter-clockwise when the opening is seen from above.
    D3 turn = d3(0., 0., 0.), mid = d3(0., 0., 0.);
    for (size_t i = 0; i < ring.n; i++) { turn = dadd(turn, dcross(AT(ring, i), AT(ring, (i + 1) % ring.n))); mid = dadd(mid, dmul(AT(far, i), 1. / (double)far.n)); }
    if (ddot(turn, up) > 0.) { TURNED_ROUND(ring); TURNED_ROUND(far); }
    // Its floor is flat, so that nothing is left between.
    for (size_t i = 0; i < far.n; i++) { D3 *p = &AT(far, i); *p = dmad(*p, up, ddot(dsub(mid, *p), up)); }
    shell_loft(craft_on(b, bone, of), THE(Rings, ring, far), true, false, true);
}

Stand fly_about(D3 at, D3 way, double deg) {
    Stand f = stand_along(at, way, d3(0.31, 0.92, 0.23)), g = stand_turn(f, 2, deg);
    D3 col[3];
    for (int i = 0; i < 3; i++) SPOT(col, i) = dadd(dadd(dmul(g.x, f.x.c[i]), dmul(g.y, f.y.c[i])), dmul(g.z, f.z.c[i]));
    Stand r = {{{0., 0., 0.}}, col[0], col[1], col[2]};
    r.o = dsub(at, stand_dir(r, at));
    return r;
}
void fly_put(Craft *b, const Craft *o, Stand f) {
    size_t bones = b->bones.n, points = b->points.n;
    craft_put(b, o, f, d3(1., 1., 1.));
    for (size_t i = bones; i < b->bones.n; i++) { D3 *a = &AT(b->bones, i).about; *a = stand_dir(f, *a); }
    double tilt = degrees(atan2(f.y.c[2], f.y.c[1]));
    for (size_t i = points; i < b->points.n; i++) AT(b->points, i).rot.c[0] += tilt;
}
void fly_lid(Craft *b, const char *bone, const char *parent, Surf s, D2s o, Outlines glass, D3 a, D3 e, double deg, Stuff of, bool flip) {
    Mem *mem = b->mem;
    Craft *k = craft_half(b);
    Lay l = craft_lay(b, 0.14);
    l.gap = 0.004; l.r = 0.003; l.deep = 0.024; l.flip = flip;
    Outlines holes = {0};
    EACH(D2s, h, glass) PUSH(mem, holes, AGAIN(mem, h));
    shell_panel(craft_on(k, bone, of), s, AGAIN(mem, o), holes, l);
    EACH(D2s, h, glass) car_glaze(k, bone, s, AGAIN(mem, h), 0.02, 0.12);
    craft_bone(b, bone, parent, dlerp(a, e, 0.5), dunit(dsub(e, a)));
    fly_put(b, k, fly_about(a, dunit(dsub(e, a)), deg));
}

// ---- wings
FlyWing fly_wing(Mem *mem, FlyCuts cuts) {
    FlyWing w = {.cuts = cuts};
    double all = 0., chord = 0.;
    for (size_t i = 0; i < cuts.n; i++) {
        D3 m = dlerp(AT(cuts, i).lead, AT(cuts, i).trail, 0.4);
        if (i) all += dlen(dsub(m, dlerp(AT(cuts, i - 1).lead, AT(cuts, i - 1).trail, 0.4)));
        PUSH(mem, w.far, all);
        chord += dlen(dsub(AT(cuts, i).trail, AT(cuts, i).lead));
    }
    w.chord = chord / (double)cuts.n;
    return w;
}
double fly_wing_long(const FlyWing *w) { return LAST(w->far); }
static FlyCut cut_at(const FlyWing *w, double u) {
    size_t i = 0;
    while (i + 2 < w->far.n && u > AT(w->far, i + 1)) i++;
    FlyCut a = AT(w->cuts, i), b = AT(w->cuts, i + 1);
    double t = (u - AT(w->far, i)) / (AT(w->far, i + 1) - AT(w->far, i));
    return (FlyCut){dlerp(a.lead, b.lead, t), dlerp(a.trail, b.trail, t), mix(a.thick, b.thick, t), mix(a.bend, b.bend, t)};
}
D3 fly_wing_up(const FlyWing *w, double u) {
    FlyCut c = cut_at(w, u);
    D3 span = dsub(dlerp(LAST(w->cuts).lead, LAST(w->cuts).trail, 0.4), dlerp(AT(w->cuts, 0).lead, AT(w->cuts, 0).trail, 0.4));
    return dunit(dcross(span, dsub(c.trail, c.lead)));
}
D3 fly_wing_at(const FlyWing *w, double u, double v, double side) {
    FlyCut c = cut_at(w, u);
    double chord = dlen(dsub(c.trail, c.lead)), x = within(v, 0., 1.);
    double half = 5. * c.thick * (0.2969 * sqrt(x) - 0.1260 * x - 0.3516 * x * x + 0.2843 * x * x * x - 0.1036 * power(x, 4)) * chord + 0.0022 * x;
    if (w->sag > 0.) half -= w->sag * pow(fabs(sin(PI * u / w->rib)), 0.8) * ease(0.04, 0.20, x) * ease(0.995, 0.85, x);
    return dmad(dlerp(c.lead, c.trail, v), fly_wing_up(w, u), 4. * c.bend * x * (1. - x) * chord + side * half);
}

typedef struct { const FlyWing *w; double side; } Face;
static D3 face_at(const void *of, D2 q) { const Face *k = of; return fly_wing_at(k->w, q.c[0], q.c[1] / k->w->chord, k->side); }
/// Where to cut it so that it is as it should be: at each of its own cuts, and no further apart than so.
static Reals stops(Mem *mem, const FlyWing *w, double a, double e, double step) {
    Reals out = {0};
    PUSH(mem, out, a);
    for (size_t i = 0; i <= w->far.n; i++) {
        double to = i < w->far.n ? AT(w->far, i) : e, was = LAST(out);
        if (to >= e || i == w->far.n) to = e;
        if (to <= was + 0.02 && to < e) continue;
        size_t n = place(most(ceil((to - was) / step), 1.));
        for (size_t k = 1; k <= n; k++) PUSH(mem, out, mix(was, to, (double)k / (double)n));
        if (to >= e) break;
    }
    return out;
}
/// Its cut from `v0` to `v1`, over the lower face to the back and along the upper one to the front again.
static D3s cut_ring(Mem *mem, const FlyWing *w, double u, double v0, double v1, size_t n, double thin, double nose) {
    D3s r = {0};
    for (size_t i = 0; i <= n; i++) PUSH(mem, r, fly_wing_at(w, u, mix(v0, v1, (double)i / (double)n), -thin));
    for (size_t i = n + 1; i-- > 0;) PUSH(mem, r, fly_wing_at(w, u, mix(v0, v1, (double)i / (double)n), thin));
    if (nose > 0.) FOR(D2, q, {{0.75, 0.6}}, {{1., 0.}}, {{0.75, -0.6}}) PUSH(mem, r, fly_wing_at(w, u, v0 - nose * q.c[0], thin * q.c[1]));
    return r;
}
static void between(Shell *s, const FlyWing *w, double a, double e, double v0, double v1, size_t n, double thin, double nose, double step) {
    Mem *mem = s->mem;
    Rings rings = {0};
    Reals at = stops(mem, w, a, e, step);
    EACH(double, u, at) PUSH(mem, rings, cut_ring(mem, w, u, v0, v1, n, thin, nose));
    shell_loft(s, rings, true, true, true);
}

typedef struct { const FlyWing *w; double a, e, v0, v1, side; } Cloth;
static D3 cloth_at(const void *of, D2 q) {
    const Cloth *k = of;
    double u = k->side > 0. ? q.c[0] : 1. - q.c[0];
    return fly_wing_at(k->w, mix(k->a, k->e, u), mix(k->v0, k->v1, q.c[1]), k->side);
}

void fly_wing_draw(Craft *b, const char *bone, const FlyWing *w, const FlyHow *how) {
    Mem *mem = b->mem;
    double nose = AT(how->v, 0), hinge = LAST(how->v), a = AT(how->u, 0), e = LAST(how->u), step = craft_step(b, how->step);
    bool well = how->well[1] > how->well[0];
    size_t m = craft_sides(b, 7, 1);
    // The nose piece, bent round the front.
    Reals at = stops(mem, w, a, e, how->cloth ? INFINITY : step * 6.);
    Rings rings = {0};
    EACH(double, u, at) {
        D3s r = {0};
        for (size_t i = 0; i <= m; i++) PUSH(mem, r, fly_wing_at(w, u, nose * power(1. - (double)i / (double)m, 2), 1.));
        for (size_t i = m; i-- > 0;) PUSH(mem, r, fly_wing_at(w, u, nose * power(1. - (double)i / (double)m, 2), -1.));
        // Shut at its back a little further in, where nobody sees it.
        PUSH(mem, r, fly_wing_at(w, u, nose + 0.004, -0.86));
        PUSH(mem, r, fly_wing_at(w, u, nose + 0.004, 0.86));
        PUSH(mem, rings, r);
    }
    shell_loft(craft_on(b, bone, how->nose), rings, true, true, true);
    // Both faces.
    FOR(double, side, 1., -1.) {
        if (how->cloth) {
            for (size_t j = 0; j + 1 < how->v.n; j++) for (size_t i = 0; i + 1 < how->u.n; i++) {
                double u0 = AT(how->u, i), u1 = AT(how->u, i + 1);
                Stuff of = how->of.f(how->of.of, i, j + (side < 0. ? 100 : 0));
                Cloth c = {w, u0, u1, AT(how->v, j), AT(how->v, j + 1), side};
                size_t nu = place(round((u1 - u0) / w->rib)) * (b->coarse > 1.5 ? 2 : 4), nv = craft_sides(b, 5, 1);
                shell_grid(craft_on(b, bone, of), (Surf){cloth_at, &c}, nu ? nu : 1, nv, true);
            }
            continue;
        }
        Face f = {w, side};
        FlyPlates p = {.u = how->u, .of = how->of, .marks = side > 0. ? how->up : how->down, .step = how->step, .gap = 0.0026, .deep = 0.010, .shut = true, .flip = side < 0., .seed = how->seed + (side > 0.)};
        EACH(double, v, how->v) PUSH(mem, p.v, v * w->chord);
        if (well && side < 0.) {
            D2s o = drawn_boxed(mem, how->well[0], how->well[2] * w->chord, how->well[1], how->well[3] * w->chord, 0.10);
            PUSH(mem, p.holes, o);
            fly_bay(b, bone, (Surf){face_at, &f}, o, fly_wing_up(w, how->well[0]), 0.66 * dlen(dsub(fly_wing_at(w, how->well[1], how->well[2], 1.), fly_wing_at(w, how->well[1], how->well[2], -1.))), CABIN);
        }
        fly_plates(b, bone, (Surf){face_at, &f}, &p);
    }
    size_t n = craft_sides(b, 9, 1);
    if (how->cloth) between(craft_on(b, bone, how->trail), w, a + 0.004, e - 0.004, hinge - 0.05, hinge, 1, 0.97, 0., INFINITY);
    else {
        // Dark under the plates, further in where those have fewer points.
        double thin = 0.76;
        Shell *core = craft_on(b, bone, TRIM);
        if (well) {
            if (how->well[0] > a + 0.05) between(core, w, a + 0.004, how->well[0] - 0.03, nose * 0.8, hinge, n, thin, 0., INFINITY);
            between(core, w, how->well[1] + 0.03, e - 0.004, nose * 0.8, hinge, n, thin, 0., INFINITY);
            between(core, w, most(how->well[0] - 0.03, a + 0.004), how->well[1] + 0.03, how->well[3] + 0.03, hinge, n / 2 + 1, thin, 0., INFINITY);
        } else between(core, w, a + 0.004, e - 0.004, nose * 0.8, hinge, n, thin, 0., INFINITY);
    }
    // Its back edge: what moves on bones of its own, what does not between.
    double from = a;
    for (size_t i = 0; i <= how->flaps.n; i++) {
        double to = i < how->flaps.n ? AT(how->flaps, i).a : e;
        if (to - from > 0.02) between(craft_on(b, bone, how->trail), w, from, to, hinge, 1., n / 2 + 1, 1., 0., step * 6.);
        if (i == how->flaps.n) break;
        FlyFlap f = AT(how->flaps, i);
        double chord = dlen(dsub(cut_at(w, f.a).trail, cut_at(w, f.a).lead)), gap = 0.012 / chord, half = dlen(dsub(fly_wing_at(w, f.a, hinge, 1.), fly_wing_at(w, f.a, hinge, -1.))) / 2.;
        D3 p = fly_wing_at(w, f.a, hinge + gap, 0.), q = fly_wing_at(w, f.e, hinge + gap, 0.);
        craft_bone(b, f.bone, bone, dlerp(p, q, 0.5), dunit(dsub(q, p)));
        between(craft_on(b, f.bone, f.of), w, f.a + 0.006, f.e - 0.006, hinge + gap + half * 0.8 / chord, 1., n / 2 + 1, 1., half * 0.8 / chord, step * 6.);
        // What closes the wing before it, seen when it stands up.
        if (!how->cloth) between(craft_on(b, bone, TRIM), w, f.a + 0.002, f.e - 0.002, hinge - 0.03 / chord, hinge - 0.001 / chord, 1, 0.985, 0., step * 6.);
        // Its hinges and the rod that pushes it.
        FOR(double, t, 0.18, 0.82) {
            double u = mix(f.a, f.e, t);
            D3 at_ = fly_wing_at(w, u, hinge, -1.), up = fly_wing_up(w, u);
            fly_strut(b, bone, dmad(at_, up, 0.006), dmad(fly_wing_at(w, u, hinge + 0.045 / chord, -1.), up, -0.012), 0.022, 0.012, up, STEEL);
        }
        from = f.e;
    }
    // Its tip.
    if (how->round > 0.) {
        Rings tip = {0};
        FlyCut c = cut_at(w, e);
        D3 way = dunit(dcross(dsub(c.trail, c.lead), fly_wing_up(w, e)));
        size_t steps = craft_sides(b, 5, 1);
        for (size_t k = 0; k <= steps; k++) {
            double t = (double)k / (double)steps * 1.48, s = cos(t), chord = 1. - 0.62 * (1. - sqrt(s));
            D3s r = cut_ring(mem, w, e, 0., 1., n + 3, 1., 0.);
            D3 mid = dlerp(c.lead, c.trail, 0.46), up = fly_wing_up(w, e);
            for (size_t i = 0; i < r.n; i++) {
                D3 d = dsub(AT(r, i), mid);
                double h = ddot(d, up);
                AT(r, i) = dmad(dadd(dmad(mid, dmad(d, up, -h), chord), dmul(up, h * most(s, 0.08))), way, how->round * sin(t));
            }
            PUSH(mem, tip, r);
        }
        shell_loft(craft_on(b, bone, how->tip), tip, true, true, true);
    }
}

void fly_fillet(Craft *b, const char *bone, const FlyBody *k, const FlyWing *w, double u, double front, double back, Stuff of) {
    Mem *mem = b->mem;
    size_t n = craft_sides(b, 18, 1), across = craft_sides(b, 5, 1);
    Rings rings = {0};
    for (size_t j = 0; j <= across; j++) {
        double t = (double)j / (double)across;
        D3s r = {0};
        // On past its back edge it runs out into the body.
        for (size_t i = n + 5; i-- > 0;) {
            double v = (double)i / (double)n, over = most(v - 1., 0.) * (double)n / 4., wide = mix(front, back, v) * 0.7 * (1. - over * 0.98), high = mix(front * 0.5, back, v) * (1. - over * 0.75);
            D3 out = fly_wing_at(w, u + wide, least(mix(0.015, 0.99, v), 0.99), 1.);
            if (over > 0.) out.c[1] += (v - 1.) * back * 3.4;
            D2 foot = fly_side(k, out.c[1], out.c[2] + 0.004), top = fly_side(k, out.c[1], out.c[2] + high);
            D3 low = surf_at(fly_on(k), foot), up = dmad(surf_at(fly_on(k), top), surf_way(fly_on(k), top), 0.003);
            if (over > 0.) out.c[0] = most(low.c[0] + 0.004, mix(low.c[0], out.c[0], 1. - over));
            low.c[2] = out.c[2] + 0.003;
            PUSH(mem, r, dlerp(dlerp(up, low, t), dlerp(low, dadd(out, d3(0., 0., 0.003)), t), t));
        }
        PUSH(mem, rings, r);
    }
    shell_loft(craft_on(b, bone, of), rings, false, false, false);
}

/// The ring at a body's front, seen from outside, drawn in to its middle by a share and moved along.
static D3s front_ring(Mem *mem, const FlyBody *k, size_t n, double in, double by, double back) {
    D3s r = {0};
    D3 mid = d3(0., 0., 0.);
    for (size_t i = 0; i < n; i++) { D3 p = surf_at(fly_on(k), d2(2. * k->half * ((double)i + 0.5) / (double)n, 0.)); PUSH(mem, r, p); mid = dadd(mid, dmul(p, 1. / (double)n)); }
    for (size_t i = 0; i < n; i++) { D3 *p = &AT(r, i), d = dsub(*p, mid); double l = most(dlen(d), 1e-6); *p = dadd(dmad(mid, d, (l - by) / l * in), d3(0., back, 0.)); }
    return r;
}
void fly_mouth(Craft *b, const char *bone, const FlyBody *k, double lip, double deep, double narrow, Stuff of) {
    Mem *mem = b->mem;
    size_t n = craft_sides(b, 32, 4);
    // Its lip rolls in, then a dark throat to a wall.
    Rings r = {0}, t = {0};
    PUSH(mem, r, front_ring(mem, k, n, 1., -0.0005, 0.02));
    PUSH(mem, r, front_ring(mem, k, n, 1., -0.001, 0.));
    PUSH(mem, r, front_ring(mem, k, n, 1., lip * 0.18, -lip * 0.45));
    PUSH(mem, r, front_ring(mem, k, n, 1., lip * 0.5, -lip * 0.6));
    PUSH(mem, r, front_ring(mem, k, n, 1., lip * 0.85, -lip * 0.4));
    PUSH(mem, r, front_ring(mem, k, n, 1., lip, 0.));
    PUSH(mem, r, front_ring(mem, k, n, 1., lip * 1.1, lip * 1.5));
    PUSH(mem, t, front_ring(mem, k, n, 1., lip * 1.09, lip * 1.4));
    PUSH(mem, t, front_ring(mem, k, n, mix(1., narrow, 0.6), lip * 1.1, deep * 0.5));
    PUSH(mem, t, front_ring(mem, k, n, narrow, lip * 1.1, deep));
    // The body's ring goes down its left: seen from in front that is clockwise.
    D3s f = AT(r, 0);
    D3 turn = d3(0., 0., 0.);
    for (size_t i = 0; i < n; i++) turn = dadd(turn, dcross(AT(f, i), AT(f, (i + 1) % n)));
    if (turn.c[1] > 0.) { EACH(D3s, x, r) TURNED_ROUND(x); EACH(D3s, x, t) TURNED_ROUND(x); }
    shell_loft(craft_on(b, bone, of), r, true, false, false);
    shell_loft(craft_on(b, bone, TRIM), t, true, false, true);
}

void fly_wall(Craft *b, const char *bone, const FlyBody *k, double y, double in, double thick, D2s door, Stuff of) {
    Mem *mem = b->mem;
    D2s o = {0};
    size_t n = craft_sides(b, 36, 4);
    double v = fly_along(k, y);
    for (size_t i = 0; i < n; i++) { D2 q = d2(2. * k->half * (double)i / (double)n, v); D3 p = dmad(surf_at(fly_on(k), q), surf_way(fly_on(k), q), -in); PUSH(mem, o, d2(p.c[0], p.c[2])); }
    bool back = thick < 0.;
    if (back) for (size_t i = 0; i < o.n; i++) AT(o, i).c[0] = -AT(o, i).c[0];
    if (drawn_area(o) < 0.) TURNED_ROUND(o);
    Outlines holes = {0};
    if (door.n) PUSH(mem, holes, door);
    shell_plate(craft_on(b, bone, of), (Stand){d3(0., y, 0.), d3(back ? -1. : 1., 0., 0.), d3(0., 0., 1.), d3(0., back ? 1. : -1., 0.)}, o, holes, fabs(thick), least(0.003, fabs(thick) * 0.3));
}

void fly_floor(Craft *b, const char *bone, const FlyBody *k, double from, double to, double z, double in, double thick, Stuff of) {
    Mem *mem = b->mem;
    D2s o = {0};
    size_t n = craft_sides(b, 16, 5);
    FOR(double, side, 1., -1.) for (size_t i = 0; i <= n; i++) {
        double y = mix(side > 0. ? from : to, side > 0. ? to : from, (double)i / (double)n);
        double w = least(surf_at(fly_on(k), fly_side(k, y, z)).c[0], surf_at(fly_on(k), fly_side(k, y, z - thick)).c[0]) - in;
        if (w > 0.02) PUSH(mem, o, d2(side * w, y));
    }
    if (o.n > 3) shell_slab(craft_on(b, bone, of), HERE, o, z - thick, z, 0.);
}

D3 fly_strung(const void *of, D2 q) {
    const FlyStrung *me = of;
    double u = around(q.c[0] / me->k->half, 2.) * me->rows / 2., v = q.c[1] / me->bays;
    return dmad(surf_at(fly_on(me->k), q), surf_way(fly_on(me->k), q), -me->sag * pow(fabs(sin(PI * u)), 0.7) * (0.75 + 0.25 * fabs(sin(PI * v))) * ease(1., 0.72, q.c[1] / wrap_high(&me->k->w)) * ease(0., 0.06, q.c[1] / wrap_high(&me->k->w)));
}
typedef struct { Surf s; double u0, v0, u1, v1; } Laid;
static D3 laid_on(const void *of, D2 q) { const Laid *me = of; return surf_at(me->s, d2(mix(me->u0, me->u1, q.c[0]), mix(me->v0, me->v1, q.c[1]))); }
void fly_cloth(Craft *b, const char *bone, Surf s, D2 from, D2 to, size_t nu, size_t nv, Stuff of) {
    Laid l = {s, from.c[0], from.c[1], to.c[0], to.c[1]};
    shell_grid(craft_on(b, bone, of), (Surf){laid_on, &l}, nu, nv, true);
}

void fly_down(Craft *whole_, const Craft *b, Stand f) {
    double low = INFINITY;
    EACH(PartAt, p, b->parts) EACH(Tri, t, p->s.t) for (int k = 0; k < 3; k++) low = least(low, stand_of(f, AT(p->s.p, t.v[k])).c[2]);
    if (isfinite(low)) f.o.c[2] -= low;
    fly_put(whole_, b, f);
}

// ---- sewn
/// An edge of a triangle, its ends in order; `turned` when the triangle has them the other way.
typedef struct { D3 a, b; double area; uint32_t part, tri; bool turned; } Hem;
LIST(Hem, Hems);
static int by_at(const D3 *x, const D3 *y) { for (int k = 0; k < 3; k++) if (x->c[k] != y->c[k]) return x->c[k] < y->c[k] ? -1 : 1; return 0; }
static int by_hem(const void *x, const void *y) { const Hem *p = x, *q = y; int o = by_at(&p->a, &q->a); return o ? o : by_at(&p->b, &q->b); }
/// Where an opening comes within a hair of a panel's edge a sliver may lie turned over against its neighbour: the smaller of the two goes.
size_t fly_sewn(Craft *b) {
    size_t sum = 0;
    b->whole = 1u << GLASS;   // two thin sheets, which thinned come through each other
    for (int again = 0; again < 4; again++) {
        Mem own;
        mem_open(&own);
        Hems all = {0};
        for (size_t p = 0; p < b->parts.n; p++) {
            const Shell *s = &AT(b->parts, p)->s;
            for (size_t i = 0; i < s->t.n; i++) {
                Tri t = AT(s->t, i);
                D3 q[3] = {AT(s->p, t.v[0]), AT(s->p, t.v[1]), AT(s->p, t.v[2])};
                double area = dlen(dcross(dsub(q[1], q[0]), dsub(q[2], q[0])));
                for (int k = 0; k < 3; k++) {
                    Hem h = {q[k], q[(k + 1) % 3], area, (uint32_t)p, (uint32_t)i, false};
                    if (by_at(&h.a, &h.b) > 0) { D3 x = h.a; h.a = h.b; h.b = x; h.turned = true; }
                    PUSH(&own, all, h);
                }
            }
        }
        if (all.n) qsort(all.p, all.n, sizeof *all.p, by_hem);
        size_t gone = 0;
        for (size_t i = 0, j; i < all.n; i = j) {
            for (j = i + 1; j < all.n && !by_hem(&AT(all, i), &AT(all, j)); j++) {}
            if (j - i != 2 || AT(all, i).turned != AT(all, i + 1).turned) continue;
            Hem h = AT(all, i).area < AT(all, i + 1).area ? AT(all, i) : AT(all, i + 1);
            AT(AT(b->parts, h.part)->s.t, h.tri).v[1] = AT(AT(b->parts, h.part)->s.t, h.tri).v[0];
            gone++;
        }
        mem_close(&own);
        if (!gone) break;
        sum += gone;
        EACH(PartAt, p, b->parts) {
            size_t to = 0;
            for (size_t i = 0; i < p->s.t.n; i++) if (AT(p->s.t, i).v[0] != AT(p->s.t, i).v[1]) { AT(p->s.t, to) = AT(p->s.t, i); AT(p->s.soft, to) = AT(p->s.soft, i); to++; }
            p->s.t.n = p->s.soft.n = to;
        }
    }
    return sum;
}
