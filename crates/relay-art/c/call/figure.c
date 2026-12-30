// `Figure(name)` in a recipe: src/star_figure.rs, all it says of the figure itself; what it says of a clip is in clip.c. Calls are only noted
// here, as those of an asset are. What the forge does to a figure is in worn.c, flesh and beasts in flesh.c and beast.c.
#include "call/figure.h"
#include "call/clothes.h"
#include "call/hair.h"
#include "call/robot.h"
#include "call/serpent.h"
#include "call/fish.h"
#include "call/bones.h"
#include "call/boned.h"
#include "call/mimic.h"
#include "call/bird.h"
#include "call/insect.h"
#include "groom/groom.h"
#include "vehicle/vehicle.h"
#include "beast/beast.h"
#include "human/head.h"
#include "human/speak.h"

RFigureRecipe *call_figure(Star *s, Val v) {
    const Handle *h = held(v, &call_FIGURE); RFigureRecipes *all = &store(s)->recipe.figures;
    if (!h) { star_fail(s, "not a Figure"); return NULL; }
    // One that folk.piece() had dressed is no more in the recipe: where it stood another may stand.
    if (h->index < all->n && recipe_alike(all->p[h->index].name, h->name)) return &all->p[h->index];
    star_fail(s, "the figure that folk.piece() gives its function is dressed in there and is none after it: Figure(\"SK_Name\") starts one of your own");
    return NULL;
}
Text call_other(Star *s, Text name) { RTextOpt o = call_twin(s, name); return o.is ? o.v : name; }
/// What `b.get(n).unwrap_or(none)` is.
static Val or_none(Bound *b, const char *n) { Val v = got(b, n); return given(v) ? v : star_none(); }
double call_over_none(Star *s, double v, const char *what) { if (!BAD && !(v > 0.)) star_fail(s, "%s should be above zero, is %g", what, v); return v; }
RTexts call_names(Bound *b, const char *n) {
    Star *s = b->s; RTexts o = {0}; Val v = got(b, n); const Val *p; size_t many = 0;
    if (!given(v)) return o;
    if (is_text(v)) { ADD(o, said(v)); return o; }
    if (star_a_list(s, v, call_what(b, n), &p, &many)) for (size_t i = 0; i < many && !BAD; i++) { if (!is_text(p[i])) star_fail(s, "%s should be names", call_what(b, n)); ADD(o, said(p[i])); }
    return o;
}

// ---- places
static size_t parts_of(Text t, char c) { size_t n = 1; for (size_t i = 0; i < t.n; i++) n += t.p[i] == c; return n; }
/// How many numbers stand between the commas of it.
static size_t numbers_in(Text t) { size_t n = 0, from = 0; double x; for (size_t i = 0; i <= t.n; i++) if (i == t.n || t.p[i] == ',') { n += call_real_in((Text){t.p + from, i - from}, &x); from = i + 1; } return n; }
RSpot call_spot(Star *s, Val v, const char *what) {
    if (!is_text(v)) return (RSpot){.is = SPOT_AT, .at = vec3(s, v, what)};
    Text t = said(v), up, turn, off; double x;
    if (!t.n) { star_fail(s, "%s is an empty text: a place is a bone, \"hand_r\", with \"hand_r+0,-.1,0\" one beside it, or (x, y, z)", what); return (RSpot){0}; }
    if (call_split(&t, '^', &up) && (numbers_in(up) != 3 || parts_of(up, ',') != 3)) star_fail(s, "%s: after ^ go three numbers, metres in the world's axes, such as \"hand_r^0,0,.15\"", what);
    if (call_split(&t, '@', &turn) && !call_real_in(turn, &x)) star_fail(s, "%s: after the @ go degrees round the bone, 0 in front, 90 outside, 180 behind: \"spine_04:.5@0\"", what);
    Text whole_ = t;
    if (call_split(&t, '+', &off) && numbers_in(off) != 3) star_fail(s, "%s: a place from a bone is \"hand_r+0,-0.1,0\", not %q", what, whole_);
    return (RSpot){.is = SPOT_ON, .on = said(v)};
}
static bool has_letter(Text t, char c) { return t.n && memchr(t.p, c, t.n); }
static bool mounted_at(const RSpotMay at) { return at && at->is == SPOT_ON && has_letter(at->on, '@'); }
/// The bone a place names.
static Text bone_of(Text t) { size_t n = 0; while (n < t.n && t.p[n] != '+' && t.p[n] != ':' && t.p[n] != '@') n++; return (Text){t.p, n}; }
/// The three numbers that stand between the commas of it.
static D3 three_in(Text t) { D3 o = {0}; size_t n = 0; Text one; double x; for (bool more = true; more && n < 3;) { one = t; more = call_split(&one, ',', &t); if (call_real_in(one, &x)) o.c[n++] = x; } return o; }
static Text written(Star *s, double x) { return forge_real(store(s)->m, x); }
static Text off_text(Star *s, Text on, char mark, Text off) { D3 v = three_in(off); Text x = written(s, -v.c[0]), y = written(s, v.c[1]), z = written(s, v.c[2]); return SAY("%.*s%c%.*s,%.*s,%.*s", TX(on), mark, TX(x), TX(y), TX(z)); }
/// The same place on the other side: `upperarm_l:.4+.1,0,0@30`.
static RSpot across(Star *s, const RSpot *at) {
    if (at->is == SPOT_AT) return (RSpot){.is = SPOT_AT, .at = d3(-at->at.c[0], at->at.c[1], at->at.c[2])};
    Text t = at->on, up, turn, off, share; RSpot o = {.is = SPOT_ON};
    if (call_split(&t, '^', &up)) { RSpot on = {.is = SPOT_ON, .on = t}; o.on = off_text(s, across(s, &on).on, '^', up); return o; }
    bool turned_ = call_split(&t, '@', &turn), moved = call_split(&t, '+', &off); size_t n = 0; double x = 0.;
    while (n < t.n && t.p[n] != ':') n++;
    share = (Text){t.p + n, t.n - n}; t.n = n;
    Text bone = call_other(s, t);
    o.on = SAY("%.*s%.*s", TX(bone), TX(share));
    if (moved) o.on = off_text(s, o.on, '+', off);
    // Outside is outside on either arm; round the middle of the body the other side is the other way.
    if (turned_ && recipe_alike(bone, t)) { call_real_in(turn, &x); turn = written(s, -x); }
    if (turned_) o.on = SAY("%.*s@%.*s", TX(o.on), TX(turn));
    return o;
}
static RSpotMay across_may(Star *s, const RSpotMay at) { return at ? NEW(RSpot, across(s, at)) : NULL; }
static RTextOpt other_may(Star *s, RTextOpt t) { if (t.is) t.v = call_other(s, t.v); return t; }
static RSpotMay spot_may(Bound *b, const char *n, const char *what) { Star *s = b->s; return has(b, n) ? NEW(RSpot, call_spot(s, got(b, n), what)) : NULL; }
static const char *const BONE[] = {"name", "parent", "at", "rot"}, *const SOCKET[] = {"name", "bone", "at", "rot"};
METHOD(do_bone, "bone", BONE, 1,
    RBoneRecipe o = {.name = text(&b, "name", ""), .span = at}; o.parent = maybe_text(&b, "parent"); o.at.is = SPOT_AT; if (has(&b, "at")) o.at = call_spot(s, got(&b, "at"), "bone() `at`");
    o.rot = three(&b, "rot", d3(0., 0., 0.)); if (!BAD) ADD(f->bones, o);)
