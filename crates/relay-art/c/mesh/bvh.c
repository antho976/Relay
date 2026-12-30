// The tree of two branches: src/bvh.rs of crates/relay-mesh. Splits by the least surface over twelve bins, leaves of up to four.
#include <float.h>
#include <xmmintrin.h>
#include "mesh/bvh.h"

enum { LEAF = 4, BINS = 12, ALONE = 1024, CHUNK = 4096, DEEPEST = 60 };

Tri3s mesh_tri3s(Mem *mem, V3s at, Ids corners) {
    Tri3s o = {0};
    SIZED(mem, o, corners.n / 3);
    for (size_t t = 0; t < o.n; t++) for (size_t k = 0; k < 3; k++) o.p[t].p[k] = AT(at, corners.p[t * 3 + k]);
    return o;
}

// ---- building
typedef struct { Bx box, middles; } Bounds;
static const Bx NO_BOX = {{{FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX}}, {{-FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX}}};
/// Grown by a box that holds something. Of two alike the one there first stays, and a NaN changes nothing: so are the
/// processor's own min and max, given the new one first.
static inline void grow(Bx *a, const Lanes *lo, const Lanes *hi) {
    _mm_store_ps(a->lo.c, _mm_min_ps(_mm_load_ps(lo->c), _mm_load_ps(a->lo.c)));
    _mm_store_ps(a->hi.c, _mm_max_ps(_mm_load_ps(hi->c), _mm_load_ps(a->hi.c)));
}
static inline void join(Bounds *a, const Bounds *b) { grow(&a->box, &b->box.lo, &b->box.hi); grow(&a->middles, &b->middles.lo, &b->middles.hi); }
static inline V3 three(const Lanes *l) { return v3(l->c[0], l->c[1], l->c[2]); }

typedef struct { Bounds of[BINS]; size_t n[BINS]; } Bins;
LIST(Bins, Binss);
LIST(Bounds, Boundss);
typedef struct { TreeBoxes boxes; Ids order; Flags bin; } Build;
/// Grown by one of them, whose fourth numbers are the next one's: `three` leaves them out.
static inline void grow_one(Bounds *a, const TreeBox *b) {
    const __m128 lo = _mm_loadu_ps(b->lo), hi = _mm_loadu_ps(b->hi), mid = _mm_loadu_ps(b->mid);
    _mm_store_ps(a->box.lo.c, _mm_min_ps(lo, _mm_load_ps(a->box.lo.c)));
    _mm_store_ps(a->box.hi.c, _mm_max_ps(hi, _mm_load_ps(a->box.hi.c)));
    _mm_store_ps(a->middles.lo.c, _mm_min_ps(mid, _mm_load_ps(a->middles.lo.c)));
    _mm_store_ps(a->middles.hi.c, _mm_max_ps(mid, _mm_load_ps(a->middles.hi.c)));
}
/// A run of triangles in `order` to make a subtree of, and its bounds when the split above it told them.
typedef struct { size_t from, n, depth; bool known; Bounds bounds; } Run;

static Bounds bounds_of(const Build *b, size_t from, size_t to) {
    Bounds o = {NO_BOX, NO_BOX};
    for (size_t i = from; i < to; i++) grow_one(&o, &AT(b->boxes, AT(b->order, i)));
    return o;
}
/// Puts each triangle's bin down, for the split after to read in order. A bin that stays empty has no box: only its count is told.
static void fill(Build *w, size_t from, size_t to, int axis, float least_, float scale, Bins *o) {
    // Lists of its own: a byte written may be anything, so what lies in memory would be read again after each.
    Build own = *w, *b = &own;
    if (from > to || to > b->order.n || to > b->bin.n) give_up("a part of a tree outside it");
    for (int k = 0; k < BINS; k++) o->n[k] = 0;
    for (size_t i = from; i < to; i++) {
        uint32_t t = b->order.p[i];
        const TreeBox *c = &AT(b->boxes, t);
        float x = (c->mid[axis] - least_) * scale;
        int k = x >= (float)(BINS - 1) ? BINS - 1 : x > 0.f ? (int)x : 0;
        b->bin.p[i] = (uint8_t)k;
        Bounds *of = &o->of[k];
        if (!o->n[k]++) *of = (Bounds){NO_BOX, NO_BOX};
        grow_one(of, c);
    }
}

