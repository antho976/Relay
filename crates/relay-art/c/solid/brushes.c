// The sculptor's brushes: what a hand does to clay on a screen, by places and numbers. Each goes over the skin as it lies then: its triangles are cut finer under
// the brush and nowhere else, every point there is weighed by how far it is from the stroke, moved in small steps with the triangles set right between
// them, and drawn together again where they came to lie too close. (Weathering, which goes over a whole body, is sculpt.c's.)
#include "solid/in.h"

static const uint32_t NONE = UINT32_MAX;
enum { LINE_MOST = 400, NET_MOST = 12000000, DABS_MOST = 20000 };

/// A place of a stroke on the skin: which way that faces there, which way the stroke goes on, how wide and strong it is there, how far along, and how high the plane lies.
typedef struct { V3 p, n, on; float r, in, far, off; } Sample;
LIST(Sample, Samples);
typedef struct { Bvh tree; Box3 box; uint32_t from; float r; } Stroke;
LIST(Stroke, Strokes);
typedef struct {
    Mem *mem, *say;                         // the net's lists'
    Mem own;                                // this stroke's
    Net *n;
    const Brush *b;
    const struct SculptNeeds *by;
    unsigned threads;
    float size, reach, edge;                // how large the body is, how far the brush goes, how long an edge under it is at most
    bool all;                               // over the whole skin, with no stroke
    Samples samples;
    Edges segs;                             // two samples each, or one twice
    Ids ends;                               // up to which segment each line goes
    Bvh tree;                               // of the segments
    Strokes lines;                          // and of each line's own, where there are several
    Ids near, points, slot;                 // the triangles it works on, their points, and each point's place among those
    Floats off, want, much;                 // of each point of the net: how far from the stroke, how long its edges may be, how much it is moved
    V3s go;                                 // and where to
    Ids each;                               // where the edges of each near point begin, as `edges_near` last laid them
    Flags open;                             // and whether not all of its triangles are among `near`: such a point stays
    bool dead;                              // some triangles are none any more
    Flags thin;                             // of the net's points as they were before it moved: an edge as thin as a knife's is there, and no fold
    size_t most;                            // near triangles it may come to while it is moved; 0: any number
    size_t other;                           // from which sample on it is the other side of the mirror
} Hand;

