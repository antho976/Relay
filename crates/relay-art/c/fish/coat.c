// What each is painted with: its colours from belly to back, what is drawn on it, scales or a slick skin, and fins with their rays. All of it goes by where on
// a fish a place is (fish_MARKS), so a longer or stouter one, or one of a shoal, wears the same.
#include "fish/work.h"
#include "stuff/made.h"
#include "stuff/stuff.h"

typedef enum { ON_PLAIN, ON_SPOTS, ON_BARS, ON_STRIPES, ON_PATCHES, ON_NET, ON_RINGS } Drawn;
/// scales: how many from snout to tail, 0 for a skin without; silver: how much its sides shine as metal; edge: how sharply the belly's colour ends, 0 soft.
typedef struct { const char *name, *back, *side, *belly, *ink, *fin, *eye; Drawn drawn; double size, share; int scales; double silver, edge; } Coat_;
static const Coat_ COATS[] = {
    {"brown", "#43401f", "#9a8242", "#e3d3a2", "#1d160d", "#8b7440", "#b7953a", ON_SPOTS, 0.030, 0.55, 118, 0.12, 0.},
    {"rainbow", "#4a5a42", "#a9b0a2", "#e9e8df", "#161a16", "#7c836a", "#b5a25a", ON_SPOTS, 0.017, 0.60, 128, 0.24, 0.},
    {"salmon", "#33485a", "#a4afb3", "#eef0ee", "#141a20", "#55626a", "#c0b88c", ON_SPOTS, 0.017, 0.22, 120, 0.30, 0.},
    {"perch", "#434d20", "#a3953a", "#ece4c2", "#262c14", "#c4511c", "#c79a2c", ON_BARS, 0.105, 0.55, 66, 0.12, 0.},
    {"kohaku", "#efe8dc", "#efe8dc", "#f3eee6", "#c62e10", "#efe6d8", "#c9b27a", ON_PATCHES, 0.24, 0.50, 42, 0.06, 0.},
    {"sanke", "#efe8dc", "#efe8dc", "#f3eee6", "#c62e10", "#eadfce", "#c9b27a", ON_PATCHES, 0.24, 0.42, 42, 0.06, 0.},
    {"gold", "#c9781a", "#e09a30", "#f0c66a", "#7a3a08", "#e8a640", "#d9b05a", ON_PLAIN, 0.1, 0., 42, 0.30, 0.},
    {"black", "#17181a", "#26282a", "#4a4a47", "#0b0b0c", "#1d1f21", "#8d7a45", ON_PLAIN, 0.1, 0., 42, 0.12, 0.},
    {"tuna", "#101d38", "#8794a0", "#dfe5e8", "#0c1526", "#2b333f", "#c7c9b8", ON_PLAIN, 0.05, 0., 210, 0.30, 0.},
    {"mackerel", "#1d5a5c", "#a3b2b6", "#edf0ef", "#0c1c22", "#5d6f72", "#c7c9b8", ON_STRIPES, 0.045, 0.5, 190, 0.32, 0.},
    {"silver", "#1f4450", "#b4c0c5", "#eef2f2", "#12262e", "#8c9a9c", "#d5d8d0", ON_PLAIN, 0.05, 0., 52, 0.32, 0.},
    {"angel", "#e2a90f", "#efc637", "#f6e08a", "#14120e", "#e7a412", "#d08a18", ON_BARS, 0.20, 0.34, 54, 0.05, 0.},
    {"tang", "#0f3bb0", "#1c55d8", "#2b66dc", "#07091a", "#f1c117", "#1a2c60", ON_PATCHES, 0.55, 0.42, 70, 0.05, 0.},
    {"clown", "#d84c0c", "#ea6414", "#f08a2c", "#f4efe6", "#ea6414", "#c96a1c", ON_BARS, 0.30, 0.24, 58, 0.04, 0.},
    {"white", "#4d5458", "#666d70", "#ebe9e4", "#33383b", "#4d5458", "#0b0b0d", ON_PLAIN, 0.05, 0., 0, 0., 1.},
    {"tiger", "#4d5650", "#7b827a", "#e6e2d4", "#23282a", "#4d5650", "#5b5a48", ON_BARS, 0.050, 0.46, 0, 0., 0.6},
    {"blue", "#17335f", "#38649c", "#eef0f0", "#122546", "#1d3c68", "#15171a", ON_PLAIN, 0.05, 0., 0, 0.08, 0.7},
    {"reef", "#6b6353", "#8c8371", "#ebe6da", "#1c1a18", "#776e5c", "#8a8258", ON_PLAIN, 0.05, 0., 0, 0., 0.8},
    {"moray", "#5a4a1c", "#7d6a2c", "#a18c48", "#231a0a", "#5a4a1c", "#c9b88c", ON_NET, 0.050, 0.5, 0, 0., 0.},
    {"green", "#4d6a1e", "#6b8a2c", "#8a9c4a", "#2c3c10", "#4d6a1e", "#a8b070", ON_PLAIN, 0.05, 0., 0, 0., 0.},
    {"leopard", "#cfc09a", "#ddd2b2", "#ece4cf", "#1c1610", "#c9b98e", "#d9cfa8", ON_SPOTS, 0.034, 0.95, 0, 0., 0.},
    {"dolphin", "#363e47", "#77818a", "#dcd6d0", "#22282e", "#3a424b", "#1a1512", ON_PLAIN, 0.05, 0., 0, 0., 0.35},
    {"orca", "#0c0e11", "#0f1114", "#f1f0ec", "#7d8488", "#0c0e11", "#1a1512", ON_PLAIN, 0.05, 0., 0, 0., 1.},
    {"humpback", "#1d2126", "#31373c", "#a5a8a5", "#c9c5b6", "#23282d", "#1a1512", ON_PLAIN, 0.05, 0., 0, 0., 0.3},
    {"blue_whale", "#40566a", "#5c7588", "#7f929c", "#a3b4bb", "#486073", "#1a1512", ON_PATCHES, 0.035, 0.42, 0, 0., 0.},
    {"sand", "#8a7048", "#a58c60", "#efe6da", "#4e78c4", "#8a7048", "#b59a4a", ON_SPOTS, 0.042, 0.45, 0, 0., 1.},
    {"eagle", "#23262e", "#33363e", "#eeebe4", "#e9e5da", "#23262e", "#3c3a30", ON_SPOTS, 0.040, 0.85, 0, 0., 1.},
    {"manta", "#121519", "#1a1e23", "#e9e7e2", "#c9ccca", "#121519", "#0e0f10", ON_PATCHES, 0.10, 0.0, 0, 0., 1.},
    {"octopus", "#6e3022", "#96503a", "#dcb8a0", "#3c1810", "#8a4632", "#c9a02c", ON_NET, 0.050, 0.45, 0, 0., 0.},
    {"pale", "#a08c78", "#c0ac98", "#eadfd2", "#6e5a48", "#b09c88", "#c9a02c", ON_NET, 0.050, 0.3, 0, 0., 0.},
    {"blue_ring", "#b98a34", "#d3a94e", "#ead9ae", "#0f62e0", "#c39a42", "#c9a02c", ON_RINGS, 0.075, 0.75, 0, 0., 0.},
    {"moon", "#b9cfe4", "#c4d8ea", "#dbe8f2", "#f08fb8", "#c9dcec", "#ffffff", ON_PLAIN, 0.05, 0., 0, 0., 0.},
    {"nettle", "#d9742c", "#e58d3c", "#f0b468", "#a83a14", "#d9742c", "#ffffff", ON_STRIPES, 0.05, 0.5, 0, 0., 0.},
    {"violet", "#7a4fa8", "#9a70c4", "#c4a4e0", "#51287c", "#8a5cb6", "#ffffff", ON_STRIPES, 0.05, 0.3, 0, 0., 0.},
};
/// By its name, or what a colour `#rrggbb` makes of the kind's own: that on its sides, darker on its back and paler under it.
static bool coat_of(const RFish *r, Coat_ *out, D3 *own) {
    const FishKind *k = fish_kind(r->kind); D3 c;
    if (r->coat.n && r->coat.p[0] == '#') {
        if (!k || !made_hex_of(r->coat, &c)) return false;
        for (size_t i = 0; i < COUNT(COATS); i++) if (!strcmp(COATS[i].name, k->coat)) *out = COATS[i];
        *own = c;
        return true;
    }
    for (size_t i = 0; i < COUNT(COATS); i++) if (recipe_is(r->coat, COATS[i].name)) { *out = COATS[i]; return true; }
    return false;
}
bool fish_coated(Text coat) {
    D3 c;
    if (coat.n && coat.p[0] == '#') return made_hex_of(coat, &c);
    for (size_t i = 0; i < COUNT(COATS); i++) if (recipe_is(coat, COATS[i].name)) return true;
    return false;
}
size_t fish_coats(void) { return COUNT(COATS); }
const char *fish_coat(size_t i) { return i < COUNT(COATS) ? COATS[i].name : NULL; }

