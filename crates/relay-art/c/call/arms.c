// `forge.axe(..)` and its kin in a recipe: src/star_arms.rs, weapons as kits, what they are painted with, where hands hold them and what
// of them moves. `forge.hold` and `forge.rig` wait for a Figure here.
#include "call/forged.h"
#include "mats/mats.h"

#define IS(text, word) recipe_is(text, word)
static const char *const DRESS[] = {"plain", "fine", "ornate"}, *const FIELDS_[] = {"plain", "halves", "quarters", "cross", "chevron", "bands", "rays"};
static int fine_of(const RArm *a) { return IS(a->dress, "ornate") ? 2 : IS(a->dress, "fine") ? 1 : 0; }

/// A weapon as a call asks for it, by its table: every option after the first three is a number or a word of that.
static Val asked(Star *s, const char *weapon, const char *const *names, size_t n, const Val *a) {
    BOUND(b);
    if (!star_bind(s, &b, weapon, names, n, 0, a[0], a[1])) return WRONG_;
    Mem *m = store(s)->m; ArmWords kinds = forge_arm_kinds(m, weapon, false); Text kind = text(&b, "kind", kinds.p[0]); RArm arm;
    if (BAD) return WRONG_;
    if (!forge_arm(m, weapon, kind, &arm)) {
        ArmWords all = forge_arm_kinds(m, weapon, true); const char *near = star_nearest(s, kind, all.p, all.n); Text list = call_listed(s, kinds.p, kinds.n);
        if (near) STOP("no kind of %s named %q; did you mean %q?. Kinds: %t", weapon, kind, recipe_words(near), list);
        STOP("no kind of %s named %q. Kinds: %t", weapon, kind, list);
    }
    arm.dress = forged_word(&b, "dress", T("plain"), DRESS, COUNT(DRESS));
    arm.detail = forged_within(&b, "detail", 1., 0.1, 4.);
    ForgeNum num;
    for (size_t i = 0; forge_arm_num(weapon, i, &num); i++) for (size_t k = 0; k < arm.nums.n; k++) if (IS(arm.nums.p[k].a, num.name)) arm.nums.p[k].b = forged_within(&b, num.name, arm.nums.p[k].b, num.lo, num.hi);
    const char *const *of; size_t many; const char *word;
    for (size_t i = 0; (word = forge_arm_word(weapon, i, &of, &many)); i++) for (size_t k = 0; k < arm.words.n; k++) if (IS(arm.words.p[k].a, word)) arm.words.p[k].b = forged_word(&b, word, arm.words.p[k].b, of, many);
    return BAD ? WRONG_ : forged_kit(s, (RForgedThing){.is = FORGED_THING_ARM, .arm = NEW(RArm, arm)});
}
#define WEAPON(name, ...) CALL(arms_##name) { UNUSED_; static const char *const names[] = {"kind", "dress", "detail", __VA_ARGS__}; return asked(s, #name, names, COUNT(names), a); }
WEAPON(axe, "long", "edge", "reach", "thick", "ground", "haft", "wrap", "poll", "top")
WEAPON(mace, "long", "head", "thick", "flanges", "haft", "wrap")
WEAPON(hammer, "long", "head", "face", "beak", "thick", "haft", "wrap", "top")
WEAPON(spear, "long", "blade", "wide", "thick", "haft", "wrap", "foot")
WEAPON(halberd, "long", "blade", "wide", "spike", "thick", "haft", "wrap", "foot")
WEAPON(dagger, "long", "wide", "thick", "across", "grip", "wrap")
WEAPON(bow, "long", "brace", "wide", "draw", "arrow", "wrap")
WEAPON(arrow, "long", "thick", "vane")
WEAPON(crossbow, "long", "span", "cocked", "bolt", "prod")
WEAPON(staff, "long", "thick", "stone", "haft", "wrap")
WEAPON(shield, "wide", "tall", "bow", "thick", "boss", "face", "rim")

