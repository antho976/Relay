// `Figure(name)` in a recipe, as far as what the forge does to one: armour, helmets, hats, a gun that moves, a weapon in a hand or on bones of
// its own (worn.h), and `bone` and `socket`, which they stand on. The rest of src/star_figure.rs is still to come: its methods end with
// "not in C yet".
#include "call/worn.h"

#define SAY(...) recipe_words(call_say(s, __VA_ARGS__))
#define TX(t) (int)(t).n, (t).p
static RFigureRecipe *figure(Star *s, Val v) { const Handle *h = held(v, &call_FIGURE); if (!h) star_fail(s, "not a Figure"); return h ? &AT(store(s)->recipe.figures, h->index) : NULL; }
/// A method that reads its options and changes the figure.
#define METHOD(name, called, names, required, ...) CALL(name) { UNUSED_; BOUND(b); if (!star_bind(s, &b, called, names, COUNT(names), required, a[0], a[1])) return WRONG_; RFigureRecipe *f = figure(s, self); RSpan at = here(s); if (!f) return WRONG_; __VA_ARGS__ return BAD ? WRONG_ : self; }

// ---- places
static size_t parts_of(Text t, char c) { size_t n = 1; for (size_t i = 0; i < t.n; i++) n += t.p[i] == c; return n; }
/// How many numbers stand between the commas of it.
static size_t numbers_in(Text t) { size_t n = 0, from = 0; double x; for (size_t i = 0; i <= t.n; i++) if (i == t.n || t.p[i] == ',') { n += call_real_in((Text){t.p + from, i - from}, &x); from = i + 1; } return n; }
static bool cut_at(Text *t, char c, Text *after) { const char *p = t->n ? memchr(t->p, c, t->n) : NULL; if (!p) return false; *after = (Text){p + 1, t->n - (size_t)(p - t->p) - 1}; t->n = (size_t)(p - t->p); return true; }
RSpot call_spot(Star *s, Val v, const char *what) {
    if (!is_text(v)) return (RSpot){.is = SPOT_AT, .at = vec3(s, v, what)};
    Text t = said(v), up, turn, off; double x;
    if (cut_at(&t, '^', &up) && (numbers_in(up) != 3 || parts_of(up, ',') != 3)) star_fail(s, "%s: after ^ go three numbers, metres in the world's axes, such as \"hand_r^0,0,.15\"", what);
    if (cut_at(&t, '@', &turn) && !call_real_in(turn, &x)) star_fail(s, "%s: after the @ go degrees round the bone, 0 in front, 90 outside, 180 behind: \"spine_04:.5@0\"", what);
    Text whole_ = t;
    if (cut_at(&t, '+', &off) && numbers_in(off) != 3) star_fail(s, "%s: a place from a bone is \"hand_r+0,-0.1,0\", not %q", what, whole_);
    return (RSpot){.is = SPOT_ON, .on = said(v)};
}
static const char *const BONE[] = {"name", "parent", "at", "rot"}, *const SOCKET[] = {"name", "bone", "at", "rot"};
METHOD(do_bone, "bone", BONE, 1,
    RBoneRecipe o = {.name = text(&b, "name", ""), .span = at}; o.parent = maybe_text(&b, "parent"); o.at.is = SPOT_AT; if (has(&b, "at")) o.at = call_spot(s, got(&b, "at"), "bone() `at`");
    o.rot = three(&b, "rot", d3(0., 0., 0.)); if (!BAD) ADD(f->bones, o);)
METHOD(do_socket, "socket", SOCKET, 2,
    RBoneRecipe o = {.socket = true, .span = at}; Text parent = text(&b, "bone", ""); D3 p = three(&b, "at", d3(0., 0., 0.)); Mem *m = store(s)->m; Text x = forge_real(m, p.c[0]); Text y = forge_real(m, p.c[1]); Text z = forge_real(m, p.c[2]);
    o.parent = (RTextOpt){true, parent}; o.name = text(&b, "name", ""); o.at = (RSpot){.is = SPOT_ON, .on = SAY("%.*s+%.*s,%.*s,%.*s", TX(parent), TX(x), TX(y), TX(z))}; o.rot = three(&b, "rot", d3(0., 0., 0.)); if (!BAD) ADD(f->bones, o);)

