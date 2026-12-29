// `forge.axe(..)` and its kin in a recipe: src/star_arms.rs, weapons as kits, what they are painted with, where hands hold them and what
// of them moves; in a figure's hand, and on a figure of its own (worn.h).
#include "call/worn.h"
#include "mats/mats.h"

#define IS(text, word) recipe_is(text, word)
#define TX(t) (int)(t).n, (t).p                                             // for %.*s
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

/// A sword as these take one: a dagger with a longer blade. It is painted and held as they are, and made by forge.sword().
static const RArm *sworn(Star *s, const RSword *of) {
    RArm a = {.weapon = T("dagger"), .kind = T("sword"), .dress = T("ornate"), .detail = 1.};
    ADD(a.nums, ((RTextReal){T("grip"), of->grip})); ADD(a.nums, ((RTextReal){T("long"), of->long_}));
    return NEW(RArm, a);
}
static bool is_sword(const RArm *a) { return IS(a->kind, "sword"); }
static double num_of(const RArm *a, const char *n) { for (size_t i = 0; i < a->nums.n; i++) if (IS(a->nums.p[i].a, n)) return a->nums.p[i].b; return 0.; }
static const RArm *arm_of_shape(Star *s, const RShape *at, Xf *xf) {
    if (at->is != SHAPE_SOLID) return NULL;
    const RSolid *o = at->solid;
    if (o->is == SOLID_MODEL && o->model->is == OP_FORGED && o->model->forged.what.is == FORGED_THING_SWORD) { *xf = xf_none(); return sworn(s, o->model->forged.what.sword); }
    if (o->is == SOLID_MODEL) { *xf = xf_none(); return o->model->is == OP_FORGED && o->model->forged.what.is == FORGED_THING_ARM ? o->model->forged.what.arm : NULL; }
    if (o->is != SOLID_MOVED) return NULL;
    Xf in; const RArm *a = arm_of_shape(s, &o->moved.of, &in);
    if (a) *xf = xf_after(&o->moved.xf, &in);
    return a;
}
/// The weapon a kit was made as, and where the kit has been moved to since. NULL: it is none.
static const RArm *arm_in(Star *s, Val v, Xf *xf) {
    const CallKit *k = held(v, &call_KIT); const RArm *a = NULL;
    for (size_t i = 0; k && i < k->parts.n && !a; i++) a = arm_of_shape(s, &k->parts.p[i].shape, xf);
    return a;
}
static const RArm *weapon(Bound *b, const char *what, Xf *xf) {
    Val v = got(b, "weapon"); const RArm *a = arm_in(b->s, v, xf);
    if (!a) star_fail(b->s, "%s takes a weapon such as forge.axe(\"bearded\")%s, not %v", what, !strcmp(what, "hold()") ? " or forge.sword(\"arming\")" : "", v);
    return a;
}
static bool light(Star *s, const RArm *a, ForgeWeapon *w) {
    if (is_sword(a)) {
        // Its origin is where the blade leaves the guard, its grip below that. A long one has room for the other hand.
        const float grip = (float)num_of(a, "grip"), under = 0.010f; Mem *m = store(s)->m; const bool two = grip > 0.17f;
        *w = (ForgeWeapon){0};
        PUSH(m, w->points, ((ArmPoint){"grip_r", "weapon", v3(0.f, 0.f, -under - (two ? 0.052f : grip * 0.5f)), v3(0.f, 0.f, 0.f)}));
        if (two) PUSH(m, w->points, ((ArmPoint){"grip_l", "weapon", v3(0.f, 0.f, -under - mostf(0.150f, grip - 0.052f)), v3(0.f, 0.f, 0.f)}));
        PUSH(m, w->points, ((ArmPoint){"tip", "weapon", v3(0.f, 0.f, (float)num_of(a, "long")), v3(0.f, 0.f, 0.f)}));
        return true;
    }
    const char *why = forge_weapon(store(s)->m, a, true, w); if (why) star_fail(s, "%s", why); return !why;
}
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
static RD3Opt hexed(const char *c) { RD3Opt o = {.is = true}; call_hex(recipe_words(c), &o.v); return o; }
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
    if (!tone.is && glow.is) { tone = glow; for (int k = 0; k < 3; k++) tone.v.c[k] = least(glow.v.c[k] * 0.9 + 0.05, 1.); }
    if (!tone.is) tone = hexed(staff ? "#58b4ec" : "#c4142c");
    RRealOpt power = {0}; if (glow.is) power = (RRealOpt){true, real(b, "power", has(b, "glow") ? 2.5 : 0.7)};
    if (BAD) return;
    if (!store(s)->help->ready) { call_later(s, "Stuff::like"); return; }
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
    Val v = got(&b, "weapon"); Xf xf; const RArm *arm = arm_in(s, v, &xf); ForgePaints p = {0};
    if (!arm) STOP("paint() is for a gun or another weapon of forge, such as forge.gun(\"pistol\") or forge.axe(\"bearded\"), not %v", v);
    // A sword is of bright steel; its fittings are of plain metal until a trim is said, and it is engraved when asked.
    const bool sword = is_sword(arm); int fine = sword ? 1 : fine_of(arm); bool shield = IS(arm->weapon, "shield"), dressed = shield && fine > 0;
    #define BY_FINE(x, y, z) ((const __typeof__(x)[]){x, y, z}[fine])
    Text trim = forged_word(&b, "trim", recipe_words(sword ? "steel" : BY_FINE((const char *)"iron", "brass", "gold")), forge_trims, FORGE_N_TRIMS);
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
    Mem *m = store(s)->m; const CallKit *made = held(v, &call_KIT); ForgeMats mats = {0}; Val o = star_dict(s); bool stone = false;
    const bool gilt = sword && !IS(trim, "steel");                       // guard and pommel of the trim that is said, not only the wire and the lines
    if (sword) for (size_t i = 0; i < made->parts.n; i++) PUSH(m, mats, ((__typeof__(*mats.p)){.name = call_say(s, "%.*s", TX(made->parts.p[i].name))}));
    else mats = forge_mats(m, &(RForgedThing){.is = FORGED_THING_ARM, .arm = NEW(RArm, *arm)});
    for (size_t i = 0; i < mats.n; i++) { RLayers l = {0}; stone |= !strcmp(mats.p[i].name, "Gem"); if (forge_arm_paint(m, arm, gilt && !strcmp(mats.p[i].name, "Steel") ? "Brass" : mats.p[i].name, &p, &l)) star_put(s, o, star_text(s, recipe_words(mats.p[i].name)), call_mat(s, l)); }
    if (stone) gem(s, &b, arm);
    return BAD ? WRONG_ : o;
}

