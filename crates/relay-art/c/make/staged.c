// A state of a whole asset (a.stages(), c/stages), made of the whole one as it was finished and painted.
#include "make/in.h"
#include "stages/said.h"

static bool shares(const RStage *s) {
    if (!s) return false;
    for (int i = 0; i < STAGES_KINDS; i++) if (recipe_is(s->kind, stages_words[i].name)) return !(s->step && s->step <= 4 && stages_words[i].own[s->step - 1]);
    return true;
}
Text make_dressed_as(const RAssetRecipe *a) { return shares(a->stage) ? a->stage->of : a->name; }
Why make_staged(Mem *m, const RAssetRecipe *a, const Mesh *whole, Words *mats, unsigned threads, double *sharp, Mesh *out) {
    Mem own;
    mem_open(&own);
    StagesSlots slots = {0};
    for (size_t i = 0; i < mats->n; i++) PUSH(m, slots, mats->p[i]);
    StagesOf of;
    StagesHow how;
    stages_said(m, a->stage, whole, &slots, threads, &of, &how);
    *mats = (Words){0};
    for (size_t i = 0; i < slots.n; i++) PUSH(m, *mats, slots.p[i]);
    StagesBits bits;
    StagesMoves moves;
    const Why why = stages_worked(&own, &of, &how, &bits, &moves);
    if (!why) *out = stages_seen(m, &of, &how, &bits, &moves);
    // Sheet that is bent shows its creases.
    if (!why && how.kind == STAGES_DAMAGE && faces_of(&SPOT(bits.metal, how.step))) *sharp = least(*sharp, 24.);
    // A state costs a game no more than it can bear: what was within the budget is so in all of them.
    enum { BUDGET = 112000, OWN = 24000 };
    const size_t had = faces_of(whole), some = had + had / 2 + OWN, most_ = had > BUDGET ? had + had / 10 : some < BUDGET ? some : BUDGET;
    Mesh less;
    if (!why && faces_of(out) > most_ && !solid_fewer(m, out, most_, 0.f, &less)) *out = less;
    mem_close(&own);
    return why;
}
