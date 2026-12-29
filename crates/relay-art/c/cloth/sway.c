// Cloth on something that moves: the same lengths and bends as the fall's, in the same small steps, but what holds it and what it lies on is
// in another place at each. src/cloth/sway.rs in C.
#include <float.h>
#include "cloth/sway.h"
#include "cloth/in.h"

static const float REACH = 0.14f, CLEAR = 0.05f, FOLD = 0.09f, BURIED = 0.25f;
/// How near one part of the cloth comes to another, and how far apart its points are taken to be.
static const double SELF = 0.007, EACH = 0.03, LAST = 0.05, SEAT = 0.004, LAP[2] = {0.06, 0.09}, NEAR = 0.03, KICK = 0.002, LEAP = 0.03, SOFT = 300.;
enum { ALONE = 1024 };        // fewer points than this are looked at on one thread: to wake another takes longer

typedef struct { V3 p[3]; } Up3;
/// A point against a triangle of the wall, by its corners' shares, for as long as one moment.
typedef struct { uint32_t v, t; double by[3]; bool out, asked; D3 way; Up3 up[2]; } Touch;
typedef struct { Touch h; double d; D3 way; bool is; } Beside;
LIST(Touch, Touches);
LIST(Beside, Besides);

/// Which triangles of a wall meet at each of its points, to know which way it looks there.
typedef struct { Tris tris; Ids from, of; } Round;
static Round round_of(Mem *m, Tris tris, size_t points) {
    Round r = {.tris = tris};
    ZEROED(m, r.from, points + 1);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) AT(r.from, (size_t)AT(tris, t).v[k] + 1)++;
    for (size_t i = 0; i < points; i++) AT(r.from, i + 1) += AT(r.from, i);
    Ids at = COPY_OF(m, r.from);
    ZEROED(m, r.of, tris.n * 3);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) { uint32_t *a = &AT(at, AT(tris, t).v[k]); AT(r.of, *a) = (uint32_t)t; (*a)++; }
    return r;
}
static D3 across(D3 a, D3 b, D3 c) { return dcross(dsub(b, a), dsub(c, a)); }
static D3 way_at(const Tri3 *t) { return across(wide(t->p[0]), wide(t->p[1]), wide(t->p[2])); }
/// The way the wall `at` looks at the corners of its triangle `t`.
static Up3 looks_at(const Round *r, V3s at, uint32_t t) {
    Up3 o;
    for (int k = 0; k < 3; k++) {
        uint32_t v = AT(r->tris, t).v[k];
        D3 s = d3(0., 0., 0.);
        for (uint32_t i = AT(r->from, v); i < AT(r->from, (size_t)v + 1); i++) { Tri w = AT(r->tris, AT(r->of, i)); s = dadd(s, across(wide(AT(at, w.v[0])), wide(AT(at, w.v[1])), wide(AT(at, w.v[2])))); }
        o.p[k] = thin3(dunit(s));
    }
    return o;
}
static D3 shared(const Up3 *up, const double by[3]) { D3 s = d3(0., 0., 0.); for (int k = 0; k < 3; k++) s = dadd(s, dmul(wide(up->p[k]), by[k])); return s; }

// ------------------------------------------------------------------ what is asked of a wall

