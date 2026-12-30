// src/star_suit.rs in C: `tex.suit(f, ..)`: a close suit of two tones, cut by curves that flow over the body. The curves are places on it, so they
// lie the same on any body; which side of the nearest of them a place is says its tone, and how far off it is where a rib, a stud or a stitch goes.
#include "call/clothes.h"
#include "stuff/made.h"

/// Bone, how far along it, degrees round it, metres up from there on a body 1.8 m tall, and whether it is a point.
typedef struct { const char *bone; double along, round, up; bool point; } P;
/// The patches there are. Each is closed; its points are the thorns. It lies on both sides of the body each by itself, or once: its left half
/// drawn and the right its mirror image.
typedef struct { const char *name; bool half; size_t n; P p[24]; } Patch;
static const Patch PATCHES[] = {
    {"chest", true, 12, {
        {"neck_01", 0., 0., -0.012, false}, {"spine_05", 0., 62., 0.062, true}, {"spine_05", 0., 50., 0.012, false}, {"spine_04", 0., 86., 0.022, true}, {"spine_04", 0., 50., -0.03, false},
        {"spine_03", 0., 80., 0.0, true}, {"spine_03", 0., 40., -0.03, false}, {"spine_02", 0., 33., -0.01, false}, {"spine_01", 0., 74., 0.03, true}, {"spine_01", 0., 36., -0.01, false},
        {"pelvis", 0., 26., 0.0, false}, {"pelvis", 0., 0., -0.085, true}}},
    {"back", true, 9, {
        {"neck_01", 0., 180., 0.03, true}, {"spine_05", 0., 160., 0.03, false}, {"spine_05", 0., 122., 0.04, true}, {"spine_04", 0., 158., -0.01, false}, {"spine_03", 0., 128., 0., true},
        {"spine_02", 0., 166., 0., false}, {"spine_01", 0., 160., 0., false}, {"pelvis", 0., 128., 0.03, true}, {"pelvis", 0., 180., -0.05, true}}},
    {"shoulders", false, 6, {
        {"upperarm_l", -0.1, 20., 0., true}, {"upperarm_l", 0.12, 40., 0., false}, {"upperarm_l", 0.62, 84., 0., true}, {"upperarm_l", 0.2, 124., 0., false}, {"upperarm_l", -0.1, 150., 0., true},
        {"upperarm_l", -0.12, 90., 0., false}}},
    {"forearms", false, 15, {
        {"upperarm_l", 0.66, 100., 0., true}, {"upperarm_l", 0.95, 62., 0., false}, {"lowerarm_l", 0.14, 26., 0., false}, {"lowerarm_l", 0.1, -24., 0., true}, {"lowerarm_l", 0.42, -30., 0., false},
        {"lowerarm_l", 0.78, -48., 0., false}, {"lowerarm_l", 1.02, -40., 0., true}, {"lowerarm_l", 0.98, 60., 0., false}, {"lowerarm_l", 1.06, 90., 0., true}, {"lowerarm_l", 0.98, 130., 0., false},
        {"lowerarm_l", 0.98, 208., 0., true}, {"lowerarm_l", 0.6, 196., 0., false}, {"lowerarm_l", 0.2, 196., 0., true}, {"lowerarm_l", 0.12, 150., 0., false}, {"upperarm_l", 0.94, 134., 0., false}}},
    {"knees", false, 10, {
        {"thigh_l", 0.5, 40., 0., true}, {"thigh_l", 0.78, 50., 0., false}, {"thigh_l", 0.95, 62., 0., false}, {"calf_l", 0.04, 104., 0., true}, {"calf_l", 0.12, 52., 0., false},
        {"calf_l", 0.42, 6., 0., true}, {"calf_l", 0.12, -44., 0., false}, {"calf_l", 0.02, -92., 0., true}, {"thigh_l", 0.95, -52., 0., false}, {"thigh_l", 0.8, -22., 0., false}}},
    {"shins", false, 14, {
        {"calf_l", 0.1, 92., 0., true}, {"calf_l", 0.28, 50., 0., false}, {"calf_l", 0.24, 0., 0., true}, {"calf_l", 0.34, -44., 0., false}, {"calf_l", 0.2, -96., 0., true},
        {"calf_l", 0.5, -100., 0., false}, {"calf_l", 0.76, -120., 0., false}, {"calf_l", 1.04, -150., 0., true}, {"calf_l", 1.02, -60., 0., false}, {"calf_l", 1.02, 0., 0., false},
        {"calf_l", 1.02, 60., 0., false}, {"calf_l", 1.04, 150., 0., true}, {"calf_l", 0.76, 124., 0., false}, {"calf_l", 0.46, 104., 0., false}}},
    {"legs", false, 21, {
        {"thigh_l", 0.46, 46., 0., true}, {"thigh_l", 0.76, 50., 0., false}, {"thigh_l", 0.95, 60., 0., false}, {"calf_l", 0.04, 108., 0., true}, {"calf_l", 0.14, 62., 0., false},
        {"calf_l", 0.3, 54., 0., false}, {"calf_l", 0.36, 112., 0., true}, {"calf_l", 0.52, 66., 0., false}, {"calf_l", 0.78, 84., 0., false}, {"calf_l", 1.04, 140., 0., true},
        {"calf_l", 1.03, 60., 0., false}, {"calf_l", 1.03, 0., 0., false}, {"calf_l", 1.03, -60., 0., false}, {"calf_l", 1.04, -140., 0., true}, {"calf_l", 0.78, -80., 0., false},
        {"calf_l", 0.5, -58., 0., false}, {"calf_l", 0.3, -112., 0., true}, {"calf_l", 0.24, -54., 0., false}, {"calf_l", 0.02, -100., 0., true}, {"thigh_l", 0.94, -52., 0., false},
        {"thigh_l", 0.78, -22., 0., false}}},
    {"thighs", false, 6, {
        {"thigh_l", 0.02, 118., 0., true}, {"thigh_l", 0.2, 64., 0., false}, {"thigh_l", 0.4, 60., 0., false}, {"thigh_l", 0.86, 96., 0., true}, {"thigh_l", 0.5, 104., 0., false},
        {"thigh_l", 0.26, 112., 0., false}}},
    {"hips", false, 6, {
        {"pelvis", 0., 40., 0.075, true}, {"pelvis", 0., 70., 0.05, false}, {"pelvis", 0., 132., 0.08, true}, {"thigh_l", 0.06, 104., 0., false}, {"thigh_l", 0.3, 82., 0., true},
        {"thigh_l", 0.06, 60., 0., false}}},
};
typedef struct { const char *name, *of[8]; } Set;
static const Set SETS[] = {{"usual", {"chest", "back", "forearms", "legs"}}, {"all", {"chest", "back", "shoulders", "forearms", "hips", "thighs", "legs"}}};
typedef struct { const char *name; double rough, weave; } Like;
static const Like LIKE[] = {{"rubber", 0.42, 0.}, {"knit", 0.72, 0.00012}, {"leather", 0.5, 0.00016}, {"scales", 0.4, 0.0003}, {"metal", 0.3, 0.}, {"latex", 0.12, 0.}, {"vinyl", 0.09, 0.}, {"neoprene", 0.78, 0.00006}, {"spandex", 0.42, 0.00004}};

