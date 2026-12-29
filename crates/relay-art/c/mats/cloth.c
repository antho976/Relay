// Woven and knitted cloth, leather, silk (src/tex/mats/cloth.rs, leather.rs, and of mats.rs): threads thick and thin, dye that took
// unevenly, and a fade that goes thread by thread where it is bent and rubbed, never in a line.
#include "mats/ready.h"

#define LEAN(...) ({ const RField3 of_ = {{__VA_ARGS__}}; (RField3May)made_copy(m, &of_, 1, sizeof of_); })
static D3 lifted(D3 c, double by) { return d3(c.c[0] + by, c.c[1] + by, c.c[2] + by); }

/// Creased where a limb bends, always at the same places: sharp lines across it, dark in them and paler on their backs.
static RLayers creased(Mem *m, const MatsLook *l) {
    RField line = made_noise(PATTERN(OF(PATTERN_KIND_RIDGE, 0.024, 101), p_.octaves = 3; p_.rough = 0.5; p_.warp = 0.35; p_.stretch = d3(2.4, 2.4,
        0.9);));
    RField set = BY(MARKED("bend"), 0.45 + 0.55 * within(most(l->wear, l->age), 0., 1.));
    return LAYERS(LAYER(.height = MAYBE(BY(TIMES(STEPS(line, 0.55, 1.0), set), -7e-4))), STAIN(d3(0.62, 0.60, 0.58), BY(TIMES(STEPS(line, 0.66,
        0.98), set), 0.55)));
}

/// Hairs that stand: where they lie toward the eye one looks into them and it is dark, where a hand or a chair pressed them
/// over it is light, in long soft strokes with one sharper side. No thread shows. Its bright edge is not paint: it is the sheen
/// of [`crate::tex::stuff`], which this word brings with it.
static RLayers velvet(Mem *m, const MatsLook *l) {
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#5a1420");
    double r = ROUGH(0.86);
    const MatsSewn work = {.thread = shade(c, 0.9, 0.), .thick = 0.0008, .length = 0.0024, .gap = 0.0008, .wide = 0.0005, .seams = {0.0025}, .n = 1,
        .second = 0., .pucker = 0.0009, .size = 0.014, .pale = shade(c, 1.5, 0.2), .paled = 0.2 + 0.4 * wear};
    RField low = PLUS(PLUS(BY(STEPS(TURNED(AO(0.035)), 0.08, 0.8), 0.55), BY(CAVITY(0.012), 0.6)), BY(MARKED("low"), 0.4));
    // How it was stroked: each patch lies one way, with a clear border where the hand turned; inside it, streaks as fingers leave them. That
    // is no paint but how the hairs lean: from another side the light patches are the dark ones.
#define lay(k) STEPS(CLOUD(0.075, 0.30, 0.55, k), 0.36, 0.64)
    RField one_way = lay(98);
    RField other = lay(110);
    RField finger = LAID(0.0075, 7., 0.40, 0.30, 99);
    RField tuft = LAID(0.0016, 5., 0.75, 0., 105);
#define off(f_, by_) BY(PLUS(f_, NUM(-0.5)), (by_))
    RField tone = SUM({one_way, 0.12}, {finger, 0.16}, {tuft, 0.10}, {CLOUD(0.18, 0.5, 0.4, 106), 0.12});
    RField3May lean = LEAN(PLUS(PLUS(off(one_way, 0.56), NUM(0.16)), off(tuft, 0.12)), PLUS(off(other, 0.58), off(finger, 0.55)),
        PLUS(PLUS(off(one_way, -0.36), off(other, 0.30)), off(finger, 0.24)));
    RLayers v = {0};
    PUSH(m, v, ON("velvet", .color = RAMP(tone, shade(c, 0.26, 0.), shade(c, 0.44, 0.), shade(c, 0.62, 0.), shade(c, 0.82, 0.), shade(c, 1.04, 0.)),
        .rough = MAYBE(LESS(NUM(r + 0.06), BY(one_way, 0.06))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(finger, 6e-5), BY(tuft, 4e-5))),
        .lean = lean));
    ADD(v, .color = ONE(shade(c, 0.30, 0.05)), .mask = MAYBE(BY(STEPS(PLUS(BY(low, 1.1), NUM(-0.1)), 0.1, 0.9), 0.55)));
    if (wear > 0.) {
        // Worn it loses its hairs, on what stands out first: flat, pale and a little shiny.
        RField bald = PLUS(MOST(TIMES(BY(EDGE(0.016), 0.7), LOOSE), BY(MOST(MARKED("edge"), MARKED("use")), 0.8)), BY(PLUS(CLOUD(0.03, 0.66, 0.3,
            107), NUM(-0.5)), 1.1));
        ADD(v, .color = ONE(shade(c, 1.25, 0.12)), .rough = MAYBE(NUM(r - 0.16)), .mask = MAYBE(BY(STEPS(bald, 0.95 - 0.5 * wear, 1.40 - 0.5 * wear),
            0.60 * least(wear * 3., 1.))));
    }
    PUSH(m, v, STAIN(made_hex("#8c7a60"), TIMES(BY(STEPS(CLOUD(0.13, 0.62, 0.5, 108), 0.66 - 0.1 * dirt, 1.0), 0.45 * most(dirt, 0.4 * age)),
        HANDLED)));
    PUSH(m, v, coat(m, made_hex("#5d5447"), 0.95, 0., BY(STEPS(PLUS(low, BY(PLUS(CLOUD(0.02, 0.7, 0.3, 109), NUM(-0.5)), 0.9)), 0.5, 1.1), 0.55 *
        dirt)));
    join(m, &v, creased(m, l));
    join(m, &v, mats_sewn(m, &work, d3(0.42, 0.42, 0.44)));
    return v;
}
#undef lay
#undef off

