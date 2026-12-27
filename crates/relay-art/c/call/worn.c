// Armour that fits the body it is made on, and hats: src/star_plate.rs and src/star_hat.rs. The ready pieces are measured by the bones, so
// they fit any body with the usual names; each is a plate like one's own, and any word of it can be said again.
#include "call/worn.h"
#include <stdlib.h>

#define IS(text, word) recipe_is(text, word)
#define SAY(...) recipe_words(call_say(s, __VA_ARGS__))
#define TX(t) (int)(t).n, (t).p                                             // for %.*s
#define REAL(x) forge_real(store(s)->m, x)

// ---- names and what is in them
static bool ends(Text t, const char *w) { size_t n = strlen(w); return t.n >= n && !memcmp(t.p + t.n - n, w, n); }
static bool begins(Text t, const char *w) { size_t n = strlen(w); return t.n >= n && !memcmp(t.p, w, n); }
static bool sided(Text t) { return ends(t, "_l") || ends(t, "_r"); }
static Text unsided(Text t) { return sided(t) ? (Text){t.p, t.n - 2} : t; }
static bool in_list(const RTexts *l, Text t) { for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i], t)) return true; return false; }
/// Every `a` in it for a `b`.
static Text swapped(Star *s, Text t, const char *a, const char *b) {
    Text o = {"", 0}; size_t n = strlen(a), from = 0;
    for (size_t i = 0; i + n <= t.n;) if (!memcmp(t.p + i, a, n)) { o = SAY("%.*s%.*s%s", TX(o), (int)(i - from), t.p + from, b); i += n; from = i; } else i++;
    return SAY("%.*s%.*s", TX(o), (int)(t.n - from), t.p + from);
}
RTextOpt call_twin(Star *s, Text name) {
    static const char *const SIDES[][2] = {{"_l", "_r"}, {"_L", "_R"}, {".l", ".r"}, {".L", ".R"}, {"-L", "-R"}};
    for (size_t i = 0; i < COUNT(SIDES); i++) for (int k = 0; k < 2; k++) {
        const char *a = SIDES[i][k], *b = SIDES[i][1 - k];
        if (ends(name, a)) return (RTextOpt){true, SAY("%.*s%s", (int)name.n - 2, name.p, b)};
        // A side in the middle: `ball_l_02`.
        for (size_t at = 0; at + 3 <= name.n; at++) if (!memcmp(name.p + at, a, 2) && name.p[at + 2] == '_') return (RTextOpt){true, SAY("%.*s%s_%.*s", (int)at, name.p, b, (int)(name.n - at - 3), name.p + at + 3)};
    }
    if (name.n && memmem(name.p, name.n, "Left", 4)) return (RTextOpt){true, swapped(s, name, "Left", "Right")};
    if (name.n && memmem(name.p, name.n, "Right", 5)) return (RTextOpt){true, swapped(s, name, "Right", "Left")};
    return (RTextOpt){0};
}
static Text other(Star *s, Text t) { RTextOpt o = call_twin(s, t); return o.is ? o.v : t; }

static bool digit(char c) { return c >= '0' && c <= '9'; }
bool call_real_in(Text t, double *out) {
    char z[400]; size_t i = 0, many = 0; t = forged_bare(t);
    if (!t.n || t.n >= sizeof z) return false;
    copy(z, t.p, t.n); z[t.n] = 0;
    if (z[i] == '-' || z[i] == '+') i++;
    if (!strcasecmp(z + i, "inf") || !strcasecmp(z + i, "infinity") || !strcasecmp(z + i, "nan")) { *out = strtod(z, NULL); return strlen(z) == t.n; }
    for (; digit(z[i]); i++) many++;
    if (z[i] == '.') for (i++; digit(z[i]); i++) many++;
    if (!many) return false;
    if (z[i] == 'e' || z[i] == 'E') { i++; if (z[i] == '-' || z[i] == '+') i++; if (!digit(z[i])) return false; while (digit(z[i])) i++; }
    if (i != t.n) return false;
    *out = strtod(z, NULL);
    return true;
}
/// The two sides of the first `c` in it; false when there is none, and all of it is the first.
static bool halves(Text t, char c, Text *a, Text *b) {
    const char *at = t.n ? memchr(t.p, c, t.n) : NULL;
    *a = t; *b = (Text){"", 0};
    if (!at) return false;
    a->n = (size_t)(at - t.p); *b = (Text){at + 1, t.n - a->n - 1};
    return true;
}
/// The numbers among what stands between commas.
static Reals listed(Star *s, Text t) {
    Reals o = {0}; Text one, rest = t; bool more = true; double x;
    while (more) { more = halves(rest, ',', &one, &rest); if (call_real_in(one, &x)) ADD(o, x); }
    return o;
}

// ---- the ready pieces, in the order they are put on, and whether there is one for each side
static const struct { const char *name; bool two; } PIECES[] = {{"gorget", false}, {"breastplate", false}, {"backplate", false}, {"plackart", false}, {"faulds", false}, {"belt", false}, {"tasset", true}, {"rerebrace", true}, {"vambrace", true}, {"couter", true},
    {"pauldron", true}, {"gauntlet", true}, {"fingers", true}, {"cuisse", true}, {"greave", true}, {"poleyn", true}, {"sabaton", true}, {"helm", false}, {"mask", false}};
/// Names for several at once.
static const struct { const char *name, *of[17]; } SETS[] = {
    {"full", {"gorget", "breastplate", "backplate", "plackart", "faulds", "tasset", "rerebrace", "vambrace", "couter", "pauldron", "gauntlet", "fingers", "cuisse", "greave", "poleyn", "sabaton"}},
    {"torso", {"gorget", "breastplate", "backplate", "plackart", "faulds", "belt"}}, {"arms", {"rerebrace", "vambrace", "couter", "pauldron", "gauntlet", "fingers"}},
    {"legs", {"cuisse", "greave", "poleyn", "sabaton"}}, {"light", {"breastplate", "backplate", "belt", "vambrace", "greave"}}};
enum { MANY_PIECES = COUNT(PIECES), MANY_SETS = COUNT(SETS) };
static Text pieces(Star *s) { const char *all[MANY_PIECES]; for (size_t i = 0; i < MANY_PIECES; i++) all[i] = PIECES[i].name; return call_listed(s, all, MANY_PIECES); }

/// The pieces a list of names means, each `_l` and `_r` where there are two, in the order they are put on.
static RTexts named(Star *s, const RTexts *names) {
    RTexts want = {0}, out = {0};
    for (size_t i = 0; i < names->n; i++) {
        Text n = names->p[i], base = unsided(n); bool set = false, is = false;
        for (size_t k = 0; k < MANY_SETS && !set; k++) if ((set = IS(n, SETS[k].name))) for (size_t j = 0; SETS[k].of[j]; j++) ADD(want, recipe_words(SETS[k].of[j]));
        if (set) continue;
        for (size_t k = 0; k < MANY_PIECES; k++) is |= IS(base, PIECES[k].name) && (PIECES[k].two || base.n == n.n);
        if (!is) {
            const char *all[MANY_PIECES + MANY_SETS], *near;
            for (size_t k = 0; k < MANY_PIECES; k++) all[k] = PIECES[k].name;
            for (size_t k = 0; k < MANY_SETS; k++) all[MANY_PIECES + k] = SETS[k].name;
            near = star_nearest(s, n, all, COUNT(all)); Text one = call_listed(s, all, MANY_PIECES), sets = call_listed(s, all + MANY_PIECES, MANY_SETS);
            if (near) star_fail(s, "no piece of armour named %q; did you mean %q?. Pieces: %t. Sets: %t", n, recipe_words(near), one, sets); else star_fail(s, "no piece of armour named %q. Pieces: %t. Sets: %t", n, one, sets);
            return out;
        }
        ADD(want, n);
    }
    for (size_t i = 0; i < MANY_PIECES; i++) for (int side = 0; side < (PIECES[i].two ? 2 : 1); side++) {
        Text p = PIECES[i].two ? SAY("%s%s", PIECES[i].name, side ? "_r" : "_l") : recipe_words(PIECES[i].name);
        if (in_list(&want, p) || (PIECES[i].two && in_list(&want, recipe_words(PIECES[i].name)))) ADD(out, p);
    }
    return out;
}

