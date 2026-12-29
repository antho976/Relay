// What they are painted with: a coat for each stuff of one, of fields that c/serpent answers itself (scales.c).
#include "serpent/work.h"
#include "stuff/made.h"

// Back, side, belly; a mark, and the edge it has; the eye; and what is drawn.
typedef struct { const char *form, *name, *c[6], *drawn; double gloss; } Coat1;
static const Coat1 COATS[] = {
    {"snake", "green", {"#4f7a2a", "#6f9a3c", "#c9cf8a", "#33521c", "#2a4218", "#b98a2a"}, "plain", .55}, {"snake", "garter", {"#2d2b20", "#3a3a28", "#b7b48a", "#cfc065", "#1b1a12", "#8a5a22"}, "stripes", .45},
    {"snake", "corn", {"#b5652a", "#c98242", "#d9d2c0", "#8c2f16", "#2a130b", "#b3491c"}, "blotches", .6}, {"snake", "coral", {"#a82318", "#a82318", "#b0392a", "#15120f", "#d6b64a", "#1a1512"}, "bands", .8},
    {"snake", "black", {"#191a1c", "#212225", "#4a4c50", "#0d0d0e", "#0d0d0e", "#2a2320"}, "plain", .75}, {"snake", "brown", {"#5a452f", "#745b3e", "#bda987", "#38281a", "#241a11", "#8a6430"}, "blotches", .4},
    {"python", "python", {"#8f7340", "#a68b54", "#d5c9a4", "#4a321a", "#e0cf9a", "#8d6a30"}, "net", .6}, {"python", "albino", {"#e6c860", "#ecdca0", "#f2ecd8", "#e8a02c", "#f6f0e0", "#b8303a"}, "net", .6},
    {"python", "green", {"#3f8a34", "#58a040", "#cdd08a", "#d9dcc0", "#3f8a34", "#b9a23a"}, "speckle", .6}, {"python", "black", {"#211f1e", "#2c2927", "#8d8578", "#0f0e0d", "#5a4a34", "#5f4422"}, "net", .75},
    {"python", "sand", {"#a88a58", "#bfa272", "#ded0ac", "#7a5630", "#4e3519", "#a07a3a"}, "blotches", .45},
    {"viper", "adder", {"#7d7666", "#8f8876", "#4b463d", "#221c18", "#a49c88", "#a8421c"}, "zigzag", .3}, {"viper", "gaboon", {"#8d6f52", "#a78a6c", "#cbb799", "#4a2e24", "#d8c9a8", "#a39070"}, "diamonds", .28},
    {"viper", "green", {"#4d8a30", "#69a441", "#c6cf7c", "#2c5a26", "#39702a", "#c9a02a"}, "speckle", .4}, {"viper", "sand", {"#b4935f", "#c6a87a", "#e2d2b0", "#8a6238", "#6d4a28", "#a98a50"}, "blotches", .25},
    {"viper", "black", {"#1d1c1d", "#272627", "#3d3b3a", "#0f0f10", "#0f0f10", "#a33a18"}, "plain", .45},
    {"rattler", "diamond", {"#8f7a5a", "#a6906c", "#d8c8a6", "#4c3524", "#e2d6b6", "#a68a4c"}, "diamonds", .3}, {"rattler", "sand", {"#b59468", "#c4a67c", "#e2d3b4", "#92693f", "#d9c79f", "#b0935a"}, "blotches", .28},
    {"rattler", "black", {"#26231f", "#38332c", "#8a7a55", "#12100e", "#5f5334", "#8a6a30"}, "diamonds", .4}, {"rattler", "adder", {"#76695a", "#8b7d6b", "#c9b99c", "#332720", "#a99a80", "#a3823e"}, "zigzag", .3},
    {"cobra", "olive", {"#6b5a35", "#7f6d44", "#cdbb8c", "#3f331d", "#a08c5a", "#4a3216"}, "plain", .55}, {"cobra", "king", {"#3b3524", "#4b4430", "#c0a35c", "#cbb47c", "#1f1b12", "#8a6a2c"}, "bands", .55},
    {"cobra", "black", {"#17171a", "#1f2023", "#5a5246", "#0b0b0c", "#0b0b0c", "#241a14"}, "plain", .8}, {"cobra", "sand", {"#a8884f", "#bb9c66", "#ddcda2", "#80602f", "#5f451f", "#54381a"}, "bands", .5},
    {"worm", "earth", {"#7a4238", "#9a5f50", "#b98474", "#8f5244", "#6b372e", "#000000"}, "plain", .75}, {"worm", "pink", {"#b06a62", "#c98a80", "#dcaaa0", "#a5605a", "#94504a", "#000000"}, "plain", .8},
    {"worm", "black", {"#2a2224", "#3a3032", "#5a4c4a", "#201a1b", "#151112", "#000000"}, "plain", .85}, {"worm", "leech", {"#2c3320", "#4a4f2c", "#8a6a34", "#7a2a18", "#1a1f12", "#000000"}, "stripes", .9},
    {"sandworm", "sand", {"#8a6d4a", "#a3845c", "#c0a680", "#5e4830", "#5c2a24", "#000000"}, "plain", .1}, {"sandworm", "flesh", {"#7d4238", "#96574a", "#b98270", "#562a24", "#7a1c1c", "#000000"}, "plain", .35},
    {"sandworm", "ash", {"#4a4744", "#625e59", "#8b857c", "#2b2927", "#6a2018", "#000000"}, "plain", .12}, {"sandworm", "jungle", {"#4d5a30", "#69703f", "#a59a6c", "#2f3a20", "#6d2430", "#000000"}, "plain", .3},
    {"tentacle", "red", {"#7c2a20", "#9b3f2e", "#d8a48c", "#4f1712", "#e4bca4", "#000000"}, "plain", .8}, {"tentacle", "purple", {"#4a2a4e", "#653c64", "#b993a8", "#2c1730", "#cdaab4", "#000000"}, "plain", .8},
    {"tentacle", "green", {"#3a4a2c", "#50623a", "#a9a878", "#1f2c1a", "#c0bb92", "#000000"}, "plain", .8}, {"tentacle", "grey", {"#4a4d50", "#62666a", "#a8a7a2", "#2b2d30", "#c2bfb8", "#000000"}, "plain", .75},
    {"tentacle", "black", {"#191a1e", "#24262b", "#5a5558", "#0c0d0f", "#7c7070", "#000000"}, "plain", .85}, {"tentacle", "pale", {"#a78f86", "#c0aaa0", "#e0d2c6", "#7d5f5a", "#d9b8b0", "#000000"}, "plain", .8},
    {"slime", "green", {"#3fae3a", "#3fae3a", "#2a7a2a", "#1c5a1e", "#9fe07a", "#000000"}, "plain", .95}, {"slime", "blue", {"#2f86c8", "#2f86c8", "#1c5a94", "#123f6c", "#8ad0f0", "#000000"}, "plain", .95},
    {"slime", "pink", {"#d85a94", "#d85a94", "#a03468", "#74224a", "#f4a8c8", "#000000"}, "plain", .95}, {"slime", "purple", {"#7a48b8", "#7a48b8", "#522c86", "#381c60", "#b894e0", "#000000"}, "plain", .95},
    {"slime", "amber", {"#d08a1e", "#d08a1e", "#96600e", "#6a4208", "#f0c060", "#000000"}, "plain", .95}, {"slime", "tar", {"#1a1716", "#1a1716", "#100e0e", "#080707", "#4a423c", "#000000"}, "plain", .95},
};
typedef struct { D3 back, side, belly, mark, rim, eye; Text drawn; double gloss; } Dress1;
#define HEX(c) made_hex(c)
static bool dressed(const SerpentKind *k, const SerpentLooks *l, Dress1 *o) {
    const Coat1 *of = NULL; const Text name = l->coat.n ? l->coat : recipe_words(k->coats[0] ? k->coats[0] : "");
    for (size_t i = 0; i < COUNT_OF(COATS) && !of; i++) if (!strcmp(COATS[i].form, k->name) && recipe_is(name, COATS[i].name)) of = &COATS[i];
    if (!of) return false;
    *o = (Dress1){HEX(of->c[0]), HEX(of->c[1]), HEX(of->c[2]), HEX(of->c[3]), HEX(of->c[4]), HEX(of->c[5]), recipe_words(of->drawn), of->gloss};
    if (l->color.is) { const D3 c = l->color.v; *o = (Dress1){.back = made_dim(c, .72), .side = c, .belly = made_to(c, d3(.80, .74, .58), .55), .mark = made_dim(c, .28), .rim = k->form == SERPENT_TENTACLE ? made_to(c, d3(.85, .62, .52), .6) : k->form == SERPENT_SLIME ? made_to(c, d3(1., 1., 1.), .5) : made_dim(c, .14), .eye = o->eye, .drawn = o->drawn, .gloss = o->gloss}; }
    if (l->belly.is) o->belly = l->belly.v;
    if (l->eyes.is) o->eye = l->eyes.v;
    if (l->drawn.is) o->drawn = l->drawn.v;
    return true;
}
bool serpent_colour(const RSerpent *r, const SerpentLooks *l, D3 *out) { Dress1 c; const SerpentKind *k = serpent_kind(r->kind); if (!k || !dressed(k, l, &c)) return false; *out = c.side; return true; }

