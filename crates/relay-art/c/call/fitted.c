// src/star_fitted.rs in C: `f.shoes(...)` and `f.gloves(...)`: made on the feet and hands that wear them. A kind has its own measures, and any of
// them can be said again.
#include "call/clothes.h"
#include "glove/kinds.h"
#include "shoe/kinds.h"

const char *const call_SHOES[23] = {"kind", "mat", "trim", "high", "sole", "heel", "shape", "platform", "toe", "long", "loose", "slouch", "cuff", "laces", "straps", "cap", "lugs", "stitch", "mats", "lift", "tuck", "hide", "fine"};
const char *const call_GLOVES[14] = {"kind", "mat", "trim", "cuff", "flare", "thick", "fingers", "straps", "pads", "stitch", "mats", "tuck", "hide", "fine"};

static const char *meant(Star *s, Text name, const char *const *names, size_t n) { const char *near = BAD ? NULL : star_nearest(s, name, names, n); return near ? call_say(s, "; did you mean \"%s\"?", near) : ""; }
/// A number that was said, within what it may be.
static RRealOpt size(Bound *b, const char *n, double lo, double hi) { return has(b, n) ? (RRealOpt){true, call_among(b->s, call_what(b, n), real(b, n, 0.), lo, hi)} : (RRealOpt){0}; }
static RBoolOpt yes(Bound *b, const char *n) { return has(b, n) ? (RBoolOpt){true, flag(b, n, true)} : (RBoolOpt){0}; }
static RU32Opt straps(Bound *b, uint32_t most_) {
    if (!has(b, "straps")) return (RU32Opt){0};
    uint32_t n = count(b, "straps", 0, 0);
    if (n > most_) star_fail(b->s, "%s is at most %i, not %i", call_what(b, "straps"), (int64_t)most_, (int64_t)n);
    return (RU32Opt){true, n};
}
/// `mats=`: materials by what they are of, each of `parts`.
static void mats(Bound *b, const char *const *parts, RTextOpt *out, size_t n) {
    Star *s = b->s; Val v = got(b, "mats"); const Val *k; size_t many = 0; const char *what = call_what(b, "mats");
    if (!given(v) || BAD) return;
    if (strcmp(star_type(v), "dict")) { star_fail(s, "%s is a dict of materials by what they are of: {\"%s\": \"Name\"}; it may name %t", what, parts[0], call_listed(s, parts, n)); return; }
    if (!star_items(s, v, &k, &many)) return;
    for (size_t i = 0; i < many; i++) {
        Val m = star_get(s, v, k[i]); size_t p = 0;
        if (!is_text(k[i]) || !is_text(m)) { star_fail(s, "%s has names and materials, both text, not `%v`", what, is_text(k[i]) ? m : k[i]); return; }
        while (p < n && !recipe_is(said(k[i]), parts[p])) p++;
        if (p == n) { star_fail(s, "%s has no part %q%s: it may name %t", what, said(k[i]), meant(s, said(k[i]), parts, n), call_listed(s, parts, n)); return; }
        out[p] = (RTextOpt){true, said(m)};
    }
}
/// `names` and what else each kind is called.
typedef struct { const char *name, *const *also; } Known;
static void unknown(Star *s, const char *what, Text name, const Known *kinds, size_t n) {
    const char **all = star_room(s, n * 4 * sizeof *all), **own = star_room(s, n * sizeof *own); size_t many = 0;
    for (size_t i = 0; i < n; i++) { own[i] = all[many++] = kinds[i].name; for (int k = 0; k < 3 && kinds[i].also[k]; k++) all[many++] = kinds[i].also[k]; }
    star_fail(s, "no kind of %s named %q%s. Kinds: %t", what, name, meant(s, name, all, many), call_listed(s, own, n));
}
static const char *ended(Star *s, Text t) { return memchr(t.p ? t.p : "", 0, t.n) ? "\1" : call_ended(s, t); }      // a name with a zero in it is none
static const char *first_of(Bound *b, const char *const *names, size_t n) { for (size_t i = 0; i < n; i++) if (has(b, names[i])) return names[i]; return NULL; }
/// One of these, where it was said.
static RTextOpt one_of(Bound *b, const char *n, const char *const *all, size_t many) {
    Star *s = b->s; RTextOpt t = maybe_text(b, n);
    if (!t.is || BAD) return t;
    for (size_t i = 0; i < many; i++) if (recipe_is(t.v, all[i])) return t;
    star_fail(s, "%s is one of %t, not %q%s", call_what(b, n), call_listed(s, all, many), t.v, meant(s, t.v, all, many));
    return t;
}

