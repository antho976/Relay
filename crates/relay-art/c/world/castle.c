// Towers, a whole castle and aqueducts, of any size: walls are flat stones with real holes in them, so a window is as deep as the wall, and
// everything stands on its own foot: on level ground, or down the flanks of the rock it is given. What repeats is one tower with other
// numbers. The C of src/world/castle.rs.
#include "base/sort.h"
#include "mesh/bvh.h"
#include "world/built.h"

enum { STONE, CARVED, SLATE, GLASS, LIGHT, CASTLE_PARTS };
typedef enum { SPIRE, BATTLEMENTS, FLAT, CROWN } Ends;
/// One tower: where, how high its foot and its wall's top are, and how it ends: in what, and how high that is.
typedef struct { D2 at; double foot, base, wall, r; size_t sides; Ends roof; double tip; bool ribs; size_t storeys; } Tower;
LIST(Tower, Towers);
typedef struct { Works *w; size_t fine; double lit, point; } Mason;
static Draw on(const Mason *b, Map at) { return (Draw){b->w, STONE, CARVED, at, b->fine}; }

/// Where a flat side of something round looks: `a` its way out, `y` metres in from `r` out of the middle.
typedef struct { D2 at; double s, c, r; } Side;
static Side side_of(D2 at, double a, double r) { return (Side){at, sin(a), cos(a), r}; }
static D3 side(const void *of, D3 p) { const Side *q = of; return d3(q->at.c[0] + q->c * (q->r - p.c[1]) - q->s * p.c[0], q->at.c[1] + q->s * (q->r - p.c[1]) + q->c * p.c[0], p.c[2]); }
#define SIDE(...) ((Map){side, &(Side[]){side_of(__VA_ARGS__)}[0]})
/// From one place on the plan to another: x along, y in from the side to the right of the way. Which of what stands there it is, tells
/// how x and y lie before that.
typedef enum { PLAIN, LEFT, RIGHT, FRONT, BACK, WALK, OUTER, INNER } Lie;
typedef struct { D2 a, d; double l, by; Lie lie; } Along;
static Along along_of(D2 a, D2 b) { double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = most(hypot(x, y), 1e-9); return (Along){a, d2(x / l, y / l), l, 0., PLAIN}; }
static D3 along(const void *of, D3 p) {
    const Along *q = of; double x = p.c[0], y = p.c[1];
    switch (q->lie) {
        case PLAIN: break;
        case LEFT: x = p.c[0] + q->l / 2.; y = p.c[1] - q->by; break;
        case RIGHT: x = q->l / 2. - p.c[0]; y = q->by - p.c[1]; break;
        case FRONT: x = p.c[1]; y = -p.c[0]; break;
        case BACK: x = q->l - p.c[1]; y = p.c[0]; break;
        case WALK: x = p.c[0] + q->l / 2.; break;
        case OUTER: x = p.c[0] + q->l / 2.; y = p.c[1] - q->by * 0.28; break;
        case INNER: x = -p.c[0] + q->l / 2.; y = q->by * 1.08 - p.c[1]; break;
    }
    return d3(q->a.c[0] + q->d.c[0] * x - q->d.c[1] * y, q->a.c[1] + q->d.c[1] * x + q->d.c[0] * y, p.c[2]);
}
static Along lying(Along a, Lie lie, double by) { a.lie = lie; a.by = by; return a; }

