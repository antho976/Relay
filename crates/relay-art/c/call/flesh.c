// src/star_flesh.rs in C: flesh and skin on a body, asked for in a line.
#include "call/flesh.h"
#include "call/lists.h"
#include <math.h>
#include <stdlib.h>

const char *const call_FAT[7] = {"at", "much", "sag", "folds", "wide", "drop", "both"};
const char *const call_MAW[18] = {"at", "wide", "high", "deep", "teeth", "long", "rows", "bend", "uneven", "missing", "lip", "tongue", "drawn", "turn", "both", "seed", "flesh", "fang"};
const char *const call_EYE[11] = {"at", "size", "open", "sunk", "turn", "both", "seed", "ball", "flesh", "kind", "color"};
const char *const call_CRUST[12] = {"at", "kind", "much", "size", "thick", "spikes", "long", "reach", "color", "both", "seed", "mat"};
const char *const call_HORN[13] = {"at", "kind", "long", "thick", "bend", "turn", "lean", "to", "many", "uneven", "both", "seed", "mat"};
const char *const call_SKIN[14] = {"kind", "at", "much", "size", "reach", "long", "turn", "both", "seed", "age", "pores", "wrinkles", "veins", "on"};
const char *const call_STAIN[11] = {"kind", "at", "much", "reach", "turn", "dry", "color", "size", "both", "seed", "on"};
const char *const call_INK[15] = {"what", "at", "text", "font", "kind", "size", "turn", "round", "color", "much", "worn", "glow", "both", "seed", "on"};

static const char *const SKINS[] = {"pores", "wrinkles", "veins", "sag", "drawn", "scar", "cut", "stitches", "stretchmarks", "cords", "freckles", "moles", "spots", "warts", "pits", "boils", "sores", "bumps", "blotches", "pale", "bruises"};
static const char *const STAINS[] = {"blood", "spatter", "runs", "smear", "soaked", "wet", "sweat", "mud", "grime", "dust", "snow", "frost", "dead"};
static const char *const INKS[] = {"tattoo", "paint", "brand"};
static const char *const FATS[] = {"belly", "waist", "chest", "back", "chins", "jowls", "neck", "hump", "shoulders", "arms", "forearms", "seat", "hips", "thighs", "knees", "ankles", "cheeks", "brow"};
static const char *const PARTS[] = {"head", "face", "arms", "trunk", "legs", "body"};

static bool in(Text t, const char *const *all, size_t n) { for (size_t i = 0; i < n; i++) if (recipe_is(t, all[i])) return true; return false; }
#define IN(t, list) in(t, list, COUNT(list))
static bool listed(Text t, CallListOf which) { CallList l = call_list_of(which); return in(t, l.p, l.n); }
#define ON_BONE ", and any place on a bone, \"spine_03:.5@70\""
/// "skin() has no kind "x"; did you mean .., or: there are .." `more`: what else there is.
static void none_such(Star *s, const char *who, const char *what, Text t, const char *const *all, size_t n, const char *more) {
    if (BAD) return;
    const char *near = star_nearest(s, t, all, n);
    if (near) star_fail(s, "%s() has no %s %q; did you mean %q?", who, what, t, recipe_words(near));
    else star_fail(s, "%s() has no %s %q; there are %t%s", who, what, t, call_listed(s, all, n), more);
}
/// From 0 to `hi`.
static double from_0(Bound *b, const char *n, double usual, double hi) {
    Star *s = b->s;
    double v = real(b, n, usual);
    if (!BAD && !among(v, 0., hi)) star_fail(s, "%s is from 0 to %g (%g is the usual), not %g", call_what(b, n), hi, usual, v);
    return v;
}
/// Every name in a string or a list of them.
static RTexts names(Bound *b, const char *n, const char *usual) {
    Star *s = b->s;
    RTexts out = {0};
    if (!has(b, n)) { ADD(out, recipe_words(usual)); return out; }
    Val v = got(b, n);
    if (is_text(v)) { ADD(out, said(v)); return out; }
    const Val *p;
    size_t many = 0;
    if (!star_a_list(s, v, call_what(b, n), &p, &many)) return out;
    for (size_t i = 0; i < many; i++) {
        if (!is_text(p[i])) { star_fail(s, "%s is a place or a list of them, not `%v`", call_what(b, n), p[i]); return out; }
        ADD(out, said(p[i]));
    }
    return out;
}
/// Those of an option that may be left out.
static RTexts named(Bound *b, const char *n) { return has(b, n) ? names(b, n, "") : (RTexts){0}; }

