#include "mesh/winding.h"
#include <float.h>
#include <xmmintrin.h>
#include "mesh/bvh.h"

enum { LEAF = 8, ALONE = 8192, DEEPEST = 50 };
static const float REACH = 2.5f;

static inline V3 middle(const Tri3 *t) { return mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f); }

// ---- the middle one of many, as the Rust's `select_nth_unstable_by` finds it (core of 1.100): in what order it leaves the rest is
// part of the answer, for sums of floats go by it. A pivot of three, or three of three; parted by a moving gap; after sixteen tries
// that did not get there, the median of medians.
static inline int32_t key(const Tri3 *t, int axis) { return rank((t->p[0].c[axis] + t->p[1].c[axis] + t->p[2].c[axis]) * (1.f / 3.f)); }
typedef struct { Tri3s v; int axis; } Row;
#define KEY(i) key(&AT(r.v, i), r.axis)
#define LESS(i, j) (KEY(i) < KEY(j))
static Row cut(Row r, size_t from, size_t to) {
    if (from > to || to > r.v.n) give_up("a part of a list that is not in it");
    return (Row){{r.v.p + from, to - from, to - from}, r.axis};
}
static void swap(Row r, size_t i, size_t j) { Tri3 t = AT(r.v, i); AT(r.v, i) = AT(r.v, j); AT(r.v, j) = t; }

static void insert(Row r) {
    for (size_t i = 1; i < r.v.n; i++) {
        Tri3 x = AT(r.v, i);
        int32_t k = key(&x, r.axis);
        size_t j = i;
        for (; j && k < KEY(j - 1); j--) AT(r.v, j) = AT(r.v, j - 1);
        AT(r.v, j) = x;
    }
}
/// Those below the pivot to the front (or, `same`, those no higher), and the pivot behind them: where it is then.
static size_t part(Row r, size_t pivot, bool same) {
    swap(r, 0, pivot);
    int32_t p = KEY(0);
    size_t n = r.v.n - 1, low = 0;
    if (n) {
        Tri3 *v = &AT(r.v, 1), held = v[0];
        size_t gap = 0;
        for (size_t right = 1; right <= n; right++) {
            const Tri3 *x = right < n ? &v[right] : &held;
            int32_t k = key(x, r.axis);
            bool lower_ = same ? k <= p : k < p;
            Tri3 now = *x;
            v[gap] = v[low];
            v[low] = now;
            gap = right;
            low += lower_;
        }
    }
    swap(r, 0, low);
    return low;
}
static size_t median3(Row r, size_t a, size_t b, size_t c) {
    bool x = LESS(a, b), y = LESS(a, c);
    if (x != y) return a;
    return LESS(b, c) != x ? c : b;
}
static size_t median3s(Row r, size_t a, size_t b, size_t c, size_t n) {
    if (n * 8 >= 64) {
        size_t e = n / 8;
        a = median3s(r, a, a + e * 4, a + e * 7, e);
        b = median3s(r, b, b + e * 4, b + e * 7, e);
        c = median3s(r, c, c + e * 4, c + e * 7, e);
    }
    return median3(r, a, b, c);
}
static size_t middle_place(Row r, size_t a, size_t b, size_t c) {
    if (LESS(c, a)) { size_t t = a; a = c; c = t; }
    if (LESS(c, b)) return c;
    if (LESS(b, a)) return a;
    return b;
}
static void ninther(Row r, size_t a, size_t b, size_t c, size_t d, size_t e, size_t f, size_t g, size_t h, size_t i) {
    b = middle_place(r, a, b, c);
    h = middle_place(r, g, h, i);
    if (LESS(h, b)) { size_t t = b; b = h; h = t; }
    if (LESS(f, d)) { size_t t = d; d = f; f = t; }
    if (LESS(e, d)) {
    } else if (LESS(f, e)) d = f;
    else {
        if (LESS(e, b)) swap(r, e, b); else if (LESS(h, e)) swap(r, e, h);
        return;
    }
    if (LESS(d, b)) d = b; else if (LESS(h, d)) d = h;
    swap(r, d, e);
}
static void to_end(Row r, bool last) {
    size_t at = 0;
    for (size_t i = 1; i < r.v.n; i++) if (last ? LESS(at, i) : LESS(i, at)) at = i;
    swap(r, at, last ? r.v.n - 1 : 0);
}
static void by_medians(Row r, size_t k) {
    for (;;) {
        size_t n = r.v.n;
        if (n <= 16) { insert(r); return; }
        if (k == n - 1 || k == 0) { to_end(r, k != 0); return; }
        size_t frac = n <= 1024 ? n / 12 : n <= 128 * 1024 ? n / 64 : n / 1024, pivot = frac / 2, lo = n / 2 - pivot, hi = frac + lo, gap = (n - 9 * frac) / 4;
        size_t a = lo - 4 * frac - gap, b = hi + gap;
        for (size_t i = lo; i < hi; i++) { ninther(r, a, i - frac, b, a + 1, i, b + 1, a + 2, i + frac, b + 2); a += 3; b += 3; }
        by_medians(cut(r, lo, lo + frac), pivot);
        size_t p = part(r, lo + pivot, false);
        if (p == k) return;
        if (p > k) r = cut(r, 0, p); else { r = cut(r, p + 1, n); k -= p + 1; }
    }
}
void tris_select(Tri3s t, int axis, size_t k) {
    Row r = {t, axis};
    if (k >= r.v.n) give_up("the place asked for is not in the list");
    if (k == r.v.n - 1 || k == 0) { to_end(r, k != 0); return; }
    bool above = false;
    int32_t was = 0;
    for (int tries = 16;; tries--) {
        size_t n = r.v.n;
        if (n <= 16) { insert(r); return; }
        if (!tries) { by_medians(r, k); return; }
        size_t e = n / 8, pivot = median3s(r, 0, e * 4, e * 7, n < 64 ? 0 : e);
        // As low as the one before it, it is the lowest there is: all that are the same go together.
        if (above && !(was < KEY(pivot))) {
            size_t mid = part(r, pivot, true) + 1;
            if (mid > k) return;
            r = cut(r, mid, n); k -= mid;
            above = false;
            continue;
        }
        size_t mid = part(r, pivot, false);
        if (mid == k) return;
        if (mid < k) { above = true; was = KEY(mid); r = cut(r, mid + 1, n); k -= mid + 1; } else r = cut(r, 0, mid);
    }
}

