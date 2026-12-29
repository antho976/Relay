// How much a shape or a field comes to when it is written out. What is made of one thing twice holds it twice, so that sixty steps of `s.join(s)` are more
// than anybody can walk through, and what stands on a hundred thousand steps is deeper than the stack: all that follows walks through a thing by itself.
#include "call/in.h"

enum { DEEP = 2000, MANY_ = 1000000 };
typedef struct { double many; uint32_t deep; } Heavy;
typedef struct CallWeighed { const void *p; Heavy is; } Weighed;
static size_t place_of(const CallStore *c, const void *p) {
    size_t at = (size_t)(((uintptr_t)p >> 4) * 0x9E3779B97F4A7C15u >> 20) & (c->room_weighed - 1);
    while (c->weighed[at].p && c->weighed[at].p != p) at = (at + 1) & (c->room_weighed - 1);
    return at;
}
static void keep(Star *s, const void *p, Heavy is) {
    CallStore *c = store(s);
    if (c->n_weighed * 2 >= c->room_weighed) {
        const Weighed *was = c->weighed;
        const size_t n = c->room_weighed;
        if (!star_afford(s, n ? n * 2 : 64, sizeof(Weighed))) return;
        c->room_weighed = n ? n * 2 : 64;
        c->weighed = star_room(s, c->room_weighed * sizeof(Weighed));
        for (size_t i = 0; i < n; i++) if (was[i].p) c->weighed[place_of(c, was[i].p)] = was[i];
    }
    c->weighed[place_of(c, p)] = (Weighed){p, is};
    c->n_weighed++;
}
static bool light(const Way *w) { return w->is <= WAY_XF || w->is == WAY_WORDS || w->is == WAY_KEYED || w->is == WAY_LATER || (w->is == WAY_ROW && light(w->of())); }
static Heavy weigh(Star *s, const Way *w, const void *of);
static void more(Star *s, Heavy *o, const Way *w, const void *of) {
    if (light(w)) return;
    const Heavy h = weigh(s, w, of);
    o->many += h.many;
    if (h.deep > o->deep) o->deep = h.deep;
}
/// What lies elsewhere, one thing or a list of them, once: what it was found to be holds, for nothing that was put into a description is changed any more.
static Heavy weigh_at(Star *s, const Way *w, const char *p, size_t n) {
    const CallStore *c = store(s);
    if (c->n_weighed) { const Weighed *x = &c->weighed[place_of(c, p)]; if (x->p) return x->is; }
    Heavy o = {.many = (double)n};
    for (size_t i = 0; i < n; i++) more(s, &o, w, p + i * w->size);
    o.deep++;
    keep(s, p, o);
    return o;
}
static Heavy weigh(Star *s, const Way *w, const void *of) {
    const char *at = of;
    Heavy o = {0};
    const char *p;
    struct { const char *p; size_t n, cap; } l;
    uint32_t is;
    switch (w->is) {
        case WAY_STRUCT: case WAY_FIELDS: case WAY_TUPLE: case WAY_SPREAD: case WAY_WRAP: for (size_t i = 0; i < w->n; i++) more(s, &o, w->parts[i].of(), at + w->parts[i].at); break;
        case WAY_ENUM:
            memcpy(&is, of, sizeof is);
            if (is < w->n && w->parts[is].of) more(s, &o, w->parts[is].of(), at + w->parts[is].at);
            break;
        case WAY_LIST: case WAY_MAP: {
            const Way *in = w->of();
            memcpy(&l, of, sizeof l);
            if (!light(in) && l.n) return weigh_at(s, in, l.p, l.n);
            break;
        }
        case WAY_ROW: { const Way *in = w->of(); for (size_t i = 0; i < w->n; i++) more(s, &o, in, at + i * in->size); break; }
        case WAY_BOX: case WAY_MAY: case WAY_MADE: memcpy(&p, of, sizeof p); if (p) return weigh_at(s, w->of(), p, 1); break;
        case WAY_OPT: { bool there; memcpy(&there, of, sizeof there); if (there) more(s, &o, w->of(), at + w->v); break; }
        default: break;
    }
    return o;
}
bool call_bearable(Star *s, const Way *w, const void *of) {
    if (BAD) return false;
    const Heavy h = weigh(s, w, of);
    if (h.deep > DEEP) star_fail(s, "over %i steps on one shape or field; join(a, b, ..) takes many at once, and add() one after another", (int64_t)DEEP);
    else if (h.many > (double)MANY_) star_fail(s, "this comes to over %i shapes or fields, each counted as often as it is used", (int64_t)MANY_);
    return !BAD;
}
