// The trees of four branches, for rays in bulk: `Wide`, `Boxes` and `Moving` of crates/relay-mesh (src/bvh.rs, src/bvh/).
#include <float.h>
#include <stddef.h>
#include <xmmintrin.h>
#include "mesh/bvh.h"

// As the Rust's stacks: a level puts by at most three more than it takes, and there are at most 61.
enum { LEAF = 4, STACK = 192, APART = 2 };
/// An empty lane's box: a point so far off that no ray comes to it before its limit.
static const float FAR = 1e30f;
/// How far outside a triangle still counts as on it, as a share of its edges.
static const float HAIR = 1e-6f;

typedef struct { uint32_t child; float at; } Way;       // a child, and how far along the ray it is come into

// ---- making it
static uint32_t new_node(Mem *mem, Node4s *nodes) {
    Node4 x;
    for (int k = 0; k < 3; k++) for (int l = 0; l < 4; l++) x.lo[k].c[l] = x.hi[k].c[l] = FAR;
    for (int l = 0; l < 4; l++) x.child[l] = NO_CHILD;
    PUSH(mem, *nodes, x);
    return (uint32_t)nodes->n - 1;
}
static void put_child(Node4s *nodes, uint32_t at, size_t lane, V3 lo, V3 hi, uint32_t child) {
    Node4 *x = &AT(*nodes, at);
    for (int k = 0; k < 3; k++) { SPOT(x->lo[k].c, lane) = lo.c[k]; SPOT(x->hi[k].c, lane) = hi.c[k]; }
    SPOT(x->child, lane) = child;
}

/// A leaf of these triangles; more than four (a tree as deep as it may go) are a node of leaves, each as large as `n`.
static uint32_t put_leaf(Mem *mem, Wide *w, const Bvh *b, uint32_t from, uint32_t many, const BvhNode *n) {
    if (many > LEAF) {
        uint32_t at = new_node(mem, &w->nodes), part = (many + 3) / 4;
        for (uint32_t k = 0; k * part < many; k++) {
            uint32_t rest = many - k * part, child = put_leaf(mem, w, b, from + k * part, rest < part ? rest : part, n);
            put_child(&w->nodes, at, k, n->lo, n->hi, child);
        }
        return at;
    }
    Leaf4 x;
    memset(&x, 0, sizeof x);
    for (uint32_t l = 0; l < many; l++) {
        uint32_t t = AT(b->order, from + l);
        const Tri3 *q = &AT(b->tris, t);
        V3 e = sub(q->p[1], q->p[0]), f = sub(q->p[2], q->p[0]);
        for (int k = 0; k < 3; k++) { SPOT(x.corner[k].c, l) = q->p[0].c[k]; SPOT(x.edges[0][k].c, l) = e.c[k]; SPOT(x.edges[1][k].c, l) = f.c[k]; }
        SPOT(x.ids, l) = t;
    }
    PUSH(mem, w->leaves, x);
    return LEAF_BIT | many << 28 | (uint32_t)(w->leaves.n - 1);
}

LIST(Wide, Wides);
/// Subtrees made side by side, each by itself, then joined in the order one thread would have come to them.
typedef struct { Mem *mem; const Bvh *b; Ids of; Wides made; size_t next; } Aside;

static uint32_t join(Mem *mem, Wide *w, const Wide *o) {
    uint32_t nodes = (uint32_t)w->nodes.n, leaves = (uint32_t)w->leaves.n;
    SIZED(mem, w->nodes, nodes + o->nodes.n);
    for (size_t i = 0; i < o->nodes.n; i++) {
        Node4 x = o->nodes.p[i];
        for (int l = 0; l < 4; l++) if (x.child[l] != NO_CHILD) x.child[l] += x.child[l] & LEAF_BIT ? leaves : nodes;
        AT(w->nodes, nodes + i) = x;
    }
    SIZED(mem, w->leaves, leaves + o->leaves.n);
    copy(w->leaves.p + leaves, o->leaves.p, o->leaves.n * sizeof *o->leaves.p);
    return nodes;
}

static uint32_t put_wide(Mem *mem, Wide *w, const Bvh *b, const uint32_t *kids, size_t n, size_t depth, Aside *apart) {
    uint32_t at = new_node(mem, &w->nodes);
    for (size_t lane = 0; lane < n; lane++) {
        const BvhNode *x = &AT(b->nodes, kids[lane]);
        uint32_t child;
        if (x->count) child = put_leaf(mem, w, b, x->first, x->count, x);
        else if (apart && depth + 1 == APART) child = join(mem, w, &AT(apart->made, apart->next++));
        else {
            uint32_t grand[4];
            size_t many = tree_kids(&b->nodes, kids[lane], grand);
            child = put_wide(mem, w, b, grand, many, depth + 1, apart);
        }
        put_child(&w->nodes, at, lane, x->lo, x->hi, child);
    }
    return at;
}

