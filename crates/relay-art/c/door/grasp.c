// Chains of joints closed round a maker's own mesh: fingers round a haft, a tentacle round a mast. Each joint bends about its own hinge within its limits, from the root out, until the
// flesh round each link (a cone between two balls) lies on the mesh; what was closed before stands in the way of what comes after. Points come back, and how far each link lies off.
#include "door/door.h"
#include "mesh/winding.h"
#include <float.h>
#include <stdlib.h>

enum { JOINTS = 64, CHAINS = 64, KEPT = 192, SAMPLES = 7, STEP = 5 };        // most joints of a chain, most chains, ways followed at once, places looked at along a link, degrees
#define TURNED 0.017453292519943295f
typedef struct { V3 a, b; float ra, rb; } Limb;                              // a link and its flesh
LIST(Limb, Limbs);
typedef struct { size_t n; V3s at; Floats r; V3s hinge; Floats lo, hi; float swing; bool over; } Chain;   // n joints, n - 1 links, each turned by the joint it begins at
LIST(Chain, Chains);
typedef struct { const Bvh *tree; const Winding *in; Limbs held; float press, far; } Round;                // held: what is closed already, and what never moves
typedef struct { V3 row[3]; } Turn;                                          // a turn: what becomes of x, y and z
typedef struct { Turn t; V3 end; float cost, share, by, swing; uint32_t up; } Way;
LIST(Way, Ways);

static V3 swung(const Turn *t, V3 p) { return add(add(mul(t->row[0], p.c[0]), mul(t->row[1], p.c[1])), mul(t->row[2], p.c[2])); }
static V3 about(V3 p, V3 axis, float by) { const float c = cosf(by), s = sinf(by); return add(add(mul(p, c), mul(cross(axis, p), s)), mul(axis, dot(axis, p) * (1.f - c))); }
/// `t` with a turn about an axis of the given pose done first.
static Turn first_about(const Turn *t, V3 axis, float by) {
    Turn o;
    for (int k = 0; k < 3; k++) { V3 e = v3(0.f, 0.f, 0.f); e.c[k] = 1.f; o.row[k] = swung(t, about(e, axis, by)); }
    return o;
}
/// How far `p` is from the mesh, below 0 inside it.
static float off_mesh(const Round *w, V3 p) {
    Near n;
    if (!bvh_nearest(w->tree, p, w->far, &n)) return w->far;
    const Tri3 *t = &w->tree->tris.p[n.tri];
    const float side = dot(unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))), sub(p, n.at));
    // At an edge the nearest triangle may look past it: there it is asked how often the mesh goes round it.
    const bool in = fabsf(side) > n.d * .8f && n.d > 1e-7f ? side < 0.f : winding_inside(w->in, p);
    return in ? -n.d : n.d;
}
static float off_limb(const Limb *l, V3 p) {
    const V3 e = sub(l->b, l->a);
    const float u = withinf(dot(sub(p, l->a), e) / mostf(dot(e, e), 1e-18f), 0.f, 1.f);
    return len(sub(p, lerp(l->a, l->b, u))) - (l->ra + (l->rb - l->ra) * u);
}
/// Link k of a chain from `a` to `b`: the last one ends in its tip, so that its flesh is as far behind that as it is thick.
static Limb limb_of(const Chain *c, size_t k, V3 a, V3 b) {
    const float ra = AT(c->r, k), rb = AT(c->r, k + 1), l = len(sub(b, a));
    return (Limb){a, k + 2 == c->n && l > 1e-9f ? lerp(a, b, mostf(1.f - rb / l, .1f)) : b, ra, rb};
}
/// Where along a link its flesh is looked at: at its end, and not where it hangs on the one before.
static float place_on(size_t s) { return .16f + .84f * (float)s / (float)(SAMPLES - 1); }
/// The least gap between a link's flesh and the mesh alone (`mesh`), and what it costs to lie so: in the thickness of the flesh, what it goes in weighs most.
static float cost_of(const Round *w, const Chain *c, const Floats *may, size_t k, V3 from, V3 to, float *mesh) {
    const Limb l = limb_of(c, k, from, to);
    float gap = FLT_MAX, sum = 0.f, deep = 0.f, only = FLT_MAX;
    for (size_t s = 0; s < SAMPLES; s++) {
        const float u = place_on(s), r = l.ra + (l.rb - l.ra) * u;
        const V3 p = lerp(l.a, l.b, u);
        float g = off_mesh(w, p) - r;
        only = leastf(only, g);
        for (size_t i = 0; i < w->held.n; i++) {
            const float h = off_limb(&w->held.p[i], p) - r + AT(*may, i * (c->n - 1) + k);
            if (h < -w->press * r) deep = mostf(deep, (-h - w->press * r) / r);
            if (c->over && h < g) g = h;
        }
        if (g < -w->press * r) deep = mostf(deep, (-g - w->press * r) / r);
        gap = leastf(gap, mostf(g, 0.f) / r);
        sum += mostf(g, 0.f) / r;
    }
    *mesh = only;
    sum /= (float)SAMPLES;
    return 60.f * deep * deep + 4.f * deep + gap * gap + .25f * sum * sum;
}
/// Bends that go on evenly from joint to joint, and no more to the side than need be, are had for nothing.
static float ease(const Chain *c, size_t k, float by, float swing, float before, float *share_) {
    const float lo = AT(c->lo, k), hi = AT(c->hi, k), at = hi > lo ? (by - lo) / (hi - lo) : 0.f;
    *share_ = at;
    return (k ? .12f * (at - before) * (at - before) : 0.f) + (c->swing > 0.f && !k ? .04f * (swing / c->swing) * (swing / c->swing) : 0.f);
}
static V3 aside(const Chain *c) { return unit(cross(AT(c->hinge, 0), sub(AT(c->at, 1), AT(c->at, 0)))); }

