#include "stuff/looks.h"
#include "stuff/made.h"

#define FBM(size, s) noise(PATTERN_KIND_FBM, size, seed + (s))
#define TINT(mask_, by) COAT(.color = ONE(blood), .mask = MAYBE(BY(mask_, by)))
#define SHADE(c_, mask_) COAT(.color = ONE(c_), .multiply = true, .mask = MAYBE(mask_))
#define HAIR(mask_, c_) COAT(.color = ONE(c_), .rough = MAYBE(NUM(0.5)), .height = MAYBE(NUM(6e-5)), .mask = MAYBE(mask_))
static RField noise(RPatternKind kind, double size, uint32_t seed) { RPattern p = made_pattern(kind, size); p.seed = seed; return made_noise(p); }
static RField spots(double size, double share, uint32_t seed) { RPattern p = made_pattern(PATTERN_KIND_SPOTS, size); p.seed = seed; p.share = share; return made_noise(p); }
static RField on(Mem *m, RVisage v) { return (RField){.is = FIELD_VISAGE, .visage = made_copy(m, &v, 1, sizeof v)}; }
#define LIP on(m, (RVisage){.is = VISAGE_LIP})
#define LID on(m, (RVisage){.is = VISAGE_LID})
/// Soft eggs on the usual head: middle, half sizes, how much.
#define EGGS(...) ({ const REgg eggs_[] = {__VA_ARGS__}; enum { MANY_ = sizeof eggs_ / sizeof *eggs_ }; on(m, (RVisage){.is = VISAGE_EGGS, .eggs = {made_copy(m, eggs_, MANY_, sizeof(REgg)), MANY_, MANY_}}); })
#define EGG(...) {{__VA_ARGS__}}

typedef struct { D3 c, blood; double light, pale, masc, old, young, cm; bool red; uint32_t seed; } Own;
static RField drawn(Mem *m, const Own *o, RVisageWhat what, double much, double length, double masc, uint32_t s) {
    return on(m, (RVisage){.is = VISAGE_DRAWN, .drawn = {.what = what, .much = much, .long_ = length, .masc = masc, .seed = o->seed + s, .cm = o->cm}});
}