/// The inner nodes that will lie APART levels down, in the order they are come to.
static void find_apart(Aside *a, const uint32_t *kids, size_t n, size_t depth) {
    for (size_t k = 0; k < n; k++) {
        if (AT(a->b->nodes, kids[k]).count) continue;
        if (depth + 1 == APART) { PUSH(a->mem, a->of, kids[k]); continue; }
        uint32_t grand[4];
        size_t many = tree_kids(&a->b->nodes, kids[k], grand);
        find_apart(a, grand, many, depth + 1);
    }
}
static void make_apart(void *of, size_t from, size_t to) {
    Aside *a = of;
    for (size_t i = from; i < to; i++) {
        uint32_t kids[4];
        size_t n = tree_kids(&a->b->nodes, AT(a->of, i), kids);
        put_wide(a->mem, &AT(a->made, i), a->b, kids, n, 0, NULL);
    }
}

Wide bvh_wide(Mem *mem, const Bvh *b, unsigned threads) {
    Wide w = {0};
    if (!b->tris.n) return w;
    SIZED(mem, w.nodes, b->nodes.n / 2 + 1); w.nodes.n = 0;
    SIZED(mem, w.leaves, b->tris.n / 2 + 1); w.leaves.n = 0;
    uint32_t kids[4] = {0};
    size_t n = AT(b->nodes, 0).count ? 1 : tree_kids(&b->nodes, 0, kids);
    if (threads > 1 && b->tris.n > WIDE_PASS) {
        Mem own;
        mem_open(&own);
        Aside a = {.mem = &own, .b = b};
        find_apart(&a, kids, n, 0);
        SIZED(&own, a.made, a.of.n);
        share(a.of.n, 1, threads, make_apart, &a);
        put_wide(mem, &w, b, kids, n, 0, &a);
        mem_close(&own);
    } else put_wide(mem, &w, b, kids, n, 0, NULL);
    return w;
}
Wide bvh_wide_over(Mem *mem, Tri3s tris, unsigned threads) {
    Mem own;
    mem_open(&own);
    Bvh b = bvh_new(&own, tris, threads);
    Wide w = bvh_wide(mem, &b, threads);
    mem_close(&own);
    return w;
}

size_t wide_bytes(const Wide *w) { return w->nodes.n * sizeof(Node4) + w->leaves.n * sizeof(Leaf4); }

static Box3 box_of(const Node4 *x) {
    Box3 b = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
    for (int l = 0; l < 4; l++) {
        if (x->child[l] == NO_CHILD) continue;
        for (int k = 0; k < 3; k++) { b.lo.c[k] = leastf(b.lo.c[k], x->lo[k].c[l]); b.hi.c[k] = mostf(b.hi.c[k], x->hi[k].c[l]); }
    }
    return b;
}
bool wide_box(const Wide *w, Box3 *out) {
    if (!w->nodes.n) return false;
    *out = box_of(&w->nodes.p[0]);
    return true;
}

int wide_under(const Wide *w, uint32_t node, uint32_t out[4], Box3 box[4]) {
    if (node >= w->nodes.n) return -1;
    const Node4 *x = &w->nodes.p[node];
    int n = 0;
    for (int l = 0; l < 4; l++) {
        uint32_t c = x->child[l];
        if (c == NO_CHILD) continue;
        if (c & LEAF_BIT) return -1;
        out[n] = c;
        box[n++] = (Box3){v3(x->lo[0].c[l], x->lo[1].c[l], x->lo[2].c[l]), v3(x->hi[0].c[l], x->hi[1].c[l], x->hi[2].c[l])};
    }
    return n;
}

// ---- four at once
typedef __m128 F4;
#define ALL _mm_set1_ps
#define TIMES _mm_mul_ps
#define LESS _mm_sub_ps
#define PLUS _mm_add_ps
static inline F4 of(const Lanes *x) { return _mm_loadu_ps(x->c); }
static inline Lanes lanes(F4 x) { Lanes o; _mm_storeu_ps(o.c, x); return o; }
typedef struct { F4 c[3]; } F43;
static inline F43 cross4(F43 a, F43 b) {
    return (F43){{LESS(TIMES(a.c[1], b.c[2]), TIMES(a.c[2], b.c[1])), LESS(TIMES(a.c[2], b.c[0]), TIMES(a.c[0], b.c[2])), LESS(TIMES(a.c[0], b.c[1]), TIMES(a.c[1], b.c[0]))}};
}
static inline F4 dot4(F43 a, F43 b) { return PLUS(PLUS(TIMES(a.c[0], b.c[0]), TIMES(a.c[1], b.c[1])), TIMES(a.c[2], b.c[2])); }

