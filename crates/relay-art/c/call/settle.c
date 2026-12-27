// What `eval` of src/lib.rs settles once a recipe has run: what each material is of that nobody said. The `settle` of src/vehicle/coat.rs,
// src/tex/water.rs and src/tex/stuff.rs are handed in (CallHelp). Its steps are the Rust's, in its order, but for those that only a place
// (star_place.rs) sets going: they come with its calls.
#include <math.h>
#include "call/figure.h"
#include "stuff/stuff.h"
#include "vehicle/vehicle.h"

static const CallHelp *help(Star *s) { return store(s)->help; }
static RRecipe *recipe(Star *s) { return &store(s)->recipe; }
static bool ends(Text t, Text with) { return t.n >= with.n && (!with.n || !memcmp(t.p + t.n - with.n, with.p, with.n)); }
static bool in_texts(const RTexts *t, Text n) { for (size_t i = 0; i < t->n; i++) if (recipe_alike(t->p[i], n)) return true; return false; }
static RStuff *stuff_of(Star *s, Text n) { RStuffs *l = &store(s)->stuffs; for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].name, n)) return &l->p[i]; return NULL; }
static RStuff *stuff_is(Star *s, const char *n) { return stuff_of(s, recipe_words(n)); }
static void say(Star *s, RStuff one) { ADD(store(s)->stuffs, one); }
static bool covered(Star *s, Text n) { const RCovers *l = &recipe(s)->covers; for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].name, n)) return true; return false; }
static bool watered(Star *s, Text n) { const RWaters *l = &recipe(s)->waters; for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].name, n)) return true; return false; }
static bool tiled(Star *s, Text n) { const RTiles *l = &recipe(s)->tiles; for (size_t i = 0; i < l->n; i++) if (ends(l->p[i].name, n)) return true; return false; }
static RTextMat *painted(const RTexture *t, Text n) { if (t) for (size_t i = 0; i < t->mats.n; i++) if (recipe_alike(t->mats.p[i].a, n)) return &t->mats.p[i]; return NULL; }
static RD3Opt rgb(double r, double g, double b) { return (RD3Opt){true, d3(r, g, b)}; }
static RRealOpt some(double x) { return (RRealOpt){true, x}; }
static bool ready(Star *s, const char *kind, RStuff *out) {
    if (!store(s)->help->ready) { call_later(s, "Stuff::like"); return false; }
    return store(s)->help->ready(s, recipe_words(kind), out);
}
/// Every part `P` of every asset `A`. No `break` in it: it would end one part.
#define EVERY_PART(A, P) for (size_t i_##A = 0; i_##A < recipe(s)->assets.n; i_##A++) for (RAssetRecipe *A = &recipe(s)->assets.p[i_##A]; A; A = NULL) for (size_t i_##P = 0; i_##P < A->parts.n; i_##P++) for (RPart *P = &A->parts.p[i_##P]; P; P = NULL)

/// The shape again with another thing grown in it. Shapes are shared: none is changed where it is.
static RShape grown_as(Star *s, const RShape *of, RGrown g) {
    RSolid o = *of->solid;
    if (o.is == SOLID_MOVED) o.moved.of = grown_as(s, &of->solid->moved.of, g); else o.model = NEW(ROp, (ROp){.is = OP_GROWN, .grown = g});
    return solid_of(s, o);
}
/// A land has as many triangles as its `done(tris=)` says.
static void asked(Star *s) {
    EVERY_PART(a, p) {
        const RGrown *g = recipe_grown(&p->shape);
        if (!a->done || !a->done->tris.is || !g || g->what.is != GROWN_KIND_LAND) continue;
        RGrown n = *g; uint32_t t = a->done->tris.v;
        n.what.land.tris = t < 200 ? 200 : t > 1000000 ? 1000000 : t;
        p->shape = grown_as(s, &p->shape, n);
    }
}
/// world::modest: a tree that is no scenery has no more triangles than this.
static void modest(Star *s) {
    EVERY_PART(a, p) {
        const RGrown *g = recipe_grown(&p->shape);
        if (a->scenic || !g || g->what.is != GROWN_KIND_TREE || g->what.tree.tris.is) continue;
        RGrown n = *g;
        n.what.tree.tris = (RU32Opt){true, 110000};
        p->shape = grown_as(s, &p->shape, n);
    }
}

