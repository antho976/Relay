// What had a grain or a name somewhere in the tool and no paint (src/tex/mats/more.rs): paper, clear glass, bread, lava, blood; and water on
// a stuff that is not water (wet.rs): what soaks it up is darker and shines a little over all its grain; what stands is in the hollows of what
// faces up; what runs is a thread down a side that ends in a drop.
#include "mats/ready.h"

static RLayers paper_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#e6dbc2");
    RField pulp = SUM({CLOUD(0.18, 0.55, 0.3, 601), 0.6}, {CLOUD(0.007, 0.72, 0., 602), 0.4});
    RLayers v = {0};
    ADD(v, .grain = GRAIN_OF("felt", 0.5 * l->scale), .color = RAMP(pulp, shade(c, 0.55, 0.), shade(c, 0.83, 0.), c, shade(c, 1.09, 0.05)),
        .rough = MAYBE(PLUS(BY(pulp, -0.16), NUM(ROUGH(0.93) + 0.08))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(CLOUD(0.03, 0.55, 0.3, 603),
        4e-4)));
    // It browns from its edges in, and in small round spots.
    PUSH(m, v, STAIN(d3(0.62, 0.45, 0.26), BY(STEPS(PLUS(BY(EDGE(0.025), 0.8), BY(PLUS(CLOUD(0.05, 0.62, 0.3, 604), NUM(-0.5)), 0.9)), 0.15, 0.95),
        0.15 + 0.75 * age)));
    PUSH(m, v, STAIN(d3(0.55, 0.36, 0.20), BY(TIMES(STEPS(HOLES(0.014, 0.16, 605), 0.1, 0.9), STEPS(CLOUD(0.12, 0.5, 0.3, 606), 0.45, 0.65)), 0.55 *
        age)));
    // Folded and opened again.
    ADD(v, .color = ONE(shade(c, 0.66, 0.1)), .height = MAYBE(NUM(-1.6e-4)), .mask = MAYBE(BY(STEPS(VEIN(0.12, 0.5, 0.15, 607), 0.975, 0.997), 0.65 *
        wear)));
    PUSH(m, v, coat(m, made_hex("#4a4034"), 0.95, 0., MOST(BY(HIDDEN(0.03), 0.6), BY(STEPS(CLOUD(0.07, 0.68, 0.3, 608), 0.62, 0.95), 0.35 * dirt))));
    return v;
}

// Its colour is the glass's own; what is painted is what lies on it.
static RLayers glass_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    D3 c = OWN("#f4f7f6");
    RField smear = BY(BY(STEPS(CLOUD(0.07, 0.62, 0.5, 611), 0.50, 0.85), 0.16), 0.3 + dirt);
    RLayers v = {0};
    ADD(v, .grain = {true, {0, 1.}}, .color = ONE(c), .rough = MAYBE(MOST(PLUS(smear, NUM(ROUGH(0.03) - 0.01)), NUM(0.))), .metal = MAYBE(NUM(0.)));
    ADD(v, .rough = MAYBE(NUM(0.35)), .mask = MAYBE(BY(SCRATCHES(0.05, 0.0004, 0.4 * wear, 612), 0.6)));
    ADD(v, .color = ONE(d3(0.62, 0.58, 0.50)), .rough = MAYBE(NUM(0.6)), .multiply = true, .mask = MAYBE(BY(HIDDEN(0.02), 0.7)));
    return v;
}

