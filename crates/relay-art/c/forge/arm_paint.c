// What a weapon is painted with: `painted` of src/star_arms.rs. The words of src/tex are those of c/mats/ready.h.
#include "forge/arm.h"
#undef PART                                                                 // those of lists; here they are what mats says
#undef ADD
#include "mats/ready.h"

const char *const forge_trims[FORGE_N_TRIMS] = {"brass", "gold", "silver", "bronze", "copper", "iron", "steel"};
static const struct { const char *of, *tone; double rough; } TRIMS[FORGE_N_TRIMS] = {{"brass", "#c49a45", 0.26}, {"gold", "#e2b55c", 0.22}, {"steel", "#d9d7d0", 0.24}, {"bronze", "#a9743f", 0.32}, {"copper", "#c9774f", 0.30}, {"iron", "#6d6a66", 0.45}, {"steel", "#b9bcc0", 0.28}};
#define H(c) made_hex(c)
#define SAID(x) MAYBE(NUM(x))
#define FBM(size_, seed_) MADE(PATTERN_KIND_FBM, size_, p_.seed = seed_;)
#define MADE(kind_, size_, ...) ({ RPattern p_ = made_pattern(kind_, size_); __VA_ARGS__ made_noise(p_); })
#define ADD_COAT(...) PUSH(m, *v, ((RLayer){__VA_ARGS__}))
#define IS_A(w) IS(a->weapon, w)
#define KIND(w) IS(a->kind, w)
#define PALE(r, g, b) ONE(d3(r, g, b))

/// What is cut into steel with gold let in: its ground eaten away and dark, what is drawn left standing.
static void etched(Mem *m, RDesign design, D3 tone, double rough, bool bare, RLayers *v) {
    double line = design.line; ROrnSet set = {.design = design, .place = {.is = ORN_PLACE_PANELS}}; ROrnSet *of = made_copy(m, &set, 1, sizeof set);
    #define DRAWN_IS(what) ((RField){.is = FIELD_ORNAMENT, .ornament = {of, what}})
    // Let into bright steel, or on a ground bitten dark.
    if (!bare) ADD_COAT(.color = RAMP(FBM(line * 5., 47), d3(0.030, 0.027, 0.024), made_dim(tone, 0.14)), .rough = SAID(0.62), .metal = SAID(0.55), .height = SAID(-0.00028), .mask = MAYBE(TIMES(DRAWN_IS(ORN_IS_GROUND), TURNED(DRAWN_IS(ORN_IS_MASK)))));
    ADD_COAT(.color = PALE(0.62, 0.62, 0.62), .mask = MAYBE(STEPS(DRAWN_IS(ORN_IS_OFF), line * 0.9, -line * 0.1)), .multiply = true);
    ADD_COAT(.color = RAMP(STEPS(DRAWN_IS(ORN_IS_CREST), 0., 0.35), made_dim(tone, 0.42), tone), .rough = MAYBE(PLUS(BY(FBM(line * 6., 31), 0.14), NUM(rough))), .metal = SAID(1.), .height = MAYBE(BY(DRAWN_IS(ORN_IS_CREST), line * 0.12)), .mask = MAYBE(DRAWN_IS(ORN_IS_MASK)));
    #undef DRAWN_IS
}

/// Where on it a place is, in metres, however it is carried (`lies` of an ArmMake: a mark goes from 0 to 1 over so much).
enum { LIES = 8 };
#define LAID_AT(which) BY(LESS(MARKED(which), NUM(0.5)), (double)LIES)

/// Boards that lie side by side: a thin gap every `wide` across x, never quite straight, its edges broken; and what is left where paint
/// came off beside it.
static void boards(Mem *m, double wide, bool painted, RLayers *v) {
    RField x = PLUS(LAID_AT("lay.u"), BY(LESS(FBM(0.09, 61), NUM(0.5)), 0.0024));
    if (painted) {
        RField torn = MADE(PATTERN_KIND_FBM, 0.060, p_.octaves = 5; p_.rough = 0.72; p_.warp = 0.4; p_.seed = 62;);
        // Broad where it has flaked, down to nothing along the seam.
        ADD_COAT(.color = RAMP(FBM(0.012, 63), H("#4a3521"), H("#8a6844")), .rough = SAID(0.8), .metal = SAID(0.), .height = SAID(-0.00022), .mask = MAYBE(STEPS(LESS(torn, BY(WAVES(x, wide), 0.95)), 0.525, 0.610)));
    }
    // Paint goes over a joint and cracks along it, a hair wide, open in lengths: a grey stripe lay over chips and all.
    if (painted) ADD_COAT(.color = PALE(0.12, 0.10, 0.08), .multiply = true, .height = SAID(-0.0009), .mask = MAYBE(TIMES(BY(STEPS(WAVES(x, wide), 0.0024, 0.0001), 0.85), STEPS(MADE(PATTERN_KIND_FBM, 0.050, p_.octaves = 4; p_.seed = 64;), 0.36, 0.56))));
    else ADD_COAT(.color = PALE(0.10, 0.08, 0.065), .multiply = true, .height = SAID(-0.0013), .mask = MAYBE(BY(STEPS(WAVES(x, wide), 0.0150, 0.0060), 0.92)));
}