// ---- in a hand
#define SAY(...) recipe_words(call_say(s, __VA_ARGS__))
#define AS_MADE(xf) ({ bool same_ = true; const Xf none_ = xf_none(); for (int r_ = 0; r_ < 3; r_++) for (int c_ = 0; c_ < 4; c_++) same_ &= (xf).m[r_][c_] == none_.m[r_][c_]; same_; })
static const D3 NOWHERE = {{0., 0., 0.}};
static const ArmPoint *point(const ForgeWeapon *w, const char *n) { for (size_t i = 0; i < w->points.n; i++) if (!strcmp(w->points.p[i].name, n)) return &w->points.p[i]; return NULL; }
/// Which way the bar runs that a hand closes on, once the weapon is turned.
static D3 way(const Xf *turn, const ArmPoint *p) {
    Xf r = xf_at(NOWHERE, wide(p->rot)); V3 a = xf_point(&r, v3(0.f, 0.f, 1.f)), b = xf_point(&r, v3(0.f, 0.f, 0.f));
    return wide(sub(xf_point(turn, a), xf_point(turn, b)));
}
/// What the parts of a kit are of, by `mats=`.
static bool renamed(Bound *b, const CallKit *k, Text *to) {
    Star *s = b->s; Val v = got(b, "mats"); const Val *p; size_t n = 0;
    for (size_t i = 0; i < k->parts.n; i++) to[i] = k->parts.p[i].name;
    if (!given(v)) return true;
    if (is_text(v) && k->parts.n) { to[0] = said(v); return true; }       // one name alone is of what most of it is
    if (v.kind != V_DICT) { star_fail(s, "add() `mats` of a kit should be a dict from its own names (%t) to yours, not %v", call_kit_names(s, k), v); return false; }
    if (!star_items(s, v, &p, &n)) return false;
    for (size_t i = 0; i < n; i++) {
        Val now = star_get(s, v, p[i]); size_t is = 0;
        if (!is_text(now)) { star_fail(s, "add() `mats`: a material's name is text"); return false; }
        while (is < k->parts.n && !recipe_alike(k->parts.p[is].name, said(p[i]))) is++;
        if (is == k->parts.n) { star_fail(s, "add() `mats`: it has no %q; it is of %t", said(p[i]), call_kit_names(s, k)); return false; }
        to[is] = said(now);
    }
    return true;
}
/// A gun in a hand as it is on its own: its bones under a socket that lies as it does (its muzzle to -Y, up +Z), so that all that moves on it
/// moves there too; the other hand goes where it is held besides.
static void holds_gun(Bound *b, CallFigure figure, const RGun *g) {
    Star *s = b->s; Mem *m = store(s)->m; const CallKit *kit = held(got(b, "weapon"), &call_KIT); Text *to = star_room(s, (kit->parts.n + 1) * sizeof *to);
    bool one = has(b, "both") && !flag(b, "both", true);
    if (has(b, "hand") && !IS(text(b, "hand", ""), "right")) star_fail(s, "hold(): a gun is held by the right hand, the left one goes under it");
    if (BAD || !renamed(b, kit, to)) return;
    RFigureRecipe *r = figure(s, got(b, "figure")); RSpan at = here(s);
    if (!r) return;
    RBoneRecipes bones = forge_gun_bones(m, g, at); ForgeStuffs of = forge_gun_stuffs(m, g); D3 off, butt;
    const Text socket = T("grip_r");
    ADD(r->bones, (RBoneRecipe){.name = socket, .at = {.is = SPOT_ON, .on = T("hand_r")}, .parent = {true, T("hand_r")}, .socket = true, .span = at});
    for (size_t i = 0; i < bones.n; i++) {
        RBoneRecipe x = bones.p[i]; D3 a = x.at.at;
        if (!x.parent.is) continue;                                          // the gun's own root is the socket
        if (IS(x.parent.v, "gun")) x.parent.v = socket;
        if (x.at.is == SPOT_AT) { x.at.is = SPOT_ON; x.at.on = SAY("grip_r+%.*s,%.*s,%.*s", TX(forge_real(m, a.c[0])), TX(forge_real(m, a.c[1])), TX(forge_real(m, a.c[2]))); }
        else if (x.at.on.n > 4 && !memcmp(x.at.on.p, "gun+", 4)) x.at.on = SAY("grip_r+%.*s", (int)x.at.on.n - 4, x.at.on.p + 4);
        ADD(r->bones, x);
    }
    for (size_t i = 0; i < of.n; i++) {
        RGun own = *g; Text joint = recipe_words(of.p[i].joint), mat = recipe_words(of.p[i].mat);
        own.only = (RTextOpt){true, joint};
        RShape shape = solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_FORGED, .forged = {{.is = FORGED_THING_GUN, .gun = NEW(RGun, own)}, of.p[i].part}})});
        for (size_t k = 0; k < kit->parts.n; k++) if (recipe_alike(kit->parts.p[k].name, mat)) { mat = to[k]; break; }
        ADD(r->parts, (RWorn){.part = {.shape = shape, .mat = mat, .xf = xf_none(), .uv = recipe_uv(&shape), .uvscale = 1., .span = at}, .on = NEW(RSpot, (RSpot){.is = SPOT_ON, .on = socket}), .bone = {true, IS(joint, "gun") ? socket : joint}, .with = i > 0});
    }
    RD3Opt trigger = {0};
    for (size_t i = 0; i < bones.n; i++) if (IS(bones.p[i].name, "trigger") && bones.p[i].at.is == SPOT_AT) { const D3 a = bones.p[i].at.at; trigger = (RD3Opt){true, d3(a.c[0], a.c[1] - .003, a.c[2] - .012)}; }
    // A straight stock is taken behind the trigger and not where its middle is.
    const bool back = trigger.is && trigger.v.c[1] < -.070;
    ADD(r->holds, (RHoldRecipe){.at = {back, d3(0., trigger.v.c[1] + .090, trigger.v.c[2] - .004)}, .hand = T("hand_r"), .what = {true, socket}, .kind = {true, GRIP_KIND_PISTOL}, .axis = {true, back ? d3(0., -.18, .98) : d3(0., .3, .95)}, .ahead = {true, d3(0., -1., 0.)}, .trigger = trigger, .roll = back ? 41. : 32., .seat = true, .span = at});
    if (forge_gun_spot(m, g, "butt", &butt, NULL)) ADD(r->bones, (RBoneRecipe){.name = T("butt"), .at = {.is = SPOT_ON, .on = SAY("grip_r+0,%.*s,%.*s", TX(forge_real(m, butt.c[1])), TX(forge_real(m, butt.c[2])))}, .parent = {true, socket}, .socket = true, .span = at});
    const char *bone = NULL;
    if (one || !forge_gun_spot(m, g, "grip_off", &off, &bone)) return;
    RHoldRecipe h = {.hand = T("hand_l"), .what = {true, socket}, .at = {true, off}, .kind = {true, GRIP_KIND_POWER}, .axis = {true, d3(0., -1., 0.)}, .ahead = {true, d3(-1., 0., 0.)}, .roll = 37., .seat = true, .span = at};
    // One short enough for a hand is held by the same grip, the fingers of the left over those of the right.
    if (off.c[1] > -.12) { h.at.v = d3(0., -.03, -.045); h.axis.v = d3(0., .3, .95); h.roll = -90.; }
    // On a pump, or a barrel that tips, it goes along with that.
    else for (size_t i = 0; i < bones.n; i++) if (bones.p[i].at.is == SPOT_AT && bones.p[i].parent.is && !IS(bones.p[i].name, "gun") && recipe_is(bones.p[i].name, bone)) { h.what.v = bones.p[i].name; h.at.v = dsub(off, bones.p[i].at.at); }
    // By the near end of a fore end that is far out: no arm is longer.
    if (off.c[1] < -.40) h.at.v.c[1] += .050;
    ADD(r->holds, h);
}
const char *const call_HOLD[6] = {"figure", "weapon", "hand", "both", "mats", "at"};
static V3 single(D3 a) { return v3((float)a.c[0], (float)a.c[1], (float)a.c[2]); }
/// A solid of the recipe's own, a bat, a racket, an oar, or some by what each is of, {"Frame": a, "String": b}, as a kit: held at `at`, its handle along z there,
/// what it strikes with to +X.
static Val own_thing(Bound *b, Val v, ForgeWeapon *w) {
    Star *s = b->s; const D3 at = three(b, "at", NOWHERE); const Val both = got(b, "both"), mats = got(b, "mats"); CallKit k = {0};
    const Val *p = NULL; size_t n = 0; const bool some = v.kind == V_DICT;
    if (!BAD && some && star_items(s, v, &p, &n) && !n) star_fail(s, "hold() `weapon` has nothing in it");
    if (!BAD && some && given(mats)) star_fail(s, "hold(): {\"Frame\": a, \"String\": b} says what each is of; leave out mats=");
    if (!BAD && !some && !is_text(mats)) star_fail(s, "hold() of a solid says what it is of: mats=\"Wood\"");
    if (BAD) return WRONG_;
    PUSH(store(s)->m, w->points, ((ArmPoint){.name = "grip_r", .at = single(at)}));
    if (given(both) && both.kind != V_BOOL) {
        const D3 far = vec3(s, both, "hold() `both`, the place of the other hand,");
        if (!BAD && dlen(dsub(far, at)) < 0.06) star_fail(s, "hold(): the two hands are %g m apart; there is no room for a second one under 0.06", dlen(dsub(far, at)));
        PUSH(store(s)->m, w->points, ((ArmPoint){.name = "grip_l", .at = single(far)}));
    } else if (given(both) && both.i) star_fail(s, "hold() of a solid: both= is where the other hand takes it, both=(0, 0, -.25)");
    for (size_t i = 0; i < n && !BAD; i++) {
        if (!is_text(p[i])) { star_fail(s, "hold() `weapon` is a solid, or {\"Frame\": a, \"String\": b}, each by what it is of"); break; }
        ADD(k.parts, (CallPart){said(p[i]), call_shape(s, star_get(s, v, p[i]), "hold() `weapon`")});
    }
    if (!some) ADD(k.parts, (CallPart){said(mats), call_shape(s, v, "hold() `weapon`")});
    return BAD ? WRONG_ : call_kit(s, k);
}
void call_hold(Bound *b, CallFigure figure) {
    static const char *const HANDS[] = {"right", "left"};
    Star *s = b->s; Val f = got(b, "figure"), v = got(b, "weapon"); Xf xf = xf_none(); ForgeWeapon w = {0};
    const RForgedThing *gun = forged_in(v, FORGED_THING_GUN);
    if (gun) { holds_gun(b, figure, gun->gun); return; }
    const bool plain = held(v, &call_SOLID) || v.kind == V_DICT; if (plain) v = own_thing(b, v, &w);
    if (BAD) return;
    const RArm own_ = {.weapon = T("thing")}, *arm = plain ? &own_ : weapon(b, "hold()", &xf);
    if (!arm) return;
    if (!AS_MADE(xf)) { star_fail(s, "hold() takes a weapon as it was made, not moved"); return; }
    #define A(word) IS(arm->weapon, word)
    #define K(word) IS(arm->kind, word)
    const bool sword = is_sword(arm);
    if (A("arrow")) { star_fail(s, "hold() takes a weapon with a grip: an arrow lies on a bow, forge.bow(arrow=\"bodkin\")"); return; }
    if (!plain && !light(s, arm, &w)) return;
    if (!plain && has(b, "at")) { star_fail(s, "hold() `at` is for a solid of your own; a weapon knows where it is held"); return; }
    bool shield = A("shield"), bow = A("bow"), cross = A("crossbow"), left = IS(forged_word(b, "hand", shield || bow ? T("left") : T("right"), HANDS, 2), "left");
    const ArmPoint *right_grip = point(&w, "grip_r"), *left_grip = point(&w, "grip_l"), *second = shield || bow ? NULL : left_grip; bool both = plain ? second != NULL : flag(b, "both", second != NULL);
    // One hand has a pole where it is in balance, which is where the other hand would be.
    const ArmPoint *own = right_grip && (both || cross || sword || plain) ? right_grip : left_grip ? left_grip : right_grip;
    if (BAD) return;
    if (!own) give_up("a weapon with no grip");
    if (both && !second) { star_fail(s, "hold(): %t is held in one hand", sword ? T("this sword, whose grip is .17 or less,") : arm->weapon); return; }
    const char *hand = left ? "hand_l" : "hand_r", *far = left ? "hand_r" : "hand_l", *socket = left ? "grip_l" : "grip_r";
    const CallKit *kit = held(v, &call_KIT); Text *to = star_room(s, (kit->parts.n + 1) * sizeof *to);
    for (size_t i = 0; plain && i < kit->parts.n; i++) to[i] = kit->parts.p[i].name;
    if (!plain && !renamed(b, kit, to)) return;
    bool strapped = K("heater") || K("kite");
    if (strapped && !left) { star_fail(s, "hold(): the straps of a %t are for a left arm", arm->kind); return; }
    // A fist's thumb is to the front as a body is made, and its knuckles go down and out: what strikes or shoots to +X goes the way the
    // knuckles do. A shield lies along the arm, the back of the hand to its boards. A stock lies in the fist.
    double side = left ? 1. : -1.; Xf turn;
    if (shield) {
        // Its boards stand off the arm toward the elbow: a plate on an elbow is as broad as a hand.
        Xf x = xf_at(NOWHERE, d3(90., 0., 0.)), y = xf_at(NOWHERE, d3(0., 0., strapped ? 117. : 107. * side)), z = xf_at(NOWHERE, d3(0., (double)-own->rot.c[1], 0.)), xy = xf_after(&x, &y);
        turn = xf_after(&xy, &z);
    // Its string goes by the inside of the arm.
    } else turn = xf_at(NOWHERE, d3(0., 0., cross && (K("hunting") || K("heavy")) ? -90. : bow ? -90. + 65. * side : -90. + 45. * side));
    // A fist is not in a dagger's guard.
    Xf down = xf_at(d3((double)-own->at.c[0] + 0., (double)-own->at.c[1] + 0., (double)-own->at.c[2] + (A("dagger") && !sword ? 0.005 : 0.)), NOWHERE), put = xf_after(&turn, &down);
    RFigureRecipe *r = figure(s, f); RSpan at = here(s);
    if (!r) return;
    // What is brought into the palm comes from its own side, and a shield is on the other: it is put where the palm is.
    Mem *m = store(s)->m; Text x = forge_real(m, shield ? strapped ? 0.037 : 0.035 * side : 0.), z = forge_real(m, shield ? strapped ? -0.076 : -0.077 : 0.);
    ADD(r->bones, (RBoneRecipe){.name = recipe_words(socket), .at = {.is = SPOT_ON, .on = SAY("%s+%.*s,0,%.*s", hand, TX(x), TX(z))}, .parent = {true, recipe_words(hand)}, .socket = true, .span = at});
    for (size_t i = 0; i < kit->parts.n; i++) {
        const RShape *shape = &kit->parts.p[i].shape;
        ADD(r->parts, (RWorn){.part = {.shape = *shape, .mat = to[i], .xf = put, .uv = recipe_uv(shape), .uvscale = 1., .span = at}, .on = NEW(RSpot, (RSpot){.is = SPOT_ON, .on = recipe_words(socket)}), .bone = {true, recipe_words(socket)}, .with = i > 0});
    }
    // A pistol's grip is found better than told. The socket is said by name: a gauntlet's plates hang on a hand too.
    bool pistol = cross && K("hand"); RHoldRecipe h = {.hand = recipe_words(hand), .what = {true, recipe_words(socket)}, .kind = {true, pistol ? GRIP_KIND_PISTOL : GRIP_KIND_POWER}, .seat = !shield, .span = at};
    if (!pistol) { h.at = (RD3Opt){true, NOWHERE}; h.axis = (RD3Opt){true, way(&turn, own)}; }
    ADD(r->holds, h);
    if (!both) return;
    // The other hand comes from behind a pole, its fingers round the front; under a stock it is the other way up, clear of the string.
    h.hand = recipe_words(far); h.at = (RD3Opt){true, wide(xf_point(&put, second->at))}; h.axis = (RD3Opt){true, way(&turn, second)}; h.kind.v = GRIP_KIND_POWER; h.roll = sword || (plain && second->at.c[2] < own->at.c[2]) ? 0. : cross ? -50. * side : -100. * side; h.flip = cross;
    ADD(r->holds, h);
}