static const char *names(Star *s) { const char *all[COUNT(PATCHES)]; for (size_t i = 0; i < COUNT(all); i++) all[i] = PATCHES[i].name; Text t = call_listed(s, all, COUNT(all)); return call_say(s, "%.*s", TX(t)); }
static void turn(CallLooked *l) { for (size_t i = 0, j = l->n; i + 1 < j; i++) { j--; RReal6 x = l->p[i]; l->p[i] = l->p[j]; l->p[j] = x; } }
static bool starts(const char *t, const char *with) { return !strncmp(t, with, strlen(with)); }

/// A closed line with its inside on its right as one looks at it: for one round a limb, the side the limb ends on.
static void inward(CallLooked *l) {
    double n = (double)l->n, mid[3] = {0}, turned[3] = {0}, looks[3] = {0}, right = -0.;
    for (size_t i = 0; i < l->n; i++) for (int k = 0; k < 3; k++) { const double *q = l->p[i].c; mid[k] += (q[k] + q[k + 3] * 0.12) / n; looks[k] += q[k + 3] / n; }
    // How much of what is inside of it lies right of it.
    for (size_t i = 0; i + 1 < l->n; i++) {
        const double *p = l->p[i].c, *q = l->p[i + 1].c; double a[3], d[3], in = -0.;
        for (int k = 0; k < 3; k++) { a[k] = p[k] + p[k + 3] * 0.12; d[k] = q[k] + q[k + 3] * 0.12 - a[k]; }
        const double c[3] = {d[1] * p[5] - d[2] * p[4], d[2] * p[3] - d[0] * p[5], d[0] * p[4] - d[1] * p[3]};
        for (int k = 0; k < 3; k++) { turned[k] += c[k]; in += c[k] * (mid[k] - a[k]); }
        right += in;
    }
    // One that looks out all round goes round a limb: arms end outward, legs downward.
    bool ring = sqrt(-0. + looks[0] * looks[0] + looks[1] * looks[1] + looks[2] * looks[2]) < 0.3;
    if ((ring ? turned[0] * copysign(1., mid[0]) - turned[2] : right) < 0.) turn(l);
}