#define TEXTS(...) ({ static const char *const l_[] = {__VA_ARGS__}; RTexts t_ = {0}; for (size_t i_ = 0; i_ < COUNT(l_); i_++) ADD(t_, recipe_words(l_[i_])); t_; })
#define REALS(...) ({ const double l_[] = {__VA_ARGS__}; Reals t_ = {0}; for (size_t i_ = 0; i_ < COUNT(l_); i_++) ADD(t_, l_[i_]); t_; })
typedef struct { const char *bone; double much; } Share_;
#define ON(...) ({ const Share_ l_[] = {__VA_ARGS__}; RTextReals t_ = {0}; for (size_t i_ = 0; i_ < COUNT(l_); i_++) ADD(t_, ((RTextReal){recipe_words(l_[i_].bone), l_[i_].much})); t_; })
#define HOLD(...) do { p.hold.c[0] = ON(__VA_ARGS__); p.hold.c[1] = ON(__VA_ARGS__); } while (0)
#define SET3(to, x, y, z) (to) = d3(x, y, z)
#define SET2(to, x, y) (to) = (D2){{x, y}}

static RPlateRecipe blank(void) {
    return (RPlateRecipe){.name = {"", 0}, .mat = {"", 0}, .up = d3(0., 0., 1.), .face = d3(0., -1., 0.), .arc = 180., .reach = {{0., 1.}}, .out = 0.008, .thick = 0.0022, .rim = 0.003, .round = 0.012, .stiff = 0.6, .flute = 0.003, .full = 0.5,
        .lames = 1, .lap = 0.25, .head = {"dome", 4}, .step = 0.0012, .fine = 0.011, .hide = true};
}
/// The same plate on the other side. Its own name says already which it is of. Its lists are new ones: others may have the old.
static void flip(Star *s, RPlateRecipe *p) {
    RTexts along = {0}, over = {0}, above = {0};
    for (size_t i = 0; i < p->along.n; i++) {
        Text bone, off, name, share, n; bool has_off = halves(p->along.p[i], '+', &bone, &off), has_share = halves(bone, ':', &name, &share);
        n = other(s, name);
        if (has_share) n = SAY("%.*s:%.*s", TX(n), TX(share));
        if (has_off) { Reals v = listed(s, off); if (v.n == 3) { Text x = REAL(-v.p[0]), y = REAL(v.p[1]), z = REAL(v.p[2]); n = SAY("%.*s+%.*s,%.*s,%.*s", TX(n), TX(x), TX(y), TX(z)); } }
        ADD(along, n);
    }
    for (size_t i = 0; i < p->over.n; i++) ADD(over, other(s, p->over.p[i]));
    for (size_t i = 0; i < p->above.n; i++) ADD(above, other(s, p->above.p[i]));
    p->along = along; p->over = over; p->above = above;
    for (int k = 0; k < 2; k++) { RTextReals h = {0}; for (size_t i = 0; i < p->hold.c[k].n; i++) ADD(h, ((RTextReal){other(s, p->hold.c[k].p[i].a), p->hold.c[k].p[i].b})); p->hold.c[k] = h; }
    p->face.c[0] = -p->face.c[0]; p->up.c[0] = -p->up.c[0];
}

/// What covers an elbow or a knee: a cop that goes with both bones by half, and a lame above and one below it that slide in under it, each
/// long enough to be there still when the joint is bent all the way: a quarter of it opens at each of the four.
static void joint(Star *s, RPlateRecipes *out, Text name, const char *a, const char *b, const char *const under[2], RPlateRecipe cop) {
    Text base = unsided(name), side = {name.p + base.n, 2}; RTexts above = {0};
    #define ALONG() ({ RTexts t_ = {0}; ADD(t_, SAY("%s:0.72", a)); ADD(t_, recipe_words(b)); ADD(t_, SAY("%s:0.28", b)); t_; })
    #define OVER() ({ RTexts t_ = {0}; ADD(t_, recipe_words(a)); ADD(t_, recipe_words(b)); t_; })
    for (int k = 0; k < 2; k++) ADD(above, recipe_words(under[k]));
    for (int k = 0; k < 2; k++) {
        double x = k ? 0.75 : 0.25, ball = cop.bulge * 1.4; RPlateRecipe p = blank(); RTexts of = {0};
        SET2(p.dome, k ? ball : 0., k ? 0. : ball);
        p.name = SAY("%.*s_%s%.*s", TX(base), k ? "low" : "up", TX(side)); p.face = cop.face; p.arc = cop.arc - 6.; SET2(p.reach, k ? 0.505 : 0.03, k ? 0.97 : 0.495); p.out = cop.out - 0.0035; p.stiff = 0.8; p.round = 0.012; p.bulge = 0.004;
        p.along = ALONG(); p.over = OVER(); HOLD({a, 1. - x}, {b, x});
        for (int j = 0; j < 2; j++) ADD(of, recipe_words(under[j]));
        p.above = of;
        ADD(*out, p);
    }
    for (int k = 0; k < 2; k++) ADD(above, SAY("%.*s_%s_l", TX(base), k ? "low" : "up"));
    RPlateRecipe p = cop;
    p.name = name; p.along = ALONG(); p.over = OVER(); HOLD({a, 0.5}, {b, 0.5}); p.above = above; SET2(p.reach, 0.27, 0.73); p.stiff = 0.8; p.round = 0.018; p.keel = 0.012; p.border = 0.006; p.rivets = 0; p.fine = 0.007;
    ADD(*out, p);
}