// The top splits see every triangle: those passes are shared out in chunks whose boxes are joined after, in their order.
typedef struct { Build *b; size_t from; int axis; float least, scale; Boundss bounds; Binss bins; } Chunks;
static void chunk_bounds(void *of, size_t from, size_t to) { Chunks *w = of; AT(w->bounds, from / CHUNK) = bounds_of(w->b, w->from + from, w->from + to); }
static void chunk_bins(void *of, size_t from, size_t to) { Chunks *w = of; fill(w->b, w->from + from, w->from + to, w->axis, w->least, w->scale, &AT(w->bins, from / CHUNK)); }

/// The node over a run, and where to split it, with `order` parted there. False: it is a leaf.
static bool split(Build *b, const Run *r, unsigned threads, BvhNode *node, Run *left, Run *right) {
    bool shared = threads > 1 && r->n > 2 * CHUNK;
    Mem own;
    Chunks w = {.b = b, .from = r->from};
    if (shared) mem_open(&own);
    Bounds all = r->bounds;
    if (!r->known && shared) {
        SIZED(&own, w.bounds, (r->n - 1) / CHUNK + 1);
        share(r->n, CHUNK, threads, chunk_bounds, &w);
        all = (Bounds){NO_BOX, NO_BOX};
        for (size_t i = 0; i < w.bounds.n; i++) join(&all, &w.bounds.p[i]);
    } else if (!r->known) all = bounds_of(b, r->from, r->from + r->n);
    *node = (BvhNode){three(&all.box.lo), three(&all.box.hi), (uint32_t)r->from, (uint32_t)r->n, 0};
    // As deep as it may go a node stays a leaf, so a ray's stack never runs out.
    if (r->n <= LEAF || r->depth >= DEEPEST) { if (shared) mem_close(&own); return false; }
    V3 low = three(&all.middles.lo), ext = sub(three(&all.middles.hi), low);
    int axis = ext.c[0] >= ext.c[1] && ext.c[0] >= ext.c[2] ? 0 : ext.c[1] >= ext.c[2] ? 1 : 2;
    size_t mid = r->n / 2;
    left->from = r->from; left->n = mid;
    right->from = r->from + mid; right->n = r->n - mid;
    left->depth = right->depth = r->depth + 1;
    left->known = right->known = false;
    if (ext.c[axis] > 1e-12f) {
        Bins bins;
        float scale = (float)BINS / ext.c[axis];
        if (shared) {
            w.axis = axis; w.least = low.c[axis]; w.scale = scale;
            SIZED(&own, w.bins, (r->n - 1) / CHUNK + 1);
            share(r->n, CHUNK, threads, chunk_bins, &w);
            bins = w.bins.p[0];
            for (size_t i = 1; i < w.bins.n; i++) for (int k = 0; k < BINS; k++) if (w.bins.p[i].n[k]) { if (!bins.n[k]) bins.of[k] = (Bounds){NO_BOX, NO_BOX}; join(&bins.of[k], &w.bins.p[i].of[k]); bins.n[k] += w.bins.p[i].n[k]; }
        } else fill(b, r->from, r->from + r->n, axis, low.c[axis], scale, &bins);
        // An empty bin adds nothing to either side: its box would be all of space.
        float best = FLT_MAX, areas[BINS];
        size_t counts[BINS], n = 0;
        int at = BINS / 2;
        Bx acc = NO_BOX;
        for (int k = 0; k < BINS; k++) {
            if (bins.n[k]) { grow(&acc, &bins.of[k].box.lo, &bins.of[k].box.hi); n += bins.n[k]; areas[k] = box_area(three(&acc.lo), three(&acc.hi)); }
            else areas[k] = k ? areas[k - 1] : 0.f;
            counts[k] = n;
        }
        acc = NO_BOX; n = 0;
        for (int k = BINS - 1; k > 0; k--) {
            // Before an empty bin costs what behind it does, and the first found is kept.
            if (!bins.n[k]) continue;
            grow(&acc, &bins.of[k].box.lo, &bins.of[k].box.hi);
            n += bins.n[k];
            float cost = areas[k - 1] * (float)counts[k - 1] + box_area(three(&acc.lo), three(&acc.hi)) * (float)n;
            if (counts[k - 1] && cost < best) { best = cost; at = k; }
        }
        size_t i = 0;
        if (r->from + r->n > b->order.n || b->bin.n != b->order.n) give_up("a part of a tree outside it");
        uint32_t *order = b->order.p + r->from;
        const uint8_t *bin = b->bin.p + r->from;
        // Changed over without a branch: which side one is on cannot be guessed.
        for (size_t j = 0; j < r->n; j++) {
            bool low_ = bin[j] < at;
            uint32_t x = order[i], y = order[j];
            order[j] = low_ ? x : y;
            order[i] = low_ ? y : x;
            i += low_;
        }
        if (i > 0 && i < r->n) {
            left->n = i; right->from = r->from + i; right->n = r->n - i;
            left->known = right->known = true;
            left->bounds = right->bounds = (Bounds){NO_BOX, NO_BOX};
            for (int k = 0; k < BINS; k++) if (bins.n[k]) join(k < at ? &left->bounds : &right->bounds, &bins.of[k]);
        }
    }
    if (shared) mem_close(&own);
    return true;
}

