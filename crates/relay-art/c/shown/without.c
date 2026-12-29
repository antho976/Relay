// A figure with something of what it wears left off, for a picture: its paint, its pose and its seams are those it has with all of it on, so that
// one picture lies on another to the pixel (a paper doll).
#include "shown/rig.h"
#include "shown/shown.h"
#include "fig/fig.h"

#define NEW(m, T, ...) ({ size_t cap_ = 0; T *new_ = mem_grow(m, NULL, &cap_, 1, sizeof(T)); *new_ = (T)__VA_ARGS__; new_; })
#define SAME_OF(m, list) ({ __auto_type c_ = (list); __typeof__(c_) o_ = {0}; SIZED(m, o_, c_.n); copy(o_.p, c_.p, c_.n * sizeof *c_.p); o_; })

/// The recipe with `name`'s skin whole under all it wears; what is made to be worn cuts it away otherwise.
const RRecipe *shown_whole(Mem *m, const RRecipe *r, const char *name) {
    RRecipe *o = NEW(m, RRecipe, *r);
    o->figures = (RFigureRecipes){0};
    for (size_t i = 0; i < r->figures.n; i++) {
        RFigureRecipe f = r->figures.p[i];
        if (f.name.n == strlen(name) && !memcmp(f.name.p, name, f.name.n)) {
            #define WHOLE(l) f.l = SAME_OF(m, f.l); for (size_t q = 0; q < f.l.n; q++) f.l.p[q].hide = false
            WHOLE(parts);
            WHOLE(clothes);
            WHOLE(plates);
            WHOLE(shoes);
            WHOLE(gloves);
            #undef WHOLE
        }
        PUSH(m, o->figures, f);
    }
    return o;
}
static const Ids *layer(const Mesh *a, const char *name) { const Layer *l = mesh_layer(a, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
/// Its name, or a glove's as gloves(..) has it: a figure calls "fitted" fitted_glove_l, "mitten" mitten_l (glove/make.c).
static bool alike(const char *is, const char *name) {
    const char *glove = strstr(is, "_glove");
    const size_t n = glove ? (size_t)(glove - is) : 0;
    return !strcmp(is, name) || (glove && !strncmp(is, name, n) && !strcmp(glove + strlen("_glove"), name + n));
}
/// Which faces are of something so called: a part that was put on it, or a material by its name in the recipe or in the file.
static bool called(const Figure *f, const char *name, Flags *off) {
    const struct { const Words *names; const Ids *of; } ALL[] = {{&f->parts, layer(&f->mesh, "part")}, {&f->named, layer(&f->mesh, "named")}, {&f->mats, layer(&f->mesh, "mat")}};
    bool any = false;
    for (size_t k = 0; k < 3; k++) for (size_t i = 0; ALL[k].of && i < ALL[k].names->n; i++) {
        if (!alike(ALL[k].names->p[i], name)) continue;
        for (size_t t = 0; t < off->n && t < ALL[k].of->n; t++) if (ALL[k].of->p[t] == i) off->p[t] = any = true;
    }
    return any;
}
const Figure *shown_without(Mem *m, const Figure *f, const Notes *names, const char **why) {
    Figure *o = NEW(m, Figure, *f);
    Flags off = {0};
    SIZED(m, off, f->mesh.corners.n / 3);
    FILL(off, false);
    for (size_t i = 0; i < names->n; i++) {
        if (called(f, names->p[i], &off)) continue;
        const char *all = "nothing";
        for (int k = 0; k < 2; k++) {
            const Words *w = k ? &f->named : &f->parts;
            for (size_t q = 0; q < w->n; q++) {
                bool had = !*w->p[q];
                for (size_t z = 0; z < q && !had; z++) had = !strcmp(w->p[z], w->p[q]);
                for (size_t z = 0; k && z < f->parts.n && !had; z++) had = !strcmp(f->parts.p[z], w->p[q]);
                if (!had) all = strcmp(all, "nothing") ? rig_words(m, "%s, %s", all, w->p[q]) : w->p[q];
            }
        }
        *why = rig_words(m, "`without`: %s has nothing on that is called %s; there is %s", f->name, names->p[i], all);
        return NULL;
    }
    // A face shut to a line is not seen, and all that counts points and faces still finds its own. Every point stays one of some face's, for how far
    // all of them reach is where the camera stands: two pictures of one figure are to be the same place to the last bit.
    o->mesh.corners = SAME_OF(m, o->mesh.corners);
    Flags met = {0};
    SIZED(m, met, f->mesh.at.n);
    FILL(met, false);
    for (size_t t = 0; t < off.n; t++) {
        if (!off.p[t]) continue;
        const uint32_t v[3] = {AT(f->mesh.corners, t * 3), AT(f->mesh.corners, t * 3 + 1), AT(f->mesh.corners, t * 3 + 2)};
        const uint32_t out = AT(met, v[0]) ? 0 : AT(met, v[1]) ? 1 : 2;             // the one that others have already
        const uint32_t a = v[(out + 1) % 3], b = v[(out + 2) % 3];
        AT(o->mesh.corners, t * 3) = a;
        AT(o->mesh.corners, t * 3 + 1) = AT(o->mesh.corners, t * 3 + 2) = b;
        AT(met, a) = AT(met, b) = true;
    }
    return o;
}
