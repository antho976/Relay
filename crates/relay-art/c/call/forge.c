// `forge.*` in a recipe: src/star_forge.rs, swords, what they hang in and the fittings that hold things together, and
// src/star_horned.rs, blades, ornaments, wings and carving. What forge.vehicle is, room.c has.
#include "call/forged.h"

Val forged_kit(Star *s, RForgedThing what) {
    if (BAD) return WRONG_;
    Mem *m = store(s)->m; CallKit k = {0}; const char *hangs = forge_hangs(&what); ForgeMats mats = forge_mats(m, &what);
    for (size_t i = 0; i < mats.n; i++) ADD(k.parts, (CallPart){recipe_words(mats.p[i].name), solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_FORGED, .forged = {what, mats.p[i].part}})})});
    if (hangs) k.plumb = (RTextOpt){true, recipe_words(hangs)};
    return call_kit(s, k);
}
double forged_within(Bound *b, const char *n, double usual, double lo, double hi) {
    double v = real(b, n, usual);
    if (!among(v, lo, hi)) star_fail(b->s, "%s is from %g to %g, not %g", call_what(b, n), lo, hi, v);
    return v;
}
Text forged_word(Bound *b, const char *n, Text usual, const char *const *all, size_t many) {
    Star *s = b->s; Text v = usual; bound_text(s, b, n, &v);
    if (BAD) return v;
    for (size_t i = 0; i < many; i++) if (recipe_is(v, all[i])) return v;
    const char *near = star_nearest(s, v, all, many); Text list = call_listed(s, all, many);
    if (near) star_fail(s, "%s is one of %t, not %q; did you mean %q?", call_what(b, n), list, v, recipe_words(near)); else star_fail(s, "%s is one of %t, not %q", call_what(b, n), list, v);
    return v;
}
const RForgedThing *forged_in(Val v, uint32_t kind) {
    const CallKit *k = held(v, &call_KIT);
    for (size_t i = 0; k && i < k->parts.n; i++) { const RForged *f = forge_of(&k->parts.p[i].shape); if (f && f->what.is == kind) return &f->what; }
    return NULL;
}
/// Degrees: what is only said to be open is not said how far.
static double opened(Bound *b, double hi) {
    if (got(b, "open").kind == V_BOOL) star_fail(b->s, "%s is how many degrees, 0 to %g, not %v; 60 stands well open", call_what(b, "open"), hi, got(b, "open"));
    return forged_within(b, "open", 0., 0., hi);
}
#define WITHIN(n, usual, lo, hi) forged_within(&b, n, usual, lo, hi)
#define WORD(n, usual, list) forged_word(&b, n, recipe_words(usual), list, COUNT(list))
#define ONE(n, usual, ...) forged_word(&b, n, recipe_words(usual), (const char *const[]){__VA_ARGS__}, COUNT(((const char *const[]){__VA_ARGS__})))
#define WHAT(n) call_what(&b, n)
/// As a call gives its thing back, once nothing it was given is wrong.
#define KIT(kind, field, ...) (BAD ? WRONG_ : forged_kit(s, (RForgedThing){.is = kind, .field = __VA_ARGS__}))
#define IS(text, word) recipe_is(text, word)
#define FOR_WORDS(n, ...) for (const char *const w_[] = {__VA_ARGS__}, *const *at_ = w_, *n = *at_; at_ < w_ + COUNT(w_); at_++, n = at_ < w_ + COUNT(w_) ? *at_ : NULL)

static const char *const FONTS[] = {"serif", "sans", "runes"}, *const HEADS[] = {"dome", "rose", "square", "slot", "hex", "flat", "beaten"};
static const char *const GEMS[] = {"oval", "round", "drop", "kite", "none"};
static uint32_t to_whole(double x) { return x >= 4294967295. ? UINT32_MAX : x > 0. ? (uint32_t)x : 0; }

/// Without the spaces round it.
static size_t space_at(Text t, size_t i) {
    static const uint8_t ALL[][3] = {{0xC2, 0x85}, {0xC2, 0xA0}, {0xE1, 0x9A, 0x80}, {0xE2, 0x80, 0xA8}, {0xE2, 0x80, 0xA9}, {0xE2, 0x80, 0xAF}, {0xE2, 0x81, 0x9F}, {0xE3, 0x80, 0x80}};
    const uint8_t *p = (const uint8_t *)t.p + i; size_t left = t.n - i;
    if (left && (*p == ' ' || (*p >= 9 && *p <= 13))) return 1;
    for (size_t k = 0; k < COUNT(ALL); k++) { size_t n = ALL[k][2] ? 3 : 2; if (left >= n && !memcmp(p, ALL[k], n)) return n; }
    return left >= 3 && p[0] == 0xE2 && p[1] == 0x80 && p[2] >= 0x80 && p[2] <= 0x8A ? 3 : 0;
}
Text forged_bare(Text t) {
    for (size_t n; t.n && (n = space_at(t, 0));) { t.p += n; t.n -= n; }
    for (bool more = true; more && t.n;) { more = false; for (size_t k = 1; k <= 3 && k <= t.n && !more; k++) if (space_at(t, t.n - k) == k) { t.n -= k; more = true; } }
    return t;
}
static size_t letters(Text t) { size_t n = 0; for (size_t i = 0; i < t.n; i++) n += ((uint8_t)t.p[i] & 0xC0) != 0x80; return n; }
/// Whether the letters are in the font: what is wrong with them is said of this option.
static void tried(Bound *b, const char *n, Text t, Text font) {
    Star *s = b->s; CallRegions r = {0}; const CallHelp *h = store(s)->help;
    if (BAD) return;
    if (!h->text) { call_later(s, b->fname); return; }
    if (!h->text(s, t, 0.01, font, 1., 0.5, 0.11, &r)) star_fail_in(s, "%s: ", call_what(b, n));
}
static Text named(Bound *b, Text *font) {
    Star *s = b->s; Text name = text(b, "name", "");
    *font = forged_word(b, "font", T("sans"), FONTS, COUNT(FONTS));
    if (letters(name) > 40) star_fail(s, "%s is at most 40 letters", call_what(b, "name"));
    if (forged_bare(name).n) tried(b, "name", name, *font);
    return name;
}
/// A scale: `scale=(from, to, every)`, `minor` strokes between two numbers, where it `reads`, `sweep` degrees.
static bool scaled(Bound *b, bool has_usual, RScale *out) {
    Star *s = b->s; D3 v = d3(0., 100., 10.); Val of = got(b, "scale");
    if (given(of)) v = vec3(s, of, call_what(b, "scale")); else if (!has_usual) return false;
    double from = v.c[0], to = v.c[1], every = v.c[2];
    if (BAD) return false;
    if (!(every > 0. && to > from && isfinite(from) && isfinite(to))) { star_fail(s, "%s is (from, to, every): 0 to 100, a number every 10 is (0, 100, 10); not (%g, %g, %g)", call_what(b, "scale"), from, to, every); return false; }
    uint32_t minor = to_whole(forged_within(b, "minor", 5., 1., 20.)); double strokes = (to - from) / every * (double)minor;
    if (strokes > 400.) star_fail(s, "%s makes %g strokes, more than 400 cannot be told apart: a larger step", call_what(b, "scale"), round(strokes));
    double reads = real(b, "reads", from + (to - from) * 0.35);
    if (!among(reads, from, to)) star_fail(s, "%s is on its scale, %g to %g, not %g", call_what(b, "reads"), from, to, reads);
    double sweep = forged_within(b, "sweep", 270., 40., 340.);
    *out = (RScale){from, to, every, minor, reads, sweep};
    return true;
}

