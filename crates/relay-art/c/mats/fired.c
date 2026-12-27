// Of src/tex/mats.rs: what is fired, poured, moulded or grown in a body: plaster, brick, clay, glazes, wax, plastic, rubber, bone, hair; and
// the earth walked on.
#include "mats/ready.h"

static RLayers plaster_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#d6cdbd");
    RField lay = CLOUD(0.16, 0.55, 0.3, 421);
    RField trowel = LONG(0.05, d3(3.5, 1., 1.), 0.55, 0.6, 422);
    RField cracks = TIMES(STEPS(VEIN(0.38, 0.52, 0.35, 423), 0.985, 0.997), STEPS(CLOUD(0.3, 0.5, 0.2, 424), 0.52, 0.60));
    RLayers v = {0};
    PUSH(m, v, ON("plaster", .color = RAMP(SUM({CLOUD(0.5, 0.6, 0.6, 425), 0.8}, {CLOUD(0.035, 0.72, 0.3, 426), 0.42}), shade(c, 0.66, 0.), shade(c,
        0.86, 0.), c, shade(c, 1.1, 0.), shade(c, 1.18, 0.05)), .rough = MAYBE(BETWEEN(CLOUD(0.06, 0.68, 0.3, 427), ROUGH(0.86) - 0.1, ROUGH(0.86) +
        0.08)), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(BY(lay, 2.4e-3), BY(trowel, 8e-4)), BY(CLOUD(0.003, 0.72, 0., 428), 2e-4)))));
    // Come away in places: the brown coat under it.
    PUSH(m, v, ON("concrete", .color = RAMP(CLOUD(0.02, 0.74, 0., 429), made_hex("#5d4c39"), made_hex("#86705a"), made_hex("#a8937a")),
        .rough = MAYBE(NUM(0.95)), .height = MAYBE(PLUS(BY(CLOUD(0.009, 0.7, 0., 430), 1.6e-3), NUM(-3e-3))),
        .mask = MAYBE(STEPS(PLUS(PLUS(CLOUD(0.34, 0.62, 0.4, 431), BY(MARKED("broken"), 0.5)), BY(EDGE(0.02), 0.25 * wear)), 0.97 - 0.22 * wear,
        0.985 - 0.22 * wear)), .fill = 0.8));
    ADD(v, .color = ONE(shade(c, 0.25, 0.)), .height = MAYBE(NUM(-1.2e-3)), .mask = MAYBE(BY(cracks, 0.3 + 0.6 * age)));
    join(m, &v, aged(m, l, c, OR(l->moss, 0.)));
    return v;
}

static RLayers brick_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#7a4f3d");
    // A row is 7.5 cm with its joint of 9 mm, and all of it grows by `scale`.
    double k = l->scale;
