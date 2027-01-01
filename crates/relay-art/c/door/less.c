// A dense mesh brought to so many triangles for its maker: two points become one where the skin changes least by it (Garland and Heckbert's quadrics), laid
// where all the skin they stand for is nearest. On an edge or a rim that is a place along it, never beside it. Then edges that go across a fold are turned
// to lie along it. What has a picture or ways of its own by corner goes to solid/thin.c, which knows seams.
#include "base/sort.h"
#include "door/door.h"
#include "mesh/bvh.h"
#include "solid/solid.h"
#include <math.h>

enum { CHUNK = 12000, RING = 256, KEEP_OF = 3, ENOUGH = 60000 };
static const double RIM_WALL = 4., SEAM_WALL = .1, EVEN = .002,            // what a place along the skin counts beside one off it: flat parts get triangles that are not needles
    STANDS = .35,                           // how square to the skin a triangle may come to stand, as a cosine
    SHARE = .25;                            // how far an error counts by itself and not by how much skin it is of, 0 to 1
/// The sum of squared distances to planes, x' a x + 2 b x + c.
typedef struct { double a[6], b[3], c; } Quadric;
LIST(Quadric, Quadrics);
typedef struct { float cost; uint32_t a, b, va, vb; } Pair;
LIST(Pair, Pairs);
enum { RIM = 1, SEAM = 2, FREE = 4, LINE = 8, STAYS = 16 };      // of a point: on an open edge; where stuffs meet; all round it is its own chunk's; on a line its maker named; where such lines meet or end
typedef struct { uint32_t to[2], of[2]; } Along;                // of a point on a line: the ones before and behind, and which line goes there
LIST(Along, Alongs);
typedef struct {
    D3s at, way; Quadrics q; Floats area;   // way: of all the skin a point stands for, as long as that is large
    Tris tri; Ids next, first, last;        // each point's corners, one behind another; NONE_ ends them
    Ids turn, seen; Flags is;               // of a point: how often it changed, a mark, what it is
    Ids mat;                                // of a triangle, or none
    const Floats *keep; double by;          // by: what keep is raised to
    Alongs line; DoorLines between;         // of points on lines; the edges both of whose ends stay
    size_t left;                            // triangles, once told anew
    uint32_t per; Ids gone;                 // a round over chunks: points in each, triangles gone of each
} Less;
enum { NONE_ = UINT32_MAX };

static void plane(Quadric *q, D3 n, D3 p, double w, double even) {
    const double x = n.c[0], y = n.c[1], z = n.c[2], d = -ddot(n, p);
    q->a[0] += w * (x * x + even); q->a[1] += w * x * y; q->a[2] += w * x * z; q->a[3] += w * (y * y + even); q->a[4] += w * y * z; q->a[5] += w * (z * z + even);
    for (int k = 0; k < 3; k++) q->b[k] += w * (n.c[k] * d - even * p.c[k]);
    q->c += w * (d * d + even * ddot(p, p));
}
static Quadric both(const Quadric *p, const Quadric *q) {
    Quadric o;
    for (int k = 0; k < 6; k++) o.a[k] = p->a[k] + q->a[k];
    for (int k = 0; k < 3; k++) o.b[k] = p->b[k] + q->b[k];
    o.c = p->c + q->c;
    return o;
}
static double off(const Quadric *q, D3 p) {
    const double x = p.c[0], y = p.c[1], z = p.c[2];
    return q->a[0] * x * x + q->a[3] * y * y + q->a[5] * z * z + 2. * (q->a[1] * x * y + q->a[2] * x * z + q->a[4] * y * z + q->b[0] * x + q->b[1] * y + q->b[2] * z) + q->c;
}
/// Where one point for both lies best, and how far off the skin is then.
static double best(const Less *w, uint32_t a, uint32_t b, D3 *at) {
    const Quadric s = both(&w->q.p[a], &w->q.p[b]);
    const D3 pa = w->at.p[a], pb = w->at.p[b], mid = dmul(dadd(pa, pb), .5);
    const uint8_t ra = w->is.p[a] & (RIM | SEAM), rb = w->is.p[b] & (RIM | SEAM);
    D3 p = mid;
    double cost = INFINITY;
    const uint8_t la = w->is.p[a] & (LINE | STAYS), lb = w->is.p[b] & (LINE | STAYS);
    if (la | lb) {
        // A point on a line goes along it, into the next one there; what is beside it goes into it, and never one line into another.
        if (la && lb) {
            const uint32_t x = la & STAYS ? b : a, y = x == a ? b : a;
            if (w->is.p[x] & STAYS) return INFINITY;
            const Along *l = &w->line.p[x], *o = &w->line.p[y];
            const int k = l->to[1] == y;
            const uint32_t past_ = l->to[1 - k];
            if (l->to[k] != y || w->is.p[past_] & w->is.p[y] & STAYS || (!(w->is.p[y] & STAYS) && (o->to[0] == past_ || o->to[1] == past_)) || (w->per && !(w->is.p[past_] & FREE))) return INFINITY;
            const double ca = off(&s, pa), cb = off(&s, pb);
            const bool to_a = w->is.p[a] & STAYS || (!(w->is.p[b] & STAYS) && ca < cb);
            p = to_a ? pa : pb; cost = to_a ? ca : cb;
        } else { p = la ? pa : pb; cost = off(&s, p); }
    } else if (ra != rb) { p = ra ? pa : pb; cost = off(&s, p); }
    else {
        // Along what is straight all places are as good: the one nearest the middle.
        const double size = s.a[0] + s.a[3] + s.a[5], e = 1e-4 * size, x = s.a[0] + e, y = s.a[3] + e, z = s.a[5] + e, xy = s.a[1], xz = s.a[2], yz = s.a[4];
        const double r0 = e * mid.c[0] - s.b[0], r1 = e * mid.c[1] - s.b[1], r2 = e * mid.c[2] - s.b[2];
        const double c0 = y * z - yz * yz, c1 = xz * yz - xy * z, c2 = xy * yz - xz * y, det = x * c0 + xy * c1 + xz * c2;
        if (det > 1e-30 * size * size * size) {
            const double d0 = x * z - xz * xz, d1 = xy * xz - x * yz, e0 = x * y - xy * xy;
            const D3 q = d3((c0 * r0 + c1 * r1 + c2 * r2) / det, (c1 * r0 + d0 * r1 + d1 * r2) / det, (c2 * r0 + d1 * r1 + e0 * r2) / det), d = dsub(q, mid), l = dsub(pa, pb);
            if (ddot(d, d) < 4. * ddot(l, l)) { p = q; cost = off(&s, p); }
        }
        if (cost == INFINITY) { const D3 to[3] = {mid, pa, pb}; for (int i = 0; i < 3; i++) { const double c = off(&s, to[i]); if (c < cost) { cost = c; p = to[i]; } } }
    }
    *at = p;
    cost = cost > 0. ? cost : 0.;
    const double all = (double)w->area.p[a] + (double)w->area.p[b];
    return all > 0. ? cost / sqrt(sqrt(all)) : cost;       // to the SHARE
}

