// `f.bandage(...)`: strips of cloth wound round a limb, a trunk or a head. Each turn is a cord of f.cord(), flat and wide, laid over the
// one before it; round a head they are drawn tight from brow to nose to chin as cloth is, over the hull of it and not into every hollow.
#include "call/figure.h"
#include "call/clothes.h"

const char *const call_BANDAGE[7] = {"at", "mat", "wide", "much", "loose", "seed", "high"};

/// From how far along a bone to how far. `sided`: on both sides, _l and _r put to it. `tight`: over the hull of all that bone holds.
typedef struct { const char *word, *bone; double from, to; bool sided, tight; } Wound;
static const Wound WOUND[] = {
    {"head", "head", -0.02, 0.235, false, true}, {"eyes", "head", 0.085, 0.125, false, true}, {"mouth", "head", 0.005, 0.045, false, true}, {"brow", "head", 0.13, 0.165, false, true}, {"neck", "neck_01", 0.85, 1.9, false, false},
    {"chest", "spine_03", 0.1, 1.8, false, false}, {"belly", "spine_01", 0., 2.1, false, false}, {"hips", "spine_01", -1.3, 0., false, false}, {"upperarms", "upperarm", 0.25, 0.95, true, false}, {"elbows", "lowerarm", -0.12, 0.2, true, false},
    {"forearms", "lowerarm", 0.12, 0.97, true, false}, {"wrists", "lowerarm", 0.72, 1.02, true, false}, {"hands", "hand", 0.12, 0.85, true, false}, {"thighs", "thigh", 0.22, 0.9, true, false}, {"knees", "calf", -0.1, 0.16, true, false},
    {"shins", "calf", 0.12, 0.95, true, false}, {"ankles", "calf", 0.82, 1.0, true, false}};
static const struct { const char *word, *of[10]; } SETS[] = {
    {"arms", {"upperarms", "elbows", "forearms"}}, {"legs", {"thighs", "knees", "shins"}}, {"trunk", {"hips", "belly", "chest"}},
    {"all", {"legs", "hips", "belly", "chest", "arms", "hands", "neck", "head"}}};
static bool of_word(Text t, const char *w) { size_t n = strlen(w); return recipe_is(t, w) || (n && w[n - 1] == 's' && t.n == n - 1 && !memcmp(t.p, w, n - 1)); }