static int by_letters(const void *x, const void *y) {
    const Text *a = x, *b = y;
    int o = memcmp(a->p, b->p, a->n < b->n ? a->n : b->n);
    return o ? o : (a->n > b->n) - (a->n < b->n);
}
RTexts call_without(Bound *b) {
    Star *s = b->s;
    if (!has(b, "without")) return (RTexts){0};
    RTexts all = names(b, "without", ""), out = {0};
    for (size_t i = 0; i < all.n && !BAD; i++) if (!IN(AT(all, i), PARTS))
        star_fail(s, "human() can be made without %t, not without %q: \"trunk\" leaves its legs alone, for another body to stand on; \"body\" its arms, as seen through its own eyes", call_listed(s, PARTS, COUNT(PARTS)), AT(all, i));
    if (BAD) return out;
    bool trunk = false, legs = false;
    for (size_t i = 0; i < all.n; i++) trunk = trunk || recipe_is(AT(all, i), "trunk"), legs = legs || recipe_is(AT(all, i), "legs");
    if (trunk && legs) { star_fail(s, "human() without its trunk is its legs alone, and without those too nothing is left"); return out; }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_letters);
    for (size_t i = 0; i < all.n; i++) if (!i || !recipe_alike(AT(all, i), AT(all, i - 1))) ADD(out, AT(all, i));
    return out;
}

// ---- places
static bool marked(Text at) { for (size_t i = 0; i < at.n; i++) if (at.p[i] == ':' || at.p[i] == '@' || at.p[i] == '+') return true; return false; }
static bool a_bone(const FleshOf *f, Text at) { for (size_t i = 0; i < f->f->bones.n; i++) if (recipe_alike(AT(f->f->bones, i).name, at)) return true; return false; }
static const char *ended(Star *s, Text t) { char *o = star_room(s, t.n + 1); copy(o, t.p, t.n); return o; }
/// star_lines::look: from where, and which way out.
static bool look(Star *s, const FleshOf *f, Text at, D3 *from, D3 *way) {
    const char *why = NULL;
    if (BAD) return false;
    if (!f->places) { call_later(s, "a place on a bone"); return false; }
    if (!f->places->look(f->places->of, store(s)->m, ended(s, at), from, way, &why)) { star_fail(s, "%s", why); return false; }
    return true;
}
/// A word for a place, or one on a bone, if there is anything to know it by yet.
static void known(Star *s, const FleshOf *f, const char *who, Text at) {
    if (BAD || listed(at, LIST_PLACES) || marked(at) || a_bone(f, at) || (!f->human && !f->f->bones.n)) return;
    CallList l = call_list_of(LIST_PLACES);
    none_such(s, who, "place", at, l.p, l.n, ON_BONE);
}
static bool has_body(const FleshOf *f) { return f->human || f->f->beast || f->f->lumps.n || f->f->base; }
static double tall(const FleshOf *f) { return f->human ? f->human->height / 1.8 : 1.; }

