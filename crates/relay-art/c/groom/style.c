// The ready kinds of hair, each as numbers a call may say others for; what a recipe makes of them; and their colours. The C of
// src/groom/style.rs, words.rs, and of what src/groom/mod.rs says of recipes, looks and tints.
#include "groom/in.h"
#include "human/head.h"
#include <ctype.h>

const char *const groom_HAIR[22] = {"buzz", "crop", "short", "tousled", "swept", "slick", "curly", "afro", "bob", "shoulder", "ringlets", "long", "wavy", "wet", "bun", "ponytail", "pigtails", "braid", "braids", "dreads", "cornrows", "mohawk"};
const char *const groom_OTHER[8] = {"brows", "lashes", "beard", "moustache", "goatee", "stubble", "fur", "mane"};
const char *const groom_PLACES[7] = {"top", "sides", "back", "front", "nape", "left", "right"};
const RLook groom_LOOK = {.color = {{0.042f, 0.0194f, 0.0091f}}, .shine = 1.f, .vary = 0.25f};

#define W2(a, b) (V2){{a, b}}
#define L2(a, b) (RU32Two){{a, b}}
#define COMB(k) (RComb){.is = k}
#define TIED(k) (RComb){.is = COMB_KNOT, .knot = k}
static RStyle style_long(void) {
    RStyle s = {0};
    s.comb = COMB(COMB_PART); s.long_ = 46.f; s.fade = 1.f; s.cut = 99.f; s.high = 1.25f; s.stiff = 1.9f; s.lift = 0.38f; s.cling = 0.25f; s.wave = W2(0.5f, 12.f); s.curl = W2(0.f, 3.f); s.clump
    = W2(0.55f, 0.6f); s.from = 0.15f; s.spike = 0.40f; s.wisps = 0.05f; s.loose = 0.7f; s.untidy = 0.7f; s.frizz = 0.10f; s.fly = 0.045f; s.stray = 1.2f; s.under = 0.f; s.layers = 0.35f; s.part
    = 0.8f; s.back = 0.5f; s.fringe = 0.f; s.stand = 0.f; s.knot = 0.f; s.tied = 1.f; s.rope = 0.f; s.plait = 0.f; s.curls = 0.f; s.band = 0.4f; s.strands = 110000; s.wide = 60.f; s.locks =
    L2(300, 14); s.points = 32; s.apart = 0.75f;
    return s;
}
static RStyle style_bob(void) {
    RStyle s = style_long();
    s.wisps = 0.f; s.long_ = 30.f; s.cut = -9.0f; s.high = 1.55f; s.wave = W2(0.f, 9.f); s.clump = W2(0.22f, 0.4f); s.from = 0.3f; s.loose = 0.12f; s.untidy = 0.2f; s.frizz = 0.035f; s.fly =
    0.015f; s.stray = 0.6f; s.under = 0.8f; s.layers = 0.05f; s.back = 0.3f; s.part = 1.4f; s.points = 28;
    return s;
}
static RStyle style_short(void) {
    RStyle s = style_long();
    s.comb = COMB(COMB_CROWN); s.frizz = 0.06f; s.fly = 0.05f; s.stray = 0.7f; s.spike = 0.5f; s.wisps = 0.f; s.long_ = 5.0f; s.fade = 0.30f; s.high = 0.8f; s.stiff = 3.2f; s.lift = 0.40f;
    s.cling = 0.30f; s.stand = 0.85f; s.wave = W2(0.12f, 5.f); s.clump = W2(0.35f, 0.6f); s.from = 0.1f; s.loose = 0.35f; s.layers = 0.4f; s.strands = 85000; s.locks = L2(700, 9); s.points = 14;
    s.apart = 0.8f;
    return s;
}
static RStyle style_tail(void) {
    RStyle s = style_long();
    s.comb = TIED(KNOT_TAIL); s.wisps = 0.03f; s.long_ = 40.f; s.high = 0.55f; s.stiff = 1.2f; s.lift = 0.1f; s.cling = 0.6f; s.wave = W2(0.25f, 14.f); s.clump = W2(0.35f, 0.5f); s.from = 0.4f;
    s.loose = 0.35f; s.layers = 0.25f; s.fly = 0.02f; s.stray = 0.7f; s.points = 40;
    return s;
}
static RStyle style_fur(void) {
    RStyle s = style_long();
    s.comb = COMB(COMB_DOWN); s.spike = 0.6f; s.wisps = 0.f; s.long_ = 2.2f; s.fade = 1.f; s.high = 1.f; s.stiff = 1.6f; s.lift = 0.4f; s.cling = 0.1f; s.wave = W2(0.05f, 2.5f); s.clump =
    W2(0.5f, 0.6f); s.from = 0.15f; s.loose = 0.12f; s.frizz = 0.03f; s.fly = 0.05f; s.stray = 0.25f; s.layers = 0.45f; s.strands = 0; s.wide = 40.f; s.locks = L2(0, 5); s.points = 8; s.apart =
    0.9f; s.part = 0.f;
    return s;
}

