// `tex.body(f, ...)`: all that a person human() made, or a beast, is painted with, by material. The `body` of src/star_tex.rs, and what it asks
// of a figure (`human_of` to `hairs` of src/star_figure.rs). Where a face has its lips and lids is read off c/human, the coats are c/stuff's.
#include "call/bird.h"
#include "call/figure.h"
#include "human/speak.h"
#include "call/hair.h"
#include "beast/pelt.h"
#include "groom/groom.h"
#include "human/head.h"
#include "serpent/line.h"

static bool skin_of(void *of, Mem *m, const LooksPlain *how, RLayers *out) {
    MatsLook l = mats_usual(); (void)of;
    l.color = (RD3Opt){true, how->color}; l.wear = how->wear; l.dirt = how->dirt; l.rough = (RRealOpt){true, how->rough}; l.scale = how->scale; l.seed = how->seed;
    return mats_made(m, T("skin"), &l, out);
}
/// A person as its paint knows it.
static bool known(Star *s, const HumanRecipe *h, LooksPerson *out) {
    Mem *m = store(s)->m; SkelBones all = {0}; const char *why = NULL; RHumanFace *face; bool belly = false;
    static const char *const FINGER[5][3] = {{"thumb_01_l", "thumb_02_l", "thumb_03_l"}, {"index_01_l", "index_02_l", "index_03_l"}, {"middle_01_l", "middle_02_l", "middle_03_l"}, {"ring_01_l", "ring_02_l", "ring_03_l"}, {"pinky_01_l", "pinky_02_l", "pinky_03_l"}};
    if (!human_bones(m, h, &all, &why)) { star_fail(s, "%s", why); return false; }
    if (!store(s)->lore) store(s)->lore = skull_lore(m, 1);
    face = NEW(RHumanFace, whole_face(m, store(s)->lore, h, all, 1));
    HandFrame palm = hand_frame(all); FootFrame sole = foot_frame(m, h, all, body_scale(all), 1); Digits digits = hand_digits(h, all);
    for (size_t i = 0; i < h->fat.n; i++) belly |= AT(h->fat, i).much > 0.6 && !strcmp(AT(h->fat, i).at, "belly");
    *out = (LooksPerson){.masc = h->masc, .weight = h->weight, .age = h->age, .old = human_old(h), .young = human_young(h), .brow_of = lash_brow_of(h), .brow_full = lash_brow_full(h), .eye_fold = human_face(h, "eye_fold"), .own = human_own(h),
        .brute = brute_of(h->kind) != NULL, .scanned = skull_scanned(h), .caged = cast_caged(h), .trunk = !human_lacks(h, "trunk"), .belly = belly, .close = speak_close(h), .face = face, .scale = body_scale(all),
        .hand = body_bone(all, "hand_l"), .lowerarm = body_bone(all, "lowerarm_l"), .upperarm = body_bone(all, "upperarm_l"), .thigh = body_bone(all, "thigh_l"), .calf = body_bone(all, "calf_l"), .foot = body_bone(all, "foot_l"),
        .ball = body_bone(all, "ball_l"), .neck = body_bone(all, "neck_01"), .pelvis = body_bone(all, "pelvis"), .spine = body_bone(all, "spine_01"),
        .palm = {palm.wrist, palm.side, palm.long_, palm.up, palm.k}, .sole = {.ankle = sole.ankle, .k = sole.k}};
    memcpy(out->sole.toes, sole.toes, sizeof sole.toes);
    for (int i = 0; i < 5; i++) {
        for (int k = 0; k < 3; k++) out->finger[i][k] = body_bone(all, FINGER[i][k]);
        memcpy(out->digits[i].at, digits.c[i].at, sizeof digits.c[i].at); out->digits[i].nail = digits.c[i].nail; out->digits[i].thick = digits.c[i].thick;
    }
    return true;
}
static Val painted(Star *s, const RTextMats *all) {
    Val o = star_dict(s);
    for (size_t i = 0; i < all->n && !BAD; i++) star_put(s, o, star_text(s, all->p[i].a), call_mat(s, all->p[i].b.layers));
    return BAD ? WRONG_ : o;
}