void call_fat(FleshOf *f, Bound *b, RSpan span) {
    Star *s = b->s;
    RTexts at = names(b, "at", "all");
    HumanFat like = {.much = from_0(b, "much", 1., 2.), .sag = from_0(b, "sag", 0.5, 1.), .line = span.line};
    if (has(b, "folds")) {
        like.has_folds = true;
        like.folds = count(b, "folds", 2, 1);
        if (!BAD && like.folds > 5) star_fail(s, "fat() `folds` is 1 to 5 rolls, not %i", (int64_t)like.folds);
    }
    double said_wide = real(b, "wide", 0.), said_drop = real(b, "drop", 0.);
    bool both = flag(b, "both", true);
    if (!BAD && !f->human) star_fail(s, "fat() lies on a human() body: call that first (on a grown body, more cap() and egg() are its flesh)");
    if (BAD) return;
    double height = f->human->height;
    HumanFats all = {0};
    for (size_t i = 0; i < at.n; i++) {
        Text t = AT(at, i);
        HumanFat one = like;
        one.at = ended(s, t);
        if (!recipe_is(t, "all") && !IN(t, FATS)) {
            // A place on a bone has what no name has.
            if (!marked(t) && !a_bone(f, t)) {
                const char *near = star_nearest(s, t, FATS, COUNT(FATS));
                if (near) star_fail(s, "fat() has no place %q; did you mean %q?", t, recipe_words(near));
                else star_fail(s, "fat() has no place %q; there are all, %t" ON_BONE, t, call_listed(s, FATS, COUNT(FATS)));
                return;
            }
            HumanLobe l;
            if (!look(s, f, t, &l.from, &l.way)) return;
            l.wide = said_wide > 0. ? said_wide : 0.10 * height / 1.8;
            if (l.wide > height * 0.5) { star_fail(s, "fat() `wide` is in metres: %g is over half as wide as the body is tall", l.wide); return; }
            l.drop = said_drop > 0. ? said_drop : l.wide * (0.35 + 0.5 * like.sag);
            if (l.drop > height * 0.5) { star_fail(s, "fat() `drop` is in metres: %g is over half the body's height", l.drop); return; }
            l.both = fabs(l.from.c[0]) > 1e-4 || fabs(l.way.c[0]) > 1e-3;
            if (!both && l.both) { star_fail(s, "fat() on one side alone cannot be: a human() body's skin is one half and its mirror"); return; }
            // The half that is made is the left one.
            if (l.from.c[0] < 0.) { l.from.c[0] = -l.from.c[0]; l.way.c[0] = -l.way.c[0]; }
            one.at = "";
            one.has_lobe = true;
            one.lobe = l;
        }
        ADD(all, one);
    }
    for (size_t i = 0; i < all.n; i++) ADD(f->human->fat, AT(all, i));
}

