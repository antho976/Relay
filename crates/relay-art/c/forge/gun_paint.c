// How a gun is painted: its steel by its finish, what the hand holds with a grip to it, all worn at the edges. The words of src/tex are
// those of c/mats/ready.h.
#include "forge/gun_said.h"
#undef PART                                                                 // that of lists; here it is the field of that name
#include "mats/ready.h"

/// What all coats of one gun share: how used it is, and noise of its own seed.
typedef struct { double wear; uint32_t seed; } Hand;
#define H(c) made_hex(c)
#define SAID(x) .rough = MAYBE(NUM(x))
#define MADE_OF(kind_, size_, ...) ({ RPattern p_ = made_pattern(kind_, size_); __VA_ARGS__ made_noise(p_); })

/// Lines both ways over what the hand holds, cut on the slant: 1 on the diamonds, 0 in the grooves.
static RField diamonds(Mem *m, double step) {
    #define SLANT(s) WAVES(PLUS(AXIS(1), BY(AXIS(2), s)), step)
    // The lower of the two: a point on each, straight sides, a sharp groove between.
    return STEPS(made_op(m, FIELD_HOW_MIN, SLANT(0.62), SLANT(-0.62)), 0.04, 0.96);
    #undef SLANT
}
/// A coat with the last millimetre of its stuff on it, that so large: what is baked on an alloy is as thin as a breath.
static RLayer finer(const char *tile, double size, RLayer l) { l.grain = made_grain(tile, size); return l; }
#define TILED(tile, ...) finer(tile, 1., LAYER(__VA_ARGS__))