// The crust of a loaf: gold where it was shaded, brown on top and along what stands out, blistered; where it is broken the pale crumb.
static RLayers bread_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double dirt = within(l->dirt, 0., 1.);
    D3 c = OWN("#a3744a"), crumb = made_to(made_hex("#d3bd94"), c, 0.12);
    RField up = STEPS(UP, -0.4, 1.);
    RField baked = PLUS(PLUS(BY(SUM({CLOUD(0.11, 0.5, 0.4, 621), 0.55}, {CLOUD(0.021, 0.62, 0.3, 622), 0.35}, {CLOUD(0.0032, 0.7, 0., 629), 0.22}), 1.0),
        BY(up, 0.26)), BY(EDGE(0.018), 0.20));
    // Gas that came up under the skin: small blisters, thin and so darker, more of them in some places.
    RField blister = TIMES(STEPS(made_noise(PATTERN(OF(PATTERN_KIND_SPOTS, 0.0058, 630), p_.share = 0.55; p_.warp = 0.25;)), 0., 0.9),
        PLUS(BY(STEPS(CLOUD(0.05, 0.55, 0.3, 631), 0.42, 0.66), 0.85), NUM(0.15)));
    RLayers v = {0};
    ADD(v, .grain = GRAIN_OF("plastic", 2. * l->scale), .color = RAMP(PLUS(BY(baked, 1.05), NUM(-0.24)), made_to(shade(c, 1.7, 0.), made_hex("#d9b67e"), 0.5), shade(c, 1.30, 0.), c, shade(c, 0.60, 0.),
        made_to(shade(c, 0.32, 0.), made_hex("#3a2114"), 0.4)), .rough = MAYBE(PLUS(PLUS(BY(CLOUD(0.03, 0.6, 0.3, 624), 0.16), BY(baked, -0.12)), NUM(ROUGH(0.60) - 0.02))),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(BY(CLOUD(0.024, 0.55, 0.2, 625), 1.5e-3), BY(blister, 5.5e-4)), BY(CLOUD(0.0036, 0.7, 0., 626), 2.2e-4))));
    ADD(v, .color = ONE(d3(0.62, 0.52, 0.44)), .rough = MAYBE(NUM(ROUGH(0.60) - 0.12)), .mask = MAYBE(BY(blister, 0.6)), .multiply = true);
    // It cooled and cracked, finer than a hair, in small plates here and there.
    RField plates = TIMES(STEPS(made_noise(PATTERN(OF(PATTERN_KIND_CRACKS, 0.014, 632), p_.warp = 0.35;)), 0.045, 0.012), STEPS(CLOUD(0.07, 0.55, 0.3, 633), 0.54, 0.70));
    ADD(v, .color = ONE(d3(0.60, 0.50, 0.42)), .height = MAYBE(NUM(-1.4e-4)), .mask = MAYBE(BY(plates, 0.6)), .multiply = true);
    // Broken or cut: crumb, with holes of every size, their walls a little shiny.
    RField large = made_noise(PATTERN(OF(PATTERN_KIND_SPOTS, 0.0105, 627), p_.share = 0.45; p_.warp = 0.35;)), small = made_noise(PATTERN(OF(PATTERN_KIND_SPOTS, 0.0038, 634), p_.share = 0.7; p_.warp = 0.3;));
    RField open = STEPS(PLUS(MARKED("broken"), BY(PLUS(CLOUD(0.006, 0.7, 0., 635), NUM(-0.5)), 0.4)), 0.42, 0.52);
    ADD(v, .grain = GRAIN_OF("felt", 0.7 * l->scale), .color = RAMP(CLOUD(0.008, 0.7, 0.2, 636), shade(crumb, 0.80, 0.), crumb, shade(crumb, 1.12, 0.05)), .rough = MAYBE(NUM(0.94)),
        .height = MAYBE(BY(CLOUD(0.005, 0.7, 0., 637), 6e-4)), .mask = MAYBE(open));
    ADD(v, .color = ONE(d3(0.60, 0.48, 0.34)), .rough = MAYBE(NUM(0.80)), .height = MAYBE(NUM(-1.5e-3)), .mask = MAYBE(TIMES(MOST(STEPS(large, 0.1, 0.5), BY(STEPS(small, 0.1, 0.6), 0.7)), open)),
        .multiply = true);
    // Flour from the board: dust that lies in the hollows of what faces up, grain by grain.
    ADD(v, .color = ONE(made_hex("#e4dac8")), .rough = MAYBE(NUM(0.97)), .mask = MAYBE(BY(TIMES(TIMES(up, STEPS(CLOUD(0.12, 0.55, 0.3, 628), 0.46, 0.78)),
        STEPS(PLUS(CLOUD(0.0026, 0.80, 0.2, 638), BY(SUNK(0.008, 4e-4), 0.25)), 0.44, 0.96)), 0.14 + 0.62 * dirt)));
    return v;
}

