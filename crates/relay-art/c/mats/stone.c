// Quarried stone (src/tex/mats/stone.rs, and of mats.rs the rest of the six): relief that light can lie in, one calm tone a block and no two
// blocks alike, and the same years over all of it: breaks, a dark skin where no rain comes, streaks where it runs, lichen, and moss in the
// joints.
#include "mats/ready.h"

/// Blocks of one quarry are not of one bed: some darker, some warmer.
static RLayers each_block(Mem *m) {
    return LAYERS(STAIN(d3(0.40, 0.35, 0.28), BY(PART, 0.55)), STAIN(d3(0.69, 0.51, 0.32), BY(WAVES(PART, 0.175), 0.42)));
}

/// Hairline cracks far apart, dark and sharp.
static RLayer cracks(Mem *m, const MatsLook *l, D3 c, uint32_t k) {
    RField line = STEPS(made_noise(PATTERN(OF(PATTERN_KIND_RIDGE, 0.55, k), p_.octaves = 6; p_.rough = 0.5; p_.warp = 0.35;)), 0.991, 0.997);
    return LAYER(.color = ONE(shade(c, 0.14, 0.)), .height = MAYBE(NUM(-2e-3)), .mask = MAYBE(BY(TIMES(line, STEPS(CLOUD(0.4, 0.5, 0.3, k + 1), 0.52,
        0.60)), 0.3 + 0.7 * within(l->age, 0., 1.))));
}