#define wall(k) made_noise(PATTERN(made_pattern(k, 0.075 * l->scale), p_.stretch = d3(2.95, 1., 1.); p_.shift = 0.5; p_.seed = l->seed;))
    // Laid straight and level; then its edges are not quite so, and a corner is gone here and there.
    RField gone = STEPS(PLUS(CLOUD(0.022, 0.52, 0.3, 453), BY(WORN(0.02, 0.05), 0.25)), 0.72 - 0.16 * wear, 0.92 - 0.14 * wear);
    RField inside = LESS(LESS(wall(PATTERN_KIND_BRICKS), BY(PLUS(CLOUD(0.012, 0.66, 0., 441), NUM(-0.5)), 0.0034 * k)), BY(gone, 0.009 * k));
    RField own_tone = wall(PATTERN_KIND_BRICK);
    // Where its side begins, and not half way up it: mortar on the slope would be a pale rim in any light.
    RField on_ = STEPS(inside, 0.0031 * k, 0.0039 * k);
    RLayers v = {0};
    // Lime and sand, struck a little back, its grains showing.
    PUSH(m, v, ON("concrete", .color = RAMP(SUM({CLOUD(0.05, 0.70, 0.2, 442), 0.7}, {CLOUD(0.0024, 0.76, 0., 455), 0.5}), made_hex("#5b554a"),
        made_hex("#7b7468"), made_hex("#958d80"), made_hex("#aca497")), .rough = MAYBE(NUM(0.93)), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(BY(CLOUD(0.007, 0.70, 0., 443), 9e-4), BY(CLOUD(0.0022, 0.76, 0., 456), 3e-4)))));
    // It stands out of its mortar by its whole side, its edge rubbed round: that is brick as well.
    ADD(v, .height = MAYBE(PLUS(PLUS(PLUS(CURVE(inside, {0.0040 * k, 0.}, {0.0056 * k, 1.1e-3}, {0.0078 * k, 2.1e-3}, {0.0118 * k, 2.7e-3}),
        BY(own_tone, 1.2e-3)), BY(CLOUD(0.03, 0.62, 0.2, 447), 1.3e-3)), BY(CLOUD(0.004, 0.72, 0., 448), 3e-4))), .mask = MAYBE(on_), .fill = 1.);
    PUSH(m, v, ON("brick", .color = RAMP(SUM({own_tone, 0.80}, {CLOUD(0.09, 0.6, 0.4, 444), 0.45}, {CLOUD(0.006, 0.76, 0., 445), 0.42}), shade(c,
        0.40, 0.15), shade(c, 0.70, 0.), c, made_to(shade(c, 1.22, 0.05), made_hex("#96683f"), 0.30), made_to(shade(c, 1.45, 0.15),
        made_hex("#a58259"), 0.45)), .rough = MAYBE(BETWEEN(CLOUD(0.02, 0.7, 0., 446), ROUGH(0.82) - 0.1, ROUGH(0.82) + 0.12)), .mask = MAYBE(on_)));
    // One in eight stood nearest the fire.
    ADD(v, .color = ONE(made_to(shade(c, 0.36, 0.3), made_hex("#372e2d"), 0.4)), .rough = MAYBE(NUM(ROUGH(0.82) - 0.2)),
        .mask = MAYBE(BY(TIMES(TIMES(STEPS(own_tone, 0.875, 0.88), on_), STEPS(CLOUD(0.10, 0.5, 0.3, 457), 0.05, 0.55)), 0.8)));
    // Sand and grog, in the brick alone.
    join(m, &v, mats_flecks(m, GRIT(0.006, 0.45, 449), shade(c, 0.25, 0.2), shade(c, 2., 0.3), 0.5, &on_));
    ADD(v, .color = ONE(shade(c, 0.34, 0.)), .height = MAYBE(NUM(-1.2e-3)), .mask = MAYBE(BY(TIMES(STEPS(HOLES(0.0075, 0.24, 450), 0.3, 0.8), on_),
        0.55)));
    // A smear of the mortar left on its face, and salts that came out with the damp.
    ADD(v, .color = ONE(made_hex("#9a9184")), .rough = MAYBE(NUM(0.92)), .mask = MAYBE(BY(TIMES(TIMES(STEPS(inside, 0.016 * k, 0.005 * k),
        STEPS(CLOUD(0.03, 0.70, 0.3, 458), 0.52, 0.80)), STEPS(CLOUD(0.004, 0.74, 0., 459), 0.3, 0.7)), 0.55)));
    ADD(v, .color = ONE(made_hex("#b9afa2")), .mask = MAYBE(BY(TIMES(STEPS(CLOUD(0.4, 0.62, 0.5, 451), 0.62, 0.90), STEPS(CLOUD(0.012, 0.74, 0.,
        452), 0.42, 0.85)), 0.6 * age)));
    // Its side lies in its own shade, and soot in the joint.
    PUSH(m, v, STAIN(made_hex("#6b5f52"), BY(CURVE(inside, {0.0024 * k, 0.35}, {0.0042 * k, 0.95}, {0.0060 * k, 0.55}, {0.0085 * k, 0.}), 0.55 +
        0.3 * dirt)));
    PUSH(m, v, STAIN(made_hex("#6d6458"), BY(SUNK(0.03, 4e-3), 0.15 + 0.4 * dirt)));
    join(m, &v, aged(m, l, c, OR(l->moss, 0.08)));
    return v;
}
#undef wall

// What is walked on where nothing was laid.
static RLayers earth_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#5c4a35");
    RField clods = CLOUD(0.06, 0.72, 0.3, 461);
    RLayers v = {0};
    PUSH(m, v, ON("earth", .color = RAMP(SUM({clods, 0.8}, {CLOUD(0.5, 0.55, 0.5, 462), 0.6}, {CLOUD(0.006, 0.75, 0., 463), 0.4}), shade(c, 0.34,
        0.), shade(c, 0.62, 0.), c, shade(c, 1.4, 0.08), shade(c, 1.8, 0.2)), .rough = MAYBE(BETWEEN(clods, ROUGH(0.95) - 0.07, 0.99)),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(clods, 7e-3), BY(CLOUD(0.008, 0.75, 0., 464), 1.6e-3)))));
    // Stones in it.
    RField pebbles = GRIT(0.03, 0.4, 465);
    PUSH(m, v, ON("limestone", .color = RAMP(pebbles, shade(c, 0.6, 0.6), made_hex("#7b756c"), made_hex("#a39a8b")), .rough = MAYBE(NUM(0.8)),
        .height = MAYBE(NUM(3e-3)), .mask = MAYBE(BY(MOST(STEPS(pebbles, 0.6, 0.72), STEPS(pebbles, 0.4, 0.28)), 0.9))));
    PUSH(m, v, STAIN(made_hex("#5f5346"), BY(SUNK(0.04, 4e-3), 0.8)));
    join(m, &v, aged(m, LOOK(k_->age = 0.; k_->wear = 0.;), c, OR(l->moss, 0.)));
    return v;
}

