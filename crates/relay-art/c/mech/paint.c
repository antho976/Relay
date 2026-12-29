// What a robot is painted with: worn paint on its plates, cast and turned steel under them, rubber, and lights. src/mech/paint.rs in C.
#include "mech/mech.h"
#include "mats/mats.h"
#include "stuff/made.h"

/// Colours by a word: the paint, what goes with it for the trim, and for the marks.
const MechPaint mech_COATS[10] = {
    {"olive", "#555b3e", "#a8661b", "#d8d3bf"}, {"sand", "#a88f66", "#7a3a24", "#efe6cf"}, {"white", "#d3d2cb", "#c4571b", "#2a2c30"}, {"grey", "#6d7378", "#b8791a", "#e2dfd4"}, {"navy", "#2c3e57", "#b9bcbc", "#e2dfd4"},
    {"red", "#8e2a20", "#2b2a2b", "#e2dfd4"}, {"yellow", "#c8921c", "#2c2b2a", "#1f1e1d"}, {"orange", "#c0551a", "#34363a", "#e8e4d8"}, {"black", "#26282c", "#8b1f1a", "#c9c5ba"}, {"teal", "#2f6463", "#c9c4b4", "#e2dfd4"}};
const char *const mech_GLOWS[6][2] = {{"cyan", "#35d0ff"}, {"amber", "#ff9a2a"}, {"red", "#ff2d1c"}, {"green", "#4dff7a"}, {"white", "#eaf4ff"}, {"violet", "#9a5cff"}};

/// How large a robot's wear is: that of its patterns against a person's things, how far from an edge its paint goes, how high the mud
/// stands on it (metres), and how much of the wear asked for it shows.
typedef struct { double grain, edge, mud, worn; } Size;
static Size size_of(Mem *m, const RRobot *r) {
    const MechKind *own = mech_kind(rig_words(m, "%.*s", (int)r->kind.n, r->kind.p));
    // A chip in the paint of something large is larger, though not by as much.
    double k = r->height / (own ? own->height : 1.8), g = sqrt(k);
    // A flier is kept clean, or does not fly.
    if (recipe_is(r->kind, "drone")) return (Size){0.45 * g, 0.0016 * g, 0., 0.75};
    if (recipe_is(r->kind, "spider")) return (Size){0.65 * g, 0.0036 * g, 0.10 * k, 1.};
    if (recipe_is(r->kind, "humanoid")) return (Size){0.6 * g, 0.0034 * g, 0.10 * k, 0.85};
    return (Size){2.6 * g, 0.034 * g, 1.05 * k, 1.};
}
static D3 shade(D3 c, double by) { return d3(within(c.c[0] * by, 0., 1.), within(c.c[1] * by, 0., 1.), within(c.c[2] * by, 0., 1.)); }
static D3 even(double x) { return d3(x, x, x); }

#define EDGE(x) ((RField){.is = FIELD_EDGE, .edge = x})
#define PART ((RField){.is = FIELD_PART})
#define UP ((RField){.is = FIELD_FACING, .facing = {{0., 0., 1.}}})
#define OFF(f) PLUS(f, NUM(-0.5))
#define LAYER(...) PUSH(m, v, ((RLayer){__VA_ARGS__}))
typedef struct { const Size *s; uint32_t seed; } Seeds;
static RPattern pattern(const Seeds *w, RPatternKind kind, double size, uint32_t k) { RPattern p = made_pattern(kind, size * w->s->grain); p.octaves = 0; p.seed = w->seed * 131u + k; return p; }
static RField cloud(const Seeds *w, double size, double gain, uint32_t k) { RPattern p = pattern(w, PATTERN_KIND_FBM, size, k); p.rough = gain; p.warp = 0.3; return made_noise(p); }
static RField ragged(Mem *m, const Seeds *w, double size, uint32_t k) { RPattern p = pattern(w, PATTERN_KIND_FBM, size / w->s->grain, k); p.rough = 0.72; p.warp = 0.4; return OFF(made_noise(p)); }