// ---- covers and water
static void laid(Star *s, Text name, const char *like, RSpan span) { if (help(s)->cover) help(s)->cover(s, name, recipe_words(like), span); else call_later(s, "star_cover::plain"); }
/// `Cover::plain`: one colour and one roughness for all of it.
static RReal4 plain(const RCover *c) {
    double n = (double)c->coats.n; RReal4 o;
    for (int k = 0; k < 4; k++) { o.c[k] = -0.; for (size_t i = 0; i < c->coats.n; i++) o.c[k] += c->coats.p[i].mean.c[k] * (n == 1. ? 1. : i == 0 ? 0.55 : 0.45 / (n - 1.)); }
    return o;
}
typedef struct { Text name; const char *like; bool falls; RSpan span; } Part;
typedef struct { Part *p; size_t n, cap; } Parts;

// ---- leaves
static const char *const WORD[] = {[LEAFAGE_SPRUCE] = "Shoots", [LEAFAGE_PINE] = "Needles", [LEAFAGE_BROAD] = "Sprigs", [LEAFAGE_IVY] = "Ivy", [LEAFAGE_FERN] = "Fronds", [LEAFAGE_FALLEN] = "Fallen"};
static bool cut(RLeafage l) { return l == LEAFAGE_SPRUCE || l == LEAFAGE_PINE || l == LEAFAGE_BROAD; }
typedef struct { Text name; RLeafage is; RSpan span; } Leaf;
typedef struct { Leaf *p; size_t n, cap; } Leaves;
/// Needles and sprigs are cut out of a picture: those that share a material with anything else get one of their own.
static void parted(Star *s) {
    Leaves all = {0};
    EVERY_PART(a, p) {
        RLeafageOpt l = recipe_leafage(&p->shape); Text name = p->mat; const RStuff *now = stuff_of(s, name); bool alone = true; RLeafageOpt first = {0};
        if (!l.is || !cut(l.v)) continue;
        bool bare = now && !now->cut.is && now->glass == 0. && now->sheer == 0. && !painted(a->texture, name) && !covered(s, name) && !watered(s, name) && !tiled(s, name);
        EVERY_PART(b, q) if (recipe_alike(q->mat, name)) { RLeafageOpt k = recipe_leafage(&q->shape); alone &= k.is && cut(k.v); if (k.is && !first.is) first = k; }
        if (bare && alone && first.is && first.v == l.v) continue;
        ADD(all, (Leaf){name, l.v, p->span});
        p->mat = recipe_words(call_say(s, "%.*s%s", (int)name.n, name.p, SPOT(WORD, l.v)));
    }
    for (size_t i = 0; i < all.n; i++) {
        const Leaf *l = &all.p[i]; Text name = recipe_words(call_say(s, "%.*s%s", (int)l->name.n, l->name.p, SPOT(WORD, l->is))); RStuff leaf = {0}; const RStuff *had = NULL; const RStuffs *of = &store(s)->stuffs;
        if (stuff_of(s, name)) continue;
        if (!ready(s, l->is == LEAFAGE_BROAD ? "foliage" : "needles", &leaf)) return;
        // Its colour is what was said for the other.
        for (size_t k = 0; k < of->n && !had; k++) if (recipe_alike(of->p[k].name, l->name) && of->p[k].glass == 0.) had = &of->p[k];
        if (had && had->color.is) {
            RD3Opt other = had->other;
            if (!other.is && leaf.other.is && leaf.color.is) { other.is = true; for (int k = 0; k < 3; k++) other.v.c[k] = least(had->color.v.c[k] * leaf.other.v.c[k] / most(leaf.color.v.c[k], 1e-3), 1.); }
            leaf.color = had->color; leaf.other = other;
            if (had->through > 0.) leaf.through = had->through;
        }
        leaf.name = name; leaf.span = l->span;
        say(s, leaf);
    }
    // And have a picture of what they are, where all that wear a material are leaves of one kind.
    for (size_t i = 0; i < store(s)->stuffs.n; i++) {
        RStuff *o = &store(s)->stuffs.p[i]; RLeafageOpt one = {0}; bool any = false, same = true;
        if (o->cut.is || o->glass != 0. || o->sheer != 0.) continue;
        EVERY_PART(a, p) if (recipe_alike(p->mat, o->name)) { RLeafageOpt l = recipe_leafage(&p->shape); if (!any) one = l; any = true; same &= l.is && one.is && l.v == one.v; }
        if (!any || !same) continue;
        o->leaf = one;
        if (cut(one.v)) o->cut = some(0.4);
    }
}

