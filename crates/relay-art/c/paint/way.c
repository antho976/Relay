// src/tex/way.rs in C: lines of a recipe laid on a model's surface, and which way the grain runs on each piece of a layout.
#include "paint/way.h"
#include <float.h>
#include "base/eight.h"
#include "base/sort.h"
#include "paint/paint.h"

/// Under what lies over it, a line is looked for this far, in metres: a suit under a cape.
#define UNDER 0.06f
/// Layers of one thing nearer than this to each other are one: the outer of them wears the line.
#define LAYERS 0.02f
/// The cosine of the turn from which on a corner is meant.
#define SHARP 0.62f

typedef struct { const Bvh *all, *own; float far; V3 lo; } Ground;
/// A place found, or none.
typedef struct { bool is; V3 p, n; float far; } Laying;
LIST(Laying, Layings);
LIST(uint64_t, Ranks);
LIST(size_t, Told);

static bool same3(D3 a, D3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }
bool way_same(const PaintWay *a, const PaintWay *b) {
    if (a->of.n != b->of.n) return false;
    for (size_t i = 0; i < a->of.n; i++) {
        const Strand *x = &a->of.p[i], *y = &b->of.p[i];
        if (x->n != y->n) return false;
        for (size_t k = 0; k < x->n; k++) {
            const On *p = &x->p[k], *q = &y->p[k];
            if (p->out != q->out || p->seen != q->seen || !same3(p->at, q->at) || ((p->out || p->seen) && !same3(p->dir, q->dir))) return false;
        }
    }
    return true;
}

static V3 faced(const Bvh *b, uint32_t t) { Tri3 x = AT(b->tris, t); return unit(cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0]))); }
static Laying ground_near(const Ground *g, V3 p) {
    Near n, o;
    Laying no = {0};
    if (!bvh_nearest(g->all, p, g->far * 2.f + len(sub(p, g->lo)), &n)) return no;
    if (!g->own) return (Laying){true, n.at, faced(g->all, n.tri), 0.f};
    if (!bvh_nearest(g->own, n.at, UNDER, &o)) return no;
    return (Laying){true, o.at, faced(g->own, o.tri), 0.f};
}
static Laying ground_through(const Ground *g, V3 o, V3 d) {
    const Bvh *b = g->own ? g->own : g->all;
    float from = 0.f;
    Laying met = {0};
    Hit h;
    while (bvh_ray(b, add(o, mul(d, from)), d, met.is ? LAYERS - (from - met.far) : g->far, &h)) {
        V3 n = faced(b, h.tri);
        // Hundreds of metres out so little more is no more: then to the next number there is, or it meets the same face for ever.
        float on = from + (h.t + 1e-5f);
        from = on > from ? on : nextafterf(from, FLT_MAX);
        // Going out of it, not into the next thing.
        if (dot(n, d) > 0.f) met = (Laying){true, {{0.f, 0.f, 0.f}}, n, from};
    }
    if (met.is) met.p = add(o, mul(d, met.far));
    return met;
}
/// Where it comes out, which way the surface faces there, and how far that was.
static Laying ground_out(const Ground *g, V3 o, V3 d) {
    // A ray exactly on an edge can slip between its two faces, and the middle of a body is all edges.
    Laying l = ground_through(g, o, d);
    return l.is ? l : ground_through(g, add(o, v3(3e-4f, 2e-4f, 3e-4f)), d);
}
bool way_leaves(const Bvh *tree, D3 at, D3 dir, V3 *on, V3 *n) {
    const Box3 box = bvh_box(tree);
    const V3 o = narrow(at);
    const Ground g = {tree, NULL, len(sub(box.hi, box.lo)) + len(sub(o, box.lo)), box.lo};
    const Laying l = ground_out(&g, o, unit(narrow(dir)));
    if (!l.is) return false;
    *on = l.p; *n = l.n;
    return true;
}
bool way_seen(const Bvh *tree, D3 eye, D3 dir, V3 *on, V3 *out) {
    const V3 o = narrow(eye), d = unit(narrow(dir));
    const Box3 box = bvh_box(tree);
    Hit h;
    if (!bvh_ray(tree, o, d, len(sub(box.hi, box.lo)) * 2.f + len(sub(o, box.lo)), &h)) return false;
    *on = add(o, mul(d, h.t));
    *out = faced(tree, h.tri);
    if (dot(*out, d) > 0.f) *out = mul(*out, -1.f);
    return true;
}
/// What a photograph shows there, if that is what wears the line. `far`: from the lens.
static Laying ground_seen(const Ground *g, D3 eye, D3 dir) {
    Laying l = {0};
    if (!way_seen(g->all, eye, dir, &l.p, &l.n)) return l;
    l.far = len(sub(l.p, narrow(eye)));
    l.is = true;
    if (!g->own) return l;
    Near n;
    if (!bvh_nearest(g->own, l.p, g->far * 1e-3f, &n)) return (Laying){0};
    l.p = n.at;
    return l;
}
static Laying put(const Ground *g, const On *o) { return o->seen ? ground_seen(g, o->at, o->dir) : o->out ? ground_out(g, narrow(o->at), unit(narrow(o->dir))) : ground_near(g, narrow(o->at)); }
static bool turns_at(const Layings *at, size_t i, size_t j, size_t k) {
    const Laying *a = &AT(*at, i), *b = &AT(*at, j), *c = &AT(*at, k);
    return a->is && b->is && c->is && dot(unit(sub(b->p, a->p)), unit(sub(c->p, b->p))) < SHARP;
}