// ---- the zones of a face: red where blood is near, yellow over bone, blue and brown round the eyes
static void zones(Mem *m, const LooksPerson *r, const LooksSkin *k, const Own *o, RLayers *out) {
    const D3 c = o->c, blood = o->blood, white = d3(1., 1., 1.);
    const uint32_t seed = o->seed;
    // The nose is red at its tip and wings and pales up its bridge: its colour runs out into the cheek, or it would sit there like a cap.
    // A hide is coarser: its nose is a nose of its own, and its pores are holes.
    const bool hide = r->brute;
    static const REgg NOSE[2][2] = {{EGG(0., -11.1, -4.1, 2.3, 2.4, 1.9, 0.34), EGG(1.7, -9.9, -4.1, 1.8, 2.0, 1.7, 0.40)}, {EGG(0., -11.1, -4.0, 1.7, 1.8, 1.5, 0.62), EGG(1.7, -9.9, -4.0, 1.1, 1.5, 1.2, 0.62)}};
    RField warm = EGGS(NOSE[hide][0], NOSE[hide][1], EGG(4.3, -7.9, -3.2, 2.9, 3.0, 2.4, 0.62), EGG(7.4, 0.8, -1.0, 1.9, 3.2, 4.0, 1.0), EGG(0., -9.6, -10.2, 1.9, 1.8, 1.4, 0.35),
        EGG(0.95, -10., -5.4, 1.2, 1.4, 0.9, 0.35), EGG(2.4, -9.2, -6.2, 3.0, 2.2, 2.6, 0.30), EGG(3.3, -8.8, 0.8, 2.2, 1.6, 0.8, 0.05), EGG(0., -9.6, 1.6, 1.4, 1.6, 1.4, 0.22));
    RField patchy = PLUS(PLUS(BY(FBM(0.016, 201), 0.38), BY(FBM(0.0035, 202), 0.16)), NUM(0.30));
    // On a hide that is no colour of flesh so much blood would be a painted patch.
    TINT(TIMES(warm, patchy), (0.35 + 0.75 * k->blush) * (hide ? 0.20 : 1.));
    RField over_bone = EGGS(EGG(0., -9., 5.2, 6.4, 5., 3.6, 0.8), EGG(0.5, -10.4, -0.9, 1.6, 2.4, 2.4, 0.30), EGG(0., -9.5, -8.6, 2.6, 2., 0.9, 0.5), EGG(3.4, -8.7, 2.1, 2.8, 2., 1.0, 0.4));
    COAT(.color = ONE(o->red ? made_to(c, made_dim(d3(0.93, 0.80, 0.60), least(o->light / 0.35, 1.)), 0.30) : made_to(c, white, 0.08)), .mask = MAYBE(BY(over_bone, 0.45)));
    SHADE(d3(0.80, 0.70, 0.76), BY(EGGS(EGG(2.7, -8.8, -1.30, 2.0, 1.4, 0.85, 0.9), EGG(1.6, -8.5, -0.25, 0.8, 1.2, 0.9, 0.9), EGG(4.6, -7.8, -0.9, 1.3, 1.6, 0.8, 0.5)), 0.50 + 0.25 * o->old - 0.25 * o->young));
    SHADE(d3(0.88, 0.74, 0.72), BY(STEPS(LID, 3., 0.8), 0.06));
    // Broken blotches everywhere, small and faint: no face is one colour.
    TINT(TIMES(STEPS(FBM(0.011, 203), 0.45, 0.85), STEPS(LIP, 1., 1.4)), 0.09);
    SHADE(d3(0.86, 0.80, 0.74), BY(STEPS(FBM(0.0022, 204), 0.52, 0.80), 0.045));
    COAT(.color = ONE(made_to(c, white, 0.14)), .mask = MAYBE(BY(STEPS(FBM(0.0034, 205), 0.58, 0.85), 0.035)));
    // Under the cheeks little blood is near: jaw, chin's sides and the temples are cooler and greyer, the forehead yellower than they are.
    SHADE(made_to(d3(0.86, 0.93, 0.90), white, 0.35 * o->pale), BY(TIMES(EGGS(EGG(4.6, -6.2, -8.0, 3.6, 4.6, 3.4, 0.9), EGG(0., -9., -11.6, 3.6, 3., 2.0, 0.6), EGG(6.2, -5.0, 2.6, 2.6, 3.4, 3.0, 0.7)), PLUS(BY(FBM(0.014, 219), 0.5), NUM(0.45))), 0.75));
    if (o->old > 0.) {
        // Fine veins on cheek and nose, and the spots of many summers.
        RPattern veins = made_pattern(PATTERN_KIND_RIDGE, 0.0045);
        veins.octaves = 3;
        veins.seed = seed + 206;
        COAT(.color = ONE(d3(c.c[0] * 0.86, c.c[1] * 0.36, c.c[2] * 0.36)), .mask = MAYBE(BY(TIMES(warm, STEPS(made_noise(veins), 0.86, 0.97)), 0.5 * least(o->old, 1.))));
        SHADE(d3(0.72, 0.56, 0.44), BY(TIMES(STEPS(spots(0.0075, 0.22, seed + 207), 0.1, 0.6), EGGS(EGG(4.5, -6., 3.5, 4., 6., 5., 1.), EGG(0., -8., 6.5, 6., 6., 4., 1.))), 0.55 * least(o->old, 1.)));
    }
    if (k->freckles > 0.) {
        static const struct { double size, by; uint32_t s; } OF[3] = {{0.0022, 0.45, 31}, {0.0036, 0.6, 32}, {0.0058, 0.4, 33}};
        RField sun = EGGS(EGG(3.4, -8.6, -2.6, 3.8, 3.4, 2.6, 1.), EGG(0., -10.6, -2.6, 2.6, 2.6, 3., 1.), EGG(0., -9., 4.6, 6., 4., 3.6, 0.45), EGG(4., -7., -7., 3., 3., 3., 0.25));
        for (int i = 0; i < 3; i++) SHADE(d3(0.62, 0.42, 0.28), BY(TIMES(STEPS(spots(OF[i].size, least(0.55 * k->freckles, 0.8), k->seed + OF[i].s), 0.05, 0.5), STEPS(sun, 0., 0.55)), OF[i].by));
    }
    COAT(.color = ONE(d3(0.42, 0.28, 0.22)), .multiply = true, .mask = MAYBE(drawn(m, o, VISAGE_WHAT_MOLES, 1. - 0.6 * o->young, 0., o->masc, 208)), .height = MAYBE(NUM(1.2e-4)));
}

