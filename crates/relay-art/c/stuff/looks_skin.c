#include "stuff/looks.h"
#include "stuff/made.h"

#define TINT(mask_, by) COAT(.color = ONE(blood), .mask = MAYBE(BY(mask_, by)))
#define SHADE(c_, mask_) COAT(.color = ONE(c_), .multiply = true, .mask = MAYBE(mask_))
#define FBM(size, s) noise(PATTERN_KIND_FBM, size, seed + (s))
#define HEX(c) made_hex(c)
static RField noise(RPatternKind kind, double size, uint32_t seed) { RPattern p = made_pattern(kind, size); p.seed = seed; return made_noise(p); }
static RField layered(RPatternKind kind, double size, uint32_t octaves, uint32_t seed) { RPattern p = made_pattern(kind, size); p.octaves = octaves; p.seed = seed; return made_noise(p); }
static RField stretched(RPatternKind kind, double size, D3 by, uint32_t octaves, uint32_t seed) { RPattern p = made_pattern(kind, size); p.octaves = octaves; p.seed = seed; p.stretch = by; return made_noise(p); }
static RField spots(double size, double share, uint32_t seed) { RPattern p = made_pattern(PATTERN_KIND_SPOTS, size); p.seed = seed; p.share = share; return made_noise(p); }
static RField say(RHideMarkIs is) { return (RField){.is = FIELD_HIDE, .hide = {.is_ = is}}; }
static RField axis(uint8_t k) { return (RField){.is = FIELD_AXIS, .axis = k}; }
static RField facing(D3 way) { return (RField){.is = FIELD_FACING, .facing = way}; }
static RField cavity(double r) { return (RField){.is = FIELD_CAVITY, .cavity = r}; }
static RField wave(Mem *m, RField f, double period) { return WAVES(f, period); }

// ---- places, and the same on the other side
static void one_place(Mem *m, D3s *to, V3 p) { PUSH(m, *to, wide(p)); }
static void both(Mem *m, D3s *to, V3 p) { one_place(m, to, p); one_place(m, to, v3(-p.c[0], p.c[1], p.c[2])); }
static RField near(D3s points, double r) { return (RField){.is = FIELD_NEAR, .near = {.points = points, .r = r}}; }
static RField near_both(Mem *m, V3 p, double r) { D3s of = {0}; both(m, &of, p); return near(of, r); }
static RField near_one(Mem *m, V3 p, double r) { D3s of = {0}; one_place(m, &of, p); return near(of, r); }

// ------------------------------------------------------------------ what its marks show

void looks_marks(Mem *m, uint32_t seed_, double size, RLayers *out) {
    const uint32_t seed = seed_ * 97;
#define CLOUD(size_, s) PLUS(FBM(size_, s), NUM(-0.5))
    // A pore is the small middle of a cell, not every cell having one as deep.
    RField pore = TIMES(STEPS(noise(PATTERN_KIND_CELLS, 0.00125 * size, seed + 301), 0.52, 0.10), PLUS(FBM(0.004 * size, 302), NUM(0.35)));
    RField small = STEPS(noise(PATTERN_KIND_CELLS, 0.00062 * size, seed + 303), 0.55, 0.12);
    // Small fields between fine furrows, as on the back of a hand.
    RField field = PLUS(STEPS(noise(PATTERN_KIND_CRACKS, 0.0014 * size, seed + 304), 0.0, 0.34), BY(STEPS(noise(PATTERN_KIND_CRACKS, 0.0007 * size, seed + 305), 0., 0.4), 0.35));
    // A nail has neither.
    RField bare = TURNED(say(HIDE_IS_NAIL)), pores = say(HIDE_IS_PORE);
    // Its zones, their edges lost in what is there: worn and dark outside, fair inside, blood at the joints and round the face's openings.
    SHADE(d3(0.50, 0.42, 0.33), MOST(BY(STEPS(PLUS(say(HIDE_IS_WORN), BY(TIMES(CLOUD(0.045, 311), say(HIDE_IS_WORN)), 1.3)), 0.05, 0.85), 0.90), NUM(0.)));
    SHADE(d3(1.42, 1.36, 1.22), BY(STEPS(PLUS(say(HIDE_IS_FAIR), TIMES(CLOUD(0.060, 312), say(HIDE_IS_FAIR))), 0.05, 0.95), 0.80));
    SHADE(d3(1.00, 0.46, 0.42), BY(STEPS(TIMES(say(HIDE_IS_FLUSH), PLUS(BY(CLOUD(0.016, 313), 1.6), NUM(0.85))), 0.05, 0.95), 0.75));
    // The net it lies in: dark and dirty at the bottom.
    COAT(.height = MAYBE(BY(say(HIDE_IS_SUNK), -1.)));
    SHADE(d3(0.34, 0.25, 0.20), PLUS(BY(say(HIDE_IS_FOLDED), 0.80), BY(say(HIDE_IS_NETTED), 0.34)));
    RField rough_ = PLUS(BY(TIMES(pore, pores), -2.1e-4), BY(TIMES(small, pores), -6e-5));
    rough_ = PLUS(rough_, BY(TIMES(field, say(HIDE_IS_GRAIN)), 6.5e-5));
    rough_ = PLUS(rough_, BY(TIMES(FBM(0.0045, 306), pores), 0.5e-4));
    COAT(.height = MAYBE(PLUS(TIMES(rough_, bare), say(HIDE_IS_TALL))));
    SHADE(d3(0.80, 0.62, 0.55), BY(TIMES(TIMES(pore, pores), bare), 0.55));
    SHADE(d3(0.95, 0.60, 0.55), BY(say(HIDE_IS_RED), 0.75));
    SHADE(d3(0.50, 0.30, 0.26), BY(say(HIDE_IS_DARK), 0.62));
    SHADE(d3(0.42, 0.56, 0.66), BY(say(HIDE_IS_BLUE), 0.46));
    SHADE(d3(0.52, 0.32, 0.20), BY(say(HIDE_IS_BROWN), 0.85));
    // A scar is paler than the skin and smoother.
    SHADE(d3(1.22, 1.16, 1.14), BY(say(HIDE_IS_PALE), 0.8));
    COAT(.rough = MAYBE(NUM(0.36)), .mask = MAYBE(BY(say(HIDE_IS_PALE), 0.7)));
    // Oil that comes up in broad patches, where nothing rubs it off.
    COAT(.rough = MAYBE(NUM(0.40)), .mask = MAYBE(BY(TIMES(STEPS(CLOUD(0.085, 315), 0.02, 0.24), say(HIDE_IS_NETTED)), 0.55)));
    // Dry where it is worn, wet round the mouth, the nose and the eyes, and sweat that stands in patches and in the folds.
    COAT(.rough = MAYBE(NUM(0.74)), .mask = MAYBE(BY(say(HIDE_IS_WORN), 0.5)));
    COAT(.rough = MAYBE(NUM(0.30)), .mask = MAYBE(BY(STEPS(TIMES(say(HIDE_IS_WET), PLUS(BY(CLOUD(0.020, 314), 1.8), NUM(1.))), 0.12, 0.75), 0.80)));
    COAT(.rough = MAYBE(NUM(0.44)), .mask = MAYBE(BY(say(HIDE_IS_FOLDED), 0.35)));
    RField flesh = FBM(0.004, 307);
    COAT(.color = RAMP(flesh, d3(0.055, 0.004, 0.005), d3(0.22, 0.018, 0.014), d3(0.36, 0.07, 0.045)), .rough = MAYBE(PLUS(BY(flesh, 0.2), NUM(0.12))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(flesh, 5e-4)), .mask = MAYBE(say(HIDE_IS_RAW)));
    COAT(.color = ONE(d3(0.012, 0.011, 0.012)), .rough = MAYBE(NUM(0.6)), .mask = MAYBE(say(HIDE_IS_INK)));
}
void looks_leathery(Mem *m, double size, RLayers *out) {
    COAT(.mask = MAYBE(STEPS(say(HIDE_IS_WORN), 0.15, 0.6)), .grain = made_grain("leather", least(1.5 * size, 4.)));
}