METHOD(do_socket, "socket", SOCKET, 2,
    RBoneRecipe o = {.socket = true, .span = at}; Text parent = text(&b, "bone", ""); D3 p = three(&b, "at", d3(0., 0., 0.)); Mem *m = store(s)->m; Text x = forge_real(m, p.c[0]); Text y = forge_real(m, p.c[1]); Text z = forge_real(m, p.c[2]);
    o.parent = (RTextOpt){true, parent}; o.name = text(&b, "name", ""); o.at = (RSpot){.is = SPOT_ON, .on = SAY("%.*s+%.*s,%.*s,%.*s", TX(parent), TX(x), TX(y), TX(z))}; o.rot = three(&b, "rot", d3(0., 0., 0.)); if (!BAD) ADD(f->bones, o);)

// ---- the body as cloth lies on it
/// A list of its own, for what goes on being added to where it comes from.
#define OWN(list) do { __auto_type l_ = &(list); __auto_type was_ = *l_; l_->p = NULL; l_->n = l_->cap = 0; for (size_t i_ = 0; i_ < was_.n; i_++) ADD(*l_, was_.p[i_]); } while (0)
bool call_body_of(Star *s, const RFigureRecipe *f, RShape *out) {
    RFigureRecipe r = *f; const RSpan none = {.file = {"", 0}}; bool *kept = star_room(s, f->parts.n + 1); size_t *before = star_room(s, (f->parts.n + 1) * sizeof *before), n = 0;
    if (!r.base && !r.human && !r.beast && !r.bird && !r.lumps.n && !r.parts.n) { star_fail(s, "%t has no body yet for cloth to lie on: make it first", r.name); return false; }
    r.parts = (RWorns){0}; r.plates = (RPlateRecipes){0}; r.shoes = (RShoesRecipes){0}; r.gloves = (RGlovesRecipes){0}; r.clothes = (RGarments){0}; r.bones = (RBoneRecipes){0};
    for (size_t i = 0; i < f->parts.n; i++) {
        RWorn p = f->parts.p[i];
        kept[i] = call_garb_lain_on(s, &p.part.shape) && !(f->human && call_is_bone(&p)); before[i] = n; n += kept[i];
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
    // Cloth lies on the body, not on its hair.
    if (r.human) { RHumanRecipe *h = NEW(RHumanRecipe, *r.human); h->hair = (RHumanHairOpt){0}; h->shapes = (RTexts){0}; h->bare_brow = h->bare_lid = false; h->plain_eyes = true; OWN(h->fat); r.human = h; }
    if (r.beast) { RBeastRecipe *h = NEW(RBeastRecipe, *r.beast); h->shapes = (RTexts){0}; h->strands = false; r.beast = h; }
    OWN(r.lumps); OWN(r.panels); OWN(r.hides); OWN(r.stains); OWN(r.inks); OWN(r.grafts); OWN(r.hung); OWN(r.stuffs); OWN(r.holds); OWN(r.clips); OWN(r.blend); OWN(r.sets); OWN(r.opens);
    for (size_t i = 0; i < r.opens.n; i++) { ROpenWhat *w = &AT(r.opens, i).taken.what; w->parts = (uint32_t)AFTER(w->parts); }
    for (size_t i = 0; i < r.clips.n; i++) { RActNoSpans *l = &AT(r.clips, i).acts; OWN(*l); for (size_t j = 0; j < l->n; j++) if (AT(*l, j).a.is == ACT_KEY) OWN(AT(*l, j).a.key.keys); }
    r.grooms = (__typeof__(r.grooms)){0}; r.hairs = (__typeof__(r.hairs)){0}; r.twist = NULL;
    for (size_t i = 0; i < f->bones.n; i++) {
        const RBoneRecipe *o = &f->bones.p[i]; bool on = !o->socket;
        for (size_t k = 0; k < r.parts.n && !on; k++) { const RSpot *at = r.parts.p[k].on; if (at && at->is == SPOT_ON) { Text t = at->on, rest; (void)call_split(&t, '+', &rest); on = recipe_alike(t, o->name); } }
        if (on) ADD(r.bones, *o);
    }
    *out = solid_of(s, (RSolid){.is = SOLID_BODY, .body = NEW(RFigureRecipe, r)});
    return true;
}


// ---- the skeleton and the body
NAMES(SKELETON, "kind", "height", "legs", "arms", "width", "head", "neck", "length", "fingers", "tail")
METHOD(do_skeleton, "skeleton", SKELETON, 1,
    Text kind = text(&b, "kind", ""); const char *name = call_ended(s, kind); Build o = {0}; SkelBones all = {0}; const char *why = NULL;
    o.height = call_over_none(s, real(&b, "height", skel_tall(name)), "skeleton() `height`");
    if (!BAD && o.height > 60.) star_fail(s, "skeleton() `height` is in metres: %g is not a height", o.height);
    double *const TO[] = {&o.legs, &o.arms, &o.width, &o.head, &o.neck, &o.length};
    for (size_t i = 0; i < COUNT(TO); i++) *TO[i] = call_over_none(s, real(&b, SKELETON[2 + i], 1.), call_what(&b, SKELETON[2 + i]));
    o.fingers = flag(&b, "fingers", true); o.tail = count(&b, "tail", recipe_is(kind, "quadruped") ? 5 : 0, 0); if (o.tail > 40) o.tail = 40;
    if (BAD) return WRONG_;
    if (!skel_template(store(s)->m, name, &o, call_near(s), &all, &why)) STOP("%s", why);
    if (f->base || f->bones.n) STOP("%t already has bones", f->name);
    for (size_t i = 0; i < all.n; i++) {
        SkelBone x = AT(all, i);
        ADD(f->bones, (RBoneRecipe){.name = recipe_words(x.name), .parent = x.on ? (RTextOpt){true, recipe_words(x.on)} : (RTextOpt){0}, .at = {.is = SPOT_AT, .at = wide(x.at)}, .span = at});
    })
static bool begun(const RFigureRecipe *f) { return f->base || f->bones.n || f->lumps.n; }
METHOD(do_human, "human", call_HUMAN, 0,
    RHumanRecipe h = {0}; call_human(&b, &h); call_guise_human(&b, &h); h.without = call_without(&b);
    for (size_t i = 0; i < h.without.n; i++) if (recipe_is(h.without.p[i], "face")) {
        static const char *const PLAIN[] = {"human", "child", "elf"};
        bool is = false; for (size_t k = 0; k < COUNT(PLAIN); k++) is |= recipe_is(h.kind, PLAIN[k]);
        if (!is) STOP("human() has a head with no face for %t, not for %q: its neck and jaw are too thick to be made plain", call_listed(s, PLAIN, COUNT(PLAIN)), h.kind);
        h.brows = false;
    }
    for (size_t i = 0; i < h.without.n; i++) if (recipe_is(h.without.p[i], "body")) { if (h.without.n > 1) STOP("human(without=\"body\") leaves the arms alone: nothing else to leave out"); h.arms_alone = true; }
    if (h.arms_alone) h.without = (RTexts){0};
    if (BAD) return WRONG_;
    if (begun(f)) STOP("human() comes first: it makes the skeleton and the skin, and %t already has some", f->name);
    call_human_bones(s, &h, at, &f->bones);
    // Brows and lashes are single hairs, but on a toon.
    h.bare_brow = h.bare_lid = !recipe_is(h.kind, "toon") && !h.arms_alone && !call_guise_locks(s);
    if (h.arms_alone) h.brows = false;
    // Where it looks from.
    if (h.arms_alone) { const double k = h.height / 1.75; ADD(f->bones, (RBoneRecipe){.name = T("camera"), .at = {.is = SPOT_ON, .on = SAY("head+0,%.*s,%.*s", TX(forge_real(store(s)->m, -.085 * k)), TX(forge_real(store(s)->m, .117 * k)))}, .parent = {true, T("head")}, .socket = true, .span = at}); }
    f->human = NEW(RHumanRecipe, h);)
METHOD(do_beast, "beast", call_BEAST, 1,
    RBeastRecipe h = {0}; call_beast(&b, &h);
    if (BAD) return WRONG_;
    if (begun(f)) STOP("beast() comes first: it makes the skeleton and the skin, and %t already has some", f->name);
    call_beast_bones(s, &h, at, &f->bones); f->beast = NEW(RBeastRecipe, h);)
METHOD(do_bird, "bird", call_BIRD, 1,
    RBirdRecipe h = {0}; call_bird(&b, &h);
    if (BAD) return WRONG_;
    if (begun(f)) STOP("bird() comes first: it makes the skeleton and the skin, and %t already has some", f->name);
    call_bird_bones(s, &h, at, &f->bones); f->bird = NEW(RBirdRecipe, h);)
/// What flesh.c does on it: the body as c/human has it, and places on its bones.
static void on_flesh(RFigureRecipe *f, Bound *b, RSpan at, void (*done)(FleshOf *f, Bound *b, RSpan at)) {
    Star *s = b->s; CallRead r = {store(s)->m, call_near(s), NULL}; PlaceAsk places = call_line_ask(&r, &f->bones); FleshOf o = {.f = f, .places = &places}; HumanRecipe h; size_t had = 0;
    if (f->human) { h = call_human_made(s, f->human); had = h.fat.n; o.human = &h; }
    done(&o, b, at);
    for (size_t i = had; f->human && !BAD && i < h.fat.n; i++) {
        const HumanFat *x = &AT(h.fat, i); const HumanLobe *l = &x->lobe;
        ADD(f->human->fat, (RHumanFat){.at = recipe_words(x->at), .much = x->much, .sag = x->sag, .folds = {x->has_folds, x->folds}, .lobe = {x->has_lobe, {{{l->from.c[0], l->from.c[1], l->from.c[2], l->way.c[0], l->way.c[1], l->way.c[2]}}, l->wide, l->drop, l->both}}, .span = at});
    }
}
METHOD(do_fat, "fat", call_FAT, 0, on_flesh(f, &b, at, call_fat);)
METHOD(do_maw, "maw", call_MAW, 1, on_flesh(f, &b, at, call_maw);)
METHOD(do_eye, "eye", call_EYE, 1, on_flesh(f, &b, at, call_eye);)
METHOD(do_crust, "crust", call_CRUST, 1, on_flesh(f, &b, at, call_crust);)
METHOD(do_horn, "horn", call_HORN, 1, on_flesh(f, &b, at, call_horn);)
METHOD(do_skin, "skin", call_SKIN, 0, on_flesh(f, &b, at, call_skin);)
METHOD(do_stain, "stain", call_STAIN, 1, on_flesh(f, &b, at, call_stain);)
METHOD(do_ink, "ink", call_INK, 0, on_flesh(f, &b, at, call_ink);)
NAMES(TWIST, "count", "bend", "fingers")
METHOD(do_twist, "twist", TWIST, 0,
    RTwistRecipe o = {.span = at}; o.count = count(&b, "count", 1, 1); o.bend = flag(&b, "bend", true); o.fingers = flag(&b, "fingers", false);
    if (!BAD && o.count > 3) star_fail(s, "twist() count is 1, 2 or 3 bones in each limb, got %i", (int64_t)o.count);
    if (!BAD) f->twist = NEW(RTwistRecipe, o);)
METHOD(do_rig_, "rig", call_BONED, 0, call_boned(f, &b, at);)
METHOD(do_mimic, "mimic", call_MIMIC, 0, call_mimic(f, &b, at);)
NAMES(BASE, "path", "drop", "clips", "turn", "scale", "bones")
METHOD(do_base, "base", BASE, 1,
    RFigureBase o = {.span = at}; o.path = text(&b, "path", ""); if (BAD || !call_reads(s, o.path)) return WRONG_;
    o.drop = call_names(&b, "drop"); o.clips = flag(&b, "clips", true); o.turn = real(&b, "turn", 0.); o.scale = call_over_none(s, real(&b, "scale", 1.), "base() `scale`");
    Val bones = got(&b, "bones");
    if (bones.kind == V_BOOL) o.as_is = !bones.b;
    else if (is_text(bones)) { if (!(o.fit = recipe_is(said(bones), "fit"))) star_fail(s, "base() `bones` is \"fit\" to put bones into a body that came with none, {\"their bone\": \"hand_l\", ..} or False, got %q", said(bones)); }
    else if (given(bones)) { const Val *p; size_t n = 0; if (bones.kind != V_DICT) star_fail(s, "base() `bones` is {\"their bone\": \"hand_l\", ..} for those it takes for the wrong ones, \"fit\" for a body with none, or False to leave their names alone");
        else if (star_items(s, bones, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) { Val v = star_get(s, bones, p[i]); if (!is_text(p[i]) || !is_text(v)) star_fail(s, "base() `bones` is names to names"); else ADD(o.map, (RTextText){said(p[i]), said(v)}); } }
    if (!BAD && (f->base || f->bones.n)) star_fail(s, "base() comes first, once: %t already has bones", f->name);
    if (!BAD) f->base = NEW(RFigureBase, o);)

// ---- places and lines on it
CALL(do_at) {
    UNUSED_;
    const RFigureRecipe *f = call_figure(s, self); CallLine l;
    if (!f || !call_line_at(s, &f->bones, said(a[0]), &l)) return WRONG_;
    return star_tuple(s, (Val[]){star_num(l.at.c[0]), star_num(l.at.c[1]), star_num(l.at.c[2])}, 3);
}
/// Lines as a recipe holds them.
static Val looks(Star *s, const CallLookeds *l) {
    Val *all = star_room(s, (l->n + 1) * sizeof *all);
    for (size_t i = 0; i < l->n; i++) {
        const CallLooked *p = &l->p[i]; Val *one = star_room(s, (p->n + 1) * sizeof *one);
        for (size_t k = 0; k < p->n; k++) { Val six[6]; for (int j = 0; j < 6; j++) six[j] = star_num(p->p[k].c[j]); one[k] = star_tuple(s, six, 6); }
        all[i] = star_list(s, one, p->n);
    }
    return star_list(s, all, l->n);
}
static Val one_or_both(Bound *b, const CallLooked *l) { Star *s = b->s; CallLookeds o = {0}; if (flag(b, "both", false)) ADD(o, call_line_other(store(s)->m, l)); ADD(o, *l); return BAD ? WRONG_ : looks(s, &o); }
CALL(do_line) {
    UNUSED_;
    OPTIONS(b, "line", 1, "places", "both");
    const RFigureRecipe *f = call_figure(s, self); const Val *p; size_t n = 0; RTexts places = {0}; CallLooked l = {0};
    if (!f || !star_a_list(s, or_none(&b, "places"), "line() `places`", &p, &n)) return WRONG_;
    for (size_t i = 0; i < n; i++) { if (!is_text(p[i])) STOP("line() goes through places such as \"spine_03@30\", not %v: points need no line(), give them as they are", p[i]); ADD(places, said(p[i])); }
    if (n < 2) STOP("line() goes through two places or more");
    RReal6Bools all = call_drawn(s, f, &places, false, "line()");
    for (size_t i = 0; i < all.n; i++) ADD(l, all.p[i].a);
    return BAD ? WRONG_ : one_or_both(&b, &l);
}
CALL(do_ring) {
    UNUSED_;
    OPTIONS(b, "ring", 1, "place", "tilt", "turn", "both");
    const RFigureRecipe *f = call_figure(s, self); Text at = text(&b, "place", ""); double tilt = real(&b, "tilt", 0.), turn = real(&b, "turn", 0.); CallLine p; CallLooked l = {0};
    if (!f || BAD) return WRONG_;
    if (!has_letter(at, '@')) at = SAY("%.*s@0", TX(at));
    if (!call_line_at(s, &f->bones, at, &p)) return WRONG_;
    call_line_ring(store(s)->m, &p, tilt, turn, &l);
    return one_or_both(&b, &l);
}
CALL(do_seams) {
    UNUSED_;
    const RFigureRecipe *f; const Val *p; size_t n = 0; RTexts names = {0}; CallLookeds l = {0};
    if (!star_items(s, a[0], &p, &n)) return WRONG_;
    for (size_t i = 0; i < n; i++) { if (!is_text(p[i])) STOP("seams() takes names: %s", call_line_names(s)); ADD(names, said(p[i])); }
    if (!n) STOP("seams() takes names: %s", call_line_names(s));
    if (!(f = call_figure(s, self))) return WRONG_;
    call_line_seams(s, f, &names, &l);
    return BAD ? WRONG_ : looks(s, &l);
}

// ---- muscles
/// A muscle's options that bars and eggs share, and the muscle again on the other side.
static void lump(RFigureRecipe *f, Bound *b, RSpot a, const RSpot *end, D3 r, RSpan at) {
    Star *s = b->s; RLumpRecipe o = {.a = a, .r = r, .span = at};
    if (BAD) return;
    if (end) o.b = NEW(RSpot, *end);
    o.bone = maybe_text(b, "bone"); o.rot = three(b, "rot", d3(0., 0., 0.)); o.melt = real_above(b, "melt", 0.02, 0.); o.mat = maybe_text(b, "mat"); o.hollow = flag(b, "hollow", false);
    bool both = flag(b, "both", false);
    if (BAD) return;
    if (both) { RLumpRecipe x = o; x.bone = other_may(s, o.bone); x.a = across(s, &o.a); x.b = across_may(s, o.b); x.rot = d3(o.rot.c[0], -o.rot.c[1], -o.rot.c[2]); ADD(f->lumps, x); }
    ADD(f->lumps, o);
}
NAMES(CAP, "a", "b", "r", "r2", "bone", "melt", "mat", "hollow", "both", "rot")
METHOD(do_cap, "cap", CAP, 3,
    if (has(&b, "rot")) star_fail(s, "cap() goes from `a` to `b`, which say how it lies: no `rot`; an egg() has one");
    double r = call_over_none(s, real(&b, "r", 0.), "cap() `r`"); double r2 = call_over_none(s, real(&b, "r2", r), "cap() `r2`");
    if (!BAD && has(&b, "r") && r > 1. && r > 1.8 * call_size_of(f)) star_fail(s, "cap() `r` is in metres: %g is more than %t is tall", r, f->name);
    RSpot from = call_spot(s, or_none(&b, "a"), "cap() `a`"); RSpot to = call_spot(s, or_none(&b, "b"), "cap() `b`");
    lump(f, &b, from, &to, d3(r, r2, 0.), at);)
NAMES(EGG, "at", "r", "rot", "bone", "melt", "mat", "hollow", "both")
METHOD(do_egg, "egg", EGG, 2,
    Val v = or_none(&b, "r"); D3 r; if (numeric(v)) { double x = num(s, v, "egg() `r`"); r = d3(x, x, x); } else r = vec3(s, v, "egg() `r`");
    if (!BAD && (r.c[0] <= 0. || r.c[1] <= 0. || r.c[2] <= 0.)) star_fail(s, "egg() `r` should be above zero");
    lump(f, &b, call_spot(s, or_none(&b, "at"), "egg() `at`"), NULL, r, at);)
NAMES(GROW, "cell", "soft", "tris")
METHOD(do_grow, "grow", GROW, 0,
    RGrowRecipe o = {.span = at}; o.cell = real_above(&b, "cell", 0., 0.); o.soft = count(&b, "soft", 1, 0); if (o.soft > 20) o.soft = 20;
    o.tris = (uint32_t)within(real_above(&b, "tris", 0., 0.), 0., 4294967295.); if (!BAD) f->grow = NEW(RGrowRecipe, o);)

// ---- worn and held
static const D3 UNTURNED = {{0., 0., 0.}};
/// Mirrored: what it is, and where it stands.
static RPart part_across(Star *s, RPart p) { Xf flip = xf_scale(d3(-1., 1., 1.)), half = xf_after(&flip, &p.xf); p.shape = solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {p.shape, flip}}); p.xf = xf_after(&half, &flip); return p; }
/// The bone it goes by where none was named.
static RTextOpt bone_or(Bound *b, const RSpotMay at) { RTextOpt o = maybe_text(b, "bone"); return !o.is && at && at->is == SPOT_ON ? (RTextOpt){true, bone_of(at->on)} : o; }
/// How it swings, NULL for not; `usual`, `bones`: what holds where nothing is said.
static RSwingMay swings(Bound *b, double usual, uint32_t bones) {
    Star *s = b->s; Val v = got(b, "swing"); double swing = !given(v) ? usual : v.kind == V_BOOL ? (v.b ? 1. : 0.) : real(b, "swing", 1.);
    if (!BAD && !among(swing, 0., 2.)) star_fail(s, "add() `swing` is True or how much it swings, from 0 to 2, not %g", swing);
    if (swing > 0.) { bones = count(b, "bones", bones, 0); return NEW(RSwing, (RSwing){swing, bones < 64 ? bones : 64}); }
    if (has(b, "bones")) star_fail(s, "bones= is how many swing=True may put in");
    return NULL;
}
static void add_kit(RFigureRecipe *f, Bound *b, const CallKit *k, RSpan span) {
    Star *s = b->s; const Text *names = call_kit_named(s, k, got(b, "mats"));
    if (!names) return;
    RSpotMay at = spot_may(b, "at", "add() `at`"); RTextOpt bone = bone_or(b, at); bool mounted = mounted_at(at);
    if (k->plumb.is && !mounted) star_fail(s, "add(): this hangs from what is worn: at= a place on it with degrees round its bone, such as \"pelvis@95\" (0 the front, 90 the left side)");
    D3 rot = three(b, "rot", UNTURNED); bool both = flag(b, "both", false); double sink = real(b, "sink", 0.), uvscale = real(b, "uvscale", 1.), wear_all = real(b, "wear_all", 0.);
    // All of it is one thing, in one piece where nothing else is said.
    if (k->plumb.is && has(b, "swing")) star_fail(s, "add(): this hangs and swings of itself: leave out swing=");
    const RSwingMay swing = swings(b, 0., 1);
    if (BAD) return;
    bool rides = mounted && !k->plumb.is && !swing && !has(b, "bone");
    for (int right = 0; right <= both; right++) for (size_t i = 0; i < k->parts.n; i++) {
        const RShape *shape = &k->parts.p[i].shape; RPart part = {.shape = *shape, .mat = names[i], .xf = xf_at(UNTURNED, rot), .uv = recipe_uv(shape), .uvscale = uvscale, .wear_all = wear_all, .span = span};
        RWorn o = {.part = right ? part_across(s, part) : part, .on = right ? across_may(s, at) : at, .bone = right ? other_may(s, bone) : bone, .sink = sink, .with = i > 0, .rides = rides, .plumb = k->plumb, .swing = swing};
        if (both && o.plumb.is) o.plumb.v = SAY("%.*s_%s", TX(k->plumb.v), right ? "r" : "l");
        ADD(f->parts, o);
    }
}
static Text starred(Star *s, Text m, Text mat) {
    const char *o = "";
    for (size_t i = 0; i < m.n; i++) o = m.p[i] == '*' ? call_say(s, "%s%.*s", o, TX(mat)) : call_say(s, "%s%c", o, m.p[i]);
    return recipe_words(o);
}
/// What a garment brings beside its own cloth goes on with it, each thing in its own stuff.
static void beside(Star *s, const RWorn *of, RWorns *more) {
    RTextShapes all = {0};
    call_garb_outfit(s, &of->part.shape, &all);
    for (size_t i = 0; i < all.n; i++) { RPart p = of->part; p.shape = AT(all, i).b; p.mat = starred(s, AT(all, i).a, of->part.mat); p.inside = (RTextOpt){0}; ADD(*more, (RWorn){.part = p}); }
}
static bool contains(Text t, const char *w) { size_t n = strlen(w); for (size_t i = 0; i + n <= t.n; i++) if (!memcmp(t.p + i, w, n)) return true; return false; }
static bool same_fall(const RShape *a, const RClothFall *fall) { const RClothFall *o = call_garb_fall(a); return o && fall ? recipe_same(recipe_way_RClothFall(), o, fall) : !o && !fall; }
static void put_on(Star *s, RFigureRecipe *f, RWorn one) {
    RShape *shape = &one.part.shape; Text kind = call_garb_kind(shape); RWorns more = {0}; uint32_t n;
    // Its ends hang loose: what is behind them is seen beside them. And the collar it is wound round stands inside it, turned down over nothing.
    if (kind.n >= 4 && !memcmp(kind.p, "neck", 4)) one.hide = false;
    if (recipe_is(kind, "neckcloth")) for (size_t i = 0; i < f->parts.n; i++) call_garb_collarless(s, &AT(f->parts, i).part.shape);
    beside(s, &one, &more);
    if (call_garb_buttons(shape, &n)) {
        const RClothFall *fall = call_garb_fall(shape);
        // These are instead of those the garment came with.
        if (call_garb_has(shape, "buttons")) {
            RWorns left = {0}; uint32_t k;
            for (size_t i = 0; i < f->parts.n; i++) { const RWorn *p = &AT(f->parts, i); if (!call_garb_buttons(&p->part.shape, &k) || !same_fall(&p->part.shape, fall)) ADD(left, *p); }
            f->parts = left;
        }
        // Two rows of metal buttons make a coat a uniform: its edges are laced in the same metal, and there are cords on its shoulders.
        static const char *const METAL[][2] = {{"brass", "a4884f"}, {"gold", "a88a4e"}, {"gilt", "a88a4e"}, {"silver", "a9aaab"}};
        Text low = star_lower(s, one.part.mat); const char *metal = NULL;
        for (size_t i = 0; i < COUNT(METAL) && !metal; i++) if (contains(low, METAL[i][0])) metal = METAL[i][1];
        if (n >= 6 && metal) {
            for (size_t i = 0; i < f->parts.n; i++) { RWorn *p = &AT(f->parts, i); if (same_fall(&p->part.shape, fall) && call_garb_uniform(s, &p->part.shape, metal)) beside(s, p, &more); }
            if (more.n) (void)call_garb_uniform(s, shape, metal);
        }
    }
    RTextOpt braces = call_garb_mat(shape, "braces");
    if (braces.is && recipe_is(call_garb_kind(shape), "trousers")) {
        RPart p = one.part; bool is = false;
        for (size_t i = f->parts.n; i-- && !is;) is = call_garb_with(s, &AT(f->parts, i).part.shape, "braces", 0.034, &p.shape);
        if (!is) { star_fail(s, "add(): braces go over a shirt: add the shirt before the trousers that have them"); return; }
        p.mat = braces.v; p.inside = (RTextOpt){0}; ADD(more, (RWorn){.part = p});
    }
    ADD(f->parts, one);
    for (size_t i = 0; i < more.n; i++) ADD(f->parts, AT(more, i));
}
NAMES(ADDED, "shape", "mat", "at", "rot", "bone", "inside", "uv", "uvscale", "wear_all", "both", "hide", "swing", "bones", "bend", "sink", "sharp")
NAMES(KIT, "shape", "mats", "at", "rot", "bone", "uvscale", "wear_all", "both", "sink", "swing", "bones")
CALL(do_add) {
    UNUSED_;
    const Val *p; size_t n = 0; RFigureRecipe *f = call_figure(s, self); RSpan span = here(s);
    if (!f || !star_items(s, a[0], &p, &n)) return WRONG_;
    Val first = n ? p[0] : star_get(s, a[1], star_text(s, T("shape"))); const CallKit *k = held(first, &call_KIT);
    BOUND(b);
    if (!star_bind(s, &b, "add", k ? KIT : ADDED, k ? COUNT(KIT) : COUNT(ADDED), k ? 1 : 2, a[0], a[1])) return WRONG_;
    // A kit: each of its parts in its own stuff, all in one place.
    if (k) { add_kit(f, &b, k, span); return BAD ? WRONG_ : self; }
    RWorn o = {.part = {.shape = call_shape(s, or_none(&b, "shape"), "add() `shape`"), .span = span}}; RShape *shape = &o.part.shape;
    if (BAD) return WRONG_;
    // What is sculpted is worn and held as a light copy, its detail baked by texture().
    if (recipe_is_fine(shape)) *shape = solid_of(s, (RSolid){.is = SOLID_FEWER, .fewer = {*shape, 12000, 0., NULL}});
    o.on = spot_may(&b, "at", "add() `at`"); o.bone = bone_or(&b, o.on);
    bool mounted = mounted_at(o.on);
    o.bend = flag(&b, "bend", false); o.sink = real(&b, "sink", 0.);
    if (!BAD && !mounted && (o.bend || o.sink != 0.)) star_fail(s, "add() `%s` is for what is mounted on the surface: at= a place with degrees round its bone, \"spine_04:.5@0\"", o.bend ? "bend" : "sink");
    Text uv = text(&b, "uv", recipe_uv(shape) == UV_KEPT ? "wrap" : "box");
    if (recipe_is(uv, "box")) o.part.uv = UV_BOX; else if (recipe_is(uv, "wrap") || recipe_is(uv, "kept")) o.part.uv = UV_KEPT; else star_fail(s, "uv should be \"box\" or \"wrap\", not %q", uv);
    o.part.mat = text(&b, "mat", ""); o.part.inside = maybe_text(&b, "inside"); o.part.xf = xf_at(UNTURNED, three(&b, "rot", UNTURNED)); o.part.uvscale = real(&b, "uvscale", 1.); o.part.wear_all = real(&b, "wear_all", 0.); o.part.sharp = call_own_sharp(&b);
    bool both = flag(&b, "both", false);
    o.hide = flag(&b, "hide", call_garb_worn(shape) && !call_garb_cord(shape) && !call_garb_sewn(shape));
    // Round both legs on the legs' own bones, a skirt tears in the first step.
    o.swing = swings(&b, call_garb_hangs(shape) ? 1. : 0., 0);
    const RClothFall *fall = o.swing && !call_garb_cord(shape) ? call_garb_fall(shape) : NULL;
    if (fall && !fall->pin.n && !(fall->cut.is == CUT_WEAR || fall->cut.is == CUT_HANG || fall->cut.is == CUT_SCARF || fall->cut.is == CUT_SEWN || fall->cut.is == CUT_CURTAIN)) star_fail(s, "add(): cloth swings from where it is pinned, and nothing pins this: pin=\"top\" where it is cut");
    o.rides = mounted && !o.swing && !has(&b, "bone");
    if (BAD) return WRONG_;
    if (both) { RWorn x = o; x.part = part_across(s, o.part); x.on = across_may(s, o.on); x.bone = other_may(s, o.bone); ADD(f->parts, x); }
    put_on(s, f, o);
    return BAD ? WRONG_ : self;
}
NAMES(WEAR, "mat", "bones", "out", "soft", "hide", "folds", "fabric", "crease", "seams", "pulls", "fine", "rings")
METHOD(do_wear, "wear", WEAR, 2,
    RGarment o = {.span = at}; RCreases c = {0}; if (real(&b, "out", 0.) > 0.3 * most(1., call_size_of(f))) star_fail(s, "wear() `out` is how far it stands off the skin, in metres: .008 is usual, .05 a thick coat, not %g", real(&b, "out", 0.)); c.much = real(&b, "folds", 0.);
    if (!BAD && !among(c.much, 0., 3.)) star_fail(s, "wear() `folds` is how much cloth there is to spare: 0 none, 1 a tailored jacket, 2 loose, 3 at most");
    if (BAD) return WRONG_;
    if (c.much > 0.) {
        Mem *m = store(s)->m; Text name = text(&b, "fabric", "cotton"); const MatsFabric *of = BAD ? NULL : mats_fabric(m, name);
        if (BAD) return WRONG_;
        if (!of) STOP("%t", mats_no_fabric(s, m, name, "wear() `fabric`: "));
        // What bends less readily creases more broadly.
        c.wide = real(&b, "crease", round(0.022 * pow(of->is.bend / 1.5e-5, 0.15) * 1e4) / 1e4);
        if (!BAD && !among(c.wide, 0.006, 0.12)) star_fail(s, "wear() `crease` is how broad a crease is, in metres: 0.006 to 0.12");
        if (!BAD && has(&b, "seams")) c.seams = call_body_lines(s, f, got(&b, "seams"), false, "wear() `seams`");
        if (!BAD && has(&b, "pulls")) c.pulls = call_body_lines(s, f, got(&b, "pulls"), false, "wear() `pulls`");
        c.fine = count(&b, "fine", 1, 0); if (c.fine > 3) c.fine = 3;
        o.creases = NEW(RCreases, c);
    } else for (size_t i = 6; i < 11; i++) if (has(&b, WEAR[i])) STOP("wear() `%s` is of its creases: say folds=1 with it", WEAR[i]);
    o.mat = text(&b, "mat", ""); o.bones = call_names(&b, "bones"); o.out = call_over_none(s, real(&b, "out", 0.008), "wear() `out`"); o.soft = count(&b, "soft", 2, 0); if (o.soft > 30) o.soft = 30;
    o.hide = flag(&b, "hide", true); if (has(&b, "rings")) o.rings = (RBoolOpt){true, flag(&b, "rings", true)};
    if (!BAD) ADD(f->clothes, o);)
