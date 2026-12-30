// Where a place by the skin was before it was moved.
#include "open/in.h"

struct OpenMoved { Bvh tree; Tri3s skin; Ids of; OpenShifts all; };
const struct OpenMoved *open_moved(Mem *m, Tri3s skin, Ids of, OpenShifts all, unsigned threads) {
    size_t cap = 0; struct OpenMoved *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    *o = (struct OpenMoved){bvh_new(m, skin, threads), skin, of, all};
    return o;
}
void open_moved_of(const struct OpenMoved *o, Tri3s *skin, Ids *of, OpenShifts *all) { *skin = o->skin; *of = o->of; *all = o->all; }
static bool frame(const Tri3 *t, V3 o[3]) {
    const V3 a = sub(t->p[1], t->p[0]), n = cross(a, sub(t->p[2], t->p[0]));
    o[0] = unit(a); o[2] = unit(n); o[1] = cross(o[2], o[0]);
    return len(o[0]) > 0.5f && len(o[2]) > 0.5f;
}
static V3 across(const V3 from[3], const V3 to[3], V3 d) { return add(add(mul(to[0], dot(d, from[0])), mul(to[1], dot(d, from[1]))), mul(to[2], dot(d, from[2]))); }
V3 open_way_there(const OpenThere *t, V3 way) { return across(t->here, t->there, way); }
V3 open_way_here(const OpenThere *t, V3 way) { return across(t->there, t->here, way); }
bool open_shift(const OpenShift *s, V3 p, OpenThere *out) {
    if (!frame(&s->now, out->here) || !frame(&s->was, out->there)) return false;
    const float a = len(cross(sub(s->now.p[1], s->now.p[0]), sub(s->now.p[2], s->now.p[0]))), b = len(cross(sub(s->was.p[1], s->was.p[0]), sub(s->was.p[2], s->was.p[0]))), large = a > 0.f ? sqrtf(b / a) : 1.f;
    out->at = add(s->was.p[0], mul(open_way_there(out, sub(p, s->now.p[0])), large));
    return true;
}
bool open_there(const struct OpenMoved *o, V3 p, OpenThere *out) {
    // A hair's end hangs in the air: it belongs to the skin under it, however far.
    Near n;
    return o && bvh_nearest(&o->tree, p, FLT_MAX, &n) && AT(o->of, n.tri) && open_shift(&AT(o->all, AT(o->of, n.tri) - 1), p, out);
}
