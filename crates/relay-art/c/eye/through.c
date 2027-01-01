// What goes through what: a magazine that stands in its pouch and comes out again through the wall, cloth that shows through a plate. Two pieces that push
// into each other are mostly fastened so (a rivet, a strap's end), and hundreds of such pairs are in any good model. What is wrong is seen: the skin of the one
// is parted by the other into places that show, and one of them has no business there. So each piece is walked over near the other, and where the other's
// faces cut the way, there it is parted; of each part it is asked how much of it shows, how far it stands out and how it comes through.
#include <float.h>
#include <stdlib.h>
#include "base/sort.h"
#include "eye/through.h"

static uint64_t two(uint32_t a, uint32_t b) { return (uint64_t)a << 32 | b; }
/// Of a piece: its skin, how much is in it, how many of its edges are open, and what all its faces look to together.
typedef struct { double skin, in; size_t faces, open; V3 way; } Stuff;
LIST(Stuff, Stuffs);
typedef struct { const ThroughOf *o; Wide tree; Ids first, face, own, points, local; V3s lo, hi; Stuffs is; float fine, floor_; } Work;
typedef struct { const Ids *piece; uint32_t is; } Only;
static bool only(void *of, const Met *h) { const Only *x = of; return AT(*x->piece, h->tri) == x->is; }
static Tri3 tri_of(const Mesh *s, size_t t) { Tri3 o; for (size_t k = 0; k < 3; k++) o.p[k] = AT(s->at, AT(s->corners, t * 3 + k)); return o; }
static V3 way_of(const Mesh *s, size_t t) { const Tri3 x = tri_of(s, t); return cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0])); }
static float gap_to(const BvhNode *n, V3 p) { float d2 = 0.f; for (int k = 0; k < 3; k++) { const float d = mostf(mostf(n->lo.c[k] - p.c[k], p.c[k] - n->hi.c[k]), 0.f); d2 += d * d; } return d2; }
/// How far a point is from a piece.
static float far_of(const Work *w, V3 p, uint32_t piece, float far) {
    const Bvh *b = w->o->tree;
    uint32_t stack[128];
    size_t n = 1;
    float best = far * far;
    stack[0] = 0;
    while (n) {
        n--;
        const BvhNode *x = &AT(b->nodes, SPOT(stack, n));
        if (gap_to(x, p) >= best) continue;
        for (uint32_t k = x->first; x->count && k < x->first + x->count; k++) {
            const uint32_t t = AT(b->order, k);
            if (AT(*w->o->piece, t) != piece) continue;
            const V3 d = sub(nearest_on(p, &AT(b->tris, t)), p);
            best = leastf(best, dot(d, d));
        }
        if (x->count) continue;
        const bool left = gap_to(&AT(b->nodes, x->first), p) <= gap_to(&AT(b->nodes, x->right), p);
        SPOT(stack, n) = left ? x->right : x->first; n++;
        SPOT(stack, n) = left ? x->first : x->right; n++;
    }
    return sqrtf(best);
}

// ---- which pieces cut each other at all
typedef struct { Mem mem; Keyeds l; } Own;
LIST(Own, Owns);
typedef struct { const Work *w; Owns own; } Cutting;
enum { EDGES = 2048 };
typedef struct { Own *own; const Ids *piece; uint32_t is; } Meets;
static bool meets(void *of, const Met *h) {
    Meets *x = of;
    const uint32_t p = AT(*x->piece, h->tri);
    if (p == x->is) return true;
    const uint64_t key = p < x->is ? two(p, x->is) : two(x->is, p);
    for (size_t i = x->own->l.n; i > 0 && i + 6 > x->own->l.n; i--) if (x->own->l.p[i - 1].key == key) return true;
    PUSH(&x->own->mem, x->own->l, ((Keyed){key, 0}));
    return true;
}
static void cutting(void *of, size_t from, size_t to) {
    Cutting *c = of;
    const ThroughOf *o = c->w->o;
    for (size_t e = from; e < to; e++) {
        const Edge x = AT(o->edges->ends, e);
        const uint32_t face = AT(o->edges->corner_face, AT(o->edges->corners, AT(o->edges->start, e)));
        const V3 p = AT(o->s->at, x.v[0]), d = sub(AT(o->s->at, x.v[1]), p);
        Meets k = {&AT(c->own, from / EDGES), o->piece, AT(*o->piece, face)};
        if (len(d) > 0.f) wide_passes(&c->w->tree, 0, p, unit(d), len(d), meets, &k);
    }
}