METHOD(do_panel, "panel", call_LAID, 3, call_panel(f, &b, at);)
METHOD(do_cord, "cord", call_CORD, 2, call_cord(f, &b, at);)
METHOD(do_bandage, "bandage", call_BANDAGE, 1, call_bandage(f, &b, at);)
CALL(do_chain) { UNUSED_; RFigureRecipe *f = call_figure(s, self); if (f) call_said_hung(s, f, false, a); return BAD ? WRONG_ : self; }
CALL(do_necklace) { UNUSED_; RFigureRecipe *f = call_figure(s, self); if (f) call_said_hung(s, f, true, a); return BAD ? WRONG_ : self; }
CALL(do_weights) { UNUSED_; RFigureRecipe *f = call_figure(s, self); if (!f || !call_reads(s, said(a[0]))) return WRONG_; f->weights = (RTextOpt){true, said(a[0])}; return self; }

// ---- its face, its paint and how it is finished
static bool among_words(Text t, const char *const *all, size_t n) { for (size_t i = 0; i < n; i++) if (recipe_is(t, all[i])) return true; return false; }
NAMES(FACE, "name", "pulls", "both")
METHOD(do_face, "face", FACE, 1,
    Text name;
    if (!has(&b, "pulls")) {
        name = text(&b, "name", ""); if (BAD) return WRONG_;
        bool human = among_words(name, mien_SHAPES, COUNT(mien_SHAPES)) || among_words(name, speak_NAMES, SPEAK_SHAPES); bool beast = among_words(name, beast_SHAPES, BEAST_SHAPES); bool animal = !f->human && f->beast;
        if (!f->human && !f->beast && (human || beast)) STOP("face() %q with no pulls is for a human() or a beast() body; give pulls: [(place, reach, (x, y, z)), ..]", name);
        if (!(animal ? beast : human)) STOP("face() %q is no ready shape of a %s() face (%t); your own needs pulls: [(place, reach, (x, y, z)), ..]", name, animal ? "beast" : "human", animal ? call_listed(s, beast_SHAPES, BEAST_SHAPES) : call_listed(s, mien_SHAPES, COUNT(mien_SHAPES)));
        // Once each: eyes() has given it all of them, and two shapes of one name are one too many for any engine.
        for (size_t i = 0; i < (animal ? f->beast->shapes.n : f->human->shapes.n); i++) { Text is = animal ? AT(f->beast->shapes, i) : AT(f->human->shapes, i); if (is.n == name.n && !memcmp(is.p, name.p, name.n)) return self; }
        if (animal) ADD(f->beast->shapes, name); else ADD(f->human->shapes, name);
        return self;
    }
    RFaceShape o = {.span = at}; bool both = flag(&b, "both", false); const Val *p; const Val *q; size_t n = 0; size_t k = 0;
    if (BAD || !star_a_list(s, or_none(&b, "pulls"), "face() `pulls`", &p, &n)) return WRONG_;
    for (size_t i = 0; i < n; i++) {
        if (!star_a_list(s, p[i], "face() pull", &q, &k)) return WRONG_;
        if (k != 3) STOP("face() pulls are (centre, reach, (x, y, z))");
        RSpotRealD3 x = {0}; x.a = call_spot(s, q[0], "face() centre"); if (BAD) return WRONG_; x.b = call_over_none(s, num(s, q[1], "face() reach"), "face() reach"); if (BAD) return WRONG_; x.c = vec3(s, q[2], "face() pull"); if (BAD) return WRONG_;
        if (both) ADD(o.pulls, (RSpotRealD3){across(s, &x.a), x.b, d3(-x.c.c[0], x.c.c[1], x.c.c[2])});
        ADD(o.pulls, x);
    }
    o.name = text(&b, "name", ""); if (!BAD) ADD(f->faces, o);)
