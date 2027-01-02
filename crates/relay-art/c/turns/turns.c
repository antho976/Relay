// See turns.h.
#include "turns/turns.h"
#include "base/sort.h"
#include <float.h>
#include <stdlib.h>
#define NONE UINT32_MAX

// ---- a body
/// A place on a skin is half in it, or less; one that lies in another piece of it too is in that as a whole.
static const float BURIED = 1.05f;
/// On a sheet it is in no skin of its own.
static const float COVERED = .55f;
/// A piece whose holes are no larger than this share of its skin is closed for all that: a long tube, a body with a triangle missing, a board against others.
static const double SMALL_HOLES = .1;
static uint32_t top(Ids up, uint32_t i) { while (AT(up, i) != i) { up.p[i] = AT(up, up.p[i]); i = up.p[i]; } return i; }
/// By triangle: 1 where it is of a piece with no inside: one with an open edge, or whose two sides lie on one another. Pieces hang together by edges, and points at one place are one.
/// `piece`: of each triangle a number for the piece it is of; NONE for what is no more than an edge.
static Flags sheets_of(Mem *m, const Mesh *of, const Tri3s *all, unsigned threads, Ids *piece) {
    Flags out = {0};
    SIZED(m, out, all->n); SIZED(m, *piece, all->n);
    FILL(out, 0); FILL(*piece, NONE);
    Box3 box;
    const float size = mesh_box(of, &box) ? len(sub(box.hi, box.lo)) : 0.f;
    if (!(size > 0.f) || !isfinite(size) || !all->n) return out;
    for (size_t i = 0; i < of->at.n; i++) for (int k = 0; k < 3; k++) if (!isfinite(of->at.p[i].c[k])) return out;
    Mem own;
    mem_open(&own);
    Mesh bare = {.at = of->at, .from = of->from, .corners = of->corners};
    Data which = {.kind = OF_U32, .u32 = {0}};
    for (size_t i = 0; i < all->n; i++) PUSH(&own, which.u32, (uint32_t)i);
    if (!mesh_give(&own, &bare, "turns_of", BY_FACE, &which)) { mem_close(&own); return out; }
    const Mesh one = mesh_weld(&own, &bare, size * 2e-6f, threads);
    const Ids was = mesh_layer(&one, "turns_of")->data.u32;
    const EdgeMap e = edges_of(&own, &one, threads);
    Ids up = {0}, round_ = {0};
    for (size_t f = 0; f < faces_of(&one); f++) PUSH(&own, up, (uint32_t)f);
    for (size_t v = 0; v < one.at.n; v++) PUSH(&own, round_, (uint32_t)v);
    // An edge goes as often one way as the other, or it is open.
    LIST(int32_t, Nets);
    Nets net = {0};
    for (size_t i = 0; i < e.ends.n; i++) {
        int32_t sum = 0;
        for (uint32_t k = AT(e.start, i); k < AT(e.start, i + 1); k++) {
            const uint32_t c = AT(e.corners, k);
            sum += AT(one.corners, c) == e.ends.p[i].v[0] ? 1 : -1;
            const uint32_t mine = top(up, AT(e.corner_face, c)), its = top(up, AT(e.corner_face, AT(e.corners, e.start.p[i])));
            up.p[mine] = its;
        }
        PUSH(&own, net, sum);
        if (sum) { const uint32_t a = top(round_, e.ends.p[i].v[0]), b = top(round_, e.ends.p[i].v[1]); round_.p[a] = b; }
    }
    // What would shut each hole: a fan from its middle.
    typedef struct { double at[3], much; } Middle;
    LIST(Middle, Middles);
    typedef struct { double area, open, holds; V3 from; bool any; } Piece;
    LIST(Piece, Pieces);
    Middles mid = {0};
    Pieces of_ = {0};
    SIZED(&own, mid, one.at.n); SIZED(&own, of_, up.n);
    FILL(mid, (Middle){0}); FILL(of_, (Piece){0});
    for (size_t i = 0; i < net.n; i++) if (net.p[i]) {
        const V3 a = AT(one.at, e.ends.p[i].v[0]), b = AT(one.at, e.ends.p[i].v[1]);
        Middle *x = &AT(mid, top(round_, e.ends.p[i].v[0]));
        const double l = (double)len(sub(b, a));
        for (int k = 0; k < 3; k++) x->at[k] += .5 * l * ((double)a.c[k] + (double)b.c[k]);
        x->much += l;
    }
    for (size_t i = 0; i < net.n; i++) if (net.p[i]) {
        const Middle *x = &AT(mid, top(round_, e.ends.p[i].v[0]));
        if (!(x->much > 0.)) continue;
        const V3 c = v3((float)(x->at[0] / x->much), (float)(x->at[1] / x->much), (float)(x->at[2] / x->much)), a = sub(AT(one.at, e.ends.p[i].v[0]), c), b = sub(AT(one.at, e.ends.p[i].v[1]), c);
        AT(of_, top(up, AT(e.corner_face, AT(e.corners, e.start.p[i])))).open += .5 * abs(net.p[i]) * (double)len(cross(a, b));
    }
    for (size_t f = 0; f < up.n; f++) {
        Piece *x = &AT(of_, top(up, (uint32_t)f));
        const Tri3 *t = &AT(*all, AT(was, f));
        if (!x->any) { x->any = true; x->from = t->p[0]; }
        const V3 n = cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]));
        x->area += .5 * (double)len(n);
        x->holds += (double)dot(n, sub(t->p[0], x->from)) / 6.;
    }
    for (size_t f = 0; f < up.n; f++) {
        const uint32_t p = top(up, (uint32_t)f);
        const Piece *x = &AT(of_, p);
        AT(*piece, AT(was, f)) = p;
        AT(out, AT(was, f)) = x->open > SMALL_HOLES * x->area || (!(x->open > 0.) && 2. * fabs(x->holds) <= 1e-4 * x->area * sqrt(x->area));
    }
    mem_close(&own);
    return out;
}
/// In it, whichever way its skin looks: a part made inside out is as much in the way.
static bool within_it(const Winding *w, V3 p) { return fabsf(winding_at(w, p)) > .5f; }
static uint64_t stirred(uint64_t h) { h ^= h >> 31; h *= 0x9e3779b97f4a7c15u; return h ^ h >> 29; }
/// The same number for places that are the same, and for those in one cell; another for all others, but by a chance nobody lives to see.
static uint64_t same_as(V3 p) { uint64_t h = 1; for (int k = 0; k < 3; k++) { uint32_t u; const float x = p.c[k] + 0.f; memcpy(&u, &x, 4); h = stirred(h ^ u); } return h; }
static uint64_t cell_of(V3 p, float wide) { uint64_t h = 2; for (int k = 0; k < 3; k++) h = stirred(h ^ (uint64_t)whole(floor((double)p.c[k] / (double)wide))); return h; }
/// Which closed pieces' boxes each piece's own comes into, in runs: `first` by piece, `boxes` from there on. To ask how often all skins go round a place costs 20 us, and most places
/// lie in no other piece's box.
typedef struct { Ids first; Box3s boxes; } Beside;
static bool meet(const Box3 *a, const Box3 *b) { for (int k = 0; k < 3; k++) if (a->lo.c[k] > b->hi.c[k] || b->lo.c[k] > a->hi.c[k]) return false; return true; }
static Beside beside_of(Mem *m, const Tri3s *all, const Ids *piece, const Flags *soft) {
    Beside o = {0};
    Mem own;
    mem_open(&own);
    Box3s box = {0};
    SIZED(&own, box, all->n);
    FILL(box, ((Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)}));
    Flags firm = {0};
    SIZED(&own, firm, all->n);
    FILL(firm, 0);
    for (size_t i = 0; i < all->n; i++) {
        const uint32_t p = AT(*piece, i);
        if (p == NONE) continue;
        Box3 *b = &AT(box, p);
        for (int k = 0; k < 3; k++) { b->lo = lower(b->lo, all->p[i].p[k]); b->hi = upper(b->hi, all->p[i].p[k]); }
        AT(firm, p) = !AT(*soft, i);
    }
    Keyeds by = {0}, spare = {0};
    for (size_t p = 0; p < box.n; p++) if (firm.p[p]) PUSH(&own, by, ((Keyed){(uint32_t)rank(box.p[p].lo.c[0]) ^ 0x80000000u, (uint32_t)p}));
    sort_keyed(&own, &by, &spare, 1);
    for (size_t p = 0; p < box.n; p++) {
        PUSH(m, o.first, (uint32_t)o.boxes.n);
        const Box3 *b = &box.p[p];
        for (size_t i = 0; i < by.n && box.p[by.p[i].v].lo.c[0] <= b->hi.c[0]; i++) if (by.p[i].v != p && meet(b, &box.p[by.p[i].v])) PUSH(m, o.boxes, box.p[by.p[i].v]);
    }
    PUSH(m, o.first, (uint32_t)o.boxes.n);
    mem_close(&own);
    return o;
}
typedef struct { const Winding *wind; const Beside *beside; V3s at; Flags out, soft; Ids piece; } Burying;
static void bury_some(void *of, size_t from, size_t to) {
    Burying *w = of;
    for (size_t i = from; i < to; i++) {
        const V3 p = AT(w->at, i);
        const uint32_t mine = AT(w->piece, i);
        bool may = mine == NONE;
        if (!may) for (uint32_t k = AT(w->beside->first, mine); k < AT(w->beside->first, mine + 1) && !may; k++) may = meet(&(Box3){p, p}, &AT(w->beside->boxes, k));
        AT(w->out, i) = !may || fabsf(winding_at(w->wind, p)) <= (AT(w->soft, i) ? COVERED : BURIED);
    }
}