/// Walked in small steps, each put on the surface; then eased, since from a little way off the nearest place jumps from fold to fold.
/// Where there is nothing to lie on the line is broken.
Laid way_laid(Mem *m, const PaintWay *way, const Bvh *all, const Bvh *own) {
    Box3 box = bvh_box(all);
    Ground g = {all, own, len(sub(box.hi, box.lo)), box.lo};
    float step = mostf(g.far * 0.005f, 0.002f), from = 0.f;
    Laid o = {.way = way};
    size_t every = 0, lost = 0;
    Mem mem;
    mem_open(&mem);
    Layings at = {0}, had = {0};
    Ranks reach = {0};
    Told told = {0}, looked = {0};
    Flags sharp = {0};
    for (size_t s = 0; s < way->of.n; s++) {
        const Strand *strand = &way->of.p[s];
        at.n = reach.n = told.n = looked.n = 0;
        for (size_t w = 0; w + 1 < strand->n; w++) {
            const On *a = &strand->p[w], *b = a + 1;
            Laying ends[2] = {put(&g, a), put(&g, b)};
            V3 pa = narrow(a->at), pb = narrow(b->at);
            const bool seen = a->seen && b->seen;
            float apart = (a->out || b->out || a->seen || b->seen) && ends[0].is && ends[1].is ? len(sub(ends[1].p, ends[0].p)) : len(sub(pb, pa));
            // On a photograph every other pixel at most: where the surface goes round out of sight a step on it is many in the model.
            const double pixels = seen ? hypot(b->px.c[0] - a->px.c[0], b->px.c[1] - a->px.c[1]) : 0.;
            size_t n = place((double)withinf(ceilf(apart / step), 1.f, 400.f));
            if (seen) n = place(within(most(ceil(pixels / 2.), (double)n), 1., 400.));
            if (!told.n) PUSH(&mem, told, 0);
            PUSH(&mem, told, told.p[told.n - 1] + n);
            for (size_t i = at.n ? 1 : 0; i <= n; i++) {
                float t = (float)i / (float)n;
                Laying l = {0};
                if (seen) {
                    const double u = (double)i / (double)n;
                    const D2 px = {{a->px.c[0] + (b->px.c[0] - a->px.c[0]) * u, a->px.c[1] + (b->px.c[1] - a->px.c[1]) * u}};
                    l = ground_seen(&g, a->at, dadd(a->dir, dmul(dsub(b->dir, a->dir), u)));
                    if (!o.looks++) o.off = o.leap = px;
                    if (!l.is && !o.blind++) o.off = px;
                    // From a near thing to one behind it: five times as far as the pixel goes across, and more than a line is wide.
                    if (l.is && at.n && i && at.p[at.n - 1].is) {
                        const Laying *was = &at.p[at.n - 1];
                        const float across = len(sub(l.p, was->p)), deep = fabsf(l.far - was->far), side = sqrtf(mostf(across * across - deep * deep, 0.f));
                        if (deep > mostf(side * 5.f, step * 2.f)) { if (!o.leaps++) o.leap = px; PUSH(&mem, at, ((Laying){0})); }
                    }
                } else if (a->out && b->out) {
                    l = ground_out(&g, lerp(pa, pb, t), unit(lerp(unit(narrow(a->dir)), unit(narrow(b->dir)), t)));
                    if (l.is) { PUSH(&mem, looked, at.n); PUSH(&mem, reach, (uint64_t)((uint32_t)rank(l.far) ^ 0x80000000u)); }
                } else if (!a->out && !b->out && !a->seen && !b->seen) l = ground_near(&g, lerp(pa, pb, t));
                else if (ends[0].is && ends[1].is) l = ground_near(&g, lerp(ends[0].p, ends[1].p, t));
                PUSH(&mem, at, l);
            }
            if (seen) told.p[told.n - 1] = at.n - 1;         // where it was broken there is one more
        }
        // How far out each was found: a ring round an arm that meets the chest is off the arm there.
        if (reach.n) {
            sort_numbers(reach.p, reach.n);
            int32_t r = (int32_t)((uint32_t)reach.p[reach.n / 2] ^ 0x80000000u);
            float usual;
            r ^= (int32_t)((uint32_t)(r >> 31) >> 1);        // back from its rank
            memcpy(&usual, &r, 4);
            for (size_t i = 0; i < looked.n; i++) if (AT(at, looked.p[i]).far > usual * 3.f) at.p[looked.p[i]].is = false;
        }
        bool near = true;
        for (size_t i = 0; i < strand->n; i++) near &= !strand->p[i].out && !strand->p[i].seen;
        for (size_t i = 0; i + 1 < at.n && near; i++) o.inside |= at.p[i].is && at.p[i + 1].is && dot(at.p[i].n, at.p[i + 1].n) < -0.5f && len(sub(at.p[i].p, at.p[i + 1].p)) > 1e-4f;
        every += at.n;
        for (size_t i = 0; i < at.n; i++) lost += !at.p[i].is;
        // One that comes back to where it began is a ring.
        bool round = at.n > 8 && at.p[0].is && at.p[at.n - 1].is && len(sub(at.p[0].p, at.p[at.n - 1].p)) < step * 0.5f;
        // Where its own places turn sharply, the tip of a thorn, it stays sharp.
        SIZED(&mem, sharp, at.n);
        FILL(sharp, 0);
        for (size_t i = 0; i + 2 < told.n; i++) AT(sharp, told.p[i + 1]) = turns_at(&at, told.p[i], told.p[i + 1], told.p[i + 2]);
        if (round && told.n > 3 && turns_at(&at, told.p[told.n - 2], 0, told.p[1])) sharp.p[0] = sharp.p[at.n - 1] = 1;
        for (size_t first = 0, end; first < at.n; first = end + 1) {
            for (end = first; end < at.n && at.p[end].is;) end++;
            Laying *run = at.p + first;
            const uint8_t *keen = sharp.p + first;
            size_t n = end - first;
            bool ring = round && lost == 0;
            SIZED(&mem, had, n);
            for (int again = 0; again < 3 && n; again++) {
                for (int e = 0; e < 4; e++) {
                    copy(had.p, run, n * sizeof *run);
                    for (size_t i = 1; i + 1 < n; i++) if (!keen[i]) run[i].p = add(mul(had.p[i].p, 0.5f), mul(add(had.p[i - 1].p, had.p[i + 1].p), 0.25f));
                    if (ring && !keen[0]) {
                        run[0].p = add(mul(had.p[0].p, 0.5f), mul(add(had.p[n - 2].p, had.p[1].p), 0.25f));
                        run[n - 1].p = run[0].p;
                    }
                }
                for (size_t i = 0; i < n; i++) { Laying q = ground_near(&g, run[i].p); if (q.is) run[i] = q; }
            }
            for (size_t i = 0; i + 1 < n; i++) {
                float far = len(sub(run[i + 1].p, run[i].p));
                if (far > 1e-7f) PUSH(m, o.segs, (Seg){run[i].p, run[i + 1].p, unit(add(run[i].n, run[i + 1].n)), from, far, (uint32_t)s});
                from += far;
            }
        }
    }
    o.lost = every ? (float)lost / (float)every : 1.f;
    for (size_t i = 0, to; i < o.segs.n; i = to) {
        WayRun r = {.from = (uint32_t)i};
        V3 lo = o.segs.p[i].a, hi = lo;
        for (to = i; to < o.segs.n && to < i + 8 && o.segs.p[to].strand == o.segs.p[i].strand; to++) for (int k = 0; k < 3; k++) {
            lo.c[k] = leastf(lo.c[k], leastf(o.segs.p[to].a.c[k], o.segs.p[to].b.c[k]));
            hi.c[k] = mostf(hi.c[k], mostf(o.segs.p[to].a.c[k], o.segs.p[to].b.c[k]));
        }
        r.many = (uint32_t)(to - i);
        r.mid = lerp(lo, hi, .5f);
        for (size_t k = i; k < to; k++) r.r = mostf(r.r, mostf(len(sub(o.segs.p[k].a, r.mid)), len(sub(o.segs.p[k].b, r.mid))));
        WayLot lot;
        for (size_t k = 0; k < 8; k++) {
            const Seg *s = &o.segs.p[i + k < to ? i + k : to - 1];
            const V3 e = sub(s->b, s->a);
            for (int j = 0; j < 3; j++) { lot.a[j][k] = s->a.c[j]; lot.e[j][k] = e.c[j]; lot.n[j][k] = s->n.c[j]; }
            lot.by[k] = s->along * s->along;
        }
        PUSH(m, o.runs, r);
        PUSH(m, o.lots, lot);
    }
    mem_close(&mem);
    return o;
}