static double odd(uint32_t i, uint32_t k, uint32_t seed) { return (double)((i * 73u + k * 151u + seed * 31u) % 101u) / 101.; }
/// One cut across a shield, a gouge.
static RField cut(Mem *m, uint32_t i, double w, double h, uint32_t seed) {
    double g = (odd(i, 1, seed) * 1.5 + 0.35) * (i % 2 == 0 ? 1. : -1.), s = sin(g), c = cos(g);
    // Nearer its rim than its middle, where blows land.
    double t = DTAU * ((double)i * 0.618 + odd(1, 5, seed)), px = cos(t) * w * 0.5 * (0.50 + 0.36 * odd(i, 2, seed)), pz = sin(t) * h * 0.5 * (0.46 + 0.30 * odd(i, 3, seed));
    RField dx = LESS(LAID_AT("lay.u"), NUM(px)), dz = LESS(LAID_AT("lay.v"), NUM(pz)), on = PLUS(BY(dx, c), BY(dz, s)), off = PLUS(BY(dx, -s), BY(dz, c));
    double long_ = 0.030 + 0.045 * odd(i, 4, seed);
    // Broad in its middle, nothing at its ends.
    RField end = STEPS(BY(MOST(on, BY(on, -1.)), 1. / long_), 1., 0.2);
    return TIMES(STEPS(LESS(MOST(off, BY(off, -1.)), BY(end, 0.0016)), 0.0006, -0.0008), STEPS(end, 0.02, 0.1));
}
/// What swords have done to a shield: cuts across it, each with pale wood in it.
static void cuts(Mem *m, double w, double h, uint32_t seed, RLayers *v) {
    RField all = cut(m, 0, w, h, seed);
    for (uint32_t i = 1; i < 7; i++) all = MOST(all, cut(m, i, w, h, seed));
    ADD_COAT(.color = RAMP(FBM(0.006, 71), H("#5b432b"), H("#a98a60")), .rough = SAID(0.82), .metal = SAID(0.), .height = SAID(-0.0011), .mask = MAYBE(all));
}

static double tone_of(int32_t i) { return (double)((i * 37 + 1100) % 23) / 22.; }
/// A tone of its own for each board, 0 to 1.
static RField planks(Mem *m, double wide, double across) {
    int32_t n = int_of(ceil(across / 2. / wide)); RField f = NUM(tone_of(-n - 1));
    for (int32_t i = -n; i <= n; i++) { double at = (double)i * wide; f = PLUS(f, BY(STEPS(LAID_AT("lay.u"), at - 0.002, at + 0.002), tone_of(i) - tone_of(i - 1))); }
    return f;
}

