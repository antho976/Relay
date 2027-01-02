// What is left of src/tex/words.rs: how a cloth falls, by any word for it; and `lighter` and `plainer` of src/tex/mod.rs.
#include <stdio.h>
#include "mats/ready.h"

const MatsFabric mats_fabrics[MATS_FABRICS] = {
    {"cotton", {0.18, 3000., 60., 1.5e-5, 1.2}, 0.0016, 7e-6, 0.},
    {"linen", {0.24, 4000., 90., 4e-5, 1.2}, 0.002, 1.9e-5, 5.},
    {"wool", {0.38, 1500., 60., 9e-5, 1.2}, 0.0045, 2.5e-5, 18.},
    {"silk", {0.08, 2500., 25., 2.5e-6, 1.8}, 0.0008, 1.7e-6, 0.},
    {"satin", {0.17, 3500., 45., 6e-6, 1.3}, 0.0012, 4e-6, 0.},
    {"denim", {0.42, 6000., 250., 1.6e-4, 1.}, 0.0024, 7e-5, 0.},
    {"canvas", {0.5, 8000., 400., 4e-4, 1.}, 0.0026, 1.8e-4, 0.},
    {"twill", {0.3, 5000., 150., 6e-5, 1.1}, 0.002, 2.4e-5, 0.},
    {"knit", {0.34, 500., 30., 3e-5, 1.2}, 0.004, 1.1e-5, 0.},
    {"velvet", {0.36, 3000., 70., 3.5e-5, 1.1}, 0.003, 1.7e-5, 0.},
    {"felt", {0.45, 3000., 300., 3e-4, 1.}, 0.004, 7.8e-5, 18.},
    {"gauze", {0.05, 1800., 15., 1.5e-6, 2.4}, 0.0006, 1.5e-6, 0.},
    {"suede", {0.6, 5000., 500., 4.5e-4, 0.8}, 0.002, 8e-5, 11.},
    {"leather", {0.85, 7000., 900., 1.1e-3, 0.8}, 0.003, 1.8e-4, 11.},
    {"chiffon", {0.04, 1500., 8., 6e-7, 2.6}, 0.0004, 6e-7, 0.},
    {"taffeta", {0.1, 4000., 90., 3.5e-5, 1.6}, 0.0008, 1e-5, 0.},
    {"jersey", {0.16, 350., 25., 6e-6, 1.3}, 0.0014, 2.7e-6, 0.},
    {"tweed", {0.45, 1800., 90., 1.3e-4, 1.1}, 0.004, 4.7e-5, 18.},
    {"burlap", {0.35, 6000., 60., 2.2e-4, 1.2}, 0.003, 7.5e-5, 0.},
    // Rings, not threads: it has no stiffness of its own and all its weight.
    {"mail", {9., 40000., 60., 1e-6, 0.1}, 0.004, 1e-6, 0.},
    // No thread runs in them, so they give alike every way; rubber gives far, foam is light for how thick it is.
    {"latex", {0.4, 260., 90., 8e-6, 0.9}, 0.0008, 8e-6, 0.},
    {"vinyl", {0.36, 3500., 700., 9e-5, 0.8}, 0.0014, 6e-5, 0.},
    {"neoprene", {0.55, 700., 260., 5e-4, 0.7}, 0.0045, 5e-4, 0.},
};
static const MatsFabric *known(Text low) {
    for (int i = 0; i < MATS_FABRICS; i++) if (recipe_is(low, mats_fabrics[i].name)) return &mats_fabrics[i];
    return NULL;
}
const MatsFabric *mats_fabric(Mem *m, Text name) {
    static const char *const OTHER[][2] = {{"cloth", "cotton"}, {"plain", "cotton"}, {"fabric", "cotton"}, {"hide", "leather"}, {"fur", "leather"}, {"lace", "gauze"}, {"veil", "gauze"}, {"hemp", "canvas"}, {"chainmail", "mail"}, {"chain mail", "mail"}, {"chain", "mail"}, {"sackcloth", "burlap"}, {"hessian", "burlap"}, {"sack", "burlap"}, {"corduroy", "twill"}, {"flannel", "wool"}, {"tulle", "gauze"}, {"organza", "taffeta"}, {"brocade", "taffeta"}, {"muslin", "cotton"}, {"spandex", "jersey"}, {"lycra", "jersey"}, {"nylon", "taffeta"}, {"polyester", "satin"}, {"rubber", "latex"}, {"pvc", "vinyl"}, {"patent", "vinyl"}, {"wetsuit", "neoprene"}};
    Text low = mats_low(m, name);
    const MatsFabric *f = known(low);
    for (size_t i = 0; !f && i < sizeof OTHER / sizeof *OTHER; i++) if (recipe_is(low, OTHER[i][0])) f = known(recipe_words(OTHER[i][1]));
    return f;
}
Text mats_no_fabric(Star *s, Mem *m, Text name, const char *what) {
    const char *names[MATS_FABRICS];
    for (int i = 0; i < MATS_FABRICS; i++) names[i] = mats_fabrics[i].name;
    MatsLook l = mats_usual();
    RLayers any = {0};
    Bytes to = {0};
    bool paint = mats_paint(m, name, &l, &any);
    const char *near = paint ? NULL : star_nearest(s, name, names, MATS_FABRICS);
    #define PUT(words) bytes_put(m, &to, words, strlen(words))
    PUT(what);
    if (!paint) PUT("no fabric named ");
    Text said = recipe_debug(m, recipe_way_Text(), &name);
    bytes_put(m, &to, said.p, said.n);
    if (near) { PUT("; did you mean "); PUT(near); PUT("?"); }
    else {
        PUT(paint ? " is no cloth; there is " : "; there is ");
        for (int i = 0; i < MATS_FABRICS; i++) { if (i) PUT(", "); PUT(names[i]); }
        PUT(", each made otherwise with stiff= heavy= stretch= t=");
    }
    #undef PUT
    return (Text){(const char *)to.p, to.n};
}