static inline float seg_off(const Seg *s, V3 p, float *t) {
    V3 e = sub(s->b, s->a);
    *t = withinf(dot(sub(p, s->a), e) / (s->along * s->along), 0.f, 1.f);
    V3 d = sub(p, add(s->a, mul(e, *t)));
    return dot(d, d);
}
/// The middle of some places, and how far they go from it.
static float middle(const V3 *p, size_t n, V3 *mid) {
    V3 s = v3(0.f, 0.f, 0.f);
    float r = 0.f;
    for (size_t i = 0; i < n; i++) s = add(s, p[i]);
    *mid = mul(s, 1.f / (float)(n ? n : 1));
    for (size_t i = 0; i < n; i++) r = mostf(r, len(sub(p[i], *mid)));
    return r;
}
LIST(const Seg *, SegRefs);
typedef struct { float d, along, q; const Seg *of; bool behind; } Best;
/// As if it were this much farther: a line on what faces away.
#define ROUND_ 0.06f
/// One more length looked at.
static inline void nearest_of(Best *best, const Seg *s, V3 p, V3 n) {
    float t, d = seg_off(s, p, &t);
    // The far side of a thin thing is not beside the line, however near: only farther round.
    bool behind = dot(s->n, n) < -0.2f;
    if (behind) { float r = sqrtf(d) + ROUND_; d = r * r; }
    // Past a corner both of its sides are as near: the one it lies more squarely beside says which side it is on.
    float tie = best->d * 1e-4f + 1e-12f;
    if (d > best->d + tie) return;
    V3 way = sub(s->b, s->a), e = sub(p, add(s->a, mul(way, t)));
    float q = fabsf(dot(cross(way, s->n), e)) / mostf(s->along * len(e), 1e-12f);
    if (d < best->d - tie || q > best->q) *best = (Best){d, s->from + t * s->along, q, s, behind};
}
static Best pick_plain(const SegRefs *of, V3 p, V3 n) {
    Best best = {1.f, 0.f, 0.f, NULL, false};                // farther from a line than a metre is only far
    for (size_t k = 0; k < of->n; k++) nearest_of(&best, of->p[k], p, n);
    return best;
}
void way_at_plain(const Laid *l, const Batch *b, Offs out) {
    enum { FEW = 16 };
    if (out.n != b->p.n || b->n.n != b->p.n) give_up("a line asked for places without a way out of them");
    Mem mem;
    mem_open(&mem);
    size_t segs = l->segs.n;
    Floats far = {0};
    SegRefs those = {0}, some = {0}, wide_ = {0};
    SIZED(&mem, far, segs);
    SIZED(&mem, those, segs);
    SIZED(&mem, some, segs);
    // Those that can be nearest any of the whole batch, and of them those of a few places.
    V3 mid;
    float t, r = middle(b->p.p, b->p.n, &mid), least_ = FLT_MAX;
    for (size_t i = 0; i < segs; i++) { far.p[i] = seg_off(&l->segs.p[i], mid, &t); least_ = leastf(least_, far.p[i]); }
    float near = sqrtf(least_) + 4.f * r + 1e-4f;
    those.n = 0;
    for (size_t i = 0; i < segs; i++) if (far.p[i] <= near * near) those.p[those.n++] = &l->segs.p[i];
    for (size_t k = 0; k < b->p.n; k += FEW) {
        size_t n = b->p.n - k < FEW ? b->p.n - k : FEW;
        r = middle(b->p.p + k, n, &mid);
        least_ = FLT_MAX;
        for (size_t i = 0; i < those.n; i++) { far.p[i] = seg_off(those.p[i], mid, &t); least_ = leastf(least_, far.p[i]); }
        near = sqrtf(least_) + 2.f * r + 1e-4f;
        some.n = wide_.n = 0;
        for (size_t i = 0; i < those.n; i++) if (far.p[i] <= near * near) some.p[some.n++] = those.p[i];
        for (size_t i = 0; i < n; i++) {
            V3 p = b->p.p[k + i];
            Best best = pick_plain(&some, p, b->n.p[k + i]);
            if (best.behind || !best.of) {
                if (!wide_.n) {
                    least_ = FLT_MAX;
                    for (size_t s = 0; s < segs; s++) least_ = leastf(least_, seg_off(&l->segs.p[s], mid, &t));
                    near = sqrtf(least_) + 2.f * r + ROUND_ + 1e-4f;
                    for (size_t s = 0; s < segs; s++) if (seg_off(&l->segs.p[s], mid, &t) <= near * near) PUSH(&mem, wide_, &l->segs.p[s]);
                }
                best = pick_plain(&wide_, p, b->n.p[k + i]);
            }
            float side = best.of ? dot(cross(sub(best.of->b, best.of->a), best.of->n), sub(p, best.of->a)) : 1.f;
            out.p[k + i] = (Off){sqrtf(best.d), best.along, side < 0.f ? -1.f : 1.f};
        }
    }
    mem_close(&mem);
}

