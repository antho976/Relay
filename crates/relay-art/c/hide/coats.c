#include "hide/coats.h"
#include "stuff/made.h"
#include "globe/globe.h"

typedef struct { const RHideMarks *of; uint32_t seed; } Said;
static RField marked(Mem *m, Said s, RHideMarkIs is) { return (RField){.is = FIELD_HIDE, .hide = {s.of ? made_copy(m, s.of, 1, sizeof *s.of) : NULL, is}}; }
static RField noisy(Said s, RPatternKind kind, double size, uint32_t more) { RPattern p = made_pattern(kind, size); p.seed = s.seed + more; return made_noise(p); }
static RField webbed(Said s, double size, uint32_t more) { RPattern p = made_pattern(PATTERN_KIND_CRACKS, size); p.seed = s.seed + more; p.warp = 0.9; return made_noise(p); }
static bool is(Text t, const char *w) { return t.n == strlen(w) && !memcmp(t.p, w, t.n); }
#define SAY(what) marked(m, s, HIDE_IS_##what)
#define FBM(size, more) noisy(s, PATTERN_KIND_FBM, size, more)
#define CRACKS(size, more) noisy(s, PATTERN_KIND_CRACKS, size, more)
#define UP(z) ((RField){.is = FIELD_FACING, .facing = {{0., 0., z}}})
#define CAVITY(r) ((RField){.is = FIELD_CAVITY, .cavity = r})
#define TINT(c, m_) COAT(.color = ONE(c), .multiply = true, .mask = MAYBE(m_))