// ---- what something is fastened to
static RShape as_one(Star *s, RShapes of, const Xf *xf) {
    ROpCopies c = {.of = of}; Xf none = xf_none();
    for (size_t i = 0; i < of.n; i++) ADD(c.at, (RU32Xf){(uint32_t)i, xf ? xf[i] : none});
    return solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_COPIES, .copies = c})});
}
static RShape kit_as_one(Star *s, const CallKit *k) { RShapes of = {0}; for (size_t i = 0; i < k->parts.n; i++) ADD(of, k->parts.p[i].shape); return as_one(s, of, NULL); }
/// A solid, a kit, or an asset as far as it is made.
static RShape stuff(Star *s, Val v, const char *what) {
    const CallKit *k = held(v, &call_KIT);
    if (k) return kit_as_one(s, k);
    if (!held(v, &call_ASSET)) return call_shape(s, v, what);
    const RAssetRecipe *a = call_asset(s, v); RShapes of = {0};
    if (!a || BAD) return (RShape){0};
    if (!a->parts.n) { star_fail(s, "%s: there is nothing in %t yet: add what holds it first", what, a->name); return (RShape){0}; }
    Xf *at = star_room(s, a->parts.n * sizeof *at);
    for (size_t i = 0; i < a->parts.n; i++) { ADD(of, a->parts.p[i].shape); at[i] = a->parts.p[i].xf; }
    return as_one(s, of, at);
}
static Val tied(Star *s, RLine what, RShape on) {
    const char *names[4]; const size_t n = tie_names(&what, names); CallKit k = {0};
    for (uint8_t i = 0; i < n; i++) if (names[i]) ADD(k.parts, (CallPart){recipe_words(names[i]), solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_TIED, .tied = {what, on, i}})})});
    return call_kit(s, k);
}

// ---- swords and what they hang in
static const struct { const char *name, *also[2]; RSword of; } SWORDS[] = {
    #define SWORD_OF(l, w, t, sec, ta, p, f, c, g, a, le, gr, wr, po, k) {l, w, t, {sec, sizeof(sec) - 1}, ta, p, f, c, 0.0042, {g, sizeof(g) - 1}, a, le, gr, {wr, sizeof(wr) - 1}, {po, sizeof(po) - 1}, k}
    {"arming", {"sword", "knight"}, SWORD_OF(0.78, 0.052, 0.0056, "fuller", 0.62, 0.085, 0.62, 0., "cross", 0.185, 0.008, 0.098, "leather", "wheel", 0.0265)},
    {"longsword", {"bastard", NULL}, SWORD_OF(0.92, 0.05, 0.0062, "diamond", 0.52, 0.10, 0., 0., "flared", 0.225, 0.012, 0.205, "wire", "pear", 0.022)},
    {"greatsword", {"zweihander", "claymore"}, SWORD_OF(1.18, 0.056, 0.0068, "fuller", 0.62, 0.11, 0.34, 0., "ring", 0.33, 0.02, 0.33, "leather", "pear", 0.026)},
    {"falchion", {"cleaver", NULL}, SWORD_OF(0.70, 0.058, 0.0054, "single", 1.22, 0.13, 0.7, 0.03, "cross", 0.165, 0.01, 0.10, "leather", "wheel", 0.025)},
    {"sabre", {"saber", "cutlass"}, SWORD_OF(0.82, 0.034, 0.0064, "single", 0.8, 0.13, 0.78, 0.085, "flared", 0.14, 0.004, 0.11, "wire", "cap", 0.02)},
    {"rapier", {"smallsword", NULL}, SWORD_OF(1.02, 0.023, 0.0056, "diamond", 0.42, 0.07, 0., 0., "ring", 0.21, 0.004, 0.088, "wire", "ball", 0.0205)},
    {"dagger", {"knife", "dirk"}, SWORD_OF(0.30, 0.034, 0.0062, "hollow", 0.5, 0.06, 0., 0., "cross", 0.105, 0.006, 0.092, "wire", "disc", 0.021)},
    {"seax", {"machete", NULL}, SWORD_OF(0.42, 0.040, 0.0052, "single", 0.98, 0.10, 0.5, 0., "none", 0.05, 0., 0.11, "wood", "cap", 0.017)}};
static const RSword *sword_kind(Text name) {
    for (size_t i = 0; i < COUNT(SWORDS); i++) if (IS(name, SWORDS[i].name) || (SWORDS[i].also[0] && IS(name, SWORDS[i].also[0])) || (SWORDS[i].also[1] && IS(name, SWORDS[i].also[1]))) return &SWORDS[i].of;
    return NULL;
}
static Text sword_kinds(Star *s) { const char *all[COUNT(SWORDS)]; for (size_t i = 0; i < COUNT(SWORDS); i++) all[i] = SWORDS[i].name; return call_listed(s, all, COUNT(SWORDS)); }

CALL(forge_sword) {
    UNUSED_;
    static const char *const SECTIONS[] = {"diamond", "fuller", "hollow", "lens", "single"}, *const GUARDS[] = {"cross", "flared", "ring", "disc", "none"}, *const WRAPS[] = {"wire", "leather", "cord", "wood"}, *const POMMELS[] = {"wheel", "pear", "ball", "disc", "lobed", "cap"};
    OPTIONS(b, "sword", 0, "kind", "long", "wide", "thick", "section", "taper", "point", "fuller", "curve", "ground", "guard", "across", "lean", "grip", "wrap", "pommel", "knob");
    Text name = text(&b, "kind", "arming"); const RSword *kind = sword_kind(name);
    if (BAD) return WRONG_;
    if (!kind) {
        const char *all[3 * COUNT(SWORDS)]; size_t n = 0;
        for (size_t i = 0; i < COUNT(SWORDS); i++) { all[n++] = SWORDS[i].name; for (int k = 0; k < 2; k++) if (SWORDS[i].also[k]) all[n++] = SWORDS[i].also[k]; }
        const char *near = star_nearest(s, name, all, n);
        if (near) STOP("no kind of sword named %q; did you mean %q?. Kinds: %t", name, recipe_words(near), sword_kinds(s));
        STOP("no kind of sword named %q. Kinds: %t", name, sword_kinds(s));
    }
    RSword o = *kind;
    const struct { const char *n; double *to, lo, hi; } NUMS[] = {{"long", &o.long_, 0.08, 2.}, {"wide", &o.wide, 0.008, 0.2}, {"thick", &o.thick, 0.001, 0.02}, {"taper", &o.taper, 0.1, 2.}, {"point", &o.point, 0.01, 0.5}, {"fuller", &o.fuller, 0., 0.95},
        {"curve", &o.curve, -0.4, 0.4}, {"ground", &o.ground, 0.0005, 0.04}, {"across", &o.across, 0.02, 0.6}, {"lean", &o.lean, -0.08, 0.08}, {"grip", &o.grip, 0.05, 0.6}, {"knob", &o.knob, 0.008, 0.08}};
    for (size_t i = 0; i < COUNT(NUMS); i++) *NUMS[i].to = WITHIN(NUMS[i].n, *NUMS[i].to, NUMS[i].lo, NUMS[i].hi);
    o.section = forged_word(&b, "section", o.section, SECTIONS, COUNT(SECTIONS));
    if (IS(o.section, "fuller") && o.fuller == 0. && !has(&b, "fuller")) o.fuller = 0.6;
    if (o.fuller > 0. && has(&b, "fuller") && !IS(o.section, "fuller") && !IS(o.section, "single")) {
        if (has(&b, "section")) star_fail(s, "%s is cut into a blade of section \"fuller\" or \"single\", not %q", WHAT("fuller"), o.section);
        o.section = T("fuller");
    }
    o.guard = forged_word(&b, "guard", o.guard, GUARDS, COUNT(GUARDS));
    o.wrap = forged_word(&b, "wrap", o.wrap, WRAPS, COUNT(WRAPS));
    o.pommel = forged_word(&b, "pommel", o.pommel, POMMELS, COUNT(POMMELS));
    if (o.point > o.long_ * 0.6) star_fail(s, "%s is how much of the blade is its point, %g of %g metres is too much", WHAT("point"), o.point, o.long_);
    return KIT(FORGED_THING_SWORD, sword, NEW(RSword, o));
}
CALL(forge_scabbard) {
    UNUSED_;
    OPTIONS(b, "scabbard", 1, "sword", "hang", "tilt", "belt", "drop", "holds");
    Val v = got(&b, "sword"); const RSword *sword = NULL; RScabbard c = {0};
    if (!given(v)) STOP("scabbard() is made to a sword: scabbard(forge.sword(\"arming\"))");
    if (is_text(v)) { sword = sword_kind(said(v)); if (!sword) STOP("no kind of sword named %q. Kinds: %t", said(v), sword_kinds(s)); }
    else { const RForgedThing *t = forged_in(v, FORGED_THING_SWORD); if (!t) STOP("%s is a forge.sword(..) or the name of a kind, not %v", WHAT("sword"), v); sword = t->sword; }
    c.sword = *sword;
    c.hang = ONE("hang", "hanger", "hanger", "frog", "none");
    c.tilt = WITHIN("tilt", IS(c.hang, "hanger") ? 40. : 22., -80., 80.);
    c.belt = WITHIN("belt", 0.045, 0.01, 0.2);
    c.drop = WITHIN("drop", 0.075, 0., 0.5);
    c.holds = flag(&b, "holds", true);
    return KIT(FORGED_THING_SCABBARD, scabbard, NEW(RScabbard, c));
}

