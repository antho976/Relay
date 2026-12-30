// What clothes are and what they bring with them, asked of their description alone: the last part of src/cloth/mod.rs. A shape is never
// changed where it is: others may hold it too.
#include "call/figure.h"

/// The shape under what was done to it since, one step; NULL: it is no such.
static const RShape *under(const RShape *of) {
    if (of->is != SHAPE_SOLID) return NULL;
    const RSolid *o = of->solid;
    return o->is == SOLID_MOVED ? &o->moved.of : o->is == SOLID_SMOOTH ? &o->smooth.of : o->is == SOLID_FEWER ? &o->fewer.of : NULL;
}
static const RCloth *itself(const RShape *of) { return of->is == SHAPE_SOLID && of->solid->is == SOLID_CLOTH ? of->solid->cloth : NULL; }
static const RCloth *cloth_of(const RShape *of) { const RShape *p; while ((p = under(of))) of = p; return itself(of); }
static RShape as_cloth(Star *s, RCloth c) { return solid_of(s, (RSolid){.is = SOLID_CLOTH, .cloth = NEW(RCloth, c)}); }

bool call_garb_lain_on(Star *s, RShape *of) {
    if (of->is != SHAPE_SOLID) return true;
    if (recipe_combed(of)) return false;                        // nothing lies on combed hair
    RSolid o = *of->solid; bool is = true;
    if (o.is == SOLID_CLOTH) {
        RCloth *c = NEW(RCloth, *o.cloth); const RExtra *x = c->extra;
        if (c->trim) { c->trim = NEW(RGarmentTrim, *c->trim); c->trim->under = true; }
        o.cloth = c;
        is = !(x && (x->is == EXTRA_BUTTONS || (x->is == EXTRA_STRAP && x->strap.part > 0) || (x->is == EXTRA_DRESS && !recipe_is(x->dress.what, "facing") && !recipe_is(x->dress.what, "sash"))));
    } else if (o.is == SOLID_MOVED) is = call_garb_lain_on(s, &o.moved.of);
    else if (o.is == SOLID_SMOOTH) is = call_garb_lain_on(s, &o.smooth.of);
    else if (o.is == SOLID_FEWER) is = call_garb_lain_on(s, &o.fewer.of);
    else return true;
    *of = solid_of(s, o);
    return is;
}
const RClothFall *call_garb_fall(const RShape *of) { const RCloth *c = cloth_of(of); return c ? &c->fall : NULL; }
bool call_garb_cord(const RShape *of) { const RCloth *c = itself(of); return c && (c->cord.is || c->extra); }
bool call_garb_worn(const RShape *of) { const RCloth *c = cloth_of(of); return c && (c->fall.cut.is == CUT_WEAR || c->fall.cut.is == CUT_SEWN); }
bool call_garb_sewn(const RShape *of) { const RCloth *c = cloth_of(of); return c && c->fall.cut.is == CUT_SEWN; }
bool call_garb_hangs(const RShape *of) { const RCloth *c = cloth_of(of); return c && !c->cord.is && !c->extra && c->fall.cut.is == CUT_HANG ? true : c && !c->cord.is && !c->extra && c->fall.cut.is == CUT_WEAR && c->fall.cut.wear->skirt.is && !recipe_is(c->fall.cut.wear->kind, "shawl"); }
bool call_garb_buttons(const RShape *of, uint32_t *n) { const RCloth *c = itself(of); if (!c || !c->extra || c->extra->is != EXTRA_BUTTONS) return false; *n = c->extra->buttons.n; return true; }
static bool cut_as(const RCloth *c, const char *kind) { return c->fall.cut.is == CUT_WEAR && recipe_is(c->fall.cut.wear->kind, kind); }
static RShape dressed(Star *s, const RCloth *c, RExtra x) { RCloth o = *c; o.extra = NEW(RExtra, x); return as_cloth(s, o); }
bool call_garb_with(Star *s, const RShape *of, const char *what, double w, RShape *out) {
    const RCloth *c = itself(of);
    if (!c || c->extra || c->cord.is || !(cut_as(c, "shirt") || cut_as(c, "tshirt"))) return false;
    *out = dressed(s, c, (RExtra){.is = EXTRA_DRESS, .dress = {recipe_words(what), w}});
    return true;
}
void call_garb_collarless(Star *s, RShape *of) {
    const RCloth *c = itself(of);
    if (!c || !cut_as(c, "shirt") || !c->trim) return;
    RCloth o = *c; o.trim = NEW(RGarmentTrim, *c->trim); o.trim->collar = 0.;
    *of = as_cloth(s, o);
}
RTextOpt call_garb_mat(const RShape *of, const char *what) {
    const RCloth *c = itself(of);
    if (c && c->trim && !c->extra) for (size_t i = 0; i < c->trim->outfit.n; i++) if (recipe_is(c->trim->outfit.p[i].a, what)) return (RTextOpt){true, c->trim->outfit.p[i].b};
    return (RTextOpt){0};
}
bool call_garb_has(const RShape *of, const char *what) {
    const RCloth *c = itself(of);
    if (c && c->trim) for (size_t i = 0; i < c->trim->outfit.n; i++) if (recipe_is(c->trim->outfit.p[i].a, what)) return true;
    return false;
}
bool call_garb_uniform(Star *s, RShape *of, const char *metal) {
    const RCloth *c = itself(of);
    if (!c || !c->trim || !(c->trim->lapels > 0.) || c->trim->outfit.n) return false;
    RCloth o = *c; RGarmentTrim *t = NEW(RGarmentTrim, *c->trim); Text braid = SAY("Braid_%s", metal);
    t->faced = true;
    t->outfit = (__typeof__(t->outfit)){0};
    ADD(t->outfit, (RTextText){T("facing"), SAY("*_laced_%s", metal)}); ADD(t->outfit, (RTextText){T("lace"), braid}); ADD(t->outfit, (RTextText){T("cords"), braid});
    o.trim = t;
    *of = as_cloth(s, o);
    return !c->extra && !c->cord.is;
}
Text call_garb_kind(const RShape *of) { const RCloth *c = cloth_of(of); return c && c->fall.cut.is == CUT_WEAR ? c->fall.cut.wear->kind : (Text){"", 0}; }
void call_garb_outfit(Star *s, const RShape *of, RTextShapes *out) {
    const RCloth *c = itself(of);
    if (!c || c->extra || c->cord.is || !c->trim) return;
    for (size_t i = 0; i < c->trim->outfit.n; i++) {
        Text what = c->trim->outfit.p[i].a; double w = 0.;
        #define IS(word) recipe_is(what, word)
        if (IS("plain") || (IS("braces") && cut_as(c, "trousers"))) continue;
        if (IS("lace")) w = recipe_is(call_garb_kind(of), "dress") ? 0.030 : 0.009;
        else if (IS("baldric") || IS("plate")) w = 0.055;
        else if (IS("sash")) w = 0.115;
        else if (IS("braces")) w = 0.034;
        RExtra x = IS("buttons") ? (RExtra){.is = EXTRA_BUTTONS, .buttons = {8, 0.0095}} : (RExtra){.is = EXTRA_DRESS, .dress = {what, w}};
        ADD(*out, (RTextShape){c->trim->outfit.p[i].b, dressed(s, c, x)});
    }
}
