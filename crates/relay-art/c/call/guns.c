// `forge.gun(..)` in a recipe: src/star_gun.rs. And `figure.gun(..)`, one that moves (worn.h).
#include "call/worn.h"

#define IS(text, word) recipe_is(text, word)
static const char *const KINDS[] = {"pistol", "revolver", "rifle", "shotgun", "smg", "sniper", "flintlock", "scifi", "western", "pump"};
/// What else a kind is called.
static const char *const CALLED[][2] = {{"cowboy", "western"}, {"sixshooter", "western"}, {"six-shooter", "western"}, {"single action", "western"}, {"single-action", "western"}, {"handgun", "pistol"}, {"machine pistol", "smg"},
    {"musket pistol", "flintlock"}, {"assault rifle", "rifle"}, {"carbine", "rifle"}, {"double barrel", "shotgun"}, {"double-barrel", "shotgun"}, {"side by side", "shotgun"}, {"pump shotgun", "pump"}, {"pump-action", "pump"},
    {"pump action", "pump"}, {"pump-action shotgun", "pump"}, {"pump action shotgun", "pump"}, {"shotgun pump", "pump"}, {"riot gun", "pump"}, {"laser", "scifi"}, {"blaster", "scifi"}};
static const char *const LENGTHS[] = {"short", "usual", "long"}, *const BARRELS[] = {"plain", "heavy", "fluted", "ribbed", "octagon"}, *const STOCKS[] = {"none", "fixed", "skeleton", "wire", "classic"}, *const ACTIONS[] = {"break", "pump"},
    *const GRIPS[] = {"polymer", "rubber", "wood", "ivory"}, *const FINISHES[] = {"black", "blued", "steel", "tan", "olive", "white", "gold"}, *const DETAILS[] = {"low", "game", "high"},
    *const FITS[] = {"scope", "reddot", "silencer", "foregrip", "torch", "sling", "longmag", "bipod"}, *const WORN[] = {"new", "used", "worn", "old"};
static const double WEARS[] = {0.06, 0.35, 0.62, 0.9};
typedef struct { const char *const *p; size_t n; } Names;
#define NAMES(...) ((Names){(const char *const[]){__VA_ARGS__}, COUNT(((const char *const[]){__VA_ARGS__}))})

static bool among_these(Text t, Names of) { for (size_t i = 0; i < of.n; i++) if (IS(t, of.p[i])) return true; return false; }
static void not_one(Star *s, const char *what, const char *more, Text v, Names all) {
    const char *near = star_nearest(s, v, all.p, all.n); Text list = call_listed(s, all.p, all.n);
    if (near) star_fail(s, "%s%s is one of %t, not %q; did you mean %q?", what, more, list, v, recipe_words(near)); else star_fail(s, "%s%s is one of %t, not %q", what, more, list, v);
}
#define WORD(n, usual, list) forged_word(b, n, recipe_words(usual), list, COUNT(list))
/// A word of a list that only some kinds have.
static Text own_word(Bound *b, const char *n, const char *usual, Names all, Text kind, Names own) {
    Star *s = b->s; Text v = forged_word(b, n, recipe_words(usual), all.p, all.n);
    if (!BAD && !among_these(v, own)) star_fail(s, "%s: a %t takes %t, not %q", call_what(b, n), kind, call_listed(s, own.p, own.n), v);
    return v;
}
/// Several words, or one; in one order, so the same words in another are the same gun.
static RTexts words(Bound *b, const char *n, Names usual, Names all) {
    Star *s = b->s; Val v = got(b, n); const Val *p = &v; size_t many = 1; RTexts out = {0};
    if (!given(v)) { for (size_t i = 0; i < usual.n; i++) ADD(out, recipe_words(usual.p[i])); return out; }
    if (!is_text(v) && !star_a_list(s, v, call_what(b, n), &p, &many)) return out;
    for (size_t i = 0; i < many; i++) if (!is_text(p[i])) { star_fail(s, "%s is words: %t; not %v", call_what(b, n), call_listed(s, all.p, all.n), p[i]); return out; }
    for (size_t i = 0; i < many; i++) if (!among_these(said(p[i]), all)) { not_one(s, call_what(b, n), "", said(p[i]), all); return out; }
    for (size_t a = 0; a < all.n; a++) for (size_t i = 0; i < many; i++) if (IS(said(p[i]), all.p[a])) { ADD(out, recipe_words(all.p[a])); break; }
    return out;
}
static Names takes(Text kind) {
    static const char *const PISTOL[] = {"reddot", "silencer", "torch", "longmag"}, *const REVOLVER[] = {"scope", "reddot"}, *const SHOTGUN[] = {"reddot", "sling"}, *const PUMP[] = {"reddot", "sling", "longmag"},
        *const SMG[] = {"scope", "reddot", "silencer", "torch", "sling", "longmag"}, *const SCIFI[] = {"scope", "reddot", "foregrip", "torch", "sling", "longmag"};
    static const struct { const char *kind; Names of; } ALL[] = {{"pistol", {PISTOL, 4}}, {"revolver", {REVOLVER, 2}}, {"rifle", {FITS, 8}}, {"shotgun", {SHOTGUN, 2}}, {"pump", {PUMP, 3}}, {"smg", {SMG, 6}}, {"sniper", {FITS, 8}}, {"scifi", {SCIFI, 6}}};
    for (size_t i = 0; i < COUNT(ALL); i++) if (IS(kind, ALL[i].kind)) return ALL[i].of;
    return (Names){NULL, 0};
}

