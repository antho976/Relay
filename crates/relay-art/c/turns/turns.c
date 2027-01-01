// See turns.h.
#include "turns/turns.h"
#include <float.h>

// ---- a body
/// A place on a skin is half in it, or less; one that lies in another piece of it too is in that as a whole.
static const float BURIED = 1.05f;
/// In it, whichever way its skin looks: a part made inside out is as much in the way.
static bool within_it(const Winding *w, V3 p) { return fabsf(winding_at(w, p)) > .5f; }
typedef struct { const Winding *wind; V3s at; Flags out; } Burying;
static void bury_some(void *of, size_t from, size_t to) { Burying *w = of; for (size_t i = from; i < to; i++) AT(w->out, i) = fabsf(winding_at(w->wind, AT(w->at, i))) <= BURIED; }

TurnsBody turns_body(Mem *m, const Mesh *of, float fine, unsigned threads) {
    TurnsBody o = {0};
    Mem own;
    mem_open(&own);
    const Tri3s all = mesh_tri3s(&own, of->at, of->corners);
    double area = 0.;
    for (size_t i = 0; i < all.n; i++) { const Tri3 *t = &all.p[i]; area += .5 * (double)len(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))); }
    o.fine = mostf(fine, (float)sqrt(2. * area / (double)TURNS_MOST));
    if (!(o.fine > 0.f) || !isfinite(o.fine)) o.fine = FLT_MAX;
    o.wind = winding_new(m, all, threads);
    // Places within the large triangles and along their edges, in rows from the longest edge to the corner across.
    V3s in = {0};
    Ids first = {0};
    SIZED(&own, first, all.n + 1);
    for (size_t i = 0; i < all.n; i++) {
        AT(first, i) = (uint32_t)in.n;
        const Tri3 *t = &all.p[i];
        size_t k = 0;
        float long_ = 0.f;
        for (size_t e = 0; e < 3; e++) { const float l = len(sub(t->p[(e + 1) % 3], t->p[e])); if (l > long_) { long_ = l; k = e; } }
        if (!(long_ > o.fine) || in.n > (size_t)TURNS_MOST * 8) continue;
        const V3 a = t->p[k], b = t->p[(k + 1) % 3], c = t->p[(k + 2) % 3];
        const float high = len(cross(sub(b, a), sub(c, a))) / long_;
        const size_t rows = 1 + place((double)leastf(high / o.fine, 1000.f));
        for (size_t r = 0; r < rows; r++) {
            const float up = (float)r / (float)rows;
            const V3 from = lerp(a, c, up), to = lerp(b, c, up);
            const size_t n = 1 + place((double)leastf(long_ * (1.f - up) / o.fine, 1000.f));
            for (size_t j = r ? 0 : 1; j <= (r ? n : n - 1); j++) PUSH(&own, in, lerp(from, to, (float)j / (float)n));
        }
        // The two shorter edges are the ends of the rows; where there is one row they have none.
    }
    AT(first, all.n) = (uint32_t)in.n;
    Burying points = {&o.wind, of->at, {0}}, within_ = {&o.wind, in, {0}};
    SIZED(&own, points.out, of->at.n); SIZED(&own, within_.out, in.n);
    share(of->at.n, 256, threads, bury_some, &points);
    share(in.n, 256, threads, bury_some, &within_);
    Flags used = {0};
    SIZED(&own, used, of->at.n);
    FILL(used, 0);
    Tri3s skin = {0};
    for (size_t i = 0; i < all.n; i++) {
        bool seen = false;
        for (size_t k = 0; k < 3; k++) { const uint32_t v = AT(of->corners, i * 3 + k); AT(used, v) = 1; seen |= AT(points.out, v) != 0; }
        for (size_t j = AT(first, i); j < AT(first, i + 1); j++) seen |= AT(within_.out, j) != 0;
        if (seen) PUSH(&own, skin, all.p[i]);
    }
    for (size_t i = 0; i < of->at.n; i++) if (used.p[i] && points.out.p[i]) PUSH(m, o.at, of->at.p[i]);
    for (size_t i = 0; i < in.n; i++) if (within_.out.p[i]) PUSH(m, o.at, in.p[i]);
    o.tree = bvh_new(m, skin.n ? skin : all, threads);
    mem_close(&own);
    return o;
}

