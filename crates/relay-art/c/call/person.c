// src/star_human.rs in C: `f.human(...)`, `f.hair(...)` and the bones of a body, what it is told written down as the recipe has it.
#include "call/figure.h"
#include "human/head.h"
#include "human/make.h"

const char *const call_HUMAN[20] = {"kind", "height", "masc", "muscle", "weight", "age", "legs", "arms", "shoulders", "hips", "head", "neck", "hands", "feet", "hunch", "face", "seed", "tris", "brows", "without"};
const char *call_ended(Star *s, Text t) { char *o = star_room(s, t.n + 1); copy(o, t.p, t.n); return o; }

// ---- as the recipe has it, and as c/human does
static Text kept(const char *t) { return recipe_words(t ? t : ""); }
static void noted(Star *s, const HumanRecipe *h, RHumanRecipe *o) {
    *o = (RHumanRecipe){.kind = kept(h->kind), .height = h->height, .masc = h->masc, .muscle = h->muscle, .weight = h->weight, .age = h->age, .legs = h->legs, .arms = h->arms, .shoulders = h->shoulders, .hips = h->hips,
        .head = h->head, .neck = h->neck, .hands = h->hands, .feet = h->feet, .hunch = h->hunch, .tris = h->tris, .brows = h->brows, .seed = h->seed, .bare_brow = h->bare_brow, .bare_lid = h->bare_lid, .plain_eyes = h->plain_eyes};
    for (size_t i = 0; i < FACE_SLIDERS; i++) ADD(o->face, h->face[i]);
}
HumanRecipe call_human_made(Star *s, const RHumanRecipe *h) {
    HumanRecipe o = {.kind = call_ended(s, h->kind), .height = h->height, .masc = h->masc, .muscle = h->muscle, .weight = h->weight, .age = h->age, .legs = h->legs, .arms = h->arms, .shoulders = h->shoulders, .hips = h->hips,
        .head = h->head, .neck = h->neck, .hands = h->hands, .feet = h->feet, .hunch = h->hunch, .tris = h->tris, .brows = h->brows, .seed = h->seed, .bare_brow = h->bare_brow, .bare_lid = h->bare_lid, .plain_eyes = h->plain_eyes, .has_hair = h->hair.is};
    for (size_t i = 0; i < FACE_SLIDERS && i < h->face.n; i++) o.face[i] = AT(h->face, i);
    if (h->hair.is) { const RHumanHair *r = &h->hair.v; o.hair = (HumanHair){call_ended(s, r->style), call_ended(s, r->mat), r->color.is, r->color.v, r->long_, r->thick, r->seed, r->beard, r->tris}; }
    for (size_t i = 0; i < h->shapes.n; i++) ADD(o.shapes, call_ended(s, AT(h->shapes, i)));
    for (size_t i = 0; i < h->without.n; i++) ADD(o.without, call_ended(s, AT(h->without, i)));
    for (size_t i = 0; i < h->fat.n; i++) {
        const RHumanFat *r = &AT(h->fat, i); HumanFat f = {.at = call_ended(s, r->at), .much = r->much, .sag = r->sag, .has_folds = r->folds.is, .folds = r->folds.v, .has_lobe = r->lobe.is, .line = r->span.line};
        const RHumanLobe *l = &r->lobe.v;
        if (r->lobe.is) f.lobe = (HumanLobe){d3(l->from.c[0], l->from.c[1], l->from.c[2]), d3(l->from.c[3], l->from.c[4], l->from.c[5]), l->wide, l->drop, l->both};
        ADD(o.fat, f);
    }
    return o;
}

