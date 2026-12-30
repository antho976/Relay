// src/tex/words.rs in C, but for what falls (fabric.c): one word for a stuff wherever it is said.
#include "mats/ready.h"
#include "stuff/stuff.h"

int grain_number(const char *name);         // of stuff/grain.h

/// A word, the ready material that is painted for it (none: a metal of its own, `mats_sound`), its kind (cloth: its weave), its colour and roughness when none is said.
static const struct { const char *name, *of, *kind, *color; double rough; } PAINTS[] = {
    {"linen", "cloth", "plain", "#b9ab8c", 0.90}, {"cotton", "cloth", "cotton", "#cdc5b4", 0.90}, {"wool", "cloth", "wool", "#6b6255", 0.95}, {"felt", "cloth", "felt", "#5d594f", 0.97},
    {"velvet", "cloth", "velvet", "#561d2a", 0.92}, {"denim", "cloth", "denim", "#3b4d69", 0.89}, {"canvas", "cloth", "canvas", "#a3967a", 0.92}, {"twill", "cloth", "twill", "#5d6147", 0.89},
    {"knit", "cloth", "knit", "#7b6b58", 0.95}, {"fabric", "cloth", "plain", "#8a8478", 0.90}, {"suede", "leather", "", "#7b5b41", 0.93}, {"hide", "leather", "", "#5b3a26", 0.62},
    {"chrome", "", "", "#c8cacc", 0.07}, {"silver", "", "", "#efebe1", 0.20}, {"aluminium", "", "", "#dcdee0", 0.34}, {"aluminum", "", "", "#dcdee0", 0.34},
    {"titanium", "", "", "#bab3a9", 0.36}, {"tin", "", "", "#cfccc5", 0.40}, {"lead", "", "", "#8b8f93", 0.56}, {"gunmetal", "steel", "black", "#3a3d42", 0.36}, {"metal", "steel", "plate", "", -1.},
    {"brushed", "steel", "brushed", "", -1.}, {"machined", "steel", "brushed", "", -1.}, {"polished", "steel", "polished", "", -1.}, {"forged", "iron", "", "", -1.}, {"cast", "iron", "", "", -1.}, {"tarnish", "steel", "polished", "#a39c8c", 0.45}, {"verdigris", "copper", "", "", -1.},
    {"finewood", "wood", "walnut", "", -1.}, {"weathered", "wood", "weathered", "", -1.}, {"endgrain", "wood", "oak", "", -1.}, {"shingle", "wood", "weathered", "", -1.}, {"planks", "wood", "oak", "", -1.},
    {"terracotta", "clay", "", "#a85a38", -1.}, {"glaze", "ceramic", "", "", -1.}, {"tile", "ceramic", "", "", -1.},
    {"sprayed", "paint", "", "", -1.}, {"dirt", "earth", "", "", -1.}, {"soil", "earth", "", "", -1.}, {"rock", "crag", "", "", -1.}, {"gravel", "scree", "", "", -1.},
    {"pvc", "vinyl", "", "", -1.}, {"patent", "vinyl", "", "", -1.}, {"lycra", "spandex", "", "", -1.}, {"wetsuit", "neoprene", "", "", -1.},
};
enum { N_PAINTS = sizeof PAINTS / sizeof *PAINTS };

/// In small letters: only what then is one of our words counts, so of all that is no ASCII the sign for kelvin alone, which is a k.
Text mats_low(Mem *m, Text t) {
    size_t cap = 0, n = 0;
    char *to = mem_grow(m, NULL, &cap, t.n + 1, 1);
    for (size_t i = 0; i < t.n; i++) {
        char c = t.p[i];
        if (t.n - i >= 3 && !memcmp(t.p + i, "\xe2\x84\xaa", 3)) { c = 'k'; i += 2; }
        to[n++] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
    }
    to[n] = 0;
    return (Text){to, n};
}

