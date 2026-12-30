// Metals (src/tex/mats/metal.rs, and of mats.rs): worked, rubbed and worn all in one way, each with a skin of its own; and paint over any
// of them or over wood. What makes one read as metal is what breaks its shine: broad calm places and small crisp marks, little in between.
#include "mats/ready.h"

/// One metal, before anybody used it.
typedef struct {
    const char *tile;       // its fine tile; "brushed": by a machine, in lines all one way
    D3 color;
    double rough;
    D3 skin;                // its own dull skin, and how readily it comes: 0 never, 1 as on steel
    double by;
    double beaten;          // to its shape by hand: 0 to 1. What is marked `beaten` (plates of armour, helms) is so by itself
    double pits;            // spots eaten into it
    bool slow;              // its skin comes in by degrees from where nothing rubs it, and lies in no patches
} Kept;

static RLayers metal(Mem *m, const MatsLook *l, const Kept *kept) {
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    D3 c = kept->color;
    double r = ROUGH(kept->rough);
    // "machined" is so fine that only its tile can draw it: no line of it is painted.
    bool brushed = !strcmp(kept->tile, "brushed") || !strcmp(kept->tile, "machined");
    bool fine = !strcmp(kept->tile, "machined");
#define beaten() (kept->beaten >= 1. ? NUM(1.) : PLUS(BY(MARKED("beaten"), 1. - kept->beaten), NUM(kept->beaten)))
    // The hammer's flats, and hollows from blows that came later. A smith grinds the ridges between them off: what is
    // left are swells the light slides over, with no crease from one to the next.
    RField blow = POWER(made_noise(PATTERN(OF(PATTERN_KIND_CELLS, 0.028, 1), p_.warp = 0.18;)), 2.);
    RField dent = TIMES(STEPS(PLAIN(PATTERN_KIND_CELLS, 0.080, 4), 0.42, 0.), STEPS(PLUS(CLOUD(0.30, 0.5, 0.3, 17), BY(MARKED("struck"), 0.12)),
        0.50, 0.64));
    RField strokes = fine ? NUM(0.5) : brushed ? HAIR(0.0011, 55., 0.72, 0., 1) : made_noise(PATTERN(OF(PATTERN_KIND_STROKES, 0.085, 2),
        p_.octaves = 0; p_.rough = 0.6;));
    // It dulls where no cloth gets, out from the corners; on the open face it is a stain with an edge, as a drop leaves, here and there. A cloud of
    // it over all is a smear on the lens.
    RField film = PLUS(PLUS(SUM({CLOUD(0.10, 0.55, 0.4, 7), 0.55}, {strokes, brushed ? 0.42 : 0.05}, {CLOUD(0.006, 0.7, 0., 12), 0.22}), BY(LOW,
        0.62)), BY(EDGE(0.006), -0.4 * wear));
    RField skin = STEPS(film, 0.66 - 0.18 * age, 0.76 - 0.18 * age);
    if (kept->slow) skin = STEPS(PLUS(PLUS(PLUS(BY(LOW, 0.85), BY(PLUS(CLOUD(0.14, 0.45, 0.4, 7), NUM(-0.5)), 0.55)), BY(PLUS(CLOUD(0.009, 0.66, 0., 12), NUM(-0.5)), 0.10)),
        BY(MARKED("use"), -0.6 * wear)), 0.10 - 0.45 * age, 1.05 - 0.45 * age);
    double line = brushed ? 0.8 : 1.5;
    RField ground = HAIR(0.0010, 70., 0.74, 0., 47);
    RLayers v = {0};
    PUSH(m, v, ON(kept->tile, .color = RAMP(SUM({CLOUD(0.16, 0.5, 0.3, 3), 0.8}, {strokes, 0.2}), shade(c, 0.86, 0.), shade(c, 0.95, 0.), c, shade(c,
        1.05, 0.)), .rough = MAYBE(PLUS(PLUS(PLUS(PLUS(PLUS(BY(CLOUD(0.15, 0.40, 0.3, 5), 0.07), BY(strokes, brushed ? 0.12 : 0.05)),
        BY(CLOUD(0.0025, 0.7, 0., 19), 0.05)), BY(PART, 0.05)), BY(TIMES(TURNED(blow), beaten()), 0.03)), NUM(r - 0.13))), .metal = MAYBE(NUM(1.)),
        .height = MAYBE(PLUS(PLUS(PLUS(TIMES(PLUS(BY(PLAIN(PATTERN_KIND_SMOOTH, 0.034, 6), 1.05e-3), BY(PLAIN(PATTERN_KIND_SMOOTH, 0.016, 8),
        2.1e-4)), beaten()), BY(TIMES(dent, beaten()), -8e-4 * wear)), BY(PLAIN(PATTERN_KIND_SMOOTH, 0.06, 9), 3e-4)), BY(strokes, line * 8e-6)))));
    PUSH(m, v, STAIN(d3(0.84, 0.84, 0.85), BY(PART, 0.6)));
    PUSH(m, v, ON("tarnish", .color = RAMP(CLOUD(0.010, 0.66, 0.3, 11), shade(kept->skin, 0.66, 0.), kept->skin, made_to(kept->skin, c, 0.25)),
        .rough = MAYBE(PLUS(BY(strokes, brushed ? 0.16 : 0.08), NUM(r + (brushed ? 0.10 : 0.13)))), .metal = MAYBE(NUM(1.)),
        .mask = MAYBE(TIMES(BY(skin, least((0.25 + 0.9 * age) * kept->by, 0.95)), PLUS(BY(MARKED("ground"), -0.8), NUM(1.))))));
    // A blade is ground from end to end and oiled: lines all one way, no cloud in it.
    ADD(v, .color = RAMP(ground, shade(c, 0.90, 0.), c, shade(c, 1.05, 0.)), .rough = MAYBE(PLUS(PLUS(BY(ground, 0.12), BY(CLOUD(0.10, 0.5, 0.3, 48),
        0.05)), NUM(r - 0.10))), .height = MAYBE(BY(ground, 1.4e-5)), .mask = MAYBE(BY(MARKED("ground"), 0.85)));
    if (kept->pits > 0.) {
        // Eaten into it, in swarms. It is dark a little wider than it is dull: half metal and half dirt would shine brighter than either.
        // Swarms first: where there is none the spots are not worked out.
        // No finer than a picture of a whole figure can hold: finer ones come out as its squares.
        RField spots = CLOUD(0.0055, 0.55, 0.3, 14);
        RField swarm = BY(STEPS(PLUS(CLOUD(0.05, 0.72, 0.3, 15), BY(LOW, 0.25)), 0.81 - 0.16 * age, 0.90 - 0.16 * age), least((0.7 + age) *
            kept->pits, 1.));
        // Rust starts in them and bleeds out round the swarm, thinner and paler the farther it goes.
        // Whoever says how much rust there is gets no more of it here.
        double bleeds = least(least(0.25 * wear + 0.55 * dirt + age, 0.9), l->rust.is ? 1.5 * l->rust.v : 0.9) * kept->pits;
        // Brass and gold have none.
        if (bleeds > 0. && !fine && fabs(c.c[0] - c.c[2]) < 0.12) {
            RField round = STEPS(PLUS(PLUS(CLOUD(0.05, 0.72, 0.3, 15), BY(LOW, 0.25)), BY(PLUS(CLOUD(0.006, 0.72, 0.2, 68), NUM(-0.5)), 0.22)),
                0.70 - 0.16 * age, 0.88 - 0.16 * age);
            // Steel that is polished, as worn and dirty as it is with nothing said, has the stain and no more: rust with a body is on what nobody
            // looked after.
            double body = (double)(bleeds > 0.40);
            // The stain is a breath on the metal; only close round the swarm has it a body, and that is no metal at all: half of each would be
            // copper.
            ADD(v, .color = ONE(d3(0.50, 0.32, 0.20)), .mask = MAYBE(BY(STEPS(round, 0., 0.7), (body > 0. ? 0.50 : 0.80) * bleeds)), .multiply = true);
            // It begins where water stays and in the pits, as freckles that run together: a crust in the middle of a swarm, single specks round it, no patch
            // with one tone and a cut edge. Dark before it is dull: steel's own colour with no metal in it is a pale line round every spot.
            if (body > 0.) {
                RField place = PLUS(PLUS(PLUS(PLUS(CLOUD(0.05, 0.60, 0.3, 15), BY(LOW, 0.50)), BY(PLUS(CLOUD(0.0062, 0.70, 0.2, 68), NUM(-0.5)), 0.42)), BY(PLUS(CLOUD(0.0021, 0.72, 0., 70), NUM(-0.5)), 0.30)),
                    BY(EDGE(0.004), -0.10 * wear));
                double cut = 1.24 - 0.54 * bleeds;
                RField deep = STEPS(place, cut, cut + 0.30);
                ADD(v, .color = ONE(d3(0.42, 0.27, 0.17)), .mask = MAYBE(STEPS(place, cut - 0.10, cut - 0.01)), .multiply = true);
                ADD(v, .color = RAMP(PLUS(BY(deep, 0.75), BY(PLUS(CLOUD(0.0032, 0.74, 0., 69), NUM(-0.3)), 0.62)), made_hex("#7d4727"), made_hex("#5f351f"), made_hex("#432619"), made_hex("#2a1912"), made_hex("#1d120e")),
                    .rough = MAYBE(PLUS(BY(CLOUD(0.0032, 0.74, 0., 69), 0.14), NUM(0.78))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(deep, 6e-5), BY(CLOUD(0.0021, 0.72, 0., 70), 3e-5))),
                    .mask = MAYBE(STEPS(place, cut, cut + 0.045)));
            }
        }
        ADD(v, .color = ONE(d3(0.030, 0.021, 0.016)), .mask = MAYBE(BY(TIMES(swarm, STEPS(spots, 0.54, 0.70)), 0.85)), .multiply = true);
        ADD(v, .color = ONE(made_hex("#2c201a")), .rough = MAYBE(NUM(0.88)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(-4e-5)),
            .mask = MAYBE(TIMES(STEPS(swarm, 0.5, 0.8), STEPS(spots, 0.62, 0.76))));
    }
    if (!fine && !brushed) {
        // Every wipe of a cloth leaves its hairlines, seen in the shine alone: lot over lot, each finer, none of them deep.
        double k = 0.30 + 0.70 * wear;
        ADD(v, .color = ONE(shade(c, 1.05, 0.)), .rough = MAYBE(NUM(r + 0.15)), .height = MAYBE(NUM(-4e-6)), .mask = MAYBE(BY(TIMES(SCRATCHES(0.110,
            0.00026, 0.55 * k, 61), PLUS(BY(STEPS(CLOUD(0.09, 0.55, 0.3, 64), 0.30, 0.62), 0.6), NUM(0.4))), 0.9)));
        ADD(v, .color = ONE(shade(c, 1.05, 0.)), .rough = MAYBE(NUM(r + 0.12)), .height = MAYBE(NUM(-4e-6)), .mask = MAYBE(BY(TIMES(SCRATCHES(0.046,
            0.00020, 0.80 * k, 62), PLUS(BY(STEPS(CLOUD(0.09, 0.55, 0.3, 65), 0.30, 0.62), 0.6), NUM(0.4))), 0.9)));
        ADD(v, .color = ONE(shade(c, 1.05, 0.)), .rough = MAYBE(NUM(r + 0.09)), .height = MAYBE(NUM(-4e-6)), .mask = MAYBE(BY(TIMES(SCRATCHES(0.019,
            0.00016, 0.95 * k, 63), PLUS(BY(STEPS(CLOUD(0.09, 0.55, 0.3, 66), 0.30, 0.62), 0.6), NUM(0.4))), 0.9)));
    }
    if (wear > 0. && !fine) {
        // Knocked against things: small dents with a soft lip, in company.
        RField knock = TIMES(made_noise(PATTERN(OF(PATTERN_KIND_SPOTS, 0.0115, 66), p_.share = 0.10 + 0.22 * wear; p_.warp = 0.25;)),
            STEPS(CLOUD(0.07, 0.6, 0.3, 67), 0.48, 0.66));
        ADD(v, .height = MAYBE(BY(knock, -1.5e-4 * wear)));
    }
    if (wear > 0.) {
        // Scratches come together where it was knocked, a few deep and most faint; strewn evenly they are a pattern.
        RField struck = STEPS(PLUS(CLOUD(0.05, 0.66, 0.3, 29), BY(MARKED("struck"), 0.16)), 0.36, 0.80);
        ADD(v, .color = ONE(shade(c, 1.10, 0.05)), .rough = MAYBE(NUM(r + 0.08)), .metal = MAYBE(NUM(1.)), .height = MAYBE(NUM(-3e-5)),
            .mask = MAYBE(BY(MOST(TIMES(STEPS(SCRATCHES(0.085, 0.0006, 0.08 + 0.5 * wear, 21), 0., 0.7), struck), BY(TIMES(STEPS(SCRATCHES(0.039,
            0.0004, 0.10 + 0.5 * wear, 31), 0., 0.8), STEPS(CLOUD(0.08, 0.6, 0.3, 33), 0.46, 0.80)), 0.8)), 0.9)));
        ADD(v, .color = ONE(shade(c, 1.06, 0.05)), .rough = MAYBE(NUM(r + 0.10)), .height = MAYBE(NUM(-1.5e-5)), .mask = MAYBE(TIMES(SCRATCHES(0.022,
            0.0003, 0.15 + 0.7 * wear, 22), PLUS(BY(struck, 0.6), NUM(0.2)))));
        PUSH(m, v, ON_IT("polished", coat(m, shade(c, 1.07, 0.02), most(r - 0.13, 0.12), 1., MOST(BY(RUBBED(0.0011, 34), 0.92),
            BY(STEPS(MARKED("use"), 0.25, 0.9), 0.75 * wear)))));
    }
    // Oil and soot that stay where no rag gets.
    PUSH(m, v, ON_IT("dirt", coat(m, made_hex("#231c13"), 0.66, 0.15, BY(STEPS(PLUS(LOW, BY(PLUS(CLOUD(0.03, 0.66, 0.3, 23), NUM(-0.5)), 0.7)), 0.50,
        0.84), least((0.35 + 0.9 * dirt) * least(dirt * 8., 1.), 0.95)))));
    if (l->heat > 0.) {
        // Straw, bronze, purple, blue, then pale again, as the steel ran hotter.
        RField hot = STEPS(PLUS(CLOUD(0.16, 0.5, 0.5, 16), NUM(l->heat - 0.72)), -0.05, 0.75);
        put_in(m, &v, 2, LAYER(.color = RAMP(hot, c, made_hex("#c9a86a"), made_hex("#a8703f"), made_hex("#6d3f5e"), made_hex("#38508c"),
            made_hex("#7396a8"), made_hex("#8d8f8f")), .rough = MAYBE(NUM(r + 0.05)), .mask = MAYBE(BY(STEPS(hot, 0.06, 0.3), 0.85))));
    }
    return v;
}
#undef beaten