// ---- stains
/// Broken up by noise, so that no edge is the edge of the place.
static RField patch(Mem *m, Said s, double share, double a, double b, uint32_t more) {
    RField it = PLUS(PLUS(BY(SAY(PORE), 0.55 + share), BY(LESS(FBM(a, more), NUM(0.5)), 1.1)), BY(LESS(FBM(b, more + 1), NUM(0.5)), 0.35));
    return TIMES(STEPS(it, 0.47, 0.56), STEPS(SAY(PORE), 0.0, 0.08));
}
static void bloody(Mem *m, const RStainRecipe *h, Said s, RLayers *out) {
    D3 c = h->color.is ? h->color.v : d3(0.30, 0.010, 0.008);
    double dry = h->dry;
    // Dried blood goes brown, any other liquid only darker.
    D3 old = h->color.is ? made_dim(c, 0.5) : d3(0.095, 0.024, 0.014);
    RField pool = is(h->kind, "soaked") ? patch(m, s, h->much, 0.06, 0.014, 41) : NUM(0.);
    RField cover = STEPS(PLUS(SAY(INK), pool), 0.0, 1.0);
    RField thick = STEPS(PLUS(PLUS(SAY(RED), TIMES(pool, PLUS(BY(FBM(0.02, 44), 0.7), NUM(0.35)))), BY(LESS(FBM(0.006, 45), NUM(0.5)), 0.35)), 0., 1.);
    RField aged = dry <= 0.02 ? NUM(0.) : dry >= 0.98 ? NUM(1.) : STEPS(FBM(0.05, 46), 0.62 - 0.5 * dry + 0.06, 0.62 - 0.5 * dry + 0.16);
    // What soaks in round it.
    TINT(d3(0.80, 0.42, 0.36), BY(cover, 0.6));
    COAT(.color = RAMP(thick, made_dim(c, 1.25), made_dim(c, 0.75), made_dim(c, 0.26), made_dim(c, 0.12)), .rough = MAYBE(PLUS(NUM(0.07), BY(FBM(0.008, 47), 0.10))), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(SAY(TALL), BY(pool, 1.5e-4))), .mask = MAYBE(TIMES(cover, PLUS(NUM(0.80), BY(thick, 0.2)))));
    if (!(dry > 0.02)) return;
    // Flaked where it is thick, darker at its rim, and dull.
    RField flakes = TIMES(STEPS(CRACKS(0.0032, 48), 0.10, 0.02), STEPS(thick, 0.35, 0.75));
    COAT(.color = RAMP(thick, made_dim(old, 1.5), old, made_dim(old, 0.42)), .rough = MAYBE(PLUS(NUM(0.52), BY(FBM(0.003, 49), 0.3))), .height = MAYBE(PLUS(BY(flakes, -9e-5), BY(FBM(0.0012, 50), 5e-5))),
        .mask = MAYBE(BY(TIMES(cover, aged), 0.94)));
    TINT(d3(0.45, 0.36, 0.34), TIMES(PLUS(BY(SAY(DARK), 0.75), BY(TIMES(flakes, cover), 0.8)), aged));
}
static void wetted(Mem *m, const RStainRecipe *h, Said s, RLayers *out) {
    bool sweat = is(h->kind, "sweat");
    RField film = BY(TIMES(SAY(PORE), STEPS(FBM(0.03, 61), 0.72 - 0.6 * h->much, 0.86 - 0.55 * h->much)), sweat ? 0.75 : 1.);
    TINT(sweat ? d3(0.95, 0.93, 0.92) : d3(0.80, 0.77, 0.76), BY(film, 0.8));
    COAT(.rough = MAYBE(PLUS(NUM(sweat ? 0.24 : 0.11), BY(FBM(0.004, 62), 0.08))), .mask = MAYBE(BY(film, 0.92)));
    COAT(.height = MAYBE(SAY(TALL)), .rough = MAYBE(NUM(0.03)), .mask = MAYBE(SAY(INK)));
    TINT(d3(0.86, 0.85, 0.85), BY(SAY(DARK), 0.5));
}
static void muddy(Mem *m, const RStainRecipe *h, Said s, RLayers *out) {
    D3 c = h->color.is ? h->color.v : d3(0.090, 0.058, 0.036);
    double much = h->much, dry = h->dry, wet = 1. - dry;
    // Caked on in places, a thin smear of it between and at its edge.
    RField cover = STEPS(PLUS(patch(m, s, much * 0.55, 0.055, 0.010, 71), SAY(INK)), 0., 1.);
    RField lumps = PLUS(BY(FBM(0.022, 73), 0.7), BY(FBM(0.005, 74), 0.3));
    RField split = BY(TIMES(STEPS(CRACKS(0.014, 75), 0.07, 0.01), STEPS(lumps, 0.38, 0.6)), dry);
    RField thin = PLUS(PLUS(BY(SAY(PORE), 0.6 + 0.9 * much), BY(LESS(FBM(0.035, 76), NUM(0.5)), 1.3)), BY(LESS(FBM(0.005, 79), NUM(0.5)), 0.5));
    COAT(.color = RAMP(FBM(0.008, 78), made_dim(c, 0.7), made_dim(c, 1.5)), .rough = MAYBE(NUM(0.9 - 0.4 * wet)), .mask = MAYBE(BY(STEPS(thin, 0.25, 1.05), 0.8)));
    COAT(.color = RAMP(lumps, made_dim(c, 0.55), made_dim(c, 1.), made_dim(c, 1.0 + 0.9 * dry)), .rough = MAYBE(PLUS(NUM(0.92 - 0.66 * wet), BY(FBM(0.004, 77), 0.08))), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(PLUS(TIMES(PLUS(BY(lumps, 1.7e-3), NUM(3e-4)), cover), BY(split, -7e-4)), BY(SAY(TALL), 0.6))), .mask = MAYBE(BY(cover, 0.97)), .fill = 0.6);
    TINT(d3(0.35, 0.33, 0.32), TIMES(split, cover));
}
static RField grimy(Mem *m, RField folds, RField film, RField at, double much, double k) { return BY(TIMES(STEPS(PLUS(BY(folds, 0.35 + 0.6 * much), BY(film, 0.25 + 0.65 * much)), 0., 1.), at), k); }
static void grimed(Mem *m, const RStainRecipe *h, Said s, RLayers *out) {
    D3 c = h->color.is ? h->color.v : d3(0.055, 0.040, 0.028);
    double much = h->much;
    // In a hollow of the shape it lies in patches, or the hollow would be a band painted on; in a fold it goes along the line.
    RField sunk = {.is = FIELD_SUNK, .sunk = {0.0035, 0.00025}};
    RField folds = STEPS(PLUS(TIMES(STEPS(CAVITY(0.014), 0.14, 0.80), PLUS(BY(STEPS(FBM(0.011, 84), 0.34, 0.66), 0.85), NUM(0.15))), BY(sunk, 0.9)), 0., 1.);
    RField film = TIMES(STEPS(FBM(0.045, 81), 0.66 - 0.35 * much, 0.92 - 0.3 * much), PLUS(BY(FBM(0.006, 82), 0.8), NUM(0.2)));
    TINT(d3(0.52, 0.42, 0.34), grimy(m, folds, film, SAY(PORE), much, 0.85));
    COAT(.color = RAMP(FBM(0.01, 83), made_dim(c, 0.6), made_dim(c, 1.3)), .rough = MAYBE(NUM(0.86)), .mask = MAYBE(grimy(m, folds, film, SAY(PORE), much, 0.62)));
}
/// Snow that fell on them: on what looks up, thick and soft at its rim, loose flakes past it.
static void snowed(Mem *m, const RStainRecipe *h, Said s, RLayers *out) {
    const double much = h->much; const D3 c = h->color.is ? h->color.v : d3(0.80, 0.85, 0.91);
    RField lies = PLUS(PLUS(UP(1.), BY(LESS(FBM(0.07, 121), NUM(0.5)), 0.9)), PLUS(BY(LESS(FBM(0.012, 122), NUM(0.5)), 0.35), BY(STEPS(CAVITY(0.02), 0.1, 0.7), 0.25)));
    RField deep = TIMES(STEPS(lies, 1.02 - 0.95 * much, 1.30 - 0.95 * much), STEPS(SAY(PORE), 0.05, 0.6));
    RField loose = TIMES(TIMES(STEPS(noisy(s, PATTERN_KIND_SPOTS, 0.006, 123), 0.45, 0.6), STEPS(lies, 0.55 - 0.95 * much, 1.05 - 0.95 * much)), SAY(PORE));
    // Damp where it melts at its edge.
    TINT(d3(0.72, 0.74, 0.78), TIMES(STEPS(lies, 0.70 - 0.95 * much, 1.02 - 0.95 * much), BY(SAY(PORE), 0.8)));
    COAT(.color = ONE(c), .rough = MAYBE(NUM(0.85)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(5e-4)), .mask = MAYBE(BY(loose, 0.85)));
    COAT(.color = RAMP(FBM(0.02, 124), made_dim(c, 0.86), c), .rough = MAYBE(PLUS(NUM(0.80), BY(FBM(0.003, 125), 0.15))), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(TIMES(deep, PLUS(NUM(2.2e-3), PLUS(BY(FBM(0.02, 126), 1.8e-3), BY(FBM(0.004, 127), 5e-4))))), .mask = MAYBE(deep), .fill = 0.75);
}
/// Frozen: pale blue below, rime in needles over it, most on what stands out and looks up, ice where it ran.
static void frosted(Mem *m, const RStainRecipe *h, Said s, RLayers *out) {
    const double much = h->much; const D3 c = h->color.is ? h->color.v : d3(0.66, 0.76, 0.84);
    // The warmth gone out of it first, all over.
    COAT(.color = ONE(d3(0.30, 0.37, 0.45)), .mask = MAYBE(BY(SAY(PORE), 0.12 + 0.38 * much)));
    TINT(d3(0.72, 0.86, 1.00), BY(SAY(PORE), least(0.4 + 0.7 * much, 1.)));
    RField needles = PLUS(BY(STEPS(webbed(s, 0.0045, 131), 0.16, 0.0), 0.6), BY(noisy(s, PATTERN_KIND_GRIT, 0.0014, 132), 0.55));
    RField where = PLUS(PLUS(BY(LESS(FBM(0.05, 133), NUM(0.5)), 1.3), PLUS(BY(LESS(FBM(0.010, 134), NUM(0.5)), 0.5), BY(LESS(needles, NUM(0.5)), 0.35))), PLUS(BY(UP(1.), 0.30), BY(STEPS(CAVITY(0.012), 0.1, 0.7), 0.35)));
    RField rime = TIMES(STEPS(where, 0.40 - 0.75 * much, 1.15 - 0.80 * much), SAY(PORE));
    COAT(.rough = MAYBE(PLUS(NUM(0.10), BY(FBM(0.01, 135), 0.10))), .mask = MAYBE(BY(TIMES(STEPS(FBM(0.035, 136), 0.60 - 0.25 * much, 0.72 - 0.25 * much), SAY(PORE)), 0.9)));
    COAT(.color = RAMP(needles, made_dim(c, 0.72), c, made_dim(c, 1.16)), .rough = MAYBE(PLUS(NUM(0.50), BY(needles, 0.3))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(TIMES(rime, needles), 6e-4)),
        .mask = MAYBE(TIMES(rime, PLUS(NUM(0.16), BY(needles, 0.85)))));
}
/// The dead: grey under a wax, marbled where the blood stopped, livid where it sank to.
static void dead(Mem *m, const RStainRecipe *h, Said s, RLayers *out) {
#define OF(k) BY(SAY(PORE), least((k) * h->much, 1.))
#define PATCHES(size, more, a, b) STEPS(FBM(size, more), a, b)
    COAT(.color = RAMP(FBM(0.09, 101), d3(0.205, 0.215, 0.190), d3(0.330, 0.315, 0.265), d3(0.270, 0.240, 0.235)), .mask = MAYBE(OF(0.80)));
    TINT(d3(0.70, 0.50, 0.60), TIMES(TIMES(PATCHES(0.10, 102, 0.50, 0.72), PLUS(BY(STEPS(UP(-1.), -0.6, 0.7), 0.6), NUM(0.4))), OF(0.95)));
    TINT(d3(0.62, 0.66, 0.48), TIMES(PATCHES(0.13, 103, 0.56, 0.76), OF(0.75)));
    TINT(d3(0.50, 0.46, 0.60), TIMES(TIMES(PLUS(STEPS(webbed(s, 0.055, 104), 0.085, 0.), BY(STEPS(webbed(s, 0.022, 105), 0.09, 0.), 0.55)), PATCHES(0.08, 106, 0.44, 0.62)), OF(0.75)));
    TINT(d3(1.30, 1.24, 1.02), TIMES(PATCHES(0.035, 107, 0.55, 0.80), OF(0.45)));
    TINT(d3(0.52, 0.42, 0.50), BY(SAY(GRAIN), least(0.85 * h->much, 0.85)));
    TINT(d3(0.60, 0.34, 0.36), TIMES(TIMES(STEPS(FBM(0.004, 108), 0.62, 0.78), PATCHES(0.05, 109, 0.5, 0.7)), OF(0.6)));
    COAT(.rough = MAYBE(PLUS(NUM(0.36), BY(FBM(0.02, 110), 0.14))), .mask = MAYBE(OF(0.8)));
#undef OF
#undef PATCHES
}
void hide_stain_coats(Mem *m, const RStainRecipe *h, const RHideMarks *of, RLayers *out) {
    Said s = {of, h->seed * 131};
    Text k = h->kind;
    if (is(k, "blood") || is(k, "spatter") || is(k, "runs") || is(k, "smear") || is(k, "soaked")) bloody(m, h, s, out);
    else if (is(k, "wet") || is(k, "sweat")) wetted(m, h, s, out);
    else if (is(k, "mud")) muddy(m, h, s, out);
    else if (is(k, "grime")) grimed(m, h, s, out);
    else if (is(k, "snow")) snowed(m, h, s, out);
    else if (is(k, "frost")) frosted(m, h, s, out);
    else if (is(k, "dust")) {
        D3 c = h->color.is ? h->color.v : d3(0.40, 0.345, 0.28);
        RField lies = PLUS(BY(STEPS(UP(1.), -0.35, 0.95), 0.75), BY(STEPS(CAVITY(0.02), 0.1, 0.7), 0.5));
        RField mask = BY(TIMES(STEPS(TIMES(lies, PLUS(BY(STEPS(FBM(0.03, 91), 0.15, 0.75), 0.75), NUM(0.25))), 0., 1.), SAY(PORE)), least(1.15 * h->much, 1.));
        COAT(.color = ONE(c), .rough = MAYBE(NUM(0.95)), .mask = MAYBE(BY(mask, 0.85)));
    } else dead(m, h, s, out);
}

