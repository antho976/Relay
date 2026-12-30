// What grows and what lies outdoors (src/tex/mats/wild.rs): bark, leaves, grass, moss, snow, crystal, rope, and land painted by its own marks.
// A leaf and a blade are painted along their UVs, so they want a tile of one metre.
#include "mats/ready.h"

/// Streaks along the grain, or across it when `length` is under 1; their middle is .5.
static RField streak(const MatsLook *l, double size, double length, uint32_t octaves, double warp, uint32_t k) {
    RPattern p = OF(PATTERN_KIND_FIBRES, size, k);
    p.stretch = length >= 1. ? d3(length, 1., 1.) : d3(1., 1. / length, 1. / length);
    p.octaves = octaves;
    p.rough = 0.55;
    p.warp = warp;
    return made_noise(p);
}
#define STREAK(...) streak(l, __VA_ARGS__)
/// 0 on the lines where a field crosses its middle, 1 from `wide` off them.
#define FURROWS(f, wide) CURVE(f, {0.5 - (wide), 1.}, {0.5 - (wide) * 0.45, 0.72}, {0.5, 0.}, {0.5 + (wide) * 0.45, 0.72}, {0.5 + (wide), 1.})
/// Longer the way the piece goes that it is on, a bough or a club, not the way the room lies.
static RField ALONG(RField f) { if (f.is == FIELD_NOISE) f.noise.boards = 1e6; return f; }