// ---- building
typedef __m128 F4;
static inline F4 four(V3 a) { return _mm_setr_ps(a.c[0], a.c[1], a.c[2], 0.f); }
static inline V3 three(F4 a) { float o[4]; _mm_storeu_ps(o, a); return v3(o[0], o[1], o[2]); }
#define TURN(a, x, y, z) _mm_shuffle_ps(a, a, _MM_SHUFFLE(3, z, y, x))
/// A triangle's middle, and its normal as long as it is large, the three axes at once.
static inline void of_tri(const Tri3 *t, F4 p[3], F4 *middle_, F4 *way) {
    for (int k = 0; k < 3; k++) p[k] = four(t->p[k]);
    *middle_ = _mm_mul_ps(_mm_add_ps(_mm_add_ps(p[0], p[1]), p[2]), _mm_set1_ps(1.f / 3.f));
    F4 a = _mm_sub_ps(p[1], p[0]), b = _mm_sub_ps(p[2], p[0]);
    F4 c = _mm_sub_ps(_mm_mul_ps(TURN(a, 1, 2, 0), TURN(b, 2, 0, 1)), _mm_mul_ps(TURN(a, 2, 0, 1), TURN(b, 1, 2, 0)));
    *way = _mm_mul_ps(c, _mm_set1_ps(0.5f));
}
static inline float size2(F4 d) { d = _mm_mul_ps(d, d); return _mm_cvtss_f32(_mm_add_ss(_mm_add_ss(d, _mm_shuffle_ps(d, d, 1)), _mm_movehl_ps(d, d))); }