// ---- drawings
void hide_ink_coats(Mem *m, const RInkRecipe *h, const RHideMarks *of, RLayers *out) {
    Said s = {of, h->seed * 173};
    double much = h->much, worn = h->worn;
    if (is(h->kind, "paint")) {
        D3 c = h->color.is ? h->color.v : d3(0.020, 0.030, 0.060), light, thin_;
        for (int k = 0; k < 3; k++) { light.c[k] = least(c.c[k] * 1.18 + 0.006, 1.); thin_.c[k] = 0.45 + 0.55 * least(c.c[k], 1.); }
        // Laid by a hand: thin where it ran out, off the high places first, its edge not cut with a knife.
        RField ragged = PLUS(PLUS(SAY(DRAWN), BY(LESS(FBM(0.012, 1), NUM(0.5)), 0.004 + 0.006 * worn)), BY(LESS(FBM(0.0022, 2), NUM(0.5)), 0.0022));
        RField edge = TIMES(STEPS(ragged, -0.0002, 0.0009), STEPS(SAY(INK), 0., 0.2));
        RField thin = STEPS(LESS(PLUS(BY(FBM(0.016, 3), 0.75), BY(FBM(0.0016, 4), 0.45)), NUM(0.10 + 0.55 * worn)), -0.04, 0.16);
        COAT(.color = RAMP(FBM(0.02, 5), made_dim(c, 0.78), c, light), .rough = MAYBE(PLUS(NUM(0.52), BY(FBM(0.005, 6), 0.25))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(FBM(0.003, 7), 7e-5)),
            .mask = MAYBE(BY(TIMES(edge, thin), much)));
        // A thin stain where it is rubbed away.
        TINT(thin_, BY(edge, 0.55 * much));
    } else if (is(h->kind, "brand")) {
        RField up = TIMES(STEPS(SAY(DRAWN), -0.0008, 0.0022), SAY(INK));
        D3 c = h->color.is ? h->color.v : worn > 0.5 ? d3(1.20, 1.14, 1.12) : d3(1.02, 0.60, 0.56);
        COAT(.height = MAYBE(PLUS(BY(up, 0.0008 + 0.0008 * much), BY(TIMES(up, LESS(FBM(0.006, 11), NUM(0.5))), 9e-4))));
        COAT(.color = ONE(c), .multiply = !h->color.is, .mask = MAYBE(BY(up, 0.8)));
        COAT(.rough = MAYBE(NUM(0.34)), .mask = MAYBE(BY(up, 0.75)));
    } else {
        D3 c = h->color.is ? h->color.v : d3(0.018, 0.030, 0.034), dark, light;
        double top = 0.02;
        for (int k = 0; k < 3; k++) top = most(top, c.c[k]);
        // Under the skin, so that this shows through it; years take it unevenly.
        for (int k = 0; k < 3; k++) {
            dark.c[k] = least(c.c[k] / top * (0.12 + 0.9 * top), 1.) * (1. - 0. * worn) + 0.16 * worn;
            light.c[k] = c.c[k] * (1. - 0.4 * worn) + (top > 0.1 ? 0.052 : 0.030) * worn;
        }
        RField cover = BY(TIMES(SAY(INK), LESS(NUM(1.), BY(STEPS(FBM(0.010, 21), 0.45, 0.85), 0.10 + 0.40 * worn))), much);
        // Dark ink takes the light the skin would give back, a coloured one tints it.
        TINT(dark, BY(cover, 0.94));
        COAT(.color = ONE(light), .mask = MAYBE(BY(cover, 0.62 * (1. - 0.45 * worn))));
    }
    if (h->glow > 0.) {
        D3 c = h->color.is ? h->color.v : d3(0.35, 0.80, 1.0);
        for (int k = 0; k < 3; k++) c.c[k] = c.c[k] * h->glow * 6.;
        COAT(.glow = ONE(c), .mask = MAYBE(SAY(INK)));
    }
}