static const char *const N[] = {"kind", "length", "barrel", "stock", "grip", "finish", "wear", "seed", "fit", "detail", "action"};
/// The gun a call says, or the one it was given that was made already.
static bool gun(Bound *b, RGun *out) {
    Star *s = b->s; const RForgedThing *made = forged_in(got(b, "kind"), FORGED_THING_GUN); RGun g = {0};
    if (made) {
        for (size_t i = 1; i < COUNT(N); i++) if (has(b, N[i])) { star_fail(s, "%s: this gun is made already; say it where it is made, forge.gun(.., %s=..)", call_what(b, N[i]), N[i]); return false; }
        *out = *made->gun;
        return true;
    }
    Text kind = star_lower(s, text(b, "kind", "pistol")); bool alias = false;
    if (BAD) return false;
    for (size_t i = 0; i < COUNT(CALLED) && !alias; i++) if ((alias = IS(kind, CALLED[i][0]))) kind = recipe_words(CALLED[i][1]);
    if (!alias) kind = WORD("kind", "pistol", KINDS);
    if (BAD) return false;
    // A shotgun is one that breaks open or one with a pump, whichever name it is asked for by.
    if (has(b, "action")) {
        if (!IS(kind, "shotgun") && !IS(kind, "pump")) { star_fail(s, "%s is a shotgun's: \"break\" or \"pump\"; a %t has its own", call_what(b, "action"), kind); return false; }
        kind = IS(WORD("action", "break", ACTIONS), "pump") ? T("pump") : T("shotgun");
        if (BAD) return false;
    }
    // How each looks when nothing more is said.
    bool sniper = IS(kind, "sniper"), side = IS(kind, "pistol") || IS(kind, "revolver") || IS(kind, "western") || IS(kind, "flintlock"), broad = IS(kind, "shotgun") || IS(kind, "pump"), wood = broad || (side && !IS(kind, "pistol"));
    const char *stock = broad ? "classic" : IS(kind, "rifle") ? "fixed" : IS(kind, "smg") ? "wire" : sniper ? "skeleton" : "none", *grip = wood ? "wood" : IS(kind, "scifi") ? "rubber" : "polymer";
    const char *finish = IS(kind, "flintlock") ? "steel" : wood ? "blued" : sniper ? "olive" : IS(kind, "scifi") ? "white" : "black";
    static const char *const FAR[] = {"scope", "bipod"}; Names can = takes(kind);
    g.kind = kind;
    g.fit = words(b, "fit", (Names){FAR, sniper ? 2 : 0}, (Names){FITS, COUNT(FITS)});
    for (size_t i = 0; i < g.fit.n && !BAD; i++) if (!among_these(g.fit.p[i], can)) {
        if (!can.n) star_fail(s, "%s: nothing goes on a %t, not %q either", call_what(b, "fit"), kind, g.fit.p[i]);
        else star_fail(s, "%s: a %t takes %t, not %q", call_what(b, "fit"), kind, call_listed(s, can.p, can.n), g.fit.p[i]);
    }
    static const char *const CLASH[][3] = {{"scope", "reddot", "on top"}, {"foregrip", "bipod", "under the barrel"}};
    for (size_t i = 0; i < 2 && !BAD; i++) {
        bool one = false, two = false;
        for (size_t k = 0; k < g.fit.n; k++) { one |= IS(g.fit.p[k], CLASH[i][0]); two |= IS(g.fit.p[k], CLASH[i][1]); }
        if (one && two) star_fail(s, "%s: %q and %q both go %s: one of them", call_what(b, "fit"), recipe_words(CLASH[i][0]), recipe_words(CLASH[i][1]), CLASH[i][2]);
    }
    if (BAD) return false;
    Val wear = got(b, "wear"); g.wear = 0.35;
    if (is_text(wear)) { size_t i = 0; while (i < COUNT(WORN) && !IS(said(wear), WORN[i])) i++; if (i < COUNT(WORN)) g.wear = WEARS[i]; else not_one(s, call_what(b, "wear"), ", when a word,", said(wear), (Names){WORN, COUNT(WORN)}); }
    else if (given(wear)) g.wear = forged_within(b, "wear", 0.35, 0., 1.);
    Text length = WORD("length", "usual", LENGTHS);
    g.length = IS(length, "short") ? 0.78 : IS(length, "long") ? 1.24 : 1.;
    g.barrel = own_word(b, "barrel", IS(kind, "revolver") ? "ribbed" : "plain", (Names){BARRELS, COUNT(BARRELS)}, kind, IS(kind, "pistol") ? NAMES("plain", "ribbed") : IS(kind, "flintlock") || IS(kind, "western") ? NAMES("plain", "octagon") : (Names){BARRELS, COUNT(BARRELS)});
    g.stock = own_word(b, "stock", stock, (Names){STOCKS, COUNT(STOCKS)}, kind, (Names){STOCKS, side ? 1 : COUNT(STOCKS)});
    g.grip = WORD("grip", grip, GRIPS);
    g.finish = WORD("finish", finish, FINISHES);
    g.detail = WORD("detail", "game", DETAILS);
    g.seed = count(b, "seed", 1, 0);
    *out = g;
    return !BAD;
}

