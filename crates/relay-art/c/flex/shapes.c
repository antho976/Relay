// How clothes lie where the body under them bends far. A bone's share cannot say it: at a raised thigh the shirt's tail is pushed up over the
// trousers, and the trousers' own cloth is drawn round the fork. So the garments are settled, all of them together, with hips and knees set at a
// few angles, and what they went from where their bones have them is kept: a shape for each, given by the joints' angles alone, the same in every
// clip. What swings is over another place of the body at each moment whatever its angles are: it is settled at some moments of each clip and goes
// from one to the next.
#include "flex/in.h"

Flags harness_lames(Mem *m, const Figure *f);               // dress/harness.h, whose words are too many here

#define ASIDE 35.f
#define GIVES 1.6f                                           // cloth gives by this much before it draws what is beside it along
#define EVEN 0.3f                                            // how much each point goes with those round it,
#define HELD_EVEN 0.7f                                       // and one of a band, which is stiff
#define HELD_GIVES 0.001f                                    // a band may stand off by this much more than it does at rest
#define ARM_NEAR 0.30f                                       // cloth no further than this from where an arm begins is let go with it
#define DEEP 0.06f                                           // what has a garment over it by no more than this has come through it
#define TURNS_BY 0.5f                                        // cloth whose way out is further round than this once it is settled was turned over
#define LEAST 3e-4f                                          // under this it is not worth a move
#define LEFT 4e-4f                                           // how far off on average is near enough for fewer shapes
enum { HIPS = 6, RAISES = 2, KNEES = 4, TIMES = 60, LOOK = 5, LAST = 8, POSES = 200, SHAPES = 32, SETS = 47 };
static const float AHEAD[HIPS] = {-30.f, 0.f, 30.f, 60.f, 90.f, 120.f}, RAISED[RAISES] = {0.f, 75.f}, KNEE[KNEES] = {0.f, 60.f, 110.f, 140.f};

/// An angle a joint is set at, or two hips together: how much of its shape a pose has goes by how near it is to that.
typedef enum { SET_HIPS, SET_ASIDE, SET_ASTRIDE, SET_KNEE, SET_ARM } SetIs;
typedef struct { SetIs is; size_t i, k; } Set;               // both thighs, by AHEAD; one out to its side, by RAISED; both out at once; a knee, by KNEE; an arm has no
                                                             // shapes of its own, cloth about it is let go only as it lies at some moment
typedef struct { size_t thigh[2], calf[2], hips, arm[2], fore[2]; Pose rest; } Legs;
typedef struct { float ahead[2], aside[2], knee[2]; } Bent;
LIST(Bent, Bents);
LIST(Bents, BentsList);
typedef struct { size_t clip, frame; } Moment;
LIST(Moment, Moments);
typedef struct { Set set; Morph morph; } Shape;
LIST(Shape, Shapes);
typedef struct { size_t look; MoveList moves; } Left;
LIST(Left, Lefts);
typedef struct { V3s by; Flags is; } Offs;                   // how far each point is moved at rest, and whether it is at all