// ---- what is said
static double part(Bound *b, const char *n, double usual) { Star *s = b->s; double v = real(b, n, usual); if (!BAD && !among(v, 0., 1.)) star_fail(s, "%s is from 0 to 1, not %g", call_what(b, n), v); return v; }
static RD3Opt hue(Bound *b, const char *n) { return has(b, n) && !star_failed(b->s) ? (RD3Opt){true, call_color(b->s, got(b, n), call_say(b->s, "body() `%s`", n))} : (RD3Opt){0}; }
static RD3Opt tone(Bound *b, const char *n) { return has(b, n) && !star_failed(b->s) ? (RD3Opt){true, call_tone(b->s, got(b, n), call_say(b->s, "body() `%s`", n))} : (RD3Opt){0}; }
static RD3Opt first(RD3Opt a, RD3Opt b) { return a.is ? a : b; }
static D3 or_hex(Star *s, RD3Opt c, const char *hex) { return c.is ? c.v : call_color(s, star_text(s, recipe_words(hex)), "a colour"); }
/// Lower-case `of` anywhere in it, in small letters or large.
static bool holds(Text t, const char *of) {
    size_t n = strlen(of);
    for (size_t i = 0; i + n <= t.n; i++) { size_t k = 0; while (k < n && (t.p[i + k] | 32) == of[k]) k++; if (k == n) return true; }
    return false;
}
static bool armed(const RFigureRecipe *f) {
    for (size_t i = 0; i < f->clothes.n; i++) if (holds(f->clothes.p[i].mat, "mail") || holds(f->clothes.p[i].mat, "chain")) return true;
    return f->plates.n > 0;
}
static bool shirted(const RFigureRecipe *f) {
    for (size_t i = 0; i < f->parts.n; i++) {
        const RClothFall *c = call_garb_fall(&f->parts.p[i].part.shape);
        if (c && c->cut.is == CUT_WEAR && !c->cut.wear->open.is && (recipe_is(c->cut.wear->kind, "shirt") || recipe_is(c->cut.wear->kind, "tshirt") || recipe_is(c->cut.wear->kind, "dress"))) return true;
    }
    return false;
}

/// Snakes and the like of serpent(): their skin and all that is in their mouths. False: it has none, or told.
static bool serpents(Bound *b, RFigureRecipe *f, RTextMats *out) {
    Star *s = b->s; Mem *m = store(s)->m; RSerpents all = {0}; SerpentLooks l = {.wear = .25, .seed = count(b, "seed", 1, 0)}; bool good = false; const SerpentKind *first_ = NULL;
    for (size_t i = 0; i < f->parts.n; i++) { const RSerpentPiece *p = serpent_of(&f->parts.p[i].part.shape); if (p && p->piece == SERPENT_SKIN && !recipe_is(p->of.kind, "row")) ADD(all, p->of); }
    if (!all.n) return false;
    l.coat = text(b, "coat", ""); l.color = hue(b, "skin"); l.eyes = hue(b, "eyes"); l.drawn = maybe_text(b, "pattern");
    static const char *const NONE[] = {"hair", "lips", "brows", "blush", "stubble", "freckles", "scalp", "rough", "under", "top", "nose", "mane", "horn", "marks"};
    for (size_t i = 0; i < COUNT(NONE); i++) if (has(b, NONE[i])) star_fail(s, "body() `%s` is not a serpent()'s: it has coat, skin, eyes, pattern, seed", NONE[i]);
    const char *drawn[16], *coats[8]; size_t n = 0, many = 0;
    while (serpent_DRAWN[n] && n < COUNT(drawn)) { drawn[n] = serpent_DRAWN[n]; n++; }
    if (!BAD && l.drawn.is) call_word(s, l.drawn.v, drawn, n, "body() `pattern`");
    for (size_t i = 0; i < all.n && !BAD && !good; i++) { D3 c; if (!first_) first_ = serpent_kind(all.p[i].kind); good = serpent_colour(&all.p[i], &l, &c); }
    while (many < COUNT(coats) && first_ && first_->coats[many]) { coats[many] = first_->coats[many]; many++; }
    if (!BAD && !good) call_word(s, l.coat, coats, many, "body() `coat`");
    if (BAD) return false;
    // What is seen through is a stuff, not a paint.
    for (size_t i = 0; i < all.n; i++) {
        D3 c; bool there = false; RStuffs *of = &store(s)->stuffs; SerpentLooks usual = l; RStuff x = {.name = T("Slime"), .rough = {true, .06}, .glass = .86, .ior = {true, 1.33}, .depth = {true, all.p[i].thick * 1.3}, .span = here(s)};
        if (serpent_kind(all.p[i].kind)->form != SERPENT_SLIME) continue;
        for (size_t k = 0; k < of->n; k++) there |= recipe_is(of->p[k].name, "Slime");
        if (!serpent_colour(&all.p[i], &l, &c)) { usual.coat = T(""); (void)serpent_colour(&all.p[i], &usual, &c); }
        x.color = (RD3Opt){true, c};
        if (!there) ADD(*of, x);
    }
    return serpent_painted(m, all.p, all.n, &l, out);
}