RShape mats_plainer(Mem *m, const RShape *s) {
    RShape o = *s;
    if (s->is == SHAPE_BOX) { o.box.bev = 0.; o.box.seg = 1; }
    if (s->is == SHAPE_SHEET) o.sheet.bev = 0.;
    if (s->is != SHAPE_SOLID) return o;
    RSolid x = *s->solid;
    switch (x.is) {
        case SOLID_BEVEL: return mats_plainer(m, &x.bevel.of);
        case SOLID_ROUGH: return mats_plainer(m, &x.rough.of);
        case SOLID_DENSE: return mats_plainer(m, &x.dense.of);
        case SOLID_MOVED: x.moved.of = mats_plainer(m, &s->solid->moved.of); break;
        case SOLID_MIX:
            x.mix.of = mats_plainer(m, &s->solid->mix.of);
            x.mix.with = (RShapes){0};
            for (size_t i = 0; i < s->solid->mix.with.n; i++) { RShape one = mats_plainer(m, &s->solid->mix.with.p[i]); PUSH(m, x.mix.with, one); }
            break;
        case SOLID_WARP: {
            // What bends has to stay dense.
            const RShape *of = &s->solid->warp.of;
            if (of->is != SHAPE_SOLID || of->solid->is != SOLID_DENSE) x.warp.of = mats_plainer(m, of);
            break;
        }
        default: return o;
    }
    o.solid = made_copy(m, &x, 1, sizeof x);
    return o;
}
void mats_lighter(Mem *m, const RAssetRecipe *a, RAssetRecipe *out) {
    RAssetRecipe o = *a;
    o.parts.p = made_copy(m, a->parts.p, a->parts.n, sizeof *a->parts.p);
    o.parts.cap = a->parts.n;
    for (size_t i = 0; i < o.parts.n; i++) o.parts.p[i].shape = mats_plainer(m, &a->parts.p[i].shape);
    *out = o;
}