/// A wall at one moment. `wide_`: the boxes of its tree hold all that is in them through SOME moments, so they are made again once in so many and not at
/// each, and where its triangles are now is read off its points; else the tree is of this moment. What is asked of either is answered the same.
typedef struct { const Bvh *tree; const Round *round; V3s at; bool wide_; } Walled;
enum { SOME = 16 };
static Tri3 face_of(const Walled *w, uint32_t t) {
    if (!w->wide_) return AT(w->tree->tris, t);
    const Tri v = AT(w->round->tris, t);
    return (Tri3){{AT(w->at, v.v[0]), AT(w->at, v.v[1]), AT(w->at, v.v[2])}};
}
/// The boxes of a wall's tree over where its points are at all of these moments.
static void widened(Bvh *tree, Tris tris, const ClothMoment *const *at, size_t many, V3s *lo, V3s *hi) {
    const size_t points = at[0]->wall.n;
    for (size_t v = 0; v < points; v++) lo->p[v] = hi->p[v] = at[0]->wall.p[v];
    for (size_t i = 1; i < many; i++) {
        const float *p = SPAN(at[i]->wall, 0, points)->c;
        float *l = SPAN(*lo, 0, points)->c, *h = SPAN(*hi, 0, points)->c;
        for (size_t k = 0; k < points * 3; k++) { l[k] = leastf(p[k], l[k]); h[k] = mostf(p[k], h[k]); }
    }
    for (size_t i = tree->nodes.n; i--;) {
        BvhNode *n = &tree->nodes.p[i];
        if (!n->count) { const BvhNode *a = &AT(tree->nodes, n->first), *b = &AT(tree->nodes, n->right); n->lo = lower(a->lo, b->lo); n->hi = upper(a->hi, b->hi); continue; }
        n->lo = v3(FLT_MAX, FLT_MAX, FLT_MAX); n->hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        for (uint32_t k = n->first; k < n->first + n->count; k++) { const Tri t = AT(tris, AT(tree->order, k)); for (int c = 0; c < 3; c++) { n->lo = lower(n->lo, AT(*lo, t.v[c])); n->hi = upper(n->hi, AT(*hi, t.v[c])); } }
    }
}
/// How far a point is from a box, squared, as bvh_nearest has it.
static float gap_of(V3 lo, V3 hi, V3 p) { float g[3]; for (int k = 0; k < 3; k++) { g[k] = mostf(p.c[k] - hi.c[k], mostf(lo.c[k] - p.c[k], 0.f)); g[k] *= g[k]; } return g[0] + g[1] + g[2]; }
typedef struct { uint32_t node; float at; } Ahead;
/// bvh_nearest, of a wall whose boxes are wide: of triangles just as near the one in the leftmost leaf, and in it the last.
static bool nearest_in(const Walled *w, V3 p, float far, Near *out) {
    if (!w->wide_) return bvh_nearest(w->tree, p, far, out);
    const Bvh *b = w->tree;
    if (!b->nodes.n) return false;
    Ahead stack[128];
    float far2 = far * far;
    uint32_t leaf = 0, at = 0;
    bool any = false;
    stack[0] = (Ahead){0, gap_of(b->nodes.p[0].lo, b->nodes.p[0].hi, p)};
    for (size_t n = 1; n;) {
        const Ahead l = SPOT(stack, --n);
        if (l.at > far2) continue;
        const BvhNode *x = &AT(b->nodes, l.node);
        if (x->count) {
            // Of this moment's own box first, as it would have been.
            Tri3 of[16];
            const uint32_t many = x->count < 16 ? x->count : 16;
            V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
            for (uint32_t k = 0; k < many; k++) { of[k] = face_of(w, AT(b->order, x->first + k)); for (int c = 0; c < 3; c++) { lo = lower(lo, of[k].p[c]); hi = upper(hi, of[k].p[c]); } }
            if (x->count <= 16 && gap_of(lo, hi, p) > far2) continue;
            for (uint32_t k = x->first; k < x->first + x->count; k++) {
                const uint32_t t = AT(b->order, k);
                const Tri3 f = k - x->first < many ? of[k - x->first] : face_of(w, t);
                const V3 q = nearest_on(p, &f), d = sub(q, p);
                const float d2 = dot(d, d);
                if (!(d2 < far2 || (d2 == far2 && (!any || x->first < leaf || (x->first == leaf && k > at))))) continue;
                far2 = d2; leaf = x->first; at = k; any = true;
                *out = (Near){sqrtf(d2), q, t};
            }
            continue;
        }
        const BvhNode *f = &AT(b->nodes, x->first), *r = &AT(b->nodes, x->right);
        const Ahead a = {x->first, gap_of(f->lo, f->hi, p)}, c = {x->right, gap_of(r->lo, r->hi, p)};
        const bool left = a.at <= c.at;
        const Ahead second = left ? c : a, first = left ? a : c;
        if (second.at <= far2) { SPOT(stack, n) = second; n++; }
        if (first.at <= far2) { SPOT(stack, n) = first; n++; }
    }
    return any;
}
/// The first triangle a ray meets within `far` of where it starts. In a wall whose boxes are wide: of all that are so near, by a tree of them alone.
static bool ray_in(const Walled *w, V3 o, V3 d, float far, Hit *out) {
    if (!w->wide_) return bvh_ray(w->tree, o, d, far, out);
    const Bvh *b = w->tree;
    if (!b->nodes.n) return false;
    // The box round all of the ray: short as it is, that is as good as asking each box where the ray goes in.
    V3 lo = lower(o, add(o, mul(d, far))), hi = upper(o, add(o, mul(d, far)));
    for (int k = 0; k < 3; k++) { lo.c[k] -= 1e-4f; hi.c[k] += 1e-4f; }
    uint32_t stack[128];
    bool met = false;
    stack[0] = 0;
    for (size_t n = 1; n;) {
        const BvhNode *x = &AT(b->nodes, SPOT(stack, --n));
        if (x->lo.c[0] > hi.c[0] || x->hi.c[0] < lo.c[0] || x->lo.c[1] > hi.c[1] || x->hi.c[1] < lo.c[1] || x->lo.c[2] > hi.c[2] || x->hi.c[2] < lo.c[2]) continue;
        if (!x->count) { SPOT(stack, n) = x->right; n++; SPOT(stack, n) = x->first; n++; continue; }
        for (uint32_t k = x->first; k < x->first + x->count; k++) {
            // One triangle is a tree too, and is met as any other.
            const uint32_t t = AT(b->order, k);
            Tri3 f = face_of(w, t);
            uint32_t one = 0;
            BvhNode node = {.lo = lower(lower(f.p[0], f.p[1]), f.p[2]), .hi = upper(upper(f.p[0], f.p[1]), f.p[2]), .count = 1};
            const Bvh alone = {.nodes = {&node, 1, 1}, .order = {&one, 1, 1}, .tris = {&f, 1, 1}};
            Hit h;
            if (bvh_ray(&alone, o, d, far, &h)) { far = h.t; *out = (Hit){h.t, t}; met = true; }
        }
    }
    return met;
}

// ------------------------------------------------------------------ what is near

