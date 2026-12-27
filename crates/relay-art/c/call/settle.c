// What `eval` of src/lib.rs settles once a recipe has run, with `settle` of src/vehicle/coat.rs, src/tex/cover.rs, src/tex/water.rs and
// src/tex/stuff.rs: what each material is of that nobody said. Its steps are the Rust's, in its order, but for those that only a figure
// (star_figure.rs), a place (star_place.rs) or a cover said by a recipe (star_cover.rs) sets going: they come with those calls.
#include <math.h>
#include "call/in.h"
#include "forge/forge.h"

static RRecipe *recipe(Star *s) { return &store(s)->recipe; }
static bool ends(Text t, Text with) { return t.n >= with.n && (!with.n || !memcmp(t.p + t.n - with.n, with.p, with.n)); }
static bool in_texts(const RTexts *t, Text n) { for (size_t i = 0; i < t->n; i++) if (recipe_alike(t->p[i], n)) return true; return false; }
static RStuff *stuff_of(Star *s, Text n) { RStuffs *l = &store(s)->stuffs; for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].name, n)) return &l->p[i]; return NULL; }
static RStuff *stuff_is(Star *s, const char *n) { return stuff_of(s, recipe_words(n)); }
static void say(Star *s, RStuff one) { ADD(store(s)->stuffs, one); }
static bool covered(Star *s, Text n) { const RCovers *l = &recipe(s)->covers; for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].name, n)) return true; return false; }
static bool watered(Star *s, Text n) { const RWaters *l = &recipe(s)->waters; for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].name, n)) return true; return false; }
static bool tiled(Star *s, Text n) { const RTiles *l = &recipe(s)->tiles; for (size_t i = 0; i < l->n; i++) if (ends(l->p[i].name, n)) return true; return false; }
static RTile *tile_of(Star *s, Text n) { const RTiles *l = &recipe(s)->tiles; for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].name, n)) return &l->p[i]; return NULL; }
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

