// a.texture(..) as what paints has it.
#include "make/in.h"

Sheet make_sheet(Mem *m, const RTexture *t, const StuffKit *kit) {
    Sheet o = {.over = stuff_coats(m, &t->over, kit), .size = t->size, .margin = t->margin, .is_auto = t->auto_, .quick = t->quick.is ? t->quick.v : 0, .shown = t->shown.is ? t->shown.v : 0, .rough = t->rough,
        .cage = t->cage.is ? t->cage.v : 0., .keep = t->keep, .grain = t->grain, .green = t->green == RGREEN_GODOT ? GREEN_GODOT : GREEN_UNREAL, .out = (OutTo)t->out, .lightmap = t->lightmap};
    for (size_t i = 0; i < t->mats.n; i++) { Mat one = {make_word(m, t->mats.p[i].a), stuff_coats(m, &t->mats.p[i].b.layers, kit)}; PUSH(m, o.mats, one); }
    for (size_t i = 0; i < t->dense.n; i++) { Dense one = {make_word(m, t->dense.p[i].a), t->dense.p[i].b}; PUSH(m, o.dense, one); }
    for (size_t i = 0; i < t->alike.n; i++) PUSH(m, o.alike, make_word(m, t->alike.p[i]));
    for (size_t i = 0; i < t->sets.n; i++) {
        const RTexSet *s = &t->sets.p[i];
        SheetSet one = {.name = make_word(m, s->name), .size = s->size, .margin = s->margin};
        for (size_t k = 0; k < s->mats.n; k++) PUSH(m, one.mats, make_word(m, s->mats.p[k]));
        PUSH(m, o.sets, one);
    }
    return o;
}