static RLayers bark_of(Mem *m, const MatsLook *l, Text kind) {
    RField grain = STREAK(0.006, 6., 0, 0.2, 604);
    if (recipe_is(kind, "birch")) {
        D3 c = OWN("#cfc8ba");
        // Dark slits across it, in bands; and near its foot and its boughs black that has split.
        RField slits = TIMES(STEPS(STREAK(0.011, 0.09, 3, 0.15, 601), 0.66, 0.74), STEPS(CLOUD(0.10, 0.5, 0.2, 602), 0.42, 0.62));
        RField split = STREAK(0.16, 2.2, 0, 0.5, 603);
        RLayers v = {0};
        PUSH(m, v, ON("finewood", .color = RAMP(SUM({CLOUD(0.14, 0.6, 0.4, 605), 0.8}, {STREAK(0.02, 0.12, 0, 0.2, 606), 0.5}), shade(c, 0.62, 0.1),
            shade(c, 0.86, 0.), c, shade(c, 1.12, 0.1), shade(c, 1.2, 0.1)), .rough = MAYBE(BETWEEN(CLOUD(0.03, 0.66, 0.2, 607), ROUGH(0.62) - 0.1,
            ROUGH(0.62) + 0.14)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(STREAK(0.03, 0.1, 0, 0.2, 608), 6e-4))));
        // Where it peels, the pink under it.
        ADD(v, .color = ONE(made_hex("#b08a6c")), .height = MAYBE(NUM(-4e-4)), .mask = MAYBE(BY(STEPS(STREAK(0.07, 0.25, 0, 0.3, 609), 0.70, 0.78),
            0.7)));
        ADD(v, .color = ONE(made_hex("#2c2723")), .rough = MAYBE(NUM(0.9)), .height = MAYBE(NUM(5e-4)), .mask = MAYBE(BY(slits, 0.92)));
        PUSH(m, v, ON("bark", .color = RAMP(grain, made_hex("#15120f"), made_hex("#37302a"), made_hex("#6d655a")), .rough = MAYBE(NUM(0.93)),
            .height = MAYBE(BY(grain, 5e-3)), .mask = MAYBE(STEPS(split, 0.72, 0.80))));
        return v;
    }
    if (recipe_is(kind, "pine")) {
        D3 c = OWN("#7d5038");
        // Plates that flake off in sheets, a darker crack round each.
        RField plates = ALONG(made_noise(PATTERN(OF(PATTERN_KIND_CRACKS, 0.075, 611), p_.stretch = d3(2.4, 1., 1.); p_.warp = 0.45;)));
        RField ridge = STEPS(plates, 0., 0.34);
        RField sheets = ALONG(LONG(0.05, d3(2., 1., 1.), 0.55, 0.4, 612));
        RField steps = STAIRS(sheets, 0.025, 0.4, 0.5, 0.6);
        RLayers v = {0};
        PUSH(m, v, ON("bark", .color = RAMP(SUM({BY(steps, 0.33), 0.7}, {CLOUD(0.02, 0.72, 0.2, 613), 0.5}, {CLOUD(0.4, 0.5, 0.3, 614), 0.4}),
            shade(c, 0.5, 0.15), shade(c, 0.8, 0.1), c, made_to(shade(c, 1.4, 0.), made_hex("#a08c7a"), 0.35), made_hex("#a39787")),
            .rough = MAYBE(NUM(ROUGH(0.88))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(BY(ridge, 9e-3), BY(steps, 1.4e-3)), BY(CLOUD(0.008,
            0.7, 0., 615), 9e-4)))));
        ADD(v, .color = ONE(shade(c, 0.16, 0.2)), .rough = MAYBE(NUM(0.95)), .mask = MAYBE(BY(TURNED(ridge), 0.92)));
        return v;
    }
    if (recipe_is(kind, "palm")) {
        D3 c = OWN("#85735a");
        // Rings where its old leaves were.
        RField rings = TIMES(CURVE(WAVES(PLUS(FLAT(0), BY(CLOUD(0.3, 0.55, 0.3, 621), 0.05)), 0.1), {0., 0.}, {0.12, 0.7}, {1., 1.}),
            PLUS(BY(CLOUD(0.12, 0.6, 0.3, 623), 0.5), NUM(0.6)));
        RLayers v = {0};
        PUSH(m, v, ON("bark", .color = RAMP(SUM({rings, 0.8}, {STREAK(0.010, 8., 0, 0.2, 622), 0.7}), shade(c, 0.3, 0.1), shade(c, 0.66, 0.), c,
            shade(c, 1.35, 0.1), shade(c, 1.6, 0.2)), .rough = MAYBE(NUM(ROUGH(0.88))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(rings,
            9e-3), BY(grain, 1.6e-3)))));
        ADD(v, .color = ONE(shade(c, 0.28, 0.1)), .mask = MAYBE(BY(STEPS(rings, 0.25, 0.08), 0.85)));
        return v;
    }
    if (recipe_is(kind, "dead")) {
        D3 c = OWN("#837a6d");
        // Ridges that part and meet again round deep furrows, and are cracked across.
        RField deep = FURROWS(STREAK(0.075, 5., 6, 0.45, 631), 0.17);
        RField small = FURROWS(STREAK(0.024, 5., 5, 0.4, 632), 0.12);
        RField across = FURROWS(STREAK(0.05, 0.35, 5, 0.5, 633), 0.05);
        RField body = TIMES(TIMES(TIMES(deep, PLUS(BY(small, 0.45), NUM(0.55))), PLUS(BY(across, 0.25), NUM(0.75))), PLUS(BY(CLOUD(0.02, 0.74, 0.2,
            636), 0.5), NUM(0.72)));
        RLayers v = {0};
        PUSH(m, v, ON("bark", .color = RAMP(body, shade(c, 0.12, 0.1), shade(c, 0.30, 0.05), shade(c, 0.72, 0.), c, made_to(shade(c, 1.5, 0.3),
            made_hex("#8c8272"), 0.5)), .rough = MAYBE(BETWEEN(CLOUD(0.03, 0.7, 0., 634), ROUGH(0.9) - 0.08, 0.97)), .metal = MAYBE(NUM(0.)),
            .height = MAYBE(PLUS(BY(body, 5e-3), BY(grain, 1.8e-3)))));
        ADD(v, .color = RAMP(grain, shade(c, 0.5, 0.), shade(c, 1.7, 0.3)), .mask = MAYBE(BY(STEPS(body, 0.5, 0.9), 0.45)));
        PUSH(m, v, STAIN(made_hex("#7d6a56"), BY(STEPS(CLOUD(0.3, 0.6, 0.4, 635), 0.45, 0.8), 0.7)));
        return v;
    }
    {
        D3 c = OWN("#80705c");
        // Long plates side by side, flat on top and cracked themselves, a deep dark cleft round each.
#define plates(size_, long_, warp_, k) ALONG(made_noise(PATTERN(OF(PATTERN_KIND_CRACKS, (size_), k), p_.stretch = d3((long_), 1., 1.); \
    p_.warp = (warp_);)))
        RField big = plates(0.055, 7., 0.4, 631);
        RField small = plates(0.025, 5., 0.52, 632);
        RField rough = ALONG(LONG(0.016, d3(3.5, 1., 1.), 0.8, 0., 633));
        RField body = TIMES(TIMES(STEPS(big, 0., 0.28), PLUS(BY(STEPS(small, 0., 0.16), 0.30), NUM(0.70))), PLUS(BY(ALONG(LONG(0.05, d3(2.5, 1., 1.),
            0.7, 0.5, 636)), 0.5), NUM(0.75)));
        RField tone = PLUS(PLUS(PLUS(PLUS(BY(body, 0.62), BY(rough, 0.55)), BY(CLOUD(0.35, 0.6, 0., 635), 0.30)), BY(grain, 0.10)), NUM(-0.42));
        RLayers v = {0};
        PUSH(m, v, ON("bark", .color = RAMP(tone, shade(c, 0.12, 0.1), shade(c, 0.32, 0.05), shade(c, 0.78, 0.), shade(c, 1.2, 0.05),
            made_to(shade(c, 1.75, 0.3), made_hex("#a29480"), 0.5)), .rough = MAYBE(PLUS(BY(body, -0.10), NUM(ROUGH(0.95)))),
            .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(BY(body, 1.6e-2), BY(rough, 4e-3)), BY(grain, 1.2e-3)))));
        ADD(v, .color = ONE(shade(c, 0.10, 0.1)), .mask = MAYBE(BY(STEPS(big, 0.06, 0.), 0.8)));
        PUSH(m, v, STAIN(made_hex("#7d6a56"), BY(STEPS(CLOUD(0.3, 0.6, 0.4, 634), 0.5, 0.85), 0.5)));
        return v;
    }
}
#undef plates
#undef plates

