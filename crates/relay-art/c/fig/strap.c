// A strap down the middle of a cloth, made of what weapons are bound with: apart, as c/forge's words and those of clothes do not go together.
#include "forge/in.h"
#include "fig/strap.h"

Mesh fig_strapped(Mem *m, const FigStrap *lines, size_t many, float wide, float thick, bool buckled, bool sewn, unsigned part, unsigned threads) {
    Loft all[3];
    for (int i = 0; i < 3; i++) all[i] = loft_new(m);
    for (size_t i = 0; i < many; i++) {
        const Strap s = {.line = lines[i].line, .up = lines[i].up, .wide = wide, .thick = thick, .has_buckle = buckled, .buckle = lines[i].buckle, .rivets = !lines[i].closed, .sewn = sewn};
        join_strap(&s, &all[0], &all[1], &all[2]);
    }
    return loft_none(&all[part % 3]) ? (Mesh){0} : loft_mesh(&all[part % 3], threads);
}