void call_shoes(RFigureRecipe *f, Bound *b, RSpan at) {
    static const char *const NOT_OPEN[] = {"heel", "shape", "platform", "loose", "slouch", "cuff", "laces", "cap", "lift", "tuck"}, *const NOT_COURT[] = {"loose", "slouch", "cuff", "laces", "straps", "tuck"};
    static const char *const PARTS[] = {"sole", "heel", "lining", "lace", "metal", "thread"};
    Star *s = b->s; Text name = text(b, "kind", ""); RTextOpt m[COUNT(PARTS)] = {0}; const char *not;
    if (BAD) return;
    const ShoeKind *k = shoe_kind(ended(s, name));
    if (!k) { Known all[SHOE_KINDS]; for (size_t i = 0; i < SHOE_KINDS; i++) all[i] = (Known){shoe_KINDS[i].name, shoe_KINDS[i].also}; unknown(s, "shoe", name, all, SHOE_KINDS); return; }
    if (f->shoes.n) { star_fail(s, "%t has shoes on already", f->name); return; }
    // What would change nothing is not taken in silence.
    if (shoe_open(k)) {
        size_t skip = shoe_tall(k) ? 3 : 0;
        if ((not = first_of(b, NOT_OPEN + skip, COUNT(NOT_OPEN) - skip))) {
            if (skip) star_fail(s, "%s does nothing to a %s, a bed on a high heel with straps: it takes heel, shape, platform, high, sole, toe, long, straps, lugs and trim", call_what(b, not), k->name);
            else star_fail(s, "%s does nothing to a sandal, a flat bed with straps: it takes high, sole, toe, long, straps, lugs and trim; one on a high heel is a heeled_sandal", call_what(b, not));
            return;
        }
    }
    RTextOpt toe = one_of(b, "toe", shoe_TOES, SHOE_TOES);
    if (BAD) return;
    if (shoe_court(k) && (not = first_of(b, NOT_COURT, COUNT(NOT_COURT)))) {
        star_fail(s, "%s does nothing to a %s, which ends over the toes and under the ankle: it takes heel, shape, platform, sole, toe, long, high, cap and trim", call_what(b, not), k->name);
        return;
    }
    RTextOpt shape = one_of(b, "shape", shoe_SHAPES, SHOE_SHAPES);
    mats(b, PARTS, m, COUNT(PARTS));
    RShoesRecipe o = {.kind = recipe_words(k->name), .mat = text(b, "mat", ""), .under = m[0], .post = m[1], .lining = m[2], .lace = m[3], .metal = m[4], .thread = m[5], .shape = shape, .toe = toe, .after = f->parts.n, .span = at};
    o.trim = maybe_text(b, "trim"); o.platform = size(b, "platform", 0., 0.12); o.high = size(b, "high", -0.08, 1.7); o.sole = size(b, "sole", 0.002, 0.12); o.heel = size(b, "heel", 0.002, 0.24); o.ahead = size(b, "long", 0., 0.15);
    o.loose = size(b, "loose", 0., 0.06); o.slouch = size(b, "slouch", 0., 1.); o.cuff = size(b, "cuff", 0., 0.25); o.laces = yes(b, "laces"); o.straps = straps(b, 6); o.cap = yes(b, "cap"); o.lugs = yes(b, "lugs"); o.stitch = flag(b, "stitch", true);
    o.lift = size(b, "lift", 0., 0.2); o.tuck = yes(b, "tuck"); o.hide = flag(b, "hide", true); RRealOpt fine = size(b, "fine", 0.3, 3.); o.fine = fine.is ? fine.v : 1.;
    if (!BAD) ADD(f->shoes, o);
}
void call_gloves(RFigureRecipe *f, Bound *b, RSpan at) {
    static const char *const PARTS[] = {"lining", "metal", "thread"};
    Star *s = b->s; Text name = text(b, "kind", ""); RTextOpt m[COUNT(PARTS)] = {0};
    if (BAD) return;
    const GloveKind *k = glove_kind(ended(s, name));
    if (!k) { Known all[GLOVE_KINDS]; for (size_t i = 0; i < GLOVE_KINDS; i++) all[i] = (Known){glove_KINDS[i].name, glove_KINDS[i].also}; unknown(s, "glove", name, all, GLOVE_KINDS); return; }
    if (f->gloves.n) { star_fail(s, "%t has gloves on already", f->name); return; }
    mats(b, PARTS, m, COUNT(PARTS));
    RGlovesRecipe o = {.kind = recipe_words(k->name), .mat = text(b, "mat", ""), .lining = m[0], .metal = m[1], .thread = m[2], .after = f->parts.n, .span = at};
    o.trim = maybe_text(b, "trim"); o.cuff = size(b, "cuff", 0.01, 0.3); o.flare = size(b, "flare", 0., 0.12); o.thick = size(b, "thick", 0.0005, 0.02); o.fingers = size(b, "fingers", 0.2, 1.); o.straps = straps(b, 3); o.pads = yes(b, "pads");
    o.stitch = flag(b, "stitch", true); o.tuck = yes(b, "tuck"); o.hide = flag(b, "hide", true); RRealOpt fine = size(b, "fine", 0.3, 3.); o.fine = fine.is ? fine.v : 1.;
    if (!BAD) ADD(f->gloves, o);
}