static RLayers bark(Mem *m, const MatsLook *l, Text kind) {
    double moss = OR(l->moss, recipe_is(kind, "oak") ? 0.35 : recipe_is(kind, "pine") || recipe_is(kind, "palm") ? 0.05 : 0.12);
    RLayers v = bark_of(m, l, kind);
    if (moss > 0.) {
        // On one side, in patches, and more where it is sheltered.
        double cut = 0.86 - 0.36 * moss;
        PUSH(m, v, ON("moss", .color = RAMP(CLOUD(0.010, 0.72, 0., 641), made_hex("#23291a"), made_hex("#3d4a24"), made_hex("#65703a"),
            made_hex("#8b8f56")), .rough = MAYBE(NUM(0.96)), .height = MAYBE(BY(CLOUD(0.005, 0.7, 0., 642), 2.5e-3)),
            .mask = MAYBE(BY(STEPS(CLOUD(0.26, 0.7, 0.3, 643), cut, cut + 0.14), 0.85))));
        ADD(v, .color = RAMP(CLOUD(0.006, 0.7, 0., 644), made_hex("#676d58"), made_hex("#8f947a")), .rough = MAYBE(NUM(0.94)),
            .mask = MAYBE(BY(TIMES(TIMES(STEPS(made_noise(PATTERN(OF(PATTERN_KIND_SPOTS, 0.026, 645), p_.share = 0.12 + 0.3 * moss; p_.warp = 0.6;)),
            0.1, 0.5), STEPS(CLOUD(0.006, 0.72, 0., 647), 0.3, 0.6)), STEPS(CLOUD(0.4, 0.5, 0.3, 646), 0.46, 0.66)), 0.6)));
    }
    return v;
}