/// Where the second colour of a shield lies: 1 in it.
static bool device(Mem *m, Text field, double w, double h, double mid, RField *out) {
    RField x = LAID_AT("lay.u"), z = LESS(LAID_AT("lay.v"), NUM(mid)); const double e = 0.0006, q = 0.70710678118654752440;
    #define OVER(f, at) ({ double at_ = (at); STEPS(f, at_ - e, at_ + e); })
    #define STRIPE(f, half) ({ RField f_ = (f); double half_ = (half); TIMES(OVER(f_, -half_), TURNED(OVER(f_, half_))); })
    #define BOTH(a_, b_) ({ RField p_ = (a_), r_ = (b_); PLUS(TIMES(p_, r_), TIMES(TURNED(p_), TURNED(r_))); })
    RField r = OVER(x, 0.), l = OVER(z, 0.);
    if (IS(field, "halves")) *out = r;
    else if (IS(field, "quarters")) *out = BOTH(r, l);
    else if (IS(field, "cross")) *out = MOST(STRIPE(x, w * 0.095), STRIPE(z, w * 0.095));
    // A roof across it.
    else if (IS(field, "chevron")) { RField f = PLUS(z, BY(MOST(x, BY(x, -1.)), 0.95)); *out = STRIPE(LESS(f, NUM(h * 0.10)), w * 0.12); }
    else if (IS(field, "bands")) { RField f = BY(PLUS(z, x), q); *out = MOST(MOST(STRIPE(LESS(f, NUM(w * 0.25)), w * 0.085), STRIPE(f, w * 0.085)), STRIPE(PLUS(f, NUM(w * 0.25)), w * 0.085)); }
    // Eight rays from the middle, two colours in turn.
    else if (IS(field, "rays")) { RField one = BOTH(r, l), two = BOTH(OVER(BY(PLUS(x, z), q), 0.), OVER(BY(LESS(z, x), q), 0.)); *out = BOTH(one, two); }
    else return false;
    return true;
}

/// What is engraved, in the metal of its fittings.
static void engraved(Mem *m, const RArm *a, const ForgePaints *p, D3 tone, double rough, RLayers *v) {
    if (!p->engrave.is) return;
    Text f = p->engrave.v; double k = IS_A("shield") ? 2.2 : IS_A("crossbow") ? 0.62 : 1.;
    #define BORDER(...) ({ const Text b_[] = {__VA_ARGS__}; (RTexts){.p = made_copy(m, b_, COUNT(b_), sizeof *b_), .n = COUNT(b_), .cap = COUNT(b_)}; })
    #define DESIGN(...) ((RDesign){.gap = 0.004, .wide = 0.012, .high = -1., .seed = 1, __VA_ARGS__})
    // A long narrow blade has a tendril up each side of its ridge; a broad one a field of its own.
    if (IS_A("dagger") || IS_A("spear") || KIND("glaive") || KIND("partisan")) {
        k = IS_A("dagger") ? 1. : 1.5;
        Text fill = IS(f, "knot") ? W("knot") : IS(f, "star") ? W("lattice") : IS(f, "rose") || IS(f, "moon") || IS(f, "cross") ? W("vine") : W("filigree");
        RDesign d = DESIGN(.fill = {true, fill}, .line = 0.00072 * k, .size = 0.0130 * k); d.gap = 0.0013 * k; d.border = BORDER(W("line"));
        etched(m, d, tone, rough, true, v);
    // Horns that taper have no middle either.
    } else if (KIND("double")) {
        RDesign d = DESIGN(.fill = {true, W("vine")}, .line = 0.00085, .size = 0.022); d.gap = 0.0014; d.border = BORDER(W("line"));
        etched(m, d, tone, rough, true, v);
    // Round a boss there is no middle to put a rose in.
    } else if (KIND("buckler")) {
        RDesign d = DESIGN(.line = 0.0013, .size = 0.030); d.gap = 0.0020; d.border = BORDER(W("line"), IS(f, "knot") ? W("knot") : W("leaves"), W("line"));
        etched(m, d, tone, rough, false, v);
    } else {
        RDesign d = DESIGN(.fill = {true, W("filigree")}, .line = 0.00095 * k, .size = 0.030 * k); d.wide = 0.0050 * k; d.gap = 0.0014 * k; d.family = (RTextOpt){true, f}; d.border = BORDER(W("line"));
        etched(m, d, tone, rough, false, v);
    }
}

static MatsLook look_of(const RArm *a, const ForgePaints *p, uint32_t more) {
    MatsLook l = mats_usual();
    if (arm_fine(a) > 0) l.rust = (RRealOpt){true, 0.};
    l.wear = p->wear; l.dirt = p->dirt; l.age = p->age; l.seed = p->seed * 13u + more;
    return l;
}
static void ready(Mem *m, const char *name, const MatsLook *l, RLayers *v) { if (!mats_made(m, recipe_words(name), l, v)) give_up("a ready material"); }
#define COLOR(c) ((RD3Opt){true, c})
#define REAL(x) ((RRealOpt){true, x})