/// A stretch of flat wall with pointed windows in it, each (middle, half, foot, top): their frames, and what is behind them.
typedef struct { double mid, half, foot, top; } Hole;
static void wall(const Mason *b, double x0, double x1, double z0, double z1, double thick, const Hole *holes, size_t n, Map at) {
    Works *w = b->w; Mem *m = w->m; size_t few = upper_n(b->fine / 2, 3), many = 0; Arch frames[3]; D2s loops[4] = {D2S(d2(x0, z1), d2(x1, z1), d2(x1, z0), d2(x0, z0))};
    for (size_t i = 0; i < n; i++) {
        const Hole *o = &holes[i]; Arch a = gothic_arch(o->half, o->foot, 0., b->point);
        a.x = o->mid;
        a.spring = o->top - gothic_top(&a, 0.);
        if (a.spring <= o->foot + o->half * 0.2 || o->top + o->half * 0.2 > z1 || o->foot - o->half * 0.2 < z0) continue;
        frames[many++] = a;
        loops[many] = gothic_plain(m, &a, 0., few);
    }
    mason_slab(w, STONE, loops, many + 1, 0., thick, at);
    for (size_t i = 0; i < many; i++) {
        const Arch *a = &frames[i]; bool light = NEXT(w->d) < b->lit; double h = a->half, top = gothic_top(a, 0.), deep = least(thick * 0.55, h * 1.2); Draw d = on(b, at);
        mason_slab(w, light ? LIGHT : GLASS, &ALL_OF(d2(a->x - h * 1.1, top + h * 0.1), d2(a->x + h * 1.1, top + h * 0.1), d2(a->x + h * 1.1, a->foot - h * 0.1), d2(a->x - h * 1.1, a->foot - h * 0.1)), 1, deep, deep + thick * 0.12, at);
        gothic_mould(&d, gothic_plain(m, a, h * 0.16, few), false, 0., h * 0.17, h * 0.26);
        if (b->fine <= 5) continue;
        // Two lights and a lobe over them, and a sill.
        gothic_bar(&d, ALL_OF(d2(a->x, a->foot), d2(a->x, a->spring + h * 0.1)), false, deep * 0.6, h * 0.09, h * 0.14);
        if (b->fine > 8) for (int e = -1; e < 2; e += 2) { Arch own = gothic_arch(h * 0.46, a->spring, a->spring - h * 0.1, b->point); own.x = a->x + 0.5 * (double)e * h; gothic_bar(&d, gothic_line(m, &own, 0., few, NULL, 0), false, deep * 0.6, h * 0.07, h * 0.12); }
        gothic_block(&d, d3(a->x - h * 1.35, -h * 0.34, a->foot - h * 0.36), d3(a->x + h * 1.35, thick * 0.3, a->foot - h * 0.04));
    }
}
/// Stones with gaps between them on the edge of a wall that is `l` long, from z up.
static void teeth(const Mason *b, double l, double z, double thick, Map at) {
    double tooth = most(0.85, thick * 0.9), gap = most(0.65, thick * 0.7), high = most(0.95, thick); size_t n = many_of(most(floor((l + gap) / (tooth + gap)), 1.)); double step = l / (double)n, own = step - gap, cap = own * 0.06; Draw d = on(b, at);
    for (size_t i = 0; i < n; i++) {
        double x = ((double)i + 0.5) * step - l / 2.;
        gothic_block(&d, d3(x - own / 2., 0., z), d3(x + own / 2., thick, z + high));
        if (b->fine > 5) gothic_wedge(&d, x - own / 2. - cap, x + own / 2. + cap, ALL_OF(d2(-cap, z + high), d2(thick + cap, z + high), d2(thick / 2., z + high + thick * 0.45)));
    }
}
static D3 rounded(const void *of, D3 p) { const Side *q = of; return d3(q->at.c[0] + p.c[0] * q->c - p.c[1] * q->s, q->at.c[1] + p.c[0] * q->s + p.c[1] * q->c, p.c[2]); }
/// Something round with flat sides, one of them to -y. `mason_turned` halves its sides for afar; these are as few as they can be.
static void round_put(const Mason *b, size_t part, D2 at, size_t sides, D2s prof) { Side q = side_of(at, PI64 / 2. + PI64 / (double)sides, 0.); mason_turned(b->w, part, prof, sides << b->w->level, (Swell){0}, (Map){rounded, &q}); }
/// A course that stands out of something with so many flat sides, `r` to its corners.
static void course(const Mason *b, D2 at, double r, size_t sides, double z, double high, double out) { round_put(b, CARVED, at, sides, ALL_OF(d2(0., z), d2(r, z), d2(r + out, z + high * 0.45), d2(r + out, z + high * 0.8), d2(r, z + high), d2(0., z + high))); }