// Bark of the cork oak, ground and pressed: grains of a few millimetres grown into each other, each its own brown, dark bits of the outer bark among them.
static RLayers cork_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#b08a60");
#define GRAINS(kind_, size_, k) made_noise(PATTERN(OF(kind_, size_, k), p_.warp = 0.45;))
    RField big = GRAINS(PATTERN_KIND_CRYSTALS, 0.0062, 651), small = GRAINS(PATTERN_KIND_CRYSTALS, 0.0027, 652);
    RField joint = STEPS(GRAINS(PATTERN_KIND_CRACKS, 0.0062, 651), 0.16, 0.02);
    double r = ROUGH(0.88);
    RLayers v = {0};
    PUSH(m, v, ON("plaster", .color = RAMP(SUM({big, 0.46}, {small, 0.46}, {CLOUD(0.0016, 0.7, 0., 653), 0.30}, {CLOUD(0.09, 0.5, 0.3, 654), 0.12}), shade(c, 0.50, 0.), shade(c, 0.76, 0.), c,
        shade(c, 1.22, 0.05), shade(c, 1.46, 0.1)), .rough = MAYBE(PLUS(BY(small, 0.12), NUM(r - 0.06))), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(PLUS(BY(big, 1.6e-4), BY(small, 0.9e-4)), BY(CLOUD(0.0022, 0.72, 0., 655), 1.2e-4)))));
    ADD(v, .color = ONE(d3(0.52, 0.43, 0.35)), .height = MAYBE(NUM(-1.6e-4)), .mask = MAYBE(BY(TIMES(joint, STEPS(small, 0.75, 0.35)), 0.65)), .multiply = true);
    // Outer bark, brown and hard, in slivers; and holes where a grain fell out.
    ADD(v, .color = RAMP(small, made_hex("#2e1c12"), made_hex("#5a3a24")), .rough = MAYBE(NUM(r - 0.12)), .mask = MAYBE(BY(MOST(STEPS(big, 0.040, 0.030), STEPS(small, 0.055, 0.040)), 0.9)));
    ADD(v, .color = ONE(d3(0.30, 0.22, 0.16)), .height = MAYBE(NUM(-9e-4)), .mask = MAYBE(BY(TIMES(STEPS(HOLES(0.0058, 0.26, 656), 0.35, 0.75), STEPS(CLOUD(0.05, 0.5, 0.3, 657), 0.36, 0.62)), 0.85)),
        .multiply = true);
    // Its corners crumble, grain by grain; there it is fresh and paler.
    ADD(v, .color = ONE(shade(c, 1.24, 0.)), .rough = MAYBE(NUM(0.95)), .height = MAYBE(BY(TURNED(big), -8e-4)), .mask = MAYBE(BY(MOST(STEPS(PLUS(WORN(0.004, 0.008), BY(PLUS(big, NUM(-0.5)), 0.7)), 0.45, 0.6),
        MARKED("broken")), 0.35 + 0.4 * wear)));
    // Hands and years darken it, evenly and more where it is held.
    PUSH(m, v, STAIN(d3(0.66, 0.56, 0.46), BY(STEPS(PLUS(CLOUD(0.14, 0.5, 0.4, 658), BY(MARKED("use"), 0.5)), 0.40, 0.95), 0.25 * age + 0.35 * dirt)));
    PUSH(m, v, ON_IT("dirt", coat(m, made_hex("#3a2d20"), 0.93, 0., BY(HIDDEN(0.02), 0.6))));
    return v;
}
#undef GRAINS

// Stones in tar. New it is black over all; where wheels and feet went the tar is off the tops of the stones, and they show grey.
static RLayers asphalt_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    // The tar greys as the sun dries it.
    D3 c = OWN("#2b2a2a"), tar = made_to(shade(c, 0.85, 0.), made_hex("#5b5853"), 0.30 * age);
    double r = ROUGH(0.88);