#define ALONG_ MARKED("sea.along")
#define ROUND_ MARKED("sea.round")
#define OUT_ MARKED("sea.out")
#define RAY_ MARKED("sea.ray")
#define EYE_ MARKED("sea.eye")
#define LIP_ MARKED("sea.lip")
#define LAYER(...) PUSH(m, v, ((RLayer){__VA_ARGS__}))
#define OFF(f) PLUS(f, NUM(-0.5))
#define TINT(c, mask_) LAYER(.color = ONE(c), .multiply = true, .mask = MAYBE(mask_))
#define OVER(c, mask_) LAYER(.color = ONE(c), .mask = MAYBE(mask_))
/// What a coat is made with here. long_: metres; s: the same but no larger than keeps what is drawn on skin fine on a large one.
typedef struct { Coat_ c; D3 back, side, belly, ink, fin, eye; double long_; uint32_t seed; const FishKind *k; bool plain; } Wet;
static RField fbm(const Wet *w, double size, uint32_t s) { RPattern p = made_pattern(PATTERN_KIND_FBM, size * w->long_); p.octaves = 5; p.rough = 0.5; p.warp = 0.12; p.seed = w->seed * 97u + s; return made_noise(p); }
static RField of_kind(const Wet *w, RPatternKind kind, double size, uint32_t s) { RPattern p = made_pattern(kind, size * w->long_); p.seed = w->seed * 97u + s; return made_noise(p); }
static RField ragged_spots(const Wet *w, double size, double share, uint32_t s) { RPattern p = made_pattern(PATTERN_KIND_SPOTS, size * w->long_); p.share = share; p.seed = w->seed * 97u + s; p.warp = 0.25; return made_noise(p); }
/// 1 inside of an oval on its side, by the two marks.
static RField oval(Mem *m, double t, double v, double wide_, double high, double soft) {
    const RField a = BY(PLUS(ALONG_, NUM(-t)), 1. / wide_), b = BY(PLUS(ROUND_, NUM(-v)), 1. / high), aa = TIMES(a, a), bb = TIMES(b, b);
    return STEPS(PLUS(aa, bb), 1. + soft, 1. - soft);
}
static RLayers skin(Mem *m, const Wet *w) {
    RLayers v = {0}; const Coat_ *c = &w->c; const FishKind *k = w->k; const bool scaled = c->scales > 0, whale = k->wave == WAVE_UP && k->build == FISH_FINNED, soft = k->build == FISH_ARMED, disc = k->build == FISH_DISC;
    const double N = c->scales, M = N * 0.30; const RField cloud = OFF(fbm(w, 0.10, 1)), fine_ = OFF(fbm(w, 0.02, 2));
    // ---- from belly to back
    const double turn = whale ? 0.36 : soft ? 0.30 : disc ? 0.50 : k->slits > 0.f ? 0.43 : 0.40, wide_ = c->edge > 0. ? 0.022 / c->edge : 0.16; const RField ragged = PLUS(ROUND_, BY(cloud, c->edge > 0. ? 0.10 : 0.12)), up = STEPS(ragged, turn - wide_, turn + wide_), over = STEPS(PLUS(ROUND_, BY(cloud, 0.16)), 0.56, 0.84);
    LAYER(.color = ONE(w->belly), .rough = MAYBE(PLUS(NUM(whale ? 0.30 : soft ? 0.42 : 0.34), BY(fine_, 0.12))), .metal = MAYBE(NUM(0.)));
    OVER(w->side, up); OVER(w->back, over);
    if (c->silver > 0.) LAYER(.metal = MAYBE(BY(STEPS(ROUND_, 0.86, 0.60), c->silver)), .rough = MAYBE(PLUS(NUM(0.30), BY(fine_, 0.10))));
    // No skin is of one tone.
    TINT(d3(0.80, 0.80, 0.78), BY(STEPS(fbm(w, 0.16, 3), 0.48, 0.75), 0.55)); TINT(d3(1.18, 1.16, 1.12), BY(STEPS(fbm(w, 0.07, 4), 0.52, 0.80), 0.45));
    // ---- what is drawn on it
    const RField high = STEPS(ragged, 0.36, 0.50); const bool scale_drawn = c->size > 0.;
    if (c->drawn == ON_SPOTS && scale_drawn) {
        const RField s = ragged_spots(w, c->size, c->share, 11); const bool dots = disc || !strcmp(c->name, "leopard");
        if (!strcmp(c->name, "brown")) {
            // Dark ones above, red ones on its sides, each in a pale ring.
            OVER(made_to(w->side, w->belly, 0.55), TIMES(STEPS(s, 0.02, 0.16), STEPS(ROUND_, 0.40, 0.50))); OVER(w->ink, TIMES(STEPS(s, 0.22, 0.40), STEPS(ROUND_, 0.46, 0.56)));
            const RField red = ragged_spots(w, c->size * 1.15, 0.42, 12); const RField mid = TIMES(STEPS(ROUND_, 0.34, 0.42), STEPS(ROUND_, 0.66, 0.58));
            OVER(made_hex("#dcc896"), TIMES(STEPS(red, 0.02, 0.16), mid)); OVER(made_hex("#a5321a"), TIMES(STEPS(red, 0.24, 0.42), mid));
        } else OVER(w->ink, dots ? TIMES(STEPS(s, 0.10, 0.24), disc ? up : STEPS(ROUND_, 0.12, 0.30)) : TIMES(STEPS(s, 0.16, 0.36), high));
        if (!strcmp(c->name, "rainbow")) OVER(made_hex("#b8504e"), BY(TIMES(TIMES(STEPS(PLUS(ROUND_, BY(cloud, 0.06)), 0.40, 0.50), STEPS(PLUS(ROUND_, BY(cloud, 0.06)), 0.64, 0.54)), STEPS(ALONG_, 0.05, 0.22)), 0.72));
    } else if (c->drawn == ON_BARS) {
        // Down from the back, no two as wide, and thinner below.
        const double period = c->size, share = c->share; const bool clown = !strcmp(c->name, "clown"), angel = !strcmp(c->name, "angel"), shark = k->slits > 0.f;
        if (clown || angel) {
            const double at[3] = {clown ? 0.27 : 0.10, clown ? 0.57 : 0.36, clown ? 0.94 : 0.86}, half[3] = {clown ? 0.040 : 0.050, clown ? 0.055 : 0.075, clown ? 0.030 : 0.055};
            for (int i = 0; i < 3; i++) {
                const RField x = PLUS(PLUS(ALONG_, BY(cloud, 0.010)), PLUS(NUM(-at[i]), BY(OFF(ROUND_), i == 1 ? 0.10 : -0.06))), in = TIMES(STEPS(x, -half[i] - 0.006, -half[i]), STEPS(x, half[i] + 0.006, half[i])), out = TIMES(STEPS(x, -half[i] - 0.020, -half[i] - 0.012), STEPS(x, half[i] + 0.020, half[i] + 0.012));
                OVER(clown ? made_hex("#0d0c0c") : made_hex("#3a78c8"), out); OVER(w->ink, in);
            }
        } else {
            const RField x = PLUS(PLUS(ALONG_, BY(cloud, period * 0.55)), BY(OFF(ROUND_), 0.05)), bars = WAVES(x, period), cut = PLUS(NUM(1. - share), BY(ROUND_, -0.10));
            OVER(w->ink, BY(TIMES(STEPS(LESS(bars, cut), -0.02, 0.16), STEPS(PLUS(ROUND_, BY(OFF(WAVES(x, period * 2.)), 0.18)), shark ? 0.44 : 0.30, shark ? 0.60 : 0.48)), shark ? 0.62 : 0.86));
        }
    } else if (c->drawn == ON_STRIPES) {
        const RField x = PLUS(ALONG_, BY(cloud, c->size * 1.6)); OVER(w->ink, BY(TIMES(STEPS(WAVES(x, c->size), 0.50, 0.66), STEPS(PLUS(ROUND_, BY(fine_, 0.1)), 0.60, 0.68)), 0.92));
    } else if (c->drawn == ON_PATCHES) {
        if (!strcmp(c->name, "tang")) {
            // One dark hook over its back and round its flank.
            OVER(w->ink, TIMES(STEPS(oval(m, 0.55, 0.86, 0.46, 0.40, 0.10), 0.3, 0.7), TURNED(oval(m, 0.50, 0.56, 0.16, 0.16, 0.12)))); OVER(w->fin, STEPS(ALONG_, 0.93, 0.95));
        } else if (disc) {
            // A manta's shoulders are pale, each its own way.
            const RField x = PLUS(PLUS(ALONG_, BY(OUT_, -0.30)), BY(OFF(fbm(w, 0.25, 9)), 0.10)); OVER(w->ink, BY(TIMES(TIMES(TIMES(STEPS(x, 0.045, 0.085), STEPS(x, 0.155, 0.120)), STEPS(OUT_, 0.10, 0.18)), TIMES(STEPS(OUT_, 0.66, 0.52), up)), 0.85));
        } else {
            const RField patch = PLUS(fbm(w, c->size, 21), BY(OFF(ROUND_), 0.42)); const double cut = 0.80 - 0.42 * c->share; const bool koi = c->scales > 0;
            // Its edge runs from scale to scale.
            const RField each = koi ? BY(OFF(((RField){.is = FIELD_SCALES, .scales = {N, M, w->long_, SCALE_IS_EACH}})), 0.05) : NUM(0.);
            OVER(w->ink, BY(STEPS(PLUS(patch, each), cut, cut + (koi ? 0.018 : 0.10)), koi ? 0.97 : 0.6));
            if (!strcmp(c->name, "sanke")) { const RField dark = PLUS(fbm(w, c->size * 0.55, 23), BY(OFF(ROUND_), 0.34)); OVER(made_hex("#101113"), BY(TIMES(STEPS(PLUS(dark, each), 0.69, 0.71), STEPS(ALONG_, 0.20, 0.26)), 0.96)); }
        }
    } else if (c->drawn == ON_NET) {
        const RField cells = of_kind(w, PATTERN_KIND_CRACKS, c->size, 31), blot = fbm(w, c->size * 1.3, 32);
        OVER(w->ink, BY(TIMES(STEPS(blot, 1.02 - c->share, 1.18 - c->share), STEPS(ROUND_, 0.10, 0.34)), 0.75)); TINT(d3(0.55, 0.50, 0.46), BY(TIMES(STEPS(cells, 0.30, 0.75), STEPS(ROUND_, 0.15, 0.40)), 0.55));
        OVER(made_to(w->side, w->belly, 0.7), BY(TIMES(STEPS(fbm(w, c->size * 0.55, 33), 0.62, 0.74), STEPS(ROUND_, 0.2, 0.4)), 0.55));
    } else if (c->drawn == ON_RINGS) {
        const RField s = ragged_spots(w, c->size, c->share, 41); OVER(made_dim(w->back, 0.45), TIMES(STEPS(s, 0.02, 0.18), STEPS(ROUND_, 0.35, 0.45))); OVER(w->ink, TIMES(TIMES(STEPS(s, 0.22, 0.34), STEPS(s, 0.72, 0.58)), STEPS(ROUND_, 0.35, 0.45)));
    }
    if (!strcmp(c->name, "orca")) {
        // White behind its eye and up its flank, grey behind the fin on its back.
        OVER(w->belly, oval(m, 0.170, 0.575, 0.046, 0.040, 0.25)); OVER(w->belly, TIMES(oval(m, 0.700, 0.240, 0.115, 0.200, 0.06), STEPS(OUT_, 0.03, 0.)));
        OVER(w->ink, BY(TIMES(oval(m, 0.560, 0.93, 0.085, 0.19, 0.30), STEPS(OUT_, 0.03, 0.)), 0.7));
    }
    if (!strcmp(c->name, "dolphin")) TINT(d3(0.62, 0.64, 0.67), BY(TIMES(STEPS(PLUS(ROUND_, BY(ALONG_, 0.16)), 0.62, 0.70), STEPS(ALONG_, 0.70, 0.45)), 0.8));
    if (!strcmp(c->name, "humpback")) {
        // Pleats under its throat, and what lives on it.
        const RField there = TIMES(STEPS(ALONG_, 0.52, 0.42), STEPS(ROUND_, 0.40, 0.33)); RPattern b = made_pattern(PATTERN_KIND_SPOTS, 0.013 * w->long_); b.share = 0.5; b.seed = w->seed + 61;
        const RField pleat = WAVES(ROUND_, 0.030), shell = TIMES(made_noise(b), TIMES(STEPS(fbm(w, 0.07, 62), 0.58, 0.72), STEPS(PLUS(ALONG_, BY(OUT_, -0.6)), 0.34, 0.12)));
        LAYER(.color = ONE(made_dim(w->back, 0.8)), .mask = MAYBE(BY(TIMES(STEPS(pleat, 0.34, 0.12), there), 0.85)), .height = MAYBE(NUM(-0.0028 * w->long_ / 10.)), .fill = 0.);
        LAYER(.color = ONE(w->ink), .rough = MAYBE(NUM(0.8)), .mask = MAYBE(STEPS(shell, 0.12, 0.30)), .height = MAYBE(NUM(0.0011 * w->long_ / 5.)), .fill = 0.2);
        OVER(w->belly, BY(TIMES(STEPS(fbm(w, 0.05, 63), 0.56, 0.68), STEPS(OUT_, 0.05, 0.2)), 0.55));
    }
    if (!strcmp(c->name, "tuna")) OVER(made_hex("#d3a51e"), TIMES(STEPS(OUT_, 0.02, 0.10), STEPS(ALONG_, 0.63, 0.65)));
    if (!strcmp(c->name, "reef")) OVER(w->ink, STEPS(OUT_, 0.70, 0.82));
    if (disc) { OVER(made_to(w->back, w->belly, 0.35), BY(TIMES(TURNED(up), STEPS(OUT_, 0.72, 0.92)), 0.75)); }
    // Fins of its own flesh.
    if (!disc && !soft) TINT(d3(0.74, 0.75, 0.77), BY(STEPS(OUT_, 0.25, 0.9), 0.55));
    // ---- scales, but for its head
    if (scaled) {
#define SCALES(what) ((RField){.is = FIELD_SCALES, .scales = {N, M, w->long_, what}})
        const double head = (double)k->gill + 0.012, size = w->long_ / N; const RField body = TIMES(STEPS(ALONG_, head - 0.004, head + 0.014), STEPS(OUT_, 0.04, 0.01));
        LAYER(.height = MAYBE(BY(SCALES(SCALE_IS_RISE), least(size * 0.11, 0.0012))), .mask = MAYBE(body), .fill = 0.);
        TINT(d3(0.34, 0.33, 0.31), BY(TIMES(SCALES(SCALE_IS_EDGE), body), N > 80. ? 0.55 : 0.62)); TINT(d3(1.30, 1.28, 1.24), BY(TIMES(STEPS(SCALES(SCALE_IS_EACH), 0.55, 1.), body), 0.55)); TINT(d3(0.78, 0.78, 0.78), BY(TIMES(STEPS(SCALES(SCALE_IS_EACH), 0.4, 0.), body), 0.5));
        LAYER(.rough = MAYBE(PLUS(NUM(0.20), BY(SCALES(SCALE_IS_EACH), 0.16))), .mask = MAYBE(BY(body, 0.8)));
        // The line along its side that feels the water.
        const RField line = BY(PLUS(PLUS(ROUND_, NUM(-0.555)), BY(OFF(ALONG_), 0.05)), 1.), on = TIMES(STEPS(TIMES(line, line), 0.000060, 0.000012), TIMES(body, STEPS(ALONG_, 0.985, 0.96)));
        TINT(d3(0.40, 0.38, 0.35), BY(TIMES(on, STEPS(WAVES(ALONG_, 1. / N), 0.75, 0.45)), 0.85));
#undef SCALES
    } else if (k->slits > 0.f || disc) LAYER(.height = MAYBE(BY(fbm(w, 0.004, 51), 0.00012 * least(w->long_, 2.))), .mask = MAYBE(NUM(1.)), .fill = 0.);
    if (soft) {
        // Warts that catch the light, and cups with a pale rim.
        RPattern wart = made_pattern(PATTERN_KIND_SPOTS, 0.0125 * w->long_); wart.share = 0.75; wart.seed = w->seed + 71; const RField wt = TIMES(made_noise(wart), STEPS(ROUND_, 0.45, 0.62));
        LAYER(.color = ONE(made_to(w->side, w->belly, 0.35)), .mask = MAYBE(BY(STEPS(wt, 0.10, 0.6), 0.45)), .height = MAYBE(BY(wt, 0.0016 * w->long_)), .fill = 0.);
        OVER(w->belly, STEPS(LIP_, 0.30, 0.55)); TINT(d3(0.45, 0.32, 0.30), TIMES(STEPS(LIP_, 0.10, 0.20), STEPS(LIP_, 0.36, 0.28)));
    }
    // What a whale breathes through.
    if (whale) TINT(d3(0.10, 0.09, 0.09), TIMES(oval(m, !strcmp(k->name, "whale") ? 0.165 : 0.135, 1., 0.0050, 0.050, 0.35), STEPS(OUT_, 0.03, 0.)));
    if (disc) TINT(d3(0.30, 0.20, 0.20), BY(STEPS(LIP_, 0.35, 0.75), 0.85));
    else if (!soft) TINT(whale ? d3(0.7, 0.7, 0.7) : d3(0.78, 0.66, 0.60), BY(TIMES(STEPS(LIP_, 0.3, 0.9), STEPS(ALONG_, 0.30, 0.20)), 0.6));
    // One of a shoal shares its picture with all the rest, so no place among them may count.
    if (w->plain) return v;
    if (k->slits > 0.f) TINT(d3(0.25, 0.18, 0.17), BY(STEPS(((RField){.is = FIELD_CAVITY, .cavity = 0.010 * w->long_}), 0.20, 0.65), 0.8));
    if (!strcmp(k->name, "whale") || !strcmp(k->name, "dolphin")) TINT(d3(0.6, 0.6, 0.6), BY(STEPS(EYE_, 0.1, 0.9), 0.6)); else if (!soft && !disc) TINT(k->slits > 0.f ? d3(0.12, 0.13, 0.14) : d3(0.66, 0.62, 0.55), BY(STEPS(EYE_, 0.2, 0.9), k->slits > 0.f ? 0.9 : 0.5));
    // Where a lid shuts on its flank, and wherever light does not come.
    TINT(d3(0.40, 0.34, 0.32), BY(STEPS(TURNED(((RField){.is = FIELD_AO, .ao = 0.022 * w->long_})), 0.35, 0.95), 0.55));
    return v;
}
static RLayers fins(Mem *m, const Wet *w) {
    RLayers v = {0}; const Coat_ *c = &w->c; const RField ray = STEPS(LIP_, 0.55, 0.10), out = OUT_; const bool bell = w->k->build == FISH_BELL;
    if (bell) {
        // Clear, milky where it is thick, with a net of canals and a fringe.
        const RField spokes = STEPS(WAVES(RAY_, 1. / 16.), 0.80, 0.97), there = TIMES(STEPS(out, 0.30, 0.45), STEPS(ALONG_, 0.82, 0.79));
        LAYER(.color = RAMP(PLUS(BY(out, 0.7), BY(fbm(w, 0.08, 1), 0.3)), w->belly, w->side, w->back), .rough = MAYBE(NUM(0.16)), .metal = MAYBE(NUM(0.)));
        OVER(made_lit(w->belly, 1.2), BY(TIMES(spokes, there), 0.55));
        if (c->drawn == ON_STRIPES) OVER(w->ink, BY(TIMES(STEPS(PLUS(WAVES(RAY_, 1. / 16.), BY(OFF(fbm(w, 0.05, 2)), 0.3)), 0.55, 0.75), there), 0.85));
        OVER(made_to(w->belly, w->ink, c->drawn == ON_STRIPES ? 0.6 : 0.25), BY(STEPS(ALONG_, 0.86, 0.95), 0.7));
        return v;
    }
    const D3 tip = made_dim(w->fin, 0.62), root = made_to(w->fin, w->side, 0.45); const bool bright = !strcmp(c->name, "kohaku") || !strcmp(c->name, "sanke");
    LAYER(.color = RAMP(PLUS(out, BY(OFF(fbm(w, 0.05, 1)), 0.3)), root, w->fin, bright ? w->fin : made_to(w->fin, tip, 0.6)), .rough = MAYBE(NUM(0.30)), .metal = MAYBE(NUM(0.)));
    LAYER(.color = ONE(bright ? made_dim(w->fin, 0.80) : made_dim(w->fin, 0.52)), .height = MAYBE(NUM(0.0009 * w->long_)), .mask = MAYBE(BY(ray, 0.75)), .fill = 0.);
    // Each ray is of joints.
    TINT(d3(0.72, 0.70, 0.66), BY(TIMES(STEPS(WAVES(out, 0.055), 0.82, 0.97), ray), 0.6));
    if (c->drawn == ON_SPOTS) OVER(w->ink, BY(TIMES(STEPS(ragged_spots(w, c->size * 0.8, 0.55, 5), 0.18, 0.38), STEPS(ROUND_, 0.55, 0.70)), 0.8));
    if (!strcmp(c->name, "kohaku") || !strcmp(c->name, "sanke")) OVER(w->ink, BY(TIMES(STEPS(fbm(w, 0.12, 6), 0.60, 0.70), STEPS(out, 0.65, 0.15)), 0.8));
    if (!strcmp(c->name, "clown")) { OVER(made_hex("#0d0c0c"), STEPS(out, 0.80, 0.90)); }
    if (!strcmp(c->name, "angel")) { OVER(made_hex("#17140f"), TIMES(STEPS(out, 0.62, 0.74), STEPS(ALONG_, 1., 0.98))); OVER(made_hex("#3f86d8"), STEPS(out, 0.90, 0.95)); }
    if (!strcmp(c->name, "tang")) { OVER(w->side, STEPS(ALONG_, 0.99, 0.96)); OVER(w->ink, TIMES(STEPS(ALONG_, 0.99, 0.96), STEPS(out, 0.80, 0.92))); OVER(w->ink, TIMES(STEPS(ALONG_, 0.985, 0.995), STEPS(PLUS(TIMES(OFF(RAY_), OFF(RAY_)), BY(out, -0.02)), 0.12, 0.16))); }
    if (!strcmp(c->name, "perch")) OVER(made_hex("#5c5c34"), BY(STEPS(ROUND_, 0.85, 0.95), 0.9));
    TINT(d3(0.60, 0.58, 0.55), BY(STEPS(out, 0.86, 1.), 0.6));
    return v;
}
static RLayers eyes(Mem *m, const Wet *w) {
    // What it sees by: round on a fish, a slit that lies level on an octopus, wide and dark in the deep.
    RLayers v = {0}; const FishKind *k = w->k; const bool dark = k->slits > 0.f || k->wave == WAVE_UP; const double hole = !strcmp(k->name, "eel") ? 0.26 : dark ? 0.48 : 0.42; RPattern p = made_pattern(PATTERN_KIND_FBM, 0.004 * w->long_); p.seed = w->seed + 7; const RField iris = made_noise(p);
    LAYER(.color = RAMP(PLUS(EYE_, BY(OFF(iris), 0.35)), made_lit(w->eye, 1.25), w->eye, made_dim(w->eye, 0.55), made_dim(w->eye, 0.25)), .rough = MAYBE(NUM(0.06)), .metal = MAYBE(NUM(dark ? 0. : 0.35)));
    OVER(d3(0.004, 0.004, 0.005), k->build == FISH_ARMED ? STEPS(PLUS(EYE_, NUM(0.)), 0.40, 0.34) : STEPS(EYE_, hole + 0.03, hole - 0.01));
    OVER(made_lit(w->eye, 1.5), BY(TIMES(STEPS(EYE_, hole, hole + 0.03), STEPS(EYE_, hole + 0.10, hole + 0.05)), dark ? 0.2 : 0.55));
    return v;
}
static RLayers mouth(Mem *m, const Wet *w) {
    RLayers v = {0}; const bool bell = w->k->build == FISH_BELL; const D3 in = bell ? w->ink : w->k->build == FISH_DISC ? made_hex("#c9b4a8") : made_hex("#b98a7c");
    LAYER(.color = RAMP(PLUS(OUT_, BY(OFF(fbm(w, 0.02, 1)), 0.3)), made_lit(in, 1.1), in, bell ? in : made_dim(in, 0.35), bell ? in : made_dim(in, 0.12)), .rough = MAYBE(NUM(0.30)), .metal = MAYBE(NUM(0.)));
    return v;
}
static RLayers teeth(Mem *m, const Wet *w) {
    RLayers v = {0}; const bool horn = !strcmp(w->k->name, "whale") || w->k->build == FISH_ARMED; const D3 c = horn ? made_hex("#2c2a26") : made_hex("#eee8d8");
    LAYER(.color = RAMP(PLUS(OUT_, BY(OFF(fbm(w, 0.004, 1)), 0.4)), made_to(c, made_hex("#a58f66"), horn ? 0.3 : 0.5), c, c), .rough = MAYBE(NUM(horn ? 0.55 : 0.24)), .metal = MAYBE(NUM(0.)));
    return v;
}
static bool wet(const RFish *r, Wet *w) {
    D3 own = {{-1., 0., 0.}}; *w = (Wet){.long_ = r->long_, .seed = r->seed, .k = fish_kind(r->kind)};
    if (!w->k || !coat_of(r, &w->c, &own)) return false;
    const Coat_ *c = &w->c; w->back = made_hex(c->back); w->side = made_hex(c->side); w->belly = made_hex(c->belly); w->ink = made_hex(c->ink); w->fin = made_hex(c->fin); w->eye = made_hex(c->eye);
    if (own.c[0] >= 0.) { w->side = own; w->back = made_dim(own, 0.45); w->belly = made_to(own, d3(0.85, 0.83, 0.79), 0.7); w->fin = made_dim(own, 0.8); w->ink = made_dim(own, 0.22); }
    return true;
}
RLayers wet_plain(Mem *m, const RFish *r) {
    Wet w;
    if (!wet(r, &w)) give_up("a fish: no such coat");
    w.plain = true;
    RLayers v = skin(m, &w); const RField eye = STEPS(LIP_, 0.5, 0.6); const bool dark = w.k->slits > 0.f || w.k->wave == WAVE_UP;
    if (fish_has(w.k, FISH_FIN)) OVER(made_to(w.fin, w.side, 0.25), STEPS(OUT_, 0.02, 0.14));
    LAYER(.color = ONE(dark ? made_dim(w.eye, 0.5) : w.eye), .rough = MAYBE(NUM(0.10)), .mask = MAYBE(eye), .fill = 0.);
    OVER(d3(0.004, 0.004, 0.005), TIMES(eye, STEPS(EYE_, 0.50, 0.42)));
    LAYER(.rough = MAYBE(NUM(0.26)), .mask = MAYBE(TIMES(TURNED(eye), STEPS(OUT_, 0.2, 0.05))), .fill = 0.);
    return v;
}
RTextMats fish_mats(Mem *m, const RFish *r) {
    Wet w; RTextMats o = {0};
    if (!wet(r, &w)) give_up("a fish: no such coat");
    static RLayers (*const OF[FISH_STUFFS])(Mem *, const Wet *) = {skin, fins, eyes, mouth, teeth};
    for (int s = 0; s < FISH_STUFFS; s++) if (fish_has(w.k, (FishStuff)s)) { const RLayers l = SPOT(OF, s)(m, &w); PUSH(m, o, ((RTextMat){recipe_words(fish_stuff_name(w.k, (FishStuff)s)), {l}})); }
    return o;
}
RTexture fish_texture(Mem *m, const RFish *r, uint32_t size, RSpan span) {
    const uint32_t px = size ? size : r->long_ > 6. ? 4096 : 2048; RTexture t = {.mats = fish_mats(m, r), .size = px, .margin = px / 512 > 2 ? px / 512 : 2, .grain = 1., .green = GREEN_UNREAL, .out = TEX_OUT_GLB, .span = span}; const FishKind *k = fish_kind(r->kind);
    // Its skin has a picture alone, for no other is wet as it is. Light goes through its fins and not through the rest; what is small shares one.
    RTexSet small = {.name = T("Parts"), .size = px / 4 > 256 ? px / 4 : 256, .margin = 2}, thin = {.name = T("Fins"), .size = px / 2 > 256 ? px / 2 : 256, .margin = px / 1024 > 2 ? px / 1024 : 2};
    for (int s = FISH_EYE; k && s < FISH_STUFFS; s++) if (fish_has(k, (FishStuff)s)) PUSH(m, small.mats, recipe_words(fish_stuff_name(k, (FishStuff)s)));
    PUSH(m, t.dense, ((RTextReal){T("Eye"), 2.5})); PUSH(m, t.dense, ((RTextReal){T("Mouth"), 0.4})); PUSH(m, t.dense, ((RTextReal){T("Teeth"), 0.8}));
    if (small.mats.n) PUSH(m, t.sets, small);
    if (k && fish_has(k, FISH_FIN) && k->build != FISH_BELL) { PUSH(m, thin.mats, recipe_words(fish_stuff_name(k, FISH_FIN))); PUSH(m, t.sets, thin); }
    return t;
}
RStuffs fish_stuffs(Mem *m, const RFish *r, RSpan span) {
    RStuffs all = {0}; const FishKind *k = fish_kind(r->kind); RStuff fin;
#define REAL(x) ((RRealOpt){true, x})
    if (!k) give_up("a fish: no such kind");
    if (k->build == FISH_BELL) { PUSH(m, all, ((RStuff){.name = recipe_words(fish_stuff_name(k, FISH_FIN)), .sheer = 0.62, .through = 0.7, .rough = REAL(0.16), .span = span})); return all; }
    // Wet: a clear film over all of it.
    PUSH(m, all, ((RStuff){.name = recipe_words(fish_stuff_name(k, FISH_SKIN)), .coat = 0.7, .coat_rough = REAL(0.12), .span = span}));
    if (!fish_has(k, FISH_FIN)) return all;
    stuff_like(T("leaf"), &fin); fin.name = recipe_words(fish_stuff_name(k, FISH_FIN)); fin.rough = REAL(0.34); fin.span = span;
    PUSH(m, all, fin);
#undef REAL
    return all;
}