// ---- pores where they are large, a net of fine lines elsewhere; the lines of its age are the skin's own (looks_marks)
static void pores(Mem *m, const LooksPerson *r, const LooksSkin *k, const Own *o, RLayers *out) {
    const uint32_t seed = o->seed;
    const bool hide = r->brute;
    const double masc = o->masc;
    RField open = BY(EGGS(EGG(0.6, -10.9, -3.4, 1.9, 2., 2.4, 1.), EGG(2.9, -8.9, -3.2, 2.1, 2., 2.2, 0.9), EGG(0., -9.6, -10.0, 2.2, 1.8, 1.6, 0.6), EGG(0., -9.4, 4., 4.5, 3., 3.2, 0.5)), 1. - 0.75 * o->young);
    RField holes = STEPS(spots(0.00082, hide ? 0.60 : 0.48, seed + 209), 0.05, 0.8), bare = STEPS(LIP, 1.05, 1.3);
    COAT(.height = MAYBE(BY(STEPS(noise(PATTERN_KIND_CRACKS, 0.0008, seed + 217), 0.02, 0.35), 1.6e-5)), .mask = MAYBE(bare));
    COAT(.height = MAYBE(BY(holes, -1.5e-4)), .mask = MAYBE(TIMES(open, bare)));
    // No darker as a whole for them: what lies between is as much lighter.
    SHADE(d3(0.66, 0.50, 0.44), BY(TIMES(open, holes), hide ? 0.30 + 0.16 * masc : 0.17 + 0.10 * masc));
    if (!hide) COAT(.color = ONE(made_to(o->c, d3(1., 1., 1.), 0.10)), .mask = MAYBE(BY(open, 0.16 + 0.10 * masc)));

    // ---- where it shines and where it is dull
    RField oil = EGGS(EGG(0., -9.3, 4., 4.2, 3., 3.4, 0.7), EGG(0., -11., -3., 1.7, 2., 3.4, 1.), EGG(3.9, -8.3, -1.9, 2., 2., 1.3, 0.55), EGG(0., -9.6, -10.2, 1.7, 1.8, 1.3, 0.5));
    double shines = (hide ? 0.52 : 0.34 - 0.07 * least(o->light / 0.35, 1.)) + 0.25 * (k->rough - 0.5);
    COAT(.rough = MAYBE(NUM(within(shines, 0.1, 1.))), .mask = MAYBE(BY(TIMES(oil, PLUS(BY(FBM(0.004, 211), 0.4), NUM(0.6))), 0.88 + 0.10 * masc - 0.4 * o->young)));
    COAT(.rough = MAYBE(NUM(within(0.62 + 0.25 * (k->rough - 0.5), 0.1, 1.))), .mask = MAYBE(BY(EGGS(EGG(5.4, -5.6, -5.4, 3., 4., 3.6, 0.7)), 0.8)));
}

// ---- beard, scalp and brows, hair by hair over their own shade
static void grown(Mem *m, const LooksPerson *r, const LooksSkin *k, const Own *o, RLayers *out) {
    const D3 white = d3(1., 1., 1.), blue = d3(0.66, 0.69, 0.74);
    // A child's brows are thin.
    double thick = (double)r->brow_of, full = (double)r->brow_full, shaved = r->age > 16. ? within((o->masc - 0.45) / 0.55, 0., 1.) : 0.;
    if (shaved > 0. || k->stubble > 0.) {
        double dark = 1. - sqrt(made_luma(k->hair));
        SHADE(made_to(white, blue, 0.4 + 0.8 * dark), BY(on(m, (RVisage){.is = VISAGE_BEARD}), least(0.28 * shaved + 0.80 * k->stubble, 0.9)));
        HAIR(BY(drawn(m, o, VISAGE_WHAT_STUBBLE, least(0.10 * shaved + 1.25 * k->stubble, 1.), 0.04 + 0.16 * k->stubble, o->masc, 212), least(0.35 + 0.9 * k->stubble, 0.95)), made_to(k->hair, o->c, 0.12));
    }
    if (k->scalp > 0.) {
        SHADE(made_to(white, k->hair, 0.86), BY(on(m, (RVisage){.is = VISAGE_SCALP}), 0.95 * k->scalp));
        HAIR(BY(drawn(m, o, VISAGE_WHAT_SCALP, least(0.35 + 0.65 * k->scalp, 1.), 0.12 + 0.20 * k->scalp, o->masc, 213), least(0.9 * k->scalp, 0.9)), k->hair);
    }
    D3 brown = k->brows.is ? k->brows.v : k->hair;
    SHADE(made_to(white, brown, 0.60), BY(BY(on(m, (RVisage){.is = VISAGE_BROW, .brow = thick}), k->fine_brows ? 0.46 : 0.40), full));
    if (!k->fine_brows) HAIR(BY(drawn(m, o, VISAGE_WHAT_BROW, full, 1., thick, 214), 0.94), made_dim(brown, 0.85));
}