TurnsBody turns_body(Mem *m, const Mesh *of, float fine, unsigned threads) {
    TurnsBody o = {0};
    Mem own;
    mem_open(&own);
    const Tri3s all = mesh_tri3s(&own, of->at, of->corners);
    double area = 0.;
    for (size_t i = 0; i < all.n; i++) { const Tri3 *t = &all.p[i]; area += .5 * (double)len(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))); }
    o.fine = mostf(fine, (float)sqrt(2. * area / (double)TURNS_MOST));
    if (!(o.fine > 0.f) || !isfinite(o.fine)) o.fine = FLT_MAX;
    Ids piece = {0};
    const Flags soft = sheets_of(&own, of, &all, threads, &piece);
    const Beside beside = beside_of(&own, &all, &piece, &soft);
    Tri3s firm = {0};
    for (size_t i = 0; i < all.n; i++) if (!AT(soft, i)) PUSH(&own, firm, all.p[i]);
    const bool mixed = firm.n < all.n;
    o.wind = winding_new(m, mixed ? firm : all, threads);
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
    Burying points = {.wind = &o.wind, .beside = &beside, .at = of->at}, within_ = {.wind = &o.wind, .beside = &beside, .at = in};
    SIZED(&own, points.out, of->at.n); SIZED(&own, within_.out, in.n); SIZED(&own, points.soft, of->at.n); SIZED(&own, within_.soft, in.n);
    SIZED(&own, points.piece, of->at.n); SIZED(&own, within_.piece, in.n);
    FILL(points.soft, 1); FILL(points.piece, NONE);
    for (size_t i = 0; i < all.n; i++) {
        for (size_t k = 0; k < 3; k++) { const uint32_t v = AT(of->corners, i * 3 + k); if (!soft.p[i]) AT(points.soft, v) = 0; if (!soft.p[i] || points.soft.p[v]) points.piece.p[v] = piece.p[i]; }
        for (size_t j = AT(first, i); j < AT(first, i + 1); j++) { AT(within_.soft, j) = soft.p[i]; AT(within_.piece, j) = piece.p[i]; }
    }
    share(of->at.n, 256, threads, bury_some, &points);
    share(in.n, 256, threads, bury_some, &within_);
    Flags used = {0};
    SIZED(&own, used, of->at.n);
    FILL(used, 0);
    Tri3s skin = {0}, hard = {0};
    for (size_t i = 0; i < all.n; i++) {
        bool seen = false;
        for (size_t k = 0; k < 3; k++) { const uint32_t v = AT(of->corners, i * 3 + k); AT(used, v) = 1; seen |= AT(points.out, v) != 0; }
        for (size_t j = AT(first, i); j < AT(first, i + 1); j++) seen |= AT(within_.out, j) != 0;
        if (seen) { PUSH(&own, skin, all.p[i]); if (!soft.p[i]) PUSH(&own, hard, all.p[i]); }
    }
    // Long slivers lie side by side on round edges, each with a row of its own, and a point may stand there once for each triangle: of places as good as one the first is enough.
    Flags twice = {0};
    SIZED(&own, twice, of->at.n + in.n);
    FILL(twice, 0);
    Keyeds near_ = {0}, spare = {0};
    for (size_t i = 0; i < of->at.n; i++) if (AT(used, i)) PUSH(&own, near_, ((Keyed){same_as(of->at.p[i]) ^ points.soft.p[i], (uint32_t)i}));
    for (size_t i = 0; i < in.n; i++) PUSH(&own, near_, ((Keyed){cell_of(in.p[i], o.fine * .125f) ^ within_.soft.p[i], (uint32_t)(of->at.n + i)}));
    sort_keyed(&own, &near_, &spare, threads);
    for (size_t i = 1; i < near_.n; i++) AT(twice, near_.p[i].v) = near_.p[i].key == near_.p[i - 1].key;
    for (int k = 0; k < 2; k++) {
        for (size_t i = 0; i < of->at.n; i++) if (used.p[i] && points.out.p[i] && points.soft.p[i] == k && !twice.p[i]) PUSH(m, o.at, of->at.p[i]);
        for (size_t i = 0; i < in.n; i++) if (within_.out.p[i] && within_.soft.p[i] == k && !AT(twice, of->at.n + i)) PUSH(m, o.at, in.p[i]);
        if (!k) o.firm = o.at.n;
    }
    o.tree = bvh_new(m, skin.n ? skin : all, threads);
    if (mixed && firm.n) o.solid = bvh_new(m, hard.n ? hard : firm, threads);
    mem_close(&own);
    return o;
}