// ------------------------------------------------------------------ the body

/// What nearly every coat of one asks.
typedef struct { const LooksPerson *r; const LooksSkin *k; D3 c, blood; double light, cm, coarse, hand; bool red, brute; uint32_t seed; } Own;

RUnder looks_under(const LooksPerson *r, bool top, bool lap) {
    V3 arm = r->upperarm, tip = r->finger[0][2];
    return (RUnder){.hip = r->thigh, .knee = r->calf, .waist = mostf(r->spine.c[2], r->pelvis.c[2]), .neck = r->neck, .arm = arm,
        .limb = {{add(arm, mul(sub(r->lowerarm, arm), 0.33f)), r->lowerarm, r->hand, r->finger[2][2]}}, .thumb = {{r->finger[0][0], add(tip, sub(tip, r->finger[0][1]))}},
        .s = r->scale, .thick = r->scale * (0.02f + 0.075f * (float)r->weight), .top = top, .lap = lap};
}

/// A thick hide is no even coat of paint: patches the sun and the dirt have darkened, dark folds, bare worn places between.
static void hide_of_a_brute(Mem *m, const Own *o, RLayers *out) {
    const D3 c = o->c, blood = o->blood;
    const uint32_t seed = o->seed;
    RField uneven = PLUS(BY(STEPS(FBM(0.16, 91), 0.34, 0.66), 0.62), BY(STEPS(FBM(0.035, 92), 0.30, 0.70), 0.38));
    COAT(.color = ONE(made_to(made_dim(c, 0.46), blood, 0.10)), .mask = MAYBE(BY(STEPS(uneven, 0.52, 1.), 0.40)));
    COAT(.color = ONE(made_to(made_lit(c, 1.28), blood, 0.10)), .mask = MAYBE(BY(STEPS(uneven, 0.42, 0.), 0.34)));
    // Its zones: weathered dark over the back, the shoulders and the crown; sallow and thin where no sun comes, under the arms,
    // the chin and the belly; grimed on hands and feet. Each is broken at its rim, so none is a coat with an edge.
#define BROKEN(f, s) PLUS(f, BY(LESS(FBM(0.05, s), NUM(0.5)), 0.7))
    D3 weathered = made_dim(c, 0.46), sallow = made_to(made_lit(c, 1.22), d3(0.52, 0.40, 0.24), 0.26);
    COAT(.color = ONE(made_to(d3(weathered.c[0] * 1.06, weathered.c[1] * 0.96, weathered.c[2]), blood, 0.12)), .mask = MAYBE(BY(STEPS(BROKEN(facing(d3(0., 0.62, 0.78)), 94), 0.05, 0.95), 0.72)));
    COAT(.color = ONE(sallow), .mask = MAYBE(BY(STEPS(BROKEN(facing(d3(0., -0.45, -0.89)), 95), 0.10, 0.95), 0.62)));
    D3s used = {0};
    both(m, &used, o->r->hand);
    both(m, &used, o->r->finger[2][1]);
    both(m, &used, o->r->foot);
    both(m, &used, o->r->ball);
    COAT(.color = ONE(made_to(made_dim(c, 0.42), d3(0.10, 0.062, 0.035), 0.45)), .mask = MAYBE(BY(STEPS(PLUS(BY(near(used, 0.13 * o->coarse / 1.35), 0.8), BY(LESS(FBM(0.03, 96), NUM(0.5)), 0.8)), 0.12, 0.85), 0.60)));
    // Small as pores and pimples: what makes it skin and no paint.
    COAT(.color = ONE(made_to(made_dim(c, 0.55), blood, 0.35)), .mask = MAYBE(BY(TIMES(STEPS(spots(0.006 * o->coarse, 0.42, o->k->seed + 97), 0.10, 0.60), STEPS(FBM(0.06, 98), 0.35, 0.75)), 0.42)));
    COAT(.color = ONE(made_to(made_dim(c, 0.30), blood, 0.22)), .mask = MAYBE(BY(TIMES(STEPS(cavity(0.02), 0.10, 0.75), PLUS(BY(STEPS(FBM(0.014, 93), 0.34, 0.66), 0.8), NUM(0.2))), 0.72)));
}