// ---- vehicles
static const RVehicleSpec *vehicle(const RShape *s) {
    for (; s->is == SHAPE_SOLID; s = &s->solid->moved.of) {
        if (s->solid->is == SOLID_MODEL) return s->solid->model->is == OP_VEHICLE ? &s->solid->model->vehicle.of : NULL;
        if (s->solid->is != SOLID_MOVED) return NULL;
    }
    return NULL;
}
/// `stuffs`: what a picture cannot say of them.
static void coated(Star *s, Text n, RSpan span) {
    RStuff o = {.name = n, .span = span};
    if (stuff_of(s, n)) return;
#define IS(x) recipe_is(n, x)
    if (IS("Paint")) { o.coat = 1.; o.coat_rough = some(0.03); }
    else if (IS("RedLamp") || IS("AmberLamp")) { o.coat = 1.; o.coat_rough = some(0.02); }
    else {
        o.metal = some(0.);
        if (IS("Pane")) { o.color = rgb(0.66, 0.74, 0.72); o.rough = some(0.); o.glass = 1.; o.ior = some(1.5); o.depth = some(0.); }
        else if (IS("BrokenPane")) { o.color = rgb(0.62, 0.70, 0.67); o.rough = some(0.12); o.glass = 0.9; o.ior = some(1.5); o.depth = some(0.); }
        else if (IS("DustyPane")) { o.color = rgb(0.56, 0.54, 0.47); o.rough = some(0.09); o.glass = 0.88; o.ior = some(1.5); o.depth = some(0.); }
        else if (IS("Lamp")) { o.color = rgb(0.9, 0.92, 1.); o.rough = some(0.2); o.glow = rgb(1., 0.97, 0.90); o.power = some(1.6); }
        else if (IS("DeadLamp")) { o.color = rgb(0.35, 0.34, 0.30); o.rough = some(0.5); }
        else if (IS("Glow")) { o.color = rgb(0.01, 0.03, 0.06); o.rough = some(0.12); o.glow = rgb(0.16, 0.55, 1.); o.power = some(1.1); }
        else if (IS("DeadGlow")) { o.color = rgb(0.02, 0.022, 0.025); o.rough = some(0.35); }
        else return;
    }
    say(s, o);
}
typedef struct { Text name; D3 color; double rough, metal; RSpan span; } Bare;
typedef struct { Bare *p; size_t n, cap; } Bares;
/// Every asset that holds a vehicle, and was told no other look, gets its own.
static void vehicles(Star *s) {
    static const struct { const char *of, *hex; double rough, metal; } PLAIN[] = {{"Trim", "#1b1c1e", 0.6, 0.}, {"Cabin", "#1b1c1e", 0.6, 0.}, {"Metal", "#c3c5c8", 0.3, 1.}, {"Steel", "#56575a", 0.5, 1.}, {"Rubber", "#1c1c1d", 0.85, 0.}, {"Seat", "#2c2724", 0.7, 0.}, {"Wood", "#6f4526", 0.55, 0.},
        {"Deck", "#a27b4c", 0.65, 0.}, {"Sail", "#d8ccb0", 0.92, 0.}, {"Rope", "#8a744f", 0.95, 0.}, {"RedLamp", "#8c0a08", 0.16, 0.}, {"AmberLamp", "#c8620a", 0.16, 0.}, {"Plate", "#dcdcd4", 0.42, 0.}};
    RAssetRecipes *all = &recipe(s)->assets; Bares names = {0}; bool bare = false;
    for (size_t i = 0; i < all->n; i++) {
        RAssetRecipe *a = &all->p[i]; const RVehicleSpec *of = NULL; RSpan span = {0}; CallCoated c = {0};
        for (size_t k = 0; k < a->parts.n && !of; k++) { of = vehicle(&a->parts.p[k].shape); span = a->parts.p[k].span; }
        if (!of) continue;
        if (!store(s)->help->coated) { call_later(s, "vehicle::coat"); return; }
        store(s)->help->coated(s, of, &c);
        for (size_t k = 0; k < c.of.n; k++) {
            Bare b = {.name = AT(c.names, k), .color = d3(1., 1., 1.), .rough = 0.1, .span = span}; Text m = c.of.p[k]; bool there = false;
            if (recipe_is(m, "Paint")) { b.color = of->look.paint.is ? of->look.paint.v : c.paint; b.rough = 0.4; }
            else if (recipe_is(m, "Second")) { b.color = of->look.second.is ? of->look.second.v : c.second; b.rough = 0.5; }
            else for (size_t j = 0; j < COUNT(PLAIN); j++) if (recipe_is(m, PLAIN[j].of)) { call_hex(recipe_words(PLAIN[j].hex), &b.color); b.rough = PLAIN[j].rough; b.metal = PLAIN[j].metal; }
            for (size_t j = 0; j < names.n; j++) there |= recipe_alike(names.p[j].name, b.name);
            if (!there) ADD(names, b);
        }
        if (!a->texture && of->look.pixels) { c.texture.span = span; a->texture = NEW(RTexture, c.texture); }
    }
    for (size_t i = 0; i < all->n; i++) bare |= !all->p[i].texture;
    for (size_t i = 0; i < recipe(s)->figures.n; i++) bare |= !recipe(s)->figures.p[i].texture;
    for (size_t i = 0; i < names.n; i++) {
        const Bare *b = &names.p[i]; size_t had = store(s)->stuffs.n;
        coated(s, b->name, b->span);
        if (!bare) continue;
        if (!stuff_of(s, b->name)) { say(s, (RStuff){.name = b->name, .color = {true, b->color}, .rough = some(b->rough), .metal = some(b->metal), .span = b->span}); continue; }
        if (store(s)->stuffs.n == had) continue;
        RStuff *one = &AT(store(s)->stuffs, had);
        if (!one->color.is) { one->color = (RD3Opt){true, b->color}; one->rough = some(b->rough); one->metal = some(b->metal); }
    }
}

