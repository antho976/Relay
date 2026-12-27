// Which of the kinds it is. The C of src/world/mod.rs; what is asked of a shape alone is in c/recipe/shape.c.
#include "world/in.h"

Why world_grow(Mem *m, const RGrown *g, const WorldNeeds *needs, Mesh *out) {
    (void)needs;
    switch (g->what.is) {
        case GROWN_KIND_KIT: *out = kit_mesh(m, &g->what.kit, g->part, g->level); return NULL;
        default: return "not in C yet: world";
    }
}