CALL(tex_body) {
    UNUSED_;
    static const char *const BEASTS[] = {"coat", "pattern", "nose", "mane", "horn", "marks", "beak", "legs"};
    OPTIONS(b, "body", 1, "on", "skin", "eyes", "hair", "lips", "brows", "blush", "stubble", "freckles", "scalp", "rough", "seed", "under", "top", "coat", "pattern", "nose", "mane", "horn", "marks", "beak", "legs");
    Val on = got(&b, "on"); RFigureRecipe *f = held(on, &call_FIGURE) ? call_figure(s, on) : NULL; Mem *m = store(s)->m; RTextMats out = {0}; const char *why = NULL;
    if (f && f->bird) { call_bird_looks(&b, f->bird, &out); return BAD ? WRONG_ : painted(s, &out); }
    if (f && f->beast) {
        LooksPelt k = {0}; RBeast of; LooksBeast looks;
        if (has(&b, "beak") || has(&b, "legs")) STOP("body() `%s` is a bird's; a beast has coat, pattern, eyes, nose, mane, horn, marks, rough, seed", has(&b, "beak") ? "beak" : "legs");
        call_beast_looks(&b, f->beast, &k);
        if (BAD) return WRONG_;
        if (!beast_painted(m, f->beast, &of, &why) || !beast_looks(&of, &looks)) STOP("%s", why ? why : "not a beast");
        looks_beast(m, &looks, &k, &out);
        return painted(s, &out);
    }
    if (f && serpents(&b, f, &out)) return painted(s, &out);
    if (BAD) return WRONG_;
    for (size_t i = 0; i < COUNT(BEASTS); i++) if (has(&b, BEASTS[i])) STOP("body() `%s` is a beast's or a bird's; a person has skin, eyes, hair, lips, brows, blush, stubble, freckles", BEASTS[i]);
    if (!f) f = call_figure(s, on);
    if (!f) return WRONG_;
    if (!f->human) STOP("body() paints a body that human() made: call it after %t.human(...), .beast(...), .bird(...) or .serpent(...). For another skin there is tex.like(\"skin\")", f->name);
    const HumanRecipe h = call_human_made(s, f->human); LooksSkin k = {0}; LooksPerson who; bool scalped = false, stubbled = false, quilted, top; D3 skin, eyes; RD3Opt strands = {0}, browed = {0}, own_skin = {0}, own_eyes = {0};
    // Strands bring their own colour: the skin under them has only a shade of it.
    for (size_t i = 0; i < f->grooms.n; i++) {
        const RGroomRecipe *g = &f->grooms.p[i]; bool scalp = groom_scalp(&g->style); RD3Opt c = {g->look.said, wide(g->look.color)};
        scalped |= scalp; stubbled |= recipe_is(g->kind, "stubble");
        if (scalp) strands = first(strands, c);
        if (recipe_is(g->kind, "brows")) browed = first(browed, c);
    }
    bool brute = snout_colours(h.kind, &skin, &eyes);
    if (brute) { own_skin = (RD3Opt){true, skin}; own_eyes = (RD3Opt){true, eyes}; }
    // Said or not, one is painted on a body that is not grown, whatever is over it. An ogre has breeches of hide and no more.
    quilted = !brute && armed(f);
    top = has(&b, "top") ? flag(&b, "top", true) : h.age < 18. || (!brute && !shirted(f));
    if (BAD) return WRONG_;
    if (!top && h.age < 18.) STOP("body() `top` is always there on a body younger than 18: leave it out");
    k.skin = or_hex(s, first(hue(&b, "skin"), own_skin), "#c68a6b");
    k.eyes = or_hex(s, first(hue(&b, "eyes"), own_eyes), "#5d6b3f");
    k.hair = or_hex(s, first(first(tone(&b, "hair"), strands), f->human->hair.is ? f->human->hair.v.color : (RD3Opt){0}), "#3a2618");
    k.lips = hue(&b, "lips");
    k.brows = first(tone(&b, "brows"), browed);
    k.fine_brows = h.brows && h.bare_brow;
    k.blush = part(&b, "blush", 0.5);
    k.stubble = part(&b, "stubble", stubbled ? 0.6 : 0.);
    k.freckles = part(&b, "freckles", 0.);
    k.scalp = part(&b, "scalp", f->human->hair.is || scalped ? 0.9 : 0.);
    k.rough = part(&b, "rough", 0.5);
    k.under = or_hex(s, hue(&b, "under"), brute ? "#4b3423" : quilted ? "#94836a" : "#6b7078");
    k.top = top; k.quilted = quilted; k.seed = count(&b, "seed", 1, 0);
    if (BAD) return WRONG_;
    if (!f->hairs.is) f->hairs = (RD3OptRealOpt){true, {k.brows, stubbled ? 0. : k.stubble}};
    if (!known(s, &h, &who)) return WRONG_;
    if (!looks_person(m, &who, &k, &(const LooksHelp){NULL, skin_of}, &out)) STOP("no skin");
    return painted(s, &out);
}
const Native call_BODIES[] = {TAKES("body", tex_body)};
const size_t call_N_BODIES = COUNT(call_BODIES);