static V3 palm_at(const LooksPerson *r, float x, float y, float z) {
    V3 p = mul(v3(x, y, z), r->palm.k);
    return add(r->palm.wrist, add(mul(r->palm.along, p.c[0]), add(mul(r->palm.side, p.c[1]), mul(r->palm.up, p.c[2]))));
}
static V3 sole_at(const LooksPerson *r, float x, float y, float z) {
    return v3(r->sole.ankle.c[0] + x * r->sole.k, r->sole.ankle.c[1] + (y - 0.03f) * r->sole.k, z * r->sole.k);
}
/// The palm is of another skin than the back: blood shows through it on the fair, and on the dark it is far paler than they are.
/// Put in at `at`, under the marks: its lines and folds are drawn on it. Its cushions are red, its hollow is not.
static void palm(Mem *m, const Own *o, double fair, size_t at, RLayers *trunk) {
    static const float INNER[7][2] = {{0.008f, 0.f}, {0.030f, 0.012f}, {0.052f, 0.022f}, {0.056f, 0.002f}, {0.074f, 0.018f}, {0.074f, -0.012f}, {0.030f, -0.014f}};
    static const float SOFT[7][2] = {{0.030f, -0.016f}, {0.046f, -0.022f}, {0.034f, 0.024f}, {0.056f, 0.028f}, {0.079f, 0.016f}, {0.080f, -0.004f}, {0.081f, -0.022f}};
    const LooksPerson *r = o->r;
    const uint32_t seed = o->seed;
    V3s inner = {0};
    for (int i = 0; i < 5; i++) for (int half = 0; half < 2; half++) for (int n = 0; n < 3; n++) PUSH(m, inner, lerp(r->digits[i].at[n], r->digits[i].at[n + 1], half ? 1.f : 0.5f));
    for (int i = 0; i < 7; i++) PUSH(m, inner, palm_at(r, INNER[i][0], INNER[i][1], -0.006f));
    D3 pale = made_to(o->c, d3(0.66, 0.33, 0.23), within(0.72 - 1.5 * o->light, 0.22, 0.62)), blood = o->blood;
    V3 down = mul(r->palm.up, -1.f);
    RField side[2];
    for (int left = 0; left < 2; left++) {
        const float s = left ? -1.f : 1.f;
        D3s of = {0};
        for (size_t i = 0; i < inner.n; i++) { V3 p = AT(inner, i); one_place(m, &of, v3(p.c[0] * s, p.c[1], p.c[2])); }
        side[left] = TIMES(STEPS(near(of, 0.030 * o->hand), 0.0, 0.55), STEPS(facing(wide(v3(down.c[0] * s, down.c[1], down.c[2]))), 0.05, 0.55));
    }
    RField mask = PLUS(side[0], side[1]);
    D3s cushions = {0};
    for (int i = 0; i < 7; i++) both(m, &cushions, palm_at(r, SOFT[i][0], SOFT[i][1], -0.010f));
    for (int i = 0; i < 5; i++) { const LooksDigit *d = &r->digits[i]; both(m, &cushions, add(lerp(d->at[2], d->at[3], 0.6f), mul(d->nail, -0.006f * d->thick))); }
    RLayers two = {0}, *out = &two;
    COAT(.color = ONE(pale), .mask = MAYBE(TIMES(mask, PLUS(BY(FBM(0.010, 87), 0.3), NUM(0.70)))));
    TINT(TIMES(TIMES(mask, near(cushions, 0.019 * o->hand)), PLUS(BY(FBM(0.007, 89), 0.9), NUM(0.35))), 0.34 * fair);
    size_t n = trunk->n;
    SIZED(m, *trunk, n + 2);
    for (size_t i = n; i > at; i--) AT(*trunk, i + 1) = AT(*trunk, i - 1);
    AT(*trunk, at) = AT(two, 0);
    AT(*trunk, at + 1) = AT(two, 1);
}
/// Redder where bone and blood are near; hands and feet are worked and stood on; nails.
static void trunk_of(Mem *m, const Own *o, size_t bare_of, RLayers *out) {
    const LooksPerson *r = o->r;
    const D3 c = o->c, blood = o->blood;
    const uint32_t seed = o->seed;
    const double hand = o->hand;
    // Its blood shows where bone lies under the skin, the more on a hide that is worn there.
    const double ruddy = o->brute ? 1.7 : 1.;
    // Moles are on arms and backs; one on a finger is taken for dirt.
    if (!o->brute) {
        D3s fingers = {0};
        for (int i = 0; i < 5; i++) for (int n = 0; n < 4; n++) both(m, &fingers, r->digits[i].at[n]);
        both(m, &fingers, r->hand);
        RField off = TURNED(STEPS(near(fingers, 0.050 * hand), 0., 0.4));
        for (size_t i = 0; i < out->n; i++) { RLayer *l = &AT(*out, i); if (l->color && l->height && l->mask) l->mask = MAYBE(TIMES(*l->mask, off)); }
    }
    D3s knuckles = {0};
    for (int f = 0; f < 5; f++) for (int i = 0; i < 3; i++) both(m, &knuckles, r->finger[f][i]);
    TINT(near(knuckles, 0.017 * hand), 0.34 * ruddy);
    TINT(near_both(m, add(r->lowerarm, mul(v3(0.01f, 0.03f, 0.01f), r->scale)), 0.05 * hand), 0.30 * ruddy);
    TINT(near_both(m, add(r->calf, mul(v3(0.f, -0.045f, 0.f), r->scale)), 0.07 * hand), 0.22 * ruddy);
    // No skin is of one colour: blood lies nearer in some places, others are sallow, most of all on hands and feet.
    double z = (double)r->neck.c[2];
    RField low = STEPS(axis(2), z + 0.02 * hand, z - 0.10 * hand);
    D3s ends = {0};
    both(m, &ends, add(r->foot, mul(v3(0.f, 0.f, 0.f), r->scale)));
    both(m, &ends, add(r->ball, mul(v3(0.f, 0.f, 0.f), r->scale)));
    both(m, &ends, add(r->hand, mul(v3(0.f, 0.f, 0.f), r->scale)));
    for (size_t i = 0; i < knuckles.n; i++) PUSH(m, ends, AT(knuckles, i));
    RField limbs = PLUS(BY(near(ends, 0.11 * hand), 0.6), NUM(0.4));
    TINT(TIMES(TIMES(STEPS(FBM(0.012, 85), 0.46, 0.80), low), limbs), 0.20);
    COAT(.color = ONE(o->red ? made_to(d3(c.c[0] * 1.10, c.c[1] * 1.13, c.c[2] * 0.98), c, 0.1) : made_dim(c, 1.1)), .mask = MAYBE(BY(TIMES(TIMES(STEPS(FBM(0.019, 86), 0.50, 0.82), low), limbs), 0.34)));
    // Tips, mounds and the lines of a palm, toes, heel and the foot's edge. On dark skin blood only darkens: its tips are pale.
    double fair = least(o->light * 3., 1.);
    D3s tips = {0};
    for (int i = 0; i < 5; i++) both(m, &tips, r->digits[i].at[3]);
    TINT(near(tips, 0.022 * hand), 0.34 * fair);
    if (!o->brute) {
        palm(m, o, fair, bare_of, out);
        // The skin over a bent knuckle is thin, and red with what is under it.
        D3s over = {0};
        for (int i = 0; i < 5; i++) {
            const LooksDigit *d = &r->digits[i];
            V3 up = mul(d->nail, 0.0085f * d->thick);
            both(m, &over, add(d->at[1], up));
            if (i > 0) both(m, &over, add(d->at[0], up));
            both(m, &over, add(d->at[2], up));
        }
        TINT(TIMES(near(over, 0.0105 * hand), PLUS(BY(FBM(0.006, 88), 0.7), NUM(0.5))), 0.42);
    }
    D3s toes = {0}, stood = {0};
    for (int i = 0; i < 5; i++) { both(m, &toes, r->sole.toes[i][1]); both(m, &toes, r->sole.toes[i][3]); }
    TINT(near(toes, 0.017 * hand), 0.50);
    both(m, &stood, sole_at(r, 0.001f, 0.080f, 0.022f));
    both(m, &stood, sole_at(r, -0.036f, -0.100f, 0.014f));
    both(m, &stood, sole_at(r, 0.042f, -0.070f, 0.012f));
    TINT(TIMES(near(stood, 0.036 * hand), PLUS(BY(FBM(0.014, 83), 0.6), NUM(0.6))), 0.58);
    // What stands on the ground, not the toes' sides that look down into the clefts.
    RField sole = TIMES(STEPS(facing(d3(0., 0., -1.)), 0.35, 0.8), STEPS(axis(2), 0.014 * hand, 0.005 * hand));
    COAT(.color = ONE(made_to(made_to(c, d3(0.85, 0.62, 0.50), 0.4), blood, 0.12)), .rough = MAYBE(NUM(0.72)), .mask = MAYBE(BY(TIMES(sole, PLUS(BY(FBM(0.018, 84), 0.6), NUM(0.4))), 0.75)));
    // Nails: the bed seen through them, paler at the root and white past it.
    D3 bed = o->brute ? d3(0.115, 0.080, 0.045) : made_to(made_to(c, d3(0.80, 0.46, 0.40), 0.42), blood, 0.26);
    COAT(.color = RAMP(FBM(0.004, 82), made_dim(bed, 0.96), made_dim(bed, 1.03)), .rough = MAYBE(NUM(0.20)), .mask = MAYBE(BY(say(HIDE_IS_NAIL), 0.86)), .grain = made_grain("none", 1.));
    COAT(.color = ONE(o->brute ? d3(0.20, 0.155, 0.095) : d3(0.70, 0.62, 0.50)), .rough = MAYBE(NUM(0.38)), .mask = MAYBE(BY(say(HIDE_IS_QUICK), 0.85)), .grain = made_grain("none", 1.));
}
/// What it wears under whatever is put on it; legs under something else are no body to dress.
static void underwear(Mem *m, const Own *o, RLayers *out) {
    const LooksPerson *r = o->r;
    const LooksSkin *k = o->k;
    const uint32_t seed = o->seed;
    RUnder worn = looks_under(r, k->top, r->weight > 1.25 || r->belly);
    double waist = (double)worn.waist, broad = 0.025 * (double)worn.s, edge = 0.012 * o->hand;
    RField on = {.is = FIELD_UNDER, .under = {.of = made_copy(m, &worn, 1, sizeof worn)}};
    D3 u = k->under;
    COAT(.color = RAMP(FBM(0.05, 81), made_dim(u, o->brute ? 0.62 : 0.88), u), .rough = MAYBE(NUM(o->brute ? 0.62 : k->quilted ? 0.9 : 0.85)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(1.2e-3)),
        .mask = MAYBE(STEPS(on, 0., 0.0015)), .fill = 1., .grain = made_grain(o->brute ? "leather" : k->quilted ? "linen" : "cotton", 1.));
    // Sewn down in channels, the padding round between two seams.
    if (k->quilted) {
        RField across = wave(m, axis(0), 0.026);
        COAT(.height = MAYBE(BY(STEPS(across, 0., 0.7), 2.6e-3)), .mask = MAYBE(STEPS(on, 0., 0.004)));
        SHADE(d3(0.42, 0.36, 0.30), BY(TIMES(STEPS(across, 0.22, 0.), STEPS(on, 0., 0.002)), 0.8));
    }
    // Its hems and its waistband.
    COAT(.color = ONE(made_dim(u, 0.6)), .mask = MAYBE(TIMES(STEPS(on, 0., 0.001), STEPS(on, edge + 0.001, edge))));
    COAT(.color = ONE(made_dim(u, 0.6)), .mask = MAYBE(TIMES(TIMES(STEPS(axis(2), waist - broad, waist - broad + 0.001), STEPS(axis(2), waist + 0.001, waist)), STEPS(on, 0., 0.001))));
}