static RField cloud(const Hand *o, double size, uint32_t k) { return MADE_OF(PATTERN_KIND_FBM, size, p_.octaves = 4; p_.rough = 0.6; p_.seed = o->seed * 7919u + k;); }
/// A cloud about nothing, so much of it.
static RField stir(Mem *m, const Hand *o, double size, uint32_t k, double by) { return BY(PLUS(cloud(o, size, k), NUM(-0.5)), by); }
/// How much hands, cloth and a holster are at an edge: outer corners more than those of a slot, some lengths of one all day and others
/// hardly, and most what is worked by hand.
static RField touched(Mem *m, const Hand *o) {
    return TIMES(TIMES(PLUS(BY(STANDS(0.012), 0.75), NUM(0.25)), PLUS(BY(MARKED("use"), 0.45), NUM(0.70))), PLUS(BY(STEPS(cloud(o, 0.030, 1), 0.36, 0.66), 0.75), NUM(0.30)));
}
/// Where that has taken the coat off: a line along the very edge, broken, no wider than `wide` when it is much used.
static RField bare(Mem *m, const Hand *o, double wide) {
    double w = o->wear, at = 0.66 - 0.44 * w;
    return BY(STEPS(PLUS(PLUS(BY(TIMES(RIM(wide * (0.55 + 0.9 * w)), touched(m, o)), 1.25), stir(m, o, 0.0150, 2, 0.50)), stir(m, o, 0.0030, 4, 0.16)), at, at + 0.20), least(w * 5., 1.));
}
/// Round that, wider and softer: where the coat is so thin that what is under it greys it.
static RField thin(Mem *m, const Hand *o, double wide) {
    double w = o->wear, at = 0.50 - 0.40 * w;
    return BY(STEPS(PLUS(PLUS(BY(TIMES(RIM(wide * (0.8 + 1.2 * w)), touched(m, o)), 1.25), stir(m, o, 0.0150, 2, 0.50)), stir(m, o, 0.0040, 7, 0.20)), at, at + 0.42), least(w * 4., 1.));
}
/// Beside that and before it: where a thing is only rubbed smooth.
static RField rubbed(Mem *m, const Hand *o) {
    double w = o->wear;
    return STEPS(PLUS(TIMES(PLUS(BY(RIM(0.0035), 0.7), BY(MARKED("use"), 0.55)), touched(m, o)), stir(m, o, 0.012, 5, 0.35)), 0.34 - 0.20 * w, 0.80 - 0.20 * w);
}
/// Thin scratches: a few, and together where it was knocked or set down.
static RField scratches(Mem *m, const Hand *o, uint32_t k) {
    #define LOT(size, wide_, k_) MADE_OF(PATTERN_KIND_SCRATCHES, size, p_.share = 0.10 + 0.45 * o->wear; p_.wide = wide_; p_.seed = o->seed * 31u + (k_);)
    return BY(TIMES(MOST(LOT(0.041, 0.00022, k), BY(LOT(0.017, 0.00016, k + 1), 0.7)), STEPS(cloud(o, 0.045, k + 2), 0.52, 0.72)), 0.2 + 0.7 * o->wear);
    #undef LOT
}
/// Old oil and dust where nothing wipes it off: along the foot of every step, in cuts and round what stands on it.
static RLayer grime_of(Mem *m, const Hand *o, D3 c, double by) {
    RField low = PLUS(PLUS(BY(((RField){.is = FIELD_CREASE, .crease = 0.0022}), 0.75), BY(CAVITY(0.0035), 0.55)), BY(STEPS(TURNED(AO(0.02)), 0.35, 1.), 0.3));
    return LAYER(.color = ONE(c), SAID(0.80), .metal = MAYBE(NUM(0.)),
        .mask = MAYBE(BY(STEPS(PLUS(PLUS(low, stir(m, o, 0.012, 3, 0.6)), stir(m, o, 0.0025, 6, 0.3)), 0.28, 1.05), (0.22 + 0.65 * o->wear) * by)));
}
static RLayer grime(Mem *m, const Hand *o, const char *c, double by) { return grime_of(m, o, H(c), by); }
/// The same on dark steel: oil and soot, which take light away and lay no dust on it. A brown that is no metal shone brighter than the metal,
/// and each cut of a slide was a pale stripe.
static RLayer soot(Mem *m, const Hand *o, double by) {
    RLayer l = grime(m, o, "#000000", by);
    l.color = ONE(d3(0.20, 0.18, 0.16)); l.multiply = true; l.metal = NULL; l.rough = MAYBE(NUM(0.62));
    return l;
}
/// One even coat: its tone hardly moves over it, its shine a little more.
static RLayer even(Mem *m, const Hand *o, D3 c, double rough, double metal, uint32_t k) {
    return LAYER(.color = RAMP(cloud(o, 0.060, k), made_lit(c, 0.92), c, made_lit(c, 1.07)), .rough = MAYBE(PLUS(stir(m, o, 0.035, k + 1, 0.10), NUM(rough))), .metal = MAYBE(NUM(metal)));
}