// ---- what hangs from a belt
CALL(forge_pouch) {
    UNUSED_;
    OPTIONS(b, "pouch", 0, "wide", "tall", "deep", "shut", "belt");
    RCarryPouch o = {0};
    o.wide = WITHIN("wide", 0.13, 0.03, 0.6);
    o.tall = WITHIN("tall", o.wide * 1.05, 0.03, 0.6);
    o.deep = WITHIN("deep", o.wide * 0.38, 0.008, 0.3);
    o.shut = ONE("shut", "buckle", "buckle", "button", "none");
    o.belt = WITHIN("belt", 0.045, 0.01, 0.2);
    return KIT(FORGED_THING_CARRY, carry, {.is = CARRY_POUCH, .pouch = o});
}
CALL(forge_flask) {
    UNUSED_;
    OPTIONS(b, "flask", 0, "r", "tall", "belt");
    RCarryFlask o = {0};
    o.r = WITHIN("r", 0.052, 0.015, 0.3);
    o.tall = WITHIN("tall", o.r * 3.1, o.r * 1.5, o.r * 8.);
    o.belt = WITHIN("belt", 0.045, 0.01, 0.2);
    return KIT(FORGED_THING_CARRY, carry, {.is = CARRY_FLASK, .flask = o});
}
CALL(forge_quiver) {
    UNUSED_;
    OPTIONS(b, "quiver", 0, "arrows", "long", "r", "tilt", "belt", "seed");
    RCarryQuiver o = {0};
    o.arrows = count(&b, "arrows", 12, 0);
    if (o.arrows > 60) star_fail(s, "%s is at most 60, not %i", WHAT("arrows"), (int64_t)o.arrows);
    o.long_ = WITHIN("long", 0.56, 0.2, 1.2);
    o.r = WITHIN("r", 0.055, 0.02, 0.2);
    o.tilt = WITHIN("tilt", 24., -80., 80.);
    o.belt = WITHIN("belt", 0.045, 0.01, 0.2);
    o.seed = count(&b, "seed", 1, 0);
    return KIT(FORGED_THING_CARRY, carry, {.is = CARRY_QUIVER, .quiver = o});
}

// ---- boards
CALL(forge_boards) {
    UNUSED_;
    OPTIONS(b, "boards", 1, "size", "thick", "many", "along", "gap", "battens", "worn", "broken", "head", "seed", "crooked");
    RWoodBoards o = {0}; D2 size = vec2(s, got(&b, "size"), WHAT("size"));
    if (BAD) return WRONG_;
    o.wide = size.c[0]; o.tall = size.c[1];
    if (!among(o.wide, 0.02, 12.) || !among(o.tall, 0.02, 12.)) star_fail(s, "%s is (wide, tall) in metres, each from 0.02 to 12, not (%g, %g)", WHAT("size"), o.wide, o.tall);
    o.upright = IS(ONE("along", "x", "x", "z"), "z");
    const double crooked = o.crooked = WITHIN("crooked", 0., 0., 1.);
    double across = o.upright ? o.wide : o.tall; uint32_t usual = to_whole(round(across / (crooked > 0. ? 0.24 : 0.13)));
    o.many = count(&b, "many", usual ? usual : 1, 1);
    o.battens = count(&b, "battens", 0, 0);
    if ((uint64_t)o.many + o.battens > 120) star_fail(s, "%s and battens are at most %i boards together, not %i", WHAT("many"), (int64_t)120, (int64_t)(uint32_t)(o.many + o.battens));
    if (BAD) return WRONG_;
    if (crooked > 0. && (o.battens || has(&b, "gap"))) STOP("%s is for boards nailed over a hole, each by itself: battens= and gap= are of boards that lie side by side", WHAT("crooked"));
    double each = across / (double)o.many;
    if (each < 0.012) star_fail(s, "%s leaves boards of %s mm: fewer of them", WHAT("many"), call_say(s, "%.0f", each * 1000.));
    o.thick = WITHIN("thick", within(each * (crooked > 0. ? 0.1 : 0.2), 0.006, 0.04), 0.003, 0.3);
    o.gap = WITHIN("gap", 0.0015, 0., 0.1);
    o.worn = WITHIN("worn", 0.45, 0., 1.);
    o.broken = WITHIN("broken", 0., 0., 1.);
    o.head = WORD("head", "beaten", HEADS);
    o.seed = count(&b, "seed", 1, 0);
    return KIT(FORGED_THING_WOOD, wood, NEW(RWood, (RWood){.is = WOOD_BOARDS, .boards = o}));
}
CALL(forge_chest) {
    UNUSED_;
    OPTIONS(b, "chest", 0, "size", "lid", "rise", "bands", "lock", "handles", "open", "only", "boards", "thick", "worn", "broken", "head", "seed");
    RWoodChest o = {0}; D3 size = d3(0.84, 0.50, 0.34);
    if (has(&b, "size")) size = vec3(s, got(&b, "size"), WHAT("size"));
    if (BAD) return WRONG_;
    o.wide = size.c[0]; o.deep = size.c[1]; o.tall = size.c[2];
    if (!among(o.wide, 0.08, 4.) || !among(o.deep, 0.08, 4.) || !among(o.tall, 0.08, 4.)) STOP("%s is (wide, deep, tall) in metres, each from 0.08 to 4, not (%g, %g, %g)", WHAT("size"), o.wide, o.deep, o.tall);
    o.lid = ONE("lid", "round", "round", "flat");
    o.thick = WITHIN("thick", within(o.deep * 0.045, 0.008, 0.04), 0.004, o.deep * 0.2);
    if (IS(o.lid, "flat") && has(&b, "rise")) star_fail(s, "%s is how high a round lid stands: a flat one has none", WHAT("rise"));
    o.bands = count(&b, "bands", 3, 0);
    if ((double)o.bands * within(o.wide * 0.055, 0.02, 0.06) > o.wide * 0.6) star_fail(s, "%s covers more than half of it: fewer than %i", WHAT("bands"), (int64_t)o.bands);
    uint32_t rows = to_whole(round(o.tall / 0.12));
    o.rows = count(&b, "boards", rows > 2 ? rows : 2, 1);
    if (o.rows > 12) star_fail(s, "%s is how many boards high its walls are, at most 12, not %i", WHAT("boards"), (int64_t)o.rows);
    o.rise = WITHIN("rise", o.deep * 0.30, o.deep * 0.12, o.deep * 0.5);
    o.lock = ONE("lock", "padlock", "padlock", "key", "pin", "none");
    o.handles = flag(&b, "handles", true);
    o.open = opened(&b, 180.);
    o.only = ONE("only", "all", "all", "body", "lid");
    o.worn = WITHIN("worn", 0.45, 0., 1.);
    o.broken = WITHIN("broken", 0., 0., 1.);
    o.head = WORD("head", "beaten", HEADS);
    o.seed = count(&b, "seed", 1, 0);
    return KIT(FORGED_THING_WOOD, wood, NEW(RWood, (RWood){.is = WOOD_CHEST, .chest = o}));
}