static const RArm *arm_of_shape(const RShape *at, Xf *xf) {
    if (at->is != SHAPE_SOLID) return NULL;
    const RSolid *o = at->solid;
    if (o->is == SOLID_MODEL) { *xf = xf_none(); return o->model->is == OP_FORGED && o->model->forged.what.is == FORGED_THING_ARM ? o->model->forged.what.arm : NULL; }
    if (o->is != SOLID_MOVED) return NULL;
    Xf in; const RArm *a = arm_of_shape(&o->moved.of, &in);
    if (a) *xf = xf_after(&o->moved.xf, &in);
    return a;
}
/// The weapon a kit was made as, and where the kit has been moved to since. NULL: it is none.
static const RArm *arm_in(Val v, Xf *xf) {
    const CallKit *k = held(v, &call_KIT); const RArm *a = NULL;
    for (size_t i = 0; k && i < k->parts.n && !a; i++) a = arm_of_shape(&k->parts.p[i].shape, xf);
    return a;
}
static const RArm *weapon(Bound *b, const char *what, Xf *xf) {
    Val v = got(b, "weapon"); const RArm *a = arm_in(v, xf);
    if (!a) star_fail(b->s, "%s takes a weapon such as forge.axe(\"bearded\"), not %v", what, v);
    return a;
}
static bool light(Star *s, const RArm *a, ForgeWeapon *w) { const char *why = forge_weapon(store(s)->m, a, true, w); if (why) star_fail(s, "%s", why); return !why; }
static Val spot(Star *s, V3 p, const Xf *xf) { D3 at = wide(xf ? xf_point(xf, p) : p); return star_tuple(s, (const Val[]){star_num(at.c[0]), star_num(at.c[1]), star_num(at.c[2])}, 3); }

CALL(arms_grips) {
    UNUSED_;
    OPTIONS(b, "grips", 1, "weapon");
    Xf xf; const RArm *arm = weapon(&b, "grips()", &xf); ForgeWeapon w; Val o = star_dict(s);
    if (!arm || !light(s, arm, &w)) return WRONG_;
    for (size_t i = 0; i < w.points.n; i++) { Val at = spot(s, w.points.p[i].at, &xf), rot = spot(s, w.points.p[i].rot, NULL); star_put(s, o, star_text(s, recipe_words(w.points.p[i].name)), star_tuple(s, (const Val[]){at, rot}, 2)); }
    return BAD ? WRONG_ : o;
}
CALL(arms_moving) {
    UNUSED_;
    OPTIONS(b, "moving", 1, "weapon", "name");
    Xf xf; const RArm *arm = weapon(&b, "moving()", &xf); ForgeWeapon w; Val o = star_dict(s); ArmWords all = {0}, own = {0}; const char *is = NULL;
    if (!arm || !light(s, arm, &w)) return WRONG_;
    for (size_t i = 0; i < w.joints.n; i++) {
        const char *n = w.joints.p[i].name; bool has_one = false;
        for (size_t k = 0; k < w.on.n; k++) has_one |= !strcmp(w.on.p[k], n);
        ADD(all, n);
        if (has_one) { ADD(own, n); star_put(s, o, star_text(s, recipe_words(n)), spot(s, w.joints.p[i].at, &xf)); }
    }
    if (!has(&b, "name")) return BAD ? WRONG_ : o;
    Text name = text(&b, "name", ""); bool whole = false;
    if (BAD) return WRONG_;
    for (size_t i = 0; i < all.n && !is; i++) if (IS(name, all.p[i])) is = all.p[i];
    if (!is) {
        if (!all.n) STOP("moving(): nothing on it moves");
        const char *near = star_nearest(s, name, all.p, all.n); Text list = call_listed(s, all.p, all.n);
        if (near) STOP("moving(): it has no moving part %q; did you mean %q?; it has %t", name, recipe_words(near), list);
        STOP("moving(): it has no moving part %q; it has %t", name, list);
    }
    for (size_t i = 0; i < own.n; i++) whole |= !strcmp(own.p[i], is);
    if (!whole) STOP("moving(): %q is a bone its limb bends on, not a part of its own; there are %t", recipe_words(is), call_listed(s, own.p, own.n));
    RArm one = *arm; one.piece = (RTextOpt){true, recipe_words(is)};
    return forged_kit(s, (RForgedThing){.is = FORGED_THING_ARM, .arm = NEW(RArm, one)});
}