// ---- lights
static bool wears(const RAssetRecipe *a, const char *mat) { for (size_t i = 0; i < a->parts.n; i++) if (recipe_is(a->parts.p[i].mat, mat)) return true; return false; }
static const RProp *prop(const RShape *s) { const RGrown *g = recipe_grown(s); return g && g->what.is == GROWN_KIND_PROP ? &g->what.prop : NULL; }
static void lamp(Star *s, RSpan at) {
    if (!stuff_is(s, "Glass")) say(s, (RStuff){.name = recipe_words("Glass"), .color = rgb(0.90, 0.96, 0.93), .rough = some(0.), .glass = 1., .ior = some(1.5), .depth = some(0.), .span = at});
    if (!stuff_is(s, "Lamp")) say(s, (RStuff){.name = recipe_words("Lamp"), .glow = rgb(1., 0.50, 0.17), .power = some(260.), .span = at});
}
/// The rooms behind a house's lit windows, and a street lamp.
static void lit(Star *s) {
    const RAssetRecipes *all = &recipe(s)->assets;
    for (size_t i = 0; i < all->n; i++) if (wears(&all->p[i], "Room") && wears(&all->p[i], "Curtain")) {
        RSpan at = all->p[i].span;
        lamp(s, at);
        const RStuff *l = stuff_is(s, "Lamp"); D3 g = l->glow.is ? l->glow.v : l->color.is ? l->color.v : d3(1., 1., 1.); double power = l->power.is ? l->power.v : 1.;
        if (!stuff_is(s, "Room")) say(s, (RStuff){.name = recipe_words("Room"), .color = rgb(0.15, 0.10, 0.065), .rough = some(0.9), .metal = some(0.), .glow = rgb(g.c[0], g.c[1] * 0.80, g.c[2] * 0.62), .power = some(power < 30. ? power * 0.10 : 0.06), .span = at});
        if (!stuff_is(s, "Curtain")) say(s, (RStuff){.name = recipe_words("Curtain"), .color = rgb(0.44, 0.27, 0.14), .rough = some(0.9), .metal = some(0.), .through = 0.55, .span = at});
        break;
    }
    EVERY_PART(a, p) if (prop(&p->shape) && recipe_is(prop(&p->shape)->what, "lamp")) { lamp(s, a->span); return; }
}
static bool tubes(const RPart *p) { const RProp *o = prop(&p->shape); return o && recipe_is(o->what, "sign") && recipe_grown(&p->shape)->part == 2; }
static int order(Text a, Text b) { int c = memcmp(a.p ? a.p : "", b.p ? b.p : "", a.n < b.n ? a.n : b.n); return c ? c : a.n < b.n ? -1 : a.n > b.n; }
/// The word of a sign is bent of thin tubes, brighter than its letters were said to be.
static void signs(Star *s) {
    Parts all = {0};
    EVERY_PART(a, p) {
        size_t i = 0;
        if (!tubes(p)) continue;
        while (i < all.n && order(all.p[i].name, p->mat) < 0) i++;                                // by their names, as a BTreeMap has them; the last says where
        if (i < all.n && recipe_alike(all.p[i].name, p->mat)) { all.p[i].span = p->span; continue; }
        ADD(all, (Part){0});
        memmove(all.p + i + 1, all.p + i, (all.n - 1 - i) * sizeof *all.p);
        all.p[i] = (Part){.name = p->mat, .span = p->span};
    }
    for (size_t i = 0; i < all.n; i++) {
        Text name = all.p[i].name; const RStuff *had = stuff_of(s, name); RStuff o = {.name = name, .span = all.p[i].span, .glow = rgb(1., 0.023, 0.045), .power = some(16.)}; bool is_painted = false, others = false; RStuffs *of = &store(s)->stuffs;
        for (size_t k = 0; k < recipe(s)->assets.n; k++) is_painted |= painted(recipe(s)->assets.p[k].texture, name) != NULL;
        if (is_painted) continue;
        if (had) o = *had;
        if (!o.glow.is) continue;
        o.power = some((o.power.is ? o.power.v : 1.) * 4.);
        EVERY_PART(a, p) others |= recipe_alike(p->mat, name) && !tubes(p);
        if (others) {
            o.name = recipe_words(call_say(s, "%.*sTube", (int)name.n, name.p));
            EVERY_PART(a, p) if (recipe_alike(p->mat, name) && tubes(p)) p->mat = o.name;
        } else { size_t n = 0; for (size_t k = 0; k < of->n; k++) if (!recipe_alike(of->p[k].name, name)) of->p[n++] = of->p[k]; of->n = n; }
        say(s, o);
    }
}
static void windows(Star *s) {
    for (int k = 0; k < 2; k++) {
        const char *name = k ? "Heart" : "Light"; const RPart *found = NULL;
        if (stuff_is(s, name)) continue;
        EVERY_PART(a, p) if (!found && recipe_is(p->mat, name) && recipe_shines(&p->shape)) found = p;
        if (!found) continue;
        RStuff o = {.name = recipe_words(name), .span = found->span, .glow = k ? rgb(1., 0.50, 0.10) : rgb(1., 0.62, 0.30), .power = some(k ? 9. : 5.)};
        if (k) { o.color = rgb(0.95, 0.62, 0.20); o.metal = some(1.); o.rough = some(0.32); }
        say(s, o);
    }
}

