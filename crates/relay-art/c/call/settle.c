// What `eval` of src/lib.rs settles once a recipe has run: what each material is of that nobody said. The `settle` of src/vehicle/coat.rs,
// src/tex/water.rs and src/tex/stuff.rs are handed in (CallHelp), and what a place has by itself (place/near.rs). Its steps are the Rust's, in its order.
#include <math.h>
#include "call/figure.h"
#include "call/robot.h"
#include "call/fish.h"
#include "stuff/stuff.h"
#include "stuff/orb.h"
#include "stuff/water.h"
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
static bool tiled(Star *s, Text n) { const RTiles *l = &recipe(s)->tiles; for (size_t i = 0; i < l->n; i++) if (!l->p[i].decal && ends(l->p[i].name, n)) return true; return false; }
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
        if (g && g->what.is == GROWN_KIND_GROUND && a->done && a->done->tris.is && !g->what.ground->fine) {
            RGrown n = *g; RGround o = *g->what.ground;
            o.tris = a->done->tris.v < 200 ? 200 : a->done->tris.v > 1000000 ? 1000000 : a->done->tris.v;
            n.what.ground = NEW(RGround, o);
            p->shape = grown_as(s, &p->shape, n);
        }
        // Painted, its fine form goes into its pictures: it is made whole and thinned.
        if ((g = recipe_grown(&p->shape)) && g->what.is == GROWN_KIND_GROUND && !g->part && !g->what.ground->fine && painted(a->texture, p->mat)) {
            RGrown n = *g; RGround o = *g->what.ground;
            o.fine = true;
            n.what.ground = NEW(RGround, o);
            p->shape = grown_as(s, &p->shape, n);
            if (p->uv == UV_KEPT) p->uv = UV_BOX;
        }
        if (!g || g->what.is == GROWN_KIND_GROUND) continue;
        if (!a->done || !a->done->tris.is || !g || g->what.is != GROWN_KIND_LAND) continue;
        RGrown n = *g; uint32_t t = a->done->tris.v;
        n.what.land.tris = t < 200 ? 200 : t > 1000000 ? 1000000 : t;
        p->shape = grown_as(s, &p->shape, n);
    }
}
static void laid(Star *s, Text name, const char *like, RSpan span) { if (help(s)->cover) help(s)->cover(s, name, recipe_words(like), span); else call_later(s, "star_cover::plain"); }
/// The land's own cover with its soft ground laid bare where the mesh says a path is; what lies in a stream's bed is not in this.
static void laid_bare(Star *s, RPart *p, Text land) {
    const char *like = recipe_stony(&p->shape); static const char *const KIND[] = {"Mud", "Sand", "Snow", "Earth"}; const char *kind = "Mud"; RCover *own = NULL, all = {0};
    for (size_t i = 0; i < COUNT(KIND); i++) if (strstr(like, KIND[i] + 1)) kind = KIND[i];
    const Text name = recipe_words(call_say(s, "%.*s%s", (int)land.n, land.p, kind));
    p->mat = name;
    if (covered(s, name)) return;
    laid(s, name, like, p->span);
    for (size_t i = 0; i < recipe(s)->covers.n; i++) { RCover *c = &recipe(s)->covers.p[i]; if (recipe_alike(c->name, name)) own = c; if (recipe_alike(c->name, land)) all = *c; }
    if (!own || !own->coats.n) return;
    RCoat soft = own->coats.p[0]; RCoats coats = {0};
    for (size_t i = 0; i < all.coats.n; i++) {
        RCoat c = all.coats.p[i];
        if (i && all.coats.n > 3 && c.path > 0. && coats.n == i) continue;
        c.bed = c.path = 0.;
        if (coats.n < 3) ADD(coats, c);
    }
    soft.up = (D2){{1.5, 1.6}}; soft.path = 1.; soft.ragged = 1.;
    ADD(coats, soft);
    all.name = name; all.coats = coats; all.span = p->span;
    *own = all;
}
/// Soft ground on a land nothing else is said of is of that land's own stuff, with its own where it is trodden.
static void as_its_land(Star *s) {
    EVERY_PART(a, p) {
        const RGrown *g = recipe_grown(&p->shape);
        if (!g || g->what.is != GROWN_KIND_GROUND || g->part || !g->what.ground->on) continue;
        const bool said_ = covered(s, p->mat) || painted(a->texture, p->mat) || stuff_of(s, p->mat) || tiled(s, p->mat); bool done = false;
        EVERY_PART(b, q) {
            const RGrown *l = recipe_grown(&q->shape);
            if (done || !l || l->what.is != GROWN_KIND_LAND || l->what.land.seed != g->what.ground->on->seed || l->what.land.size != g->what.ground->on->size) continue;
            RGrown n = *g; RGround o = *g->what.ground; RLand land = l->what.land;
            // It lies on that land as it is made: with so many triangles.
            o.on = NEW(RLand, land);
            n.what.ground = NEW(RGround, o);
            p->shape = grown_as(s, &p->shape, n);
            if (!said_ && covered(s, q->mat)) laid_bare(s, p, q->mat);
            done = true;
        }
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
/// `Cover::plain`: one colour and one roughness for all of it.
static RReal4 plain(const RCover *c) {
    double n = (double)c->coats.n; RReal4 o;
    for (int k = 0; k < 4; k++) { o.c[k] = -0.; for (size_t i = 0; i < c->coats.n; i++) o.c[k] += c->coats.p[i].mean.c[k] * (n == 1. ? 1. : i == 0 ? 0.55 : 0.45 / (n - 1.)); }
    return o;
}
typedef struct { Text name; const char *like; bool falls, still; RSpan span; } Part;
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
        if (o->combed || o->cut.is || o->glass != 0. || o->sheer != 0.) continue;
        EVERY_PART(a, p) if (recipe_alike(p->mat, o->name)) { RLeafageOpt l = recipe_leafage(&p->shape); if (!any) one = l; any = true; same &= l.is && one.is && l.v == one.v; }
        if (!any || !same) continue;
        o->leaf = one;
        if (cut(one.v)) o->cut = some(0.4);
    }
}

