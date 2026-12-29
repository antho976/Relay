// A state as one mesh: what stands as it did, and every piece where it came to lie.
#include "stages/in.h"

static D3 swung(const double q[4], D3 v) {
    const D3 u = d3(q[0], q[1], q[2]), t = dmul(dcross(u, v), 2.);
    return dadd(v, dadd(dmul(t, q[3]), dcross(u, t)));
}
Mesh stages_posed(Mem *m, const StagesBit *b, const StagesPose *at) {
    Mesh o = mesh_copy(m, &b->mesh);
    const D3 mid = dmul(dadd(wide(b->lo), wide(b->hi)), 0.5);
    for (size_t i = 0; i < o.at.n; i++) o.at.p[i] = stages_thin(dadd(dadd(mid, at->x), swung(at->q, dmul(dsub(wide(o.at.p[i]), mid), at->size))));
    return o;
}
Mesh stages_seen(Mem *m, const StagesOf *of, const StagesHow *how, const StagesBits *bits, const StagesMoves *moves) {
    (void)of;
    Mem own;
    mem_open(&own);
    const uint32_t s = how->step <= how->steps ? how->step : how->steps;
    const size_t frame = SPOT(moves->ends, s);
    Mesh o = mesh_copy(m, &SPOT(bits->still, s));
    if (faces_of(&SPOT(bits->metal, s))) mesh_add(m, &o, &SPOT(bits->metal, s));
    for (size_t i = 0; i < bits->all.n; i++) {
        const StagesBit *b = &bits->all.p[i];
        const bool loose = how->kind == STAGES_DAMAGE && b->when == s + 1 && s < how->steps && how->steps > 1 && b->is != STAGES_METAL;
        if ((how->kind == STAGES_BUILD && !b->until) || !(b->when <= s || loose) || (b->until && b->until <= s) || !faces_of(&b->mesh)) continue;
        const StagesPose p = AT(moves->poses, frame * moves->bits + i);
        if (p.size < 1e-6) continue;
        const Mesh one = stages_posed(&own, b, &p);
        mesh_add(m, &o, &one);
    }
    mem_close(&own);
    return o;
}