/// A whole subtree on this thread, its root first, then all of the left, then the right; children told by places in `out`.
static uint32_t grow_tree(Mem *mem, Build *b, const Run *r, BvhNodes *out) {
    uint32_t at = (uint32_t)out->n;
    BvhNode node;
    Run left, right;
    bool inner = split(b, r, 1, &node, &left, &right);
    PUSH(mem, *out, node);
    if (inner) {
        grow_tree(mem, b, &left, out);
        uint32_t second = grow_tree(mem, b, &right, out);
        BvhNode *n = &AT(*out, at);
        n->first = at + 1; n->count = 0; n->right = second;
    }
    return at;
}

/// The top of the tree while it is made: split level by level, until each part is small enough for one thread.
typedef struct { Run run, left, right; BvhNode node; bool inner; size_t kid, size, at; BvhNodes made; } Twig;
LIST(Twig, Twigs);
typedef struct { Mem *own; Build *b; Twigs twigs; Ids now; BvhNodes *out; } Top;

static void do_twig(void *of, size_t from, size_t to) {
    Top *w = of;
    for (size_t i = from; i < to; i++) {
        Twig *t = &AT(w->twigs, AT(w->now, i));
        if (t->run.n > ALONE) { t->inner = split(w->b, &t->run, 1, &t->node, &t->left, &t->right); continue; }
        SIZED(w->own, t->made, 2 * t->run.n / LEAF + 1);
        t->made.n = 0;
        grow_tree(w->own, w->b, &t->run, &t->made);
    }
}
static void lay_twig(void *of, size_t from, size_t to) {
    Top *w = of;
    for (size_t i = from; i < to; i++) {
        const Twig *t = &AT(w->twigs, i);
        uint32_t by = (uint32_t)t->at;
        if (!t->made.n) {
            BvhNode n = t->node;
            if (t->inner) { n.count = 0; n.first = by + 1; n.right = (uint32_t)AT(w->twigs, t->kid + 1).at; }
            AT(*w->out, t->at) = n;
        }
        for (size_t k = 0; k < t->made.n; k++) {
            BvhNode n = t->made.p[k];
            if (!n.count) { n.first += by; n.right += by; }
            AT(*w->out, t->at + k) = n;
        }
        mem_drop(w->own, t->made.p);
    }
}