// ---- lamps, a typewriter's basket, a column
CALL(forge_chimney) {
    UNUSED_;
    OPTIONS(b, "chimney", 0, "kind", "r", "high", "thick", "prongs", "cap");
    RChimney o = {0};
    o.kind = ONE("kind", "onion", "onion", "tube", "globe");
    o.r = WITHIN("r", 0.055, 0.01, 0.5);
    o.high = WITHIN("high", o.r * (IS(o.kind, "tube") ? 4.6 : IS(o.kind, "globe") ? 1.7 : 2.4), o.r * 0.8, o.r * 12.);
    o.prongs = count(&b, "prongs", 4, 0);
    if (o.prongs > 12) star_fail(s, "%s is how many springs lean on the glass, at most 12, not %i", WHAT("prongs"), (int64_t)o.prongs);
    o.thick = WITHIN("thick", within(o.r * 0.03, 0.0012, 0.004), 0.0006, o.r * 0.12);
    o.cap = flag(&b, "cap", true);
    return KIT(FORGED_THING_CHIMNEY, chimney, o);
}
CALL(forge_burner) {
    UNUSED_;
    OPTIONS(b, "burner", 0, "r", "flame", "knob");
    RWorksBurner o = {0};
    o.r = WITHIN("r", 0.03, 0.005, 0.3);
    o.flame = WITHIN("flame", o.r * 1.1, 0., o.r * 6.);
    o.knob = WITHIN("knob", o.r * 2., o.r * 1.15, o.r * 12.);
    return KIT(FORGED_THING_WORKS, works, {.is = WORKS_BURNER, .burner = o});
}
CALL(forge_cage) {
    UNUSED_;
    OPTIONS(b, "cage", 0, "r", "high", "bars", "rings", "foot", "top", "wire");
    RWorksCage o = {0};
    o.r = WITHIN("r", 0.075, 0.01, 2.);
    o.high = WITHIN("high", o.r * 2.3, o.r * 0.5, o.r * 10.);
    o.wire = WITHIN("wire", within(o.r * 0.030, 0.0009, 0.006), 0.0004, o.r * 0.12);
    o.bars = count(&b, "bars", 4, 0);
    o.rings = count(&b, "rings", 1, 0);
    if (o.bars < 2 || o.bars > 24 || o.rings > 6) star_fail(s, "cage() has 2 to 24 bars and at most 6 rings, not %i and %i", (int64_t)o.bars, (int64_t)o.rings);
    double most_ = o.r - o.wire * 2.;
    o.foot = WITHIN("foot", o.r * 0.84, o.r * 0.2, most_);
    o.top = WITHIN("top", o.r * 0.66, o.r * 0.2, most_);
    return KIT(FORGED_THING_WORKS, works, {.is = WORKS_CAGE, .cage = o});
}
CALL(forge_typebars) {
    UNUSED_;
    OPTIONS(b, "typebars", 0, "r", "many");
    RWorksTypebars o = {.many = count(&b, "many", 42, 0)};
    if (o.many < 8 || o.many > 60) star_fail(s, "%s is 8 to 60 bars, not %i", WHAT("many"), (int64_t)o.many);
    o.r = WITHIN("r", 0.085, 0.02, 1.);
    return KIT(FORGED_THING_WORKS, works, {.is = WORKS_TYPEBARS, .typebars = o});
}
CALL(forge_column) {
    UNUSED_;
    OPTIONS(b, "column", 0, "kind", "high", "r");
    RWorksColumn o = {.high = WITHIN("high", 0.16, 0.02, 12.)};
    o.kind = ONE("kind", "round", "round", "vase", "twist", "fluted");
    o.r = WITHIN("r", o.high * 0.07, o.high * 0.02, o.high * 0.2);
    return KIT(FORGED_THING_WORKS, works, {.is = WORKS_COLUMN, .column = o});
}

// ---- fittings
CALL(forge_hinge) {
    UNUSED_;
    OPTIONS(b, "hinge", 0, "kind", "long", "wide", "thick", "open", "knuckles", "head");
    RFittingHinge o = {.kind = ONE("kind", "strap", "strap", "butt", "leaf")};
    bool strap = IS(o.kind, "strap"), butt = IS(o.kind, "butt");
    o.long_ = WITHIN("long", strap ? 0.22 : butt ? 0.035 : 0.07, 0.008, 3.);
    o.wide = WITHIN("wide", strap ? 0.042 : butt ? 0.07 : 0.055, 0.005, 1.);
    o.thick = WITHIN("thick", within(o.wide * 0.055, 0.001, 0.008), 0.0004, 0.05);
    o.open = opened(&b, 180.);
    o.knuckles = to_whole(WITHIN("knuckles", 5., 3., 9.));
    o.head = WORD("head", butt ? "slot" : "square", HEADS);
    return KIT(FORGED_THING_FITTING, fitting, {.is = FITTING_HINGE, .hinge = o});
}
CALL(forge_hasp) {
    UNUSED_;
    OPTIONS(b, "hasp", 0, "long", "wide", "lock", "open", "thick", "head");
    RFittingHasp o = {0};
    o.long_ = WITHIN("long", 0.075, 0.02, 1.);
    o.wide = WITHIN("wide", o.long_ * 0.45, 0.008, 0.5);
    o.open = opened(&b, 170.);
    o.lock = ONE("lock", o.open > 0. ? "none" : "padlock", "padlock", "pin", "none");
    if (o.open > 0. && !IS(o.lock, "none")) star_fail(s, "hasp(): with a %t through its staple it cannot be open: lock=\"none\", or leave open= out", o.lock);
    o.thick = WITHIN("thick", within(o.wide * 0.07, 0.001, 0.008), 0.0004, 0.05);
    o.head = WORD("head", "dome", HEADS);
    return KIT(FORGED_THING_FITTING, fitting, {.is = FITTING_HASP, .hasp = o});
}
CALL(forge_handle) {
    UNUSED_;
    OPTIONS(b, "handle", 0, "kind", "wide", "bar", "open", "head");
    RFittingHandle o = {.kind = ONE("kind", "drop", "drop", "ring", "bail", "bar", "leather")};
    if (IS(o.kind, "leather")) {
        RWorksGrip g = {.wide = WITHIN("wide", 0.15, 0.06, 0.6)};
        double bar = WITHIN("bar", within(g.wide * 0.09, 0.009, 0.018), 0.005, 0.03);
        g.broad = least(bar, g.wide * 0.16) * 2.;
        g.high = g.broad * 0.75 + g.wide * 0.17;
        return KIT(FORGED_THING_WORKS, works, {.is = WORKS_GRIP, .grip = g});
    }
    o.wide = WITHIN("wide", IS(o.kind, "ring") ? 0.08 : 0.13, 0.015, 2.);
    double bar = WITHIN("bar", within(o.wide * 0.04, 0.0012, 0.012), 0.0006, 0.05);
    o.bar = least(bar, o.wide * 0.12);
    o.open = opened(&b, 180.);
    o.head = WORD("head", "dome", HEADS);
    return KIT(FORGED_THING_FITTING, fitting, {.is = FITTING_HANDLE, .handle = o});
}
CALL(forge_keyhole) {
    UNUSED_;
    OPTIONS(b, "keyhole", 0, "wide", "tall", "thick", "head");
    RFittingKeyhole o = {.wide = WITHIN("wide", 0.055, 0.008, 1.)};
    o.tall = WITHIN("tall", o.wide * 1.5, 0.01, 1.5);
    o.thick = WITHIN("thick", most(o.wide * 0.03, 0.0008), 0.0003, 0.02);
    o.head = WORD("head", "beaten", HEADS);
    return KIT(FORGED_THING_FITTING, fitting, {.is = FITTING_KEYHOLE, .keyhole = o});
}

