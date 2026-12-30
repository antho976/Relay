// See torn.h. Wood is far weaker across its fibres than along them: a board that is snapped parts along its grain into strips, and each strip lets go at a place of its
// own, slantwise, so that it ends in a point. What of a strip is left on one end is missing on the other.
#include "crack/torn.h"
#include "crack/in.h"
#include "solid/in.h"

/// A piece of wood: its grain, the wider way across it and the narrower, its middle, and how long, wide and thick it is.
typedef struct { Mem *m; D3 at, grain, a, b; double size[3]; } Board;
static bool board_of(Mem *m, const Mesh *of, Board *w) {
    const TornFlat f = torn_flat(of, false); const D3 ax[3] = {f.u, f.v, f.w}; const double size[3] = {f.lu, f.lv, f.lw}; int g = 0;
    for (int k = 1; k < 3; k++) if (size[k] > size[g] * 1.001) g = k;
    const int p = (g + 1) % 3, q = (g + 2) % 3, a = size[p] >= size[q] ? p : q, b = a == p ? q : p;
    *w = (Board){.m = m, .grain = ax[g], .a = ax[a], .size = {size[g], size[a], size[b]}}; w->b = dcross(w->grain, w->a);
    w->at = dadd(f.at, dadd(dadd(dmul(f.u, f.lu / 2.), dmul(f.v, f.lv / 2.)), dmul(f.w, f.lw / 2.)));
    return size[g] < 1e6 && size[b] > 1e-6;
}
/// An outline along the grain and across it, `lo` to `hi` of the way through the thickness (-.5 to .5), as a body to cut with.
static bool along_it(const Board *w, const D2s *l, double lo, double hi, Mesh *out) {
    const Shape s = {.is = SHAPE_SHEET, .sheet = {.outer = *l, .t = (hi - lo) * w->size[2]}};
    if (l->n < 3 || solid_basic(w->m, &s, out)) return false;
    for (size_t i = 0; i < out->at.n; i++) { const D3 p = wide(out->at.p[i]); out->at.p[i] = stages_thin(dadd(w->at, dadd(dadd(dmul(w->grain, p.c[0]), dmul(w->a, p.c[1])), dmul(w->b, p.c[2] + lo * w->size[2])))); }
    out->layers.n = 0;
    return true;
}
/// Pointed at both ends, bent a little: a crack, or a splinter that came away.
static D2s needle(Mem *m, StagesDice *d, double from, double to, double a, double wide_) {
    D2s l = {0}, back = {0}; const int n = 4; double off = 0.;
    PUSH(m, l, ((D2){{from, a}}));
    for (int i = 1; i < n; i++) {
        const double t = (double)i / n, bend = stages_both(d), one = stages_span(d, 0.7, 1.2), two = stages_span(d, 0.7, 1.2), r = wide_ * 0.5 * least(least(t, 1. - t) * 3.2, 1.), g = from + (to - from) * t; off += bend * wide_ * 0.35;
        PUSH(m, l, ((D2){{g, a + off - r * one}})); PUSH(m, back, ((D2){{g, a + off + r * two}}));
    }
    PUSH(m, l, ((D2){{to, a + off}}));
    while (back.n) PUSH(m, l, back.p[--back.n]);
    return l;
}
typedef struct { double a, wide_, off, lean, point; } Strip;
LIST(Strip, Strips);
/// The face of the break, as high along the grain at each place across it as the strip there is long. `up`, `down`: how far it reaches either way.
static Mesh splintered(const Board *w, StagesDice *d, D3 at, double long_, Strips *strips, double *up, double *down) {
    Mem *m = w->m; const double wa = w->size[1], wb = w->size[2]; Reals col = {0}, row = {0}, lay = {0}, h = {0}; Ids of = {0}, in = {0}; const size_t n = place(within(round(wa / most(0.026, wa / 13.)), 3., 13.)), nl = wb > 0.05 ? 3 : wb > 0.02 ? 2 : 1; const uint64_t seed = stirred(d->s);
    double sum = 0., was = 0.;
    for (size_t i = 0; i < n; i++) {
        const double wide_ = stages_span(d, 0.45, 1.6), t = stages_toss(d), x = stages_toss(d), lean = stages_both(d), point = stages_toss(d); const double own = t < 0.28 ? 0.45 + 0.55 * x : t < 0.55 ? -0.4 - 0.6 * x : (x - 0.5) * 0.5;
        PUSH(m, *strips, ((Strip){.a = sum, .wide_ = wide_, .off = own * 0.8 + was * 0.2, .lean = lean * 0.45, .point = 0.15 + 0.45 * point})); sum += wide_; was = own;
    }
    for (size_t i = 0; i < n; i++) {
        Strip *s = &strips->p[i]; s->a = s->a / sum * 2. - 1.; s->wide_ = s->wide_ / sum * 2.;
        // Its sides run with the grain: two places close beside each other where one strip ends and the next begins.
        const size_t many = place(within(round(s->wide_ * wa / 2. / 0.012), 2., 3.)); const double gap = least(0.0005 / wa * 2., s->wide_ * 0.05);
        for (size_t k = 0; k <= many; k++) { PUSH(m, col, s->a + gap + (s->wide_ - 2. * gap) * (double)k / (double)many); PUSH(m, of, (uint32_t)i); }
    }
    AT(col, 0) = -1.; AT(col, col.n - 1) = 1.;
    // Through the thickness in layers, for the grain runs on that way too.
    double from = -1.;
    for (size_t i = 0; i < nl; i++) {
        const double x = stages_both(d), to = i + 1 == nl ? 1. : -1. + 2. * ((double)i + 1. + 0.3 * x) / (double)nl, own = stages_both(d); PUSH(m, lay, own * 0.42);
        const double gap = 0.012; const int many = nl > 2 ? 1 : 2;
        for (int k = 0; k <= many; k++) { PUSH(m, row, from + gap + (to - from - 2. * gap) * k / many); PUSH(m, in, (uint32_t)i); }
        from = to;
    }
    AT(row, 0) = -1.; AT(row, row.n - 1) = 1.;
    *up = *down = 0.;
    for (size_t i = 0; i < col.n; i++) for (size_t k = 0; k < row.n; k++) {
        const Strip *s = &strips->p[of.p[i]]; const uint64_t id = stirred(seed + (uint64_t)i * 977u + (uint64_t)k); const double t = (col.p[i] - s->a) / s->wide_ * 2. - 1., tip = s->off < 0. ? -1. : 1., fibre = hash_unit(id, 1) - 0.5, tilt = hash_unit(stirred(seed + 31u * of.p[i] + in.p[k]), 2) - 0.5;
        // Longest in its middle, or on one side; what sticks out here is a slot there, so it narrows to a point either way.
        const double x = long_ * (s->off + lay.p[in.p[k]] * (0.6 + 0.4 * tilt) + s->lean * t * 0.6 + tip * s->point * (0.4 - fabs(t)) + 0.12 * tilt * row.p[k]) + fibre * least(0.022, long_ * 0.14);
        PUSH(m, h, x); *up = most(*up, x); *down = least(*down, x);
    }
    return crack_past(m, at, w->grain, w->a, wa / 2. * 1.04 + 1e-4, wb / 2. * 1.04 + 1e-4, w->size[0] * 1.1, col, row, h);
}
Why torn_split(Mem *mem, const Mesh *of, const Torn_ *how, TornPieces *out) {
    Mem own, *m = &own; mem_open(m); Board w; Why bad; Body wood, by, x; Mesh k; Bodies slits = {0}, off = {0}; Strips strips = {0}; StagesDice d = {stirred(how->seed ^ 0x3C6EF372FE94F82Bu)};
    if (!board_of(m, of, &w)) { mem_close(m); return "a board to break has a length, a width and a thickness"; }
    Shop *shop = shop_open(m, how->threads);
    if ((bad = torn_body(shop, m, of, &wood))) { bad = solid_why(mem, "%s", bad); shop_close(shop); mem_close(m); return bad; }
    D3 hit = w.at; if (how->at.n) hit = how->at.p[0]; else if (how->along.n) hit = dmul(dadd(how->along.p[0], how->along.p[how->along.n - 1]), 0.5);
    const double half = w.size[0] / 2., g = within(ddot(dsub(hit, w.at), w.grain), -half * 0.96, half * 0.96), room = half - fabs(g), long_ = least(least(w.size[1] * 1.3 + w.size[2] * 1.8, how->bite * 1.2), most(room * 0.6, half * 0.05)); double up, down;
    const Mesh tool = splintered(&w, &d, dadd(w.at, dmul(w.grain, g)), long_, &strips, &up, &down);
    if ((bad = shop_body(shop, &tool, true, "a break", &by))) { bad = solid_why(mem, "%s", bad); shop_close(shop); mem_close(m); return bad; }
    // Cracks that run on along the grain, from between two strips, into both ends; and thin splinters that came away of themselves.
    for (size_t i = 1; i < strips.n; i++) {
        const double a = strips.p[i].a * w.size[1] / 2., t = stages_toss(&d), from = stages_span(&d, 0.2, 1.1), to = stages_span(&d, 0.2, 1.1), wide_ = stages_span(&d, 0.0012, 0.0034);
        if (t > 0.45) continue;
        const D2s l = needle(m, &d, g + down - from * long_, g + up + to * long_, a, wide_ * least(1., w.size[1] / 0.08));
        if (along_it(&w, &l, -0.6, 0.6, &k) && !shop_body(shop, &k, true, "a crack", &x)) PUSH(m, slits, x);
    }
    for (int i = 0; i < 3; i++) {
        const double a = stages_both(&d) * 0.42 * w.size[1], long__ = long_ * stages_span(&d, 0.5, 1.2), mid = g + stages_both(&d) * 0.3 * long_, wide_ = least(stages_span(&d, 0.006, 0.016), w.size[1] * 0.16), side = stages_toss(&d), deep = stages_span(&d, 0.25, 0.8);
        const D2s l = needle(m, &d, mid - long__ / 2., mid + long__ / 2., a, wide_);
        if (along_it(&w, &l, side < 0.5 ? -0.6 : 0.5 - deep, side < 0.5 ? -0.5 + deep : 0.6, &k) && !shop_body(shop, &k, true, "a splinter", &x)) PUSH(m, off, x);
    }
    const double least_ = most(long_, 1e-6) * w.size[1] * w.size[2] * 1e-3, holds = shop_volume(shop, wood); Body all = wood;
    if (slits.n) all = shop_mix(shop, all, torn_joined(shop, slits.p, slits.n), BODY_CUT);
    const Body whole_ = all;
    if (off.n) all = shop_mix(shop, all, torn_joined(shop, off.p, off.n), BODY_CUT);
    Bodies end = {0}; bool first = how->keeps ? ddot(dsub(how->keep, w.at), w.grain) < g : g >= 0.; uint32_t lump = 1;
    PUSH(m, end, shop_mix(shop, all, by, first ? BODY_CUT : BODY_KEEP)); PUSH(m, end, shop_mix(shop, all, by, first ? BODY_KEEP : BODY_CUT));
    for (size_t i = 0; i < off.n; i++) PUSH(m, end, shop_mix(shop, whole_, off.p[i], BODY_KEEP));
    for (size_t i = 0; i < end.n; i++) {
        // The end itself, and what the cracks took off it.
        const Bodies bits_ = shop_apart(shop, m, end.p[i]); size_t big = 0; double most__ = -1.; Mesh one;
        for (size_t p = 0; p < bits_.n; p++) { const double v = shop_volume(shop, bits_.p[p]); if (v > most__) { most__ = v; big = p; } }
        for (size_t p = 0; p < bits_.n; p++) {
            const bool stands = i == 0 && (p == big || shop_volume(shop, bits_.p[p]) > holds * 0.04);
            if ((!stands && shop_volume(shop, bits_.p[p]) < least_) || !torn_mesh(shop, m, bits_.p[p], how->slot, &one)) continue;
            const Ids *mat = u32s(&one, "mat"); if (mat) crack_grained(how->slot, w.grain, &one, *mat);
            PUSH(mem, *out, ((TornPiece){.mesh = mesh_copy(mem, &one), .lump = stands ? 0 : lump++, .fell = !stands}));
        }
    }
    shop_close(shop); mem_close(m);
    return NULL;
}
