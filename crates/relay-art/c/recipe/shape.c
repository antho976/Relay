// What a shape is, by its description alone: parts of src/world/mod.rs, src/sculpt/mod.rs, src/model/mod.rs and src/tex.
#include "recipe/recipe.h"
enum { CAVE_WATER = 6 };                                         // CAVERN_WATER of cave/cave.h

static bool among(Text t, const char *const *all) { for (; *all; all++) if (recipe_is(t, *all)) return true; return false; }
#define ONE_OF(t, ...) among(t, (const char *const[]){__VA_ARGS__, NULL})
static const RSolid *solid(const RShape *s) { return s->is == SHAPE_SOLID ? s->solid : NULL; }
static const ROp *op(const RSolid *s) { return s->is == SOLID_MODEL ? s->model : NULL; }

const char *recipe_shape_name(const RShape *s) { static const char *const N[] = {"box", "sheet", "lathe", "tube", "loft", "mesh", "solid"}; return SPOT(N, s->is); }

const RGrown *recipe_grown(const RShape *s) {
    for (const RSolid *o; (o = solid(s)); s = &o->moved.of) {
        if (op(o)) return op(o)->is == OP_GROWN ? &op(o)->grown : NULL;
        if (o->is != SOLID_MOVED) return NULL;
    }
    return NULL;
}
const RCombed *recipe_combed(const RShape *s) {
    for (const RSolid *o; (o = solid(s));) {
        if (o->is == SOLID_MOVED) { s = &o->moved.of; continue; }
        if (!op(o)) return NULL;
        if (op(o)->is == OP_COMB) return &op(o)->comb;
        // Copies of one, or of several that look alike to whoever draws them: the first says it.
        if (op(o)->is != OP_COPIES || !op(o)->copies.of.n) return NULL;
        for (size_t i = 1; i < op(o)->copies.of.n; i++) if (!recipe_combed(&op(o)->copies.of.p[i])) return NULL;
        s = &op(o)->copies.of.p[0];
    }
    return NULL;
}
bool recipe_open(const RShape *s) { const RGrown *g = recipe_grown(s); return g && (g->what.is == GROWN_KIND_HOUSE || g->what.is == GROWN_KIND_GOTHIC || g->what.is == GROWN_KIND_CASTLE || g->what.is == GROWN_KIND_RUIN || g->what.is == GROWN_KIND_SNAP); }
double recipe_shade(const RShape *s) {
    const RGrown *g = recipe_grown(s);
    if (!g || g->what.is != GROWN_KIND_MASSIF) return 0.;
    const double *z = g->what.massif.size.c;
    return least(least(z[0], z[1]), z[2]) * 0.12;
}
/// `Water::stuff(part) == "wet"`: the stones the steps of one are of.
static bool wet(const RGrownWater *w, uint8_t part) { return w->is == GROWN_WATER_DOWN && part % 2 == 1; }
/// What a tree's leaves are: tufts of needles, none, or leaves. world::tree `habit`, as far as that goes.
typedef enum { TUFT, NONE, LEAF } Leaf;
static Leaf leaves(const RTree *t) {
    if (t->own.leaf.is) return recipe_is(t->own.leaf.v, "needles") ? TUFT : recipe_is(t->own.leaf.v, "none") ? NONE : LEAF;
    return ONE_OF(t->kind, "pine", "umbrella", "cloud") ? TUFT : ONE_OF(t->kind, "dead", "giant") ? NONE : LEAF;
}
const char *recipe_leafy(const RShape *s) {
    const RGrown *g = recipe_grown(s);
    if (!g) return NULL;
    switch (g->what.is) {
        case GROWN_KIND_TREE: return g->part != 1 ? NULL : recipe_is(g->what.tree.kind, "spruce") || leaves(&g->what.tree) == TUFT ? "needles" : "foliage";
        case GROWN_KIND_WATER: return wet(g->what.water, g->part) ? "wet" : NULL;
        case GROWN_KIND_PROP: return recipe_is(g->what.prop.what, "sack") ? "hemp" : !recipe_is(g->what.prop.what, "tent") || g->part > 1 ? NULL : g->part ? "hemp" : "tent cloth";
        case GROWN_KIND_PLANT: {
            Text k = g->what.plant.kind;
            if (ONE_OF(k, "grass", "reed") || (g->part == 0 && ONE_OF(k, "meadow", "flowers")) || (g->part == 1 && ONE_OF(k, "vines"))) return "foliage";
            if (ONE_OF(k, "fern")) return "fern";
            if (ONE_OF(k, "moss")) return "cushion";
            if (g->part == 0) return ONE_OF(k, "litter") ? "fallen" : NULL;
            return g->part != 1 ? NULL : ONE_OF(k, "ivy") ? "ivy" : ONE_OF(k, "flowers") ? "petals" : ONE_OF(k, "meadow") ? "straw" : NULL;
        }
        default: return NULL;
    }
}
RLeafageOpt recipe_leafage(const RShape *s) {
    const RGrown *g = recipe_grown(s); const RLeafageOpt none = {0};
    if (!g) return none;
    if (g->what.is == GROWN_KIND_TREE && g->part == 1) {
        const RTree *t = &g->what.tree;
        if (recipe_is(t->kind, "spruce")) return (RLeafageOpt){true, LEAFAGE_SPRUCE};
        if (recipe_is(t->kind, "palm") || leaves(t) == NONE) return none;
        return (RLeafageOpt){true, leaves(t) == TUFT ? LEAFAGE_PINE : LEAFAGE_BROAD};
    }
    if (g->what.is != GROWN_KIND_PLANT) return none;
    Text k = g->what.plant.kind;
    if (g->part == 1 && ONE_OF(k, "ivy", "vines")) return (RLeafageOpt){true, LEAFAGE_IVY};
    if (g->part == 0 && ONE_OF(k, "fern")) return (RLeafageOpt){true, LEAFAGE_FERN};
    return g->part == 0 && ONE_OF(k, "litter") ? (RLeafageOpt){true, LEAFAGE_FALLEN} : none;
}
/// The names of a water's parts.
static const char *water_part(const RGrownWater *w, uint8_t part, bool round) {
    static const char *const STREAM[] = {"Water", "Falls", "Stone"}, *const DOWN[] = {"Water", "Wet"}, *const FALLS[] = {"Falls"}, *const TERRACES[] = {"Stone", "Water", "Falls"};
    const char *const *all = STREAM; size_t n = 3;
    if (w->is == GROWN_WATER_OF && !w->of.marks.streams.n) n = 1;
    if (w->is == GROWN_WATER_DOWN) { all = DOWN; n = 2; }
    if (w->is == GROWN_WATER_FALLS) { all = FALLS; n = 1; }
    if (w->is == GROWN_WATER_TERRACES) all = TERRACES;
    return round ? all[part % n] : part < n ? all[part] : "";
}
bool recipe_watery(const RShape *s, bool *falls) {
    const RGrown *g = recipe_grown(s);
    if (g && g->what.is == GROWN_KIND_GROUND && g->part == 1) { *falls = false; return true; }
    if (g && g->what.is == GROWN_KIND_CRYPT) { *falls = false; return g->part == 5; }
    if (g && g->what.is == GROWN_KIND_CAVE) { *falls = false; return g->part == CAVE_WATER; }
    if (!g || g->what.is != GROWN_KIND_WATER) return false;
    const char *n = water_part(g->what.water, g->part, true);
    *falls = !strcmp(n, "Falls");
    return *falls || !strcmp(n, "Water");
}
const char *recipe_stony(const RShape *s) {
    const RGrown *g = recipe_grown(s);
    if (g && g->what.is == GROWN_KIND_GROUND && !g->part) { Text k = g->what.ground->kind; return recipe_is(k, "mud") ? "bare mud" : recipe_is(k, "sand") ? "bare sand" : recipe_is(k, "snow") ? "fresh snow" : "bare earth"; }
    if (!g || g->what.is != GROWN_KIND_WATER || strcmp(water_part(g->what.water, g->part, false), "Stone") != 0) return NULL;
    return g->what.water->is == GROWN_WATER_OF ? "river rock" : "travertine";
}
const char *const recipe_road_parts[ROAD_PARTS] = {"Asphalt", "Paint", "Kerb", "Slabs", "Setts", "Gravel", "Earth", "Ballast", "Sleeper", "Steel", "Stone", "Wood", "Concrete", "Iron", "Masonry"};
const char *recipe_paved(const RShape *s) {
    static const char *const LIKE[ROAD_PARTS] = {"asphalt", "road paint", "kerb", "slabs", "setts", "gravel road", "earth road", "ballast", "old beams", "rail", "bridge stone", "old wood", "concrete", "painted iron", "masonry"};
    const RGrown *g = recipe_grown(s);
    return g && g->what.is == GROWN_KIND_ROAD && g->part < ROAD_PARTS ? LIKE[g->part] : NULL;
}
bool recipe_eyed(const RAssetRecipe *a, Text mat) { for (size_t i = 0; i < a->eyes.n; i++) if (recipe_alike(a->eyes.p[i].mat, mat) || recipe_alike(a->eyes.p[i].clear, mat)) return true; return false; }
bool recipe_shines(const RShape *s) { const RGrown *g = recipe_grown(s); return g && (g->what.is == GROWN_KIND_GOTHIC || g->what.is == GROWN_KIND_CASTLE || (g->what.is == GROWN_KIND_TREE && g->part == 2)); }
bool recipe_large(const RShape *s) {
    const RGrown *g = recipe_grown(s);
    if (!g) return false;
    switch (g->what.is) {
        case GROWN_KIND_LAND: case GROWN_KIND_ROAD: case GROWN_KIND_WATER: case GROWN_KIND_GROUND: case GROWN_KIND_MASSIF: case GROWN_KIND_HOUSE: case GROWN_KIND_GOTHIC: case GROWN_KIND_CAVE: return true;
        case GROWN_KIND_CRYPT: return g->part == 5;
        case GROWN_KIND_TREE: return g->what.tree.high > 20.;
        case GROWN_KIND_CASTLE: return most(g->what.castle->size.c[2], g->what.castle->size.c[0]) > 20.;
        case GROWN_KIND_RUIN: for (size_t i = 0; i < g->what.ruin.of.n; i++) if (recipe_large(&g->what.ruin.of.p[i])) return true; return false;
        default: return false;
    }
}