bool forge_arm_paint(Mem *m, const RArm *a, const char *mat, const ForgePaints *p, RLayers *v) {
    int fine = arm_fine(a); D3 tone = H(TRIMS[p->trim].tone); double rough = TRIMS[p->trim].rough; bool warm = tone.c[0] > tone.c[2] * 1.4;
    #define MAT(w) like(mat, w)
    #define ONE_FINE(x, y, z) ((const __typeof__(x)[]){x, y, z}[fine])
    if (MAT("Blade")) {
        // Black from the fire on a plain one, brown on a better one, bright under gold.
        MatsLook l = look_of(a, p, 1); l.color = COLOR(H(ONE_FINE((const char *)"#56524e", "#73716f", "#97999c"))); l.rough = REAL(ONE_FINE(0.46, 0.34, 0.27));
        // Its dark is a skin on bright steel. Steel that is dark itself has a stain paler than it is, in patches with an edge.
        if (fine < 2) l.kind = (RTextOpt){true, W("browned")};
        ready(m, "steel", &l, v);
        if (!fine) {
            // Hammer marks, and scale left in them.
            RField marks = MADE(PATTERN_KIND_CELLS, 0.0095, p_.octaves = 1;);
            ADD_COAT(.color = RAMP(marks, d3(0.72, 0.71, 0.70), d3(1., 1., 1.), d3(1.12, 1.12, 1.12)), .multiply = true, .height = MAYBE(BY(marks, 0.00005)), .mask = SAID(0.8));
            ADD_COAT(.color = PALE(0.055, 0.050, 0.048), .rough = SAID(0.62), .mask = MAYBE(BY(STEPS(MADE(PATTERN_KIND_FBM, 0.035, p_.octaves = 0; p_.rough = 0.68; p_.warp = 0.3; p_.seed = 11;), 0.47, 0.66), 0.72)));
        }
        engraved(m, a, p, tone, rough, v);
    } else if (MAT("Edge")) {
        MatsLook l = look_of(a, p, 2); l.color = COLOR(H("#c9ccd0")); l.rough = REAL(0.20); l.wear = p->wear * 0.25; l.dirt = p->dirt * 0.2; l.age = 0.; l.rust = REAL(0.);
        ready(m, "steel", &l, v);
    } else if (MAT("Steel")) {
        MatsLook l = look_of(a, p, 3); l.color = COLOR(H(ONE_FINE((const char *)"#6b6865", "#8d8c8b", "#a3a4a6"))); l.rough = REAL(ONE_FINE(0.42, 0.33, 0.28));
        if (!fine) l.kind = (RTextOpt){true, W("browned")};
        ready(m, "steel", &l, v);
        if (!fine && (IS_A("hammer") || IS_A("mace"))) {
            // As it left the anvil, and what it has met since.
            RField marks = MADE(PATTERN_KIND_CELLS, 0.015, p_.octaves = 1;), dents = STEPS(MADE(PATTERN_KIND_CELLS, 0.024, p_.octaves = 1; p_.seed = 5;), 0.12, 0.02);
            ADD_COAT(.height = MAYBE(PLUS(BY(marks, 0.00018), BY(dents, -0.00035))), .rough = SAID(0.36), .mask = SAID(0.9));
            ADD_COAT(.color = PALE(0.62, 0.60, 0.58), .multiply = true, .mask = MAYBE(BY(dents, 0.7)));
        }
        if (IS_A("shield")) engraved(m, a, p, tone, rough, v);
    } else if (MAT("Iron")) { MatsLook l = look_of(a, p, 4); ready(m, "iron", &l, v); }
    else if (MAT("Wood") || MAT("Block") || MAT("Face") || MAT("Back")) {
        bool face = MAT("Face"), back = MAT("Back"); MatsLook l = look_of(a, p, 5);
        l.kind = p->kind.is ? p->kind : (RTextOpt){true, !fine && (IS_A("shield") || IS_A("staff") || IS_A("crossbow")) ? W("oak") : IS_A("arrow") ? W("pine") : !fine && !IS_A("bow") ? W("ash") : fine ? recipe_words(ONE_FINE((const char *)"", "walnut", "mahogany")) : W("ash")};
        if (p->wood.is) l.color = p->wood;
        else if (!p->kind.is) l.color = COLOR(H(IS_A("arrow") ? ONE_FINE((const char *)"#8c6d47", "#5a3a24", "#2b1d18") : !fine && IS_A("staff") ? "#6e5338" : IS_A("shield") ? "#6b5138" : !fine && IS_A("bow") ? "#7f5c36" : ONE_FINE((const char *)"#785b3c", "#5a3d2a", "#43241a")));
        l.scale = face || back ? 1.9 : 1.;
        if (!face || !p->color.is) ready(m, "wood", &l, v);
        #define TONES(w, by) ADD_COAT(.color = PALE(0.46, 0.41, 0.37), .multiply = true, .mask = MAYBE(BY(planks(m, 0.098, w), by)), .height = MAYBE(BY(planks(m, 0.098, w), -0.0004)))
        // The same boards seen from behind, never painted.
        if (back) { TONES((double)arm_n(a, "wide"), 0.85); boards(m, 0.098, false, v); }
        if (face) {
            double w = (double)arm_n(a, "wide"), h = (double)arm_n(a, "tall"); RField on; bool bare = !p->color.is;
            if (!bare) {
                MatsLook c = look_of(a, p, 6); c.color = p->color; c.under = W("wood"); c.rough = REAL(0.5); c.wear = p->wear * 0.85;
                ready(m, "paint", &c, v);
                float tall = arm_n(a, "tall"), mid = KIND("kite") ? tall * 0.14f : KIND("heater") ? tall * 0.07f : 0.f;
                if (device(m, p->field, w, h, (double)mid, &on) && p->second.is) {
                    // The same paint in the other colour, only where the device is.
                    D3 o = p->second.v; RField kept = STEPS(MADE(PATTERN_KIND_FBM, 0.05, p_.octaves = 5; p_.rough = 0.70; p_.warp = 0.4; p_.seed = 21;), 0.84 - 0.14 * p->wear, 0.74 - 0.14 * p->wear);
                    ADD_COAT(.color = RAMP(MADE(PATTERN_KIND_FBM, 0.16, p_.octaves = 0; p_.rough = 0.62; p_.seed = 22;), made_lit(o, 0.72), made_lit(o, 0.92), o, made_lit(o, 1.12)), .rough = MAYBE(PLUS(BY(FBM(0.04, 23), 0.2), NUM(0.42))), .metal = SAID(0.), .height = SAID(0.00016), .mask = MAYBE(TIMES(on, kept)));
                }
            }
            TONES(w, bare ? 0.85 : 0.22);
            boards(m, 0.098, !bare, v);
            cuts(m, w, h, p->seed, v);
            // Dirt that gathers under the rim and round the boss.
            if (!bare || p->engrave.is) ADD_COAT(.color = ONE(H("#2a2119")), .rough = SAID(0.85), .mask = MAYBE(BY(STEPS(LESS(PLUS(CAVITY(0.022), BY(FBM(0.05, 25), 0.5)), NUM(0.25)), 0.15, 0.8), p->dirt)));
        }
        #undef TONES
    } else if (MAT("Grip") || MAT("Strap")) {
        MatsLook l = look_of(a, p, 7); l.color = p->leather.is ? p->leather : COLOR(H(ONE_FINE((const char *)"#5a3a22", "#4a2417", "#33201c")));
        // What a hand is round is an edge all over to what finds edges: worn as a bag is, half of it was bare hide. A hand greases leather
        // dark and smooth where it closes on it; pale is only the lip of each turn, in lengths.
        l.wear *= 0.12;
        ready(m, "leather", &l, v);
        double w = p->wear; D3 c = l.color.v; RField held = STEPS(PLUS(FBM(0.030, 91), BY(STANDS(0.012), 0.35)), 0.46, 0.86);
        ADD_COAT(.color = ONE(made_lit(c, 0.62)), .rough = SAID(0.30), .mask = MAYBE(BY(held, 0.20 + 0.45 * w)));
        ADD_COAT(.color = ONE(made_to(c, H("#b98d5e"), 0.34)), .rough = SAID(0.58), .mask = MAYBE(BY(TIMES(STEPS(PLUS(TIMES(RIM(0.0011), STANDS(0.004)), BY(LESS(FBM(0.007, 92), NUM(0.5)), 0.9)), 0.62 - 0.25 * w, 0.95 - 0.25 * w), STEPS(FBM(0.040, 93), 0.42, 0.62)), 0.75)));
    } else if (MAT("Wire") && !IS_A("bow") && !IS_A("arrow")) {
        // Wire of another colour than the fittings it runs between, dark between its turns.
        MatsLook l = look_of(a, p, 8); l.color = COLOR(warm ? H("#9a978f") : made_dim(tone, 0.8)); l.rough = REAL(0.33); l.age = p->age * 0.8;
        ready(m, warm ? "steel" : TRIMS[p->trim].of, &l, v);
        ADD_COAT(.color = PALE(0.16, 0.14, 0.12), .multiply = true, .rough = SAID(0.7), .mask = MAYBE(BY(STEPS(CAVITY(0.0016), 0.18, 0.62), 0.9)));
    } else if (MAT("Wire") && warm) { MatsLook l = look_of(a, p, 8); l.color = COLOR(H("#b4b2ac")); l.rough = REAL(0.27); l.age = p->age * 0.8; ready(m, "steel", &l, v); }
    else if (MAT("Brass") || MAT("Wire")) { MatsLook l = look_of(a, p, 8); l.color = COLOR(tone); l.rough = REAL(rough); l.age = p->age * 0.8; ready(m, TRIMS[p->trim].of, &l, v); }
    else if (MAT("Thread") || MAT("String")) { bool thread = MAT("Thread"); MatsLook l = look_of(a, p, thread ? 9 : 10); l.color = COLOR(H(!thread ? "#85755a" : fine ? "#5e1f1b" : "#6f5a3a")); ready(m, "cloth", &l, v); }
    else if (MAT("Horn")) { MatsLook l = look_of(a, p, 11); ready(m, "horn", &l, v); }
    else if (MAT("Cloth")) {
        bool rag = IS_A("arrow") || IS_A("bow"); MatsLook l = look_of(a, p, 12); l.color = COLOR(H(rag ? "#33261b" : "#8a1f1c"));
        ready(m, "cloth", &l, v);
        // Soaked in pitch and scorched: black and wet in patches.
        if (rag) ADD_COAT(.color = PALE(0.020, 0.016, 0.013), .rough = MAYBE(PLUS(BY(FBM(0.004, 82), 0.3), NUM(0.20))), .mask = MAYBE(BY(STEPS(MADE(PATTERN_KIND_FBM, 0.022, p_.octaves = 0; p_.rough = 0.66; p_.warp = 0.5; p_.seed = 81;), 0.44, 0.60), 0.9)));
        else if (IS_A("spear") || IS_A("halberd")) {
            // A tassel: dark at its roots, faded at its ends, no two threads of one red.
            RField down = LAID_AT("lay.v");
            ADD_COAT(.color = PALE(0.26, 0.22, 0.24), .multiply = true, .mask = MAYBE(STEPS(down, 0.070, -0.004)));
            ADD_COAT(.color = ONE(H("#b4513c")), .mask = MAYBE(BY(STEPS(down, 0.06, 0.17), 0.35)));
            ADD_COAT(.color = PALE(0.50, 0.46, 0.48), .multiply = true, .mask = MAYBE(BY(STEPS(FBM(0.005, 83), 0.46, 0.60), 0.8)));
        }
    } else if (MAT("Feather")) {
        D3 c = p->color.is ? p->color.v : H(ONE_FINE((const char *)"#8f887a", "#702a20", "#a9a294"));
        // Barbs side by side, and a turkey's bars across, clean and a little bowed.
        RField up = LAID_AT("lay.v"), out = LAID_AT("lay.u"), lean = PLUS(PLUS(up, BY(out, 0.55)), BY(FBM(0.012, 5), 0.0007));
        RField barb = WAVES(lean, 0.0013), bars = WAVES(PLUS(PLUS(lean, BY(out, 0.5)), BY(FBM(0.030, 7), 0.004)), 0.0125);
        ADD_COAT(.color = RAMP(FBM(0.05, 3), made_lit(c, 0.80), c, made_lit(c, 1.10)), .rough = SAID(0.66), .metal = SAID(0.));
        ADD_COAT(.color = PALE(0.24, 0.19, 0.16), .multiply = true, .mask = MAYBE(BY(STEPS(bars, 0.66, 0.76), ONE_FINE(0.80, 0.55, 0.70))));
        ADD_COAT(.color = PALE(0.58, 0.54, 0.50), .multiply = true, .height = SAID(-0.00010), .mask = MAYBE(BY(STEPS(barb, 0.5, 0.), 0.45)));
        // Darker down by the quill.
        ADD_COAT(.color = PALE(0.55, 0.50, 0.46), .multiply = true, .mask = MAYBE(BY(STEPS(out, 0.0085, 0.0045), 0.7)));
    } else return false;
    return true;
}