static RLayers clay_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#8f5740");
    // Thrown on a wheel: faint rings round it, and a cloud from the fire.
    RField rings = LONG(0.006, d3(14., 14., 1.), 0.55, 0.12, 471);
    RLayers v = {0};
    PUSH(m, v, ON("clay", .color = RAMP(SUM({CLOUD(0.20, 0.6, 0.5, 472), 0.75}, {CLOUD(0.018, 0.74, 0.2, 473), 0.55}, {rings, 0.25}), shade(c, 0.5,
        0.05), shade(c, 0.76, 0.), c, shade(c, 1.28, 0.06), shade(c, 1.6, 0.18)), .rough = MAYBE(BETWEEN(CLOUD(0.03, 0.68, 0., 474),
        ROUGH(0.84) - 0.1, ROUGH(0.84) + 0.1)), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(BY(rings, 3.2e-4), BY(CLOUD(0.005, 0.74, 0., 475),
        2.6e-4)), BY(CLOUD(0.05, 0.5, 0., 476), 6e-4)))));
    ADD(v, .color = ONE(shade(c, 0.34, 0.3)), .mask = MAYBE(BY(STEPS(CLOUD(0.24, 0.55, 0.6, 477), 0.66, 0.92), 0.55)));
    join(m, &v, flecks(m, GRIT(0.0045, 0.5, 478), shade(c, 0.3, 0.2), shade(c, 2., 0.25), 0.55));
    ADD(v, .color = ONE(shade(c, 0.4, 0.)), .height = MAYBE(NUM(-5e-4)), .mask = MAYBE(BY(STEPS(HOLES(0.0045, 0.24, 479), 0.3, 0.8), 0.65)));
    // Lime from the water it held.
    ADD(v, .color = ONE(made_to(c, made_hex("#d9cdbb"), 0.7)), .rough = MAYBE(NUM(0.92)), .mask = MAYBE(BY(TIMES(STEPS(CLOUD(0.10, 0.68, 0.5, 480),
        0.60, 0.98), STEPS(CLOUD(0.005, 0.76, 0., 481), 0.38, 0.74)), 0.7 * age)));
    join(m, &v, aged(m, LOOK(k_->age = age * 0.5;), c, OR(l->moss, 0.)));
    return v;
}

