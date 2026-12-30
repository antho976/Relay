// Where a place by the skin was before it was moved.
#include "open/in.h"

struct OpenMoved { Bvh tree; Tri3s skin; Ids of; OpenShifts all; Ids sets; };      // sets: of each, that one of `all` that says best how it went
const struct OpenMoved *open_moved(Mem *m, Tri3s skin, Ids of, OpenShifts all, unsigned threads) {
    size_t cap = 0; struct OpenMoved *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    *o = (struct OpenMoved){bvh_new(m, skin, threads), skin, of, all, {0}};
    // A face that was sculpted went a way of its own: that one stands for the part which the others agree with most.
    enum { ASKED = 24, TOLD = 96 };
    const uint32_t sets = all.n ? AT(all, all.n - 1).most : 0;
    SIZED(m, o->sets, sets);
    for (uint32_t set = 1; set <= sets; set++) {
        Ids is = {0}; float least_ = FLT_MAX;
        for (size_t i = 0; i < all.n; i++) if (all.p[i].set == set) PUSH(m, is, (uint32_t)i);
        AT(o->sets, set - 1) = is.n ? is.p[0] : 0;
        for (size_t a = 0; a < is.n; a += is.n / ASKED + 1) {
            float off = 0.f; OpenThere t;
            for (size_t b = 0; b < is.n && off < least_; b += is.n / TOLD + 1) {
                const OpenShift *s = &all.p[is.p[b]];
                off += open_shift(&all.p[is.p[a]], s->now.p[0], &t) ? leastf(len(sub(t.at, s->was.p[0])), 1.f) : 1.f;
            }
            if (off < least_) { least_ = off; o->sets.p[set - 1] = is.p[a]; }
        }
    }
    return o;
}
uint32_t open_sets(const struct OpenMoved *o) { return o ? (uint32_t)o->sets.n : 0; }
const OpenShift *open_set(const struct OpenMoved *o, uint32_t set) { return &AT(o->all, AT(o->sets, set - 1)); }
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
    out->at = add(s->was.p[0], mul(open_way_there(out, sub(p, s->now.p[0])), large)); out->large = large;
    return true;
}
static uint32_t which(const struct OpenMoved *o, V3 p) {
    // A hair's end hangs in the air: it belongs to the skin under it, however far.
    Near n;
    return o && bvh_nearest(&o->tree, p, FLT_MAX, &n) ? AT(o->of, n.tri) : 0;
}
bool open_there(const struct OpenMoved *o, V3 p, OpenThere *out) {
    const uint32_t k = which(o, p);
    return k && open_shift(&AT(o->all, k - 1), p, out);
}
uint32_t open_set_at(const struct OpenMoved *o, V3 p) { const uint32_t k = which(o, p); return k ? AT(o->all, k - 1).set : 0; }