bool mats_paint(Mem *m, Text name, const MatsLook *l, RLayers *out) {
    Text low = mats_low(m, name);
    if (mats_made(m, low, l, out)) return true;
    size_t i = 0, from = out->n;
    while (i < N_PAINTS && !recipe_is(low, PAINTS[i].name)) i++;
    if (i == N_PAINTS) {
        // Words of `stuff_names` whose paint is no more than they are.
        RStuff s;
        if (!stuff_like(low, &s)) return false;
        D3 color = l->color.is ? l->color.v : s.color.is ? s.color.v : d3(0.8, 0.8, 0.8);
        ADD(*out, .color = ONE(color), .rough = MAYBE(NUM(l->rough.is ? l->rough.v : OR(s.rough, 0.5))), .metal = MAYBE(NUM(OR(s.metal, 0.))), .glow = s.glow.is ? ONE(s.glow.v) : NULL, .like = {true, low});
        return true;
    }
    MatsLook own = *l;
    Text of = recipe_words(PAINTS[i].of);
    if (PAINTS[i].kind[0]) { if (recipe_is(of, "cloth")) own.weave = recipe_words(PAINTS[i].kind); else own.kind = (RTextOpt){true, recipe_words(PAINTS[i].kind)}; }
    if (!own.color.is && PAINTS[i].color[0]) own.color = (RD3Opt){true, made_hex(PAINTS[i].color)};
    if (!own.rough.is && PAINTS[i].rough >= 0.) own.rough = (RRealOpt){true, PAINTS[i].rough};
    if (!own.rust.is && recipe_is(low, "verdigris")) own.rust = (RRealOpt){true, 1.};
    if (!of.n ? !mats_sound(m, &own, low, out) : !mats_made(m, of, &own, out)) return false;
    if (recipe_is(low, "suede") || recipe_is(low, "cast")) for (size_t k = from; k < out->n; k++) if (AT(*out, k).grain.is) { AT(*out, k).grain.v.a = (uint8_t)grain_number(low.p); break; }
    if (recipe_is(low, "velvet") && out->n > from) AT(*out, from).like = (RTextOpt){true, low};
    return true;
}

bool mats_stuff(Mem *m, Text name, RStuff *out) {
    Text low = mats_low(m, name);
    if (stuff_like(low, out)) return true;
    MatsLook l = mats_usual();
    l.wear = l.dirt = l.age = 0.;
    RMat mat = {0};
    return mats_paint(m, low, &l, &mat.layers) && stuff_plainly((Text){"", 0}, &mat, out);
}

int mats_tile(Mem *m, Text name) {
    size_t cap = 0;
    char *own = mem_grow(m, NULL, &cap, name.n + 1, 1);
    copy(own, name.p, name.n);
    own[name.n] = 0;
    int n = memchr(own, 0, name.n) ? -1 : grain_number(own);
    if (n >= 0) return n;
    MatsLook l = mats_usual();
    RLayers of = {0};
    if (!mats_paint(m, name, &l, &of)) return -1;
    for (size_t i = 0; i < of.n; i++) if (of.p[i].grain.is) return of.p[i].grain.v.a;
    return 0;
}

static void once(Mem *m, RTexts *all, const char *word) {
    for (size_t i = 0; i < all->n; i++) if (recipe_is(all->p[i], word)) return;
    PUSH(m, *all, recipe_words(word));
}
RTexts mats_all(Mem *m) {
    static const char *const TREE[5] = {"oak", "pine", "walnut", "ash", "mahogany"};
    RTexts all = {0};
    for (int i = 0; i < MATS_NAMES; i++) once(m, &all, mats_names[i]);
    for (int i = 0; i < 5; i++) once(m, &all, TREE[i]);
    for (int i = 0; i < N_PAINTS; i++) once(m, &all, PAINTS[i].name);
    for (int i = 0; i < STUFF_KINDS; i++) once(m, &all, stuff_names[i]);
    return all;
}

/// A colour of six letters after a #.
static bool six(Mem *m, Text t, D3 *out) {
    if (t.n > 7) return false;
    size_t cap = 0;
    char *w = mem_grow(m, NULL, &cap, t.n + 1, 1);
    w[0] = '#';
    copy(w + 1, t.p, t.n);
    return made_hex_of((Text){w, t.n + 1}, out);
}
bool mats_named(Mem *m, Text name, const RTextMats *told, RLayers *out) {
    RTexts p = {0};
    for (size_t i = 0, from = 0; i <= name.n; i++) if (i == name.n || name.p[i] == '_') { PUSH(m, p, (Text){name.p + from, i - from}); from = i + 1; }
    D3 color, first;
    if (p.n < 2 || AT(p, p.n - 1).n != 6 || !six(m, AT(p, p.n - 1), &color)) return false;
    if (recipe_is(AT(p, p.n - 2), "laced")) {
        // All before `_laced_`; the first of that name.
        Text whose = {name.p, p.n > 2 ? name.n - 13 : 0};
        for (size_t i = 0; i < told->n; i++) if (told->p[i].a.n == whose.n && (!whose.n || !memcmp(told->p[i].a.p, whose.p, whose.n))) {
            join(m, out, told->p[i].b.layers);
            mats_lace(m, color, false, out);
            return true;
        }
        return false;
    }
    MatsLook l = mats_usual();
    if (p.n == 2 && recipe_is(p.p[0], "Braid")) {
        l.color = (RD3Opt){true, color};
        if (!mats_paint(m, T("twill"), &l, out)) return false;
        mats_lace(m, color, true, out);
        return true;
    }
    l.wear = 0.12;
    l.dirt = 0.06;
    if (p.n == 2) { l.color = (RD3Opt){true, color}; return mats_paint(m, p.p[0], &l, out); }
    if (p.n != 3 || !six(m, p.p[1], &first)) return false;
    l.color = (RD3Opt){true, first};
    if (!mats_paint(m, p.p[0], &l, out)) return false;
    mats_lace(m, color, false, out);
    return true;
}