// ---- the cheapest first
static void heap_in(Mem *m, Pairs *h, Pair e) {
    PUSH(m, *h, e);
    size_t i = h->n - 1;
    for (; i; ) { const size_t up = (i - 1) / 2; if (h->p[up].cost <= e.cost) break; h->p[i] = h->p[up]; i = up; }
    h->p[i] = e;
}
static Pair heap_out(Pairs *h) {
    const Pair o = AT(*h, 0), e = h->p[--h->n];
    size_t i = 0;
    for (size_t k; (k = 2 * i + 1) < h->n; i = k) { if (k + 1 < h->n && h->p[k + 1].cost < h->p[k].cost) k++; if (h->p[k].cost >= e.cost) break; h->p[i] = h->p[k]; }
    if (h->n) h->p[i] = e;
    return o;
}
static void ask(const Less *w, Mem *m, Pairs *h, uint32_t a, uint32_t b) {
    if (a > b) { const uint32_t x = a; a = b; b = x; }
    D3 at;
    const float c = (float)best(w, a, b, &at);
    if (c < INFINITY) heap_in(m, h, (Pair){c, a, b, w->turn.p[a], w->turn.p[b]});
}
/// The corners at a point; those of triangles that are gone are taken out. RING: more than that.
static size_t ring(Less *w, uint32_t v, uint32_t out[RING]) {
    size_t n = 0;
    uint32_t *from = &w->first.p[v], last = NONE_;
    for (uint32_t c = *from; c != NONE_; c = w->next.p[c]) {
        if (w->tri.p[c / 3].v[0] == NONE_) { *from = w->next.p[c]; continue; }
        from = &w->next.p[c];
        last = c;
        if (n == RING) return RING;
        out[n++] = c;
    }
    w->last.p[v] = last;
    return n;
}
static uint32_t past(const Less *w, uint32_t corner, uint32_t by) { return w->tri.p[corner / 3].v[(corner % 3 + by) % 3]; }
static double longest(D3 a, D3 b, D3 c) { const D3 x = dsub(b, a), y = dsub(c, b), z = dsub(a, c); return most(ddot(x, x), most(ddot(y, y), ddot(z, z))); }
static D3 one_long(D3 a) { const double l = ddot(a, a); return l > 0. ? dmul(a, 1. / sqrt(l)) : a; }
/// Whether one of the triangles at a point that moves turns over, or comes to next to nothing. `way`: that of the skin it stands for then.
static bool folds(const Less *w, const uint32_t *corners, size_t n, uint32_t other, D3 to, D3 way) {
    for (size_t i = 0; i < n; i++) {
        const uint32_t x = past(w, corners[i], 1), y = past(w, corners[i], 2);
        if (x == other || y == other) continue;
        const D3 p = w->at.p[past(w, corners[i], 0)], a = w->at.p[x], b = w->at.p[y], n0 = dcross(dsub(a, p), dsub(b, p)), n1 = dcross(dsub(a, to), dsub(b, to));
        const double l0 = ddot(n0, n0), l1 = ddot(n1, n1);
        if (ddot(n0, n1) < .2 * sqrt(l0 * l1)) return true;
        // Each turn may be small and the last of many leave it against the skin: so it is held to what its three points stand for, where it does not stand so already, as on a thin rim.
        const D3 beside = dadd(one_long(w->way.p[x]), one_long(w->way.p[y])), all1 = dadd(beside, way), all0 = dadd(beside, one_long(w->way.p[past(w, corners[i], 0)]));
        const double c1 = ddot(n1, all1);
        if (c1 < STANDS * sqrt(l1 * ddot(all1, all1)) && c1 * sqrt(l0 * ddot(all0, all0)) < ddot(n0, all0) * sqrt(l1 * ddot(all1, all1))) return true;
        const double s1 = longest(to, a, b);
        if (l1 < 1e-5 * s1 * s1) { const double s0 = longest(p, a, b); if (l1 * s0 * s0 < l0 * s1 * s1) return true; }
    }
    return false;
}
/// One point of a pair goes into the other, where the skin stays one; how many triangles went.
static size_t join(Less *w, Mem *m, Pairs *h, uint32_t *mark, Pair e) {
    // The one that is on a line, or where lines meet, keeps its number: others know it by that.
    const bool other = w->is.p[e.b] & STAYS || (w->is.p[e.b] & LINE && !(w->is.p[e.a] & LINE));
    const uint32_t a = other ? e.b : e.a, b = other ? e.a : e.b;
    uint32_t ra[RING], rb[RING];
    const size_t na = ring(w, a, ra), nb = ring(w, b, rb);
    if (na == RING || nb == RING || !na || !nb) return 0;
    size_t shared = 0, common = 0;
    const uint32_t one = ++*mark, two = ++*mark;
    for (size_t i = 0; i < na; i++) for (uint32_t k = 1; k < 3; k++) { const uint32_t x = past(w, ra[i], k); w->seen.p[x] = one; shared += x == b; }
    for (size_t i = 0; i < nb; i++) for (uint32_t k = 1; k < 3; k++) { const uint32_t x = past(w, rb[i], k); if (w->seen.p[x] == one) { common++; w->seen.p[x] = two; } }
    if (shared != common || shared > 2 || !shared) return 0;
    const bool rims = w->is.p[a] & w->is.p[b] & RIM;
    if (rims != (shared == 1)) return 0;        // two rims would meet in one point
    if (rims ? na + nb == 2 : na + nb < 7) {
        // All that is left of a crumb: it goes whole.
        if ((w->is.p[a] | w->is.p[b]) & LINE) return 0;
        size_t all = 0;
        for (int j = 0; j < 2; j++) for (size_t i = 0; i < (j ? nb : na); i++) { Tri *t = &w->tri.p[(j ? rb : ra)[i] / 3]; if (t->v[0] != NONE_) all++; *t = (Tri){{NONE_, NONE_, NONE_}}; }
        w->first.p[a] = w->first.p[b] = NONE_;
        w->turn.p[a]++;
        w->turn.p[b]++;
        return all;
    }
    D3 to;
    if (best(w, a, b, &to) == INFINITY) return 0;
    const D3 way = dadd(w->way.p[a], w->way.p[b]), one_way = one_long(way);
    if (folds(w, ra, na, b, to, one_way) || folds(w, rb, nb, a, to, one_way)) return 0;
    w->way.p[a] = way;
    w->at.p[a] = to;
    w->q.p[a] = both(&w->q.p[a], &w->q.p[b]);
    w->area.p[a] += w->area.p[b];
    if (w->is.p[b] & LINE) {            // and so has a: the line goes on from it as it did from b
        const Along l = w->line.p[b];
        const int k = l.to[1] == a;
        const uint32_t on = l.to[1 - k];
        if (!(w->is.p[a] & STAYS)) { Along *o = &w->line.p[a]; const int j = o->to[1] == b; o->to[j] = on; o->of[j] = l.of[1 - k]; }
        if (!(w->is.p[on] & STAYS)) { Along *o = &w->line.p[on]; o->to[o->to[1] == b] = a; }
    }
    w->is.p[a] |= w->is.p[b] & (RIM | SEAM);
    w->turn.p[a]++;
    w->turn.p[b]++;
    size_t gone = 0;
    for (size_t i = 0; i < nb; i++) {
        Tri *t = &w->tri.p[rb[i] / 3];
        if (t->v[0] == a || t->v[1] == a || t->v[2] == a) { *t = (Tri){{NONE_, NONE_, NONE_}}; gone++; } else t->v[rb[i] % 3] = a;
    }
    if (w->last.p[a] != NONE_) w->next.p[w->last.p[a]] = w->first.p[b]; else w->first.p[a] = w->first.p[b];
    w->first.p[b] = NONE_;
    const size_t n = ring(w, a, ra);
    const uint32_t three = ++*mark;
    for (size_t i = 0; i < n && n < RING; i++) for (uint32_t k = 1; k < 3; k++) { const uint32_t x = past(w, ra[i], k); if (w->seen.p[x] != three) { w->seen.p[x] = three; if (w->per == 0 || w->is.p[x] & FREE) ask(w, m, h, a, x); } }
    return gone;
}
static size_t thinned(Less *w, uint32_t from, uint32_t to, size_t had, size_t aim) {
    Mem own;
    mem_open(&own);
    Pairs h = {0};
    // Marks of an earlier round are below what this one begins with.
    uint32_t mark = 0;
    for (uint32_t v = from; v < to; v++) w->seen.p[v] = 0;
    const bool parted = w->per;
    for (uint32_t v = from; v < to; v++) {
        if (parted && !(w->is.p[v] & FREE)) continue;
        for (uint32_t c = w->first.p[v]; c != NONE_; c = w->next.p[c]) {
            if (w->tri.p[c / 3].v[0] == NONE_) continue;
            for (uint32_t k = 1; k < 3; k++) { const uint32_t x = past(w, c, k); if ((k == 1 ? v < x : v < x && w->is.p[v] & w->is.p[x] & RIM) && (!parted || w->is.p[x] & FREE)) ask(w, &own, &h, v, x); }
        }
    }
    size_t gone = 0;
    while (h.n && had - gone > aim && mark < UINT32_MAX - 8) {
        const Pair e = heap_out(&h);
        if (w->turn.p[e.a] == e.va && w->turn.p[e.b] == e.vb) gone += join(w, &own, &h, &mark, e);
    }
    mem_close(&own);
    return gone;
}
static void chunks(void *of, size_t from, size_t to) {
    Less *w = of;
    for (size_t k = from; k < to; k++) {
        const uint32_t a = (uint32_t)k * w->per, b = (uint32_t)least((double)(a + w->per), (double)w->at.n);
        size_t had = 0;             // those it may do with as it likes: near its bounds little can go, and is not to be made up for within
        for (uint32_t v = a; v < b; v++) for (uint32_t c = w->first.p[v]; c != NONE_; c = w->next.p[c]) had += w->tri.p[c / 3].v[0] != NONE_ && c % 3 == 0 && w->is.p[v] & w->is.p[past(w, c, 1)] & w->is.p[past(w, c, 2)] & FREE;
        AT(w->gone, k) = (uint32_t)thinned(w, a, b, had, had / KEEP_OF);
    }
}
/// A mark for each point all of whose triangles are of its chunk: what chunks do is their own then, whoever does which.
static void freed(void *of, size_t from, size_t to) {
    Less *w = of;
    for (size_t v = from; v < to; v++) {
        bool is = true;
        for (uint32_t c = w->first.p[v]; c != NONE_ && is; c = w->next.p[c]) if (w->tri.p[c / 3].v[0] != NONE_) is = past(w, c, 1) / w->per == v / w->per && past(w, c, 2) / w->per == v / w->per;
        w->is.p[v] = (uint8_t)((w->is.p[v] & ~FREE) | (is ? FREE : 0));
    }
}