#define IS(word) !strcmp(kind, word)
bool groom_style_of(const char *kind, RStyle *out) {
    RStyle s;
    if (IS("long")) { s = style_long(); *out = s; return true; }
    if (IS("wavy")) { s = style_long(); s.wisps = 0.02f; s.wave = W2(1.25f, 9.5f); s.clump = W2(0.55f, 0.7f); s.locks = L2(240, 18); s.loose = 1.f; s.untidy = 0.9f; s.frizz = 0.08f; s.high =
        1.25f; s.fly = 0.05f; *out = s; return true; }
    if (IS("shoulder")) { s = style_long(); s.long_ = 31.f; s.layers = 0.25f; s.high = 1.4f; *out = s; return true; }
    if (IS("ringlets")) { s = style_long(); s.long_ = 33.f; s.layers = 0.22f; s.high = 1.8f; s.wisps = 0.07f; s.curl = W2(1.0f, 3.1f); s.curls = 0.40f; s.band = 0.3f; s.wave = W2(0.15f, 9.f);
        s.clump = W2(0.9f, 0.8f); s.from = 0.22f; s.loose = 1.6f; s.untidy = 0.9f; s.frizz = 0.05f; s.fly = 0.04f; s.stray = 1.3f; s.locks = L2(60, 36); s.part = 1.6f; s.back = 0.4f; *out = s;
        return true; }
    if (IS("bob")) { s = style_bob(); *out = s; return true; }
    if (IS("wet")) { s = style_long(); s.comb = COMB(COMB_BACK); s.wisps = 0.f; s.long_ = 24.f; s.high = 0.16f; s.stiff = 0.8f; s.lift = 0.05f; s.cling = 0.95f; s.wave = W2(0.12f, 8.f); s.clump
        = W2(0.86f, 0.93f); s.from = 0.03f; s.loose = 0.1f; s.frizz = 0.02f; s.fly = 0.012f; s.stray = 0.5f; s.layers = 0.45f; s.strands = 16000; s.locks = L2(170, 5); s.wide = 45.f; *out = s;
        return true; }
    if (IS("buzz")) { s = style_short(); s.long_ = 0.6f; s.fade = 0.7f; s.lift = 0.75f; s.stiff = 9.f; s.high = 0.1f; s.wave = W2(0.f, 5.f); s.clump = W2(0.f, 0.1f); s.loose = 0.f; s.frizz =
        0.f; s.fly = 0.f; s.points = 6; s.layers = 0.3f; s.strands = 80000; *out = s; return true; }
    if (IS("crop")) { s = style_short(); s.long_ = 2.4f; s.fade = 0.4f; s.lift = 0.5f; s.stiff = 4.f; s.high = 0.5f; s.wave = W2(0.03f, 3.f); s.loose = 0.12f; s.frizz = 0.035f; s.fly = 0.012f;
        s.stray = 0.4f; s.spike = 0.8f; s.points = 10; s.strands = 80000; s.locks = L2(900, 6); *out = s; return true; }
    if (IS("short")) { s = style_short(); *out = s; return true; }
    if (IS("tousled")) { s = style_short(); s.long_ = 6.8f; s.fade = 0.32f; s.stand = 1.f; s.spike = 1.f; s.high = 1.3f; s.lift = 0.55f; s.stiff = 3.4f; s.wave = W2(0.3f, 6.f); s.clump =
        W2(0.78f, 0.6f); s.from = 0.12f; s.loose = 0.85f; s.untidy = 1.f; s.layers = 0.45f; s.frizz = 0.07f; s.fly = 0.05f; s.stray = 0.7f; s.locks = L2(430, 8); s.points = 16; *out = s; return
        true; }
    if (IS("swept")) { s = style_short(); s.long_ = 11.f; s.fade = 0.45f; s.part = 3.2f; s.comb = COMB(COMB_PART); s.back = 0.75f; s.stiff = 3.2f; s.high = 1.9f; s.lift = 0.55f; s.layers = 0.3f;
        s.points = 18; *out = s; return true; }
    if (IS("slick")) { s = style_short(); s.comb = COMB(COMB_BACK); s.long_ = 15.f; s.fade = 0.6f; s.high = 2.1f; s.stand = 0.45f; s.stiff = 2.2f; s.lift = 0.55f; s.cling = 0.3f; s.wave =
        W2(0.16f, 8.f); s.clump = W2(0.68f, 0.62f); s.loose = 0.3f; s.frizz = 0.03f; s.fly = 0.015f; s.stray = 0.5f; s.points = 22; *out = s; return true; }
    if (IS("curly")) { s = style_short(); s.spike = 0.f; s.long_ = 9.5f; s.fade = 0.75f; s.high = 3.0f; s.lift = 0.55f; s.stiff = 2.2f; s.cling = 0.f; s.wave = W2(0.f, 5.f); s.curl = W2(0.62f,
        2.6f); s.clump = W2(0.86f, 0.78f); s.band = 0.32f; s.from = 0.05f; s.loose = 0.7f; s.untidy = 1.f; s.frizz = 0.07f; s.fly = 0.07f; s.stray = 0.8f; s.strands = 70000; s.locks = L2(340, 12);
        s.points = 16; *out = s; return true; }
    if (IS("afro")) { s = style_short(); s.spike = 0.f; s.long_ = 8.f; s.fade = 0.85f; s.high = 7.f; s.lift = 1.f; s.stiff = 30.f; s.cling = 0.f; s.wave = W2(0.f, 5.f); s.curl = W2(0.28f,
        0.95f); s.clump = W2(0.45f, 0.5f); s.from = 0.f; s.loose = 0.5f; s.untidy = 1.f; s.frizz = 0.22f; s.fly = 0.05f; s.stray = 0.5f; s.layers = 0.2f; s.strands = 90000; s.locks = L2(2600, 3);
        s.points = 12; *out = s; return true; }
    if (IS("mohawk")) { s = style_short(); s.comb = COMB(COMB_UP); s.long_ = 11.f; s.fade = 1.f; s.high = 9.f; s.lift = 1.f; s.stiff = 40.f; s.cling = 0.f; s.wave = W2(0.05f, 6.f); s.clump =
        W2(0.7f, 0.6f); s.from = 0.2f; s.loose = 0.3f; s.strands = 26000; s.locks = L2(90, 8); s.points = 14; s.apart = 0.5f; *out = s; return true; }
    if (IS("ponytail")) { s = style_tail(); *out = s; return true; }
    if (IS("pigtails")) { s = style_tail(); s.comb = TIED(KNOT_TAILS); s.part = 0.f; s.long_ = 34.f; *out = s; return true; }
    if (IS("bun")) { s = style_tail(); s.comb = TIED(KNOT_BUN); s.long_ = 34.f; s.wave = W2(0.f, 5.f); s.loose = 0.1f; s.from = 0.2f; s.layers = 0.12f; s.fly = 0.03f; *out = s; return true; }
    if (IS("braid")) { s = style_tail(); s.comb = TIED(KNOT_BRAID); s.wave = W2(0.f, 5.f); s.long_ = 46.f; s.loose = 0.05f; s.clump = W2(0.2f, 0.4f); s.layers = 0.12f; s.points = 72; s.rope =
        1.55f; s.plait = 6.2f; *out = s; return true; }
    if (IS("braids")) { s = style_tail(); s.comb = TIED(KNOT_BRAIDS); s.wave = W2(0.f, 5.f); s.part = 0.f; s.long_ = 40.f; s.loose = 0.05f; s.clump = W2(0.2f, 0.4f); s.layers = 0.12f; s.points =
        72; s.rope = 1.15f; s.plait = 4.8f; *out = s; return true; }
    if (IS("dreads")) { s = style_long(); s.wisps = 0.f; s.comb = COMB(COMB_PART); s.part = 0.4f; s.back = 1.1f; s.long_ = 24.f; s.fade = 1.f; s.high = 1.1f; s.stiff = 2.4f; s.lift = 0.5f;
        s.cling = 0.1f; s.rope = 0.52f; s.apart = 2.0f; s.wave = W2(0.12f, 6.f); s.loose = 0.f; s.frizz = 0.10f; s.fly = 0.05f; s.stray = 0.35f; s.layers = 0.1f; s.strands = 110000; s.wide = 50.f;
        s.points = 30; *out = s; return true; }
    if (IS("cornrows")) { s = style_long(); s.wisps = 0.f; s.comb = COMB(COMB_ROWS); s.long_ = 34.f; s.fade = 1.f; s.high = 0.3f; s.stiff = 0.7f; s.lift = 0.1f; s.cling = 0.9f; s.rope = 0.40f;
        s.plait = 1.5f; s.wave = W2(0.f, 5.f); s.loose = 0.f; s.frizz = 0.02f; s.fly = 0.012f; s.stray = 0.3f; s.layers = 0.06f; s.strands = 110000; s.wide = 50.f; s.points = 64; *out = s; return
        true; }
    if (IS("brows")) { s = style_fur(); s.comb = COMB(COMB_BROW); s.long_ = 0.80f; s.stiff = 0.7f; s.lift = 0.12f; s.high = 0.05f; s.wave = W2(0.f, 5.f); s.clump = W2(0.02f, 0.06f); s.from =
        0.2f; s.loose = 0.f; s.frizz = 0.02f; s.fly = 0.16f; s.stray = 0.16f; s.layers = 0.6f; s.strands = 2100; s.wide = 29.f; s.locks = L2(80, 5); s.points = 8; s.apart = 0.22f; *out = s; return
        true; }
    if (IS("lashes")) { s = style_fur(); s.comb = COMB(COMB_LASH); s.long_ = 0.85f; s.stiff = 9.f; s.lift = 0.5f; s.high = 9.f; s.wave = W2(0.f, 5.f); s.clump = W2(0.74f, 0.3f); s.from = 0.20f;
        s.loose = 0.03f; s.frizz = 0.006f; s.fly = 0.f; s.layers = 0.40f; s.strands = 620; s.wide = 34.f; s.locks = L2(110, 2); s.points = 9; s.apart = 0.12f; *out = s; return true; }
    if (IS("beard")) { s = style_fur(); s.long_ = 4.f; s.stiff = 2.0f; s.lift = 0.34f; s.high = 1.2f; s.wave = W2(0.20f, 2.2f); s.clump = W2(0.5f, 0.55f); s.from = 0.15f; s.loose = 0.28f;
        s.frizz = 0.08f; s.fly = 0.05f; s.stray = 0.5f; s.layers = 0.45f; s.strands = 30000; s.wide = 46.f; s.locks = L2(260, 6); s.points = 16; s.apart = 0.6f; *out = s; return true; }
    if (IS("moustache") || IS("goatee")) { s = style_fur(); s.long_ = 2.f; s.strands = 5000; s.locks = L2(80, 6); s.points = 10; s.apart = 0.35f; s.wide = 50.f; *out = s; return true; }
    if (IS("stubble")) { s = style_fur(); s.long_ = 0.22f; s.lift = 0.7f; s.stiff = 9.f; s.high = 0.1f; s.wave = W2(0.f, 5.f); s.clump = W2(0.f, 0.f); s.loose = 0.f; s.frizz = 0.f; s.fly = 0.f;
        s.layers = 0.5f; s.strands = 16000; s.wide = 45.f; s.locks = L2(60, 6); s.points = 4; s.apart = 0.8f; *out = s; return true; }
    if (IS("fur") || IS("mane")) { s = style_fur(); *out = s; return true; }
    return false;
}
bool groom_usual(Mem *m, const char *kind, RGroomRecipe *out) {
    RGroomRecipe r = {.kind = recipe_words(kind), .mat = recipe_words(IS("fur") ? "Fur" : "Hair"), .look = groom_LOOK, .reach = 0.025, .seed = 1};
    if (!groom_style_of(kind, &r.style)) return false;
    struct { RSwing *p; size_t n, cap; } swing = {0};
    PUSH(m, swing, ((RSwing){.amount = 1.}));
    r.swing = swing.p;
    *out = r;
    return true;
}