typedef struct { const Round *w; const Chain *c; const Floats *may; size_t k; const Ways *from; Way *to; size_t bends, swings; } Grow;
static void grow_some(void *of, size_t from, size_t to) {
    const Grow *g = of;
    const Chain *c = g->c;
    const size_t k = g->k, each = g->bends * g->swings;
    const V3 along = sub(AT(c->at, k + 1), AT(c->at, k));
    for (size_t i = from; i < to; i++) {
        const Way *was = &g->from->p[i / each];
        const size_t b = i % each % g->bends, s = i % each / g->bends;
        Way o = *was;
        o.by = g->bends > 1 ? AT(c->lo, k) + (AT(c->hi, k) - AT(c->lo, k)) * (float)b / (float)(g->bends - 1) : AT(c->lo, k);
        if (!k) o.swing = g->swings > 1 ? c->swing * (2.f * (float)s / (float)(g->swings - 1) - 1.f) : 0.f;
        o.up = (uint32_t)(i / each);
        if (!k && o.swing != 0.f) o.t = first_about(&o.t, aside(c), o.swing * TURNED);
        o.t = first_about(&o.t, AT(c->hinge, k), o.by * TURNED);
        o.end = add(was->end, swung(&o.t, along));
        float mesh;
        o.cost = was->cost + ease(c, k, o.by, o.swing, was->share, &o.share) + cost_of(g->w, c, g->may, k, was->end, o.end, &mesh);
        g->to[i] = o;
    }
}
/// The points of a chain so bent, what each link lies off the mesh, and what all of it costs.
static float whole_cost(const Round *w, const Chain *c, const Floats *may, const float *by, float swing, V3 *at, float *off) {
    Turn t = {{v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), v3(0.f, 0.f, 1.f)}};
    float sum = 0.f, share_ = 0.f, mesh;
    V3 end = AT(c->at, 0);
    at[0] = end;
    if (swing != 0.f) t = first_about(&t, aside(c), swing * TURNED);
    for (size_t k = 0; k + 1 < c->n; k++) {
        t = first_about(&t, AT(c->hinge, k), by[k] * TURNED);
        const V3 to = add(end, swung(&t, sub(AT(c->at, k + 1), AT(c->at, k))));
        sum += ease(c, k, by[k], swing, share_, &share_) + cost_of(w, c, may, k, end, to, &mesh);
        at[k + 1] = end = to;
        off[k] = mesh;
    }
    return sum;
}
static int cheaper(const void *a, const void *b) {
    const Way *x = a, *y = b;
    if (x->cost != y->cost) return x->cost < y->cost ? -1 : 1;
    return x->up != y->up ? (x->up < y->up ? -1 : 1) : x->swing != y->swing ? (x->swing < y->swing ? -1 : 1) : (x->by > y->by) - (x->by < y->by);
}
static void close_one(Mem *m, const Round *w, const Chain *c, unsigned threads, float *by, float *swing, V3 *at, float *off, float *was) {
    const size_t links = c->n - 1;
    // Neighbours that lie in one another as they were given, webs and all, may go on doing so.
    Floats may = {0};
    for (size_t i = 0; i < w->held.n; i++) for (size_t k = 0; k < links; k++) {
        const Limb l = limb_of(c, k, AT(c->at, k), AT(c->at, k + 1));
        float in = 0.f;
        for (size_t s = 0; s < SAMPLES; s++) { const float u = place_on(s); in = mostf(in, -(off_limb(&w->held.p[i], lerp(l.a, l.b, u)) - (l.ra + (l.rb - l.ra) * u))); }
        PUSH(m, may, in);
    }
    float none[JOINTS] = {0};
    (void)whole_cost(w, c, &may, none, 0.f, at, was);
    Ways steps[JOINTS] = {0};
    Way start = {.t = {{v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), v3(0.f, 0.f, 1.f)}}, .end = AT(c->at, 0)};
    Ways now = {0};
    PUSH(m, now, start);
    for (size_t k = 0; k < links; k++) {
        const size_t bends = place((double)ceilf((AT(c->hi, k) - AT(c->lo, k)) / (float)STEP)) + 1, swings = !k && c->swing > 0.f ? 2 * place((double)ceilf(c->swing / 8.f)) + 1 : 1;
        Ways next = {0};
        SIZED(m, next, now.n * bends * swings);
        share(next.n, 32, threads, grow_some, &(Grow){w, c, &may, k, &now, next.p, bends, swings});
        qsort(next.p, next.n, sizeof *next.p, cheaper);
        next.n = next.n < KEPT ? next.n : KEPT;
        SPOT(steps, k) = now = next;
    }
    // The best of them made finer, one joint after another by ever smaller steps.
    float best = FLT_MAX;
    for (size_t i = 0; i < now.n && i < 8; i++) {
        float b[JOINTS] = {0}, side = 0.f, o[JOINTS];
        V3 p[JOINTS + 1];
        for (size_t k = links, on = i; k--;) { const Way *x = &AT(SPOT(steps, k), on); b[k] = x->by; side = x->swing; on = x->up; }
        float cost = whole_cost(w, c, &may, b, side, p, o);
        for (float step = (float)STEP / 2.f; step > .1f; step /= 2.f) for (int again = 0, went = 1; went && again < 6; again++) {
            went = 0;
            for (size_t k = 0; k <= links; k++) for (int s = -1; s <= 1; s += 2) {
                float *x = k < links ? &b[k] : &side;
                const float old = *x, lo = k < links ? AT(c->lo, k) : -c->swing, hi = k < links ? AT(c->hi, k) : c->swing;
                *x = withinf(old + step * (float)s, lo, hi);
                if (*x == old) continue;
                const float then = whole_cost(w, c, &may, b, side, p, o);
                if (then < cost) { cost = then; went = 1; } else *x = old;
            }
        }
        if (cost < best) { best = cost; memcpy(by, b, links * sizeof *b); *swing = side; }
    }
    (void)whole_cost(w, c, &may, by, *swing, at, off);
}

