// See fine.h.
#include "render/fine.h"

static bool adds_at(const void *of, V2 uv, const V2 *second, float wide_, uint8_t tile, GrainAdds *out) {
    GrainFine f;
    if (!grain_at(((const FineGrain *)of)->laid, uv, second, wide_, &f)) return false;
    *out = (GrainAdds){{f.lean[0], f.lean[1]}, f.tone, f.rough, grain_share(&f, tile), f.spread};
    return true;
}
static uint8_t number_at(const void *of, V2 uv) { const FineGrain *g = of; return grain_number_at(g->laid, uv, g->coats); }
GrainAt fine_grain(const FineGrain *g, float by) { return (GrainAt){g, adds_at, number_at, by, g->laid->second}; }

static GpuFine told_of(const GrainDrawn *d) { return (GpuFine){{d->size[0], d->size[1]}, (size_t)1 << (GRAIN_COPIES - 1), GRAIN_COPIES, d->copies, d->lost}; }
bool fine_told(const GrainAt *g, GpuGrain *out) {
    if (g->at != adds_at) return false;
    const GrainLaid *l = ((const FineGrain *)g->of)->laid;
    *out = (GpuGrain){.side = l->side, .px = &l->px.p[0].c, .metres = l->metres, .strength = l->strength, .second = l->second, .rests = l->rests};
    for (int k = 0; k < GRAIN_OWNS; k++) if (l->own[k].copies[0]) out->own[k] = told_of(&l->own[k]);
    return true;
}
bool fine_tile_told(GrainShelf *shelf, uint32_t number, GpuFine *out) {
    const GrainDrawn *d = grain_drawn(shelf, number);
    if (!d) return false;
    *out = told_of(d);
    return true;
}