// ------------------------------------------------------------------ a head put together of plain solids

static V3 head_at(const RHumanFace *f, float x, float y, float z) { return add(f->at, v3(x * f->cm, y * f->cm, z * f->cm)); }
static V3 head_cm(const RHumanFace *f, V3 p) { return mul(sub(p, f->at), 1.f / f->cm); }
static RField is(const Own *o, RFaceIs i) { return (RField){.is = FIELD_FACE, .face = {.of = (RHumanFace *)(uintptr_t)o->r->face, .is_ = i}}; }     // only read
/// Hairs too fine to be modelled, along the way they lie.
#define HAIRS(size, st, s) stretched(PATTERN_KIND_FBM, size, st, 3, k->seed + (s))
static void plain_head(Mem *m, const Own *o, RLayers *out) {
    const LooksSkin *k = o->k;
    const RHumanFace *f = o->r->face;
    const D3 c = o->c, blood = o->blood, white = d3(1., 1., 1.);
    const uint32_t seed = o->seed;
    const double cm = o->cm;
    V3 cheek = head_cm(f, f->cheek);
    RField cheeks = near_both(m, head_at(f, cheek.c[0], -8.0f, cheek.c[2] - 0.4f), 4.2 * cm), nose = near_one(m, f->nose, 2.3 * cm);
    TINT(TIMES(cheeks, PLUS(BY(FBM(0.018, 7), 0.7), NUM(0.45))), 0.55 * k->blush);
    TINT(nose, 0.42 * k->blush);
    TINT(near_both(m, add(f->ear, v3(1.0f * f->cm, 0.6f * f->cm, 0.f)), 4.4 * cm * (double)f->ear_size), 0.5 * k->blush);
    TINT(near_one(m, head_at(f, 0.f, -8.5f, head_cm(f, f->chin).c[2]), 2.2 * cm), 0.18 * k->blush);
    // Thinner skin round the eyes.
    SHADE(d3(0.70, 0.52, 0.55), BY(STEPS(is(o, FACE_IS_LID), 0.95 * cm, 0.), 0.5));
    if (k->freckles > 0.) {
        static const struct { double size, by; uint32_t s; } OF[2] = {{0.0034, 0.6, 31}, {0.0052, 0.5, 32}};
        RField there = STEPS(PLUS(cheeks, nose), 0.02, 0.5);
        for (int i = 0; i < 2; i++) SHADE(d3(0.52, 0.30, 0.18), BY(TIMES(STEPS(spots(OF[i].size, least(0.9 * k->freckles, 0.95), k->seed + OF[i].s), 0.05, 0.5), there), OF[i].by));
    }
    if (k->stubble > 0.) {
        // The shade of what is still under the skin, and each hair that is out of it.
        SHADE(made_to(d3(0.45, 0.48, 0.55), white, within(0.15 - o->light, 0., 0.15) * 3.), BY(TIMES(is(o, FACE_IS_BEARD), PLUS(BY(FBM(0.012, 41), 0.5), NUM(0.6))), 0.75 * k->stubble));
        RField hairs = {.is = FIELD_HAIRS, .hairs = {.of = (RHumanFace *)(uintptr_t)f, .much = 0.35 + 0.65 * k->stubble, .long_ = 0.0005 + 0.0011 * k->stubble, .seed = seed + 42}};
        COAT(.color = ONE(made_dim(k->hair, 0.6)), .rough = MAYBE(NUM(0.5)), .height = MAYBE(NUM(1e-4)), .mask = MAYBE(hairs));
    }
    if (k->scalp > 0.) {
        RField on = is(o, FACE_IS_SCALP);
        COAT(.color = ONE(k->hair), .rough = MAYBE(NUM(0.6)), .height = MAYBE(BY(HAIRS(0.0022, white, 43), 2e-4)), .mask = MAYBE(BY(on, 0.8 * k->scalp)));
        SHADE(d3(0.45, 0.45, 0.45), BY(TIMES(on, STEPS(HAIRS(0.0022, white, 44), 0.45, 0.7)), 0.7 * k->scalp));
    }
    RField brows = k->fine_brows ? NUM(0.22) : PLUS(BY(STEPS(HAIRS(0.0021, d3(4., 1., 1.), 45), 0.3, 0.6), 0.55), NUM(0.35));
    COAT(.color = ONE(k->brows.is ? k->brows.v : k->hair), .rough = MAYBE(NUM(0.55)), .height = MAYBE(NUM(1.5e-4)), .mask = MAYBE(TIMES(is(o, FACE_IS_BROW), brows)));
    // ---- lips: their own red, fine creases up and down, and the dark between them
    D3 lips = k->lips.is ? k->lips.v : o->red ? made_to(d3(c.c[0] * 0.90, c.c[1] * 0.46, c.c[2] * 0.48), HEX("#a8433f"), 0.18) : d3(c.c[0] * 0.75, c.c[1] * 0.5, c.c[2] * 0.55);
    RField creases = HAIRS(0.0024, d3(1., 5., 5.), 46);
    COAT(.color = RAMP(creases, made_dim(lips, 0.72), lips, made_to(lips, white, 0.08)), .rough = MAYBE(NUM(0.36)), .height = MAYBE(BY(creases, 2.2e-4)),
        .mask = MAYBE(BY(is(o, FACE_IS_LIPS), k->lips.is ? 0.95 : 0.8)), .fill = 0.7, .grain = made_grain("none", 1.));
    SHADE(d3(0.42, 0.24, 0.22), BY(STEPS(is(o, FACE_IS_PARTING), 0.17 * cm, 0.02 * cm), 0.75));
    // ---- the lids' wet edge, and the shade at the roots of the lashes
    COAT(.color = ONE(o->red ? made_to(blood, d3(0.9, 0.62, 0.58), 0.45) : blood), .rough = MAYBE(NUM(0.22)), .mask = MAYBE(BY(STEPS(is(o, FACE_IS_LID), 0.05 * cm, 0.), 0.85)), .grain = made_grain("none", 1.));
    SHADE(d3(0.30, 0.22, 0.20), BY(STEPS(is(o, FACE_IS_UPPER), 0.16 * cm, 0.03 * cm), 0.7));
}