// ---- what tells or is turned
CALL(forge_dial) {
    UNUSED_;
    OPTIONS(b, "dial", 0, "r", "name", "scale", "reads", "minor", "sweep", "deep", "font");
    RGaugeDial o = {.r = WITHIN("r", 0.04, 0.005, 2.)};
    o.name = named(&b, &o.font);
    scaled(&b, true, &o.scale);
    o.deep = WITHIN("deep", o.r * 0.3, o.r * 0.08, o.r * 3.);
    return KIT(FORGED_THING_GAUGE, gauge, {.is = GAUGE_DIAL, .dial = o});
}
CALL(forge_clock) {
    UNUSED_;
    OPTIONS(b, "clock", 0, "r", "time", "numbers", "name", "deep", "font");
    RGaugeClock o = {.r = WITHIN("r", 0.08, 0.008, 5.)}; D2 time = {{10., 9.}};
    if (has(&b, "time")) time = vec2(s, got(&b, "time"), WHAT("time"));
    if (!among(time.c[0], 0., 24.) || !(time.c[1] >= 0. && time.c[1] < 60.)) star_fail(s, "%s is (hours, minutes), like (10, 9), not %t", WHAT("time"), show(s, recipe_way_D2(), &time));
    o.font = WORD("font", "serif", FONTS);
    o.name = text(&b, "name", "");
    if (forged_bare(o.name).n) tried(&b, "name", o.name, o.font);
    o.deep = WITHIN("deep", o.r * 0.2, o.r * 0.08, o.r * 2.);
    o.hour = time.c[0] + time.c[1] / 60.;
    o.roman = IS(ONE("numbers", "roman", "roman", "plain"), "roman");
    return KIT(FORGED_THING_GAUGE, gauge, {.is = GAUGE_CLOCK, .clock = o});
}
CALL(forge_knob) {
    UNUSED_;
    OPTIONS(b, "knob", 0, "kind", "r", "name", "scale", "reads", "minor", "sweep", "high", "font");
    RGaugeKnob o = {.r = WITHIN("r", 0.014, 0.002, 0.5)}; RScale scale = {0};
    o.name = named(&b, &o.font);
    o.kind = ONE("kind", "fluted", "fluted", "knurled", "pointer", "wing");
    o.high = WITHIN("high", most(o.r * 1.15, 0.006), o.r * 0.2, o.r * 6.);
    if (scaled(&b, false, &scale)) o.scale = NEW(RScale, scale);
    return KIT(FORGED_THING_GAUGE, gauge, {.is = GAUGE_KNOB, .knob = o});
}
CALL(forge_switch) {
    UNUSED_;
    OPTIONS(b, "switch", 0, "name", "up", "r", "font");
    RGaugeSwitch o = {0};
    o.name = named(&b, &o.font);
    o.r = WITHIN("r", 0.005, 0.001, 0.1);
    o.up = flag(&b, "up", true);
    return KIT(FORGED_THING_GAUGE, gauge, {.is = GAUGE_SWITCH, .switch_ = o});
}
CALL(forge_nameplate) {
    UNUSED_;
    OPTIONS(b, "nameplate", 1, "text", "wide", "tall", "head", "font");
    RGaugePlate o = {.font = WORD("font", "sans", FONTS)}; Text t = text(&b, "text", ""); size_t most_ = 0;
    for (size_t from = 0, i = 0; i <= t.n; i++) {
        if (i < t.n ? t.p[i] != '\n' : from == t.n) continue;
        // A line may end in both of the old ends.
        Text line = forged_bare((Text){t.p + from, i - from}); size_t n = letters(line);
        ADD(o.lines, line);
        if (n > most_) most_ = n;
        from = i + 1;
    }
    if (BAD) return WRONG_;
    if (!most_) STOP("%s is what it says: nameplate(\"SIGNAL CORPS\\nR-1043\")", WHAT("text"));
    if (o.lines.n > 12 || most_ > 60) STOP("%s is at most 12 lines of 60 letters", WHAT("text"));
    for (size_t i = 0; i < o.lines.n; i++) if (o.lines.p[i].n) tried(&b, "text", o.lines.p[i], o.font);
    o.wide = WITHIN("wide", 0.08, 0.008, 3.);
    // As large as its longest line leaves room for, or its height.
    double room = o.wide * 0.82, size = least(room / ((double)most_ * 0.70), o.wide * 0.14), n = (double)o.lines.n;
    o.tall = has(&b, "tall") ? WITHIN("tall", 0.02, 0.003, 3.) : size * (1.62 * (n - 1.) + 2.7);
    o.size = least(size, o.tall / (1.62 * (n - 1.) + 2.3));
    if (o.size < 0.0008) star_fail(s, "its letters would be %s mm high, too small to read: nameplate() with a larger `wide`, or fewer words", call_say(s, "%.1f", o.size * 1000.));
    o.head = WORD("head", "dome", HEADS);
    return KIT(FORGED_THING_GAUGE, gauge, {.is = GAUGE_PLATE, .plate = o});
}

