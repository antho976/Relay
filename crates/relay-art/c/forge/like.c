// src/forge/mod.rs in C, the end of it: what a shape of a recipe is of what is forged, and what its stuff is like when nobody says.
#include "forge/in.h"
#include "forge/sheet.h"

const RForged *forge_of(const RShape *s) {
    while (s->is == SHAPE_SOLID) {
        const RSolid *b = s->solid;
        if (b->is == SOLID_MODEL) return b->model->is == OP_FORGED ? &b->model->forged : NULL;
        if (b->is != SOLID_MOVED) return NULL;
        s = &b->moved.of;
    }
    return NULL;
}
const RTie *forge_tie(const RShape *s) {
    while (s->is == SHAPE_SOLID) {
        const RSolid *b = s->solid;
        if (b->is == SOLID_MODEL) return b->model->is == OP_TIED ? &b->model->tied : NULL;
        if (b->is != SOLID_MOVED) return NULL;
        s = &b->moved.of;
    }
    return NULL;
}
bool forge_strapped(const RShape *s) {
    const RForged *f = forge_of(s); const RTie *t = forge_tie(s);
    return (f && (f->what.is == FORGED_THING_STRAP || f->what.is == FORGED_THING_WORKS || f->what.is == FORGED_THING_CARVING)) || (f && (f->what.is == FORGED_THING_BELAY || f->what.is == FORGED_THING_ROLLED || f->what.is == FORGED_THING_LATCH)) || (t && t->what.is != LINE_WIRE);
}

static const char *of_arm(size_t part) {
    // By the order of arm.c's stuffs.
    static const char *const ARM[] = {"steel", "steel", "steel", "iron", "wood", "leather", "brass", "brass", "linen", "linen", "feather", "bakelite", "gem", "linen", "wood", "leather", "wood", "wood"};
    return part < COUNT(ARM) ? ARM[part] : NULL;
}
static const char *of_name(const char *n) {
    static const char *const AS[][2] = {{"Blade", "steel"}, {"Steel", "steel"}, {"Iron", "iron"}, {"Brass", "brass"}, {"Wire", "brass"}, {"Thread", "linen"}, {"Wick", "linen"}, {"Flame", "lamp"}, {"Felt", "wool"}, {"Bright", "chrome"}, {"Case", "bakelite"},
        {"Knob", "bakelite"}, {"Face", "enamel"}, {"White", "enamel"}, {"Ink", "ink"}, {"Needle", "ink"}, {"Glass", "glass"}, {"Wood", "wood"}, {"Metal", "bronze"}, {"Webbing", "webbing"}, {"Plastic", "plastic"}, {"Cord", "cord"}, {"Cloth", "linen"}, {"Tape", "canvas"}, {"Roll", "wool"}, {"Gem", "gem"}, {"Bead", "lacquer"}, {"Feather", "feather"}};
    for (size_t i = 0; i < COUNT(AS); i++) if (like(AS[i][0], n)) return AS[i][1];
    return "leather";
}
const char *forge_like(Mem *m, const RShape *s, ForgeRobotLike *robot) {
    if (s->is == SHAPE_SOLID && s->solid->is == SOLID_MODEL && s->solid->model->is == OP_SADDLE) {
        static const char *const AS[9] = {"leather", "wool", "wool", "leather", "brass", "linen", "wood", "canvas", "leather"};
        return s->solid->model->saddle->part < 9 ? AS[s->solid->model->saddle->part] : NULL;
    }
    // A hat's part is what it is wherever `with` goes; one that was moved is not asked.
    while (s->is == SHAPE_SOLID && s->solid->is == SOLID_MODEL && s->solid->model->is == OP_HAT) {
        const RHat *h = s->solid->model->hat;
        if (!h->with.is) return h->part == 3 ? "gem" : NULL;
        s = &h->with.v.a;
    }
    const RForged *f = forge_of(s);
    if (!f) {
        const RTie *t = forge_tie(s);
        if (!t) return NULL;
        const char *all[4]; tie_names(&t->what, all);
        return t->part < COUNT(all) && all[t->part] ? of_name(all[t->part]) : NULL;
    }
    if (f->what.is == FORGED_THING_GUN) { Gun g = gun_said(m, f->what.gun); return f->part < COUNT(GUN_MATS) ? gun_like(&g, GUN_MATS[f->part]) : NULL; }
    if (f->what.is == FORGED_THING_ARM) return of_arm(f->part);
    if (f->what.is == FORGED_THING_ROBOT) return robot ? robot(f->what.robot) : NULL;
    ForgeMats all = forge_mats(m, &f->what);
    for (size_t i = 0; i < all.n; i++) if (all.p[i].part == f->part) return of_name(all.p[i].name);
    return NULL;
}

// ---- light.rs, what of it asks a shape
bool spare_is(const RShape *s) { const RForged *f = forge_of(s); return (f && f->what.is != FORGED_THING_GUN && f->what.is != FORGED_THING_ROBOT && f->what.is != FORGED_THING_INSECT) || forge_tie(s); }
static bool either(const char *a, const char *b, const char *c) { return a && (like(a, b) || like(a, c)); }
float spare_hair(Mem *m, const RShape *s, ForgeRobotLike *robot) { return either(forge_like(m, s, robot), "ink", "enamel") ? LIGHT_OFF * 0.25f : LIGHT_OFF; }
bool spare_thins(Mem *m, const RShape *s, ForgeRobotLike *robot) { return spare_is(s) && !either(forge_like(m, s, robot), "glass", "gem"); }
bool spare_lies(Mem *m, const RShape *s, ForgeRobotLike *robot) { return spare_thins(m, s, robot) && !either(forge_like(m, s, robot), "ink", "enamel"); }
bool spare_wanted(const RFigureRecipe *r) { return r->texture && !(r->done && r->done->full); }
