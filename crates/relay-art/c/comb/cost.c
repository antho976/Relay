// See cost.h.
#include "make/in.h"
#include "comb/cost.h"

static CombWay way_of(MakeNeeds *n, const RCombed *c, const char *how, uint8_t level) {
    CombWay o = {0};
    Mem own;
    mem_open(&own);
    RCombed as = *c;
    if (how) as.how = (RTextOpt){true, recipe_words(how)};
    Mesh made;
    Why why = comb_made(n, &own, &as, level, &n->by, &made, &o.of);
    if (why) o.why = make_say(&n->mem, "%s", why);
    else o.tris = faces_of(&made);
    o.how = o.of.how;
    mem_close(&own);
    return o;
}
static void told(Mem *m, MakeNeeds *n, const RShape *s, Text mat, CombTolds *out) {
    const RCombed *c = recipe_combed(s);
    if (!c) return;
    CombTold o = {.mat = make_word(m, mat), .is = c, .alone = c->into.n > 0};
    o.as = way_of(n, c, NULL, 0);
    for (int k = 0; k < COMB_HOWS && !o.alone; k++) o.ways[k] = !o.as.why && o.as.how == (CombHow)k ? o.as : way_of(n, c, comb_hows[k], 0);
    for (int k = 0; k < 3; k++) o.far[k] = way_of(n, c, NULL, (uint8_t)(k + 1));
    // The words of what is refused lie in what goes with `n`.
    if (o.as.why) o.as.why = make_say(m, "%s", o.as.why);
    for (int k = 0; k < COMB_HOWS; k++) if (o.ways[k].why) o.ways[k].why = make_say(m, "%s", o.ways[k].why);
    for (int k = 0; k < 3; k++) if (o.far[k].why) o.far[k].why = make_say(m, "%s", o.far[k].why);
    PUSH(m, *out, o);
}
Why comb_costs(Mem *m, MakeTool *t, const char *root, const RRecipe *r, const CallStore *said, const char *name, CombTolds *out) {
    MakeNeeds n;
    RSpan at = {0};
    *out = (CombTolds){0};
    make_needs(&n, t, t->threads);
    Why why = make_files(t, &n.mem, root, &r->files, &n.files, &at);
    if (!why) {
        make_cloths(&n, said);
        for (size_t i = 0; i < r->assets.n; i++) {
            const RAssetRecipe *a = &r->assets.p[i];
            for (size_t k = 0; recipe_is(a->name, name) && k < a->parts.n; k++) told(m, &n, &a->parts.p[k].shape, a->parts.p[k].mat, out);
        }
        for (size_t i = 0; i < r->figures.n; i++) {
            const RFigureRecipe *f = &r->figures.p[i];
            for (size_t k = 0; recipe_is(f->name, name) && k < f->parts.n; k++) told(m, &n, &f->parts.p[k].part.shape, f->parts.p[k].part.mat, out);
        }
    } else why = make_say(m, "%s", why);
    make_needs_done(&n);
    return why;
}