// ---- along a line
static double apart2(const double *a, const double *b) { double d = 0.; for (int k = 0; k < 3; k++) d += (b[k] - a[k]) * (b[k] - a[k]); return d; }
static double long_of(const D3s *p) { double l = 0.; for (size_t i = 1; i < p->n; i++) l += sqrt(apart2(p->p[i - 1].c, p->p[i].c)); return l; }
static D3s line_given(Bound *b) {
    Star *s = b->s; Val v = got(b, "pts");
    return call_points3(s, given(v) ? v : star_none(), call_what(b, "pts"));
}
static D3s sagged(Bound *b, D3s pts) {
    Star *s = b->s;
    if (!has(b, "sag")) return pts;
    double sag = forged_within(b, "sag", 0., 0., 5.);
    return BAD ? pts : tie_hung(store(s)->m, pts, sag);
}
// ---- drawn taut over what lies there
static RShape all_of(Star *s, Val v, const char *what) {
    if (v.kind != V_LIST && v.kind != V_TUPLE) return stuff(s, v, what);
    const Val *p; size_t n = 0; RShapes of = {0};
    if (!star_a_list(s, v, what, &p, &n)) return (RShape){0};
    for (size_t i = 0; i < n && !BAD; i++) ADD(of, stuff(s, p[i], what));
    if (!n) star_fail(s, "%s is an empty list", what);
    return BAD ? (RShape){0} : as_one(s, of, NULL);
}
static bool is_list(Val v) { return v.kind == V_LIST || v.kind == V_TUPLE; }
static bool numbered(Val v) { return v.kind == V_INT || v.kind == V_NUM; }
/// Whether strap() is asked for something the strap along a line has not: then it is the one that is laid.
static bool over_asked(Bound *b) {
    FOR_WORDS(n, "over", "closed", "tail", "hang", "stitch") if (has(b, n)) return true;
    if (is_list(got(b, "ends")) || (has(b, "buckle") && !numbered(got(b, "buckle")))) return true;
    const Val e = got(b, "ends"); FOR_WORDS(n, "sewn", "tail", "seam", "ring", "hook") if (is_text(e) && recipe_is(said(e), n)) return true;
    return false;
}
/// The two ends: a word for both, or a pair.
static void both_ends(Bound *b, RBelay *l, Text usual, const char *const *all, size_t many, const char *old) {
    Star *s = b->s; const Val v = got(b, "ends"); const char *what = call_what(b, "ends"); Text w[2] = {usual, usual}; const Val *p; size_t n = 0;
    if (is_list(v)) { if (!star_a_list(s, v, what, &p, &n)) return; if (n != 2 || !is_text(p[0]) || !is_text(p[1])) { star_fail(s, "%s is one word for both ends or a pair, (\"%s\", \"%s\")", what, all[0], all[1]); return; } w[0] = said(p[0]); w[1] = said(p[1]); }
    else if (given(v)) { bound_text(s, b, "ends", &w[0]); w[1] = w[0]; }
    for (int e = 0; e < 2 && !BAD; e++) if (old && recipe_is(w[e], "loops")) star_fail(s, "%s: %s", what, old); else call_word(s, w[e], all, many, what);
    l->first.how = w[0]; l->last.how = w[1];
}
static RBelay laid(Bound *b) {
    Star *s = b->s; RBelay l = {.pts = line_given(b), .tie = T("none")};
    l.closed = flag(b, "closed", false);
    if (has(b, "out")) { const D3 out = vec3(s, got(b, "out"), call_what(b, "out")); l.out = (RD3Opt){true, out}; if (!BAD && apart2((const double[3]){0., 0., 0.}, out.c) < 1e-12) star_fail(s, "%s is a direction, not (0, 0, 0)", call_what(b, "out")); }
    if (BAD) return l;
    if (l.pts.n < (l.closed ? 3u : 2u) || l.pts.n > 400) star_fail(s, l.closed ? "%s: closed=True goes round through 3 places or more (400 at most), one on each side it goes over; not %i" : "%s is 2 to 400 places it goes over, not %i", call_what(b, "pts"), (int64_t)l.pts.n);
    for (size_t i = 1; i < l.pts.n && !BAD; i++) if (apart2(l.pts.p[i - 1].c, l.pts.p[i].c) < 1e-8) star_fail(s, "%s has the same place twice, one after the other%s", call_what(b, "pts"), "");
    if (!BAD && l.closed && apart2(l.pts.p[0].c, l.pts.p[l.pts.n - 1].c) < 1e-8) star_fail(s, "%s: closed=True goes back to the first place by itself: leave the last one out", call_what(b, "pts"));
    if (!BAD && long_of(&l.pts) > 40.) star_fail(s, "%s: it is %g m long, at most 40", call_what(b, "pts"), long_of(&l.pts));
    return l;
}
static void one_buckle(Bound *b, RBelay *l, Val v, double usual) {
    Star *s = b->s; const char *what = call_what(b, "buckle"); RBelayBuckle o = {T("frame"), usual}; const Val *p; size_t n = 0;
    if (numbered(v)) o.at = num(s, v, what);
    else if (is_text(v)) o.kind = said(v);
    else {
        if (!star_a_list(s, v, what, &p, &n)) return;
        if (n != 2 || !is_text(p[0]) || !numbered(p[1])) { star_fail(s, "%s is how far along (.5), a kind (\"side\"), both (\"side\", .4), or a list of such pairs", what); return; }
        o.kind = said(p[0]); o.at = num(s, p[1], what);
    }
    if (BAD || !call_word(s, o.kind, LATCH_KINDS, 6, what)) return;
    if (!among(o.at, 0., 1.)) { star_fail(s, "%s: how far along it is goes from 0 to 1, not %g", what, o.at); return; }
    ADD(l->buckles, o);
}
static Val over_done(Bound *b, RBelay l) {
    Star *s = b->s; const Val v = got(b, "over");
    if (BAD) return WRONG_;
    if (!given(v)) return KIT(FORGED_THING_BELAY, belay, NEW(RBelay, l));
    const RShape on = all_of(s, v, call_what(b, "over"));
    return BAD ? WRONG_ : tied(s, (RLine){.is = LINE_BELAY, .belay = NEW(RBelay, l)}, on);
}
static Val over_strap(Bound *b) {
    Star *s = b->s;
    static const char *const ENDS[] = {"sewn", "tail", "ring", "hook", "seam", "rivets", "plain"}, *const OF_[] = {"leather", "webbing"};
    RBelay l = laid(b);
    if (BAD) return WRONG_;
    FOR_WORDS(n, "on", "ring", "sag") if (has(b, n)) STOP("strap(over=) is laid on what lies there; %s= is only for one along a line: leave it out", n);
    l.wide = forged_within(b, "wide", 0.025, 0.004, 0.5);
    l.of = forged_word(b, "of", T("leather"), OF_, COUNT(OF_));
    const bool web = IS(l.of, "webbing");
    l.thick = forged_within(b, "thick", web ? within(l.wide * 0.06, 0.0009, 0.0028) : within(l.wide * 0.085, 0.0012, 0.004), 0.0004, 0.02);
    both_ends(b, &l, T("sewn"), ENDS, COUNT(ENDS), "over= has no rings of its own: \"ring\" is a D-ring, \"hook\" a snap hook, \"sewn\" is sewn down");
    l.tail = forged_within(b, "tail", l.wide * 3.2, 0.005, 3.);
    l.first.tail = l.last.tail = l.tail;
    l.hang = flag(b, "hang", false);
    l.sewn = flag(b, "sewn", !web);
    l.stitch = forged_within(b, "stitch", web ? 0.0028 : 0.0034, 0.0012, 0.02);
    const Val v = got(b, "buckle");
    if (given(v)) {
        const Val *p; size_t n = 0;
        if (is_list(v) && star_a_list(s, v, call_what(b, "buckle"), &p, &n) && n && is_list(p[0])) { if (n > 12) STOP("%s: at most 12 on one strap, not %i", call_what(b, "buckle"), (int64_t)n); for (size_t i = 0; i < n && !BAD; i++) one_buckle(b, &l, p[i], 0.5); }
        else one_buckle(b, &l, v, l.closed ? 0. : 0.5);
    }
    if (l.closed && has(b, "ends")) STOP("strap(closed=True) has no ends: leave ends= out, or closed=");
    if (l.closed) l.first.how = l.last.how = T("plain");
    return over_done(b, l);
}
CALL(forge_cord) {
    UNUSED_;
    OPTIONS(b, "cord", 1, "pts", "over", "r", "closed", "tie", "ends", "tail", "bow", "out");
    static const char *const ENDS[] = {"melted", "knot", "whipped", "frayed", "plain"};
    RBelay l = laid(&b); l.cord = true; l.of = T("cord");
    if (BAD) return WRONG_;
    const double r = WITHIN("r", 0.0025, 0.0004, 0.05); l.thick = r * 2.; l.wide = r * 2.;
    both_ends(&b, &l, r < 0.0012 ? T("plain") : T("melted"), ENDS, COUNT(ENDS), "a cord ends melted, knot, whipped, frayed or plain");
    l.tie = l.closed ? ONE("tie", "reef", "reef", "bow", "overhand", "none") : T("none");
    if (!l.closed && has(&b, "tie")) STOP("%s ties the two ends of a cord that goes round: closed=True with it", WHAT("tie"));
    if (l.closed && has(&b, "ends") && IS(l.tie, "none")) STOP("cord(closed=True, tie=\"none\") has no ends: leave ends= out");
    if (has(&b, "tail")) l.tail = WITHIN("tail", 0., 0., 3.);
    l.first.tail = l.last.tail = l.closed ? 0. : l.tail;
    if (has(&b, "bow")) { if (!IS(l.tie, "bow")) STOP("%s is how long the loops of a bow are: tie=\"bow\" with it", WHAT("bow")); l.bow = WITHIN("bow", 0., r * 10., r * 120.); }
    return over_done(&b, l);
}
CALL(forge_wrap) {
    UNUSED_;
    OPTIONS(b, "wrap", 3, "on", "a", "b", "of", "wide", "lap", "thick", "bound");
    RSwathe w = {.of = ONE("of", "leather", "leather", "tape", "cloth", "cord")}; const bool cord = IS(w.of, "cord");
    if (!given(got(&b, "on")) || !given(got(&b, "a")) || !given(got(&b, "b"))) STOP("wrap(on, a, b) winds a strip round `on` from a to b, two points in the middle of it");
    w.a = vec3(s, got(&b, "a"), WHAT("a")); w.b = vec3(s, got(&b, "b"), WHAT("b"));
    if (BAD) return WRONG_;
    const double all = sqrt(apart2(w.a.c, w.b.c));
    if (!among(all, 0.004, 5.)) STOP("wrap(): from a to b is 0.004 to 5 m, not %g", all);
    if (cord) FOR_WORDS(n, "wide", "lap", "bound") if (has(&b, n)) STOP("wrap(of=\"cord\") lies turn beside turn: %s= is only for a strip; thick= is the cord's", n);
    w.wide = WITHIN("wide", least(0.022, all * 0.4), 0.003, 0.3);
    w.thick = WITHIN("thick", cord ? 0.004 : IS(w.of, "leather") ? 0.0014 : IS(w.of, "tape") ? 0.0006 : 0.0010, 0.0002, 0.03);
    w.lap = WITHIN("lap", 0.3, 0.05, 0.7);
    w.bound = !cord && flag(&b, "bound", IS(w.of, "leather"));
    const RShape on = BAD ? (RShape){0} : all_of(s, got(&b, "on"), WHAT("on"));
    return BAD ? WRONG_ : tied(s, (RLine){.is = LINE_SWATHE, .swathe = w}, on);
}
CALL(forge_roll) {
    UNUSED_;
    OPTIONS(b, "roll", 0, "wide", "r", "thick", "loose", "tied", "seed");
    RRolled o = {.wide = WITHIN("wide", 0.45, 0.01, 6.)};
    o.r = WITHIN("r", 0.07, 0.003, 1.5);
    o.thick = WITHIN("thick", o.r * 0.1, o.r * 0.012, o.r * 0.4);
    o.loose = WITHIN("loose", 0.4, 0., 1.);
    o.seed = count(&b, "seed", 1, 0);
    const Val v = got(&b, "tied"); const Val *p; size_t n = 0;
    if (given(v)) { if (!star_a_list(s, v, WHAT("tied"), &p, &n)) return WRONG_; for (size_t i = 0; i < n && !BAD; i++) { const double x = num(s, p[i], WHAT("tied")); if (!BAD && fabs(x) > o.wide / 2.) STOP("%s is where along X it is tied, from its middle: within %g, not %g", WHAT("tied"), o.wide / 2., x); ADD(o.ties, x); } }
    if (n > 12) STOP("%s: at most 12 places, not %i", WHAT("tied"), (int64_t)n);
    return KIT(FORGED_THING_ROLLED, rolled, o);
}
CALL(forge_buckle) {
    UNUSED_;
    OPTIONS(b, "buckle", 1, "kind", "wide", "thick");
    RLatch o = {.kind = WORD("kind", "side", LATCH_KINDS)};
    o.wide = WITHIN("wide", 0.025, 0.004, 0.2);
    o.thick = WITHIN("thick", within(o.wide * 0.06, 0.0009, 0.004), 0.0004, 0.02);
    return KIT(FORGED_THING_LATCH, latch, o);
}
CALL(forge_strap) {
    UNUSED_;
    OPTIONS(b, "strap", 1, "pts", "on", "wide", "thick", "ends", "ring", "buckle", "out", "sewn", "sag", "of", "over", "closed", "tail", "hang", "stitch");
    if (over_asked(&b)) return over_strap(&b);
    RLash l = {.pts = line_given(&b)};
    l.wide = WITHIN("wide", 0.03, 0.004, 0.5);
    l.thick = WITHIN("thick", within(l.wide * 0.085, 0.0012, 0.004), 0.0004, 0.02);
    l.ends = ONE("ends", "loops", "loops", "rivets", "plain");
    l.ring = WITHIN("ring", 0.0025, 0.0005, 0.05);
    if (has(&b, "buckle")) { double at = WITHIN("buckle", 0.5, 0.12, 0.88); l.buckle = (RRealOpt){true, at}; }
    if (has(&b, "out")) { D3 out = vec3(s, got(&b, "out"), WHAT("out")); l.out = (RD3Opt){true, out}; }
    l.sewn = flag(&b, "sewn", true);
    l.web = IS(ONE("of", "leather", "leather", "webbing"), "webbing");
    if (BAD) return WRONG_;
    if (l.pts.n < 2) STOP("%s is two points or more, from its one end to the other", WHAT("pts"));
    if (l.pts.n > 2000) STOP("%s is at most 2000 points, not %i", WHAT("pts"), (int64_t)l.pts.n);
    for (size_t i = 1; i < l.pts.n; i++) if (apart2(l.pts.p[i - 1].c, l.pts.p[i].c) < 1e-12) STOP("%s has the same point twice, one after the other", WHAT("pts"));
    if (l.out.is && apart2((const double[3]){0., 0., 0.}, l.out.v.c) < 1e-12) STOP("%s is a direction, not (0, 0, 0)", WHAT("out"));
    double all = long_of(&l.pts);
    if (all < l.wide * 3. || all > 40.) STOP("%s", call_say(s, "a strap %.3f m wide is %.3f to 40 m long, not %.3f", l.wide, l.wide * 3., all));
    l.pts = sagged(&b, l.pts);
    Val v = got(&b, "on");
    if (!given(v)) return KIT(FORGED_THING_STRAP, strap, NEW(RLash, l));
    if (BAD) return WRONG_;
    if (has(&b, "ends") && !IS(l.ends, "loops")) STOP("strap(on=) makes a staple at each end and folds the strap round it: leave ends=%q out, or on=", l.ends);
    all = long_of(&l.pts);
    if (all < l.wide * 4.5) STOP("%s", call_say(s, "a strap %.3f m wide with a staple at each end is %.3f m long or more, not %.3f", l.wide, l.wide * 4.5, all));
    RShape on = stuff(s, v, WHAT("on"));
    l.ends = T("loops");
    return tied(s, (RLine){.is = LINE_STRAP, .strap = NEW(RLash, l)}, on);
}
CALL(forge_wire) {
    UNUSED_;
    OPTIONS(b, "wire", 2, "pts", "on", "r", "ends", "sag");
    RLineWire w = {.pts = line_given(&b)};
    if (BAD) return WRONG_;
    if (w.pts.n < 2 || w.pts.n > 2000) STOP("%s is 2 to 2000 points, from its one end to the other, not %i", WHAT("pts"), (int64_t)w.pts.n);
    double all = long_of(&w.pts);
    w.r = WITHIN("r", within(all * 0.006, 0.0008, 0.006), 0.0003, 0.1);
    w.ends = ONE("ends", "eyes", "eyes", "collars", "solder", "plain");
    if (BAD) return WRONG_;
    if (all < w.r * 40. || all > 60.) STOP("%s", call_say(s, "a wire %.4f m in radius is %.3f to 60 m long, not %.3f", w.r, w.r * 40., all));
    w.pts = sagged(&b, w.pts);
    Val v = got(&b, "on");
    if (!given(v)) STOP("wire(pts, on): on= is what its ends are fastened to, a solid or the asset so far");
    RShape on = BAD ? (RShape){0} : stuff(s, v, WHAT("on"));
    return tied(s, (RLine){.is = LINE_WIRE, .wire = w}, on);
}
static RShape held_by(Bound *b, const char *n) {
    Star *s = b->s; Val v = got(b, n);
    if (!given(v)) { star_fail(s, "fasten(a, b) holds the solid a to the solid b"); return (RShape){0}; }
    const CallKit *k = held(v, &call_KIT);
    return k ? kit_as_one(s, k) : call_shape(s, v, call_what(b, n));
}
CALL(forge_fasten) {
    UNUSED_;
    OPTIONS(b, "fasten", 2, "a", "b", "kind", "every", "r", "inset", "at");
    RFasten f = {0};
    if (has(&b, "at")) f.at = call_points3(s, got(&b, "at"), WHAT("at"));
    if (f.at.n > 4000) star_fail(s, "fasten(): at most 4000 places, not %i", (int64_t)f.at.n);
    if (BAD) return WRONG_;
    f.a = held_by(&b, "a");
    f.b = held_by(&b, "b");
    f.kind = ONE("kind", "rivets", "rivets", "nails", "screws", "bolts", "roses", "studs", "stitches", "weld");
    if (has(&b, "every")) f.every = WITHIN("every", 0., 0.001, 10.);
    if (has(&b, "r")) f.r = WITHIN("r", 0., 0.0002, 0.5);
    if (has(&b, "inset")) f.inset = WITHIN("inset", 0., 0.0005, 1.);
    return call_model(s, (ROp){.is = OP_FASTEN, .fasten = f});
}