/// What a tower ends in: a gallery on corbels, and over it teeth or a roof.
static double way_of(const Tower *t, size_t k) { return -PI64 / 2. + TAU64 * (double)k / (double)t->sides; }
static void crown(const Mason *b, const Tower *t, double z, double wide_) {
    size_t n = t->sides; double flat = t->r, turn = PI64 / (double)n, k = 1. / cos(turn), grown = 1.20, r = flat * k, out = flat * grown, lip = t->wall;
    round_put(b, STONE, t->at, n, ALL_OF(d2(0., z - flat * 0.02), d2(r * 1.01, z - flat * 0.02), d2(r * 1.03, z + flat * 0.06), d2(out * k, lip - flat * 0.10), d2(out * k, lip), d2(0., lip)));
    if (b->fine > 5) {
        size_t many = within_n(many_of(round(wide_ / (flat * 0.24))), 2, 7);
        for (size_t j = 0; j < n; j++) {
            Side to = side_of(t->at, way_of(t, j), flat); Draw d = on(b, (Map){side, &to});
            for (size_t i = 0; i < many; i++) {
                double x = (((double)i + 0.5) / (double)many - 0.5) * wide_ * 1.06, h = wide_ / (double)many * 0.24;
                gothic_wedge(&d, x - h, x + h, ALL_OF(d2(flat * 0.05, z - flat * 0.10), d2(-flat * 0.03, z - flat * 0.08), d2(-(grown - 0.97) * flat, lip - flat * 0.09), d2(flat * 0.05, lip - flat * 0.09)));
            }
        }
    }
    double over = wide_ * grown, thick = within(flat * 0.16, 0.14, 0.7), breast = least(flat * 0.34, 1.2);
    course(b, t->at, out * k * 1.005, n, lip - flat * 0.04, flat * 0.09, flat * 0.05);
    if (t->roof == FLAT) return;
    // A breast-high wall round it.
    for (size_t j = 0; j < n; j++) {
        Side to = side_of(t->at, way_of(t, j), out);
        wall(b, -over / 2., over / 2., lip, lip + breast, thick, NULL, 0, (Map){side, &to});
        if (t->roof != CROWN) teeth(b, over, lip + breast, thick, (Map){side, &to});
    }
    if (t->roof == BATTLEMENTS) return;
    double foot = lip + breast * 0.3, high = t->tip, r1 = flat * (t->roof == SPIRE ? 0.98 : 0.80);
    // A pinnacle on every corner of it, joined to the spire's foot.
    if (t->roof == CROWN) for (size_t j = 0; j < n; j++) { Side to = side_of(t->at, way_of(t, j) + turn, out * k - flat * 0.10); Draw d = on(b, (Map){side, &to}); gothic_pinnacle(&d, 0., flat * 0.02, lip, flat * 0.10, flat * 1.35); }
    // A drum with small windows, then the roof: flat at its eaves, then straight up to a point.
    double drum = high * 0.10, w2 = 2. * r1 * 0.94 * tan(turn), e = r1 * k; Draw d = on(b, FLAT_);
    for (size_t i = 0; i < n; i++) { double h = w2 * 0.17; Side to = side_of(t->at, way_of(t, i), r1 * 0.94); wall(b, -w2 / 2., w2 / 2., foot, foot + drum, thick, &(Hole){0., h, foot + drum * 0.22, foot + drum * 0.82}, i % 2 == 0 && h > 0.08 && drum > h * 4., (Map){side, &to}); }
    round_put(b, SLATE, t->at, n, ALL_OF(d2(0., foot + drum - e * 0.02), d2(e * 1.13, foot + drum - e * 0.10), d2(e * 1.15, foot + drum - e * 0.05), d2(e * 0.94, foot + drum + e * 0.20), d2(e * 0.74, foot + drum + (high - drum) * 0.20), d2(e * 0.045, foot + high * 0.97), d2(0., foot + high * 0.97)));
    gothic_finial(&d, t->at.c[0], t->at.c[1], foot + high * 0.965, least(e * 0.55, high * 0.12));
    // Little gables that look out of the roof.
    if (b->fine > 5 && flat > 1.5) for (size_t j = 1; j < n; j += 2) {
        double up = foot + drum + (high - drum) * 0.09, h = flat * 0.15, tall = flat * 0.62; Side to = side_of(t->at, way_of(t, j), r1 * 0.98);
        d = on(b, (Map){side, &to});
        wall(b, -h, h, up - tall * 0.3, up + tall * 0.62, flat * 0.5, &(Hole){0., h * 0.55, up - tall * 0.02, up + tall * 0.52}, 1, d.at);
        gothic_front(&d, d2(-h * 1.3, up + tall * 0.60), d2(h * 1.3, up + tall * 0.60), d2(0., up + tall * 1.25), -flat * 0.05, flat * 0.62, SLATE);
        gothic_finial(&d, 0., -flat * 0.02, up + tall * 1.22, h * 0.9);
    }
}
static void tower(const Mason *b, const Tower *t) {
    // From the middle to a flat side, and to a corner.
    size_t n = t->sides; double half = PI64 / (double)n, flat = t->r, r = t->r / cos(half), wide_ = 2. * flat * tan(half), high = t->wall - t->base;
    // Its foot goes down into what it stands on, wider the deeper.
    double down = most(t->base - t->foot, 0.01), skirt = least(high * 0.10, flat * 1.2);
    round_put(b, STONE, t->at, n, ALL_OF(d2(0., t->foot), d2(r * 1.05 + least(down * 0.10, r * 0.9), t->foot), d2(r * 1.16, t->base), d2(r * 1.02, t->base + skirt), d2(0., t->base + skirt)));
    course(b, t->at, r * 1.01, n, t->base + skirt, flat * 0.10, flat * 0.07);
    if (t->ribs) for (size_t k = 0; k < n; k += n > 5 ? 2 : 1) {
        Side to = side_of(t->at, way_of(t, k) + half, flat); Draw d = on(b, (Map){side, &to}); double x = wide_ * 0.13, o = flat * 0.42, top = t->base + high * 0.52, foot = o + (t->base - t->foot) * 0.16;
        gothic_wedge(&d, -x * 1.15, x * 1.15, ALL_OF(d2(-foot, t->foot), d2(flat * 0.5, t->foot), d2(flat * 0.5, t->base + high * 0.24), d2(-o * 0.72, t->base + high * 0.24), d2(-o, t->base + high * 0.24 - o * 0.6)));
        gothic_wedge(&d, -x, x, ALL_OF(d2(-o * 0.70, t->base), d2(flat * 0.4, t->base), d2(flat * 0.4, top + o * 1.5), d2(-o * 0.02, top + o * 1.5), d2(-o * 0.66, top)));
    }
    // Its storeys, each side a slab with its windows.
    double z0 = t->base + skirt, z1 = t->wall - flat * 0.35; size_t floors = t->storeys ? t->storeys : many_of(most(round((z1 - z0) / within(flat * 2.6, 3.4, 16.)), 1.)); double step = (z1 - z0) / (double)floors, thick = within(flat * 0.24, 0.12, 2.4);
    for (size_t f = 0; f < floors; f++) {
        double lo = z0 + step * (double)f, hi = z0 + step * (double)(f + 1);
        for (size_t k = 0; k < n; k++) {
            // More of them the higher up, and never all.
            bool there = (k + f) % 2 == 0 && NEXT(b->w->d) < 0.45 + 0.5 * (double)(f + 1) / (double)floors; double h = least(least(wide_ * 0.20, step * 0.16), 1.6), tall = least(h * 5.5, step * 0.66), foot = lo + (step - tall) * 0.5; Side to = side_of(t->at, way_of(t, k), flat);
            wall(b, -wide_ / 2., wide_ / 2., lo, hi, thick, &(Hole){0., h, foot, foot + tall}, there && h > 0.08, (Map){side, &to});
        }
        if (f) course(b, t->at, r * 1.004, n, lo - flat * 0.03, flat * 0.09, flat * 0.055);
    }
    // A shaft up every corner.
    if (b->fine > 5 && flat > 1.2 && n > 4) for (size_t k = 0; k < n; k++) { Side to = side_of(t->at, way_of(t, k) + half, r); Draw d = on(b, (Map){side, &to}); gothic_roll(&d, ALL_OF(d2(0., z0), d2(0., z1)), false, 0., flat * 0.055, NULL); }
    crown(b, t, z1, wide_);
}