/// Rust: a brown film that bleeds out thin, orange powder at the rim of each patch, and inside it a dark
/// crust with a body of its own, pitted. It starts where water stays: corners, joints, low places; a little of it is only there.
static RLayers rust(Mem *m, const MatsLook *l, double by) {
    if (by <= 0.) {
        return (RLayers){0};
    }
    double cut = 0.92 - 0.50 * by;
    double shy = most(1. - 2.2 * by, 0.);
    RField wet = UPTO(PLUS(PLUS(BY(CAVITY(0.016), 0.5), BY(MARKED("low"), 0.3)), BY(STEPS(TURNED(AO(0.05)), 0.08, 0.7), 0.4)), 1.);
    RField place = PLUS(PLUS(PLUS(PLUS(PLUS(CLOUD(0.07, 0.70, 0.35, 31), BY(wet, 0.34 + 0.20 * shy)), NUM(-0.24 * shy)), BY(MARKED("struck"),
        -0.07)), BY(PLUS(CLOUD(0.0045, 0.74, 0., 32), NUM(-0.5)), 0.5)), BY(EDGE(0.004), 0.05));
    RField deep = STEPS(place, cut, cut + 0.24);
    RField tone = PLUS(SUM({deep, -0.5}, {CLOUD(0.0036, 0.76, 0.2, 33), 0.8}, {CLOUD(0.035, 0.62, 0.3, 36), 0.55}), NUM(-0.18 * shy));
    RLayers v = {0};
    ADD(v, .color = ONE(made_hex("#71563c")), .rough = MAYBE(NUM(0.62)), .metal = MAYBE(NUM(0.6)), .mask = MAYBE(BY(STEPS(place, cut - 0.20, cut +
        0.02), 0.75 - 0.25 * shy)), .multiply = true);
    PUSH(m, v, ON("rust", .color = RAMP(tone, made_hex("#1c120e"), made_hex("#33201a"), made_hex("#4b2b1e"), made_hex("#663b25"),
        made_hex("#875533")), .rough = MAYBE(BETWEEN(CLOUD(0.007, 0.7, 0., 37), 0.80, 0.97)), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(deep,
        2.4e-4), BY(CLOUD(0.0034, 0.74, 0., 34), 3.0e-4))), .mask = MAYBE(STEPS(place, cut, cut + 0.07)), .fill = 0.7));
    ADD(v, .color = ONE(made_hex("#170e0b")), .height = MAYBE(NUM(-2.0e-4)), .mask = MAYBE(BY(TIMES(STEPS(place, cut + 0.08, cut + 0.2),
        STEPS(HOLES(0.0036, 0.5, 35), 0.2, 0.7)), 0.65)));
    return v;
}