// ------------------------------------------------------------------ eyes, mouth, hair

static void plain_eye(Mem *m, const Own *o, RLayers *out) {
    const LooksSkin *k = o->k;
    const double cm = o->cm;
    const D3 e = k->eyes;
    RField ring = BY(is(o, FACE_IS_IRIS), 1. / 0.47), rays = layered(PATTERN_KIND_FBM, 0.0011 * cm / 0.0075, 3, k->seed + 51);
    COAT(.color = RAMP(STEPS(is(o, FACE_IS_IRIS), 0.55, 1.25), HEX("#efe9e2"), HEX("#e6d8cf"), HEX("#cf9d92")), .rough = MAYBE(NUM(0.10)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
    COAT(.color = ONE(d3(0.8, 0.25, 0.2)), .mask = MAYBE(BY(TIMES(STEPS(layered(PATTERN_KIND_RIDGE, 0.005 * cm / 0.0075, 3, k->seed + 52), 0.9, 1.), STEPS(is(o, FACE_IS_IRIS), 0.6, 1.1)), 0.35)));
    COAT(.color = RAMP(PLUS(BY(ring, 0.86), BY(PLUS(rays, NUM(-0.5)), 0.30)), made_dim(e, 0.12), made_dim(e, 0.35), made_to(e, d3(0.75, 0.55, 0.25), 0.18), made_lit(e, 1.35), made_dim(e, 0.8), made_dim(e, 0.12)),
        .rough = MAYBE(NUM(0.05)), .mask = MAYBE(STEPS(ring, 1.05, 0.95)));
    COAT(.color = ONE(d3(0.004, 0.004, 0.004)), .mask = MAYBE(STEPS(ring, 0.42, 0.36)));
}
static void eye_of(Mem *m, const Own *o, RLayers *out) {
    const LooksSkin *k = o->k;
    const uint32_t seed = o->seed;
    const double cm = o->cm;
    RField iris = is(o, FACE_IS_IRIS), ring = BY(iris, 1. / (double)o->r->face->iris), threads = is(o, FACE_IS_THREADS);
#define VEIN(size, lo, s) STEPS(layered(PATTERN_KIND_RIDGE, size * cm / 0.0075, 4, k->seed + (s)), lo, 1.)
    // No iris is one clear colour: it is greyer than it looks from afar, its threads part over darker pits, and a wavy
    // edge runs round it a third of the way out.
    double grey = made_luma(k->eyes);
    // A dark eye's threads and ring are dark too: mixed with as much light colour as a blue one's, brown came out grey green.
    double pale = within((grey - 0.01) / 0.09, 0., 1.);
    // And under the wet of the eye it has to be the browner to be seen as brown at all.
    D3 e = made_to(k->eyes, d3(grey, grey, grey), 0.22 * pale);
    e = d3(e.c[0] * (1.9 - 0.9 * pale), e.c[1] * (1.35 - 0.35 * pale), e.c[2]);
#define LIT(t, by) made_to(made_lit(e, 1.8), made_to(e, t, by), pale)
    RPattern pit = made_pattern(PATTERN_KIND_SPOTS, 0.0011 * cm / 0.0075);
    pit.share = 0.42;
    pit.warp = 0.5;
    pit.seed = k->seed + 55;
    RField wavy = PLUS(PLUS(ring, BY(FBM(0.0013 * cm / 0.0075, 56), 0.22)), BY(threads, 0.08));
    // Not white: warm and grey, darker and redder to the corners, with veins that come in from them.
    COAT(.color = RAMP(STEPS(iris, 0.52, 1.22), HEX("#c4bab1"), HEX("#b9a99e"), HEX("#a5857a")), .rough = MAYBE(NUM(0.10)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
    COAT(.color = ONE(d3(0.62, 0.22, 0.18)), .mask = MAYBE(BY(TIMES(PLUS(BY(VEIN(0.0048, 0.88, 52), 0.6), BY(VEIN(0.0024, 0.90, 53), 0.35)), STEPS(iris, 0.62, 1.15)), 0.55)));
    COAT(.color = ONE(d3(0.66, 0.30, 0.27)), .mask = MAYBE(BY(is(o, FACE_IS_INNER), 0.75)));
    COAT(.color = RAMP(PLUS(BY(threads, 0.75), BY(FBM(0.0016 * cm / 0.0075, 54), 0.25)), made_dim(e, 0.20), made_dim(e, 0.72), LIT(d3(0.95, 0.90, 0.80), 0.30)), .rough = MAYBE(NUM(0.05)), .mask = MAYBE(STEPS(ring, 1.06, 0.92)));
    SHADE(d3(0.42, 0.40, 0.40), BY(TIMES(TIMES(STEPS(made_noise(pit), 0.05, 0.55), STEPS(ring, 0.55, 0.70)), STEPS(ring, 1., 0.88)), 0.60));
    COAT(.color = ONE(LIT(d3(0.80, 0.72, 0.58), 0.30)), .mask = MAYBE(BY(TIMES(TIMES(STEPS(wavy, 0.62, 0.72), STEPS(wavy, 0.86, 0.75)), STEPS(threads, 0.3, 0.8)), 0.45)));
    // A warmer ring round the pupil, and the dark edge where the iris goes under the white.
    COAT(.color = ONE(LIT(d3(0.52, 0.33, 0.14), 0.65)), .mask = MAYBE(BY(TIMES(STEPS(ring, 0.66, 0.36), PLUS(BY(threads, 0.7), NUM(0.2))), 0.7)));
    SHADE(d3(0.16, 0.15, 0.16), BY(TIMES(STEPS(ring, 0.72, 0.96), STEPS(ring, 1.16, 0.98)), 0.70));
    COAT(.color = ONE(d3(0.006, 0.006, 0.006)), .mask = MAYBE(STEPS(PLUS(ring, BY(threads, 0.05)), 0.40, 0.34)));
    // The shadow of the upper lid and its lashes.
    SHADE(d3(0.22, 0.17, 0.17), BY(is(o, FACE_IS_UNDER), 0.85));
}
static void teeth_of(Mem *m, const Own *o, RLayers *out) {
    const uint32_t seed = o->seed;
    const RHumanFace *f = o->r->face;
    const D3 white = d3(1., 1., 1.);
    if (o->brute) {
        // Nobody brushes a brute's: horn yellow, brown toward the gum, stained in streaks.
        const double coarse = o->coarse, mid = (double)f->mouth.c[1].c[2], tall = 0.62 * o->cm;
        D3 old = HEX("#a08a5c");
        COAT(.color = RAMP(PLUS(BY(FBM(0.005 * coarse, 61), 0.7), BY(FBM(0.0016 * coarse, 65), 0.3)), made_dim(old, 0.42), old, made_to(old, HEX("#d8cba4"), 0.5)),
            .rough = MAYBE(PLUS(BY(FBM(0.004 * coarse, 66), 0.25), NUM(0.22))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(FBM(0.003 * coarse, 67), 5e-4)));
        SHADE(d3(0.30, 0.17, 0.09), BY(PLUS(STEPS(axis(2), mid + 0.15 * tall, mid + 0.75 * tall), STEPS(axis(2), mid - 0.55 * tall, mid - 1.1 * tall)), 0.85));
    } else if (o->r->caged && f->iris < 0.50f) {
        // Real ones are ivory, yellower to the gum and clear at their edge, and dark only where one meets the next.
        D3 ivory = o->r->close ? HEX("#e0d4ba") : HEX("#efe6d4");
        COAT(.color = RAMP(PLUS(BY(FBM(0.005, 61), 0.6), BY(FBM(0.0015, 65), 0.4)), made_to(ivory, HEX("#c9ab7c"), 0.42), ivory, made_to(ivory, white, 0.25)),
            .rough = MAYBE(NUM(0.16)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(FBM(0.0012, 66), 6e-5)));
        // Seen close, the light finds the gaps itself, and a flat tooth so near the lips would be taken for one.
        if (!o->r->close) SHADE(d3(0.42, 0.26, 0.18), BY(STEPS(cavity(0.0016), 0.25, 0.9), 0.75));
    } else {
        D3 ivory = HEX("#e8dfcb");
        COAT(.color = RAMP(FBM(0.006, 61), made_dim(ivory, 0.82), ivory), .rough = MAYBE(NUM(0.24)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(STEPS(is(o, FACE_IS_TEETH), 0., 0.35), 4e-4)));
        SHADE(d3(0.30, 0.18, 0.13), BY(STEPS(is(o, FACE_IS_TEETH), 0.16, 0.), 0.85));
    }
}
static void mouth_of(Mem *m, const Own *o, RLayers *out) {
    const uint32_t seed = o->seed;
    RField wet = FBM(0.008, 62);
    COAT(.color = o->brute ? RAMP(wet, HEX("#4d322c"), HEX("#86625a"), HEX("#9a786c")) : RAMP(wet, HEX("#5a1f1f"), HEX("#8a3a36")), .rough = MAYBE(NUM(0.28)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(FBM(0.003, 63), 2e-4)));
    if (o->r->caged) COAT(.color = ONE(o->red ? d3(0.72, 0.38, 0.35) : o->blood), .rough = MAYBE(NUM(0.18)), .mask = MAYBE(STEPS(near_both(m, o->r->face->eye, 2.2 * o->cm), 0., 0.02)));
}
/// Each lock is a part of its own, so its strands run the way it lies.
static void hair_of(Mem *m, const Own *o, RLayers *out) {
    const LooksSkin *k = o->k;
    const D3 g = k->hair, way = d3(36., 1., 1.);
    RField fine = PLUS(BY(stretched(PATTERN_KIND_FIBRES, 0.0026, way, 2, k->seed + 71), 0.55), BY(stretched(PATTERN_KIND_FIBRES, 0.009, way, 2, k->seed + 72), 0.45));
    COAT(.color = RAMP(STEPS(fine, 0.2, 0.8), made_dim(g, 0.42), g, made_to(made_lit(g, 1.5), d3(0.8, 0.7, 0.55), 0.04)), .rough = MAYBE(PLUS(BY(fine, -0.12), NUM(0.62))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(fine, 3e-4)), .grain = made_grain("hair", 1.));
    SHADE(d3(0.45, 0.42, 0.40), BY(cavity(0.02), 0.8));
}
/// A tusk is yellow, brown where it comes out between the lips, and scratched along.
static void tusk_of(Mem *m, const Own *o, RLayers *out) {
    const RHumanFace *f = o->r->face;
    D3 c = HEX("#cdb98c");
    RField along = stretched(PATTERN_KIND_FBM, 0.010, d3(1., 1., 7.), 4, o->k->seed + 64);
    RField root = near_both(m, v3(f->mouth.c[0].c[0] * 0.68f, f->mouth.c[1].c[1], f->mouth.c[1].c[2]), 2.6 * o->cm);
    COAT(.color = RAMP(along, made_dim(c, 0.55), c, made_to(c, d3(1., 1., 1.), 0.25)), .rough = MAYBE(PLUS(BY(along, 0.2), NUM(0.24))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(along, 3e-4)));
    SHADE(d3(0.42, 0.27, 0.15), BY(STEPS(PLUS(root, BY(LESS(along, NUM(0.5)), 0.4)), 0.35, 0.95), 0.85));
}

static RLayers same(Mem *m, RLayers of) { return (RLayers){.p = made_copy(m, of.p, of.n, sizeof(RLayer)), .n = of.n, .cap = of.n ? of.n : 1}; }
bool looks_person(Mem *m, const LooksPerson *r, const LooksSkin *k, const LooksHelp *help, RTextMats *all) {
    const D3 c = k->skin;
    Own own = {.r = r, .k = k, .c = c, .light = made_luma(c), .cm = (double)r->face->cm, .red = c.c[0] > c.c[1] * 1.15, .brute = r->brute, .seed = k->seed * 97};
    // Blood under pale skin reddens it; under dark skin it deepens it. Of no red skin (a goblin's) it keeps the hue.
    own.blood = own.red ? made_to(d3(c.c[0] * 0.92, c.c[1] * 0.42, c.c[2] * 0.42), c, 0.12) : d3(c.c[0] * 0.95, c.c[1] * 0.55, c.c[2] * 0.6);
    own.hand = (double)len(sub(r->finger[2][0], r->hand)) / 0.0855;
    // Its pores are as much larger as its hands are, and coarser than a man's.
    own.coarse = r->brute ? 1.35 * most(own.hand, 0.8) : 1.;
    const Own *o = &own;
    // A brute's hide is dry: patches of oil on a skin so dark would shine as if it were wet clay.
    LooksPlain plain = {.color = c, .wear = r->brute ? 0.25 : 0.05, .dirt = r->brute ? 0.45 : 0.03, .rough = least(k->rough + (r->brute ? 0.14 : 0.), 1.), .scale = own.coarse, .seed = k->seed};
    RLayers skin = {0};
    if (!help->skin(help->of, m, &plain, &skin)) return false;
    skin = same(m, skin);
    // Nor is there any of its grain on a nail.
    for (size_t i = 0; i < skin.n; i++) if (AT(skin, i).height) AT(skin, i).height = MAYBE(TIMES(*AT(skin, i).height, TURNED(say(HIDE_IS_NAIL))));
    if (r->brute) hide_of_a_brute(m, o, &skin);
    // What its age and `skin()` put on it, known once its body is made.
    size_t bare_of = skin.n;
    looks_marks(m, k->seed, own.coarse, &skin);
    if (r->brute) looks_leathery(m, own.coarse, &skin);
    RLayers trunk = same(m, skin), head = same(m, skin), mouth = {0}, eye = {0}, teeth = {0}, hair = {0};
    trunk_of(m, o, bare_of, &trunk);
    if (r->trunk) underwear(m, o, &trunk);
    if (r->caged) looks_face(m, r, k, own.cm, &head); else plain_head(m, o, &head);
    if (r->caged) eye_of(m, o, &eye); else plain_eye(m, o, &eye);
    mouth_of(m, o, &mouth);
    teeth_of(m, o, &teeth);
    hair_of(m, o, &hair);
    PUSH(m, *all, (RTextMat){T("Skin"), {trunk}});
    PUSH(m, *all, (RTextMat){T("Head"), {head}});
    PUSH(m, *all, (RTextMat){T("Mouth"), {mouth}});
    PUSH(m, *all, (RTextMat){T("Eye"), {eye}});
    PUSH(m, *all, (RTextMat){T("Teeth"), {teeth}});
    PUSH(m, *all, (RTextMat){T("Hair"), {hair}});
    if (!r->brute) return true;
    RLayers tusk = {0};
    tusk_of(m, o, &tusk);
    PUSH(m, *all, (RTextMat){T("Tusk"), {tusk}});
    return true;
}
double looks_person_dense(Text mat) {
    static const struct { const char *name; double by; } OF[5] = {{"Head", 3.6}, {"Eye", 5.}, {"Hair", 1.2}, {"Teeth", 0.8}, {"Mouth", 0.5}};
    for (int i = 0; i < 5; i++) if (recipe_is(mat, OF[i].name)) return OF[i].by;
    return 0.;
}
