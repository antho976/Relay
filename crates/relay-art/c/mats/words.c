// The words of src/tex/mats.rs the ready materials are written in (ready.h): the patterns, what a hand and the weather do to a shape, coats.
#include "mats/ready.h"

int grain_number(const char *name);         // of stuff/grain.h, whose own words for a field are not a recipe's

RField mats_curve(Mem *m, RField f, const double (*of)[2], size_t n) {
    return (RField){.is = FIELD_CURVE, .curve = {.of = made_box(m, f), .points = {.p = made_copy(m, of, n, sizeof *of), .n = n, .cap = n}}};
}

static RField added(RFields of) { return (RField){.is = FIELD_OP, .op = {.how = FIELD_HOW_ADD, .of = of}}; }
RField mats_stairs(Mem *m, RField f, double wide, const double *at, size_t n) {
    RFields of = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, of, STEPS(f, at[i], at[i] + wide));
    return added(of);
}

RField mats_sum(Mem *m, const MatsPart *of, size_t n) {
    double mid = -0.;
    for (size_t i = 0; i < n; i++) mid += of[i].k * 0.5;
    RFields all = {0};
    PUSH(m, all, NUM(0.5 - mid));
    for (size_t i = 0; i < n; i++) PUSH(m, all, BY(of[i].f, of[i].k));
    return added(all);
}

RPattern mats_pattern(const MatsLook *l, RPatternKind kind, double size, uint32_t k) {
    RPattern p = made_pattern(kind, size * l->scale);
    p.seed = l->seed * 97 + k;
    return p;
}

RField mats_long(const MatsLook *l, double size, D3 stretch, double gain, double warp, uint32_t k) {
    return made_noise(PATTERN(OF(PATTERN_KIND_FBM, size, k), p_.octaves = 0; p_.rough = gain; p_.warp = warp; p_.stretch = stretch;));
}

RField mats_vein(const MatsLook *l, double size, double gain, double warp, uint32_t k) {
    return made_noise(PATTERN(OF(PATTERN_KIND_RIDGE, size, k), p_.octaves = 0; p_.rough = gain; p_.warp = warp;));
}

RField mats_grit(const MatsLook *l, double size, double share, uint32_t k) { return made_noise(PATTERN(OF(PATTERN_KIND_GRIT, size, k), p_.share = share;)); }
RField mats_holes(const MatsLook *l, double size, double share, uint32_t k) { return made_noise(PATTERN(OF(PATTERN_KIND_SPOTS, size, k), p_.share = share; p_.warp = 0.35;)); }
RField mats_hair(const MatsLook *l, double size, double length, double gain, double warp, uint32_t k) {
    return made_noise(PATTERN(OF(PATTERN_KIND_FIBRES, size, k), p_.stretch = d3(length, 1., 1.); p_.octaves = 0; p_.rough = gain; p_.warp = warp;));
}

RField mats_laid(const MatsLook *l, double size, double length, double gain, double warp, uint32_t k) {
    D3 stretch = length >= 1. ? d3(length, 1., 1.) : d3(1., 1. / length, 1.);
    return made_noise(PATTERN(OF(PATTERN_KIND_FBM, size, k), p_.octaves = 0; p_.rough = gain; p_.warp = warp; p_.stretch = stretch; p_.laid = LIE_COMBED;));
}

RField mats_drawn(const MatsLook *l, double size, double length, double gain, double warp, uint32_t k) {
    return made_noise(PATTERN(OF(PATTERN_KIND_FBM, size, k), p_.octaves = 0; p_.rough = gain; p_.warp = warp; p_.stretch = d3(length, 1., 1.); p_.laid = LIE_PIECE;));
}

RField mats_scratches(const MatsLook *l, double size, double wide, double share, uint32_t k) {
    return made_noise(PATTERN(OF(PATTERN_KIND_SCRATCHES, size, k), p_.wide = wide; p_.share = share;));
}

/// Edges where hands, feet and cloth pass, broken up by the grain itself: 0 to 1, none at wear 0. Some
/// lengths of an edge are touched all day and others hardly, and it goes over into the flat by degrees.
RField mats_worn(Mem *m, const MatsLook *l, double wide, double patch) {
    double w = within(l->wear, 0., 1.);
    // Nothing rubs an edge that lies in shelter; what is held, dragged or lifted by says so itself (`mark:use`).
    RField reached = PLUS(BY(STEPS(AO(0.05), 0.42, 0.90), 0.75), NUM(0.25));
    RField edge = MOST(TIMES(MOST(EDGE(wide * (0.8 + 1.1 * w)), BY(MARKED("edge"), 0.9)), reached), BY(MARKED("use"), 0.95));
    RField touched = PLUS(BY(STEPS(CLOUD(0.10, 0.52, 0.2, 73), 0.34, 0.62), 0.5), NUM(0.55));
    return BY(STEPS(PLUS(TIMES(edge, touched), BY(PLUS(CLOUD(patch, 0.70, 0.3, 71), NUM(-0.5)), 1.2)), 0.74 - 0.52 * w, 1.30 - 0.52 * w), least(w *
        3., 1.));
}