// ---- a pair
/// What one piece of the work found, of one direction.
typedef struct { TurnsAt first, worst, near, reach; } Found;
LIST(Found, Founds);
enum { PIECE = 512, SPARSE = 64, STRETCH = 32 };
typedef struct {
    const TurnsBody *a, *b;
    V3s at[2];                  // which places of each are led
    TurnsWay way[2];            // a's places in b, and b's in a
    Box3s round_[2];            // by STRETCH steps: what the other takes up of the room round a's places then, and round b's
    float hair, far;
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
    const float hair = w->hair;
    float was = -1.f;           // not asked yet: most never come near enough for it
    V3 q = xf_point(&AT(*way, 0), p);
    const Box3 round_ = bvh_box(&by->tree);
    // No nearer than `last`, no farther than `top`, where it was looked at last; `went` since.
    float last = 0.f, top = INFINITY, went = INFINITY;
    bool inside = false;
    for (size_t i = 0; i < w->steps;) {
        const float near_ = f->near.any ? f->near.far : w->far;
        // Whole stretches of the way on which the other comes nowhere near.
        if (!reach) {
            const float from = (f->worst.any ? 0.f : near_ * 1.0001f) + .01f * hair;
            size_t to = i;
            while (to < w->steps && off_box(&AT(w->round_[w->back], to / STRETCH), p) > from) to = (to / STRETCH + 1) * STRETCH;
            if (to >= w->steps) return;
            if (to > i) { i = to; q = xf_point(&AT(*way, i), p); last = 0.f; top = went = INFINITY; inside = false; }
        }
        // How far it may go unseen, and how far over steps that are known.
        float leap = INFINITY, known = INFINITY;
        // What is far from all of it needs no look at its triangles.
        const float off = off_box(&round_, q);
        if (hits) { leap = f->worst.any ? off + hair : leastf(off + hair, off - near_); known = f->worst.any ? off + f->worst.far : leap; }
        if (reach) known = leap = leastf(leap, !f->reach.any ? 0.f : f->reach.far > 0.f ? off - f->reach.far : i < f->reach.step ? off - hair : INFINITY);
        Near n;
        bool deep = false;
        if (off > 0.f && leap > 0.f) { last = off; top = INFINITY; inside = false; went = 0.f; goto on; }
        if (w->back && hits && was < 0.f) {
            was = was_off(w->a, p, FLT_MAX);
            if (!reach && was <= hair) return;          // it was in the other, or on it, from the start: whatever comes there again is no news
        }
        if (!bvh_nearest(&by->tree, q, top + went < 1e9f ? (top + went) * 1.0001f + 1e-5f : INFINITY, &n) && !bvh_nearest(&by->tree, q, INFINITY, &n)) return;
        // Nothing lay within `last` of where it was, nor lies within n.d of where it is: when the two reach one another, no skin is between, and it is on the same side still.
        // To ask how often the skin goes round it costs more than all else here. (On a sliver as long as a post and .6 mm wide the nearest place is some hundredths of a millimetre off in floats:
        // so near to the skin that it matters it is asked, or what left the post went on being in it in the open air.)
        if (!(went < (last + n.d) * .999f - hair)) inside = off <= 0.f && within_it(&by->wind, q);
        last = top = n.d;
        leap = known = INFINITY;
        // How deep is how far from the closed skin: a sheet within it is no way out.
        float in_ = n.d;
        if (hits && inside && by->solid.tris.n) { Near skin; if (bvh_nearest(&by->solid, q, INFINITY, &skin)) in_ = skin.d; }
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
            const float new_ = in_ > hair ? leastf(in_, w->back ? was : was_off(w->a, q, in_)) : in_;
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
            else if (n.d < near_) {
                // News only where there was clearly more room at the start.
                const float want = 2.f * n.d + hair, room = w->back ? was : was_off(w->a, n.at, want * 1.01f);
                if (room > want) { TurnsAt x; PUT(x, n.d, n.at); f->near = x; }
                leap = leastf(leap, room > want ? 0.f : (want - room) * .25f);
            } else leap = leastf(leap, n.d - near_ + .5f * hair);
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
    const V3s *at = &w->at[w->back];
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
/// What the places `at` of the two find, and by step in `in` where one of them is in the other; what `o` knows already is where they begin.
static void led(Mem *m, Led w, Found *o, Flags *in_, unsigned threads) {
    Mem own;
    mem_open(&own);
    SIZED(m, *in_, w.steps);
    FILL(*in_, 0);
    for (size_t i = 0; i < w.steps; i++) PUSH(&own, w.way[1], back_of(&w.way[0].p[i]));
    for (int k = 0; k < 2; k++) {
        const Box3 b = bvh_box(k ? &w.a->tree : &w.b->tree);
        for (size_t i = 0; i < w.steps; i++) {
            if (i % STRETCH == 0) PUSH(&own, w.round_[k], ((Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)}));
            Box3 *o_ = &AT(w.round_[k], i / STRETCH);
            for (int c = 0; c < 8; c++) { const V3 x = xf_point(&AT(w.way[!k], i), v3(c & 1 ? b.hi.c[0] : b.lo.c[0], c & 2 ? b.hi.c[1] : b.lo.c[1], c & 4 ? b.hi.c[2] : b.lo.c[2])); o_->lo = lower(o_->lo, x); o_->hi = upper(o_->hi, x); }
        }
    }
    // A few places first: what they find lets all the others leap farther. Each piece begins from that alone, so it is the same on any number of threads.
    for (int pass = 0; pass < 4 && w.steps; pass++) {
        w.back = pass & 1;
        w.stride = pass < 2 ? SPARSE : 1;
        w.seed = *o;
        const size_t pieces = (w.at[w.back].n + w.stride - 1) / w.stride / PIECE + 1;
        SIZED(&own, w.found, pieces); SIZED(&own, w.in, pieces * w.steps);
        FILL(w.in, 0);
        w.known = in_->p;
        share(pieces, 1, threads, lead_some, &w);
        for (size_t k = 0; k < pieces; k++) {
            const Found *f = &AT(w.found, k);
            if (f->first.any && (!o->first.any || f->first.step < o->first.step || (f->first.step == o->first.step && f->first.far > o->first.far))) o->first = f->first;
            if (sooner(&f->worst, &o->worst, -1.f)) o->worst = f->worst;
            if (sooner(&f->near, &o->near, 1.f)) o->near = f->near;
            if (sooner(&f->reach, &o->reach, 1.f)) o->reach = f->reach;
            const uint8_t *in = SPAN(w.in, k * w.steps, w.steps);
            for (size_t i = 0; i < w.steps; i++) in_->p[i] |= in[i];
        }
    }
    mem_close(&own);
}
static V3s some_of(const TurnsBody *b, bool sheets) { const size_t n = sheets ? b->at.n - b->firm : b->firm; return (V3s){n ? SPAN(b->at, sheets ? b->firm : 0, n) : NULL, n, n}; }
TurnsPair turns_pair(Mem *m, const TurnsBody *a, const TurnsBody *b, TurnsWay rel, float hair, float far, unsigned what, unsigned threads) {
    TurnsPair o = {0};
    Led w = {.a = a, .b = b, .at = {some_of(a, false), some_of(b, false)}, .hair = hair, .far = far, .what = what, .steps = rel.n};
    w.way[0] = rel;
    Found f = {0};
    led(m, w, &f, &o.in, threads);
    o.first = f.first; o.worst = f.worst;
    // Then the sheets, by themselves: how far a place of a sheet lies in something says nothing of how deep the closed pieces are.
    for (int k = 0; k < 2; k++) {
        f.first = f.worst = (TurnsAt){0};
        w.at[k] = some_of(k ? b : a, true); w.at[!k] = (V3s){0};
        if (w.at[k].n) led(m, w, &f, &o.over[k], threads); else { SIZED(m, o.over[k], rel.n); FILL(o.over[k], 0); }
        o.cross[k] = f.worst;
    }
    o.near = f.near; o.reach = f.reach;
    if (o.worst.any || o.cross[0].any || o.cross[1].any) o.near.any = false;
    return o;
}