/// A great hall from a to b: windows between buttresses, a steep roof, a gable with a rose at both ends.
static void hall(const Mason *b, D2 from, D2 to_, double wide_, double foot, double base, double eaves, double ridge) {
    Works *w = b->w; Along to = along_of(from, to_); double l = to.l, half = wide_ / 2.; size_t bays = many_of(most(round(l / (wide_ * 0.42)), 2.)); double bay = l / (double)bays, thick = most(wide_ * 0.07, 0.4), up_ = eaves - base;
    for (int e = 0; e < 2; e++) {
        // Each long side seen from outside.
        Along own = lying(to, e ? RIGHT : LEFT, half); Draw d = on(b, (Map){along, &own}); double z0 = base + up_ * 0.06;
        for (size_t i = 0; i < bays; i++) {
            double x0 = ((double)i / (double)bays - 0.5) * l, x1 = ((double)(i + 1) / (double)bays - 0.5) * l, h = least(bay * 0.24, up_ * 0.12);
            wall(b, x0, x1, z0, eaves, thick, &(Hole){(x0 + x1) / 2., h, z0 + (eaves - z0) * 0.24, z0 + (eaves - z0) * 0.90}, 1, d.at);
        }
        gothic_wedge(&d, -l / 2., l / 2., ALL_OF(d2(-thick * 0.8 - (base - foot) * 0.08, foot), d2(thick * 1.4, foot), d2(thick * 1.4, z0), d2(-thick * 0.1, z0), d2(-thick * 0.8, z0 - thick)));
        for (int i = 0; i < 2; i++) { double z = i ? z0 + (eaves - z0) * 0.17 : eaves, h = i ? thick * 0.3 : thick * 0.55; gothic_mould(&d, ALL_OF(d2(-l / 2., z), d2(l / 2., z)), false, 0., h * 0.6, h); }
        for (size_t i = 0; i <= bays; i++) {
            double x = ((double)i / (double)bays - 0.5) * l, h = bay * 0.10, o = wide_ * 0.13;
            gothic_wedge(&d, x - h, x + h, ALL_OF(d2(-o * 1.5 - (base - foot) * 0.14, foot), d2(thick, foot), d2(thick, base + up_ * 0.45), d2(-o, base + up_ * 0.45), d2(-o * 1.5, base + up_ * 0.38)));
            gothic_wedge(&d, x - h * 0.86, x + h * 0.86, ALL_OF(d2(-o, base), d2(thick, base), d2(thick, eaves - thick * 0.4), d2(-o * 0.30, eaves - thick * 0.4), d2(-o, base + up_ * 0.80)));
            gothic_pinnacle(&d, x, -o * 0.46, base + up_ * 0.82, h * 0.62, up_ * 0.46);
        }
    }
    for (int e = 0; e < 2; e++) {
        // The gable's whole wall, its rose, and three windows under it.
        Along own = lying(to, e ? BACK : FRONT, 0.); Draw d = on(b, (Map){along, &own}); double up = ridge + thick * 0.8, q = least(half * 0.42, (ridge - eaves) * 0.42), h = half * 0.17, lo = base + up_ * 0.24, hi = base + up_ * 0.80, sill = eaves - (ridge - eaves) * 0.28; D2 c = d2(0., eaves + (ridge - eaves) * 0.18), ring[24]; size_t n = b->fine * 2;
        for (size_t k = 0; k < n; k++) { double a = TAU64 * (double)k / (double)n; ring[k] = d2(c.c[0] + cos(a) * q, c.c[1] + sin(a) * q); }
        wall(b, -half, half, foot, sill, thick, (const Hole[]){{-half * 0.5, h, lo, hi}, {0., h, lo, hi}, {half * 0.5, h, lo, hi}}, 3, d.at);
        mason_slab(w, STONE, (const D2s[]){ALL_OF(d2(-half, sill), d2(-half, eaves), d2(0., up), d2(half, eaves), d2(half, sill)), {ring, n, 0}}, 2, 0., thick, d.at);
        mason_slab(w, b->lit > 0. ? LIGHT : GLASS, &ALL_OF(d2(-q, c.c[1] + q), d2(q, c.c[1] + q), d2(q, c.c[1] - q), d2(-q, c.c[1] - q)), 1, thick * 0.6, thick * 0.75, d.at);
        gothic_rose(&d, c, q, 8, thick * 0.35, q * 0.045, q * 0.09);
        for (int s = -1; s < 2; s += 2) {
            D2 p = d2((double)s * half * 1.04, eaves), t = d2(0., up + thick * 0.4);
            gothic_mould(&d, ALL_OF(p, t), false, 0., thick * 0.35, thick * 0.5);
            if (b->fine > 5) gothic_crockets(&d, p, t, 0., half * 0.12, 7);
            gothic_pinnacle(&d, (double)s * half, thick * 0.3, eaves - half * 0.1, half * 0.10, half * 1.1);
        }
        gothic_finial(&d, 0., thick * 0.4, up, half * 0.40);
    }
    // Its roof, and a crest along the ridge.
    double t = thick * 0.6;
    for (int e = -1; e < 2; e += 2) {
        Section rows[2]; double us[2] = {0., l}, far = (double)e * (half + thick * 0.5);
        for (int i = 0; i < 2; i++) { double x = i ? l - thick * 0.6 : thick * 0.6; rows[i] = (Section){{along(&to, d3(x, 0., ridge - t)), along(&to, d3(x, far, eaves - t * 0.6)), along(&to, d3(x, far, eaves + t * 0.2)), along(&to, d3(x, 0., ridge + t * 0.2))}}; }
        mason_strap(w, SLATE, (Sections){rows, 2, 0}, (Reals){us, 2, 0});
    }
    if (b->fine <= 5) return;
    size_t n = many_of(within(l / (wide_ * 0.09), 4., 90.)); Draw d = on(b, (Map){along, &to});
    for (size_t i = 0; i < n; i++) { double x = thick + (l - 2. * thick) * ((double)i + 0.5) / (double)n, s = wide_ * 0.018; gothic_block(&d, d3(x - s, -s, ridge - s), d3(x + s, s, ridge + s * (i % 4 ? 3. : 6.))); }
}
/// The way through a wall: how high its floor lies, and how high its gatehouse is; none: 0.
typedef struct { double z, high; } Gateway;
static Arch way_arch(const Gateway *q, double point) { return gothic_arch(q->high * 0.30, q->z, q->z + q->high * 0.42, point); }
/// Its gate: a face of stone round the way through, before the wall.
static void gate(const Mason *b, const Gateway *q, double foot, double thick, Map at) {
    Mem *m = b->w->m; Draw d = on(b, at); Arch a = way_arch(q, b->point); double h = q->high, z = q->z; D2s hole = gothic_plain(m, &a, 0., b->fine), face = {0};
    // The way goes down to its foot, so the outline goes up round it.
    PUSH(m, face, d2(-h * 0.55, z));
    PUSH(m, face, d2(-a.half, z));
    for (size_t i = 1; i + 1 < hole.n; i++) PUSH(m, face, hole.p[i]);
    PUSH(m, face, d2(a.half, z));
    PUSH(m, face, d2(h * 0.55, z));
    PUSH(m, face, d2(h * 0.55, z + h * 1.05));
    PUSH(m, face, d2(-h * 0.55, z + h * 1.05));
    mason_slab(b->w, STONE, &face, 1, -thick * 0.55, thick * 0.02, d.at);
    for (int i = 0; i < 2; i++) { double k = i ? 0.03 : 0.035; gothic_mould(&d, gothic_plain(m, &a, h * (i ? 0.11 : 0.04), b->fine), false, -thick * 0.55, h * k, h * k * 1.4); }
    // What it stands on, down to where the wall does.
    gothic_block(&d, d3(-h * 0.60, -thick * 0.62, least(foot, z - thick * 0.1)), d3(h * 0.60, thick * 0.02, z));
}
/// A wall one walks on, from a to b, its foot at `f`, its outside to the right.
static void rampart(const Mason *b, D2 from, D2 to_, double f, double top, double thick, const Gateway *way) {
    Along to = along_of(from, to_), own = lying(to, WALK, 0.); double l = to.l, edge = thick * 0.26; Draw d = on(b, (Map){along, &own});
    if (l < thick * 2.) return;
    D2s loops[2] = {ALL_OF(d2(-l / 2., top), d2(l / 2., top), d2(l / 2., f), d2(-l / 2., f))};
    // One can walk through where its gate is.
    if (way) { Arch a = way_arch(way, b->point); loops[1] = gothic_plain(b->w->m, &a, 0., b->fine); gate(b, way, f, thick, d.at); }
    mason_slab(b->w, STONE, loops, way ? 2 : 1, 0., thick, d.at);
    for (size_t i = 0, n = many_of(most(round(l / most(thick * 5., 5.)), 1.)); i < n; i++) {
        double x = (((double)i + 0.5) / (double)n - 0.5) * l, low = f + (f - f) * ((double)i + 0.5) / (double)n, h = thick * 0.42, o = thick * 0.7;
        if (way && fabs(x) < way->high * 0.62 + h) continue;             // none stands in the way
        gothic_wedge(&d, x - h, x + h, ALL_OF(d2(-o - (top - low) * 0.10, low), d2(thick * 0.5, low), d2(thick * 0.5, top - thick), d2(-o * 0.1, top - thick), d2(-o, top - thick * 2.4)));
    }
    // Little arches carry what the walk stands out.
    if (b->fine > 5) {
        double step = thick * 0.75; size_t n = many_of(most(round(l / step), 1.));
        for (size_t i = 0; i <= n; i++) { double x = ((double)i / (double)n - 0.5) * l, h = step * 0.16; gothic_wedge(&d, x - h, x + h, ALL_OF(d2(thick * 0.1, top - thick * 0.62), d2(-thick * 0.05, top - thick * 0.58), d2(-thick * 0.28, top - thick * 0.05), d2(thick * 0.1, top - thick * 0.05))); }
    }
    gothic_block(&d, d3(-l / 2., -thick * 0.30, top - thick * 0.06), d3(l / 2., thick * 1.1, top + thick * 0.12));
    for (int e = 0; e < 2; e++) {
        Along line = lying(to, e ? INNER : OUTER, thick);
        wall(b, -l / 2., l / 2., top + thick * 0.1, top + thick * 0.1 + 0.9, edge, NULL, 0, (Map){along, &line});
        teeth(b, l, top + thick * 0.1 + 0.9, edge, (Map){along, &line});
    }
}