/// Copper's own rust: first a brown that is nearly black, and in the middle of that a dry green dust,
/// both lying where water sits, in the corners and under edges, and rubbed off what stands out.
static RLayers verdigris(Mem *m, const MatsLook *l, double by) {
    if (by <= 0.) {
        return (RLayers){0};
    }
    double cut = 1.0 - 0.46 * by;
    // A little of it is only where water stands: joints, corners, round studs. On an open face it needs years.
    double shy = within(1.15 - by, 0., 1.);
    RField joint = PLUS(PLUS(BY(CAVITY(0.012), 0.5), BY(MARKED("low"), 0.34)), BY(STEPS(TURNED(AO(0.05)), 0.06, 0.7), 0.45));
    RField wet = PLUS(PLUS(PLUS(UPTO(joint, 0.7), NUM(-0.24 * shy)), BY(STEPS(UP, 0., 1.), 0.06)), BY(EDGE(0.006), -0.5 * l->wear));
    RField place = PLUS(PLUS(PLUS(BY(CLOUD(0.08, 0.68, 0.2, 21), 1.1), NUM(-0.05)), wet), BY(PLUS(CLOUD(0.0045, 0.74, 0., 24), NUM(-0.5)), 0.6));
    // What the rain washed out of the joints, dried in runs below them.
    RField runs = TIMES(TIMES(STEPS(made_noise(PATTERN(OF(PATTERN_KIND_FBM, 0.016, 26), p_.octaves = 3; p_.rough = 0.6; p_.stretch = d3(1., 1.,
        9.);)), 0.46, 0.72), UPTO(PLUS(PLUS(BY(CAVITY(0.035), 0.8), BY(TURNED(AO(0.10)), 0.7)), BY(STEPS(CLOUD(0.16, 0.5, 0.3, 27), 0.55, 0.8),
        0.4)), 1.)), STEPS(UP, 0.9, 0.5));
    RField dust = SUM({CLOUD(0.0035, 0.74, 0., 22), 1.0}, {CLOUD(0.03, 0.6, 0.3, 25), 0.5}, {STEPS(place, cut, cut + 0.4), 0.35});
    RLayers v = {0};
    ADD(v, .color = ONE(made_hex("#5d4a38")), .rough = MAYBE(NUM(0.62)), .metal = MAYBE(NUM(0.6)), .mask = MAYBE(BY(STEPS(place, cut - 0.40, cut +
        0.02), 0.85)), .multiply = true);
    ADD(v, .color = ONE(made_hex("#5f6d5e")), .rough = MAYBE(NUM(0.78)), .metal = MAYBE(NUM(0.25)), .mask = MAYBE(BY(runs, least(0.75 * by, 0.6))));
    PUSH(m, v, ON("verdigris", .color = RAMP(dust, made_hex("#2b2f28"), made_hex("#454d42"), made_hex("#5e685b"), made_hex("#778171"),
        made_hex("#969d89")), .rough = MAYBE(NUM(0.9)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(CLOUD(0.003, 0.7, 0., 23), 1.6e-4)),
        .mask = MAYBE(BY(STEPS(place, cut, cut + 0.07), 0.92))));
    return v;
}