float groom_gathered(const RStyle *s, int size, float u) {
    float from = s->from * (size == 0 ? 1.f : 0.6f), t = (u - from) / over(1.f - from, 0.05f), c = SPOT(s->clump.c, size) * ease(t * mix(1.5f, 1.1f, s->spike));
    // To a point at the end of it.
    return s->spike > 0.f && size == 1 ? mix(c, 0.97f, s->spike * ease((t - 0.35f) / 0.65f)) : c;
}
/// Where across a rope of hair a strand lies, in centimetres: `x` along it, `left` to its end; `turn` and `deep` its place in it, `third` which
/// of a plait's three it is of. `lumps`: smooth luck along the rope.
V2 groom_across(const RStyle *s, float x, float left, float turn, float deep, float third, V3 lumps) {
    if (s->plait <= 0.f) {
        float r = s->rope * (1.f + 0.16f * lumps.c[0]) * (0.62f + 0.38f * ease(left / (1.6f * s->rope))), a = turn + TAU_ * x / 5.f;
        return W2(r * deep * cosf(a) + 0.12f * s->rope * lumps.c[1], r * deep * sinf(a) + 0.12f * s->rope * lumps.c[2]);
    }
    // A tuft hangs out of the band at its foot, twice as long as it is wide.
    float tuft = 3.2f * s->rope, r = s->rope * (0.72f + 0.28f * ease(left / 14.f));
    float a = TAU_ * (x / s->plait + third / 3.f), woven = ease((left - tuft) / (0.8f * s->rope));
    float wide_ = 0.60f * r, thick = 0.42f * r;
    // Each third is as wide as it is seen, and lies the way it goes.
    float own = turn + TAU_ * x / 9.f, slim = 0.50f * r;
    float sx = wide_ * sinf(a) + slim * 1.08f * deep * cosf(own), sy = thick * sinf(2.f * a) + slim * 0.80f * deep * sinf(own);
    float bunch = r * (0.30f + 0.42f * ease((tuft - left) / tuft * 1.8f) - 0.30f * ease(1.f - left / (0.6f * tuft)));
    float bx = bunch * deep * cosf(turn), by = bunch * deep * sinf(turn);
    return W2(bx + (sx - bx) * woven, by + (sy - by) * woven);
}