typedef struct { RSerpents of; Dress1 c; const SerpentLooks *l; double r; uint32_t seed; } Own;     // r: half as thick, metres
static RField is_(const Own *o, RSerpentIs is) { return (RField){.is = FIELD_SERPENT, .serpent = {.of = o->of, .is_ = is, .drawn = is == SERPENT_IS_DRAWN ? o->c.drawn : T("")}}; }
#define IS(word) is_(o, SERPENT_IS_##word)
static RField shaped(RPatternKind kind, double size, D3 by, double warp, uint32_t seed) { RPattern p = made_pattern(kind, size); p.seed = seed; p.stretch = by; p.warp = warp; return made_noise(p); }
#define FBM(size, k) shaped(PATTERN_KIND_FBM, size, d3(1., 1., 1.), 0., o->seed + (k))
#define CELLS(size, k) shaped(PATTERN_KIND_CELLS, size, d3(1., 1., 1.), .3, o->seed + (k))
#define PLATE(c_, mask_) COAT(.color = ONE(c_), .mask = MAYBE(mask_))
#define SHADE(c_, mask_) COAT(.color = ONE(c_), .multiply = true, .mask = MAYBE(mask_))
#define CAVITY_(x) ((RField){.is = FIELD_CAVITY, .cavity = x})
#define ROUGHS(x) .rough = MAYBE(x), .metal = MAYBE(NUM(0.))