// ---- blades of metal, ornaments, wings, carving, tassels (star_horned.rs)
/// The points of a drawn line, each of `each` numbers.
static bool points_of(Bound *b, const char *n, size_t each, size_t least_, D3s *out) {
    Star *s = b->s; Val v = got(b, n);
    if (!given(v)) return false;
    if (each == 3) *out = call_points3(s, v, call_what(b, n));
    else { D2s p = call_points2(s, v, call_what(b, n)); for (size_t i = 0; i < p.n; i++) ADD(*out, d3(p.p[i].c[0], p.p[i].c[1], 0.)); }
    if (BAD) return false;
    if (out->n < least_ || out->n > 200) { star_fail(s, "%s has %i to 200 points, not %i", call_what(b, n), (int64_t)least_, (int64_t)out->n); return false; }
    for (size_t i = 0; i < out->n; i++) for (size_t k = 0; k < each; k++) if (!(fabs(out->p[i].c[k]) <= 20.)) { star_fail(s, "%s: every number in it is a length in metres, under 20", call_what(b, n)); return false; }
    return true;
}
CALL(forge_blade) {
    UNUSED_;
    OPTIONS(b, "blade", 0, "kind", "long", "wide", "high", "turn", "bend", "lift", "twist", "barbs", "at", "spine", "outline", "mirror", "fine");
    Text kind = ONE("kind", "horn", "horn", "thorn", "leaf", "flame", "sickle", "feather", "crescent", "spike"); D3s spine = {0}, outline = {0};
    points_of(&b, "spine", 3, 2, &spine);
    points_of(&b, "outline", 2, 3, &outline);
    if (BAD) return WRONG_;
    static const char *const SAID[] = {"long", "turn", "bend", "lift"};
    if (spine.n) for (size_t i = 0; i < COUNT(SAID); i++) if (has(&b, SAID[i])) STOP("%s is said by spine= already: leave one of them out", WHAT(SAID[i]));
    // An outline alone goes from its first point to the one farthest from that.
    if (!spine.n && outline.n) {
        const double *p = outline.p[0].c, *tip = p; double far = -1.;
        for (size_t i = 0; i < outline.n; i++) { double d = hypot(outline.p[i].c[0] - p[0], outline.p[i].c[1] - p[1]); if (d >= far) { far = d; tip = outline.p[i].c; } }
        ADD(spine, d3(p[0], p[1], 0.));
        ADD(spine, d3((p[0] + tip[0]) / 2., (p[1] + tip[1]) / 2., 0.));
        ADD(spine, d3(tip[0], tip[1], 0.));
    }
    double all = spine.n ? long_of(&spine) : WITHIN("long", 0.15, 0.005, 6.);
    if (all < 0.004) STOP("%s: it is %g metres long, less than a blade can be", WHAT("spine"), all);
    RHornBlade o = thorn_new(kind, all); Val lift = got(&b, "lift");
    if (given(lift)) { if (numeric(lift)) { double x = num(s, lift, WHAT("lift")); o.lift = (D2){{x, x}}; } else o.lift = vec2(s, lift, WHAT("lift")); }
    if (!among(o.lift.c[0], -120., 180.) || !among(o.lift.c[1], -120., 180.)) star_fail(s, "%s is in degrees, from -120 to 180, not %t", WHAT("lift"), show(s, recipe_way_D2(), &o.lift));
    o.barbs = count(&b, "barbs", 0, 0);
    if (o.barbs > 24) star_fail(s, "%s is at most 24, not %i", WHAT("barbs"), (int64_t)o.barbs);
    o.wide = WITHIN("wide", o.wide, all * 0.01, all * 2.);
    o.high = WITHIN("high", o.high, 0., all);
    o.turn = WITHIN("turn", 0., -360., 360.);
    o.bend = WITHIN("bend", o.bend, -720., 720.);
    o.twist = WITHIN("twist", 0., -720., 720.);
    o.roll = 0.;
    o.at = three(&b, "at", d3(0., 0., 0.));
    o.spine = spine;
    for (size_t i = 0; i < outline.n; i++) ADD(o.outline, (D2){{outline.p[i].c[0], outline.p[i].c[1]}});
    o.mirror = flag(&b, "mirror", false);
    o.fine = WITHIN("fine", 1., 0.3, 4.);
    return KIT(FORGED_THING_BLADE, blade, NEW(RHornBlade, o));
}
CALL(forge_carving) {
    UNUSED_;
    OPTIONS(b, "carving", 0, "kind", "size", "high", "back", "fine");
    RCarving o = {.kind = ONE("kind", "panel", "panel", "crest", "rosette", "drop", "frieze", "leaf", "corner")};
    o.size = WITHIN("size", 0.14, 0.01, 6.);
    o.high = WITHIN("high", carve_usual(o.kind, o.size), o.size * 0.005, o.size);
    // One on the top of a thing is seen from behind too, and stands by its own thickness.
    o.back = WITHIN("back", IS(o.kind, "crest") ? o.high * 0.8 : least(o.high * 0.2, 0.004), 0.0002, o.size);
    o.fine = WITHIN("fine", 1., 0.3, 4.);
    return KIT(FORGED_THING_CARVING, carving, o);
}
CALL(forge_ornament) {
    UNUSED_;
    OPTIONS(b, "ornament", 0, "kind", "size", "gem", "many", "lift", "high", "fine");
    RHornCluster o = {.kind = ONE("kind", "crest", "crest", "wings", "wing", "horns", "pauldron", "clasp", "thorns", "flames", "star", "crescent")};
    o.many = count(&b, "many", 0, 0);
    if (has(&b, "many") && (o.many < 1 || o.many > 16)) star_fail(s, "%s is 1 to 16 blades a side, not %i", WHAT("many"), (int64_t)o.many);
    o.size = WITHIN("size", 0.14, 0.01, 6.);
    o.gem = WORD("gem", "oval", GEMS);
    o.lift = WITHIN("lift", 0., -60., 90.);
    o.high = WITHIN("high", 1., 0.2, 4.);
    o.fine = WITHIN("fine", 1., 0.3, 4.);
    return KIT(FORGED_THING_CLUSTER, cluster, o);
}
CALL(forge_wing) {
    UNUSED_;
    OPTIONS(b, "wing", 0, "long", "many", "rows", "open", "of", "pair", "high", "fine");
    RHornWing o = {.many = count(&b, "many", 11, 0)};
    o.rows = count(&b, "rows", 3, 0);
    if (o.many < 3 || o.many > 40) star_fail(s, "%s is 3 to 40 feathers, not %i", WHAT("many"), (int64_t)o.many);
    if (o.rows < 1 || o.rows > 4) star_fail(s, "%s is 1 to 4, not %i", WHAT("rows"), (int64_t)o.rows);
    o.long_ = WITHIN("long", 0.3, 0.02, 12.);
    o.open = WITHIN("open", 1., 0., 1.);
    o.of = ONE("of", "feather", "feather", "sickle");
    o.pair = flag(&b, "pair", false);
    o.high = WITHIN("high", 1., 0.2, 4.);
    o.fine = WITHIN("fine", 1., 0.3, 4.);
    return KIT(FORGED_THING_WING, wing, o);
}
CALL(forge_tassel) {
    UNUSED_;
    OPTIONS(b, "tassel", 0, "size", "fine");
    RCharm o = {.kind = T("tassel"), .gem = T("none")};
    o.size = WITHIN("size", 0.08, 0.01, 2.);
    o.fine = WITHIN("fine", 1., 0.3, 4.);
    return KIT(FORGED_THING_CHARM, charm, o);
}
CALL(forge_medallion) {
    UNUSED_;
    OPTIONS(b, "medallion", 0, "size", "chains", "drop", "crescent", "gem", "fine");
    RCharm o = {.kind = T("medallion")};
    o.size = WITHIN("size", 0.06, 0.01, 1.);
    o.chains = count(&b, "chains", 3, 0);
    if (o.chains > 9) star_fail(s, "%s is at most 9, not %i", WHAT("chains"), (int64_t)o.chains);
    o.drop = WITHIN("drop", o.size * 1.5, o.size * 0.1, o.size * 8.);
    o.crescent = flag(&b, "crescent", true);
    o.gem = WORD("gem", "round", GEMS);
    o.fine = WITHIN("fine", 1., 0.3, 4.);
    return KIT(FORGED_THING_CHARM, charm, o);
}