/// Steel by the way it was finished.
static RLayers steel(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    Text kind = mats_kind_of(l, "steel", "polished");
    bool gun = recipe_is(kind, "blued") || recipe_is(kind, "browned") || recipe_is(kind, "parkerized"), plain = recipe_is(kind, "polished"), black = recipe_is(kind, "black");
    D3 c = gun ? made_hex("#bcbcbd") : OWN("#bcbcbd");
    RLayers v = metal(m, l, &(Kept){.tile = gun ? "machined" : recipe_is(kind, "brushed") ? "brushed" : "polished", .color = c, .rough = 0.30, .skin = made_hex("#87827b"), .by = 1.,
        .beaten = recipe_is(kind, "plate") ? 1. : 0., .pits = plain ? 0.45 : 1.});
    // A skin made on the steel, no thicker than a breath: left as it came from the fire and oiled, or given to a gun against rust. How it goes
    // from its dark to its light, and how dull it is. It is bright only where it was rubbed or struck since.
    static const struct { const char *kind, *tones[4]; double dull; } SKIN[4] = {
        {"black", {"#34302e", "#454140", "#565250", "#6f675f"}, 0.42}, {"blued", {"#15181f", "#1c2029", "#262b36", "#5b5a5c"}, 0.24},
        {"browned", {"#291a14", "#38241b", "#4a3022", "#75655a"}, 0.38}, {"parkerized", {"#2f322f", "#3d403c", "#4a4d48", "#6e6f6a"}, 0.62},
    };
    int is = 0;
    while (is < 4 && !recipe_is(kind, SKIN[is].kind)) is++;
    if (is < 4) {
        double dull = SKIN[is].dull;
        size_t at = v.n;
        for (size_t i = v.n; i-- > 0;) {
            const RPaint *p = v.p[i].color;
            if (p && p->is == PAINT_ONE && p->one.c[0] == 0.030 && p->one.c[1] == 0.021 && p->one.c[2] == 0.016) { at = i + 2; break; }
        }
        // It goes from the sharp edges first, down to white steel in a line; where a hand carries the thing it thins over a palm's breadth, brown
        // and then grey; and where it was knocked, in a few small spots with a border. The open sides keep it whole.
        RField fine = BY(PLUS(CLOUD(0.0030, 0.70, 0., 28), NUM(-0.5)), 0.30);
        RField held = PLUS(PLUS(BY(MARKED("use"), 0.35 + 0.75 * l->wear), BY(PLUS(CLOUD(0.028, 0.60, 0.3, 27), NUM(-0.5)), 0.55)), fine);
        RField knocked = BY(TIMES(STEPS(PLUS(HOLES(0.0030, 0.10 + 0.25 * l->wear, 37), fine), 0.42, 0.62),
            STEPS(CLOUD(0.045, 0.55, 0.3, 38), 0.72 - 0.12 * l->wear, 0.78 - 0.12 * l->wear)), 0.85);
        RField bare = MOST(MOST(RUBBED(0.0013, 35), STEPS(held, 0.80, 1.05)), knocked);
        // Hair by hair, where cloth and a holster drew over it.
        RField drawn = BY(TIMES(MOST(SCRATCHES(0.045, 0.00022, 0.15 + 0.5 * l->wear, 39), SCRATCHES(0.021, 0.00016, 0.10 + 0.4 * l->wear, 40)),
            PLUS(BY(STEPS(CLOUD(0.07, 0.55, 0.3, 41), 0.48, 0.62), 0.7), BY(PROUD, 0.3))), 0.8);
        RField thin = MOST(STEPS(PLUS(BY(TIMES(TIMES(RIM(0.0035), PROUD), PLUS(BY(LENGTHS(35), 0.7), NUM(0.3))), 0.35 + 0.6 * l->wear), fine), 0.15, 0.75), STEPS(held, 0.35, 0.85));
        // The colour that was asked for is the skin's, and it stays as dark from place to place as it would be.
        D3 own = l->color.v, tones[4] = {shade(own, 0.75, 0.), own, shade(own, 1.3, 0.), made_to(shade(own, 1.9, 0.2), made_hex("#8a7f74"), 0.25)};
        if (!l->color.is || black) for (int i = 0; i < 4; i++) tones[i] = made_hex(SKIN[is].tones[i]);
        // The skin is as thin as light: what was ground under it is what one sees in it.
        put_in(m, &v, at, ON(gun ? "machined" : "tarnish", .color = made_ramp(m, SUM({CLOUD(0.12, 0.55, 0.4, 24), 0.8}, {CLOUD(0.012, 0.72, 0., 25), 0.35}), tones, 4),
            .rough = MAYBE(PLUS(BY(CLOUD(0.08, 0.6, 0.3, 26), 0.2), NUM(ROUGH(dull) - 0.1))), .metal = MAYBE(NUM(0.95)), .mask = MAYBE(TURNED(MOST(bare, drawn)))));
        // The brown of old steel, between the two.
        put_in(m, &v, at + 1, LAYER(.color = ONE(d3(1.55, 1.36, 1.20)), .rough = MAYBE(NUM(ROUGH(dull) + 0.04)), .mask = MAYBE(BY(thin, 0.75 * least(l->wear * 3., 1.))), .multiply = true));
    }
    join(m, &v, rust(m, l, OR(l->rust, 0.12 * within(l->age, 0., 1.))));
    return v;
}