static RLayers cloth(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    if (recipe_is(l->weave, "velvet")) {
        return velvet(m, l);
    }
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    // However deep it is dyed, the light a thread turns back at its own surface is white: a dark cloth is never a pure colour.
    D3 c = lifted(shade(OWN("#5d6147"), 1., 0.24), 0.011);
    double r = ROUGH(0.89);
#define kind(k, size_, over_) FINE(PATTERN(made_pattern(k, (size_) * l->scale), p_.octaves = over_;))
    // Its fine tile; where a thread lies on top; which thread that is; how deep between them; the other thread's colour;
    // how coarse and how hairy the yarn is.
    const char *tile = "linen";
    RField weave = kind(PATTERN_KIND_WEAVE, 0.0011, 1);
    RField up = kind(PATTERN_KIND_WARP, 0.0011, 1);
    double deep = 1.8e-4;
    D3 second = shade(c, 0.88, 0.);
    double yarn = 1.;
    double nap = 0.;
    if (recipe_is(l->weave, "twill")) { tile = "twill"; weave = kind(PATTERN_KIND_WEAVE, 0.0011, 2); up = kind(PATTERN_KIND_WARP, 0.0011, 2);
        deep = 1.9e-4; second = shade(c, 0.82, 0.); yarn = 1.; nap = 0.; }
    else if (recipe_is(l->weave, "denim")) { tile = "denim"; weave = kind(PATTERN_KIND_WEAVE, 0.0011, 3); up = kind(PATTERN_KIND_WARP, 0.0011, 3);
        deep = 2.1e-4; second = made_to(c, made_hex("#c9cbc8"), 0.32); yarn = 1.; nap = 0.; }
    else if (recipe_is(l->weave, "wool")) { tile = "wool"; weave = kind(PATTERN_KIND_WEAVE, 0.0023, 2); up = kind(PATTERN_KIND_WARP, 0.0023, 2);
        deep = 3.0e-4; second = shade(c, 0.86, 0.); yarn = 1.4; nap = 1.; }
    else if (recipe_is(l->weave, "canvas")) { tile = "canvas"; weave = kind(PATTERN_KIND_WEAVE, 0.0023, 1); up = kind(PATTERN_KIND_WARP, 0.0023, 1);
        deep = 3.2e-4; second = shade(c, 0.9, 0.); yarn = 1.5; nap = 0.; }
    else if (recipe_is(l->weave, "knit")) { tile = "knit"; weave = FINE(PATTERN(made_pattern(PATTERN_KIND_KNIT, 0.0042 * l->scale),
        p_.stretch = d3(1., 0.8, 1.);)); up = NUM(1.); deep = 9e-4; second = c; yarn = 1.6; nap = 1.; }
    else if (recipe_is(l->weave, "cotton")) { tile = "cotton"; weave = kind(PATTERN_KIND_WEAVE, 0.0009, 1); up = kind(PATTERN_KIND_WARP, 0.0009, 1);
        deep = 1.4e-4; second = shade(c, 0.94, 0.); yarn = 0.8; nap = 0.; }
    else if (recipe_is(l->weave, "felt")) { tile = "felt"; weave = NUM(0.8); up = NUM(1.); deep = 0.; second = c; yarn = 1.2; nap = 1.; }
    // How it is sewn: denim in two rows of its yellow thread, heavy cloth with a heavier one.
    bool denim = recipe_is(l->weave, "denim");
    bool heavy = recipe_is(l->weave, "wool") || recipe_is(l->weave, "canvas");
    const MatsSewn work = {.thread = denim ? made_hex("#b98544") : shade(c, 1.12, 0.), .thick = denim || heavy ? 0.0011 : 0.0008, .length = 0.0024,
        .gap = 0.0008, .wide = denim || heavy ? 0.0007 : 0.0005, .seams = {0.0025, 0.0085}, .n = denim ? 2 : 1, .second = denim ? 0.006 : 0.,
        .pucker = 0.0009, .size = 0.014, .pale = shade(c, 1.6, 0.3), .paled = (0.25 + 0.75 * wear) * (denim ? 1. : 0.5)};
    // Thick places in its threads, long and thin: how wide, how long, and how much is seen of those along it and across it. In both
    // ways alike they are a plaid. Hairy and close cloth has none that are seen, and denim's lie along it.
    double thick = 0.0036 * yarn;
    double long_ = 1.7;
    double seen0 = 0.05;
    double seen1 = 0.07;
    if (!strcmp(tile, "linen")) { thick = 0.0015; long_ = 24.; seen0 = 0.13; seen1 = 0.17; }
    else if (!strcmp(tile, "canvas")) { thick = 0.0021; long_ = 12.; seen0 = 0.08; seen1 = 0.10; }
    else if (!strcmp(tile, "denim")) { thick = 0.0014; long_ = 30.; seen0 = 0.14; seen1 = 0.02; }
    else if (!strcmp(tile, "twill")) { thick = 0.0012; long_ = 9.; seen0 = 0.05; seen1 = 0.03; }
    else if (!strcmp(tile, "cotton")) { thick = 0.0010; long_ = 7.; seen0 = 0.03; seen1 = 0.03; }
#define slub(x1_, y_, k) made_noise(PATTERN(OF(PATTERN_KIND_FBM, thick, k), p_.octaves = 4; p_.rough = 0.7; p_.stretch = d3((x1_), (y_), 1.); \
    p_.laid = LIE_PIECE;))
    RField along = slub(long_, 1., 92);
    RField over = slub(1., long_, 95);
    RField fuzz = CLOUD(0.0022, 0.78, 0.2, 96);
    RField dye = CLOUD(0.16, 0.55, 0.5, 93);
    double all = seen0 + seen1 + 0.10;
    RField thread = PLUS(PLUS(BY(along, seen0 / all), BY(over, seen1 / all)), BY(fuzz, 0.10 / all));
