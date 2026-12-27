// Whole figures: c/fig is asked for each a recipe has, with the parts and shapes that are made as an asset's are. src/engine.rs, `figures`.
#include "make/in.h"
#include "fig/ask.h"
#include "make/figure.h"

const struct HeadLore *skull_lore(Mem *m, unsigned threads);     // human/skull.h, whose names and all.h's do not go together
typedef struct { MakeNeeds *needs; const struct HeadLore *lore; Mem *m; } Ask;

static const struct HeadLore *lore(void *of) { Ask *a = of; if (!a->lore) a->lore = skull_lore(a->m, a->needs->tool->threads); return a->lore; }
static bool shape(void *of, Mem *m, const RShape *s, Mesh *out, const char **why) {
    const Ask *a = of; Shape is = make_shape(m, s, &a->needs->tool->kit); Why bad = shape_mesh(m, &is, &a->needs->by, out);
    if (bad) *why = make_say(m, "%s", bad);
    return !bad;
}
static bool part(void *of, Mem *m, const RPart *p, const char *asset, uint32_t index, uint32_t slot, uint32_t inner, Mesh *out, const char **why) {
    Placing at = {.xf = p->xf, .grain = p->grain, .box_uv = p->uv == UV_BOX, .uvscale = p->uvscale, .wear_all = p->wear_all, .offset = p->offset};
    if (!shape(of, m, &p->shape, out, why)) return false;
    solid_placed(m, out, &at, asset, index, slot, inner);
    return true;
}
bool make_figures(MakeNeeds *needs, Mem *m, Mem *own, const CallStore *said, const MakeAsk *ask, MakeFiles *out, MakeNotes *notes, MakeWrong *wrong) {
    Ask a = {.needs = needs, .lore = said->lore, .m = own};
    const FigAsk with = {.of = &a, .threads = needs->tool->threads, .run = said->run, .lore = lore, .part = part, .shape = shape, .hollows = needs->tool->hollows, .stuffs = &make_stuffs};
    for (size_t i = 0; i < said->recipe.figures.n; i++) {
        const RFigureRecipe *r = &said->recipe.figures.p[i]; FigFiles files = {0}; FigNotes told = {0}; RSpan at = {0}; const char *why = NULL, *name = make_word(m, r->name); bool is = !ask->many; Mem one;
        for (size_t k = 0; k < ask->many; k++) is |= !strcmp(ask->only[k], name);
        if (!is) continue;
        mem_open(&one);
        bool ok = fig_files(&one, r, &with, &files, &told, &at, &why);
        if (!ok) *wrong = (MakeWrong){at.line, at.col, make_say(m, "%s", why), NULL};
        for (size_t k = 0; ok && k < files.n; k++) { Bytes b = {0}; SIZED(m, b, files.p[k].b.n); copy(b.p, files.p[k].b.p, b.n); PUSH(m, *out, ((MakeFile){make_say(m, "%s", files.p[k].name), b})); }
        for (size_t k = 0; ok && k < told.n; k++) PUSH(m, *notes, make_say(m, "%s: %s", name, told.p[k]));
        mem_close(&one);
        if (!ok) return false;
    }
    return true;
}