/// The same, broken faces having the fine grain `tile`.
static RLayers aged_of(Mem *m, const MatsLook *l, const char *tile, D3 c, double moss) {
    double age = within(l->age, 0., 1.);
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    RField up = UP;
    RField low = PLUS(PLUS(BY(STEPS(TURNED(AO(0.10)), 0.05, 0.75), 0.6), BY(CAVITY(0.03), 0.5)), BY(MARKED("low"), 0.6));
    RLayers v = {0};
    // A fresh break: cleaner, paler, with a grain of its own.
    PUSH(m, v, ON(tile, .color = RAMP(CLOUD(0.012, 0.74, 0.3, 201), shade(c, 0.9, 0.), shade(c, 1.3, 0.05), shade(c, 1.6, 0.1)),
        .rough = MAYBE(NUM(least(ROUGH(0.9) + 0.03, 0.96))), .height = MAYBE(BY(CLOUD(0.010, 0.72, 0.3, 202), 2.0e-3)),
        .mask = MAYBE(BY(MARKED("broken"), 0.9))));
    if (age > 0.) {
        // What the air leaves: a dark skin where rain never comes; and what rain washed down the sides.
        PUSH(m, v, STAIN(d3(0.070, 0.061, 0.048), BY(STEPS(PLUS(PLUS(PLUS(BY(low, 0.9), BY(CLOUD(0.22, 0.6, 0.3, 204), 0.55)), BY(PLUS(CLOUD(0.012,
            0.75, 0., 205), NUM(-0.5)), 0.5)), NUM(-0.1)), 0.42, 0.95), 0.12 + 0.80 * age)));
        PUSH(m, v, STAIN(d3(0.159, 0.136, 0.102), BY(TIMES(TIMES(CURVE(up, {-0.3, 0.}, {0., 1.}, {0.45, 0.}), STEPS(LONG(0.030, d3(1., 1., 11.), 0.6,
            0.12, 208), 0.54, 0.78)), STEPS(CLOUD(0.3, 0.5, 0.3, 209), 0.40, 0.66)), 0.65 * age)));
    }
    if (wear > 0.) {
        // Rubbed and washed pale on what stands out.
        RField out = PLUS(PLUS(BY(MOST(MOST(EDGE(0.016), MARKED("edge")), MARKED("use")), 0.8), BY(RAISED(0.02, 2.2e-3), 0.35)), BY(PLUS(CLOUD(0.02,
            0.7, 0.3, 210), NUM(-0.5)), 1.1));
        ADD(v, .color = ONE(made_to(shade(c, 1.5, 0.1), made_hex("#cfc6b2"), 0.2)), .rough = MAYBE(NUM(ROUGH(0.8) - 0.06)),
            .mask = MAYBE(BY(STEPS(out, 0.75 - 0.45 * wear, 1.25 - 0.45 * wear), 0.5 * least(wear * 3., 1.))));
    }
    if (moss > 0.) {
        // Lichen: pale crusts with a ragged rim, on open faces, a swarm here and none there.
        RField crust = PLUS(TURNED(PLAIN(PATTERN_KIND_CELLS, 0.034, 216)), BY(PLUS(CLOUD(0.006, 0.75, 0., 217), NUM(-0.5)), 0.55));
        ADD(v, .color = RAMP(CLOUD(0.005, 0.72, 0.3, 218), made_hex("#726b5b"), made_hex("#928a74"), made_hex("#ada48b")), .rough = MAYBE(NUM(0.95)),
            .height = MAYBE(NUM(2.5e-4)), .mask = MAYBE(BY(TIMES(TIMES(STEPS(crust, 0.70, 0.78), STEPS(CLOUD(0.16, 0.6, 0.3, 219), 0.74 - 0.3 * moss,
            0.84 - 0.3 * moss)), STEPS(AO(0.08), 0.5, 0.9)), 0.6)));
    }
    if (dirt > 0.) {
        PUSH(m, v, ON_IT("dirt", coat(m, made_hex(DIRT), 0.95, 0., BY(STEPS(PLUS(low, BY(PLUS(CLOUD(0.03, 0.7, 0.3, 72), NUM(-0.5)), 0.9)), 0.35,
            1.0), (0.2 + 0.8 * dirt) * least(dirt * 8., 1.)))));
    }
    if (moss > 0.) {
        // It starts in the joints and on ledges, where water stays, and only with much of it does it climb the open face.
        RField wet = PLUS(PLUS(BY(low, 0.80), BY(CAVITY(0.05), 0.25)), BY(STEPS(up, -0.2, 0.8), 0.18));
        double cut = 1.06 - 0.46 * moss;
        PUSH(m, v, ON("moss", .color = RAMP(SUM({CLOUD(0.012, 0.72, 0., 214), 0.8}, {CLOUD(0.09, 0.6, 0.3, 220), 0.5}), made_hex("#191b12"),
            made_hex("#2a2c1c"), made_hex("#403f29"), made_hex("#5c5840")), .rough = MAYBE(NUM(0.97)), .height = MAYBE(PLUS(BY(CLOUD(0.006, 0.7, 0.,
            215), 2.2e-3), NUM(6e-4))), .mask = MAYBE(STEPS(PLUS(PLUS(CLOUD(0.22, 0.52, 0.3, 212), wet), BY(PLUS(CLOUD(0.014, 0.72, 0., 213),
            NUM(-0.5)), 0.42)), cut, cut + 0.07))));
    }
    return v;
}

