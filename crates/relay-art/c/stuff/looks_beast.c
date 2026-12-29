#include "stuff/looks.h"
#include "stuff/made.h"

#define PLATE(c_, mask_) COAT(.color = ONE(c_), .mask = MAYBE(mask_))
#define SHADE(c_, mask_) COAT(.color = ONE(c_), .multiply = true, .mask = MAYBE(mask_))
#define FBM(size, s) noise(PATTERN_KIND_FBM, size, seed + (s))
#define HEX(c) made_hex(c)
#define KIND(word) recipe_is(o->r->kind, word)
static RField noise(RPatternKind kind, double size, uint32_t seed) { RPattern p = made_pattern(kind, size); p.seed = seed; return made_noise(p); }
static RField shaped(RPatternKind kind, double size, D3 by, uint32_t octaves, uint32_t seed) { RPattern p = made_pattern(kind, size); p.octaves = octaves; p.seed = seed; p.stretch = by; return made_noise(p); }
static RField cavity(double r) { return (RField){.is = FIELD_CAVITY, .cavity = r}; }

/// The colours of one: over the back, on the sides, under it, the legs, the feet, the face, its cheeks and chin, its brow and bridge, the tail's end,
/// the mane. `sock`: how far up the leg the foot's colour comes, by how far down the leg it starts; `saddle`: dark ends of the long hair over the back.
typedef struct { D3 back, side, belly, leg, foot, face, cheek, bridge, tip, mane, ink; double sock, saddle; const char *pattern; } Dress;
static const struct { const char *kind, *name, *c[10]; double sock, saddle; const char *pattern, *ink; } PELTS[] = {
#include "stuff/pelts.h"
};
enum { PELTS_MANY = sizeof PELTS / sizeof *PELTS };
const char *const looks_patterns[8] = {"plain", "stripes", "spots", "rosettes", "dapples", "patches", "brindle", "bands"};
const char *const looks_beast_marks[5] = {"star", "blaze", "socks", "mask", "ridge"};
static const struct { const char *kind, *names[8]; } COATS[] = {
    {"wolf", {"grey", "black", "white", "tan"}}, {"horse", {"bay", "chestnut", "black", "grey", "palomino", "dun", "white"}}, {"dog", {"fawn", "black", "brindle", "brown", "white"}},
    {"cat", {"tawny", "tiger", "leopard", "panther", "snow"}}, {"lion", {"tawny", "white"}}, {"boar", {"brown", "black", "red"}}, {"deer", {"red", "grey", "spotted", "white"}},
    {"bear", {"brown", "black", "grizzled", "white"}}, {"rat", {"brown", "black", "grey", "white"}}, {"raptor", {"green", "sand", "grey", "red"}},
    {"dragon", {"red", "green", "black", "blue", "gold", "white"}}, {"wyvern", {"red", "green", "black", "blue", "gold", "white"}},
    {"cow", {"pied", "brown", "red", "white", "black"}}, {"ox", {"dun", "brown", "black", "white"}}, {"sheep", {"white", "blackface", "brown"}}, {"ram", {"white", "brown"}}, {"goat", {"white", "brown", "black", "pied"}},
    {"pig", {"pink", "spotted", "black", "red"}}, {"rabbit", {"brown", "grey", "white", "black"}}, {"fox", {"red", "grey", "white", "silver"}}, {"elephant", {"grey", "dusty", "white"}}, {"camel", {"tan", "brown", "white"}},
    {"bactrian", {"brown", "tan"}}, {"crocodile", {"olive", "sand", "black", "white"}}, {"turtle", {"olive", "brown", "green"}}, {"frog", {"green", "brown", "red", "blue"}}, {"ape", {"black", "silver", "brown", "orange"}}, {NULL, {"brown"}}};
const char *const *looks_coats(Text kind) {
    int i = 0;
    while (COATS[i].kind && !recipe_is(kind, COATS[i].kind)) i++;
    return COATS[i].names;
}

// ------------------------------------------------------------------ what colours it has

/// Of one colour: darker over the back, paler under the belly, as nearly every animal is.
static Dress dress_from(D3 c) {
    D3 pale = made_to(c, d3(0.80, 0.74, 0.64), 0.45);
    return (Dress){.back = made_dim(c, 0.62), .side = c, .belly = pale, .leg = made_dim(c, 0.85), .foot = made_dim(c, 0.55), .face = made_dim(c, 0.9), .cheek = pale, .bridge = made_dim(c, 0.55),
        .tip = made_dim(c, 0.35), .mane = made_dim(c, 0.4), .ink = made_dim(c, 0.16), .sock = 1.6, .saddle = 0.35, .pattern = "plain"};
}
static Dress dress_of(Text kind, Text name) {
    for (int i = 0; i < PELTS_MANY; i++) {
        if (!recipe_is(kind, PELTS[i].kind) || !recipe_is(name, PELTS[i].name)) continue;
        D3 c[10];
        for (int k = 0; k < 10; k++) c[k] = HEX(PELTS[i].c[k]);
        return (Dress){.back = c[0], .side = c[1], .belly = c[2], .leg = c[3], .foot = c[4], .face = c[5], .cheek = c[6], .bridge = c[7], .tip = c[8], .mane = c[9],
            .ink = PELTS[i].ink ? HEX(PELTS[i].ink) : made_dim(c[0], 0.3), .sock = PELTS[i].sock, .saddle = PELTS[i].saddle, .pattern = PELTS[i].pattern};
    }
    return dress_from(HEX("#6d4a2e"));
}
/// The two dyes in hair are a black and a red one: a grey made of them leans to brown, never to blue or mauve. A grey asked for
/// is that grey, as light as it was; a colour that was meant as one stays.
static D3 hairy(D3 c) {
    double hi = most(most(c.c[0], c.c[1]), c.c[2]), lo = least(least(c.c[0], c.c[1]), c.c[2]), l = made_luma(c);
    if (l <= 0. || c.c[2] < 0.82 * c.c[1]) return c;
    double grey = 1. - within(((hi - lo) / hi - 0.22) / 0.18, 0., 1.);
    // White hair has none of either.
    return made_to(c, d3(1.14 * l, 0.985 * l, 0.78 * l), grey * (1. - 0.75 * l));
}
/// A grey as hair has it. What colours hair is brown, so none is grey with less green in it than red and blue: a picker's
/// grey that is a little so (#81777a) is a lilac beast, more so where light goes from hair to hair. A colour that is
/// meant, a lilac or a pink one, stays as it is.
static D3 as_hair(D3 c) {
    double hi = 1e-4, lo = 1.;
    for (int k = 0; k < 3; k++) { hi = most(hi, c.c[k]); lo = least(lo, c.c[k]); }
    if (c.c[2] <= c.c[1] || c.c[0] < c.c[1]) return c;
    double gray = within((lo / hi - 0.72) / 0.14, 0., 1.);
    return d3(c.c[0], c.c[1] + most((c.c[0] + c.c[2]) / 2. - c.c[1], 0.) * gray, c.c[2] - within(c.c[2] - c.c[1], 0., 0.06) * gray);
}
static double seen(D3 c) { return 0.30 * c.c[0] + 0.59 * c.c[1] + 0.11 * c.c[2]; }
/// A kind's colour `x`, as pale and as dark as it lies beside its sides, in the colour `c`.
static D3 in_dye(D3 x, D3 side, D3 c) {
    double r = seen(x) / most(seen(side), 1e-4);
    // Paler goes toward white and never past it, and is less coloured.
    if (r <= 1.) { D3 out; for (int i = 0; i < 3; i++) out.c[i] = c.c[i] * (r * 0.75 + 0.25 * x.c[i] / most(side.c[i], 1e-4)); return out; }
    double up = within((seen(x) - seen(side)) / most(0.92 - seen(side), 0.05), 0., 1.);
    return made_to(c, d3(0.80, 0.76, 0.69), 0.92 * pow(up, 0.75));
}
/// A wolf's legs and the back of its nose are tan, whatever grey it is.
static D3 warm(D3 x, bool wolf, double t) { double l = seen(x); return wolf ? made_to(x, d3(1.26 * l, 0.955 * l, 0.62 * l), t) : x; }
static Dress dress_dyed(Text kind, D3 c) {
    // Those whose markings are what they are known by; any other is darker above and paler below, as most are.
    const bool wolf = recipe_is(kind, "wolf");
    if (!wolf && !recipe_is(kind, "bear") && !recipe_is(kind, "lion") && !recipe_is(kind, "deer") && !recipe_is(kind, "boar")) return dress_from(c);
    Dress k = dress_of(kind, recipe_words(looks_coats(kind)[0])), d = k;
#define DYED(x) in_dye(x, k.side, c)
    d.back = DYED(k.back); d.side = c; d.belly = DYED(k.belly); d.leg = warm(DYED(k.leg), wolf, 0.70); d.foot = warm(DYED(k.foot), wolf, 0.40); d.face = DYED(k.face);
    d.cheek = DYED(k.cheek); d.bridge = warm(DYED(k.bridge), wolf, 0.55); d.tip = DYED(k.tip); d.mane = DYED(k.mane); d.ink = DYED(k.ink);
    return d;
}