// ---- covers and water
/// star_cover::plain: a ready cover, its stuffs tiles of the recipe. One stuff that two covers have is one tile.
static void laid(Star *s, Text name, const char *like, RSpan span) {
    CallCover c = {0}; RCoats coats = {0};
    if (!store(s)->help->cover) { call_later(s, "star_cover::plain"); return; }
    if (!store(s)->help->cover(s, recipe_words(like), &c)) return;
    for (size_t i = 0; i < c.of.coats.n; i++) {
        RTile t = AT(c.tiles, i); RCoat k = c.of.coats.p[i]; const RTile *had = NULL; const RTiles *all = &recipe(s)->tiles;
        for (size_t j = 0; j < all->n && !had; j++) if (all->p[j].metres == t.metres && all->p[j].size == t.size && recipe_same(recipe_way_RLayers(), &all->p[j].layers, &t.layers)) had = &all->p[j];
        if (had) k.tile = had->name;
        else {
            Text base = t.name;
            for (uint32_t n = 2; tile_of(s, t.name); n++) t.name = recipe_words(call_say(s, "%.*s%u", (int)base.n, base.p, n));
            t.span = span; k.tile = t.name;
            ADD(recipe(s)->tiles, t);
        }
        ADD(coats, k);
    }
    c.of.name = name; c.of.coats = coats; c.of.span = span;
    ADD(recipe(s)->covers, c.of);
}
/// `Cover::plain`: one colour and one roughness for all of it.
static RReal4 plain(const RCover *c) {
    double n = (double)c->coats.n; RReal4 o;
    for (int k = 0; k < 4; k++) { o.c[k] = -0.; for (size_t i = 0; i < c->coats.n; i++) o.c[k] += c->coats.p[i].mean.c[k] * (n == 1. ? 1. : i == 0 ? 0.55 : 0.45 / (n - 1.)); }
    return o;
}
static Text water_tile(Star *s, const char *name, double metres, RLayers layers, RSpan span) {
    Text n = recipe_words(name);
    if (!tile_of(s, n)) ADD(recipe(s)->tiles, (RTile){.name = n, .size = 1024, .metres = metres, .layers = layers, .green = GREEN_UNREAL, .out = TEX_OUT_PNG, .span = span});
    return n;
}
/// tex::water `settle` of its `plain`: water nothing is said of is a stream's, and what falls is white.
static void water(Star *s, Text name, bool falls, RSpan span) {
    RLayers ripples = {0}, foam = {0}, threads = {0};
    if (!store(s)->help->water) { call_later(s, "tex::water"); return; }
    store(s)->help->water(s, &ripples, &foam, &threads);
    RWater w = {.name = name, .falls = falls, .color = d3(0.52, 0.70, 0.60), .clear = 1.2, .murk = 0.03, .ripple = 1., .foam = 1., .speed = falls ? 6. : 1.6, .metres = {{4., falls ? 5. : 2.5}}, .span = span};
    if (falls) { w.color = d3(0.86, 0.92, 0.94); w.clear = 1.; w.murk = 0.5; }
    w.ripples = water_tile(s, "T_WaterRipples", 4., ripples, span);
    w.white = falls ? water_tile(s, "T_WaterFalls", 5., threads, span) : water_tile(s, "T_WaterFoam", 2.5, foam, span);
    if (!stuff_of(s, name)) {
        RStuff o = {0};
        if (falls) { o.color = rgb(0.86, 0.92, 0.94); o.rough = some(0.6); o.sheer = 0.35; o.two_sided = (RBoolOpt){true, true}; }
        else { if (!ready(s, "water", &o)) return; o.color = (RD3Opt){true, w.color}; o.depth = some(w.clear); }
        o.name = name; o.marks = true; o.span = span;
        say(s, o);
    }
    ADD(recipe(s)->waters, w);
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

/// A strap on a painted thing is woven, or a hide, and its thread and rivets are painted too: left bare it is a stiff ribbon of one colour.
static void strapped(Star *s) {
    EVERY_PART(a, p) {
        if (!a->texture || !forge_strapped(&p->shape) || painted(a->texture, p->mat) || stuff_of(s, p->mat)) continue;
        const char *like = forge_like(store(s)->m, &p->shape, NULL); CallLook l = call_LOOK; RLayers of = {0};
        l.wear = l.dirt = 0.35;
        if (!like || !store(s)->help->paint(s, recipe_words(like), &l, &of)) continue;
        // Its list may be another asset's too.
        RTexture *t = NEW(RTexture, *a->texture); RTextMats mats = {0};
        for (size_t i = 0; i < t->mats.n; i++) ADD(mats, t->mats.p[i]);
        ADD(mats, (RTextMat){p->mat, {of}});
        t->mats = mats; a->texture = t;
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
    const RAssetRecipes *all = &recipe(s)->assets; uint8_t skin = 0;
    for (size_t i = 0; i < call_GRAINS.n; i++) if (!strcmp(call_GRAINS.of[i], "skin")) skin = (uint8_t)(i + 1);
    for (size_t i = 0; i < all->n; i++) for (size_t k = 0; all->p[i].texture && k < all->p[i].texture->mats.n; k++) {
        const RTexture *t = all->p[i].texture; const RTextMat *m = &t->mats.p[k]; const RTextOpt *like = NULL; RStuff o = {0};
        for (size_t j = 0; j < m->b.layers.n && !like; j++) if (m->b.layers.p[j].like.is) like = &m->b.layers.p[j].like;
        if (!like || stuff_of(s, m->a) || !ready(s, call_say(s, "%.*s", (int)like->v.n, like->v.p), &o)) continue;
        o.name = m->a; o.span = t->span; o.color = (RD3Opt){0}; o.rough = o.metal = (RRealOpt){0};
        say(s, o);
    }
    // Light goes under skin wherever it is painted.
    for (size_t i = 0; i < all->n; i++) for (size_t k = 0; all->p[i].texture && all->p[i].texture->grain > 0. && k < all->p[i].texture->mats.n; k++) {
        const RTexture *t = all->p[i].texture; const RTextMat *m = &t->mats.p[k]; bool is = false;
        for (size_t j = 0; j < m->b.layers.n; j++) is |= m->b.layers.p[j].grain.is && m->b.layers.p[j].grain.v.a == skin;
        if (is && !stuff_of(s, m->a)) say(s, (RStuff){.name = m->a, .span = t->span, .color = tone(s, &m->b.layers), .soft = 0.0025, .soft_on = {true, skin}});
    }
}

// ---- tex::stuff::settle: every asset gets what it is made of
static double nap(double x) { return 0.9 * pow(most(x, 0.), 0.65) + 0.02; }
static bool burns(Star *s, const RStuff *o) { Text t = star_lower(s, o->name); return (o->glow.is || o->power.is) && t.n && memmem(t.p, t.n, "flame", 5); }
static bool apart(const RStuff *o) { return o->sheer > 0. || o->glass > 0. || (o->soft > 0. && !o->soft_on.is) || o->coat > 0. || o->sheen > 0. || o->cut.is || o->through > 0. || o->other.is || o->two_sided.is; }
static Text bare(Text n) {
    static const char *const HEAD[] = {"SM_", "SK_", "S_", "M_"};
    for (int i = 0; i < 4; i++) { size_t k = strlen(HEAD[i]); if (n.n >= k && !memcmp(n.p, HEAD[i], k)) return (Text){n.p + k, n.n - k}; }
    return n;
}
/// A set's name: each letter that no file's name has is one _.
static Text set_name(Star *s, Text of) {
    Text b = bare(of); char *p = star_room(s, b.n + 1); size_t n = 0;
    for (size_t i = 0; i < b.n; i++) {
        char c = b.p[i];
        if (((uint8_t)c & 0xC0) == 0x80) continue;
        p[n++] = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ? c : '_';
    }
    return (Text){p, n};
}
static void own_set(Star *s, RTexture *t, Text mat, uint32_t size, uint32_t margin) { RTexts one = {0}; ADD(one, mat); ADD(t->sets, (RTexSet){set_name(s, mat), one, size, margin}); }
static RField *number(Star *s, double x) { return NEW(RField, (RField){.is = FIELD_NUM, .num = x}); }
/// Paints a flame nobody painted.
static void alight(Star *s, RTexture *t, const RStuff *o) {
    static const double UP[][2] = {{0., 0.}, {0.07, 0.17}, {0.17, 0.33}, {0.36, 0.5}, {0.62, 0.67}, {0.84, 0.83}, {1., 1.}}, OF[][3] = {{0.34, 0.24, 0.16}, {1., 1., 1.}, {1., 0.86, 0.66}, {0.66, 0.40, 0.18}, {0.16, 0.05, 0.02}};
    D3 c = o->glow.is ? o->glow.v : o->color.is ? o->color.v : d3(1., 0.72, 0.42); RField up = {.is = FIELD_CURVE, .curve = {.of = NEW(RField, (RField){.is = FIELD_TALL})}}; D3s ramp = {0}; RLayers one = {0};
    for (size_t i = 0; i < COUNT(UP); i++) ADD(up.curve.points, (D2){{UP[i][0], UP[i][1]}});
    ADD(ramp, d3(0.003, 0.010, 0.060)); ADD(ramp, d3(0.030, 0.022, 0.050));
    for (size_t i = 0; i < COUNT(OF); i++) ADD(ramp, d3(c.c[0] * OF[i][0], c.c[1] * OF[i][1], c.c[2] * OF[i][2]));
    ADD(one, (RLayer){.color = NEW(RPaint, (RPaint){.is = PAINT_ONE, .one = d3(0.02, 0.02, 0.02)}), .rough = number(s, 0.9), .metal = number(s, 0.), .glow = NEW(RPaint, (RPaint){.is = PAINT_RAMP, .ramp = {up, ramp}})});
    ADD(t->mats, (RTextMat){o->name, {one}});
    own_set(s, t, o->name, 256, 2);
}
/// Makes room in how a model is painted for a material that is more than its pictures.
static bool fit(Star *s, RTexture *t, const RStuff *o, CallWrong *wrong) {
    RTextMat *m = painted(t, o->name); bool glows = false; size_t left = 0;
    if (!m) return true;
    for (size_t i = 0; i < m->b.layers.n; i++) glows |= m->b.layers.p[i].glow != NULL;
    if (o->glow.is && !glows) {
        RLayers more = {0};                                                  // the coats may be another material's too
        for (size_t i = 0; i < m->b.layers.n; i++) ADD(more, m->b.layers.p[i]);
        ADD(more, (RLayer){.glow = NEW(RPaint, (RPaint){.is = PAINT_ONE, .one = o->glow.v})});
        m->b.layers = more;
    }
    if (!apart(o)) return true;
    for (size_t i = 0; i < t->sets.n; i++) if (in_texts(&t->sets.p[i].mats, o->name)) {
        Text b = bare(o->name);
        if (t->sets.p[i].mats.n < 2) return true;
        star_fail(s, "material(%q) is seen through, soft, coated or cut, so it needs a set to itself, and texture() has it in %q with others: sets={..., %q: [%q]}", o->name, t->sets.p[i].name, b, o->name);
        *wrong = (CallWrong){o->span, star_wrong(s)->why, {0}};
        return false;
    }
    for (size_t i = 0; i < t->mats.n; i++) { bool in = false; for (size_t k = 0; k < t->sets.n; k++) in |= in_texts(&t->sets.p[k].mats, t->mats.p[i].a); left += !in; }
    if (left > 1) own_set(s, t, o->name, t->size / 2 > 256 ? t->size / 2 : 256, t->margin);
    return true;
}
/// The nearest of these names, or none.
static const char *nearest(Star *s, Text to, const RTexts *of) {
    const char **p = star_room(s, (of->n + 1) * sizeof *p);
    for (size_t i = 0; i < of->n; i++) p[i] = call_say(s, "%.*s", (int)of->p[i].n, of->p[i].p);
    return star_nearest(s, to, p, of->n);
}
/// {:?} of a name.
static const char *quoted(Star *s, Text t) { Text q = show(s, recipe_way_Text(), &t); return call_say(s, "%.*s", (int)q.n, q.p); }
/// Those of `all` whose names are in the text, as JSON has them.
static void named(Star *s, Text in, const RStuffs *all, bool *used, RStuffs *own) {
    for (size_t k = 0; k < all->n; k++) {
        JsonOut o = json_out(store(s)->m, false);
        json_say_n(&o, all->p[k].name.p ? all->p[k].name.p : "", all->p[k].name.n);
        if (memmem(in.p, in.n, o.to.p, o.to.n)) { used[k] = true; ADD(*own, all->p[k]); }
    }
}
static bool made_of(Star *s, CallWrong *wrong) {
    const RStuffs *all = &store(s)->stuffs; RTexts known = {0}; bool *used = star_room(s, all->n + 1);
    memset(used, 0, all->n + 1);
    for (size_t i = 0; i < recipe(s)->assets.n; i++) {
        RAssetRecipe *a = &recipe(s)->assets.p[i]; Text said_ = call_json_text(store(s)->m, recipe_way_RAssetRecipe(), a); RStuffs own = {0};
        for (size_t k = 0; k < a->parts.n; k++) ADD(known, a->parts.p[k].mat);
        named(s, said_, all, used, &own);
        if (a->texture) {
            RTexture *t = NEW(RTexture, *a->texture); RTextMats mats = {0}; RTexSets sets = {0};      // its lists may be another asset's too
            for (size_t k = 0; k < t->mats.n; k++) ADD(mats, t->mats.p[k]);
            for (size_t k = 0; k < t->sets.n; k++) ADD(sets, t->sets.p[k]);
            t->mats = mats; t->sets = sets; a->texture = t;
            for (size_t k = 0; k < own.n; k++) {
                RStuff *o = &own.p[k]; const RTextMat *m = painted(t, o->name);
                if (!(o->sheen > 0.) || o->color.is || o->sheen_color.is || !m) continue;
                o->sheen_color = tone(s, &m->b.layers);
                for (int j = 0; j < 3 && o->sheen_color.is; j++) o->sheen_color.v.c[j] = nap(o->sheen_color.v.c[j]);
            }
            for (size_t k = 0; k < own.n; k++) if (burns(s, &own.p[k]) && !painted(t, own.p[k].name)) alight(s, t, &own.p[k]);
            for (size_t k = 0; k < own.n; k++) if (!fit(s, t, &own.p[k], wrong)) return false;
        }
        a->stuffs = own;
    }
    for (size_t i = 0; i < recipe(s)->figures.n; i++) {                       // all of them only move something: call_settled
        RFigureRecipe *f = &recipe(s)->figures.p[i]; RStuffs own = {0};
        named(s, call_json_text(store(s)->m, recipe_way_RFigureRecipe(), f), all, used, &own);
        f->stuffs = own;
    }
    for (size_t i = 0; i < all->n; i++) {
        const char *near, *name = quoted(s, all->p[i].name);
        if (used[i]) continue;
        near = nearest(s, all->p[i].name, &known);
        ADD(recipe(s)->warnings, (RWarning){all->p[i].span, recipe_words(call_say(s, "material(%s) is of nothing this recipe makes", name)), recipe_words(near ? call_say(s, "material(%s, ..)", quoted(s, recipe_words(near))) : "give a part mat= that name, or leave it out")});
    }
    return true;
}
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

/// A figure physics.sim() began: it moves what others are, and wears nothing.
static bool only_moves(const RFigureRecipe *f) { return f->sim && !f->parts.n && !f->plates.n && !f->shoes.n && !f->gloves.n && !f->hung.n && !f->beast && !f->texture; }
bool call_settled(Star *s, CallWrong *wrong) {
    RRecipe *r = recipe(s); Parts bared = {0}, wet = {0}; RTexts own = {0}; bool falls = false, figures = false;
    for (size_t i = 0; i < r->figures.n; i++) figures |= !only_moves(&r->figures.p[i]);
    if (figures || r->place || r->covers.n || r->waters.n) { call_later(s, "a figure, a place, a cover"); return true; }
    asked(s);
    vehicles(s);
    // The stones water brings with it are stones, whether or not a recipe says so.
    EVERY_PART(a, p) if (recipe_stony(&p->shape)) ADD(bared, (Part){.name = p->mat, .like = recipe_stony(&p->shape), .span = p->span});
    for (size_t i = 0; i < bared.n; i++) {
        const Part *b = &bared.p[i];
        if (covered(s, b->name) || stuff_of(s, b->name) || tiled(s, b->name)) continue;
        ADD(own, b->name);
        laid(s, b->name, b->like, b->span);
    }
    for (size_t i = 0; i < r->covers.n; i++) {
        const RCover *c = &r->covers.p[i]; RReal4 k = plain(c);
        if (c->blocks.is) { call_later(s, "tex::cover::unlaid"); return true; }
        if (!stuff_of(s, c->name)) say(s, (RStuff){.name = c->name, .color = rgb(k.c[0], k.c[1], k.c[2]), .rough = some(k.c[3]), .metal = some(0.), .marks = true, .span = c->span});
    }
    EVERY_PART(a, p) if (recipe_watery(&p->shape, &falls)) ADD(wet, (Part){.name = p->mat, .falls = falls, .span = p->span});
    for (size_t i = 0; i < wet.n; i++) if (!watered(s, wet.p[i].name) && !stuff_of(s, wet.p[i].name)) water(s, wet.p[i].name, wet.p[i].falls, wet.p[i].span);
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
    strapped(s);
    by_paint(s);
    for (size_t i = 0; i < r->assets.n; i++) {
        RAssetRecipe *a = &r->assets.p[i];
        a->scenic = false;
        for (size_t k = 0; k < a->parts.n; k++) a->scenic |= (covered(s, a->parts.p[k].mat) && !in_texts(&own, a->parts.p[k].mat)) || recipe_large(&a->parts.p[k].shape);
    }
    modest(s);
    if (BAD) return true;
    if (!made_of(s, wrong)) return false;
    warned(s);
    return true;
}