// ---- the skin
/// Metres, if they are said: over 0 and up to `hi`.
static RRealOpt metres_of_skin(Bound *b, const char *n, double hi) {
    Star *s = b->s;
    if (BAD || !has(b, n)) return (RRealOpt){0};
    double v = real(b, n, 0.);
    if (!BAD && !(v > 1e-4 && v <= hi)) star_fail(s, "skin() `%s` is in metres, over 0 and up to %g, not %g", n, hi, v);
    return (RRealOpt){true, v};
}
static RRealOpt some(Bound *b, const char *n, double hi) { return has(b, n) ? (RRealOpt){true, from_0(b, n, 1., hi)} : (RRealOpt){0}; }
static void skin_of(FleshOf *f, Bound *b, RSpan span, RTextOpt kind) {
    static const char *const WHOLE[] = {"age", "pores", "wrinkles", "veins"}, *const ONE[] = {"at", "much", "size", "reach", "long", "turn", "both"};
    Star *s = b->s;
    if (kind.is && !IN(kind.v, SKINS)) none_such(s, "skin", "kind", kind.v, SKINS, COUNT(SKINS), "");
    if (BAD) return;
    bool one = kind.is && (recipe_is(kind.v, "scar") || recipe_is(kind.v, "cut") || recipe_is(kind.v, "stitches") || recipe_is(kind.v, "drawn"));
    if (one && !has(b, "at")) { star_fail(s, "skin(%q) is at one place: at=\"spine_03:.5@30\", a bone, how far along it and how far round, or a word such as \"back\"", kind.v); return; }
    RTexts at = names(b, "at", "all");
    for (size_t i = 0; i < at.n; i++) known(s, f, "skin", AT(at, i));
    if (BAD) return;
    if (kind.is) {
        for (size_t i = 0; i < COUNT(WHOLE); i++) if (has(b, WHOLE[i])) { star_fail(s, "skin() `%s` is of the whole skin: say it in a call of its own, f.skin(%s=...)", WHOLE[i], WHOLE[i]); return; }
    } else for (size_t i = 0; i < COUNT(ONE); i++) if (has(b, ONE[i])) { star_fail(s, "skin() `%s` needs a kind, the first argument: %t", ONE[i], call_listed(s, SKINS, COUNT(SKINS))); return; }
    RHideRecipe h = {.kind = kind, .at = at, .span = span};
    if (has(b, "age")) {
        h.age = (RRealOpt){true, real(b, "age", 30.)};
        if (!BAD && !among(h.age.v, 5., 95.)) star_fail(s, "skin() `age` is in years, 5 to 95, not %g", h.age.v);
    }
    h.much = from_0(b, "much", 0.5, 1.);
    h.size = metres_of_skin(b, "size", 2.);
    h.reach = metres_of_skin(b, "reach", 3.);
    h.long_ = metres_of_skin(b, "long", 3.);
    h.turn = real(b, "turn", 0.);
    h.both = flag(b, "both", false);
    h.seed = count(b, "seed", 1, 0);
    h.pores = some(b, "pores", 3.);
    h.wrinkles = some(b, "wrinkles", 3.);
    h.veins = some(b, "veins", 1.);
    h.on = named(b, "on");
    if (!BAD) ADD(f->f->hides, h);
}
void call_skin(FleshOf *f, Bound *b, RSpan span) {
    Star *s = b->s;
    if (!has(b, "kind")) { skin_of(f, b, span, (RTextOpt){0}); return; }
    RTexts all = names(b, "kind", "");
    for (size_t i = 0; i < all.n && !BAD; i++) skin_of(f, b, span, (RTextOpt){true, AT(all, i)});
}