static WindNode cluster(const Tri3 *t, size_t n) {
    double at[3] = {0., 0., 0.}, all = 0.;
    F4 p[3], c, way;
    for (size_t i = 0; i < n; i++) {
        // A hair more than nothing, so that a cluster of slivers has a middle too.
        of_tri(&t[i], p, &c, &way);
        double a = (double)sqrtf(size2(way)) + 1e-20;
        V3 m = three(c);
        for (int k = 0; k < 3; k++) at[k] += (double)m.c[k] * a;
        all += a;
    }
    WindNode o = {.at = v3((float)(at[0] / all), (float)(at[1] / all), (float)(at[2] / all))};
    F4 at4 = four(o.at), sum = _mm_setzero_ps(), turn[3] = {sum, sum, sum};
    float reach2 = 0.f;
    for (size_t i = 0; i < n; i++) {
        of_tri(&t[i], p, &c, &way);
        c = _mm_sub_ps(c, at4);
        sum = _mm_add_ps(sum, way);
        turn[0] = _mm_add_ps(turn[0], _mm_mul_ps(way, _mm_shuffle_ps(c, c, 0x00)));
        turn[1] = _mm_add_ps(turn[1], _mm_mul_ps(way, _mm_shuffle_ps(c, c, 0x55)));
        turn[2] = _mm_add_ps(turn[2], _mm_mul_ps(way, _mm_shuffle_ps(c, c, 0xaa)));
        for (int k = 0; k < 3; k++) reach2 = mostf(reach2, size2(_mm_sub_ps(p[k], at4)));
    }
    o.way = three(sum);
    for (int k = 0; k < 3; k++) o.turn[k] = three(turn[k]);
    o.far2 = reach2 * REACH * REACH;
    return o;
}
/// Sorted into two halves along the axis their middles spread most on.
static size_t halve(Tri3s t) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < t.n; i++) { V3 c = middle(&t.p[i]); lo = lower(lo, c); hi = upper(hi, c); }
    V3 d = sub(hi, lo);
    int axis = d.c[0] >= d.c[1] && d.c[0] >= d.c[2] ? 0 : d.c[1] >= d.c[2] ? 1 : 2;
    tris_select(t, axis, t.n / 2);
    return t.n / 2;
}
static Tri3s piece(Tri3s t, size_t from, size_t to) { Row r = cut((Row){t, 0}, from, to); return r.v; }

static uint32_t grow_tree(Mem *mem, Tri3s all, size_t from, size_t to, size_t depth, WindNodes *out) {
    Tri3s t = piece(all, from, to);
    WindNode n = cluster(t.p, t.n);
    uint32_t at = (uint32_t)out->n;
    // Halves of the count, so fifty levels hold any mesh and a stack of 64 never runs out.
    bool leaf = t.n <= LEAF || depth >= DEEPEST;
    if (leaf) { n.first = (uint32_t)from; n.count = (uint32_t)t.n; }
    PUSH(mem, *out, n);
    if (leaf) return at;
    size_t mid = from + halve(t);
    grow_tree(mem, all, from, mid, depth + 1, out);
    uint32_t right = grow_tree(mem, all, mid, to, depth + 1, out);
    AT(*out, at).first = right;
    return at;
}

typedef struct { size_t from, to, depth, kid, size, at; bool inner; WindNode node; WindNodes made; } Twig;
LIST(Twig, Twigs);
typedef struct { Mem *own; Tri3s tris; Twigs twigs; size_t base; } Top;
static void do_twig(void *of, size_t from, size_t to) {
    Top *w = of;
    for (size_t i = from; i < to; i++) {
        Twig *t = &AT(w->twigs, w->base + i);
        if (t->to - t->from > ALONE) { Tri3s p = piece(w->tris, t->from, t->to); t->node = cluster(p.p, p.n); halve(p); t->inner = true; continue; }
        SIZED(w->own, t->made, (t->to - t->from) / (LEAF / 2) + 1);
        t->made.n = 0;
        grow_tree(w->own, w->tris, t->from, t->to, t->depth, &t->made);
    }
}