/// Moeller and Trumbore's on all four: what the way and each triangle span, how far along each one's plane is, and where on it.
typedef struct { F4 det, t, u, v; } Meet4;
static inline Meet4 meet(const Leaf4 *x, const F43 *o, const F43 *d) {
    const F43 dd = *d;
    F43 e, f, s;
    for (int k = 0; k < 3; k++) { e.c[k] = of(&x->edges[0][k]); f.c[k] = of(&x->edges[1][k]); s.c[k] = LESS(o->c[k], of(&x->corner[k])); }
    F43 p = cross4(dd, f), q = cross4(s, e);
    F4 det = dot4(e, p), inv = _mm_div_ps(ALL(1.f), det);
    return (Meet4){det, TIMES(dot4(f, q), inv), TIMES(dot4(s, p), inv), TIMES(dot4(dd, q), inv)};
}
#define BOTH _mm_and_ps

/// A ray as four boxes at once are asked with it. Which side of a box comes first is the same for all of them, and is found once: `near` and
/// `far` are where that side lies in a node.
typedef struct { F43 o, d, per, from; size_t near[3], far[3]; } Ray4;
static inline Ray4 ray4(V3 o, V3 d, float least_, float most_) {
    Ray4 r;
    for (int k = 0; k < 3; k++) {
        const float per = turned(d.c[k], least_, most_);
        const size_t lo = offsetof(Node4, lo) + (size_t)k * sizeof(Lanes), hi = offsetof(Node4, hi) + (size_t)k * sizeof(Lanes);
        r.o.c[k] = ALL(o.c[k]); r.d.c[k] = ALL(d.c[k]); r.per.c[k] = ALL(per); r.from.c[k] = ALL(o.c[k] * per);
        r.near[k] = per < 0.f ? hi : lo;
        r.far[k] = per < 0.f ? lo : hi;
    }
    return r;
}
static inline F4 side(const Node4 *x, size_t at) { F4 o; memcpy(&o, (const char *)x + at, sizeof o); return o; }

/// Which of a node's four boxes a ray comes into before its limit, how far on each is come into, and which of those lie past the limit after all.
typedef struct { F4 at; unsigned in, past; } Into;
static inline Into into(const Node4 *x, const Ray4 *r, float far) {
    const F4 end = ALL(far);
    F4 t0 = ALL(0.f), t1 = end;
    for (int k = 0; k < 3; k++) {
        t0 = _mm_max_ps(TIMES(LESS(side(x, r->near[k]), r->o.c[k]), r->per.c[k]), t0);
        t1 = _mm_min_ps(TIMES(LESS(side(x, r->far[k]), r->o.c[k]), r->per.c[k]), t1);
    }
    // A hair wide, so a ray along an edge two boxes share misses neither.
    return (Into){t0, (unsigned)_mm_movemask_ps(_mm_cmple_ps(t0, TIMES(t1, ALL(1.0000005f)))), (unsigned)_mm_movemask_ps(_mm_cmpgt_ps(t0, end))};
}
/// Those of them there are, the farthest first.
static inline size_t in_turn(const Node4 *x, const Into *i, Way out[4]) {
    const Lanes at = lanes(i->at);
    size_t n = 0;
    for (unsigned in = i->in; in; in &= in - 1) {
        int l = __builtin_ctz(in);
        if (x->child[l] == NO_CHILD) continue;
        size_t j = n++;
        for (; j && out[j - 1].at < at.c[l]; j--) out[j] = out[j - 1];
        out[j] = (Way){x->child[l], at.c[l]};
    }
    return n;
}

