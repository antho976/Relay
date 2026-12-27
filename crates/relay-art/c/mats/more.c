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

static RLayers bread_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double dirt = within(l->dirt, 0., 1.);
    D3 c = OWN("#b0692f");
    RField up = STEPS(UP, -0.3, 1.);
    RField baked = PLUS(BY(SUM({CLOUD(0.055, 0.6, 0.4, 621), 0.55}, {CLOUD(0.007, 0.72, 0., 622), 0.35}), 0.75), BY(up, 0.32));
    RField split = STEPS(VEIN(0.10, 0.52, 0.4, 623), 0.945, 0.985);
    RLayers v = {0};
    ADD(v, .grain = GRAIN_OF("plaster", l->scale), .color = RAMP(baked, made_hex("#e3bd83"), made_to(c, made_hex("#e3bd83"), 0.45), c, shade(c, 0.60,
        0.), shade(c, 0.30, 0.)), .rough = MAYBE(PLUS(BY(CLOUD(0.04, 0.6, 0.3, 624), 0.3), NUM(ROUGH(0.62) - 0.15))), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(BY(CLOUD(0.018, 0.64, 0.2, 625), 1.1e-3), BY(CLOUD(0.004, 0.74, 0., 626), 2.4e-4))));
    // Where the crust tore as it rose, and where it was cut or broken: the pale crumb, full of holes.
    ADD(v, .color = ONE(made_hex("#e2c18c")), .rough = MAYBE(NUM(0.95)), .height = MAYBE(NUM(-1.2e-3)), .mask = MAYBE(MOST(split, MARKED("broken"))));
    ADD(v, .color = ONE(made_hex("#a57c46")), .height = MAYBE(NUM(-1.8e-3)), .mask = MAYBE(TIMES(STEPS(HOLES(0.006, 0.5, 627), 0.2, 0.7),
        MARKED("broken"))));
    PUSH(m, v, coat(m, made_hex("#efe6d6"), 0.98, 0., BY(TIMES(up, STEPS(CLOUD(0.022, 0.74, 0.2, 628), 0.56, 0.82)), 0.25 + 0.5 * dirt)));
    return v;
}

// A skin of rock that broke and drifts on what is still molten.
static RLayers lava_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    D3 c = OWN("#1b1715");
    RField seam = STEPS(made_noise(PATTERN(OF(PATTERN_KIND_CRACKS, 0.17, 631), p_.warp = 0.55; p_.octaves = 4;)), 0.20, 0.);
    RField heat = MOST(TIMES(seam, STEPS(CLOUD(0.45, 0.5, 0.4, 632), 0.20, 0.55)), BY(TIMES(STEPS(VEIN(0.05, 0.55, 0.4, 633), 0.93, 1.),
        STEPS(CLOUD(0.3, 0.5, 0.3, 634), 0.55, 0.75)), 0.5));
    RLayers v = {0};
    PUSH(m, v, ON("concrete", .color = RAMP(SUM({CLOUD(0.09, 0.7, 0.5, 635), 0.7}, {CLOUD(0.008, 0.74, 0., 636), 0.4}), shade(c, 0.5, 0.), c,
        shade(c, 1.7, 0.1), shade(c, 2.6, 0.2)), .rough = MAYBE(PLUS(BY(CLOUD(0.05, 0.6, 0.4, 638), -0.30), NUM(ROUGH(0.90) + 0.12))),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(CLOUD(0.06, 0.72, 0.6, 637), 7e-3), BY(heat, -9e-3)))));
    ADD(v, .color = ONE(d3(0.35, 0.05, 0.01)), .glow = RAMP(heat, d3(0.10, 0.004, 0.), d3(0.75, 0.07, 0.004), d3(1., 0.24, 0.02), d3(1., 0.62,
        0.18)), .mask = MAYBE(STEPS(heat, 0.04, 0.35)));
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

const MatsStuff mats_of_more[] = {{"paper", paper_}, {"glass", glass_}, {"bread", bread_}, {"lava", lava_}, {"blood", blood_}, {NULL, NULL}};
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