/// What gathers where nothing wipes it.
static RLayer corners(Mem *m, const Size *s, double dirt, RField cloud_) {
    double reach = 0.045 * s->grain; RField ao = {.is = FIELD_AO, .ao = reach}, cavity = {.is = FIELD_CAVITY, .cavity = reach * 0.35}, deep = MOST(BY(STEPS(TURNED(ao), 0.12, 0.80), 0.95), BY(cavity, 0.9));
    return (RLayer){.color = ONE(made_hex("#231d17")), .rough = MAYBE(NUM(0.88)), .metal = MAYBE(NUM(0.)), .mask = MAYBE(BY(STEPS(PLUS(deep, BY(OFF(cloud_), 0.7)), 0.16, 0.90), least(0.35 + 1.3 * dirt, 0.95)))};
}
/// Paint on plate: it goes at the edges first, in some places more than in others, over a primer that shows round what is bare; rubbed pale
/// beside them, dark in its corners. `part`: some plates were painted at another time.
static RMat painted(Mem *m, D3 c, double rough, const Size *s, double wear, double dirt, uint32_t seed, bool part) {
    RLayers v = {0}; const Seeds w_ = {s, seed}, *w = &w_; wear = within(wear * s->worn, 0., 1.);
    MatsLook l = mats_usual(); l.color = (RD3Opt){true, made_hex("#8d9094")}; l.rough = (RRealOpt){true, 0.36}; l.wear = 0.3; l.dirt = 0.3 * dirt; l.scale = s->grain; l.seed = seed + 9; l.rust = (RRealOpt){true, 0.};
    if (!mats_made(m, T("steel"), &l, &v)) give_up("a robot: no steel");
    // Whole plates are knocked about and others hardly touched.
    RField where = STEPS(cloud(w, 0.30, 0.5, 11), 0.34, 0.66);
    RField gone = PLUS(TIMES(EDGE(s->edge), PLUS(NUM(0.42), BY(where, 0.75))), TIMES(BY(ragged(m, w, s->edge * 3.2, 12), 1.15), STEPS(EDGE(s->edge * 2.4), 0.02, 0.25)));
    double cut = 0.98 - 0.72 * wear, tile = within(s->grain, 0.25, 4.);
    LAYER(.color = ONE(made_to(shade(c, 0.45), made_hex("#6b625a"), 0.55)), .rough = MAYBE(NUM(0.8)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(5e-5)), .mask = MAYBE(STEPS(gone, cut + 0.10, cut + 0.07)), .fill = 0.6, .grain = made_grain("plaster", tile));
    RField on = STEPS(gone, cut, cut - 0.02);
    // No two plates quite of a tone.
    RField tone = PLUS(PLUS(PLUS(NUM(0.5), BY(OFF(PART), 0.42)), BY(OFF(cloud(w, 0.40, 0.55, 13)), 0.8)), BY(OFF(cloud(w, 0.03, 0.65, 14)), 0.25));
    LAYER(.color = RAMP(tone, shade(c, 0.80), shade(c, 0.91), shade(c, 1.), shade(c, 1.07), shade(c, 1.16)),
          .rough = MAYBE(PLUS(PLUS(NUM(rough), BY(OFF(cloud(w, 0.09, 0.62, 15)), 0.30)), BY(OFF(cloud(w, 0.008, 0.6, 16)), 0.10))), .metal = MAYBE(NUM(0.)),
          .height = MAYBE(PLUS(PLUS(NUM(1.1e-4), BY(made_noise(pattern(w, PATTERN_KIND_SMOOTH, 0.0024, 17)), 2e-5)), BY(cloud(w, 0.03, 0.5, 18), 5e-5))), .mask = MAYBE(on), .fill = 0.9, .grain = made_grain("paint", tile));
    if (part) LAYER(.color = ONE(made_to(shade(c, 0.40), made_hex("#5a4a40"), 0.5)), .mask = MAYBE(TIMES(STEPS(PART, 0.900, 0.901), on)));
    // Rubbed thin and pale beside what is bare.
    LAYER(.color = ONE(made_to(shade(c, 1.45), d3(0.62, 0.62, 0.60), 0.18)), .rough = MAYBE(NUM(most(rough - 0.10, 0.15))), .mask = MAYBE(BY(TIMES(STEPS(PLUS(EDGE(s->edge * 2.2), BY(ragged(m, w, s->edge * 6., 19), 0.5)), 0.30, 0.95), on), least(0.25 + 0.9 * wear, 0.8))));
    // A few long scrapes where it is worn at all.
    RPattern scrape = pattern(w, PATTERN_KIND_SCRATCHES, 0.07, 20), run = pattern(w, PATTERN_KIND_FBM, 0.026, 21); scrape.wide = 0.0005 * s->grain; scrape.share = least(0.5 * wear, 0.5);
    LAYER(.color = ONE(made_to(shade(c, 1.5), even(0.55), 0.35)), .rough = MAYBE(NUM(0.6)), .mask = MAYBE(BY(TIMES(made_noise(scrape), where), 0.55)));
    // Runs of dirt down what stands upright, and dust on what lies flat.
    run.stretch = d3(1., 1., 8.); run.rough = 0.6; run.warp = 0.12;
    LAYER(.color = ONE(made_hex("#74695a")), .multiply = true, .mask = MAYBE(BY(TIMES(STEPS(made_noise(run), 0.54, 0.86), STEPS(UP, 0.55, 0.05)), least(1.1 * dirt, 0.8))));
    LAYER(.color = ONE(made_hex("#a3947a")), .rough = MAYBE(NUM(0.85)), .mask = MAYBE(BY(TIMES(STEPS(UP, 0.55, 1.), STEPS(cloud(w, 0.10, 0.65, 22), 0.40, 0.75)), 0.55 * dirt)));
    PUSH(m, v, corners(m, s, dirt, cloud(w, 0.05, 0.66, 24)));
    return (RMat){v};
}