// ---- lips: a soft edge, a pale line over it, creases down them, dark between
static D3 lips_of(const LooksPerson *r, const Own *o) {
    const D3 c = o->c;
    const double masc = o->masc, pale = o->pale;
    if (o->red) return d3(c.c[0] * (0.80 - 0.08 * masc), c.c[1] * (0.60 - 0.06 * pale - 0.05 * masc), c.c[2] * (0.70 - 0.06 * pale - 0.06 * masc));
    if (!r->brute) return d3(c.c[0] * 0.80, c.c[1] * 0.58, c.c[2] * 0.62);
    // A brute's are bare and thick: the flesh of its mouth goes on out over them.
    return made_to(d3(c.c[0] * 0.66, c.c[1] * 0.42, c.c[2] * 0.52), made_dim(d3(0.30, 0.072, 0.060), least(0.45 + 2.2 * o->light, 1.)), 0.30);
}
static void mouth(Mem *m, const LooksPerson *r, const LooksSkin *k, const Own *o, RLayers *out) {
    const uint32_t seed = o->seed;
    D3 lips = k->lips.is ? k->lips.v : lips_of(r, o);
    RField corners = EGGS(EGG(2.72, -9.1, -7.08, 0.85, 1.1, 0.7, 1.));
    RPattern way = made_pattern(PATTERN_KIND_FBM, 0.0015);
    way.stretch = d3(1., 5., 7.);
    way.octaves = 3;
    way.seed = k->seed + 46;
    RField creases = made_noise(way);
    COAT(.color = ONE(made_to(o->c, d3(1., 1., 1.), 0.16)), .mask = MAYBE(BY(TIMES(STEPS(LIP, 1.02, 1.16), STEPS(LIP, 1.5, 1.2)), 0.07)));
    double much = k->lips.is ? 0.92 : 0.62 + 0.22 * (1. - o->masc);
    COAT(.color = RAMP(PLUS(BY(creases, 0.8), BY(FBM(0.006, 215), 0.2)), made_dim(lips, 0.62), lips, made_to(lips, d3(1., 0.85, 0.82), 0.10)), .rough = MAYBE(PLUS(BY(creases, -0.12), NUM(0.35))),
        .height = MAYBE(BY(STEPS(creases, 0.25, 0.6), 1.5e-4)), .fill = 0.6,
        .mask = MAYBE(BY(TIMES(STEPS(PLUS(PLUS(LIP, BY(FBM(0.0024, 218), 0.34)), BY(corners, 0.55)), 1.34, 0.92), PLUS(BY(FBM(0.0028, 216), 0.20), NUM(0.84))), much)));
    // The dark between them is no red: what light gets in there goes round in flesh and comes out red by itself.
    SHADE(d3(0.26, 0.19, 0.20), BY(STEPS(LIP, 0.24, 0.0), 0.80));
    SHADE(d3(0.62, 0.50, 0.48), BY(EGGS(EGG(2.74, -9.0, -7.09, 0.62, 1.2, 0.36, 1.)), 0.75));

    // ---- the nostrils go dark inside. Scanned ones are real hollows, dark by themselves, and lie lower.
    static const REgg HOLE[2] = {EGG(0.80, -10.15, -3.95, 0.62, 0.95, 0.78, 1.), EGG(0.80, -9.7, -4.25, 0.5, 0.95, 0.5, 1.)};
    SHADE(r->scanned ? d3(0.34, 0.15, 0.12) : d3(0.10, 0.045, 0.04), BY(STEPS(EGGS(HOLE[r->scanned]), 0.12, 0.62), 0.95));
}