static RLayers ceramic_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#4f7f86");
    double r = ROUGH(0.09);
    // Glaze runs off what stands out and lies deep in what does not.
    RField pooled = MOST(CAVITY(0.012), SUNK(0.012, 2.5e-4));
    RField craze = STEPS(made_noise(PATTERN(OF(PATTERN_KIND_CRACKS, 0.013, 491), p_.warp = 0.3;)), 0.03, 0.004);
    RLayers v = {0};
    PUSH(m, v, ON("glaze", .color = RAMP(SUM({CLOUD(0.07, 0.6, 0.5, 492), 0.8}, {LONG(0.03, d3(1., 1., 5.), 0.55, 0.3, 493), 0.5}, {CLOUD(0.004,
        0.65, 0., 494), 0.25}), shade(c, 0.55, 0.), shade(c, 0.8, 0.), c, shade(c, 1.22, 0.03), shade(c, 1.5, 0.12)),
        .rough = MAYBE(BETWEEN(CLOUD(0.04, 0.6, 0.3, 495), r - 0.03, r + 0.07)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(CLOUD(0.03, 0.42, 0.,
        496), 2.6e-4))));
    ADD(v, .color = ONE(shade(c, 0.34, 0.)), .mask = MAYBE(BY(STEPS(pooled, 0.15, 0.9), 0.75)));
    // Iron flecks that came up through it.
    ADD(v, .color = ONE(made_to(shade(c, 0.4, 0.), made_hex("#4a2f1c"), 0.6)), .mask = MAYBE(BY(STEPS(GRIT(0.007, 0.28, 497), 0.4, 0.2), 0.75)));
    ADD(v, .color = ONE(d3(0.42, 0.36, 0.30)), .rough = MAYBE(NUM(r + 0.1)), .height = MAYBE(NUM(-1.2e-5)), .mask = MAYBE(BY(TIMES(craze,
        STEPS(CLOUD(0.08, 0.55, 0.3, 498), 0.40, 0.62)), 0.25 + 0.6 * age)), .multiply = true);
    // Thin at the lips and edges, where the clay shows brown through it; chipped where it was knocked.
    ADD(v, .color = ONE(made_to(made_hex("#a87a55"), c, 0.35)), .rough = MAYBE(NUM(r + 0.08)), .mask = MAYBE(BY(STEPS(PLUS(MOST(EDGE(0.005),
        MARKED("edge")), BY(PLUS(CLOUD(0.02, 0.62, 0.3, 499), NUM(-0.5)), 0.8)), 0.25, 0.8), 0.75)));
    PUSH(m, v, ON("clay", .color = RAMP(CLOUD(0.004, 0.7, 0., 500), made_hex("#8c6a4c"), made_hex("#c9ac88")), .rough = MAYBE(NUM(0.92)),
        .height = MAYBE(NUM(-4e-4)), .mask = MAYBE(BY(MOST(STEPS(TIMES(EDGE(0.004), STEPS(CLOUD(0.03, 0.66, 0.3, 501), 0.72 - 0.16 * wear,
        0.76 - 0.16 * wear)), 0.4, 0.55), MARKED("broken")), least(wear * 3., 1.)))));
    ADD(v, .rough = MAYBE(NUM(r + 0.25)), .mask = MAYBE(BY(SCRATCHES(0.03, 0.00025, 0.4 * wear, 502), 0.4)));
    PUSH(m, v, ON_IT("dirt", coat(m, made_hex("#3a3127"), 0.85, 0., BY(HIDDEN(0.02), 0.6))));
    return v;
}

// Fired smooth and glazed clear, or many coats rubbed down: new and clean it is nearly one tone.
static RLayers porcelain_(Mem *m, const MatsLook *l, Text name) {
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    bool dark = recipe_is(name, "lacquer");
    D3 c = OWN(dark ? "#5e1512" : "#efeae0");
    double r = ROUGH(dark ? 0.13 : 0.11);
    RField craze = STEPS(made_noise(PATTERN(OF(PATTERN_KIND_CRACKS, 0.016, 791), p_.warp = 0.3;)), 0.03, 0.004);
    // Only where a hand meets a corner: a thin plate is all near an edge, and gloss that is dull in patches is tin.
    RField corner = MOST(MOST(STANDS(0.010), BY(MARKED("edge"), 0.9)), BY(MARKED("use"), 0.95));
    RField touched = BY(TIMES(corner, STEPS(CLOUD(0.02, 0.70, 0.3, 71), 0.62 - 0.45 * wear, 0.90 - 0.45 * wear)), least(wear * 3., 1.));
    RField shelter = STEPS(MOST(TURNED(AO(0.02)), CAVITY(0.007)), 0.18, 0.55);
    RLayers v = {0};
    PUSH(m, v, ON("glaze", .color = RAMP(SUM({CLOUD(0.16, 0.5, 0.4, 792), 0.9}, {CLOUD(0.02, 0.5, 0.2, 793), 0.2}), shade(c, 0.9, 0.), c, shade(c,
        1.05, 0.05)), .rough = MAYBE(dark ? BETWEEN(PLAIN(PATTERN_KIND_SMOOTH, 0.05, 794), r - 0.018, r + 0.028) : BETWEEN(CLOUD(0.05, 0.55, 0.3,
        794), r - 0.03, r + 0.05)), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(PLAIN(PATTERN_KIND_SMOOTH, 0.09, 795), 6e-5),
        BY(PLAIN(PATTERN_KIND_SMOOTH, 0.0024, 801), 1.6e-6)))));
    // Years: hairs in the glaze, with what got into them.
    ADD(v, .color = ONE(d3(0.45, 0.38, 0.31)), .rough = MAYBE(NUM(r + 0.1)), .height = MAYBE(NUM(-1.2e-5)), .mask = MAYBE(BY(TIMES(craze,
        STEPS(CLOUD(0.09, 0.55, 0.3, 796), 0.50, 0.66)), least(0.8 * age, 0.8))), .multiply = true);
    // Rubbed dull where it is touched, chipped to the clay or the wood on its edges.
    ADD(v, .rough = MAYBE(NUM(r + 0.20)), .mask = MAYBE(MOST(BY(touched, 0.6), BY(SCRATCHES(0.03, 0.00025, 0.35 * wear, 797), 0.4))));
    // The swirls a cloth leaves, seen only in its shine.
    ADD(v, .rough = MAYBE(NUM(r + 0.07)), .mask = MAYBE(BY(SCRATCHES(0.05, 0.00018, 0.8 * wear, 800), 0.8)));
    PUSH(m, v, ON("clay", .color = ONE(made_hex(dark ? "#2a1c14" : "#cbb79c")), .rough = MAYBE(NUM(0.88)), .height = MAYBE(NUM(-3e-4)),
        .mask = MAYBE(BY(MOST(STEPS(TIMES(STANDS(0.006), STEPS(CLOUD(0.03, 0.66, 0.3, 798), 0.84 - 0.2 * wear, 0.88 - 0.2 * wear)), 0.4, 0.55),
        MARKED("broken")), least(wear * 2., 1.)))));
    PUSH(m, v, coat(m, made_hex("#51463a"), 0.8, 0., MOST(BY(TIMES(HIDDEN(0.02), shelter), 0.6), TIMES(STEPS(CAVITY(0.01), 0.3, 1.), BY(CLOUD(0.02,
        0.65, 0.3, 799), 0.6 * dirt)))));
    return v;
}