/// Thorns are drawn in or out along the line between those beside them. `sharp`: whether it is one still.
static P thorn(const Patch *of, size_t i, double thorns, bool *sharp) {
    P q = of->p[i]; size_t n = of->n;
    *sharp = q.point && thorns > 0.02;
    if (!q.point || thorns >= 1. || (of->half && (i == 0 || i == n - 1))) return q;
    const P *a = &of->p[(i + n - 1) % n], *b = &of->p[(i + 1) % n];
    if (strcmp(a->bone, q.bone) || strcmp(b->bone, q.bone)) return q;
    q.along += ((a->along + b->along) / 2. - q.along) * (1. - thorns); q.round += ((a->round + b->round) / 2. - q.round) * (1. - thorns); q.up += ((a->up + b->up) / 2. - q.up) * (1. - thorns);
    return q;
}
static Text word(Star *s, P q, bool sharp, double side, double tall) {
    Mem *m = store(s)->m; Text a = forge_real(m, q.along), u = forge_real(m, q.up * tall), r = forge_real(m, q.round * side);
    return SAY("%s:%.*s+0,0,%.*s@%.*s%s", q.bone, TX(a), TX(u), TX(r), sharp ? "!" : "");
}
static void patch(Star *s, const RFigureRecipe *f, Text name, double thorns, CallLookeds *out) {
    const Patch *of = NULL; double tall = call_size_of(f), left = -0.; RTexts places = {0}; bool sharp; D2 round_[48]; CallLooked l = {0};
    if (BAD) return;
    for (size_t i = 0; i < COUNT(PATCHES) && !of; i++) if (recipe_is(name, PATCHES[i].name)) of = &PATCHES[i];
    if (!of) {
        const char *known[COUNT(PATCHES) + COUNT(SETS)], *near;
        for (size_t i = 0; i < COUNT(PATCHES); i++) known[i] = PATCHES[i].name;
        for (size_t i = 0; i < COUNT(SETS); i++) known[COUNT(PATCHES) + i] = SETS[i].name;
        near = star_nearest(s, name, known, COUNT(known));
        star_fail(s, "suit() `light_on` has no %q%s: there are %s; or a closed line of your own, f.line([..])", name, near ? call_say(s, "; did you mean \"%s\"?", near) : "", names(s));
        return;
    }
    size_t n = of->n; bool behind = of->p[0].round > 90.;
    for (size_t i = 0; i < n; i++) { P q = thorn(of, i, thorns, &sharp); ADD(places, word(s, q, sharp, 1., tall)); }
    // The middle of the body looks to its left at 90 degrees: the other half is at as many less than none. Behind, 180 and more degrees round: the
    // way from the one half to the other is not by the front.
    if (of->half) for (size_t i = n - 1; i-- > 1;) { P q = thorn(of, i, thorns, &sharp); if (behind) q.round -= 360.; ADD(places, word(s, q, sharp, -1., tall)); }
    RReal6Bools all = call_drawn(s, f, &places, true, "suit()");
    for (size_t i = 0; i < all.n; i++) ADD(l, all.p[i].a);
    // Laid out flat, degrees by height, one sees which way round it was drawn: its inside is to be on its right.
    for (size_t i = 0; i < n && !BAD; i++) {
        const P *q = &of->p[i]; CallLine at = {0};
        if (strstr(q->bone, "arm")) round_[i] = (D2){{q->round, -q->along - (starts(q->bone, "lower") ? 1. : 0.)}};
        else { P flat = {q->bone, q->along, 0., q->up, false}; if (call_line_at(s, &f->bones, word(s, flat, false, 1., tall), &at)) round_[i] = (D2){{q->round, at.at.c[2]}}; }
    }
    if (BAD) return;
    size_t m = n;
    if (of->half) for (size_t i = n; i-- > 0;) round_[m++] = (D2){{(behind ? 360. : 0.) - round_[i].c[0], round_[i].c[1]}};
    for (size_t i = 0; i < m; i++) { const double *a = round_[i].c, *b = round_[(i + 1) % m].c; left += a[0] * b[1] - b[0] * a[1]; }
    if (left > 0.) turn(&l);
    if (!of->half) { CallLooked o = call_line_other(store(s)->m, &l); turn(&o); ADD(*out, o); }
    ADD(*out, l);
}