// ---- eight lengths at a time
typedef float E8 __attribute__((vector_size(32)));
typedef uint32_t B8 __attribute__((vector_size(32)));
#define EITHER(m, a, b) ((E8)(((B8)(m) & (B8)(a)) | (~(B8)(m) & (B8)(b))))
/// A run of a line, and which of its lengths count: all ones where one does.
typedef struct { uint32_t run, is[8]; } RunRef;
LIST(RunRef, RunRefs);
#define counts(r) ({ B8 o_; memcpy(&o_, (r)->is, 32); o_; })
/// `seg_off` of a run's lengths; `way`: with what lies behind it that much farther, NULL for none.
HOT void lot_off(const WayLot *r, const V3 *p, const V3 *way, E8 *out) {
    E8 a[3], e[3], d[3], by;
    for (int k = 0; k < 3; k++) { memcpy(&a[k], r->a[k], 32); memcpy(&e[k], r->e[k], 32); d[k] = p->c[k] - a[k]; }
    memcpy(&by, r->by, 32);
    E8 t = (d[0] * e[0] + d[1] * e[1] + d[2] * e[2]) / by;
    t = EITHER(t < 0.f, (E8){0}, EITHER(t > 1.f, 1.f - (E8){0}, t));
    for (int k = 0; k < 3; k++) d[k] = p->c[k] - (a[k] + e[k] * t);
    E8 off = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    if (way) {
        E8 o[3], far = off;
        for (int k = 0; k < 3; k++) memcpy(&o[k], r->n[k], 32);
        // The far side of a thin thing is not beside the line, however near: only farther round.
        const E8 turned = o[0] * way->c[0] + o[1] * way->c[1] + o[2] * way->c[2];
        for (int k = 0; k < 8; k++) far[k] = sqrtf(far[k]);
        off = EITHER(turned < -0.2f, (far + ROUND_) * (far + ROUND_), off);
    }
    *out = off;
}
HOT bool any_of(const B8 *is) { uint64_t two[4]; memcpy(two, is, 32); return two[0] | two[1] | two[2] | two[3]; }
HOT float least_of(const E8 *x) { float o = (*x)[0]; for (int k = 1; k < 8; k++) o = leastf(o, (*x)[k]); return o; }
/// Of some runs the lengths that are no farther from `mid` than the nearest of them and `more`, in their order. `room`: ten numbers a run.
HOT void runs_near_body(const Laid *l, const RunRef *of, size_t n, V3 mid, float more, float *room, RunRef *out, size_t *many) {
    float *low = room, *far = room + n, *known = room + n * 9, least_ = FLT_MAX;
    const float large = len(mid);
    size_t first = 0;
    // None of a run is nearer than its ball. Places are rounded, the more the farther out they lie: a hair less, then.
    for (size_t i = 0; i < n; i++) {
        const WayRun *r = &l->runs.p[of[i].run];
        low[i] = mostf((len(sub(r->mid, mid)) - r->r) * 0.999f - (large + r->r) * 4e-6f - 1e-7f, 0.f);
        known[i] = 0.f;
        if (low[i] < low[first]) first = i;
    }
    #define LOOK(i) do { E8 x_; lot_off(&l->lots.p[of[i].run], &mid, NULL, &x_); const B8 is_ = counts(&of[i]); x_ = EITHER(is_, x_, FLT_MAX - (E8){0}); memcpy(far + (i) * 8, &x_, 32); least_ = leastf(least_, least_of(&x_)); known[i] = 1.f; } while (0)
    if (n) LOOK(first);
    for (size_t i = 0; i < n; i++) if (known[i] == 0.f && !(low[i] * low[i] > least_)) LOOK(i);
    const float near = sqrtf(least_) + more;
    size_t m = 0;
    for (size_t i = 0; i < n; i++) {
        if (low[i] > near) continue;
        if (known[i] == 0.f) LOOK(i);
        E8 x;
        memcpy(&x, far + i * 8, 32);
        const B8 is = (B8)(x <= near * near) & counts(&of[i]);
        if (any_of(&is)) { out[m].run = of[i].run; memcpy(out[m++].is, &is, 32); }
    }
    *many = m;
    #undef LOOK
}
TWICE(runs_near, (const Laid *l, const RunRef *of, size_t n, V3 mid, float more, float *room, RunRef *out, size_t *many), (l, of, n, mid, more, room, out, many))
static inline float tie_of(float d) { return d * 1e-4f + 1e-12f; }           // of two that are as near
/// How far each length of some runs is from `p`, into `out`; which of the runs have any that is no farther than `upto`, for those alone decide.
HOT void runs_off_body(const Laid *l, const RunRef *of, size_t n, V3 p, V3 way, float *out, float *upto, uint32_t *that, size_t *many) {
    E8 all = FLT_MAX - (E8){0};
    for (size_t i = 0; i < n; i++) {
        E8 off;
        lot_off(&l->lots.p[of[i].run], &p, &way, &off);
        const B8 is = counts(&of[i]);
        off = EITHER(is, off, FLT_MAX - (E8){0});
        memcpy(out + i * 8, &off, 32);
        all = EITHER(off < all, off, all);
    }
    float o = least_of(&all);
    // Only what is about as near as the nearest has a say. Where nothing lies for two ties past that, what lies beyond neither wins nor keeps another from it.
    for (int round = 0; round < 8; round++) {
        const float over = o + 2.5f * tie_of(o);
        E8 next = o - (E8){0};
        for (size_t i = 0; i < n; i++) { E8 x; memcpy(&x, out + i * 8, 32); next = EITHER((x <= over) & (x > next), x, next); }
        float most_ = o;
        for (int k = 0; k < 8; k++) most_ = mostf(most_, next[k]);
        if (!(most_ > o)) break;
        o = round == 7 ? FLT_MAX : most_;
    }
    *upto = o;
    size_t m = 0;
    for (size_t i = 0; i < n; i++) { E8 x; memcpy(&x, out + i * 8, 32); const B8 is = (B8)(x <= o); if (any_of(&is)) that[m++] = (uint32_t)i; }
    *many = m;
}
TWICE(runs_off, (const Laid *l, const RunRef *of, size_t n, V3 p, V3 way, float *out, float *upto, uint32_t *that, size_t *many), (l, of, n, p, way, out, upto, that, many))
/// `pick_plain` of the lengths that count.
static Best pick(const Laid *l, const RunRef *of, size_t runs, V3 p, V3 n, float *off, uint32_t *that) {
    Best best = {1.f, 0.f, 0.f, NULL, false};
    float most_;
    size_t many;
    runs_off(l, of, runs, p, n, off, &most_, that, &many);
    for (size_t i = 0; i < many; i++) for (uint32_t k = 0; k < 8; k++) {
        const RunRef *r = &of[that[i]];
        if (r->is[k] && off[that[i] * 8u + k] <= most_) nearest_of(&best, &l->segs.p[l->runs.p[r->run].from + k], p, n);
    }
    return best;
}
void way_at(const Laid *l, const Batch *b, Offs out) {
    enum { FEW = 16 };
    if (out.n != b->p.n || b->n.n != b->p.n) give_up("a line asked for places without a way out of them");
    const size_t runs = l->runs.n;
    Mem mem;
    mem_open(&mem);
    Floats room = {0};
    Ids that = {0};
    RunRefs all = {0}, those = {0}, some = {0}, wide_ = {0};
    SIZED(&mem, room, runs * 10 + 1); SIZED(&mem, that, runs + 1); SIZED(&mem, all, runs); SIZED(&mem, those, runs); SIZED(&mem, some, runs); SIZED(&mem, wide_, runs);
    for (size_t i = 0; i < runs; i++) { all.p[i] = (RunRef){.run = (uint32_t)i}; for (uint32_t k = 0; k < l->runs.p[i].many; k++) all.p[i].is[k] = UINT32_MAX; }
    // Those that can be nearest any of the whole batch, and of them those of a few places.
    V3 mid;
    float r = middle(b->p.p, b->p.n, &mid);
    runs_near(l, all.p, runs, mid, 4.f * r + 1e-4f, room.p, those.p, &those.n);
    for (size_t k = 0; k < b->p.n; k += FEW) {
        const size_t n = b->p.n - k < FEW ? b->p.n - k : FEW;
        r = middle(b->p.p + k, n, &mid);
        runs_near(l, those.p, those.n, mid, 2.f * r + 1e-4f, room.p, some.p, &some.n);
        wide_.n = 0;
        for (size_t i = 0; i < n; i++) {
            const V3 p = b->p.p[k + i], way = b->n.p[k + i];
            Best best = pick(l, some.p, some.n, p, way, room.p, that.p);
            if (best.behind || !best.of) {
                if (!wide_.n) runs_near(l, all.p, runs, mid, 2.f * r + ROUND_ + 1e-4f, room.p, wide_.p, &wide_.n);
                best = pick(l, wide_.p, wide_.n, p, way, room.p, that.p);
            }
            const float side = best.of ? dot(cross(sub(best.of->b, best.of->a), best.of->n), sub(p, best.of->a)) : 1.f;
            out.p[k + i] = (Off){sqrtf(best.d), best.along, side < 0.f ? -1.f : 1.f};
        }
    }
    mem_close(&mem);
}