const Native call_FORGED[] = {TAKES("sword", forge_sword), TAKES("scabbard", forge_scabbard), TAKES("pouch", forge_pouch), TAKES("flask", forge_flask), TAKES("quiver", forge_quiver), TAKES("boards", forge_boards), TAKES("chest", forge_chest),
    TAKES("chimney", forge_chimney), TAKES("burner", forge_burner), TAKES("cage", forge_cage), TAKES("typebars", forge_typebars), TAKES("column", forge_column), TAKES("hinge", forge_hinge), TAKES("hasp", forge_hasp), TAKES("handle", forge_handle),
    TAKES("keyhole", forge_keyhole), TAKES("dial", forge_dial), TAKES("clock", forge_clock), TAKES("knob", forge_knob), TAKES("switch", forge_switch), TAKES("nameplate", forge_nameplate), TAKES("strap", forge_strap), TAKES("wire", forge_wire), TAKES("fasten", forge_fasten),
    TAKES("blade", forge_blade), TAKES("carving", forge_carving), TAKES("ornament", forge_ornament), TAKES("wing", forge_wing), TAKES("tassel", forge_tassel), TAKES("medallion", forge_medallion), TAKES("gun", forged_gun), TAKES("fitting", forged_fitting),
    TAKES("cord", forge_cord), TAKES("wrap", forge_wrap), TAKES("roll", forge_roll), TAKES("buckle", forge_buckle)};
const size_t call_N_FORGED = COUNT(call_FORGED);