/// Light alloy, blasted and sprayed: dead matt, even, with the least of a tooth. Bright metal where it is through.
static RLayers sprayed(Mem *m, const Hand *o, D3 c, double rough, D3 under) {
    RLayer coat_ = finer("sprayed", 0.35, even(m, o, c, rough, 0., 10));
    coat_.height = MAYBE(BY(MADE_OF(PATTERN_KIND_FBM, 0.0011, p_.octaves = 2; p_.seed = 13;), 1.4e-5));
    return LAYERS(coat_,
        // Hands polish it before they take it off.
        LAYER(.color = ONE(made_lit(c, 1.12)), SAID(rough - 0.17), .mask = MAYBE(BY(rubbed(m, o), 0.8))),
        LAYER(.color = ONE(made_lit(c, 1.9)), SAID(rough - 0.05), .mask = MAYBE(BY(scratches(m, o, 12), 0.55))),
        grime(m, o, "#4b443a", 0.7),
        // Worn to a grey sheen first, and only on the very edge through.
        LAYER(.color = ONE(made_to(c, under, 0.34)), SAID(rough - 0.08), .metal = MAYBE(NUM(0.45)), .mask = MAYBE(BY(thin(m, o, 0.0022), 0.75))),
        TILED("polished", .color = ONE(under), SAID(0.34), .metal = MAYBE(NUM(1.)), .mask = MAYBE(bare(m, o, 0.0012))));
}
/// Steel under a skin made on it, blued or blackened: deep, even, the lines it was ground in so fine that only the light on them tells
/// which way they go.
static RLayers skinned(Mem *m, const Hand *o, D3 c, double rough, D3 under) {
    return LAYERS(finer("machined", 1., even(m, o, c, rough, 0.92, 10)),
        // Gone thin where it is carried: brown first, then grey.
        LAYER(.color = ONE(made_to(made_lit(c, 2.3), H("#6b625a"), 0.45)), SAID(most(rough - 0.05, 0.2)), .mask = MAYBE(BY(rubbed(m, o), 0.25 + 0.6 * o->wear))),
        LAYER(.color = ONE(made_lit(under, 0.62)), SAID(rough + 0.06), .mask = MAYBE(BY(scratches(m, o, 12), 0.6))),
        soot(m, o, 0.9),
        LAYER(.color = ONE(made_to(made_lit(under, 0.5), c, 0.35)), SAID(rough), .mask = MAYBE(BY(thin(m, o, 0.0016), 0.8))),
        TILED("polished", .color = ONE(under), SAID(0.27), .metal = MAYBE(NUM(1.)), .mask = MAYBE(bare(m, o, 0.0007))));
}
/// Bare steel that is oiled and slid on: ground along the gun, duller and browner where nothing touches it.
static RLayers bright(Mem *m, const Hand *o, D3 c, double rough) {
    return LAYERS(finer("machined", 1., even(m, o, c, rough, 1., 21)),
        LAYER(.color = ONE(made_to(made_lit(c, 0.55), H("#5b4a38"), 0.35)), SAID(rough + 0.14),
            .mask = MAYBE(BY(STEPS(PLUS(PLUS(BY(STEPS(TURNED(AO(0.02)), 0.10, 0.75), 0.7), BY(((RField){.is = FIELD_CREASE, .crease = 0.004}), 0.4)), stir(m, o, 0.022, 23, 0.8)), 0.25, 0.9), 0.35 + 0.45 * o->wear))),
        LAYER(.color = ONE(made_lit(c, 0.8)), SAID(rough + 0.16), .mask = MAYBE(BY(scratches(m, o, 24), 0.8))),
        grime(m, o, "#1b1511", 1.1),
        TILED("polished", .color = ONE(made_lit(c, 1.12)), SAID(most(rough - 0.10, 0.14)), .mask = MAYBE(BY(STEPS(PLUS(TIMES(RIM(0.0012), touched(m, o)), stir(m, o, 0.012, 5, 0.3)), 0.30, 0.75), 0.6))));
}
/// Steel baked in bone and charcoal: blue, straw and brown run into each other in clouds, hard and glossy; grey where it is carried.
static RLayers cased(Mem *m, const Hand *o) {
    RField run = STEPS(MADE_OF(PATTERN_KIND_FBM, 0.022, p_.octaves = 3; p_.rough = 0.5; p_.warp = 0.6; p_.seed = o->seed + 70u;), 0.18, 0.82);
    RLayers v = skinned(m, o, H("#4c5058"), 0.27, H("#a3a09b"));
    v.p[0].color = RAMP(run, H("#39424f"), H("#4b525c"), H("#625f58"), H("#5b4e45"), H("#464a53"));
    v.p[1].color = ONE(H("#77746e"));
    return v;
}
/// Moulded: a fine even grain over all of it, polished off where it is carried, scuffed grey at its corners.
static RLayers moulded(Mem *m, const Hand *o, const char *tile, D3 c, double rough) {
    RLayer coat_ = finer(tile, 1., even(m, o, c, rough, 0., 30));
    coat_.height = MAYBE(BY(LESS(NUM(1.), MADE_OF(PATTERN_KIND_CELLS, 0.0011, p_.seed = 31;)), 4.5e-5));
    return LAYERS(coat_, LAYER(SAID(rough - 0.17), .mask = MAYBE(BY(rubbed(m, o), 0.6)), .fill = 0.6),
        LAYER(.color = ONE(made_to(made_lit(c, 2.2), H("#8d8b86"), 0.18)), SAID(rough + 0.08), .mask = MAYBE(MOST(BY(bare(m, o, 0.0011), 0.7), BY(scratches(m, o, 33), 0.5))), .fill = 0.5),
        grime_of(m, o, made_to(made_lit(c, 1.5), H("#6a6152"), 0.30), 0.55));
}

