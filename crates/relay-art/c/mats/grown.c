// src/rig/graft/paint.rs in C: what grows on a figure is painted with when nobody says: wet flesh that goes dark down a throat, yellowed teeth,
// horn, an eye. Each is a stuff of its own, so a recipe can ask for it in a colour.
#include "mats/ready.h"

static D3 by3(D3 c, double k, double r, double b) { return d3(least(c.c[0] * k, 1.), least(c.c[1] * k * r, 1.), least(c.c[2] * k * b, 1.)); }
/// Only where `mask` says, when there is one.
#define ON_MASK(f) MAYBE(mask ? TIMES(f, *mask) : (f))

static RLayers flesh_(Mem *m, const MatsLook *l) {
#define n(kind_, size_, s_) made_noise(PATTERN(made_pattern(kind_, (size_)), p_.octaves = 5; p_.seed = l->seed * 131 + s_;))
#define by(c_, k) mats_dim(c_, (k))
#define tint(c_, mask_) LAYER(.color = ONE(c_), .multiply = true, .mask = MAYBE(mask_))
#define along() MARKED("grown")
    D3 c = OWN("#7d2320");
    RField blotch = STEPS(PLUS(BY(n(PATTERN_KIND_FBM, 0.055, 1), 0.65), BY(n(PATTERN_KIND_FBM, 0.012, 2), 0.5)), 0.22, 0.95);
    RField veins = STEPS(n(PATTERN_KIND_RIDGE, 0.045, 3), 0.88, 0.99);
    RField bumps = n(PATTERN_KIND_SMOOTH, 0.0055, 4);
    RLayers v = {0};
    ADD(v, .color = RAMP(blotch, d3(c.c[0] * 0.20, c.c[1] * 0.16, c.c[2] * 0.3), by(c, 0.42), c, d3(least(c.c[0] * 1.25, 1.), c.c[1] * 2.8 + 0.02,
        c.c[2] * 2.6 + 0.02), d3(least(c.c[0] * 1.7, 1.), c.c[1] * 8. + 0.06, c.c[2] * 6.5 + 0.05)), .rough = MAYBE(PLUS(NUM(OR(l->rough, 0.18)),
        BY(n(PATTERN_KIND_FBM, 0.02, 5), 0.16))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(BY(bumps, 4.5e-4), BY(blotch, 1.1e-3)),
        BY(n(PATTERN_KIND_FBM, 0.0022, 6), 1.6e-4))));
    ADD(v, .color = ONE(d3(0.16, 0.012, 0.028)), .height = MAYBE(NUM(2.5e-4)), .mask = MAYBE(BY(veins, 0.55)));
    // Yellowish slime in the creases, and spit that shines.
    ADD(v, .color = ONE(d3(0.42, 0.24, 0.09)), .rough = MAYBE(NUM(0.1)), .mask = MAYBE(BY(TIMES(CAVITY(0.012), STEPS(n(PATTERN_KIND_FBM, 0.03, 7),
        0.45, 0.7)), 0.45)));
    ADD(v, .rough = MAYBE(NUM(0.05)), .mask = MAYBE(BY(TIMES(STEPS(n(PATTERN_KIND_FBM, 0.017, 8), 0.52, 0.62), STEPS(along(), 0.6, 0.3)), 0.8)));
    PUSH(m, v, tint(d3(0.30, 0.10, 0.12), BY(CAVITY(0.02), 0.8)));
    // Down into the dark.
    PUSH(m, v, tint(d3(0.55, 0.34, 0.38), STEPS(along(), 0.18, 0.70)));
    PUSH(m, v, BUT(tint(d3(0.05, 0.03, 0.04), STEPS(along(), 0.58, 1.)), x_.rough = MAYBE(NUM(0.9));));
    return v;
}
#undef n
#undef by
#undef tint
#undef along