/// The share of each of these angles an angle between two of them has.
static float share_to(const float *knots, size_t i, size_t j, float x) { return mostf(1.f - fabsf(x - knots[i]) / fabsf(knots[j] - knots[i]), 0.f); }
static float shared(const float *knots, size_t n, size_t i, float x) {
    x = withinf(x, knots[0], knots[n - 1]);
    return x < knots[i] && i ? share_to(knots, i, i - 1, x) : x > knots[i] && i + 1 < n ? share_to(knots, i, i + 1, x) : 1.f;
}
static bool legs_of(Mem *m, const Figure *f, Words names, Legs *o) {
    static const char *const T[2] = {"thigh_l", "thigh_r"}, *const C[2] = {"calf_l", "calf_r"}, *const A[2] = {"upperarm_l", "upperarm_r"}, *const E[2] = {"lowerarm_l", "lowerarm_r"};
    for (int i = 0; i < 2; i++) { o->arm[i] = moved_find(names, A[i]); o->fore[i] = moved_find(names, E[i]); }
    for (int i = 0; i < 2; i++) if ((o->thigh[i] = moved_find(names, T[i])) == NO_BONE || (o->calf[i] = moved_find(names, C[i])) == NO_BONE) return false;
    o->hips = f->joints.p[o->thigh[0]].parent;
    if (o->hips == NO_BONE || f->joints.p[o->thigh[1]].parent != o->hips) return false;
    for (int i = 0; i < 2; i++) if (f->joints.p[o->calf[i]].parent != o->thigh[i]) return false;
    o->rest = rig_stands(m, f);
    return true;
}
static V3 leg_down(const Legs *l, int i) { return unit(sub(l->rest.p[l->calf[i]].t, l->rest.p[l->thigh[i]].t)); }
static float leg_out(const Legs *l, int i) { return signf(l->rest.p[l->thigh[i]].t.c[0]); }
/// A joint's turn as it is about the body's own axes, whatever its frame.
static Quat turned_by(const Legs *l, const Figure *f, Pose pose, size_t j, size_t p) {
    const Quat up = l->rest.p[p].r;
    return quat_mul(quat_mul(up, quat_mul(AT(pose, j).r, quat_inv(f->joints.p[j].rest.r))), quat_inv(up));
}
static float is_ahead(V3 d) { return to_degrees(atan2f(-d.c[1], -d.c[2])); }
static float is_aside(V3 d, float out) { return to_degrees(asinf(withinf(d.c[0] * out, -1.f, 1.f))); }
static Bent bent_as(const Legs *l, const Figure *f, Pose pose) {
    Bent b;
    for (int i = 0; i < 2; i++) {
        const V3 was = leg_down(l, i), now = quat_turn(turned_by(l, f, pose, l->thigh[i], l->hips), was);
        const float a = is_ahead(now) - is_ahead(was);
        b.ahead[i] = a > 180.f ? a - 360.f : a < -150.f ? a + 360.f : a;
        b.aside[i] = is_aside(now, leg_out(l, i)) - is_aside(was, leg_out(l, i));
        b.knee[i] = quat_degrees(turned_by(l, f, pose, l->calf[i], l->thigh[i]));
    }
    return b;
}
/// About the hip: out to its side first, then ahead.
static Quat leg_turn(const Legs *l, int i, float ahead, float aside) {
    return quat_mul(quat_axis(v3(1.f, 0.f, 0.f), -to_radians(ahead)), quat_axis(v3(0.f, 1.f, 0.f), -leg_out(l, i) * to_radians(aside)));
}
/// The body as it stands, but for that.
static Pose set_pose(Mem *m, const Legs *l, const Figure *f, Set s) {
    size_t bone[2] = {NO_BONE, NO_BONE};
    Quat by[2] = {STILL, STILL};
    switch (s.is) {
        case SET_HIPS: for (int i = 0; i < 2; i++) { bone[i] = l->thigh[i]; by[i] = leg_turn(l, i, AHEAD[i ? s.k : s.i], 0.f); } break;
        case SET_ASIDE: bone[0] = l->thigh[s.i]; by[0] = leg_turn(l, (int)s.i, RAISED[s.k], ASIDE); break;
        case SET_ASTRIDE: for (int i = 0; i < 2; i++) { bone[i] = l->thigh[i]; by[i] = leg_turn(l, i, RAISED[s.k], ASIDE); } break;
        case SET_ARM: break;
        case SET_KNEE: bone[0] = l->calf[s.i]; by[0] = quat_axis(v3(1.f, 0.f, 0.f), to_radians(KNEE[s.k])); break;
    }
    Pose g = {0};
    Clip c = {.fps = 30.f};
    Pose own = {0};
    for (size_t j = 0; j < f->joints.n; j++) {
        const Joint *x = &f->joints.p[j];
        Trs o = x->parent == NO_BONE ? x->rest : trs_then(&AT(g, x->parent), &x->rest);
        const int t = bone[0] == j ? 0 : bone[1] == j ? 1 : -1;
        if (t >= 0) {
            const Quat up = x->parent == NO_BONE ? STILL : quat_mul(g.p[x->parent].r, quat_inv(l->rest.p[x->parent].r));
            o.r = quat_norm(quat_mul(up, quat_mul(by[t], l->rest.p[j].r)));
        }
        PUSH(m, g, o);
    }
    rig_locals(m, &f->joints, g, &own);
    PUSH(m, c.frames, own);
    rig_drive(m, f, &c);
    return c.frames.p[0];
}
/// All of them, the ones the others are added to first.
static size_t sets_all(Set all[SETS]) {
    size_t n = 0;
    for (size_t l = 0; l < HIPS; l++) for (size_t r = 0; r < HIPS; r++) if (l != 1 || r != 1) all[n++] = (Set){SET_HIPS, l, r};
    for (size_t i = 0; i < 2; i++) {
        for (size_t up = 0; up < RAISES; up++) all[n++] = (Set){SET_ASIDE, i, up};
        for (size_t k = 1; k < KNEES; k++) all[n++] = (Set){SET_KNEE, i, k};
    }
    for (size_t up = 0; up < RAISES; up++) all[n++] = (Set){SET_ASTRIDE, 0, up};
    return n;
}
static float goes_out(const Bent *b, size_t i, size_t up) { return withinf(b->aside[i] / ASIDE, 0.f, 1.3f) * shared(RAISED, RAISES, up, b->ahead[i]); }
static float set_much(Set s, const Bent *b) {
    switch (s.is) {
        case SET_HIPS: return shared(AHEAD, HIPS, s.i, b->ahead[0]) * shared(AHEAD, HIPS, s.k, b->ahead[1]);
        case SET_ASIDE: return goes_out(b, s.i, s.k);
        case SET_ASTRIDE: return leastf(goes_out(b, 0, s.k), 1.f) * leastf(goes_out(b, 1, s.k), 1.f);
        case SET_ARM: return 0.f;
        default: return shared(KNEE, KNEES, s.k, b->knee[s.i]);
    }
}
/// How much of what is at a place at rest is let go: about the joint, and none of it further off.
static float set_goes(Set s, const Legs *l, V3 p, float k) {
    if (s.is == SET_KNEE) return p.c[0] * leg_out(l, (int)s.i) <= 0.f ? 0.f : ease01((0.21f * k - len(sub(p, l->rest.p[l->calf[s.i]].t))) / (0.06f * k));
    if (s.is == SET_ARM) return l->arm[s.i] == NO_BONE ? 0.f : ease01((ARM_NEAR * k - len(sub(p, l->rest.p[l->arm[s.i]].t))) / (0.08f * k));
    const float up = p.c[2] - l->rest.p[l->thigh[0]].t.c[2];
    return ease01((up + 0.36f * k) / (0.08f * k)) * ease01((0.20f * k - up) / (0.08f * k));
}