RLayers mats_aged(Mem *m, const MatsLook *l, D3 c, double moss) { return aged_of(m, l, "limestone", c, moss); }
static RLayers limestone(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#8c8474");
    double r = ROUGH(0.85);
    RField mott = CLOUD(0.045, 0.66, 0.3, 402);
    RField grit = CLOUD(0.0070, 0.78, 0.2, 401);
    RLayers v = {0};
    PUSH(m, v, ON("limestone", .color = RAMP(SUM({CLOUD(0.35, 0.55, 0.3, 403), 0.45}, {mott, 0.30}, {grit, 0.35}), shade(c, 0.62, 0.), shade(c, 0.84,
        0.), c, shade(c, 1.14, 0.04), shade(c, 1.36, 0.1)), .rough = MAYBE(PLUS(BY(mott, 0.14), NUM(r - 0.05))), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(PLUS(BY(CLOUD(0.075, 0.62, 0.3, 405), 4.5e-3), BY(mott, 1.8e-3)), BY(grit, 1.5e-3)))));
    join(m, &v, each_block(m));
    ADD(v, .color = ONE(made_to(c, made_hex("#8c6a42"), l->color.is ? 0.3 : 0.55)), .mask = MAYBE(BY(STEPS(CLOUD(0.17, 0.66, 0.3, 406), 0.60, 0.86),
        0.35)));
    // Where shells were: pits, in some places more than others.
    ADD(v, .color = ONE(shade(c, 0.22, 0.)), .rough = MAYBE(NUM(0.95)), .height = MAYBE(NUM(-2.6e-3)),
        .mask = MAYBE(BY(TIMES(STEPS(made_noise(PATTERN(OF(PATTERN_KIND_SPOTS, 0.011, 409), p_.share = 0.5; p_.warp = 0.5;)), 0.2, 0.8),
        STEPS(CLOUD(0.13, 0.6, 0.3, 410), 0.44, 0.66)), 0.9)));
    PUSH(m, v, cracks(m, l, c, 384));
    join(m, &v, aged(m, l, c, OR(l->moss, 0.10)));
    return v;
}

static RLayers sandstone(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#8c7f69");
    double r = ROUGH(0.9);
    // Laid down in water, a thin bed at a time; the softer ones wash out.
    RField beds = LONG(0.024, d3(22., 22., 1.), 0.62, 0.10, 301);
    RField bands = LONG(0.11, d3(9., 9., 1.), 0.5, 0.3, 302);
    RField grit = CLOUD(0.0050, 0.78, 0.2, 303);
    RLayers v = {0};
    PUSH(m, v, ON("sandstone", .color = RAMP(SUM({beds, 0.46}, {bands, 0.46}, {CLOUD(0.06, 0.68, 0.3, 304), 0.30}, {grit, 0.30}), shade(c, 0.60, 0.),
        shade(c, 0.83, 0.), c, shade(c, 1.16, 0.05), shade(c, 1.38, 0.12)), .rough = MAYBE(PLUS(BY(CLOUD(0.03, 0.7, 0., 305), 0.12), NUM(r - 0.05))),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(PLUS(BY(beds, 2.4e-3), BY(bands, 2.2e-3)), BY(CLOUD(0.055, 0.64, 0.3, 306), 2.6e-3)),
        BY(grit, 1.2e-3)))));
    join(m, &v, each_block(m));
    ADD(v, .color = ONE(made_to(c, made_hex("#7a5138"), l->color.is ? 0.3 : 0.5)), .mask = MAYBE(BY(TIMES(STEPS(bands, 0.60, 0.80), STEPS(CLOUD(0.02,
        0.7, 0., 307), 0.3, 0.65)), 0.5)));
    ADD(v, .color = ONE(shade(c, 0.3, 0.)), .height = MAYBE(NUM(-2.2e-3)), .mask = MAYBE(BY(TIMES(STEPS(HOLES(0.013, 0.35, 309), 0.25, 0.85),
        STEPS(CLOUD(0.2, 0.5, 0., 310), 0.48, 0.66)), 0.8)));
    PUSH(m, v, cracks(m, l, c, 386));
    join(m, &v, aged_of(m, l, "sandstone", c, OR(l->moss, 0.08)));
    return v;
}