RTexture mech_texture(Mem *m, const RRobot *r, const MechBuilt *b, const MechCoat *c, RSpan span) {
    const Size size = size_of(m, r), *s = &size; RTextMats mats = {0}; RLayers v = {0}; const uint32_t seed = c->seed * 7u; bool drone = recipe_is(r->kind, "drone");
#define MAT(name, ...) PUSH(m, mats, ((RTextMat){T(name), __VA_ARGS__}))
    MAT("Armor", painted(m, c->paint, 0.46, s, c->wear * 1., c->dirt, seed + 1, recipe_is(r->kind, "spider")));
    MAT("Trim", painted(m, c->trim, 0.42, s, c->wear * 0.95, c->dirt, seed + 2, false));
    MAT("Mark", painted(m, c->mark, 0.55, s, c->wear * 0.8, c->dirt, seed + 3, false));
    // What carries it is painted as machines are, dark, and goes bare at its edges as its plates do.
    MAT("Frame", painted(m, made_hex("#33353a"), 0.50, s, c->wear * 0.75, c->dirt * 0.9, seed + 4, false));
    const struct { const char *name, *of; D3 color; double rough, wear, dirt; } ready[2] = {{"Steel", "steel", made_hex("#b4b6b9"), 0.26, 0.6, 0.6}, {"Rubber", "rubber", d3(0.02, 0.02, 0.021), 0.72, 0.4, 0.8}};
    for (uint32_t i = 0; i < 2; i++) {
        MatsLook l = mats_usual(); RMat of = {0}; l.color = (RD3Opt){true, ready[i].color}; l.rough = (RRealOpt){true, ready[i].rough}; l.wear = within(c->wear * ready[i].wear * s->worn, 0., 1.); l.dirt = within(c->dirt * ready[i].dirt, 0., 1.);
        l.age = least(0.25 + 0.5 * c->dirt, 1.); l.scale = s->grain; l.seed = seed + 5 + i; l.rust = (RRealOpt){true, 0.};
        if (!mats_made(m, recipe_words(ready[i].of), &l, &of.layers)) give_up("a robot: a stuff that is not there");
        PUSH(m, mats, ((RTextMat){recipe_words(ready[i].name), of}));
    }
    RPattern fog = made_pattern(PATTERN_KIND_FBM, 0.02 * s->grain); fog.seed = c->seed + 40;
    LAYER(.color = ONE(d3(0.013, 0.013, 0.014)), .rough = MAYBE(PLUS(NUM(0.62), BY(OFF(made_noise(fog)), 0.2))), .metal = MAYBE(NUM(0.)));
    MAT("Dark", {v}); v = (RLayers){0};
#undef MAT
    // Over all of it: mud as high as it wades, and what its guns and its outlets have blackened.
#define RAGGED(size_, k_) ({ RPattern p_ = made_pattern(PATTERN_KIND_FBM, size_); p_.octaves = 0; p_.rough = 0.66; p_.warp = 0.4; p_.seed = c->seed * 53u + (k_); OFF(made_noise(p_)); })
    if (s->mud > 0. && c->dirt > 0.) {
        RField z = {.is = FIELD_AXIS, .axis = 2}, low = PLUS(PLUS(STEPS(z, s->mud, s->mud * 0.05), BY(RAGGED(s->mud * 0.55, 1), 1.5)), NUM((c->dirt - 0.35) * 0.9));
        LAYER(.color = RAMP(PLUS(RAGGED(s->mud * 0.3, 2), NUM(0.5)), made_hex("#3f3225"), made_hex("#5c4a36"), made_hex("#786449")), .rough = MAYBE(NUM(0.92)), .metal = MAYBE(NUM(0.)), .mask = MAYBE(BY(STEPS(low, 0.62, 0.98), 0.88)));
    }
    for (size_t i = 0; i < b->soot.n; i++) {
        const MechSoot *q = &b->soot.p[i]; double far = (double)q->r; RField place_ = {.is = FIELD_NEAR, .near = {.r = far}}; PUSH(m, place_.near.points, d3((double)q->at.c[0], (double)q->at.c[1], (double)q->at.c[2]));
        RField near = PLUS(place_, BY(RAGGED(far * 0.5, 3 + (uint32_t)i), 0.55));
        LAYER(.color = ONE(made_hex("#0d0b0a")), .rough = MAYBE(NUM(0.9)), .metal = MAYBE(NUM(0.)), .mask = MAYBE(BY(STEPS(near, 0.10, 0.85), least(0.45 + c->dirt, 0.92))));
    }
#undef RAGGED
    uint32_t px = c->has_size ? c->size : drone ? 2048 : 4096;
    RTexture t = {.mats = mats, .over = v, .size = px, .margin = px / 512 > 2 ? px / 512 : 2, .grain = 1., .green = GREEN_UNREAL, .out = TEX_OUT_GLB, .span = span};
    PUSH(m, t.dense, ((RTextReal){T("Mark"), 1.6})); PUSH(m, t.dense, ((RTextReal){T("Dark"), 0.4})); PUSH(m, t.dense, ((RTextReal){T("Rubber"), 0.7}));
    RTexSet set = {.name = T("Works"), .size = px / 2 > 256 ? px / 2 : 256, .margin = px / 1024 > 2 ? px / 1024 : 2};
    PUSH(m, set.mats, T("Frame")); PUSH(m, set.mats, T("Steel")); PUSH(m, set.mats, T("Rubber")); PUSH(m, set.mats, T("Dark"));
    PUSH(m, t.sets, set);
    return t;
}
const char *mech_glow(Mem *m, const MechCoat *c) {
    int x[3]; for (int k = 0; k < 3; k++) { double v = round(within(c->glow.c[k], 0., 1.) * 255.); x[k] = v > 0. ? (int)v : 0; }
    return rig_words(m, "Glow_%02x%02x%02x", (unsigned)x[0], (unsigned)x[1], (unsigned)x[2]);
}
RStuffs mech_stuffs(Mem *m, const MechCoat *c, RSpan span) {
    RStuffs all = {0};
#define REAL(x) ((RRealOpt){true, x})
#define COLOR(...) ((RD3Opt){true, d3(__VA_ARGS__)})
    PUSH(m, all, ((RStuff){.name = T("Lens"), .color = COLOR(0.006, 0.008, 0.012), .rough = REAL(0.04), .metal = REAL(0.), .span = span}));
    PUSH(m, all, ((RStuff){.name = T("Glass"), .color = COLOR(0.50, 0.60, 0.52), .rough = REAL(0.04), .metal = REAL(0.), .glass = 1.0, .ior = REAL(1.45), .depth = REAL(0.05), .span = span}));
    PUSH(m, all, ((RStuff){.name = recipe_words(mech_glow(m, c)), .color = COLOR(0.3 + 0.7 * c->glow.c[0], 0.3 + 0.7 * c->glow.c[1], 0.3 + 0.7 * c->glow.c[2]), .rough = REAL(0.4), .metal = REAL(0.), .glow = {true, c->glow}, .power = REAL(9.), .span = span}));
    return all;
}
const char *mech_plain(const char *n) {
    if (!strcmp(n, "Steel") || !strcmp(n, "Frame")) return "steel";
    if (!strcmp(n, "Rubber") || !strcmp(n, "Dark") || !strcmp(n, "Lens") || !strcmp(n, "Glass")) return "bakelite";
    return !strncmp(n, "Glow", 4) ? "neon" : "enamel";
}