/// How far a point is off a wall whose nearest place to it is `q`, below zero inside, and the way out. On an edge or a corner the side is
/// told by all the faces that meet there.
static double off(const Walled *w, const Touch *h, D3 p, D3 q, D3 *way) {
    bool inner = h->by[0] > 1e-3 && h->by[1] > 1e-3 && h->by[2] > 1e-3;
    D3 d = dsub(p, q), n;
    double far = dlen(d);
    if (!inner || far < 1e-9) { Up3 up = looks_at(w->round, w->at, h->t); n = dunit(shared(&up, h->by)); }
    if (far < 1e-9) { *way = n; return 0.; }
    if (inner) { const Tri3 f = face_of(w, h->t); n = dunit(way_at(&f)); }
    if (ddot(d, n) > 0.) { *way = dmul(d, 1. / far); return far; }
    *way = dmul(d, -1. / far);
    return -far;
}
/// Where a body folds, a belly on the thighs of one who sits, its skin is inside of it: cloth there comes out where the body ends, and is
/// not held in the fold between two walls that each push it into the other.
static void out_of_fold(const Walled *w, V3 *q, uint32_t *t) {
    const Tri3 f = face_of(w, *t);
    D3 n = dunit(way_at(&f));
    Hit h;
    if (!ray_in(w, thin3(dadd(wide(*q), dmul(n, 0.0005))), thin3(n), FOLD, &h)) return;
    const Tri3 g = face_of(w, h.tri);
    if (!(ddot(dunit(way_at(&g)), n) > 0.1)) return;
    *q = thin3(dadd(wide(*q), dmul(n, 0.0005 + (double)h.t)));
    *t = h.tri;
}
/// A place on a wall's triangle by its corners' shares.
static Touch share_of(const Walled *w, uint32_t v, uint32_t t, D3 q) {
    const Tri3 f = face_of(w, t);
    D3 a = wide(f.p[0]), b = wide(f.p[1]), c = wide(f.p[2]);
    double whole_ = most(dlen(across(a, b, c)), 1e-14);
    return (Touch){.v = v, .t = t, .by = {dlen(across(q, b, c)) / whole_, dlen(across(q, c, a)) / whole_, dlen(across(q, a, b)) / whole_}};
}
/// `hint`: a triangle likely to be near, or NOT_ONE. Nothing further off than that one is looked at, and the answer is the same.
static Beside touch(const Walled *w, uint32_t v, D3 p, float reach, uint32_t hint) {
    Beside o = {0};
    V3 at = thin3(p);
    Near c;
    float far = reach;
    if (hint != NOT_ONE) { const Tri3 f = face_of(w, hint); far = len(sub(nearest_on(at, &f), at)) * 1.0001f + 1e-6f; }
    if (!nearest_in(w, at, leastf(far, reach), &c)) return o;
    V3 q = c.at;
    uint32_t t = c.tri;
    if (c.d < CLEAR) out_of_fold(w, &q, &t);
    o.is = true;
    o.h = share_of(w, v, t, wide(q));
    o.d = off(w, &o.h, p, wide(q), &o.way);
    o.h.out = o.d > 1e-4;
    o.h.way = o.way;
    return o;
}
typedef struct { const ClothLoose *l; const double *free; const D3 *x; const Walled *wall; const Besides *was; Besides out; bool line; } Looks;
static void look_in(void *of, size_t from, size_t to) {
    const Looks *o = of;
    for (size_t i = from; i < to; i++) {
        Beside *out = &AT(o->out, i);
        *out = (Beside){0};
        if (o->free[i] <= 0.) continue;
        const Beside *was = o->was && AT(*o->was, i).is ? &AT(*o->was, i) : NULL;
        *out = touch(o->wall, (uint32_t)i, o->x[i], REACH, was ? was->h.t : NOT_ONE);
        // Off the corner of a jaw or a collar's edge the faces that meet there may have a point in the air behind them. Nothing goes so far in
        // one moment past what pushes it: it is still outside.
        if (out->is && o->line && out->d < 0. && was && was->d > 0. && was->d - out->d > LEAP) { out->way = dmul(out->way, -1.); out->h.out = true; out->h.way = out->way; out->d = -out->d; }
    }
}
/// What each point that is free is near. `was`: what it was near a moment ago, which is not far from that; NULL at first.
static Besides look(Mem *m, const ClothLoose *l, Reals free_, D3s x, const Walled *wall, const Besides *was) {
    Looks o = {.l = l, .free = free_.p, .x = x.p, .wall = wall, .was = was, .line = !l->body->tris.n};
    SIZED(m, o.out, x.n);
    share(x.n, ALONE, l->threads, look_in, &o);
    return o.out;
}
/// The cloth as it is shown: clear of what it lies on at that moment.
static D3s settled(Mem *m, const ClothLoose *l, D3s x, const Besides *near) {
    D3s o = {0};
    for (size_t i = 0; i < x.n; i++) {
        const Beside *n = &AT(*near, i);
        double gap = AT(l->gap, i);
        PUSH(m, o, n->is && fabs(n->d) <= (double)CLEAR && gap > n->d ? dadd(AT(x, i), dmul(n->way, least(gap - n->d, 0.04))) : AT(x, i));
    }
    return o;
}

// ------------------------------------------------------------------ skin that is in the body itself

typedef struct { const ClothLoose *l; const ClothMoment *const *at; const Round *round; Flags *in; } Within;
static void corners_of(Tri3s *to, Tris tris, V3s at) { for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) AT(*to, t).p[k] = AT(at, AT(tris, t).v[k]); }
/// Which points of a body are inside of it: where a thigh comes up into a belly both have skin in the other. Out from such a place the first
/// there is to meet looks the same way.
static void within_in(void *of, size_t from, size_t to) {
    const Within *o = of;
    Mem own;
    mem_open(&own);
    // As a tree over the first moment, which goes along: its branches are that one's.
    Tri3s at = {0};
    SIZED(&own, at, o->l->wall.n);
    corners_of(&at, o->l->wall, o->at[0]->wall);
    Bvh tree = bvh_new(&own, at, 1);
    for (size_t i = from; i < to; i++) {
        V3s wall = o->at[i]->wall;
        corners_of(&at, o->l->wall, wall);
        bvh_moved(&tree, at);
        for (size_t v = 0; v < wall.n; v++) {
            uint32_t a = AT(o->round->from, v), b = AT(o->round->from, v + 1);
            D3 s = d3(0., 0., 0.);
            Hit h;
            for (uint32_t k = a; k < b; k++) s = dadd(s, way_at(&AT(tree.tris, AT(o->round->of, k))));
            D3 n = dunit(s);
            AT(o->in[i], v) = a < b && bvh_ray(&tree, thin3(dadd(wide(AT(wall, v)), dmul(n, 0.001))), thin3(n), BURIED, &h) && ddot(way_at(&AT(tree.tris, h.tri)), n) > 0.;
        }
    }
    mem_close(&own);
}
typedef struct { uint32_t a, b; double d; } Hop;
LIST(Hop, Hops);
static bool lesser(double *deep, const Hop *w) {
    double x = least(deep[w->a], deep[w->b] + w->d), y = least(deep[w->b], deep[w->a] + w->d);
    bool new_ = x < deep[w->a] || y < deep[w->b];
    deep[w->a] = x;
    deep[w->b] = y;
    return new_;
}
static double far_of(const Reals *deep, uint32_t over) { double d = over == NOT_ONE ? 0. : AT(*deep, over); return d > 0. && d < (double)BURIED * 2. ? d : 0.; }
/// How much further than usual each point may go at a moment: as far as it is from the skin it hangs over along that to where it comes out of
/// the fold, and the cloth round it less and less.
static void let_go(const ClothLoose *l, Flags buried, V3s wall, Reals *more) {
    FILL(*more, 0.);
    bool any = false;
    for (size_t i = 0; i < buried.n; i++) any |= AT(buried, i);
    if (!any) return;
    Mem own;
    mem_open(&own);
    Reals deep = {0};
    Hops sides = {0};
    for (size_t i = 0; i < buried.n; i++) PUSH(&own, deep, AT(buried, i) ? MOST : 0.);
    for (size_t t = 0; t < l->wall.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(l->wall, t).v[k], b = AT(l->wall, t).v[(k + 1) % 3];
        if (AT(buried, a) || AT(buried, b)) PUSH(&own, sides, ((Hop){a, b, dlen(dsub(wide(AT(wall, a)), wide(AT(wall, b))))}));
    }
    // Both ways through them by turns: a few times is enough.
    for (int turn = 0; turn < 24; turn++) {
        bool a = false, b = false;
        for (size_t i = 0; i < sides.n; i++) a |= lesser(deep.p, &AT(sides, i));
        for (size_t i = sides.n; i-- > 0;) b |= lesser(deep.p, &AT(sides, i));
        if (!a && !b) break;
    }
    // Out of the crease of a leg that is lifted as it runs cloth finds its way by itself: let go there with every step, a skirt let the thigh
    // through. Only a lap is so deep that what is held to it cannot.
    double lap = 0.;
    for (size_t i = 0; i < l->over.n; i++) lap = most(lap, far_of(&deep, AT(l->over, i)));
    double by = within((lap - LAP[0]) / (LAP[1] - LAP[0]), 0., 1.);
    if (by != 0.) {
        for (size_t i = 0; i < more->n && i < l->over.n; i++) { double d = far_of(&deep, AT(l->over, i)); if (d > 0.) AT(*more, i) = (d + 0.01) * by; }
        for (int turn = 0; turn < 12; turn++) {
            bool again = false;
            for (size_t i = 0; i < l->body->ties.n; i++) {
                const Tie *t = &AT(l->body->ties, i);
                double *a = &AT(*more, t->v[0]), *b = &AT(*more, t->v[1]), d = t->rest * 2.;
                if (*a < *b - d) { *a = *b - d; again = true; }
                if (*b < *a - d) { *b = *a - d; again = true; }
            }
            if (!again) break;
        }
    }
    mem_close(&own);
}
typedef struct { const ClothLoose *l; const ClothMoment *const *at; const Flags *in; Reals *more; } Letting;
static void letting_in(void *of, size_t from, size_t to) { const Letting *o = of; for (size_t i = from; i < to; i++) let_go(o->l, o->in[i], o->at[i]->wall, &o->more[i]); }
/// The tree with only what of a wall is not buried in it: cloth never lies on the rest, and one held to it would be led in with it.
static void bared(Bvh *tree, const Bvh *skin, Tris tris, Flags buried, Tri3s room) {
    for (size_t t = 0; t < tris.n; t++) {
        Tri v = AT(tris, t);
        AT(room, t) = AT(skin->tris, t);
        if (AT(buried, v.v[0]) && AT(buried, v.v[1]) && AT(buried, v.v[2])) for (int k = 0; k < 3; k++) AT(room, t).p[k] = v3(NAN, NAN, NAN);
    }
    bvh_moved(tree, room);
}