static float fell(float u, float fall) {
    if (u >= 1.f) return 0.f;
    if (fall < -1.5f) return sqrtf(mostf(1.f - u * u, 0.f));
    if (fall < 0.f) return (1.f - u) * (1.f - u);
    const float x = mostf((u - fall) / mostf(1.f - fall, 1e-3f), 0.f), y = 1.f - x * x;
    return y * y;
}
static V3 at_point(const Hand *h, uint32_t v) { return AT(h->n->p, v); }
static Tri tri(const Hand *h, uint32_t f) { return AT(h->n->tris, f); }
static bool gone(Tri t) { return t.v[0] == NONE; }
static V3 raw(const Hand *h, Tri t) { const V3 a = at_point(h, t.v[0]); return cross(sub(at_point(h, t.v[1]), a), sub(at_point(h, t.v[2]), a)); }
/// Beside `n`, long one.
static V3 beside(V3 n, V3 like) {
    V3 d = sub(like, mul(n, dot(like, n)));
    if (len(d) < 1e-3f) { like = fabsf(n.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(0.f, 1.f, 0.f); d = sub(like, mul(n, dot(like, n))); }
    return unit(d);
}

// ---- where its places lie on the skin
enum { CHUNK = 8192 };
typedef struct { const Net *n; V3s at, to; const Flags *cast; Floats best; Ids which; V3s spot; size_t chunks; bool rays; } Finding;
/// The nearest of all triangles to each place, or the first that a ray meets: each piece of them its own best.
static void finding(void *of, size_t from, size_t to) {
    Finding *w = of;
    const size_t k = w->at.n;
    for (size_t c = from; c < to; c++) for (size_t f = c * CHUNK, end = (c + 1) * CHUNK < w->n->tris.n ? (c + 1) * CHUNK : w->n->tris.n; f < end; f++) {
        const Tri t = w->n->tris.p[f];
        if (gone(t)) continue;
        const Tri3 q = {{AT(w->n->p, t.v[0]), AT(w->n->p, t.v[1]), AT(w->n->p, t.v[2])}};
        const V3 mid = mul(add(q.p[0], add(q.p[1], q.p[2])), 1.f / 3.f);
        const float round_ = sqrtf(mostf(dot(sub(q.p[0], mid), sub(q.p[0], mid)), mostf(dot(sub(q.p[1], mid), sub(q.p[1], mid)), dot(sub(q.p[2], mid), sub(q.p[2], mid)))));
        for (size_t i = 0; i < k; i++) {
            float *best = &w->best.p[c * k + i];
            const V3 at = w->at.p[i], e = sub(mid, at);
            if (w->cast->p[i]) {
                const V3 d = w->to.p[i];
                const float along = dot(e, d), over = dot(e, e) - along * along;
                if (over > round_ * round_ * 1.001f + 1e-12f || along - round_ > *best) continue;
                const V3 x = sub(q.p[1], q.p[0]), y = sub(q.p[2], q.p[0]), s = cross(d, y);
                const float det = dot(x, s);
                if (fabsf(det) < 1e-30f) continue;
                const V3 a = sub(at, q.p[0]), z = cross(a, x);
                const float u = dot(a, s) / det, v = dot(d, z) / det, l = dot(y, z) / det;
                if (u < 0.f || v < 0.f || u + v > 1.f || l < 0.f || !(l < *best)) continue;
                *best = l; w->which.p[c * k + i] = (uint32_t)f; w->spot.p[c * k + i] = add(at, mul(d, l));
                continue;
            }
            const float lies = sqrtf(dot(e, e)) - round_;
            if (lies > *best) continue;
            const V3 on = nearest_on(at, &q);
            const float l = len(sub(on, at));
            if (l < *best) { *best = l; w->which.p[c * k + i] = (uint32_t)f; w->spot.p[c * k + i] = on; }
        }
    }
}
/// `at` go onto the skin; `off` how far that was, below 0 where a ray meets nothing.
static void onto(Hand *h, V3s *at, const Flags *cast, V3s to, Floats *off, Ids *which) {
    const size_t k = at->n;
    Finding w = {.n = h->n, .at = *at, .to = to, .cast = cast, .chunks = (h->n->tris.n + CHUNK - 1) / CHUNK};
    SIZED(&h->own, *off, k);
    SIZED(&h->own, *which, k);
    if (k * h->n->tris.n > 60000000) {
        // So many that a tree is made sooner.
        Tri3s t = {0};
        SIZED(&h->own, t, h->n->tris.n);
        for (size_t f = 0; f < t.n; f++) { const Tri q = h->n->tris.p[f]; for (int c = 0; c < 3; c++) t.p[f].p[c] = gone(q) ? v3(1e18f, 1e18f, 1e18f) : AT(h->n->p, q.v[c]); }
        const Bvh tree = bvh_new(&h->own, t, h->threads);
        for (size_t i = 0; i < k; i++) {
            Near q; Hit hit;
            off->p[i] = -1.f;
            which->p[i] = NONE;
            if (cast->p[i]) { if (bvh_ray(&tree, at->p[i], to.p[i], h->size * 8.f, &hit)) { at->p[i] = add(at->p[i], mul(to.p[i], hit.t)); off->p[i] = 0.f; which->p[i] = hit.tri; } }
            else if (bvh_nearest(&tree, at->p[i], 1e9f, &q)) { at->p[i] = q.at; off->p[i] = q.d; which->p[i] = q.tri; }
        }
        return;
    }
    SIZED(&h->own, w.best, w.chunks * k);
    SIZED(&h->own, w.which, w.chunks * k);
    SIZED(&h->own, w.spot, w.chunks * k);
    FILL(w.best, 1e18f);
    FILL(w.which, NONE);
    share(w.chunks, 1, h->threads, finding, &w);
    for (size_t i = 0; i < k; i++) {
        size_t best = i;
        for (size_t c = 1; c < w.chunks; c++) if (w.best.p[c * k + i] < w.best.p[best]) best = c * k + i;
        const bool any = w.chunks && w.which.p[best] != NONE;
        which->p[i] = any ? w.which.p[best] : NONE;
        off->p[i] = !any ? -1.f : cast->p[i] ? 0.f : w.best.p[best];
        if (any) at->p[i] = w.spot.p[best];
    }
}

/// On a thin wall the nearest skin may be its other side: those that face against `like` go through it to the side meant, if that is no farther than `far`.
static void same_side(Hand *h, V3s *at, V3s like, const Ids *which, float far) {
    V3s ask = {0}, to = {0};
    Flags cast = {0};
    Ids whose = {0}, met = {0};
    Floats off = {0};
    for (uint32_t i = 0; i < at->n; i++) {
        if (which->p[i] == NONE || !(dot(like.p[i], like.p[i]) > 0.f) || dot(unit(raw(h, tri(h, which->p[i]))), like.p[i]) > -0.3f) continue;
        PUSH(&h->own, ask, add(at->p[i], mul(like.p[i], far * 1e-4f)));
        PUSH(&h->own, to, like.p[i]);
        PUSH(&h->own, cast, 1);
        PUSH(&h->own, whose, i);
    }
    if (!ask.n) return;
    onto(h, &ask, &cast, to, &off, &met);
    for (size_t k = 0; k < ask.n; k++) {
        const uint32_t i = whose.p[k];
        if (off.p[k] < 0.f || dot(raw(h, tri(h, met.p[k])), like.p[i]) <= 0.f || len(sub(ask.p[k], at->p[i])) > far) continue;
        at->p[i] = ask.p[k];
        which->p[i] = met.p[k];
    }
}
/// Smooth through places, `each` steps between two.
static V3s through(Mem *mem, const V3 *p, size_t n, int each) {
    V3s o = {0};
    for (size_t i = 0; i + 1 < n; i++) for (int e = 0; e < each; e++) {
        const V3 a = p[i ? i - 1 : 0], b = p[i], c = p[i + 1], d = p[i + 2 < n ? i + 2 : n - 1];
        const float t = (float)e / (float)each;
        V3 x;
        for (int k = 0; k < 3; k++) x.c[k] = n < 3 ? b.c[k] + (c.c[k] - b.c[k]) * t : b.c[k] + 0.5f * t * (c.c[k] - a.c[k] + t * (2.f * a.c[k] - 5.f * b.c[k] + 4.f * c.c[k] - d.c[k] + t * (3.f * (b.c[k] - c.c[k]) + d.c[k] - a.c[k])));
        PUSH(mem, o, x);
    }
    if (n) PUSH(mem, o, p[n - 1]);
    return o;
}
static V3 mirrored(const Brush *b, V3 p, bool way) { return sub(p, mul(b->mirror_way, 2.f * dot(way ? p : sub(p, b->mirror_at), b->mirror_way))); }

typedef struct { V3s at, skin, n; Ids ends, which; } Lines;      // n: which way the skin faces at each place, nought where that was not asked
static const char *const NAMES[] = {"build", "layer", "inflate", "crease", "pinch", "flat", "trim", "smooth", "polish", "move", "hook", "twist", "stamp"};
/// The places as said, those on the skin found there, and then the other side's.
static Why lines_of(Hand *h, Lines *l) {
    const Brush *b = h->b;
    const Box3 box = net_box(h->n);
    // Of a line that leaves the skin only its first place is looked for there; what turns about a line is not on the skin at all.
    const bool first = b->is == SCULPT_MOVE || b->is == SCULPT_HOOK, axis = b->is == SCULPT_TWIST;
    V3s ask = {0}, to = {0};
    Flags cast = {0};
    Ids whose = {0};
    for (size_t i = 0, k = 0; k < b->ends.n; k++) for (const size_t from = i, end = b->ends.p[k]; i < end; i++) {
        const bool seen = AT(b->flat, i);
        V3 p = AT(b->at, i), d = v3(0.f, 0.f, 0.f);
        PUSH(&h->own, l->at, p);
        if ((first && i > from) || (axis && end - from > 1)) continue;
        if (seen) {
            d = b->eyed ? unit(sub(p, b->eye)) : mul(b->to, -1.f);
            if (b->eyed) p = b->eye; else p = add(p, mul(b->to, h->size * 2.f + fabsf(dot(sub(p, box.lo), b->to))));
        }
        PUSH(&h->own, ask, p);
        PUSH(&h->own, to, d);
        PUSH(&h->own, cast, seen);
        PUSH(&h->own, whose, (uint32_t)i);
    }
    Floats off = {0};
    Ids which = {0};
    if (ask.n) onto(h, &ask, &cast, to, &off, &which);
    SIZED(&h->own, l->skin, l->at.n);
    SIZED(&h->own, l->which, l->at.n);
    copy(l->skin.p, l->at.p, l->at.n * sizeof *l->at.p);
    FILL(l->which, NONE);
    for (size_t i = 0; i < ask.n; i++) {
        const uint32_t v = whose.p[i];
        const V3 p = AT(l->at, v);
        const D3 q = wide(p);
        if (off.p[i] < 0.f && cast.p[i]) {
            // Seen just beside the body: its rim is meant.
            float best = mostf(h->size * 0.06f, h->reach);
            for (size_t k = 0; k < h->n->p.n; k++) { const V3 d = sub(h->n->p.p[k], ask.p[i]), e = sub(d, mul(to.p[i], dot(d, to.p[i]))); const float o = len(e); if (o < best) { best = o; l->skin.p[v] = h->n->p.p[k]; off.p[i] = 0.f; } }
            if (off.p[i] == 0.f) continue;
        }
        if (off.p[i] < 0.f) return solid_why(h->say, "sculpt(\"%s\") place %u, (%.3f, %.3f, %.3f) m, meets nothing: seen that way no skin is behind it, nor near; the body goes from (%.3f, %.3f, %.3f) to (%.3f, %.3f, %.3f)", NAMES[b->is], v + 1, q.c[0], q.c[1], q.c[2],
            (double)box.lo.c[0], (double)box.lo.c[1], (double)box.lo.c[2], (double)box.hi.c[0], (double)box.hi.c[1], (double)box.hi.c[2]);
        if (off.p[i] > mostf(h->size * 0.2f, h->reach * 2.f)) { const D3 s = wide(AT(ask, i)); return solid_why(h->say, "sculpt(\"%s\") place %u, (%.3f, %.3f, %.3f) m, lies %.3f m off the skin; the nearest there is (%.3f, %.3f, %.3f)", NAMES[b->is], v + 1, q.c[0], q.c[1], q.c[2], (double)off.p[i], s.c[0], s.c[1], s.c[2]); }
        AT(l->skin, v) = ask.p[i];
        AT(l->which, v) = which.p[i];
    }
    for (size_t k = 0; k < b->ends.n; k++) PUSH(&h->own, l->ends, b->ends.p[k]);
    // A line keeps to the side of a thin wall that it began on.
    SIZED(&h->own, l->n, l->at.n);
    FILL(l->n, v3(0.f, 0.f, 0.f));
    for (size_t k = 0, from = 0; k < l->ends.n; from = l->ends.p[k], k++) for (size_t i = from; i < l->ends.p[k]; i++) {
        if (l->which.p[i] == NONE) continue;
        V3s one = {0}, like = {0};
        Ids which_ = {0};
        PUSH(&h->own, one, l->skin.p[i]);
        PUSH(&h->own, like, i > from ? l->n.p[i - 1] : v3(0.f, 0.f, 0.f));
        PUSH(&h->own, which_, l->which.p[i]);
        same_side(h, &one, like, &which_, mostf(b->r[0], b->r[1]) * 0.35f);
        l->skin.p[i] = one.p[0];
        l->which.p[i] = which_.p[0];
        l->n.p[i] = unit(raw(h, tri(h, which_.p[0])));
    }
    if (b->mirror) {
        const size_t had = l->at.n, lines = l->ends.n;
        for (size_t i = 0; i < had; i++) { const V3 p = mirrored(b, AT(l->at, i), false), s = mirrored(b, AT(l->skin, i), false); PUSH(&h->own, l->at, p); PUSH(&h->own, l->skin, s); PUSH(&h->own, l->which, NONE); PUSH(&h->own, l->n, mirrored(b, AT(l->n, i), true)); }
        // A line that lies on the plane is its own other side.
        size_t from = 0, kept = had;
        for (size_t k = 0; k < lines; k++) {
            const size_t end = l->ends.p[k];
            // Said from the one end or, on the other side, from the other.
            bool same = true, back = true;
            for (size_t i = from; i < end; i++) {
                const size_t a = had + i, b_ = had + end - 1 - (i - from);
                same = same && len(sub(AT(l->skin, i), AT(l->skin, a))) < h->reach * 0.25f && len(sub(AT(l->at, i), AT(l->at, a))) < h->reach * 0.25f;
                back = back && len(sub(AT(l->skin, i), AT(l->skin, b_))) < h->reach * 0.25f && len(sub(AT(l->at, i), AT(l->at, b_))) < h->reach * 0.25f;
            }
            same = same || (back && !first);
            for (size_t i = from; i < end && !same; i++) { l->at.p[kept] = l->at.p[had + i]; l->skin.p[kept] = l->skin.p[had + i]; l->n.p[kept] = l->n.p[had + i]; kept++; }
            if (!same) PUSH(&h->own, l->ends, (uint32_t)kept);
            from = end;
        }
        l->at.n = l->skin.n = l->n.n = l->which.n = kept;
    }
    return NULL;
}

// ---- which triangles are near
typedef struct { const Hand *h; Box3 box; bool boxed; Flags is; } Nearing;
static float longest(const Hand *h, Tri t) { float l = 0.f; for (int k = 0; k < 3; k++) l = mostf(l, len(sub(at_point(h, t.v[k]), at_point(h, t.v[(k + 1) % 3])))); return l; }
static void nearing(void *of, size_t from, size_t to) {
    Nearing *w = of;
    const Hand *h = w->h;
    for (size_t f = from; f < to; f++) {
        const Tri t = h->n->tris.p[f];
        if (gone(t)) continue;
        const V3 mid = mul(add(at_point(h, t.v[0]), add(at_point(h, t.v[1]), at_point(h, t.v[2]))), 1.f / 3.f);
        const float l = longest(h, t), far = h->reach + l * 3.f;
        float o = 0.f;
        for (int k = 0; k < 3; k++) { const float e = mostf(mostf(w->box.lo.c[k] - mid.c[k], mid.c[k] - w->box.hi.c[k]), 0.f); o += e * e; }
        if (o > far * far) continue;
        Near q;
        w->is.p[f] = h->segs.n == 1 && h->segs.p[0].v[0] == h->segs.p[0].v[1] ? 1 : bvh_nearest(&h->tree, mid, far, &q);
    }
}
static void a_point(Hand *h, uint32_t v) { if (AT(h->slot, v) != NONE) return; h->slot.p[v] = (uint32_t)h->points.n; PUSH(&h->own, h->points, v); }
static void near_of(Hand *h) {
    Nearing w = {.h = h, .is = flags(&h->own, h->n->tris.n)};
    if (h->all) memset(w.is.p, 1, w.is.n);
    else {
        w.box = (Box3){h->samples.p[0].p, h->samples.p[0].p};
        for (size_t i = 0; i < h->samples.n; i++) { w.box.lo = lower(w.box.lo, h->samples.p[i].p); w.box.hi = upper(w.box.hi, h->samples.p[i].p); }
        share(h->n->tris.n, 4096, h->threads, nearing, &w);
    }
    h->near.n = 0;
    for (size_t f = 0; f < w.is.n; f++) if (w.is.p[f] && !gone(h->n->tris.p[f])) PUSH(&h->own, h->near, (uint32_t)f);
    const size_t many = h->n->p.n;
    SIZED(&h->own, h->slot, many);
    FILL(h->slot, NONE);
    SIZED(&h->own, h->off, many);
    SIZED(&h->own, h->want, many);
    SIZED(&h->own, h->much, many);
    SIZED(&h->own, h->go, many);
    for (size_t i = 0; i < h->near.n; i++) { const Tri t = tri(h, h->near.p[i]); for (int k = 0; k < 3; k++) a_point(h, t.v[k]); }
    for (size_t i = 0; i < h->points.n; i++) { const uint32_t v = h->points.p[i]; h->off.p[v] = h->all ? 0.f : 1e18f; h->want.p[v] = h->edge; h->much.p[v] = 0.f; h->go.p[v] = v3(0.f, 0.f, 0.f); }
}
static void segments_of(Hand *h) {
    Tri3s t = {0};
    for (size_t i = 0; i < h->segs.n; i++) { const V3 a = AT(h->samples, h->segs.p[i].v[0]).p, b = AT(h->samples, h->segs.p[i].v[1]).p; PUSH(&h->own, t, (Tri3){{a, b, b}}); }
    h->tree = bvh_new(&h->own, t, h->threads);
    // Lines that lie close: what each does is asked by itself, so that there is no step where one comes to be nearer than the other.
    if (h->b->every > 0.f || h->b->is > SCULPT_POLISH || h->b->is == SCULPT_FLAT || h->b->is == SCULPT_TRIM || h->ends.n < 2 || h->ends.n > 512) return;
    for (size_t k = 0, from = 0; k < h->ends.n; from = h->ends.p[k], k++) {
        if (h->ends.p[k] <= from) continue;
        Tri3s one = {0};
        Stroke l = {.from = (uint32_t)from, .box = {t.p[from].p[0], t.p[from].p[0]}};
        for (size_t i = from; i < h->ends.p[k]; i++) {
            PUSH(&h->own, one, t.p[i]);
            for (int c = 0; c < 2; c++) { l.box.lo = lower(l.box.lo, t.p[i].p[c]); l.box.hi = upper(l.box.hi, t.p[i].p[c]); l.r = mostf(l.r, h->samples.p[h->segs.p[i].v[c]].r); }
        }
        l.tree = bvh_new(&h->own, one, 1);
        PUSH(&h->own, h->lines, l);
    }
}
/// How far a point is from the stroke, where on which of its segments. False: farther than `far`.
typedef struct { uint32_t seg; float t, d; V3 at; } On;
static bool on_stroke(const Hand *h, V3 p, float far, On *o) {
    Near q;
    if (h->segs.n == 1) { const V3 a = h->samples.p[h->segs.p[0].v[0]].p, b = h->samples.p[h->segs.p[0].v[1]].p, d = sub(b, a); const float l = dot(d, d), t = l > 0.f ? withinf(dot(sub(p, a), d) / l, 0.f, 1.f) : 0.f; const V3 at = add(a, mul(d, t)); *o = (On){0, t, len(sub(p, at)), at}; return o->d <= far; }
    if (!bvh_nearest(&h->tree, p, far, &q)) return false;
    const Edge e = AT(h->segs, q.tri);
    const V3 a = AT(h->samples, e.v[0]).p, d = sub(AT(h->samples, e.v[1]).p, a);
    const float l = dot(d, d);
    *o = (On){q.tri, l > 0.f ? withinf(dot(sub(q.at, a), d) / l, 0.f, 1.f) : 0.f, q.d, q.at};
    return true;
}
typedef struct { Hand *h; V3s n; } Offing;
/// How far from the stroke; what faces away from it, the other side of a wall, counts as farther: it needs no fine points of its own.
static float off_at(const Hand *h, V3 p, V3 n) {
    On o;
    if (!on_stroke(h, p, 1e17f, &o)) return 1e18f;
    const bool raises = h->b->is <= SCULPT_CREASE || h->b->is == SCULPT_STAMP;
    return raises && !h->all && dot(n, h->samples.p[h->segs.p[o.seg].v[0]].n) < -0.5f * len(n) ? mostf(o.d, h->reach * 1.15f) : o.d;
}
static void offing(void *of, size_t from, size_t to) {
    Offing *w = of;
    for (size_t i = from; i < to; i++) { const uint32_t v = w->h->points.p[i]; w->h->off.p[v] = off_at(w->h, at_point(w->h, v), w->n.p[i]); }
}

// ---- triangles made finer, turned and drawn together
static uint32_t corner(const Hand *h, uint32_t c) { return h->n->tris.p[h->near.p[c / 3]].v[c % 3]; }
static uint32_t after(uint32_t c) { return c / 3 * 3 + (c + 1) % 3; }
/// Each part of the points is laid by itself, all from the same list, so it comes out the same with any number of threads.
enum { PARTS = 8 };
typedef struct { Hand *h; Keyeds e; Ids low, at; } Edging;
static void lowering(void *of, size_t from, size_t to) {
    Edging *w = of;
    for (size_t i = from; i < to; i++) {
        const Tri t = tri(w->h, w->h->near.p[i]);
        for (size_t k = 0; k < 3; k++) { const uint32_t a = t.v[k], b = t.v[(k + 1) % 3]; w->low.p[i * 3 + k] = AT(w->h->slot, a < b ? a : b); }
    }
}
static void part_of(const Edging *w, size_t part, uint32_t *lo, uint32_t *hi) { const size_t n = w->h->points.n; *lo = (uint32_t)(n * part / PARTS); *hi = (uint32_t)(n * (part + 1) / PARTS); }
static void counting(void *of, size_t from, size_t to) {
    Edging *w = of;
    for (size_t part = from; part < to; part++) {
        uint32_t lo, hi;
        part_of(w, part, &lo, &hi);
        for (size_t c = 0; c < w->low.n; c++) if (w->low.p[c] >= lo && w->low.p[c] < hi) w->h->each.p[w->low.p[c] + 1]++;
    }
}
/// A point with more edges than this, the middle of a large fan or what a thousand corners were welded into, has them sorted at the end: put in one by one they
/// took a minute for sixty thousand.
enum { CROWD = 256 };
static bool crowded(const Hand *h, size_t s) { return h->each.p[s + 1] - h->each.p[s] > CROWD; }
static void placing(void *of, size_t from, size_t to) {
    Edging *w = of;
    const Hand *h = w->h;
    for (size_t part = from; part < to; part++) {
        uint32_t lo, hi;
        part_of(w, part, &lo, &hi);
        for (uint32_t c = 0; c < w->low.n; c++) {
            const uint32_t s = w->low.p[c];
            if (s < lo || s >= hi) continue;
            const uint32_t a = corner(h, c), b = corner(h, after(c));
            const Keyed one = {a < b ? two(a, b) : two(b, a), c};
            size_t i = h->each.p[s] + w->at.p[s]++;
            const size_t first = crowded(h, s) ? i : h->each.p[s];
            for (; i > first && w->e.p[i - 1].key > one.key; i--) w->e.p[i] = w->e.p[i - 1];
            w->e.p[i] = one;
        }
    }
}
/// The edges of what is near, both sides of each together; its open points are found with it.
static Keyeds edges_near(Hand *h, Mem *mem) {
    size_t left = 0;
    for (size_t i = 0; i < h->near.n; i++) if (!gone(tri(h, h->near.p[i]))) h->near.p[left++] = h->near.p[i];
    h->near.n = left;
    // Laid by their lower point, some three to each, and in order there: a sort of all of them took longer than all else a brush does.
    Keyeds e = {0};
    SIZED(mem, e, left * 3);
    h->each = zeroes_u32(mem, h->points.n + 1);
    Edging w = {.h = h, .e = e};
    SIZED(mem, w.low, left * 3);
    w.at = zeroes_u32(mem, h->points.n);
    const unsigned threads = left < 12000 ? 1 : h->threads;
    share(left, 8192, threads, lowering, &w);
    share(PARTS, 1, threads, counting, &w);
    for (size_t i = 1; i < h->each.n; i++) h->each.p[i] += h->each.p[i - 1];
    share(PARTS, 1, threads, placing, &w);
    Keyeds row = {0}, spare = {0};
    for (size_t p = 0; p + 1 < h->each.n; p++) {
        if (!crowded(h, p)) continue;
        const size_t from = h->each.p[p];
        SIZED(mem, row, h->each.p[p + 1] - from);
        copy(row.p, e.p + from, row.n * sizeof *row.p);
        sort_keyed(mem, &row, &spare, threads);
        copy(e.p + from, row.p, row.n * sizeof *row.p);
    }
    h->open = flags(&h->own, 0);
    SIZED(&h->own, h->open, h->points.n);
    memset(h->open.p, 0, h->open.n);
    for (size_t i = 0, j; i < e.n; i = j) {
        for (j = i; j < e.n && e.p[j].key == e.p[i].key; j++) {}
        // Two that run the same way are a skin that is turned over: left alone too.
        if (j - i == 2 && corner(h, e.p[i].v) != corner(h, e.p[i + 1].v)) continue;
        AT(h->open, AT(h->slot, e.p[i].key >> 32)) = AT(h->open, AT(h->slot, e.p[i].key & 0xffffffffu)) = 1;
    }
    return e;
}
static bool pair(const Hand *h, Keyeds e, size_t i) { return i + 1 < e.n && e.p[i].key == e.p[i + 1].key && (i + 2 >= e.n || e.p[i + 2].key != e.p[i].key) && corner(h, e.p[i].v) != corner(h, e.p[i + 1].v); }
static bool is_open(const Hand *h, uint32_t v) { return AT(h->open, AT(h->slot, v)); }
static bool there(const Hand *h, Keyeds e, uint32_t a, uint32_t b) {
    const uint64_t key = a < b ? two(a, b) : two(b, a);
    const uint32_t s = AT(h->slot, a < b ? a : b);
    uint32_t i = AT(h->each, s);
    // They lie in order: of many, the half it can't be in is left out until few are left.
    for (uint32_t n = AT(h->each, s + 1) - i; n > CROWD; n -= n / 2) if (e.p[i + n / 2].key <= key) i += n / 2;
    for (; i < AT(h->each, s + 1) && e.p[i].key <= key; i++) if (e.p[i].key == key) return true;
    return false;
}
/// Which way each near point faces, long one; `round_`, if asked: whether its faces all face about so, and it lies on something round.
static V3s faced(Hand *h, Mem *mem, Flags *round_) {
    V3s n = {0};
    SIZED(mem, n, h->points.n);
    FILL(n, v3(0.f, 0.f, 0.f));
    for (size_t i = 0; i < h->near.n; i++) {
        const Tri t = tri(h, h->near.p[i]);
        if (gone(t)) continue;
        const V3 w = raw(h, t);
        const float l = len(w);
        if (l < 1e-30f) continue;
        for (int k = 0; k < 3; k++) {
            const V3 a = at_point(h, t.v[k]), x = sub(at_point(h, t.v[(k + 1) % 3]), a), y = sub(at_point(h, t.v[(k + 2) % 3]), a);
            V3 *s = &AT(n, AT(h->slot, t.v[k]));
            *s = add(*s, mul(w, atan2f(l, dot(x, y)) / l));
        }
    }
    for (size_t i = 0; i < n.n; i++) n.p[i] = unit(n.p[i]);
    if (!round_) return n;
    SIZED(mem, *round_, n.n);
    FILL(*round_, 1);
    for (size_t i = 0; i < h->near.n; i++) {
        const Tri t = tri(h, h->near.p[i]);
        if (gone(t)) continue;
        const V3 w = unit(raw(h, t));
        for (int k = 0; k < 3; k++) { const uint32_t s = AT(h->slot, t.v[k]); if (dot(w, n.p[s]) < 0.88f || h->open.p[s]) round_->p[s] = 0; }
    }
    return n;
}
static void off_all(Hand *h) {
    Mem m;
    mem_open(&m);
    Offing w = {.h = h, .n = faced(h, &m, NULL)};
    share(h->points.n, 1024, h->threads, offing, &w);
    mem_close(&m);
}
/// A new point between two, with all that is known of them.
static uint32_t between(Hand *h, uint32_t a, uint32_t b, float t, V3 at) {
    Net *n = h->n;
    const uint32_t v = (uint32_t)n->p.n;
    #define MID(list) (AT(list, a) + (AT(list, b) - AT(list, a)) * t)
    PUSH(h->mem, n->p, at);
    for (size_t m = 0; m < n->marks.n; m++) { Floats *x = &n->marks.p[m].v; const float y = MID(*x); PUSH(h->mem, *x, y); }
    float x = MID(h->off);
    PUSH(&h->own, h->off, x);
    x = MID(h->want);
    PUSH(&h->own, h->want, x);
    x = MID(h->much);
    PUSH(&h->own, h->much, x);
    const V3 g = lerp(AT(h->go, a), AT(h->go, b), t);
    PUSH(&h->own, h->go, g);
    PUSH(&h->own, h->slot, NONE);
    #undef MID
    a_point(h, v);
    return v;
}
static void cut_near(Hand *h, Ids mid) {
    Net *n = h->n;
    for (size_t i = 0, had = h->near.n; i < had; i++) {
        const uint32_t m[3] = {AT(mid, i * 3), AT(mid, i * 3 + 1), AT(mid, i * 3 + 2)}, f = h->near.p[i];
        Tri out[4];
        const int many = net_halved(n->p, AT(n->tris, f), m, out);
        AT(n->tris, f) = out[0];
        for (int k = 1; k < many; k++) { PUSH(&h->own, h->near, (uint32_t)n->tris.n); PUSH(h->mem, n->tris, out[k]); }
    }
}
/// Every edge longer than it may be halved, once. PLACED: the stroke has not moved the skin yet, and how far off a new point is can be asked. AIMED: nor yet, but
/// where all will go is known, and it is by how long an edge will be there.
typedef enum { PLACED, AIMED, MOVED } When;
static size_t halve(Hand *h, When when) {
    Mem m;
    mem_open(&m);
    const Keyeds e = edges_near(h, &m);
    Flags round_ = {0};
    const V3s n = faced(h, &m, &round_);
    Ids mid = {0};
    SIZED(&m, mid, h->near.n * 3);
    FILL(mid, NONE);
    size_t many = 0;
    for (size_t i = 0; i < e.n; i++) {
        if (!pair(h, e, i)) continue;
        const uint32_t a = (uint32_t)(e.p[i].key >> 32), b = (uint32_t)e.p[i].key;
        const V3 p = at_point(h, a), q = at_point(h, b), d = sub(q, p);
        const float l = when == AIMED ? len(add(d, sub(h->go.p[b], h->go.p[a]))) : len(d), da = h->off.p[a], db = h->off.p[b];
        const float want = when == PLACED ? h->edge + 0.6f * mostf(mostf((da + db - l) * 0.5f, 0.f) - h->reach, 0.f) : 0.5f * (h->want.p[a] + h->want.p[b]);
        if (!(l > want * 1.3f)) continue;
        // Bent as the skin is there, so that what was coarse comes out round.
        const uint32_t sa = AT(h->slot, a), sb = AT(h->slot, b);
        V3 at = lerp(p, q, 0.5f);
        if (round_.p[sa] && round_.p[sb]) at = sub(at, mul(sub(mul(n.p[sa], dot(d, n.p[sa])), mul(n.p[sb], dot(d, n.p[sb]))), 0.125f));
        const uint32_t v = between(h, a, b, 0.5f, at);
        if (when != MOVED) h->off.p[v] = off_at(h, at, add(n.p[sa], n.p[sb]));
        AT(mid, e.p[i].v) = AT(mid, e.p[i + 1].v) = v;
        many++;
    }
    if (many) cut_near(h, mid);
    mem_close(&m);
    return many;
}
/// Whether the two corners that look at an edge from either side are together wider than half a turn: then the other diagonal is the better.
static bool wider(V3 a, V3 b, V3 x, V3 y) {
    const V3 u = sub(a, x), v = sub(b, x), p = sub(a, y), q = sub(b, y);
    const float s = len(cross(u, v)), c = dot(u, v), t = len(cross(p, q)), d = dot(p, q);
    return s * d + c * t < -0.05f * sqrtf((s * s + c * c) * (t * t + d * d));
}
/// Of two triangles that lie about in one plane the better diagonal.
static void turn_over(Hand *h, int times) {
    for (int go = 0; go < times; go++) {
        Mem m;
        mem_open(&m);
        const Keyeds e = edges_near(h, &m);
        Flags busy = flags(&m, h->near.n), used = flags(&m, h->points.n);
        size_t many = 0;
        for (size_t i = 0; i < e.n; i++) {
            if (!pair(h, e, i)) continue;
            const uint32_t c = e.p[i].v, d = e.p[i + 1].v, f = c / 3, g = d / 3;
            if (busy.p[f] || busy.p[g]) continue;
            const uint32_t a = corner(h, c), b = corner(h, after(c)), x = corner(h, after(after(c))), y = corner(h, after(after(d)));
            if (x == y || is_open(h, x) || is_open(h, y) || AT(used, AT(h->slot, x)) || AT(used, AT(h->slot, y))) continue;
            const V3 pa = at_point(h, a), pb = at_point(h, b);
            if (!wider(pa, pb, at_point(h, x), at_point(h, y))) continue;
            const V3 nf = unit(raw(h, tri(h, h->near.p[f]))), ng = unit(raw(h, tri(h, h->near.p[g])));
            if (dot(nf, ng) < 0.94f || there(h, e, x, y)) continue;
            const Tri p = {{a, y, x}}, q = {{y, b, x}};
            const V3 was = unit(add(nf, ng));
            if (dot(unit(raw(h, p)), was) < 0.7f || dot(unit(raw(h, q)), was) < 0.7f) continue;
            AT(h->n->tris, h->near.p[f]) = p;
            AT(h->n->tris, h->near.p[g]) = q;
            busy.p[f] = busy.p[g] = 1;
            AT(used, AT(h->slot, x)) = AT(used, AT(h->slot, y)) = 1;
            many++;
        }
        mem_close(&m);
        // The few that are left change nothing that is seen.
        if (many <= e.n / 2000) return;
    }
}
/// Fine enough for what is to come. `placed`: before anything has moved.
static Why finer(Hand *h, bool placed) {
    bool any = placed;
    for (int go = 0; go < 24; go++) {
        // One that is drawn through itself, thicker than its way bends, would be stretched and cut without end.
        if (!placed && h->most && h->near.n > h->most) break;
        const size_t many = halve(h, placed ? PLACED : MOVED);
        if (!many) break;
        any = true;
        turn_over(h, placed ? 2 : 1);
        // A few that turning makes long again and again are no matter.
        if (many < h->near.n / 1000 && (go > 2 || !placed)) break;
        if (h->n->tris.n > NET_MOST) return solid_why(h->say, "sculpt(\"%s\") makes the skin finer than fits, with points %.2g m apart over all it goes over; a wider r, or fine= above that", NAMES[h->b->is], (double)h->edge);
    }
    if (placed) {
        // From here on by what each point may have.
        for (size_t i = 0; i < h->points.n; i++) { const uint32_t v = h->points.p[i]; h->want.p[v] = h->edge + 0.6f * mostf(h->off.p[v] - h->reach, 0.f); }
    }
    if (any) turn_over(h, placed ? 3 : 1);
    return NULL;
}
/// The triangles round each near point: `of` from `start` on.
typedef struct { Ids start, of; } Rounds;
static Rounds round_near(const Hand *h, Mem *mem) {
    Rounds r = {.start = zeroes_u32(mem, h->points.n + 1)};
    for (size_t i = 0; i < h->near.n; i++) { const Tri t = tri(h, h->near.p[i]); if (!gone(t)) for (int k = 0; k < 3; k++) AT(r.start, AT(h->slot, t.v[k]) + 1)++; }
    for (size_t i = 1; i < r.start.n; i++) r.start.p[i] += r.start.p[i - 1];
    Ids at = zeroes_u32(mem, h->points.n);
    copy(at.p, r.start.p, at.n * sizeof *at.p);
    SIZED(mem, r.of, r.start.p[r.start.n - 1]);
    for (size_t i = 0; i < h->near.n; i++) { const Tri t = tri(h, h->near.p[i]); if (!gone(t)) for (int k = 0; k < 3; k++) r.of.p[at.p[AT(h->slot, t.v[k])]++] = h->near.p[i]; }
    return r;
}
/// Edges far shorter than they need be, where the skin was drawn together, become one point.
static void drawn_in(Hand *h) {
    for (int go = 0; go < 4; go++) {
        Mem m;
        mem_open(&m);
        const Keyeds e = edges_near(h, &m);
        const Rounds r = round_near(h, &m);
        // A point on an edge of the form stays on it.
        Flags round_ = {0};
        (void)faced(h, &m, &round_);
        Flags busy = flags(&m, h->points.n), beside_ = flags(&m, h->points.n);
        Ids ring = {0};
        size_t many = 0;
        for (size_t i = 0; i < e.n; i++) {
            if (!pair(h, e, i)) continue;
            const uint32_t a = (uint32_t)(e.p[i].key >> 32), b = (uint32_t)e.p[i].key, sa = AT(h->slot, a), sb = AT(h->slot, b);
            if (h->open.p[sa] || h->open.p[sb] || busy.p[sa] || busy.p[sb]) continue;
            const float mid = round_.p[sa] == round_.p[sb] ? 0.5f : round_.p[sa] ? 1.f : 0.f;
            const V3 pa = at_point(h, a), pb = at_point(h, b), at = lerp(pa, pb, mid);
            if (!round_.p[sa] && !round_.p[sb] && dot(unit(raw(h, tri(h, h->near.p[e.p[i].v / 3]))), unit(raw(h, tri(h, h->near.p[e.p[i + 1].v / 3])))) > 0.95f) continue;
            if (!(len(sub(pa, pb)) < 0.35f * leastf(h->want.p[a], h->want.p[b]))) continue;
            // Only two points may be beside both, or the skin would come to hang together there.
            ring.n = 0;
            size_t both = 0;
            bool well = true;
            for (uint32_t k = r.start.p[sa]; k < r.start.p[sa + 1]; k++) for (int c = 0; c < 3; c++) { const uint32_t s = AT(h->slot, tri(h, r.of.p[k]).v[c]); if (s != sa && !beside_.p[s]) { beside_.p[s] = 1; PUSH(&m, ring, s); } }
            for (uint32_t k = r.start.p[sb]; k < r.start.p[sb + 1]; k++) for (int c = 0; c < 3; c++) {
                const uint32_t s = AT(h->slot, tri(h, r.of.p[k]).v[c]);
                if (s == sa || s == sb) continue;
                if (beside_.p[s] == 1) { beside_.p[s] = 3; both++; } else if (!beside_.p[s]) { beside_.p[s] = 2; PUSH(&m, ring, s); }
            }
            well = both == 2 && ring.n > 4;
            for (size_t k = 0; k < ring.n; k++) {
                const uint32_t s = ring.p[k];
                if (busy.p[s]) well = false;
                if (beside_.p[s] == 3 && r.start.p[s + 1] - r.start.p[s] < 4) well = false;
                beside_.p[s] = 0;
            }
            for (int side = 0; side < 2 && well; side++) {
                const uint32_t s = side ? sb : sa, v = side ? b : a;
                for (uint32_t k = r.start.p[s]; k < r.start.p[s + 1] && well; k++) {
                    const Tri t = tri(h, r.of.p[k]);
                    if ((t.v[0] == a || t.v[1] == a || t.v[2] == a) && (t.v[0] == b || t.v[1] == b || t.v[2] == b)) continue;
                    V3 q[3];
                    for (int c = 0; c < 3; c++) q[c] = t.v[c] == v ? at : at_point(h, t.v[c]);
                    well = dot(unit(cross(sub(q[1], q[0]), sub(q[2], q[0]))), unit(raw(h, t))) > 0.5f;
                }
            }
            if (!well) continue;
            h->n->p.p[a] = at;
            h->off.p[a] = 0.5f * (h->off.p[a] + h->off.p[b]);
            h->much.p[a] = 0.5f * (h->much.p[a] + h->much.p[b]);
            h->go.p[a] = lerp(h->go.p[a], h->go.p[b], 0.5f);
            for (size_t k = 0; k < h->n->marks.n; k++) { Floats *x = &h->n->marks.p[k].v; AT(*x, a) = 0.5f * (AT(*x, a) + AT(*x, b)); }
            for (uint32_t k = r.start.p[sb]; k < r.start.p[sb + 1]; k++) {
                Tri *t = &AT(h->n->tris, r.of.p[k]);
                if (t->v[0] == a || t->v[1] == a || t->v[2] == a) { *t = (Tri){{NONE, NONE, NONE}}; h->dead = true; continue; }
                for (int c = 0; c < 3; c++) if (t->v[c] == b) t->v[c] = a;
            }
            busy.p[sa] = busy.p[sb] = 1;
            for (size_t k = 0; k < ring.n; k++) busy.p[ring.p[k]] = 1;
            many++;
        }
        const size_t left = e.n;
        mem_close(&m);
        if (many) turn_over(h, 1);
        if (many <= left / 1000) return;
    }
}

// ---- how much of it each point feels
typedef struct { float w, u; uint32_t seg; float t; V3 at, n; } Felt;
LIST(Felt, Felts);
typedef struct { Hand *h; V3s n; Felts out; bool facing; } Feeling;
static Sample mixed_at(const Hand *h, uint32_t seg, float t) {
    const Edge e = AT(h->segs, seg);
    const Sample *a = &AT(h->samples, e.v[0]), *b = &AT(h->samples, e.v[1]);
    V3 on = lerp(a->on, b->on, t);
    return (Sample){lerp(a->p, b->p, t), unit(lerp(a->n, b->n, t)), len(on) > 1e-6f ? unit(on) : a->on, a->r + (b->r - a->r) * t, a->in + (b->in - a->in) * t, a->far + (b->far - a->far) * t, a->off + (b->off - a->off) * t};
}
/// Of several lines the strongest there has its say, and which way and where to is between them all.
static void among(const Hand *h, V3 p, Felt *f) {
    float all = 0.f;
    V3 n = v3(0.f, 0.f, 0.f), at = n;
    f->w = 0.f;
    for (size_t k = 0; k < h->lines.n; k++) {
        const Stroke *l = &h->lines.p[k];
        float o = 0.f;
        for (int c = 0; c < 3; c++) { const float e = mostf(mostf(l->box.lo.c[c] - p.c[c], p.c[c] - l->box.hi.c[c]), 0.f); o += e * e; }
        Near q;
        if (o > l->r * l->r * 1.05f || !bvh_nearest(&l->tree, p, l->r * 1.02f, &q)) continue;
        const uint32_t seg = l->from + q.tri;
        const Edge e = AT(h->segs, seg);
        const V3 a = AT(h->samples, e.v[0]).p, d = sub(AT(h->samples, e.v[1]).p, a);
        const float len2 = dot(d, d), t = len2 > 0.f ? withinf(dot(sub(q.at, a), d) / len2, 0.f, 1.f) : 0.f;
        const Sample s = mixed_at(h, seg, t);
        const float u = q.d / mostf(s.r, 1e-9f), w = fell(u, h->b->fall) * s.in, x = w * w;
        all += x;
        n = add(n, mul(s.n, x));
        at = add(at, mul(q.at, x));
        if (w > f->w || (f->w <= 0.f && u < f->u)) { f->w = w; f->u = u; f->seg = seg; f->t = t; f->at = q.at; f->n = s.n; }
    }
    if (all > 0.f && len(n) > all * 0.05f) { f->n = unit(n); f->at = mul(at, 1.f / all); }
}
static void feeling(void *of, size_t from, size_t to) {
    Feeling *w = of;
    const Hand *h = w->h;
    for (size_t i = from; i < to; i++) {
        const uint32_t v = h->points.p[i];
        Felt *f = &w->out.p[i];
        *f = (Felt){.u = 2.f, .n = w->n.p[i], .at = at_point(h, v)};
        if (h->all) { f->w = 1.f; f->u = 0.f; continue; }
        On o;
        if (h->open.p[i]) continue;
        if (h->lines.n) { among(h, at_point(h, v), f); goto faces; }
        if (!on_stroke(h, at_point(h, v), h->reach * 1.02f, &o)) continue;
        const Sample s = mixed_at(h, o.seg, o.t);
        *f = (Felt){.u = o.d / mostf(s.r, 1e-9f), .seg = o.seg, .t = o.t, .at = o.at, .n = s.n};
        f->w = fell(f->u, h->b->fall) * s.in;
    faces:
        // The other side of a thin wall is not under the brush.
        if (w->facing) f->w *= grid_smoothstep(-0.25f, 0.25f, dot(w->n.p[i], f->n));
    }
}
/// What lies on the far side of a wall: which near point, the near triangle straight before it through the wall, how thick that is there and where on it.
typedef struct { uint32_t s, tri; float thick; V3 at; } Behind;
LIST(Behind, Behinds);
typedef struct { const Hand *h; const Bvh *tree; V3s n; Behinds *of; float far; } Before;
static void looking(void *of, size_t from, size_t to) {
    Before *w = of;
    for (size_t i = from; i < to; i++) {
        Behind *b = &w->of->p[i];
        const V3 in = mul(w->n.p[b->s], -1.f), p = at_point(w->h, w->h->points.p[b->s]);
        Hit hit;
        b->tri = NONE;
        if (!bvh_next(w->tree, p, in, w->far * 1e-4f, w->far, &hit)) continue;
        *b = (Behind){.s = b->s, .tri = hit.tri, .thick = hit.t, .at = add(p, mul(in, hit.t))};
    }
}
static void before(Hand *h, Mem *m, V3s n, float far, Behinds *of) {
    Tri3s t = {0};
    SIZED(m, t, h->near.n);
    for (size_t i = 0; i < t.n; i++) { const Tri q = tri(h, h->near.p[i]); for (int k = 0; k < 3; k++) t.p[i].p[k] = gone(q) ? v3(1e18f, 1e18f, 1e18f) : at_point(h, q.v[k]); }
    const Bvh tree = bvh_new(m, t, h->threads);
    Before w = {.h = h, .tree = &tree, .n = n, .of = of, .far = far};
    share(of->n, 256, h->threads, looking, &w);
}
static uint32_t root(Ids o, uint32_t x) { while (AT(o, x) != x) { AT(o, x) = AT(o, AT(o, x)); x = AT(o, x); } return x; }
/// What hangs together with the stroke's own places under the brush; the lip above, when it goes over the lip below, does not.
static void hangs(Hand *h, Mem *m, V3s n, Felts f) {
    const Keyeds e = edges_near(h, m);
    Ids own = {0}, first = {0};
    SIZED(m, own, h->points.n);
    for (size_t i = 0; i < own.n; i++) own.p[i] = (uint32_t)i;
    for (size_t i = 0; i < e.n; i++) {
        const uint32_t a = AT(h->slot, e.p[i].key >> 32), b = AT(h->slot, e.p[i].key & 0xffffffffu);
        if (f.p[a].u > 1.f || f.p[b].u > 1.f) continue;
        const uint32_t x = root(own, a), y = root(own, b);
        own.p[x > y ? x : y] = x < y ? x : y;
    }
    SIZED(m, first, h->segs.n);
    FILL(first, NONE);
    for (uint32_t i = 0; i < f.n; i++) if (f.p[i].u <= 1.f) { uint32_t *q = &AT(first, f.p[i].seg); if (*q == NONE || f.p[i].u < f.p[*q].u) *q = i; }
    Flags held_ = flags(m, h->points.n);
    for (size_t i = 0; i < first.n; i++) if (first.p[i] != NONE) held_.p[root(own, first.p[i])] = 1;
    // The inner side of a wall that goes along or is turned hangs together with nothing here, but it is one with the side before it.
    const bool whole = h->b->is == SCULPT_MOVE || h->b->is == SCULPT_TWIST;
    Behinds back = {0};
    for (uint32_t i = 0; whole && i < f.n; i++) if (f.p[i].u <= 1.f && !held_.p[root(own, i)] && !h->open.p[i]) PUSH(m, back, (Behind){.s = i});
    if (back.n) before(h, m, n, h->b->r[0], &back);
    Flags along = flags(m, f.n);
    for (size_t i = 0; i < back.n; i++) if (back.p[i].tri != NONE) { const Tri t = tri(h, h->near.p[back.p[i].tri]); for (int k = 0; k < 3; k++) { const uint32_t s = AT(h->slot, t.v[k]); if (f.p[s].u <= 1.f && held_.p[root(own, s)]) along.p[root(own, back.p[i].s)] = 1; } }
    for (uint32_t i = 0; i < f.n; i++) if (f.p[i].u <= 1.f && !held_.p[root(own, i)] && !along.p[root(own, i)]) f.p[i].w = 0.f;
}
/// A field asked at the near points. `flat`: as if they lay so, all facing up.
static Why asked(Hand *h, Mem *m, const struct Field *by, V3s n, const V3s *flat, Floats *out) {
    if (!h->by || !h->by->numbers) return "nothing here works out fields on a sculpted skin";
    Net part = {0};
    V3s up = n;
    SIZED(m, part.p, h->points.n);
    for (size_t i = 0; i < part.p.n; i++) part.p.p[i] = flat ? AT(*flat, i) : at_point(h, h->points.p[i]);
    if (flat) { up = (V3s){0}; SIZED(m, up, part.p.n); FILL(up, v3(0.f, 0.f, 1.f)); }
    for (size_t i = 0; i < h->near.n; i++) { const Tri t = tri(h, h->near.p[i]); if (!gone(t)) PUSH(m, part.tris, (Tri){{AT(h->slot, t.v[0]), AT(h->slot, t.v[1]), AT(h->slot, t.v[2])}}); }
    for (size_t k = 0; k < h->n->marks.n; k++) {
        NetMark one = {h->n->marks.p[k].name, {0}};
        SIZED(m, one.v, part.p.n);
        for (size_t i = 0; i < part.p.n; i++) one.v.p[i] = AT(h->n->marks.p[k].v, h->points.p[i]);
        PUSH(m, part.marks, one);
    }
    const Why bad = h->by->numbers(h->by->of, m, &part, up, &by, 1, h->edge, h->threads, out);
    if (bad) return solid_why(h->say, "%s", bad);
    if (out->n != part.p.n) return "a field of another length than the skin it was asked for";
    for (size_t i = 0; i < out->n; i++) if (!isfinite(out->p[i])) return "the field gives something that is no number";
    return NULL;
}
/// Weighed: how near, which way it faces, what hangs together, and where it may.
static Why felt(Hand *h, Mem *m, bool facing, bool hung, V3s *n, Felts *f) {
    (void)edges_near(h, m);
    *n = faced(h, m, NULL);
    Feeling w = {.h = h, .n = *n, .facing = facing};
    SIZED(m, w.out, h->points.n);
    share(h->points.n, 1024, h->threads, feeling, &w);
    *f = w.out;
    if (hung && !h->all) hangs(h, m, *n, *f);
    if (!h->b->where) return NULL;
    Floats where = {0};
    const Why bad = asked(h, m, h->b->where, *n, NULL, &where);
    if (bad) return bad;
    for (size_t i = 0; i < f->n; i++) f->p[i].w *= withinf(where.p[i], 0.f, 1.f);
    return NULL;
}

// ---- moved
static void going(void *of, size_t from, size_t to) {
    Hand *h = of;
    for (size_t i = from; i < to; i++) { const uint32_t v = h->points.p[i]; h->n->p.p[v] = add(h->n->p.p[v], h->go.p[v]); }
}
/// Where two faces lie back to back at an edge: a blade's, if it was so before; else the skin is folded.
static bool back_to_back(const Hand *h, Keyeds e, size_t i) {
    return pair(h, e, i) && dot(unit(raw(h, tri(h, h->near.p[e.p[i].v / 3]))), unit(raw(h, tri(h, h->near.p[e.p[i + 1].v / 3])))) < -0.5f;
}
static void thin_now(Hand *h) {
    Mem m;
    mem_open(&m);
    const Keyeds e = edges_near(h, &m);
    h->thin = flags(&h->own, h->n->p.n);
    for (size_t i = 0; i < e.n; i++) if (back_to_back(h, e, i)) for (int k = 0; k < 3; k++) h->thin.p[corner(h, e.p[i].v / 3 * 3 + (uint32_t)k)] = h->thin.p[corner(h, e.p[i + 1].v / 3 * 3 + (uint32_t)k)] = 1;
    mem_close(&m);
}
/// Faces that came to look the other way than all round them: their points go where their neighbours are.
static void righted(Hand *h) {
    size_t least_ = SIZE_MAX;
    for (int go = 0, vain = 0; go < 24; go++) {
        Mem m;
        mem_open(&m);
        const Keyeds e = edges_near(h, &m);
        const V3s n = faced(h, &m, NULL);
        Flags bad = flags(&m, h->points.n);
        bool any = false;
        // The sides of a crease may come to lie back to back.
        for (size_t i = 0; h->b->is != SCULPT_CREASE && i < e.n; i++) if (back_to_back(h, e, i)) for (uint32_t k = 0; k < 6; k++) {
            const uint32_t v = corner(h, e.p[i + k / 3].v / 3 * 3 + k % 3), s = AT(h->slot, v);
            if (!h->open.p[s] && !(v < h->thin.n && h->thin.p[v])) { bad.p[s] = 1; any = true; }
        }
        for (size_t i = 0; i < h->near.n; i++) {
            const Tri t = tri(h, h->near.p[i]);
            const V3 w = unit(raw(h, t));
            int off = 0;
            for (int k = 0; k < 3; k++) off += dot(w, AT(n, AT(h->slot, t.v[k]))) < -0.05f;
            if (off < 2) continue;
            for (int k = 0; k < 3; k++) { const uint32_t s = h->slot.p[t.v[k]]; if (!h->open.p[s]) { bad.p[s] = 1; any = true; } }
        }
        size_t many = 0;
        for (size_t i = 0; i < bad.n; i++) many += bad.p[i];
        // What will not come right is left, not gone over again and again.
        if (many < least_) { least_ = many; vain = 0; } else if (++vain > 3) any = false;
        if (any) {
            const Rounds r = round_near(h, &m);
            V3s to = {0};
            Ids whose = {0};
            for (uint32_t s = 0; s < bad.n; s++) if (bad.p[s]) {
                V3 sum = v3(0.f, 0.f, 0.f);
                float many = 0.f;
                const uint32_t v = h->points.p[s];
                for (uint32_t k = r.start.p[s]; k < r.start.p[s + 1]; k++) for (int c = 0; c < 3; c++) if (tri(h, r.of.p[k]).v[c] != v) { sum = add(sum, at_point(h, tri(h, r.of.p[k]).v[c])); many += 1.f; }
                if (many > 0.f) { const V3 at = mul(sum, 1.f / many); PUSH(&m, to, at); PUSH(&m, whose, v); }
            }
            for (size_t i = 0; i < to.n; i++) AT(h->n->p, whose.p[i]) = to.p[i];
        }
        mem_close(&m);
        if (!any) return;
    }
}
/// Every point by its `go`.
static void moved(Hand *h) {
    share(h->points.n, 4096, h->threads, going, h);
    if (!h->all) turn_over(h, 3);
    righted(h);
}
typedef struct { const Hand *h; const Rounds *r; const Felts *f; const V3s *n; V3s at, to; float by; bool along; } Evening;
static void evening(void *of, size_t from, size_t to) {
    Evening *w = of;
    for (size_t s = from; s < to; s++) {
        const V3 p = w->at.p[s];
        const float much = w->f->p[s].w * w->by;
        w->to.p[s] = p;
        if (much == 0.f || w->h->open.p[s]) continue;
        V3 sum = v3(0.f, 0.f, 0.f);
        float many = 0.f;
        const uint32_t v = w->h->points.p[s];
        for (uint32_t k = w->r->start.p[s]; k < w->r->start.p[s + 1]; k++) { const Tri t = tri(w->h, w->r->of.p[k]); for (int c = 0; c < 3; c++) if (t.v[c] != v) { sum = add(sum, w->at.p[AT(w->h->slot, t.v[c])]); many += 1.f; } }
        V3 d = sub(mul(sum, 1.f / mostf(many, 1.f)), p);
        if (w->along) d = sub(d, mul(w->n->p[s], dot(d, w->n->p[s])));
        w->to.p[s] = add(p, mul(d, much));
    }
}
/// Evened `times`; `along`: only along the skin, which stays where it is.
static void evened(Hand *h, Mem *m, Felts f, V3s n, int times, float by, bool along) {
    const Rounds r = round_near(h, m);
    Evening w = {.h = h, .r = &r, .f = &f, .n = &n, .by = by, .along = along};
    SIZED(m, w.at, h->points.n);
    SIZED(m, w.to, h->points.n);
    for (size_t i = 0; i < w.at.n; i++) w.at.p[i] = at_point(h, h->points.p[i]);
    for (int k = 0; k < times; k++) { share(w.at.n, 1024, h->threads, evening, &w); const V3s t = w.at; w.at = w.to; w.to = t; }
    for (size_t i = 0; i < w.at.n; i++) h->n->p.p[h->points.p[i]] = w.at.p[i];
}
static float edge_near(const Hand *h) {
    double s = 0., many = 0.;
    for (size_t i = 0; i < h->near.n; i++) { const Tri t = tri(h, h->near.p[i]); const uint32_t v = t.v[0]; if (gone(t) || (!h->all && h->off.p[v] > h->reach)) continue; s += (double)len(raw(h, t)); many += 1.; }
    return many > 0. ? (float)sqrt(s / many * 1.1547) : h->edge;
}

/// Which way each triangle is to face is evened among those that face about so already; then the points follow: sides come to be flat, and the edges between them stay.
typedef struct { const Hand *h; const Rounds *r; const Felts *f; V3s ways, next, mids, to; Floats area; float keen; int is; } Polishing;
static void polishing(void *of, size_t from, size_t to) {
    Polishing *w = of;
    const Hand *h = w->h;
    if (!w->is) {
        for (size_t i = from; i < to; i++) {
            const Tri t = tri(h, h->near.p[i]);
            V3 sum = mul(w->ways.p[i], w->area.p[i]);
            for (int c = 0; c < 3; c++) {
                const uint32_t s = h->slot.p[t.v[c]];
                for (uint32_t k = w->r->start.p[s]; k < w->r->start.p[s + 1]; k++) { const uint32_t g = w->r->of.p[k]; const V3 d = sub(w->ways.p[g], w->ways.p[i]); sum = add(sum, mul(w->ways.p[g], w->area.p[g] * expf(-dot(d, d) * w->keen))); }
            }
            w->next.p[i] = unit(sum);
        }
        return;
    }
    for (size_t s = from; s < to; s++) {
        const uint32_t v = h->points.p[s];
        V3 p = at_point(h, v), sum = v3(0.f, 0.f, 0.f);
        float many = 0.f;
        w->to.p[s] = p;
        if (h->open.p[s] || w->f->p[s].w == 0.f) continue;
        for (uint32_t k = w->r->start.p[s]; k < w->r->start.p[s + 1]; k++) { const uint32_t g = w->r->of.p[k]; sum = add(sum, mul(w->ways.p[g], dot(w->ways.p[g], sub(w->mids.p[g], p)))); many += 1.f; }
        w->to.p[s] = add(p, mul(sum, w->f->p[s].w / mostf(many, 1.f)));
    }
}
static void mids_of(const Hand *h, V3s *mids) { for (size_t i = 0; i < h->near.n; i++) { const Tri t = tri(h, h->near.p[i]); mids->p[i] = mul(add(at_point(h, t.v[0]), add(at_point(h, t.v[1]), at_point(h, t.v[2]))), 1.f / 3.f); } }
static void polished(Hand *h, Mem *m, Felts f, int times, float by) {
    Rounds r = round_near(h, m);
    // Triangles by their place among the near ones.
    Ids back = {0};
    SIZED(m, back, h->n->tris.n);
    for (size_t i = 0; i < h->near.n; i++) back.p[h->near.p[i]] = (uint32_t)i;
    for (size_t i = 0; i < r.of.n; i++) r.of.p[i] = back.p[r.of.p[i]];
    Polishing w = {.h = h, .r = &r, .f = &f, .keen = 1.f / (2.f * by * by)};
    SIZED(m, w.ways, h->near.n);
    SIZED(m, w.next, h->near.n);
    SIZED(m, w.mids, h->near.n);
    SIZED(m, w.area, h->near.n);
    SIZED(m, w.to, h->points.n);
    for (size_t i = 0; i < h->near.n; i++) { const V3 a = raw(h, tri(h, h->near.p[i])); w.area.p[i] = len(a); w.ways.p[i] = unit(a); }
    for (int k = 0; k < times; k++) { share(h->near.n, 1024, h->threads, polishing, &w); const V3s t = w.ways; w.ways = w.next; w.next = t; }
    w.is = 1;
    for (int k = 0; k < 12; k++) {
        mids_of(h, &w.mids);
        share(h->points.n, 1024, h->threads, polishing, &w);
        for (size_t i = 0; i < h->points.n; i++) h->n->p.p[h->points.p[i]] = w.to.p[i];
    }
}

// ---- a stroke's places in order on the skin
static void sample(Hand *h, V3 p, V3 on, float r, float in, float far) { PUSH(&h->own, h->samples, (Sample){.p = p, .on = on, .r = r, .in = in, .far = far}); }
static Why sampled(Hand *h, const Lines *l) {
    const Brush *b = h->b;
    const bool loose = b->is == SCULPT_TWIST, one = b->is == SCULPT_MOVE || b->is == SCULPT_HOOK;
    for (size_t k = 0, from = 0; k < l->ends.n; from = l->ends.p[k], k++) {
        if (k) PUSH(&h->own, h->ends, (uint32_t)h->segs.n);
        const size_t n = l->ends.p[k] - from;
        const V3 *p = &AT(l->skin, from);
        if (k == b->ends.n) h->other = h->samples.n;
        const uint32_t first = (uint32_t)h->samples.n;
        const size_t began = h->segs.n;
        if (n == 1 || one) { sample(h, p[0], v3(0.f, 0.f, 0.f), b->is == SCULPT_HOOK ? h->reach : b->r[0], 1.f, 0.f); h->samples.p[first].n = l->n.p[from]; PUSH(&h->own, h->segs, (Edge){{first, first}}); continue; }
        const V3s way = through(&h->own, p, n, n < 3 ? 1 : 24);
        float all = 0.f, go = 0.f;
        for (size_t i = 1; i < way.n; i++) all += len(sub(way.p[i], way.p[i - 1]));
        if (!(all > 0.f)) { sample(h, p[0], v3(0.f, 0.f, 0.f), b->r[0], 1.f, 0.f); PUSH(&h->own, h->segs, (Edge){{first, first}}); continue; }
        const float each = b->every > 0.f ? b->every : leastf(b->r[0], b->r[1]) * 0.3f;
        const size_t many = (size_t)withinf(b->every > 0.f ? floorf(all / each + 1e-3f) : ceilf(all / mostf(each, all / (float)LINE_MOST)), 1.f, (float)(b->every > 0.f ? DABS_MOST : LINE_MOST));
        // Dabs keep their own distance, the rest of the line shared out at its ends.
        const float step = b->every > 0.f ? each : all / (float)many, start = b->every > 0.f ? (all - each * (float)many) * 0.5f : 0.f;
        // A line hardly longer than the brush is wide is a dab: run out at its ends it would leave a fin across.
        const float out = withinf(all / mostf(b->r[0], b->r[1]) - 1.f, 0.f, 1.f);
        for (size_t i = 0, at = 0; i <= many; i++) {
            const float want = leastf(start + (float)i * step, all), t = want / all;
            while (at + 2 < way.n && go + len(sub(way.p[at + 1], way.p[at])) < want) { go += len(sub(way.p[at + 1], way.p[at])); at++; }
            const V3 d = sub(way.p[at + 1], way.p[at]);
            const float runs = b->taper > 0.f ? withinf(leastf(t, 1.f - t) / b->taper, 0.f, 1.f) : 1.f, in = 1.f - (1.f - runs) * out, full = sqrtf(in * (2.f - in));
            sample(h, lerp(way.p[at], way.p[at + 1], withinf((want - go) / mostf(len(d), 1e-12f), 0.f, 1.f)), unit(d), (b->r[0] + (b->r[1] - b->r[0]) * t) * (0.45f + 0.55f * full), in * in * (3.f - 2.f * in), want);
            const uint32_t s = (uint32_t)h->samples.n - 1;
            if (b->every > 0.f) PUSH(&h->own, h->segs, (Edge){{s, s}}); else if (i) PUSH(&h->own, h->segs, (Edge){{s - 1, s}});
        }
        if (loose) continue;
        // From the straight way between its places down onto the skin: its first and last are there.
        V3s at = {0}, none = {0};
        Flags cast = flags(&h->own, h->samples.n - first);
        Floats off = {0};
        Ids which = {0};
        for (size_t i = first; i < h->samples.n; i++) { PUSH(&h->own, at, h->samples.p[i].p); PUSH(&h->own, none, v3(0.f, 0.f, 0.f)); }
        onto(h, &at, &cast, none, &off, &which);
        V3s like = {0};
        for (size_t i = first; i < h->samples.n; i++) {
            const float u = withinf(h->samples.p[i].far / all, 0.f, 1.f) * (float)(n - 1);
            const size_t a = (size_t)u < n - 1 ? (size_t)u : n - 2;
            const V3 way_ = lerp(AT(l->n, from + a), AT(l->n, from + a + 1), u - (float)a);
            PUSH(&h->own, like, len(way_) > 0.3f ? unit(way_) : v3(0.f, 0.f, 0.f));
            h->samples.p[i].n = like.p[like.n - 1];
        }
        same_side(h, &at, like, &which, mostf(b->r[0], b->r[1]) * 0.5f);
        for (size_t i = 0; i < at.n; i++) h->samples.p[first + i].p = at.p[i];
        // Where it goes over from one part of the body to another it is not drawn through the air between them.
        for (size_t i = began; b->every <= 0.f && i < h->segs.n; i++) {
            Edge *e = &h->segs.p[i];
            if (e->v[0] != e->v[1] && len(sub(h->samples.p[e->v[1]].p, h->samples.p[e->v[0]].p)) > mostf(b->r[0], b->r[1]) + 3.f * all / (float)many) e->v[1] = e->v[0];
        }
    }
    PUSH(&h->own, h->ends, (uint32_t)h->segs.n);
    if (h->segs.n > DABS_MOST) return solid_why(h->say, "sculpt(\"%s\") comes to %zu dabs, %d is the most", NAMES[b->is], h->segs.n, (int)DABS_MOST);
    return NULL;
}
static uint64_t roll(uint64_t *at) { *at += 0x9E3779B97F4A7C15u; return stirred(*at); }
static float rolled(uint64_t *at) { return (float)(roll(at) >> 40) / 16777216.f; }
/// `n` dabs strewn over the skin, evenly, none on another: a dart that lies too near one is thrown again.
static Why strewn(Hand *h) {
    const Brush *b = h->b;
    Mem m;
    mem_open(&m);
    h->all = true;
    near_of(h);
    (void)edges_near(h, &m);
    const V3s n = faced(h, &m, NULL);
    Floats where = {0};
    if (b->where) { const Why bad = asked(h, &m, b->where, n, NULL, &where); if (bad) { mem_close(&m); return bad; } }
    Reals sums = {0};
    double all = 0.;
    for (size_t i = 0; i < h->near.n; i++) {
        const Tri t = tri(h, h->near.p[i]);
        double a = (double)len(raw(h, t));
        if (where.n) { float w = 0.f; for (int k = 0; k < 3; k++) w += withinf(where.p[AT(h->slot, t.v[k])], 0.f, 1.f); a *= (double)w / 3.; }
        all += a;
        PUSH(&m, sums, all);
    }
    if (!(all > 0.)) { mem_close(&m); return "sculpt(n=): where= leaves no skin to strew on"; }
    uint64_t dice = (uint64_t)b->seed << 32 ^ 0x5851F42Du;
    // In boxes as wide as the widest, so that only those round it are looked at.
    const float cell = mostf(b->r[0], b->r[1]) * 2.f;
    Seen boxes;
    seen_open(&boxes, &m, b->n * 2u);
    Ids next = {0};
    for (uint32_t k = 0; k < b->n; k++) for (int go = 0; go < 24; go++) {
        const double x = (double)(roll(&dice) >> 11) / 9007199254740992. * all;
        size_t lo = 0, hi = sums.n - 1;
        while (lo < hi) { const size_t q = lo + (hi - lo) / 2; if (sums.p[q] <= x) lo = q + 1; else hi = q; }
        float u = rolled(&dice), v = rolled(&dice);
        const float r = b->r[0] + (b->r[1] - b->r[0]) * rolled(&dice), turn = rolled(&dice) * TAU32;
        if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
        const Tri t = tri(h, h->near.p[lo]);
        const V3 a = at_point(h, t.v[0]), p = add(a, add(mul(sub(at_point(h, t.v[1]), a), u), mul(sub(at_point(h, t.v[2]), a), v)));
        int32_t c[3];
        for (int i = 0; i < 3; i++) c[i] = i32_of((double)floorf(p.c[i] / cell));
        #define BOX_(i, j, l) ((uint64_t)((uint32_t)(i) & 0x1fffffu) << 42 | (uint64_t)((uint32_t)(j) & 0x1fffffu) << 21 | ((uint32_t)(l) & 0x1fffffu))
        bool free_ = true;
        for (int i = -1; i < 2 && free_; i++) for (int j = -1; j < 2 && free_; j++) for (int l = -1; l < 2 && free_; l++)
            for (uint32_t s = solid_found(&boxes, BOX_(c[0] + i, c[1] + j, c[2] + l)); s != NONE && free_; s = AT(next, s)) free_ = len(sub(h->samples.p[s].p, p)) > (h->samples.p[s].r + r) * 0.8f;
        if (!free_) continue;
        const uint32_t s = (uint32_t)h->samples.n;
        const V3 up = unit(raw(h, t)), side = beside(up, v3(0.f, 0.f, 1.f));
        sample(h, p, add(mul(side, cosf(turn)), mul(cross(up, side), sinf(turn))), r, 1.f, 0.f);
        h->samples.p[s].n = up;
        PUSH(&h->own, h->segs, (Edge){{s, s}});
        uint32_t *box = solid_seen(&boxes, BOX_(c[0], c[1], c[2]));
        PUSH(&m, next, *box);
        *box = s;
        #undef BOX_
        break;
    }
    mem_close(&m);
    h->all = false;
    h->points = (Ids){0};
    return h->segs.n ? NULL : "sculpt(n=): not one dab found room";
}

// ---- what each does
/// Which way the skin faces under each place, by all of it that is near, and evenly on from one to the next.
static void ways_of(Hand *h, V3s n, Felts f) {
    V3s sum = {0};
    Floats off = {0}, much = {0};
    const Brush *b = h->b;
    SIZED(&h->own, sum, h->samples.n);
    SIZED(&h->own, off, h->samples.n);
    SIZED(&h->own, much, h->samples.n);
    FILL(sum, v3(0.f, 0.f, 0.f));
    FILL(off, 0.f);
    FILL(much, 0.f);
    for (int turn = 0; turn < 2; turn++) {
        for (size_t i = 0; i < f.n; i++) {
            if (f.p[i].u > 1.f) continue;
            const Edge e = h->segs.p[f.p[i].seg];
            const float w = 1.f - f.p[i].u * f.p[i].u;
            const V3 p = at_point(h, h->points.p[i]);
            for (int k = 0; k < 2; k++) {
                Sample *s = &h->samples.p[e.v[k]];
                const float x = w * (k ? f.p[i].t : 1.f - f.p[i].t);
                // What faces the other way there is a thin wall's other side.
                if (!turn) { if (dot(n.p[i], s->n) > -0.2f) sum.p[e.v[k]] = add(sum.p[e.v[k]], mul(n.p[i], x)); continue; }
                if (dot(n.p[i], s->n) <= 0.f || (f.p[i].w <= 0.f)) continue;
                off.p[e.v[k]] += x * dot(sub(p, s->p), s->n); much.p[e.v[k]] += x;
            }
        }
        if (turn) break;
        for (int go = 0; go < 8; go++) for (size_t i = 0; i < h->segs.n; i++) { const Edge e = h->segs.p[i]; if (e.v[0] == e.v[1]) continue; const V3 a = sum.p[e.v[0]], c = sum.p[e.v[1]]; sum.p[e.v[0]] = add(a, mul(c, 0.25f)); sum.p[e.v[1]] = add(c, mul(a, 0.25f)); }
        // A cut goes straight across its line: at the end of an edge the side beyond it has no say.
        for (size_t i = 0; b->is == SCULPT_TRIM && i < h->segs.n; i++) { const Edge e = h->segs.p[i]; if (e.v[0] != e.v[1]) for (int k = 0; k < 2; k++) { const V3 on = h->samples.p[e.v[k]].on; V3 *x = &sum.p[e.v[k]]; *x = sub(*x, mul(on, dot(*x, on))); } }
        for (size_t i = 0; i < h->samples.n; i++) h->samples.p[i].n = b->has_way ? b->way : len(sum.p[i]) > 1e-9f ? unit(sum.p[i]) : v3(0.f, 0.f, 1.f);
        if (b->is != SCULPT_FLAT) return;
    }
    for (size_t i = 0; i < h->samples.n; i++) h->samples.p[i].off = off.p[i] / mostf(much.p[i], 1e-9f);
}
/// Where a point lies in the frame of the stroke's place it is nearest to: x to the right or along, y up or to the left.
static V3 laid(const Hand *h, const Felt *f, V3 p) {
    const Sample s = mixed_at(h, f->seg, f->t);
    const Edge e = h->segs.p[f->seg];
    const V3 d = sub(p, s.p);
    V3 x, y;
    if (e.v[0] == e.v[1]) {
        const bool own = len(s.on) > 1e-6f;
        y = own ? cross(s.n, beside(s.n, s.on)) : beside(s.n, fabsf(s.n.c[2]) < 0.95f ? v3(0.f, 0.f, 1.f) : v3(0.f, 1.f, 0.f));
        x = cross(y, s.n);
        // In a mirror it turns the other way, and right is left.
        const bool back = e.v[0] >= h->other;
        const float a = turned_deg(back ? -h->b->turn : h->b->turn), c = cosf(a), q = sinf(a);
        const V3 u = add(mul(x, c), mul(y, q));
        y = sub(mul(y, c), mul(x, q));
        x = back ? mul(u, -1.f) : u;
        return v3(dot(d, x), dot(d, y), 0.f);
    }
    x = beside(s.n, s.on);
    y = e.v[0] < h->other ? cross(s.n, x) : cross(x, s.n);
    return v3(s.far + dot(d, x), dot(d, y), 0.f);
}
static void marked(Hand *h, Felts f) {
    const char *name = h->b->mark;
    if (!name) return;
    if (!net_mark(h->n, name)) { Mem m; mem_open(&m); const Floats none = zeroes(&m, h->n->p.n); net_write(h->mem, h->n, name, none, false); mem_close(&m); }
    Floats *v = net_mark(h->n, name);
    for (size_t i = 0; i < f.n; i++) { float *x = &AT(*v, h->points.p[i]); *x = mostf(*x, withinf(f.p[i].w, 0.f, 1.f)); }
}
/// The skin cut exactly where it goes through the plane, and all of it above laid down.
static void trimmed(Hand *h, Mem *m, Felts f) {
    Floats high = {0};
    const float by = h->b->by;
    SIZED(m, high, h->points.n);
    for (size_t i = 0; i < f.n; i++) { const Sample s = mixed_at(h, f.p[i].seg, f.p[i].t); high.p[i] = f.p[i].w > 0.f ? dot(sub(at_point(h, h->points.p[i]), s.p), s.n) + by : 0.f; }
    const Keyeds e = edges_near(h, m);
    Ids mid = {0};
    SIZED(m, mid, h->near.n * 3);
    FILL(mid, NONE);
    for (size_t i = 0; i < e.n; i++) {
        if (!pair(h, e, i)) continue;
        const uint32_t a = (uint32_t)(e.p[i].key >> 32), b = (uint32_t)e.p[i].key, sa = AT(h->slot, a), sb = AT(h->slot, b);
        const float x = high.p[sa], y = high.p[sb];
        if (!(x * y < 0.f) || f.p[sa].w < 0.5f || f.p[sb].w < 0.5f) continue;
        const float t = x / (x - y);
        // One that lies nearly there goes the rest of the way along the edge.
        if (t < 0.18f || t > 0.82f) { const uint32_t v = t < 0.18f ? a : b, s = t < 0.18f ? sa : sb; if (!h->open.p[s]) { h->n->p.p[v] = lerp(at_point(h, a), at_point(h, b), t); high.p[s] = 0.f; } continue; }
        const uint32_t v = between(h, a, b, t, lerp(at_point(h, a), at_point(h, b), t));
        AT(mid, e.p[i].v) = AT(mid, e.p[i + 1].v) = v;
    }
    cut_near(h, mid);
    for (size_t i = 0; i < high.n; i++) {
        if (!(high.p[i] > 0.f)) continue;
        const Sample s = mixed_at(h, f.p[i].seg, f.p[i].t);
        const uint32_t v = h->points.p[i];
        h->n->p.p[v] = sub(at_point(h, v), mul(s.n, high.p[i] * f.p[i].w));
    }
}
static V3 spun(V3 p, V3 at, V3 axis, float a) {
    const V3 d = sub(p, at), up = mul(axis, dot(d, axis)), x = sub(d, up), y = cross(axis, x);
    return add(at, add(up, add(mul(x, cosf(a)), mul(y, sinf(a)))));
}
/// Where a twist takes a point: about the way the skin faces at a place, or more and more about a line. All at once about the axis it began with, so that
/// what lies between two bends of the line is not thrown from the one to the other.
static V3 twist_of(const Hand *h, const Felt *f, V3 p) {
    const Edge e = h->segs.p[f->seg];
    const Sample s = mixed_at(h, f->seg, f->t);
    const bool dab = e.v[0] == e.v[1];
    const float much = dab ? 1.f : grid_smoothstep(0.f, 1.f, s.far / mostf(h->samples.p[h->samples.n - 1].far, 1e-9f));
    return spun(p, s.p, dab ? s.n : s.on, f->w * much * turned_deg(h->b->by) * (e.v[0] < h->other ? 1.f : -1.f));
}
/// Taken along: what is under the brush at each step goes a little way with it, so that skin before it is pushed up and never folds over.
static Why carried(Hand *h, Felts f, const Lines *l) {
    const Brush *b = h->b;
    h->most = h->near.n * 8 + 4000;
    for (size_t i = 0; i < f.n; i++) { const float u = fell(f.p[i].u, b->fall); h->much.p[h->points.p[i]] = u > 0.f ? withinf(f.p[i].w / u, 0.f, 1.f) : f.p[i].u < 1.f ? 0.f : 1.f; }
    for (size_t k = 0, from = 0; k < l->ends.n; from = l->ends.p[k], k++) {
        const V3 start = AT(l->at, from);
        V3 at = AT(l->skin, from);
        for (size_t i = from + 1; i < l->ends.p[k]; i++) {
            const V3 to = add(AT(l->skin, from), sub(l->at.p[i], start)), all = sub(to, at);
            const int steps = (int)withinf(ceilf(len(all) / (b->r[0] * 0.12f)), 1.f, 100.f);
            const V3 d = mul(all, 1.f / (float)steps);
            for (int go = 0; go < steps; go++) {
                for (size_t q = 0; q < h->points.n; q++) {
                    const uint32_t v = h->points.p[q];
                    if (q < h->open.n && h->open.p[q]) continue;
                    // By where it lies half way on, which is what keeps them apart.
                    const V3 p = at_point(h, v), half = add(p, mul(d, 0.5f * fell(len(sub(p, at)) / b->r[0], b->fall) * h->much.p[v]));
                    h->n->p.p[v] = add(p, mul(d, fell(len(sub(half, add(at, mul(d, 0.5f)))) / b->r[0], b->fall) * h->much.p[v]));
                }
                at = add(at, d);
                if (go % 3 == 2 || go + 1 == steps) { const Why bad = finer(h, false); if (bad) return bad; }
            }
        }
    }
    righted(h);
    drawn_in(h);
    return NULL;
}
/// Of the near triangles only those round a place are worked on until `all_again`: behind the tip a horn is done, and a long one would be gone over at each step.
static void points_anew(Hand *h) {
    for (size_t i = 0; i < h->points.n; i++) h->slot.p[h->points.p[i]] = NONE;
    h->points.n = 0;
    for (size_t i = 0; i < h->near.n; i++) { const Tri t = tri(h, h->near.p[i]); if (!gone(t)) for (int k = 0; k < 3; k++) a_point(h, t.v[k]); }
}
static void only_round(Hand *h, V3 at, float far, Ids *done) {
    size_t left = 0;
    for (size_t i = 0; i < h->near.n; i++) {
        const uint32_t f = h->near.p[i];
        const Tri t = tri(h, f);
        if (gone(t)) continue;
        bool in = false;
        for (int k = 0; k < 3; k++) in = in || len(sub(at_point(h, t.v[k]), at)) < far;
        if (in) h->near.p[left++] = f; else PUSH(&h->own, *done, f);
    }
    h->near.n = left;
    points_anew(h);
}
static void all_again(Hand *h, const Ids *done) {
    for (size_t i = 0; i < done->n; i++) PUSH(&h->own, h->near, done->p[i]);
    points_anew(h);
}
/// Drawn out along a way, step by step: what is at the tip goes on, the skin behind it stretches, is cut finer, and is laid round the way as thick as was said.
static Why hooked(Hand *h, Mem *m, Felts f, const V3 *line, size_t n) {
    const Brush *b = h->b;
    const V3s way = through(m, line, n, n < 3 ? 12 : 16);
    Floats far = {0};
    float all = 0.f;
    for (size_t i = 0; i < way.n; i++) { if (i) all += len(sub(way.p[i], way.p[i - 1])); PUSH(m, far, all); }
    if (!(all > 0.f)) return NULL;
    const float r0 = b->r[0], r1 = mostf(b->r[1], r0 * 0.04f);
    // As it bends within its own thickness it would be drawn through itself.
    for (size_t i = 0, k = 0; i + 1 < way.n; i++) {
        const float r = r0 + (r1 - r0) * far.p[i] / all;
        while (k + 2 < way.n && far.p[k] < far.p[i] + r) k++;
        const V3 a = sub(way.p[i + 1], way.p[i]), b_ = sub(way.p[k + 1], way.p[k]);
        if (k > i && len(a) > 0.f && len(b_) > 0.f && dot(unit(a), unit(b_)) < -0.2f) { const D3 q = wide(way.p[i]); return solid_why(h->say, "sculpt(\"hook\") turns back within its own thickness, %.3f m, near (%.3f, %.3f, %.3f): a smaller r there, or a wider bend", (double)r, q.c[0], q.c[1], q.c[2]); }
    }
    h->most = h->near.n + (size_t)withinf(3.f * TAU32 * r0 * (all + 2.f * r0) / (0.15f * h->edge * h->edge), 0.f, 4e6f);
    // As much as was told to be under it is what goes; `much` keeps how much of the horn a point is.
    for (size_t i = 0; i < h->points.n; i++) h->much.p[h->points.p[i]] = 0.f;
    size_t at = 0;
    Ids done = {0};
    V3 tip = way.p[0];
    float s = 0.f;
    for (int go = 0; go < 400 && s < all; go++) {
        const float r = r0 + (r1 - r0) * s / all, to = leastf(s + mostf(r * 0.35f, all / 60.f), all);
        while (at + 2 < way.n && far.p[at + 1] < to) at++;
        const V3 next = lerp(way.p[at], way.p[at + 1], withinf((to - far.p[at]) / mostf(far.p[at + 1] - far.p[at], 1e-12f), 0.f, 1.f)), d = sub(next, tip);
        const float cap = mostf(r, r0 * 0.12f);
        for (size_t i = 0; i < h->points.n; i++) {
            const uint32_t v = h->points.p[i];
            if (is_open(h, v)) continue;
            // At first only what the brush lies on, then what has come along.
            const float u = len(sub(at_point(h, v), tip)) / (cap * 1.25f);
            float w = fell(u, 0.3f);
            if (s <= 0.f) w *= i < f.n && f.p[i].w > 0.f ? 1.f : 0.f; else if (h->much.p[v] <= 0.f) w = 0.f;
            if (w <= 0.f) continue;
            h->n->p.p[v] = add(h->n->p.p[v], mul(d, w));
            h->much.p[v] = mostf(h->much.p[v], w);
            h->want.p[v] = leastf(h->want.p[v], mostf(cap / 4.5f, h->edge * 0.4f));
        }
        tip = next;
        s = to;
        const Why bad = finer(h, false);
        if (bad) return bad;
        // What the drawing out left close together round it would be cut finer at every step to come.
        if (go % 4 == 3) drawn_in(h);
        if (go % 6 == 5) only_round(h, tip, mostf(r * 7.f, r0 * 2.f), &done);
        // Round the way, as thick as it is to be there.
        Mem own;
        mem_open(&own);
        (void)edges_near(h, &own);
        const V3s nn = faced(h, &own, NULL);
        Felts soft = {0};
        SIZED(&own, soft, h->points.n);
        for (size_t i = 0; i < soft.n; i++) soft.p[i] = (Felt){.w = withinf(h->much.p[h->points.p[i]] * 2.f, 0.f, 1.f)};
        evened(h, &own, soft, nn, 3, 0.5f, true);
        // Its end is a ball's, as thick as it is to be there, about a place so far behind the tip.
        const float blunt = mostf(r0 + (r1 - r0) * s / all, r0 * 0.04f), back = mostf(s - blunt, 0.f);
        size_t b_at = 0;
        while (b_at + 2 < way.n && far.p[b_at + 1] < back) b_at++;
        const V3 heart = lerp(way.p[b_at], way.p[b_at + 1], withinf((back - far.p[b_at]) / mostf(far.p[b_at + 1] - far.p[b_at], 1e-12f), 0.f, 1.f));
        for (size_t i = 0; i < h->points.n; i++) {
            const uint32_t v = h->points.p[i];
            if (h->much.p[v] <= 0.02f) continue;
            const V3 p = at_point(h, v);
            float best = 1e18f, on = 0.f;
            V3 c = p;
            for (size_t k = 0; k <= at; k++) {
                const V3 x = way.p[k], y = k == at ? tip : way.p[k + 1], e = sub(y, x);
                const float l = dot(e, e), t = l > 0.f ? withinf(dot(sub(p, x), e) / l, 0.f, 1.f) : 0.f;
                const V3 q = add(x, mul(e, t));
                const float o = len(sub(p, q));
                if (o < best) { best = o; c = q; on = far.p[k] + sqrtf(l) * t; }
            }
            // Free of the skin it stands on it is all the way's.
            const bool cap_ = s - on < blunt && s > blunt;
            if (cap_) c = heart;
            const float want = cap_ ? blunt : r0 + (r1 - r0) * on / all, blend = grid_smoothstep(r0 * 0.1f, r0 * 0.7f, on);
            const float now = len(sub(p, c));
            if (blend <= 0.f || now < 1e-9f) continue;
            h->n->p.p[v] = add(c, mul(sub(p, c), (now + (want - now) * 0.7f * blend) / now));
        }
        mem_close(&own);
    }
    all_again(h, &done);
    Mem last;
    mem_open(&last);
    (void)edges_near(h, &last);
    const V3s out = faced(h, &last, NULL);
    Felts horn = {0};
    SIZED(&last, horn, h->points.n);
    for (size_t i = 0; i < horn.n; i++) horn.p[i] = (Felt){.w = withinf(h->much.p[h->points.p[i]] * 2.f, 0.f, 1.f)};
    evened(h, &last, horn, out, 6, 0.5f, true);
    mem_close(&last);
    righted(h);
    // Its root runs out into the skin.
    Mem own;
    mem_open(&own);
    (void)edges_near(h, &own);
    Felts root_ = {0};
    SIZED(&own, root_, h->points.n);
    for (size_t i = 0; i < root_.n; i++) root_.p[i] = (Felt){.w = fell(fabsf(len(sub(at_point(h, h->points.p[i]), line[0])) / r0 - 1.05f) / 0.65f, 0.f)};
    evened(h, &own, root_, (V3s){0}, 24, 0.5f, false);
    mem_close(&own);
    turn_over(h, 2);
    drawn_in(h);
    righted(h);
    return NULL;
}

/// A wall pushed in by more than it is thick, or out by far more, goes along on its other side, as cloth and sheet do; a carved slab does not.
static void followed(Hand *h, Mem *m, V3s n, Felts f) {
    bool any = false;
    for (size_t i = 0; i < f.n && !any; i++) any = f.p[i].u <= 1.f && dot(n.p[i], f.p[i].n) < -0.3f;
    if (!any) return;
    Behinds back = {0};
    for (uint32_t i = 0; i < f.n; i++) if (f.p[i].w == 0.f && !h->open.p[i] && h->off.p[h->points.p[i]] < h->reach * 1.5f) PUSH(m, back, (Behind){.s = i});
    if (!back.n) return;
    before(h, m, n, h->reach, &back);
    V3s go = {0};
    SIZED(m, go, back.n);
    float in = 0.f, out = 0.f;
    for (size_t i = 0; i < back.n; i++) {
        const Behind *b = &back.p[i];
        go.p[i] = v3(0.f, 0.f, 0.f);
        if (b->tri == NONE) continue;
        const Tri t = tri(h, h->near.p[b->tri]);
        const V3 x = at_point(h, t.v[0]), y = at_point(h, t.v[1]), z = at_point(h, t.v[2]), all = cross(sub(y, x), sub(z, x));
        const float l = dot(all, all);
        if (!(l > 0.f)) continue;
        const float u = withinf(dot(cross(sub(z, y), sub(b->at, y)), all) / l, 0.f, 1.f), v = withinf(dot(cross(sub(x, z), sub(b->at, z)), all) / l, 0.f, 1.f - u);
        go.p[i] = add(add(mul(h->go.p[t.v[0]], u), mul(h->go.p[t.v[1]], v)), mul(h->go.p[t.v[2]], 1.f - u - v));
        const float by = dot(go.p[i], n.p[b->s]) / mostf(b->thick, 1e-9f);
        in = mostf(in, by);
        out = mostf(out, -by);
    }
    if (in < 0.6f && out < 3.f) return;
    for (size_t i = 0; i < back.n; i++) h->go.p[h->points.p[back.p[i].s]] = go.p[i];
}
/// Weighed, and where each point would go: what a brush does that moves the skin at once. What is felt, and the ways, lie in `m`.
static Why aimed(Hand *h, Mem *m, bool skin, V3s *n, Felts *f) {
    const Brush *b = h->b;
    Why bad = felt(h, m, skin, true, n, f);
    if (bad) return bad;
    Floats relief = {0};
    if (b->is == SCULPT_STAMP) {
        V3s flat = {0};
        SIZED(m, flat, h->points.n);
        for (size_t i = 0; i < flat.n; i++) flat.p[i] = f->p[i].u <= 1.f ? laid(h, &f->p[i], at_point(h, h->points.p[i])) : v3(1e3f, 1e3f, 0.f);
        bad = asked(h, m, b->relief, *n, &flat, &relief);
        if (bad) return bad;
    }
    for (size_t i = 0; i < f->n; i++) {
        const uint32_t v = h->points.p[i];
        const Felt *q = &f->p[i];
        V3 go = v3(0.f, 0.f, 0.f);
        const V3 p = at_point(h, v);
        if (q->w != 0.f) switch (b->is) {
            case SCULPT_BUILD: go = mul(b->has_way && h->all ? b->way : q->n, b->by * q->w); break;
            case SCULPT_LAYER: case SCULPT_INFLATE: go = mul(b->has_way ? b->way : n->p[i], b->by * q->w); break;
            case SCULPT_STAMP: go = mul(q->n, b->by * q->w * relief.p[i]); break;
            case SCULPT_CREASE: case SCULPT_PINCH: {
                // A crease draws in its sides, so that its line has points of its own.
                const V3 d = sub(q->at, p), along = sub(d, mul(q->n, dot(d, q->n)));
                const float w = fell(q->u, 0.f) * mixed_at(h, q->seg, q->t).in * withinf(q->w / mostf(fell(q->u, b->fall), 1e-6f), 0.f, 1.f);
                go = mul(along, b->is == SCULPT_PINCH ? q->w * b->by : w * 0.45f);
                if (b->is == SCULPT_CREASE) go = add(go, mul(q->n, b->by * q->w));
                break;
            }
            case SCULPT_FLAT: {
                const Sample s = mixed_at(h, q->seg, q->t);
                const float high = dot(sub(p, s.p), s.n) - s.off;
                // Filled up less towards the rim, or a wall would stand there.
                go = mul(s.n, -high * q->w * b->by * (high < 0.f ? fell(q->u, 0.f) : 1.f));
                break;
            }
            case SCULPT_TWIST: go = sub(twist_of(h, q, p), p); break;
            default: break;
        }
        h->go.p[v] = go;
    }
    if (!h->all && b->is <= SCULPT_CREASE) followed(h, m, *n, *f);
    return NULL;
}
/// Where it will be steep, its own edges are to be seen and not the net's: finer there. Whether there was any such place.
static bool steep(Hand *h, float edge) {
    bool any = false;
    for (size_t i = 0; i < h->near.n; i++) {
        const Tri t = tri(h, h->near.p[i]);
        if (gone(t)) continue;
        const V3 a = h->go.p[t.v[0]], b = h->go.p[t.v[1]], c = h->go.p[t.v[2]];
        const float step = mostf(len(sub(a, b)), mostf(len(sub(b, c)), len(sub(c, a))));
        if (!(step > longest(h, t))) continue;
        for (int k = 0; k < 3; k++) h->want.p[t.v[k]] = leastf(h->want.p[t.v[k]], edge);
        any = true;
    }
    return any;
}
/// Points and edges along the line itself, so that what is drawn there is a line and no zigzag from the one side to the other.
static void lined(Hand *h, Mem *m, Felts f) {
    Floats side = {0};
    SIZED(m, side, h->points.n);
    for (size_t i = 0; i < f.n; i++) {
        side.p[i] = 0.f;
        if (!(f.p[i].u < 0.5f)) continue;
        const Sample s = mixed_at(h, f.p[i].seg, f.p[i].t);
        const V3 d = sub(at_point(h, h->points.p[i]), f.p[i].at);
        // Past its ends it has no sides.
        if (fabsf(dot(d, s.on)) < 0.5f * len(d) + h->edge * 0.02f) side.p[i] = dot(d, cross(s.n, s.on));
    }
    const Keyeds e = edges_near(h, m);
    Ids mid = {0};
    SIZED(m, mid, h->near.n * 3);
    FILL(mid, NONE);
    for (size_t i = 0; i < e.n; i++) {
        if (!pair(h, e, i)) continue;
        const uint32_t a = (uint32_t)(e.p[i].key >> 32), b = (uint32_t)e.p[i].key, sa = AT(h->slot, a), sb = AT(h->slot, b);
        const float x = side.p[sa], y = side.p[sb];
        if (!(x * y < 0.f) || fabsf(x - y) > h->edge * 3.f) continue;
        const float t = x / (x - y);
        if (t < 0.25f || t > 0.75f) { const uint32_t v = t < 0.25f ? a : b, s = t < 0.25f ? sa : sb; if (!h->open.p[s]) { h->n->p.p[v] = lerp(at_point(h, a), at_point(h, b), t); side.p[s] = 0.f; } continue; }
        const uint32_t v = between(h, a, b, t, lerp(at_point(h, a), at_point(h, b), t));
        AT(mid, e.p[i].v) = AT(mid, e.p[i + 1].v) = v;
    }
    cut_near(h, mid);
}
/// What is evened all over wants points along its own edges, where the skin is to turn: a box has none but its corners. Its flat sides stay as they are.
static void along_edges(Hand *h) {
    Mem m;
    mem_open(&m);
    const Keyeds e = edges_near(h, &m);
    h->edge = h->reach * 0.5f;
    bool coarse = false;
    Flags ends = flags(&m, h->points.n);
    for (size_t i = 0; i < e.n; i++) {
        if (!pair(h, e, i)) continue;
        const uint32_t a = (uint32_t)(e.p[i].key >> 32), b = (uint32_t)e.p[i].key;
        if (dot(unit(raw(h, tri(h, h->near.p[e.p[i].v / 3]))), unit(raw(h, tri(h, h->near.p[e.p[i + 1].v / 3])))) > 0.97f) continue;
        ends.p[AT(h->slot, a)] = ends.p[AT(h->slot, b)] = 1;
        const uint32_t k = (uint32_t)h->samples.n;
        sample(h, at_point(h, a), v3(0.f, 0.f, 0.f), h->reach, 1.f, 0.f);
        sample(h, at_point(h, b), v3(0.f, 0.f, 0.f), h->reach, 1.f, 0.f);
        PUSH(&h->own, h->segs, (Edge){{k, k + 1}});
    }
    for (size_t i = 0; i < e.n && !coarse; i++) {
        const uint32_t a = (uint32_t)(e.p[i].key >> 32), b = (uint32_t)e.p[i].key;
        coarse = (ends.p[AT(h->slot, a)] || ends.p[AT(h->slot, b)]) && len(sub(at_point(h, a), at_point(h, b))) > h->edge * 1.3f;
    }
    mem_close(&m);
    if (!coarse) { h->segs.n = h->samples.n = 0; return; }
    segments_of(h);
    off_all(h);
}
static Why stroked(Hand *h, const Lines *l) {
    const Brush *b = h->b;
    Why bad = NULL;
    Mem m;
    mem_open(&m);
    V3s n = {0};
    Felts f = {0};
    // Finer under it, for all that needs points of its own there.
    if (h->all && !(b->fine > 0.f) && (b->is == SCULPT_SMOOTH || b->is == SCULPT_POLISH)) along_edges(h);
    if (!h->all || b->fine > 0.f || h->segs.n) bad = finer(h, true);
    const bool skin = b->is != SCULPT_MOVE && b->is != SCULPT_TWIST && b->is != SCULPT_TRIM;
    if (!bad && !h->all) {
        // Which way it faces is asked of all that is near, before the far side of it is left out.
        bad = felt(h, &m, false, true, &n, &f);
        if (!bad) ways_of(h, n, f);
    }
    thin_now(h);
    const bool turns = b->is == SCULPT_TWIST, raises = b->is <= SCULPT_CREASE || b->is == SCULPT_STAMP, wall = b->is == SCULPT_STAMP || b->fall > 0.5f || b->fall < -1.5f;
    // What is thrown about on rough skin, each point its own way, would be cut finer without end.
    const size_t most_ = h->near.n * 5 + 4000;
    for (int go = 0; !bad; go++) {
        mem_close(&m);
        mem_open(&m);
        n = (V3s){0};
        f = (Felts){0};
        bad = aimed(h, &m, skin, &n, &f);
        if (bad || go == (turns ? 8 : 4) || h->all || !(raises || turns) || h->near.n > most_) break;
        // Where it will be steep it is stretched: points enough for that, each asked for itself where it goes.
        const bool any = !go && wall && steep(h, h->edge * 0.5f);
        if (!halve(h, AIMED) && !any) break;
        turn_over(h, 1);
        if (h->n->tris.n > NET_MOST) bad = "a brush that makes the skin finer than fits";
    }
    if (!bad && b->is == SCULPT_CREASE && !h->all && !b->n && !(b->every > 0.f)) {
        lined(h, &m, f);
        mem_close(&m);
        mem_open(&m);
        n = (V3s){0};
        f = (Felts){0};
        bad = aimed(h, &m, skin, &n, &f);
    }
    if (bad) { mem_close(&m); return bad; }
    if (b->mark && b->is != SCULPT_HOOK) marked(h, f);
    switch (b->is) {
        case SCULPT_TRIM: trimmed(h, &m, f); turn_over(h, 3); righted(h); drawn_in(h); break;
        case SCULPT_SMOOTH: case SCULPT_POLISH: {
            const float e = edge_near(h), wide_ = h->all ? h->reach * 0.5f : h->reach * 0.35f;
            if (b->is == SCULPT_SMOOTH) evened(h, &m, f, n, (int)withinf(4.f * wide_ * wide_ / mostf(e * e, 1e-18f) * b->by, 1.f, 400.f), 0.5f, false);
            else polished(h, &m, f, (int)withinf(2.f * wide_ / mostf(e, 1e-9f), 4.f, 80.f), 0.15f + 0.45f * b->by);
            if (!h->all) { turn_over(h, 2); righted(h); drawn_in(h); }
            break;
        }
        case SCULPT_TWIST: moved(h); righted(h); drawn_in(h); break;
        case SCULPT_MOVE: bad = carried(h, f, l); break;
        case SCULPT_HOOK: {
            // One after the other: each begins on the skin as it was.
            for (size_t k = 0, from = 0; k < l->ends.n && !bad; from = l->ends.p[k], k++) {
                V3s line = {0};
                Felts own = {0};
                SIZED(&m, own, f.n);
                for (size_t i = 0; i < f.n; i++) { own.p[i] = f.p[i]; if (f.p[i].seg != k) own.p[i].w = 0.f; }
                for (size_t i = from; i < l->ends.p[k]; i++) { const V3 p = i == from ? AT(l->skin, i) : l->at.p[i]; PUSH(&m, line, p); }
                bad = hooked(h, &m, own, line.p, line.n);
                if (bad || !b->mark) continue;
                Felts all = {0};
                SIZED(&m, all, h->points.n);
                for (size_t i = 0; i < all.n; i++) all.p[i] = (Felt){.w = withinf(h->much.p[h->points.p[i]] * 2.f, 0.f, 1.f)};
                marked(h, all);
            }
            break;
        }
        default: moved(h); if (!h->all) drawn_in(h); break;
    }
    mem_close(&m);
    return bad;
}

Why sculpt_brushed(Mem *held, Net *n, const Brush *b, const struct SculptNeeds *by, float least_, unsigned threads, Mem *say) {
    const Box3 box = net_box(n);
    const float size = len(sub(box.hi, box.lo)), r = mostf(b->r[0], b->r[1]);
    if (!(r > 0.f) || !(b->r[0] > 0.f) || !(size > 0.f)) return "a brush with no width";
    if (!b->ends.n && !b->n && b->is != SCULPT_BUILD && b->is != SCULPT_LAYER && b->is != SCULPT_INFLATE && b->is != SCULPT_SMOOTH && b->is != SCULPT_POLISH) return solid_why(say, "sculpt(\"%s\") has no place", NAMES[b->is]);
    // What is narrowest in it wants three edges or so across.
    static const float ACROSS[] = {[SCULPT_BUILD] = 8.f, [SCULPT_LAYER] = 8.f, [SCULPT_INFLATE] = 8.f, [SCULPT_CREASE] = 10.f, [SCULPT_PINCH] = 9.f, [SCULPT_FLAT] = 9.f, [SCULPT_TRIM] = 9.f, [SCULPT_SMOOTH] = 5.f, [SCULPT_POLISH] = 14.f, [SCULPT_MOVE] = 12.f, [SCULPT_HOOK] = 6.f, [SCULPT_TWIST] = 9.f, [SCULPT_STAMP] = 32.f};
    const float thin = b->r[1] > 0.f && b->is != SCULPT_HOOK ? leastf(b->r[0], b->r[1]) : b->r[0];
    float edge = thin / SPOT(ACROSS, b->is);
    if (b->fall > 0.6f) edge = leastf(edge, thin * mostf(1.f - b->fall, 0.06f) / 2.5f);
    if (b->fine > 0.f) edge = b->fine;
    edge = mostf(edge, mostf(least_, size * 2e-5f));
    Why bad = NULL;
    for (uint32_t k = 0; k < (b->times ? b->times : 1) && !bad; k++) {
        const Hand fresh = {.other = SIZE_MAX, .mem = held, .say = say, .n = n, .b = b, .by = by, .threads = threads, .size = size, .reach = b->is == SCULPT_HOOK ? b->r[0] * 1.35f : r, .edge = edge, .all = !b->ends.n && !b->n};
        Hand first = fresh;
        Lines l = {0};
        mem_open(&first.own);
        if (!first.all && !b->n) bad = lines_of(&first, &l);
        // Horns and moves one after the other, each with only its own skin at hand; all that else is in a brush at once.
        const bool singly = b->is == SCULPT_HOOK || b->is == SCULPT_MOVE;
        for (size_t each = 0, from = 0; each < (singly ? l.ends.n : 1) && !bad; each++) {
            Hand h = fresh;
            Lines own = {0};
            mem_open(&h.own);
            if (singly) {
                for (size_t i = from; i < l.ends.p[each]; i++) { PUSH(&h.own, own.at, l.at.p[i]); PUSH(&h.own, own.skin, l.skin.p[i]); PUSH(&h.own, own.which, NONE); PUSH(&h.own, own.n, l.n.p[i]); }
                PUSH(&h.own, own.ends, (uint32_t)own.at.n);
                from = l.ends.p[each];
            }
            if (!h.all) {
                bad = b->n ? strewn(&h) : sampled(&h, singly ? &own : &l);
                if (!bad) segments_of(&h);
            }
            if (!bad) {
                near_of(&h);
                if (!h.all) off_all(&h);
                bad = stroked(&h, singly ? &own : &l);
            }
            if (h.dead) {
                size_t left = 0;
                for (size_t f = 0; f < n->tris.n; f++) if (!gone(n->tris.p[f])) n->tris.p[left++] = n->tris.p[f];
                n->tris.n = left;
                net_compact(held, n);
            }
            mem_close(&h.own);
        }
        mem_close(&first.own);
    }
    return bad;
}