#define off(f_, by_) BY(PLUS(f_, NUM(-0.5)), (by_))
    RField low = PLUS(PLUS(BY(STEPS(TURNED(AO(0.035)), 0.08, 0.8), 0.55), BY(CAVITY(0.012), 0.6)), BY(MARKED("low"), 0.4));
    // On a garment a sharp bend is a fold, and nothing wore it.
    RField out = PLUS(TIMES(PLUS(BY(EDGE(0.022), 0.5), BY(EDGE(0.007), 0.3)), LOOSE), BY(MOST(MARKED("edge"), MARKED("use")), 0.45));
#define tones(c_) COLOURS(shade(c_, 0.55, 0.), shade(c_, 0.80, 0.), c_, shade(c_, 1.16, 0.03), shade(c_, 1.42, 0.08))
    // From two metres one sees the cloth and no thread: those are a tint. On wool one sees the hairs, cloudy.
    double hairy = nap > 0. ? 0.34 : 0.07;
    RField tone = PLUS(PLUS(PLUS(PLUS(BY(along, seen0), BY(over, seen1)), BY(dye, 0.30)), BY(fuzz, hairy)), NUM(0.35 - (seen0 + seen1 + hairy) / 2.));
    RLayers v = {0};
    PUSH(m, v, ON(tile, .color = RAMPS(tone, tones(second)), .rough = MAYBE(PLUS(PLUS(PLUS(BY(fuzz, 0.08), BY(dye, 0.09)), BY(CLOUD(0.035, 0.5, 0.3,
        91), 0.08)), NUM(r - 0.125))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(PLUS(BY(weave, deep), BY(thread, 1.0e-3 * least(all,
        0.24))), BY(fuzz, 0.7e-4 + 2.5e-4 * nap)), BY(CLOUD(0.035, 0.5, 0.3, 91), 5e-4)))));
    ADD(v, .color = RAMPS(tone, tones(c)), .mask = MAYBE(up));
    // Between the threads it is dark.
    PUSH(m, v, STAIN(d3(0.36, 0.36, 0.38), BY(STEPS(weave, 0.62, 0.15), 0.85)));
    // Dye and grease lie deeper where nothing rubs. A garment's folds move, and are dark by their shade: paint there is a blurry stripe.
    ADD(v, .color = ONE(shade(c, 0.38, 0.05)), .mask = MAYBE(TIMES(BY(STEPS(PLUS(PLUS(BY(low, 1.1), off(thread, -0.9)), off(dye, 0.4)), 0.38, 1.05),
        0.24 + 0.45 * most(age, dirt)), PLUS(BY(LOOSE, 0.75), NUM(0.25)))));
    join(m, &v, creased(m, l));
    // Hand-spun flax: a thread swells where the fibres bunched and thins out again, no two alike.
    if (!strcmp(tile, "linen") || !strcmp(tile, "canvas")) {
#define bunch(x, y, k) STEPS(made_noise(PATTERN(OF(PATTERN_KIND_FBM, thick * 0.8, k), p_.octaves = 2; p_.rough = 0.6; p_.stretch = d3((x), \
            (y), 1.); p_.laid = LIE_PIECE;)), 0.62, 0.80)
        RField a = bunch(13., 1., 101);
        RField b = bunch(1., 17., 102);
        ADD(v, .color = ONE(shade(c, 1.20, 0.04)), .height = MAYBE(NUM(1.0e-4)), .mask = MAYBE(BY(MOST(a, b), 0.55)));