// ------------------------------------------------------------------ the sway

/// Which way a wall pushes what touches it: straight off it for what is outside, as from a rim or a corner, whose faces look elsewhere; that
/// turns as the wall does. The wall's way there at the start of the moment, and now.
static D3 face(const Touch *h, D3 was, D3 now) { return dunit(h->out ? dadd(h->way, dsub(now, was)) : now); }
/// How much of a push `deep` out of a wall along `n` is not to send a point on its way: all that would have it leave faster than the wall
/// itself goes there, or than it did.
static D3 unthrown(D3 moved, D3 went, D3 n, double deep) { double was = ddot(moved, n); return dmul(n, most(was + deep - most(ddot(went, n), was), 0.)); }
static D3 mix(V3 a, V3 b, double at) { D3 o; for (int k = 0; k < 3; k++) o.c[k] = (double)a.c[k] + ((double)b.c[k] - (double)a.c[k]) * at; return o; }
static D3 bent(const D3 *x, const Bend *e) { D3 c = d3(0., 0., 0.); for (int k = 0; k < 4; k++) c = dadd(c, dmul(x[e->v[k]], e->w[k])); return c; }
static D3 up_of(const D3 *x, const Bend *e) { D3 a = x[e->v[0]], b = x[e->v[1]], c = x[e->v[2]], d = x[e->v[3]]; return dunit(dadd(across(a, b, c), dcross(dsub(a, b), dsub(d, b)))); }

typedef struct {
    const ClothLoose *l;
    const ClothSewn *b;
    Walled wall;
    const double *w;
    const D3 *x;
    const Besides *near;
    Besides out;
} Middle;
/// Half way along each thread the same as at its ends.
static void mids_in(void *of, size_t from, size_t to) {
    const Middle *o = of;
    for (size_t i = from; i < to; i++) {
        const Tie *t = &AT(o->b->ties, i);
        AT(o->out, i) = (Beside){0};
        if (!(o->w[t->v[0]] + o->w[t->v[1]] > 0.)) continue;
        const Beside *n = &AT(*o->near, t->v[0]);
        AT(o->out, i) = touch(&o->wall, (uint32_t)i, dmul(dadd(o->x[t->v[0]], o->x[t->v[1]]), 0.5), REACH / 2.f, n->is ? n->h.t : NOT_ONE);
    }
}
static void seats_in(void *of, size_t from, size_t to) {
    const Middle *o = of;
    for (size_t i = from; i < to; i++) AT(o->out, i) = o->w[i] > 0. ? touch(&o->wall, (uint32_t)i, o->x[i], CLEAR, NOT_ONE) : (Beside){0};
}
static Touches met_in(Mem *m, Middle *o, size_t n, Job job) {
    Touches all = {0};
    SIZED(m, o->out, n);
    share(n, ALONE, o->l->threads, job, o);
    for (size_t i = 0; i < n; i++) if (AT(o->out, i).is) PUSH(m, all, AT(o->out, i).h);
    return all;
}
/// On which side of a triangle a point is and how far from it.
static double side_of(const Walled *w, uint32_t t, D3 p, D3 *q, double *far) {
    const Tri3 f = face_of(w, t);
    *q = wide(nearest_on(thin3(p), &f));
    *far = dlen(dsub(p, *q));
    return ddot(dsub(p, *q), dunit(way_at(&f)));
}
static void bends_of(const ClothSewn *b, const double *w, Reals *out) {
    for (size_t i = 0; i < b->bends.n; i++) { const Bend *e = &AT(b->bends, i); double s = -0.; for (int k = 0; k < 4; k++) s += e->w[k] * e->w[k] * w[e->v[k]]; AT(*out, i) = s; }
}
static double turned_by(const ClothLoose *l, const Reals *more, size_t i) { return AT(l->free, i) + (more ? AT(*more, i) : 0.); }

