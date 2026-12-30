// Rubber and plastic in thin sheets, and what is drawn tight over a body: latex, vinyl, neoprene, spandex (new; no Rust had them). One body with no
// thread in it: what shows is its shine, what lies on that, and where it is pulled. How it is pulled is told by the shape (`taut`, and `pull`, which
// runs across the lines there: fig/taut.c); where nothing tells it there is none.
#include "mats/ready.h"

#define off(f_, by_) BY(PLUS(f_, NUM(-0.5)), (by_))
/// Across the pull, in metres, wandering a little: what lies along it is one number.
static RField across(Mem *m, const MatsLook *l, uint32_t k) { return PLUS(BY(MARKED("pull"), MATS_SPAN), off(CLOUD(0.05, 0.4, 0.2, k), 0.007)); }
/// Narrow crests so far apart, each of its own length.
static RField drawn(Mem *m, const MatsLook *l, double apart, uint32_t k) {
    return TIMES(POWER(WAVES(across(m, l, k), apart * l->scale), 3.), STEPS(CLOUD(0.026, 0.5, 0.3, k + 1), 0.40, 0.62));
}
/// How much it is pulled at a place: 0 away from where a body bends.
static RField pulled(Mem *m, const MatsLook *l, uint32_t k) { return STEPS(PLUS(MARKED("taut"), off(CLOUD(0.03, 0.55, 0.3, k), 0.35)), 0.18, 0.85); }

/// One edge laid over the other and glued or melted: a flat band beside each seam and round each hem, with an edge to feel and no thread.
static RLayers welded(Mem *m, D3 c, double wide_, double thick, double rough) {
    #define TO(k) SEWN(k, SEWN_IS_OFF)
    RLayers v = {0};
    RField lap = STEPS(TO(SEWN_KIND_SEAM), wide_ * 0.5 + 0.0003, wide_ * 0.5 - 0.0002), hem = MOST(STEPS(TO(SEWN_KIND_HEM), wide_ + 0.0003, wide_ - 0.0002), STEPS(TO(SEWN_KIND_EDGE), wide_ + 0.0003, wide_ - 0.0002));
    ADD(v, .height = MAYBE(BY(MOST(lap, hem), thick)));
    // What ran out beside it is thinner still and shines, and dirt stays along it.
    RField beside = MOST(CURVE(TO(SEWN_KIND_SEAM), {wide_ * 0.5, 0.}, {wide_ * 0.5 + 0.0005, 1.}, {wide_ * 0.5 + 0.0016, 0.}), MOST(CURVE(TO(SEWN_KIND_HEM), {wide_, 0.}, {wide_ + 0.0005, 1.}, {wide_ + 0.0016, 0.}),
        CURVE(TO(SEWN_KIND_EDGE), {wide_, 0.}, {wide_ + 0.0005, 1.}, {wide_ + 0.0016, 0.})));
    ADD(v, .color = ONE(shade(c, 0.72, 0.)), .rough = MAYBE(NUM(rough)), .mask = MAYBE(BY(beside, 0.6)));
    #undef TO
    return v;
}
/// What a gloss shows that a dull thing hides: hands, wiping, dust. `r`: how rough it is clean.
static RLayers marked_on(Mem *m, const MatsLook *l, double r) {
    double wear = within(l->wear, 0., 1.), dirt = within(l->dirt, 0., 1.);
    RLayers v = {0};
    RField wiped = made_noise(PATTERN(OF(PATTERN_KIND_STROKES, 0.07, 1011), p_.octaves = 3; p_.rough = 0.6;));
    ADD(v, .rough = MAYBE(NUM(r + 0.09)), .mask = MAYBE(BY(STEPS(PLUS(wiped, off(CLOUD(0.06, 0.6, 0.4, 1012), 0.8)), 0.56, 0.86), 0.25 + 0.6 * wear)));
    // Prints: a thumb wide and soft at their rims, a few together where it was held. They have no colour, only a duller shine.
    RField print = TIMES(TIMES(STEPS(HOLES(0.019, 0.22, 1013), 0.05, 0.75), STEPS(CLOUD(0.10, 0.5, 0.3, 1014), 0.52, 0.66)), BETWEEN(CLOUD(0.0022, 0.6, 0., 1020), 0.4, 1.3));
    ADD(v, .rough = MAYBE(NUM(r + 0.15)), .mask = MAYBE(BY(print, least(1.4 * wear, 0.85))));
    ADD(v, .rough = MAYBE(NUM(r + 0.24)), .mask = MAYBE(BY(SCRATCHES(0.03, 0.0003, 0.5 * wear, 1015), 0.5)));
    // Dust: a grey breath over what faces up, and single grains, thick here and hardly any there.
    RField lies = PLUS(BY(STEPS(UP, -0.2, 0.9), 0.85), NUM(0.15));
    PUSH(m, v, coat(m, made_hex("#a8a296"), 0.75, 0., BY(TIMES(STEPS(CLOUD(0.10, 0.66, 0.3, 1016), 0.42, 0.9), lies), 0.10 * dirt)));
    PUSH(m, v, coat(m, made_hex("#a8a398"), 0.8, 0., BY(TIMES(TIMES(STEPS(HOLES(0.0015, 0.04 + 0.16 * dirt, 1017), 0.35, 0.75), STEPS(CLOUD(0.05, 0.6, 0.3, 1021), 0.42, 0.72)), lies), least(1.0 * dirt, 0.7))));
    // What a cloth does not reach: a dull breath in corners, with no rim to it.
    PUSH(m, v, coat(m, made_hex("#6e675b"), 0.6, 0., BY(STEPS(PLUS(TURNED(AO(0.03)), BY(CAVITY(0.02), 0.4)), 0.35, 1.), 0.25 * dirt)));
    return v;
}