/// The rock a castle stands on: how high it is under each place, as seen from the castle's own middle; and over its whole plan, the
/// highest first.
typedef struct { double high; D2 at; } Cell;
LIST(Cell, Cells);
typedef struct { bool is; Wide rock; double high, cell; D2 shift; Cells cells; } Seat;
static double height_at(const Seat *g, D2 p, double low) {
    V3 o = v3((float)(p.c[0] + g->shift.c[0]), (float)(p.c[1] + g->shift.c[1]), (float)g->high + 1.f); Hit h;
    return g->is && wide_ray(&g->rock, o, v3(0.f, 0.f, -1.f), 1e6f, &h) ? (double)(o.c[2] - h.t) : low;
}
static Why seat_of(Mem *m, const RShape *s, const WorldNeeds *needs, Seat *g) {
    *g = (Seat){.cell = 1.};
    if (!s) return NULL;
    // Its walls go down into it by metres: the large shape is enough, and sooner there.
    RShape far = last_coarser(m, s, 2); Mesh of, at; Box3 box; Why why = needs->thinned(needs->of, m, &far, 120000, &of);
    if (why) return why;
    at = mesh_weld(m, &of, 1e-6f, needs->threads);
    of = mesh_triangulate(m, &at);
    if (!mesh_box(&of, &box)) return "world.castle(on=) is of nothing";
    Bvh tree = bvh_new(m, mesh_tri3s(m, of.at, of.corners), needs->threads);
    g->is = true;
    g->rock = bvh_wide(m, &tree, needs->threads);
    g->high = (double)box.hi.c[2];
    double size[2]; Keyeds by = {0}, spare = {0}; Cells all = {0};
    for (int k = 0; k < 2; k++) size[k] = (double)(box.hi.c[k] - box.lo.c[k]);
    g->cell = size[0] * size[1] / 4096.;
    for (uint32_t i = 0; i < 4096; i++) {
        D2 p; double h;
        for (int k = 0; k < 2; k++) p.c[k] = (double)box.lo.c[k] + size[k] * ((double)(k ? i / 64 : i % 64) + 0.5) / 64.;
        h = height_at(g, p, 0.);
        PUSH(m, all, (Cell){h, p});
        // The highest first, as `total_cmp` has them turned round.
        int64_t bits; memcpy(&bits, &h, 8); bits ^= (int64_t)((uint64_t)(bits >> 63) >> 1);
        PUSH(m, by, (Keyed){~((uint64_t)bits ^ (uint64_t)1 << 63), i});
    }
    sort_keyed(m, &by, &spare, 1);
    for (size_t i = 0; i < by.n; i++) PUSH(m, g->cells, all.p[by.p[i].v]);
    return NULL;
}
/// The lowest of what is under a ring of places round `at`, not lower than `low`.
static double under(const Seat *g, D2 at, double r, double low) {
    double o = 1.7976931348623157e308;
    if (!g->is) return 0.;
    for (int k = 0; k < 7; k++) { double a = TAU64 * (double)k / 6.; o = least(o, height_at(g, k == 6 ? at : d2(at.c[0] + cos(a) * r, at.c[1] + sin(a) * r), low)); }
    return most(o, low);
}
static double deep_of(const RCastle *c, double w) { return c->size.c[1] > 0. ? c->size.c[1] : w * 0.85; }
/// How high up it is still so large as the yards of one so wide: a third of its plan; the rest hangs over the flanks on its own walls.
static double yard_of(const Seat *g, const RCastle *c, double w) { size_t i = many_of(w * deep_of(c, w) * 0.30 / g->cell); return i < g->cells.n ? g->cells.p[i].high : 0.; }
/// Where a castle stands on it: how wide and deep it is, and how high its yards lie.
static Why seated(Mem *m, Seat *g, const RCastle *c, double out[3]) {
    double w = c->size.c[0], high = c->size.c[2], z = 0.;
    out[0] = w; out[1] = deep_of(c, w); out[2] = 0.;
    if (!g->is) return NULL;
    if (w > 0.) z = yard_of(g, c, w);
    else {
        // As wide as it can be with its yards up in the last part of the rock.
        int k = 0;
        for (; k < 24; k++) { w = high * (1. - 0.03 * (double)k); z = yard_of(g, c, w); if (z >= g->high * 0.66) break; }
        if (k == 24) { w = high * 0.31; z = yard_of(g, c, w); }
    }
    if (z < g->high * 0.4) {
        size_t n = 0;
        for (size_t i = 0; i < g->cells.n; i++) n += g->cells.p[i].high >= g->high * 0.5;
        return wild_why(m, "world.castle(on=): the rock is %.0f metres across half way up it, and a castle %.0f wide needs %.0f: a smaller height= or width=, or a broader rock: \"mount\", \"butte\", \"plateau\", \"pillar\"", 2. * sqrt((double)n * g->cell / PI64), w, sqrt(w * deep_of(c, w) * 0.30 * 4. / PI64));
    }
    double sum[2] = {-0., -0.}; size_t n = 0;
    for (size_t i = 0; i < g->cells.n; i++) if (g->cells.p[i].high >= z) { n++; for (int k = 0; k < 2; k++) sum[k] += g->cells.p[i].at.c[k]; }
    for (int k = 0; k < 2; k++) g->shift.c[k] = sum[k] / (double)upper_n(n, 1);
    out[0] = w; out[1] = deep_of(c, w); out[2] = z;
    return NULL;
}

