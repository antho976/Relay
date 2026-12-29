#include "stuff/water.h"
#include "stuff/made.h"
#include "stuff/stuff.h"

const char *const water_names[WATER_KINDS] = {"stream", "turquoise", "milky", "sea", "dark", "swamp", "falls", "puddle"};
static const WaterReady ready[WATER_KINDS] = {
    {{{0.52, 0.70, 0.60}}, 1.2, 0.03, 1., 1.},
    {{{0.16, 0.74, 0.70}}, 1.5, 0.34, 0.5, 0.7},
    {{{0.30, 0.66, 0.66}}, 0.6, 0.75, 0.6, 0.8},
    {{{0.22, 0.58, 0.66}}, 3.0, 0.16, 1.7, 1.},
    {{{0.34, 0.36, 0.28}}, 1.0, 0.05, 0.6, 0.8},
    {{{0.30, 0.34, 0.14}}, 0.5, 0.35, 0.25, 0.3},
    {{{0.86, 0.92, 0.94}}, 1., 0.5, 1., 1.},
    {{{0.30, 0.23, 0.15}}, 0.10, 0.45, 0.06, 0.},
};
bool water_ready(Text kind, WaterReady *out) {
    for (int i = 0; i < WATER_KINDS; i++) if (recipe_is(kind, water_names[i])) { *out = ready[i]; return true; }
    return false;
}
RWater water_plain(Text name, bool falls, RSpan span) {
    const WaterReady *w = &ready[falls ? 6 : 0];
    return (RWater){.name = name, .falls = falls, .color = w->color, .clear = w->clear, .murk = w->murk, .ripple = w->ripple, .foam = w->foam, .speed = falls ? 6. : 1.6, .ripples = T(""), .white = T(""), .metres = {{4., 2.5}}, .span = span};
}

static RField noise(RPatternKind kind, double size, D3 stretch, double rough, double warp, uint32_t seed) {
    RPattern p = made_pattern(kind, size);
    if (kind == PATTERN_KIND_FBM || kind == PATTERN_KIND_RIDGE) p.octaves = 0;
    p.stretch = stretch;
    p.rough = rough;
    p.warp = warp;
    p.seed = seed;
    return made_noise(p);
}
#define EVEN d3(1., 1., 1.)

/// Small waves that cross: read for how they lean, not for a colour.
static void ripples(Mem *m, RLayers *out) {
#define WAVE(size, k) noise(PATTERN_KIND_FBM, size, EVEN, 0.42, 0.7, k)
    COAT(.color = ONE(d3(0.5, 0.5, 0.5)), .rough = MAYBE(NUM(0.05)), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(PLUS(BY(WAVE(1.6, 3), 0.085), BY(noise(PATTERN_KIND_RIDGE, 0.9, EVEN, 0.35, 0.5, 4), 0.035)), BY(WAVE(0.36, 5), 0.014))));
}
/// Foam: a net of white threads round holes, thick in some places.
static void foam(Mem *m, RLayers *out) {
#define NET(size, k) STEPS(noise(PATTERN_KIND_CRACKS, size, EVEN, 0.5, 0.75, k), 0.34, 0.02)
    RField some = noise(PATTERN_KIND_FBM, 0.9, EVEN, 0.6, 0.6, 9), fine = noise(PATTERN_KIND_FBM, 0.10, EVEN, 0.7, 0.3, 10);
    RField much = LESS(PLUS(PLUS(BY(MOST(NET(0.42, 7), BY(NET(0.17, 8), 0.75)), 0.55), BY(some, 0.5)), BY(fine, 0.35)), NUM(0.17));
    COAT(.color = RAMP(much, d3(0., 0., 0.), d3(1., 1., 1.)), .rough = MAYBE(NUM(0.8)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(much, 0.02)));
}
/// Falling water: threads that run down it, in curtains, with clumps that are further on than the rest.
static void threads(Mem *m, RLayers *out) {
    RField broad = noise(PATTERN_KIND_FBM, 0.9, d3(1., 4.5, 1.), 0.55, 0.35, 21), thin = noise(PATTERN_KIND_RIDGE, 0.22, d3(1., 9., 1.), 0.55, 0.45, 22);
    RField fine = noise(PATTERN_KIND_RIDGE, 0.075, d3(1., 11., 1.), 0.6, 0.3, 23), clump = noise(PATTERN_KIND_FBM, 0.8, d3(1., 1.7, 1.), 0.62, 0.9, 24);
    RField much = PLUS(PLUS(PLUS(BY(broad, 0.75), BY(thin, 0.42)), BY(fine, 0.30)), BY(clump, 0.45));
    COAT(.color = RAMP(much, d3(0.52, 0.62, 0.66), d3(0.80, 0.87, 0.90), d3(0.93, 0.95, 0.96)), .rough = MAYBE(NUM(0.55)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(much, 0.05)), .alpha = MAYBE(BY(LESS(much, NUM(0.46)), 1.7)));
}

static Text tile(Mem *m, RRecipe *r, Text name, double metres, void (*layers)(Mem *, RLayers *), RSpan span) {
    for (size_t i = 0; i < r->tiles.n; i++) if (recipe_alike(r->tiles.p[i].name, name)) return name;
    RTile t = {.name = name, .size = 1024, .metres = metres, .green = GREEN_UNREAL, .out = TEX_OUT_PNG, .span = span};
    layers(m, &t.layers);
    PUSH(m, r->tiles, t);
    return name;
}
void water_settle(Mem *m, RRecipe *r, const RWater *of, RStuffs *stuffs) {
    RWater w = *of;
    w.metres = w.falls ? (D2){{4., 5.}} : (D2){{4., 2.5}};
    w.ripples = tile(m, r, T("T_WaterRipples"), 4., ripples, w.span);
    w.white = w.falls ? tile(m, r, T("T_WaterFalls"), 5., threads, w.span) : tile(m, r, T("T_WaterFoam"), 2.5, foam, w.span);
    bool there = false;
    for (size_t i = 0; i < stuffs->n; i++) there |= recipe_alike(stuffs->p[i].name, w.name);
    if (!there) {
        RStuff s = {.name = T("")};
        if (w.falls) {
            s.color = (RD3Opt){true, d3(0.86, 0.92, 0.94)};
            s.rough = (RRealOpt){true, 0.6};
            s.sheer = 0.35;
            s.two_sided = (RBoolOpt){true, true};
        } else {
            stuff_like(T("water"), &s);
            s.color = (RD3Opt){true, w.color};
            s.depth = (RRealOpt){true, w.clear};
        }
        s.name = w.name;
        s.marks = true;
        s.span = w.span;
        PUSH(m, *stuffs, s);
    }
    PUSH(m, r->waters, w);
}