bool way_stands(const Bvh *tree, D3 at_, D3 up_, const D3 *dir, V3 *on, V3 ways[3]) {
    V3 at = narrow(at_), up = narrow(up_);
    Box3 box = bvh_box(tree);
    Near n;
    if (!bvh_nearest(tree, at, len(sub(box.hi, box.lo)) * 2.f + len(sub(at, box.lo)), &n)) return false;
    V3 z = dir ? unit(v3((float)-dir->c[0], (float)-dir->c[1], (float)-dir->c[2])) : faced(tree, n.tri), flat = cross(up, z);
    if (fabsf(flat.c[0]) < 1e-3f && fabsf(flat.c[1]) < 1e-3f && fabsf(flat.c[2]) < 1e-3f) up = v3(0.f, 1.f, 0.f);
    V3 x = unit(cross(up, z));
    *on = n.at;
    ways[0] = x; ways[1] = cross(z, x); ways[2] = z;
    return true;
}

typedef struct { double t[3][2], area; } Leaning;
LIST(Leaning, Leanings);
V4s paint_turns(Mem *m, const Mesh *mesh, const Layout *layout, Frames frames, const Stuffs *stuffs, const void *found) {
    size_t faces = faces_of(mesh), count = 0;
    if (mesh->corners.n != faces * 3 || layout->piece.n != faces || layout->flat.n != faces * 3) give_up("a layout that is not this model's");
    const Layer *part = mesh_layer(mesh, "part");
    if (part && (part->data.kind != OF_U32 || part->data.u32.n != faces)) part = NULL;
    for (size_t f = 0; f < faces; f++) if (layout->piece.p[f] != NONE && layout->piece.p[f] >= count) count = (size_t)layout->piece.p[f] + 1;
    Mem mem;
    mem_open(&mem);
    Leanings sums = {0};
    SIZED(&mem, sums, count);
    FILL(sums, ((Leaning){0}));
    for (uint32_t f = 0; f < faces; f++) {
        if (layout->piece.p[f] == NONE) continue;
        Leaning *sum = &sums.p[layout->piece.p[f]];
        const uint32_t *v = SPAN(mesh->corners, (size_t)f * 3, 3);
        V3 a = AT(mesh->at, v[0]), b = AT(mesh->at, v[1]), c = AT(mesh->at, v[2]), e = sub(b, a), g = sub(c, a), n = unit(cross(e, g));
        Grain wood;
        const V3 *axes = wood.axes;
        if (!stuffs || !stuffs->grain || !stuffs->grain(found, f, mul(add(add(a, b), c), 1.f / 3.f), n, &wood)) {
            size_t of = part ? part->data.u32.p[f] : 0;
            if (of >= frames.n) continue;
            axes = frames.p[of].axes;
        }
        const V2 *uv = &layout->flat.p[(size_t)f * 3];
        float d[2] = {uv[1].c[0] - uv[0].c[0], uv[1].c[1] - uv[0].c[1]}, h[2] = {uv[2].c[0] - uv[0].c[0], uv[2].c[1] - uv[0].c[1]};
        float ee = dot(e, e), eg = dot(e, g), gg = dot(g, g), det = ee * gg - eg * eg;
        double area = (double)len(face_way(mesh, f));
        if (det <= 1e-20f) continue;
        sum->area += area;
        for (int k = 0; k < 3; k++) {
            float ea = dot(e, axes[k]), ga = dot(g, axes[k]), p = (ea * gg - ga * eg) / det, q = (ga * ee - ea * eg) / det, na = dot(n, axes[k]);
            double x = (double)(p * d[0] + q * h[0]), y = (double)(p * d[1] + q * h[1]), l = x * x + y * y;
            if (l < 1e-18) continue;
            // Twice the angle: a way and its opposite are one grain.
            double w = area * most(1. - (double)(na * na), 0.);
            sum->t[k][0] += w * (x * x - y * y) / l;
            sum->t[k][1] += w * 2. * x * y / l;
        }
    }
    V4s out = {0};
    SIZED(m, out, count);
    for (size_t i = 0; i < count; i++) {
        const Leaning *s = &sums.p[i];
        double much[3];
        for (int k = 0; k < 3; k++) much[k] = hypot(s->t[k][0], s->t[k][1]) / most(s->area, 1e-20);
        int best = 0;
        if (!(much[0] > 0.45)) { for (int k = 1; k < 3; k++) if (much[k] >= much[best]) best = k; if (!(much[best] > 0.1)) best = -1; }
        double turn = best < 0 ? 0. : 0.5 * atan2(s->t[best][1], s->t[best][0]);
        out.p[i] = (V4){{(float)cos(turn), (float)sin(turn), noise_unit(noise_hash((int32_t)i, 1, 13, 5)) * 5.f, noise_unit(noise_hash((int32_t)i, 2, 13, 5)) * 5.f}};
    }
    mem_close(&mem);
    return out;
}