typedef struct { Mem *m; const RCastle *c; const Seat *g; double low; Towers all; } Plan;
static double foot_of(const Plan *q, D2 at, double r) { return q->g->is ? under(q->g, at, r, q->low) - least(q->c->root, r) : -q->c->root; }
static Ends roof_of(const RCastle *c) { return IS(c->roof, "battlements") ? BATTLEMENTS : IS(c->roof, "flat") ? FLAT : IS(c->roof, "crown") ? CROWN : SPIRE; }
static void put(Plan *q, D2 at, double h, double r, size_t sides, Ends roof, double tip, bool ribs, double base) {
    if (roof == BATTLEMENTS || roof == FLAT) tip = 0.;
    PUSH(q->m, q->all, (Tower){.at = at, .foot = least(foot_of(q, at, r * 1.1), base), .base = base, .wall = base + h - tip, .r = r, .sides = sides, .roof = roof, .tip = tip, .ribs = ribs});
}
static D2 halfway(D2 a, D2 b) { return d2((a.c[0] + b.c[0]) / 2., (a.c[1] + b.c[1]) / 2.); }
static double lowest(const Plan *q, D2 a, D2 b, double r) { double x = foot_of(q, a, r), y = foot_of(q, b, r), z = foot_of(q, halfway(a, b), r); return least(least(x, y), z); }
/// Gives how far its middle is from the rock's.
static Why castle(const Mason *b, const RCastle *c, const WorldNeeds *needs, D2 *shift) {
    Mem *m = b->w->m; Seat ground; double high = c->size.c[2], got[3]; Why why = seat_of(m, c->on, needs, &ground);
    if (why || (why = seated(m, &ground, c, got))) return why;
    double wide_ = got[0], deep = got[1], yard = got[2], r0 = least(least(wide_, deep) * 0.105, high * 0.075), thick = within(r0 * 0.34, 0.6, 4.); Rolls luck = rolls_new(c->seed, 0xCA57); Ends roof = roof_of(c); Plan q = {.m = m, .c = c, .g = &ground, .low = yard - high * (c->on ? 1.1 : 0.) - c->root};
    // The great tower, and four slender ones that lean on it.
    put(&q, d2(0., deep * 0.03), high, r0, 8, roof == BATTLEMENTS ? BATTLEMENTS : CROWN, high * 0.40, true, yard);
    for (int k = 0; k < 4; k++) { double a = PI64 / 4. + PI64 / 2. * (double)k, h = high * (0.72 - 0.10 * (double)k + FROM(luck, -0.03, 0.03)); put(&q, d2(cos(a) * r0 * 1.7, deep * 0.03 + sin(a) * r0 * 1.7), h, r0 * 0.44, 8, roof, h * 0.30, false, yard); }
    // Halls that cross under it, a third of its height.
    double w1 = wide_ * 0.15, eaves = yard + high * 0.20, ridge = yard + high * 0.34;
    const struct { D2 p, q; double w, k; } HALLS[3] = {{d2(-wide_ * 0.30, deep * 0.03), d2(wide_ * 0.30, deep * 0.03), w1, 1.}, {d2(0., -deep * 0.27), d2(0., deep * 0.30), w1 * 0.92, 0.94}, {d2(wide_ * 0.13, deep * 0.24), d2(wide_ * 0.34, deep * 0.20), w1 * 0.6, 0.62}};
    for (int i = 0; i < 3; i++) hall(b, HALLS[i].p, HALLS[i].q, HALLS[i].w, least(lowest(&q, HALLS[i].p, HALLS[i].q, HALLS[i].w * 0.6), yard), yard, yard + (eaves - yard) * HALLS[i].k, yard + (ridge - yard) * HALLS[i].k);
    // Two rings of towers, the outer lower; the outer ones are joined by walls.
    size_t n = upper_n(c->n, 5), outer = within_n(many_of(round((double)n * 0.42)), 5, 60), inner = n > outer + 5 ? n - (outer + 5) : 0, from;
    for (size_t k = 0; k < inner; k++) {
        double a = TAU64 * ((double)k + FROM(luck, -0.22, 0.22)) / (double)inner + 0.35, far = FROM(luck, 0.25, 0.37), h = high * (0.74 - 0.95 * (far - 0.22)) * FROM(luck, 0.62, 1.), r = r0 * FROM(luck, 0.34, 0.66); size_t sides = FROM(luck, 0., 1.) < 0.3 ? 4 : 8;
        put(&q, d2(cos(a) * wide_ * far, sin(a) * deep * far), h, r, sides, roof, least(h * FROM(luck, 0.26, 0.36), r * 9.), true, yard);
    }
    from = q.all.n;
    for (size_t k = 0; k < outer; k++) {
        double a = -PI64 / 2. + TAU64 * ((double)k + 0.5 + FROM(luck, -0.10, 0.10)) / (double)outer, far = FROM(luck, 0.45, 0.49); D2 at = d2(cos(a) * wide_ * far, sin(a) * deep * far);
        // On the flank of a rock it stands lower than the yard.
        double base = c->on ? within(under(&ground, at, 0., q.low) + r0 * 0.4, yard - high * 0.34, yard) : yard, h = high * FROM(luck, 0.22, 0.42) + (yard - base) * 0.6, r = r0 * FROM(luck, 0.46, 0.74);
        if (FROM(luck, 0., 1.) < 0.25) put(&q, at, h, r, 8, BATTLEMENTS, 0., true, base);
        else put(&q, at, h, r, 8, roof, least(h * FROM(luck, 0.30, 0.42), r * 6.), true, base);
    }
    // Seen from outside the way from one to the next is to the right.
    // The last of them runs along the front, and has the gate; as high as the walk's corbels leave it.
    for (size_t k = 0; k < outer; k++) {
        const Tower *s = &AT(q.all, from + k), *t = &AT(q.all, from + (k + 1) % outer); double z = (s->base + t->base) / 2., tall = high * 0.115; Gateway way = {z, least(high * 0.10, (tall - thick * 0.70) / 1.06)};
        bool goes = k + 1 == outer && way.high > 0. && hypot(t->at.c[0] - s->at.c[0], t->at.c[1] - s->at.c[1]) > way.high * 1.3 + s->r + t->r;
        rampart(b, s->at, t->at, lowest(&q, s->at, t->at, thick), z + tall, thick, goes ? &way : NULL);
    }
    for (size_t i = 0; i < q.all.n; i++) tower(b, &q.all.p[i]);
    *shift = ground.shift;
    return NULL;
}