#define STONES(kind_, size_, k) made_noise(PATTERN(OF(kind_, size_, k), p_.warp = 0.30;))
    // Crushed stone in two sizes, sand between.
    RField big = STONES(PATTERN_KIND_CELLS, 0.0105, 661), own = STONES(PATTERN_KIND_CRYSTALS, 0.0105, 661);
    RField small = STONES(PATTERN_KIND_CELLS, 0.0048, 662), its = STONES(PATTERN_KIND_CRYSTALS, 0.0048, 662);
    RField dome = CURVE(big, {0.20, 1.}, {0.44, 0.82}, {0.58, 0.}), little = CURVE(small, {0.20, 1.}, {0.42, 0.8}, {0.56, 0.});
    // Each lies higher or deeper in it.
    RField high = MOST(TIMES(dome, PLUS(BY(own, 0.75), NUM(0.25))), BY(TIMES(little, PLUS(BY(its, 0.7), NUM(0.3))), 0.62));
    RField sand = CLOUD(0.0021, 0.76, 0., 663);
    RLayers v = {0};
    PUSH(m, v, ON("concrete", .color = RAMP(SUM({sand, 0.7}, {CLOUD(0.10, 0.55, 0.4, 664), 0.35}), shade(tar, 0.55, 0.), tar, shade(tar, 1.7, 0.05)),
        .rough = MAYBE(PLUS(BY(sand, 0.14), NUM(r - 0.10))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(BY(high, 1.7e-3), BY(sand, 4e-4)), BY(CLOUD(0.05, 0.5, 0.3, 665), 9e-4)))));
    // The stones themselves, each of its own grey, broken faces and all, where the tar is gone.
    RField bare = STEPS(PLUS(PLUS(high, BY(PLUS(CLOUD(0.0030, 0.72, 0., 666), NUM(-0.5)), 0.5)), BY(PLUS(CLOUD(0.16, 0.5, 0.3, 667), NUM(-0.5)), 0.35)), 0.86 - 0.70 * wear, 0.98 - 0.70 * wear);
    // How high one lies says nothing of its colour.
    RField which = MOST(TIMES(STEPS(dome, 0.05, 0.3), WAVES(own, 0.23)), TIMES(STEPS(dome, 0.3, 0.05), WAVES(its, 0.23)));
    PUSH(m, v, ON("granite", .color = RAMP(PLUS(BY(which, 0.8), BY(PLUS(CLOUD(0.0022, 0.7, 0., 668), NUM(-0.2)), 0.3)), made_hex("#343434"), made_hex("#474645"), made_hex("#5a5855"), made_hex("#6d675f"),
        made_hex("#8f877b")), .rough = MAYBE(NUM(0.78)), .mask = MAYBE(BY(bare, 0.88))));
    // Broken through, the tar is black and shines a little.
    ADD(v, .color = ONE(shade(c, 0.55, 0.)), .rough = MAYBE(NUM(0.55)), .mask = MAYBE(BY(TIMES(MARKED("broken"), STEPS(high, 0.6, 0.3)), 0.85)));
    // Dust and sand the rain left between them.
    PUSH(m, v, ON_IT("dirt", coat(m, made_hex("#6a5f4f"), 0.96, 0., BY(TIMES(STEPS(PLUS(high, BY(PLUS(sand, NUM(-0.5)), 0.4)), 0.34, 0.06), STEPS(PLUS(CLOUD(0.13, 0.62, 0.4, 669),
        BY(LOW, 0.4)), 0.48, 0.90)), 0.15 + 0.75 * dirt))));
    return v;
}
#undef STONES