static RLayers granite(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#83817c");
    double r = ROUGH(0.66);
#define grown(size_, k) made_noise(PATTERN(OF(PATTERN_KIND_CRYSTALS, size_, k), p_.warp = 0.5;))
    RField big = grown(0.0066, 321);
    RField small = grown(0.0032, 322);
    RLayers v = {0};
    // Grey quartz and pale feldspar, grown into each other.
    PUSH(m, v, ON("granite", .color = RAMP(SUM({big, 0.62}, {small, 0.55}, {CLOUD(0.25, 0.55, 0.4, 323), 0.3}), shade(c, 0.46, 0.), shade(c, 0.76,
        0.), c, shade(c, 1.28, 0.1), shade(c, 1.60, 0.2)), .rough = MAYBE(PLUS(SUM({small, 0.2}, {CLOUD(0.05, 0.68, 0.2, 328), 0.25}),
        NUM(r - 0.5))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(BY(CLOUD(0.070, 0.62, 0.3, 324), 4.0e-3), BY(CLOUD(0.014, 0.72, 0.3, 326),
        2.0e-3)), BY(small, 5e-4)))));
    // The rosy feldspar, larger; and black mica, which shines.
    ADD(v, .color = ONE(made_to(shade(c, 1.25, 0.), made_hex("#a98a7c"), 0.45)), .mask = MAYBE(BY(TIMES(STEPS(big, 0.74, 0.78), STEPS(CLOUD(0.02,
        0.6, 0., 325), 0.35, 0.55)), 0.5)));
    ADD(v, .color = RAMP(CLOUD(0.0022, 0.7, 0., 329), made_hex("#1b1a1b"), made_hex("#2d2b2b"), made_hex("#4a4644")), .rough = MAYBE(NUM(r - 0.25)),
        .height = MAYBE(NUM(-2e-4)), .mask = MAYBE(BY(STEPS(PLUS(small, BY(PLUS(CLOUD(0.0014, 0.7, 0., 330), NUM(-0.5)), 0.16)), 0.21, 0.09), 0.8)));
    join(m, &v, each_block(m));
    PUSH(m, v, cracks(m, l, c, 388));
    join(m, &v, aged_of(m, l, "granite", c, OR(l->moss, 0.)));
    return v;
}
#undef grown

static RLayers marble_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#c9c4b9");
    double r = ROUGH(0.24);
    // Sheets of grey that were folded in while the stone was soft: broad ones with a soft edge that lie
    // deep, lines in the middle of them, thinner ones that leave them, and hairs.
#define veins(size_, warp_, k) made_noise(PATTERN(OF(PATTERN_KIND_VEINS, (size_), k), p_.octaves = 0; p_.rough = 0.47; p_.warp = (warp_); \
    p_.stretch = d3(2.4, 1.5, 1.);))
    RField big = veins(0.13, 0.42, 342);
    RField some = veins(0.065, 0.45, 344);
    RField hair = veins(0.028, 0.5, 346);
    RField near_ = STEPS(big, 0.35, 0.85);
    // The long ones: where a folded sheet comes to the surface it draws a line that goes on right across, thin here and wide there,
    // with a grey bank beside it.
#define fold(size_, k) LONG((size_), d3(2.6, 1.4, 1.), 0.52, 0.55, k)
    RField sheet = fold(0.21, 354);
    RField leaf = fold(0.085, 355);