/// One more paint on a thing. Its list may be another's too.
static void also_painted(Star *s, RTexture **on, RTextMat one) {
    RTexture *t = NEW(RTexture, **on); RTextMats mats = {0};
    for (size_t i = 0; i < t->mats.n; i++) ADD(mats, t->mats.p[i]);
    ADD(mats, one);
    t->mats = mats; *on = t;
}
/// A strap on a painted thing is woven, or a hide, and its thread and rivets are painted too: left bare it is a stiff ribbon of one colour.
static void strapped(Star *s) {
    EVERY_PART(a, p) {
        if (!a->texture || !forge_strapped(&p->shape) || painted(a->texture, p->mat) || stuff_of(s, p->mat)) continue;
        const char *like = forge_like(store(s)->m, &p->shape, NULL); CallLook l = call_LOOK; RLayers of = {0};
        l.wear = l.dirt = 0.35;
        if (!like || !store(s)->help->paint(s, recipe_words(like), &l, &of)) continue;
        also_painted(s, &a->texture, (RTextMat){p->mat, {of}});
    }
}

// ---- figures
/// What a scabbard or the straps of armour are of.
static void carried(Star *s, const RFigureRecipe *f, Text mat, const char *like, RSpan at) {
    RStuff o = {0};
    if (!like || painted(f->texture, mat) || stuff_of(s, mat) || tiled(s, mat) || !ready(s, like, &o)) return;
    o.name = mat; o.span = at;
    say(s, o);
}
/// The paint of what a garment brings: by its own name, or brass where it has buttons of that.
static bool by_name(Star *s, const RFigureRecipe *f, Text name, RMat *out) {
    static const RTextMats none = {0}; CallLook usual = call_LOOK;
    if (mats_named(store(s)->m, name, f->texture ? &f->texture->mats : &none, &out->layers)) return true;
    if (!recipe_is(name, "Brass")) return false;
    for (size_t i = 0; i < f->parts.n; i++) {
        RTextShapes all = {0};
        call_garb_outfit(s, &f->parts.p[i].part.shape, &all);
        for (size_t k = 0; k < all.n; k++) if (recipe_is(all.p[k].a, "Brass")) return help(s)->paint(s, recipe_words("brass"), &usual, &out->layers);
    }
    return false;
}
static void dressed(Star *s) {
    RFigureRecipes *all = &recipe(s)->figures;
    for (size_t i = 0; i < all->n; i++) {
        const RFigureRecipe *f = &all->p[i];
        for (size_t k = 0; k < f->parts.n; k++) carried(s, f, f->parts.p[k].part.mat, forge_like(store(s)->m, &f->parts.p[k].part.shape, NULL), f->parts.p[k].part.span);
        for (size_t k = 0; k < f->plates.n; k++) if (f->plates.p[k].straps) carried(s, f, f->plates.p[k].straps->mat, "leather", f->plates.p[k].span);
    }
    // Shoes and gloves bring thread, rubber and buckles that nobody named: painted with the rest, not left as draws of their own.
    for (size_t i = 0; i < all->n; i++) {
        RFigureRecipe *f = &all->p[i]; RTextMats stock = {0};
        if ((!f->shoes.n && !f->gloves.n) || !f->texture) continue;
        stock = mats_stock(store(s)->m);
        for (size_t k = 0; k < stock.n; k++) if (!painted(f->texture, stock.p[k].a) && !stuff_of(s, stock.p[k].a)) also_painted(s, &f->texture, stock.p[k]);
    }
    // So does a garment with facings, lace or a sash: each painted by its own name, and in the order of those.
    for (size_t i = 0; i < all->n; i++) {
        RFigureRecipe *f = &all->p[i]; RTexts brought = {0};
        for (size_t k = 0; k < f->parts.n; k++) {
            Text mat = f->parts.p[k].part.mat; size_t j = 0;
            if (!call_garb_fall(&f->parts.p[k].part.shape)) continue;
            while (j < brought.n && order(brought.p[j], mat) < 0) j++;
            if (j < brought.n && recipe_alike(brought.p[j], mat)) continue;
            ADD(brought, mat);
            memmove(brought.p + j + 1, brought.p + j, (brought.n - 1 - j) * sizeof *brought.p);
            brought.p[j] = mat;
        }
        for (size_t k = 0; k < brought.n; k++) {
            Text name = brought.p[k]; RTextMat one = {.a = name}; RStuff plain_ = {0};
            if (stuff_of(s, name) || painted(f->texture, name) || !by_name(s, f, name, &one.b)) continue;
            if (f->texture) also_painted(s, &f->texture, one);
            else if (stuff_plainly(name, &one.b, &plain_)) { plain_.name = name; say(s, plain_); }
        }
    }
}

