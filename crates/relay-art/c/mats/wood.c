// A sawn board of any tree (src/tex/mats/wood.rs): rings and knots, fibres and pores, dirt that stays in the grain, the end grain where it
// was cut across, and what sun, feet and hands did to it since.
#include "mats/ready.h"

static RField planked(RField f, double boards) { f.noise.boards = boards; return f; }

static RLayers wood(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    Text kind = mats_kind_of(l, "wood", "oak");
    // Its colour, how far apart its years are, how dark their lines, how many knots, how open its pores.
    const char *own = "#8d6c48";
    double ring = 0.0058;
    double line = 0.62;
    double knots = 0.14;
    double pore = 1.;
    if (recipe_is(kind, "pine")) { own = "#ab9170"; ring = 0.0075; line = 0.82; knots = 0.45; pore = 0.1; }
    else if (recipe_is(kind, "walnut")) { own = "#5d4433"; ring = 0.0060; line = 0.75; knots = 0.12; pore = 0.7; }
    else if (recipe_is(kind, "ash")) { own = "#ab9779"; ring = 0.0062; line = 1.; knots = 0.12; pore = 0.8; }
    else if (recipe_is(kind, "mahogany")) { own = "#643621"; ring = 0.0055; line = 0.45; knots = 0.04; pore = 0.7; }
    else if (recipe_is(kind, "weathered")) { own = "#846a4c"; ring = 0.0068; line = 1.1; knots = 0.35; pore = 0.5; }
    const char *tree = recipe_is(kind, "pine") ? "pine" : recipe_is(kind, "walnut") || recipe_is(kind, "mahogany") ? "finewood" : recipe_is(kind,
        "weathered") ? "weathered" : "oak";
    // Left out in the open: grey thread by thread, and its soft wood gone from between its rings.
    double grey = recipe_is(kind, "weathered") ? least(0.45 + age, 1.) : pow(most(age - 0.3, 0.) / 0.7, 1.4);
    D3 c = made_to(OWN(own), made_hex("#5c5347"), 0.55 * grey);
    // What is wider than a tree is joined of boards, each of another log.
    double boards = l->boards.is ? l->boards.v > 0. ? l->boards.v : 1e6 : 0.16 * l->scale;
#define log(k) made_noise(PATTERN(made_pattern(k, ring * l->scale), p_.wide = knots; p_.share = 0.5; p_.seed = l->seed; p_.boards = boards;))
#define of(k) made_noise(PATTERN(made_pattern(k, 1.), p_.boards = boards;))
#define hair(size_, long_, gain_, warp_, k) planked(HAIR((size_), (long_), (gain_), (warp_), k), boards)
    RField rings = log(PATTERN_KIND_RINGS);
    RField knot = log(PATTERN_KIND_KNOTS);
    RField end = of(PATTERN_KIND_END);
    RField joint = of(PATTERN_KIND_JOINT);
    RField board = of(PATTERN_KIND_BOARD);
    RField fibre = hair(0.0032, 34., 0.80, 0.05, 61);
    RField broad = hair(0.024, 14., 0.62, 0.15, 67);
    RField thin = hair(0.0012, 22., 0.65, 0., 70);
    // A year's line is sharp on one side; the open pores lie along it, short and dark.
    RField year = STEPS(rings, 0.30, 0.95);
    RField pores = BY(TIMES(STEPS(hair(0.0008, 11., 0.5, 0., 62), 0.50, 0.62), STEPS(PLUS(BY(rings, 0.9), BY(broad, 0.45)), 0.30, 0.66)), 0.72 *
        pore);
    RField checks = made_noise(PATTERN(OF(PATTERN_KIND_FIBRES, 0.011, 68), p_.octaves = 5; p_.rough = 0.5; p_.warp = 0.1; p_.stretch = d3(26., 1.,
        1.); p_.boards = boards;));
    RField rays = recipe_is(kind, "oak") ? TIMES(STEPS(hair(0.0026, 5., 0.5, 0.35, 75), 0.64, 0.78), STEPS(CLOUD(0.12, 0.5, 0.3, 76), 0.48,
        0.66)) : NUM(0.);
    // A crack is where that noise crosses its middle.
    RField split = TIMES(CURVE(checks, {0.474, 0.}, {0.496, 1.}, {0.504, 1.}, {0.526, 0.}), STEPS(hair(0.05, 6., 0.5, 0., 69), 0.58 - 0.05 * age,
        0.72 - 0.05 * age));
    RField low = PLUS(PLUS(BY(STEPS(TURNED(AO(0.05)), 0.1, 0.8), 0.55), BY(CAVITY(0.012), 0.6)), BY(MARKED("low"), 0.4));
    // The soft wood between, which goes first.
    RField groove = SUM({fibre, 0.6}, {thin, 0.3}, {rings, -0.1});
    RField tone = CLOUD(0.28, 0.5, 0.3, 63);
    // Mahogany is furniture: varnished, and rubbed for years.
    double r = ROUGH(recipe_is(kind, "mahogany") ? 0.46 : 0.62);
    RField fibre_all = fibre;
    RLayers v = {0};
    PUSH(m, v, ON(tree, .color = RAMP(PLUS(PLUS(PLUS(PLUS(PLUS(BY(year, 0.56 * line), BY(fibre, 0.36)), BY(thin, 0.34)), BY(broad, 0.16)), BY(tone,
        0.12)), NUM(-0.18)), shade(c, 1.5, 0.20), shade(c, 1.18, 0.12), shade(c, 0.92, 0.08), shade(c, 0.56, 0.10), shade(c, 0.24, 0.2)),
        .rough = MAYBE(PLUS(PLUS(BY(fibre, 0.16), BY(CLOUD(0.06, 0.62, 0.3, 64), 0.16)), NUM(r - 0.16))), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(PLUS(BY(rings, -(6e-5 + 6e-4 * grey)), BY(fibre, -(1.6e-4 + 5e-4 * grey))), BY(broad, 1.6e-4)))));
    // Each board is of another tree, or another side of it: one half as dark again, one paler by a third, redder or greyer.
    ADD(v, .color = RAMP(board, d3(0.50, 0.46, 0.42), d3(0.72, 0.69, 0.66), d3(0.94, 0.92, 0.90), d3(1.10, 1.09, 1.06), d3(1.36, 1.35, 1.30)),
        .mask = MAYBE(NUM(0.88)), .multiply = true);
    PUSH(m, v, STAIN(d3(0.74, 0.56, 0.42), BY(STEPS(WAVES(board, 0.14), 0.35, 1.0), 0.55)));
    ADD(v, .color = ONE(d3(0.72, 0.78, 0.84)), .mask = MAYBE(BY(STEPS(WAVES(board, 0.31), 0.55, 1.0), 0.45 + 0.4 * age)), .multiply = true);
    ADD(v, .color = ONE(shade(made_to(c, made_hex("#5a2f16"), 0.5), 0.42, 0.)), .rough = MAYBE(NUM(r - 0.06)), .mask = MAYBE(BY(knot, 0.8)));
    ADD(v, .color = ONE(shade(c, 0.20, 0.2)), .height = MAYBE(NUM(-1.5e-4)), .mask = MAYBE(pores));
    // Oak's rays, cut through: small pale flakes that shine, a swarm on one side of a board and none on another.
    ADD(v, .color = ONE(made_to(shade(c, 1.45, 0.05), made_hex("#c9a878"), 0.25)), .rough = MAYBE(NUM(r - 0.20)), .mask = MAYBE(BY(rays, 0.24 *
        (1. - grey))));
    // Where two boards meet: their edges a little round, a dark line between, and what collects along it.
    ADD(v, .height = MAYBE(CURVE(joint, {0.25, 0.}, {0.72, -3.5e-4}, {0.86, -1.5e-3}, {1., -1.6e-3})));
    PUSH(m, v, STAIN(d3(0.30, 0.24, 0.19), BY(TIMES(STEPS(joint, 0.05, 0.95), PLUS(BY(broad, 0.8), NUM(0.45))), 0.35 + 0.5 * dirt)));
    ADD(v, .color = ONE(shade(c, 0.07, 0.35)), .rough = MAYBE(NUM(0.9)), .mask = MAYBE(BY(STEPS(joint, 0.62, 0.84), 0.94)));
    // What was wiped over it for years stays in the grain.
    ADD(v, .color = ONE(d3(0.075, 0.05, 0.036)), .rough = MAYBE(NUM(r + 0.14)), .height = MAYBE(NUM(-6e-5)),
        .mask = MAYBE(BY(STEPS(PLUS(PLUS(PLUS(groove, BY(PLUS(CLOUD(0.30, 0.5, 0.3, 77), NUM(-0.5)), 0.35)), BY(PLUS(broad, NUM(-0.5)), 0.25)),
        BY(low, 0.25)), 0.50, 0.74), 0.10 + 0.42 * dirt)), .multiply = true);
    // Cut across it drinks what falls on it: darker, dull, rough.
    ADD(v, .color = ONE(d3(0.38, 0.30, 0.24)), .rough = MAYBE(NUM(0.88)), .height = MAYBE(BY(CLOUD(0.0016, 0.7, 0., 60), 3e-4)),
        .mask = MAYBE(BY(end, 0.75)), .multiply = true);
    ADD(v, .color = ONE(shade(c, 0.10, 0.3)), .height = MAYBE(NUM(-6e-4)), .mask = MAYBE(BY(split, least(0.25 + 0.7 * most(age, grey), 1.))));
    if (grey > 0.) {
        RField sun = TIMES(STEPS(PLUS(SUM({tone, 0.28}, {broad, 0.30}, {fibre, 0.55}), BY(low, -0.45)), 0.72 - 0.80 * grey, 1.12 - 0.80 * grey),
            TURNED(MARKED("broken")));
        PUSH(m, v, ON("weathered", .color = RAMP(SUM({fibre, 0.8}, {broad, 0.3}, {rings, 0.25}), made_hex("#a09a8f"), made_hex("#8b847a"),
            made_hex("#6f695f"), made_hex("#4f4a43"), made_hex("#2d2a26")), .rough = MAYBE(NUM(0.88)), .mask = MAYBE(BY(sun, least(grey * 1.5,
            0.9)))));
    }
    // Where it broke it is as it was inside: pale, dry and all fibres.
    PUSH(m, v, ON("weathered", .color = RAMP(hair(0.0024, 30., 0.7, 0.05, 71), shade(c, 0.7, 0.), shade(c, 1.35, 0.05), shade(c, 1.7, 0.1)),
        .rough = MAYBE(NUM(0.88)), .mask = MAYBE(BY(MARKED("broken"), 0.9))));
    if (wear > 0.) {
        double k = least(wear * 3., 1.);
        // Handled: its pores closed, darker, a little shine. Then the edges, worn round and pale, fibre by fibre.
        RField held = BY(TIMES(MARKED("use"), PLUS(BY(CLOUD(0.07, 0.5, 0.3, 60), 0.5), NUM(0.65))), (0.45 + 0.5 * wear) * (1. - 0.5 * grey));
        ADD(v, .color = ONE(d3(0.55, 0.46, 0.37)), .rough = MAYBE(NUM(r - 0.22)), .mask = MAYBE(MOST(BY(STEPS(PLUS(CLOUD(0.13, 0.5, 0.3, 59),
            BY(EDGE(0.03), 0.25)), 0.55, 0.85), (0.1 + 0.5 * wear) * (1. - 0.8 * grey)), held)), .multiply = true);
        RField fibre_ = fibre;
        RField chew = PLUS(PLUS(BY(MOST(MOST(TIMES(TIMES(RIM(0.0036), PLUS(BY(PROUD, 0.7), NUM(0.3))), PLUS(BY(LENGTHS(83), 0.75), NUM(0.35))),
            BY(MARKED("edge"), 0.9)), CURVE(joint, {0.20, 0.}, {0.45, 0.62}, {0.62, 0.62}, {0.72, 0.})), 0.55 + 0.5 * wear), BY(PLUS(fibre,
            NUM(-0.5)), 0.7)), BY(PLUS(CLOUD(0.035, 0.66, 0.3, 73), NUM(-0.5)), 0.9));
        ADD(v, .color = RAMP(SUM({fibre_, 0.7}, {thin, 0.3}), made_to(shade(c, 1.9, 0.15), made_hex("#c2ae8e"), 0.35), shade(c, 1.35, 0.12), shade(c,
            0.8, 0.)), .rough = MAYBE(NUM(r + 0.10)), .mask = MAYBE(BY(STEPS(chew, 0.62 - 0.34 * wear, 0.98 - 0.34 * wear), 0.8 * k)));
        // Knocks come where a thing is knocked: a swarm of nicks at an edge or where it was set down, clean wood elsewhere. A nick is
        // short and dark with old dirt; a scrape is long, faint and pale, its fibres torn and not yet soiled.
        RField struck = UPTO(PLUS(PLUS(STEPS(CLOUD(0.13, 0.58, 0.3, 74), 0.62, 0.74), BY(TIMES(EDGE(0.025), LENGTHS(83)), 0.5)), BY(MARKED("use"),
            0.4)), 1.);
        ADD(v, .color = ONE(d3(0.17, 0.13, 0.10)), .height = MAYBE(NUM(-2.2e-4)), .mask = MAYBE(BY(TIMES(STEPS(SCRATCHES(0.034, 0.0008, 0.25 + 0.5 *
            wear, 65), 0., 0.7), struck), 0.5 * k)), .multiply = true);
        ADD(v, .color = ONE(shade(c, 1.45, 0.12)), .rough = MAYBE(NUM(r + 0.08)), .height = MAYBE(NUM(-8e-5)), .mask = MAYBE(BY(TIMES(SCRATCHES(0.15,
            0.0009, 0.15 + 0.35 * wear, 78), PLUS(BY(STEPS(fibre, 0.35, 0.65), 0.6), NUM(0.2))), 0.42 * k)));
        ADD(v, .height = MAYBE(NUM(-4.5e-4)), .color = ONE(d3(0.62, 0.56, 0.50)), .multiply = true,
            .mask = MAYBE(BY(TIMES(made_noise(PATTERN(OF(PATTERN_KIND_SPOTS, 0.014, 66), p_.share = 0.10 + 0.22 * wear; p_.warp = 0.15;)),
            STEPS(CLOUD(0.09, 0.6, 0.3, 58), 0.54, 0.66)), k)));
    }
    // Spilt, wet and dried again; and dirt in the corners, more of it along the grain.
    PUSH(m, v, STAIN(d3(0.20, 0.145, 0.095), BY(STEPS(hair(0.05, 7., 0.66, 0.1, 57), 0.60 - 0.12 * dirt, 0.92 - 0.12 * dirt), 0.45 * dirt)));
    PUSH(m, v, ON_IT("dirt", coat(m, made_hex("#17120d"), 0.86, 0., BY(STEPS(PLUS(PLUS(low, BY(PLUS(CLOUD(0.04, 0.68, 0.3, 72), NUM(-0.5)), 0.6)),
        BY(PLUS(groove, NUM(-0.5)), 0.35)), 0.25, 0.95), least((0.25 + 0.85 * dirt) * least(dirt * 8., 1.), 0.95)))));
    // Iron and the oak's own acid make ink: blue-black close round a strap or a nail, and grime that no brush reaches beside it.
    RField iron = BESIDE(0.030);
    RField uneven = PLUS(BY(PLUS(CLOUD(0.018, 0.66, 0.3, 81), NUM(-0.5)), 0.8), BY(PLUS(fibre_all, NUM(-0.5)), 0.5));
    ADD(v, .color = ONE(d3(0.26, 0.24, 0.24)), .rough = MAYBE(NUM(r + 0.12)), .mask = MAYBE(BY(STEPS(PLUS(iron, TIMES(uneven, STEPS(iron, 0., 0.3))),
        0.42, 1.05), 0.60 + 0.35 * most(dirt, age))), .multiply = true);
    PUSH(m, v, STAIN(d3(0.52, 0.45, 0.38), BY(STEPS(PLUS(iron, TIMES(uneven, STEPS(iron, 0., 0.2))), 0.05, 0.80), 0.25 + 0.45 * dirt)));
    if (OR(l->moss, 0.) > 0.) {
        join(m, &v, aged(m, LOOK(k_->age = 0.; k_->wear = 0.; k_->dirt = 0.;), c, OR(l->moss, 0.)));
    }
    return v;
}
#undef log
#undef of
#undef hair

const MatsStuff mats_of_wood[] = {{"wood", wood}, {NULL, NULL}};