#define line(f_, w_) CURVE(f_, {0.5 - (w_), 0.}, {0.5 - (w_) * 0.25, 1.}, {0.5 + (w_) * 0.1, 1.}, {0.5 + (w_) * 0.5, 0.})
    // Some lengths of a vein are dark and others are lost in the stone.
    RField there = STEPS(CLOUD(0.11, 0.6, 0.3, 347), 0.32, 0.66);
    RLayers v = {0};
    PUSH(m, v, ON("marble", .color = RAMP(SUM({CLOUD(0.16, 0.6, 0.9, 341), 0.55}, {CLOUD(0.018, 0.7, 0.2, 348), 0.30}), shade(c, 0.62, 0.3), shade(c,
        0.86, 0.12), c, shade(c, 1.09, 0.), shade(c, 1.16, 0.)), .rough = MAYBE(BETWEEN(CLOUD(0.06, 0.65, 0., 349), r - 0.06, r + 0.09)),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(CLOUD(0.05, 0.5, 0., 350), 1e-4))));
    // Light comes back out of it warmer where it is thin.
    ADD(v, .color = ONE(made_to(shade(c, 1.05, 0.), made_hex("#f0d9bb"), 0.5)), .mask = MAYBE(BY(STEPS(THIN(0.03), 0.1, 0.9), 0.4)));
    ADD(v, .color = ONE(made_to(shade(c, 0.46, 0.6), made_hex("#6a7077"), 0.4)), .mask = MAYBE(MOST(TIMES(STEPS(big, 0.45, 1.05), PLUS(BY(there,
        0.3), NUM(0.1))), TIMES(line(sheet, 0.075), PLUS(BY(there, 0.45), NUM(0.12))))));
    ADD(v, .color = ONE(made_to(c, made_hex("#a8895c"), 0.55)), .mask = MAYBE(BY(TIMES(STEPS(big, 0.45, 0.85), STEPS(CLOUD(0.07, 0.6, 0.4, 351),
        0.58, 0.82)), 0.35)));
    ADD(v, .color = ONE(made_to(shade(c, 0.24, 0.6), made_hex("#4b4f55"), 0.5)), .mask = MAYBE(TIMES(line(sheet, 0.015), PLUS(BY(there, 0.6),
        NUM(0.25)))));
    ADD(v, .color = ONE(made_to(shade(c, 0.36, 0.5), made_hex("#5c5e61"), 0.4)), .mask = MAYBE(TIMES(MOST(BY(TIMES(STEPS(some, 0.84, 0.98), near_),
        0.5), BY(line(leaf, 0.013), 0.75)), PLUS(BY(there, 0.85), NUM(0.1)))));
    ADD(v, .color = ONE(made_hex("#76695a")), .rough = MAYBE(NUM(r + 0.08)), .height = MAYBE(NUM(-3e-5)), .mask = MAYBE(BY(TIMES(STEPS(hair, 0.90,
        0.99), PLUS(BY(near_, 0.8), NUM(0.15))), 0.5)));
    ADD(v, .rough = MAYBE(NUM(r + 0.22)), .height = MAYBE(NUM(-1e-5)), .mask = MAYBE(BY(SCRATCHES(0.03, 0.0003, 0.55 * l->wear, 352), 0.6)));
    // Feet and hands take the polish off.
    PUSH(m, v, dull_in(m, r + 0.3, BY(PATCHES(0.2, 0.3 * l->wear, 353), 0.6)));
    RLayers old = aged(m, LOOK(k_->age = l->age * 0.45; k_->dirt = l->dirt * 0.8;), c, OR(l->moss, 0.));
    join(m, &v, old);
    return v;
}
#undef veins
#undef fold
#undef line

static RLayers slate_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#4d4e4d");
    // It splits in sheets: flat ground, then a step down to the next.
    RField sheet = LONG(0.16, d3(1.6, 1., 1.), 0.5, 0.35, 361);
    RField steps = STAIRS(sheet, 0.012, 0.36, 0.46, 0.55, 0.66);
    RField grain = LONG(0.011, d3(3., 1., 1.), 0.56, 0.2, 362);
    RLayers v = {0};
    PUSH(m, v, ON("slate", .color = RAMP(SUM({CLOUD(0.22, 0.6, 0.5, 363), 0.7}, {grain, 0.6}, {BY(steps, 0.25), 0.5}), shade(c, 0.5, 0.), shade(c,
        0.78, 0.), c, shade(c, 1.3, 0.1), shade(c, 1.7, 0.3)), .rough = MAYBE(BETWEEN(grain, ROUGH(0.66) - 0.14, ROUGH(0.66) + 0.14)),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(steps, 7e-4), BY(grain, 4.5e-4)))));
    // Iron in it, coming out as rust.
    PUSH(m, v, STAIN(made_hex("#9c7b5e"), BY(STEPS(PLUS(PLUS(CLOUD(0.14, 0.66, 0.2, 364), BY(PLUS(CLOUD(0.007, 0.76, 0., 365), NUM(-0.5)), 0.7)),
        BY(PLUS(grain, NUM(-0.5)), 0.3)), 0.70, 0.95), 0.25 + 0.6 * l->age)));
    ADD(v, .color = ONE(shade(c, 2., 0.3)), .mask = MAYBE(BY(TIMES(STEPS(VEIN(0.24, 0.45, 0.6, 366), 0.975, 1.), STEPS(CLOUD(0.2, 0.5, 0., 367),
        0.52, 0.66)), 0.75)));
    ADD(v, .color = ONE(shade(c, 1.9, 0.2)), .mask = MAYBE(BY(TIMES(RAISED(0.006, 4e-4), STEPS(CLOUD(0.03, 0.65, 0., 368), 0.4, 0.7)), 0.5 *
        l->wear)));
    join(m, &v, aged(m, l, c, OR(l->moss, 0.06)));
    return v;
}