// ---- what is said by how a thing is painted
static const RPaint *first_color(const RLayers *l) { for (size_t i = 0; i < l->n; i++) if (l->p[i].color) return l->p[i].color; return NULL; }
/// `Mat::tone`.
static RD3Opt tone(Star *s, const RLayers *l) {
    const RPaint *c = first_color(l);
    if (!c) return (RD3Opt){0};
    if (c->is == PAINT_SCAN) { call_later(s, "the colour of a scan"); return (RD3Opt){0}; }
    return (RD3Opt){true, c->is == PAINT_ONE ? c->one : AT(c->ramp.b, c->ramp.b.n / 2)};
}
static void by_paint(Star *s) {
    const RRecipe *all = recipe(s); const RTexture **of = star_room(s, (all->assets.n + all->figures.n + 1) * sizeof *of); size_t n = 0; uint8_t skin = 0;
    for (size_t i = 0; i < call_GRAINS.n; i++) if (!strcmp(call_GRAINS.of[i], "skin")) skin = (uint8_t)(i + 1);
    for (size_t i = 0; i < all->assets.n; i++) if (all->assets.p[i].texture) of[n++] = all->assets.p[i].texture;
    for (size_t i = 0; i < all->figures.n; i++) if (all->figures.p[i].texture) of[n++] = all->figures.p[i].texture;
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < of[i]->mats.n; k++) {
        const RTexture *t = of[i]; const RTextMat *m = &t->mats.p[k]; const RTextOpt *like = NULL; RStuff o = {0};
        for (size_t j = 0; j < m->b.layers.n && !like; j++) if (m->b.layers.p[j].like.is) like = &m->b.layers.p[j].like;
        if (!like || stuff_of(s, m->a) || !ready(s, call_say(s, "%.*s", (int)like->v.n, like->v.p), &o)) continue;
        o.name = m->a; o.span = t->span; o.color = (RD3Opt){0}; o.rough = o.metal = (RRealOpt){0};
        say(s, o);
    }
    // Light goes under skin wherever it is painted.
    for (size_t i = 0; i < n; i++) for (size_t k = 0; of[i]->grain > 0. && k < of[i]->mats.n; k++) {
        const RTexture *t = of[i]; const RTextMat *m = &t->mats.p[k]; bool is = false;
        for (size_t j = 0; j < m->b.layers.n; j++) is |= m->b.layers.p[j].grain.is && m->b.layers.p[j].grain.v.a == skin;
        if (is && !stuff_of(s, m->a)) say(s, (RStuff){.name = m->a, .span = t->span, .color = tone(s, &m->b.layers), .soft = 0.0025, .soft_on = {true, skin}});
    }
}

