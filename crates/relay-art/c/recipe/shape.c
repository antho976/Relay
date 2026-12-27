// What a shape is, by its description alone: parts of src/world/mod.rs, src/sculpt/mod.rs, src/model/mod.rs and src/tex.
#include "recipe/recipe.h"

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
bool recipe_open(const RShape *s) { const RGrown *g = recipe_grown(s); return g && (g->what.is == GROWN_KIND_HOUSE || g->what.is == GROWN_KIND_GOTHIC || g->what.is == GROWN_KIND_CASTLE || g->what.is == GROWN_KIND_RUIN); }
double recipe_shade(const RShape *s) {
    const RGrown *g = recipe_grown(s);
    if (!g || g->what.is != GROWN_KIND_MASSIF) return 0.;
    const double *z = g->what.massif.size.c;
    return least(least(z[0], z[1]), z[2]) * 0.12;
}
/// `Water::stuff(part) == "wet"`: the stones the steps of one are of.
static bool wet(const RGrownWater *w, uint8_t part) { return w->is == GROWN_WATER_DOWN && part % 2 == 1; }
bool recipe_leafy(const RShape *s) {
    const RGrown *g = recipe_grown(s);
    if (!g) return false;
    switch (g->what.is) {
        case GROWN_KIND_TREE: return g->part == 1;
        case GROWN_KIND_WATER: return wet(g->what.water, g->part);
        case GROWN_KIND_PROP: return recipe_is(g->what.prop.what, "sack") || (recipe_is(g->what.prop.what, "tent") && g->part < 2);
        case GROWN_KIND_PLANT: {
            Text k = g->what.plant.kind;
            if (ONE_OF(k, "grass", "reed", "fern", "moss")) return true;
            if (g->part == 0) return ONE_OF(k, "meadow", "flowers", "litter");
            return g->part == 1 && ONE_OF(k, "vines", "ivy", "flowers", "meadow");
        }
        default: return false;
    }
}

// ---- how its UVs are laid
static bool kept(const RShape *s) { return recipe_uv(s) == UV_KEPT || s->is == SHAPE_TUBE; }
static bool all_kept(const RShapes *l) { for (size_t i = 0; i < l->n; i++) if (!kept(&l->p[i])) return false; return true; }
static bool keeps(const ROp *o) {
    switch (o->is) {
        case OP_SWEEP: case OP_ROPE: case OP_CHAIN: case OP_TRIM: case OP_FORGED: case OP_FASTEN: case OP_HAT: case OP_TIED: return true;
        case OP_COPIES: return all_kept(&o->copies.of);
        case OP_SCATTER: return all_kept(&o->scatter.of);
        case OP_STUDS: return kept(&o->studs.of);
        case OP_LATTICE: return kept(&o->lattice.of);
        case OP_FOLLOW: return kept(&o->follow.of);
        case OP_WRAP: return kept(&o->wrap.of);
        case OP_FIT: return kept(&o->fit.of);
        case OP_GROWN: return o->grown.what.is != GROWN_KIND_ROCK && o->grown.what.is != GROWN_KIND_MASSIF;
        default: return false;
    }
}
RUv recipe_uv(const RShape *s) {
    for (const RSolid *o; (o = solid(s));) {
        if (o->is == SOLID_MODEL) return keeps(o->model) ? UV_KEPT : UV_BOX;
        if (o->is == SOLID_CLOTH) return UV_KEPT;
        if (o->is == SOLID_MOVED) s = &o->moved.of; else if (o->is == SOLID_SMOOTH) s = &o->smooth.of; else if (o->is == SOLID_FEWER) s = &o->fewer.of; else break;
    }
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
        case SOLID_ROUGH: return &o->rough.of;
        case SOLID_MIX: return &o->mix.of;
        case SOLID_SCULPT: return &o->sculpt->of;
        default: return NULL;
    }
}
bool recipe_is_fine(const RShape *s) {
    const RSolid *o = solid(s);
    if (!o) return false;
    if (o->is == SOLID_SCULPT) return true;
    if (o->is == SOLID_MODEL) return o->model->is == OP_GROWN && (o->model->grown.what.is == GROWN_KIND_ROCK || o->model->grown.what.is == GROWN_KIND_MASSIF);
    if (o->is == SOLID_MIX) for (size_t i = 0; i < o->mix.with.n; i++) if (recipe_is_fine(&o->mix.with.p[i])) return true;
    return o->is != SOLID_FEWER && under(o) && recipe_is_fine(under(o));
}
static RU32Opt usual(const RShape *s) {
    const RGrown *g = recipe_grown(s);
    if (!g) return (RU32Opt){0};
    if (g->what.is == GROWN_KIND_MASSIF) return (RU32Opt){true, 160000};
    if (g->what.is != GROWN_KIND_ROCK) return (RU32Opt){0};
    Text k = g->what.rock.kind;
    return (RU32Opt){true, recipe_is(k, "pebble") ? 1200 : recipe_is(k, "cliff") ? 18000 : recipe_is(k, "layered") ? 8000 : recipe_is(k, "boulder") ? 12000 : 6000};
}
bool recipe_said(const RShape *s) {
    const RSolid *o = solid(s);
    return o && (o->is == SOLID_FEWER ? o->fewer.tris > 0 : o->is == SOLID_MOVED && recipe_said(&o->moved.of));
}
bool recipe_fine(const RShape *s, RU32Opt *tris) {
    if (recipe_is_fine(s)) { *tris = usual(s); return true; }
    const RSolid *o = solid(s);
    if (!o) return false;
    if (o->is == SOLID_FEWER && o->fewer.tris > 0) { bool is = recipe_fine(&o->fewer.of, tris); *tris = (RU32Opt){true, o->fewer.tris}; return is; }
    return o->is == SOLID_MOVED && recipe_fine(&o->moved.of, tris);
}
RShape recipe_shared(Mem *m, const RShape *s, uint32_t by) {
    const RSolid *o = solid(s);
    if (!o || !under(o)) return *s;
    size_t cap = 0;
    RSolid *n = mem_grow(m, NULL, &cap, 1, sizeof *n);
    *n = *o;
    if (o->is == SOLID_SCULPT) { cap = 0; n->sculpt = mem_grow(m, NULL, &cap, 1, sizeof *n->sculpt); *n->sculpt = *o->sculpt; n->sculpt->share = by; }
    if (o->is == SOLID_MIX) { n->mix.with = (RShapes){0}; for (size_t i = 0; i < o->mix.with.n; i++) PUSH(m, n->mix.with, recipe_shared(m, &o->mix.with.p[i], by)); }
    *(RShape *)(uintptr_t)under(n) = recipe_shared(m, under(o), by);
    return (RShape){.is = SHAPE_SOLID, .solid = n};
}