/// Down a tree of fours, whichever way its nodes and leaves are come by: as they lie, or made for one moment. `met` lowers the limit
/// by what it answers, and ends the walk with one below 0. All of it is made anew for each use, so the calls are none.
typedef const Node4 *(*NodeAt)(const void *tree, uint32_t i, Node4 *room);
typedef const Leaf4 *(*LeafAt)(const void *tree, uint32_t i, Leaf4 *room);
typedef float (*Told)(void *to, const Met *m);
/// Has what a child is looked at by brought near, while others are still at work: in a large tree half of a ray's time is waiting for memory.
typedef void (*Soon)(const void *tree, uint32_t child);
static inline __attribute__((always_inline)) void walk(const void *tree, NodeAt node, LeafAt leaf, Soon soon, uint32_t from, V3 o, V3 d, float far, Told met, void *to) {
    const Ray4 r = ray4(o, d, 1e-20f, 1e20f);
    UNMADE Way stack[STACK];
    stack[0] = (Way){from, 0.f};
    size_t sp = 1;
    while (sp) {
        const Way at = SPOT(stack, --sp);
        if (at.at > far) continue;
        for (uint32_t here = at.child;;) {
            UNMADE Node4 room;
            UNMADE Way hits[4];
            size_t n;
            const Node4 *x = node(tree, here, &room);
            const Into i = into(x, &r, far);
            if (!i.in) break;
            if (!(i.in & (i.in - 1))) {
                // One alone, as at two of three nodes: straight on to it, with nothing put by.
                const uint32_t child = x->child[__builtin_ctz(i.in)];
                if (i.in & i.past || child == NO_CHILD) break;
                if (!(child & LEAF_BIT)) { here = child; continue; }
                hits[0] = (Way){child, 0.f};
                n = 1;
            } else {
                n = in_turn(x, &i, hits);
                for (size_t h = 0; h < n; h++) soon(tree, hits[h].child);
            }
            // Leaves first, the nearest first, so the limit is lower before the rest is put by.
            for (size_t h = n; h--;) {
                if (!(hits[h].child & LEAF_BIT) || hits[h].at > far) continue;
                UNMADE Leaf4 own;
                const Leaf4 *y = leaf(tree, hits[h].child & WHICH_LEAF, &own);
                Meet4 m = meet(y, &r.o, &r.d);
                // A hair wide, so a ray at an edge two triangles share is not let through between them. An empty lane has no number here.
                F4 least_ = ALL(-HAIR);
                F4 on = BOTH(BOTH(_mm_cmpge_ps(m.u, least_), _mm_cmpge_ps(m.v, least_)), BOTH(_mm_cmple_ps(PLUS(m.u, m.v), ALL(1.f + HAIR)), BOTH(_mm_cmpgt_ps(m.t, ALL(0.f)), _mm_cmplt_ps(m.t, ALL(far)))));
                unsigned bits = (unsigned)_mm_movemask_ps(on);
                if (!bits) continue;
                Lanes t = lanes(m.t), u = lanes(m.u), v = lanes(m.v);
                for (; bits; bits &= bits - 1) {
                    int l = __builtin_ctz(bits);
                    if (!(t.c[l] < far)) continue;
                    Met one = {t.c[l], u.c[l], v.c[l], y->ids[l]};
                    far = leastf(far, met(to, &one));
                    if (far < 0.f) return;
                }
            }
            for (size_t h = 0; h < n; h++) if (!(hits[h].child & LEAF_BIT) && !(hits[h].at > far)) { SPOT(stack, sp) = hits[h]; sp++; }
            break;
        }
    }
}

typedef struct { Sees sees; void *of; Met *out; bool any; } First;
static inline float first_met(void *to, const Met *m) { First *f = to; if (!f->sees(f->of, m)) return FLT_MAX; *f->out = *m; f->any = true; return m->t; }
typedef struct { Sees lets; void *of; bool free; } Free;
static inline float passes_met(void *to, const Met *m) { Free *f = to; f->free = f->free & f->lets(f->of, m); return f->free ? FLT_MAX : -1.f; }

static inline const Node4 *wide_node(const void *tree, uint32_t i, Node4 *room) { (void)room; return &AT(((const Wide *)tree)->nodes, i); }
static inline const Leaf4 *wide_leaf(const void *tree, uint32_t i, Leaf4 *room) { (void)room; return &AT(((const Wide *)tree)->leaves, i); }

static inline void wide_soon(const void *tree, uint32_t child) {
    const Wide *w = tree;
    const char *at = child & LEAF_BIT ? (const char *)(w->leaves.p + (child & WHICH_LEAF)) : (const char *)(w->nodes.p + child);
    _mm_prefetch(at, _MM_HINT_T0);
    _mm_prefetch(at + 64, _MM_HINT_T0);
    if (child & LEAF_BIT) _mm_prefetch(at + 128, _MM_HINT_T0);
}

bool wide_first(const Wide *w, uint32_t under, V3 o, V3 d, float far, Sees sees, void *of, Met *out) {
    First f = {sees, of, out, false};
    if (w->leaves.n) walk(w, wide_node, wide_leaf, wide_soon, under, o, d, far, first_met, &f);
    return f.any;
}
/// A tree that is looked at only so many times: with none left every box of it is missed.
typedef struct { const Wide *w; size_t *left; } Counted;
static inline const Node4 *counted_node(const void *tree, uint32_t i, Node4 *room) {
    const Counted *c = tree;
    if (*c->left) { --*c->left; return &AT(c->w->nodes, i); }
    for (int k = 0; k < 3; k++) for (int l = 0; l < 4; l++) { room->lo[k].c[l] = INFINITY; room->hi[k].c[l] = -INFINITY; }
    for (int l = 0; l < 4; l++) room->child[l] = NO_CHILD;
    return room;
}
static inline const Leaf4 *counted_leaf(const void *tree, uint32_t i, Leaf4 *room) { return wide_leaf(((const Counted *)tree)->w, i, room); }
static inline void counted_soon(const void *tree, uint32_t child) { wide_soon(((const Counted *)tree)->w, child); }
bool wide_first_of(const Wide *w, V3 o, V3 d, float far, Sees sees, void *of, size_t *left, Met *out) {
    First f = {sees, of, out, false};
    const Counted c = {w, left};
    if (w->leaves.n) walk(&c, counted_node, counted_leaf, counted_soon, 0, o, d, far, first_met, &f);
    return f.any;
}
bool wide_passes(const Wide *w, uint32_t under, V3 o, V3 d, float far, Sees lets, void *of) {
    Free f = {lets, of, true};
    if (w->leaves.n) walk(w, wide_node, wide_leaf, wide_soon, under, o, d, far, passes_met, &f);
    return f.free;
}