static RLayers leaf(Mem *m, const MatsLook *l, Text kind) {
    D3 c = OWN(recipe_is(kind, "spring") ? "#6f8f35" : recipe_is(kind, "autumn") ? "#b0632a" : recipe_is(kind, "dry") ? "#8a6a42" : recipe_is(kind,
        "needle") ? "#38542e" : recipe_is(kind, "willow") ? "#6d8246" : "#4d6b2b");
    // Along it and across it.
    RField u = FLAT(0);
    RField x = FLAT(1);
    RField off = CURVE(x, {0., 0.5}, {0.5, 0.}, {1., 0.5});
    RField rib = CURVE(x, {0.455, 0.}, {0.49, 1.}, {0.51, 1.}, {0.545, 0.});
    RField side = TIMES(STEPS(WAVES(LESS(u, BY(off, 0.85)), 0.105), 0.93, 0.995), STEPS(off, 0.46, 0.30));
    RField vein = recipe_is(kind, "needle") ? BY(rib, 0.5) : MOST(rib, BY(side, 0.55));
    D3 warm = made_to(shade(c, 1.3, 0.), made_hex("#a08f3a"), recipe_is(kind, "autumn") ? 0.55 : 0.35);
    double r = ROUGH(0.52);
    RLayers v = {0};
    PUSH(m, v, ON("leaf", .color = RAMP(SUM({CLOUD(0.45, 0.62, 0.4, 651), 0.9}, {CLOUD(0.05, 0.7, 0., 652), 0.35}), shade(c, 0.56, 0.), shade(c,
        0.82, 0.), c, shade(c, 1.24, 0.), warm), .rough = MAYBE(BETWEEN(CLOUD(0.1, 0.65, 0.2, 653), r - 0.12, r + 0.16)), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(BY(CLOUD(0.08, 0.6, 0., 654), 4e-3))));
    // Yellower toward its edge and tip, darker by its stalk.
    ADD(v, .color = ONE(warm), .mask = MAYBE(BY(STEPS(PLUS(PLUS(BY(off, 1.2), BY(u, 0.5)), BY(PLUS(CLOUD(0.2, 0.66, 0.3, 655), NUM(-0.5)), 0.8)),
        0.55, 1.25), 0.6)));
    PUSH(m, v, STAIN(d3(0.55, 0.62, 0.5), BY(STEPS(u, 0.35, 0.), 0.6)));
    ADD(v, .color = ONE(made_to(shade(c, 1.7, 0.1), made_hex("#b9b878"), 0.35)), .rough = MAYBE(NUM(r + 0.1)), .height = MAYBE(NUM(6e-3)),
        .mask = MAYBE(BY(vein, 0.7)));
    double brown = recipe_is(kind, "autumn") ? 0.35 : recipe_is(kind, "dry") ? 0.6 : 0.12 * l->age;
    ADD(v, .color = RAMP(CLOUD(0.04, 0.7, 0.2, 656), made_hex("#3b2a19"), made_hex("#7c5a34")), .rough = MAYBE(NUM(0.85)),
        .mask = MAYBE(BY(PATCHES(0.22, brown, 657), 0.8)));
    return v;
}