// ---- the lids: their wet edge, the line the lashes stand in, and the fold
static void lids(Mem *m, const LooksPerson *r, const Own *o, RLayers *out) {
    const D3 blood = o->blood;
    const double masc = o->masc;
#define UPPER STEPS(LID, 5.1, 5.)
#define LOWER_ STEPS(LID, 5., 5.1)
    RField rim = PLUS(STEPS(LID, 0.24, 0.08), TIMES(STEPS(LID, 10.24, 10.08), LOWER_));
    COAT(.color = ONE(o->red ? made_to(made_to(o->c, blood, 0.25), d3(0.40, 0.29, 0.26), 0.5) : blood), .rough = MAYBE(NUM(0.05)), .mask = MAYBE(BY(rim, 0.5)));
    // Behind the edge the lid's lining is the white of the eye going on, redder toward the nose.
    RField corner = STEPS(EGGS(EGG(1.75, -7.7, -0.1, 0.75, 1.4, 0.8, 1.)), 0., 0.7);
    COAT(.color = RAMP(corner, d3(0.31, 0.24, 0.215), d3(0.42, 0.215, 0.185)), .rough = MAYBE(NUM(0.14)), .mask = MAYBE(STEPS(PLUS(STEPS(LID, 0.10, -0.04), TIMES(STEPS(LID, 10.10, 9.96), LOWER_)), 0., 1.)));
    SHADE(d3(0.30, 0.21, 0.19), BY(TIMES(TIMES(STEPS(LID, 0.22, 0.42), STEPS(LID, 0.95, 0.55)), UPPER), 0.78 - 0.25 * masc));
    // Between that and the lashes the edge is thin skin, redder than the cheek and no paler.
    TINT(PLUS(TIMES(STEPS(LID, 0.75, 0.30), STEPS(LID, 0.05, 0.25)), TIMES(STEPS(LID, 10.9, 10.35), LOWER_)), 0.08);
    SHADE(d3(0.46, 0.34, 0.31), BY(TIMES(TIMES(STEPS(LID, 10.22, 10.38), STEPS(LID, 10.62, 10.42)), LOWER_), 0.40 - 0.12 * masc));
    // Light goes round in so thin a fold and comes out red: the lid is browner and cooler to make up for it.
    SHADE(d3(0.74, 0.86, 0.92), BY(TIMES(TIMES(STEPS(LID, 0.35, 0.75), STEPS(LID, 2.3, 1.2)), UPPER), 0.40));
    SHADE(d3(0.56, 0.59, 0.62), BY(TIMES(TIMES(STEPS(LID, 0.80, 0.98), STEPS(LID, 1.35, 1.04)), UPPER), 0.42 * (1. - 0.85 * (double)withinf(r->eye_fold, 0.f, 1.f))));
}

void looks_face(Mem *m, const LooksPerson *r, const LooksSkin *k, double cm, RLayers *out) {
    const D3 c = k->skin;
    // Each person has moles and blotches of their own.
    Own o = {.c = c, .light = made_luma(c), .masc = r->masc, .old = (double)r->old, .young = (double)r->young, .cm = cm, .red = c.c[0] > c.c[1] * 1.12, .seed = k->seed * 97 + r->own * 7919};
    o.pale = within((o.light - 0.12) / 0.4, 0., 1.);
    // Blood reddens pale skin and deepens dark skin; of no red skin (a goblin's) the hue is kept.
    o.blood = o.red ? d3(c.c[0] * 0.93, c.c[1] * (0.60 - 0.08 * o.pale), c.c[2] * (0.58 - 0.06 * o.pale)) : d3(c.c[0] * 0.95, c.c[1] * 0.62, c.c[2] * 0.66);
    zones(m, r, k, &o, out);
    pores(m, r, k, &o, out);
    grown(m, r, k, &o, out);
    mouth(m, r, k, &o, out);
    lids(m, r, &o, out);
}