// A skin of rock that broke and drifts on what is still molten. A crack is yellow only in its middle and only where it is wide; to its sides it
// cools through orange to a red that is nearly black, and its edge is torn as rock is.
static RLayers lava_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#1b1715");
    RField torn = PLUS(BY(PLUS(CLOUD(0.022, 0.70, 0.4, 639), NUM(-0.5)), 0.20), BY(PLUS(CLOUD(0.0050, 0.72, 0., 640), NUM(-0.5)), 0.09));
    // How wide it stands open: a finger here, a hair or nothing there.
    RField wide = CURVE(CLOUD(0.20, 0.52, 0.4, 632), {0.30, 0.}, {0.52, 0.055}, {0.72, 0.13}, {0.90, 0.19});
    RField gap = made_noise(PATTERN(OF(PATTERN_KIND_CRACKS, 0.15, 631), p_.warp = 0.45; p_.octaves = 4;));
    RField small = made_noise(PATTERN(OF(PATTERN_KIND_CRACKS, 0.045, 641), p_.warp = 0.5; p_.octaves = 4;));
    // 1 in the middle of a wide one, 0 at the edge of any.
    RField open = UPTO(BY(LESS(wide, PLUS(gap, torn)), 8.), 1.);
    RField some = STEPS(CLOUD(0.11, 0.6, 0.3, 634), 0.50, 0.74);
    RField hair = BY(TIMES(STEPS(PLUS(PLUS(small, BY(torn, 0.6)), BY(some, -0.045)), 0.022, -0.02), some), 0.40);
    // Skin that set on it again, in rafts.
    RField raft = BY(STEPS(CLOUD(0.030, 0.66, 0.5, 642), 0.56, 0.68), 0.55);
    RField heat = MOST(LESS(open, raft), hair);
    RField warm = STEPS(LESS(PLUS(wide, NUM(0.045)), PLUS(gap, torn)), 0., 0.06);
    // It was drawn into folds, like a cloth pushed together, before it set.
    RField ropes = LONG(0.021, d3(3.4, 1., 1.), 0.42, 0.9, 643);
    RLayers v = {0};
    PUSH(m, v, ON("concrete", .color = RAMP(SUM({CLOUD(0.09, 0.7, 0.5, 635), 0.6}, {CLOUD(0.008, 0.74, 0., 636), 0.4}, {ropes, 0.35}), shade(c, 0.45, 0.), c,
        shade(c, 1.8, 0.1), shade(c, 2.8, 0.2)), .rough = MAYBE(PLUS(BY(CLOUD(0.05, 0.6, 0.4, 638), -0.38), NUM(ROUGH(0.90) + 0.08))),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(BY(CLOUD(0.06, 0.72, 0.6, 637), 5e-3), BY(ropes, 4.5e-3)), BY(STEPS(heat, 0., 0.5), -6e-3)))));
    // The rock beside a crack is baked, and glows a little itself.
    ADD(v, .color = ONE(d3(0.10, 0.020, 0.008)), .glow = ONE(d3(0.045, 0.0022, 0.)), .mask = MAYBE(BY(warm, 0.8)));
    ADD(v, .color = ONE(d3(0.30, 0.04, 0.01)), .glow = RAMP(heat, d3(0.06, 0.002, 0.), d3(0.26, 0.014, 0.), d3(0.62, 0.075, 0.004), d3(0.95, 0.24, 0.02), d3(1., 0.52, 0.12)),
        .rough = MAYBE(NUM(0.55)), .mask = MAYBE(STEPS(heat, 0.02, 0.12)));
    return v;
}

// Wet, dark and shining where it is deep; brown, thin and dull where it dried, which is from its edges in.
static RLayers blood_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#5c0805");
    RField dries = PLUS(BY(CLOUD(0.02, 0.6, 0.4, 641), 0.35), NUM(-0.17));
    RField wet = PLUS(MARKED("wet"), dries);
    RLayers v = {0};
    ADD(v, .grain = {true, {0, 1.}}, .color = RAMP(wet, shade(c, 0.48, 0.05), shade(c, 0.76, 0.04), shade(c, 1.05, 0.), shade(c, 0.78, 0.), shade(c,
        0.55, 0.)), .rough = MAYBE(CURVE(wet, {0., 0.72}, {0.18, 0.42}, {0.34, 0.09}, {1., 0.035})), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(BY(TIMES(CLOUD(0.006, 0.6, 0.2, 642), STEPS(wet, 0.3, 0.)), 1.5e-4)));
    return v;
}