/// A ready piece, its measures those of a body `k` times 1.8 m tall. Several plates for fingers.
static RPlateRecipes ready(Star *s, Text name, double k) {
    Text base = unsided(name); RPlateRecipes out = {0};
    // `ONE(along, over, what it is held by, ..)`: a plate of this name, and what else is said of it.
    #define L(...) TEXTS(__VA_ARGS__)
    #define PUT(...) do { RPlateRecipe p = blank(); p.name = name; __VA_ARGS__ ADD(out, p); } while (0)
    #define TORSO p.along = L("neck_01", "spine_05", "spine_03", "spine_01", "pelvis");
    if (IS(base, "breastplate")) PUT(TORSO p.over = L("spine", "pelvis", "clavicle"); HOLD({"spine_04", 0.6}, {"spine_03", 0.4}); p.arc = 176.; SET2(p.reach, 0.11, 0.86); p.out = 0.011; p.top = REALS(-0.035, -0.02, 0.012, 0.02); p.low = REALS(0.03, 0.01, 0., 0.);
        p.wide = REALS(0.6, 0.7, 0.86, 0.99, 1., 1., 1.); p.stiff = 0.45; p.keel = 0.018; p.bulge = 0.022; p.full = 0.7; SET2(p.flare, 0.006, 0.01); p.round = 0.02; p.border = 0.012; p.rim = 0.0042;);
    else if (IS(base, "backplate")) PUT(TORSO p.over = L("spine", "pelvis", "clavicle"); HOLD({"spine_04", 0.6}, {"spine_03", 0.4}); SET3(p.face, 0., 1., 0.); p.arc = 176.; SET2(p.reach, 0.09, 0.86); p.out = 0.011; p.top = REALS(-0.01, 0., 0.012, 0.02); p.low = REALS(0.02, 0.01, 0., 0.);
        p.wide = REALS(0.6, 0.72, 0.88, 0.99, 1., 1., 1.); p.stiff = 0.62; SET2(p.flare, 0., 0.01); p.round = 0.02; p.border = 0.012; p.rim = 0.0036;);
    else if (IS(base, "plackart")) PUT(TORSO p.over = L("spine", "pelvis"); HOLD({"spine_03", 0.5}, {"spine_02", 0.5}); p.arc = 168.; SET2(p.reach, 0.50, 0.80); p.out = 0.0022; p.top = REALS(0.10, 0.045, 0.012, -0.012, -0.03); p.low = REALS(0.01, 0., 0., 0.); p.stiff = 0.7; p.keel = 0.002;
        SET2(p.flare, 0., 0.008); p.round = 0.012; p.border = 0.009; p.rivets = 0; p.fine = 0.009; p.above = L("breastplate"););
    // A collar of narrow lames that stands round the neck, and over its foot a plate for the chest and one for the back, which lie on them
    // and on the shoulders and meet on top of those, hinged on the one side and shut with a turning pin on the other.
    else if (IS(base, "gorget")) {
        PUT(p.name = T("gorget_neck"); p.along = L("head+0,.01,-.005", "neck_01+0,.005,-.03"); p.over = L("neck", "spine", "clavicle"); p.hold.c[0] = ON({"neck_01", 1.}); p.hold.c[1] = ON({"spine_05", 1.}); p.above = L("breastplate", "backplate"); p.arc = 360.; SET2(p.reach, -0.12, 1.05);
            p.out = 0.006; p.stiff = 0.8; SET2(p.flare, 0.007, 0.); p.lames = 3; p.lap = 0.35; p.round = 0.004; p.rivets = 5; p.top = REALS(-0.012, -0.004, 0.002, 0.004););
        for (int front = 0; front < 2; front++) PUT(p.name = front ? T("gorget") : T("gorget_back"); p.along = L("neck_01+0,-.01,-.075"); p.over = L("neck", "spine", "clavicle"); HOLD({"spine_05", 1.}); SET3(p.face, 0., front ? -1. : 1., 0.); SET3(p.up, 0., -0.13, 1.); p.arc = 181.;
            SET2(p.reach, front ? 42. : 47., 90.); p.out = front ? 0.005 : 0.006; p.stiff = 0.3; p.round = 0.02; p.border = 0.010; p.rim = 0.0036; SET2(p.flare, 0.004, 0.002); p.wide = REALS(1., 1., 0.98, 0.88, 0.70); p.top = REALS(front ? -0.012 : 0., front ? -0.011 : 0., -0.008, -0.014);
            p.low = REALS(0.022, 0.010, -0.050, -0.100); p.above = L("breastplate", "backplate", "gorget_neck"); if (front) ADD(p.above, T("gorget_back")););
    // Hollow over the seat, whose muscle stands out as a leg goes back.
    } else if (IS(base, "faulds")) for (int front = 0; front < 2; front++) PUT(p.name = front ? T("faulds") : T("faulds_back"); p.along = L("spine_01+0,0,.02", "pelvis", "pelvis+0,0,-.09"); p.over = L("spine", "pelvis", "thigh"); HOLD({"pelvis", 1.}); SET3(p.face, 0., front ? -1. : 1., 0.);
        p.arc = front ? 196. : 184.; SET2(p.reach, 0.10, 0.76); p.out = front ? 0.013 : 0.014; p.stiff = 0.85; SET2(p.flare, 0., 0.02); p.bulge = front ? 0. : 0.007; p.full = front ? 0.5 : 0.64; p.lames = 3; p.cusp = front ? 0.006 : 0.; p.round = 0.008; p.top = REALS(0., 0.012, 0.03, 0.034);
        p.low = REALS(0.012, 0.004, 0., 0.); p.hang = true; p.hide = false;);
    else if (IS(base, "belt")) PUT(p.along = L("spine_01+0,0,.03", "pelvis+0,0,.01"); p.over = L("spine", "pelvis"); HOLD({"pelvis", 0.6}, {"spine_01", 0.4}); p.arc = 360.; SET2(p.reach, 0.24, 0.58); p.out = 0.0015; p.stiff = 0.9; p.thick = 0.0014; p.round = 0.003;
        p.above = L("breastplate", "backplate", "plackart", "faulds", "faulds_back"););
    else if (IS(base, "tasset")) PUT(p.along = L("thigh_l+0,0,.004", "thigh_l:0.5"); p.over = L("thigh_l", "pelvis"); p.hold.c[0] = ON({"pelvis", 1.}); p.hold.c[1] = ON({"thigh_l", 0.8}, {"pelvis", 0.2}); SET3(p.face, 0.42, -0.9, 0.); p.arc = 112.; SET2(p.reach, 0., 0.96); p.out = 0.008; p.stiff = 0.9;
        p.lames = 4; p.low = REALS(0.014, 0.011, 0.004, 0.); p.wide = REALS(0.88, 0.96, 1., 1., 0.97); p.round = 0.016; SET2(p.flare, 0., 0.012); p.above = L("faulds", "belt"); p.rivets = 3; p.hang = true; p.hide = false;);
    // It ends short of the collar: over that it would stand up beside the face.
    else if (IS(base, "pauldron")) PUT(p.along = L("clavicle_l:0.35+0,0,-.012", "upperarm_l+0,0,-.008", "upperarm_l:0.52"); p.over = L("clavicle_l", "upperarm_l", "spine_05", "spine_04"); p.hold.c[0] = ON({"clavicle_l", 0.75}, {"upperarm_l", 0.25}); p.hold.c[1] = ON({"upperarm_l", 1.});
        SET3(p.face, 0.6, 0.0, 0.8); p.arc = 218.; SET2(p.reach, 0.18, 1.); p.out = 0.012; p.stiff = 0.85; p.lames = 5; p.lap = 0.42; p.top = REALS(0.008, 0., -0.02, -0.05); p.low = REALS(0.02, 0.006, -0.004); p.wide = REALS(0.88, 0.96, 0.93, 0.84, 0.76); p.round = 0.004; p.bulge = 0.012;
        SET2(p.flare, 0.003, 0.008); p.rivets = 2; p.cusp = 0.006; p.above = L("breastplate", "backplate", "gorget_back", "gorget", "rerebrace"););
    // Open on the inner side, where it would go into the breastplate as the arm hangs.
    else if (IS(base, "rerebrace")) PUT(p.along = L("upperarm_l", "lowerarm_l"); p.over = L("upperarm_l"); HOLD({"upperarm_l", 1.}); SET3(p.face, 0.7, 0., 0.7); p.arc = 250.; SET2(p.reach, 0.46, 0.9); p.out = 0.0048; p.stiff = 0.7; p.round = 0.006; p.border = 0.007;);
    else if (IS(base, "couter") || IS(base, "poleyn")) {
        bool knee = IS(base, "poleyn"); RPlateRecipe p = blank(); static const char *const ARM[2] = {"vambrace", "rerebrace"}, *const LEG[2] = {"cuisse", "greave"};
        if (knee) { SET3(p.face, 0.05, -1., 0.); p.arc = 210.; p.out = 0.008; p.wide = REALS(0.6, 0.88, 1., 0.88, 0.6); p.bulge = 0.012; SET3(p.wing, 0.021, 0.02, 0.006); joint(s, &out, name, "thigh_l", "calf_l", LEG, p); }
        else { SET3(p.face, 0.45, 0.75, 0.45); p.arc = 230.; p.out = 0.007; p.wide = REALS(0.55, 0.86, 1., 0.86, 0.55); p.bulge = 0.009; SET3(p.wing, 0.017, 0.016, 0.005); joint(s, &out, name, "upperarm_l", "lowerarm_l", ARM, p); }
    } else if (IS(base, "vambrace")) PUT(p.along = L("lowerarm_l", "hand_l"); p.over = L("lowerarm_l"); HOLD({"lowerarm_l", 1.}); SET3(p.face, 0.7, 0., 0.7); p.arc = 360.; SET2(p.reach, 0.09, 0.92); p.out = 0.006; p.stiff = 0.6; SET2(p.flare, 0.005, 0.004); p.round = 0.006; p.border = 0.007;
        p.top = REALS(0.012, 0.004, 0.););
    else if (IS(base, "gauntlet")) {
        // Narrow lames go round the wrist under the cuff and turn with the hand: no glove is seen between the two however it bends.
        PUT(p.name = SAY("%.*s_wrist", TX(name)); p.along = L("lowerarm_l:0.86", "hand_l", "hand_l:0.26"); p.over = L("lowerarm_l", "hand_l"); p.hold.c[0] = ON({"lowerarm_l", 0.9}, {"hand_l", 0.1}); p.hold.c[1] = ON({"hand_l", 1.}); SET3(p.face, 0.7, 0., 0.7); p.arc = 322.; SET2(p.reach, 0., 1.);
            p.out = 0.0042; p.thick = 0.0014; p.rim = 0.0012; p.stiff = 0.85; p.lames = 4; p.lap = 0.85; p.round = 0.003; p.fine = 0.009; p.rivets = 0;);
        PUT(p.along = L("lowerarm_l:0.58", "hand_l+0,0,-.0"); p.over = L("lowerarm_l", "hand_l"); HOLD({"hand_l", 0.12}, {"lowerarm_l", 0.88}); SET3(p.face, 0.7, 0., 0.7); p.arc = 336.; SET2(p.reach, 0.0, 0.94); p.out = 0.0088; p.stiff = 0.8; SET2(p.flare, 0.026, 0.); p.round = 0.006; p.border = 0.006;
            p.top = REALS(0.03, 0.008, 0.); p.above = L("vambrace", "gauntlet_l_wrist"););
        PUT(p.name = SAY("%.*s_back", TX(name)); p.along = L("hand_l", "middle_01_l"); p.over = L("hand_l", "index_01_l", "middle_01_l", "ring_01_l", "pinky_01_l"); HOLD({"hand_l", 1.}); SET3(p.face, 0.7, 0.05, 0.7); p.arc = 188.; SET2(p.reach, 0.03, 1.03); p.out = 0.0035; p.thick = 0.0016; p.rim = 0.0014;
            p.stiff = 0.85; p.keel = 0.0015; p.lames = 4; p.low = REALS(0., -0.002, -0.008, -0.018); p.round = 0.008; p.fine = 0.006; p.above = L("fingers_l_index_1", "fingers_l_middle_1", "fingers_l_ring_1", "fingers_l_pinky_1", "gauntlet_l_wrist"););
    } else if (IS(base, "fingers")) {
        // A scale over each bone of a finger, whose upper end is a ball about the knuckle there: it turns under the lip of the one before it, or
        // of the plate on the back of the hand, and nothing opens however far the finger closes.
        static const char *const FINGERS[] = {"index", "middle", "ring", "pinky", "thumb"};
        for (size_t f = 0; f < COUNT(FINGERS); f++) for (int i = f == 4 ? 2 : 1; i <= 3; i++) {
            const char *b = call_say(s, "%s_%02d_l", FINGERS[f], i); bool last = i == 3; RTexts along = {0}, over = {0};
            ADD(along, recipe_words(b)); ADD(along, SAY("%s:1", b)); ADD(over, recipe_words(b));
            PUT(p.name = SAY("%.*s_%s_%d", TX(name), FINGERS[f], i); if (f == 4) SET3(p.face, 0.45, -0.7, 0.5); else SET3(p.face, 0.7, 0., 0.7); p.thick = 0.001; p.rim = 0.0009; p.stiff = 0.6; p.round = 0.003; p.fine = 0.0036; p.arc = 168.; p.cap = 80.; SET2(p.reach, -0.28, last ? 1.04 : 1.03);
                // Each clear of the next one's ball.
                p.out = 0.0012 + 0.0004 * (double)(3 - i); SET2(p.flare, 0., last ? 0. : 0.0014); p.keel = 0.0008; p.low = last ? REALS(0.004, 0.001, -0.003) : REALS(0.0012, 0.0004, -0.001); if (last) p.wide = REALS(1., 1., 1., 0.96, 0.78);
                p.along = along; p.over = over; HOLD({b, 1.}););
        }
    } else if (IS(base, "cuisse")) PUT(p.along = L("thigh_l", "calf_l"); p.over = L("thigh_l"); HOLD({"thigh_l", 1.}); SET3(p.face, 0.5, -1., 0.); p.arc = 236.; SET2(p.reach, 0.24, 0.84); p.out = 0.008; p.stiff = 0.65; p.top = REALS(0.03, 0.01, -0.02); p.round = 0.02; p.keel = 0.005; p.border = 0.009;
        p.wide = REALS(0.85, 0.95, 1., 1., 1.););
    else if (IS(base, "greave")) PUT(p.along = L("calf_l", "foot_l"); p.over = L("calf_l"); HOLD({"calf_l", 1.}); p.arc = 360.; SET2(p.reach, 0.12, 0.9); p.out = 0.007; p.stiff = 0.55; SET2(p.flare, 0.006, 0.008); p.round = 0.006; p.border = 0.008; p.top = REALS(0.02, 0.005, 0.); p.low = REALS(-0.005, 0., 0.006);
        p.keel = 0.004;);
    else if (IS(base, "sabaton")) PUT(p.along = L("foot_l+0,-.015,-.058", "ball_l+0,0,.004", "ball_l+0,-.052,0", "ball_l+0,-.075,-.012", "ball_l+0,-.084,-.028"); p.over = L("foot_l", "ball_l"); p.hold.c[0] = ON({"foot_l", 1.}); p.hold.c[1] = ON({"ball_l", 1.}); SET3(p.face, 0., 0., 1.); SET3(p.up, 0., -1., 0.);
        p.arc = 206.; SET2(p.reach, 0.12, 1.); p.rim = 0.0018; SET2(p.flare, 0., 0.002); p.out = 0.0105; p.stiff = 0.7; p.lames = 10; p.lap = 0.3; p.thick = 0.0014; p.round = 0.012; p.fine = 0.009; p.keel = 0.003; p.cusp = 0.004; p.low = REALS(0.006, 0.003, 0.););
    else if (IS(base, "helm")) PUT(p.along = L("head+0,-.005,.085"); p.over = L("head", "neck"); HOLD({"head", 1.}); SET3(p.face, 0., 1., 0.); p.arc = 360.; SET2(p.reach, 0., 128.); p.out = 0.012; p.stiff = 0.8; p.wide = REALS(1., 1., 1., 0.99, 0.8, 0.79, 0.82, 0.86); p.low = REALS(0.008, 0.008, 0.008, 0.02);
        p.round = 0.02; p.keel = 0.005; p.thick = 0.003; p.above = L("mask"););
    else if (IS(base, "mask")) PUT(p.along = L("head+0,.01,.075"); p.over = L("head"); HOLD({"head", 1.}); p.arc = 172.; SET2(p.reach, 38., 140.); p.out = 0.004; p.stiff = 0.3; p.wide = REALS(0.72, 0.95, 1., 0.92, 0.66); p.round = 0.045; p.thick = 0.0025; p.rim = 0.0018; p.fine = 0.008;);
    for (size_t i = 0; i < out.n; i++) {
        RPlateRecipe *p = &out.p[i]; double *const one[] = {&p->out, &p->thick, &p->rim, &p->round, &p->keel, &p->flute, &p->bulge, &p->fine, &p->border, &p->step, &p->cusp};
        for (size_t j = 0; j < COUNT(one); j++) *one[j] *= k;
        for (size_t j = 0; j < p->top.n; j++) p->top.p[j] *= k;
        for (size_t j = 0; j < p->low.n; j++) p->low.p[j] *= k;
        for (int j = 0; j < 3; j++) p->wing.c[j] *= k;
        for (int j = 0; j < 2; j++) { p->flare.c[j] *= k; p->dome.c[j] *= k; }
        // Places from a bone are measured too.
        for (size_t j = 0; j < p->along.n; j++) {
            Text bone, off, to = {"", 0};
            if (!halves(p->along.p[j], '+', &bone, &off)) continue;
            Reals v = listed(s, off);
            for (size_t x = 0; x < v.n; x++) { Text n = REAL(v.p[x] * k); to = SAY("%.*s%s%.*s", TX(to), x ? "," : "", TX(n)); }
            p->along.p[j] = SAY("%.*s+%.*s", TX(bone), TX(to));
        }
        // A plate lies on others of its own side.
        for (size_t j = 0; j < p->above.n; j++) for (size_t x = 0; x < MANY_PIECES; x++) if (PIECES[x].two && IS(p->above.p[j], PIECES[x].name)) { p->above.p[j] = SAY("%s_l", PIECES[x].name); break; }
        if (ends(name, "_r")) flip(s, p);
    }
    return out;
}