// ---- a pair
/// What one piece of the work found, of one direction.
typedef struct { TurnsAt first, worst, near, reach; } Found;
LIST(Found, Founds);
enum { PIECE = 512, SPARSE = 64 };
typedef struct {
    const TurnsBody *a, *b;
    TurnsWay way[2];            // a's places in b, and b's in a
    float hair;
    unsigned what;
    bool back;                  // b's places are led through a
    size_t stride, steps;
    Found seed;
    Founds found;
    Flags in;                   // by piece, then by step
    const uint8_t *known;       // by step: where the two are known to be in one another already, only what is deeper is news
} Led;

static bool sooner(const TurnsAt *x, const TurnsAt *than, float sign) {
    if (!x->any || !than->any) return x->any;
    return x->far != than->far ? x->far * sign < than->far * sign : x->step < than->step;
}
/// How far a place of `b` was from the moving one at the start, `most` where it was farther; 0 in it.
static float was_off(const TurnsBody *a, V3 p, float most_) { Near n; return within_it(&a->wind, p) ? 0.f : bvh_nearest(&a->tree, p, most_, &n) ? n.d : most_; }

static float off_box(const Box3 *b, V3 p) {
    float sum = 0.f;
    for (int k = 0; k < 3; k++) { const float d = mostf(mostf(b->lo.c[k] - p.c[k], p.c[k] - b->hi.c[k]), 0.f); sum += d * d; }
    return sqrtf(sum);
}
static void lead(const Led *w, Found *f, uint8_t *in, V3 p) {
    const TurnsBody *by = w->back ? w->a : w->b;
    const TurnsWay *way = &w->way[w->back];
    const bool hits = w->what & TURNS_HITS, reach = w->what & TURNS_REACH;
    const float hair = w->hair, was = w->back && hits ? was_off(w->a, p, FLT_MAX) : 0.f;
    if (w->back && !reach && was <= hair) return;       // it was in the other, or on it, from the start: whatever comes there again is no news
    V3 q = xf_point(&AT(*way, 0), p);
    const Box3 round_ = bvh_box(&by->tree);
    // No nearer than `last`, no farther than `top`, where it was looked at last; `went` since.
    float last = 0.f, top = INFINITY, went = INFINITY;
    bool inside = false;
    for (size_t i = 0; i < w->steps;) {
        // How far it may go unseen, and how far over steps that are known.
        float leap = INFINITY, known = INFINITY;
        // What is far from all of it needs no look at its triangles.
        const float off = off_box(&round_, q);
        if (hits) { leap = f->worst.any ? off + hair : leastf(off + hair, f->near.any ? off - f->near.far : 0.f); known = f->worst.any ? off + f->worst.far : leap; }
        if (reach) known = leap = leastf(leap, !f->reach.any ? 0.f : f->reach.far > 0.f ? off - f->reach.far : i < f->reach.step ? off - hair : INFINITY);
        Near n;
        bool deep = false;
        if (off > 0.f && leap > 0.f) { last = off; top = INFINITY; inside = false; went = 0.f; goto on; }
        if (!bvh_nearest(&by->tree, q, top + went < 1e9f ? (top + went) * 1.0001f + 1e-5f : INFINITY, &n) && !bvh_nearest(&by->tree, q, INFINITY, &n)) return;
        if (!(went < last * .999f)) inside = off <= 0.f && within_it(&by->wind, q);
        last = top = n.d;
        leap = known = INFINITY;
        #define PUT(to, far_, other) (to) = (TurnsAt){true, (uint32_t)i, (far_), w->back ? (other) : p, w->back ? p : (other)}
        if (reach) {
            TurnsAt x;
            PUT(x, inside || n.d <= hair ? 0.f : n.d, inside ? q : n.at);
            if (sooner(&x, &f->reach, 1.f)) f->reach = x;
            // Once it is reached only an earlier step is better.
            leap = f->reach.far > 0.f ? n.d - f->reach.far : i < f->reach.step ? n.d - hair : INFINITY;
            if (inside) leap = INFINITY;
            known = leap;
        }
        if (hits && inside) {
            const float new_ = n.d > hair ? leastf(n.d, w->back ? was : was_off(w->a, q, n.d)) : n.d;
            if (new_ > hair) {
                TurnsAt x;
                PUT(x, new_, q);
                if (sooner(&x, &f->worst, -1.f)) f->worst = x;
                if (!f->first.any || i < f->first.step || (i == f->first.step && new_ > f->first.far)) f->first = x;
                in[i] = 1;
                deep = true;
                leap = leastf(leap, leastf(f->worst.far - new_ + .5f * hair, new_ - hair));
            } else leap = leastf(leap, hair - new_);
            if (f->worst.any) known = leastf(known, f->worst.far - new_ + .5f * hair); else known = leap;
        } else if (hits) {
            leap = leastf(leap, n.d + hair);
            if (f->worst.any) known = leastf(known, n.d + f->worst.far);
            else if (!f->near.any || n.d < f->near.far) {
                // News only where there was clearly more room at the start.
                const float want = 2.f * n.d + hair, room = w->back ? was : was_off(w->a, n.at, want * 1.01f);
                if (room > want) { TurnsAt x; PUT(x, n.d, n.at); f->near = x; }
                leap = leastf(leap, room > want ? 0.f : (want - room) * .25f);
            } else leap = leastf(leap, n.d - f->near.far + .5f * hair);
            if (!f->worst.any) known = leap;
        }
        #undef PUT
    on:;
        // On to the first step that lies farther along than it may leap.
        went = 0.f;
        const size_t from = i;
        do {
            if (++i >= w->steps) break;
            const V3 to = xf_point(&AT(*way, i), p);
            went += len(sub(to, q)) * 1.001f;
            q = to;
        } while (went <= leap || (went <= known && w->known[i]));
        if (deep) for (size_t k = from; k < i; k++) in[k] = 1;
    }
}
static void lead_some(void *of, size_t from, size_t to) {
    Led *w = of;
    const V3s *at = w->back ? &w->b->at : &w->a->at;
    for (size_t k = from; k < to; k++) {
        Found f = w->seed;
        uint8_t *in = SPAN(w->in, k * w->steps, w->steps);
        for (size_t i = k * PIECE; i < (k + 1) * PIECE && i * w->stride < at->n; i++) lead(w, &f, in, AT(*at, i * w->stride));
        AT(w->found, k) = f;
    }
}
static Xf back_of(const Xf *x) {
    Xf o;
    for (int r = 0; r < 3; r++) { o.m[r][3] = 0.; for (int c = 0; c < 3; c++) { o.m[r][c] = x->m[c][r]; o.m[r][3] -= x->m[c][r] * x->m[c][3]; } }
    return o;
}
TurnsPair turns_pair(Mem *m, const TurnsBody *a, const TurnsBody *b, TurnsWay rel, float hair, unsigned what, unsigned threads) {
    TurnsPair o = {0};
    Mem own;
    mem_open(&own);
    SIZED(m, o.in, rel.n);
    FILL(o.in, 0);
    Led w = {.a = a, .b = b, .hair = hair, .what = what, .steps = rel.n};
    w.way[0] = rel;
    for (size_t i = 0; i < rel.n; i++) PUSH(&own, w.way[1], back_of(&rel.p[i]));
    // A few places first: what they find lets all the others leap farther. Each piece begins from that alone, so it is the same on any number of threads.
    for (int pass = 0; pass < 4 && rel.n; pass++) {
        w.back = pass & 1;
        w.stride = pass < 2 ? SPARSE : 1;
        w.seed = (Found){o.first, o.worst, o.near, o.reach};
        const size_t n = (w.back ? b->at.n : a->at.n), pieces = (n + w.stride - 1) / w.stride / PIECE + 1;
        SIZED(&own, w.found, pieces); SIZED(&own, w.in, pieces * rel.n);
        FILL(w.in, 0);
        w.known = o.in.p;
        share(pieces, 1, threads, lead_some, &w);
        for (size_t k = 0; k < pieces; k++) {
            const Found *f = &AT(w.found, k);
            if (f->first.any && (!o.first.any || f->first.step < o.first.step || (f->first.step == o.first.step && f->first.far > o.first.far))) o.first = f->first;
            if (sooner(&f->worst, &o.worst, -1.f)) o.worst = f->worst;
            if (sooner(&f->near, &o.near, 1.f)) o.near = f->near;
            if (sooner(&f->reach, &o.reach, 1.f)) o.reach = f->reach;
            const uint8_t *in = SPAN(w.in, k * rel.n, rel.n);
            for (size_t i = 0; i < rel.n; i++) o.in.p[i] |= in[i];
        }
    }
    if (o.worst.any) o.near.any = false;
    mem_close(&own);
    return o;
}