static bool is_text(Text t, const char *word) { return recipe_is(t, word); }
RStyle groom_styled(const RGroomRecipe *r, float cm) {
    RStyle s = r->style;
    bool has[4];
    float by[4];
    for (int k = 0; k < 4; k++) { has[k] = r->metres.c[k].is; by[k] = (float)r->metres.c[k].v / cm; }
    if (has[0]) {
        float l = by[0];
        // Longer hair has more points to go by.
        s.points = between(place((double)((float)s.points * sqrtf(withinf(l / s.long_, 0.6f, 2.4f)))), 4, 96);
        s.long_ = l;
        if (!has[3] && s.cut < 50.f) s.cut = 99.f;
    }
    if (has[1]) s.high = by[1];
    if (has[2]) s.knot = by[2];
    if (has[3]) s.cut = -by[3];
    if (s.wave.c[1] > s.long_ && s.wave.c[0] > 0.f) s.wave.c[1] = mostf(s.long_, 1.f);
    if (s.cut < 50.f) {
        // Long enough to get there from the crown, and round.
        s.long_ = 22.f - s.cut;
        // A bob is cut at one line. What is only told where it ends is hair like any other: its locks end at many heights. Of the ready ones only
        // the bob is.
        bool there = false, blunt = is_text(r->kind, "bob");
        for (int i = 0; i < 22; i++) there |= is_text(r->kind, groom_HAIR[i]);
        for (int i = 0; i < 8; i++) there |= is_text(r->kind, groom_OTHER[i]);
        if (!there || blunt) s.layers = leastf(s.layers, 0.12f);
    }
    return s;
}