static RLayers wax_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double dirt = within(l->dirt, 0., 1.);
    D3 c = OWN("#dccba2");
    double r = ROUGH(0.37);
    // Light goes in and comes out elsewhere, so its shade is warm and never grey, and what is thin glows.
    D3 deep = d3(c.c[0] * 0.80, c.c[1] * 0.60, c.c[2] * 0.34);
    RLayers v = {0};
    PUSH(m, v, ON("wax", .color = RAMP(SUM({CLOUD(0.035, 0.6, 0.4, 511), 1.0}, {CLOUD(0.005, 0.68, 0., 512), 0.3}), made_to(c, deep, 0.5), made_to(c,
        deep, 0.2), c, made_to(c, d3(0.93, 0.88, 0.76), 0.4)), .rough = MAYBE(BETWEEN(CLOUD(0.018, 0.66, 0.4, 513), r - 0.13, r + 0.17)),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(CLOUD(0.012, 0.55, 0.2, 514), 2.2e-4), BY(CLOUD(0.0025, 0.6, 0., 515), 2.5e-5)))));
    ADD(v, .color = ONE(deep), .mask = MAYBE(BY(STEPS(PLUS(MOST(CAVITY(0.007), TURNED(AO(0.018))), BY(PLUS(CLOUD(0.008, 0.6, 0., 516), NUM(-0.5)),
        0.35)), 0.12, 0.9), 0.8)));
    ADD(v, .color = ONE(made_to(c, d3(0.97, 0.80, 0.52), 0.55)), .mask = MAYBE(BY(STEPS(THIN(0.006), 0.25, 0.95), 0.5)));
    // Melted and set again: smooth and clearer.
    ADD(v, .color = ONE(made_to(c, d3(0.88, 0.76, 0.52), 0.45)), .rough = MAYBE(NUM(r - 0.17)), .height = MAYBE(NUM(0.)),
        .mask = MAYBE(BY(TIMES(MARKED("run"), STEPS(CLOUD(0.02, 0.55, 0.3, 517), 0.2, 0.6)), 0.75)), .fill = 0.7);
    // White bloom, and the dust that stuck.
    ADD(v, .color = ONE(d3(0.88, 0.84, 0.74)), .rough = MAYBE(NUM(0.72)), .mask = MAYBE(MOST(BY(PATCHES(0.03, 0.14, 518), 0.25), BY(WORN(0.0035,
        0.01), 0.5))));
    ADD(v, .color = ONE(made_hex("#77664a")), .rough = MAYBE(NUM(0.75)), .mask = MAYBE(BY(TIMES(STEPS(GRIT(0.0042, 0.45, 520), 0.42, 0.18),
        STEPS(CLOUD(0.03, 0.62, 0.3, 521), 0.34, 0.62)), least(1.6 * dirt, 1.))));
    ADD(v, .color = ONE(made_hex("#5c4a2f")), .rough = MAYBE(NUM(0.7)), .mask = MAYBE(BY(STEPS(PLUS(CAVITY(0.006), BY(PLUS(CLOUD(0.012, 0.68, 0.3,
        522), NUM(-0.5)), 0.8)), 0.4, 1.), least(1.6 * dirt, 0.9))));
    return v;
}