/// Each after those it lies over, whichever was asked for first.
static void order(Star *s, RPlateRecipes *of) {
    RPlateRecipes left = *of, out = {0};
    while (left.n) {
        size_t is = 0;
        for (size_t i = 0; i < left.n; i++) {
            bool on = false;
            for (size_t k = 0; k < left.n && !on; k++) on = !recipe_alike(left.p[k].name, left.p[i].name) && in_list(&left.p[i].above, left.p[k].name);
            if (!on) { is = i; break; }
        }
        ADD(out, left.p[is]);
        for (size_t i = is + 1; i < left.n; i++) left.p[i - 1] = left.p[i];
        left.n--;
    }
    *of = out;
}
/// How tall a figure is against the usual, by where its head is.
static double size_of(Star *s, const RFigureRecipe *f) {
    if (f->human) { call_later(s, "how tall a human() is"); return 1.; }      // its height / 1.8, once recipe.h knows a HumanRecipe
    for (size_t i = 0; i < f->bones.n; i++) if (IS(f->bones.p[i].name, "head")) { const RSpot *at = &f->bones.p[i].at; return at->is == SPOT_AT && at->at.c[2] > 0.1 ? at->at.c[2] / 1.545 : 1.; }
    return 1.;
}

// ---- what a call says of a plate
/// Whether the call has such an option and it was given.
static bool gave(Bound *b, const char *n) { return star_has(b, n) && has(b, n); }
static bool numbers(Bound *b, const char *n, Reals *out) {
    Star *s = b->s; const Val *p; size_t many = 0; Reals o = {0};
    if (!gave(b, n)) return false;
    Val v = got(b, n);
    if (numeric(v)) ADD(o, num(s, v, ""));
    else if (star_a_list(s, v, call_what(b, n), &p, &many)) for (size_t i = 0; i < many; i++) ADD(o, num(s, p[i], call_what(b, n)));
    *out = o;
    return !BAD;
}
static RTexts names(Star *s, Val v, const char *what) {
    RTexts o = {0}; const Val *p; size_t n = 0;
    if (is_text(v)) ADD(o, said(v));
    else if (star_a_list(s, v, what, &p, &n)) for (size_t i = 0; i < n; i++) { if (!is_text(p[i])) star_fail(s, "%s should be names", what); ADD(o, said(p[i])); }
    return o;
}
static RTexts texts(Bound *b, const char *n) { return has(b, n) ? names(b->s, got(b, n), call_what(b, n)) : (RTexts){0}; }
static RTextReals held_by(Star *s, Val v, const char *what) {
    RTextReals o = {0}; const Val *p; size_t n = 0; double sum = -0.; bool below = false;
    if (is_text(v)) { ADD(o, ((RTextReal){said(v), 1.})); return o; }
    if (v.kind != V_DICT) { star_fail(s, "%s is a bone, {bone: share}, or two of them: what the first lame hangs on and what the last does", what); return o; }
    if (!star_items(s, v, &p, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) { if (!is_text(p[i])) star_fail(s, "%s has bones for keys", what); double x = num(s, star_get(s, v, p[i]), what); ADD(o, ((RTextReal){said(p[i]), x})); sum += x; below |= x < 0.; }
    if (sum <= 0. || below) star_fail(s, "%s: the shares should add up to 1", what);
    for (size_t i = 0; i < o.n; i++) o.p[i].b /= sum;
    return o;
}
/// `"hand_l"`, `{"upperarm_l": .6, "clavicle_l": .4}`, or two of either: the first lame's and the last's.
static RTextReals2 holds(Star *s, Val v, const char *what) {
    const Val *p; size_t n = 0; RTextReals2 o = {0};
    if (BAD) return o;
    if (!is_text(v) && v.kind != V_DICT) { if (!star_items(s, v, &p, &n)) { star_forgive(s); n = 0; } if (n == 2) { o.c[0] = held_by(s, p[0], what); o.c[1] = held_by(s, p[1], what); return o; } }
    o.c[0] = held_by(s, v, what); o.c[1] = o.c[0];
    return o;
}

/// Says a plate's words again as a call gave them.
static void told(Bound *b, RPlateRecipe *p, const char *what) {
    Star *s = b->s; Reals v;
    if (gave(b, "along")) p->along = names(s, got(b, "along"), call_what(b, "along"));
    if (gave(b, "over")) p->over = names(s, got(b, "over"), call_what(b, "over"));
    if (gave(b, "above")) p->above = names(s, got(b, "above"), call_what(b, "above"));
    if (gave(b, "hold")) p->hold = holds(s, got(b, "hold"), call_what(b, "hold"));
    if (gave(b, "face")) p->face = three(b, "face", p->face);
    if (gave(b, "up")) p->up = three(b, "up", p->up);
    if (numbers(b, "reach", &v)) { if (v.n != 2) star_fail(s, "%s `reach` is from and to: shares of its line, or degrees from the pole of a ball", what); else SET2(p->reach, v.p[0], v.p[1]); }
    if (numbers(b, "flare", &v)) { if (v.n != 1 && v.n != 2) star_fail(s, "%s `flare` is how far its ends turn out: (upper, lower)", what); else SET2(p->flare, v.p[0], v.p[v.n - 1]); }
    if (numbers(b, "top", &v)) p->top = v;
    if (numbers(b, "low", &v)) p->low = v;
    if (numbers(b, "wide", &v)) p->wide = v;
    const struct { const char *n; double *to, lo, hi; } NUMS[] = {{"arc", &p->arc, 10., 360.}, {"out", &p->out, 0., 0.5}, {"thick", &p->thick, 0.0002, 0.1}, {"rim", &p->rim, 0., 0.05}, {"round", &p->round, 0., 1.}, {"stiff", &p->stiff, 0., 1.}, {"keel", &p->keel, -0.2, 0.2},
        {"flute", &p->flute, 0., 0.05}, {"bulge", &p->bulge, -0.2, 0.3}, {"full", &p->full, 0.1, 0.9}, {"lap", &p->lap, 0., 0.8}, {"fine", &p->fine, 0.002, 0.2}, {"border", &p->border, 0., 0.2}, {"step", &p->step, -0.01, 0.01}, {"roped", &p->roped, 0., 0.6}, {"cusp", &p->cusp, 0., 0.05},
        {"yoke", &p->yoke, 0., 0.9}, {"cap", &p->cap, 0., 88.}};
    for (size_t i = 0; i < COUNT(NUMS); i++) if (gave(b, NUMS[i].n)) {
        *NUMS[i].to = real(b, NUMS[i].n, 0.);
        if (!among(*NUMS[i].to, NUMS[i].lo, NUMS[i].hi)) star_fail(s, "%s `%s` is from %g to %g, not %g", what, NUMS[i].n, NUMS[i].lo, NUMS[i].hi, *NUMS[i].to);
    }
    const struct { const char *n; uint32_t *to, hi; } COUNTS[] = {{"flutes", &p->flutes, 24}, {"lames", &p->lames, 24}, {"rivets", &p->rivets, 60}};
    for (size_t i = 0; i < COUNT(COUNTS); i++) if (gave(b, COUNTS[i].n)) {
        *COUNTS[i].to = count(b, COUNTS[i].n, 0, 0);
        if (*COUNTS[i].to > COUNTS[i].hi) star_fail(s, "%s `%s` is at most %i, not %i", what, COUNTS[i].n, (int64_t)COUNTS[i].hi, (int64_t)*COUNTS[i].to);
    }
    if (gave(b, "holes")) {
        const Val *l; size_t n = 0; RReal4s all = {0};
        if (star_a_list(s, got(b, "holes"), call_what(b, "holes"), &l, &n)) for (size_t i = 0; i < n && !BAD; i++) { RReal4 h = {0}; star_a_vec(s, l[i], call_what(b, "holes"), h.c, 4); ADD(all, h); }
        p->holes = all;
    }
    if (numbers(b, "wing", &v)) {
        if (v.n < 1 || v.n > 3) star_fail(s, "%s `wing` is how much taller, broader and farther out the side that looks away from the body fans, metres: (.03, .025, .015)", what);
        else if (v.n == 1) SET3(p->wing, v.p[0], v.p[0] * 0.8, v.p[0] * 0.5); else SET3(p->wing, v.p[0], v.p[1], v.n == 2 ? v.p[1] * 0.6 : v.p[2]);
    }
    if (gave(b, "head")) {
        p->head = text(b, "head", "dome");
        if (!IS(p->head, "dome") && !IS(p->head, "flat") && !IS(p->head, "rose")) star_fail(s, "%s `head` is what its rivets look like: dome, flat or rose, not %q", what, p->head);
    }
    if (gave(b, "hang")) p->hang = flag(b, "hang", true);
    if (gave(b, "every")) p->every = flag(b, "every", true);
    // What lifts shows what is under it.
    if (p->hang) p->hide = false;
    if (gave(b, "hide")) p->hide = flag(b, "hide", true);
    bool no_line = !p->along.n, no_skin = !p->over.n, no_hold = !p->hold.c[0].n;
    if (no_line || no_skin || no_hold) star_fail(s, "%s: a plate of your own lacks %s%s%s%s%s. Ready ones, which need none of it: %t", what, no_line ? "along= (the places its line goes through, such as [\"lowerarm_l\", \"hand_l\"])" : "", no_line && (no_skin || no_hold) ? " and " : "",
        no_skin ? "over= (the bones whose skin it covers)" : "", no_skin && no_hold ? " and " : "", no_hold ? "hold= (the bone it hangs on)" : "", pieces(s));
    if (p->reach.c[1] <= p->reach.c[0]) star_fail(s, "%s `reach` goes from its upper end to its lower: %g is not below %g", what, p->reach.c[1], p->reach.c[0]);
    if (p->face.c[0] == 0. && p->face.c[1] == 0. && p->face.c[2] == 0.) star_fail(s, "%s `face` is the way its middle looks, such as (0, -1, 0) for the front", what);
    if (p->lames > 1 && p->holes.n) star_fail(s, "%s: holes= go in a plate of one piece, not of %i lames", what, (int64_t)p->lames);
}

/// Whether a ready piece is closed with straps of its own.
static bool strapped(Text name) {
    static const char *const OF[] = {"breastplate", "backplate", "cuisse", "greave", "vambrace", "rerebrace", "pauldron", "tasset", "belt", "gorget"};
    for (size_t i = 0; i < COUNT(OF); i++) if (IS(unsided(name), OF[i])) return true;
    return false;
}
static bool plate_of(const RPlateRecipes *l, Text name) { for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].name, name)) return true; return false; }