// ---- on what they lie
static bool among(RTexts all, Text t) { for (size_t i = 0; i < all.n; i++) if (AT(all, i).n == t.n && !memcmp(AT(all, i).p, t.p, t.n)) return true; return false; }
bool hide_stain_on(const RStainRecipe *h, Text mat, RTexts skins) {
    if (h->on.n) return among(h->on, mat);
    if (is(h->kind, "dead")) return among(skins, mat);
    // Eyes keep clear of it. A maw's own flesh is wet and red as it is; what lies round a maw is on the skin round it.
    if (is(mat, "Eye") || is(mat, "Eyeball") || (mat.n >= sizeof GLOBE_CLEAR - 1 && !memcmp(mat.p, GLOBE_CLEAR, sizeof GLOBE_CLEAR - 1)) || is(mat, "Lash") || is(mat, "Lashes") || is(mat, "Flesh")) return false;
    return !((is(h->kind, "wet") || is(h->kind, "sweat") || is(h->kind, "grime") || is(h->kind, "dust") || is(h->kind, "snow") || is(h->kind, "frost")) && (is(mat, "Mouth") || is(mat, "Teeth")));
}
bool hide_ink_on(const RInkRecipe *h, Text mat, RTexts skins) { return among(h->on.n ? h->on : skins, mat); }