// ---- the body as cloth lies on it
/// cloth `lain_on`: whether what lies on it shows on what is laid over that.
static bool lain_on(Star *s, RShape *of) {
    if (of->is != SHAPE_SOLID) return true;
    RSolid o = *of->solid; bool is = true;
    if (o.is == SOLID_CLOTH) {
        RCloth *c = NEW(RCloth, *o.cloth); const RExtra *x = c->extra;
        if (c->trim) { c->trim = NEW(RGarmentTrim, *c->trim); c->trim->under = true; }
        o.cloth = c;
        is = !(x && (x->is == EXTRA_BUTTONS || (x->is == EXTRA_STRAP && x->strap.part > 0) || (x->is == EXTRA_DRESS && !recipe_is(x->dress.what, "facing") && !recipe_is(x->dress.what, "sash"))));
    } else if (o.is == SOLID_MOVED) is = lain_on(s, &o.moved.of);
    else if (o.is == SOLID_SMOOTH) is = lain_on(s, &o.smooth.of);
    else if (o.is == SOLID_FEWER) is = lain_on(s, &o.fewer.of);
    else return true;
    *of = solid_of(s, o);
    return is;
}
/// star_figure `body_of`. False: told.
static bool body_of(Star *s, const RFigureRecipe *f, RShape *out) {
    RFigureRecipe r = *f; const RSpan none = {.file = {"", 0}}; bool *kept = star_room(s, f->parts.n + 1); size_t *before = star_room(s, (f->parts.n + 1) * sizeof *before), n = 0;
    if (!r.base && !r.human && !r.beast && !r.lumps.n && !r.parts.n) { star_fail(s, "%t has no body yet for cloth to lie on: make it first", r.name); return false; }
    r.parts = (RWorns){0}; r.plates = (RPlateRecipes){0}; r.shoes = (RShoesRecipes){0}; r.gloves = (RGlovesRecipes){0}; r.clothes = (RGarments){0}; r.bones = (RBoneRecipes){0};
    for (size_t i = 0; i < f->parts.n; i++) {
        RWorn p = f->parts.p[i];
        kept[i] = lain_on(s, &p.part.shape); before[i] = n; n += kept[i];
        p.part.span = none; p.hide = false; p.swing = NULL;
        if (kept[i]) ADD(r.parts, p);
    }
    before[f->parts.n] = n;
    #define AFTER(x) before[(x) < f->parts.n ? (x) : f->parts.n]
    for (size_t i = 0; i < f->plates.n; i++) { RPlateRecipe p = f->plates.p[i]; p.after = AFTER(p.after); p.mat = T("Plate"); p.trim = (RTextOpt){0}; p.hide = false; p.span = none; ADD(r.plates, p); }
    for (size_t i = 0; i < f->shoes.n; i++) { RShoesRecipe p = f->shoes.p[i]; p.after = AFTER(p.after); p.mat = T("Shoe"); p.trim = p.under = p.post = p.lining = p.lace = p.metal = p.thread = (RTextOpt){0}; p.stitch = p.hide = false; p.span = none; ADD(r.shoes, p); }
    for (size_t i = 0; i < f->gloves.n; i++) { RGlovesRecipe p = f->gloves.p[i]; p.after = AFTER(p.after); p.mat = T("Glove"); p.trim = p.lining = p.metal = p.thread = (RTextOpt){0}; p.stitch = p.hide = false; p.span = none; ADD(r.gloves, p); }
    for (size_t i = 0; i < f->clothes.n; i++) { RGarment p = f->clothes.p[i]; p.span = none; ADD(r.clothes, p); }
    r.name = T(""); r.faces = (__typeof__(r.faces)){0}; r.done = NULL; r.texture = NULL;
    // Cloth lies on the body, not on its hair: a human's `hair`, `shapes`, `bare_brow` and `bare_lid`, a beast's `shapes` and `strands` go too, once
    // recipe.h knows what they are.
    if (r.human || r.beast) { call_later(s, "what is worn by a human() or a beast()"); return false; }
    r.grooms = (__typeof__(r.grooms)){0}; r.hairs = (__typeof__(r.hairs)){0}; r.twist = NULL;
    for (size_t i = 0; i < f->bones.n; i++) {
        const RBoneRecipe *o = &f->bones.p[i]; bool on = !o->socket;
        for (size_t k = 0; k < r.parts.n && !on; k++) { const RSpot *at = r.parts.p[k].on; if (at && at->is == SPOT_ON) { Text t = at->on, rest; (void)cut_at(&t, '+', &rest); on = recipe_alike(t, o->name); } }
        if (on) ADD(r.bones, *o);
    }
    *out = solid_of(s, (RSolid){.is = SOLID_BODY, .body = NEW(RFigureRecipe, r)});
    return true;
}