static RLayers fang_(Mem *m, const MatsLook *l) {
    double dirt = within(l->dirt, 0., 1.);
#define n(kind_, size_, s_) made_noise(PATTERN(made_pattern(kind_, (size_)), p_.octaves = 5; p_.seed = l->seed * 131 + s_;))
#define by(c_, k) mats_dim(c_, (k))
#define along() MARKED("grown")
    D3 c = OWN("#d9c08a");
    RField grain = made_noise(PATTERN(made_pattern(PATTERN_KIND_FBM, 0.012), p_.seed = l->seed + 11; p_.octaves = 4;));
    RField s = PLUS(PLUS(along(), BY(LESS(grain, NUM(0.5)), 0.55)), NUM(0.03));
    RLayers v = {0};
    ADD(v, .color = RAMP(s, d3(c.c[0] * 0.34, c.c[1] * 0.20, c.c[2] * 0.12), d3(c.c[0] * 0.62, c.c[1] * 0.46, c.c[2] * 0.30), by(c, 0.92), d3(c.c[0],
        c.c[1] * 1.04, c.c[2] * 1.22), d3(least(c.c[0] * 1.1, 1.), least(c.c[1] * 1.2, 1.), least(c.c[2] * 1.6, 1.))),
        .rough = MAYBE(PLUS(NUM(OR(l->rough, 0.24)), BY(grain, 0.22))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(n(PATTERN_KIND_FBM, 0.004,
        12), 1.8e-4), BY(n(PATTERN_KIND_RIDGE, 0.02, 13), 2e-4))));
    // Cracks along it with dirt in them, brown spots, and what has dried on at the root.
    ADD(v, .color = ONE(d3(0.10, 0.05, 0.025)), .height = MAYBE(NUM(-2e-4)), .mask = MAYBE(BY(STEPS(n(PATTERN_KIND_RIDGE, 0.017, 14), 0.965, 1.),
        0.55)));
    ADD(v, .color = ONE(d3(0.20, 0.10, 0.04)), .mask = MAYBE(BY(TIMES(STEPS(n(PATTERN_KIND_FBM, 0.008, 15), 0.60, 0.78), LESS(NUM(1.), along())),
        0.6)));
    ADD(v, .color = ONE(d3(0.13, 0.018, 0.012)), .rough = MAYBE(NUM(0.2)), .mask = MAYBE(BY(STEPS(PLUS(along(), BY(LESS(n(PATTERN_KIND_FBM, 0.009,
        16), NUM(0.5)), 0.5)), 0.34, 0.12), 0.55 + 0.4 * dirt)));
    return v;
}
#undef n
#undef by
#undef along

static RLayers horn_(Mem *m, const MatsLook *l) {
#define n(kind_, size_, s_) made_noise(PATTERN(made_pattern(kind_, (size_)), p_.octaves = 5; p_.seed = l->seed * 131 + s_;))
#define by(c_, k) mats_dim(c_, (k))
#define along() MARKED("grown")
    D3 c = OWN("#6d5a45");
    RField long_ = made_noise(PATTERN(made_pattern(PATTERN_KIND_FBM, 0.022), p_.seed = l->seed + 21; p_.octaves = 5;));
    RField s = PLUS(along(), BY(LESS(long_, NUM(0.5)), 0.5));
    RLayers v = {0};
    ADD(v, .color = RAMP(s, by(c, 0.42), by(c, 0.9), d3(c.c[0] * 1.25, c.c[1] * 1.2, c.c[2] * 1.1), by(c, 0.7), by(c, 0.25)),
        .rough = MAYBE(PLUS(NUM(OR(l->rough, 0.42)), BY(long_, 0.22))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(n(PATTERN_KIND_FBM, 0.005,
        22), 3.5e-4), BY(n(PATTERN_KIND_RIDGE, 0.018, 23), 3e-4))));
    ADD(v, .color = ONE(by(c, 0.12)), .rough = MAYBE(NUM(0.9)), .mask = MAYBE(BY(CAVITY(0.01), 0.85)));
    ADD(v, .color = ONE(d3(least(c.c[0] * 1.9 + 0.1, 1.), least(c.c[1] * 1.9 + 0.09, 1.), least(c.c[2] * 1.8 + 0.07, 1.))),
        .rough = MAYBE(NUM(0.35)), .mask = MAYBE(BY(TIMES(EDGE(0.006), STEPS(n(PATTERN_KIND_FBM, 0.012, 24), 0.4, 0.7)), 0.55)));
    ADD(v, .color = ONE(d3(0.07, 0.03, 0.02)), .mask = MAYBE(BY(STEPS(along(), 0.14, 0.02), 0.6)));
    return v;
}
#undef n
#undef by
#undef along