// ---- what there is to begin with
/// Points near one another have numbers near one another, by the bits of their places in turn.
static uint64_t spread(uint64_t x) {
    x &= 0x1fffff;
    x = (x | x << 32) & 0x1f00000000ffffull; x = (x | x << 16) & 0x1f0000ff0000ffull; x = (x | x << 8) & 0x100f00f00f00f00full; x = (x | x << 4) & 0x10c30c30c30c30c3ull;
    return (x | x << 2) & 0x1249249249249249ull;
}
static void begun(void *of, size_t from, size_t to) {
    Less *w = of;
    for (size_t v = from; v < to; v++) for (uint32_t c = w->first.p[v]; c != NONE_; c = w->next.p[c]) {
        const D3 a = w->at.p[v], b = w->at.p[past(w, c, 1)], e = w->at.p[past(w, c, 2)], n = dcross(dsub(b, a), dsub(e, a));
        const double l = sqrt(ddot(n, n));
        if (!(l > 1e-24)) continue;
        const double k = w->keep ? pow((double)AT(*w->keep, v), w->by) : 1.;
        const D3 way = dmul(n, 1. / l);
        plane(&w->q.p[v], way, dmul(dadd(a, dadd(b, e)), 1. / 3.), l * k, EVEN * EVEN);
        w->area.p[v] += (float)l;
        w->way.p[v] = dadd(w->way.p[v], n);
        // An open edge, and one where two stuffs meet, holds by a wall that stands on it.
        for (uint32_t s = 1; s < 3; s++) {
            const uint32_t x = past(w, c, s);
            bool open = true, seam = false;
            for (uint32_t o = w->first.p[v]; o != NONE_; o = w->next.p[o]) if (past(w, o, 3 - s) == x) { open = false; seam |= w->mat.n && w->mat.p[o / 3] != w->mat.p[c / 3]; }
            const bool named = w->is.p[v] & LINE && !(w->is.p[v] & STAYS) && (w->line.p[v].to[0] == x || w->line.p[v].to[1] == x);
            if (!open && !seam && !named) continue;
            if (open || seam) w->is.p[v] |= open ? RIM : SEAM;
            const D3 along = dsub(w->at.p[x], a), out = dcross(along, way);
            const double far = sqrt(ddot(out, out));
            if (far > 1e-12) plane(&w->q.p[v], dmul(out, 1. / far), a, (open || named ? RIM_WALL : SEAM_WALL) * far * far * k, 0.);
        }
    }
}