/// Leather gloves and shoes under gauntlets and sabatons, where hands and feet are bare.
static void beneath(RFigureRecipe *f, Bound *b, const RTexts *which, RSpan at) {
    Star *s = b->s; bool hands = false, feet = false, hand = false, foot = false;
    if (BAD || !which->n || (star_has(b, "under") && !flag(b, "under", true))) return;
    Text mat = gave(b, "strap") ? text(b, "strap", "") : T("Strap");
    // Their thread and buckles are of what the armour is of: a recipe has nothing more to name and to paint.
    Text metal = gave(b, "trim") ? text(b, "trim", "") : text(b, "mat", ""); RTextOpt of = {metal.n > 0, metal}, thread = {true, mat};
    if (!of.is) of = (RTextOpt){0};
    for (size_t i = 0; i < which->n; i++) { hands |= begins(which->p[i], "gauntlet") || begins(which->p[i], "fingers"); feet |= begins(which->p[i], "sabaton"); }
    for (size_t i = 0; i < f->bones.n; i++) { hand |= begins(f->bones.p[i].name, "hand_"); foot |= begins(f->bones.p[i].name, "foot_"); }
    if (BAD) return;
    // Seen in the gaps between lames alone: half as fine as those worn for themselves.
    if (!f->gloves.n && hands && (hand || f->human)) ADD(f->gloves, (RGlovesRecipe){.kind = T("fitted"), .mat = mat, .metal = of, .thread = thread, .stitch = true, .hide = true, .fine = 0.5, .after = f->parts.n, .span = at});
    if (!f->shoes.n && feet && (foot || f->human)) ADD(f->shoes, (RShoesRecipe){.kind = T("turnshoe"), .mat = mat, .metal = of, .thread = thread, .stitch = true, .hide = true, .fine = 0.5, .after = f->parts.n, .span = at});
}