static RLayers eyeball_(Mem *m, const MatsLook *l) {
#define n(kind_, size_, s_) made_noise(PATTERN(made_pattern(kind_, (size_)), p_.octaves = 5; p_.seed = l->seed * 131 + s_;))
#define by(c_, k) mats_dim(c_, (k))
    D3 c = OWN("#b98a1f");
    RField x = LESS(BY(MARKED("grown"), 2.), NUM(1.));
    RField y = LESS(BY(MARKED("round"), 2.), NUM(1.));
    // Radians from its front.
    RField a = BY(POWER(PLUS(TIMES(x, x), TIMES(y, y)), 0.5), 3.2);
    double r0 = 0.56;
    RField ring = BY(a, 1. / r0);
    RField rays = made_noise(PATTERN(made_pattern(PATTERN_KIND_FBM, 0.0016), p_.octaves = 3; p_.seed = l->seed + 31;));
    RLayers v = {0};
    ADD(v, .color = RAMP(STEPS(a, 0.6, 1.2), made_hex("#e9dccb"), made_hex("#dcb9a4"), made_hex("#a84c3c")), .rough = MAYBE(PLUS(NUM(0.05),
        BY(n(PATTERN_KIND_FBM, 0.01, 33), 0.12))), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
    ADD(v, .color = ONE(d3(0.62, 0.07, 0.05)), .mask = MAYBE(BY(TIMES(STEPS(n(PATTERN_KIND_RIDGE, 0.0048, 32), 0.86, 0.98), STEPS(a, 0.6, 0.95)),
        0.7)));
    ADD(v, .color = RAMP(PLUS(BY(ring, 0.86), BY(LESS(rays, NUM(0.5)), 0.35)), by(c, 0.15), by(c, 0.5), by(c, 1.35), c, by(c, 0.6), by(c, 0.08)),
        .mask = MAYBE(STEPS(ring, 1.06, 0.95)));
    ADD(v, .color = ONE(d3(0.003, 0.003, 0.003)), .mask = MAYBE(STEPS(ring, 0.46, 0.38)));
    return v;
}
#undef n
#undef by

static RLayers bone_of(Mem *m, const MatsLook *l, D3 c, double dirt, RField tone, RFieldMay mask) {
#define n(kind_, size_, s_) made_noise(PATTERN(made_pattern(kind_, (size_)), p_.octaves = 5; p_.seed = l->seed * 131 + s_;))
#define by(k, r_, b_) by3(c, (k), (r_), (b_))
    RField s = PLUS(PLUS(tone, BY(LESS(n(PATTERN_KIND_FBM, 0.028, 41), NUM(0.5)), 0.75)), BY(LESS(n(PATTERN_KIND_FBM, 0.006, 42), NUM(0.5)), 0.35));
    RLayers v = {0};
    ADD(v, .color = RAMP(s, by(0.30, 0.80, 0.62), by(0.62, 0.92, 0.82), by(0.92, 1., 0.98), by(1.12, 1.02, 1.08)),
        .rough = MAYBE(PLUS(NUM(OR(l->rough, 0.52)), BY(n(PATTERN_KIND_FBM, 0.012, 43), 0.26))), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(BY(n(PATTERN_KIND_FBM, 0.003, 44), 2.4e-4), BY(TIMES(STEPS(n(PATTERN_KIND_CELLS, 0.0022, 45), 0.45, 0.1),
        STEPS(n(PATTERN_KIND_FBM, 0.02, 46), 0.45, 0.6)), -2.8e-4))), .mask = mask);
    // Hair cracks, dirt where it is low, and edges worn pale.
    ADD(v, .color = ONE(d3(0.075, 0.045, 0.03)), .height = MAYBE(NUM(-2.5e-4)), .mask = ON_MASK(BY(TIMES(STEPS(n(PATTERN_KIND_CRACKS, 0.016, 47),
        0.05, 0.), STEPS(n(PATTERN_KIND_FBM, 0.03, 48), 0.42, 0.6)), 0.8)));
    ADD(v, .color = ONE(d3(0.085, 0.05, 0.035)), .rough = MAYBE(NUM(0.8)), .mask = ON_MASK(BY(CAVITY(0.005), 0.45 + 0.5 * dirt)));
    ADD(v, .color = ONE(by(1.28, 1.02, 1.04)), .rough = MAYBE(NUM(0.42)), .mask = ON_MASK(BY(EDGE(0.004), 0.6)));
    return v;
}
#undef n
#undef by