BvhNodes tree_over(Mem *mem, Mem *its, TreeBoxes *boxes, Ids *order, unsigned threads) {
    size_t n = boxes->n;
    if (n >= WHICH_LEAF) give_up("more triangles than a tree can hold");
    BvhNodes out = {0};
    SIZED(mem, *order, n);
    for (size_t i = 0; i < n; i++) order->p[i] = (uint32_t)i;
    if (!n) { PUSH(mem, out, (BvhNode){0}); return out; }
    Mem own;
    mem_open(&own);
    Build b = {.boxes = *boxes, .order = *order};
    SIZED(&own, b.bin, n);
    if (threads < 2 || n <= ALONE) {
        Run all = {.n = n};
        SIZED(mem, out, 2 * n / LEAF + 1);
        out.n = 0;
        grow_tree(mem, &b, &all, &out);
        mem_close(&own);
        LET_GO(its, *boxes);
        return out;
    }
    Top w = {.own = &own, .b = &b, .out = &out};
    PUSH(&own, w.twigs, (Twig){.run = {.n = n}});
    for (size_t from = 0; from < w.twigs.n;) {
        size_t to = w.twigs.n;
        w.now.n = 0;
        // While they are few and large the passes over each are shared out, then each goes to a thread of its own.
        bool few = (to - from) * 2 < threads;
        for (size_t i = from; i < to; i++) {
            Twig *t = &AT(w.twigs, i);
            if (few && t->run.n > 2 * CHUNK) t->inner = split(&b, &t->run, threads, &t->node, &t->left, &t->right); else PUSH(&own, w.now, (uint32_t)i);
        }
        share(w.now.n, 1, threads, do_twig, &w);
        for (size_t i = from; i < to; i++) {
            Twig t = AT(w.twigs, i);
            if (!t.inner) continue;
            AT(w.twigs, i).kid = w.twigs.n;
            PUSH(&own, w.twigs, (Twig){.run = t.left});
            PUSH(&own, w.twigs, (Twig){.run = t.right});
        }
        from = to;
    }
    LET_GO(its, *boxes);
    LET_GO(&own, b.bin);
    // Children come after their parents: sizes from the last, places from the first.
    for (size_t i = w.twigs.n; i--;) { Twig *t = &AT(w.twigs, i); t->size = t->inner ? 1 + AT(w.twigs, t->kid).size + AT(w.twigs, t->kid + 1).size : t->made.n ? t->made.n : 1; }
    for (size_t i = 0; i < w.twigs.n; i++) {
        Twig t = AT(w.twigs, i);
        if (!t.inner) continue;
        AT(w.twigs, t.kid).at = t.at + 1;
        AT(w.twigs, t.kid + 1).at = t.at + 1 + AT(w.twigs, t.kid).size;
    }
    SIZED(mem, out, AT(w.twigs, 0).size);
    share(w.twigs.n, 1, threads, lay_twig, &w);
    mem_close(&own);
    return out;
}

typedef struct { const TriPlaces *tris; TreeBoxes boxes; } Boxing;
static void box_tris(void *of, size_t from, size_t to) {
    Boxing *w = of;
    for (size_t i = from; i < to; i++) {
        const Tri3 own = tri_place(w->tris, i), *t = &own;
        TreeBox x;
        for (int k = 0; k < 3; k++) {
            x.lo[k] = leastf(leastf(t->p[0].c[k], t->p[1].c[k]), t->p[2].c[k]);
            x.hi[k] = mostf(mostf(t->p[0].c[k], t->p[1].c[k]), t->p[2].c[k]);
            x.mid[k] = (t->p[0].c[k] + t->p[1].c[k] + t->p[2].c[k]) / 3.f;
        }
        AT(w->boxes, i) = x;
    }
}