static D3 mirrored(const void *of, D3 p) { double e = *(const double *)of; return d3(p.c[0] * e, p.c[1] * e, p.c[2]); }
/// Rows of arches on piers, its middle over the origin, the way on top level.
static void aqueduct(const Mason *b, const RCastle *c) {
    Mem *m = b->w->m; double long_ = c->size.c[0], deep = c->size.c[1], high = c->size.c[2], bay, z = 0., all = -0., way = high * 0.05; size_t n = upper_n(c->n, 1), rows = upper_n(c->tiers, 1), fine = b->fine;
    bay = long_ / (double)n;
    // Each row lower than the one under it, and as many arches or twice as many.
    for (size_t k = 0; k < rows; k++) all += raised(0.62, (uint32_t)k);
    for (size_t k = 0; k < rows; k++) {
        double tall = (high - way) * raised(0.62, (uint32_t)k) / all; size_t many = k + 1 == rows && rows > 1 ? n * 2 : n; double own = long_ / (double)many, pier = own * 0.13, thick = deep * (1. - 0.16 * (double)k), low = k ? z : z - c->root; Arch a = gothic_arch(own / 2. - pier, z, 0., c->point); D2s line = {0};
        a.spring = most(z + tall - own * 0.12 - gothic_top(&a, 0.), z + tall * 0.12);
        // One wall whose lower edge goes up and down over the piers.
        PUSH(m, line, d2(-long_ / 2. - pier, z + tall));
        PUSH(m, line, d2(long_ / 2. + pier, z + tall));
        PUSH(m, line, d2(long_ / 2. + pier, low));
        for (size_t i = many; i-- > 0;) {
            Arch arch = a;
            arch.x = -long_ / 2. + ((double)i + 0.5) * own;
            arch.foot = low;
            D2s l = gothic_plain(m, &arch, 0., fine); bool turn = l.p[0].c[0] < LAST(l).c[0];
            // From its right foot over to its left.
            for (size_t j = 0; j < l.n; j++) PUSH(m, line, l.p[turn ? l.n - 1 - j : j]);
        }
        PUSH(m, line, d2(-long_ / 2. - pier, low));
        mason_slab(b->w, STONE, &line, 1, -thick / 2., thick / 2., FLAT_);
        for (int s = 0; s < 2; s++) {
            double e = s ? -1. : 1.; Draw d = on(b, (Map){mirrored, &e});
            for (size_t i = 0; i < many; i++) {
                Arch arch = a;
                arch.x = -long_ / 2. + ((double)i + 0.5) * own;
                gothic_mould(&d, gothic_plain(m, &arch, own * 0.030, fine), false, -thick / 2., own * 0.030, own * 0.022);
                if (fine > 5) gothic_mould(&d, gothic_line(m, &arch, own * 0.075, fine, NULL, 0), false, -thick / 2., own * 0.012, own * 0.030);
            }
            for (size_t i = 0; i <= many; i++) {
                double x = -long_ / 2. + (double)i * own, lean = (a.spring - low) * 0.05;
                // Where an arch begins, and a pier that leans out to its foot.
                gothic_block(&d, d3(x - pier * 1.18, -thick / 2. - pier * 0.20, a.spring - pier * 0.30), d3(x + pier * 1.18, 0., a.spring));
                gothic_wedge(&d, x - pier * 0.72, x + pier * 0.72, ALL_OF(d2(-thick / 2. - pier * 0.24 - lean, low), d2(0., low), d2(0., a.spring - pier * 0.3), d2(-thick / 2. - pier * 0.10, a.spring - pier * 0.3)));
            }
            gothic_mould(&d, ALL_OF(d2(-long_ / 2. - pier, z + tall), d2(long_ / 2. + pier, z + tall)), false, -thick / 2., own * 0.030, own * 0.045);
        }
        z += tall;
    }
    double thick = deep * (1. - 0.16 * (double)(rows - 1)), end = long_ / 2. + bay * 0.1; Draw d = on(b, FLAT_);
    gothic_block(&d, d3(-end, -thick * 0.60, z), d3(end, thick * 0.60, z + way * 0.32));
    for (int e = -1; e < 2; e += 2) { double y0 = (double)e * thick * 0.56, y1 = (double)e * thick * 0.40; gothic_block(&d, d3(-end, least(y0, y1), z + way * 0.30), d3(end, most(y0, y1), z + way)); }
}