static RLayers latex_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double age = within(l->age, 0., 1.);
    Text kind = mats_kind_of(l, "latex", "polished");
    bool powder = recipe_is(kind, "powdered"), satin = recipe_is(kind, "satin");
    D3 c = OWN("#0f0f11");
    double r = ROUGH(powder ? 0.60 : satin ? 0.34 : 0.13);
    RField taut = pulled(m, l, 1001), fine = drawn(m, l, 0.0052, 1003), broad = drawn(m, l, 0.0135, 1005);
    RLayers v = {0};
    // Poured or dipped, it is not quite of one thickness: its shine wanders by a hair, over a hand's breadth and over a finger's.
    PUSH(m, v, ON(powder ? "plastic" : "glaze", .color = RAMP(CLOUD(0.15, 0.5, 0.4, 1007), shade(c, 0.93, 0.), c, shade(c, 1.06, 0.)), .rough = MAYBE(BETWEEN(CLOUD(0.05, 0.42, 0.4, 1008), r - 0.02, r + 0.04)), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(BY(CLOUD(0.05, 0.35, 0.2, 1009), 2.4e-4), BY(CLOUD(0.012, 0.4, 0., 1010), 1.6e-5)))));
    // Pulled it is thinner: paler, and fine lines run the way it is pulled.
    ADD(v, .color = ONE(made_lit(made_to(c, d3(0.6, 0.55, 0.5), 0.004), 1.15)), .height = MAYBE(PLUS(BY(broad, 2.2e-4), BY(fine, 5e-5))), .mask = MAYBE(taut));
    if (powder) {
        // Chalk or talc: an even breath of it over all, wiped thinner in strokes, thicker in corners, and lost where it is pulled.
        RField wiped = made_noise(PATTERN(OF(PATTERN_KIND_STROKES, 0.05, 1022), p_.octaves = 3; p_.rough = 0.6;));
        RField lies = SUM({CLOUD(0.07, 0.6, 0.3, 1018), 0.45}, {wiped, 0.40}, {CLOUD(0.004, 0.7, 0., 1023), 0.25}, {CAVITY(0.02), 0.35}, {taut, -0.20});
        ADD(v, .color = ONE(made_to(c, made_hex("#d9d6cf"), 0.22)), .rough = MAYBE(NUM(0.80)), .mask = MAYBE(BY(STEPS(lies, 0.20, 0.85), 0.55)));
    }
    else {
        // It blooms with the years: grey, in clouds, where nobody polished it.
        ADD(v, .color = ONE(made_to(c, made_hex("#8f8b84"), 0.10)), .rough = MAYBE(NUM(r + 0.30)), .mask = MAYBE(BY(STEPS(CLOUD(0.09, 0.68, 0.4, 1019), 0.62, 0.95), 0.7 * most(age - 0.3, 0.))));
        join(m, &v, marked_on(m, l, r));
    }
    join(m, &v, welded(m, c, 0.008, 3.2e-4, r));
    return v;
}