// ---- edges along the folds
#define NEEDLE 25.f
typedef struct { Mesh *s; const EdgeMap *e; const Bvh *skin; Ids *mat; const Keyeds *lines; Flags fresh; Floats gain; Ids at; } Turning;
static float missed(const Turning *w, V3 a, V3 b) {
    float o = 0.f;
    for (int i = 1; i < 4; i++) { Near n; const V3 p = lerp(a, b, (float)i * .25f); if (bvh_nearest(w->skin, p, INFINITY, &n)) o += n.d * n.d; }
    return o;
}
/// How many times as long as high a triangle is.
static float slim(V3 a, V3 b, V3 c) {
    const float l = mostf(len(sub(b, a)), mostf(len(sub(c, b)), len(sub(a, c)))), n = len(cross(sub(b, a), sub(c, a)));
    return n > 0.f ? l * l / n : INFINITY;
}
static bool lies(const Turning *w, V3 a, V3 b, V3 c) {
    const V3 n = cross(sub(b, a), sub(c, a));
    const float l = len(n);
    Near on;
    if (!(l > 0.f) || !bvh_nearest(w->skin, mul(add(a, add(b, c)), 1.f / 3.f), INFINITY, &on)) return false;
    const Tri3 *t = &AT(w->skin->tris, on.tri);
    const V3 y = cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]));
    return dot(n, y) > .5f * l * len(y);
}
static size_t corner_of(const Mesh *s, uint32_t face, uint32_t a, uint32_t b) {
    for (size_t k = 0; k < 3; k++) if (AT(s->corners, face * 3 + k) == a && AT(s->corners, face * 3 + (k + 1) % 3) == b) return k;
    return 3;
}
/// The four points of an edge with a triangle on each side: a, b and what lies across from it.
static bool four(const Turning *w, size_t e, uint32_t f[2], uint32_t v[4]) {
    if (!edge_twins(w->e, e, f) || f[0] == f[1]) return false;
    v[0] = AT(w->e->ends, e).v[0]; v[1] = AT(w->e->ends, e).v[1];
    size_t k = corner_of(w->s, f[0], v[0], v[1]);
    if (k == 3) { const uint32_t x = f[0]; f[0] = f[1]; f[1] = x; k = corner_of(w->s, f[0], v[0], v[1]); }
    const size_t j = corner_of(w->s, f[1], v[1], v[0]);
    if (k == 3 || j == 3) return false;
    v[2] = AT(w->s->corners, f[0] * 3 + (k + 2) % 3); v[3] = AT(w->s->corners, f[1] * 3 + (j + 2) % 3);
    return v[2] != v[3];
}
static uint64_t pair_of(uint32_t a, uint32_t b) { return (uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a); }
static bool on_line(const Keyeds *l, uint32_t a, uint32_t b) {
    const uint64_t key = pair_of(a, b);
    size_t lo = 0, hi = l->n;
    while (lo < hi) { const size_t mid = (lo + hi) / 2; if (l->p[mid].key < key) lo = mid + 1; else hi = mid; }
    return lo < l->n && l->p[lo].key == key;
}
static void gains(void *of, size_t from, size_t to) {
    Turning *w = of;
    for (size_t e = from; e < to; e++) {
        uint32_t f[2], v[4];
        w->gain.p[e] = 0.f;
        if (!four(w, e, f, v) || !(AT(w->fresh, f[0]) | AT(w->fresh, f[1])) || on_line(w->lines, v[0], v[1])) continue;
        const V3 a = AT(w->s->at, v[0]), b = AT(w->s->at, v[1]), c = AT(w->s->at, v[2]), d = AT(w->s->at, v[3]);
        const float was = missed(w, a, b), l = leastf(len(sub(b, a)), len(sub(d, c))), high0 = mostf(slim(a, b, c), slim(b, a, d)), high1 = mostf(slim(a, d, c), slim(d, b, c));
        const bool seam = w->mat && AT(*w->mat, f[0]) != AT(*w->mat, f[1]);
        float gain = 0.f;
        if (was > 1e-8f * l * l && !seam && (high1 < NEEDLE || high1 < high0)) { const float is = missed(w, c, d); if (is < .7f * was && lies(w, a, d, c) && lies(w, d, b, c)) gain = was - is; }
        // Of a needle the edge is turned where the skin goes no farther by that than a hundredth or two of what is there is long.
        if (!(gain > 0.f) && high0 > NEEDLE && high1 < .7f * high0) {
            const V3 n = unit(cross(sub(b, a), sub(c, a))), o = unit(cross(sub(a, b), sub(d, b)));
            const V3 beside = slim(a, b, c) > slim(b, a, d) ? o : n, n0 = cross(sub(d, a), sub(c, a)), n1 = cross(sub(b, d), sub(c, d));
            const float x = len(sub(b, a)), high = x / high0, is = dot(n, o);
            if (is > .5f && high * sqrtf(mostf(1.f - is * is, 0.f)) < .02f * l && dot(n0, beside) > .5f * len(n0) && dot(n1, beside) > .5f * len(n1)) gain = 1e-30f * leastf(high0, 1e6f);
        }
        w->gain.p[e] = gain;
    }
}
static uint64_t least_first(float x) { uint32_t b; memcpy(&b, &x, 4); return UINT32_MAX - b; }     // for sorting: the largest is the least
static void along_folds(Mesh *s, const Bvh *skin, const Keyeds *lines, unsigned threads) {
    Layer *l = mesh_layer(s, "mat");
    Mem keep;
    mem_open(&keep);
    Turning w = {.s = s, .skin = skin, .mat = l ? &l->data.u32 : NULL, .lines = lines};
    SIZED(&keep, w.fresh, faces_of(s)); FILL(w.fresh, 1);
    for (int round = 0; round < 12; round++) {
        Mem own;
        mem_open(&own);
        const EdgeMap e = edges_of(&own, s, threads);
        w.e = &e;
        w.gain = (Floats){0};
        SIZED(&own, w.gain, e.ends.n);
        share(e.ends.n, 256, threads, gains, &w);
        Keyeds by = {0}, spare = {0};           // the most to gain first
        for (size_t i = 0; i < e.ends.n; i++) if (w.gain.p[i] > 0.f) PUSH(&own, by, (Keyed){least_first(w.gain.p[i]), (uint32_t)i});
        if (!by.n) { mem_close(&own); break; }
        sort_keyed(&own, &by, &spare, threads);
        Ids first = {0}, all = {0};
        SIZED(&own, first, s->at.n + 2); FILL(first, 0);
        for (size_t i = 0; i < e.ends.n; i++) for (int k = 0; k < 2; k++) AT(first, AT(e.ends, i).v[k] + 2)++;
        for (size_t i = 2; i < first.n; i++) AT(first, i) += AT(first, i - 1);
        SIZED(&own, all, e.ends.n * 2);
        for (size_t i = 0; i < e.ends.n; i++) for (int k = 0; k < 2; k++) AT(all, AT(first, AT(e.ends, i).v[k] + 1)++) = AT(e.ends, i).v[1 - k];
        Flags met = {0}, held = {0};
        SIZED(&own, met, faces_of(s)); FILL(met, 0);
        SIZED(&own, held, s->at.n); FILL(held, 0);
        size_t n = 0;
        for (size_t i = 0; i < by.n; i++) {
            uint32_t f[2], v[4];
            if (!four(&w, by.p[i].v, f, v) || AT(met, f[0]) || AT(met, f[1]) || AT(held, v[2]) || AT(held, v[3])) continue;
            bool there = false;
            for (uint32_t k = AT(first, v[2]); k < AT(first, v[2] + 1) && !there; k++) there = AT(all, k) == v[3];
            if (there) continue;
            const uint32_t to[2][3] = {{v[0], v[3], v[2]}, {v[3], v[1], v[2]}};
            // Where stuffs meet a needle alone is turned, and becomes of its neighbour's: the line between them moves by less than it is high.
            if (w.mat && AT(*w.mat, f[0]) != AT(*w.mat, f[1])) { const V3 a = AT(s->at, v[0]), b = AT(s->at, v[1]); const int k = slim(a, b, AT(s->at, v[2])) > slim(b, a, AT(s->at, v[3])) ? 0 : 1; AT(*w.mat, f[k]) = AT(*w.mat, f[1 - k]); }
            for (int q = 0; q < 2; q++) { for (size_t k = 0; k < 3; k++) AT(s->corners, f[q] * 3 + k) = to[q][k]; AT(met, f[q]) = 1; }
            AT(held, v[2]) = AT(held, v[3]) = 1;
            n++;
        }
        memcpy(w.fresh.p, met.p, met.n);
        mem_close(&own);
        if (!n) break;
    }
    mem_close(&keep);
}