static double ranged(Bound *b, const char *n, double usual, double lo, double hi) { return star_has(b, n) ? call_among(b->s, call_what(b, n), real(b, n, usual), lo, hi) : usual; }
typedef struct { const char *mat; double wide, high, much, loose; uint32_t seed; RSpan at; } Winds;
/// 0 to 1, by the seed and which of them is asked.
static double chance(uint32_t *seed) { uint32_t x = *seed += 0x9e3779b9u; x ^= x >> 16; x *= 0x21f0aaadu; x ^= x >> 15; x *= 0x735a2d97u; x ^= x >> 15; return (double)x / 4294967296.; }
static void strip(Star *s, RFigureRecipe *f, const Winds *o, const CallLine *p, double tilt, double turn, const Wound *w, Text bone) {
    CallLooked l = {0}; RReal6Bools line = {0};
    call_line_ring(store(s)->m, p, tilt, turn, &l);
    for (size_t i = 0; i < l.n; i++) ADD(line, (RReal6Bool){l.p[i], false});
    RPanelRecipe q = {.name = recipe_words(call_say(s, "%s_wound", o->mat)), .mat = recipe_words(o->mat), .along = {true, o->wide}, .thick = o->high, .stiff = 0.3, .fine = within(o->wide * 0.5, 0.008, 0.024), .span = o->at};
    q.fewer = (RRealOpt){true, w->tight ? 0.4 : 0.28};                          // a mummy has forty of them
    if (w->sided) q.beside = (RTextOpt){true, bone};
    if (w->tight) q.over = (RTextOpt){true, recipe_words(w->bone)};
    ADD(q.outline, line);
    ADD(f->panels, q);
}
static void wind(Star *s, RFigureRecipe *f, Winds *o, const Wound *w, const char *side) {
    CallLine a, b; Text bone = recipe_words(call_say(s, "%s%s", w->bone, side));
    // On a head by metres of a man of 1.8 m: how far a bone of it reaches says nothing.
    const double tall = f->human ? f->human->height / 1.8 : 1.;
    if (!call_line_at(s, &f->bones, w->tight ? recipe_words(call_say(s, "%.*s@0", (int)bone.n, bone.p)) : recipe_words(call_say(s, "%.*s:%g@0", (int)bone.n, bone.p, w->from)), &a)) return;
    b = a;
    if (w->tight) for (int k = 0; k < 3; k++) { double up = k == 2 ? tall : 0.; b.at.c[k] = a.at.c[k] + up * w->to; a.at.c[k] += up * w->from; }
    else if (!call_line_at(s, &f->bones, recipe_words(call_say(s, "%.*s:%g@0", (int)bone.n, bone.p, w->to)), &b)) return;
    const D3 go = d3(b.at.c[0] - a.at.c[0], b.at.c[1] - a.at.c[1], b.at.c[2] - a.at.c[2]); const double long_ = sqrt(ddot(go, go));
    const bool whole = w->tight && recipe_is(recipe_words(w->word), "head");
    // Each covers a good third of the one before; with less of it there are gaps.
    size_t n = (size_t)within(ceil(long_ / (o->wide * 0.62) * o->much), 1., 40.);
    if (whole) for (int i = 0; i < 3; i++) {
        // Over the crown and under the jaw first, so that the turns round the brow hold them.
        double lean = chance(&o->seed), off = chance(&o->seed); CallLine c = a;
        if ((double)i >= ceil(3. * o->much)) break;
        c.level = false; c.axis = d3(0.18 * (lean - 0.5), 1., 0.30 - 0.32 * (double)i);
        c.at = d3(a.at.c[0], a.at.c[1] + tall * (0.035 - 0.035 * (double)i + 0.01 * (off - 0.5)), a.at.c[2] + tall * 0.12);
        strip(s, f, o, &c, 0., 0., w, bone);
    }
    for (size_t i = 0; i < n && !BAD; i++) {
        double x = ((double)i + 0.5) / (double)n, tilt = chance(&o->seed), turn = chance(&o->seed), off = chance(&o->seed) - 0.5; CallLine c = a;
        x = within(x + off * o->loose * 0.5 / (double)n, 0., 1.);
        for (int k = 0; k < 3; k++) c.at.c[k] = a.at.c[k] + go.c[k] * x;
        strip(s, f, o, &c, o->wide * (0.12 + (whole ? 0.45 : 0.30) * tilt + 0.25 * o->loose * tilt), (i % 2 ? 180. : 0.) + 60. * (turn - 0.5), w, bone);
    }
}
static void words(Star *s, RFigureRecipe *f, Winds *o, Text t, bool *found) {
    static const char *const SIDES[] = {"_l", "_r"};
    for (size_t i = 0; i < COUNT(SETS); i++) if (of_word(t, SETS[i].word)) for (size_t k = 0; k < COUNT(SETS[i].of) && SETS[i].of[k]; k++) words(s, f, o, recipe_words(SETS[i].of[k]), found);
    for (size_t i = 0; i < COUNT(WOUND) && !BAD; i++) {
        const Wound *w = &WOUND[i]; Text plain = t; int one = -1;
        if (t.n > 2) for (int k = 0; k < 2; k++) if (!memcmp(t.p + t.n - 2, SIDES[k], 2)) { one = k; plain.n = t.n - 2; }
        if (!of_word(plain, w->word) || (one >= 0 && !w->sided)) continue;
        *found = true;
        if (!w->sided) wind(s, f, o, w, "");
        else for (int k = 0; k < 2; k++) if (one < 0 || one == k) wind(s, f, o, w, SIDES[k]);
    }
}
void call_bandage(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; const Val *p, given_ = got(b, "at"); size_t n = 0; Text mat = given(got(b, "mat")) ? text(b, "mat", "Bandage") : recipe_words("Bandage");
    Winds o = {.wide = ranged(b, "wide", 0.045, 0.012, 0.08), .high = ranged(b, "high", 0.0022, 0.0008, 0.01), .much = ranged(b, "much", 1., 0.1, 1.5), .loose = ranged(b, "loose", 0.4, 0., 1.), .at = at};
    const uint32_t seed = (uint32_t)call_seeded(b);
    if (BAD) return;
    if (!mat.n) { star_fail(s, "bandage() `mat` is the name of what it is of"); return; }
    if (!f->human && !f->bones.n) { star_fail(s, "bandage() is wound round a body: human() or skeleton() first"); return; }
    o.mat = call_say(s, "%.*s", (int)mat.n, mat.p);
    if (is_text(given_)) { p = &given_; n = 1; } else if (!star_a_list(s, given_, "bandage() `at`", &p, &n)) return;
    for (size_t i = 0; i < n && !BAD; i++) {
        bool found = false; o.seed = seed * 7919u + (uint32_t)i * 101u;
        if (!is_text(p[i])) { star_fail(s, "bandage() `at` is a word or a list of them, not %v", p[i]); return; }
        words(s, f, &o, said(p[i]), &found);
        if (found || BAD) continue;
        const char *all[COUNT(WOUND) + COUNT(SETS)];
        for (size_t k = 0; k < COUNT(all); k++) all[k] = k < COUNT(WOUND) ? WOUND[k].word : SETS[k - COUNT(WOUND)].word;
        star_fail(s, "bandage() goes round %t, or one side of them (\"forearm_l\"), not %q; elsewhere f.cord(\"Bandage\", [f.ring(\"calf_l:.3\", tilt=.02)], wide=.045, high=.002)", call_listed(s, all, COUNT(all)), said(p[i]));
    }
}