Val forged_gun(CALL_ARGS) {
    UNUSED_;
    BOUND(b); RGun g;
    if (!star_bind(s, &b, "gun", N, COUNT(N), 0, a[0], a[1]) || !gun(&b, &g)) return WRONG_;
    return forged_kit(s, (RForgedThing){.is = FORGED_THING_GUN, .gun = NEW(RGun, g)});
}
/// The gun a fitting is made on.
static bool under(Star *s, Val args, Val more, RGun *g) { Bound whole; return star_bind(s, &whole, "fitting", N, COUNT(N), 0, args, more) && gun(&whole, g); }
/// What goes on a gun by itself, to pick up or to lie on a bench: as it is on the gun it is made for.
Val forged_fitting(CALL_ARGS) {
    UNUSED_;
    static const char *const FIT[] = {"scope", "reddot", "silencer", "foregrip", "bipod", "torch"}, *const WORDS_[] = {"kind", "on", "finish", "wear", "detail", "seed"};
    BOUND(b); RGun g;
    if (!star_bind(s, &b, "fitting", WORDS_, COUNT(WORDS_), 1, a[0], a[1])) return WRONG_;
    const Text what = forged_word(&b, "kind", T("scope"), FIT, COUNT(FIT)), on = forged_word(&b, "on", T("rifle"), KINDS, COUNT(KINDS));
    if (!BAD && IS(what, "bipod") && IS(on, "sniper")) star_fail(s, "%s: a sniper's bipod is a part of it: on=\"rifle\" is one that comes off", call_what(&b, "on"));
    if (BAD) return WRONG_;
    // The gun is made as any other, with that on it, and then left out.
    const Val one = star_text(s, what), args = star_tuple(s, NULL, 0); Val more = star_dict(s);
    star_put(s, more, star_text(s, T("kind")), star_text(s, on)); star_put(s, more, star_text(s, T("fit")), star_list(s, &one, 1));
    for (size_t i = 2; i < COUNT(WORDS_); i++) if (has(&b, WORDS_[i])) star_put(s, more, star_text(s, recipe_words(WORDS_[i])), got(&b, WORDS_[i]));
    if (BAD || !under(s, args, more, &g)) return WRONG_;
    g.only = (RTextOpt){true, T("fitting")};
    return forged_kit(s, (RForgedThing){.is = FORGED_THING_GUN, .gun = NEW(RGun, g)});
}
bool forged_gun_paint(Star *s, const Val *a, Val *out) {
    const Val *p; size_t n; static const char *const names[] = {"gun"};
    if (!star_items(s, a[0], &p, &n)) return false;
    const RForgedThing *t = forged_in(n ? p[0] : star_get(s, a[1], star_text(s, T("gun"))), FORGED_THING_GUN);
    if (!t) return false;
    BOUND(b); *out = WRONG_;
    if (!star_bind(s, &b, "paint", names, 1, 1, a[0], a[1])) return true;
    (void)got(&b, "gun");
    RTextMats all = forge_gun_paint(store(s)->m, t->gun); Val o = star_dict(s);
    for (size_t i = 0; i < all.n; i++) star_put(s, o, star_text(s, all.p[i].a), call_mat(s, all.p[i].b.layers));
    *out = BAD ? WRONG_ : o;
    return true;
}