bool wide_ray(const Wide *w, V3 o, V3 d, float far, Hit *out) {
    if (!w->leaves.n) return false;
    const Ray4 r = ray4(o, d, 1e-30f, 1e30f);
    bool any = false;
    UNMADE Way stack[STACK];
    stack[0] = (Way){0, 0.f};
    size_t sp = 1;
    while (sp) {
        const Way at = SPOT(stack, --sp);
        if (at.at > far) continue;
        for (uint32_t here = at.child;;) {
            const Node4 *x = &AT(w->nodes, here);
            F4 t0 = ALL(0.f), t1 = ALL(far);
            for (int k = 0; k < 3; k++) {
                t0 = _mm_max_ps(LESS(TIMES(side(x, r.near[k]), r.per.c[k]), r.from.c[k]), t0);
                t1 = _mm_min_ps(LESS(TIMES(side(x, r.far[k]), r.per.c[k]), r.from.c[k]), t1);
            }
            unsigned in = (unsigned)_mm_movemask_ps(_mm_cmple_ps(t0, t1));
            if (!in) break;
            UNMADE Way hits[4], inner[4];
            size_t n = 0, m = 0;
            if (!(in & (in - 1))) {
                // One alone: straight on to it, with nothing put by.
                const uint32_t child = x->child[__builtin_ctz(in)];
                if (child == NO_CHILD) break;
                if (!(child & LEAF_BIT)) { here = child; continue; }
                hits[n++] = (Way){child, 0.f};
            } else {
                // Those the ray comes into, the nearest first.
                const Lanes near = lanes(t0);
                for (; in; in &= in - 1) {
                    int l = __builtin_ctz(in);
                    if (x->child[l] == NO_CHILD) continue;
                    size_t j = n++;
                    for (; j && hits[j - 1].at > near.c[l]; j--) hits[j] = hits[j - 1];
                    hits[j] = (Way){x->child[l], near.c[l]};
                }
            }
            for (size_t h = 0; h < n && !(hits[h].at > far); h++) {
                if (!(hits[h].child & LEAF_BIT)) { inner[m++] = hits[h]; continue; }
                const Leaf4 *y = &AT(w->leaves, hits[h].child & WHICH_LEAF);
                Meet4 q = meet(y, &r.o, &r.d);
                F4 zero = ALL(0.f), size = _mm_andnot_ps(ALL(-0.f), q.det);
                F4 on = BOTH(BOTH(_mm_cmpge_ps(size, ALL(1e-14f)), BOTH(_mm_cmpge_ps(q.u, zero), _mm_cmpge_ps(q.v, zero))), BOTH(_mm_cmple_ps(PLUS(q.u, q.v), ALL(1.f)), BOTH(_mm_cmpgt_ps(q.t, zero), _mm_cmplt_ps(q.t, ALL(far)))));
                unsigned bits = (unsigned)_mm_movemask_ps(on);
                if (!bits) continue;
                Lanes t = lanes(q.t);
                for (; bits; bits &= bits - 1) { int l = __builtin_ctz(bits); if (t.c[l] < far) { far = t.c[l]; *out = (Hit){far, y->ids[l]}; any = true; } }
            }
            // The nearest of the rest is gone into at once, the others are put by.
            while (m > 1) { SPOT(stack, sp) = inner[--m]; sp++; }
            if (!m || inner[0].at > far) break;
            here = inner[0].child;
        }
    }
    return any;
}