static bool under_in(const RField *f) {
    switch (f->is) {
        case FIELD_UNDER: return true;
        case FIELD_OP: for (size_t i = 0; i < f->op.of.n; i++) if (under_in(&AT(f->op.of, i))) return true; return false;
        case FIELD_STEP: return under_in(f->step.of);
        case FIELD_CURVE: return under_in(f->curve.of);
        case FIELD_WAVE: return under_in(f->wave.of);
        case FIELD_POW: return under_in(f->pow.of);
        case FIELD_MARGIN: return under_in(f->margin.of);
        case FIELD_RUNS: return f->runs.of && under_in(f->runs.of);
        default: return false;
    }
}
static bool has_under(const RLayer *l) {
    const RField *all[] = {l->rough, l->metal, l->height, l->mask, l->alpha, l->clear};
    for (int i = 0; i < 6; i++) if (all[i] && under_in(all[i])) return true;
    if (l->color && l->color->is == PAINT_RAMP && under_in(&l->color->ramp.a)) return true;
    if (l->glow && l->glow->is == PAINT_RAMP && under_in(&l->glow->ramp.a)) return true;
    for (int i = 0; l->lean && i < 3; i++) if (under_in(&l->lean->c[i])) return true;
    return false;
}
/// Behind all it has, or of the skin, under the underwear painted on it.
static void lay(Mem *m, RMat *mat, const RLayers *coats, bool under) {
    RLayers all = {0};
    size_t i = mat->layers.n;
    for (size_t k = 0; k < mat->layers.n && under; k++) if (has_under(&AT(mat->layers, k))) { i = k; break; }
    for (size_t k = 0; k < i; k++) PUSH(m, all, AT(mat->layers, k));
    for (size_t k = 0; k < coats->n; k++) PUSH(m, all, AT(*coats, k));
    for (size_t k = i; k < mat->layers.n; k++) PUSH(m, all, AT(mat->layers, k));
    mat->layers = all;
}
static RTextMats own_mats(Mem *m, const RTexture *t) { RTextMats all = {0}; for (size_t i = 0; i < t->mats.n; i++) PUSH(m, all, AT(t->mats, i)); return all; }
RTexture hide_stain_filled(Mem *m, const RTexture *t, const RStainRecipe *h, const RHideMarks *of, RTexts skins) {
    RTexture out = *t;
    RLayers coats = {0};
    hide_stain_coats(m, h, of, &coats);
    out.mats = own_mats(m, t);
    for (size_t i = 0; i < out.mats.n; i++) if (hide_stain_on(h, AT(out.mats, i).a, skins)) lay(m, &AT(out.mats, i).b, &coats, is(h->kind, "dead"));
    return out;
}
RTexture hide_ink_filled(Mem *m, const RTexture *t, const RInkRecipe *h, const RHideMarks *of, RTexts skins) {
    RTexture out = *t;
    RLayers coats = {0};
    hide_ink_coats(m, h, of, &coats);
    out.mats = own_mats(m, t);
    for (size_t i = 0; i < out.mats.n; i++) if (hide_ink_on(h, AT(out.mats, i).a, skins)) lay(m, &AT(out.mats, i).b, &coats, true);
    return out;
}