// Riveted rings, four through each: the fine tile has them one by one, the picture only how they lie.
static RLayers mail_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#85837f");
    double r = ROUGH(0.34);
    RField rows = FINE(PATTERN(made_pattern(PATTERN_KIND_KNIT, 0.0072 * l->scale), p_.stretch = d3(1., 0.8, 1.);));
    RLayers v = {0};
    PUSH(m, v, ON("mail", .color = RAMP(SUM({CLOUD(0.12, 0.62, 0.3, 2), 0.6}, {CLOUD(0.012, 0.7, 0., 8), 0.4}), shade(c, 0.52, 0.), shade(c, 0.80,
        0.), c, shade(c, 1.18, 0.)), .rough = MAYBE(PLUS(SUM({CLOUD(0.09, 0.6, 0.3, 3), 0.22}), NUM(r - 0.11))), .metal = MAYBE(NUM(1.)),
        .height = MAYBE(PLUS(BY(rows, 7e-4), BY(CLOUD(0.06, 0.5, 0.3, 9), 9e-4)))));
    PUSH(m, v, STAIN(d3(0.18, 0.18, 0.18), BY(STEPS(rows, 0.5, 0.1), 0.8)));
    // Oil and old rust where nothing rubs them off, bright where it hangs and slides.
    ADD(v, .color = ONE(made_hex("#4a3222")), .rough = MAYBE(NUM(r + 0.3)), .metal = MAYBE(NUM(0.55)), .mask = MAYBE(BY(STEPS(PLUS(CLOUD(0.05, 0.66,
        0.5, 11), BY(CAVITY(0.02), 0.4)), 0.74 - 0.3 * OR(l->rust, 0.4 * age), 1.02 - 0.3 * OR(l->rust, 0.4 * age)), 0.6)));
    ADD(v, .color = ONE(shade(c, 1.35, 0.)), .rough = MAYBE(NUM(most(r - 0.08, 0.18))), .mask = MAYBE(BY(WORN(0.012, 0.03), 0.7)));
    ADD(v, .color = ONE(made_hex("#1f1a15")), .rough = MAYBE(NUM(0.8)), .metal = MAYBE(NUM(0.3)), .mask = MAYBE(BY(HIDDEN(0.03), 0.7)));
    // The rings that hang along its edge are rings already.
    PUSH(m, v, ON("polished", .color = ONE(shade(c, 1.05, 0.)), .rough = MAYBE(PLUS(BY(CLOUD(0.012, 0.7, 0., 9), 0.2), NUM(r - 0.14))),
        .metal = MAYBE(NUM(1.)), .mask = MAYBE(STEPS(MARKED("edge"), 0.4, 0.6)), .fill = 1.));
    return v;
}

// Those that cannot rust, each with what the air does to it instead: a grey breath on aluminium with a white powder in its corners, brown and then
// black in the hollows of silver, a grey so dull on lead that it is hardly a metal's; nothing on chrome.
bool mats_sound(Mem *m, const MatsLook *l, Text name, RLayers *out) {
    static const struct { const char *name, *tile, *skin; double by, beaten; const char *bloom, *hollow; } ALL[] = {
        {"aluminium", "brushed", "#b3b5b7", 0.6, 0., "#c3c4c2", NULL}, {"aluminum", "brushed", "#b3b5b7", 0.6, 0., "#c3c4c2", NULL}, {"titanium", "brushed", "#8f877d", 0.5, 0., NULL, NULL},
        {"silver", "polished", "#97836a", 0.9, 0., NULL, "#231d1a"}, {"chrome", "polished", "#a9abad", 0., 0., NULL, NULL}, {"tin", "polished", "#98958d", 0.9, 0.7, NULL, "#4a4843"},
        {"lead", "tarnish", "#6b6d6f", 1.2, 0.5, "#a3a4a1", NULL},
    };
    size_t i = 0;
    while (i < sizeof ALL / sizeof *ALL && !recipe_is(name, ALL[i].name)) i++;
    if (i == sizeof ALL / sizeof *ALL || !l->color.is) return false;
    double age = within(l->age, 0., 1.), dirt = within(l->dirt, 0., 1.);
    RLayers v = metal(m, l, &(Kept){.tile = ALL[i].tile, .color = l->color.v, .rough = 0.3, .skin = made_hex(ALL[i].skin), .by = ALL[i].by, .beaten = ALL[i].beaten, .slow = true});
    if (ALL[i].hollow) {
        // Black where no cloth gets, brown a little farther out.
        RField deep = PLUS(PLUS(LOW, BY(SUNK(0.006, 1.5e-4), 0.35)), BY(PLUS(CLOUD(0.012, 0.66, 0.3, 91), NUM(-0.5)), 0.45));
        PUSH(m, v, STAIN(d3(0.62, 0.50, 0.36), BY(STEPS(deep, 0.12, 0.70), 0.35 + 0.55 * age)));
        ADD(v, .color = ONE(made_hex(ALL[i].hollow)), .rough = MAYBE(NUM(0.55)), .metal = MAYBE(NUM(0.)), .mask = MAYBE(BY(STEPS(deep, 0.42, 0.95), least(0.30 + 0.45 * age + 0.35 * dirt, 0.95))));
    }
    if (ALL[i].bloom) {
        // A powder of its own salts, grain by grain, where water stood.
        RField stood = PLUS(PLUS(BY(LOW, 1.1), BY(PLUS(CLOUD(0.05, 0.6, 0.3, 92), NUM(-0.5)), 0.8)), BY(PLUS(CLOUD(0.0018, 0.72, 0., 93), NUM(-0.5)), 0.6));
        PUSH(m, v, ON("plaster", .color = ONE(made_hex(ALL[i].bloom)), .rough = MAYBE(NUM(0.88)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(2e-5)),
            .mask = MAYBE(BY(STEPS(stood, 0.62 - 0.40 * age, 1.15 - 0.40 * age), 0.6))));
    }
    join(m, out, v);
    if (l->damp > 0.) join(m, out, mats_wet(m, l, 0.));
    return true;
}