/// Bare rock, scree, turf and water's ways, each where the land's own marks say.
static RLayers land(Mem *m, const MatsLook *l, Text kind) {
    D3 rock = made_hex("#7a7266");
    D3 scree = made_hex("#8d7d64");
    D3 turf = made_hex("#4d5a2a");
    D3 dry = made_hex("#7f7a42");
    D3 wet = made_hex("#6a604e");
    if (recipe_is(kind, "alpine")) { rock = made_hex("#7d7a76"); scree = made_hex("#8f8a82"); turf = made_hex("#5a6238"); dry = made_hex("#8a8459");
        wet = made_hex("#6b6f6c"); }
    else if (recipe_is(kind, "desert")) { rock = made_hex("#a5714c"); scree = made_hex("#c09468"); turf = made_hex("#b38a5c");
        dry = made_hex("#cfa777"); wet = made_hex("#94714e"); }
    else if (recipe_is(kind, "coast")) { rock = made_hex("#7a7266"); scree = made_hex("#8d7d64"); turf = made_hex("#4d5a2a");
        dry = made_hex("#7f7a42"); wet = made_hex("#6a604e"); }
    else if (recipe_is(kind, "volcanic")) { rock = made_hex("#3f3b3a"); scree = made_hex("#4f4843"); turf = made_hex("#5b5a3c");
        dry = made_hex("#6d5b48"); wet = made_hex("#33302f"); }
    turf = l->color.is ? l->color.v : turf;
    RField bare = MARKED("rock");
    RField soil = MARKED("soil");
    RField flow = MARKED("flow");
    RField high = MARKED("high");
    RField grain = CLOUD(9., 0.76, 0.3, 671);
#define ragged(f_, by_) PLUS(f_, BY(PLUS(CLOUD(30., 0.74, 0.3, 672), NUM(-0.5)), (by_)))
    // Beds in the rock, seen on its steep sides.
    RField beds = LONG(16., d3(12., 12., 1.), 0.62, 0.25, 673);
    RLayers v = {0};
    // Turf, greener in the hollows and by the water, dry on the open ground.
    PUSH(m, v, ON("earth", .color = RAMP(SUM({CLOUD(140., 0.62, 0.5, 674), 0.9}, {grain, 0.5}), shade(turf, 0.55, 0.), shade(turf, 0.8, 0.), turf,
        made_to(turf, dry, 0.6), dry), .rough = MAYBE(BETWEEN(grain, ROUGH(0.92) - 0.06, 0.97)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(grain,
        0.8))));
    ADD(v, .color = ONE(shade(turf, 0.62, 0.)), .mask = MAYBE(BY(STEPS(ragged(BY(flow, 1.1), 0.5), 0.30, 0.62), 0.7)));
    // What slid down and came to rest.
    ADD(v, .color = RAMP(grain, shade(scree, 0.55, 0.), scree, shade(scree, 1.35, 0.1)), .mask = MAYBE(BY(STEPS(ragged(soil, 0.9), 0.55, 0.95),
        0.85)));
    PUSH(m, v, ON("limestone", .color = RAMP(SUM({beds, 0.9}, {grain, 0.6}), shade(rock, 0.4, 0.), shade(rock, 0.72, 0.), rock, shade(rock, 1.3,
        0.05), shade(rock, 1.6, 0.15)), .rough = MAYBE(NUM(0.86)), .height = MAYBE(BY(beds, 2.2)), .mask = MAYBE(STEPS(ragged(bare, 0.55), 0.30,
        0.55))));
    // Gravel where water runs.
    ADD(v, .color = RAMP(CLOUD(12., 0.7, 0., 676), shade(wet, 0.55, 0.), wet, shade(wet, 1.4, 0.15)), .rough = MAYBE(NUM(0.7)),
        .height = MAYBE(NUM(-0.6)), .mask = MAYBE(BY(STEPS(ragged(flow, 0.16), 0.56, 0.70), 0.9)));
    if (recipe_is(kind, "coast")) {
        // Sand from the sea's floor to a little over its shore.
        ADD(v, .color = RAMP(CLOUD(20., 0.7, 0.2, 677), made_hex("#b9a47c"), made_hex("#d8c69c")), .rough = MAYBE(NUM(0.9)),
            .mask = MAYBE(TIMES(STEPS(PLUS(MARKED("high"), BY(PLUS(CLOUD(60., 0.7, 0.3, 678), NUM(-0.5)), 0.05)), 0.15, 0.115), TURNED(BY(bare,
            0.8)))));
    }
    double snow = OR(l->moss, recipe_is(kind, "alpine") ? 0.5 : 0.);
    if (snow > 0.) {
        // Snow lies high, and slides off what is steep.
        double line = 1. - 0.95 * snow;
        PUSH(m, v, ON("snow", .color = ONE(made_hex("#e6ebf0")), .rough = MAYBE(NUM(0.6)), .height = MAYBE(NUM(0.5)),
            .mask = MAYBE(BY(STEPS(LESS(ragged(high, 0.35), BY(bare, 0.28)), line - 0.03, line + 0.05), 0.96))));
    }
    return v;
}
#undef ragged

static RLayers grass_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#5f7a2e");
    RField u = FLAT(0);
    RField lines = made_noise(PATTERN(OF(PATTERN_KIND_FBM, 0.12, 661), p_.stretch = d3(14., 1., 1.); p_.octaves = 3; p_.rough = 0.6;));
    RLayers v = {0};
    PUSH(m, v, ON("leaf", .color = RAMP(SUM({u, 0.9}, {lines, 0.45}, {CLOUD(0.5, 0.6, 0.3, 662), 0.3}), shade(c, 0.34, 0.), shade(c, 0.62, 0.), c,
        made_to(shade(c, 1.35, 0.), made_hex("#b0a85a"), 0.35), made_hex("#b9a866")), .rough = MAYBE(BETWEEN(lines, ROUGH(0.6) - 0.1, ROUGH(0.6) +
        0.12)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(lines, 6e-3))));
    ADD(v, .color = ONE(made_hex("#9c8a55")), .mask = MAYBE(BY(STEPS(PLUS(u, BY(PLUS(CLOUD(0.3, 0.7, 0., 663), NUM(-0.5)), 0.5)), 0.86, 1.05), 0.8)));
    return v;
}