/// What is cut or moulded into the panel a hand closes on, each kind of gun its own, 0 to 1.
static RField hold(Mem *m, const Gun *g, double lean) {
    double turn = drad(lean), s = sin(turn), c = cos(turn);
    // Down the grip and across it.
    RField down = PLUS(BY(AXIS(2), c), BY(AXIS(1), -s)), over = PLUS(BY(AXIS(1), c), BY(AXIS(2), s)), points = TURNED(MADE_OF(PATTERN_KIND_CELLS, 0.0016, p_.seed = g->seed + 5u;));
    // Square points in rows; bars across, fine points between; round studs, every other row between those of the last; slanted bars.
    if (like(g->kind, "pistol")) return TIMES(STEPS(WAVES(down, 0.0017), 0.15, 0.75), STEPS(WAVES(over, 0.0017), 0.15, 0.75));
    if (like(g->kind, "rifle")) return TIMES(STEPS(WAVES(down, 0.0062), 0.30, 0.55), PLUS(BY(STEPS(points, 0.10, 0.70), 0.35), NUM(0.65)));
    if (like(g->kind, "smg")) return STEPS(TIMES(WAVES(PLUS(down, over), 0.0042), WAVES(PLUS(down, BY(over, -1.)), 0.0042)), 0.28, 0.62);
    if (like(g->kind, "sniper")) return STEPS(WAVES(PLUS(down, BY(over, 0.45)), 0.0050), 0.25, 0.6);
    return STEPS(points, 0.15, 0.80);
}

/// What is cut into the sides of a grip: the panel, and the two lines that frame it.
typedef struct { bool is; RField on, frame; } Panel;
/// From a number that falls evenly across its edge, where that is `at`, `line` for the breadth of a line in that.
static Panel panel(Mem *m, RField v, double at, double line) {
    #define GROOVE(a) TIMES(STEPS(v, (a) - line, (a) - line * 0.3), STEPS(v, (a) + line, (a) + line * 0.3))
    double second = at - line * 3.6;
    return (Panel){true, STEPS(v, at + line * 0.4, at + line), MOST(GROOVE(at), GROOVE(second))};
    #undef GROOVE
}
static bool point_of(const GunFrame *f, const char *name, D3 *out) {
    for (size_t i = 0; i < f->points.n; i++) if (like(f->points.p[i].name, name)) { *out = gun_place(f->points.p[i].at, f->hold); return true; }
    return false;
}
/// A long round panel on each side of a grip, a hand's place round the middle of it.
static Panel place_of(Mem *m, const GunFrame *f) {
    D3 c;
    if (!point_of(f, "grip_main", &c)) return (Panel){0};
    // Down the grip as it leans, on its two sides.
    D3s points = MANY_OF(D3s, 34, i, ({ double k = (double)((int)(i / 2) - 8) * 0.15; d3(c.c[0] + (i % 2 ? -1. : 1.) * 0.0155, c.c[1] + 0.0052 * k, c.c[2] - 0.0165 * k); }));
    return panel(m, (RField){.is = FIELD_NEAR, .near = {points, 0.019}}, 0.36, 0.022);
}
/// The panels cut into a long wooden stock, on both sides where the hands go: 1 in one, 0 off it.
static Panel panels(Mem *m, const Gun *g, const GunFrame *f) {
    const char *k = g->kind; D3 c;
    RField side = STEPS(MOST(((RField){.is = FIELD_FACING, .facing = {{1., 0., 0.}}}), ((RField){.is = FIELD_FACING, .facing = {{-1., 0., 0.}}})), 0.50, 0.62);
    // How far along it from a hand's place, how low and how high.
    #define ONE_OF(long_, low, high) PLUS(BY(((RField){.is = FIELD_ROOM, .room = {{{-0.1, c.c[1] - (long_), c.c[2] + (low)}}, {{0.1, c.c[1] + (long_), c.c[2] + (high)}}}}), -1.), BY(PLUS(side, NUM(-1.)), 0.1))
    RField fore, wrist, both; bool ahead = false, behind = false, shotgun = like(k, "shotgun");
    if ((shotgun || like(k, "sniper") || like(k, "rifle")) && point_of(f, "grip_off", &c)) { ahead = true; fore = shotgun ? ONE_OF(0.046, 0.005, 0.0185) : ONE_OF(0.046, 0.006, 0.026); }
    if ((shotgun || like(k, "pump")) && like(g->stock, "classic") && point_of(f, "grip_main", &c)) { behind = true; wrist = shotgun ? ONE_OF(0.026, -0.010, 0.012) : ONE_OF(0.021, -0.017, 0.010); }
    #undef ONE_OF
    if (ahead && behind) both = MOST(fore, wrist); else if (ahead) both = fore; else if (behind) both = wrist; else return (Panel){0};
    return panel(m, both, 0., 0.0005);
}