static RD3Opt dye(Bound *b, const char *what) { return has(b, "color") ? (RD3Opt){true, call_color(b->s, got(b, "color"), what)} : (RD3Opt){0}; }
static bool digits(Text t) { for (size_t i = 0; i < t.n; i++) if (t.p[i] >= '0' && t.p[i] <= '9') return true; return false; }
static size_t letters(Text t) { size_t n = 0; for (size_t i = 0; i < t.n; i++) n += ((uint8_t)t.p[i] & 0xc0) != 0x80; return n; }
void call_ink(FleshOf *f, Bound *b, RSpan span) {
    Star *s = b->s;
    const char *words[64];
    size_t n = 0;
    for (CallListOf i = LIST_FLAT; i <= LIST_FACES; i++) { CallList l = call_list_of(i); for (size_t k = 0; k < l.n; k++) if (strcmp(l.p[k], "runes")) SPOT(words, n++) = l.p[k]; }
    CallList fonts = call_list_of(LIST_FONTS);
    RInkRecipe h = {.span = span};
    Text name = {0};
    bool what = has(b, "what"), letters_ = has(b, "text");
    if (what && letters_) { star_fail(s, "ink() draws a word, an SVG path or text=, not two of them in one call"); return; }
    if (!what && !letters_) { star_fail(s, "ink() needs what to draw: one of %t, an SVG path, or text=\"...\"", call_listed(s, words, n)); return; }
    if (letters_) {
        RInkText t = {.text = text(b, "text", ""), .font = text(b, "font", "serif")};
        if (BAD) return;
        if (letters(t.text) > 400) { star_fail(s, "ink() `text` has %i letters; no skin takes more than 400 in one drawing", (int64_t)letters(t.text)); return; }
        if (!in(t.font, fonts.p, fonts.n)) { star_fail(s, "ink() has no font %q; there are %t", t.font, call_listed(s, fonts.p, fonts.n)); return; }
        h.what = (RInkWhat){.is = INK_WHAT_TEXT, .text = t};
    } else {
        Text w = text(b, "what", "");
        if (BAD) return;
        if (w.n && (w.p[0] == 'M' || w.p[0] == 'm') && digits(w)) {
            if (w.n > 200000) { star_fail(s, "ink() is given an SVG path of %i characters; 200000 is the most: draw it plainer", (int64_t)w.n); return; }
            h.what = (RInkWhat){.is = INK_WHAT_PATH, .path = w};
        } else if (in(w, words, n)) {
            h.what = (RInkWhat){.is = INK_WHAT_NAMED, .named = w};
            name = w;
        } else { none_such(s, "ink", "drawing", w, words, n, ", an SVG path (\"M0 0 L...\") and text=\"...\""); return; }
    }
    bool band = listed(name, LIST_BANDS), on_face = listed(name, LIST_FACES);
    h.kind = text(b, "kind", on_face ? "paint" : "tattoo");
    if (BAD) return;
    if (!IN(h.kind, INKS)) { star_fail(s, "ink() has no kind %q; there are %t", h.kind, call_listed(s, INKS, COUNT(INKS))); return; }
    if (has(b, "at") || on_face) h.at = text(b, "at", "face");
    if (BAD) return;
    if (!h.at.n) { star_fail(s, "ink(%q) needs a place: at=\"upperarm_l:.4@90\", a bone, how far along it and how far round, or a word such as \"back\"", name); return; }
    if (on_face && !recipe_is(h.at, "face")) { star_fail(s, "ink(%q) is laid by the features of a face: leave at= out", name); return; }
    known(s, f, "ink", h.at);
    if (has(b, "size")) {
        h.size = (RRealOpt){true, real(b, "size", 0.)};
        if (!BAD && !among(h.size.v, 0.004, 3.)) star_fail(s, "ink() `size` is in metres along its longer side, 0.004 to 3, not %g", h.size.v);
    }
    h.turn = real(b, "turn", 0.);
    if (!BAD && !among(h.turn, -360., 360.)) star_fail(s, "ink() `turn` is in degrees, -360 to 360, not %g", h.turn);
    h.color = dye(b, "ink() `color`");
    h.round = flag(b, "round", band);
    if (!BAD && band && !h.round) star_fail(s, "ink(%q) is a band and goes round the limb: round=False is for the others", name);
    h.on = named(b, "on");
    h.much = from_0(b, "much", 1., 1.);
    h.worn = from_0(b, "worn", 0.25, 1.);
    h.glow = from_0(b, "glow", 0., 5.);
    h.both = flag(b, "both", false);
    h.seed = count(b, "seed", 1, 0);
    if (!BAD) ADD(f->f->inks, h);
}

static void stain_of(FleshOf *f, Bound *b, RSpan span, Text kind) {
    Star *s = b->s;
    if (!IN(kind, STAINS)) { none_such(s, "stain", "kind", kind, STAINS, COUNT(STAINS), ". Any other liquid is one of them with color="); return; }
    bool needs = recipe_is(kind, "blood") || recipe_is(kind, "spatter") || recipe_is(kind, "runs") || recipe_is(kind, "smear") || recipe_is(kind, "soaked"), mud = recipe_is(kind, "mud"), empty = false;
    RStainRecipe h = {.kind = kind, .at = names(b, "at", mud ? "feet" : needs ? "" : "all"), .span = span};
    if (BAD) return;
    for (size_t i = 0; i < h.at.n; i++) empty = empty || !AT(h.at, i).n;
    if (!h.at.n || empty) { star_fail(s, "stain(%q) needs a place: at=\"chest\", a list of words, or \"spine_04:.5@20\" with reach= in metres", kind); return; }
    for (size_t i = 0; i < h.at.n; i++) known(s, f, "stain", AT(h.at, i));
    if (has(b, "reach")) {
        h.reach = (RRealOpt){true, real(b, "reach", 0.)};
        if (!BAD && !(h.reach.v > 1e-3 && h.reach.v <= 5.)) star_fail(s, "stain() `reach` is in metres round the place, up to 5, not %g", h.reach.v);
    }
    h.size = real(b, "size", 1.);
    if (!BAD && !among(h.size, 0.2, 8.)) star_fail(s, "stain() `size` is how large its drops are beside the usual, 0.2 to 8, not %g", h.size);
    h.color = dye(b, "stain() `color`");
    if (!BAD && h.color.is && (recipe_is(kind, "wet") || recipe_is(kind, "sweat") || recipe_is(kind, "dead"))) star_fail(s, "stain(%q) has no color of its own; \"soaked\" with color= is a coloured liquid", kind);
    h.much = from_0(b, "much", 0.5, 1.);
    h.dry = from_0(b, "dry", mud ? 0.6 : 0.35, 1.);
    h.turn = maybe(b, "turn");
    h.both = flag(b, "both", false);
    h.seed = count(b, "seed", 1, 0);
    h.on = named(b, "on");
    if (!BAD) ADD(f->f->stains, h);
}
void call_stain(FleshOf *f, Bound *b, RSpan span) {
    Star *s = b->s;
    RTexts all = names(b, "kind", "");
    for (size_t i = 0; i < all.n && !BAD; i++) stain_of(f, b, span, AT(all, i));
}

