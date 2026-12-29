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
/// Which faces are of something so called: a part that was put on it, or a material by its name in the recipe or in the file.
static bool called(const Figure *f, const char *name, Flags *off) {
    const struct { const Words *names; const Ids *of; } ALL[] = {{&f->parts, layer(&f->mesh, "part")}, {&f->named, layer(&f->mesh, "named")}, {&f->mats, layer(&f->mesh, "mat")}};
    bool any = false;
    for (size_t k = 0; k < 3; k++) for (size_t i = 0; ALL[k].of && i < ALL[k].names->n; i++) {
        if (strcmp(ALL[k].names->p[i], name)) continue;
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
    // A face shut to a point is not seen, and all that counts points and faces still finds its own.
    o->mesh.corners = SAME_OF(m, o->mesh.corners);
    for (size_t t = 0; t < off.n; t++) if (off.p[t]) AT(o->mesh.corners, t * 3 + 1) = AT(o->mesh.corners, t * 3 + 2) = AT(o->mesh.corners, t * 3);
    return o;
}