/// The nearest of these names, or none.
static const char *nearest(Star *s, Text to, const RTexts *of) {
    const char **p = star_room(s, (of->n + 1) * sizeof *p);
    for (size_t i = 0; i < of->n; i++) p[i] = call_say(s, "%.*s", (int)of->p[i].n, of->p[i].p);
    return star_nearest(s, to, p, of->n);
}
/// {:?} of a name.
static const char *quoted(Star *s, Text t) { Text q = show(s, recipe_way_Text(), &t); return call_say(s, "%.*s", (int)q.n, q.p); }
/// What is odd about an asset: never done, or painted where it has no such material.
static void warned(Star *s) {
    for (size_t i = 0; i < recipe(s)->assets.n; i++) {
        const RAssetRecipe *a = &recipe(s)->assets.p[i]; RTexts mats = {0}; const char *list = "";
        if (!a->done) ADD(recipe(s)->warnings, (RWarning){a->span, recipe_words(call_say(s, "%.*s was started but never done(), so it is not built", (int)a->name.n, a->name.p)), recipe_words("end it with .done()")});
        if (!a->texture) continue;
        for (size_t k = 0; k < a->parts.n; k++) { const RPart *p = &a->parts.p[k]; if (!in_texts(&mats, p->mat)) ADD(mats, p->mat); if (p->inside.is && !in_texts(&mats, p->inside.v)) ADD(mats, p->inside.v); }
        for (size_t k = 0; k < a->texture->high.n; k++) ADD(mats, a->texture->high.p[k].mat);
        for (size_t k = 0; k < mats.n; k++) list = call_say(s, "%s%s%.*s", list, k ? ", " : "", (int)mats.p[k].n, mats.p[k].p);
        for (size_t k = 0; k < a->texture->mats.n; k++) {
            Text n = a->texture->mats.p[k].a; const char *near;
            if (in_texts(&mats, n)) continue;
            near = nearest(s, n, &mats);
            ADD(recipe(s)->warnings, (RWarning){a->texture->span, recipe_words(call_say(s, "texture() paints %s, but %.*s has no such material", quoted(s, n), (int)a->name.n, a->name.p)), recipe_words(near ? call_say(s, "use %s", quoted(s, recipe_words(near))) : call_say(s, "its materials are %s", list))});
        }
    }
}