// ---- what grows out of it
/// A place for what is put on or into a skin: on a bone, so far along it and so far round.
static Text placed(const FleshOf *f, Bound *b) {
    Star *s = b->s;
    Text at = text(b, "at", "");
    if (BAD) return at;
    if (!has_body(f)) star_fail(s, "%s() needs a body: call it after human(), beast(), cap() and egg(), or base()", b->fname);
    else if (!call_on_skin_place(at)) star_fail(s, "%s() `at` is a place on the skin, \"spine_03:.5@30\": a bone, how far along it, and the degrees round it (0 its front, 90 its outer side)%s, not %q", b->fname, !strcmp(b->fname, "horn") ? ", or \"brow\", \"temples\", \"crown\", \"hands\", \"feet\"" : "", at);
    // With its own bones a name that is none is told here, where the recipe says it.
    D3 from, way;
    if (!BAD && !f->f->base) look(s, f, at, &from, &way);
    return at;
}
/// Metres up to `hi`; 0 when it is left out.
static double metres(Bound *b, const char *n, double hi) {
    Star *s = b->s;
    if (BAD || !has(b, n)) return 0.;
    double v = real(b, n, 0.);
    if (!BAD && !(v > 0. && v <= hi)) star_fail(s, "%s is in metres, over 0 and up to %g, not %g", call_what(b, n), hi, v);
    return v;
}
static double degrees(Bound *b, const char *n, double usual, double hi) {
    Star *s = b->s;
    double v = real(b, n, usual);
    if (!BAD && !(fabs(v) <= hi)) star_fail(s, "%s is in degrees, up to %g, not %g", call_what(b, n), hi, v);
    return v;
}
static uint32_t number(Bound *b, const char *n, uint32_t usual, uint32_t hi) {
    Star *s = b->s;
    uint32_t v = count(b, n, usual, 0);
    if (!BAD && v > hi) star_fail(s, "%s is up to %i, not %i", call_what(b, n), (int64_t)hi, (int64_t)v);
    return v;
}
static double or(double v, double usual) { return v > 0. ? v : usual; }