static Why whole_castle(Mem *m, const void *of, uint8_t level, const WorldNeeds *needs, Meshes *out) {
    const RCastle *c = of; Works w = mason_new(m, c->seed, 0xCA57, level, CASTLE_PARTS); D2 shift = d2(0., 0.); Mason b = {&w, (size_t[]){12, 6, 4, 4}[level < 3 ? level : 3], c->lit, c->point}; Why why;
    w.apart = c->size.c[2] * 1e-5;
    if (IS(c->what, "tower")) {
        double high = c->size.c[2], r = c->size.c[0] / 2. / 1.2; Ends roof = roof_of(c); double tip = roof == BATTLEMENTS || roof == FLAT ? 0. : least(high * 0.34, r * 7.);
        tower(&b, &(Tower){.foot = -c->root, .wall = high - tip, .r = r, .sides = c->n, .roof = roof, .tip = tip, .ribs = true, .storeys = c->tiers});
    } else if (IS(c->what, "aqueduct")) aqueduct(&b, c);
    else if ((why = castle(&b, c, needs, &shift))) return why;
    for (size_t k = 0; k < CASTLE_PARTS; k++) {
        Mesh o = mason_lent(&w, k);
        if (shift.c[0] != 0. || shift.c[1] != 0.) { Xf by = xf_move(d3(shift.c[0], shift.c[1], 0.)); mesh_move(m, &o, &by); }
        PUSH(m, *out, o);
    }
    return NULL;
}
/// A piece of it, each fewer sided the farther off.
Why castle_mesh(Mem *m, const RCastle *c, uint8_t part, uint8_t level, const WorldNeeds *needs, Mesh *out) {
    Text said = needs->kept ? recipe_debug(m, recipe_way_RCastle(), c) : (Text){0};
    if (said.n) { const char *name = wild_why(m, "%d %.*s", level, WHY_TEXT(said)); said = (Text){name, strlen(name)}; }
    return last_part(m, needs, said, part, level, whole_castle, c, out);
}