static const char *misfit(const ClothLoose *l, D3s x, D3s v, const ClothMoment *const *at, size_t many) {
    const ClothSewn *b = l->body;
    size_t n = x.n;
    if (v.n != n || b->at.n != n || b->mass.n != n || l->free.n != n || l->over.n != n || l->gap.n != n) return "what sways has as many weights, gaps and rooms to go as points";
    for (size_t i = 0; i < b->tris.n; i++) for (int k = 0; k < 3; k++) if (AT(b->tris, i).v[k] >= n) return "a triangle of what sways is of points it has";
    for (size_t i = 0; i < b->ties.n; i++) if (AT(b->ties, i).v[0] >= n || AT(b->ties, i).v[1] >= n) return "a thread of what sways is between points it has";
    for (size_t i = 0; i < b->bends.n; i++) for (int k = 0; k < 4; k++) if (AT(b->bends, i).v[k] >= n) return "a fold of what sways is of points it has";
    for (size_t i = 0; i < many; i++) if (at[i]->stiff.n != n || at[i]->wall.n != at[0]->wall.n) return "at each moment there is a place for each point";
    if (many) for (size_t i = 0; i < l->wall.n; i++) for (int k = 0; k < 3; k++) if (AT(l->wall, i).v[k] >= at[0]->wall.n) return "a triangle of the wall is of points it has";
    if (many) for (size_t i = 0; i < n; i++) if (AT(l->over, i) != NOT_ONE && AT(l->over, i) >= at[0]->wall.n) return "what a point hangs over is a point of the wall";
    return NULL;
}
Why cloth_sway(Mem *mem, const ClothLoose *l, D3s x_, D3s v_, const ClothMoment *const *moments, size_t many, ClothRings *out) {
    *out = (ClothRings){0};
    const char *bad = misfit(l, x_, v_, moments, many);
    if (bad) return bad;
    if (!many) return NULL;
    Mem own, each;
    mem_open(&own);
    mem_open(&each);
    const ClothSewn *b = l->body;
    const size_t n = x_.n;
    D3 *x = x_.p, *v = v_.p;
    const double dt = 1. / (l->rate * (double)l->steps);
    // A line of hair, a strap: a few points far apart, that go round a jaw's corner into it between two moments.
    const bool line = !b->tris.n, care = l->care && !line;
    const V3s first = moments[0]->wall;
    const Round round = round_of(&own, l->wall, first.n);
    // Which of the body's skin is in the body itself at each moment, and how much further each point may go for it.
    LIST(Flags, Within_);
    LIST(Reals, More);
    Within_ within_ = {0};
    More more = {0};
    if (care) {
        for (size_t i = 0; i < many; i++) { Flags f = {0}; Reals r = {0}; SIZED(&own, f, first.n); SIZED(&own, r, n); PUSH(&own, within_, f); PUSH(&own, more, r); }
        Within o = {l, moments, &round, within_.p};
        size_t grain = many / (l->threads ? l->threads : 1);
        share(many, grain > 32 ? grain : 32, l->threads, within_in, &o);
        Letting t = {l, moments, within_.p, more.p};
        share(many, 1, l->threads, letting_in, &t);
    }
    Reals w = {0}, tie_a = {0}, bend_a = {0}, bend_w = {0}, folds = {0}, free_[2] = {0};
    Flags ever = {0};
    Ids held = {0}, last = {0}, loose = {0};
    for (size_t i = 0; i < n; i++) {
        bool is = AT(l->free, i) > 0.;
        for (size_t k = 0; k < more.n && !is; k++) is = AT(AT(more, k), i) > 0.;
        PUSH(&own, ever, is);
        if (is) PUSH(&own, loose, (uint32_t)i);
        PUSH(&own, w, AT(l->free, i) <= 0. ? 0. : 1. / AT(b->mass, i));
        if (AT(w, i) == 0.) PUSH(&own, held, (uint32_t)i);
        PUSH(&own, last, NOT_ONE);
    }
    for (size_t i = 0; i < b->ties.n; i++) PUSH(&own, tie_a, 1. / (AT(b->ties, i).k * dt * dt));
    for (size_t i = 0; i < b->bends.n; i++) PUSH(&own, bend_a, 1. / (AT(b->bends, i).k * dt * dt));
    SIZED(&own, bend_w, b->bends.n);
    bends_of(b, w.p, &bend_w);
    // How much each edge is folded as it lies, the way its two triangles face.
    for (size_t i = 0; i < b->bends.n; i++) PUSH(&own, folds, ddot(bent(b->at.p, &AT(b->bends, i)), up_of(b->at.p, &AT(b->bends, i))));
    D3s was_ = COPY_OF(&own, x_), pressed = {0}, lies = {0};
    D3 *was = was_.p;
    ZEROED(&own, pressed, n);
    // One tree over the wall, which goes along with it: a moment's end is the next one's start. With all of its skin beside it, to tell which
    // of that is in the body itself as it sits.
    Tri3s room = {0};
    SIZED(&own, room, l->wall.n);
    corners_of(&room, l->wall, first);
    Bvh wall = bvh_new(&own, room, l->threads), skin = {0};
    if (care) { skin = bvh_new(&own, room, l->threads); bared(&wall, &skin, l->wall, AT(within_, 0), room); }
    // Where not all of it is asked of each moment, its boxes are made for some moments at once.
    V3s lo = {0}, hi = {0};
    if (!care) { SIZED(&own, lo, first.n); SIZED(&own, hi, first.n); widened(&wall, l->wall, moments, many < SOME ? many : SOME, &lo, &hi); }
    Walled now_ = {&wall, &round, first, !care};
    // Its own layers keep their sides, as it folds between two legs or is blown against itself. Only what is free of it: a sleeve goes where its
    // arm does, through a coat's skirt as the hand in it.
    Tris folded = {0};
    Ids place_ = {0};
    ZEROED(&own, place_, n);
    for (size_t i = 0; i < loose.n; i++) { AT(place_, AT(loose, i)) = (uint32_t)i; PUSH(&own, lies, x[AT(loose, i)]); }
    for (size_t i = 0; i < b->tris.n; i++) { Tri t = AT(b->tris, i); if (AT(ever, t.v[0]) && AT(ever, t.v[1]) && AT(ever, t.v[2])) PUSH(&own, folded, ((Tri){{AT(place_, t.v[0]), AT(place_, t.v[1]), AT(place_, t.v[2])}})); }
    ClothKept *layers = folded.n ? cloth_kept(&own, lies, folded, SELF, EACH, l->threads) : NULL;
    // What stands there is looked at by itself: cloth between a seat and who sits on it is near both, and of the two together a point would be
    // pushed off the one, then the other, and through.
    Tris corners = {0};
    V3s stands = {0};
    for (size_t t = 0; t < l->stands.n; t++) { uint32_t c = (uint32_t)t * 3; PUSH(&own, corners, ((Tri){{c, c + 1, c + 2}})); for (int k = 0; k < 3; k++) PUSH(&own, stands, AT(l->stands, t).p[k]); }
    const Bvh seat = bvh_new(&own, l->stands, l->threads);
    const Round seat_round = round_of(&own, corners, stands.n);
    // What each point is near as a moment starts, which is as the one before it ended.
    for (int k = 0; k < 2; k++) SIZED(&own, free_[k], n);
    for (size_t i = 0; i < n; i++) AT(free_[0], i) = turned_by(l, care ? &AT(more, 0) : NULL, i);
    Besides near = look(&own, l, free_[0], x_, &now_, NULL);
    PUSH(mem, *out, settled(mem, l, x_, &near));
    for (size_t k = 0; k + 1 < many; k++) {
        mem_close(&each);
        mem_open(&each);
        const ClothMoment *from = moments[k], *to = moments[k + 1];
        for (size_t i = 0; i < n; i++) for (size_t e = 0; e < 2; e++) AT(free_[e], i) = turned_by(l, care ? &AT(more, k + e) : NULL, i);
        if (care) {
            for (size_t i = 0; i < n; i++) AT(w, i) = AT(free_[0], i) <= 0. && AT(free_[1], i) <= 0. ? 0. : 1. / AT(b->mass, i);
            bends_of(b, w.p, &bend_w);
        }
        // What each point is near, for the whole of this moment: it then goes along with that.
        Touches touches = {0}, mids = {0}, seats = {0};
        for (size_t i = 0; i < n; i++) if (AT(near, i).is) PUSH(&each, touches, AT(near, i).h);
        // Not of a line, whose few points are so far apart that what is between them lies in a neck at rest.
        Middle o = {.l = l, .b = b, .wall = now_, .w = w.p, .x = x, .near = &near};
        if (care) mids = met_in(&each, &o, b->ties.n, mids_in);
        if (l->stands.n) { o.wall = (Walled){&seat, &seat_round, stands, false}; o.out = (Besides){0}; seats = met_in(&each, &o, n, seats_in); }
        // The side each point was last on: a limb that went past it is behind it, not in front.
        if (l->care) for (size_t j = 0; j < touches.n; j++) {
            Touch *h = &AT(touches, j);
            uint32_t i = h->v, *t = &AT(last, i);
            D3 q;
            double far, now = side_of(&now_, h->t, x[i], &q, &far);
            // Beside a face, off its corner, a lock is under its plane and yet outside.
            if (*t != NOT_ONE && now < -0.006 && !(line && h->out) && isfinite(face_of(&now_, *t).p[0].c[0])) {
                (void)side_of(&now_, *t, x[i], &q, &far);
                if (far < LAST) *h = share_of(&now_, i, *t, q);
            } else *t = h->t;
        }
        // How the body as a whole goes: air drags on what goes otherwise. With no sides to blow on, it is carried along by the air itself.
        D3 along = d3(0., 0., 0.);
        if (held.n) {
            for (size_t i = 0; i < held.n; i++) along = dadd(along, dsub(wide(AT(to->stiff, AT(held, i))), wide(AT(from->stiff, AT(held, i)))));
            along = dmul(along, l->rate / (double)held.n);
        }
        if (line) along = l->wind;
        const double slow = exp(-l->air * dt), back = 1. - exp(-l->back * dt);
        for (size_t s = 0; s < l->steps; s++) {
            const double at = (double)(s + 1) / (double)l->steps;
            if (s % 2 == 0) for (size_t f = 0; f < b->tris.n; f++) {
                const uint32_t *t = AT(b->tris, f).v;
                D3 area2 = across(x[t[0]], x[t[1]], x[t[2]]);
                double a = dlen(area2);
                if (a < 1e-14) continue;
                D3 way = dmul(area2, 1. / a);
                double blow = ddot(dsub(l->wind, dmul(dadd(dadd(v[t[0]], v[t[1]]), v[t[2]]), 1. / 3.)), way);
                D3 push = dmul(way, 0.6 * 1.2 * l->blow * blow * fabs(blow) * a * 0.5 / 3. * dt * 2.);
                double hard = dlen(push);
                // Air stops what is thrown at it; it does not throw it back faster than it came.
                for (int e = 0; e < 3; e++) v[t[e]] = dadd(v[t[e]], dmul(push, least(AT(w, t[e]), 0.5 * fabs(blow) / most(hard, 1e-30))));
            }
            copy(was, x, n * sizeof *x);
            for (size_t i = 0; i < n; i++) {
                if (AT(w, i) == 0.) { x[i] = mix(AT(from->stiff, i), AT(to->stiff, i), at); continue; }
                v[i] = dadd(v[i], dmul(to->down, dt));
                if (l->spring > 0.) v[i] = dadd(v[i], dmul(dsub(mix(AT(from->stiff, i), AT(to->stiff, i), at), x[i]), l->spring * dt));
                D3 go = dadd(along, dmul(dsub(v[i], along), slow));
                double fast = dlen(go);
                if (fast > 15.) go = dmul(go, 15. / fast);
                x[i] = dadd(x[i], dmul(go, dt));
            }
            for (size_t i = 0; i < b->ties.n; i++) {
                const Tie *t = &AT(b->ties, i);
                uint32_t p = t->v[0], q = t->v[1];
                double sum = AT(w, p) + AT(w, q);
                D3 d = dsub(x[p], x[q]);
                double long_ = dlen(d);
                if (sum == 0. || long_ < 1e-12) continue;
                double a = long_ < t->rest ? AT(tie_a, i) * SOFT : AT(tie_a, i);
                D3 by = dmul(d, (t->rest - long_) / ((sum + a) * long_));
                x[p] = dadd(x[p], dmul(by, AT(w, p)));
                x[q] = dsub(x[q], dmul(by, AT(w, q)));
            }
            for (size_t i = 0; i < b->bends.n; i++) {
                const Bend *e = &AT(b->bends, i);
                double sum = AT(bend_w, i);
                if (sum == 0.) continue;
                D3 by = dmul(dsub(bent(x, e), dmul(up_of(x, e), AT(folds, i))), -1. / (sum + AT(bend_a, i)));
                for (int c = 0; c < 4; c++) { uint32_t p = e->v[c]; x[p] = dadd(x[p], dmul(by, e->w[c] * AT(w, p))); }
            }
            for (size_t i = 0; i < n; i++) if (AT(w, i) > 0.) {
                D3 stiff = mix(AT(from->stiff, i), AT(to->stiff, i), at), d = dmul(dsub(x[i], stiff), 1. - back);
                double far = dlen(d), furthest = AT(free_[0], i) + (AT(free_[1], i) - AT(free_[0], i)) * at;
                x[i] = dadd(stiff, far > furthest ? dmul(d, furthest / far) : d);
            }
            if (layers && s % 2 == 0) {
                for (size_t i = 0; i < loose.n; i++) AT(lies, i) = x[AT(loose, i)];
                // Put there, not thrown there.
                if (cloth_kept_hold(layers, lies)) for (size_t i = 0; i < loose.n; i++) {
                    uint32_t p = AT(loose, i);
                    D3 d = dsub(AT(lies, i), x[p]);
                    double far = dlen(d);
                    x[p] = AT(lies, i);
                    if (far > KICK / 4.) was[p] = dadd(was[p], dmul(d, 1. - KICK / 4. / far));
                }
            }
            // Off what stands there first: what lies on a body is never pushed into it by a seat.
            if (seats.n) memset(pressed.p, 0, n * sizeof *pressed.p);
            for (size_t j = 0; j < seats.n; j++) {
                Touch *h = &AT(seats, j);
                uint32_t i = h->v;
                if (!h->asked) { h->asked = true; h->up[0] = h->up[1] = looks_at(&seat_round, stands, h->t); }
                D3 up = shared(&h->up[0], h->by), way = face(h, up, up);
                const V3 *t = AT(l->stands, h->t).p;
                D3 d = dsub(x[i], dadd(dadd(dmul(wide(t[0]), h->by[0]), dmul(wide(t[1]), h->by[1])), dmul(wide(t[2]), h->by[2])));
                double deep = SEAT - ddot(d, way);
                if (deep <= 0. || dlen(d) > (double)CLEAR) continue;
                AT(pressed, i) = way;
                x[i] = dadd(x[i], dmul(way, deep));
                D3 slide = dsub(x[i], was[i]);
                slide = dsub(slide, dmul(way, ddot(slide, way)));
                double far = dlen(slide);
                if (far > 1e-12) x[i] = dsub(x[i], dmul(slide, least(0.6 * deep / far, 1.)));
            }
            // The way out at a touch as the wall turns: its corners' shares of the way it looks there.
            for (int kind = 0; kind < 2; kind++) {
                Touches *all = kind ? &touches : &mids;
                for (size_t j = 0; j < all->n; j++) {
                    Touch *h = &AT(*all, j);
                    Tri t = AT(l->wall, h->t);
                    D3 q = d3(0., 0., 0.);
                    for (int e = 0; e < 3; e++) q = dadd(q, dmul(mix(AT(from->wall, t.v[e]), AT(to->wall, t.v[e]), at), h->by[e]));
                    const Tie *thread = kind ? NULL : &AT(b->ties, h->v);
                    const uint32_t i = kind ? h->v : thread->v[0], o_ = kind ? h->v : thread->v[1];
                    const D3 d = dsub(kind ? x[i] : dmul(dadd(x[i], x[o_]), 0.5), q);
                    const double far = dlen(d), gap = kind ? AT(l->gap, i) : least(AT(l->gap, i), AT(l->gap, o_));
                    // A face is a wall only near it: a hem 14 cm under a hip is under the plane of a face there that looks up and back, and would be
                    // thrown up through the air by it. So is the hem of a dress by a heel that comes up beside it.
                    if (far > (kind ? most(gap + NEAR, l->floored ? 0.05 : 0.) : NEAR)) continue;
                    if (!h->asked) { h->asked = true; h->up[0] = looks_at(&round, from->wall, h->t); h->up[1] = looks_at(&round, to->wall, h->t); }
                    D3 now = d3(0., 0., 0.);
                    for (int e = 0; e < 3; e++) now = dadd(now, dmul(mix(h->up[0].p[e], h->up[1].p[e], at), h->by[e]));
                    const D3 way = face(h, shared(&h->up[0], h->by), now);
                    const double deep = gap - ddot(d, way);
                    if (!(deep > 0.)) continue;
                    if (!kind) {
                        D3 by = dmul(way, deep * 0.8), still = dmul(way, most(deep * 0.8 - KICK, 0.));
                        for (int e = 0; e < 2; e++) { uint32_t p = thread->v[e]; if (AT(w, p) > 0.) { x[p] = dadd(x[p], by); was[p] = dadd(was[p], still); } }
                        continue;
                    }
                    D3 went = d3(0., 0., 0.);
                    for (int e = 0; e < 3; e++) went = dadd(went, dmul(dsub(wide(AT(to->wall, t.v[e])), wide(AT(from->wall, t.v[e]))), h->by[e]));
                    went = dmul(went, 1. / (double)l->steps);
                    // Between a knee and the floor it is held fast: pushed out by both it would creep up the leg.
                    if (l->floored && way.c[2] < -0.3 && q.c[2] < l->floor + gap + 0.012 && far < 0.05) { x[i] = d3(was[i].c[0] + went.c[0], was[i].c[1] + went.c[1], l->floor + 0.004); continue; }
                    if (!(far <= gap + NEAR)) continue;
                    const D3 thrown = dsub(x[i], was[i]);
                    x[i] = dadd(x[i], dmul(way, deep));
                    // Brought out from deep in a limb it is put there, not thrown there.
                    if (line) was[i] = dadd(was[i], unthrown(thrown, went, way, deep));
                    else if (l->care && deep > KICK) was[i] = dadd(was[i], dmul(way, deep - KICK));
                    // What rubs goes along with what it rubs on, as much as the push is hard. What is pressed between it and a seat is held fast.
                    const D3 rel = dsub(dsub(x[i], was[i]), went), slide = dsub(rel, dmul(way, ddot(rel, way)));
                    const double slid = dlen(slide), rub = ddot(AT(pressed, i), way) < -0.3 ? 1. : least(0.35 * deep / slid, 1.);
                    if (slid > 1e-12) x[i] = dsub(x[i], dmul(slide, rub));
                }
            }
            if (l->floored) for (size_t i = 0; i < n; i++) if (AT(w, i) > 0.) {
                double deep = l->floor + 0.004 - x[i].c[2];
                if (!(deep > 0.)) continue;
                // It lies there: it hardly slides unless it is pulled.
                D3 slide = d3(x[i].c[0] - was[i].c[0], x[i].c[1] - was[i].c[1], 0.);
                double far = dlen(slide);
                x[i].c[2] += deep;
                if (far > 1e-12) x[i] = dsub(x[i], dmul(slide, least(0.6 * deep / far, 1.)));
            }
            for (size_t i = 0; i < n; i++) v[i] = dmul(dsub(x[i], was[i]), 1. / dt);
            // Shivers between two points die out.
            for (size_t i = 0; i < b->ties.n; i++) {
                uint32_t p = AT(b->ties, i).v[0], q = AT(b->ties, i).v[1];
                double sum = AT(w, p) + AT(w, q);
                if (!(sum > 0.)) continue;
                D3 d = dmul(dsub(v[p], v[q]), 0.03 / sum);
                v[p] = dsub(v[p], dmul(d, AT(w, p)));
                v[q] = dadd(v[q], dmul(d, AT(w, q)));
            }
        }
        // What went through itself all the same, pinched between two legs, is taken apart again.
        if (layers) {
            for (size_t i = 0; i < loose.n; i++) AT(lies, i) = x[AT(loose, i)];
            if (cloth_kept_part(layers, lies, 1)) for (size_t i = 0; i < loose.n; i++) x[AT(loose, i)] = AT(lies, i);
        }
        if (care) { corners_of(&room, l->wall, to->wall); bvh_moved(&skin, room); bared(&wall, &skin, l->wall, AT(within_, k + 1), room); }
        else if ((k + 1) % SOME == 0) widened(&wall, l->wall, moments + k + 1, many - k - 1 < SOME ? many - k - 1 : SOME, &lo, &hi);
        now_.at = to->wall;
        Besides now = look(&each, l, free_[1], x_, &now_, &near);
        copy(near.p, now.p, n * sizeof *near.p);
        PUSH(mem, *out, settled(mem, l, x_, &near));
    }
    mem_close(&each);
    mem_close(&own);
    return NULL;
}

