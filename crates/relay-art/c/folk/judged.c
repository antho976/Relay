// What an export would refuse of somebody of a crowd, by the very eyes of the export (service/figure.c).
#include "judge/judge.h"
#include "over/over.h"
#include "folk/deal.h"

size_t folk_refused(Mem *m, const Figure *f, unsigned threads) {
    size_t n = 0; RigFindingsList moving = {0}; const RigFindings all[2] = {broken_all(m, f, &moving, threads), judge_figure(m, f, (RigFindings){0}, threads)};
    for (int k = 0; k < 2; k++) for (size_t i = 0; i < all[k].n; i++) n += all[k].p[i].error;
    for (size_t c = 0; c < f->clips.n; c++) {
        const RigFindings own = judge_clip(m, f, &f->clips.p[c], (NearAsk){0}, threads).findings, *is[2] = {&own, &AT(moving, c)};
        for (int k = 0; k < 2; k++) for (size_t i = 0; i < is[k]->n; i++) n += is[k]->p[i].error;
    }
    return n;
}