#define gap(x, y, k) STEPS(made_noise(PATTERN(OF(PATTERN_KIND_FBM, thick * 0.7, k), p_.octaves = 2; p_.rough = 0.6; p_.stretch = d3((x), (y), \
            1.); p_.laid = LIE_PIECE;)), 0.36, 0.20)
        PUSH(m, v, STAIN(d3(0.66, 0.63, 0.58), BY(MOST(gap(30., 1., 103), gap(1., 30., 104)), 0.6)));
    }
    if (wear > 0.) {
        // Threadbare at elbow, knee and seat: the nap gone, the bare weave pale and a little shiny.
        RField bare = PLUS(PLUS(MARKED("use"), off(CLOUD(0.022, 0.66, 0.3, 102), 0.9)), off(thread, 0.8));
        ADD(v, .color = ONE(made_to(shade(c, 1.45, 0.22), made_hex("#b8a88e"), 0.12)), .rough = MAYBE(NUM(r - 0.10)), .height = MAYBE(NUM(-1.2e-4)),
            .mask = MAYBE(BY(TIMES(STEPS(bare, 0.62 - 0.25 * wear, 1.05 - 0.25 * wear), STEPS(MARKED("use"), 0.02, 0.25)), 0.2 + 0.7 * wear)));
        RField fade = PLUS(PLUS(out, off(thread, 1.7)), off(CLOUD(0.045, 0.62, 0.3, 94), 1.5));
        ADD(v, .color = ONE(made_to(shade(c, 1.30, 0.12), made_hex("#b0a48e"), 0.05)), .rough = MAYBE(NUM(r + 0.04)), .mask = MAYBE(BY(STEPS(fade,
            0.50 - 0.30 * wear, 1.30 - 0.30 * wear), (0.15 + 0.75 * wear) * least(wear * 4., 1.))));
    }
    // Sweat and dust, and what gathers in the folds.
    PUSH(m, v, STAIN(made_hex("#8c7a60"), TIMES(BY(STEPS(PLUS(PLUS(CLOUD(0.13, 0.62, 0.5, 99), BY(low, 0.25)), off(fuzz, 0.35)), 0.70 - 0.22 * dirt,
        1.08 - 0.2 * dirt), 0.65 * dirt), HANDLED)));
    // Dried sweat: darker cloth to an uneven line, and along that a pale tide of salt.
    if (dirt > 0.05) {
        double much = least(dirt * 2.2, 1.);
        RField wet = PLUS(PLUS(MARKED("sweat"), off(CLOUD(0.045, 0.6, 0.35, 103), 0.5)), off(fuzz, 0.06));
        RField on_ = STEPS(MARKED("sweat"), 0.02, 0.12);
        PUSH(m, v, STAIN(d3(0.66, 0.61, 0.52), BY(TIMES(STEPS(wet, 0.40, 0.56), on_), 0.8 * much)));
        PUSH(m, v, coat(m, made_to(c, made_hex("#c9bfa9"), 0.55), 0.95, 0., BY(TIMES(TIMES(STEPS(wet, 0.36, 0.41), STEPS(wet, 0.47, 0.42)), on_),
            0.32 * much)));
    }
    PUSH(m, v, coat(m, made_hex("#2c241a"), 0.95, 0., BY(STEPS(PLUS(PLUS(low, off(CLOUD(0.03, 0.68, 0.3, 72), 0.8)), off(thread, -0.4)), 0.45, 1.1),
        (0.15 + 0.6 * dirt) * least(dirt * 8., 1.))));
    // What is worn trails near the ground: road dust from its hem up, thick there and gone at the knee, in uneven tongues, and a dark damp edge.
    RField rise = PLUS(PLUS(AXIS(2), off(CLOUD(0.05, 0.72, 0.4, 97), 0.22)), off(fuzz, 0.10));
    RField ground = BY(SEWN(SEWN_KIND_HEM, SEWN_IS_CLOTH), least(dirt * 6., 1.));
    PUSH(m, v, coat(m, made_hex("#8a7a61"), 0.96, 0., BY(TIMES(STEPS(rise, 0.50, 0.06), ground), 0.10 + 0.42 * dirt)));
    PUSH(m, v, STAIN(made_hex("#4a3d2e"), BY(TIMES(TIMES(STEPS(rise, 0.27, 0.08), HANDLED), ground), 0.20 + 0.60 * dirt)));
    join(m, &v, mats_sewn(m, &work, d3(0.42, 0.42, 0.44)));
    return v;
}
#undef bunch
#undef gap
#undef kind
#undef slub
#undef off
#undef tones
#undef bunch
#undef gap