static Mesh taken(Mem *m, const Less *w, D3 from, double size, DoorLines *lines) {
    Mem own;
    mem_open(&own);
    Ids to = {0}, mat = {0};
    V3s at = {0};
    Tris tris = {0};
    SIZED(&own, to, w->at.n); FILL(to, NONE_);
    for (size_t f = 0; f < w->tri.n; f++) {
        Tri t = w->tri.p[f];
        if (t.v[0] == NONE_) continue;
        for (int k = 0; k < 3; k++) {
            uint32_t *x = &AT(to, t.v[k]);
            if (*x == NONE_) { const D3 p = AT(w->at, t.v[k]); *x = (uint32_t)at.n; PUSH(&own, at, v3((float)(p.c[0] * size + from.c[0]), (float)(p.c[1] * size + from.c[1]), (float)(p.c[2] * size + from.c[2]))); }
            t.v[k] = *x;
        }
        PUSH(&own, tris, t);
        if (w->mat.n) PUSH(&own, mat, AT(w->mat, f));
    }
    // Each edge along a line once: by the lower of its ends, or by the one that does not stay.
    for (size_t v = 0; lines && v < w->line.n; v++) {
        if (!(w->is.p[v] & LINE) || w->is.p[v] & STAYS || AT(to, v) == NONE_) continue;
        for (int k = 0; k < 2; k++) { const uint32_t x = w->line.p[v].to[k]; if (AT(to, x) != NONE_ && (w->is.p[x] & STAYS || v < x)) PUSH(m, *lines, (DoorLine){{to.p[v], to.p[x]}, w->line.p[v].of[k]}); }
    }
    for (size_t i = 0; lines && i < w->between.n; i++) { const DoorLine l = w->between.p[i]; if (AT(to, l.at[0]) != NONE_ && AT(to, l.at[1]) != NONE_) PUSH(m, *lines, (DoorLine){{to.p[l.at[0]], to.p[l.at[1]]}, l.of}); }
    Mesh o = mesh_of_tris(m, at, tris);
    if (mat.n && !mesh_set(m, &o, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat})) give_up("a stuff for each triangle that does not fit");
    mem_close(&own);
    return o;
}