static RLines way(Star *s, const CallLookeds *l) {
    RLines o = {0};
    for (size_t i = 0; i < l->n; i++) { RLineOns one = {0}; for (size_t k = 0; k < l->p[i].n; k++) { const double *c = l->p[i].p[k].c; ADD(one, (RLineOn){.is = LINE_ON_OUT, .out = {d3(c[0], c[1], c[2]), d3(c[3], c[4], c[5])}}); } ADD(o.a, one); }
    return o;
}
/// The lines of the suit: those of its arms by themselves, for an arm hangs nearer to the side than to its own cut.
typedef struct { RLines body, arms; RField arm; } Cut;
static RField lined(RLines points, RLineIs is) { return (RField){.is = FIELD_LINE, .line = {points, is}}; }
static RField both(Mem *m, const Cut *c, RField arms, RField body) { return PLUS(TIMES(arms, c->arm), TIMES(body, TURNED(c->arm))); }
static RField cut_line(Mem *m, const Cut *c, RLineIs is) { return both(m, c, lined(c->arms, is), lined(c->body, is)); }
static RLineOns near(Star *s, const RFigureRecipe *f, const char *const at[3], double side) {
    RLineOns o = {0}; CallLine l = {0};
    for (int i = 0; i < 3 && !BAD; i++) if (call_line_at(s, &f->bones, recipe_words(at[i]), &l)) ADD(o, (RLineOn){.is = LINE_ON_NEAR, .near = d3(l.at.c[0] * side, l.at.c[1], l.at.c[2])});
    return o;
}
static Cut cut_of(Star *s, const RFigureRecipe *f, const CallLookeds *body, const CallLookeds *arms) {
    static const char *const ARM[] = {"upperarm_l:.22", "lowerarm_l", "hand_l"}, *const BACK[] = {"pelvis", "spine_03", "neck_01"};
    Mem *m = store(s)->m; RLines arm = {0}, back = {0};
    ADD(arm.a, near(s, f, ARM, 1.)); ADD(arm.a, near(s, f, ARM, -1.)); ADD(back.a, near(s, f, BACK, 1.));
    return (Cut){way(s, body), way(s, arms), STEPS(PLUS(lined(back, LINE_IS_OFF), BY(lined(arm, LINE_IS_OFF), -2.4)), -0.004, 0.004)};
}