/// The plates a call on a figure adds: ready ones, or one's `own` by its name, and whether on both sides.
static void made(RFigureRecipe *f, Bound *b, const RTexts *which, const Text *own, bool both, const char *what, RSpan at) {
    Star *s = b->s; double k = size_of(s, f); RPlateRecipes out = {0};
    if (BAD) return;
    if (own) {
        RPlateRecipe p = blank(); p.name = *own;
        told(b, &p, what);
        if (BAD) return;
        ADD(out, p);
        if (both) { RPlateRecipe q = p; RTextOpt t = call_twin(s, *own); flip(s, &q); q.name = t.is ? t.v : SAY("%.*s_2", TX(*own)); ADD(out, q); }
    } else for (size_t i = 0; i < which->n; i++) {
        // The words are of the left one; the right one is it turned over.
        bool right = ends(which->p[i], "_r"); RPlateRecipes all = ready(s, which->p[i], k);
        for (size_t j = 0; j < all.n; j++) {
            RPlateRecipe p = all.p[j], was;
            if (right) flip(s, &p);
            was = p;
            told(b, &p, what);
            if (BAD) return;
            // A word for a whole suit is of its great plates: a scale, or a lame of a foot, has it as far as it is large enough for it.
            if (which->n > 1 && was.thick < 0.0018 * k) {
                p.flutes = 0;
                #define UP_TO(x, floor_) p.x = least(p.x, most(was.x, floor_) * 1.6)
                UP_TO(rim, 0.); UP_TO(thick, 0.); UP_TO(cusp, 0.002 * k); UP_TO(keel, 0.002 * k); UP_TO(border, 0.004 * k); UP_TO(out, 0.002 * k);
                #undef UP_TO
            }
            // A gorget's words are of the two plates that lie on the shoulders; how many lames it has, and its metal, of its collar too.
            if (IS(p.name, "gorget_neck")) { RPlateRecipe said_ = p; p = was; p.lames = said_.lames; p.thick = said_.thick; p.rim = least(said_.rim, was.rim * 1.6); p.roped = said_.roped; p.every = said_.every; p.head = said_.head; }
            else if (IS(p.name, "gorget") || IS(p.name, "gorget_back")) { p.face = was.face; p.arc = was.arc; p.lames = 1; if (IS(p.name, "gorget_back")) p.keel = 0.; }
            if (right) flip(s, &p);
            ADD(out, p);
        }
    }
    Text mat = text(b, "mat", ""); RTextOpt trim = gave(b, "trim") ? (RTextOpt){true, text(b, "trim", "")} : (RTextOpt){0}; bool counted = gave(b, "straps"), backed = plate_of(&f->plates, T("backplate")) || plate_of(&out, T("backplate")), alone = out.n == 1; uint32_t many = 0;
    if (counted) { Val v = got(b, "straps"); many = v.kind == V_BOOL ? (v.i ? 2 : 0) : count(b, "straps", 0, 0); if (many > 12) star_fail(s, "%s `straps` is at most 12", what); }
    Text strap = gave(b, "strap") ? text(b, "strap", "") : T("Strap");
    // What guards an arm under a gauntlet's cuff ends well inside that, without a lip: both have the wrist to go round.
    if (!gave(b, "reach")) for (size_t i = 0; i < out.n; i++) { Text n = out.p[i].name; if (begins(n, "vambrace_") && n.n == 10 && plate_of(&out, SAY("gauntlet_%c", n.p[9]))) { out.p[i].reach.c[1] = 0.66; out.p[i].flare.c[1] = 0.; } }
    for (size_t i = 0; i < out.n && !BAD; i++) {
        RPlateRecipe *p = &out.p[i];
        // One's own that is open at its back and lies on no other plate would hold on to nothing.
        bool open = own && p->along.n > 1 && !p->above.n && !p->hang && p->arc >= 100. && p->arc < 300.;
        if ((counted ? many : (uint32_t)(open || strapped(p->name))) > 0 && (own || strapped(p->name))) p->straps = NEW(RStrapped, (RStrapped){.mat = strap, .many = counted ? many : 2, .alone = !backed});
        if (plate_of(&f->plates, p->name)) star_fail(s, "%s: %t has a plate named %t already: leave it out of armor(), without=[%q], and make it here", what, f->name, p->name, p->name);
        p->mat = mat; p->trim = trim; p->after = f->parts.n; p->span = at;
        // What holds the halves of a gorget together is of metal.
        if (p->straps && IS(p->name, "gorget")) p->straps->mat = trim.is ? trim.v : mat;
        // A belt is of what it was asked in; one that comes with a set of plates is leather as their straps are.
        if (p->straps && IS(p->name, "belt")) { if (alone) p->straps->mat = mat; else p->mat = p->straps->mat; }
    }
    if (BAD) return;
    for (size_t i = 0; i < out.n; i++) ADD(f->plates, out.p[i]);
    order(s, &f->plates);
}