// ---- settled
/// The nearest of these faces to a point.
static Lain lain_on(V3 p, V3s at, Tris tris, Ids of) {
    Lain o = {0};
    float best = 0.f;
    Tri3 t = {0};
    for (size_t i = 0; i < of.n; i++) {
        const Tri3 x = tri_at(at, AT(tris, of.p[i]));
        const V3 q = nearest_on(p, &x);
        const float d = len(sub(p, q));
        if (!o.is || d < best) { best = d; t = x; o = (Lain){.at = q, .which = of.p[i], .is = true}; }
    }
    if (o.is) o.way = facing(t);
    return o;
}
typedef struct { bool is; Tri on; V3 part, way; } Held;
LIST(Held, Helds);
LIST(Lain, Lains);
typedef struct {
    const Figure *f; const Garment *l; const Tris *tris; bool swing; float k; V3s at, x, was, next, up; Floats goes, free; Bvh low, own; Tri3s lower; Lains lies; Helds holds; Flags has; V3s deeper;
} Settling;
static void lies_some(void *of, size_t from, size_t to) {
    Settling *w = of;
    for (size_t v = from; v < to; v++) {
        const V3 x = w->x.p[v];
        Lain n = {0};
        w->lies.p[v] = n;
        if (w->free.p[v] <= 0.f) continue;
        const bool hangs = w->l->swings && w->f->mesh.at.p[w->l->points.p[v]].c[2] < w->l->free;
        if (!hangs) n = lain_on(x, w->at, *w->tris, w->l->on.p[v]);
        w->lies.p[v] = n;
        if ((n.is && dot(sub(x, n.at), n.way) <= 0.f) || (w->swing && !hangs)) continue;
        // Not in what it lay on; but it may have come to another place of the clothes under it.
        Near q;
        if (!bvh_nearest(&w->low, x, (w->swing ? FLEX_SWUNG : DEEP) * w->k, &q)) continue;
        const V3 way = facing(AT(w->lower, q.tri));
        if (dot(sub(x, q.at), way) < 0.f) w->lies.p[v] = (Lain){.at = q.at, .way = way, .is = true};
    }
}
static void holds_some(void *of, size_t from, size_t to) {
    Settling *w = of;
    for (size_t i = from; i < to; i++) {
        const Lid *u = &w->l->under.p[i];
        const V3 p = AT(w->at, u->v);
        w->holds.p[i] = (Held){0};
        if (AT(w->goes, u->v) <= 0.f) continue;
        if (w->l->swings && !u->faces.n) {
            Near q;
            if (!bvh_nearest(&w->own, p, FLEX_SWUNG * w->k, &q)) continue;
            const Tri t = AT(w->l->tris, q.tri);
            const Tri3 t3 = tri_at(w->x, t);
            const V3 n = facing(t3);
            if (dot(n, AT(w->up, u->v)) > 0.3f && !w->l->ends.p[t.v[0]] && !w->l->ends.p[t.v[1]] && !w->l->ends.p[t.v[2]]) w->holds.p[i] = (Held){true, t, part_of(q.at, t3), n};
            continue;
        }
        const Lain q = lain_on(p, w->x, w->l->tris, u->faces);
        if (!q.is) continue;
        // Not one that came out past an end of it.
        const Tri t = w->l->tris.p[q.which];
        const V3 e = sub(p, q.at);
        if (len(sub(e, mul(q.way, dot(e, q.way)))) < 0.004f * w->k) w->holds.p[i] = (Held){true, t, part_of(q.at, tri_at(w->x, t)), q.way};
    }
}
static void even_some(void *of, size_t from, size_t to) {
    Settling *w = of;
    for (size_t v = from; v < to; v++) {
        const Ids n = w->l->round.p[v];
        V3 s = v3(0.f, 0.f, 0.f);
        for (size_t i = 0; i < n.n; i++) s = add(s, sub(AT(w->x, n.p[i]), AT(w->was, n.p[i])));
        const float even = EVEN + (HELD_EVEN - EVEN) * w->l->held.p[v];
        w->next.p[v] = add(w->was.p[v], add(mul(sub(w->x.p[v], w->was.p[v]), 1.f - even), mul(mul(s, 1.f / (float)(n.n ? n.n : 1)), even)));
    }
}
static void deeper_some(void *of, size_t from, size_t to) {
    Settling *w = of;
    for (size_t i = from; i < to; i++) {
        const Lid *u = &w->l->tucked.p[i];
        const V3 p = AT(w->at, u->v);
        w->has.p[i] = 0;
        if (AT(w->goes, u->v) <= 0.f) continue;
        const Lain q = lain_on(p, w->x, w->l->tris, u->faces);
        if (!q.is) continue;
        const float s = dot(sub(p, q.at), q.way);
        if (s > -u->gap) { w->has.p[i] = 1; w->deeper.p[i] = sub(p, mul(q.way, s + u->gap)); }
    }
}
/// A thin face is drawn out many times before any side of it is.
static void draw_in(const Garment *l, V3s x, float k) {
    for (size_t i = 0; i < l->thin.n; i++) {
        const Thin *t = &l->thin.p[i];
        const float s = t->s;
        const V3 e = sub(x.p[t->c], add(mul(x.p[t->a], 1.f - s), mul(x.p[t->b], s)));
        const float n = len(e), most_ = t->off * GIVES + 1.5e-3f * k;
        if (!(n > most_)) continue;
        const V3 d = mul(e, (n - most_) / n * 0.9f / (1.f + (1.f - s) * (1.f - s) + s * s));
        x.p[t->c] = sub(x.p[t->c], d);
        x.p[t->a] = add(x.p[t->a], mul(d, 1.f - s));
        x.p[t->b] = add(x.p[t->b], mul(d, s));
    }
    for (size_t i = 0; i < l->sides.n; i++) {
        const Side_ *t = &l->sides.p[i];
        const V3 e = sub(x.p[t->b], x.p[t->a]);
        const float n = len(e), most_ = t->long_ * GIVES + 5e-4f * k;
        if (!(n > most_)) continue;
        const V3 d = mul(e, (n - most_) / n * 0.45f);
        x.p[t->a] = add(x.p[t->a], d);
        x.p[t->b] = sub(x.p[t->b], d);
    }
}
V3 flex_other_side(V3 p, V3 was, V3 way, V3 to, V3 out, float off, bool *turned) {
    *turned = !(dot(out, way) > TURNS_BY);
    return *turned ? add(p, sub(to, was)) : add(to, mul(out, off));
}
/// The garments that swing, or the others, settled where the body stands at `at`, each on those under it as they went. `goes`: how much of
/// each point may go.
static void settled(Mem *m, const Figure *f, const Tris *tris, const Garments *all, bool swing, V3s at, Floats goes, float k, unsigned threads) {
    Tri3s lower = {0};
    for (size_t g = 0; g < all->n; g++) {
        const Garment *l = &all->p[g];
        if (l->swings != swing) continue;
        Settling w = {.f = f, .l = l, .tris = tris, .swing = swing, .k = k, .at = at, .goes = goes};
        const size_t n = l->points.n;
        if (l->swings) { lower.n = 0; for (size_t t = 0; t < l->low.n; t++) PUSH(m, lower, tri_at(at, tris->p[l->low.p[t]])); }
        if (swing) w.up = flex_outs(m, at, *tris);
        w.lower = lower;
        w.low = bvh_new(m, lower, threads);
        SIZED(m, w.was, n);
        SIZED(m, w.free, n);
        for (size_t v = 0; v < n; v++) { w.was.p[v] = AT(at, l->points.p[v]); w.free.p[v] = AT(goes, l->points.p[v]); }
        w.x = SAME_OF(m, w.was);
        SIZED(m, w.next, n);
        SIZED(m, w.lies, n);
        SIZED(m, w.holds, l->under.n);
        for (int i = 0; i < TIMES; i++) {
            if (i % LOOK == 0) {
                share(n, 64, threads, lies_some, &w);
                Mem own;
                mem_open(&own);
                if (l->swings) w.own = tree_of(&own, w.x, l->tris, threads);
                share(l->under.n, 64, threads, holds_some, &w);
                mem_close(&own);
            }
            // How far it went is evened out along the cloth, but for the last few times.
            if (i + 6 < TIMES) { share(n, 512, threads, even_some, &w); const V3s t = w.x; w.x = w.next; w.next = t; }
            // What is held stays about as near to what is under it as it lay: evened out with the cloth below it a waistband would be carried off the body.
            if (i + 6 < TIMES) for (size_t v = 0; v < n; v++) if (l->held.p[v] > 0.f && w.lies.p[v].is) { const Lain *o = &w.lies.p[v]; const float s = dot(sub(w.x.p[v], o->at), o->way), far = mostf(l->rest.p[v], l->gap.p[v]) + HELD_GIVES * k; if (s > far) w.x.p[v] = add(w.x.p[v], mul(o->way, (far - s) * l->held.p[v])); }
            for (size_t v = 0; v < n; v++) if (w.lies.p[v].is) { const Lain *o = &w.lies.p[v]; const float s = dot(sub(w.x.p[v], o->at), o->way), gap = l->gap.p[v]; if (s < gap) w.x.p[v] = add(w.x.p[v], mul(o->way, gap - s)); }
            for (size_t u = 0; u < l->under.n; u++) {
                const Held *h = &w.holds.p[u];
                if (!h->is) continue;
                const float gap = l->under.p[u].gap, s = dot(sub(way_at(w.x, h->on, h->part), at.p[l->under.p[u].v]), h->way);
                if (s >= gap) continue;
                const float *p = h->part.c, sum = -0.f + p[0] * p[0] + p[1] * p[1] + p[2] * p[2];
                for (int c = 0; c < 3; c++) { V3 *o = &w.x.p[h->on.v[c]]; *o = add(*o, mul(h->way, (gap - s) * p[c] / sum)); }
            }
            for (int q = 0; q < (i + 1 == TIMES ? LAST : 1); q++) draw_in(l, w.x, k);
        }
        const V3s way = flex_outs(m, w.was, l->tris);
        for (size_t v = 0; v < n; v++) {
            V3 *x = &w.x.p[v];
            *x = sub(*x, mul(way.p[v], mostf(dot(sub(*x, w.was.p[v]), way.p[v]), 0.f) * l->lid.p[v]));
            if (swing) { const V3 d = sub(*x, w.was.p[v]); const float most_ = 1.5f * FLEX_SWUNG * k; if (len(d) > most_) *x = add(w.was.p[v], mul(d, most_ / len(d))); }
            // What is further off stays where its bones have it.
            if (w.free.p[v] < 1.f) *x = add(w.was.p[v], mul(sub(*x, w.was.p[v]), w.free.p[v]));
            at.p[l->points.p[v]] = *x;
        }
        // The other side keeps as far off as it lay, along the cloth's own way out.
        const V3s out = flex_outs(m, w.x, l->tris);
        for (size_t i = 0; i < l->with.n; i++) {
            const With *o = &l->with.p[i];
            const V3 to = way_at(w.x, o->on, o->part), along = add(at.p[o->point], sub(to, way_at(w.was, o->on, o->part)));
            at.p[o->point] = along;
            if (o->goes) continue;
            float so = -0.f;
            bool turned;
            const V3 there = flex_other_side(at.p[o->point], way_at(w.was, o->on, o->part), unit(way_at(way, o->on, o->part)), to, unit(way_at(out, o->on, o->part)), o->off, &turned);
            for (int c = 0; c < 3; c++) so += w.free.p[o->on.v[c]] * o->part.c[c];
            at.p[o->point] = add(along, mul(sub(there, along), so));
        }
        Flags mine = {0};
        ZEROES(m, mine, at.n);
        for (size_t v = 0; v < n; v++) mine.p[l->points.p[v]] = 1;
        for (int q = 0; q < LAST; q++) for (size_t i = 0; i < l->seams.n; i++) {
            const Side_ *s = &l->seams.p[i];
            const float a = mine.p[s->a] ? 0.f : 1.f, b = mine.p[s->b] ? 0.f : 1.f, most_ = s->long_ * GIVES + 5e-4f * k;
            const V3 e = sub(at.p[s->b], at.p[s->a]);
            const float far = len(e);
            if (!(far > most_)) continue;
            const V3 d = mul(e, (far - most_) / far / (a + b));
            at.p[s->a] = add(at.p[s->a], mul(d, a));
            at.p[s->b] = sub(at.p[s->b], mul(d, b));
        }
        SIZED(m, w.deeper, l->tucked.n);
        SIZED(m, w.has, l->tucked.n);
        share(l->tucked.n, 64, threads, deeper_some, &w);
        for (size_t i = 0; i < l->tucked.n; i++) if (w.has.p[i]) at.p[l->tucked.p[i].v] = w.deeper.p[i];
        for (size_t t = 0; t < l->tris.n; t++) PUSH(m, lower, tri_at(w.x, l->tris.p[t]));
    }
}
static bool is_past(V3 p, float by, const Lain *q, float k) {
    if (!q->is) return false;
    const V3 e = sub(p, q->at);
    const float s = dot(e, q->way) * by;
    return s > 0.0015f * k && len(sub(e, mul(q->way, s * by))) < 0.004f * k;
}
/// Whether what lies under a garment that does not swing is out of it anywhere, or it is in that, seen or not, by more than a thread.
static bool is_out(Mem *m, const Garments *all, const Tris *tris, V3s at, float k) {
    for (size_t g = 0; g < all->n; g++) {
        const Garment *l = &all->p[g];
        if (l->swings) continue;
        V3s x = {0};
        SIZED(m, x, l->points.n);
        for (size_t v = 0; v < x.n; v++) x.p[v] = AT(at, l->points.p[v]);
        for (size_t i = 0; i < l->under.n; i++) { const V3 p = at.p[l->under.p[i].v]; const Lain q = lain_on(p, x, l->tris, l->under.p[i].faces); if (is_past(p, 1.f, &q, k)) return true; }
        for (size_t v = 0; v < x.n; v++) { const Lain q = lain_on(x.p[v], at, *tris, l->on.p[v]); if (is_past(x.p[v], -1.f, &q, k)) return true; }
    }
    return false;
}