static RLayers moss_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#4c5a24");
    // Cushions of tufts, each a little higher in its middle.
    RField hills = TURNED(made_noise(PATTERN(OF(PATTERN_KIND_CELLS, 0.045, 681), p_.warp = 0.4;)));
    RField tufts = CLOUD(0.006, 0.76, 0., 682);
    RLayers v = {0};
    PUSH(m, v, ON("moss", .color = RAMP(SUM({tufts, 0.9}, {hills, 0.5}, {CLOUD(0.2, 0.55, 0.4, 683), 0.5}), shade(c, 0.22, 0.), shade(c, 0.6, 0.), c,
        shade(c, 1.7, 0.), made_hex("#a3a558")), .rough = MAYBE(BETWEEN(tufts, ROUGH(0.94) - 0.08, 0.98)), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(BY(hills, 8e-3), BY(tufts, 4e-3)))));
    PUSH(m, v, ON("earth", .color = ONE(made_hex("#4a3a24")), .height = MAYBE(NUM(-4e-3)), .mask = MAYBE(BY(PATCHES(0.12, 0.08 + 0.2 * l->age, 684),
        0.8))));
    return v;
}

static RLayers snow_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#d6dde4");
    RField wind = LONG(0.25, d3(3., 1., 1.), 0.55, 0.35, 691);
    RField grain = CLOUD(0.004, 0.78, 0., 692);
    RLayers v = {0};
    PUSH(m, v, ON("snow", .color = RAMP(SUM({wind, 1.}, {grain, 0.5}), shade(c, 0.76, 0.), shade(c, 0.92, 0.), c, shade(c, 1.1, 0.3)),
        .rough = MAYBE(BETWEEN(grain, ROUGH(0.62) - 0.2, ROUGH(0.62) + 0.2)), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(wind, 9e-3), BY(grain,
        1.2e-3)))));
    PUSH(m, v, coat(m, made_hex("#6b6152"), 0.8, 0., BY(PATCHES(0.2, 0.12 * l->dirt, 693), 0.35)));
    return v;
}

// What one sees in it is planes: healed cracks and the backs of other faces, each bright or dark as a whole, under a skin like glass. Clouds of
// one tone into the next would be marble.
static RLayers crystal_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    D3 c = OWN("#7c5aa8");
    double r = ROUGH(0.07);
    RField big = PLAIN(PATTERN_KIND_FACETS, 0.085, 704), small = PLAIN(PATTERN_KIND_FACETS, 0.041, 705);
    // Its colour lies in zones, deep here and nearly clear there; toward its foot it is milky.
    RField zone = LONG(0.13, d3(1., 1., 0.45), 0.36, 0.3, 702);
    // Where a crack healed there is a veil of bubbles too small to see one by one.
    RField veil = TIMES(STEPS(LESS(small, BY(CLOUD(0.012, 0.72, 0.4, 709), 0.35)), 0.38, 0.62), STEPS(CLOUD(0.050, 0.66, 0.5, 703), 0.52, 0.80));
    // Lines across it where it stopped growing.
    RField lines = STREAK(0.0026, 0.03, 0, 0.02, 701);
    RLayers v = {0};
    PUSH(m, v, ON("glaze", .color = RAMP(SUM({zone, 0.80}, {big, 0.62}, {small, 0.46}, {CLOUD(0.004, 0.6, 0., 706), 0.06}), shade(c, 0.10, 0.), shade(c, 0.34, 0.), shade(c, 0.85, 0.), shade(c, 1.55, 0.08),
        shade(c, 2.5, 0.30)), .rough = MAYBE(BETWEEN(lines, most(r - 0.03, 0.03), r + 0.05)), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(lines, 5e-5), BY(PLAIN(PATTERN_KIND_SMOOTH, 0.03, 707), 5e-5)))));
    ADD(v, .color = ONE(shade(c, 2.4, 0.45)), .mask = MAYBE(BY(veil, 0.40)));
    // Chipped along its edges, in small shells; broken, it is bright and uneven.
    ADD(v, .color = ONE(shade(c, 2.2, 0.35)), .rough = MAYBE(NUM(r + 0.10)), .height = MAYBE(BY(PLAIN(PATTERN_KIND_CELLS, 0.007, 708), 5e-4)), .mask = MAYBE(BY(MOST(MARKED("broken"), BY(RUBBED(0.0008, 710), 0.5)), 0.65 * least(wear * 3., 1.))));
    PUSH(m, v, coat(m, made_hex("#6a6258"), 0.85, 0., BY(HIDDEN(0.03), 0.55)));
    return v;
}