/// Whether anything in it is part of a vehicle.
static bool drives(const RRecipe *r) {
    for (size_t i = 0; i < r->assets.n; i++) for (size_t k = 0; k < r->assets.p[i].parts.n; k++) if (vehicle_of(&r->assets.p[i].parts.p[k].shape)) return true;
    for (size_t i = 0; i < r->figures.n; i++) for (size_t k = 0; k < r->figures.p[i].parts.n; k++) if (vehicle_of(&r->figures.p[i].parts.p[k].part.shape)) return true;
    return false;
}
bool call_settled(Star *s, CallWrong *wrong) {
    RRecipe *r = recipe(s); Parts bared = {0}, wet = {0}; RTexts own = {0}; bool falls = false;
    if (r->place) { call_later(s, "a place"); return true; }
    asked(s);
    if (!help(s)->vehicles && drives(r)) { call_later(s, "vehicle::coat"); return true; }
    if (help(s)->vehicles) help(s)->vehicles(s);
    // The stones water brings with it are stones, whether or not a recipe says so.
    EVERY_PART(a, p) if (recipe_stony(&p->shape)) ADD(bared, (Part){.name = p->mat, .like = recipe_stony(&p->shape), .span = p->span});
    for (size_t i = 0; i < bared.n; i++) {
        const Part *b = &bared.p[i];
        if (covered(s, b->name) || stuff_of(s, b->name) || tiled(s, b->name)) continue;
        ADD(own, b->name);
        laid(s, b->name, b->like, b->span);
    }
    if (r->covers.n && !help(s)->covered) { call_later(s, "tex::cover::unlaid"); return true; }
    if (r->covers.n) help(s)->covered(s);
    for (size_t i = 0; i < r->covers.n; i++) {
        const RCover *c = &r->covers.p[i]; RReal4 k = plain(c);
        if (!stuff_of(s, c->name)) say(s, (RStuff){.name = c->name, .color = rgb(k.c[0], k.c[1], k.c[2]), .rough = some(k.c[3]), .metal = some(0.), .marks = true, .span = c->span});
    }
    // Water nothing is said of is a stream's, and what falls is white.
    const RWaters told = r->waters;
    r->waters = (RWaters){0};
    for (size_t i = 0; i < told.n; i++) {
        if (!help(s)->water) { call_later(s, "tex::water"); return true; }
        help(s)->water(s, &told.p[i], (Text){0}, false, (RSpan){0});
    }
    EVERY_PART(a, p) if (recipe_watery(&p->shape, &falls)) ADD(wet, (Part){.name = p->mat, .falls = falls, .span = p->span});
    for (size_t i = 0; i < wet.n; i++) if (!watered(s, wet.p[i].name) && !stuff_of(s, wet.p[i].name)) {
        if (!help(s)->water) { call_later(s, "tex::water"); return true; }
        help(s)->water(s, NULL, wet.p[i].name, wet.p[i].falls, wet.p[i].span);
    }
    // Leaves nothing is said of are leaves all the same.
    EVERY_PART(a, p) {
        const char *like = recipe_leafy(&p->shape); RStuff o = {0};
        if (!like) like = forge_like(store(s)->m, &p->shape, NULL);
        if (!like || painted(a->texture, p->mat) || stuff_of(s, p->mat) || tiled(s, p->mat) || !ready(s, like, &o)) continue;
        o.name = p->mat; o.span = p->span;
        say(s, o);
    }
    parted(s);
    lit(s);
    signs(s);
    windows(s);
    dressed(s);
    strapped(s);
    by_paint(s);
    for (size_t i = 0; i < r->assets.n; i++) {
        RAssetRecipe *a = &r->assets.p[i];
        a->scenic = false;
        for (size_t k = 0; k < a->parts.n; k++) a->scenic |= (covered(s, a->parts.p[k].mat) && !in_texts(&own, a->parts.p[k].mat)) || recipe_large(&a->parts.p[k].shape);
    }
    modest(s);
    if (BAD) return true;
    if (!help(s)->made) { call_later(s, "tex::stuff::settle"); return true; }
    RSpan at = {0}; Text why = {0};
    if (!help(s)->made(s, &at, &why)) { *wrong = (CallWrong){at, why, {0}}; return false; }
    warned(s);
    return true;
}