static bool place_of(const Tree *p, V3 *o) {
    double x[3];
    if (p->kind != JSON_LIST || p->n != 3) return false;
    for (size_t k = 0; k < 3; k++) if (!jot_f64(p->p[k].is, &x[k]) || !(fabs(x[k]) < 1e9)) return false;
    *o = v3((float)x[0], (float)x[1], (float)x[2]);
    return true;
}
static bool places_of(Mem *m, const Tree *l, V3s *o) {
    if (l->kind != JSON_LIST) return false;
    for (size_t i = 0; i < l->n; i++) { V3 p; if (!place_of(l->p[i].is, &p)) return false; PUSH(m, *o, p); }
    return true;
}
static bool reals_of(Mem *m, const Tree *l, double lo, double hi, Floats *o) {
    if (l->kind != JSON_LIST) return false;
    for (size_t i = 0; i < l->n; i++) { double x; if (!jot_f64(l->p[i].is, &x) || !(x >= lo && x <= hi)) return false; PUSH(m, *o, (float)x); }
    return true;
}
const char *door_grasp(Door *d) {
    Mem *m = d->m;
    const Tree *l = jot_get(d->req, "chains"), *still = jot_get(d->req, "still");
    Chains all = {0};
    if (l->kind != JSON_LIST || !l->n || l->n > CHAINS) return jot_fmt(m, "chains is a list of 1 to %d", (int)CHAINS);
    float longest = 0.f;
    for (size_t i = 0; i < l->n; i++) {
        const Tree *x = l->p[i].is;
        Chain c = {.over = jot_yes(jot_get(x, "over"))};
        double swing = 0.;
        if (x->kind != JSON_OBJECT || !places_of(m, jot_get(x, "at"), &c.at) || c.at.n < 2 || c.at.n > JOINTS) return jot_fmt(m, "chain %zu: at is 2 to %d places [x, y, z]", i, (int)JOINTS);
        c.n = c.at.n;
        if (!reals_of(m, jot_get(x, "r"), 1e-9, 1e6, &c.r) || c.r.n != c.n) return jot_fmt(m, "chain %zu: r is how thick the flesh is round each of its %zu points, over 0", i, c.n);
        if (!places_of(m, jot_get(x, "hinge"), &c.hinge) || c.hinge.n != c.n - 1) return jot_fmt(m, "chain %zu: hinge is a way for each joint but the tip", i);
        if (!reals_of(m, jot_get(x, "lo"), -360., 360., &c.lo) || !reals_of(m, jot_get(x, "hi"), -360., 360., &c.hi) || c.lo.n != c.n - 1 || c.hi.n != c.n - 1) return jot_fmt(m, "chain %zu: lo and hi are degrees for each joint but the tip", i);
        if (jot_f64(jot_get(x, "swing"), &swing) && !(swing >= 0. && swing <= 90.)) return jot_fmt(m, "chain %zu: swing is 0 to 90 degrees", i);
        c.swing = (float)swing;
        float long_ = 0.f;
        for (size_t k = 0; k + 1 < c.n; k++) {
            if (AT(c.lo, k) > AT(c.hi, k)) return jot_fmt(m, "chain %zu: joint %zu bends from %.0f to %.0f degrees, which is no way", i, k, (double)AT(c.lo, k), (double)AT(c.hi, k));
            c.hinge.p[k] = unit(c.hinge.p[k]);
            long_ += len(sub(AT(c.at, k + 1), AT(c.at, k)));
        }
        longest = mostf(longest, long_);
        PUSH(m, all, c);
    }
    Tri3s tris = {0};
    for (size_t i = 0; i < d->in.n; i++) { const Tri3s t = mesh_tri3s(m, d->in.p[i].mesh.at, d->in.p[i].mesh.corners); for (size_t k = 0; k < t.n; k++) PUSH(m, tris, t.p[k]); }
    if (!tris.n) return "the mesh it closes on has no triangles";
    const Bvh tree = bvh_new(m, tris, d->threads);
    const Winding in = winding_new(m, tris, d->threads);
    Round w = {.tree = &tree, .in = &in, .press = withinf((float)door_real(d, "press", .1), 0.f, .5f), .far = longest * 2.f};
    for (size_t i = 0; still->kind == JSON_LIST && i < still->n; i++) {
        V3s at = {0}; Floats r = {0};
        const Tree *x = still->p[i].is;
        if (x->kind != JSON_OBJECT || !places_of(m, jot_get(x, "at"), &at) || !reals_of(m, jot_get(x, "r"), 1e-9, 1e6, &r) || at.n != 2 || r.n != 2) return jot_fmt(m, "still %zu: at is two places, r how thick it is at each", i);
        PUSH(m, w.held, ((Limb){at.p[0], at.p[1], r.p[0], r.p[1]}));
    }
    V3s p = {0};
    Floats off = {0}, was = {0}, turn = {0}, swing = {0}, rest = {0};
    for (size_t i = 0; i < w.held.n; i++) {
        float g = FLT_MAX;
        for (size_t s = 0; s < SAMPLES; s++) { const float u = place_on(s); const Limb *x = &w.held.p[i]; g = leastf(g, off_mesh(&w, lerp(x->a, x->b, u)) - (x->ra + (x->rb - x->ra) * u)); }
        PUSH(m, rest, g);
    }
    for (size_t i = 0; i < all.n; i++) {
        const Chain *c = &all.p[i];
        float by[JOINTS] = {0}, o[JOINTS] = {0}, before[JOINTS] = {0}, side = 0.f;
        V3 at[JOINTS + 1];
        Mem own;
        mem_open(&own);
        close_one(&own, &w, c, d->threads, by, &side, at, o, before);
        mem_close(&own);
        for (size_t k = 0; k < c->n; k++) PUSH(m, p, at[k]);
        for (size_t k = 0; k + 1 < c->n; k++) { PUSH(m, off, o[k]); PUSH(m, was, before[k]); PUSH(m, turn, by[k]); PUSH(m, w.held, limb_of(c, k, at[k], at[k + 1])); }
        PUSH(m, swing, side);
    }
    door_give(d, "p", p.p, p.n, 1, 3, 'f', 4);
    door_give(d, "off", off.p, off.n, 1, 1, 'f', 4);
    door_give(d, "was", was.p, was.n, 1, 1, 'f', 4);
    door_give(d, "turn", turn.p, turn.n, 1, 1, 'f', 4);
    door_give(d, "swing", swing.p, swing.n, 1, 1, 'f', 4);
    if (rest.n) door_give(d, "still", rest.p, rest.n, 1, 1, 'f', 4);
    return NULL;
}
