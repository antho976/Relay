// Forged things on a painted figure, light and whole: src/rig/make.rs in C.
#include "fig/spare.h"
#include "fig/say.h"
#include "forge/forge.h"
#include "forge/sheet.h"

bool fig_spares(const RFigureRecipe *r) { return spare_wanted(r); }
void fig_spare_part(Mem *m, const RShape *s, uint32_t k, Mesh *made, FigWholes *whole) {
    if (!spare_is(s)) return;
    const Mesh light = spare_fewer(m, made, LIGHT_OFF);
    PUSH(m, *whole, ((FigWhole){k, *made}));
    *made = light;
}
static Mesh kept(Mem *m, const Mesh *of, Flags gone, bool those) {
    Flags keep = {0};
    for (size_t t = 0; t < gone.n; t++) PUSH(m, keep, (gone.p[t] != 0) == those);
    return mesh_keep(m, of, keep);
}
void fig_spare_laid(Mem *m, FigWholes *whole, FigMeshes *meshes, Ids on, size_t first, unsigned threads) {
    LIST(const Mesh *, Many); LIST(Mesh, Laid); LIST(LightOn, Under);
    const size_t many = whole->n; Ats left = {0};
    for (size_t x = 0; x < many; x++) if (whole->p[x].k >= first && AT(on, whole->p[x].k) != FIG_NOWHERE) PUSH(m, left, x);
    while (left.n) {
        // Those that one bone holds, the first bone first and the skin last.
        uint32_t by = UINT32_MAX; Ats all = {0}, rest = {0}; Many a = {0}, b = {0}; Laid laid = {0}; Under under = {0}; size_t cap = 0;
        for (size_t i = 0; i < left.n; i++) { const uint32_t o = on.p[whole->p[left.p[i]].k]; if (o < by) by = o; }
        for (size_t i = 0; i < left.n; i++) if (on.p[whole->p[left.p[i]].k] == by) PUSH(m, all, left.p[i]); else PUSH(m, rest, left.p[i]);
        left = rest;
        bool *may = mem_grow(m, NULL, &cap, all.n, sizeof *may);
        for (size_t i = 0; i < all.n; i++) { PUSH(m, a, &whole->p[all.p[i]].mesh); PUSH(m, b, &AT(*meshes, whole->p[all.p[i]].k)); may[i] = true; }
        const LightGones told = spare_laid(m, a.p, b.p, may, NULL, all.n, threads);
        for (size_t i = 0; i < all.n; i++) {
            const LightGone *g = &AT(told, i); FigWhole *w = &whole->p[all.p[i]]; Mesh *light = &meshes->p[w->k]; bool any = false;
            for (size_t t = 0; t < g->light.n; t++) any |= g->light.p[t] != 0;
            if (!any) continue;
            const Mesh lies = kept(m, &w->mesh, g->whole, true), own = kept(m, &w->mesh, g->whole, false), less = kept(m, light, g->light, false);
            PUSH(m, laid, lies);
            w->mesh = own;
            *light = less;
        }
        if (!laid.n) continue;
        // The list of wholes grows as these are put in: what they lie on is looked up before.
        Laid under_ = {0};
        for (size_t i = 0; i < all.n; i++) PUSH(m, under_, whole->p[all.p[i]].mesh);
        for (size_t i = 0; i < all.n; i++) if (faces_of(&meshes->p[whole->p[all.p[i]].k])) PUSH(m, under, ((LightOn){whole->p[all.p[i]].k, &under_.p[i]}));
        for (size_t i = 0; i < laid.n; i++) { Mesh l = mesh_triangulate(m, &laid.p[i]); spare_lain(m, &l, under.p, under.n, threads); PUSH(m, *whole, ((FigWhole){LIGHT_LAID, l})); }
    }
}
void fig_spare_fine(Mem *m, const FigWholes *whole, const Words *names, Figure *f, double sharp, struct Hollows *kept_, unsigned threads) {
    for (size_t i = 0; i < whole->n; i++) {
        const Mesh *of = &whole->p[i].mesh, done = fig_finished(m, "fine", &of, 1, 0., sharp, kept_, threads); const Layer *own = mesh_layer(&done, "mat"); Ids seen = {0};
        if (!own) continue;
        // In the order they come in it, and not by their slots.
        for (size_t t = 0; t < own->data.u32.n; t++) {
            const uint32_t s = own->data.u32.p[t]; bool had = false;
            for (size_t k = 0; k < seen.n; k++) had |= seen.p[k] == s;
            if (!had) PUSH(m, seen, s);
        }
        for (size_t k = 0; k < seen.n; k++) {
            Flags keep = {0}; size_t cap = 0, slot = 0;
            for (size_t t = 0; t < own->data.u32.n; t++) PUSH(m, keep, own->data.u32.p[t] == seen.p[k]);
            Mesh *one = mem_grow(m, NULL, &cap, 1, sizeof *one);
            *one = mesh_keep(m, &done, keep);
            while (slot < f->mats.n && strcmp(f->mats.p[slot], AT(*names, seen.p[k]))) slot++;
            if (slot == f->mats.n) slot = 0;
            // What is laid on others says itself on which.
            if (whole->p[i].k != LIGHT_LAID) fig_all(m, one, "part", whole->p[i].k);
            fig_all(m, one, "mat", (uint32_t)slot);
            PUSH(m, f->fine, ((FinePart){whole->p[i].k, (uint32_t)slot, one}));
        }
    }
}