bool wide_fan(Mem *mem, const Wide *w, V3 o, V3 up, const V3 *dirs, size_t n, float reach, size_t most_, Ids *near, float out[FAN]) {
    if (n > FAN) give_up("more rays than a fan has");
    for (int i = 0; i < FAN; i++) out[i] = FLT_MAX;
    if (!w->leaves.n) return true;
    near->n = 0;
    V3 r = v3(reach, reach, reach), lo = sub(o, r), hi = add(o, r);
    uint32_t stack[STACK] = {0};
    size_t sp = 1;
    while (sp) {
        const Node4 *x = &AT(w->nodes, SPOT(stack, --sp));
        for (int l = 0; l < 4; l++) {
            uint32_t c = x->child[l];
            if (c == NO_CHILD) continue;
            bool off = false;
            float above[3];
            for (int k = 0; k < 3; k++) {
                float a = x->lo[k].c[l], b = x->hi[k].c[l];
                off |= a > hi.c[k] || b < lo.c[k];
                above[k] = mostf(up.c[k] * (a - o.c[k]), up.c[k] * (b - o.c[k]));
            }
            if (off || !(above[0] + above[1] + above[2] > 0.f)) continue;
            if (!(c & LEAF_BIT)) { SPOT(stack, sp) = c; sp++; continue; }
            for (uint32_t k = 0; k < (c >> 28 & 7); k++) PUSH(mem, *near, (c & WHICH_LEAF) * 4 + k);
            if (near->n > most_) return false;
        }
    }
    // The rays lane by lane; one that is missing stays zero and never hits.
    float d[3][FAN] = {{0}};
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) SPOT(d[k], i) = dirs[i].c[k];
    for (size_t i = 0; i < near->n; i++) {
        const Leaf4 *x = &AT(w->leaves, near->p[i] / 4);
        uint32_t lane = near->p[i] % 4;
        V3 a, e, f;
        for (int k = 0; k < 3; k++) { a.c[k] = x->corner[k].c[lane]; e.c[k] = x->edges[0][k].c[lane]; f.c[k] = x->edges[1][k].c[lane]; }
        V3 s = sub(o, a);
        // All three corners on or below the plane: no ray comes to it.
        if (dot(s, up) >= 0.f && dot(sub(s, e), up) >= 0.f && dot(sub(s, f), up) >= 0.f) continue;
        V3 q = cross(s, e);
        float tq = dot(f, q);
        for (int l = 0; l < FAN; l++) {
            float p0 = d[1][l] * f.c[2] - d[2][l] * f.c[1], p1 = d[2][l] * f.c[0] - d[0][l] * f.c[2], p2 = d[0][l] * f.c[1] - d[1][l] * f.c[0];
            float det = e.c[0] * p0 + e.c[1] * p1 + e.c[2] * p2, inv = 1.f / det;
            float u = (s.c[0] * p0 + s.c[1] * p1 + s.c[2] * p2) * inv, v = (d[0][l] * q.c[0] + d[1][l] * q.c[1] + d[2][l] * q.c[2]) * inv, t = tq * inv;
            bool hit = (fabsf(det) >= 1e-14f) & (u >= 0.f) & (u <= 1.f) & (v >= 0.f) & (u + v <= 1.f) & (t > 0.f) & (t < reach);
            out[l] = hit && t < out[l] ? t : out[l];
        }
    }
    return true;
}

// ---- boxes
/// A node over these boxes themselves, each with its own size.
static uint32_t put_some(Mem *mem, Boxes *w, Box3s of_, Ids order, size_t from, size_t many) {
    uint32_t at = new_node(mem, &w->nodes);
    size_t part = (many + 3) / 4;
    for (size_t k = 0; k * part < many; k++) {
        size_t a = from + k * part, rest = many - k * part, n = rest < part ? rest : part;
        uint32_t child = n == 1 ? LEAF_BIT | AT(order, a) : put_some(mem, w, of_, order, a, n);
        Box3 all = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
        for (size_t i = a; i < a + n; i++) { Box3 b = AT(of_, AT(order, i)); all.lo = lower(all.lo, b.lo); all.hi = upper(all.hi, b.hi); }
        put_child(&w->nodes, at, k, all.lo, all.hi, child);
    }
    return at;
}
static uint32_t put_boxes(Mem *mem, Boxes *w, const BvhNodes *nodes, Box3s of_, Ids order, const uint32_t *kids, size_t n) {
    uint32_t at = new_node(mem, &w->nodes);
    for (size_t lane = 0; lane < n; lane++) {
        BvhNode x = AT(*nodes, kids[lane]);
        uint32_t child, grand[4];
        if (x.count == 1) child = LEAF_BIT | AT(order, x.first);
        else if (x.count) child = put_some(mem, w, of_, order, x.first, x.count);
        else { size_t many = tree_kids(nodes, kids[lane], grand); child = put_boxes(mem, w, nodes, of_, order, grand, many); }
        put_child(&w->nodes, at, lane, x.lo, x.hi, child);
    }
    return at;
}

Boxes boxes_new(Mem *mem, Box3s of_, unsigned threads) {
    Boxes w = {0};
    if (!of_.n) return w;
    Mem own;
    mem_open(&own);
    Bxs boxes = {0};
    Lanes4s middles = {0};
    Ids order = {0};
    SIZED(&own, boxes, of_.n);
    SIZED(&own, middles, of_.n);
    for (size_t i = 0; i < of_.n; i++) {
        Box3 b = of_.p[i];
        boxes.p[i] = (Bx){{{b.lo.c[0], b.lo.c[1], b.lo.c[2], 0.f}}, {{b.hi.c[0], b.hi.c[1], b.hi.c[2], 0.f}}};
        for (int k = 0; k < 3; k++) middles.p[i].c[k] = (b.lo.c[k] + b.hi.c[k]) * 0.5f;
    }
    BvhNodes nodes = tree_over(&own, boxes, middles, &order, threads);
    if (AT(nodes, 0).count) put_some(mem, &w, of_, order, 0, order.n);
    else { uint32_t kids[4]; size_t n = tree_kids(&nodes, 0, kids); put_boxes(mem, &w, &nodes, of_, order, kids, n); }
    mem_close(&own);
    return w;
}

