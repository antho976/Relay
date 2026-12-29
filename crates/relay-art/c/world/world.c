// Which of the kinds it is. The C of src/world/mod.rs; what is asked of a shape alone is in c/recipe/shape.c.
#include <stdarg.h>
#include <stdio.h>
#include "cave/cave.h"
#include "road/road.h"
#include "world/built.h"
#include "world/course.h"
#include "world/props.h"
#include "world/tree.h"

Why wild_why(Mem *m, const char *how, ...) {
    va_list a, b;
    va_start(a, how);
    va_copy(b, a);
    int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    if (n < 0) give_up("words that cannot be written");
    size_t cap = 0;
    char *out = mem_grow(m, NULL, &cap, (size_t)n + 1, 1);
    vsnprintf(out, (size_t)n + 1, how, b);
    va_end(b);
    return out;
}

Why wild_grow(Mem *m, const RGrown *g, const WorldNeeds *needs, Mesh *out) {
    Why why = NULL;
    switch (g->what.is) {
        case GROWN_KIND_ROCK: return rock_mesh(m, &g->what.rock, needs->threads, out);
        case GROWN_KIND_MASSIF: return massif_mesh(m, &g->what.massif, g->level, needs->threads, out);
        case GROWN_KIND_LAND: return land_mesh(m, &g->what.land, g->level, needs, out);
        case GROWN_KIND_WATER: return waters_mesh(m, g->what.water, g->part, g->level, needs, out);
        case GROWN_KIND_ROAD: return road_mesh(m, g->what.road, g->part, g->level, needs, out);
        case GROWN_KIND_GOTHIC: *out = gothic_mesh(m, &g->what.gothic, g->part, g->level); return NULL;
        case GROWN_KIND_PAVING: *out = paving_mesh(m, &g->what.paving, g->part, g->level); return NULL;
        case GROWN_KIND_CASTLE: return castle_mesh(m, g->what.castle, g->part, g->level, needs, out);
        case GROWN_KIND_RUIN: return ruin_mesh(m, &g->what.ruin, g->part, g->level, needs, out);
        case GROWN_KIND_HOUSE: *out = house_mesh(m, &g->what.house, g->part, g->level); return NULL;
        case GROWN_KIND_TREE: *out = grove_mesh(m, &g->what.tree, g->part, g->level, &why); return why;
        case GROWN_KIND_PLANT: *out = plant_mesh(m, &g->what.plant, g->part, g->level, needs, &why); return why;
        case GROWN_KIND_KIT: *out = kit_mesh(m, &g->what.kit, g->part, g->level); return NULL;
        case GROWN_KIND_PROP: *out = wares_mesh(m, &g->what.prop, g->part, g->level); return NULL;
        case GROWN_KIND_CAVE: return cavern_mesh(m, g->what.cave, g->part, g->level, needs, out);
        case GROWN_KIND_CRYPT: *out = crypt_mesh(m, &g->what.crypt, g->part, g->level); return NULL;
        default: return "not in C yet: world";                 // a room's piece, which room_grow makes before it asks here
    }
}