static RLayers leather(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#5b3a24");
    D3 hide = made_hex("#b98d5e");
    double r = ROUGH(0.46);
    const MatsSewn work = {.thread = made_to(shade(c, 1.7, 0.1), made_hex("#b79c74"), 0.45), .thick = 0.0011, .length = 0.0036, .gap = 0.0011,
        .wide = 0.0008, .seams = {0.003}, .n = 1, .second = 0., .pucker = 0.0005, .size = 0.022, .pale = made_to(shade(c, 2.0, 0.08), hide, 0.3),
        .paled = 0.7 * wear};
    RField grain = STEPS(FINE(PATTERN(OF(PATTERN_KIND_CRACKS, 0.0015, 81), p_.warp = 0.22;)), 0.0, 0.42);
    // Its own pebbles: cells of two to four millimetres with a fold round each, flat where the hide lay over a bone and deep on the belly.
    RField cell = STEPS(FINE(PATTERN(OF(PATTERN_KIND_CRACKS, 0.0034, 79), p_.warp = 0.30;)), 0.0, 0.34);
    RField belly = PLUS(BY(STEPS(CLOUD(0.10, 0.55, 0.4, 78), 0.30, 0.66), 0.8), NUM(0.2));
    RField low = PLUS(PLUS(BY(STEPS(TURNED(AO(0.03)), 0.1, 0.8), 0.5), BY(CAVITY(0.008), 0.7)), BY(MARKED("low"), 0.4));
    // What stands out broadly is what hands and other things touch. On a garment a sharp bend is a fold, and nothing wore it.
    RField edge = MOST(TIMES(EDGE(0.007), LOOSE), BY(MARKED("edge"), 0.8));
    RField out = MOST(TIMES(EDGE(0.030), HANDLED), MARKED("use"));
    // Where it bends: soft valleys side by side, and small wrinkles between.
#define line(size_, st_, octaves_, k) made_noise(PATTERN(OF(PATTERN_KIND_RIDGE, (size_), k), p_.octaves = octaves_; p_.rough = 0.45; p_.warp = 0.45; \
    p_.stretch = st_; p_.laid = LIE_PIECE;))
    // It creases in the hollow of a bend and beside it, and hardly on an open face.
    RField bent = UPTO(PLUS(BY(CAVITY(0.030), 0.9), BY(EDGE(0.045), 0.35)), 1.);
    RField bend = PLUS(PLUS(BY(CLOUD(0.085, 0.45, 0.3, 84), 0.72), BY(bent, 0.34)), BY(out, 0.06));
    RField crease = TIMES(STEPS(line(0.017, d3(3.2, 0.8, 1.), 3, 93), 0.70, 1.0), STEPS(bend, 0.58 - 0.10 * age, 0.84 - 0.10 * age));
    RField wrinkle = TIMES(STEPS(line(0.0052, d3(2.6, 0.8, 1.), 3, 83), 0.60, 1.0), STEPS(bend, 0.62 - 0.14 * age, 0.84 - 0.14 * age));
    RField ragged = PLUS(BY(PLUS(CLOUD(0.030, 0.7, 0.3, 71), NUM(-0.5)), 0.9), BY(PLUS(CLOUD(0.0036, 0.74, 0., 72), NUM(-0.5)), 0.7));
    RField dye = PLUS(PLUS(PLUS(CLOUD(0.12, 0.55, 0.5, 95), BY(out, -0.12)), BY(low, 0.15)), BY(PLUS(CLOUD(0.006, 0.72, 0., 12), NUM(-0.5)), 0.16));
    RLayers v = {0};
    PUSH(m, v, ON("leather", .color = RAMP(SUM({CLOUD(0.16, 0.5, 0.5, 85), 0.7}, {CLOUD(0.007, 0.72, 0., 90), 0.3}, {grain, 0.12}), shade(c, 0.55,
        0.), shade(c, 0.82, 0.), c, made_to(shade(c, 1.35, 0.), hide, 0.06)), .rough = MAYBE(PLUS(PLUS(BY(CLOUD(0.05, 0.55, 0.3, 86), 0.20),
        BY(CLOUD(0.004, 0.7, 0., 88), 0.10)), NUM(r - 0.15))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(PLUS(PLUS(BY(grain, 1.2e-4),
        BY(TIMES(cell, belly), 1.9e-4)), BY(PLAIN(PATTERN_KIND_SMOOTH, 0.022, 87), 5e-4)), BY(crease, -3.4e-4)), BY(wrinkle, -1.5e-4)))));
    // Wax and dirt stay in the folds between the pebbles.
    ADD(v, .color = ONE(d3(0.60, 0.55, 0.50)), .rough = MAYBE(NUM(r + 0.16)), .mask = MAYBE(BY(TIMES(TURNED(cell), belly), 0.8)), .multiply = true);
    // Dye and grease went in unevenly.
    ADD(v, .color = ONE(shade(c, 0.36, 0.)), .rough = MAYBE(NUM(r - 0.08)), .mask = MAYBE(BY(STEPS(dye, 0.44, 0.80), 0.25 + 0.6 * age)));
    // Dry and pale with the years, but not where grease is.
    ADD(v, .color = ONE(shade(c, 1.5, 0.2)), .rough = MAYBE(NUM(r + 0.18)), .mask = MAYBE(BY(STEPS(CLOUD(0.10, 0.55, 0.4, 97), 0.52, 0.90), 0.45 *
        age)));
    // What is handled turns lighter and shines.
    ADD(v, .color = ONE(made_to(shade(c, 1.5, 0.), hide, 0.10)), .rough = MAYBE(NUM(r - 0.15)), .mask = MAYBE(BY(TIMES(STEPS(PLUS(PLUS(PLUS(BY(out,
        0.8), CLOUD(0.10, 0.5, 0.4, 96)), NUM(-0.5)), BY(ragged, 0.25)), 0.10, 0.60), HANDLED), 0.15 + 0.6 * wear)));
    ADD(v, .color = ONE(shade(c, 0.25, 0.)), .rough = MAYBE(NUM(r + 0.1)), .mask = MAYBE(UPTO(PLUS(BY(crease, 0.35), BY(wrinkle, 0.45)), 1.)));
    // Edges are burnished dark first, and then rubbed through.
    ADD(v, .color = ONE(shade(c, 0.38, 0.)), .rough = MAYBE(NUM(r - 0.16)), .mask = MAYBE(BY(STEPS(edge, 0.10, 0.5), 0.65)));
    // Beside a crease its lip is pressed smooth and shines.
    RField lip = TIMES(CURVE(line(0.017, d3(3.2, 0.8, 1.), 3, 93), {0.30, 0.}, {0.52, 1.}, {0.64, 1.}, {0.76, 0.}), STEPS(CLOUD(0.085, 0.45, 0.3,
        84), 0.40, 0.70));
    ADD(v, .color = ONE(shade(c, 0.86, 0.)), .rough = MAYBE(NUM(r - 0.14)), .mask = MAYBE(BY(TIMES(lip, UPTO(PLUS(BY(CAVITY(0.030), 0.9),
        BY(EDGE(0.045), 0.35)), 1.)), 0.7)));
    if (wear > 0.) {
        // A hand's breadth of an edge is rubbed and the next is not, and the dye goes by degrees: pale hide shows only in the midst of what is rubbed most.
        RField rub = PLUS(PLUS(PLUS(BY(TIMES(edge, PLUS(BY(LENGTHS(85), 0.72), NUM(0.28))), 0.66 + 0.45 * wear), BY(out, 0.20)), BY(crease, 0.10)), ragged);
        double k = least(wear * 3., 1.);
        ADD(v, .color = RAMP(CLOUD(0.0030, 0.74, 0., 98), made_to(shade(c, 1.15, 0.), hide, 0.04), made_to(shade(c, 1.35, 0.), hide, 0.14), made_to(shade(c, 1.5, 0.), hide, 0.30)),
            .rough = MAYBE(NUM(r + 0.06)), .mask = MAYBE(BY(STEPS(rub, 0.72 - 0.42 * wear, 1.24 - 0.42 * wear), 0.85 * k)));
        ADD(v, .color = RAMP(CLOUD(0.0022, 0.74, 0., 94), made_to(c, hide, 0.30), made_to(c, hide, 0.62), made_to(c, hide, 0.85)),
            .rough = MAYBE(NUM(r + 0.16)), .mask = MAYBE(BY(STEPS(PLUS(rub, BY(PLUS(CLOUD(0.0060, 0.72, 0.2, 92), NUM(-0.5)), 0.5)), 1.16 - 0.52 * wear, 1.34 - 0.52 * wear), 0.8 * k)));
        ADD(v, .color = ONE(made_to(shade(c, 1.5, 0.1), hide, 0.25)), .rough = MAYBE(NUM(r + 0.20)), .height = MAYBE(NUM(-2e-5)),
            .mask = MAYBE(BY(TIMES(STEPS(SCRATCHES(0.026, 0.0006, 0.15 + 0.7 * wear, 89), 0., 0.7), STEPS(PLUS(CLOUD(0.06, 0.6, 0.3, 99), BY(out,
            0.25)), 0.48, 0.66)), 0.6 * k)));
    }
    PUSH(m, v, ON_IT("dirt", coat(m, shade(made_to(c, made_hex(DIRT), 0.5), 0.12, 0.3), 0.8, 0., BY(STEPS(PLUS(low, BY(PLUS(CLOUD(0.02, 0.68, 0.3,
        91), NUM(-0.5)), 0.7)), 0.25, 0.95), least((0.3 + 0.9 * dirt) * least(dirt * 8., 1.), 0.95)))));
    join(m, &v, mats_sewn(m, &work, d3(0.35, 0.32, 0.3)));
    return v;
}
#undef line