// ------------------------------------------------------------------ the coats

typedef struct { const LooksBeast *r; const LooksPelt *k; Dress c; double size, old; bool scaled, pawed, catty, wolf, bear, lion; uint32_t seed; RField over, down, far, face, high; Text pattern; } Own;
#define IS(what) pelt(o, PELT_IS_##what)
static RField pelt(const Own *o, RPeltIs is) { return (RField){.is = FIELD_PELT, .pelt = {.of = o->r->of, .is_ = is}}; }

static void face_of(Mem *m, const Own *o, RLayers *out) {
    const Dress c = o->c;
    const RField far = o->far, high = o->high, face = o->face;
    const bool wolf = o->wolf, bear = o->bear, lion = o->lion;
    const uint32_t seed = o->seed;
    // Its sides, the pale of cheek, lip and chin, the dark over the brow and down the bridge.
    PLATE(c.face, STEPS(IS(HEAD), 0.35, 0.95));
    PLATE(c.cheek, BY(TIMES(TIMES(STEPS(far, 0.06, 0.30), wolf ? STEPS(high, 0.075, -0.045) : STEPS(high, 0.04, -0.09)), face), bear ? 0.25 : lion ? 0.22 : 1.));
    PLATE(c.cheek, BY(TIMES(TIMES(STEPS(far, bear ? 0.52 : 0.74, 0.92), STEPS(high, bear ? 0.30 : lion ? 0.02 : 0.10, lion ? -0.07 : 0.0)), face), 0.8));
    PLATE(c.bridge, BY(TIMES(TIMES(TIMES(STEPS(far, 0.12, 0.30), STEPS(high, 0.08, 0.17)), STEPS(IS(OUT), 0.24, 0.10)), face), 0.8));
    const RField aside = IS(OUT);
    if ((wolf || KIND("dog")) && recipe_is(o->pattern, "plain")) {
        // A wolf's mask: white up the sides of its muzzle, a pale spot over each eye, a dark line from its corner to the ear.
        if (wolf) PLATE(c.cheek, BY(TIMES(TIMES(STEPS(far, 0.47, 0.66), STEPS(high, 0.085, 0.005)), face), 0.85));
        RField spot = TIMES(TIMES(STEPS(far, 0.385, 0.45), STEPS(far, 0.535, 0.47)), STEPS(high, 0.165, 0.200));
        PLATE(made_to(c.cheek, c.face, wolf ? 0.60 : 0.5), BY(TIMES(TIMES(spot, STEPS(aside, 0.035, 0.065)), STEPS(aside, 0.165, 0.125)), 0.36));
        // Dark down the forehead between the pale of brow and cheek, and round the ears' roots.
        if (wolf) PLATE(c.back, BY(TIMES(TIMES(TIMES(STEPS(far, 0.02, 0.16), STEPS(far, 0.50, 0.40)), STEPS(high, 0.10, 0.17)), PLUS(BY(STEPS(FBM(0.012 * o->size, 12), 0.25, 0.70), 0.6), NUM(0.4))), 0.80));
        // The ruff's hind edge is dark against the neck.
        if (wolf) PLATE(c.bridge, BY(TIMES(TIMES(TIMES(TIMES(STEPS(far, -0.20, -0.10), STEPS(far, 0.09, 0.0)), STEPS(high, -0.34, -0.22)), STEPS(high, 0.16, 0.04)), STEPS(aside, 0.16, 0.26)), 0.75));
        PLATE(c.bridge, BY(TIMES(TIMES(TIMES(TIMES(STEPS(far, 0.20, 0.30), STEPS(far, 0.47, 0.43)), STEPS(high, 0.045, 0.085)), STEPS(high, 0.165, 0.125)), STEPS(aside, 0.14, 0.18)), 0.55));
    }
    if (o->catty) {
        // Pale under its eyes and over their inner ends.
        RField under = TIMES(TIMES(TIMES(STEPS(far, 0.52, 0.60), STEPS(far, 0.76, 0.70)), STEPS(high, 0.005, 0.060)), STEPS(high, 0.135, 0.075));
        PLATE(made_to(c.cheek, c.face, 0.15), BY(TIMES(under, STEPS(aside, 0.07, 0.15)), 0.34));
        RField above = TIMES(TIMES(STEPS(far, 0.54, 0.60), STEPS(far, 0.72, 0.66)), STEPS(high, 0.180, 0.225));
        PLATE(made_to(c.cheek, c.face, 0.25), BY(TIMES(TIMES(above, STEPS(aside, 0.05, 0.11)), STEPS(aside, 0.23, 0.15)), 0.20));
        // Each whisker stands in a dark spot of its own, in rows along the pad.
        RField pad = TIMES(TIMES(TIMES(STEPS(far, 0.80, 0.85), STEPS(far, 0.965, 0.93)), STEPS(high, -0.150, -0.125)), STEPS(high, 0.015, -0.010));
        PLATE(made_dim(c.face, 0.22), BY(TIMES(STEPS(TIMES(WAVES(far, 0.032), WAVES(high, 0.030)), 0.62, 0.86), pad), 0.62));
    }
    // A fox's ears are black behind, and a dark line runs from its eye's corner to the lip.
    if (KIND("fox")) {
        PLATE(c.foot, BY(TIMES(TIMES(STEPS(high, 0.30, 0.38), STEPS(far, 0.36, 0.26)), STEPS(IS(EAR), 0.30, 0.10)), 0.92));
        PLATE(c.foot, BY(TIMES(TIMES(TIMES(STEPS(far, 0.52, 0.57), STEPS(far, 0.74, 0.66)), STEPS(high, -0.03, 0.01)), STEPS(high, 0.075, 0.045)), 0.45));
    }
    // Down the throat and the front of the chest it is pale as its cheeks are.
    if (wolf || KIND("fox")) {
        RField fore = TIMES(STEPS(IS(ALONG), 0.95, 0.70), STEPS(IS(HEAD), 0.95, 0.70));
        PLATE(made_to(c.cheek, c.belly, 0.35), BY(TIMES(TIMES(STEPS(o->over, 0.05, -0.45), fore), STEPS(o->down, 0.10, -0.20)), 0.80));
    }
}
/// A coat is of several hairs: pale wool under it, and longer ones over that whose bands are dark, or on a bear gold. Which one
/// a hair is, is its own; how many of each, goes by the place. A lock is a little darker or paler than the next.
static void hairs_of(Mem *m, const Own *o, RLayers *out) {
    const Dress c = o->c;
    const uint32_t seed = o->seed;
    const double size = o->size;
    D3 wool, guard;
    double shares[2];
    if (o->wolf) { wool = made_to(c.side, c.cheek, 0.62); guard = made_dim(c.ink, 1.1); shares[0] = 0.36; shares[1] = 0.30; }
    else if (o->bear) { wool = made_dim(c.side, 0.62); guard = made_to(c.side, HEX("#a87b4c"), 0.50); shares[0] = 0.30; shares[1] = 0.20; }
    else if (KIND("boar") || KIND("rat") || KIND("deer") || KIND("rabbit") || KIND("fox") || KIND("goat") || KIND("camel") || KIND("bactrian")) { wool = made_to(c.side, c.belly, 0.5); guard = made_dim(c.back, 0.6); shares[0] = 0.24; shares[1] = 0.22; }
    else return;
    RField deep = STEPS(IS(THICK), 0.006, 0.022);
#define ONE_IN(share, s) STEPS(FBM(0.0024 * size, s), 0.58 - 0.30 * share, 0.74 - 0.30 * share)
    PLATE(wool, TIMES(TIMES(ONE_IN(shares[0], 6), PLUS(BY(deep, 0.44), NUM(0.14))), STEPS(FBM(0.05 * size, 8), 0.25, 0.65)));
    PLATE(guard, TIMES(TIMES(ONE_IN(shares[1], 7), PLUS(BY(deep, 0.44), NUM(0.10))), STEPS(o->over, -0.75, 0.35)));
    SHADE(d3(0.60, 0.56, 0.53), BY(TIMES(STEPS(FBM(0.030 * size, 9), 0.52, 0.72), deep), 0.62));
    SHADE(d3(1.34, 1.31, 1.25), BY(TIMES(STEPS(FBM(0.034 * size, 10), 0.54, 0.74), deep), 0.70));
}
static void saddle_of(Mem *m, const Own *o, RLayers *out) {
    const Dress c = o->c;
    const uint32_t seed = o->seed;
    const double size = o->size, deep = fabs(c.saddle);
    const RField over = o->over;
    D3 ink = c.saddle > 0. ? c.ink : HEX(KIND("ape") || KIND("fox") || KIND("ox") ? "#a39e98" : "#a8957a");
    // Hair by hair: more of them are dark at their ends the nearer the back's middle, none half dark.
    // A wolf's cape lies on its back and shoulders alone and is even; it thins out down the ruff and the haunch.
    const bool cape = o->wolf;
    const double from = cape ? 0.10 : -0.05, full = cape ? 1.05 : 0.75, clouds = cape ? 0.22 : 0.45;
    RField head = cape ? STEPS(IS(HEAD), 0.62, 0.05) : STEPS(IS(HEAD), 0.95, 0.35), body = STEPS(IS(DOWN), cape ? 0.05 : -0.35, cape ? -0.95 : -0.8);
    RField much = BY(TIMES(TIMES(TIMES(STEPS(over, from, full), head), body), PLUS(BY(STEPS(FBM(0.07 * size, 3), 0.2, 0.7), clouds), NUM(1. - clouds))), deep);
    // So many of them are dark at a place, in a picture of any size; which ones is seen where a pixel is as fine as a hair,
    // and where it is not they are that share of dark: a threshold on hairs it cannot show would leave hard blotches.
    RField share = STEPS(LESS(PLUS(BY(LESS(FBM(0.030 * size, 5), NUM(0.5)), cape ? 0.16 : 0.35), BY(much, 1.75)), NUM(0.80)), -0.55, 0.95);
    RField which = BY(LESS(STEPS(FBM(0.0016 * size, 4), 0.36, 0.64), NUM(0.5)), 4.);
    PLATE(ink, PLUS(BY(PLUS(share, TIMES(TIMES(which, share), TURNED(share))), 0.72), BY(much, 0.24)));
    PLATE(ink, BY(TIMES(STEPS(IS(TAIL), 0.0, 0.3), STEPS(over, -0.2, 0.7)), deep * 0.6));
}
static RField warped(RPatternKind kind, double size, double warp, double share, uint32_t seed) { RPattern p = made_pattern(kind, size); p.warp = warp; p.share = share; p.seed = seed; return made_noise(p); }
static void pattern_of(Mem *m, const Own *o, RLayers *out) {
    const Dress c = o->c;
    const uint32_t seed = o->seed;
    const double size = o->size;
    const Text p = o->pattern;
    RField along = PLUS(IS(ALONG), BY(LESS(FBM(0.16 * size, 21), NUM(0.5)), 0.13)), bare = STEPS(IS(OVER), -0.85, -0.35);
    if (recipe_is(p, "stripes")) {
        PLATE(c.ink, TIMES(TIMES(STEPS(PLUS(WAVES(along, 0.105), BY(LESS(FBM(0.05 * size, 22), NUM(0.5)), 0.9)), 0.60, 0.72), bare), STEPS(o->far, 0.85, 0.6)));
    } else if (recipe_is(p, "brindle")) {
        PLATE(c.ink, BY(TIMES(STEPS(TIMES(WAVES(along, 0.036), STEPS(FBM(0.05 * size, 22), 0.3, 0.6)), 0.40, 0.75), bare), 0.8));
    } else if (recipe_is(p, "spots")) {
        PLATE(c.ink, TIMES(STEPS(warped(PATTERN_KIND_SPOTS, 0.048 * size, 0.25, 0.95, o->k->seed + 23), 0.25, 0.45), bare));
    } else if (recipe_is(p, "rosettes")) {
        RField cells = warped(PATTERN_KIND_CELLS, 0.085 * size, 0.5, 0.5, o->k->seed + 24);
        PLATE(made_to(c.side, c.ink, 0.25), TIMES(STEPS(cells, 0.42, 0.34), bare));
        PLATE(c.ink, TIMES(TIMES(TIMES(STEPS(cells, 0.24, 0.31), STEPS(cells, 0.50, 0.43)), STEPS(FBM(0.035 * size, 25), 0.32, 0.46)), bare));
    } else if (recipe_is(p, "dapples")) {
        RField cells = warped(PATTERN_KIND_CELLS, 0.055 * size, 0.3, 0.5, o->k->seed + 26), on = TIMES(STEPS(o->down, 0.2, -0.6), STEPS(IS(HEAD), 0.7, 0.0));
        PLATE(made_dim(c.side, 0.62), BY(TIMES(STEPS(cells, 0.32, 0.72), on), 0.75));
        PLATE(made_to(c.side, d3(0.9, 0.89, 0.86), 0.5), BY(TIMES(STEPS(cells, 0.40, 0.10), on), 0.6));
    } else if (recipe_is(p, "patches")) {
        // Of those that are known for them each has the ink of its own.
        const bool own = KIND("cow") || KIND("pig") || KIND("goat");
        PLATE(own ? c.ink : HEX("#e6e0d4"), STEPS(FBM((own ? 0.50 : 0.42) * size, 27), KIND("cow") ? 0.485 : own ? 0.515 : 0.505, KIND("cow") ? 0.500 : own ? 0.530 : 0.525));
    } else if (recipe_is(p, "bands")) {
        // Broad and ragged, over the back and round the tail.
        RField ragged = PLUS(WAVES(along, 0.46), BY(LESS(FBM(0.11 * size, 22), NUM(0.5)), 1.3));
        PLATE(c.ink, BY(TIMES(TIMES(STEPS(ragged, 0.62, 0.80), STEPS(o->over, -0.25, 0.25)), STEPS(o->far, 0.3, 0.1)), 0.62));
    }
}
static void marks_of(Mem *m, const Own *o, RLayers *out) {
    const RField far = o->far;
    const D3 white = HEX("#e8e3d8"), ink = o->c.ink;
    for (size_t i = 0; i < o->k->marks.n; i++) {
        Text w = AT(o->k->marks, i);
        if (recipe_is(w, "socks")) PLATE(white, STEPS(o->down, 1.05, 1.20));
        else if (recipe_is(w, "star")) PLATE(white, TIMES(TIMES(TIMES(STEPS(far, 0.20, 0.27), STEPS(far, 0.40, 0.33)), STEPS(IS(OUT), 0.055, 0.035)), STEPS(o->high, 0.05, 0.09)));
        else if (recipe_is(w, "blaze")) PLATE(white, TIMES(TIMES(STEPS(far, 0.20, 0.27), STEPS(IS(OUT), 0.060, 0.042)), STEPS(IS(HIGH), 0.02, 0.04)));
        else if (recipe_is(w, "mask")) PLATE(ink, BY(STEPS(far, 0.36, 0.5), 0.9));
        else PLATE(ink, TIMES(TIMES(STEPS(IS(OVER), 0.955, 0.985), STEPS(IS(HEAD), 0.6, 0.1)), STEPS(o->down, -0.2, -0.8)));
    }
}
/// Where which colour lies; its borders wander, as they do where hair of two colours mixes.
static void zones_of(Mem *m, const Own *o, RLayers *out) {
    const Dress c = o->c;
    const uint32_t seed = o->seed;
    const RField half = PLUS(BY(o->over, 0.5), NUM(0.5));
    const bool horse = KIND("horse");
    COAT(.color = RAMP(half, c.belly, c.belly, made_to(c.belly, c.side, 0.55), c.side, c.side, made_to(c.side, c.back, 0.6), c.back),
        .rough = MAYBE(NUM(o->k->rough.is ? o->k->rough.v : o->scaled ? 0.46 : horse ? 0.52 : 0.78)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
    COAT(.color = RAMP(half, made_to(c.belly, c.leg, 0.35), c.leg, c.leg), .mask = MAYBE(STEPS(o->down, -0.95, 0.45)));
    PLATE(c.foot, STEPS(o->down, c.sock - 0.45, c.sock + 0.30));
    face_of(m, o, out);
    hairs_of(m, o, out);
    PLATE(c.tip, STEPS(IS(TAIL), 0.70, 0.92));
    if (o->pawed) SHADE(d3(0.30, 0.26, 0.24), BY(IS(TOES), 0.72));
    if (o->lion) {
        // The long hair of its mane is dark, the darker the longer and the lower; the tail's tuft with it.
        PLATE(made_to(c.mane, c.side, 0.35), STEPS(IS(THICK), 0.022, 0.050));
        PLATE(c.mane, TIMES(STEPS(IS(THICK), 0.045, 0.085), PLUS(BY(STEPS(o->over, 0.9, -0.3), 0.7), NUM(0.3))));
    }
    // Bare and dark round the mouth and the nose.
    if (horse) PLATE(o->k->nose.is ? o->k->nose.v : made_to(c.face, HEX("#1c1716"), 0.72), BY(STEPS(o->far, 0.80, 0.97), 0.9));
    if (c.saddle != 0.) saddle_of(m, o, out);
    pattern_of(m, o, out);
    marks_of(m, o, out);
    // Grey about the muzzle and the eyes.
    if (o->old > 0.) PLATE(HEX("#b9b3aa"), BY(TIMES(STEPS(o->far, 0.45, 0.95), STEPS(FBM(0.008 * o->size, 28), 0.35, 0.65)), 0.75 * o->old));
}

// ---- hair or scales over it
static RField haired(Mem *m, const Own *o) { return TURNED(MOST(IS(NOSE), IS(PAD))); }
/// `drawn`: with strands drawn on each lock.
static void over_it(Mem *m, const Own *o, double soft, bool drawn, RLayers *out) {
    const D3 side = o->c.side;
    const double fine = drawn ? soft : 0., size = o->size, thin = least(size, 1.4);
    RField lock = IS(LOCK), strand = IS(STRAND), deep = STEPS(IS(THICK), 0.002, 0.026), on = haired(m, o);
    D3 pale = d3(side.c[0] * 1.7 + 0.03, side.c[1] * 1.7 + 0.03, side.c[2] * 1.7 + 0.03);
    SHADE(d3(0.34, 0.30, 0.28), TIMES(TIMES(STEPS(lock, 0.62, 0.20), PLUS(BY(deep, 0.30), NUM(0.09 * soft))), on));
    SHADE(d3(0.62, 0.58, 0.55), TIMES(STEPS(IS(OWN), 0.4, 1.), PLUS(BY(deep, 0.22), NUM(0.08 * soft))));
    SHADE(d3(0.46, 0.42, 0.39), TIMES(TIMES(STEPS(strand, 0.52, 0.16), NUM(0.42 * fine)), on));
    PLATE(pale, TIMES(TIMES(TIMES(STEPS(strand, 0.56, 0.95), STEPS(lock, 0.30, 0.9)), NUM(0.18 * fine)), on));
    COAT(.height = MAYBE(PLUS(TIMES(lock, PLUS(BY(deep, 0.0026 * size), NUM(0.0006 * thin * soft))), BY(strand, 0.0006 * thin * fine))), .mask = MAYBE(on));
}
/// What a game shows of the hair that is too short for strips: each hair of it dark at its root and between
/// the others, some darker and some paler, and as high as it lies. As light in all as the hair is.
static void short_hair(Mem *m, const Own *o, double much, RLayers *out) {
    RField nap = IS(NAP), grown = IS(GROWN), hair = IS(HAIR), on = haired(m, o);
    const double light = 1. + 0.12 * much;
    // Baked, it lies under a game's layers of that coat and is all there is of it far away: as dark as hair is among hair.
    SHADE(d3(0.62 * light, 0.58 * light, 0.52 * light), TIMES(STEPS(nap, 1.0, 0.985), on));
    SHADE(d3(0.46, 0.42, 0.39), TIMES(TIMES(STEPS(nap, 0.46, 0.10), NUM(0.62 * much)), on));
    SHADE(d3(0.60, 0.56, 0.53), TIMES(TIMES(STEPS(grown, 0.55, 0.05), NUM(0.42 * much)), on));
    SHADE(d3(0.62, 0.58, 0.55), TIMES(TIMES(STEPS(hair, 0.60, 1.), NUM(0.40 * much)), on));
    SHADE(d3(1.24, 1.22, 1.18), TIMES(TIMES(TIMES(STEPS(hair, 0.42, 0.), STEPS(grown, 0.2, 0.8)), NUM(0.70 * much)), on));
    COAT(.rough = MAYBE(LESS(NUM(o->k->rough.is ? o->k->rough.v : KIND("horse") ? 0.56 : 0.80), BY(nap, 0.08))), .height = MAYBE(BY(nap, 0.0011 * within(o->size, 0.3, 1.4) * much)), .mask = MAYBE(on));
}
static void ears_of(Mem *m, const Own *o, RLayers *out) {
    const Dress c = o->c;
    const uint32_t seed = o->seed;
    const double size = o->size;
    const bool catty = o->catty, wolf = o->wolf, bear = o->bear;
    RField ear = IS(EAR);
    // So narrow a one as a hare's is thinly haired over its whole length, and its skin shows through.
    if (KIND("rabbit")) { PLATE(made_to(c.cheek, HEX("#a06a5c"), 0.45), BY(STEPS(ear, 0.10, 0.50), 0.72)); return; }
    // Pale hair fills an ear from its edge in, and thins out over the skin at its bottom; round the edge itself it is dark.
    // A cat's is pale nearly to its bottom, under long thin hair.
    PLATE(made_to(c.cheek, c.face, bear ? 0.7 : 0.25), BY(STEPS(ear, catty ? 0.30 : wolf ? 0.22 : 0.56, catty ? 0.62 : wolf ? 0.52 : 0.78), catty ? 0.92 : 0.80));
    COAT(.color = RAMP(FBM(0.02 * size, 31), made_to(c.cheek, HEX("#7c5146"), 0.55), made_to(c.cheek, HEX("#4a302a"), 0.6)),
        .mask = MAYBE(BY(TIMES(STEPS(ear, catty ? 0.92 : 0.80, 1.0), STEPS(FBM(0.012 * size, 35), 0.25, 0.65)), bear ? 0.3 : 0.55)));
    if (o->pawed) PLATE(made_dim(c.face, 0.36), BY(TIMES(STEPS(ear, 0.02, 0.14), STEPS(ear, 0.80, 0.54)), catty ? 0.30 : wolf ? 0.20 : 0.72));
}
static void scales_of(Mem *m, const Own *o, RLayers *out) {
    const Dress c = o->c;
    const uint32_t seed = o->seed;
    const double size = o->size;
    RField belly = TIMES(TIMES(STEPS(IS(OVER), -0.38, -0.66), STEPS(IS(DOWN), -0.35, -0.85)), STEPS(IS(HEAD), 1.0, 0.8)), on = TURNED(belly), s = IS(SCALE), each = IS(EACH);
    // Clouds of darker and duller hide over many scales, then each a little its own.
    PLATE(made_dim(c.back, 0.9), BY(TIMES(STEPS(FBM(0.22 * size, 41), 0.48, 0.72), on), 0.55));
    PLATE(made_to(c.side, HEX("#4a4038"), 0.55), BY(TIMES(STEPS(FBM(0.09 * size, 42), 0.52, 0.75), on), 0.45));
    SHADE(d3(0.62, 0.60, 0.60), BY(TIMES(STEPS(each, 0.45, 1.), on), 0.50));
    SHADE(d3(1.35, 1.32, 1.24), BY(TIMES(STEPS(each, 0.26, 0.), on), 0.8));
    SHADE(d3(0.34, 0.30, 0.29), BY(TIMES(STEPS(s, 0.30, 0.02), on), 0.80));
    // Worn pale at the free edge, and fine grains on all of it.
    PLATE(made_to(c.side, d3(0.80, 0.70, 0.58), 0.40), BY(TIMES(TIMES(STEPS(s, 0.74, 1.), STEPS(FBM(0.03 * size, 43), 0.35, 0.7)), on), 0.30));
    COAT(.rough = MAYBE(PLUS(PLUS(BY(s, -0.16), BY(FBM(0.05 * size, 44), 0.22)), NUM(0.48))), .height = MAYBE(PLUS(BY(s, 0.0030 * size), BY(noise(PATTERN_KIND_CELLS, 0.0022 * size, seed + 45), 0.0003 * size))), .mask = MAYBE(on));
    // Broad plates across the belly and the throat, each over the next.
    RField plates = WAVES(IS(ALONG), 0.052);
    COAT(.color = RAMP(plates, made_dim(c.belly, 0.42), c.belly, made_to(c.belly, d3(1., 0.96, 0.86), 0.18)), .rough = MAYBE(NUM(0.42)), .height = MAYBE(BY(STEPS(plates, 0., 0.55), 0.0034 * size)), .mask = MAYBE(belly));
}

// ---- bare skin: the nose's leather, the lips, the lids, the pads; eyes; mouth; horn
/// The edges of lips and lids are black on most whose nose is not.
static D3 leather_of(const Own *o) { return o->k->nose.is ? o->k->nose.v : HEX(o->catty ? "#5e453d" : KIND("rat") ? "#8c5a52" : KIND("rabbit") ? "#a8766a" : KIND("pig") ? "#b97a69" : KIND("sheep") || KIND("ram") ? "#4a3733" : KIND("goat") ? "#5a4640"
    : KIND("camel") || KIND("bactrian") ? "#5b4532" : KIND("elephant") ? "#4b413b" : KIND("cow") && !recipe_is(o->k->coat, "black") ? "#4a3a36" : "#1b1817"); }
static D3 rim_of(const Own *o) { return o->catty || KIND("rabbit") ? HEX("#1d1716") : leather_of(o); }
static void leather(Mem *m, const Own *o, double ball, RLayers *out) {
    const Dress c = o->c;
    const uint32_t seed = o->seed;
    const double size = o->size, thin = least(size, 1.4);
    const D3 rim = rim_of(o);
    COAT(.color = ONE(leather_of(o)), .rough = MAYBE(NUM(0.34)), .height = MAYBE(BY(STEPS(noise(PATTERN_KIND_CRACKS, 0.0026 * thin, o->k->seed + 32), 0., 0.4), 0.00026 * thin)), .mask = MAYBE(IS(NOSE)), .fill = 1.);
    COAT(.color = ONE(made_to(rim, c.face, o->scaled ? 0.4 : 0.05)), .rough = MAYBE(NUM(0.33)), .height = MAYBE(BY(noise(PATTERN_KIND_CELLS, 0.0045 * size, seed + 37), 0.0007 * thin)),
        .mask = MAYBE(BY(STEPS(PLUS(IS(LIPS), BY(LESS(FBM(0.005 * size, 36), NUM(0.5)), 0.8)), 0.40, 0.80), 0.92)), .fill = 0.6);
    // Round a bear's small eye the short hair is dark too, as far as no strand grows: a bare ring would be a pale one.
    if (o->bear) PLATE(made_to(c.back, rim, 0.45), BY(STEPS(IS(LID), ball * 1.25, ball * 0.45), 0.88));
    COAT(.color = ONE(made_dim(rim, 0.8)), .rough = MAYBE(PLUS(BY(STEPS(IS(LID), ball * 0.03, ball * 0.12), 0.36), NUM(0.42))),
        .mask = MAYBE(STEPS(IS(LID), ball * (o->catty ? 0.24 : o->bear ? 0.55 : o->wolf || KIND("dog") ? 0.40 : 0.28), ball * 0.10)));
}
static void pads(Mem *m, const Own *o, RLayers *out) {
    const uint32_t seed = o->seed;
    COAT(.color = RAMP(FBM(0.006 * o->size, 33), HEX("#1d1917"), HEX("#3a302b")), .rough = MAYBE(NUM(0.7)), .height = MAYBE(BY(noise(PATTERN_KIND_CELLS, 0.004 * o->size, o->k->seed + 34), 0.0007 * o->size)), .mask = MAYBE(IS(PAD)), .fill = 1.);
}
static void eyes_of(Mem *m, const Own *o, double ball, RLayers *out) {
    // How far the coloured ring goes, and its colour.
    static const struct { const char *kind; double ring; const char *color; } OF[] = {{"horse", 1.15, "#3a1d0c"}, {"deer", 1.15, "#3a1d0c"}, {"bear", 1.30, "#2c170b"}, {"boar", 1.30, "#2c170b"}, {"rat", 1.30, "#2c170b"},
        {"dragon", 1.05, "#e0a018"}, {"raptor", 1.05, "#e0a018"}, {"wyvern", 1.05, "#e0a018"}, {"cat", 0.92, "#b98a2c"}, {"lion", 0.92, "#b98a2c"}, {"dog", 0.88, "#6a3d18"}, {"wolf", 0.92, "#7d6640"},
        {"cow", 1.20, "#2e180c"}, {"ox", 1.20, "#2e180c"}, {"sheep", 1.10, "#8f6c30"}, {"ram", 1.10, "#8f6c30"}, {"goat", 1.10, "#a88232"}, {"pig", 1.10, "#4b3322"}, {"camel", 1.25, "#2c170b"}, {"bactrian", 1.25, "#2c170b"}, {"rabbit", 1.35, "#2a150b"},
        {"fox", 0.92, "#a8651f"}, {"elephant", 1.05, "#5c3a1c"}, {"crocodile", 1.10, "#a3913a"}, {"turtle", 1.15, "#5a3517"}, {"frog", 1.05, "#b98a2a"}, {"ape", 1.10, "#42210e"}, {NULL, 0.82, "#6b3f1a"}};
    int i = 0;
    while (OF[i].kind && !KIND(OF[i].kind)) i++;
    D3 e = o->k->eyes.is ? o->k->eyes.v : HEX(OF[i].color), lit;
    for (int k = 0; k < 3; k++) lit.c[k] = least(e.c[k] * 1.35 + 0.02, 1.);
    RField ring = BY(IS(IRIS), 1. / OF[i].ring), rays = shaped(PATTERN_KIND_FBM, ball * 0.13, d3(1., 1., 1.), 3, o->k->seed + 51);
    COAT(.color = RAMP(STEPS(ring, 0.9, 1.6), HEX("#1c120d"), HEX("#3b2a21"), HEX("#6d574a")), .rough = MAYBE(NUM(0.08)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
    COAT(.color = RAMP(PLUS(BY(ring, 0.9), BY(LESS(rays, NUM(0.5)), 0.35)), made_dim(e, 0.45), made_dim(e, 0.8), lit, e, made_dim(e, 0.7), made_dim(e, 0.10)), .rough = MAYBE(NUM(0.05)), .mask = MAYBE(STEPS(ring, 1.06, 0.94)));
    COAT(.color = ONE(d3(0.004, 0.004, 0.004)), .mask = MAYBE(STEPS(IS(PUPIL), 0.05, -0.03)));
}
static void teeth_of(Mem *m, const Own *o, RLayers *out) {
    const uint32_t seed = o->seed;
    D3 ivory = HEX("#ebe2cb");
    COAT(.color = RAMP(FBM(0.012 * o->size, 61), made_dim(ivory, 0.62), made_dim(ivory, 0.86), ivory), .rough = MAYBE(NUM(0.26)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
    SHADE(d3(0.62, 0.47, 0.32), BY(cavity(0.012 * o->size), 0.75));
}
static void mouth_of(Mem *m, const Own *o, RLayers *out) {
    const uint32_t seed = o->seed;
    const double size = o->size;
    const bool grazes = KIND("horse") || KIND("deer") || KIND("rat") || KIND("elephant") || KIND("rabbit") || KIND("camel") || KIND("bactrian") || KIND("pig");
    const bool hunts = o->wolf || o->bear || o->catty || KIND("dragon") || KIND("wyvern") || KIND("raptor") || KIND("dog") || KIND("boar") || KIND("fox") || KIND("crocodile") || KIND("ape");
    const D3 a = HEX(hunts ? "#74443f" : "#7a3c3a"), b = HEX(hunts ? "#b07c74" : "#a86560"), c = HEX(hunts ? "#c99d93" : "#b87a72");
    COAT(.color = RAMP(FBM(0.022 * size, 62), a, b, c), .rough = MAYBE(NUM(0.26)), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(noise(PATTERN_KIND_CELLS, 0.0035 * size, seed + 63), 3e-4 * size), BY(FBM(0.012 * size, 64), 9e-4 * size))));
    // Black patches in the pink, as nearly every hunting beast has them.
    PLATE(d3(0.022, 0.015, 0.016), BY(TIMES(STEPS(FBM(0.026 * size, 65), 0.52, 0.60), STEPS(IS(OUT), 0.045, 0.075)), o->wolf || o->bear || KIND("dog") ? 0.80 : 0.));
    // The lips' black turns in as far as the gum.
    PLATE(rim_of(o), grazes || o->scaled ? NUM(0.) : BY(IS(LIPS), 0.94));
    // Dark toward the throat, and pale over the ridge of the tongue and the palate.
    PLATE(made_to(c, d3(0.86, 0.55, 0.50), 0.30), BY(TIMES(STEPS(IS(OUT), 0.055, 0.02), STEPS(IS(AHEAD), 0.55, 0.75)), 0.45));
    SHADE(d3(0.22, 0.14, 0.14), STEPS(IS(AHEAD), 0.62, 0.34));
}
static void horny(Mem *m, const Own *o, D3 base, double rough, uint32_t s, RLayers *out) {
    // Grown along its length: long fibres, and a few rings where it grew slowly.
    const double size = o->size;
    RField along = shaped(PATTERN_KIND_FIBRES, 0.010 * size, d3(14., 1., 1.), 3, o->k->seed + s), rings = shaped(PATTERN_KIND_FBM, 0.016 * size, d3(1., 22., 22.), 2, o->k->seed + s + 1);
    COAT(.color = RAMP(PLUS(BY(along, 0.7), BY(rings, 0.3)), made_dim(base, 0.66), base, made_to(base, d3(0.9, 0.82, 0.68), 0.16)), .rough = MAYBE(PLUS(BY(along, 0.2), NUM(rough))), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(BY(along, 6e-4 * size), BY(rings, 8e-4 * size))));
    SHADE(d3(0.40, 0.34, 0.30), BY(cavity(0.02 * size), 0.8));
}
/// Hair that hangs is drawn from top to bottom.
static void hanging(Mem *m, const Own *o, RLayers *out) {
    const double size = o->size;
    const D3 g = o->c.mane, way = d3(1., 1., 26.);
    RField fine = PLUS(BY(shaped(PATTERN_KIND_FBM, 0.0050 * size, way, 2, o->k->seed + 71), 0.5), BY(shaped(PATTERN_KIND_FBM, 0.012 * size, way, 2, o->k->seed + 72), 0.5));
    COAT(.color = RAMP(STEPS(fine, 0.2, 0.8), made_dim(g, 0.45), g, made_to(made_lit(g, 1.5), d3(0.8, 0.7, 0.55), 0.05)), .rough = MAYBE(PLUS(BY(fine, -0.12), NUM(0.58))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(fine, 4e-4 * size)));
    SHADE(d3(0.45, 0.42, 0.40), BY(cavity(0.03 * size), 0.8));
}
/// A wing's skin: thin, folded finely, with veins that branch.
static void membrane(Mem *m, const Own *o, RLayers *out) {
    const uint32_t seed = o->seed;
    const double size = o->size;
    const D3 web = o->c.mane;
    RPattern v = made_pattern(PATTERN_KIND_RIDGE, 0.42 * size);
    v.warp = 0.12;
    v.stretch = d3(1.7, 1., 1.);
    v.seed = o->k->seed + 81;
    RField veins = made_noise(v), folds = noise(PATTERN_KIND_RIDGE, 0.035 * size, seed + 82);
    COAT(.color = RAMP(FBM(0.35 * size, 83), made_dim(web, 0.55), made_dim(web, 0.85), web), .rough = MAYBE(NUM(0.55)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(folds, 0.0011 * size)));
    SHADE(d3(0.62, 0.52, 0.50), BY(STEPS(folds, 0.55, 0.9), 0.4));
    COAT(.color = ONE(made_to(web, made_dim(o->c.back, 0.8), 0.6)), .height = MAYBE(BY(STEPS(veins, 0.88, 0.99), 0.0012 * size)), .mask = MAYBE(BY(STEPS(veins, 0.84, 0.98), 0.6)));
    SHADE(d3(0.42, 0.36, 0.35), BY(cavity(0.05 * size), 0.7));
}

// ---- skins that are neither hair nor scales, and what lies over them
/// Thick skin that has folded all its life: deep creases with finer ones between, dust on what stands out.
static void wrinkled(Mem *m, const Own *o, RLayers *out) {
    const Dress c = o->c;
    const uint32_t seed = o->seed;
    const double size = o->size;
    RField deep = shaped(PATTERN_KIND_RIDGE, 0.060 * size, d3(1.9, 1.9, 0.60), 3, seed + 91), fine = noise(PATTERN_KIND_CRACKS, 0.017 * size, seed + 92), grain = noise(PATTERN_KIND_CELLS, 0.0055 * size, seed + 93);
    SHADE(d3(0.56, 0.53, 0.51), BY(STEPS(deep, 0.66, 0.92), 0.70));
    SHADE(d3(0.60, 0.57, 0.55), BY(STEPS(fine, 0.18, 0.), 0.62));
    PLATE(made_to(c.back, d3(0.42, 0.34, 0.26), 0.45), BY(TIMES(STEPS(FBM(0.16 * size, 94), 0.42, 0.72), STEPS(o->over, -0.5, 0.7)), 0.42));
    // Where it is worn thin round ears, face and trunk its colour is gone in freckles.
    PLATE(made_to(c.side, HEX("#a07767"), 0.55), BY(TIMES(TIMES(STEPS(FBM(0.020 * size, 95), 0.50, 0.72), STEPS(FBM(0.13 * size, 96), 0.46, 0.66)), MOST(STEPS(IS(EAR), 0.05, 0.5), STEPS(o->far, 0.62, 1.0))), 0.34));
    COAT(.rough = MAYBE(PLUS(BY(FBM(0.08 * size, 97), 0.14), NUM(o->k->rough.is ? o->k->rough.v - 0.07 : 0.74))),
        .height = MAYBE(PLUS(PLUS(BY(STEPS(deep, 0.95, 0.45), 0.0036 * size), BY(STEPS(fine, 0., 0.34), 0.0017 * size)), BY(grain, 0.0004 * size))));
}
/// Thin wet skin with small warts, dark bars over the legs.
static void slick(Mem *m, const Own *o, RLayers *out) {
    const Dress c = o->c;
    const uint32_t seed = o->seed;
    const double size = o->size;
    RField warts = noise(PATTERN_KIND_SPOTS, 0.055 * size, seed + 91), fine = noise(PATTERN_KIND_CELLS, 0.014 * size, seed + 92), up = STEPS(o->over, -0.35, 0.25);
    PLATE(made_dim(c.back, 0.85), BY(TIMES(STEPS(FBM(0.20 * size, 93), 0.46, 0.68), up), 0.55));
    PLATE(made_to(c.side, c.mane, 0.6), BY(TIMES(STEPS(FBM(0.12 * size, 94), 0.52, 0.72), up), 0.45));
    if (recipe_is(o->pattern, "spots")) {
        PLATE(c.ink, BY(TIMES(TIMES(STEPS(PLUS(WAVES(IS(DOWN), 0.52), BY(LESS(FBM(0.08 * size, 95), NUM(0.5)), 0.8)), 0.66, 0.80), STEPS(IS(DOWN), -0.2, 0.05)), STEPS(o->over, -0.3, 0.2)), 0.72));
        // From the nose through the eye to the drum behind it.
        PLATE(c.ink, BY(TIMES(TIMES(STEPS(o->high, 0.020, 0.055), STEPS(o->high, 0.150, 0.105)), TIMES(STEPS(IS(HEAD), 0.55, 0.9), STEPS(IS(AHEAD), -0.02, 0.08))), 0.60));
    }
    SHADE(d3(1.22, 1.20, 1.12), BY(TIMES(STEPS(warts, 0.55, 0.85), up), 0.5));
    COAT(.rough = MAYBE(PLUS(BY(fine, 0.10), NUM(o->k->rough.is ? o->k->rough.v - 0.05 : 0.20))), .height = MAYBE(PLUS(BY(TIMES(STEPS(warts, 0.45, 0.95), up), 0.0065 * size), BY(fine, 0.0013 * size))));
}
/// Wool: clumps of crimped locks, dirty in the clefts and paler where it is newest. Off the fleece its hair is short.
static void fleece(Mem *m, const Own *o, RLayers *out) {
    const Dress c = o->c;
    const uint32_t seed = o->seed;
    const double size = o->size, by = size / 0.75;
    RField on = STEPS(IS(THICK), 0.010, 0.026), lock = noise(PATTERN_KIND_CELLS, 0.021 * by, seed + 91), bend = LESS(FBM(0.024 * by, 92), NUM(0.5)), crimp = WAVES(PLUS(FBM(0.050 * by, 93), BY(bend, 0.30)), 0.085), hair = shaped(PATTERN_KIND_FBM, 0.0032 * by, d3(1., 1., 2.6), 3, seed + 94);
    COAT(.color = RAMP(PLUS(BY(lock, 0.55), BY(crimp, 0.45)), made_dim(c.side, 0.62), c.side, made_to(c.side, d3(0.92, 0.88, 0.80), 0.18)), .rough = MAYBE(NUM(0.94)), .mask = MAYBE(on));
    PLATE(made_to(c.side, HEX("#6b5636"), 0.55), BY(TIMES(STEPS(FBM(0.17 * by, 95), 0.50, 0.74), on), 0.42));
    PLATE(made_to(c.side, HEX("#5c4a31"), 0.60), BY(TIMES(STEPS(o->over, -0.2, -0.95), on), 0.5));
    SHADE(d3(0.52, 0.46, 0.38), BY(TIMES(cavity(0.030 * by), on), 0.80));
    SHADE(d3(0.72, 0.68, 0.62), BY(TIMES(STEPS(hair, 0.62, 0.30), on), 0.55));
    COAT(.height = MAYBE(PLUS(PLUS(BY(lock, 0.0050 * by), BY(crimp, 0.0026 * by)), BY(hair, 0.0011 * by))), .mask = MAYBE(on));
}
/// Rows of bony shields over the back, each with a keel; they stand apart from the scales of the flanks.
static void shields(Mem *m, const Own *o, RLayers *out) {
    const Dress c = o->c;
    const uint32_t seed = o->seed;
    const double size = o->size;
    // One wave is one shield: along the body, and from its middle down each side.
    RField on = TIMES(TIMES(STEPS(IS(OVER), 0.22, 0.40), STEPS(IS(DOWN), 0.05, -0.15)), STEPS(IS(HEAD), 0.75, 0.35)), a = WAVES(IS(ALONG), 0.165), b = WAVES(IS(OVER), 0.150);
    RField shield = STEPS(TIMES(STEPS(a, 0.04, 0.42), STEPS(b, 0.04, 0.42)), 0., 0.85), keel = TIMES(STEPS(b, 0.55, 1.), STEPS(a, 0.10, 0.75));
    PLATE(made_dim(c.back, 0.85), BY(on, 0.35));
    SHADE(d3(0.34, 0.31, 0.29), BY(TIMES(TURNED(shield), on), 0.72));
    PLATE(made_to(c.side, HEX("#8f8465"), 0.45), BY(TIMES(TIMES(keel, STEPS(FBM(0.05 * size, 96), 0.35, 0.6)), on), 0.45));
    COAT(.height = MAYBE(PLUS(BY(shield, 0.0130 * size), BY(keel, 0.0170 * size))), .mask = MAYBE(on));
    // Mud and weed that dried on it.
    PLATE(HEX("#5a5238"), BY(TIMES(STEPS(FBM(0.30 * size, 97), 0.55, 0.75), STEPS(FBM(0.03 * size, 98), 0.4, 0.6)), 0.35));
}
/// The shell of one that has it: horn in plates, each grown in rings round its first small one, rays of a paler colour, worn at the top.
static void shell(Mem *m, const Own *o, RLayers *out) {
    const Dress c = o->c;
    const uint32_t seed = o->seed;
    const double size = o->size;
    const D3 horn = c.mane, dark = c.ink;
    RPattern of = made_pattern(PATTERN_KIND_CELLS, 0.50 * size);
    of.seed = o->k->seed + 91;
    RField cell = made_noise(of), rings = WAVES(PLUS(cell, BY(LESS(FBM(0.05 * size, 92), NUM(0.5)), 0.05)), 0.060), seam = STEPS(noise(PATTERN_KIND_CRACKS, 0.50 * size, o->k->seed + 91), 0.10, 0.015), rays = shaped(PATTERN_KIND_FBM, 0.030 * size, d3(1., 1., 1.), 2, seed + 93), under = STEPS(o->over, -0.10, -0.40);
    COAT(.color = RAMP(PLUS(BY(cell, 0.9), BY(LESS(rays, NUM(0.5)), 0.5)), horn, made_to(horn, dark, 0.35), dark, made_dim(dark, 0.7)), .rough = MAYBE(PLUS(BY(FBM(0.10 * size, 94), 0.25), NUM(o->k->rough.is ? o->k->rough.v - 0.12 : 0.30))), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(BY(rings, 0.0035 * size), BY(rays, 0.0014 * size))));
    PLATE(made_to(horn, HEX("#c9ab62"), 0.55), BY(TIMES(STEPS(rays, 0.58, 0.72), STEPS(cell, 0.10, 0.45)), 0.55));
    SHADE(d3(0.62, 0.58, 0.54), BY(STEPS(rings, 0.40, 0.05), 0.45));
    COAT(.color = ONE(made_dim(dark, 0.5)), .rough = MAYBE(NUM(0.75)), .height = MAYBE(NUM(-0.0110 * size)), .mask = MAYBE(seam));
    // The plate below is pale, and dirty.
    PLATE(made_to(c.belly, HEX("#b79a58"), 0.35), BY(under, 0.85));
    PLATE(dark, BY(TIMES(under, STEPS(FBM(0.16 * size, 95), 0.55, 0.62)), 0.7));
    PLATE(HEX("#7d7360"), BY(TIMES(STEPS(FBM(0.12 * size, 96), 0.50, 0.72), STEPS(FBM(0.012 * size, 97), 0.42, 0.62)), 0.35));
}
/// Where its hair stops, a skin like worn leather: an ape's face, breast, hands and feet.
static void leathern(Mem *m, const Own *o, RLayers *out) {
    const uint32_t seed = o->seed;
    const double size = o->size;
    const D3 hide = made_to(HEX("#2a211e"), o->c.side, 0.35);
    RField on = STEPS(IS(THICK), 0.0080, 0.0030), fine = noise(PATTERN_KIND_CRACKS, 0.0085 * size, seed + 91), deep = shaped(PATTERN_KIND_RIDGE, 0.036 * size, d3(0.55, 1.5, 1.7), 3, seed + 92);
    COAT(.color = RAMP(FBM(0.05 * size, 93), made_dim(hide, 0.75), hide, made_to(hide, HEX("#4c433e"), 0.30)), .rough = MAYBE(NUM(o->k->rough.is ? o->k->rough.v : 0.48)), .height = MAYBE(PLUS(BY(STEPS(fine, 0., 0.30), 0.0004 * size), BY(STEPS(deep, 0.96, 0.62), 0.0013 * size))), .mask = MAYBE(on), .fill = 1.);
    SHADE(d3(0.55, 0.50, 0.48), BY(TIMES(STEPS(deep, 0.74, 0.95), on), 0.5));
}

static RLayers same(Mem *m, RLayers of) { return (RLayers){.p = made_copy(m, of.p, of.n, sizeof(RLayer)), .n = of.n, .cap = of.n ? of.n : 1}; }
static void named(Mem *m, RTextMats *all, const char *name, RLayers of) { PUSH(m, *all, (RTextMat){recipe_words(name), {of}}); }
void looks_beast(Mem *m, const LooksBeast *r, const LooksPelt *k, RTextMats *all) {
    Own own = {.r = r, .k = k, .size = r->height, .old = (double)r->old, .scaled = r->ear <= 0.f, .seed = k->seed * 97, .wolf = recipe_is(r->kind, "wolf"), .bear = recipe_is(r->kind, "bear"), .lion = recipe_is(r->kind, "lion")};
    const Own *o = &own;
    const uint32_t seed = own.seed;
    const bool horse = KIND("horse") || KIND("pig"), scaled = own.scaled;
    own.pawed = r->foot == LOOKS_PAW && !scaled;
    own.catty = own.lion || KIND("cat");
    Dress c = k->dye.is ? dress_dyed(r->kind, r->ear > 0.f ? hairy(as_hair(k->dye.v)) : k->dye.v) : dress_of(r->kind, k->coat.n ? k->coat : recipe_words(looks_coats(r->kind)[0]));
    if (k->mane.is) { c.mane = k->mane.v; if (horse) c.tip = k->mane.v; }
    own.c = c;
    own.pattern = k->pattern.n ? k->pattern : recipe_words(c.pattern);
    RField wander = BY(LESS(FBM(0.09 * own.size, 1), NUM(0.5)), horse ? 0.22 : own.wolf ? 0.26 : 0.45);
    own.over = PLUS(IS(OVER), wander);
    own.down = PLUS(IS(DOWN), BY(wander, 0.35));
    own.far = PLUS(IS(AHEAD), BY(wander, 0.12));
    own.face = STEPS(IS(HEAD), 0.45, 0.85);
    own.high = PLUS(IS(HIGH), BY(wander, 0.10));

    RLayers zones = {0}, eyes = {0}, teeth = {0}, mouth = {0};
    zones_of(m, o, &zones);
    RLayers skin = same(m, zones), head = same(m, zones);
    if (r->cover == LOOKS_SLICK) { slick(m, o, &skin); head = same(m, skin); }
    else if (r->cover == LOOKS_WRINKLED) { wrinkled(m, o, &skin); head = same(m, skin); }
    else if (scaled) { scales_of(m, o, &skin); if (r->cover == LOOKS_PLATED) shields(m, o, &skin); head = same(m, skin); }
    else {
        ears_of(m, o, &head);
        // The longer the coat, the more its locks part.
        over_it(m, o, horse ? 0.30 : 1., false, &skin);
        short_hair(m, o, horse ? 0.62 : 1., &skin);
        over_it(m, o, horse ? 0.30 : 1., false, &head);
        short_hair(m, o, horse ? 0.62 : 1., &head);
        if (KIND("ape")) leathern(m, o, &skin), leathern(m, o, &head);
        if (r->cover == LOOKS_WOOL) fleece(m, o, &skin), fleece(m, o, &head);
    }
    const double ball = (double)r->ball * own.size;
    leather(m, o, ball, &head);
    pads(m, o, &skin);
    eyes_of(m, o, ball, &eyes);
    teeth_of(m, o, &teeth);
    mouth_of(m, o, &mouth);
    named(m, all, "Skin", skin);
    named(m, all, "Head", head);
    named(m, all, "Mouth", mouth);
    named(m, all, "Eye", eyes);
    named(m, all, "Teeth", teeth);
    const D3 horn = k->horn.is ? k->horn.v : scaled ? made_to(HEX("#4b4038"), c.back, 0.25) : HEX(KIND("boar") ? "#d2c3a0" : KIND("elephant") ? "#ddd0ae" : KIND("cow") || KIND("ox") ? "#b9a886" : KIND("ram") ? "#8f7a58" : KIND("goat") ? "#5a4a3b" : "#5d4732");
    if (r->whisk > 0.f) {
        RLayers of = {0}, *out = &of;
        COAT(.color = ONE(HEX(own.catty ? "#e9e3d8" : KIND("rat") ? "#6a5f54" : "#2b2521")), .rough = MAYBE(NUM(0.35)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
        named(m, all, "Whisker", of);
    }
    if (r->foot == LOOKS_HOOF || r->foot == LOOKS_CLOVEN) { RLayers of = {0}; horny(m, o, HEX("#4a3f35"), 0.42, 41, &of); named(m, all, "Hoof", of); }
    else if (r->claws > 0.f) { RLayers of = {0}; horny(m, o, scaled ? made_dim(horn, 0.6) : HEX(own.catty ? "#8d7f69" : own.bear ? "#4f3f2c" : KIND("elephant") ? "#a3917a" : KIND("camel") || KIND("bactrian") ? "#4a3b2e" : "#332b25"), 0.38, 43, &of); named(m, all, "Claw", of); }
    if (r->horned && r->horns > 0.f) { RLayers of = {0}; horny(m, o, horn, 0.40, 45, &of); named(m, all, "Horn", of); }
    if (r->cover == LOOKS_SHELLED) { RLayers of = {0}; shell(m, o, &of); named(m, all, "Shell", of); }
    if (r->winged) { RLayers of = {0}; membrane(m, o, &of); named(m, all, "Membrane", of); }
    if (!(r->fur > 0.) || scaled || r->cover == LOOKS_WOOL) return;
    if (r->cover == LOOKS_WRINKLED) { if (r->brush) { RLayers of = {0}; hanging(m, o, &of); named(m, all, "Hair", of); } return; }
    // Hair with a shape of its own: its strands run along each lock. What fills an ear is pale.
    RLayers fur = same(m, zones), *out = &fur;
    if (own.pawed) PLATE(made_to(c.cheek, c.face, own.bear ? 0.7 : 0.25), BY(STEPS(IS(EAR), 0.03, 0.20), 0.85));
    over_it(m, o, 1., true, &fur);
    SHADE(d3(0.45, 0.41, 0.38), BY(cavity(0.02 * own.size), 0.45));
    named(m, all, "Fur", fur);
    if (r->mane > 0.f || r->brush) { RLayers of = {0}; hanging(m, o, &of); named(m, all, "Hair", of); }
}
double looks_beast_dense(Text mat) {
    static const struct { const char *name; double by; } OF[11] = {{"Whisker", 0.2}, {"Head", 2.0}, {"Eye", 5.}, {"Teeth", 0.8}, {"Mouth", 0.6}, {"Fur", 0.75}, {"Hair", 0.9}, {"Membrane", 0.45}, {"Horn", 1.2}, {"Claw", 2.0}, {"Shell", 1.3}};
    for (int i = 0; i < 11; i++) if (recipe_is(mat, OF[i].name)) return OF[i].by;
    return 0.;
}