// ---- one piece walked over near another
typedef struct { double area, seen; float high, deep; V3 sum; double along; size_t cuts, n; double in, whole; V3 lo, hi; uint32_t spots; V3 spot[THROUGH_SPOTS], way[THROUGH_SPOTS]; } Part;      // along: how much the two go the same way where it is parted
LIST(Part, Parts);
typedef struct { uint32_t v[2]; } Side;
static uint32_t top(Ids up, uint32_t v) { while (AT(up, v) != v) { AT(up, v) = AT(up, AT(up, v)); v = AT(up, v); } return v; }
static bool near_box(V3 a, V3 b, V3 lo, V3 hi) { for (int k = 0; k < 3; k++) if (mostf(a.c[k], b.c[k]) < lo.c[k] || leastf(a.c[k], b.c[k]) > hi.c[k]) return false; return true; }
/// The skin of piece `a`, cut so fine near `b` that no edge there is longer than `fine`; `far`: its faces that lie away from `b`, as they are.
static void walked(Mem *m, const Work *w, uint32_t a, uint32_t b, float fine, V3s *at, Tris *tris, Tris *far) {
    const ThroughOf *o = w->o;
    const V3 more = v3(fine * 3.f, fine * 3.f, fine * 3.f), lo = sub(AT(w->lo, b), more), hi = add(AT(w->hi, b), more);
    Keyeds keyed = {0}, spare = {0};
    for (uint32_t i = AT(w->own, a); i < AT(w->own, a + 1); i++) PUSH(m, *at, AT(o->s->at, AT(w->points, i)));
    for (uint32_t i = AT(w->first, a); i < AT(w->first, a + 1); i++) {
        const uint32_t *c = SPAN(o->s->corners, (size_t)AT(w->face, i) * 3, 3);
        const Tri t = {{AT(w->local, c[0]), AT(w->local, c[1]), AT(w->local, c[2])}};
        const V3 p = AT(*at, t.v[0]), q = AT(*at, t.v[1]), r = AT(*at, t.v[2]);
        if (near_box(lower(lower(p, q), r), upper(upper(p, q), r), lo, hi)) PUSH(m, *tris, t); else PUSH(m, *far, t);
    }
    for (int pass = 0; pass < 14 && tris->n < 120000; pass++) {
        keyed.n = 0;
        for (uint32_t i = 0; i < tris->n; i++) for (uint32_t k = 0; k < 3; k++) {
            const uint32_t p = tris->p[i].v[k], q = tris->p[i].v[(k + 1) % 3];
            if (len(sub(AT(*at, p), AT(*at, q))) > fine && near_box(AT(*at, p), AT(*at, q), lo, hi)) PUSH(m, keyed, ((Keyed){p < q ? two(p, q) : two(q, p), i * 3 + k}));
        }
        if (!keyed.n) break;
        sort_keyed(m, &keyed, &spare, 1);
        Ids mid = {0};
        SIZED(m, mid, tris->n * 3);
        FILL(mid, SEE_NONE);
        for (size_t i = 0; i < keyed.n; i++) {
            if (!i || keyed.p[i].key != keyed.p[i - 1].key) { const V3 p = lerp(AT(*at, (uint32_t)(keyed.p[i].key >> 32)), AT(*at, (uint32_t)keyed.p[i].key), .5f); PUSH(m, *at, p); }
            AT(mid, keyed.p[i].v) = (uint32_t)at->n - 1;
        }
        const size_t were = tris->n;
        for (size_t i = 0; i < were; i++) {
            const Tri t = tris->p[i];
            const uint32_t *x = SPAN(mid, i * 3, 3);
            int many = 0, k = 0;
            for (int q = 0; q < 3; q++) many += x[q] != SEE_NONE;
            if (!many) continue;
            if (many == 3) { tris->p[i] = (Tri){{x[0], x[1], x[2]}}; for (int q = 0; q < 3; q++) PUSH(m, *tris, ((Tri){{t.v[q], x[q], x[(q + 2) % 3]}})); continue; }
            if (many == 1) while (x[k] == SEE_NONE) k++;
            else while (x[k] != SEE_NONE) k++;
            // `k` is the side cut, or of two the one that is not.
            const uint32_t p = t.v[k], q = t.v[(k + 1) % 3], r = t.v[(k + 2) % 3];
            if (many == 1) { tris->p[i] = (Tri){{p, x[k], r}}; PUSH(m, *tris, ((Tri){{x[k], q, r}})); continue; }
            const uint32_t y = x[(k + 1) % 3], z = x[(k + 2) % 3];
            tris->p[i] = (Tri){{y, r, z}};
            PUSH(m, *tris, ((Tri){{p, q, y}}));
            PUSH(m, *tris, ((Tri){{p, y, z}}));
        }
    }
}
static float shows(const Work *w, V3 p, V3 n, float eps) {
    enum { RAYS = 16 };
    const V3 o = add(p, mul(n, eps));
    V3 dirs[RAYS];
    Hit hit[FAN];
    for (int i = 0; i < RAYS; i++) {
        const float z = 1.f - 2.f * ((float)i + .5f) / (float)RAYS, a = 2.3999632f * (float)i, r = sqrtf(1.f - z * z);
        const V3 d = add(n, mul(v3(r * cosf(a), r * sinf(a), z), .98f));
        dirs[i] = unit(d);
    }
    wide_bunch(&w->tree, o, dirs, RAYS, 4.f * w->o->size, BUNCH_ANY, hit);
    int free_ = 0;
    for (int i = 0; i < RAYS; i++) free_ += hit[i].t > 1e30f;
    return (float)free_ / (float)RAYS;
}
/// Whether a point lies inside a piece: what most ways out of it meet first is that piece's own inner side.
static bool within_(const Work *w, V3 p, uint32_t piece) {
    static const V3 WAYS[3] = {{{.36f, .48f, .8f}}, {{-.8f, .36f, -.48f}}, {{.48f, -.8f, .36f}}};
    // Behind an open sheet, a wall's lining, is its back as well, and nothing is inside it: what is, is within its box too.
    const V3 lo = AT(w->lo, piece), hi = AT(w->hi, piece);
    for (int k = 0; k < 3; k++) if (p.c[k] < lo.c[k] || p.c[k] > hi.c[k]) return false;
    Only it = {w->o->piece, piece};
    int in = 0;
    for (int i = 0; i < 3; i++) { Met h; in += wide_first(&w->tree, 0, p, WAYS[i], 4.f * w->o->size, only, &it, &h) && dot(way_of(w->o->s, h.tri), WAYS[i]) > 0.f; }
    return in > 1;
}
/// Less than this is seen by nobody: half a square millimetre.
static const double LEAST = 5e-7;
static Parts parted(Mem *m, const Work *w, uint32_t a, uint32_t b) {
    V3s at = {0}, way = {0};
    Tris tris = {0}, away = {0};
    Parts out = {0};
    walked(m, w, a, b, w->fine, &at, &tris, &away);
    Ids up = {0}, slot = {0};
    Floats area = {0};
    Keyeds sides = {0}, spare = {0};
    for (uint32_t i = 0; i < at.n; i++) { PUSH(m, up, i); PUSH(m, way, v3(0.f, 0.f, 0.f)); PUSH(m, area, 0.f); }
    for (uint32_t i = 0; i < tris.n + away.n; i++) {
        const bool near = i < tris.n;
        const Tri t = near ? tris.p[i] : away.p[i - tris.n];
        const V3 n = mul(cross(sub(AT(at, t.v[1]), AT(at, t.v[0])), sub(AT(at, t.v[2]), AT(at, t.v[0]))), .5f);
        for (int k = 0; k < 3; k++) { AT(way, t.v[k]) = add(AT(way, t.v[k]), n); AT(area, t.v[k]) += len(n) / 3.f; const uint32_t p = t.v[k], q = t.v[(k + 1) % 3]; if (near) PUSH(m, sides, ((Keyed){p < q ? two(p, q) : two(q, p), 0})); }
        for (int k = 1; k < 3 && !near; k++) { const uint32_t u = top(up, t.v[0]), v = top(up, t.v[k]); if (u != v) AT(up, u < v ? v : u) = u < v ? u : v; }
    }
    sort_keyed(m, &sides, &spare, 1);
    typedef struct { uint32_t p, q; float along; } CutSide;
    struct { CutSide *p; size_t n, cap; } cut = {0};
    const V3 lo = AT(w->lo, b), hi = AT(w->hi, b);
    Only it = {w->o->piece, b};
    for (size_t i = 0; i < sides.n; i++) {
        if (i && sides.p[i].key == sides.p[i - 1].key) continue;
        const uint32_t p = (uint32_t)(sides.p[i].key >> 32), q = (uint32_t)sides.p[i].key;
        const V3 x = AT(at, p), d = sub(AT(at, q), x);
        Met h;
        if (near_box(x, AT(at, q), lo, hi) && len(d) > 0.f && wide_first(&w->tree, 0, x, unit(d), len(d), only, &it, &h)) {
            const V3 nb = unit(way_of(w->o->s, h.tri));
            PUSH(m, cut, ((CutSide){p, q, fabsf(dot(nb, unit(add(AT(way, p), AT(way, q)))))}));
            continue;
        }
        const uint32_t u = top(up, p), v = top(up, q);
        if (u != v) AT(up, u < v ? v : u) = u < v ? u : v;
    }
    SIZED(m, slot, at.n);
    FILL(slot, SEE_NONE);
    for (uint32_t i = 0; i < at.n; i++) { const uint32_t t = top(up, i); if (AT(slot, t) == SEE_NONE) { AT(slot, t) = (uint32_t)out.n; PUSH(m, out, ((Part){.lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), .hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)})); } Part *x = &AT(out, AT(slot, t)); x->n++; x->area += AT(area, i); }
    for (size_t i = 0; i < cut.n; i++) for (int k = 0; k < 2; k++) { Part *x = &AT(out, AT(slot, top(up, k ? cut.p[i].q : cut.p[i].p))); x->cuts++; x->along += cut.p[i].along; x->lo = lower(x->lo, AT(at, cut.p[i].p)); x->hi = upper(x->hi, AT(at, cut.p[i].p)); }
    if (out.n < 2) return out;
    // A few places of each tell whether two of them show at all, which is seldom; then they are gone over well.
    Ids asked = {0};
    SIZED(m, asked, out.n);
    size_t shown = 0;
    for (int well = 0; well < 2; well++) {
        const size_t asks = well ? 240 : 48;
        FILL(asked, 0);
        for (uint32_t i = 0; i < at.n; i++) {
            const uint32_t k = AT(slot, top(up, i));
            Part *x = &AT(out, k);
            const size_t each = x->n / asks + 1;
            if (x->area < LEAST || AT(asked, k)++ % each || (!well && x->spots)) continue;
            const V3 p = AT(at, i), n = unit(AT(way, i));
            const float open = shows(w, p, n, w->o->size * 1e-5f);
            const bool is = open >= .06f;
            if (!well) { if (is) { x->spots = 1; shown++; } continue; }
            const float far = far_of(w, p, b, w->o->size);
            if (!is) {
                if (!within_(w, p, b)) continue;
                Met h;
                Only own = {w->o->piece, a};
                const V3 back = mul(n, -1.f), from = add(p, mul(back, 1e-5f * w->o->size));
                x->deep = mostf(x->deep, far);
                x->in += 1.;
                if (wide_first(&w->tree, 0, from, back, w->o->size, only, &own, &h) && within_(w, add(from, mul(back, h.t)), b)) x->whole += 1.;
                continue;
            }
            // On the line where they meet it is of neither side.
            if (far < 5e-5f * w->o->size) continue;
            const float has = AT(area, i) * (float)each * leastf(open / .3f, 1.f);
            x->seen += (double)has;
            x->sum = add(x->sum, mul(p, has));
            x->high = mostf(x->high, far);
            const uint32_t to = x->spots < THROUGH_SPOTS ? x->spots : (x->spots * 7u) % 97u;
            if (to < THROUGH_SPOTS) { x->spot[to] = p; x->way[to] = n; }
            x->spots++;
        }
        if (shown < 2) break;
        for (size_t i = 0; i < out.n && !well; i++) out.p[i].spots = 0;
    }
    return out;
}