static RLayers plastic_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    D3 c = OWN("#2f3337");
    double r = ROUGH(0.40);
    RLayers v = {0};
    PUSH(m, v, ON("plastic", .color = RAMP(SUM({CLOUD(0.12, 0.55, 0.4, 121), 0.7}, {CLOUD(0.003, 0.65, 0., 126), 0.25}), shade(c, 0.84, 0.), c,
        shade(c, 1.16, 0.02)), .rough = MAYBE(PLUS(SUM({CLOUD(0.04, 0.62, 0.5, 122), 0.34}, {CLOUD(0.0016, 0.6, 0., 127), 0.14}), NUM(r - 0.5))),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(PLAIN(PATTERN_KIND_CELLS, 0.0011, 123), 2.2e-5), BY(CLOUD(0.03, 0.45, 0., 128), 6e-5)))));
    // Scuffed pale where it is knocked, shining where it is held.
    ADD(v, .color = ONE(made_to(shade(c, 1.7, 0.3), made_hex("#8a8a88"), 0.14)), .rough = MAYBE(NUM(r + 0.22)), .mask = MAYBE(BY(WORN(0.004, 0.01),
        0.75)));
    PUSH(m, v, dull_in(m, most(r - 0.14, 0.12), BY(PATCHES(0.06, 0.25 * wear, 129), 0.7)));
    ADD(v, .color = ONE(made_to(shade(c, 1.4, 0.2), made_hex("#8a8a88"), 0.06)), .rough = MAYBE(NUM(r + 0.25)), .height = MAYBE(NUM(-2e-5)),
        .mask = MAYBE(BY(SCRATCHES(0.022, 0.0003, 0.6 * wear, 124), 0.55)));
    ADD(v, .rough = MAYBE(NUM(r + 0.16)), .mask = MAYBE(BY(SCRATCHES(0.008, 0.0002, 0.4 * wear, 130), 0.5)));
    PUSH(m, v, coat(m, made_hex("#7b7162"), 0.9, 0., MOST(BY(TIMES(STEPS(CLOUD(0.09, 0.70, 0.15, 125), 0.5, 0.86), STEPS(UP, -0.2, 0.9)), 0.16 *
        dirt), BY(HIDDEN(0.02), 0.6))));
    return v;
}

static RLayers rubber_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#232324");
    double r = ROUGH(0.78);
    RLayers v = {0};
    PUSH(m, v, ON("rubber", .color = RAMP(SUM({CLOUD(0.10, 0.62, 0.5, 141), 0.8}, {CLOUD(0.006, 0.72, 0., 142), 0.4}), shade(c, 0.66, 0.), c,
        shade(c, 1.5, 0.05)), .rough = MAYBE(BETWEEN(CLOUD(0.03, 0.66, 0.3, 143), r - 0.12, r + 0.1)), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(BY(CLOUD(0.0022, 0.7, 0., 144), 6e-5), BY(CLOUD(0.03, 0.5, 0., 145), 1e-4)))));
    // Its own grey bloom, and the small cracks sun makes.
    ADD(v, .color = ONE(made_to(shade(c, 2., 0.2), made_hex("#7d7a75"), 0.25)), .rough = MAYBE(NUM(0.93)), .mask = MAYBE(BY(STEPS(CLOUD(0.10, 0.70,
        0.2, 146), 0.42, 0.85), 0.15 + 0.6 * age)));
    ADD(v, .color = ONE(shade(c, 0.4, 0.)), .height = MAYBE(NUM(-1.4e-4)), .mask = MAYBE(BY(TIMES(STEPS(made_noise(PATTERN(OF(PATTERN_KIND_RIDGE,
        0.012, 147), p_.octaves = 4; p_.rough = 0.6; p_.warp = 0.3; p_.stretch = d3(3., 1., 1.);)), 0.95, 0.99), PATCHES(0.08, 0.35 * age, 148)),
        0.8)));
    ADD(v, .color = ONE(made_to(shade(c, 2.4, 0.3), made_hex("#8a8680"), 0.2)), .rough = MAYBE(NUM(0.9)), .mask = MAYBE(BY(WORN(0.006, 0.012), 0.6)));
    ADD(v, .color = ONE(shade(c, 1.6, 0.2)), .rough = MAYBE(NUM(0.9)), .height = MAYBE(NUM(-3e-5)), .mask = MAYBE(BY(SCRATCHES(0.02, 0.0005, 0.6 *
        wear, 149), 0.5)));
    PUSH(m, v, coat(m, made_hex("#776b58"), 0.94, 0., MOST(BY(HIDDEN(0.025), 0.85), BY(STEPS(CLOUD(0.12, 0.72, 0.15, 150), 0.55, 0.9), 0.28 *
        dirt))));
    return v;
}