/// Its triangles by the points' new numbers, and what each point stands for; whether it is open anywhere.
static void lined(Mem *m, Less *w, const DoorLines *lines, Ids to) {
    const size_t points = w->at.n;
    Ids many = {0};
    Keyeds all = {0}, spare = {0};
    SIZED(m, w->line, points); FILL(w->line, ((Along){{NONE_, NONE_}, {0, 0}})); SIZED(m, many, points); FILL(many, 0);
    w->between = (DoorLines){0};
    for (size_t i = 0; i < lines->n; i++) { const uint32_t a = AT(to, lines->p[i].at[0]), b = AT(to, lines->p[i].at[1]); if (a != b) PUSH(m, all, (Keyed){pair_of(a, b), lines->p[i].of}); }
    sort_keyed(m, &all, &spare, 1);
    size_t n = 0;
    for (size_t i = 0; i < all.n; i++) if (!i || all.p[i].key != all.p[i - 1].key) all.p[n++] = all.p[i];
    all.n = n;
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 2; k++) {
        const uint32_t v = (uint32_t)(all.p[i].key >> (k ? 0 : 32)), x = (uint32_t)(all.p[i].key >> (k ? 32 : 0));
        const uint32_t at = AT(many, v)++;
        if (at < 2) { AT(w->line, v).to[at] = x; AT(w->line, v).of[at] = all.p[i].v; }
    }
    for (size_t v = 0; v < points; v++) if (AT(many, v)) {
        bool stays = AT(many, v) != 2 || w->line.p[v].of[0] != w->line.p[v].of[1];
        if (!stays) {               // a corner of a line stays too
            const D3 a = dsub(w->at.p[v], w->at.p[w->line.p[v].to[0]]), b = dsub(w->at.p[w->line.p[v].to[1]], w->at.p[v]);
            stays = ddot(a, b) < .82 * sqrt(ddot(a, a) * ddot(b, b));
        }
        w->is.p[v] |= LINE | (stays ? STAYS : 0);
    }
    for (size_t i = 0; i < n; i++) { const uint32_t a = (uint32_t)(all.p[i].key >> 32), b = (uint32_t)all.p[i].key; if (w->is.p[a] & w->is.p[b] & STAYS) PUSH(m, w->between, (DoorLine){{a, b}, all.p[i].v}); }
}
static bool laid_out(Mem *m, Less *w, const Mesh *of, Ids to, const DoorLines *lines, unsigned threads) {
    const size_t points = w->at.n, faces = faces_of(of);
    SIZED(m, w->q, points); SIZED(m, w->area, points); SIZED(m, w->way, points); SIZED(m, w->first, points); SIZED(m, w->last, points); SIZED(m, w->turn, points); SIZED(m, w->seen, points); SIZED(m, w->is, points);
    FILL(w->q, (Quadric){0}); FILL(w->area, 0.f); FILL(w->way, d3(0., 0., 0.)); FILL(w->first, NONE_); FILL(w->last, NONE_); FILL(w->turn, 0); FILL(w->seen, 0); FILL(w->is, 0);
    SIZED(m, w->tri, faces); SIZED(m, w->next, faces * 3);
    w->left = 0;
    for (size_t f = 0; f < faces; f++) {
        Tri t;
        for (int k = 0; k < 3; k++) t.v[k] = AT(to, of->corners.p[f * 3 + (size_t)k]);
        // One with a point twice is none.
        if (t.v[0] == t.v[1] || t.v[1] == t.v[2] || t.v[0] == t.v[2]) t = (Tri){{NONE_, NONE_, NONE_}}; else w->left++;
        w->tri.p[f] = t;
    }
    for (size_t c = faces * 3; c-- > 0;) { const uint32_t v = w->tri.p[c / 3].v[c % 3]; w->next.p[c] = NONE_; if (v != NONE_) { w->next.p[c] = AT(w->first, v); w->first.p[v] = (uint32_t)c; } }
    if (lines) lined(m, w, lines, to);
    share(points, 4096, threads, begun, w);
    for (size_t v = 0; v < points; v++) if (w->is.p[v] & RIM) return true;
    return false;
}
/// Points on rims that lie in one place become the first of them; whether there were any.
static bool sewn(Mem *m, const Less *w, Ids *to, const Keyeds *order) {
    Ids is = {0};
    SIZED(m, is, w->at.n);
    bool any = false;
    for (size_t i = 0, run = 0; i < is.n; i++) {
        is.p[i] = (uint32_t)i;
        if (order->p[i].key != order->p[run].key) run = i;
        if (!(w->is.p[i] & RIM)) continue;
        for (size_t j = run; j < i && j < run + 64; j++) if (is.p[j] == j && w->is.p[j] & RIM && !memcmp(&w->at.p[i], &w->at.p[j], sizeof(D3))) { is.p[i] = (uint32_t)j; any = true; break; }
    }
    for (size_t i = 0; i < to->n && any; i++) to->p[i] = AT(is, to->p[i]);
    return any;
}
bool door_less(Mem *m, const Mesh *of, size_t tris, const Floats *keep, const DoorLines *lines, DoorLines *kept, unsigned threads, Mesh *out) {
    const size_t faces = faces_of(of), points = of->at.n;
    Box3 box;
    if (of->corners.n != faces * 3 || faces <= tris || mesh_layer(of, "uv") || mesh_layer(of, "normal") || !mesh_box(of, &box)) return false;
    Mem own;
    mem_open(&own);
    const D3 from = wide(box.lo);
    const D3 e = dsub(wide(box.hi), from);
    const double size = most(e.c[0], most(e.c[1], e.c[2]));
    bool done = false;
    if (size > 0.) {
        Less w = {.by = 3. - SHARE};
        Keyeds order = {0}, spare = {0};
        SIZED(&own, order, points);
        for (size_t i = 0; i < points; i++) {
            const D3 p = dmul(dsub(wide(of->at.p[i]), from), 2097151. / size);
            order.p[i] = (Keyed){spread((uint64_t)p.c[0]) | spread((uint64_t)p.c[1]) << 1 | spread((uint64_t)p.c[2]) << 2, (uint32_t)i};
        }
        sort_keyed(&own, &order, &spare, threads);
        Ids to = {0};
        Floats finer = {0};
        SIZED(&own, to, points); SIZED(&own, w.at, points);
        for (size_t i = 0; i < points; i++) { const uint32_t x = order.p[i].v; to.p[x] = (uint32_t)i; w.at.p[i] = dmul(dsub(wide(of->at.p[x]), from), 1. / size); if (keep) PUSH(&own, finer, AT(*keep, x)); }
        if (keep) w.keep = &finer;
        const Layer *mat = mesh_layer(of, "mat");
        if (mat && mat->by == BY_FACE && mat->data.kind == OF_U32) w.mat = mat->data.u32;
        // Where it is open, and only because its triangles have points of their own, those in one place are one.
        if (laid_out(&own, &w, of, to, lines, threads) && sewn(&own, &w, &to, &order)) (void)laid_out(&own, &w, of, to, lines, threads);
        // Every tunnel through it needs a dozen triangles or two and stays here: with fewer than that for each, solid/thin.c closes them.
        size_t used = 0;
        for (size_t i = 0; i < points; i++) used += w.first.p[i] != NONE_;
        const bool holed = w.left / 2 > used && tris / 12 < w.left / 2 - used;
        if (holed) { mem_close(&own); return false; }
        // What goes without a word goes piece by piece, each on its own; the pieces are other ones each time.
        const size_t enough = tris * 6 > ENOUGH ? tris * 6 : ENOUGH;
        for (uint32_t per = CHUNK; w.left > enough * 2 && per < points; per = per * 3 + 1000) {
            w.per = per;
            share(points, 4096, threads, freed, &w);
            w.gone = (Ids){0};
            SIZED(&own, w.gone, (points + per - 1) / per); FILL(w.gone, 0);
            share(w.gone.n, 1, threads, chunks, &w);
            for (size_t i = 0; i < w.gone.n; i++) w.left -= AT(w.gone, i);
        }
        w.per = 0;
        if (w.left > enough) w.left -= thinned(&w, 0, (uint32_t)points, w.left, enough);
        const Mesh skin = taken(&own, &w, from, size, NULL);
        // What could not go once may when all round it has changed.
        for (size_t had = SIZE_MAX; w.left > tris && w.left < had;) { had = w.left; w.left -= thinned(&w, 0, (uint32_t)points, w.left, tris); }
        // Where skins touch each other it may come to no less by itself.
        DoorLines on = {0};
        Mesh all = taken(&own, &w, from, size, &on), rest;
        if (w.left <= tris || on.n || (w.left < faces / 4 && !solid_fewer(&own, &all, tris, 0.f, &rest))) {
            *out = mesh_copy(m, w.left <= tris || on.n ? &all : &rest);
            const Bvh tree = bvh_new(&own, mesh_tri3s(&own, skin.at, skin.corners), threads);
            Keyeds named = {0}, room = {0};
            for (size_t i = 0; i < on.n; i++) { PUSH(&own, named, (Keyed){pair_of(on.p[i].at[0], on.p[i].at[1]), 0}); PUSH(m, *kept, on.p[i]); }
            sort_keyed(&own, &named, &room, threads);
            along_folds(out, &tree, &named, threads);
            done = true;
        }
    }
    mem_close(&own);
    return done;
}