void boxes_walk(const Boxes *b, V3 o, V3 d, float far, Reached met, void *to) {
    if (!b->nodes.n) return;
    const Ray4 r = ray4(o, d, 1e-20f, 1e20f);
    UNMADE Way stack[STACK];
    stack[0] = (Way){0, 0.f};
    size_t sp = 1;
    while (sp) {
        Way at = SPOT(stack, --sp);
        if (at.at > far) continue;
        if (at.child & LEAF_BIT) {
            far = leastf(far, met(to, at.child & ~LEAF_BIT, far));
            if (far < 0.f) return;
            continue;
        }
        // The farthest are put by first, so the nearest is looked at next.
        UNMADE Way hits[4];
        const Node4 *x = &AT(b->nodes, at.child);
        const Into i = into(x, &r, far);
        size_t n = in_turn(x, &i, hits);
        for (size_t h = 0; h < n; h++) { SPOT(stack, sp) = hits[h]; sp++; }
    }
}

// ---- triangles that go about
static inline float between(float a, float b, float t) { return a + (b - a) * t; }
static inline Lanes between4(const Lanes *a, const Lanes *b, float t) { F4 x = of(a); return lanes(PLUS(x, TIMES(LESS(of(b), x), ALL(t)))); }

typedef struct { Tri3s at; size_t count, many; const Wide *w; Ids full; Moving *out; } Going;
static void go_leaves(void *of_, size_t from, size_t to) {
    Going *g = of_;
    for (size_t i = from; i < to; i++) for (size_t k = 0; k < g->many; k++) {
        Corners4 *o = &AT(g->out->leaves, i * g->many + k);
        for (uint32_t l = 0; l < AT(g->full, i); l++) {
            const Tri3 *t = &AT(g->at, k * g->count + SPOT(AT(g->w->leaves, i).ids, l));
            for (int c = 0; c < 3; c++) for (int x = 0; x < 3; x++) SPOT(o->at[c][x].c, l) = t->p[c].c[x];
        }
    }
}

bool moving_new(Mem *mem, Tri3s at, size_t many, unsigned threads, Moving *out) {
    *out = (Moving){0};
    if (many < 2 || at.n % many) return false;
    size_t count = at.n / many;
    Mem own;
    mem_open(&own);
    Tri3s middle = {at.p ? at.p + many / 2 * count : NULL, count, count};
    Bvh b = bvh_new(&own, middle, threads);
    Wide w = bvh_wide(&own, &b, threads);
    Going g = {.at = at, .count = count, .many = many, .w = &w, .out = out};
    out->steps = many - 1;
    SIZED(mem, out->place, count);
    // How many triangles a leaf has stands with whoever leads to it.
    SIZED(&own, g.full, w.leaves.n);
    for (size_t i = 0; i < w.nodes.n; i++) for (int l = 0; l < 4; l++) { uint32_t c = w.nodes.p[i].child[l]; if (c != NO_CHILD && c & LEAF_BIT) AT(g.full, c & WHICH_LEAF) = c >> 28 & 7; }
    for (size_t i = 0; i < w.leaves.n; i++) for (uint32_t l = 0; l < AT(g.full, i); l++) AT(out->place, SPOT(w.leaves.p[i].ids, l)) = (uint32_t)i * 4 + l;
    SIZED(mem, out->leaves, w.leaves.n * many);
    share(w.leaves.n, 1024, threads, go_leaves, &g);
    SIZED(mem, out->boxes, w.nodes.n * many);
    for (size_t i = 0; i < out->boxes.n; i++) for (int x = 0; x < 3; x++) for (int l = 0; l < 4; l++) out->boxes.p[i].lo[x].c[l] = out->boxes.p[i].hi[x].c[l] = FAR;
    // Children come after their parents.
    for (size_t i = w.nodes.n; i--;) for (int l = 0; l < 4; l++) {
        uint32_t c = w.nodes.p[i].child[l];
        if (c == NO_CHILD) continue;
        for (size_t k = 0; k < many; k++) {
            Box3 b3 = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
            if (c & LEAF_BIT) {
                const Corners4 *q = &AT(out->leaves, (c & WHICH_LEAF) * many + k);
                for (int corner = 0; corner < 3; corner++) for (uint32_t lane = 0; lane < (c >> 28 & 7); lane++) {
                    V3 p = v3(SPOT(q->at[corner][0].c, lane), SPOT(q->at[corner][1].c, lane), SPOT(q->at[corner][2].c, lane));
                    b3.lo = lower(b3.lo, p); b3.hi = upper(b3.hi, p);
                }
            } else {
                const Four3 *q = &AT(out->boxes, c * many + k);
                for (int lane = 0; lane < 4; lane++) {
                    if (AT(w.nodes, c).child[lane] == NO_CHILD) continue;
                    b3.lo = lower(b3.lo, v3(q->lo[0].c[lane], q->lo[1].c[lane], q->lo[2].c[lane]));
                    b3.hi = upper(b3.hi, v3(q->hi[0].c[lane], q->hi[1].c[lane], q->hi[2].c[lane]));
                }
            }
            Four3 *o = &AT(out->boxes, i * many + k);
            for (int x = 0; x < 3; x++) { o->lo[x].c[l] = b3.lo.c[x]; o->hi[x].c[l] = b3.hi.c[x]; }
        }
    }
    SIZED(mem, out->child, w.nodes.n);
    for (size_t i = 0; i < w.nodes.n; i++) memcpy(out->child.p[i].v, w.nodes.p[i].child, sizeof out->child.p[i].v);
    SIZED(mem, out->ids, w.leaves.n);
    for (size_t i = 0; i < w.leaves.n; i++) memcpy(out->ids.p[i].v, w.leaves.p[i].ids, sizeof out->ids.p[i].v);
    mem_close(&own);
    return true;
}