/// Plastic poured on cloth or rolled into a sheet: stiffer than rubber, so it creases, and a crease whitens and stays.
static RLayers vinyl_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.), age = within(l->age, 0., 1.);
    bool matt = recipe_is(mats_kind_of(l, "vinyl", "gloss"), "matt");
    D3 c = OWN("#141417");
    double r = ROUGH(matt ? 0.46 : 0.10);
    RField ridge = made_noise(PATTERN(OF(PATTERN_KIND_RIDGE, 0.034, 1031), p_.octaves = 2; p_.rough = 0.45; p_.warp = 0.4; p_.stretch = d3(2.2, 2.2, 1.);));
    RField bent = MOST(MOST(MARKED("bend"), pulled(m, l, 1032)), STEPS(CLOUD(0.13, 0.5, 0.3, 1033), 0.62, 0.95)), crease = TIMES(STEPS(ridge, 0.74, 1.), bent);
    RLayers v = {0};
    // Its skin has the smallest of waves, as paint from a roller.
    PUSH(m, v, ON(matt ? "plastic" : "glaze", .color = RAMP(CLOUD(0.12, 0.5, 0.4, 1034), shade(c, 0.95, 0.), c, shade(c, 1.05, 0.)), .rough = MAYBE(BETWEEN(CLOUD(0.05, 0.42, 0.4, 1035), r - 0.02, r + 0.04)), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(PLUS(BY(CLOUD(0.0065, 0.4, 0., 1036), 1.4e-5), BY(CLOUD(0.04, 0.4, 0.2, 1037), 1.8e-4)), BY(crease, -2.2e-4)))));
    ADD(v, .color = ONE(made_to(shade(c, 1.3, 0.1), made_hex("#b9b6b0"), 0.12)), .rough = MAYBE(NUM(r + 0.18)), .mask = MAYBE(BY(STEPS(crease, 0.35, 0.95), 0.25 + 0.6 * most(wear, age))));
    ADD(v, .height = MAYBE(BY(drawn(m, l, 0.0125, 1038), 1.4e-4)), .mask = MAYBE(pulled(m, l, 1032)));
    // Rubbed through along its edges.
    ADD(v, .color = ONE(made_to(shade(c, 1.5, 0.3), made_hex("#8d8a86"), 0.2)), .rough = MAYBE(NUM(0.6)), .mask = MAYBE(BY(WORN(0.004, 0.010), 0.5)));
    join(m, &v, marked_on(m, l, r));
    join(m, &v, welded(m, c, 0.010, 3.5e-4, r));
    return v;
}