static const char *const CLIPS[] = {"fire", "reload", "inspect"};
const char *const call_GUN[15] = {"kind", "length", "barrel", "stock", "grip", "finish", "wear", "seed", "fit", "detail", "action", "clips", "size", "lods", "still"};
static RPart part(Star *s, const RGun *g, uint8_t of, const char *mat, RSpan at) {
    RShape shape = solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_FORGED, .forged = {{.is = FORGED_THING_GUN, .gun = NEW(RGun, *g)}, of}})});
    return (RPart){.shape = shape, .mat = recipe_words(mat), .xf = xf_none(), .uv = recipe_uv(&shape), .uvscale = 1., .span = at};
}
void call_gun(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; Mem *m = store(s)->m; RGun g; uint32_t size = 0; Reals lods = {0}; const double AO = 0.04, SHARP = 50.;
    if (!gun(b, &g)) return;
    RTexts which = words(b, "clips", (Names){CLIPS, 3}, (Names){CLIPS, 3});
    if (has(b, "size")) { size = count(b, "size", 2048, 256); if ((size & (size - 1)) || size > 8192) star_fail(s, "%s is 256, 512, 1024, 2048, 4096 or 8192, not %i", call_what(b, "size"), (int64_t)size); }
    if (!has(b, "lods")) { ADD(lods, 0.5); ADD(lods, 0.2); }
    else { const Val *p; size_t n = 0; if (star_a_list(s, got(b, "lods"), call_what(b, "lods"), &p, &n)) for (size_t i = 0; i < n; i++) ADD(lods, num(s, p[i], "gun() `lods`")); }
    for (size_t i = 0; i < lods.n; i++) if (lods.p[i] <= 0. || lods.p[i] >= 1.) star_fail(s, "gun() `lods` are shares of the triangles, such as [.5, .2]");
    RTextOpt still = maybe_text(b, "still");
    if (BAD) return;
    if (f->base || f->human || f->beast || f->bones.n || f->parts.n) { star_fail(s, "gun() makes the whole of a figure and %t has a body already. For one in a hand: f.add(forge.gun(%q), at=\"hand_r\")", f->name, g.kind); return; }
    RBoneRecipes bones = forge_gun_bones(m, &g, at); ForgeStuffs of = forge_gun_stuffs(m, &g);
    for (size_t i = 0; i < bones.n; i++) ADD(f->bones, bones.p[i]);
    for (size_t i = 0; i < of.n; i++) {
        RGun own = g; own.only = (RTextOpt){true, recipe_words(of.p[i].joint)};
        ADD(f->parts, (RWorn){.part = part(s, &own, of.p[i].part, of.p[i].mat, at), .bone = own.only});
    }
    for (size_t i = 0; i < which.n; i++) ADD(f->clips, forge_gun_clip(m, &g, call_say(s, "%.*s", (int)which.p[i].n, which.p[i].p), at));
    f->texture = NEW(RTexture, forge_gun_texture(m, &g, size, at));
    f->done = NEW(RFinish, (RFinish){.ao = AO, .sharp = SHARP, .lods = lods});
    if (!still.is) return;
    RAssetRecipes *all = &store(s)->recipe.assets; RAssetRecipe a = {.name = still.v, .span = at}; RHullBoxs hulls = forge_gun_hulls(m, &g); ForgeMats mats = forge_mats(m, &(RForgedThing){.is = FORGED_THING_GUN, .gun = &g});
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, still.v)) { star_fail(s, "an asset named %q was already started", still.v); return; }
    if (call_no_name(still.v)) { star_fail(s, "%s is a file name: letters, digits and _ (%q)", call_what(b, "still"), still.v); return; }
    for (size_t i = 0; i < mats.n; i++) ADD(a.parts, part(s, &g, mats.p[i].part, mats.p[i].name, at));
    a.hulls = hulls;
    a.done = NEW(RDone, (RDone){.collide = {.is = COLLIDE_BOXES}, .ao = AO, .sharp = SHARP, .lods = lods});
    a.texture = NEW(RTexture, forge_gun_texture(m, &g, size, at));
    ADD(*all, a);
}