bool mats_grown(Mem *m, Text kind, const MatsLook *l, RLayers *out) {
    if (recipe_is(kind, "flesh")) join(m, out, flesh_(m, l));
    else if (recipe_is(kind, "fang")) join(m, out, fang_(m, l));
    else if (recipe_is(kind, "horn")) join(m, out, horn_(m, l));
    else if (recipe_is(kind, "bone")) join(m, out, bone_of(m, l, OWN("#bdb29d"), l->dirt, PLUS(BY(STEPS(MARKED("grown"), 0., 0.7), 0.45), NUM(0.34)), NULL));
    else if (recipe_is(kind, "eyeball")) join(m, out, eyeball_(m, l));
    else return false;
    return true;
}

void mats_crusted(Mem *m, RD3Opt color, uint32_t seed, RLayers *out) {
    MatsLook look = mats_usual();
    look.seed = seed;
    RField there = MARKED("crust");
    RField rough = LESS(BY(made_noise(PATTERN(made_pattern(PATTERN_KIND_FBM, 0.005), p_.octaves = 4; p_.seed = seed + 91;)), 0.10), NUM(0.05));
    ADD(*out, .color = ONE(d3(0.62, 0.36, 0.36)), .multiply = true, .mask = MAYBE(BY(STEPS(there, 0.06, 0.40), 0.85)));
    ADD(*out, .rough = MAYBE(NUM(0.34)), .mask = MAYBE(BY(STEPS(there, 0.2, 0.42), 0.6)));
    RField tone = PLUS(PLUS(BY(MARKED("plate"), 0.40), BY(STEPS(there, 0.5, 1.), 0.30)), NUM(0.08));
    join(m, out, bone_of(m, &look, color.is ? color.v : made_hex("#bdb29d"), 0.6, tone, MAYBE(STEPS(PLUS(there, rough), 0.42, 0.52))));
    // The cracks between plates go down into the dark.
    ADD(*out, .color = ONE(d3(0.16, 0.085, 0.08)), .rough = MAYBE(NUM(0.62)), .multiply = true, .mask = MAYBE(BY(TIMES(STEPS(there, 0.42, 0.5), STEPS(there, 0.76, 0.60)), 0.92)));
    // Near its edge what is under it shows through, and all of it is stained in patches.
    RField patch = made_noise(PATTERN(made_pattern(PATTERN_KIND_FBM, 0.05), p_.octaves = 5; p_.seed = seed + 92;));
    ADD(*out, .color = ONE(d3(0.60, 0.44, 0.42)), .multiply = true, .mask = MAYBE(BY(TIMES(STEPS(there, 0.40, 0.50), STEPS(there, 0.86, 0.52)), 0.75)));
    ADD(*out, .color = ONE(d3(0.66, 0.58, 0.52)), .multiply = true, .mask = MAYBE(BY(TIMES(STEPS(there, 0.42, 0.5), STEPS(patch, 0.46, 0.72)), 0.7)));
}