static RLayers concrete_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#918d85");
    RField sand = CLOUD(0.0026, 0.78, 0., 381);
    RField bubbles = TIMES(STEPS(MOST(HOLES(0.0045, 0.30, 396), made_noise(PATTERN(OF(PATTERN_KIND_SPOTS, 0.010, 382), p_.share = 0.10;
        p_.warp = 0.3;))), 0.35, 0.75), STEPS(CLOUD(0.25, 0.5, 0.2, 383), 0.40, 0.62));
    RField cracks = TIMES(STEPS(VEIN(0.7, 0.55, 0.3, 384), 0.988, 0.998), STEPS(CLOUD(0.45, 0.5, 0.2, 385), 0.58, 0.64));
    RLayers v = {0};
    PUSH(m, v, ON("concrete", .color = RAMP(SUM({CLOUD(0.55, 0.58, 0.6, 386), 0.75}, {CLOUD(0.06, 0.72, 0.4, 387), 0.55}, {sand, 0.35}), shade(c,
        0.55, 0.), shade(c, 0.82, 0.), c, shade(c, 1.2, 0.), shade(c, 1.45, 0.1)), .rough = MAYBE(BETWEEN(CLOUD(0.08, 0.68, 0.3, 388),
        ROUGH(0.84) - 0.14, ROUGH(0.84) + 0.1)), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(sand, 2.6e-4), BY(CLOUD(0.07, 0.62, 0., 389),
        9e-4)))));
    join(m, &v, flecks(m, GRIT(0.007, 0.35, 390), shade(c, 0.35, 0.), shade(c, 1.7, 0.1), 0.42));
    ADD(v, .color = ONE(shade(c, 0.35, 0.)), .height = MAYBE(NUM(-9e-4)), .mask = MAYBE(BY(bubbles, 0.85)));
    // The skin of cement rubbed off its stones.
    PUSH(m, v, ON("limestone", .color = RAMP(PLAIN(PATTERN_KIND_CRYSTALS, 0.009, 391), shade(c, 0.55, 0.), shade(c, 1.3, 0.1), made_to(c,
        made_hex("#8a7560"), 0.5)), .rough = MAYBE(NUM(0.92)), .height = MAYBE(PLUS(BY(CLOUD(0.007, 0.7, 0., 392), 1.6e-3), NUM(-1.4e-3))),
        .mask = MAYBE(BY(PLUS(MOST(WORN(0.02, 0.05), MARKED("broken")), BY(PATCHES(0.18, 0.05 * l->wear, 393), 0.7)), 0.85))));
    ADD(v, .color = ONE(shade(c, 0.22, 0.)), .height = MAYBE(NUM(-1.6e-3)), .mask = MAYBE(BY(cracks, 0.4 + 0.6 * l->age)));
    // Lime that water brought out.
    ADD(v, .color = ONE(made_to(shade(c, 1.6, 0.4), made_hex("#dcd9d0"), 0.4)), .mask = MAYBE(BY(STEPS(LONG(0.09, d3(1., 1., 3.5), 0.62, 0.4, 395),
        0.68, 0.9), 0.7 * l->age)));
    join(m, &v, aged(m, l, c, OR(l->moss, 0.)));
    return v;
}

const MatsStuff mats_of_stone[] = {{"limestone", limestone}, {"sandstone", sandstone}, {"granite", granite}, {"marble", marble_}, {"slate", slate_}, {"concrete", concrete_}, {NULL, NULL}};