Winding winding_new(Mem *mem, Tri3s tris, unsigned threads) {
    Winding o = {0};
    if (tris.n >= UINT32_MAX / 2) give_up("more triangles than a tree can hold");
    SIZED(mem, o.tris, tris.n);
    o.tris.n = 0;
    for (size_t i = 0; i < tris.n; i++) {
        bool sound = true;
        for (int k = 0; k < 9; k++) sound &= isfinite(tris.p[i].p[k / 3].c[k % 3]) != 0;
        if (sound) PUSH(mem, o.tris, tris.p[i]);
    }
    if (!o.tris.n) return o;
    Mem own;
    mem_open(&own);
    Top w = {.own = &own, .tris = o.tris};
    PUSH(&own, w.twigs, (Twig){.to = o.tris.n});
    while (w.base < w.twigs.n) {
        size_t to = w.twigs.n;
        share(to - w.base, 1, threads, do_twig, &w);
        for (size_t i = w.base; i < to; i++) {
            Twig t = AT(w.twigs, i);
            if (!t.inner) continue;
            size_t mid = t.from + (t.to - t.from) / 2;
            AT(w.twigs, i).kid = w.twigs.n;
            PUSH(&own, w.twigs, (Twig){.from = t.from, .to = mid, .depth = t.depth + 1});
            PUSH(&own, w.twigs, (Twig){.from = mid, .to = t.to, .depth = t.depth + 1});
        }
        w.base = to;
    }
    for (size_t i = w.twigs.n; i--;) { Twig *t = &AT(w.twigs, i); t->size = t->inner ? 1 + AT(w.twigs, t->kid).size + AT(w.twigs, t->kid + 1).size : t->made.n; }
    SIZED(mem, o.nodes, AT(w.twigs, 0).size);
    for (size_t i = 0; i < w.twigs.n; i++) {
        Twig t = AT(w.twigs, i);
        if (t.inner) {
            size_t right = t.at + 1 + AT(w.twigs, t.kid).size;
            AT(w.twigs, t.kid).at = t.at + 1;
            AT(w.twigs, t.kid + 1).at = right;
            t.node.first = (uint32_t)right;
            AT(o.nodes, t.at) = t.node;
        }
        for (size_t k = 0; k < t.made.n; k++) { WindNode n = t.made.p[k]; if (!n.count) n.first += (uint32_t)t.at; AT(o.nodes, t.at + k) = n; }
    }
    mem_close(&own);
    return o;
}

Winding winding_of(Mem *mem, const Mesh *m, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mesh cut_;
    const Mesh *of = m;
    if (m->corners.n != faces_of(m) * 3) { cut_ = mesh_triangulate(&own, m); of = &cut_; }
    Winding o = winding_new(mem, mesh_tri3s(&own, of->at, of->corners), threads);
    mem_close(&own);
    return o;
}

// ---- asking
/// Half of how much of the sky a triangle fills from `p` (Van Oosterom and Strackee), 0 on its plane.
static float half_angle(const Tri3 *t, V3 p) {
    V3 a = sub(t->p[0], p), b = sub(t->p[1], p), c = sub(t->p[2], p);
    float la = len(a), lb = len(b), lc = len(c), up = dot(a, cross(b, c));
    if (fabsf(up) <= 1e-7f * la * lb * lc) return 0.f;
    return atan2f(up, la * lb * lc + dot(a, b) * lc + dot(b, c) * la + dot(c, a) * lb);
}

float winding_at(const Winding *w, V3 p) {
    float sum = 0.f;
    uint32_t stack[64] = {0};
    size_t sp = w->nodes.n ? 1 : 0;
    while (sp) {
        uint32_t i = SPOT(stack, --sp);
        const WindNode *n = &AT(w->nodes, i);
        V3 r = sub(n->at, p);
        float d2 = dot(r, r);
        if (d2 > n->far2) {
            float k = 1.f / (d2 * sqrtf(d2));
            float along = r.c[0] * dot(n->turn[0], r) + r.c[1] * dot(n->turn[1], r) + r.c[2] * dot(n->turn[2], r);
            sum += k * (dot(n->way, r) + n->turn[0].c[0] + n->turn[1].c[1] + n->turn[2].c[2] - 3.f * along / d2);
        } else if (n->count) {
            float own = -0.f;
            for (uint32_t t = n->first; t < n->first + n->count; t++) own += 2.f * half_angle(&AT(w->tris, t), p);
            sum += own;
        } else {
            SPOT(stack, sp) = n->first;
            SPOT(stack, sp + 1) = i + 1;
            sp += 2;
        }
    }
    return sum / (4.f * 3.14159265358979323846f);
}