typedef struct { Mem *m; const Gun *g; const GunFrame *f; Hand o; double lean; D3 poly, metal; const char *skin; double skin_rough; } Coats;
/// A ready material's coats, as worn as the gun is.
static MatsLook look(const Coats *k, uint32_t seed) {
    MatsLook l = mats_usual(); double w = k->g->wear;
    l.wear = w; l.dirt = 0.10 + 0.4 * w; l.age = 0.10 + 0.4 * w; l.seed = k->g->seed + seed; l.rust = (RRealOpt){true, 0.};
    return l;
}
static RLayers ready(const Coats *k, const char *name, const MatsLook *l) { RLayers v = {0}; (void)mats_made(k->m, recipe_words(name), l, &v); return v; }
static RLayers steel(const Coats *k) { return k->skin ? skinned(k->m, &k->o, H(k->skin), k->skin_rough, H("#8d8b87")) : bright(k->m, &k->o, k->metal, 0.33); }
/// Pushed onto a coat where the hand is.
static RLayers polymer(const Coats *k, bool held) {
    Mem *m = k->m; RLayers v = moulded(m, &k->o, "plastic", k->poly, 0.68);
    if (held) mats_put_in(m, &v, 1, LAYER(SAID(0.74), .height = MAYBE(BY(hold(m, k->g, k->lean), 3.4e-4))));
    return v;
}
static RLayers rubber(const Coats *k, bool held) {
    Mem *m = k->m; RLayers v = moulded(m, &k->o, "rubber", H("#171716"), 0.86);
    if (held) mats_put_in(m, &v, 1, LAYER(.height = MAYBE(BY(diamonds(m, 0.0030), 4.0e-4))));
    return v;
}
static RLayers wooden(const Coats *k, Panel on) {
    Mem *m = k->m; MatsLook l = look(k, 6);
    l.kind = (RTextOpt){true, recipe_words("walnut")}; l.rough = (RRealOpt){true, 0.48}; l.scale = 0.62; l.wear = 0.6 * k->g->wear;
    RLayers v = ready(k, "wood", &l);
    // Oiled, sanded and handled for years: its pores are felt, no furrow is.
    for (size_t i = 0; i < v.n; i++) if (v.p[i].height) v.p[i].height = MAYBE(BY(*v.p[i].height, 0.3));
    if (on.is) {
        RField cut = diamonds(m, 0.0021);
        ADD(v, .color = ONE(H("#2c190d")), SAID(0.62), .mask = MAYBE(BY(MOST(TIMES(on.on, STEPS(cut, 0.45, 0.02)), on.frame), 0.8)));
        ADD(v, .height = MAYBE(PLUS(BY(cut, 3.0e-4), NUM(-1.5e-4))), .mask = MAYBE(on.on));
        ADD(v, .height = MAYBE(NUM(-2.2e-4)), .mask = MAYBE(on.frame));
    }
    return v;
}
static RLayers ivory(const Coats *k, Panel on) {
    Mem *m = k->m; D3 c = H("#dccfb0"); RLayer first = even(m, &k->o, c, 0.32, 0., 51);
    first.color = RAMP(MADE_OF(PATTERN_KIND_FBM, 0.006, p_.octaves = 3; p_.stretch = d3(1., 1., 7.); p_.seed = k->g->seed + 50u;), made_lit(c, 0.84), c, made_lit(c, 1.08));
    RLayers v = LAYERS(first);
    if (on.is) { ADD(v, .height = MAYBE(BY(diamonds(m, 0.0032), 1.6e-4)), .mask = MAYBE(on.on)); ADD(v, .height = MAYBE(NUM(-1.6e-4)), .mask = MAYBE(on.frame)); }
    ADD(v, .color = ONE(H("#7a5a30")), .mask = MAYBE(BY(STEPS(PLUS(CAVITY(0.003), BY(STEPS(TURNED(AO(0.02)), 0.3, 1.), 0.6)), 0.1, 1.), 0.25 + 0.4 * k->g->wear)));
    return v;
}
/// Drawn brass that is carried and fired, not left in the rain: gone brown in clouds, bright where it is slid along. The ready one goes green
/// wherever it lies in shelter, and a round lies in shelter all its life.
static RLayers brass(const Coats *k) {
    Mem *m = k->m; const Hand *o = &k->o; D3 c = H("#cfa75f");
    return LAYERS(finer("polished", 1., even(m, o, c, 0.27, 1., 80)),
        LAYER(.color = ONE(made_to(made_lit(c, 0.62), H("#6a3f22"), 0.35)), SAID(0.40), .mask = MAYBE(BY(STEPS(PLUS(cloud(o, 0.018, 81), stir(m, o, 0.0035, 82, 0.35)), 0.46, 0.80), 0.30 + 0.45 * o->wear))),
        LAYER(.color = ONE(made_lit(c, 0.8)), SAID(0.42), .mask = MAYBE(BY(scratches(m, o, 83), 0.6))),
        grime(m, o, "#2a1c10", 0.8),
        LAYER(.color = ONE(made_lit(c, 1.12)), SAID(0.20), .mask = MAYBE(BY(STEPS(PLUS(TIMES(RIM(0.0012), touched(m, o)), stir(m, o, 0.012, 5, 0.3)), 0.30, 0.75), 0.5))));
}
static RLayers strap(const Coats *k) {
    MatsLook l = look(k, 12);
    l.color = (RD3Opt){true, H("#5a533a")}; l.weave = recipe_words("twill"); l.scale = 1.4;
    return ready(k, "cloth", &l);
}
static RLayers gear(const Coats *k) { Hand o = {k->g->wear * 0.6, k->o.seed}; return sprayed(k->m, &o, H("#222326"), 0.50, H("#a5a4a0")); }