// ---- the shapes
typedef struct { const FollowSim *s; SwingPlaces placed; FollowTurns turns; } Hangs_;
LIST(Hangs_, HangsList);
typedef struct {
    Mem *m; const Figure *f; Legs legs; Tris tris; Garments layers; float k; Floats on_arm; BentsList bent; Shapes shapes; Set *used; size_t *used_at; Shape *made;
    Moments looks, poses; LookWorn eye; LookSide sides[LOOK_SIDES]; Lefts left; MoveList *found; Flags better; HangsList hung; bool plated[2];
    Hoard *hoard; HoardAsk ground, seen; HoardKey of[SETS];   // what all of a hoard's keys here begin with, the same with what one looks by, and what names each of `shapes`
} Flexing;

static Offs offs_none(Mem *m, size_t n) { Offs o = {0}; ZEROES(m, o.by, n); ZEROES(m, o.is, n); return o; }
static void offs_more(Offs *o, MoveList l, float much, bool whole_) {
    for (size_t i = 0; i < l.n; i++) { V3 *x = &AT(o->by, l.p[i].v); o->is.p[l.p[i].v] = 1; *x = add(*x, whole_ ? l.p[i].by : mul(l.p[i].by, much)); }
}
static Offs shapes_at(Mem *m, const Flexing *w, const Bent *b) {
    Offs o = offs_none(m, w->f->mesh.at.n);
    for (size_t i = 0; i < w->shapes.n; i++) { const float a = set_much(w->shapes.p[i].set, b); if (a > 1e-3f) offs_more(&o, w->shapes.p[i].morph.moves, a, false); }
    return o;
}
static V3s put_at(Mem *m, const Figure *f, Xfs by, const Offs *on, Xfs *each) {
    V3s o = {0};
    SIZED(m, o, f->mesh.at.n);
    if (each) SIZED(m, *each, o.n);
    for (size_t v = 0; v < o.n; v++) {
        const Xf x = rig_blend(by, &AT(f->skin, v));
        o.p[v] = xf_point(&x, on->is.p[v] ? add(f->mesh.at.p[v], on->by.p[v]) : f->mesh.at.p[v]);
        if (each) each->p[v] = x;
    }
    return o;
}
/// All that is made in a pose with these shapes on hangs on this, and on what `from` has been told.
static HoardKey known_by(Mem *m, const Flexing *w, const HoardAsk *from, Pose pose, const Bent *b) {
    HoardAsk a = *from;
    flex_say_pose(m, &a, w->f, pose);
    for (size_t i = 0; i < w->shapes.n; i++) { const float much = set_much(w->shapes.p[i].set, b); if (much > 1e-3f) { HOARD_ONE(&a, much); HOARD_ONE(&a, SPOT(w->of, i)); } }
    return hoard_key(&a);
}
/// Moves of points there are, as they lay in a hoard; false: they are not that.
bool flex_moves_kept(Mem *m, ShelfRead r, size_t points, bool *better, MoveList *out) {
    uint8_t is;
    if (!shelf_that(&r, &is, 1) || !SHELF_NEXT(m, &r, *out) || r.n) return false;
    for (size_t i = 0; i < out->n; i++) if (out->p[i].v >= points) return false;
    *better = is != 0;
    return true;
}
static void moves_keep(Mem *m, Hoard *h, const HoardKey *key, bool better, MoveList l) {
    const uint8_t is = better;
    Bytes b = {0};
    SHELF_ONE(m, &b, is);
    SHELF_LIST(m, &b, l);
    hoard_keep(h, key, &b);
}
static bool same_place(V3 a, V3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }
/// What the points went from `was` to `at`, as moves of them at rest.
static void went(Mem *keep, const Flexing *w, Xfs each, V3s at, V3s was, MoveList *o) {
    for (size_t v = 0; v < at.n; v++) {
        if (same_place(at.p[v], was.p[v])) continue;
        const Xf back = trs_invert(&each.p[v]);
        // Between bones that part far a place at rest is next to nothing, and a move there no measure of one here.
        V3 d = sub(xf_point(&back, at.p[v]), xf_point(&back, was.p[v]));
        const float far = 1.5f * len(sub(at.p[v], was.p[v]));
        if (len(d) > far) d = mul(d, far / len(d));
        if (len(d) > LEAST * w->k) PUSH(keep, *o, (Move){(uint32_t)v, d});
    }
}
/// What the clothes go in a pose, from where its bones and these have them. `about`: where they are let go, the most of these.
static MoveList lain(Mem *m, Mem *keep, const Flexing *w, Pose pose, const Offs *on, const Set *about, size_t many) {
    Xfs by = {0}, each = {0};
    Floats goes = {0};
    MoveList o = {0};
    rig_moves(m, w->f, pose, &by);
    const V3s was = put_at(m, w->f, by, on, &each), at = SAME_OF(m, was);
    SIZED(m, goes, at.n);
    for (size_t v = 0; v < at.n; v++) {
        float most_ = 0.f, arm = 0.f;
        for (size_t i = 0; i < many; i++) {
            const float x = set_goes(about[i], &w->legs, w->f->mesh.at.p[v], w->k);
            if (about[i].is == SET_ARM) arm = mostf(arm, x); else most_ = many > 1 ? mostf(most_, x) : x;
        }
        goes.p[v] = mostf(most_ * mostf(1.f - w->on_arm.p[v] / 0.3f, 0.f), arm);
    }
    settled(m, w->f, &w->tris, &w->layers, false, at, goes, w->k, 1);
    went(keep, w, each, at, was, &o);
    return o;
}
static const char *fold_name(Mem *m, size_t n) { return rig_words(m, "%s%02zu", MEND_NAME, n + 1); }
static void shape_some(void *of, size_t from, size_t to) {
    Flexing *w = of;
    for (size_t i = from; i < to; i++) {
        Mem mem, *m = &mem;
        mem_open(m);
        const Pose pose = set_pose(m, &w->legs, w->f, w->used[i]);
        const Bent b = bent_as(&w->legs, w->f, pose);
        MoveList l = {0};
        HoardKey key;
        ShelfRead there;
        bool had = false, better;
        if (w->hoard) {
            HoardAsk a = w->ground;
            const uint64_t set[3] = {w->used[i].is, w->used[i].i, w->used[i].k};
            HOARD_ONE(&a, set);
            key = known_by(m, w, &a, pose, &b);
            had = hoard_had(w->hoard, &key, &there) && flex_moves_kept(w->m, there, w->f->mesh.at.n, &better, &l);
        }
        if (!had) {
            const Offs on = shapes_at(m, w, &b);
            l = lain(m, w->m, w, pose, &on, &w->used[i], 1);
            if (w->hoard) moves_keep(m, w->hoard, &key, true, l);
        }
        w->made[i] = (Shape){w->used[i], {fold_name(w->m, w->used_at[i]), l}};
        mem_close(m);
    }
}
/// Whether an arm goes up from its shoulder, so that cloth about it is let go: not under a plate, which that would come up through.
static bool arm_up(const Flexing *w, Xfs by, size_t i) {
    const size_t up = w->legs.arm[i], fore = w->legs.fore[i];
    if (up == NO_BONE || fore == NO_BONE || w->plated[i]) return false;
    return xf_point(&AT(by, up), AT(w->legs.rest, fore).t).c[2] > xf_point(&AT(by, up), AT(w->legs.rest, up).t).c[2];
}
static void look_some(void *of, size_t from, size_t to) {
    Flexing *w = of;
    Set about[5] = {{SET_HIPS, 0, 0}, {SET_KNEE, 0, 1}, {SET_KNEE, 1, 1}};
    for (size_t n = from; n < to; n++) {
        const Moment at = w->looks.p[n];
        const Pose pose = AT(AT(w->f->clips, at.clip).frames, at.frame);
        Mem mem, *m = &mem;
        mem_open(m);
        HoardKey key;
        ShelfRead there;
        if (w->hoard) {
            MoveList l;
            bool better;
            key = known_by(m, w, &w->seen, pose, &w->bent.p[at.clip].p[at.frame]);
            if (hoard_had(w->hoard, &key, &there) && flex_moves_kept(w->m, there, w->f->mesh.at.n, &better, &l)) {
                w->better.p[n] = better;
                w->found[n] = l;
                mem_close(m);
                continue;
            }
        }
        Offs on = shapes_at(m, w, &w->bent.p[at.clip].p[at.frame]);
        Xfs by = {0};
        rig_moves(m, w->f, pose, &by);
        const V3s x = put_at(m, w->f, by, &on, NULL);
        const float was = is_out(m, &w->layers, &w->tris, x, w->k) ? poke_bare(m, w->f, &w->eye, w->sides, LOOK_SIDES, x) : 0.f;
        if (was > 0.f) {
            size_t many = 3;
            for (size_t i = 0; i < 2; i++) if (arm_up(w, by, i)) about[many++] = (Set){SET_ARM, i, 0};
            const MoveList l = lain(m, m, w, pose, &on, about, many);
            offs_more(&on, l, 1.f, true);
            // Only one that betters it.
            if (poke_bare(m, w->f, &w->eye, w->sides, LOOK_SIDES, put_at(m, w->f, by, &on, NULL)) < was * 0.7f) { w->better.p[n] = 1; for (size_t i = 0; i < l.n; i++) PUSH(w->m, w->found[n], l.p[i]); }
        }
        if (w->hoard) moves_keep(m, w->hoard, &key, w->better.p[n], w->found[n]);
        mem_close(m);
    }
}
/// The frame of the moment before one, and that after it, in the same clip; NO_BONE for none.
static size_t beside_it(const Moments *l, size_t n, int by) {
    const size_t o = by < 0 ? n - 1 : n + 1;                 // (before the first: past the end)
    return o < l->n && l->p[o].clip == l->p[n].clip ? l->p[o].frame : NO_BONE;
}
/// How much of a shape made for frame `at` another has, that goes to nothing by the ones before and after it.
static float fades(size_t j, size_t at, size_t to) { return to == NO_BONE ? 0.f : mostf(1.f - ((float)j - (float)at) / ((float)to - (float)at), 0.f); }
static float rounded(float x, float by) { return roundf(x * by) / by; }