/// How many bytes of white space (as Unicode has it) there are at the front, or at the end; 0 for none.
static size_t white(Text t, bool end) {
    static const char *const WIDE[] = {"\xc2\x85", "\xc2\xa0", "\xe1\x9a\x80", "\xe2\x80\xa8", "\xe2\x80\xa9", "\xe2\x80\xaf", "\xe2\x81\x9f", "\xe3\x80\x80"};
    if (!t.n) return 0;
    char c = t.p[end ? t.n - 1 : 0];
    if (c == ' ' || (c >= 9 && c <= 13)) return 1;
    for (size_t i = 0; i < sizeof WIDE / sizeof *WIDE; i++) { size_t n = strlen(WIDE[i]); if (t.n >= n && !memcmp(end ? t.p + t.n - n : t.p, WIDE[i], n)) return n; }
    const char *p = end && t.n >= 3 ? t.p + t.n - 3 : t.p;
    return t.n >= 3 && !memcmp(p, "\xe2\x80", 2) && (uint8_t)p[2] >= 0x80 && (uint8_t)p[2] <= 0x8a ? 3 : 0;
}
RTextOpt mats_dyed(Mem *m, Text s) {
    static const char *const DYES[][2] = {{"red", "8e2622"}, {"scarlet", "a32a20"}, {"crimson", "7a1a26"}, {"blue", "2c4468"}, {"navy", "1d2638"}, {"green", "3b4f33"}, {"black", "1b1a1c"}, {"white", "d3ccbb"}, {"ivory", "cbbf9f"}, {"cream", "cbbf9f"},
        {"buff", "b0935f"}, {"yellow", "b88f35"}, {"orange", "a4602c"}, {"grey", "6c6b68"}, {"gray", "6c6b68"}, {"brown", "56402c"}, {"purple", "4d2c50"}, {"pink", "b4797c"}, {"gold", "a88a4e"}, {"silver", "a9aaab"}, {"brass", "a4884f"}};
    for (size_t n; (n = white(s, false));) { s.p += n; s.n -= n; }
    for (size_t n; (n = white(s, true));) s.n -= n;
    Text low = mats_low(m, s);
    D3 any;
    if (low.n == 7 && made_hex_of(low, &any)) return (RTextOpt){true, {low.p + 1, 6}};
    for (size_t i = 0; i < sizeof DYES / sizeof *DYES; i++) if (recipe_is(low, DYES[i][0])) return (RTextOpt){true, recipe_words(DYES[i][1])};
    return (RTextOpt){0};
}

RTextMats mats_stock(Mem *m) {
    static const char *const OF[6][3] = {{"CreamThread", NULL, "#cbb98f"}, {"BlackRubber", "rubber", "#1b1b1c"}, {"BlackCloth", "cotton", "#1a1a1c"}, {"BlackLeather", "leather", "#1c1816"}, {"Steel", "steel", "#b4b6b8"}, {"Brass", "brass", "#d8b872"}};
    RTextMats all = {0};
    for (int i = 0; i < 6; i++) {
        MatsLook l = mats_usual();
        l.color = (RD3Opt){true, made_hex(OF[i][2])};
        RTextMat one = {.a = recipe_words(OF[i][0])};
        if (OF[i][1]) mats_paint(m, recipe_words(OF[i][1]), &l, &one.b.layers);
        else ADD(one.b.layers, .color = ONE(l.color.v), .rough = MAYBE(NUM(0.85)), .metal = MAYBE(NUM(0.)), .grain = {true, {0, 1.}});
        PUSH(m, all, one);
    }
    return all;
}