Bvh bvh_new(Mem *mem, Tri3s tris, unsigned threads) {
    Tri3s own = {0};
    SIZED(mem, own, tris.n);
    copy(own.p, tris.p, tris.n * sizeof *tris.p);
    return bvh_on(mem, own, threads);
}
BvhNodes tree_places(Mem *mem, const TriPlaces *tris, Ids *order, unsigned threads) {
    Mem own;
    mem_open(&own);
    Boxing w = {.tris = tris};
    tree_boxes(&own, &w.boxes, tris->n);
    share(tris->n, CHUNK, threads, box_tris, &w);
    const BvhNodes nodes = tree_over(mem, &own, &w.boxes, order, threads);
    mem_close(&own);
    return nodes;
}
Bvh bvh_on(Mem *mem, Tri3s tris, unsigned threads) {
    const TriPlaces at = tri_places(tris);
    Bvh b = {.tris = tris};
    b.nodes = tree_places(mem, &at, &b.order, threads);
    return b;
}

void bvh_moved(Bvh *b, Tri3s to) {
    if (to.n != b->tris.n) give_up("a tree moved to other triangles than it is of");
    if (!to.n) return;
    copy(b->tris.p, to.p, to.n * sizeof *to.p);
    for (size_t i = b->nodes.n; i--;) {
        BvhNode *n = &AT(b->nodes, i);
        if (n->count) {
            n->lo = v3(FLT_MAX, FLT_MAX, FLT_MAX); n->hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
            for (uint32_t k = n->first; k < n->first + n->count; k++) {
                const Tri3 *t = &AT(b->tris, AT(b->order, k));
                for (int c = 0; c < 3; c++) { n->lo = lower(n->lo, t->p[c]); n->hi = upper(n->hi, t->p[c]); }
            }
        } else {
            const BvhNode *l = &AT(b->nodes, n->first), *r = &AT(b->nodes, n->right);
            n->lo = lower(l->lo, r->lo); n->hi = upper(l->hi, r->hi);
        }
    }
}

Box3 bvh_box(const Bvh *b) { BvhNode n = AT(b->nodes, 0); return (Box3){n.lo, n.hi}; }
size_t bvh_bytes(const Bvh *b) { return b->nodes.n * sizeof(BvhNode) + b->order.n * 4 + b->tris.n * 36; }

// ---- asking
/// A ray as the boxes are asked with it. `plain`: no lane of it can make a NaN of a box's side, so all go at once.
typedef struct { V3 o, per; __m128 from, by; bool plain; } Ray;
static inline __m128 lanes3(V3 a) { return _mm_setr_ps(a.c[0], a.c[1], a.c[2], 0.f); }
static inline Ray ray_of(V3 o, V3 d) {
    Ray r = {.o = o, .per = v3(turned(d.c[0], 1e-30f, 1e30f), turned(d.c[1], 1e-30f, 1e30f), turned(d.c[2], 1e-30f, 1e30f)), .plain = true};
    for (int k = 0; k < 3; k++) r.plain &= isfinite(o.c[k]) && r.per.c[k] != 0.f;
    r.from = lanes3(o); r.by = lanes3(r.per);
    return r;
}
#define MISSED FLT_MAX
#define ENDLESS 0x1.fffffcp127f                              // the number before it
/// How far along a ray it comes into a node's box, MISSED where it does not.
static inline float slab(const BvhNode *n, const Ray *r) {
    float in = 0.f, out = FLT_MAX;
    if (r->plain) {
        // The fourth lane is what lies behind each corner in the node, and is not looked at.
        __m128 a = _mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(&n->lo.c[0]), r->from), r->by), b = _mm_mul_ps(_mm_sub_ps(lanes3(n->hi), r->from), r->by);
        __m128 near = _mm_min_ps(a, b), far = _mm_max_ps(a, b);
        near = _mm_max_ss(_mm_max_ss(near, _mm_shuffle_ps(near, near, 1)), _mm_max_ss(_mm_movehl_ps(near, near), _mm_setzero_ps()));
        far = _mm_min_ss(_mm_min_ss(far, _mm_shuffle_ps(far, far, 1)), _mm_min_ss(_mm_movehl_ps(far, far), _mm_set_ss(FLT_MAX)));
        in = _mm_cvtss_f32(near); out = _mm_cvtss_f32(far);
    } else for (int k = 0; k < 3; k++) {
        float a = (n->lo.c[k] - r->o.c[k]) * r->per.c[k], b = (n->hi.c[k] - r->o.c[k]) * r->per.c[k];
        in = mostf(in, leastf(a, b));
        out = leastf(out, mostf(a, b));
    }
    return in <= out ? in : MISSED;
}
/// Moeller and Trumbore's, from both sides; below 0 where it is missed.
static inline float tri_ray(const Tri3 *t, V3 o, V3 d) {
    V3 e = sub(t->p[1], t->p[0]), f = sub(t->p[2], t->p[0]), p = cross(d, f);
    float det = dot(e, p);
    if (fabsf(det) < 1e-14f) return -1.f;
    float inv = 1.f / det;
    V3 s = sub(o, t->p[0]);
    float u = dot(s, p) * inv;
    if (!(u >= 0.f && u <= 1.f)) return -1.f;
    V3 q = cross(s, e);
    float v = dot(d, q) * inv;
    if (v < 0.f || u + v > 1.f) return -1.f;
    float h = dot(f, q) * inv;
    return h > 0.f ? h : -1.f;
}

