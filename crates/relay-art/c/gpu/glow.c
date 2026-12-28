// Light with a shape in the air on the card: its lines at each moment with the tree over them, its balls and what these are painted with, its
// mist, and the boxes paths aim for (wgsl/glow.wgsl). The C of src/render/gpu/glow.rs.
#include "gpu/in.h"

/// Lines as the program reads them, those of `which` (or null) in the light that gets there.
void gpu_strokes(Mem *m, const GpuGlows *g, const Ids *which, const V3s *light, Ids *out) {
    V3s by = {0};
    bool lit = which && which->n;
    SIZED(m, by, lit ? g->many : 0);
    for (size_t i = 0; i < by.n; i++) by.p[i] = v3(1.f, 1.f, 1.f);
    for (size_t i = 0; lit && i < which->n; i++) AT(by, which->p[i]) = AT(*light, i);
    out->n = 0;
    for (size_t i = 0; i < g->many * g->moments; i++) {
        const GpuLine *l = &g->lines[i];
        V3 k = lit ? AT(by, i % g->many) : v3(1.f, 1.f, 1.f), c[2];
        for (int e = 0; e < 2; e++) for (int j = 0; j < 3; j++) c[e].c[j] = l->c[e].c[j] * k.c[j];
        for (int e = 0; e < 2; e++) { put_v(m, out, l->at[e]); put_f(m, out, l->r[e]); }
        put_v(m, out, c[0]); put_u(m, out, l->dot);
        put_v(m, out, c[1]); put_f(m, out, l->hides);
    }
}
static uint32_t ball_fire(GpuCard *c, Mem *m, const GpuBall *b) {
    Ids w = {0};
    __auto_type f = &b->fire;
    put_v(m, &w, f->lo); put_f(m, &w, f->many ? f->wide : 0.f); put_v(m, &w, f->hi); put_f(m, &w, f->much); put_v(m, &w, f->mid); put_f(m, &w, f->round);
    for (int k = 0; k < 3; k++) put_u(m, &w, f->many ? (uint32_t)f->n[k] : 0);
    put_u(m, &w, gpu_own_some(c, f->v, f->many * 3));
    put_v(m, &w, f->blue); put_f(m, &w, f->much_blue); put_f(m, &w, f->r);
    for (int k = 0; k < 33; k++) put_v(m, &w, f->axis[k]);
    return gpu_own_some(c, w.p, w.n);
}
static void ball_put(GpuCard *c, Mem *m, const GpuBall *b, Ids *w) {
    size_t from = w->n;
    put_v(m, w, b->at); put_f(m, w, b->r); put_v(m, w, b->goes); put_f(m, w, b->reach);
    bool fire = b->kind == GPU_FLAME || b->kind == GPU_SMOKE;
    put_u(m, w, (uint32_t)b->kind);
    if (fire) { put_u(m, w, ball_fire(c, m, b)); put_u(m, w, 0); put_u(m, w, 0); }
    else { put_f(m, w, b->px); put_f(m, w, b->wild); put_f(m, w, b->rise); }
    put_u(m, w, b->rims);
    put_f(m, w, b->by);
    for (int k = 0; k < 3; k++) put_v(m, w, b->ramp[k]);
    for (int k = 0; k < 3; k++) { put_u(m, w, gpu_own_some(c, b->skins[k].v, b->skins[k].many * 4)); put_u(m, w, (uint32_t)b->skins[k].n); }
    for (int k = 0; k < 2; k++) { put_u(m, w, gpu_own_some(c, b->noises[k].slopes, b->noises[k].many * 3)); put_u(m, w, b->noises[k].seed); }
    if (b->celled) {
        put_u(m, w, gpu_own_some(c, b->near, b->nears * 3));
        put_u(m, w, (uint32_t)b->side);
        put_u(m, w, gpu_own_some(c, b->cell, b->cells * 4));
    } else { put_f(m, w, b->licks[0]); put_f(m, w, b->licks[1]); }
    put_to(m, w, from + 40);
    if (w->n != from + 40) give_up("a ball of light of more words than the card reads");
}
uint32_t gpu_shine(GpuCard *c, Mem *m, const GpuGlows *g, uint32_t *lines, GpuFires *fires) {
    Ids w = {0}, nodes = {0}, balls = {0}, mists = {0}, casts = {0}, chars = {0};
    gpu_strokes(m, g, NULL, NULL, &w);
    *lines = gpu_own_some(c, w.p, w.n);
    for (size_t i = 0; i < g->n_nodes; i++) { const GpuNode *n = &g->nodes[i]; put_v(m, &nodes, n->lo); put_v(m, &nodes, n->hi); put_u(m, &nodes, n->from); put_u(m, &nodes, n->many); }
    for (size_t i = 0; i < g->n_balls; i++) ball_put(c, m, &g->balls[i], &balls);
    for (size_t i = 0; i < g->n_mists; i++) {
        const GpuMist *a = &g->mists[i];
        put_v(m, &mists, a->lo); put_f(m, &mists, a->step);
        for (int k = 0; k < 3; k++) put_u(m, &mists, (uint32_t)a->n[k]);
        put_u(m, &mists, gpu_own_some(c, a->heat, a->many));
        for (int k = 0; k < 3; k++) put_v(m, &mists, a->ramp[k]);
        put_f(m, &mists, a->glow); put_u(m, &mists, 0); put_u(m, &mists, 0);
    }
    for (size_t i = 0; i < g->n_casts; i++) {
        const GpuCast *a = &g->casts[i];
        uint32_t at = gpu_own_some(c, a->flame, a->flames);
        PUSH(m, *fires, (GpuFire){(uint32_t)a->light, at});
        put_u(m, &casts, (uint32_t)a->light); put_u(m, &casts, at);
        put_v(m, &casts, a->lo); put_f(m, &casts, a->wide);
        for (int k = 0; k < 3; k++) put_u(m, &casts, (uint32_t)a->n[k]);
        put_u(m, &casts, gpu_own_some(c, a->burns, a->many * 3));
    }
    // What the tiles are to a fire first, then each fire.
    for (int k = 0; k < 4; k++) { put_u(m, &chars, (uint32_t)g->tiles[k]); put_u(m, &chars, (uint32_t)(g->tiles[k] >> 32)); }
    for (size_t i = 0; i < g->n_chars; i++) {
        const GpuChar *a = &g->chars[i];
        put_v(m, &chars, a->foot); put_f(m, &chars, a->round); put_f(m, &chars, a->high); put_f(m, &chars, a->block);
        put_u(m, &chars, a->seed); put_f(m, &chars, a->breath);
        for (int k = 0; k < 3; k++) put_v(m, &chars, a->ramp[k]);
        put_f(m, &chars, a->by); put_u(m, &chars, 0); put_u(m, &chars, 0);
    }
    Ids said = {0};
    put_v(m, &said, g->lo); put_u(m, &said, (uint32_t)g->many); put_v(m, &said, g->hi); put_u(m, &said, (uint32_t)g->moments); put_u(m, &said, *lines);
    put_u(m, &said, gpu_own_some(c, nodes.p, nodes.n));
    put_u(m, &said, gpu_own_some(c, g->order, g->n_order));
    put_u(m, &said, (uint32_t)(balls.n / 40)); put_u(m, &said, gpu_own_some(c, balls.p, balls.n));
    put_u(m, &said, (uint32_t)(mists.n / 20)); put_u(m, &said, gpu_own_some(c, mists.p, mists.n));
    put_u(m, &said, (uint32_t)(casts.n / 10)); put_u(m, &said, gpu_own_some(c, casts.p, casts.n));
    put_u(m, &said, (uint32_t)g->n_chars); put_u(m, &said, gpu_own_some(c, chars.p, chars.n));
    return gpu_own_some(c, said.p, said.n);
}