// ------------------------------------------------------------------ a wall that goes along with a clip

/// Where each point that was cleared was when it was last looked at, how far off then, and what it was near.
typedef struct { D3 p; double far; uint32_t t; } Known;
LIST(Known, Knowns);
struct ClothSwept { Mem *m; Bvh tree; Round round; V3s at; Tri3s room; Knowns was; unsigned threads; };
ClothSwept *cloth_swept(Mem *m, V3s at, Tris tris, unsigned threads) {
    ClothSwept *w = ONE(m, ClothSwept);
    *w = (ClothSwept){.m = m, .at = at, .threads = threads};
    SIZED(m, w->room, tris.n);
    corners_of(&w->room, tris, at);
    w->tree = bvh_new(m, w->room, threads);
    w->round = round_of(m, tris, at.n);
    return w;
}
void cloth_swept_goes(ClothSwept *w, V3s at) {
    corners_of(&w->room, w->round.tris, at);
    bvh_moved(&w->tree, w->room);
    w->at = at;
    // What is known of how far off a point is was of the wall where it was.
    for (size_t i = 0; i < w->was.n; i++) AT(w->was, i).far = -MOST;
}
bool cloth_swept_far(const ClothSwept *w, V3 p, float most_, float *out) { Near n; if (!bvh_nearest(&w->tree, p, most_, &n)) return false; *out = n.d; return true; }
typedef struct { const ClothSwept *w; D3s x; Reals out; Knowns was; } Sweep;
static void off_in(void *of, size_t from, size_t to) {
    const Sweep *o = of;
    for (size_t i = from; i < to; i++) { const Walled wall = {&o->w->tree, &o->w->round, o->w->at, false}; Beside n = touch(&wall, (uint32_t)i, AT(o->x, i), CLEAR, NOT_ONE); AT(o->out, i) = n.is ? n.d : (double)CLEAR; }
}
Reals cloth_swept_off(Mem *m, const ClothSwept *w, D3s x) {
    Sweep o = {.w = w, .x = x};
    SIZED(m, o.out, x.n);
    share(x.n, 256, w->threads, off_in, &o);
    return o.out;
}
bool cloth_swept_pinched(const ClothSwept *w, V3 p) {
    Near c;
    Hit h;
    if (!bvh_nearest(&w->tree, p, CLEAR, &c)) return false;
    D3 n = dunit(way_at(&AT(w->tree.tris, c.tri)));
    return bvh_ray(&w->tree, thin3(dadd(wide(c.at), dmul(n, 0.002))), thin3(n), FOLD / 2.f, &h);
}
static void clear_in(void *of, size_t from, size_t to) {
    const Sweep *o = of;
    const Walled wall = {&o->w->tree, &o->w->round, o->w->at, false};
    for (size_t i = from; i < to; i++) {
        double gap = AT(o->out, i);
        Known *was = &AT(o->was, i);
        D3 *p = &AT(o->x, i);
        // As far off as it was, less how far it went since, at the least.
        if (gap < 0. || (was->far > gap && was->far - dlen(dsub(*p, was->p)) > gap)) continue;
        Beside n = touch(&wall, (uint32_t)i, *p, CLEAR, was->t);
        *was = (Known){*p, n.is ? n.d : (double)CLEAR, n.is ? n.h.t : NOT_ONE};
        if (n.is && gap > n.d) *p = dadd(*p, dmul(n.way, least(gap - n.d, 0.04)));
    }
}
void cloth_swept_clear(ClothSwept *w, D3s x, Reals gap) {
    if (w->was.n > x.n) w->was.n = x.n;
    while (w->was.n < x.n) PUSH(w->m, w->was, ((Known){d3(0., 0., 0.), -MOST, NOT_ONE}));
    Sweep o = {.w = w, .x = x, .out = gap, .was = w->was};
    share(x.n, x.n > ALONE ? ALONE / 4 : ALONE, w->threads, clear_in, &o);
}