// Threads too fine to see: what shows is the shine, a little uneven along the warp, and what lies in the folds.
static RLayers silk_(Mem *m, const MatsLook *l, Text name) {
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    bool satin = recipe_is(name, "satin");
    D3 c = OWN(satin ? "#e9e4da" : "#d9d0bf");
    double r = ROUGH(satin ? 0.30 : 0.42);
#define along(x1_, z_, size_, k) made_noise(PATTERN(OF(PATTERN_KIND_FBM, (size_), k), p_.octaves = 3; p_.rough = 0.6; p_.stretch = d3((x1_), (x1_), (z_));))
    RField warp = along(1., 16., 0.0016, 192);
    RField slub = along(1., 26., 0.004, 195);
    double deep = satin ? 1.2e-5 : 3.5e-5;
    RLayers v = {0};
    PUSH(m, v, ON(satin ? "satin" : "silk", .color = ONE(c), .rough = MAYBE(BETWEEN(CLOUD(0.06, 0.6, 0.3, 197), r - 0.04, r + 0.05)),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(warp, deep), BY(slub, deep * 1.5)))));
    PUSH(m, v, STAIN(d3(0.93, 0.93, 0.94), BY(STEPS(warp, 0.6, 0.35), satin ? 0.35 : 0.7)));
    PUSH(m, v, STAIN(d3(0.88, 0.87, 0.85), BY(STEPS(slub, 0.66, 0.5), satin ? 0.12 : 0.45)));
    PUSH(m, v, STAIN(d3(0.80, 0.78, 0.74), BY(STEPS(CLOUD(0.2, 0.6, 0.6, 193), 0.45, 0.85), 0.5 * age)));
    PUSH(m, v, STAIN(made_hex("#a08a68"), BY(STEPS(CLOUD(0.14, 0.60, 0.4, 198), 0.80 - 0.25 * dirt, 1.05 - 0.2 * dirt), 0.6 * dirt)));
    ADD(v, .rough = MAYBE(NUM(r + 0.16)), .mask = MAYBE(BY(WORN(0.012, 0.02), 0.6 * wear)));
    PUSH(m, v, STAIN(made_hex("#8d8474"), BY(HIDDEN(0.03), 0.6)));
    // It creases sharp and keeps it.
    ADD(v, .height = MAYBE(BY(TIMES(STEPS(made_noise(PATTERN(OF(PATTERN_KIND_RIDGE, 0.045, 199), p_.octaves = 2; p_.rough = 0.5; p_.warp = 0.5;
        p_.stretch = d3(1.8, 1.8, 1.);)), 0.62, 1.0), PLUS(BY(MARKED("bend"), 0.8), NUM(0.2))), -2.2e-4)));
    join(m, &v, mats_sewn(m, &(MatsSewn){.thread = shade(c, 1.10, 0.), .thick = 0.0006, .length = 0.0017, .gap = 0.0007, .wide = 0.0004,
        .seams = {0.0018}, .n = 1, .second = 0., .pucker = 0.0006, .size = 0.006, .pale = shade(c, 1.3, 0.2), .paled = 0.2}, d3(0.60, 0.60, 0.62)));
    return v;
}
#undef along

/// Cotton woven narrow and thick, for a strap that has to bear.
static RLayers webbing(Mem *m, const MatsLook *l, Text name) {
    return cloth(m, LOOK(k_->weave = T("canvas"); k_->color = (RD3Opt){true, OWN("#7d7350")}; k_->scale = l->scale * 0.8;), name);
}

const MatsStuff mats_of_cloth[] = {{"cloth", cloth}, {"leather", leather}, {"silk", silk_}, {"satin", silk_}, {"webbing", webbing}, {NULL, NULL}};
