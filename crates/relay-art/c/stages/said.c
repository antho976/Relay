// See said.h.
#include "stages/said.h"

static const char *word(Mem *m, Text t) { struct { char *p; size_t n, cap; } b = {0}; for (size_t i = 0; i < t.n; i++) PUSH(m, b, t.p[i]); PUSH(m, b, 0); return b.p; }
static uint32_t slot(Mem *m, StagesSlots *mats, Text name) {
    for (size_t i = 0; i < mats->n; i++) if (recipe_is(name, mats->p[i])) return (uint32_t)i;
    PUSH(m, *mats, word(m, name));
    return (uint32_t)(mats->n - 1);
}
void stages_said(Mem *m, const RStage *s, const Mesh *whole, StagesSlots *mats, unsigned threads, StagesOf *of, StagesHow *how) {
    *of = (StagesOf){.whole = whole, .threads = threads};
    *how = (StagesHow){.step = s->step, .steps = s->steps, .seed = s->seed, .much = s->much, .rubble = s->rubble, .axis = s->axis, .slide = s->slide, .turn = s->turn};
    for (int i = 0; i < STAGES_KINDS; i++) if (recipe_is(s->kind, stages_words[i].name)) how->kind = (StagesKind)i;
    LIST(const char *, Names);
    Names parts = {0};
    for (size_t i = 0; i < s->mats.n; i++) {
        const Text mat = s->mats.p[i];
        uint32_t in = UINT32_MAX;
        bool is = false;
        for (size_t k = 0; k < s->inner.n; k++) if (recipe_alike(s->inner.p[k].a, mat)) in = slot(m, mats, s->inner.p[k].b);
        for (size_t k = 0; k < s->what.n; k++) is |= recipe_alike(s->what.p[k], mat);
        PUSH(m, parts, word(m, mat));
        PUSH(m, of->inner, in);
        PUSH(m, of->what, is);
    }
    of->more = UINT32_MAX;
    // What is of no part of it: the poles and boards round it.
    for (size_t k = 0; k < s->inner.n; k++) if (!s->inner.p[k].a.n) of->more = slot(m, mats, s->inner.p[k].b);
    of->parts = (StagesNames){parts.p, parts.n};
    of->mats = (StagesNames){mats->p, mats->n};
    Box3 b;
    if (s->at.is) how->at = s->at.v;
    else if (mesh_box(whole, &b)) {
        // Struck from the front, high and to one side; burnt from the top.
        const V3 e = sub(b.hi, b.lo);
        if (how->kind == STAGES_FIRE) how->at = d3((double)(b.lo.c[0] + e.c[0] * 0.6f), (double)(b.lo.c[1] + e.c[1] * 0.45f), (double)b.hi.c[2]);
        else how->at = d3((double)(b.lo.c[0] + e.c[0] * (s->seed % 2 ? 0.80f : 0.20f)), (double)b.lo.c[1], (double)(b.lo.c[2] + e.c[2] * 0.86f));
    }
}
static StagesWhy worked(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *bits, StagesMoves *moves) {
    const StagesWhy why = stages_bits(m, of, how, bits);
    if (why) return why;
    if ((how->kind == STAGES_DAMAGE || how->kind == STAGES_FIRE) && how->rubble > 0.) stages_dust(m, of, how, bits);
    if (how->kind == STAGES_BUILD && how->rubble > 0.) stages_site(m, of, how, bits);
    stages_falls(m, of, how, bits, moves);
    return NULL;
}
StagesWhy stages_worked(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *bits, StagesMoves *moves) {
    // What is cut or falls is dear, and the same for every step of it.
    const bool dear = how->kind == STAGES_DAMAGE || how->kind == STAGES_BUILD || how->kind == STAGES_FIRE;
    return dear ? stages_kept(m, of, how, bits, moves, worked) : worked(m, of, how, bits, moves);
}