void call_maw(FleshOf *f, Bound *b, RSpan span) {
    Star *s = b->s;
    RGraft g = {.at = placed(f, b), .span = span};
    RMaw o = {0};
    o.wide = metres(b, "wide", 5.);
    o.high = metres(b, "high", 5.);
    o.deep = metres(b, "deep", 5.);
    o.turn = degrees(b, "turn", 0., 360.);
    o.lip = metres(b, "lip", 0.2);
    o.teeth = number(b, "teeth", 26, 120);
    o.rows = number(b, "rows", 1, 4);
    o.long_ = metres(b, "long", 1.);
    o.bend = degrees(b, "bend", 48., 170.);
    o.uneven = from_0(b, "uneven", 0.5, 1.);
    o.missing = from_0(b, "missing", 0.06, 1.);
    o.tongue = metres(b, "tongue", 3.);
    o.flesh = text(b, "flesh", "Flesh");
    o.fang = text(b, "fang", "Fang");
    g.both = flag(b, "both", false);
    g.seed = count(b, "seed", 1, 0);
    double drawn = from_0(b, "drawn", 0.6, 1.);
    if (BAD) return;
    // The skin round it is creased toward it, as round any hole in one.
    if (drawn > 0.) {
        double w = most(o.wide, o.high);
        RHideRecipe h = {.kind = {true, recipe_words("drawn")}, .much = drawn, .both = g.both, .seed = g.seed, .span = span};
        ADD(h.at, g.at);
        if (w > 0.) h.size = (RRealOpt){true, w * 0.5};
        ADD(f->f->hides, h);
    }
    g.what = (RGraftWhat){.is = GRAFT_WHAT_MAW, .maw = o};
    ADD(f->f->grafts, g);
}
void call_eye(FleshOf *f, Bound *b, RSpan span) {
    Star *s = b->s;
    RGraft g = {.at = placed(f, b), .span = span};
    RGraftEye e = {0};
    e.size = metres(b, "size", 0.6);
    e.open = from_0(b, "open", 0.75, 1.);
    e.sunk = from_0(b, "sunk", 0.35, 1.);
    e.turn = degrees(b, "turn", 0., 360.);
    e.ball = text(b, "ball", "Eyeball");
    e.flesh = text(b, "flesh", "Flesh");
    e.kind = text(b, "kind", "");
    e.color = dye(b, "eye() `color`");
    if (!BAD && e.kind.n) {
        const char *all[GLOBE_KINDS];
        GlobeEye is;
        for (size_t i = 0; i < GLOBE_KINDS; i++) all[i] = globe_kinds[i].name;
        if (!globe_kind(call_say(s, "%.*s", (int)e.kind.n, e.kind.p), &is)) { none_such(s, "eye", "kind", e.kind, all, GLOBE_KINDS, ""); return; }
    }
    for (size_t i = 0; i < f->f->grafts.n && !BAD; i++) {
        const RGraftWhat *had = &AT(f->f->grafts, i).what;
        if (had->is != GRAFT_WHAT_EYE || !recipe_alike(had->eye.ball, e.ball) || (recipe_alike(had->eye.kind, e.kind) && had->eye.color.is == e.color.is && !memcmp(&had->eye.color.v, &e.color.v, sizeof e.color.v))) continue;
        star_fail(s, "eye(): another here looks otherwise and is painted as %q too: give this one a ball= of its own", e.ball);
    }
    g.both = flag(b, "both", false);
    g.seed = count(b, "seed", 1, 0);
    g.what = (RGraftWhat){.is = GRAFT_WHAT_EYE, .eye = e};
    if (!BAD) ADD(f->f->grafts, g);
}
void call_crust(FleshOf *f, Bound *b, RSpan span) {
    Star *s = b->s;
    if (!has_body(f)) { star_fail(s, "crust() needs a body: call it after human(), beast(), cap() and egg(), or base()"); return; }
    RCrust c = {.kind = text(b, "kind", "plates")};
    if (BAD) return;
    const char *all[8];
    double usual[2], u[2];
    size_t n = 0;
    bool found = false;
    for (; call_crust_kind(n, &SPOT(all, n), u); n++) if (recipe_is(c.kind, all[n])) { found = true; copy(usual, u, sizeof u); }
    if (!found) { none_such(s, "crust", "kind", c.kind, all, n, ""); return; }
    if (!has(b, "at")) { star_fail(s, "crust() needs a place or a list of them: at=[\"shoulders\", \"elbows\", \"head:.6@0\"]"); return; }
    double high = tall(f);
    c.size = or(metres(b, "size", 0.5), usual[0] * high);
    if (!BAD && c.size < 0.004 * high) star_fail(s, "crust() `size` is metres across a plate: %g is as fine as sand; bumps that small are f.skin(\"warts\")", c.size);
    c.thick = or(metres(b, "thick", 0.2), usual[1] * c.size / usual[0]);
    if (!BAD && c.thick > c.size) star_fail(s, "%s", call_say(s, "crust() `thick` is %.3f m on plates %.3f m across: up to as thick as they are wide; for what stands out further say spikes= and long=", c.thick, c.size));
    c.much = from_0(b, "much", 0.5, 1.);
    c.spikes = from_0(b, "spikes", recipe_is(c.kind, "plates") ? 0.3 : 0., 1.);
    c.long_ = or(metres(b, "long", 1.), 0.085 * high);
    c.reach = or(metres(b, "reach", 3.), 0.10 * high);
    c.color = dye(b, "crust() `color`");
    c.mat = text(b, "mat", "Bone");
    RGraft g = {.what = {.is = GRAFT_WHAT_CRUST, .crust = c}, .span = span};
    g.both = flag(b, "both", false);
    g.seed = count(b, "seed", 1, 0);
    RTexts at = names(b, "at", "");
    for (size_t i = 0; i < at.n && !BAD; i++) {
        g.at = AT(at, i);
        if (!listed(g.at, LIST_PLACES)) {
            D3 from, way;
            CallList l = call_list_of(LIST_PLACES);
            if (!call_on_skin_place(g.at)) none_such(s, "crust", "place", g.at, l.p, l.n, ON_BONE);
            else if (!f->f->base) look(s, f, g.at, &from, &way);
        }
        if (!BAD) ADD(f->f->grafts, g);
    }
}
void call_horn(FleshOf *f, Bound *b, RSpan span) {
    Star *s = b->s;
    RGraftHorn h = {.kind = text(b, "kind", "horn")};
    if (BAD) return;
    const char *all[8];
    double k[4], u[4];                         // long, thick, bend, lean
    size_t n = 0;
    bool found = false;
    for (; call_horn_kind(n, &SPOT(all, n), u); n++) if (recipe_is(h.kind, all[n])) { found = true; copy(k, u, sizeof u); }
    if (!found) { none_such(s, "horn", "kind", h.kind, all, n, ""); return; }
    RGraft g = {.at = text(b, "at", ""), .span = span};
    if (BAD) return;
    bool tips = recipe_is(g.at, "hands") || recipe_is(g.at, "feet"), head = recipe_is(g.at, "brow") || recipe_is(g.at, "temples") || recipe_is(g.at, "crown");
    if (!tips && !head) g.at = placed(f, b);
    double high = tall(f);
    h.long_ = or(metres(b, "long", 5.), k[0] * high);
    // A longer one is a thicker one.
    h.thick = or(metres(b, "thick", 1.), k[1] * pow(h.long_ / (k[0] * high), 0.7) * high);
    if (!BAD && h.thick > h.long_ * 1.5) star_fail(s, "%s", call_say(s, "horn() `thick` is %.3f m across at the root and it is only %.3f m long: that is a wart, f.skin(\"warts\")", h.thick, h.long_));
    h.to = maybe_text(b, "to");
    h.many = number(b, "many", h.to.is ? 7 : 1, 200);
    if (!BAD && h.many > 1 && !h.to.is && !tips) star_fail(s, "horn() `many` stand in a row from `at` to another place: say that too, to=\"spine_05:.5@180\"");
    if (!BAD && h.to.is && !call_on_skin_place(h.to.v)) star_fail(s, "horn() `to` is a place on the skin as `at` is, \"spine_05:.5@180\", not %q", h.to.v);
    h.bend = degrees(b, "bend", k[2], 700.);
    h.turn = degrees(b, "turn", tips ? 180. : 0., 360.);
    h.lean = degrees(b, "lean", tips ? 0. : k[3], 85.);
    h.uneven = from_0(b, "uneven", h.many > 1 ? 0.35 : 0., 1.);
    h.mat = text(b, "mat", "Horn");
    g.both = flag(b, "both", tips || head);
    g.seed = count(b, "seed", 1, 0);
    g.what = (RGraftWhat){.is = GRAFT_WHAT_HORN, .horn = h};
    if (!BAD) ADD(f->f->grafts, g);
}