/// Rubber foam, some millimetres thick: under a fine knit, or its own closed skin ("smooth"). It bends in few and round folds.
static RLayers neoprene_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.), dirt = within(l->dirt, 0., 1.), age = within(l->age, 0., 1.);
    bool smooth = recipe_is(mats_kind_of(l, "neoprene", "jersey"), "smooth");
    D3 c = OWN("#17181b");
    double r = ROUGH(smooth ? 0.38 : 0.80);
    RField taut = pulled(m, l, 1051), fold = drawn(m, l, 0.024, 1052);
    RLayers v = {0};
    PUSH(m, v, ON(smooth ? "rubber" : "knit", .color = RAMP(SUM({CLOUD(0.12, 0.55, 0.4, 1053), 0.6}, {CLOUD(0.005, 0.7, 0., 1054), smooth ? 0.1 : 0.4}), shade(c, 0.84, 0.), c, shade(c, 1.18, 0.02)),
        .rough = MAYBE(BETWEEN(CLOUD(0.04, 0.6, 0.4, 1055), r - 0.04, r + 0.06)), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(CLOUD(0.03, 0.4, 0.2, 1056), 3e-4), BY(CLOUD(0.0032, 0.5, 0., 1057), smooth ? 1.2e-5 : 3e-5)))));
    if (!smooth) AT(v, 0).grain = GRAIN_OF("knit", 0.3 * l->scale);
    ADD(v, .color = ONE(shade(c, 1.12, 0.)), .height = MAYBE(BY(fold, 5e-4)), .mask = MAYBE(taut));
    // Salt, sun and sand: paler, first where it is rubbed.
    ADD(v, .color = ONE(shade(c, 1.6, 0.35)), .rough = MAYBE(NUM(least(r + 0.12, 1.))), .mask = MAYBE(BY(STEPS(PLUS(CLOUD(0.07, 0.68, 0.4, 1058), BY(MARKED("use"), 0.3)), 0.55, 1.), 0.15 + 0.35 * most(age, wear))));
    PUSH(m, v, coat(m, made_hex("#9a927f"), 0.95, 0., BY(MOST(STEPS(PLUS(TURNED(AO(0.03)), BY(CAVITY(0.02), 0.4)), 0.35, 1.), BY(STEPS(CLOUD(0.12, 0.66, 0.3, 1059), 0.45, 1.), 0.5)), 0.30 * dirt)));
    if (smooth) join(m, &v, marked_on(m, LOOK(k_->dirt = l->dirt * 0.5;), r));
    // Glued edge to edge and sealed with a bead along it.
    RField seam = SEWN(SEWN_KIND_SEAM, SEWN_IS_OFF);
    ADD(v, .color = ONE(shade(c, 0.6, 0.)), .rough = MAYBE(NUM(0.30)), .height = MAYBE(BY(CURVE(seam, {0., 1.}, {0.0018, 0.8}, {0.003, 0.}), 4e-4)), .mask = MAYBE(STEPS(seam, 0.0032, 0.0028)));
    ADD(v, .height = MAYBE(BY(MOST(STEPS(SEWN(SEWN_KIND_HEM, SEWN_IS_OFF), 0.0105, 0.0095), STEPS(SEWN(SEWN_KIND_EDGE, SEWN_IS_OFF), 0.0105, 0.0095)), 5e-4)));
    return v;
}

/// A knit of springs too fine to see, with a soft long shine; where it is pulled its loops open: paler, and smoother.
static RLayers spandex_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.), dirt = within(l->dirt, 0., 1.);
    D3 c = OWN("#22305a");
    double r = ROUGH(0.44);
    RField taut = pulled(m, l, 1071);
    RLayers v = {0};
    PUSH(m, v, ON("knit", .color = RAMP(SUM({CLOUD(0.12, 0.5, 0.4, 1072), 0.6}, {CLOUD(0.0022, 0.7, 0., 1073), 0.2}), shade(c, 0.88, 0.), c, shade(c, 1.1, 0.02)), .rough = MAYBE(BETWEEN(CLOUD(0.05, 0.6, 0.4, 1074), r - 0.03, r + 0.05)),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(CLOUD(0.03, 0.35, 0.2, 1075), 1.5e-4), BY(CLOUD(0.0016, 0.6, 0., 1076), 8e-6)))));
    AT(v, 0).grain = GRAIN_OF("knit", 0.25 * l->scale);
    ADD(v, .color = ONE(made_to(shade(c, 1.45, 0.05), d3(0.7, 0.68, 0.66), 0.05)), .rough = MAYBE(NUM(r - 0.05)), .height = MAYBE(BY(drawn(m, l, 0.0085, 1077), 1.3e-4)), .mask = MAYBE(BY(taut, 0.8)));
    // Pilled and dulled where it rubs, dark where it was sweated in.
    ADD(v, .color = ONE(shade(c, 1.12, 0.25)), .rough = MAYBE(NUM(r + 0.25)), .mask = MAYBE(BY(TIMES(STEPS(CLOUD(0.004, 0.7, 0., 1078), 0.5, 0.8), PLUS(BY(MARKED("use"), 0.8), NUM(0.2))), 0.7 * wear)));
    PUSH(m, v, STAIN(d3(0.62, 0.61, 0.60), BY(STEPS(PLUS(MARKED("sweat"), off(CLOUD(0.045, 0.6, 0.35, 1079), 0.5)), 0.5, 0.7), 0.6 * dirt)));
    join(m, &v, mats_sewn(m, &(MatsSewn){.thread = shade(c, 1.15, 0.05), .thick = 0.0006, .length = 0.0020, .gap = 0.0006, .wide = 0.0004, .seams = {0.0018}, .n = 1, .second = 0.004, .pucker = 0.0004, .size = 0.007, .pale = shade(c, 1.3, 0.2), .paled = 0.1}, d3(0.6, 0.6, 0.62)));
    return v;
}