static void scales(Mem *m, const Own *o, RLayers *out) {
    const Dress1 c = o->c; const double r = o->r, columns = most((double)serpent_kind(o->of.p[0].kind)->columns, 12.), wide_ = 2.2 * r / columns * 2.; const RField each = IS(EACH), scale = IS(SCALE), belly = IS(BELLY), back = TURNED(belly);
    // Darker over its back than down its sides, pale below; clouded over many scales, and each scale a little its own.
    COAT(.color = RAMP(PLUS(IS(ROUND), BY(LESS(FBM(r * 1.6, 1), NUM(.5)), .22)), c.back, c.back, made_to(c.back, c.side, .6), c.side, made_to(c.side, c.belly, .35), c.belly), ROUGHS(NUM(.5)), .height = MAYBE(NUM(0.)));
    PLATE(c.belly, belly);
    const RField drawn = IS(DRAWN);
    PLATE(c.rim, TIMES(TIMES(STEPS(drawn, .32, .46), STEPS(drawn, .80, .58)), PLUS(BY(back, .8), NUM(.12))));
    PLATE(c.mark, TIMES(BY(STEPS(drawn, .54, .64), .94), PLUS(BY(back, .72), NUM(.22))));
    SHADE(d3(1.16, 1.14, 1.08), BY(TIMES(STEPS(drawn, .70, 1.), STEPS(FBM(r * .5, 2), .35, .7)), .8));      // a mark's middle is paler
    SHADE(d3(.66, .64, .62), BY(TIMES(STEPS(FBM(r * 1.1, 3), .50, .74), back), .5));
    SHADE(d3(.70, .69, .68), BY(STEPS(each, .45, 1.), .46));
    SHADE(d3(1.30, 1.28, 1.22), BY(STEPS(each, .40, 0.), .48));
    // Dark skin between them, and each paler to its free end; belly plates have a thin dark edge.
    SHADE(d3(.24, .22, .21), BY(TIMES(STEPS(scale, .34, .05), PLUS(BY(back, .62), NUM(.30))), .95));
    SHADE(d3(1.20, 1.18, 1.14), BY(TIMES(STEPS(scale, .80, 1.), back), .6));
    SHADE(d3(1.22, 1.20, 1.15), BY(IS(KEEL), .7));
    PLATE(made_dim(made_to(c.belly, c.side, .5), .55), BY(TIMES(STEPS(FBM(r * .42, 5), .60, .78), belly), .45));
    const double gloss = c.gloss * (1. - .6 * o->l->wear) + .35 * o->l->wet;
    COAT(ROUGHS(PLUS(PLUS(NUM(within(.62 - .36 * gloss, .10, .9)), BY(TURNED(scale), .20)), BY(LESS(FBM(r * .8, 6), NUM(.5)), .16))), .height = MAYBE(PLUS(PLUS(BY(scale, wide_ * .105), BY(IS(KEEL), wide_ * .075)), BY(shaped(PATTERN_KIND_FBM, wide_ * .12, d3(1., 1., 1.), 0., o->seed + 7), wide_ * .012))));
    // Round the eyes and along the lips.
    SHADE(d3(.42, .39, .37), BY(IS(EYE), .30));
    PLATE(d3(.012, .010, .009), IS(NOSTRIL));
    SHADE(d3(.50, .44, .42), BY(IS(LIP), .75));
    if (o->l->wear > 0.) {
        PLATE(made_to(c.side, d3(.52, .46, .38), .7), BY(TIMES(STEPS(scale, .75, 1.), STEPS(FBM(r * .9, 8), .42, .70)), .6 * o->l->wear));
        PLATE(d3(.21, .165, .115), BY(TIMES(PLUS(STEPS(scale, .5, .1), STEPS(IS(ROUND), .55, .9)), STEPS(FBM(r * 1.4, 9), .35, .75)), .55 * o->l->wear));
    }
}
static void eye(Mem *m, const Own *o, RLayers *out) {
    const D3 e = o->c.eye; const double ball = o->r * .11; const RField ring = IS(IRIS), rays = shaped(PATTERN_KIND_FBM, ball * .22, d3(1., 1., 1.), 0., o->seed + 21);
    // No white is seen of a snake's: the iris goes to the rim, flecked, with a paler line round the pupil.
    COAT(.color = RAMP(PLUS(ring, BY(LESS(rays, NUM(.5)), .75)), made_lit(e, 1.9), made_lit(e, 1.35), e, made_dim(e, .75), made_dim(e, .38), made_dim(e, .14)), ROUGHS(NUM(.05)), .height = MAYBE(NUM(0.)));
    PLATE(made_dim(e, .25), BY(STEPS(shaped(PATTERN_KIND_FBM, ball * .12, d3(1., 1., 1.), .5, o->seed + 22), .58, .72), .6));
    PLATE(d3(.003, .003, .003), IS(PUPIL));
}
static void flesh(Mem *m, const Own *o, D3 c, D3 deep, double r, RLayers *out) {
    const RField folds = shaped(PATTERN_KIND_RIDGE, r * .30, d3(1., 3., 1.), .8, o->seed + 31);
    COAT(.color = RAMP(FBM(r * .5, 32), made_to(c, deep, .45), c, made_lit(c, 1.2)), ROUGHS(PLUS(BY(FBM(r * .2, 33), .18), NUM(.14))), .height = MAYBE(PLUS(BY(folds, r * .012), BY(CELLS(r * .05, 34), r * .003))));
    PLATE(made_dim(deep, .8), BY(STEPS(shaped(PATTERN_KIND_VEINS, r * .35, d3(1., 1., 1.), .6, o->seed + 35), .84, .97), .30));
    PLATE(made_dim(deep, .22), BY(STEPS(((RField){.is = FIELD_AO, .ao = r * .9}), .70, .12), .92));
}
static void horn(Mem *m, const Own *o, D3 root, D3 tip, double r, RLayers *out) {
    COAT(.color = RAMP(PLUS(BY(((RField){.is = FIELD_AO, .ao = r}), .75), BY(FBM(r * .3, 41), .3)), root, made_to(root, tip, .7), tip), ROUGHS(PLUS(BY(FBM(r * .25, 42), .2), NUM(.20))), .height = MAYBE(BY(FBM(r * .08, 43), r * .002)));
}
static void worm(Mem *m, const Own *o, RLayers *out) {
    const Dress1 c = o->c; const double r = o->r; const RField ring = IS(SCALE), saddle = IS(HEAD), under = IS(ROUND);
    COAT(.color = RAMP(PLUS(under, BY(LESS(FBM(r * 2., 1), NUM(.5)), .3)), c.back, made_to(c.back, c.side, .5), c.side, c.belly), ROUGHS(NUM(.4)), .height = MAYBE(NUM(0.)));
    if (!recipe_is(c.drawn, "plain")) { const RField d = IS(DRAWN); PLATE(c.rim, BY(STEPS(d, .35, .5), .8)); PLATE(c.mark, BY(STEPS(d, .52, .64), .9)); }
    // Dark to its head, thin-skinned: the gut shows through along its back; the saddle paler and duller.
    SHADE(d3(.70, .62, .62), BY(STEPS(IS(ALONG), .70, 1.), .75));
    SHADE(d3(.66, .50, .50), BY(TIMES(STEPS(under, .10, .0), STEPS(FBM(r * 1.2, 2), .3, .7)), .55));
    PLATE(made_to(c.side, HEX("#d79a80"), .55), BY(saddle, .75));
    SHADE(d3(.55, .46, .45), BY(STEPS(ring, .75, .15), .75));
    SHADE(d3(1.16, 1.13, 1.12), BY(STEPS(ring, .75, 1.), .5));
    COAT(ROUGHS(PLUS(BY(TURNED(ring), .16), PLUS(BY(FBM(r * .7, 3), .22), NUM(within(.42 - .32 * c.gloss, .05, .8))))), .height = MAYBE(PLUS(BY(ring, r * .055), BY(FBM(r * .16, 4), r * .010))));
}
static void hide(Mem *m, const Own *o, RLayers *out) {
    const Dress1 c = o->c; const double r = o->r; const RField plate = IS(SCALE), under = IS(ROUND), knobs = CELLS(r * .16, 11), fine = CELLS(r * .045, 12), crack = shaped(PATTERN_KIND_VEINS, r * .30, d3(1., 1., 1.), .7, o->seed + 13);
    COAT(.color = RAMP(PLUS(under, BY(LESS(FBM(r * .9, 1), NUM(.5)), .55)), c.back, c.back, c.side, c.side, c.belly), ROUGHS(NUM(.8)), .height = MAYBE(NUM(0.)));
    PLATE(c.mark, BY(STEPS(FBM(r * .55, 2), .56, .76), .50));
    PLATE(made_to(c.side, c.belly, .7), BY(STEPS(FBM(r * .30, 3), .58, .80), .42));
    SHADE(d3(.36, .32, .30), BY(STEPS(plate, .70, .10), .85));
    SHADE(d3(.45, .41, .39), BY(STEPS(knobs, .20, .02), .6));
    SHADE(d3(.50, .46, .44), BY(STEPS(crack, .86, .97), .7));
    SHADE(d3(1.25, 1.21, 1.14), BY(TIMES(STEPS(knobs, .45, .85), STEPS(FBM(r * .22, 4), .40, .72)), .65));
    // Scars, and sand in all that is low.
    PLATE(made_to(c.belly, d3(.55, .36, .30), .45), BY(STEPS(shaped(PATTERN_KIND_VEINS, r * 1.5, d3(1., 1., 1.), .3, o->seed + 14), .955, .985), .55));
    COAT(ROUGHS(PLUS(BY(TURNED(knobs), .14), NUM(within(.86 - .55 * c.gloss, .2, .95)))), .height = MAYBE(PLUS(PLUS(BY(plate, r * .016), BY(STEPS(knobs, 0., .55), r * .012)), PLUS(BY(fine, r * .0035), BY(crack, r * -.006)))));
    if (recipe_is(o->l->coat, "sand") || !o->l->coat.n) COAT(.color = ONE(HEX("#b8976a")), .rough = MAYBE(NUM(.95)), .mask = MAYBE(BY(TIMES(STEPS(PLUS(BY(TURNED(plate), .8), CAVITY_(r * .05)), .35, .85), STEPS(FBM(r * .5, 5), .25, .6)), .75)));
}
static void tentacle(Mem *m, const Own *o, RLayers *out) {
    const Dress1 c = o->c; const double r = o->r; const RField under = IS(ROUND), folds = IS(SCALE), warts = CELLS(r * .16, 11), spots = shaped(PATTERN_KIND_SPOTS, r * .10, d3(1., 1., 1.), .4, o->seed + 12), thin = STEPS(IS(ALONG), .80, .98);
    COAT(.color = RAMP(PLUS(under, BY(LESS(FBM(r * .8, 1), NUM(.5)), .28)), c.back, c.back, made_to(c.back, c.side, .7), c.side, made_to(c.side, c.belly, .6), c.belly, c.belly), ROUGHS(NUM(.4)), .height = MAYBE(NUM(0.)));
    // Its colour lies in thousands of small sacks, close together over the back and few below.
    PLATE(c.mark, BY(TIMES(STEPS(spots, .15, .45), STEPS(under, .72, .40)), .62));
    PLATE(c.mark, BY(TIMES(STEPS(FBM(r * .42, 2), .53, .70), STEPS(under, .80, .45)), .55));
    PLATE(made_to(c.side, c.rim, .6), BY(TIMES(STEPS(CELLS(r * .55, 3), .50, .82), STEPS(under, .75, .35)), .30));
    SHADE(d3(.52, .46, .46), BY(STEPS(folds, .55, .05), .30));
    SHADE(d3(1.22, 1.18, 1.16), BY(STEPS(warts, .55, .95), .5));
    PLATE(made_to(c.side, c.belly, .35), BY(thin, .35));
    SHADE(d3(.40, .34, .34), BY(TIMES(STEPS(IS(SUCKER), .18, .50), STEPS(under, .5, .7)), .65));
    COAT(ROUGHS(PLUS(BY(FBM(r * .35, 4), .26), NUM(within(.40 - .30 * c.gloss, .05, .8)))), .height = MAYBE(PLUS(PLUS(BY(folds, r * .012), BY(STEPS(warts, .35, .95), r * .018)), BY(CELLS(r * .035, 5), r * .0035))));
}
static void sucker(Mem *m, const Own *o, RLayers *out) {
    const Dress1 c = o->c; const double r = o->r; const RField at = IS(SUCKER);
    // Pale, darker in the cup, with a hard horn-coloured ring.
    COAT(.color = RAMP(PLUS(at, BY(LESS(FBM(r * .18, 6), NUM(.5)), .18)), made_to(c.side, c.belly, .5), made_to(c.rim, c.belly, .3), c.rim, made_to(c.rim, c.mark, .35), made_to(c.rim, c.mark, .70), c.mark), ROUGHS(PLUS(BY(FBM(r * .1, 7), .2), NUM(.14))), .height = MAYBE(BY(CELLS(r * .025, 8), r * .003)));
    PLATE(HEX("#c79a5a"), BY(TIMES(STEPS(at, .60, .64), STEPS(at, .74, .68)), .55));
}
static void slime(Mem *m, const Own *o, RLayers *out) {
    const Dress1 c = o->c; const double r = o->r;
    COAT(.color = RAMP(FBM(r * .8, 1), made_to(c.side, c.back, .5), made_to(c.side, c.rim, .18), made_to(c.side, c.rim, .40)), ROUGHS(PLUS(BY(FBM(r * .5, 2), .10), NUM(.03))), .height = MAYBE(PLUS(BY(FBM(r * .55, 3), r * .030), BY(STEPS(shaped(PATTERN_KIND_SPOTS, r * .16, d3(1., 1., 1.), .2, o->seed + 4), .2, .9), r * .010))));
    // Where it lies on the ground it has taken up dirt.
    PLATE(made_dim(c.mark, .8), BY(TIMES(STEPS(IS(ALONG), .10, 0.), STEPS(FBM(r * .2, 5), .35, .65)), .55));
}
static void core(Mem *m, const Own *o, RLayers *out) {
    const Dress1 c = o->c; const double r = o->r;
    COAT(.color = RAMP(FBM(r * .22, 6), c.mark, c.belly, made_to(c.belly, c.rim, .45)), ROUGHS(NUM(.35)), .height = MAYBE(BY(CELLS(r * .12, 7), r * .02)));
}
/// All of them are in one figure; those of one kind are of one coat, which is that of the first.
bool serpent_painted(Mem *m, const RSerpent *of, size_t n, const SerpentLooks *l, RTextMats *all) {
    for (size_t i = 0; i < n; i++) {
        const SerpentKind *k = serpent_kind(of[i].kind); Own own = {.l = l, .r = of[i].thick * .5, .seed = l->seed * 131}; const Own *o = &own;
        if (!k || k->form == SERPENT_ROW) continue;
        // A coat of another kind that is in the same figure: its own first one.
        SerpentLooks usual = *l; usual.coat = T("");
        if (!dressed(k, l, &own.c)) (void)dressed(k, &usual, &own.c);
        // What has the same stuffs is painted at once.
        for (size_t j = 0; j < n; j++) { const SerpentKind *other = serpent_kind(of[j].kind); if (other && other->form == k->form) PUSH(m, own.of, of[j]); }
        for (uint32_t p = 0; p < SERPENT_PIECES; p++) {
            const char *name = serpent_stuff(&of[i], p); RLayers one = {0}, *out = &one; bool had = !name;
            for (size_t j = 0; j < all->n && !had; j++) had = recipe_is(all->p[j].a, name);
            if (had) continue;
            const double r = own.r;
            switch (p) {
                case SERPENT_SKIN: switch (k->form) { case SERPENT_SNAKE: scales(m, o, out); break; case SERPENT_WORM: worm(m, o, out); break; case SERPENT_MAW: hide(m, o, out); break; case SERPENT_TENTACLE: tentacle(m, o, out); break; case SERPENT_SLIME: slime(m, o, out); break; case SERPENT_ROW: default: break; } break;
                case SERPENT_EYE: eye(m, o, out); break;
                case SERPENT_MOUTH: if (k->form == SERPENT_MAW) flesh(m, o, own.c.rim, made_dim(own.c.rim, .35), r, out); else flesh(m, o, HEX("#c98f88"), HEX("#7a3034"), r * .9, out); break;
                case SERPENT_TEETH: case SERPENT_JAW_TEETH: case SERPENT_FANG_L: case SERPENT_FANG_R: if (k->form == SERPENT_MAW) horn(m, o, HEX("#4a3322"), HEX("#c9b48c"), r * .2, out); else horn(m, o, HEX("#cbb58e"), HEX("#efe8d6"), r * .15, out); break;
                case SERPENT_TONGUE: COAT(.color = RAMP(FBM(r * .1, 51), HEX("#1a1012"), HEX("#33191c")), ROUGHS(NUM(.25)), .height = MAYBE(NUM(0.))); break;
                case SERPENT_SUCKERS: sucker(m, o, out); break;
                case SERPENT_RATTLE: horn(m, o, HEX("#4c3a22"), HEX("#b79a66"), r * .3, out); break;
                case SERPENT_CORE: core(m, o, out); break;
                default: break;
            }
            PUSH(m, *all, (RTextMat){recipe_words(name), {one}});
        }
    }
    return true;
}
