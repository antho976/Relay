// Sculpting, the whole of it: src/sculpt/mod.rs.
#include "solid/in.h"

/// Whether a shape's skin is a sculpted one, too fine for a game as it is.
bool sculpt_is_fine(const Shape *s, const Makers *by) {
    if (s->is == SHAPE_SCULPT) return true;
    if (s->is == SHAPE_MODEL) return by->fine && by->fine(by->of, s);
    if (s->is == SHAPE_MIX) for (size_t i = 0; i < s->mix.with.n; i++) if (sculpt_is_fine(&AT(s->mix.with, i), by)) return true;
    return s->is >= SHAPE_MIX && s->is <= SHAPE_BURST && s->is != SHAPE_FEWER && sculpt_is_fine(s->of, by);
}
/// How many triangles a stone wants which nobody asked a number of.
static uint32_t usual(const Shape *s, const Makers *by) {
    while (s->is == SHAPE_MOVED) s = s->of;
    return s->is == SHAPE_MODEL && by->usual ? by->usual(by->of, s) : 0;
}
bool sculpt_said(const Shape *s) {
    while (s->is == SHAPE_MOVED) s = s->of;
    return s->is == SHAPE_FEWER && s->fewer.tris > 0;
}
bool sculpt_fine(Mem *mem, const Shape *s, const Makers *by, Shape *out, uint32_t *tris) {
    if (sculpt_is_fine(s, by)) { *out = *s; *tris = usual(s, by); return true; }
    if (s->is == SHAPE_FEWER && s->fewer.tris) {
        if (!sculpt_fine(mem, s->of, by, out, tris)) return false;
        *tris = s->fewer.tris;
        return true;
    }
    Shape in;
    if (s->is != SHAPE_MOVED || !sculpt_fine(mem, s->of, by, &in, tris)) return false;
    typedef struct { Shape *p; size_t n, cap; } One;
    One one = {0};
    PUSH(mem, one, in);
    *out = *s;
    out->of = one.p;
    return true;
}
Shape sculpt_shared(Mem *mem, const Shape *s, uint32_t by) {
    Shape o = *s;
    Shapes of = {0};
    if (s->is >= SHAPE_MIX && s->is <= SHAPE_BURST) {
        Shape in = sculpt_shared(mem, s->of, by);
        PUSH(mem, of, in);
        o.of = of.p;
    }
    if (s->is == SHAPE_MIX) {
        Shapes with = {0};
        for (size_t i = 0; i < s->mix.with.n; i++) { Shape in = sculpt_shared(mem, &AT(s->mix.with, i), by); PUSH(mem, with, in); }
        o.mix.with = with;
    }
    if (s->is == SHAPE_SCULPT) {
        typedef struct { Sculpt *p; size_t n, cap; } One;
        One one = {0};
        Shape in = sculpt_shared(mem, s->of, by);
        PUSH(mem, of, in);
        PUSH(mem, one, *s->sculpt);
        one.p->share = by;
        o.of = of.p;
        o.sculpt = one.p;
    }
    return o;
}