static RLayers brass_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double age = within(l->age, 0., 1.);
    RLayers v = metal(m, l, &(Kept){.tile = "polished", .color = OWN("#dcbf7e"), .rough = 0.32, .skin = made_hex("#6e5026"), .by = 1., .beaten = 0.,
        .pits = 0.4});
    join(m, &v, verdigris(m, l, OR(l->rust, 0.18 * age)));
    return v;
}

static RLayers bronze_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double age = within(l->age, 0., 1.);
    RLayers v = metal(m, l, &(Kept){.tile = "cast", .color = OWN("#a37f5a"), .rough = 0.38, .skin = made_hex("#574230"), .by = 1.3, .beaten = 0.,
        .pits = 0.4});
    join(m, &v, verdigris(m, l, OR(l->rust, 0.7 * age)));
    return v;
}

static RLayers gold_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#ffd68a");
    RLayers v = metal(m, l, &(Kept){.tile = "polished", .color = c, .rough = 0.24, .skin = made_hex("#a87c36"), .by = 0.4, .beaten = 0., .pits = 0.});
    // It never tarnishes; the copper in it does, and blooms red in broad soft places.
    put_in(m, &v, 1, LAYER(.color = ONE(made_to(c, made_hex("#b06a2c"), 0.45)), .mask = MAYBE(BY(STEPS(CLOUD(0.07, 0.62, 0.4, 19), 0.40, 0.80), 0.2 +
        0.6 * age))));
    return v;
}

static RLayers copper_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double age = within(l->age, 0., 1.);
    RLayers v = metal(m, l, &(Kept){.tile = "polished", .color = OWN("#e3a688"), .rough = 0.32, .skin = made_hex("#6a3524"), .by = 1.15,
        .beaten = 0., .pits = 0.3});
    join(m, &v, verdigris(m, l, OR(l->rust, 0.45 * age)));
    return v;
}

static RLayers iron_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#6c6a68");
    // Under the hammer: shallow flats that run into each other.
    RField hammered = made_noise(PATTERN(OF(PATTERN_KIND_CELLS, 0.017, 40), p_.warp = 0.3;));
    RField scale = CLOUD(0.028, 0.68, 0.5, 41);
    double r = ROUGH(0.55);
    RLayers v = {0};
    PUSH(m, v, ON("forged", .color = RAMP(SUM({scale, 0.5}, {CLOUD(0.004, 0.74, 0., 42), 0.5}, {CLOUD(0.18, 0.5, 0.3, 46), 0.4}), shade(c, 0.55, 0.),
        shade(c, 0.70, 0.), shade(c, 0.80, 0.), shade(c, 0.92, 0.03), shade(c, 1.08, 0.05)), .rough = MAYBE(PLUS(SUM({scale, -0.24}, {CLOUD(0.006,
        0.72, 0., 43), 0.22}), NUM(r - 0.5))), .metal = MAYBE(NUM(1.)), .height = MAYBE(PLUS(PLUS(BY(POWER(hammered, 2.), 5.5e-4), BY(CLOUD(0.0045,
        0.72, 0., 44), 1.6e-4)), BY(STEPS(scale, 0.5, 0.56), 6e-5)))));
    // Black scale from the fire that has not come off yet.
    ADD(v, .color = ONE(made_hex("#333235")), .rough = MAYBE(NUM(r - 0.08)), .metal = MAYBE(NUM(0.7)), .mask = MAYBE(BY(STEPS(CLOUD(0.06, 0.70, 0.3,
        47), 0.48, 0.80), 0.55)));
    // Handled: the high places polished.
    PUSH(m, v, ON_IT("polished", coat(m, shade(c, 1.35, 0.), r - 0.17, 1., BY(TIMES(RAISED(0.009, 1.6e-4), STEPS(CLOUD(0.02, 0.62, 0.2, 45), 0.3,
        0.6)), 0.75 * wear))));
    join(m, &v, rust(m, l, OR(l->rust, 0.28 * age + 0.1)));
    PUSH(m, v, ON_IT("polished", coat(m, made_to(shade(c, 1.5, 0.), made_hex("#9b9894"), 0.35), 0.36, 1., MOST(BY(RUBBED(0.0018, 51), 0.9),
        BY(STEPS(MARKED("use"), 0.3, 0.9), 0.7 * wear)))));
    PUSH(m, v, ON_IT("dirt", coat(m, made_hex("#17130f"), 0.88, 0.1, BY(HIDDEN(0.025), 0.85))));
    return v;
}