METHOD(do_plate, "plate", call_PLATE, 2, call_plate(f, &b, at);)
METHOD(do_armor, "armor", call_ARMOR, 2, call_armor(f, &b, at);)
METHOD(do_helmet, "helmet", call_HELMET, 2, call_helmet(f, &b, at);)
METHOD(do_gun, "gun", call_GUN, 0, call_gun(f, &b, at);)
METHOD(do_hat, "hat", call_HAT, 2, RShape on; if (body_of(s, f, &on)) call_hat(f, &b, &on, at);)

static const Native ON_FIGURE[] = {TAKES("bone", do_bone), TAKES("socket", do_socket), TAKES("plate", do_plate), TAKES("armor", do_armor), TAKES("helmet", do_helmet), TAKES("gun", do_gun), TAKES("hat", do_hat)};
static Text show_figure(Star *s, Val v) { const Handle *h = v.host->of; Text t = show(s, recipe_way_Text(), &h->name); return SAY("Figure(%.*s)", TX(t)); }
static Val attr_figure(Star *s, Val v, Text name) { return recipe_is(name, "name") ? star_text(s, ((const Handle *)v.host->of)->name) : call_missing(s, "Figure", name); }
const HostType call_FIGURE = {.name = "Figure", .methods = ON_FIGURE, .n = COUNT(ON_FIGURE), .attr = attr_figure, .show = show_figure};

CALL(do_figure) {
    UNUSED_;
    RFigureRecipes *all = &store(s)->recipe.figures; Text name = said(a[0]);
    if (call_taken(s, name)) STOP("%q was already started", name);
    if (call_no_name(name)) STOP("a figure's name is a file name: letters, digits and _ (%q)", name);
    ADD(*all, (RFigureRecipe){.name = name, .span = here(s)});
    return star_host(s, &call_FIGURE, NEW(Handle, (Handle){all->n - 1, name}));
}
static const Param ONE_NAME[] = {{"name", P_TEXT}};
const Native call_START_FIGURE = {"Figure", do_figure, PARAMS(ONE_NAME), NULL, NULL};

CALL(do_hold) {
    UNUSED_;
    BOUND(b);
    if (!star_bind(s, &b, "hold", call_HOLD, COUNT(call_HOLD), 2, a[0], a[1])) return WRONG_;
    call_hold(&b, figure);
    return BAD ? WRONG_ : got(&b, "figure");
}
CALL(do_rig) {
    UNUSED_;
    BOUND(b);
    if (!star_bind(s, &b, "rig", call_RIG, COUNT(call_RIG), 2, a[0], a[1])) return WRONG_;
    call_rig(&b, figure);
    return BAD ? WRONG_ : got(&b, "figure");
}
const Native call_CARRIED[] = {TAKES("hold", do_hold), TAKES("rig", do_rig)};
const size_t call_N_CARRIED = COUNT(call_CARRIED);