/// Thin cloth soaked through: it is dark and close to the skin, stands off it in small crooked folds, and water lies in what is low of it. (`damp=` on a
/// ready cloth is rain that came over it: patches, drops and runs.)
static RLayers wetcloth_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double dirt = within(l->dirt, 0., 1.);
    D3 dry = OWN("#7d838a"), c = shade(dry, 0.40, -0.12);
    double r = ROUGH(0.42);
    RField taut = pulled(m, l, 1091), fold = made_noise(PATTERN(OF(PATTERN_KIND_RIDGE, 0.075, 1092), p_.octaves = 2; p_.rough = 0.3; p_.warp = 0.25; p_.stretch = d3(1., 1., 3.2);));
    // Between its folds it lies on what is under it; the folds hold air and are paler.
    RField up = TIMES(POWER(STEPS(fold, 0.40, 1.02), 1.6), STEPS(CLOUD(0.11, 0.5, 0.3, 1093), 0.25, 0.75));
    RLayers v = {0};
    PUSH(m, v, ON("cotton", .color = RAMP(SUM({CLOUD(0.09, 0.5, 0.4, 1094), 0.7}, {CLOUD(0.0018, 0.7, 0., 1095), 0.25}), shade(c, 0.88, 0.), c, shade(c, 1.12, 0.)), .rough = MAYBE(BETWEEN(CLOUD(0.03, 0.55, 0.3, 1096), r - 0.06, r + 0.08)),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(up, 2.4e-3), BY(CLOUD(0.03, 0.35, 0.2, 1097), 2.5e-4)))));
    AT(v, 0).grain = GRAIN_OF("cotton", 0.7 * l->scale);
    ADD(v, .color = ONE(shade(c, 1.45, 0.)), .rough = MAYBE(NUM(r + 0.06)), .mask = MAYBE(BY(up, 0.6)));
    ADD(v, .height = MAYBE(BY(drawn(m, l, 0.014, 1098), 4e-4)), .mask = MAYBE(taut));
    // Water over the threads, where it runs together beside a fold.
    PUSH(m, v, ON("none", .level = 0.003, .mask = MAYBE(BY(TIMES(STEPS(fold, 0.55, 0.36), STEPS(CLOUD(0.05, 0.55, 0.3, 1099), 0.40, 0.62)), 0.6))));
    ADD(v, .rough = MAYBE(NUM(0.14)), .mask = MAYBE(BY(TIMES(STEPS(fold, 0.55, 0.36), STEPS(CLOUD(0.05, 0.55, 0.3, 1099), 0.40, 0.62)), 0.6)));
    ADD(v, .color = ONE(made_to(c, made_hex("#3a3226"), 0.4)), .mask = MAYBE(BY(STEPS(SEWN(SEWN_KIND_HEM, SEWN_IS_OFF), 0.05, 0.), 0.8 * dirt)));
    join(m, &v, mats_sewn(m, &(MatsSewn){.thread = shade(c, 1.2, 0.), .thick = 0.0006, .length = 0.0022, .gap = 0.0007, .wide = 0.0004, .seams = {0.0018}, .n = 1, .second = 0.004, .pucker = 0.0006, .size = 0.008, .pale = shade(c, 1.2, 0.), .paled = 0.1}, d3(0.5, 0.5, 0.5)));
    return v;
}
#undef off

const MatsStuff mats_of_film[] = {{"latex", latex_}, {"vinyl", vinyl_}, {"neoprene", neoprene_}, {"spandex", spandex_}, {"wetcloth", wetcloth_}, {NULL, NULL}};