// ---- on a figure of its own
/// A number that orders as the Rust's `total_cmp`.
static int64_t in_order(double x) { int64_t b; memcpy(&b, &x, 8); return b ^ (int64_t)((uint64_t)(b >> 63) >> 1); }
static bool has_part(const ForgeWeapon *w, const char *n) { for (size_t i = 0; i < w->on.n; i++) if (!strcmp(w->on.p[i], n)) return true; return false; }
static void keyed(Star *s, RActNoSpans *acts, const ArmTurns *of, bool slides, RSpan at) {
    for (size_t i = 0; i < of->n; i++) {
        const ArmTurn *t = &of->p[i]; RKeyAt k = {.t = t->t, .ease = slides ? EASE_LINEAR : EASE_SMOOTH}; size_t is = 0;
        *(slides ? &k.at : &k.rot) = (RD3Opt){true, wide(t->by)};
        while (is < acts->n && !IS(acts->p[is].a.key.bone, t->part)) is++;
        if (is == acts->n) ADD(*acts, ((RActNoSpan){.a = {.is = ACT_KEY, .key = {.bone = recipe_words(t->part)}}, .b = {at}}));
        ADD(acts->p[is].a.key.keys, k);
    }
}
const char *const call_RIG[3] = {"figure", "weapon", "clips"};
void call_rig(Bound *b, CallFigure figure) {
    static const char *const ROOT = "weapon";
    Star *s = b->s; Val f = got(b, "figure"); Xf xf; const RArm *arm = weapon(b, "rig()", &xf); ForgeWeapon w; bool clips;
    if (!arm) return;
    if (is_sword(arm)) { star_fail(s, "rig() is for what moves on its own: a sword is stiff, forge.hold(f, sword) puts it in a hand"); return; }
    clips = flag(b, "clips", true);
    if (BAD) return;
    if (!AS_MADE(xf)) { star_fail(s, "rig() takes a weapon as it was made, not moved: move its bone, or put it in a scene"); return; }
    if (!light(s, arm, &w)) return;
    RFigureRecipe *r = figure(s, f); RSpan at = here(s); Mem *m = store(s)->m;
    if (!r) return;
    if (r->bones.n || r->base || r->human) { star_fail(s, "rig() makes the bones: %t already has some. A weapon for its hand: f.socket(\"grip_r\", \"hand_r\"), then f.add(weapon, at=\"grip_r\")", r->name); return; }
    ADD(r->bones, (RBoneRecipe){.name = recipe_words(ROOT), .at = {.is = SPOT_AT}, .span = at});
    // Each after what it hangs on. What has a part of its own holds nothing else.
    bool *done = star_room(s, w.joints.n + 1);
    memset(done, 0, w.joints.n + 1);
    for (size_t left = w.joints.n; left; left--) {
        size_t is = 0; bool any = false;
        for (; is < w.joints.n; is++) {
            if (done[is]) continue;
            for (size_t k = 0; k < r->bones.n && !any; k++) any = IS(r->bones.p[k].name, w.joints.p[is].on);
            if (any) break;
        }
        if (!any) { star_fail(s, "rig(): a part hangs on nothing"); return; }
        const ArmJoint *j = &w.joints.p[is]; done[is] = true;
        ADD(r->bones, (RBoneRecipe){.name = recipe_words(j->name), .parent = {true, recipe_words(j->on)}, .at = {.is = SPOT_AT, .at = wide(j->at)}, .socket = has_part(&w, j->name) && w.bends.n, .span = at});
    }
    for (size_t i = 0; i < w.points.n; i++) {
        const ArmPoint *p = &w.points.p[i]; V3 from = v3(0.f, 0.f, 0.f); Text d[3];
        for (size_t k = 0; k < w.joints.n; k++) if (!strcmp(w.joints.p[k].name, p->on)) { from = w.joints.p[k].at; break; }
        for (int k = 0; k < 3; k++) d[k] = forge_real(m, (double)(p->at.c[k] - from.c[k]));
        ADD(r->bones, (RBoneRecipe){.name = recipe_words(p->name), .parent = {true, recipe_words(p->on)}, .at = {.is = SPOT_ON, .on = SAY("%s+%.*s,%.*s,%.*s", p->on, TX(d[0]), TX(d[1]), TX(d[2]))}, .rot = wide(p->rot), .socket = true, .span = at});
    }
    for (size_t i = 0; i <= w.joints.n; i++) {
        const char *joint = i ? w.joints.p[i - 1].name : ROOT;
        if (!has_part(&w, joint)) continue;
        RArm one = *arm; one.alone = (RTextOpt){true, recipe_words(joint)};
        const CallKit *kit = held(forged_kit(s, (RForgedThing){.is = FORGED_THING_ARM, .arm = NEW(RArm, one)}), &call_KIT);
        for (size_t k = 0; kit && k < kit->parts.n; k++) {
            const CallPart *p = &kit->parts.p[k]; bool bends = false;
            for (size_t e = 0; !i && e < w.bends.n; e++) bends |= IS(p->name, w.bends.p[e]);
            ADD(r->parts, (RWorn){.part = {.shape = p->shape, .mat = p->name, .xf = xf_none(), .uv = recipe_uv(&p->shape), .uvscale = 1., .span = at}, .bone = {true, bends ? T("auto") : recipe_words(joint)}});
        }
    }
    for (size_t i = 0; clips && i < w.motions.n; i++) {
        const ArmMotion *c = &w.motions.p[i]; RActNoSpans acts = {0};
        keyed(s, &acts, &c->turns, false, at);
        keyed(s, &acts, &c->slides, true, at);
        for (size_t k = 0; k < acts.n; k++) { RKeyAts *l = &acts.p[k].a.key.keys; for (size_t x = 1; x < l->n; x++) for (size_t y = x; y && in_order(l->p[y].t) < in_order(l->p[y - 1].t); y--) { RKeyAt was = l->p[y]; l->p[y] = l->p[y - 1]; l->p[y - 1] = was; } }
        ADD(r->clips, (RClipRecipe){.name = recipe_words(c->name), .seconds = {true, c->seconds}, .fps = c->fps > 0. ? c->fps : 30., .looped = !strcmp(c->name, "Turn"), .acts = acts, .span = at});
    }
}

const Native forged_ARMS[] = {TAKES("axe", arms_axe), TAKES("mace", arms_mace), TAKES("hammer", arms_hammer), TAKES("spear", arms_spear), TAKES("halberd", arms_halberd), TAKES("dagger", arms_dagger), TAKES("bow", arms_bow), TAKES("arrow", arms_arrow),
    TAKES("crossbow", arms_crossbow), TAKES("staff", arms_staff), TAKES("shield", arms_shield), TAKES("paint", arms_paint), TAKES("grips", arms_grips), TAKES("moving", arms_moving)};
const size_t forged_N_ARMS = COUNT(forged_ARMS);