// ---- how its UVs are laid
static bool kept(const RShape *s) { return recipe_uv(s) == UV_KEPT || s->is == SHAPE_TUBE; }
static bool all_kept(const RShapes *l) { for (size_t i = 0; i < l->n; i++) if (!kept(&l->p[i])) return false; return true; }
static bool keeps(const ROp *o) {
    switch (o->is) {
        case OP_SWEEP: case OP_ROPE: case OP_CHAIN: case OP_TRIM: case OP_FASTEN: case OP_HAT: case OP_SADDLE: case OP_TIED: case OP_TAKEN: return true;
        // Robots and insects are painted by themselves on a figure; the same as a thing is bare.
        case OP_FORGED: return o->forged.what.is != FORGED_THING_ROBOT && o->forged.what.is != FORGED_THING_INSECT;
        case OP_COPIES: return all_kept(&o->copies.of);
        case OP_COMB: return true;
        case OP_SCATTER: return all_kept(&o->scatter.of);
        case OP_STUDS: return kept(&o->studs.of);
        case OP_LATTICE: return kept(&o->lattice.of);
        case OP_FOLLOW: return kept(&o->follow.of);
        case OP_WRAP: return kept(&o->wrap.of);
        case OP_FIT: return kept(&o->fit.of);
        case OP_PIECES: return kept(&o->pieces.of);
        case OP_GROWN: return o->grown.what.is != GROWN_KIND_ROCK && o->grown.what.is != GROWN_KIND_MASSIF && !(o->grown.what.is == GROWN_KIND_GROUND && o->grown.what.ground->fine) && !(o->grown.what.is == GROWN_KIND_CAVE && o->grown.part == 0);
        // All of a shoal wear one picture.
        case OP_FISH: return o->fish.shoal != NULL;
        default: return false;
    }
}
RUv recipe_uv(const RShape *s) {
    for (const RSolid *o; (o = solid(s));) {
        if (o->is == SOLID_MODEL) return keeps(o->model) ? UV_KEPT : UV_BOX;
        if (o->is == SOLID_CLOTH) return UV_KEPT;
        if (o->is == SOLID_MOVED) s = &o->moved.of; else if (o->is == SOLID_SMOOTH) s = &o->smooth.of; else if (o->is == SOLID_FEWER) s = &o->fewer.of; else if (o->is == SOLID_STRUCK) s = &o->struck.of; else break;
    }
    // A label says itself where on its paper each point is.
    if (s->is == SHAPE_MESH && s->mesh.uvs.is) return UV_KEPT;
    return UV_BOX;
}