/// A node still to look at, and how near it is.
typedef struct { uint32_t node; float at; } Look;

/// Down the tree, the nearer half first, for the nearest triangle past `past` or (`any`) for whichever comes first.
static inline __attribute__((always_inline)) bool down(const Bvh *b, V3 o, V3 d, float past, float far, bool any, Hit *out) {
    if (!b->tris.n) return false;
    // A box that is missed is at MISSED, which is past every end but none at all: a ray without an end went through the whole tree.
    if (far >= MISSED) far = ENDLESS;
    Ray r = ray_of(o, d);
    bool met = false;
    Look stack[64];
    stack[0] = (Look){0, slab(&AT(b->nodes, 0), &r)};
    size_t n = 1;
    while (n) {
        Look l = SPOT(stack, --n);
        if (l.at > far) continue;
        const BvhNode *x = &AT(b->nodes, l.node);
        if (x->count) {
            for (uint32_t k = x->first; k < x->first + x->count; k++) {
                uint32_t t = AT(b->order, k);
                float h = tri_ray(&AT(b->tris, t), o, d);
                if (!(h > past && h < far)) continue;
                if (any) return true;
                far = h; *out = (Hit){h, t}; met = true;
            }
            continue;
        }
        Look p = {x->first, slab(&AT(b->nodes, x->first), &r)}, q = {x->right, slab(&AT(b->nodes, x->right), &r)};
        bool left = p.at <= q.at;
        Look second = left ? q : p, first = left ? p : q;
        if (second.at <= far) { SPOT(stack, n) = second; n++; }
        if (first.at <= far) { SPOT(stack, n) = first; n++; }
    }
    return met;
}
bool bvh_ray(const Bvh *b, V3 o, V3 d, float far, Hit *out) { return down(b, o, d, 0.f, far, false, out); }
bool bvh_meets(const Bvh *b, V3 o, V3 d, float far) { return down(b, o, d, 0.f, far, true, NULL); }
bool bvh_next(const Bvh *b, V3 o, V3 d, float past, float far, Hit *out) { return down(b, o, d, mostf(past, 0.f), far, false, out); }
bool bvh_between(const Bvh *b, V3 from, V3 to, Hit *out) { return bvh_ray(b, from, sub(to, from), 1.f, out); }