/// All that is on at a frame, but for what swings.
static Offs all_on(Mem *m, const Flexing *w, Moment at) {
    Offs o = shapes_at(m, w, &w->bent.p[at.clip].p[at.frame]);
    for (size_t i = 0; i < w->left.n; i++) {
        const Moment of = w->looks.p[w->left.p[i].look];
        if (of.clip != at.clip) continue;
        const float much = at.frame == of.frame ? 1.f : fades(at.frame, of.frame, beside_it(&w->looks, w->left.p[i].look, at.frame < of.frame ? -1 : 1));
        if (much > 0.f) offs_more(&o, w->left.p[i].moves, much, false);
    }
    return o;
}
typedef struct { V3 d; float n; } Pulled;
LIST(Pulled, Pulleds);
static void swung_some(void *of, size_t from, size_t to) {
    Flexing *w = of;
    const Figure *f = w->f;
    for (size_t i = from; i < to; i++) {
        const Moment now = w->poses.p[i];
        Mem mem, *m = &mem;
        mem_open(m);
        const Offs on = all_on(m, w, now);
        Xfs bones = {0}, each = {0}, turns = {0};
        rig_moves(m, f, f->clips.p[now.clip].frames.p[now.frame], &bones);
        const V3s was = put_at(m, f, bones, &on, &each), at = SAME_OF(m, was);
        for (size_t h = 0; h < w->hung.n; h++) {
            const Hangs_ *g = &w->hung.p[h];
            if (now.clip >= g->s->at.n || now.frame >= g->s->at.p[now.clip].n) continue;
            follow_turns_at(m, &g->turns, g->s->rest, g->s->tris, g->s->at.p[now.clip].p[now.frame], 1, &turns);
            for (size_t q = 0; q < g->placed.n; q++) { const SwingPlace *p = &g->placed.p[q]; V3 *x = &AT(at, p->v); *x = add(*x, mul(sub(follow_goes(f->mesh.at.p[p->v], &p->by, turns.p), *x), p->much)); }
        }
        Floats goes = {0};
        SIZED(m, goes, at.n);
        FILL(goes, 1.f);
        settled(m, f, &w->tris, &w->layers, true, at, goes, w->k, 1);
        // How far cloth goes from where its bones have it is a matter of the few points it was simulated as: two places of it that are next to
        // each other never part, however short what is between them, and its hem and lining go with it.
        for (size_t h = 0; h < w->hung.n; h++) {
            const Hangs_ *g = &w->hung.p[h];
            Pulleds few = {0};
            ZEROES(m, few, g->s->rest.n);
            for (size_t q = 0; q < g->placed.n; q++) {
                const SwingPlace *p = &g->placed.p[q];
                const V3 d = sub(AT(at, p->v), was.p[p->v]);
                for (size_t c = 0; c < p->by.n; c++) { Pulled *e = &AT(few, p->by.p[c].v); e->d = add(e->d, mul(d, p->by.p[c].by)); e->n = e->n + p->by.p[c].by; }
            }
            for (size_t q = 0; q < g->placed.n; q++) {
                const SwingPlace *p = &g->placed.p[q];
                V3 d = v3(0.f, 0.f, 0.f), *x = &at.p[p->v];
                float sum = 0.f;
                for (size_t c = 0; c < p->by.n; c++) { const Pulled *e = &few.p[p->by.p[c].v]; d = add(d, mul(e->d, p->by.p[c].by / mostf(e->n, 1e-9f))); sum += p->by.p[c].by; }
                *x = add(*x, mul(sub(add(was.p[p->v], mul(d, 1.f / mostf(sum, 1e-9f))), *x), p->much));
            }
        }
        // Evened out it is in a leg again here and there, by little: clear of that once more.
        if (w->hung.n) settled(m, f, &w->tris, &w->layers, true, at, goes, w->k, 1);
        // Its other side as far off as it lay: moved by itself it would come through where the cloth turns sharply.
        for (size_t g = 0; g < w->layers.n; g++) {
            const Garment *l = &w->layers.p[g];
            if (!l->swings) continue;
            V3s x = {0}, had = {0};
            SIZED(m, x, l->points.n);
            SIZED(m, had, l->points.n);
            for (size_t v = 0; v < x.n; v++) { x.p[v] = at.p[l->points.p[v]]; had.p[v] = was.p[l->points.p[v]]; }
            const V3s out = flex_outs(m, x, l->tris), way = flex_outs(m, had, l->tris);
            bool turned;
            for (size_t q = 0; q < l->with.n; q++) { const With *o = &l->with.p[q]; if (!o->goes) at.p[o->point] = flex_other_side(was.p[o->point], way_at(had, o->on, o->part), unit(way_at(way, o->on, o->part)), way_at(x, o->on, o->part), unit(way_at(out, o->on, o->part)), o->off, &turned); }
        }
        went(w->m, w, each, at, was, &w->found[i]);
        mem_close(m);
    }
}
static void swings_on(Flexing *w, FollowSims sims, size_t first, unsigned threads, Morphs *all, MendAmounts *amounts) {
    Mem *m = w->m;
    const Figure *f = w->f;
    // What swings is laid at these frames where it was simulated, clear of what is under it, and that gives way to it where it is not: what its
    // bones leave of the way there goes into a few shapes for all the clips together.
    for (size_t c = 0; c < f->clips.n; c++) {
        if (!f->clips.p[c].frames.n) continue;
        const size_t last = f->clips.p[c].frames.n - 1;
        size_t n = POSES / f->clips.n;
        n = n < last ? n : last;
        if (!n) n = 1;
        for (size_t i = 0; i <= n; i++) PUSH(m, w->poses, (Moment){c, i * last / n});
    }
    for (size_t s = 0; s < sims.n; s++) if (sims.p[s].is) PUSH(m, w->hung, (Hangs_){&sims.p[s], swing_placed(m, f, s, &sims.p[s], threads), follow_turns(m, sims.p[s].rest, sims.p[s].tris)});
    LIST(MoveList, MoveLists);
    MoveLists far = {0};
    ZEROES(m, far, w->poses.n);
    w->found = far.p;
    share(w->poses.n, 1, threads, swung_some, w);
    Ids where = {0}, who = {0};
    SIZED(m, where, f->mesh.at.n);
    FILL(where, NO_POINT);
    for (size_t i = 0; i < far.n; i++) for (size_t q = 0; q < far.p[i].n; q++) where.p[far.p[i].p[q].v] = 0;
    for (size_t v = 0; v < where.n; v++) if (!where.p[v]) { where.p[v] = (uint32_t)who.n; PUSH(m, who, (uint32_t)v); }
    FrameAts moves = {0}, own = {0};
    FloatsList much = {0};
    ZEROES(m, moves, far.n);
    for (size_t i = 0; i < far.n; i++) { ZEROES(m, moves.p[i], who.n); for (size_t q = 0; q < far.p[i].n; q++) moves.p[i].p[where.p[far.p[i].p[q].v]] = far.p[i].p[q].by; }
    follow_shapes(m, moves, LEFT * w->k, SHAPES, threads, &own, &much);
    for (size_t n = 0; n < own.n; n++) {
        Morph x = {.name = fold_name(m, first + n)};
        for (size_t v = 0; v < who.n; v++) { const V3 d = AT(own.p[n], v); if (len(d) > LEAST * 0.3f * w->k) PUSH(m, x.moves, (Move){who.p[v], d}); }
        for (size_t c = 0, from = 0, to; c < amounts->n; c++, from = to) {
            for (to = from; to < w->poses.n && w->poses.p[to].clip == c; to++) {}
            size_t next = from;
            for (size_t j = 0; j < amounts->p[c].n && to > from; j++) {
                while (next + 1 < to && w->poses.p[next].frame < j) next++;
                const size_t before = next > from ? next - 1 : from, i = w->poses.p[before].frame, o = w->poses.p[next].frame;
                const float a = AT(AT(much, before), n), b = AT(AT(much, next), n);
                PUSH(m, amounts->p[c].p[j], rounded(o <= i || j >= o ? b : a + (b - a) * (float)(j - i) / (float)(o - i), 1e4f));
            }
        }
        PUSH(m, *all, x);
    }
}