CALL(do_eyes) {
    UNUSED_;
    OPTIONS(b, "eyes", 0, "mat", "close");
    RFigureRecipe *f = call_figure(s, self); Text mat = text(&b, "mat", "Eye");
    if (!f || BAD) return WRONG_;
    #define EVERY(shapes, list, many) for (size_t i = 0; i < many; i++) { bool is = false; for (size_t j = 0; j < shapes.n; j++) is |= recipe_is(AT(shapes, j), list[i]); if (!is) ADD(shapes, recipe_words(list[i])); }
    bool close = flag(&b, "close", false);
    if (BAD) return WRONG_;
    if (close && !f->human) STOP("eyes() `close` is for a human(): the 52 shapes of face capture, every tooth, wet lids. A head of your own or a file's gets those shapes from f.mimic()");
    if (close) EVERY(f->human->shapes, speak_NAMES, SPEAK_SHAPES)
    else if (f->human) EVERY(f->human->shapes, mien_SHAPES, COUNT(mien_SHAPES))
    if (f->beast) EVERY(f->beast->shapes, beast_SHAPES, BEAST_SHAPES)
    f->eyes = (RTextOpt){true, mat};
    return self;
}
CALL(do_texture) {
    UNUSED_;
    RFigureRecipe *f = call_figure(s, self); RTexture *t = f ? call_texture(s, a) : NULL;
    if (!t) return WRONG_;
    // An insect and a fish come painted: what is not named here stays as it is.
    if (f->texture) {
        const RTexture *was = f->texture;
        for (size_t i = 0; i < was->mats.n; i++) {
            bool named = false;
            for (size_t k = 0; k < t->mats.n; k++) named |= recipe_alike(t->mats.p[k].a, was->mats.p[i].a);
            if (!named) { const RTextMat m = was->mats.p[i]; ADD(t->mats, m); }
        }
    }
    f->texture = t;
    call_coat_usual(s, f);
    return BAD ? WRONG_ : self;
}
CALL(do_body) { UNUSED_; const RFigureRecipe *f = call_figure(s, self); RShape o; return f && call_body_of(s, f, &o) ? call_solid(s, o) : WRONG_; }
NAMES(DONE, "ao", "sharp", "lods", "full", "tris")
METHOD(do_done, "done", DONE, 0,
    RFinish o = {0}; const Val *p; size_t n = 0; Val lods = got(&b, "lods"); Val tris = got(&b, "tris"); double most_ = 0.;
    if (!given(lods)) { ADD(o.lods, 0.5); ADD(o.lods, 0.2); }
    else if (star_a_list(s, lods, "done() `lods`", &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(o.lods, num(s, p[i], "done() `lods`"));
    for (size_t i = 0; i < o.lods.n && !BAD; i++) if (AT(o.lods, i) <= 0. || AT(o.lods, i) >= 1.) star_fail(s, "done() `lods` are shares of the triangles, such as [.5, .2]");
    if (given(tris) && !BAD) { most_ = num(s, tris, "done() `tris`"); if (!BAD && !among(most_, 200., 5e6)) star_fail(s, "done() `tris` is the most triangles all of it may have, 200 to 5 million, such as 60000, not %g", most_); if (!BAD) o.tris = (RU32Opt){true, (uint32_t)most_}; }
    o.ao = real_above(&b, "ao", 0.1, 0.); o.sharp = real(&b, "sharp", 60.); o.full = flag(&b, "full", false);
    if (BAD) return WRONG_;
    // A person in clothes is for a game, all of them in what one may cost there, unless a finer body or another number was asked for.
    if (!o.tris.is && !o.full && f->human && f->human->tris <= 60000) for (size_t i = 0; i < f->parts.n; i++) if (call_garb_worn(&f->parts.p[i].part.shape)) o.tris = (RU32Opt){true, 120000};
    f->done = NEW(RFinish, o);)
NAMES(CLIP, "name", "seconds", "fps", "loop")
CALL(do_clip) {
    UNUSED_;
    BOUND(b);
    if (!star_bind(s, &b, "clip", CLIP, COUNT(CLIP), 1, a[0], a[1])) return WRONG_;
    RFigureRecipe *f = call_figure(s, self); RClipRecipe o = {.name = text(&b, "name", ""), .span = here(s)};
    if (has(&b, "seconds")) o.seconds = (RRealOpt){true, call_over_none(s, real(&b, "seconds", 1.), "clip() `seconds`")};
    o.fps = real(&b, "fps", 30.);
    if (!BAD && (!among(o.fps, 1., 240.) || (o.seconds.is && o.seconds.v > 600.))) star_fail(s, "clip() is 1 to 240 frames a second and up to 600 seconds");
    o.looped = flag(&b, "loop", false);
    if (!f || BAD) return WRONG_;
    for (size_t i = 0; i < f->clips.n; i++) if (recipe_alike(f->clips.p[i].name, o.name)) STOP("%t already has a clip named %t", f->name, o.name);
    ADD(f->clips, o);
    return star_host(s, &call_CLIP, NEW(CallClip, (CallClip){((const Handle *)self.host->of)->index, f->clips.n - 1, o.name}));
}

// ---- hair
CALL(do_hair) {
    UNUSED_;
    BOUND(b);
    if (!star_bind(s, &b, "hair", call_HAIR, COUNT(call_HAIR), 1, a[0], a[1])) return WRONG_;
    call_hair_named(&b);
    RFigureRecipe *f = BAD ? NULL : call_figure(s, self); RSpan at = here(s);
    if (!f) return WRONG_;
    RHumanRecipe *h = f->human; size_t n = 0; RGroomRecipes grown = {0};
    if (!h && !f->base) STOP("hair() grows on a human() body or a base() with a person's bones; on another, groom() with lines=, or add() a solid");
    bool toon = h && recipe_is(h->kind, "toon"), solid = flag(&b, "solid", toon || call_guise_locks(s)), brows = false, lashes = false, plain = solid || toon;
    if (BAD) return WRONG_;
    if (!h && solid) STOP("hair(solid=True) is of human()'s own head: on a base() hair grows in strands and cards, or add() a solid");
    for (size_t i = 0; i < f->grooms.n; i++) if (!f->grooms.p[i].hair) f->grooms.p[n++] = f->grooms.p[i];
    f->grooms.n = n;
    RD3Opt color = call_hair_said(&b);
    if (BAD) return WRONG_;
    // The paint of thick locks is the body's: made already, it cannot have a colour that is said only now.
    if (solid && color.is && f->hairs.is) STOP("hair() says a colour after tex.body() has painted %t: call hair() before texture(), or say tex.body(f, hair=...)", f->name);
    if (h) h->hair = (RHumanHairOpt){0};
    if (solid) h->hair = (RHumanHairOpt){true, call_human_hair(&b, color)};
    if (BAD) return WRONG_;
    for (size_t i = 0; i < f->grooms.n; i++) { brows |= recipe_is(f->grooms.p[i].kind, "brows"); lashes |= recipe_is(f->grooms.p[i].kind, "lashes"); }
    if (h) { h->bare_brow = !plain || brows; h->bare_lid = !plain || lashes; }
    if (!solid) grown = call_hair(&b, at);
    for (size_t i = 0; i < grown.n; i++) ADD(f->grooms, grown.p[i]);
    return BAD ? WRONG_ : self;
}
METHOD(do_groom, "groom", call_GROOM, 0,
    RGroomRecipe g = call_groom(&b, at, NULL, f->beast != NULL); RHumanRecipe *h = f->human;
    if (BAD) return WRONG_;
    if (f->beast && !g.skin.is && !g.on.is && !g.lines.n && (recipe_is(g.kind, "fur") || recipe_is(g.kind, "mane"))) { call_coat(s, f, &g); return BAD ? WRONG_ : self; }
    if (h && h->hair.is && groom_scalp(&g.style) && !g.on.is) STOP("%t has hair(solid=True) already, thick locks as plain mesh: groom() is instead of it", f->name);
    if (h) { h->bare_brow |= recipe_is(g.kind, "brows"); h->bare_lid |= recipe_is(g.kind, "lashes"); }
    ADD(f->grooms, g);)

// ---- a vehicle whole: its parts, a bone for each that moves, points to hold on to, its paint and its clips (src/star_vehicle.rs)
METHOD(do_vehicle, "vehicle", call_VEHICLE, 1,
    RVehicleSpec v = {0}; call_vehicle(&b, &v); v.whole = true; bool clips = flag(&b, "clips", !v.wrecked); Mem *m = store(s)->m;
    if (BAD) return WRONG_;
    if (f->base || f->bones.n) STOP("vehicle() comes first: it makes the bones, and %t already has some", f->name);
    const Craft *rig = vehicle_built(m, &v); VehicleBones bones = vehicle_bones(rig); VehiclePoints points = vehicle_points(rig);
    ADD(f->bones, (RBoneRecipe){.name = recipe_words("root"), .at = {.is = SPOT_AT}, .span = at});
    for (size_t i = 0; i < bones.n; i++) { const VehicleBone *x = &bones.p[i]; ADD(f->bones, (RBoneRecipe){.name = recipe_words(x->name), .parent = {true, recipe_words(x->parent)}, .at = {.is = SPOT_AT, .at = x->at}, .span = at}); }
    for (size_t i = 0; i < points.n; i++) { const VehiclePoint *x = &points.p[i]; ADD(f->bones, (RBoneRecipe){.name = recipe_words(x->name), .parent = {true, recipe_words(x->bone)}, .at = {.is = SPOT_AT, .at = x->at}, .rot = x->rot, .socket = true, .span = at}); }
    for (size_t i = 0; i < vehicle_parts(rig); i++) {
        VehiclePart p = vehicle_part(rig, i, v.kind, v.look.state); RWorn w = {0};
        if (!p.tris) continue;
        w.part = (RPart){.mat = recipe_words(p.mat), .xf = xf_scale(d3(1., 1., 1.)), .grain = p.grain, .uv = UV_BOX, .uvscale = 1., .span = at};
        w.part.shape = solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_VEHICLE, .vehicle = {v, (uint16_t)i}})});
        w.bone = (RTextOpt){true, recipe_words(p.bone)}; ADD(f->parts, w);
    }
    if (clips) { RClipRecipes c = vehicle_clips(m, rig, v.kind, at); for (size_t i = 0; i < c.n; i++) ADD(f->clips, c.p[i]); }
    // Smoother from farther off, unless done() says how.
    if (!f->done) { RFinish o = {.ao = 0.1, .sharp = 40.}; ADD(o.lods, 0.5); ADD(o.lods, 0.2); ADD(o.lods, 0.06); f->done = NEW(RFinish, o); })

