// The tears between an eye of a.eye() and its lids, laid once the lids have their shape (globe/wet.h).
#include "globe/wet.h"
#include "make/wetted.h"
#include "stuff/orb.h"
#include <float.h>

LIST(const Mesh *, Rounds);
void make_wetted(Mem *m, const RAssetRecipe *a, const Mesh **parts, size_t n) {
    for (size_t i = 0; a->eyes.n && i < n && i < a->parts.n; i++) {
        const Mesh *skin = parts[i];
        const REyes *of = NULL;
        size_t which = 0;
        float best = FLT_MAX;
        if (!skin || !skin->at.n) continue;
        // Which of them this skin is over: the nearest.
        for (size_t k = 0; k < a->eyes.n; k++) for (size_t j = 0; recipe_alike(a->eyes.p[k].clear, a->parts.p[i].mat) && j < a->eyes.p[k].of.stands.n; j++) {
            const float d = len(sub(skin->at.p[0], narrow(a->eyes.p[k].of.stands.p[j].at)));
            if (d < best) { best = d; of = &a->eyes.p[k]; which = j; }
        }
        if (!of || !of->wet) continue;
        Rounds round = {0};
        for (size_t k = 0; k < n && k < a->parts.n; k++) if (parts[k] && !recipe_eyed(a, a->parts.p[k].mat)) PUSH(m, round, parts[k]);
        const RGlobeStand *s = &of->of.stands.p[which];
        const GlobeStand at = {narrow(s->at), {narrow(s->x), narrow(s->y), narrow(s->z)}};
        const GlobeEye e = stuff_globe(&of->of);
        Mesh wet = mesh_copy(m, skin);
        size_t cap = 0;
        if (round.n && globe_wet(m, &e, &at, 1, round.p, round.n, &wet)) { Mesh *o = mem_grow(m, NULL, &cap, 1, sizeof *o); *o = wet; parts[i] = o; }
    }
}