const char *const call_PLATE[45] = {"name", "mat", "trim", "both", "along", "over", "hold", "face", "arc", "reach", "up", "above", "out", "thick", "rim", "top", "low", "wide", "round", "stiff", "keel", "flutes", "flute", "flare", "bulge", "full", "lames", "lap", "yoke", "cap", "rivets", "holes", "fine",
    "hide", "head", "border", "step", "roped", "every", "cusp", "wing", "hang", "straps", "strap", "under"};
void call_plate(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; Text name = text(b, "name", ""); bool both = flag(b, "both", false), own = has(b, "along"); RTexts one = {0}, which = {0};
    ADD(one, name);
    if (BAD) return;
    if (!own) which = named(s, &one);
    beneath(f, b, &which, at);
    made(f, b, &which, own ? &name : NULL, both, "plate()", at);
}
const char *const call_ARMOR[23] = {"pieces", "mat", "trim", "without", "thick", "rim", "stiff", "keel", "flutes", "flute", "rivets", "fine", "hide", "out", "head", "border", "step", "roped", "every", "cusp", "straps", "strap", "under"};
void call_armor(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; RTexts w = texts(b, "without"), without, which = {0};
    if (BAD) return;
    without = named(s, &w);
    if (BAD) return;
    RTexts p = texts(b, "pieces");
    if (BAD) return;
    RTexts all = named(s, &p);
    for (size_t i = 0; i < all.n; i++) if (!in_list(&without, all.p[i])) ADD(which, all.p[i]);
    beneath(f, b, &which, at);
    made(f, b, &which, NULL, false, "armor()", at);
}