V3 nearest_on(V3 p, const Tri3 *t) {
    V3 a = t->p[0], b = t->p[1], c = t->p[2], ab = sub(b, a), ac = sub(c, a), ap = sub(p, a);
    float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0.f && d2 <= 0.f) return a;
    V3 bp = sub(p, b);
    float d3_ = dot(ab, bp), d4 = dot(ac, bp);
    if (d3_ >= 0.f && d4 <= d3_) return b;
    float vc = d1 * d4 - d3_ * d2;
    if (vc <= 0.f && d1 >= 0.f && d3_ <= 0.f) return add(a, mul(ab, d1 / (d1 - d3_)));
    V3 cp = sub(p, c);
    float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0.f && d5 <= d6) return c;
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.f && d2 >= 0.f && d6 <= 0.f) return add(a, mul(ac, d2 / (d2 - d6)));
    float va = d3_ * d6 - d5 * d4;
    if (va <= 0.f && d4 - d3_ >= 0.f && d5 - d6 >= 0.f) return add(b, mul(sub(c, b), (d4 - d3_) / ((d4 - d3_) + (d5 - d6))));
    float k = 1.f / (va + vb + vc);
    return add(a, add(mul(ab, vb * k), mul(ac, vc * k)));
}

/// How far a point is from a node's box, squared; a NaN is no way off, as the Rust's max has it.
static inline float gap2(const BvhNode *n, __m128 p) {
    __m128 g = _mm_max_ps(_mm_sub_ps(p, lanes3(n->hi)), _mm_max_ps(_mm_sub_ps(_mm_loadu_ps(&n->lo.c[0]), p), _mm_setzero_ps()));
    g = _mm_mul_ps(g, g);
    return _mm_cvtss_f32(_mm_add_ss(_mm_add_ss(g, _mm_shuffle_ps(g, g, 1)), _mm_movehl_ps(g, g)));
}

bool bvh_nearest(const Bvh *b, V3 p, float far, Near *out) {
    if (!b->tris.n) return false;
    Look stack[128];
    float far2 = far * far;
    // Of triangles just as near the one in the leftmost leaf is meant, and in it the last.
    uint32_t leaf = 0, place_ = 0;
    bool any = false;
    __m128 p4 = lanes3(p);
    stack[0] = (Look){0, gap2(&AT(b->nodes, 0), p4)};
    size_t n = 1;
    while (n) {
        n--;
        Look l = SPOT(stack, n);
        if (l.at > far2) continue;
        const BvhNode *x = &AT(b->nodes, l.node);
        if (x->count) {
            for (uint32_t k = x->first; k < x->first + x->count; k++) {
                uint32_t t = AT(b->order, k);
                V3 q = nearest_on(p, &AT(b->tris, t)), d = sub(q, p);
                float d2 = dot(d, d);
                if (!(d2 < far2 || (d2 == far2 && (!any || x->first < leaf || (x->first == leaf && k > place_))))) continue;
                far2 = d2; leaf = x->first; place_ = k; any = true;
                *out = (Near){sqrtf(d2), q, t};
            }
            continue;
        }
        Look a = {x->first, gap2(&AT(b->nodes, x->first), p4)}, c = {x->right, gap2(&AT(b->nodes, x->right), p4)};
        bool left = a.at <= c.at;
        Look second = left ? c : a, first = left ? a : c;
        if (second.at <= far2) { SPOT(stack, n) = second; n++; }
        if (first.at <= far2) { SPOT(stack, n) = first; n++; }
    }
    return any;
}

size_t tree_kids(const BvhNodes *nodes, uint32_t i, uint32_t out[4]) {
    BvhNode x = AT(*nodes, i);
    size_t n = 2;
    out[0] = x.first; out[1] = x.right;
    while (n < 4) {
        size_t open = 4;
        int32_t most_ = 0;
        for (size_t k = 0; k < n; k++) {
            const BvhNode *c = &AT(*nodes, out[k]);
            if (c->count) continue;
            int32_t area = rank(box_area(c->lo, c->hi));
            if (open == 4 || area >= most_) { open = k; most_ = area; }
        }
        if (open == 4) break;
        BvhNode c = AT(*nodes, out[open]);
        out[open] = out[n - 1];
        out[n - 1] = c.first;
        out[n++] = c.right;
    }
    return n;
}
