// What stands round a body in a clip, as the cloth on it meets it. By itself: c/motion's header has names of its own for what c/cloth's has.
#include "motion/move.h"

/// The faces of all that stands there, `k` times smaller, and how high the floor is; false: there is none.
bool swept_stands(Mem *m, const Clip *c, float k, Tri3s *out, float *floor_) {
    const Stage *s = stage_of(c);
    for (size_t i = 0; i < s->things.n; i++) {
        const Mesh *t = &s->things.p[i]->mesh;
        for (size_t f = 0; f < faces_of(t); f++) for (uint32_t a = t->from.p[f], b = a + 2; b < t->from.p[f + 1]; b++) {
            Tri3 x = {{mul(AT(t->at, AT(t->corners, a)), 1.f / k), mul(AT(t->at, AT(t->corners, b - 1)), 1.f / k), mul(AT(t->at, AT(t->corners, b)), 1.f / k)}};
            PUSH(m, *out, x);
        }
    }
    *floor_ = s->floor;
    return s->floored;
}