static bool coats(const Coats *k, const char *of, RLayers *out) {
    Mem *m = k->m; const Gun *g = k->g; const Hand *o = &k->o; bool gold = like(g->finish, "gold");
    if (like(of, "Alloy")) *out = like(g->kind, "western") ? like(g->finish, "blued") ? cased(m, o) : steel(k) : gold ? bright(m, o, k->metal, 0.24)
        : sprayed(m, o, H(like(g->finish, "blued") ? "#33363b" : like(g->finish, "steel") ? "#8b8d8e" : like(g->finish, "tan") ? "#8d7a5b" : like(g->finish, "olive") ? "#50563c" : like(g->finish, "white") ? "#3a4048" : "#404246"), 0.50, H("#b3b2ad"));
    // What is painted by the pot has a black barrel; what is hung on a gun is black on any, and has not been on it as long.
    else if (like(of, "Steel") || like(of, "Barrel")) *out = steel(k);
    else if (like(of, "Gear")) *out = gear(k);
    else if (like(of, "Bright")) *out = bright(m, o, H("#b2b0ab"), 0.33);
    else if (like(of, "Polymer")) *out = polymer(k, false);
    else if (like(of, "Rubber")) *out = rubber(k, false);
    else if (like(of, "Wood")) *out = wooden(k, panels(m, g, k->f));
    else if (like(of, "Ivory")) *out = ivory(k, (Panel){0});
    else if (like(of, "Grip")) *out = like(g->grip, "rubber") ? rubber(k, true) : like(g->grip, "wood") ? wooden(k, place_of(m, k->f)) : like(g->grip, "ivory") ? ivory(k, place_of(m, k->f)) : polymer(k, true);
    else if (like(of, "Brass")) *out = brass(k);
    else if (like(of, "Mark")) *out = LAYERS(even(m, o, H("#c6c4bb"), 0.6, 0., 60));
    else if (like(of, "Dark")) *out = LAYERS(LAYER(.color = ONE(H("#08080a")), SAID(0.85), .metal = MAYBE(NUM(0.))));
    else if (like(of, "Shell")) *out = LAYERS(even(m, o, H("#9c241b"), 0.42, 0., 61), grime(m, o, "#1d1a16", 1.));
    else if (like(of, "Strap")) *out = strap(k);
    else return false;
    return true;
}