/// What the suit is made of.
typedef struct { D3 light, dark; RD3Opt trim; double rough[2], weave; bool metal; double raise, ribs, studs, fade, wear; uint32_t seed; } Suit;
/// How far off nothing.
static RField away(Mem *m, RField f) { D2s p = {0}; PUSH(m, p, (D2){{-1., 1.}}); PUSH(m, p, (D2){{0., 0.}}); PUSH(m, p, (D2){{1., 1.}}); return (RField){.is = FIELD_CURVE, .curve = {made_box(m, f), p}}; }
static RField noise(const Suit *s, RPatternKind kind, double size, uint32_t seed) { RPattern p = made_pattern(kind, size); p.seed = s->seed * 97u + seed; return made_noise(p); }
static RLayers layers(Mem *m, const Suit *s, const Cut *cut, const RLines *soft) {
    #define FBM(size, seed) noise(s, PATTERN_KIND_FBM, size, seed)
    RLayers v = {0}, *out = &v; RField side = cut_line(m, cut, LINE_IS_SIDE), far = cut_line(m, cut, LINE_IS_OFF);
    // The dark tone, with a slow change of shade and its weave.
    COAT(.color = RAMP(FBM(0.09, 3), made_lit(s->dark, 0.86), made_lit(s->dark, 1.16)), .rough = MAYBE(PLUS(BY(FBM(0.02, 5), 0.12), NUM(s->rough[1] - 0.06))), .metal = MAYBE(NUM(0.)));
    if (s->weave > 0.) COAT(.height = MAYBE(BY(FBM(0.0021, 7), s->weave)));
    // Stretched where the body bends: long shallow drags across.
    COAT(.height = MAYBE(BY(FBM(0.035, 11), 0.0007)));
    // Ribs beside the cut, each lying as it does, fewer and lower as they go away from it; here and there, not all along.
    if (s->ribs > 0.) {
        const double every = 0.0085; RField there = STEPS(FBM(0.16, 17), 0.47, 0.56);
        for (int k = 0; k < 5; k++) {
            double at = -(0.012 + every * (double)k); RField on = TIMES(STEPS(away(m, PLUS(side, NUM(-at))), every * 0.42, every * 0.1), there);
            COAT(.color = ONE(made_lit(s->dark, 1.5)), .rough = MAYBE(NUM(s->rough[1] * 0.7)), .height = MAYBE(NUM(0.0011 * s->ribs * (1. - (double)k * 0.13))), .mask = MAYBE(on));
        }
    }
    // The light tone: a piece of its own thickness laid on, its edge rounded over.
    RField light = TIMES(STEPS(side, -0.0003, 0.0005), STEPS(far, 0.42, 0.38));
    if (soft) light = TIMES(light, MOST(STEPS(lined(*soft, LINE_IS_SIDE), s->fade * 0.5, -s->fade * 0.5), STEPS(lined(*soft, LINE_IS_OFF), 0.3, 0.32)));
    COAT(.height = MAYBE(BY(TIMES(STEPS(side, -0.0004, 0.0016), STEPS(far, 0.42, 0.38)), s->raise)));
    COAT(.color = RAMP(FBM(0.07, 23), made_lit(s->light, 0.9), made_lit(s->light, 1.04)), .rough = MAYBE(PLUS(BY(FBM(0.03, 29), 0.1), NUM(s->rough[0] - 0.05))), .metal = s->metal ? MAYBE(NUM(1.)) : NULL, .mask = MAYBE(light));
    // Pressed in along its edge, and stitched there.
    RField edge = away(m, PLUS(side, NUM(-0.0062)));
    COAT(.height = MAYBE(BY(STEPS(edge, 0.0011, 0.0003), -s->raise * 0.55)));
    COAT(.color = ONE(made_lit(s->light, 0.62)), .mask = MAYBE(TIMES(BY(STEPS(edge, 0.0012, 0.0004), 0.55), light)));
    // The gap round it, dark, and a fine cord in that when it is asked for.
    COAT(.color = ONE(made_lit(s->dark, 0.35)), .rough = MAYBE(NUM(0.85)), .height = MAYBE(NUM(-0.0005)), .mask = MAYBE(BY(STEPS(away(m, PLUS(side, NUM(0.0011))), 0.0014, 0.0007), 0.9)));
    if (s->trim.is) {
        RField off = away(m, PLUS(side, NUM(0.0016)));
        COAT(.color = ONE(s->trim.v), .rough = MAYBE(NUM(0.24)), .metal = MAYBE(NUM(1.)), .height = MAYBE(BY(POWER(STEPS(off, 0.0013, 0.), 0.6), 0.0009)), .mask = MAYBE(STEPS(off, 0.0014, 0.0009)));
    }
    // Small raised studs in rows on the dark, following the cut.
    if (s->studs > 0.) {
        static const double IN[] = {0.0165, 0.0255}; RField there = STEPS(FBM(0.2, 41), 0.5, 0.58); double size = 0.0042 * s->studs;
        for (int i = 0; i < 2; i++) {
            #define ROW(of) ((RField){.is = FIELD_STITCH, .stitch = {.points = of, .long_ = size, .gap = size * 1.35, .wide = size, .off = -IN[i]}})
            RField on = both(m, cut, ROW(cut->arms), ROW(cut->body));
            if (s->ribs > 0.) on = TIMES(on, TURNED(there));
            COAT(.color = ONE(made_lit(s->dark, 0.5)), .mask = MAYBE(BY(STEPS(on, 0., 0.2), 0.6)));
            COAT(.color = ONE(made_lit(s->dark, 1.9)), .rough = MAYBE(NUM(0.3)), .height = MAYBE(BY(on, size * 0.42)), .mask = MAYBE(STEPS(on, 0.12, 0.45)));
        }
    }
    // Rubbed on what stands out, and dirt where it does not.
    if (s->wear > 0.) {
        COAT(.color = ONE(d3(0.32, 0.28, 0.24)), .mask = MAYBE(BY(TIMES(STEPS(((RField){.is = FIELD_CAVITY, .cavity = 0.004}), 0.5, 0.9), FBM(0.05, 47)), 0.5 * s->wear)), .multiply = true);
        COAT(.rough = MAYBE(NUM(0.7)), .mask = MAYBE(BY(STEPS(FBM(0.028, 53), 0.55, 0.8), 0.35 * s->wear)));
    }
    return v;
}

