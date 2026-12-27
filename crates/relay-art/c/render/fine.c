// See fine.h.
#include "render/fine.h"

static bool adds_at(const void *of, V2 uv, float wide_, uint8_t tile, GrainAdds *out) {
    GrainFine f;
    if (!grain_at(((const FineGrain *)of)->laid, uv, wide_, &f)) return false;
    *out = (GrainAdds){{f.lean[0], f.lean[1]}, f.tone, f.rough, grain_share(&f, tile)};
    return true;
}
static uint8_t number_at(const void *of, V2 uv) { const FineGrain *g = of; return grain_number_at(g->laid, uv, g->coats); }
GrainAt fine_grain(const FineGrain *g, float by) { return (GrainAt){g, adds_at, number_at, by}; }