const MatsStuff mats_of_more[] = {{"paper", paper_}, {"glass", glass_}, {"bread", bread_}, {"cork", cork_}, {"asphalt", asphalt_}, {"lava", lava_}, {"blood", blood_}, {NULL, NULL}};
/// `soaks`: how much of it the stuff takes in ([`super::soaks`]).
RLayers mats_wet(Mem *m, const MatsLook *l, double soaks) {
    double d = within(l->damp, 0., 1.);
    RField up = UP;
    RField low = PLUS(PLUS(UP_DOWN, BY(CAVITY(0.05), 0.25)), BY(SUNK(0.045, 1.6e-3), 0.12));
    RField soaked = STEPS(PLUS(PLUS(CLOUD(0.4, 0.58, 0.5, 220), low), BY(PLUS(CLOUD(0.012, 0.7, 0., 226), NUM(-0.5)), 0.12)), 0.84 - 0.80 * d,
        1.0 - 0.78 * d);
    // The hollows of the painted ground fill first, on what is flat enough to hold them; the shape's own corners on any side hold a line.
    RField flat = STEPS(up, 0.62, 0.93);
    RField hollow = PLUS(PLUS(BY(SUNK(0.045, 1.1e-3), 0.55), BY(SUNK(0.012, 5e-4), 0.30)), BY(CAVITY(0.05), 0.5));
    // Half a rain already stands in the hollows; the second half only widens it.
    double stood = pow(d, 0.6);
    RField pool = MOST(TIMES(STEPS(PLUS(hollow, BY(PLUS(CLOUD(0.06, 0.45, 0.4, 222), NUM(-0.5)), 0.9)), 0.51 - 0.55 * stood, 0.69 - 0.55 * stood),
        flat), BY(STEPS(CAVITY(0.010), 0.35, 0.75), 0.8));
    // Threads of it: where a noise that is long down the side crosses its middle, here and there, wandering a little.
    RField side = STEPS(up, 0.80, 0.45);
    RField thread = TIMES(TIMES(CURVE(LONG(0.020, d3(1., 1., 9.), 0.35, 0.10, 221), {0.482, 0.}, {0.494, 1.}, {0.506, 1.}, {0.518, 0.}),
        STEPS(LONG(0.075, d3(1., 1., 2.2), 0.5, 0.3, 225), 0.66 - 0.16 * d, 0.76 - 0.16 * d)), side);
    RField drops = made_noise(PATTERN(OF(PATTERN_KIND_SPOTS, 0.0052, 223), p_.share = 0.50 * d; p_.warp = 0.10;));
    RField bead = TIMES(STEPS(drops, 0.02, 0.12), STEPS(CLOUD(0.06, 0.55, 0.3, 224), 0.44, 0.60));
    RLayers v = {0};
    // It stands in the finest hollows as a film: stone that shines on each of its wrinkles is foil.
    PUSH(m, v, ON("none", .level = 0.005, .mask = MAYBE(BY(soaked, 0.66))));
    // Its pores are full: half its roughness is gone and none of its grain.
    ADD(v, .color = ONE(made_to(d3(1., 1., 1.), d3(0.27, 0.262, 0.255), soaks)), .rough = MAYBE(PLUS(BY(STEPS(CLOUD(0.018, 0.66, 0.3, 227), 0.34,
        0.70), 0.30), NUM(0.16 + 0.08 * soaks))), .mask = MAYBE(BY(soaked, 0.94)), .multiply = true);
    PUSH(m, v, ON("none", .rough = MAYBE(NUM(0.06)), .height = MAYBE(NUM(2.2e-4)), .mask = MAYBE(BY(thread, 0.9 * least(d * 1.6, 1.))), .fill = 0.7));
    PUSH(m, v, ON("none", .rough = MAYBE(NUM(0.05)), .height = MAYBE(BY(POWER(drops, 0.5), 7e-4)), .mask = MAYBE(bead), .fill = 0.6));
    // Last, over what fell in it.
    PUSH(m, v, ON("none", .rough = MAYBE(NUM(0.045)), .level = 0.014, .mask = MAYBE(pool)));
    return v;
}