/// Where a hand, a strap or the next thing in a crate can get at an edge: 1 on the outer corners of the whole thing, next to nothing in a
/// recess or on a ring that lies low on a panel.
RField mats_proud(Mem *m) {
    return MOST(MOST(PLUS(BY(STEPS(STANDS(0.020), 0.10, 0.75), 0.88), NUM(0.12)), MARKED("use")), BY(MARKED("edge"), 0.9));
}

/// Which lengths of an edge are touched: half of them at the usual wear, each a hand long and running out by degrees, and the rest as they were made.
RField mats_lengths(Mem *m, const MatsLook *l, uint32_t k) {
    double w = within(l->wear, 0., 1.);
    return MOST(STEPS(CLOUD(0.095, 0.48, 0.3, k), 0.50 - 0.22 * w, 0.82 - 0.22 * w), STEPS(MARKED("use"), 0.3, 0.8));
}

/// Bright along the very edge where something slides over it: a hair wide with a sharp side, and nowhere else. 0 at wear 0.
RField mats_rubbed(Mem *m, const MatsLook *l, double wide, uint32_t k) {
    double w = within(l->wear, 0., 1.);
    RField on_ = TIMES(PROUD, PLUS(BY(LENGTHS(k), 0.80), NUM(0.20)));
    // Broader here and to nothing there, as a hand slides: a line of one width with blunt ends is a stripe of paint.
    RField slides = BY(PLUS(CLOUD(0.022, 0.55, 0.3, k + 2), NUM(-0.5)), 0.75);
    return BY(STEPS(PLUS(PLUS(BY(TIMES(RIM(wide * (0.5 + 1.1 * w)), on_), 1.05), TIMES(slides, STEPS(RIM(wide * (0.5 + 1.1 * w)), 0., 0.3))),
        BY(PLUS(CLOUD(0.0045, 0.66, 0.2, k + 1), NUM(-0.5)), 0.45)), 0.46 - 0.22 * w, 0.54 - 0.22 * w), least(w * 4., 1.));
}

/// Where nothing rubs and no rain falls: corners, shade, pits and tool marks, 0 to 1.
RField mats_hidden(Mem *m, const MatsLook *l, double reach) {
    RField shape = PLUS(MOST(MOST(BY(STEPS(TURNED(AO(reach)), 0.1, 0.75), 0.9), BY(CAVITY(reach * 0.35), 0.9)), BY(MARKED("low"), 0.85)),
        BY(SUNK(reach * 0.12, reach * 0.012), 0.35));
    return BY(STEPS(PLUS(shape, BY(PLUS(CLOUD(reach * 0.6, 0.66, 0.4, 72), NUM(-0.5)), 0.9)), 0.12, 0.85), within(l->dirt, 0., 1.));
}

/// Patches of a middling size, ragged to the last pixel: about `share` of the surface.
RField mats_patches(Mem *m, const MatsLook *l, double size, double share, uint32_t k) {
    // The place on the bell where so much of it is over.
    double cut = 0.5 + 0.16 * copysign(1., 0.5 - share) * sqrt(-2. * log(least(within(share, 1e-3, 1.), 1. - least(share, 0.999)))) * 0.8;
    return STEPS(PLUS(CLOUD(size, 0.68, 0.2, k), BY(PLUS(CLOUD(size * 0.09, 0.74, 0., k + 1), NUM(-0.5)), 0.55)), cut - 0.09, cut + 0.17);
}

RU8RealOpt mats_grain(const char *tile, double large) {
    int n = grain_number(tile);
    return n < 0 ? (RU8RealOpt){0} : (RU8RealOpt){true, {(uint8_t)n, within(large, 0.25, 4.)}};
}
RLayer mats_on(const MatsLook *l, const char *tile, RLayer x) { x.grain = mats_grain(tile, l->scale); return x; }
RLayer mats_coat(Mem *m, D3 c, double rough, double metal, RField mask) {
    return LAYER(.color = ONE(c), .rough = MAYBE(NUM(rough)), .metal = MAYBE(NUM(metal)), .mask = MAYBE(mask));
}
RLayer mats_dull_in(Mem *m, double rough, RField mask) { return LAYER(.rough = MAYBE(NUM(rough)), .mask = MAYBE(mask)); }
RLayers mats_flecks(Mem *m, RField grit, D3 dark, D3 light, double by, const RField *on) {
    RField low = BY(STEPS(grit, 0.42, 0.18), by), high = BY(STEPS(grit, 0.58, 0.85), by);
    if (on) { low = TIMES(low, *on); high = TIMES(high, *on); }
    RLayers v = {0};
    ADD(v, .color = ONE(dark), .mask = MAYBE(low));
    ADD(v, .color = ONE(light), .mask = MAYBE(high));
    return v;
}

void mats_join(Mem *m, RLayers *v, RLayers more) { for (size_t i = 0; i < more.n; i++) PUSH(m, *v, more.p[i]); }
void mats_put_in(Mem *m, RLayers *v, size_t at, RLayer x) {
    PUSH(m, *v, x);
    for (size_t i = v->n - 1; i > at; i--) v->p[i] = v->p[i - 1];
    AT(*v, at) = x;
}
