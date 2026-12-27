// What is laid on surfaces by the world's metres, and water, on the card: their tiles with each smaller copy, and the numbers they are laid
// by (wgsl/cover.wgsl). The C of src/render/gpu/cover.rs.
#include "gpu/in.h"

/// Where it is said how many copies a tile has, and of each where it lies and how large it is.
static uint32_t tile(GpuCard *c, Mem *m, const GpuTile *t) {
    Ids w = {0};
    put_u(m, &w, (uint32_t)t->levels);
    for (size_t i = 0; i < t->levels; i++) { put_u(m, &w, gpu_list(c, t->px[i], t->side[i] * t->side[i] * 8, NULL)); put_u(m, &w, (uint32_t)t->side[i]); }
    return gpu_own(c, w.p, w.n);
}
uint32_t gpu_cover(GpuCard *c, Mem *m, const GpuCover *of) {
    Ids w = {0};
    put_u(m, &w, of->seed); put_u(m, &w, (uint32_t)of->n); put_u(m, &w, of->along); put_f(m, &w, of->wide);
    const double some[] = {of->bands, of->band, of->streaks, of->uneven, of->wear, of->dirt, of->is_wet ? of->wet : 0.};
    for (int i = 0; i < 7; i++) put_d(m, &w, some[i]);
    put_u(m, &w, of->is_wet);
    for (int i = 0; i < 3; i++) put_d(m, &w, of->stain[i]);
    put_d(m, &w, of->rain);
    for (size_t i = 0; i < of->n; i++) {
        const GpuCoat *k = &of->coats[i];
        put_u(m, &w, tile(c, m, &k->tile));
        put_d(m, &w, k->metres); put_d(m, &w, k->up[0]); put_d(m, &w, k->up[1]);
        put_u(m, &w, k->high);
        const double all[] = {k->high ? k->height[0] : 0., k->high ? k->height[1] : 0., k->share, k->patch, k->ragged, k->low, k->bed, k->path, k->mean[0], k->mean[1], k->mean[2], k->mean[3]};
        for (int j = 0; j < 12; j++) put_d(m, &w, all[j]);
        put_f(m, &w, k->open); put_d(m, &w, k->dry); put_d(m, &w, k->far);
        put_to(m, &w, (w.n + 7) / 8 * 8);
    }
    return gpu_own(c, w.p, w.n);
}
uint32_t gpu_water(GpuCard *c, Mem *m, const GpuWater *of) {
    Ids w = {0};
    put_u(m, &w, of->falls);
    put_u(m, &w, tile(c, m, &of->ripples));
    put_u(m, &w, tile(c, m, &of->white));
    put_f(m, &w, of->ripple); put_f(m, &w, of->foam); put_f(m, &w, of->metres[0]); put_f(m, &w, of->metres[1]);
    put_v(m, &w, of->murk.is ? of->murk.at : v3(0.f, 0.f, 0.f));
    put_f(m, &w, of->murk.is ? of->per : 0.f);
    return gpu_own(c, w.p, w.n);
}
