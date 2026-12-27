// src/physics/bake.rs in C.
#include "physics/work.h"

static bool before(const Struck *a, const Struck *b, bool by_push) {
    int64_t x = drank(by_push ? b->push : a->t), y = drank(by_push ? a->push : b->t);
    if (x != y) return x < y;
    return by_push ? drank(a->t) < drank(b->t) : drank(b->push) < drank(a->push);
}
static Strucks ordered(Mem *m, Strucks all, bool by_push) {
    Strucks one = {0}, two = {0};
    SIZED(m, one, all.n); SIZED(m, two, all.n);
    copy(one.p, all.p, all.n * sizeof *all.p);
    for (size_t run = 1; run < all.n; run *= 2) {
        for (size_t from = 0; from < all.n; from += run * 2) {
            size_t mid = from + run < all.n ? from + run : all.n, to = mid + run < all.n ? mid + run : all.n, i = from, j = mid;
            for (size_t k = from; k < to; k++) two.p[k] = i < mid && (j >= to || !before(&one.p[j], &one.p[i], by_push)) ? one.p[i++] : one.p[j++];
        }
        Strucks c = one; one = two; two = c;
    }
    return one;
}
Strucks phys_loudest(Mem *m, Strucks all) {
    all = ordered(m, all, true);
    double low = (all.n ? all.p[0].push : 0.) * 0.02; Strucks out = {0};
    for (size_t i = 0; i < all.n; i++) {
        const Struck *h = &all.p[i]; bool had = false;
        if (h->push < low || out.n >= 120) break;
        for (size_t k = 0; k < out.n && !had; k++) { const Struck *o = &out.p[k]; had = fabs(o->t - h->t) < 0.07 && ((!strcmp(o->bone, h->bone) && !strcmp(o->on, h->on)) || dlen(dsub(o->at, h->at)) < 0.35); }
        if (!had) PUSH(m, out, *h);
    }
    return ordered(m, out, false);
}
const Struck *phys_hardest(const Strucks *all) {
    const Struck *best = NULL;
    // `max_by` keeps the last of equals.
    for (size_t i = 0; i < all->n; i++) { const Struck *h = &all->p[i]; if (!best || !before(best, h, true)) best = h; }
    return best;
}