/// From where most of what comes out is seen, and how much of it that is: 1 is all of it, looked at straight.
static float best_side(const ThroughOf *o, Through *t, float floor_) {
    float best = 0.f;
    t->from = v3(0.f, -1.f, 0.f);
    for (int i = 0; i < 40 && t->n; i++) {
        // From all round, the level ways first.
        const float up = (float)(i / 10) * 25.f - 20.f, turn = (float)(i % 10) * .6283185f + (float)(i / 10) * .3f, r = cosf(up * .0174533f);
        const V3 d = v3(r * sinf(turn), -r * cosf(turn), sinf(up * .0174533f));
        float is = 0.f;
        // Nobody lies on the ground to look at it from under.
        if (d.c[2] < 0.f && t->at.c[2] < floor_ + .1f * o->size) continue;
        for (uint32_t k = 0; k < t->n; k++) {
            const float face = dot(d, t->ways[k]);
            if (face > .05f && !bvh_meets(o->tree, add(t->spots[k], mul(t->ways[k], 2e-5f * o->size)), d, 4.f * o->size)) is += face;
        }
        if (is > best * 1.02f) { best = is; t->from = d; }
    }
    return t->n ? best / (float)t->n : 0.f;
}
/// A round or square length of something, a pole, a rope, a branch: closed, no thicker than an eighth of its length, and about straight: a cord laid round a pack has no end.
static bool rod(const Work *w, uint32_t p, float *thick, float *long_) {
    const Stuff *s = &AT(w->is, p);
    *long_ = len(sub(AT(w->hi, p), AT(w->lo, p)));
    *thick = (float)(4. * fabs(s->in) / most(s->skin, 1e-30));
    return !s->open && *thick > 0.f && *thick * 8.f < *long_ && s->skin * s->skin < 18. * fabs(s->in) * (double)*long_;
}
/// A cloth: one sheet with an edge, or two close to each other, as wide as a good part of the whole, and not what all of it stands on.
static bool cloth(const Work *w, uint32_t p) {
    const Stuff *s = &AT(w->is, p);
    const V3 d = sub(AT(w->hi, p), AT(w->lo, p));
    const double wide_ = (double)len(d), thick = 2. * fabs(s->in) / most(s->skin, 1e-30);
    if (s->faces < 400 || !(wide_ > 0.3 * (double)w->o->size) || !(s->skin * (s->open ? 1. : 0.5) > 0.2 * wide_ * wide_)) return false;
    if (!s->open && thick > 0.006 * wide_) return false;
    const bool flat = d.c[2] < 0.3f * mostf(d.c[0], d.c[1]);
    return !(flat && AT(w->lo, p).c[2] < w->floor_ + 0.03f * w->o->size);
}
/// A cloth has no inside, so nothing is deep in it: what is wrong there is the end of a pole that stands out of it, and that it was laid over.
static bool pole_out(const Work *w, Through *t) {
    float thick, long_;
    if (!rod(w, t->a, &thick, &long_) || !cloth(w, t->b)) return false;
    const float size = w->o->size;
    // A pole that holds a cloth up is as long as a good part of it: a pin, a twig, a rib's pivot is not.
    if (long_ < .25f * size || thick < .004f * size || t->loop > 6.f * thick || t->loop < .5f * thick || t->out < mostf(.6f * thick, .006f * size) || t->out > .4f * long_) return false;
    return best_side(w->o, t, w->floor_) >= .1f;
}
/// How wrong it is that `a` comes out of `b`, from 1 on; 0: it has its business there. Lengths are held against the size of the whole.
static float amiss(const Work *w, Through *t) {
    const ThroughOf *o = w->o;
    const float size = o->size;
    const float deep = t->deep / size, out = t->out / size, seen = (float)(t->seen / ((double)size * (double)size));
    float need = 0.f, cap = 3.f;
    // Of a building: a joist, a beam, a pipe is let into a wall or goes through it, and that is how they are held.
    if (size > 4.f && len(sub(AT(w->hi, t->a), AT(w->lo, t->a))) > 4.f * t->loop) return 0.f;
    // A cord or a seam that lies half sunk along a cloth is no more than that.
    const bool seam = t->loop > .05f * size && t->seen < .01 * (double)size * (double)t->loop;
    if (seam) return 0.f;
    // A stone in the ground: a small thing in what the whole stands on or is made of.
    if (len(sub(AT(w->hi, t->a), AT(w->lo, t->a))) < .12f * size && len(sub(AT(w->hi, t->b), AT(w->lo, t->b))) > .95f * size) return 0.f;
    // Swallowed whole on its way. What is no larger than the place it is gone through is a buckle, a loop, a bead on it; what goes straight in and comes out as a short end is a rivet, a pin, an axle.
    if (t->whole >= .66f && (t->along >= .25f || t->out > 3.f * t->loop) && seen >= 2e-5f) {
        t->patch = t->out < .45f * t->loop && t->along >= .35f;
        const bool large = t->big > (t->patch ? .8f : 1.5f) * t->loop;
        const float from = t->patch ? .0073f : .0103f;
        if (large && deep >= from && (!t->patch || out >= .0015f)) need = from;
    }
    // A bulge of something larger that comes through what lies over it.
    if (need <= 0.f && t->along >= (deep >= .0125f ? .5f : .6f) && deep >= .006f && out >= .0023f && t->out < .4f * t->loop && t->big > .25f * t->loop && t->seen < .25 * t->rest && seen >= 5e-5f) { t->patch = true; need = .006f; cap = 1.2f; }
    if (need <= 0.f) return 0.f;
    // What nobody comes to see does not count.
    const float shown = best_side(o, t, w->floor_);
    if (shown < .1f) return 0.f;
    return leastf(deep / need, cap) * withinf(sqrtf(sqrtf(seen * shown / 4e-5f)), 0.f, 1.6f) * (t->patch ? 1.3f : 1.f);
}
typedef struct { Mem mem; Throughs l; } Said;
LIST(Said, Saids);
typedef struct { const Work *w; const Keyeds *pairs; Saids own; } All;
static void each_pair(void *of, size_t from, size_t to) {
    All *all = of;
    for (size_t i = from; i < to; i++) for (int k = 0; k < 2; k++) {
        const uint64_t key = AT(*all->pairs, i).key;
        const uint32_t x = (uint32_t)(key >> 32), y = (uint32_t)key, a = k ? y : x, b = k ? x : y;
        Said *own = &AT(all->own, i);
        Mem m;
        mem_open(&m);
        const Parts l = parted(&m, all->w, a, b);
        // Of the parts that show, the largest is where it belongs; the next is what comes out.
        size_t first = SIZE_MAX, next = SIZE_MAX;
        float deep = 0.f;
        double in = 0., whole = 0.;
        for (size_t q = 0; q < l.n; q++) {
            deep = mostf(deep, l.p[q].deep);
            in += l.p[q].in;
            whole += l.p[q].whole;
            if (l.p[q].seen < LEAST) continue;
            if (first == SIZE_MAX || l.p[q].seen > l.p[first].seen) { next = first; first = q; } else if (next == SIZE_MAX || l.p[q].seen > l.p[next].seen) next = q;
        }
        if (next != SIZE_MAX) {
            const Part *o = &l.p[next];
            Through t = {.a = a, .b = b, .at = mul(o->sum, (float)(1. / o->seen)), .out = o->high, .deep = deep, .along = o->cuts ? (float)(o->along / (double)o->cuts) : 0.f,   .whole = in > 0. ? (float)(whole / in) : 0.f, .loop = o->cuts ? len(sub(o->hi, o->lo)) : 0.f, .seen = o->seen, .rest = l.p[first].seen, .n = o->spots < THROUGH_SPOTS ? o->spots : THROUGH_SPOTS};
            memcpy(t.spots, o->spot, sizeof t.spots);
            memcpy(t.ways, o->way, sizeof t.ways);
            for (uint32_t q = 0; q < t.n; q++) t.wide = mostf(t.wide, 2.f * len(sub(t.spots[q], t.at)));
            const uint32_t from_ = AT(all->w->own, b), many = AT(all->w->own, b + 1) - from_;
            for (uint32_t q = 0; q < many; q += many / 60 + 1) t.big = mostf(t.big, far_of(all->w, AT(all->w->o->s->at, AT(all->w->points, from_ + q)), a, all->w->o->size));
            t.worth = amiss(all->w, &t);
            // Its place is where the cloth is crossed: the end of a mast is far from there, and nothing is wrong with it.
            if (t.worth < THROUGH_TOLD && o->cuts && pole_out(all->w, &t)) { t.sheet = true; t.patch = false; t.worth = THROUGH_TOLD * 1.1f; t.at = mul(add(o->lo, o->hi), .5f); }
            if (t.worth >= THROUGH_TOLD) PUSH(&own->mem, own->l, t);
        }
        mem_close(&m);
    }
}
static int worse(const void *x, const void *y) {
    const Through *a = x, *b = y;
    if (a->worth != b->worth) return a->worth > b->worth ? -1 : 1;
    if (a->a != b->a) return a->a < b->a ? -1 : 1;
    return a->b < b->b ? -1 : a->b > b->b;
}
enum { MOST = 900 };
Throughs through_find(Mem *m, const ThroughOf *o, unsigned threads) {
    Throughs out = {0}, all_ = {0};
    Work w = {.o = o, .fine = o->size / 350.f};
    if (o->pieces < 2 || !(o->size > 1e-6f) || !(o->size < 1e6f)) return out;
    for (size_t i = 0; i < o->s->at.n; i++) if (!(len(o->s->at.p[i]) < 1e7f)) return out;
    Mem own;
    mem_open(&own);
    // The faces of each piece, and its box.
    Ids next = {0};
    SIZED(&own, w.first, o->pieces + 1);
    FILL(w.first, 0);
    SIZED(&own, w.lo, o->pieces);
    FILL(w.lo, v3(FLT_MAX, FLT_MAX, FLT_MAX));
    SIZED(&own, w.hi, o->pieces);
    FILL(w.hi, v3(-FLT_MAX, -FLT_MAX, -FLT_MAX));
    for (size_t i = 0; i < o->piece->n; i++) { const uint32_t p = o->piece->p[i]; const Tri3 x = tri_of(o->s, i); AT(w.first, p + 1)++; for (int k = 0; k < 3; k++) { AT(w.lo, p) = lower(AT(w.lo, p), x.p[k]); AT(w.hi, p) = upper(AT(w.hi, p), x.p[k]); } }
    for (size_t i = 0; i < o->pieces; i++) w.first.p[i + 1] += w.first.p[i];
    for (size_t i = 0; i < o->pieces; i++) PUSH(&own, next, w.first.p[i]);
    SIZED(&own, w.is, o->pieces);
    FILL(w.is, ((Stuff){0}));
    for (size_t i = 0; i < o->piece->n; i++) {
        Stuff *s = &AT(w.is, o->piece->p[i]);
        const Tri3 x = tri_of(o->s, i);
        const V3 n = way_of(o->s, i), from = AT(w.lo, o->piece->p[i]);
        s->faces++;
        s->skin += (double)len(n) / 2.;
        s->way = add(s->way, n);
        s->in += (double)dot(sub(x.p[0], from), cross(sub(x.p[1], from), sub(x.p[2], from))) / 6.;
    }
    for (size_t e = 0; e < o->edges->ends.n; e++) if (AT(o->edges->start, e + 1) - AT(o->edges->start, e) == 1) AT(w.is, AT(*o->piece, AT(o->edges->corner_face, AT(o->edges->corners, AT(o->edges->start, e))))).open++;
    w.floor_ = FLT_MAX;
    for (size_t i = 0; i < o->pieces; i++) w.floor_ = leastf(w.floor_, AT(w.lo, i).c[2]);
    bool any[2] = {false, false};
    for (uint32_t p = 0; o->poles && p < o->pieces; p++) { float thick, long_; any[0] |= rod(&w, p, &thick, &long_); any[1] |= cloth(&w, p); }
    if (o->poles && !(any[0] && any[1])) { mem_close(&own); return out; }
    w.tree = bvh_wide(&own, o->tree, threads);
    Cutting c = {.w = &w};
    SIZED(&own, c.own, o->edges->ends.n / EDGES + 1);
    for (size_t i = 0; i < c.own.n; i++) { c.own.p[i] = (Own){0}; mem_open(&c.own.p[i].mem); }
    share(o->edges->ends.n, EDGES, threads, cutting, &c);
    Keyeds pairs = {0}, spare = {0}, once = {0};
    for (size_t i = 0; i < c.own.n; i++) { for (size_t k = 0; k < c.own.p[i].l.n; k++) PUSH(&own, pairs, c.own.p[i].l.p[k]); mem_close(&c.own.p[i].mem); }
    if (pairs.n) sort_keyed(&own, &pairs, &spare, threads);
    SIZED(&own, w.face, o->piece->n);
    for (size_t i = 0; i < o->piece->n; i++) AT(w.face, AT(next, o->piece->p[i])++) = (uint32_t)i;
    // Crumbs are left out: a nail, a stitch, a pebble. Of a wall of stones, a heap, as many as can be gone over in a moment, the largest first.
    Keyeds large = {0};
    for (size_t i = 0; i < pairs.n; i++) {
        const uint32_t p = (uint32_t)(pairs.p[i].key >> 32), q = (uint32_t)pairs.p[i].key;
        if ((i && pairs.p[i].key == pairs.p[i - 1].key) || AT(o->skip, p) || AT(o->skip, q)) continue;
        const float is = leastf(len(sub(AT(w.hi, p), AT(w.lo, p))), len(sub(AT(w.hi, q), AT(w.lo, q)))) / o->size;
        float thick, long_;
        if (is < .02f || (o->poles && !(rod(&w, p, &thick, &long_) && cloth(&w, q)) && !(rod(&w, q, &thick, &long_) && cloth(&w, p)))) continue;
        PUSH(&own, large, ((Keyed){UINT64_MAX - (uint64_t)(is * 1e6f), (uint32_t)once.n}));
        PUSH(&own, once, pairs.p[i]);
    }
    if (once.n > MOST) {
        Keyeds few = {0};
        sort_keyed(&own, &large, &spare, threads);
        for (size_t i = 0; i < MOST; i++) PUSH(&own, few, AT(once, large.p[i].v));
        once = few;
    }
    // And its points: each is of one piece alone.
    SIZED(&own, w.own, o->pieces + 1);
    FILL(w.own, 0);
    SIZED(&own, w.local, o->s->at.n);
    FILL(w.local, SEE_NONE);
    for (int round_ = 0; round_ < 2; round_++) {
        for (size_t i = 0; i < o->s->corners.n; i++) {
            const uint32_t v = o->s->corners.p[i], p = AT(*o->piece, i / 3);
            if (AT(w.local, v) != SEE_NONE) continue;
            if (!round_) { AT(w.local, v) = 0; AT(w.own, p + 1)++; } else { AT(w.local, v) = AT(next, p); AT(w.points, AT(w.own, p) + AT(next, p)) = v; AT(next, p)++; }
        }
        if (round_) break;
        for (size_t i = 0; i < o->pieces; i++) { w.own.p[i + 1] += w.own.p[i]; next.p[i] = 0; }
        SIZED(&own, w.points, w.own.p[o->pieces]);
        FILL(w.local, SEE_NONE);
    }
    All all = {.w = &w, .pairs = &once};
    SIZED(&own, all.own, once.n);
    for (size_t i = 0; i < once.n; i++) { all.own.p[i] = (Said){0}; mem_open(&all.own.p[i].mem); }
    share(once.n, 1, threads, each_pair, &all);
    for (size_t i = 0; i < once.n; i++) { for (size_t k = 0; k < all.own.p[i].l.n; k++) PUSH(m, all_, all.own.p[i].l.p[k]); mem_close(&all.own.p[i].mem); }
    V3 least_ = v3(FLT_MAX, FLT_MAX, FLT_MAX), most_ = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < o->pieces; i++) { least_ = lower(least_, AT(w.lo, i)); most_ = upper(most_, AT(w.hi, i)); }
    mem_close(&own);
    // The worst first; what else is wrong with the same two, or at the same place with either, is the same fault.
    if (all_.n) qsort(all_.p, all_.n, sizeof *all_.p, worse);
    for (size_t i = 0; i < all_.n; i++) {
        const Through *t = &all_.p[i];
        size_t k = 0;
        for (; k < out.n; k++) {
            const Through *q = &out.p[k];
            const bool a = t->a == q->a || t->a == q->b, b = t->b == q->a || t->b == q->b;
            if ((a && b) || ((a || b) && len(sub(t->at, q->at)) < .08f * o->size)) break;
            // And the same once more on the other side of it, whether that is made about its own middle or about 0.
            bool twin = false;
            for (int r = 0; r < 2; r++) {
                const float mid = r ? 0.f : (least_.c[0] + most_.c[0]) * .5f;
                twin |= len(sub(t->at, v3(2.f * mid - q->at.c[0], q->at.c[1], q->at.c[2]))) < .03f * o->size && fabsf(t->at.c[0] - mid) > .03f * o->size;
            }
            if (twin && t->patch == q->patch) { out.p[k].twin = true; break; }
        }
        if (k == out.n) PUSH(m, out, *t);
    }
    return out;
}