// Nothing but rust: a thing left in the rain for years.
static RLayers rust_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    RLayers v = {0};
    PUSH(m, v, ON("rust", .color = ONE(made_hex("#2a1a13")), .rough = MAYBE(NUM(0.9)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(CLOUD(0.03, 0.6,
        0.2, 48), 4e-4))));
    join(m, &v, rust(m, l, 1.4));
    // It comes off in flakes.
    PUSH(m, v, ON("rust", .color = RAMP(CLOUD(0.006, 0.72, 0., 49), made_hex("#2e1a14"), made_hex("#4a2a1d"), made_hex("#6b3f29")),
        .rough = MAYBE(NUM(0.92)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(4.5e-4)), .mask = MAYBE(BY(PATCHES(0.05, 0.35, 50), 0.8))));
    PUSH(m, v, STAIN(made_hex("#c98a55"), BY(STEPS(LONG(0.03, d3(1., 1., 7.), 0.6, 0.2, 58), 0.6, 0.85), 0.6)));
    PUSH(m, v, ON_IT("dirt", coat(m, made_hex("#17100c"), 0.95, 0., BY(HIDDEN(0.03), 0.8))));
    return v;
}

/// What shows where paint is gone; none for what is no material. Wood that lost its paint is dry and grey, never varnished; metal knocked bare
/// not long ago shines.
static RLayers under(Mem *m, const MatsLook *l, bool grown, double dirt, double age) {
    const MatsLook *look = grown
        ? LOOK(k_->kind.is = false; k_->color = (RD3Opt){true, made_hex("#86796a")}; k_->wear = 0.1; k_->dirt = 0.35 + 0.3 * dirt; k_->age = 0.38 + 0.3 * age; k_->rough = (RRealOpt){true, 0.90};)
        : LOOK(k_->kind.is = false; k_->color.is = false; k_->wear = 0.4; k_->dirt = 0.1; k_->age = least(l->age, 0.25); k_->rough = (RRealOpt){true, 0.27};);
    RLayers v = {0};
    (void)mats_paint(m, recipe_is(l->under, "paint") ? T("steel") : l->under, look, &v);         // aluminium and chrome are words of its own, not stuffs
    return v;
}