/// What the call says over its kind's usual.
void call_human(Bound *b, RHumanRecipe *out) {
    Star *s = b->s; HumanRecipe h = {0}; Text kind = text(b, "kind", "human"); const Val *p; size_t n = 0;
    if (BAD) return;
    if (!human_of(call_ended(s, kind), &h)) {
        const char *near = star_nearest(s, kind, human_KINDS, HUMAN_KINDS);
        if (near) star_fail(s, "human() has no kind %q; did you mean %q?", kind, recipe_words(near)); else star_fail(s, "human() has no kind %q; there are %t", kind, call_listed(s, human_KINDS, HUMAN_KINDS));
        return;
    }
    // ---- somebody, then what is said of them in words, then the numbers, which have the last say
    uint32_t seed = count(b, "seed", 0, 0);
    if (BAD) return;
    if (seed) human_someone(&h, seed);
    bool ages = has(b, "age"); Val face = got(b, "face"), words = {0};
    if (given(face)) {
        if (is_text(face)) words = face;
        else if (face.kind == V_DICT) {
            words = star_get(s, face, star_text(s, T("words")));
            if (given(words) && !is_text(words)) { star_fail(s, "human() `face` \"words\" is a text: {\"words\": \"old, gaunt\", \"nose_long\": .5}"); return; }
        } else { star_fail(s, "human() `face` is a few words (\"old, gaunt, broken nose\"), or sliders: {\"nose_long\": .5}"); return; }
        if (given(words)) {
            bool aged = false; const char *why = NULL;
            if (!human_say(store(s)->m, &h, call_ended(s, star_lower(s, said(words))), call_near(s), &aged, &why)) { star_fail(s, "%s", why); return; }
            ages |= aged;
        }
    }
    for (size_t i = 0; i < BODY_SLIDERS; i++) {
        const BodySlider *k = &human_BODY[i];
        if (!has(b, k->name)) continue;
        double v = real(b, k->name, 0.);
        if (BAD) return;
        if (!among(v, k->least, k->most)) { star_fail(s, "human() `%s` is from %g to %g, not %g%s", k->name, k->least, k->most, v, k->most <= 1. ? " (0.5 is the usual)" : ""); return; }
        #define IS(word) !strcmp(k->name, word)
        *(IS("masc") ? &h.masc : IS("muscle") ? &h.muscle : IS("weight") ? &h.weight : IS("age") ? &h.age : IS("legs") ? &h.legs : IS("arms") ? &h.arms : IS("shoulders") ? &h.shoulders : IS("hips") ? &h.hips
            : IS("head") ? &h.head : IS("neck") ? &h.neck : IS("hunch") ? &h.hunch : &h.hands) = v;
    }
    if (h.hunch > 0. && !brute_of(h.kind)) { star_fail(s, "human() `hunch` bends the back of an orc, an ogre or a troll, not of a %s: for a person who stands bent, pose(spine_03=(20, 0, 0), ...)", h.kind); return; }
    h.feet = within(real(b, "feet", h.feet), 0.5, 2.);
    // A child's usual height: about 75 cm and 6.3 cm a year.
    if (ages && !has(b, "height") && h.age < 18. && (recipe_is(kind, "human") || recipe_is(kind, "child") || recipe_is(kind, "toon"))) h.height = least(0.76 + 0.063 * h.age, most(h.height, 1.7));
    h.height = real(b, "height", h.height);
    if (!BAD && !among(h.height, 0.1, 30.)) star_fail(s, "human() `height` is in metres: %g is not a height", h.height);
    h.tris = (uint32_t)within(real(b, "tris", (double)h.tris), 0., 300000.);
    if (!BAD && h.tris < 4000) star_fail(s, "human() `tris` is 4000 at least: a face and ten fingers need them. For fewer, done(lods=[.3]) thins the whole");
    h.brows = flag(b, "brows", true);
    if (BAD) return;
    if (face.kind == V_DICT && star_items(s, face, &p, &n)) for (size_t i = 0; i < n; i++) {
        Text k = said(p[i]); size_t at = 0, many = 0; const char *some = "";
        if (recipe_is(k, "words")) continue;
        while (at < FACE_SLIDERS && !recipe_is(k, human_FACE[at])) at++;
        if (at == FACE_SLIDERS) {
            const char *near = star_nearest(s, k, human_FACE, FACE_SLIDERS);
            // `nose` begins four of them, none more likely than another.
            for (size_t j = 0; j < FACE_SLIDERS && k.n > 2; j++) if (strlen(human_FACE[j]) >= k.n && !memcmp(human_FACE[j], k.p, k.n)) some = call_say(s, "%s%s%s", some, many++ ? ", " : "", human_FACE[j]);
            if (many > 1) star_fail(s, "human() `face` has no slider %q; did you mean one of %s?", k, some);
            else if (near) star_fail(s, "human() `face` has no slider %q; did you mean %q?", k, recipe_words(near));
            else star_fail(s, "human() `face` has no slider %q; there are %t", k, call_listed(s, human_FACE, FACE_SLIDERS));
            return;
        }
        Text t = show(s, recipe_way_Text(), &k); double v = num(s, star_get(s, face, p[i]), call_say(s, "human() `face` %.*s", TX(t)));
        if (!BAD && !among(v, -1.5, 1.5)) star_fail(s, "human() `face` %q is from -1 to 1 (0 is the usual), at most 1.5, not %g", k, v);
        if (BAD) return;
        h.face[at] = v;
    }
    noted(s, &h, out);
}

RHumanHair call_human_hair(Bound *b, RD3Opt color) {
    Star *s = b->s; RHumanHair o = {.color = color}; bool is = false; static const char *const SHARES[] = {"long", "thick"}; double share[2] = {1., 1.};
    o.style = text(b, "style", "");
    for (size_t i = 0; i < 10; i++) is |= recipe_is(o.style, tress_STYLES[i]);
    if (!is && !BAD) {
        const char *near = star_nearest(s, o.style, tress_STYLES, 10);
        if (near) star_fail(s, "hair() has no style %q; did you mean %q?", o.style, recipe_words(near)); else star_fail(s, "hair() has no style %q of solid locks; there are %t. Without solid= it is by the strand, and has more", o.style, call_listed(s, tress_STYLES, 10));
    }
    o.tris = (uint32_t)within(real(b, "tris", recipe_is(o.style, "bob") || recipe_is(o.style, "long") ? 9000. : 6000.), 500., 60000.);
    o.mat = text(b, "mat", "Hair");
    for (int i = 0; i < 2; i++) { share[i] = real(b, SHARES[i], 1.); if (!BAD && !among(share[i], 0.2, 3.)) star_fail(s, "hair() `%s` is times the usual, .2 to 3, not %g", SHARES[i], share[i]); }
    o.long_ = share[0]; o.thick = share[1]; o.seed = count(b, "seed", 1, 0); o.beard = within(real(b, "beard", 0.), 0., 1.);
    return o;
}

/// The bones of a body as the recipe's own.
void call_human_bones(Star *s, const RHumanRecipe *r, RSpan at, RBoneRecipes *out) {
    HumanRecipe h = call_human_made(s, r); SkelBones all = {0}; const char *why = NULL;
    if (!human_bones(store(s)->m, &h, &all, &why)) { star_fail(s, "%s", why); return; }
    for (size_t i = 0; i < all.n; i++) {
        SkelBone b = AT(all, i); RBoneRecipe one = {.name = recipe_words(b.name), .at = {.is = SPOT_AT, .at = wide(b.at)}, .span = at};
        if (!human_keeps(&h, b.name)) continue;
        if (b.on) one.parent = (RTextOpt){true, recipe_words(b.on)};
        ADD(*out, one);
    }
}