/// The moment before `when` (0 the first, 1 the last), and how far on to the next it is.
static inline size_t moment(const Moving *m, float when, float *on) {
    float t = withinf(when, 0.f, 1.f) * (float)m->steps;
    size_t k = place((double)t);
    if (k > m->steps - 1) k = m->steps - 1;
    *on = t - (float)k;
    return k;
}

Tri3 moving_tri(const Moving *m, uint32_t tri, float when) {
    float t;
    size_t k = moment(m, when, &t), at = AT(m->place, tri), i = at / 4 * (m->steps + 1) + k, l = at % 4;
    const Corners4 *a = &AT(m->leaves, i), *b = &AT(m->leaves, i + 1);
    Tri3 o;
    for (int c = 0; c < 3; c++) for (int x = 0; x < 3; x++) o.p[c].c[x] = between(a->at[c][x].c[l], b->at[c][x].c[l], t);
    return o;
}

typedef struct { const Moving *m; size_t k; float t; } Moment;
static inline const Node4 *moving_node(const void *tree, uint32_t i, Node4 *room) {
    const Moment *w = tree;
    size_t at = i * (w->m->steps + 1) + w->k;
    const Four3 *a = &AT(w->m->boxes, at), *b = &AT(w->m->boxes, at + 1);
    for (int x = 0; x < 3; x++) { room->lo[x] = between4(&a->lo[x], &b->lo[x], w->t); room->hi[x] = between4(&a->hi[x], &b->hi[x], w->t); }
    memcpy(room->child, AT(w->m->child, i).v, sizeof room->child);
    return room;
}
static inline const Leaf4 *moving_leaf(const void *tree, uint32_t i, Leaf4 *room) {
    const Moment *w = tree;
    size_t at = i * (w->m->steps + 1) + w->k;
    const Corners4 *a = &AT(w->m->leaves, at), *b = &AT(w->m->leaves, at + 1);
    for (int x = 0; x < 3; x++) {
        room->corner[x] = between4(&a->at[0][x], &b->at[0][x], w->t);
        for (int e = 0; e < 2; e++) { Lanes q = between4(&a->at[e + 1][x], &b->at[e + 1][x], w->t); room->edges[e][x] = lanes(LESS(of(&q), of(&room->corner[x]))); }
    }
    memcpy(room->ids, AT(w->m->ids, i).v, sizeof room->ids);
    return room;
}

static inline void moving_soon(const void *tree, uint32_t child) { (void)tree; (void)child; }
bool moving_first(const Moving *m, V3 o, V3 d, float far, float when, Sees sees, void *of_, Met *out) {
    First f = {sees, of_, out, false};
    if (!m->leaves.n) return false;
    Moment w = {.m = m};
    w.k = moment(m, when, &w.t);
    walk(&w, moving_node, moving_leaf, moving_soon, 0, o, d, far, first_met, &f);
    return f.any;
}
bool moving_passes(const Moving *m, V3 o, V3 d, float far, float when, Sees lets, void *of_) {
    Free f = {lets, of_, true};
    if (!m->leaves.n) return true;
    Moment w = {.m = m};
    w.k = moment(m, when, &w.t);
    walk(&w, moving_node, moving_leaf, moving_soon, 0, o, d, far, passes_met, &f);
    return f.free;
}

bool moving_box(const Moving *m, Box3 *out) {
    if (!m->child.n) return false;
    Box3 b = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
    for (size_t k = 0; k <= m->steps; k++) for (int l = 0; l < 4; l++) {
        if (m->child.p[0].v[l] == NO_CHILD) continue;
        const Four3 *q = &AT(m->boxes, k);
        b.lo = lower(b.lo, v3(q->lo[0].c[l], q->lo[1].c[l], q->lo[2].c[l]));
        b.hi = upper(b.hi, v3(q->hi[0].c[l], q->hi[1].c[l], q->hi[2].c[l]));
    }
    *out = b;
    return true;
}
size_t moving_bytes(const Moving *m) { return m->child.n * 16 + m->boxes.n * sizeof(Four3) + m->leaves.n * sizeof(Corners4) + m->ids.n * 16 + m->place.n * 4; }