static RD3Opt hue(Bound *b, const char *n) { Val v = got(b, n); return given(v) ? (RD3Opt){true, call_color(b->s, v, call_what(b, n))} : (RD3Opt){0}; }
static RD3Opt hexed(const char *c) { RD3Opt o = {true, {0}}; call_hex(recipe_words(c), &o.v); return o; }
static const char *carved_as(const RArm *a) {
    #define KIND(w) IS(a->kind, w)
    #define FOR(w) IS(a->weapon, w)
    if (FOR("axe")) return KIND("hatchet") || KIND("felling") ? "acanthus" : KIND("francisca") ? "cross" : KIND("broad") ? "rose" : "knot";
    if (FOR("halberd")) return KIND("poleaxe") ? "rose" : KIND("bill") ? "acanthus" : "lily";
    return FOR("bow") ? "knot" : FOR("shield") ? "lily" : FOR("staff") ? "moon" : "acanthus";
}
/// The stone is no picture: how light goes through it.
static void gem(Star *s, Bound *b, const RArm *a) {
    // What a wizard has put in it shines a little.
    bool staff = FOR("staff"), lit = staff && fine_of(a) > 0 && (KIND("orb") || KIND("crescent")); RStuffs *all = &store(s)->stuffs; RSpan span = here(s); RStuff o = {0};
    RD3Opt glow = hue(b, "glow"); if (!glow.is && lit) glow = hexed("#1d6fae");
    RD3Opt tone = hue(b, "gem");
    if (!tone.is && glow.is) { tone = glow; for (int k = 0; k < 3; k++) tone.v.c[k] = fmin(glow.v.c[k] * 0.9 + 0.05, 1.); }
    if (!tone.is) tone = hexed(staff ? "#58b4ec" : "#c4142c");
    RRealOpt power = {0}; if (glow.is) power = (RRealOpt){true, real(b, "power", has(b, "glow") ? 2.5 : 0.7)};
    if (BAD) return;
    if (!store(s)->help->ready(s, T("gem"), &o)) { star_fail(s, "there is no gem"); return; }
    o.name = T("Gem"); o.color = tone; o.depth = (RRealOpt){true, staff ? KIND("orb") ? 0.060 : KIND("crystal") ? 0.045 : 0.034 : 0.022}; o.glow = glow; o.power = power; o.span = span;
    for (size_t i = 0; i < all->n; i++) if (IS(all->p[i].name, "Gem")) return;
    ADD(*all, o);
}
CALL(arms_paint) {
    UNUSED_;
    // A gun has a finish of its own, said where it is made.
    Val of_gun = {0};
    if (forged_gun_paint(s, a, &of_gun)) return of_gun;
    OPTIONS(b, "paint", 1, "weapon", "wear", "dirt", "age", "trim", "wood", "leather", "color", "second", "field", "engrave", "gem", "glow", "power", "seed");
    Val v = got(&b, "weapon"); Xf xf; const RArm *arm = arm_in(v, &xf); ForgePaints p = {0};
    if (!arm) STOP("paint() is for a gun or another weapon of forge, such as forge.gun(\"pistol\") or forge.axe(\"bearded\"), not %v", v);
    int fine = fine_of(arm); bool shield = IS(arm->weapon, "shield"), dressed = shield && fine > 0;
    #define BY_FINE(x, y, z) ((const __typeof__(x)[]){x, y, z}[fine])
    Text trim = forged_word(&b, "trim", recipe_words(BY_FINE((const char *)"iron", "brass", "gold")), forge_trims, FORGE_N_TRIMS);
    for (size_t i = 0; i < FORGE_N_TRIMS; i++) if (IS(trim, forge_trims[i])) { p.trim = i; break; }
    Val wood = got(&b, "wood");
    if (is_text(wood) && !(said(wood).n && said(wood).p[0] == '#')) {
        const MatsKinds *k = mats_kinds; size_t n = 0; bool is = false;
        while (strcmp(k->name, "wood")) k++;
        for (; n < COUNT(k->kinds) && k->kinds[n]; n++) is |= IS(said(wood), k->kinds[n]);
        if (!is) star_fail(s, "%s is one of %t, or a colour, not %q", call_what(&b, "wood"), call_listed(s, k->kinds, n), said(wood));
        p.kind = (RTextOpt){true, said(wood)};
    } else p.wood = hue(&b, "wood");
    Val cut = got(&b, "engrave");
    if (!given(cut)) { if (fine == 2) p.engrave = (RTextOpt){true, recipe_words(carved_as(arm))}; }
    else if (cut.kind == V_BOOL) { if (cut.i) p.engrave = (RTextOpt){true, T("acanthus")}; }
    else p.engrave = (RTextOpt){true, forged_word(&b, "engrave", T("acanthus"), call_FAMILIES.of, call_FAMILIES.n)};
    p.wear = forged_within(&b, "wear", BY_FINE(0.5, 0.35, 0.2), 0., 1.);
    p.dirt = forged_within(&b, "dirt", BY_FINE(0.45, 0.3, 0.2), 0., 1.);
    p.age = forged_within(&b, "age", BY_FINE(0.4, 0.25, 0.15), 0., 1.);
    p.seed = count(&b, "seed", 1, 0);
    p.leather = hue(&b, "leather");
    p.color = hue(&b, "color"); if (!p.color.is && dressed) p.color = hexed(fine == 1 ? "#641714" : "#182e50");
    p.second = hue(&b, "second"); if (!p.second.is) p.second = hexed("#bfac82");
    p.field = forged_word(&b, "field", !dressed ? T("plain") : IS(arm->kind, "round") ? T("rays") : fine == 1 ? T("quarters") : T("cross"), FIELDS_, COUNT(FIELDS_));
    if (has(&b, "field") && !p.color.is) star_fail(s, "%s is drawn on paint: say color= too", call_what(&b, "field"));
    if (has(&b, "field") && !shield) star_fail(s, "%s is for a shield", call_what(&b, "field"));
    if (BAD) return WRONG_;
    Mem *m = store(s)->m; ForgeMats mats = forge_mats(m, &(RForgedThing){.is = FORGED_THING_ARM, .arm = NEW(RArm, *arm)}); Val o = star_dict(s); bool stone = false;
    for (size_t i = 0; i < mats.n; i++) { RLayers l = {0}; stone |= !strcmp(mats.p[i].name, "Gem"); if (forge_arm_paint(m, arm, mats.p[i].name, &p, &l)) star_put(s, o, star_text(s, recipe_words(mats.p[i].name)), call_mat(s, l)); }
    if (stone) gem(s, &b, arm);
    return BAD ? WRONG_ : o;
}

const Native forged_ARMS[] = {TAKES("axe", arms_axe), TAKES("mace", arms_mace), TAKES("hammer", arms_hammer), TAKES("spear", arms_spear), TAKES("halberd", arms_halberd), TAKES("dagger", arms_dagger), TAKES("bow", arms_bow), TAKES("arrow", arms_arrow),
    TAKES("crossbow", arms_crossbow), TAKES("staff", arms_staff), TAKES("shield", arms_shield), TAKES("paint", arms_paint), TAKES("grips", arms_grips), TAKES("moving", arms_moving)};
const size_t forged_N_ARMS = COUNT(forged_ARMS);