// ---- combed hair
typedef struct { RPart *part; const RTexture *on; } Wearer;
typedef struct { Wearer *p; size_t n, cap; } Wearers;
/// Combed hair (c/comb) brings its look along: a material nothing is said of has it, one that is shared with what is none, or with hair of another
/// look, is parted, and each keeps the colour its call has. What a recipe says of such a material beside its colour stays.
static void combed(Star *s) {
    Wearers all = {0};
    EVERY_PART(a, p) ADD(all, (Wearer){p, a->texture});
    for (size_t i = 0; i < recipe(s)->figures.n; i++) { RFigureRecipe *f = &recipe(s)->figures.p[i]; for (size_t k = 0; k < f->parts.n; k++) ADD(all, (Wearer){&f->parts.p[k].part, f->texture}); }
    bool any = false;
    for (size_t i = 0; i < all.n && !any; i++) any = recipe_combed(&all.p[i].part->shape) != NULL;
    if (!any) return;
    for (size_t i = 0; i < all.n; i++) {
        RPart *p = all.p[i].part; const RCombed *c = recipe_combed(&p->shape); RStuff o = {0};
        if (!c) continue;
        Text name = p->mat; bool alone = !painted(all.p[i].on, name) && !covered(s, name) && !watered(s, name) && !tiled(s, name);
        const RStuff *now = stuff_of(s, name);
        for (size_t k = 0; k < all.n && alone; k++) if (recipe_alike(all.p[k].part->mat, name)) alone = recipe_combed(&all.p[k].part->shape) != NULL;
        const bool same = now && now->combed && recipe_same(recipe_way_RCombLook(), now->combed, &c->look) && recipe_same(recipe_way_RD3Opt(), &now->other, &c->other);
        if (same) continue;
        if (now && !now->combed && alone) o = *now;
        else if (now || !alone) {
            // A name of its own, the same for all of one look.
            for (uint32_t k = 1; k < 100; k++) {
                Text own = recipe_words(k > 1 ? call_say(s, "%.*sCombed%u", (int)name.n, name.p, k) : call_say(s, "%.*sCombed", (int)name.n, name.p)); const RStuff *had = stuff_of(s, own);
                p->mat = own;
                if (!had) { now = NULL; break; }
                if (had->combed && recipe_same(recipe_way_RCombLook(), had->combed, &c->look) && recipe_same(recipe_way_RD3Opt(), &had->other, &c->other)) { now = had; break; }
            }
            if (now) continue;
        }
        o.name = p->mat; o.span = p->span; o.combed = NEW(RCombLook, c->look); o.leaf = (RLeafageOpt){0};
        o.color = (RD3Opt){true, c->look.color}; o.other = c->other; o.two_sided = (RBoolOpt){true, true};
        if (!o.cut.is) o.cut = some(recipe_is(c->look.of, "hair") ? 0.36 : 0.42);
        if (!o.rough.is) o.rough = some(1. - 0.6 * c->look.wet);
        if (o.through == 0. && !recipe_is(c->look.of, "slices")) o.through = recipe_is(c->look.of, "blades") ? 0.4 : c->look.hair ? 0. : 0.15;
        const RStuff *was = stuff_of(s, o.name);
        if (was) *stuff_of(s, o.name) = o; else say(s, o);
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
/// What came with a look of its own has it, where a recipe says no other.
static void adopted(Star *s) {
    EVERY_PART(a, p) {
        RTexts of = {0};
        recipe_adopted(store(s)->m, &p->shape, &of);
        if (!of.n || painted(a->texture, p->mat) || stuff_of(s, p->mat) || tiled(s, p->mat) || covered(s, p->mat)) continue;
        if (!a->texture) { a->texture = call_texture_usual(s, a->span); if (!a->texture) return; }
        also_painted(s, &a->texture, (RTextMat){p->mat, {call_adopted(s, &of)}});
    }
}
/// One material gets a picture of its own, laid as its parts say.
static void with_picture(Star *s, RTexture **on, Text mat, uint32_t size) {
    RTexture *t = NEW(RTexture, **on);          // another figure may have the same, and folk.piece() has it as it was
    RTexSet own = {.name = mat, .size = size, .margin = 2, .keep = true}; RTexSets sets = {0};
    ADD(own.mats, mat);
    for (size_t j = 0; j < t->sets.n; j++) ADD(sets, t->sets.p[j]);
    ADD(sets, own);
    t->sets = sets;
    *on = t;
}
/// Eyes with a cornea are painted, each kind on a picture of its own, and what is over them is clear: where a recipe says no other.
static void eyed(Star *s) {
    for (size_t i = 0; i < recipe(s)->assets.n; i++) for (size_t k = 0; k < recipe(s)->assets.p[i].eyes.n; k++) {
        RAssetRecipe *a = &recipe(s)->assets.p[i]; const REyes *e = &a->eyes.p[k];
        if (!stuff_of(s, e->clear) && !painted(a->texture, e->clear)) say(s, stuff_cornea(e->clear, e->of.back, e->of.deep * e->of.r, e->span));
        if (painted(a->texture, e->mat) || stuff_of(s, e->mat) || tiled(s, e->mat) || covered(s, e->mat)) continue;
        if (!a->texture) { a->texture = call_texture_usual(s, a->span); if (!a->texture) return; }
        also_painted(s, &a->texture, (RTextMat){e->mat, {stuff_globe_paint(store(s)->m, &e->of)}});
        with_picture(s, &a->texture, e->mat, e->size);
    }
    // Those of a figure that human() and beast() put in: their ball lies on a picture of its own, unless it is painted otherwise or the recipe has put it on another.
    for (size_t i = 0; i < recipe(s)->figures.n; i++) {
        RFigureRecipe *f = &recipe(s)->figures.p[i]; const RTextMat *on = f->texture ? painted(f->texture, T("Eye")) : NULL; const RPaint *p = NULL; bool there = false;
        if (!(f->human || (f->beast && !f->bird))) continue;
        for (size_t k = 0; on && k < on->b.layers.n && !p; k++) if (on->b.layers.p[k].color && on->b.layers.p[k].color->is == PAINT_GLOBE) p = on->b.layers.p[k].color;
        for (size_t k = 0; p && k < f->texture->sets.n; k++) there |= in_texts(&f->texture->sets.p[k].mats, T("Eye"));
        const uint32_t enough = f->beast && f->beast->height < .5 ? 512 : 1024;          // a cat's eye is half as large as a man's
        if (p && !there) with_picture(s, &f->texture, T("Eye"), f->texture->size < enough ? f->texture->size : enough);
    }
}
/// What lives in the sea comes in its own colours. Its fins, which let light through, and a shoal, which moves, have pictures of their own.
static void fished(Star *s) {
    RTexts ours = {0};
    EVERY_PART(a, p) {
        RMat paint = {0}; RStuff stuff = {0}; bool apart = false;
        if (painted(a->texture, p->mat) || tiled(s, p->mat) || covered(s, p->mat) || !call_fish_mat(s, p, &paint, &stuff, &apart)) continue;
        RStuff *had = stuff_of(s, p->mat); bool by_us = false;
        for (size_t i = 0; i < ours.n; i++) by_us |= recipe_alike(ours.p[i], p->mat);
        // What is said of it already may be by a figure of its kind; what a recipe says of it otherwise is the recipe's to paint.
        if (had && stuff.name.n) { stuff.span = had->span; if (!recipe_same(recipe_way_RStuff(), had, &stuff)) { if (!by_us) continue; p->mat = stuff.name = recipe_words(call_say(s, "%.*s%zu", (int)p->mat.n, p->mat.p, ours.n + 1)); had = NULL; } }
        else if (had) continue;
        const bool usual = !a->texture;
        if (!a->texture) { a->texture = call_texture_usual(s, a->span); if (!a->texture) return; }
        also_painted(s, &a->texture, (RTextMat){p->mat, paint});
        if (stuff.name.n) { if (!had) { say(s, stuff); ADD(ours, stuff.name); } if (!apart) continue; }
        if (stuff.swims) {
            // Its material moves all of the mesh, and every fish wears the same small picture.
            if (a->parts.n > 1) { star_fail(s, "a shoal is an asset by itself, for its material moves all of it: %t has more in it", a->name); return; }
            if (usual) a->texture->size = 1024;
            a->texture->keep = true;
            continue;
        }
        // What is small shares a small picture.
        RTexture *t = a->texture; RTexSets sets = {0};
        if (!apart) {
            bool had = false;
            for (size_t i = 0; i < t->sets.n; i++) { RTexSet x = t->sets.p[i]; if (recipe_is(x.name, "Parts")) { RTexts all = {0}; for (size_t j = 0; j < x.mats.n; j++) ADD(all, x.mats.p[j]); ADD(all, p->mat); x.mats = all; had = true; } ADD(sets, x); }
            if (!had) { RTexSet x = {.name = T("Parts"), .size = t->size > 1024 ? t->size / 4 : 256, .margin = 2}; ADD(x.mats, p->mat); ADD(sets, x); }
            t->sets = sets;
            continue;
        }
        RTexSet own = {.name = p->mat, .size = t->size > 512 ? t->size / 2 : t->size, .margin = t->size > 2048 ? t->size / 1024 : 2};
        for (size_t i = 0; i < t->sets.n; i++) ADD(sets, t->sets.p[i]);
        ADD(own.mats, p->mat); ADD(sets, own); t->sets = sets;
    }
}
/// A strap on a painted thing is woven, or a hide, and its thread and rivets are painted too: left bare it is a stiff ribbon of one colour.
static void strapped(Star *s) {
    EVERY_PART(a, p) {
        if (!a->texture || !forge_strapped(&p->shape) || painted(a->texture, p->mat) || stuff_of(s, p->mat)) continue;
        const char *like = call_robot_like(s, p); CallLook l = call_LOOK; RLayers of = {0};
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
        for (size_t k = 0; k < f->parts.n; k++) carried(s, f, f->parts.p[k].part.mat, call_robot_like(s, &f->parts.p[k].part), f->parts.p[k].part.span);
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
static RD3Opt tone(const RLayers *l) {
    const RPaint *c = first_color(l);
    if (!c) return (RD3Opt){0};
    if (c->is == PAINT_ADOPT || c->is == PAINT_OWN) return (RD3Opt){0};
    if (c->is == PAINT_GLOBE) return (RD3Opt){true, c->globe.color};
    if (c->is == PAINT_STROKES || c->is == PAINT_BETWEEN) return (RD3Opt){true, stuff_brush_plain(c)};
    if (c->is == PAINT_PRINT) return (RD3Opt){true, stuff_print_plain(&c->print)};
    if (c->is == PAINT_SCAN) return (RD3Opt){true, stuff_scan_plain(&c->scan)};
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
        if (is && !stuff_of(s, m->a)) say(s, (RStuff){.name = m->a, .span = t->span, .color = tone(&m->b.layers), .soft = 0.0025, .soft_on = {true, skin}});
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
/// Whether it is what `a` breaks into: SM_Vase_S03 of an SM_Vase that is done(shatter=).
static bool a_piece(const RAssetRecipe *a, Text n) {
    const size_t to = a->name.n;
    if (!a->done || !a->done->shatter || n.n < to + 4 || memcmp(n.p, a->name.p, to) || n.p[to] != '_' || n.p[to + 1] != 'S') return false;
    for (size_t i = to + 2; i < n.n; i++) if (n.p[i] < '0' || n.p[i] > '9') return false;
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
            // Broken faces come after the pictures are laid out.
            if (a->done && a->done->shatter && a->done->shatter->mat.n == n.n && !memcmp(a->done->shatter->mat.p, n.p, n.n)) {
                ADD(recipe(s)->warnings, (RWarning){a->texture->span, recipe_words(call_say(s, "texture() paints %s, which is there only once it is broken", quoted(s, n))), recipe_words(call_say(s, "tex.cover(%s, ..) paints broken faces", quoted(s, n)))});
                continue;
            }
            ADD(recipe(s)->warnings, (RWarning){a->texture->span, recipe_words(call_say(s, "texture() paints %s, but %.*s has no such material", quoted(s, n), (int)a->name.n, a->name.p)), recipe_words(near ? call_say(s, "use %s", quoted(s, recipe_words(near))) : call_say(s, "its materials are %s", list))});
        }
    }
    // A mesh of another recipe may be put into the level by its name; one that is nearly one of these was meant to be it.
    RTexts here_ = {0};
    for (size_t i = 0; i < recipe(s)->assets.n; i++) ADD(here_, recipe(s)->assets.p[i].name);
    for (size_t i = 0; i < recipe(s)->placed.n; i++) {
        const RPlaced *p = &recipe(s)->placed.p[i];
        bool piece = false;
        for (size_t k = 0; k < recipe(s)->assets.n && !piece; k++) piece = a_piece(&recipe(s)->assets.p[k], p->mesh);
        const char *near = piece || in_texts(&here_, p->mesh) ? NULL : nearest(s, p->mesh, &here_);
        if (near) ADD(recipe(s)->warnings, (RWarning){p->span, recipe_words(call_say(s, "put() places %s, which this recipe does not make", quoted(s, p->mesh))), recipe_words(call_say(s, "use %s, or leave it if another recipe makes it", quoted(s, recipe_words(near))))});
    }
    // A picture of what is not there: it fails when it is taken, which may be much later.
    for (size_t i = 0; i < recipe(s)->figures.n; i++) ADD(here_, recipe(s)->figures.p[i].name);
    for (size_t i = 0; i < recipe(s)->effects.n; i++) ADD(here_, recipe(s)->effects.p[i].name);
    for (size_t i = 0; i < recipe(s)->renders.n; i++) {
        const RRenderRecipe *r = &recipe(s)->renders.p[i]; const Json *of = json_get(&r->ask, "of");
        const size_t many = of->kind == JSON_LIST ? of->n : 1;
        for (size_t k = 0; k < many; k++) {
            const Json *one = of->kind == JSON_LIST ? json_at(of, k) : of;
            if (one->kind != JSON_TEXT) continue;
            const Text name = {one->text, one->n}; const char *near = in_texts(&here_, name) ? NULL : nearest(s, name, &here_), *list = "";
            if (in_texts(&here_, name)) continue;
            for (size_t q = 0; q < here_.n && q < 12; q++) list = call_say(s, "%s%s%.*s", list, q ? ", " : "", (int)here_.p[q].n, here_.p[q].p);
            ADD(recipe(s)->warnings, (RWarning){r->span, recipe_words(call_say(s, "render(%s) is of %s, which this recipe does not make", quoted(s, r->name), quoted(s, name))), recipe_words(near ? call_say(s, "of=%s", quoted(s, recipe_words(near))) : call_say(s, "it makes %s", *list ? list : "nothing"))});
        }
    }
    // One in another, to the hair: it shines through itself.
    const RPlaceds *l = &recipe(s)->placed;
    for (size_t i = 1; i < l->n && l->n <= 1000; i++) for (size_t k = 0; k < i; k++) {
        const RPlaced *p = &l->p[i], *q = &l->p[k];
        if (p->at.c[0] != q->at.c[0] || p->at.c[1] != q->at.c[1] || p->at.c[2] != q->at.c[2] || p->rot.c[0] != q->rot.c[0] || p->rot.c[1] != q->rot.c[1] || p->rot.c[2] != q->rot.c[2] || !recipe_alike(p->mesh, q->mesh)) continue;
        ADD(recipe(s)->warnings, (RWarning){p->span, recipe_words(call_say(s, "put() places %s where it stands already, at (%.3g, %.3g, %.3g)", quoted(s, p->mesh), p->at.c[0], p->at.c[1], p->at.c[2])), recipe_words("another at= or rot=, or leave one out")});
        break;
    }
    for (size_t i = 0; i < recipe(s)->figures.n; i++) for (size_t k = 0; k < recipe(s)->figures.p[i].clips.n; k++) {
        const RClipRecipe *c = &recipe(s)->figures.p[i].clips.p[k];
        if (!c->acts.n) ADD(recipe(s)->warnings, (RWarning){c->span, recipe_words(call_say(s, "clip %s has nothing in it, and stands still", quoted(s, c->name))), recipe_words(".walk(1.4), .idle(), .strike(\"slash\"), .key(bone, t, ..)")});
    }
}

// ---- a place
/// world::bare: the ready stuff a tree's bark and what is built are of in a place, when nothing is said of it; or NULL.
static const RGrown *first_grown(const RShape *s) {
    if (s->is != SHAPE_SOLID) return NULL;
    if (s->solid->is == SOLID_MOVED) return first_grown(&s->solid->moved.of);
    if (s->solid->is != SOLID_MODEL) return NULL;
    if (s->solid->model->is == OP_COPIES) return s->solid->model->copies.of.n ? first_grown(&s->solid->model->copies.of.p[0]) : NULL;
    return recipe_grown(s);
}
static const char *bare(const RShape *s, Text mat) {
    const RGrown *g = first_grown(s);
    if (!g) return NULL;
    bool stone = recipe_is(mat, "Stone"), carved = recipe_is(mat, "Carved"), built = g->what.is == GROWN_KIND_KIT || g->what.is == GROWN_KIND_HOUSE;
    if (g->what.is == GROWN_KIND_TREE && recipe_is(mat, "Bark")) {
        Text k = g->what.tree.kind;
        return recipe_is(k, "birch") || recipe_is(k, "palm") ? NULL : recipe_is(k, "dead") ? "dark bark" : recipe_is(k, "spruce") || recipe_is(k, "pine") ? "pine bark" : "bark";
    }
    if (g->what.is == GROWN_KIND_CAVE) return recipe_is(mat, "Rock") ? recipe_is(g->what.cave->what, "mine") ? "mined rock" : "cave rock" : recipe_is(mat, "Dripstone") ? "flowstone" : recipe_is(mat, "Wood") ? "mine timber" : NULL;
    if (g->what.is == GROWN_KIND_CRYPT) return recipe_is(mat, "Flags") ? "dungeon floor" : stone ? "dungeon wall" : recipe_is(mat, "Mortar") ? "dungeon mortar" : recipe_is(mat, "Wood") ? "old beams" : NULL;
    if (g->what.is == GROWN_KIND_RUIN && (stone || carved)) return "mossy ruin";
    if ((g->what.is == GROWN_KIND_GOTHIC || g->what.is == GROWN_KIND_CASTLE) && (stone || carved)) return carved ? "carved" : "masonry";
    if (built && (stone || recipe_is(mat, "Mortar"))) return "paving stone";
    if (built && recipe_is(mat, "Plaster")) return "old plaster";
    if (built && recipe_is(mat, "Brick")) return "old brick";
    if (built && recipe_is(mat, "Clay")) return "old tiles";
    if ((built || g->what.is == GROWN_KIND_PROP) && recipe_is(mat, "Wood")) return "old wood";
    if ((built || g->what.is == GROWN_KIND_PROP) && recipe_is(mat, "Beams")) return "old beams";
    return g->what.is == GROWN_KIND_MASSIF && (stone || recipe_is(mat, "Rock")) ? "cliff" : NULL;
}
/// A cave and a dungeon are of their stone wherever they are.
static bool hollow(const RShape *s) { const RGrown *g = first_grown(s); return g && (g->what.is == GROWN_KIND_CAVE || g->what.is == GROWN_KIND_CRYPT); }
/// What stands in a street by itself is of what it was made of there: a name alone is white to an engine. But not what is made below where
/// nothing is said of it: a plain stuff called Water would leave a brook of the recipe bare glass.
static void near_stuffs(Star *s) {
    for (size_t i = 0; i < recipe(s)->assets.n; i++) {
        const RAssetRecipe *a = &recipe(s)->assets.p[i];
        if (a->name.n < 7 || memcmp(a->name.p, "SM_Near", 7)) continue;
        for (size_t k = 0; k < a->stuffs.n; k++) {
            const RStuff *o = &a->stuffs.p[k]; bool made = false, falls;
            EVERY_PART(b, p) if (recipe_alike(p->mat, o->name)) made |= recipe_watery(&p->shape, &falls) || recipe_stony(&p->shape) || recipe_paved(&p->shape) || bare(&p->shape, p->mat);
            if (!made && !stuff_of(s, o->name) && !covered(s, o->name)) say(s, *o);
        }
    }
}
/// The clear skin over the eyes of human(), beast() and eye(), each kind's own.
static void clear_eye(Star *s, RFigureRecipe *f, Text skin, const GlobeEye *e) {
    bool there = stuff_of(s, skin) || painted(f->texture, skin);
    for (size_t k = 0; k < f->stuffs.n; k++) there |= recipe_alike(f->stuffs.p[k].name, skin);
    if (!there) ADD(f->stuffs, stuff_cornea(skin, wide(e->back), (double)(e->deep * e->r), f->span));
}
static void clear_eyes(Star *s) {
    for (size_t i = 0; i < recipe(s)->figures.n; i++) {
        RFigureRecipe *f = &recipe(s)->figures.p[i]; GlobeEye e; char kind[24] = "human";
        if (f->human || (f->beast && !f->bird)) {
            if (f->beast && f->beast->kind.n < sizeof kind) { copy(kind, f->beast->kind.p, f->beast->kind.n); kind[f->beast->kind.n] = 0; }
            const char *own = f->beast ? globe_beast(kind, (float)f->beast->height, &e) : globe_kind("human", &e) ? "human" : "";
            clear_eye(s, f, recipe_words(call_say(s, "%s", globe_clear_name(&e, own).c)), &e);
        }
        for (size_t k = 0; k < f->grafts.n; k++) if (f->grafts.p[k].what.is == GRAFT_WHAT_EYE) { e = stuff_grown_eye(&f->grafts.p[k].what.eye); clear_eye(s, f, stuff_grown_clear(store(s)->m, &f->grafts.p[k].what.eye), &e); }
    }
}
/// A face to be seen close: the water its eyes stand in is water, and its teeth and tongue have pictures as fine as they are looked at.
static void close_faces(Star *s) {
    for (size_t i = 0; i < recipe(s)->figures.n; i++) {
        RFigureRecipe *f = &recipe(s)->figures.p[i];
        bool close = false, said = false;
        for (size_t k = 0; f->human && k < f->human->shapes.n; k++) close |= recipe_is(f->human->shapes.p[k], "jawOpen");
        if (!close) continue;
        for (size_t k = 0; k < f->stuffs.n; k++) said |= recipe_is(f->stuffs.p[k].name, "EyeWater");
        if (!said) ADD(f->stuffs, ((RStuff){.name = recipe_words("EyeWater"), .color = rgb(1., 1., 1.), .rough = some(0.03), .metal = some(0.), .glass = 0.96, .ior = some(1.34), .span = f->span}));
        for (size_t k = 0; f->texture && k < f->texture->dense.n; k++) {
            RTextReal *d = &f->texture->dense.p[k];
            if (recipe_is(d->a, "Teeth") && d->b == 0.8) d->b = 2.6;
            if (recipe_is(d->a, "Mouth") && d->b == 0.5) d->b = 1.2;
        }
    }
}
/// Rain on a place is on all that is laid there. And it comes out of cloud: a sky of layers is shut over it and shows no stars, unless a
/// recipe says them.
static void rained(Star *s) {
    RPlace *p = recipe(s)->place;
    if (!p || !p->rain.is) return;
    double rain = p->rain.v; const Json *kind = json_get(&p->sky.v, "kind");
    if (p->sky.is && p->sky.v.kind == JSON_OBJECT && rain >= 0.4 && (json_is(kind, "night") || json_is(kind, "dusk") || json_is(kind, "dawn") || json_is(kind, "torn"))) {
        const struct { const char *key; double v; bool is; } MORE[] = {{"clouds", 0.5 + 0.5 * rain, true}, {"stars", 0., true}, {"power", 0.45, json_is(kind, "night")}};     // no moon comes through that
        JsonOut o = json_out(store(s)->m, false); JsonWrong w;
        json_open(&o, '{');
        for (size_t i = 0; i < p->sky.v.n; i++) { json_key_n(&o, p->sky.v.pairs[i].key, p->sky.v.pairs[i].len); json_put(&o, &p->sky.v.pairs[i].is); }
        for (size_t i = 0; i < COUNT(MORE); i++) {
            bool said = false;
            for (size_t k = 0; k < p->sky.v.n; k++) said |= p->sky.v.pairs[k].len == strlen(MORE[i].key) && !memcmp(p->sky.v.pairs[k].key, MORE[i].key, p->sky.v.pairs[k].len);
            if (said || !MORE[i].is) continue;
            json_key(&o, MORE[i].key);
            json_real(&o, MORE[i].v);
        }
        json_close(&o, '}');
        if (!json_read(store(s)->m, o.to.p, o.to.n, &p->sky.v, &w)) give_up("a sky that was read is none");
    }
    for (size_t i = 0; i < recipe(s)->covers.n; i++) if (!recipe(s)->covers.p[i].rain.is) recipe(s)->covers.p[i].rain = p->rain;
}

/// Whether anything in it is part of a vehicle.
static bool drives(const RRecipe *r) {
    for (size_t i = 0; i < r->assets.n; i++) for (size_t k = 0; k < r->assets.p[i].parts.n; k++) if (vehicle_of(&r->assets.p[i].parts.p[k].shape)) return true;
    for (size_t i = 0; i < r->figures.n; i++) for (size_t k = 0; k < r->figures.p[i].parts.n; k++) if (vehicle_of(&r->figures.p[i].parts.p[k].part.shape)) return true;
    return false;
}
static bool stock(Star *s, Text name) { const RTextMats all = mats_stock(store(s)->m); for (size_t i = 0; i < all.n; i++) if (recipe_alike(all.p[i].a, name)) return true; return false; }
/// Fur on a stuff whose name is not quite one there is: told now, not when the whole beast has been made.
static bool furred(Star *s, CallWrong *wrong) {
    static const char *const BODY[] = {"Skin", "Head", "Hoof", "Mouth", "Eye", "Teeth", "Hair"};
    for (size_t i = 0; i < recipe(s)->figures.n; i++) {
        const RFigureRecipe *f = &recipe(s)->figures.p[i]; RTexts mats = {0};
        for (size_t k = 0; k < f->grooms.n; k++) {
            const RGroomRecipe *g = &f->grooms.p[k]; const char *near;
            if (!g->on.is || stock(s, g->on.v)) continue;
            if (!mats.n) {
                for (size_t j = 0; j < COUNT(BODY); j++) ADD(mats, recipe_words(BODY[j]));
                for (size_t j = 0; j < f->parts.n; j++) { ADD(mats, f->parts.p[j].part.mat); if (f->parts.p[j].part.inside.is) ADD(mats, f->parts.p[j].part.inside.v); }
                for (size_t j = 0; j < f->lumps.n; j++) if (f->lumps.p[j].mat.is) ADD(mats, f->lumps.p[j].mat.v);
                for (size_t j = 0; j < f->panels.n; j++) ADD(mats, f->panels.p[j].mat);
                for (size_t j = 0; j < f->plates.n; j++) ADD(mats, f->plates.p[j].mat);
                for (size_t j = 0; j < f->shoes.n; j++) ADD(mats, f->shoes.p[j].mat);
                for (size_t j = 0; j < f->gloves.n; j++) ADD(mats, f->gloves.p[j].mat);
            }
            if (in_texts(&mats, g->on.v) || !(near = nearest(s, g->on.v, &mats))) continue;
            *wrong = (CallWrong){g->span, recipe_words(call_say(s, "groom() on=%s: %.*s has no such material; did you mean %s?", quoted(s, g->on.v), (int)f->name.n, f->name.p, quoted(s, recipe_words(near)))), {0}};
            return false;
        }
    }
    return true;
}
/// Whether a shape is a file's model, whatever was done to it since that leaves its UVs.
static bool of_file(const RShape *o) {
    while (o->is == SHAPE_SOLID) switch (o->solid->is) {
        case SOLID_FILE: return true;
        case SOLID_MOVED: o = &o->solid->moved.of; break;
        case SOLID_SMOOTH: o = &o->solid->smooth.of; break;
        case SOLID_FEWER: o = &o->solid->fewer.of; break;
        default: return false;
    }
    return false;
}
/// texture(uv="keep") is of the file's own UVs: they are not laid over with a box's on the way.
static void own_uvs(Star *s) {
    RRecipe *r = recipe(s);
    for (size_t i = 0; i < r->assets.n; i++) { RAssetRecipe *a = &r->assets.p[i]; for (size_t k = 0; a->texture && a->texture->keep && k < a->parts.n; k++) if (of_file(&a->parts.p[k].shape)) a->parts.p[k].uv = UV_KEPT; }
    for (size_t i = 0; i < r->figures.n; i++) { RFigureRecipe *f = &r->figures.p[i]; for (size_t k = 0; f->texture && f->texture->keep && k < f->parts.n; k++) if (of_file(&f->parts.p[k].part.shape)) f->parts.p[k].part.uv = UV_KEPT; }
}
bool call_settled(Star *s, CallWrong *wrong) {
    RRecipe *r = recipe(s); Parts bared = {0}, wet = {0}; RTexts own = {0}; bool falls = false;
    if (!call_bones_there(s, wrong)) return false;
    asked(s);
    own_uvs(s);
    as_its_land(s);
    if (!BAD && !furred(s, wrong)) return false;
    if (r->place && !help(s)->grow) { call_later(s, "place::near"); return true; }
    if (r->place) help(s)->grow(s);
    if (BAD) return true;
    near_stuffs(s);
    if (r->assets.n && !(help(s)->vehicles || !drives(r))) { call_later(s, "vehicle::coat"); return true; }
    if (help(s)->vehicles) help(s)->vehicles(s);
    // The stones water brings with it are stones, whether or not a recipe says so.
    EVERY_PART(a, p) if (recipe_stony(&p->shape)) ADD(bared, (Part){.name = p->mat, .like = recipe_stony(&p->shape), .span = p->span});
    // And a road is of what roads are of.
    EVERY_PART(a, p) if (recipe_paved(&p->shape)) ADD(bared, (Part){.name = p->mat, .like = recipe_paved(&p->shape), .span = p->span});
    // So has a place's tree its bark, and what was built there its stone: what a recipe paints is left as it is said.
    EVERY_PART(a, p) if ((r->place || hollow(&p->shape)) && !a->texture && bare(&p->shape, p->mat)) ADD(bared, (Part){.name = p->mat, .like = bare(&p->shape, p->mat), .span = p->span});
    for (size_t i = 0; i < bared.n; i++) {
        const Part *b = &bared.p[i];
        if (covered(s, b->name) || stuff_of(s, b->name) || tiled(s, b->name)) continue;
        ADD(own, b->name);
        laid(s, b->name, b->like, b->span);
    }
    if (r->covers.n && !help(s)->covered) { call_later(s, "tex::cover::unlaid"); return true; }
    if (r->covers.n) help(s)->covered(s);
    rained(s);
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
    EVERY_PART(a, p) if (recipe_watery(&p->shape, &falls)) ADD(wet, (Part){.name = p->mat, .falls = falls, .still = recipe_grown(&p->shape)->what.is == GROWN_KIND_GROUND, .span = p->span});
    for (size_t i = 0; i < wet.n; i++) if (!watered(s, wet.p[i].name) && !stuff_of(s, wet.p[i].name)) {
        if (!help(s)->water) { call_later(s, "tex::water"); return true; }
        // What stands in a print or a rut is brown and still.
        WaterReady w; RWater still = {.name = wet.p[i].name, .ripples = T(""), .white = T(""), .span = wet.p[i].span};
        if (wet.p[i].still && water_ready(T("puddle"), &w)) { still.color = w.color; still.clear = w.clear; still.murk = w.murk; still.ripple = w.ripple; still.foam = w.foam; help(s)->water(s, &still, (Text){0}, false, (RSpan){0}); }
        else help(s)->water(s, NULL, wet.p[i].name, wet.p[i].falls, wet.p[i].span);
    }
    // Leaves nothing is said of are leaves all the same.
    EVERY_PART(a, p) {
        const char *like = recipe_leafy(&p->shape); RStuff o = {0};
        if (!like) like = call_robot_like(s, p);
        if (!like || painted(a->texture, p->mat) || stuff_of(s, p->mat) || tiled(s, p->mat) || !ready(s, like, &o)) continue;
        o.name = p->mat; o.span = p->span;
        say(s, o);
    }
    combed(s);
    adopted(s);
    eyed(s);
    fished(s);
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
    call_guised(s);
    if (!help(s)->made) { call_later(s, "tex::stuff::settle"); return true; }
    RSpan at = {0}; Text why = {0};
    if (!help(s)->made(s, &at, &why)) { *wrong = (CallWrong){at, why, {0}}; return false; }
    clear_eyes(s);
    close_faces(s);
    call_far_settled(s);
    warned(s);
    return true;
}