METHOD(do_plate, "plate", call_PLATE, 2, call_plate(f, &b, at);)
METHOD(do_armor, "armor", call_ARMOR, 2, call_armor(f, &b, at);)
METHOD(do_helmet, "helmet", call_HELMET, 2, call_helmet(f, &b, at);)
METHOD(do_gun, "gun", call_GUN, 0, call_gun(f, &b, at);)
METHOD(do_saddle, "saddle", call_SADDLE, 0, call_saddle(f, &b, at);)
METHOD(do_hat, "hat", call_HAT, 2, RShape on; if (call_body_of(s, f, &on)) call_hat(f, &b, &on, at);)

METHOD(do_flag, "flag", call_FLAG, 1, call_flag(f, &b, at);)
METHOD(do_robot, "robot", call_ROBOT, 1, call_robot(f, &b, at);)
METHOD(do_fish, "fish", call_FISH, 1, call_fish(f, &b, at);)
METHOD(do_insect, "insect", call_INSECT, 1, call_insect(f, &b, at);)

METHOD(do_serpent, "serpent", call_SERPENT, 1, call_serpent(f, &b, at);)
METHOD(do_row, "row", call_ROW, 2, call_row(f, &b, at);)
METHOD(do_bones, "bones", call_BONES, 0, call_bones(f, &b, at);)
METHOD(do_strap, "strap", call_STRAP, 2, call_strap(f, &b, at);)
METHOD(do_shoes, "shoes", call_SHOES, 2, call_shoes(f, &b, at);)
METHOD(do_gloves, "gloves", call_GLOVES, 2, call_gloves(f, &b, at);)