/// The plates of a helmet of a kind, each put on over the one before.
const char *const call_HELMET[13] = {"kind", "mat", "trim", "open", "thick", "rim", "roped", "border", "step", "rivets", "head", "fine", "hide"};
void call_helmet(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; Text kind = text(b, "kind", "armet"); const char *of = NULL, *parts[4]; bool turns = false;
    if (BAD) return;
    for (size_t i = 0; i < COUNT(HELM_KINDS); i++) if (IS(kind, HELM_KINDS[i])) of = HELM_KINDS[i];
    if (!of) {
        const char *near = star_nearest(s, kind, HELM_KINDS, COUNT(HELM_KINDS)); Text all = call_listed(s, HELM_KINDS, COUNT(HELM_KINDS));
        if (near) star_fail(s, "no kind of helmet named %q; did you mean %q?. Kinds: %t", kind, recipe_words(near), all); else star_fail(s, "no kind of helmet named %q. Kinds: %t", kind, all);
        return;
    }
    double open = real(b, "open", 0.), k = size_of(s, f);
    if (!among(open, 0., 60.)) star_fail(s, "helmet() `open` is how many degrees its visor is turned up, 0 to 60, not %g", open);
    size_t n = helm_plates(of, parts);
    for (size_t i = 0; i < n; i++) turns |= helm_turns(of, parts[i]);
    if (open > 0. && !turns) star_fail(s, "a %t has no visor to open; an armet, a sallet and a bascinet have", kind);
    Text mat = text(b, "mat", ""); RTextOpt trim = maybe_text(b, "trim"); RPlateRecipes out = {0};
    for (size_t i = 0; i < n && !BAD; i++) {
        bool turn = helm_turns(of, parts[i]); RPlateRecipe p = blank();
        p.name = !*parts[i] ? T("helmet") : turn ? T("visor") : SAY("helmet_%s", parts[i]);
        p.along = TEXTS("head"); p.over = TEXTS("head", "neck"); HOLD({"head", 1.});
        p.thick = 0.0022 * k; p.rim = 0.0026 * k; p.border = 0.007 * k; p.fine = 0.006 * k; p.rivets = turn ? 0 : 9; p.helm = (RTextTextRealOpt){true, {kind, recipe_words(parts[i]), turn ? open : 0.}};
        told(b, &p, "helmet()");
        if (plate_of(&f->plates, p.name)) star_fail(s, "%t has a helmet on already", f->name);
        p.mat = mat; p.trim = trim; p.after = f->parts.n; p.span = at;
        ADD(out, p);
    }
    if (BAD) return;
    for (size_t i = 0; i < out.n; i++) ADD(f->plates, out.p[i]);
    order(s, &f->plates);
}

// ---- hats
const char *const call_HAT[17] = {"kind", "mat", "trim", "beads", "gem", "tall", "brim", "band", "tilt", "lean", "swags", "points", "gems", "front", "sides", "mats", "fine"};
void call_hat(RFigureRecipe *f, Bound *b, const RShape *body, RSpan at) {
    Star *s = b->s; RHat h = {.kind = forged_word(b, "kind", T("toque"), HAT_KINDS, COUNT(HAT_KINDS))};
    if (BAD) return;
    if (!body) { star_fail(s, "%t has no head yet: make the body before its hat", f->name); return; }
    h.on = *body;
    // What it wears below does not change its head.
    if (body->is == SHAPE_SOLID && body->solid->is == SOLID_BODY) { RFigureRecipe *r = NEW(RFigureRecipe, *body->solid->body); r->parts = (RWorns){0}; r->plates = (RPlateRecipes){0}; r->gloves = (RGlovesRecipes){0}; r->clothes = (RGarments){0}; h.on = solid_of(s, (RSolid){.is = SOLID_BODY, .body = r}); }
    static const char *const OWN[] = {"points", "brim", "swags", "band", "tall"};
    for (size_t i = 0; i < COUNT(OWN); i++) if (has(b, OWN[i]) && !hat_takes(h.kind, OWN[i])) star_fail(s, "%s: a %t has none", call_what(b, OWN[i]), h.kind);
    h.points = count(b, "points", 0, 0); h.swags = count(b, "swags", 0, 0);
    if (has(b, "points") && (h.points < 3 || h.points > 40)) star_fail(s, "%s is 3 to 40, not %i", call_what(b, "points"), (int64_t)h.points);
    if (h.swags > 24) star_fail(s, "%s is at most 24, not %i", call_what(b, "swags"), (int64_t)h.swags);
    const struct { const char *n; RRealOpt *to; double lo, hi; } SOME[] = {{"tall", &h.tall, 0.02, 1.5}, {"brim", &h.brim, 0.01, 0.6}, {"band", &h.band, 0., 0.3}, {"tilt", &h.tilt, -30., 45.}};
    for (size_t i = 0; i < COUNT(SOME); i++) if (has(b, SOME[i].n)) *SOME[i].to = (RRealOpt){true, forged_within(b, SOME[i].n, 0., SOME[i].lo, SOME[i].hi)};
    h.lean = forged_within(b, "lean", 0., -30., 30.);
    h.gems = flag(b, "gems", true);
    h.fine = forged_within(b, "fine", 1., 0.3, 3.);
    Text mat = text(b, "mat", "");
    if (BAD) return;
    if (!mat.n) { star_fail(s, "hat() needs `mat`, the name of what it is of"); return; }
    Text trim = mat; bound_text(s, b, "trim", &trim);
    Text beads = trim; bound_text(s, b, "beads", &beads);
    const Text of[4] = {mat, trim, beads, text(b, "gem", "Gem")};
    const bool there[4] = {true, !hat_open(h.kind) && hat_trimmed(&h), h.swags > 0, hat_open(h.kind) && h.gems};
    #define WORN(hat_, mat_, with_) ((RWorn){.part = {.shape = solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_HAT, .hat = NEW(RHat, hat_)})}), .mat = mat_, .xf = xf_at(d3(0., 0., 0.), d3(0., 0., 0.)), .uv = UV_KEPT, .uvscale = 1., .span = at}, .bone = {true, T("head")}, .with = with_})
    RWorns all = {0};
    for (uint8_t i = 0; i < 4; i++) if (there[i]) { RHat one = h; one.part = i; ADD(all, WORN(one, of[i], i > 0)); }
    // On its front, and at its sides.
    Val mats = got(b, "mats");
    for (int side = 0; side < 3 && !BAD; side++) {
        const char *word = side ? "sides" : "front"; Val v = got(b, word);
        if (!given(v)) continue;
        const CallKit *kit = held(v, &call_KIT);
        if (!kit) { star_fail(s, "%s is a kit, such as forge.ornament(\"crest\", size=.12) or forge.tassel(), not %y", call_what(b, word), v); return; }
        for (size_t i = 0; i < kit->parts.n; i++) {
            Text name = kit->parts.p[i].name; RHat one = h; one.with.is = true; one.with.v.a = kit->parts.p[i].shape; one.with.v.b = (uint8_t)side;
            if (given(mats) && mats.kind != V_DICT) { star_fail(s, "%s is a dict from the kit's own names (%t) to yours", call_what(b, "mats"), call_kit_names(s, kit)); return; }
            if (given(mats)) { Val to = star_get(s, mats, star_text(s, name)); if (is_text(to)) name = said(to); }
            // Drawn as a kit of its own: the head is measured, not the hat's other words.
            ADD(all, WORN(one, name, true));
        }
    }
    if (BAD) return;
    for (size_t i = 0; i < all.n; i++) ADD(f->parts, all.p[i]);
}