static RLayers bone_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#d6c6a0");
    RField along = HAIR(0.0022, 14., 0.68, 0.2, 132);
    RField cracks = made_noise(PATTERN(OF(PATTERN_KIND_FIBRES, 0.012, 133), p_.octaves = 5; p_.rough = 0.5; p_.warp = 0.25; p_.stretch = d3(9., 1.,
        1.);));
    double r = ROUGH(0.48);
    RLayers v = {0};
    PUSH(m, v, ON("bone", .color = RAMP(SUM({CLOUD(0.06, 0.62, 0.5, 131), 0.85}, {along, 0.45}, {CLOUD(0.004, 0.7, 0., 137), 0.25}), made_to(shade(c,
        0.66, 0.), made_hex("#8a6a40"), 0.25), made_to(shade(c, 0.84, 0.), made_hex("#b08d5c"), 0.15), c, shade(c, 1.07, 0.03), shade(c, 1.12,
        0.08)), .rough = MAYBE(PLUS(SUM({CLOUD(0.02, 0.66, 0.3, 134), 0.4}, {along, 0.2}), NUM(r - 0.5))), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(BY(along, 1.3e-4), BY(CLOUD(0.02, 0.5, 0., 138), 2.5e-4)))));
    ADD(v, .color = ONE(made_to(c, d3(0.80, 0.52, 0.28), 0.4)), .mask = MAYBE(BY(STEPS(THIN(0.008), 0.2, 0.9), 0.3)));
    // The holes the blood went through, thicker toward the ends.
    ADD(v, .color = ONE(made_to(c, made_hex("#4b3520"), 0.7)), .height = MAYBE(NUM(-3e-4)), .mask = MAYBE(BY(TIMES(STEPS(HOLES(0.0026, 0.5, 135),
        0.25, 0.85), STEPS(CLOUD(0.05, 0.6, 0.3, 136), 0.62, 0.80)), 0.8)));
    ADD(v, .color = ONE(made_hex("#3c2917")), .height = MAYBE(NUM(-2.5e-4)), .mask = MAYBE(BY(TIMES(CURVE(cracks, {0.484, 0.}, {0.498, 1.}, {0.502,
        1.}, {0.516, 0.}), STEPS(CLOUD(0.06, 0.55, 0., 139), 0.52, 0.66)), 0.4 + 0.5 * age)));
    PUSH(m, v, STAIN(made_hex("#a07f4e"), BY(STEPS(CLOUD(0.09, 0.66, 0.5, 140), 0.48, 0.84), 0.85 * age)));
    PUSH(m, v, coat(m, shade(c, 1.2, 0.1), r - 0.14, 0., BY(WORN(0.005, 0.015), 0.6)));
    PUSH(m, v, ON_IT("dirt", coat(m, made_hex("#44331f"), 0.86, 0., BY(HIDDEN(0.022), 0.82))));
    return v;
}

static RLayers hair_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#3a2618");
    RField strands = made_noise(PATTERN(made_pattern(PATTERN_KIND_FBM, 0.0022 * l->scale), p_.stretch = d3(1., 40., 1.); p_.octaves = 4;
        p_.seed = l->seed;));
    RLayers v = {0};
    PUSH(m, v, ON("hair", .color = RAMP(strands, shade(c, 0.35, 0.), c, shade(c, 2.2, 0.)), .rough = MAYBE(NUM(ROUGH(0.48))),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(strands, 4e-4))));
    PUSH(m, v, STAIN(d3(0.4, 0.38, 0.36), BY(CAVITY(0.02), 0.8)));
    return v;
}