static const Param PLACE[] = {{"place", P_TEXT}}, PATH[] = {{"path", P_TEXT}}, REST[] = {{"args", P_REST}};
static const Native ON_FIGURE[] = {TAKES("bone", do_bone), TAKES("socket", do_socket), TAKES("plate", do_plate), TAKES("strap", do_strap), TAKES("shoes", do_shoes), TAKES("gloves", do_gloves), TAKES("armor", do_armor), TAKES("helmet", do_helmet), TAKES("gun", do_gun), TAKES("hat", do_hat), TAKES("saddle", do_saddle),
    TAKES("skeleton", do_skeleton), TAKES("human", do_human), TAKES("beast", do_beast), TAKES("fat", do_fat), TAKES("maw", do_maw), TAKES("eye", do_eye), TAKES("crust", do_crust), TAKES("horn", do_horn), TAKES("skin", do_skin),
    TAKES("stain", do_stain), TAKES("ink", do_ink), TAKES("twist", do_twist), TAKES("rig", do_rig_), TAKES("mimic", do_mimic), TAKES("base", do_base), {"at", do_at, PARAMS(PLACE), NULL, NULL}, TAKES("line", do_line), TAKES("ring", do_ring), {"seams", do_seams, PARAMS(REST), NULL, NULL},
    TAKES("cap", do_cap), TAKES("egg", do_egg), TAKES("grow", do_grow), TAKES("add", do_add), TAKES("wear", do_wear), TAKES("panel", do_panel), TAKES("cord", do_cord), TAKES("bandage", do_bandage), TAKES("chain", do_chain), TAKES("necklace", do_necklace),
    {"weights", do_weights, PARAMS(PATH), NULL, NULL}, TAKES("face", do_face), TAKES("eyes", do_eyes), TAKES("texture", do_texture), {"body", do_body, NULL, 0, NULL, NULL}, TAKES("done", do_done), TAKES("clip", do_clip),
    TAKES("hair", do_hair), TAKES("groom", do_groom), TAKES("vehicle", do_vehicle), TAKES("robot", do_robot), TAKES("serpent", do_serpent), TAKES("row", do_row), TAKES("fish", do_fish), TAKES("bones", do_bones), TAKES("bird", do_bird), TAKES("insect", do_insect), TAKES("flag", do_flag),
    TAKES("grip", call_hold_grip), TAKES("hand", call_hold_hand), TAKES("locomotion", call_locomotion), TAKES("moves", call_moves),
    TAKES("take", call_take), TAKES("put", call_put), TAKES("change", call_change)};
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
    call_hold(&b, call_figure);
    return BAD ? WRONG_ : got(&b, "figure");
}
CALL(do_rig) {
    UNUSED_;
    BOUND(b);
    if (!star_bind(s, &b, "rig", call_RIG, COUNT(call_RIG), 2, a[0], a[1])) return WRONG_;
    call_rig(&b, call_figure);
    return BAD ? WRONG_ : got(&b, "figure");
}
const Native call_CARRIED[] = {TAKES("hold", do_hold), TAKES("rig", do_rig)};
const size_t call_N_CARRIED = COUNT(call_CARRIED);