// ---- shown
SeePhoto through_shown(Mem *m, const ThroughOf *o, const Through *t, size_t side, unsigned threads) {
    const float across = withinf(3.f * t->wide, .08f * o->size, .6f * o->size), dist = across * 85.f / 36.f;
    const size_t big[2] = {side * 2, side * 2};
    View v = eye_view();
    v.lens = 85.f;
    v.to = (MaybeV3){true, t->at};
    v.from = (MaybeV3){true, add(t->at, mul(t->from, dist))};
    const SeeCam cam = see_around(m, &t->at, 1, &v, big);
    const SeeSeen g = see_seen(m, o->s, &cam, big, NULL, threads);
    SeePhoto p = {side, side, {0}};
    const V3 light = unit(add(add(cam.eye.back, mul(cam.eye.up, .7f)), mul(cam.eye.right, -.5f)));
    for (size_t i = 0; i < side * side; i++) {
        V3 sum = v3(0.f, 0.f, 0.f);
        for (size_t k = 0; k < 4; k++) {
            const size_t x = i % side * 2 + k % 2, y = i / side * 2 + k / 2, at = y * big[0] + x;
            const uint32_t f = AT(g.tri, at);
            if (f == SEE_NONE) { sum = add(sum, v3(58.f, 60.f, 66.f)); continue; }
            const uint32_t is = AT(*o->piece, f);
            const V3 n = unit(way_of(o->s, f)), c = is == t->a ? v3(255.f, 128.f, 26.f) : is == t->b ? v3(62.f, 132.f, 220.f) : v3(205.f, 203.f, 198.f);
            float lit = .42f + .6f * mostf(fabsf(dot(n, cam.eye.back)) * .5f + .5f * dot(n, light), 0.f);
            // A line where one piece ends and the next begins.
            const uint32_t by[2] = {x + 1 < big[0] ? AT(g.tri, at + 1) : f, y + 1 < big[1] ? AT(g.tri, at + big[0]) : f};
            for (int q = 0; q < 2; q++) if (by[q] == SEE_NONE || AT(*o->piece, by[q]) != is) lit *= .55f;
            sum = add(sum, mul(c, lit));
        }
        PUSH(m, p.px, ((Rgba){{(uint8_t)within((double)sum.c[0] / 4., 0., 255.), (uint8_t)within((double)sum.c[1] / 4., 0., 255.), (uint8_t)within((double)sum.c[2] / 4., 0., 255.), 255}}));
    }
    return p;
}