static RLayers paint_(Mem *m, const MatsLook *l, Text name) {
    (void)name;
    double wear = within(l->wear, 0., 1.);
    double dirt = within(l->dirt, 0., 1.);
    double age = within(l->age, 0., 1.);
    D3 c = OWN("#5b6b4a");
    bool grown = recipe_is(l->under, "wood") || recipe_is(l->under, "oak") || recipe_is(l->under, "pine") || recipe_is(l->under,
        "walnut") || recipe_is(l->under, "ash") || recipe_is(l->under, "mahogany") || recipe_is(l->under, "weathered") || recipe_is(l->under,
        "planks");
    // Knocked bare not long ago: what is under it shines.
    RLayers v = under(m, l, grown, dirt, age);
    if (!v.n) return v;
    // Gone at the edges and in chips with torn rims; its primer looks out all round them.
    double cut = 0.92 - 0.55 * wear;
    // Off wood it comes in flakes and splits along the grain, off anything else in chips as broad as long.
    RField rag = grown ? BY(PLUS(LAID(0.0075, 9., 0.70, 0.12, 51), NUM(-0.5)), 1.7) : BY(PLUS(CLOUD(0.02, 0.68, 0.4, 51), NUM(-0.5)), 1.3);
    // In the open a chip is small, one of a swarm where something struck; the broad ones begin at an edge.
    RField struck = STEPS(CLOUD(0.10, 0.55, 0.3, 53), 0.66 - 0.2 * wear, 0.76 - 0.2 * wear);
    RField near_ = UPTO(PLUS(TIMES(TIMES(EDGE(0.035), PLUS(BY(PROUD, 0.6), NUM(0.4))), PLUS(BY(LENGTHS(62), 1.1), NUM(0.5))), BY(MARKED("use"),
        0.7)), 1.);
    RField chips = grown ? TIMES(PLUS(STEPS(LAID(0.013, 5., 0.62, 0.25, 52), 0.52, 0.80), BY(PLUS(LAID(0.0024, 12., 0.7, 0., 69), NUM(-0.5)), 0.9)),
        UPTO(PLUS(BY(struck, 0.62), BY(near_, 0.80)), 1.)) : ({ RField torn = BY(PLUS(CLOUD(0.0040, 0.70, 0., 69), NUM(-0.5)), 0.9);
        TIMES(TIMES(STEPS(PLUS(HOLES(0.0048, 0.22, 52), torn), 0.35, 0.90), struck), PLUS(BY(PROUD, 0.4), NUM(0.6))); });
    // The coat goes first along the very edge, in a broken line a hair wide.
    RField line = PLUS(PLUS(BY(RIM(0.0012 + 0.0024 * wear), 0.9), BY(rag, 0.8)), NUM(0.02));
    RField gone = MOST(grown ? MOST(MOST(PLUS(PLUS(TIMES(TIMES(MOST(EDGE(0.005 + 0.008 * wear), BY(MARKED("edge"), 0.9)), PLUS(BY(PROUD, 0.5),
        NUM(0.5))), PLUS(BY(LENGTHS(62), 0.6), NUM(0.55))), rag), NUM(0.02)), line), BY(chips, cut + 0.12)) : ({
        RField bitten = PLUS(BY(PLUS(CLOUD(0.0065, 0.66, 0.35, 51), NUM(-0.5)), 1.5), BY(PLUS(CLOUD(0.0014, 0.7, 0., 61), NUM(-0.5)), 0.35));
        RField bites = PLUS(BY(TIMES(TIMES(MOST(RIM(0.0036), BY(EDGE(0.010), 0.95)), PROUD), LENGTHS(62)), 1.05), TIMES(bitten,
        STEPS(MOST(RIM(0.0036), EDGE(0.010)), 0., 0.5))); RField hair = PLUS(BY(TIMES(RIM(0.0008 + 0.0010 * wear), PROUD), 1.1), BY(bitten, 0.45));
        RField palm = PLUS(BY(MARKED("use"), 0.45 + 0.35 * wear), BY(bitten, 0.35)); MOST(MOST(MOST(bites, hair), palm), BY(chips, cut + 0.12)); }),
        BY(MARKED("broken"), 1.2));
    double r = ROUGH(0.42);
    // Bare for long, it is dull and brown in its middle, and bright where it went last.
    if (recipe_is(l->under, "paint") || recipe_is(l->under, "steel") || recipe_is(l->under, "iron")) {
        ADD(v, .color = RAMP(CLOUD(0.004, 0.74, 0., 78), made_hex("#2b1c15"), made_hex("#4a2f21"), made_hex("#6d4830")), .rough = MAYBE(NUM(0.82)),
            .metal = MAYBE(NUM(0.15)), .mask = MAYBE(BY(STEPS(PLUS(CLOUD(0.016, 0.70, 0.3, 77), BY(STEPS(gone, cut + 0.02, cut + 0.35), 0.22)),
            0.70 - 0.30 * age, 0.86 - 0.30 * age), 0.85)));
    }
    // Red lead on what rusts.
    bool rusts = recipe_is(l->under, "paint") || recipe_is(l->under, "steel") || recipe_is(l->under, "iron") || recipe_is(l->under, "rust");
    PUSH(m, v, ON("plaster", .color = ONE(rusts ? made_to(shade(c, 0.7, 0.4), made_hex("#6b4236"), 0.82) : made_to(shade(c, 0.9, 0.7),
        made_hex("#8b7f74"), 0.6)), .rough = MAYBE(NUM(0.8)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(6e-5)),
        .mask = MAYBE(grown ? STEPS(PLUS(gone, BY(STEPS(CLOUD(0.022, 0.62, 0.3, 74), 0.40, 0.78), -0.30)), cut + 0.030, cut +
        0.005) : STEPS(PLUS(gone, BY(STEPS(CLOUD(0.016, 0.62, 0.3, 74), 0.44, 0.58), -0.35)), cut + 0.075 + 0.06 * wear, cut + 0.060 + 0.06 * wear)),
        .fill = 0.6));
    // Metal and plastic are sprayed; wood and walls get a brush, whose hairs show.
    bool sprayed = recipe_is(l->under, "paint") || recipe_is(l->under, "steel") || recipe_is(l->under, "iron") || recipe_is(l->under,
        "rust") || recipe_is(l->under, "brass") || recipe_is(l->under, "bronze") || recipe_is(l->under, "copper") || recipe_is(l->under,
        "gold") || recipe_is(l->under, "plastic");
    PUSH(m, v, ON(sprayed ? "sprayed" : "paint", .color = RAMPS((grown ? SUM({CLOUD(0.28, 0.6, 0.15, 54), 0.6}, {DRAWN(0.0032, 26., 0.72, 0.05, 59),
        0.40}) : SUM({CLOUD(0.28, 0.6, 0.15, 54), 0.7}, {CLOUD(0.02, 0.68, 0.2, 59), 0.35})), grown ? COLOURS(shade(c, 0.60, 0.05), shade(c, 0.88,
        0.02), c, shade(c, 1.10, 0.05), shade(c, 1.24, 0.12)) : COLOURS(shade(c, 0.86, 0.03), shade(c, 0.95, 0.01), c, shade(c, 1.05, 0.03), shade(c,
        1.12, 0.08))), .rough = MAYBE(PLUS(SUM({CLOUD(0.05, 0.65, 0.4, 55), 0.26}, {CLOUD(0.004, 0.6, 0., 60), 0.10}), NUM(r - 0.5))),
        .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(grown ? PLUS(NUM(1.3e-4), BY(DRAWN(0.0032, 26., 0.72, 0.05, 59), 7e-5)) : NUM(1.6e-4),
        BY(PLAIN(PATTERN_KIND_SMOOTH, 0.0022, 56), 9e-6)), BY(PLAIN(PATTERN_KIND_SMOOTH, 0.03, 65), 5e-5))), .mask = MAYBE(STEPS(gone, cut,
        cut - 0.02)), .fill = 0.9));
    // Wood moves under it, and it splits along the grain.
    if (grown) {
        RField split = TIMES(CURVE(DRAWN(0.0062, 22., 0.55, 0.06, 79), {0.478, 0.}, {0.496, 1.}, {0.504, 1.}, {0.522, 0.}), STEPS(LAID(0.05, 5., 0.5,
            0., 80), 0.60 - 0.22 * age, 0.72 - 0.22 * age));
        ADD(v, .color = ONE(made_to(shade(c, 0.16, 0.4), made_hex("#2a2018"), 0.5)), .rough = MAYBE(NUM(0.85)), .height = MAYBE(NUM(-2.0e-4)),
            .mask = MAYBE(BY(split, 0.35 + 0.6 * age)));
    }
    // Chalked by the sun on top; cracked where it is old.
    ADD(v, .color = ONE(made_to(shade(c, 1.45, 0.45), d3(0.6, 0.6, 0.6), 0.12)), .rough = MAYBE(NUM(0.78)), .mask = MAYBE(BY(TIMES(TIMES(STEPS(UP,
        -0.2, 1.), STEPS(CLOUD(0.07, 0.72, 0.1, 66), 0.4, 0.8)), STEPS(gone, cut, cut - 0.05)), 0.45 * age)));
    // What runs out of the bare places.
    if (recipe_is(l->under, "steel") || recipe_is(l->under, "iron") || recipe_is(l->under, "rust")) {
        PUSH(m, v, STAIN(made_hex("#a56a3c"), BY(TIMES(STEPS(gone, cut - 0.26, cut), STEPS(CLOUD(0.02, 0.68, 0.2, 67), 0.4, 0.75)), 0.75 * age)));
    }
    ADD(v, .color = ONE(shade(c, 1.5, 0.35)), .rough = MAYBE(NUM(0.7)), .mask = MAYBE(BY(SCRATCHES(0.035, 0.0004, 0.6 * wear, 57), 0.45)));
    PUSH(m, v, STAIN(made_hex("#7d6f5b"), BY(TIMES(TIMES(STEPS(LONG(0.011, d3(1., 1., 18.), 0.62, 0.08, 68), 0.52, 0.84), STEPS(CLOUD(0.26, 0.5, 0.3,
        70), 0.42, 0.72)), STEPS(UP, 0.6, 0.1)), 0.75 * dirt)));
    PUSH(m, v, ON_IT("dirt", coat(m, made_hex("#2c2620"), 0.88, 0., BY(HIDDEN(0.035), 0.85))));
    return v;
}

const MatsStuff mats_of_metal[] = {{"mail", mail_}, {"brass", brass_}, {"bronze", bronze_}, {"gold", gold_}, {"copper", copper_}, {"iron", iron_}, {"rust", rust_}, {"paint", paint_}, {"steel", steel}, {NULL, NULL}};