static RLayers skin(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    // The dead skin on top takes some of the colour out of what is under it.
    D3 c = shade(OWN("#c4947a"), 1., 0.17);
#define by(k) mats_dim3(c, k)
    double r = ROUGH(0.42);
    // Blood shows less through dark skin.
    double red = 0.45 + 0.55 * least((0.3 * c.c[0] + 0.6 * c.c[1] + 0.1 * c.c[2]) / 0.35, 1.);
#define less(x1_) (1. - (x1_) * red)
    D3 flush = by(d3(1., less(0.32), less(0.34)));
    D3 deep = by(d3(0.86, less(0.46), less(0.44)));
    D3 sallow = by(d3(1.05, 1.03, 0.86));
    RField pores = STEPS(FINE(PATTERN(OF(PATTERN_KIND_CRACKS, 0.0011, 101), p_.warp = 0.25;)), 0.03, 0.4);
    RField lines = STEPS(made_noise(PATTERN(OF(PATTERN_KIND_CRACKS, 0.0036, 120), p_.warp = 0.35; p_.stretch = d3(1.8, 1.8, 1.);)), 0., 0.22);
    RField blood = PLUS(SUM({CLOUD(0.055, 0.55, 0.4, 102), 0.85}, {CLOUD(0.014, 0.60, 0.3, 108), 0.24}, {CLOUD(0.0024, 0.7, 0., 110), 0.07}),
        NUM(-0.08));
    RField thin = STEPS(PLUS(BY(THIN(0.02), 0.5), BY(CAVITY(0.012), 0.5)), 0., 1.1);
    // Oil comes up in patches; between them it is dry.
    RField oil = PLUS(BY(CLOUD(0.06, 0.55, 0.4, 103), 0.7), BY(CLOUD(0.012, 0.66, 0.2, 111), 0.3));
#define spots(size_, share_, warp_, k) made_noise(PATTERN(OF(PATTERN_KIND_SPOTS, (size_), k), p_.share = (share_); p_.warp = (warp_);))
    RLayers v = {0};
    PUSH(m, v, ON("skin", .color = RAMP(blood, made_to(c, flush, 0.5), made_to(c, flush, 0.2), c, made_to(c, sallow, 0.6), sallow),
        .rough = MAYBE(PLUS(PLUS(BY(STEPS(oil, 0.70, 0.34), 0.20), BY(CLOUD(0.0034, 0.68, 0., 109), 0.10)), NUM(r - 0.13))), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(PLUS(PLUS(BY(pores, 1.8e-5), BY(lines, 3e-5)), BY(CLOUD(0.012, 0.5, 0.3, 104), 1.1e-4)), BY(CLOUD(0.0040, 0.66, 0.2,
        112), 0.3e-4)))));
    // Blood nearer the skin where it is thin, and in its folds.
    ADD(v, .color = ONE(deep), .mask = MAYBE(BY(thin, 0.55)));
    ADD(v, .color = ONE(shade(c, 0.55, 0.)), .mask = MAYBE(PLUS(BY(STEPS(lines, 0.6, 0.), 0.09), BY(STEPS(pores, 0.5, 0.), 0.06))));
    // Small red places.
    ADD(v, .color = ONE(deep), .mask = MAYBE(BY(TIMES(STEPS(spots(0.010, 0.18, 0.5, 113), 0., 0.8), STEPS(CLOUD(0.05, 0.55, 0.3, 105), 0.5, 0.7)),
        0.35 * red)));
    // Freckles, many and faint; moles, few, dark and two to six millimetres wide (a spot is 0.3 to 1 of its place).
    ADD(v, .color = ONE(by(d3(0.62, 0.52, 0.46))), .mask = MAYBE(BY(TIMES(STEPS(spots(0.0042, 0.30, 0.5, 106), 0.1, 1.), STEPS(CLOUD(0.06, 0.6, 0.3,
        107), 0.42, 0.72)), 0.08 + 0.55 * wear)));
    ADD(v, .color = ONE(by(d3(0.40, 0.25, 0.18))), .height = MAYBE(NUM(1.5e-4)), .mask = MAYBE(BY(STEPS(spots(0.008, 0.002 + 0.004 * wear, 0.3, 114),
        0.1, 0.8), 0.8)));
    ADD(v, .color = ONE(shade(made_to(c, made_hex(DIRT), 0.4), 0.30, 0.2)), .rough = MAYBE(NUM(r + 0.1)),
        .mask = MAYBE(BY(STEPS(PLUS(PLUS(PLUS(BY(CAVITY(0.010), 0.8), BY(STEPS(TURNED(AO(0.02)), 0.2, 0.9), 0.4)), BY(MARKED("low"), 0.3)),
        BY(PLUS(CLOUD(0.02, 0.68, 0.3, 115), NUM(-0.5)), 0.6)), 0.25, 0.95), 0.65 * dirt)));
    return v;
}
#undef by
#undef less
#undef spots

const MatsStuff mats_of_fired[] = {{"plaster", plaster_}, {"brick", brick_}, {"earth", earth_}, {"clay", clay_}, {"ceramic", ceramic_}, {"porcelain", porcelain_}, {"lacquer", porcelain_}, {"wax", wax_}, {"plastic", plastic_}, {"rubber", rubber_}, {"bone", bone_}, {"hair", hair_}, {"skin", skin}, {NULL, NULL}};