// ---- its colour
const char *const groom_WORDS[23][2] = {
    {"black", "#191511"}, {"dark brown", "#35261f"}, {"brown", "#553e2d"}, {"chestnut", "#5f3724"}, {"light brown", "#7c5f48"}, {"dark blonde", "#987653"},
    {"blonde", "#bd956b"}, {"light blonde", "#d0b38c"}, {"platinum", "#ddd0b6"}, {"strawberry", "#b3825b"}, {"ginger", "#a75c32"}, {"red", "#8f4224"},
    {"auburn", "#673323"}, {"dark grey", "#5b5855"}, {"grey", "#83807c"}, {"silver", "#b4b3b2"}, {"white", "#dedbd5"}, {"salt and pepper", "#625d58"},
    {"pink", "#c4788e"}, {"purple", "#5b3f78"}, {"blue", "#33538c"}, {"teal", "#2f7f8c"}, {"green", "#3f6b48"}
};
/// How many bytes the blank at `s` takes, 0 for none: as `trim` has it.
size_t groom_blank(const char *s, size_t n) {
    const unsigned char *u = (const unsigned char *)s;
    if (n && (u[0] == ' ' || (u[0] >= 9 && u[0] <= 13))) return 1;
    if (n > 1 && u[0] == 0xc2 && (u[1] == 0x85 || u[1] == 0xa0)) return 2;
    if (n < 3 || u[0] < 0xe1 || u[0] > 0xe3) return 0;
    unsigned c = (u[0] & 15u) << 12 | (u[1] & 63u) << 6 | (u[2] & 63u);
    return c == 0x1680 || (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f || c == 0x3000 ? 3 : 0;
}
/// The place of such a word among them, or 23.
static size_t word_of(const char *said) {
    char s[40];
    size_t n = 0, end = strlen(said);
    for (size_t k; (k = groom_blank(said, end)); end -= k) said += k;
    for (bool more = true; more;) {
        more = false;
        for (size_t k = 1; k <= 3 && k <= end; k++) if (groom_blank(said + end - k, k) == k) { end -= k; more = true; break; }
    }
    if (end > 32) return 23;
    for (size_t i = 0; i < end; i++) { char c = said[i]; s[n++] = c == '-' || c == '_' ? ' ' : (char)tolower((unsigned char)c); }
    s[n] = 0;
    for (char *at; (at = strstr(s, "blond "));) { memmove(at + 6, at + 5, strlen(at + 5) + 1); at[5] = 'e'; n++; if (n > 34) return 23; }
    for (char *at; (at = strstr(s, "gray"));) at[2] = 'e';
    if (n >= 5 && !strcmp(s + n - 5, "blond")) { s[n] = 'e'; s[n + 1] = 0; }
    for (size_t i = 0; i < 23; i++) if (!strcmp(groom_WORDS[i][0], s)) return i;
    return 23;
}
const char *groom_color(Mem *m, const char *said, const char **why) {
    size_t k = word_of(said);
    if (k < 23) return groom_WORDS[k][1];
    const char *all = groom_WORDS[0][0];
    for (size_t i = 1; i < 23; i++) all = rig_words(m, "%s, %s", all, groom_WORDS[i][0]);
    *why = rig_words(m, "a colour, \"#8a6b4f\", or a word for hair: %s", all);
    return NULL;
}
bool groom_mixed(const char *said, const char **color, float *share_) {
    if (word_of(said) != 17) return false;
    *color = "#332d29";
    *share_ = 0.45f;
    return true;
}
float groom_banded(const char *kind) {
    if (IS("wolf") || IS("boar")) return 0.8f;
    if (IS("rat") || IS("deer")) return 0.5f;
    if (IS("bear") || IS("dog") || IS("cat")) return 0.35f;
    return IS("lion") ? 0.25f : 0.f;
}

GroomTint groom_tinted(const RLook *l, uint32_t seed, uint32_t strand, uint32_t lock) {
    float v = l->vary * (0.75f * chance(seed, strand, 80) + 0.75f * chance(seed, lock, 81));
    return (GroomTint){.streak = l->streak.is && luck_of(seed, lock, 82) < l->streak.v.b,
        .gray = luck_of(seed, strand, 83) < l->gray ? roundf(mix(0.25f + 0.6f * luck_of(seed, strand, 84), 1.f, l->gray * l->gray) * 255.f) / 255.f : 0.f, .bright = expf(v)};
}
static float lum(V3 c) { return 0.2126f * c.c[0] + 0.7152f * c.c[1] + 0.0722f * c.c[2]; }
V3 groom_look_at(const RLook *l, const GroomTint *own, float u, V3 *glow) {
    V3 c = own->own.is ? own->own.v : l->color;
    if (l->banded > 0.f) {
        // Pale where it leaves the skin, dark in its outer third: of its own colour, whichever that is.
        float k = mix(1.f, mix(1.28f, 1.f, ease((u - 0.10f) / 0.40f)) * mix(1.f, 0.62f, ease((u - 0.58f) / 0.30f)), l->banded);
        c = lerp(mul(c, k), v3(1.1f * lum(c) * k, lum(c) * k, 0.88f * lum(c) * k), 0.35f * l->banded * (1.f - ease(u / 0.4f)));
    }
    if (l->root.is) c = lerp(l->root.v, c, ease((u - 0.04f) / 0.42f));
    if (l->tip.is) c = lerp(c, l->tip.v, ease((u - 0.30f) / 0.62f));
    if (own->tip.is) c = lerp(c, own->tip.v, ease((u - 0.15f) / 0.75f));
    if (l->streak.is && own->streak) c = lerp(c, l->streak.v.a, 0.25f + 0.75f * ease(u / 0.3f));
    if (own->gray > 0.f) c = lerp(c, GROOM_GRAY, own->gray);
    // Water fills the gaps light would come back through.
    float k = own->bright * (1.f - 0.55f * l->wet);
    *glow = v3(0.f, 0.f, 0.f);
    if (l->glow.is) *glow = mul(l->glow.v.a, l->glow.v.b * (own->streak || !l->streak.is ? ease((u - 0.15f) / 0.85f) : 0.12f * ease((u - 0.5f) / 0.5f)));
    for (int i = 0; i < 3; i++) c.c[i] = withinf(c.c[i] * k, 0.003f, 0.95f);
    return c;
}

// ---- all of a figure
RGroomRecipes groom_all_of(Mem *m, const RFigureRecipe *r, const HumanRecipe *human, GroomPaint paint) {
    RGroomRecipes all = {0};
    bool brows = false, lashes = false, stubble = false;
    for (size_t i = 0; i < r->grooms.n; i++) {
        const RGroomRecipe *g = &AT(r->grooms, i);
        brows |= is_text(g->kind, "brows"); lashes |= is_text(g->kind, "lashes"); stubble |= is_text(g->kind, "stubble");
        PUSH(m, all, *g);
    }
    bool headed = !human || human_has(human, "head");
    RGroomRecipe g;
    if (human && human->brows && headed) {
        if (human->bare_brow && !brows && groom_usual(m, "brows", &g)) { g.span = r->span; PUSH(m, all, g); }
        if (human->bare_lid && !lashes && groom_usual(m, "lashes", &g)) { g.span = r->span; PUSH(m, all, g); }
        // They are of the triangles its body was asked for.
        for (size_t i = 0; i < all.n; i++) {
            RGroomRecipe *x = &AT(all, i);
            if ((is_text(x->kind, "brows") || is_text(x->kind, "lashes")) && !x->tris.is) x->tris = (RU32Opt){true, whole_fringe(human->tris)};
        }
    }
    double much = r->hairs.is ? r->hairs.v.b : 0.;
    if (much > 0. && headed && !stubble && groom_usual(m, "stubble", &g)) {
        g.span = r->span;
        g.style.strands = (uint32_t)within((double)g.style.strands * (0.35 + 0.65 * much), 0., 4294967295.);
        g.style.long_ *= 0.6f + 0.6f * (float)much;
        PUSH(m, all, g);
    }
    // Where no colour was said it is the paint's; a brow's goes grey with the rest.
    bool has_own = false;
    V3 own = {0};
    for (size_t i = 0; i < all.n && !has_own; i++) if (AT(all, i).look.said && groom_scalp(&AT(all, i).style)) { has_own = true; own = AT(all, i).look.color; }
    float old = human ? leastf(human_old(human), 1.f) : 0.f;
#define PAINTED(name) (paint.tone && paint.tone(paint.of, name, &c))
#define TO_V3(x) v3((float)(x).c[0], (float)(x).c[1], (float)(x).c[2])
    for (size_t i = 0; i < all.n; i++) {
        RGroomRecipe *x = &AT(all, i);
        if (x->look.said || is_text(x->kind, "lashes")) continue;
        // Fur on a collar is of the collar's colour.
        D3 c;
        V3 hair = {0};
        bool has = true;
        const char *mat = rig_words(m, "%.*s", (int)x->mat.n, x->mat.p), *on = x->on.is ? rig_words(m, "%.*s", (int)x->on.v.n, x->on.v.p) : "Hair";
        if (PAINTED(mat) || PAINTED(on)) hair = TO_V3(c);
        else if (!x->on.is && has_own) hair = own;
        else has = false;
        if (is_text(x->kind, "brows")) {
            // A little darker than fair hair.
            if (r->hairs.is && r->hairs.v.a.is) { hair = TO_V3(r->hairs.v.a.v); has = true; }
            else if (has) hair = mul(hair, 1.f - 0.5f * ease(lum(hair) / 0.3f) * (1.f - 0.8f * old));
        }
        if (has) x->look.color = hair;
    }
    return all;
}