void flex_shapes(Mem *m, const Figure *f, FollowSims sims, unsigned threads, Hoard *hoard, Morphs *shapes, MendAmounts *amounts) {
    *shapes = (Morphs){0};
    *amounts = (MendAmounts){0};
    ZEROES(m, *amounts, f->clips.n);
    for (size_t c = 0; c < f->clips.n; c++) ZEROES(m, amounts->p[c], f->clips.p[c].frames.n);
    Flexing w = {.m = m, .f = f, .hoard = hoard};
    const Words names = moved_plains(m, f);
    if (!legs_of(m, f, names, &w.legs)) return;
    const float k = w.k = dress_size(m, f);
    ZEROES(m, w.bent, f->clips.n);
    for (size_t c = 0; c < f->clips.n; c++) for (size_t i = 0; i < f->clips.p[c].frames.n; i++) PUSH(m, w.bent.p[c], bent_as(&w.legs, f, f->clips.p[c].frames.p[i]));
    w.layers = flex_garments(m, f, k, threads);
    if (!w.layers.n) return;
    w.tris = dress_tris(m, &f->mesh);
    // Only those its clips come near to; each has its own name whichever they are.
    Set sets[SETS], now[SETS];
    size_t now_at[SETS];
    bool used[SETS] = {0};
    Shape made[SETS];
    const size_t many = sets_all(sets);
    for (size_t s = 0; s < many; s++) for (size_t c = 0; c < w.bent.n && !used[s]; c++) for (size_t i = 0; i < w.bent.p[c].n && !used[s]; i++) used[s] = set_much(sets[s], &w.bent.p[c].p[i]) > 0.02f;
    // A cuff or a glove that hangs beside a hip does not bend with it. Nor what goes with a lame strapped over it: moved with the bend it would
    // come up through that.
    const Flags arm = cloth_arm_bones(m, f, names), lame = harness_lames(m, f);
    SIZED(m, w.on_arm, f->mesh.at.n);
    for (size_t v = 0; v < w.on_arm.n; v++) {
        const Hang *h = &AT(f->skin, v);
        float s = -0.f;
        for (int i = 0; i < HANGS; i++) s += AT(arm, h->c[i].bone) ? h->c[i].by : AT(lame, h->c[i].bone) ? h->c[i].by * 0.6f : 0.f;
        w.on_arm.p[v] = s;
    }
    const Ids plate = dress_layer(&f->mesh, "plate");
    for (size_t t = 0; t < plate.n; t++) for (int c = 0; plate.p[t] > 0 && c < 3; c++) for (size_t i = 0; i < 2; i++) w.plated[i] |= set_goes((Set){SET_ARM, i, 0}, &w.legs, AT(f->mesh.at, w.tris.p[t].v[c]), k) > 0.f;
    if (hoard) {
        HoardAsk a = hoard_ask("fold");
        HOARD_ONE(&a, k);
        HOARD_LIST(&a, f->mesh.at);
        HOARD_LIST(&a, w.tris);
        hoard_skin(&a, f->skin, (Ids){0});
        HOARD_LIST(&a, w.on_arm);
        flex_say_garments(&a, &w.layers);
        HOARD_ONE(&a, w.legs.arm); HOARD_ONE(&a, w.legs.fore); HOARD_LIST(&a, w.legs.rest); HOARD_ONE(&a, w.plated);
        for (int i = 0; i < 2; i++) { HOARD_ONE(&a, AT(w.legs.rest, w.legs.thigh[i]).t); HOARD_ONE(&a, AT(w.legs.rest, w.legs.calf[i]).t); }
        w.ground = a;
    }
    // Those out to a side are what is left once the thighs' own are on, and those of both sides what is left of that.
    w.used = now;
    w.used_at = now_at;
    w.made = made;
    for (int turn_ = 0; turn_ < 3; turn_++) {
        size_t n = 0;
        for (size_t s = 0; s < many; s++) if (used[s] && (sets[s].is == SET_HIPS ? 0 : sets[s].is == SET_ASTRIDE ? 2 : 1) == turn_) { now[n] = sets[s]; now_at[n++] = s; }
        share(n, 1, threads, shape_some, &w);
        for (size_t i = 0; i < n; i++) {
            if (!made[i].morph.moves.n) continue;
            if (hoard) { HoardAsk a = hoard_ask("shape"); const uint64_t set[3] = {made[i].set.is, made[i].set.i, made[i].set.k}; HOARD_ONE(&a, set); HOARD_LIST(&a, made[i].morph.moves); SPOT(w.of, w.shapes.n) = hoard_key(&a); }
            PUSH(m, w.shapes, made[i]);
        }
    }
    const size_t n = w.shapes.n;
    for (size_t i = 0; i < n; i++) PUSH(m, *shapes, w.shapes.p[i].morph);
    for (size_t c = 0; c < w.bent.n; c++) for (size_t i = 0; i < w.bent.p[c].n; i++) for (size_t s = 0; s < n; s++) PUSH(m, amounts->p[c].p[i], rounded(set_much(w.shapes.p[s].set, &w.bent.p[c].p[i]), 1e3f));
    // What the angles alone leave where one sees it, in a crease of two of them at once or as a back bends too, is settled as it lies then.
    for (size_t c = 0; c < f->clips.n; c++) { const Ats l = poke_stops(m, f->clips.p[c].frames.n); for (size_t i = 0; i < l.n; i++) PUSH(m, w.looks, (Moment){c, l.p[i]}); }
    for (size_t s = 0; s < LOOK_SIDES; s++) w.sides[s] = seem_side(s);
    if (seem_worn(m, f, &w.eye, threads)) {
        LIST(MoveList, MoveLists);
        MoveLists found = {0};
        ZEROES(m, found, w.looks.n);
        ZEROES(m, w.better, w.looks.n);
        w.found = found.p;
        if (hoard) { w.seen = w.ground; HOARD_ONE(&w.seen, "look"); flex_say_eye(&w.seen, &w.eye, f); }
        share(w.looks.n, 1, threads, look_some, &w);
        for (size_t q = 0; q < found.n; q++) {
            if (!w.better.p[q]) continue;
            PUSH(m, w.left, (Left){q, found.p[q]});
            const Moment at = w.looks.p[q];
            for (size_t c = 0; c < amounts->n; c++) for (size_t j = 0; j < amounts->p[c].n; j++)
                PUSH(m, amounts->p[c].p[j], c != at.clip ? 0.f : j == at.frame ? 1.f : rounded(fades(j, at.frame, beside_it(&w.looks, q, j < at.frame ? -1 : 1)), 1e3f));
            PUSH(m, *shapes, (Morph){fold_name(m, many + q), found.p[q]});
        }
    }
    bool any = false;
    for (size_t g = 0; g < w.layers.n; g++) any |= w.layers.p[g].swings;
    if (any) swings_on(&w, sims, many + w.looks.n, threads, shapes, amounts);
}
static void shapes_asked(void *of, Mem *m, const Figure *f, Morphs *shapes, MendAmounts *amounts) { const FlexWith *w = of; flex_shapes(m, f, w->sims, w->threads, w->hoard, shapes, amounts); }
static Ids never_asked(void *of, Mem *m, const Figure *f, Clips clips) { const FlexWith *w = of; return flex_never(m, f, clips, w->threads, w->hoard); }
MendAsk flex_ask(FlexWith *with) { return (MendAsk){with, shapes_asked, never_asked}; }