static double upto(Bound *b, const char *n, double usual, double most_) {
    double v = real(b, n, usual);
    if (!among(v, 0., most_)) star_fail(b->s, "%s is from 0 to %g, not %g", call_what(b, n), most_, v);
    return v;
}
static D3 color(Bound *b, const char *n, const char *usual) { return has(b, n) ? call_color(b->s, got(b, n), call_what(b, n)) : made_hex(usual); }
CALL(do_suit) {
    UNUSED_;
    OPTIONS(b, "suit", 1, "on", "light", "dark", "light_on", "thorns", "ribs", "studs", "fade", "edge", "trim", "like", "wear", "seed");
    const RFigureRecipe *f = call_figure(s, call_or_none(&b, "on"));
    if (!f) return WRONG_;
    double thorns = upto(&b, "thorns", 1., 1.); CallLookeds cut = {0}, arms = {0}, rings = {0}; Val v = got(&b, "light_on"), usual = star_text(s, T("usual")); const Val *p = &usual; size_t n = 1; const char *what = call_what(&b, "light_on");
    if (BAD) return WRONG_;
    if (is_text(v)) p = &v; else if (given(v) && !star_a_list(s, v, what, &p, &n)) return WRONG_;
    for (size_t i = 0; i < n && !BAD; i++) {
        if (!is_text(p[i])) continue;
        Text t = said(p[i]), of[8]; size_t many = 1; of[0] = t;
        for (size_t k = 0; k < COUNT(SETS); k++) if (recipe_is(t, SETS[k].name)) for (many = 0; many < 8 && SETS[k].of[many]; many++) of[many] = recipe_words(SETS[k].of[many]);
        for (size_t k = 0; k < many && !BAD; k++) patch(s, f, of[k], thorns, recipe_is(of[k], "forearms") || recipe_is(of[k], "shoulders") ? &arms : &cut);
    }
    for (size_t i = 0; i < n && !BAD; i++) {
        if (is_text(p[i])) continue;
        RLines l = call_lines(s, p[i], what);
        for (size_t k = 0; k < l.a.n && !BAD; k++) {
            CallLooked one = {0}; double gap = 1.;
            for (size_t j = 0; j < l.a.p[k].n; j++) {
                const RLineOn *o = &l.a.p[k].p[j];
                if (o->is == LINE_ON_NEAR) STOP("%s: %t says no way out of the body: f.line([\"spine_04@0\", ..]) does", what, show(s, recipe_way_D3(), &o->near));
                const double *c = o->out.a.c, *d = o->out.b.c;
                ADD(one, (RReal6){{c[0], c[1], c[2], d[0], d[1], d[2]}});
            }
            if (one.n) { gap = -0.; for (int j = 0; j < 6; j++) gap += fabs(one.p[0].c[j] - one.p[one.n - 1].c[j]); }
            if (gap > 0.02) STOP("%s: a line of your own is closed: its first place said again at its end", what);
            inward(&one);
            ADD(arms, one); ADD(cut, one);
        }
    }
    if (BAD) return WRONG_;
    if (!cut.n && !arms.n) STOP("%s should name a piece at least: %s", what, names(s));
    Text like = text(&b, "like", "rubber"); const Like *is = NULL;
    if (BAD) return WRONG_;
    for (size_t i = 0; i < COUNT(LIKE) && !is; i++) if (recipe_is(like, LIKE[i].name)) is = &LIKE[i];
    if (!is) { const char *all[COUNT(LIKE)]; for (size_t i = 0; i < COUNT(LIKE); i++) all[i] = LIKE[i].name; STOP("%s is one of %t, not %q", call_what(&b, "like"), call_listed(s, all, COUNT(LIKE)), like); }
    Suit o = {.rough = {is->rough, is->rough + 0.06}, .weave = is->weave, .metal = recipe_is(like, "metal")};
    o.fade = upto(&b, "fade", 0., 0.3);
    // Out over the hand and gone before it: two rings, the light on the body's side of them.
    if (o.fade > 0.) for (int i = 0; i < 2 && !BAD; i++) {
        CallLine at; CallLooked r = {0}, other;
        if (!call_line_at(s, &f->bones, i ? T("calf_l:.9@0") : T("lowerarm_l:.9@0"), &at)) return WRONG_;
        call_line_ring(store(s)->m, &at, 0., 0., &r); inward(&r);
        other = call_line_other(store(s)->m, &r); turn(&other);
        ADD(rings, r); ADD(rings, other);
    }
    o.light = color(&b, "light", "#e4dccb"); o.dark = color(&b, "dark", "#232327"); if (has(&b, "trim")) o.trim = (RD3Opt){true, call_color(s, got(&b, "trim"), call_what(&b, "trim"))};
    o.raise = upto(&b, "edge", 0.0012, 0.006); o.ribs = upto(&b, "ribs", 1., 2.); o.studs = upto(&b, "studs", 1., 2.); o.wear = upto(&b, "wear", 0.3, 1.); o.seed = count(&b, "seed", 1, 0);
    if (BAD) return WRONG_;
    Cut by = cut_of(s, f, &cut, &arms); RLines soft = way(s, &rings);
    return BAD ? WRONG_ : call_mat(s, layers(store(s)->m, &o, &by, o.fade > 0. ? &soft : NULL));
}
const Native call_SUITS[] = {TAKES("suit", do_suit)};
const size_t call_N_SUITS = COUNT(call_SUITS);