// Rope, twine and straw: fibres along each strand.
static RLayers rope_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#a08558");
    RField fibre = STREAK(0.0022, 16., 0, 0.25, 711);
    RLayers v = {0};
    PUSH(m, v, ON("rope", .color = RAMP(SUM({fibre, 1.}, {CLOUD(0.08, 0.6, 0.3, 712), 0.5}), shade(c, 0.32, 0.), shade(c, 0.66, 0.), c, shade(c, 1.4,
        0.05), shade(c, 1.75, 0.15)), .rough = MAYBE(BETWEEN(PLUS(BY(fibre, 0.6), BY(CLOUD(0.02, 0.7, 0.2, 714), 0.4)), ROUGH(0.86) - 0.22, 0.98)),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(fibre, 9e-4))));
    PUSH(m, v, STAIN(made_hex("#6f5b3e"), BY(STEPS(CLOUD(0.06, 0.68, 0.3, 713), 0.44, 0.8), l->dirt)));
    ADD(v, .color = ONE(shade(c, 1.8, 0.2)), .rough = MAYBE(NUM(0.95)), .mask = MAYBE(BY(WORN(0.004, 0.01), 0.6)));
    PUSH(m, v, ON_IT("dirt", coat(m, made_hex(DIRT), 0.95, 0., BY(HIDDEN(0.012), 0.8))));
    return v;
}

/// A braided cord: strands that go round it both ways, over and under one another, by the metres along it and round it that a cord is laid out in.
static RLayers cord_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    const D3 c = OWN("#8d8468"); const double across = 0.00125 * l->scale, along = 0.0021 * l->scale;
    const RField u = BY(FLAT(0), 1. / across), v_ = BY(FLAT(1), 1. / along), one = WAVES(PLUS(u, v_), 2.), other = WAVES(LESS(u, v_), 2.), braid = TIMES(one, other), strand = POWER(braid, 0.5);
    const RField hair = STREAK(0.0009, 9., 0, 0.3, 721); RLayers v = {0};
    PUSH(m, v, ON("rope", .color = RAMP(SUM({strand, 0.9}, {hair, 0.35}, {CLOUD(0.05, 0.6, 0.3, 722), 0.3}), shade(c, 0.30, 0.), shade(c, 0.72, 0.), c, shade(c, 1.12, 0.03), shade(c, 1.3, 0.08)),
        .rough = MAYBE(BETWEEN(strand, 0.92, ROUGH(0.74))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(strand, 3.2e-4 * l->scale), BY(hair, 5e-5)))));
    PUSH(m, v, STAIN(made_hex("#6f5b3e"), BY(STEPS(CLOUD(0.05, 0.68, 0.3, 723), 0.46, 0.85), l->dirt * 0.7)));
    ADD(v, .color = ONE(shade(c, 1.5, 0.2)), .rough = MAYBE(NUM(0.92)), .mask = MAYBE(BY(WORN(0.003, 0.01), 0.35 * l->wear)));
    PUSH(m, v, ON_IT("dirt", coat(m, made_hex(DIRT), 0.95, 0., BY(HIDDEN(0.008), 0.6 * l->dirt))));
    return v;
}

static RLayers bark_(Mem *m, const MatsLook *l, Text name) { (void)name; return bark(m, l, KIND_OR("oak")); }
static RLayers leaf_(Mem *m, const MatsLook *l, Text name) { (void)name; return leaf(m, l, KIND_OR("summer")); }
static RLayers land_(Mem *m, const MatsLook *l, Text name) { (void)name; return land(m, l, KIND_OR("temperate")); }
const MatsStuff mats_of_wild[] = {{"grass", grass_}, {"moss", moss_}, {"snow", snow_}, {"crystal", crystal_}, {"rope", rope_}, {"cord", cord_}, {"bark", bark_}, {"leaf", leaf_}, {"land", land_}, {NULL, NULL}};