RTextMats gun_paint(Mem *m, const Gun *g, const GunFrame *f, const char *const *has, size_t n) {
    static const struct { const char *finish, *skin; double rough; const char *poly; } AS[] = {{"blued", "#25282f", 0.27, "#1f1f1e"}, {"steel", NULL, 0., "#232425"}, {"tan", "#4c4a48", 0.42, "#7b6a4e"},
        {"olive", "#48494a", 0.42, "#3f4531"}, {"white", "#484c54", 0.40, "#cfd1d0"}, {"gold", NULL, 0., "#1f2021"}, {"", "#393a3e", 0.34, "#1e1e1d"}};
    size_t as = 0;
    while (as + 1 < COUNT(AS) && !like(AS[as].finish, g->finish)) as++;
    Coats k = {.m = m, .g = g, .f = f, .o = {g->wear, g->seed}, .poly = H(AS[as].poly), .metal = H(like(g->finish, "gold") ? "#e3bb70" : "#a9a7a3"), .skin = AS[as].skin, .skin_rough = AS[as].rough,
        .lean = like(g->kind, "pistol") ? 17.5 : like(g->kind, "rifle") ? 21. : like(g->kind, "smg") ? 14. : like(g->kind, "sniper") ? 13. : 15.};
    RTextMats out = {0};
    for (size_t i = 0; i < n; i++) { RLayers l = {0}; if (coats(&k, has[i], &l)) PUSH(m, out, (RTextMat){recipe_words(has[i]), {l}}); }
    return out;
}

RTexture gun_texture(Mem *m, const Gun *g, const GunFrame *f, const char *const *has, size_t n, uint32_t size, RSpan span) {
    // About 0.4 mm a pixel on any of them: a small one at 2048 is three times as long in painting.
    if (!size) size = like(g->kind, "pistol") || like(g->kind, "revolver") || like(g->kind, "western") || like(g->kind, "flintlock") ? 1024 : 2048;
    RTexture t = {.mats = gun_paint(m, g, f, has, n), .size = size, .margin = size / 256 > 2 ? size / 256 : 2, .plain = true, .grain = 1., .green = GREEN_UNREAL, .out = TEX_OUT_GLB, .span = span};
    // What is looked at down the sights gets more; what is hidden or plain gets less.
    static const struct { const char *name; double much; } LESS_[] = {{"Dark", 0.3}, {"Strap", 0.6}, {"Shell", 0.6}};
    for (size_t k = 0; k < COUNT(LESS_); k++) for (size_t i = 0; i < n; i++) if (like(has[i], LESS_[k].name)) { PUSH(m, t.dense, (RTextReal){recipe_words(LESS_[k].name), LESS_[k].much}); break; }
    return t;
}