// ---- sculpted
/// What a step is of, where it is of one thing.
static const RShape *under(const RSolid *o) {
    switch (o->is) {
        case SOLID_MOVED: return &o->moved.of;
        case SOLID_BEVEL: return &o->bevel.of;
        case SOLID_THICKEN: return &o->thicken.of;
        case SOLID_SMOOTH: return &o->smooth.of;
        case SOLID_FEWER: return &o->fewer.of;
        case SOLID_DENSE: return &o->dense.of;
        case SOLID_WARP: return &o->warp.of;
        case SOLID_BURST: return &o->burst.of;
        case SOLID_STRUCK: return &o->struck.of;
        case SOLID_ROUGH: return &o->rough.of;
        case SOLID_MIX: return &o->mix.of;
        case SOLID_SCULPT: return &o->sculpt->of;
        case SOLID_MODEL: return o->model->is == OP_PIECES ? &o->model->pieces.of : NULL;
        default: return NULL;
    }
}
const RShape *recipe_under(const RShape *s) { const RSolid *o = solid(s); return o ? under(o) : NULL; }
const RAdopt *recipe_adopt(const RShape *s) {
    const RSolid *o = solid(s);
    if (o && op(o)) return op(o)->is == OP_ADOPT ? &op(o)->adopt : NULL;
    return o && o->is == SOLID_MOVED ? recipe_adopt(&o->moved.of) : NULL;
}
void recipe_adopted(Mem *m, const RShape *s, RTexts *out) {
    const RSolid *o = solid(s);
    if (!o) return;
    const RAdopt *a = recipe_adopt(s);
    if (a) { for (size_t i = 0; i < out->n; i++) if (recipe_alike(out->p[i], a->path)) return; PUSH(m, *out, a->path); return; }
    if (under(o)) recipe_adopted(m, under(o), out);
    if (o->is == SOLID_MIX) for (size_t i = 0; i < o->mix.with.n; i++) recipe_adopted(m, &o->mix.with.p[i], out);
    if (o->is == SOLID_MODEL && o->model->is == OP_EDIT) recipe_adopted(m, &o->model->edit.of, out);
}
bool recipe_is_fine(const RShape *s) {
    const RSolid *o = solid(s);
    if (!o) return false;
    if (o->is == SOLID_SCULPT) return true;
    if (o->is == SOLID_MODEL && o->model->is != OP_PIECES) return o->model->is == OP_ADOPT || o->model->is == OP_CLAY || o->model->is == OP_FORM || o->model->is == OP_HEWN || (o->model->is == OP_GROWN && (o->model->grown.what.is == GROWN_KIND_ROCK || o->model->grown.what.is == GROWN_KIND_MASSIF || (o->model->grown.what.is == GROWN_KIND_GROUND && o->model->grown.what.ground->fine)));
    if (o->is == SOLID_MIX) for (size_t i = 0; i < o->mix.with.n; i++) if (recipe_is_fine(&o->mix.with.p[i])) return true;
    return o->is != SOLID_FEWER && under(o) && recipe_is_fine(under(o));
}
RU32Opt recipe_usual(const RShape *s) {
    const RAdopt *a = recipe_adopt(s);
    if (a) return a->own ? (RU32Opt){0} : (RU32Opt){true, 20000};
    const RGrown *g = recipe_grown(s);
    if (!g) return (RU32Opt){0};
    if (g->what.is == GROWN_KIND_MASSIF) return (RU32Opt){true, 160000};
    if (g->what.is == GROWN_KIND_GROUND) return g->what.ground->fine ? (RU32Opt){true, g->what.ground->tris} : (RU32Opt){0};
    if (g->what.is != GROWN_KIND_ROCK) return (RU32Opt){0};
    Text k = g->what.rock.kind;
    return (RU32Opt){true, recipe_is(k, "pebble") ? 1200 : recipe_is(k, "cliff") ? 18000 : recipe_is(k, "layered") ? 8000 : recipe_is(k, "boulder") ? 12000 : 6000};
}
bool recipe_said(const RShape *s) {
    const RSolid *o = solid(s);
    return o && (o->is == SOLID_FEWER ? o->fewer.tris > 0 : o->is == SOLID_MOVED && recipe_said(&o->moved.of));
}
bool recipe_fine(const RShape *s, RU32Opt *tris) {
    if (recipe_is_fine(s)) { *tris = recipe_usual(s); return true; }
    const RSolid *o = solid(s);
    if (!o) return false;
    if (o->is == SOLID_FEWER && o->fewer.tris > 0) { bool is = recipe_fine(&o->fewer.of, tris) || o->fewer.rows; *tris = (RU32Opt){true, o->fewer.tris}; return is; }
    return o->is == SOLID_MOVED && recipe_fine(&o->moved.of, tris);
}
RShape recipe_refiled(Mem *m, const RShape *s, bool top, bool sculpted, RecipeRefile by, void *of) {
    const RSolid *o = solid(s);
    if (!o) return *s;
    if (o->is == SOLID_FILE) return by(of, &o->file, s);
    if (!under(o) || (o->is == SOLID_FEWER && (!top || !o->fewer.tris || o->fewer.error > 0.)) || (o->is == SOLID_SCULPT && !sculpted)) return *s;
    top &= o->is == SOLID_MOVED;
    size_t cap = 0;
    RSolid *n = mem_grow(m, NULL, &cap, 1, sizeof *n);
    *n = *o;
    if (o->is == SOLID_SCULPT) { cap = 0; n->sculpt = mem_grow(m, NULL, &cap, 1, sizeof *n->sculpt); *n->sculpt = *o->sculpt; }
    if (o->is == SOLID_MODEL) { cap = 0; n->model = mem_grow(m, NULL, &cap, 1, sizeof *n->model); *n->model = *o->model; }
    if (o->is == SOLID_MIX) { n->mix.with = (RShapes){0}; for (size_t i = 0; i < o->mix.with.n; i++) PUSH(m, n->mix.with, recipe_refiled(m, &o->mix.with.p[i], false, sculpted, by, of)); }
    *(RShape *)(uintptr_t)under(n) = recipe_refiled(m, under(o), top, sculpted, by, of);
    return (RShape){.is = SHAPE_SOLID, .solid = n};
}
static RShape seen_file(void *of, const RSolidFile *f, const RShape *as) { (void)f; *(bool *)of = true; return *as; }
bool recipe_filed(const RShape *s) {
    Mem own;
    bool any = false;
    mem_open(&own);
    (void)recipe_refiled(&own, s, true, true, seen_file, &any);
    mem_close(&own);
    return any;
}
RShape recipe_shared(Mem *m, const RShape *s, uint32_t by) {
    const RSolid *o = solid(s);
    if (!o || !under(o)) return *s;
    size_t cap = 0;
    RSolid *n = mem_grow(m, NULL, &cap, 1, sizeof *n);
    *n = *o;
    if (o->is == SOLID_SCULPT) { cap = 0; n->sculpt = mem_grow(m, NULL, &cap, 1, sizeof *n->sculpt); *n->sculpt = *o->sculpt; n->sculpt->share = by; }
    if (o->is == SOLID_MODEL) { cap = 0; n->model = mem_grow(m, NULL, &cap, 1, sizeof *n->model); *n->model = *o->model; }
    if (o->is == SOLID_MIX) { n->mix.with = (RShapes){0}; for (size_t i = 0; i < o->mix.with.n; i++) PUSH(m, n->mix.with, recipe_shared(m, &o->mix.with.p[i], by)); }
    *(RShape *)(uintptr_t)under(n) = recipe_shared(m, under(o), by);
    return (RShape){.is = SHAPE_SOLID, .solid = n};
}
