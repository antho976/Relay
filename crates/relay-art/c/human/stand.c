#include <float.h>
#include <stddef.h>
#include "human/four.h"
#include "human/flesh.h"
#include "tex/eight.h"
#include "other/blake3/blake3.h"

/// Steps across a block: where the skin is plain, and on a hand or a foot.
static const uint32_t STEPS[2] = {6, 15};
enum { LEAF = 4 };

// ---- the middle one of many, as the Rust's `select_nth_unstable_by` finds it (core of 1.100): the same as mesh/winding.c's, over
// numbers with a place each. In what order it leaves the rest is part of the answer: of two triangles as near, the first met is told.
typedef struct { int32_t key; uint32_t v; } Row;
LIST(Row, Rows);
#define LESS(i, j) (AT(r, i).key < AT(r, j).key)
static Rows cut(Rows r, size_t from, size_t to) {
    if (from > to || to > r.n) give_up("a part of a list that is not in it");
    return (Rows){r.p + from, to - from, to - from};
}
static void swap(Rows r, size_t i, size_t j) { Row t = AT(r, i); AT(r, i) = AT(r, j); AT(r, j) = t; }
static void insert(Rows r) {
    for (size_t i = 1; i < r.n; i++) {
        Row x = AT(r, i);
        size_t j = i;
        for (; j && x.key < AT(r, j - 1).key; j--) AT(r, j) = AT(r, j - 1);
        AT(r, j) = x;
    }
}
static size_t part(Rows r, size_t pivot, bool same) {
    swap(r, 0, pivot);
    int32_t p = AT(r, 0).key;
    size_t n = r.n - 1, low = 0;
    if (n) {
        Row held = AT(r, 1);
        size_t gap = 0;
        for (size_t right = 1; right <= n; right++) {
            Row now = right < n ? AT(r, 1 + right) : held;
            AT(r, 1 + gap) = AT(r, 1 + low);
            AT(r, 1 + low) = now;
            gap = right;
            low += same ? now.key <= p : now.key < p;
        }
    }
    swap(r, 0, low);
    return low;
}
static size_t median3(Rows r, size_t a, size_t b, size_t c) {
    bool x = LESS(a, b), y = LESS(a, c);
    if (x != y) return a;
    return LESS(b, c) != x ? c : b;
}
static size_t median3s(Rows r, size_t a, size_t b, size_t c, size_t n) {
    if (n * 8 >= 64) {
        size_t e = n / 8;
        a = median3s(r, a, a + e * 4, a + e * 7, e);
        b = median3s(r, b, b + e * 4, b + e * 7, e);
        c = median3s(r, c, c + e * 4, c + e * 7, e);
    }
    return median3(r, a, b, c);
}
static size_t middle_place(Rows r, size_t a, size_t b, size_t c) {
    if (LESS(c, a)) { size_t t = a; a = c; c = t; }
    if (LESS(c, b)) return c;
    if (LESS(b, a)) return a;
    return b;
}
static void ninther(Rows r, size_t a, size_t b, size_t c, size_t d, size_t e, size_t f, size_t g, size_t h, size_t i) {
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
static void to_end(Rows r, bool last) {
    size_t at = 0;
    for (size_t i = 1; i < r.n; i++) if (last ? LESS(at, i) : LESS(i, at)) at = i;
    swap(r, at, last ? r.n - 1 : 0);
}
static void by_medians(Rows r, size_t k) {
    for (;;) {
        size_t n = r.n;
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
static void select_at(Rows r, size_t k) {
    if (k >= r.n) give_up("the place asked for is not in the list");
    if (k == r.n - 1 || k == 0) { to_end(r, k != 0); return; }
    bool above = false;
    int32_t was = 0;
    for (int tries = 16;; tries--) {
        size_t n = r.n;
        if (n <= 16) { insert(r); return; }
        if (!tries) { by_medians(r, k); return; }
        size_t e = n / 8, pivot = median3s(r, 0, e * 4, e * 7, n < 64 ? 0 : e);
        if (above && !(was < AT(r, pivot).key)) {
            size_t mid = part(r, pivot, true) + 1;
            if (mid > k) return;
            r = cut(r, mid, n);
            k -= mid;
            above = false;
            continue;
        }
        size_t mid = part(r, pivot, false);
        if (mid == k) return;
        if (mid < k) { above = true; was = AT(r, mid).key; r = cut(r, mid + 1, n); k -= mid + 1; } else r = cut(r, 0, mid);
    }
}

// ---- the triangles, in boxes in boxes
typedef struct { Mem *m; V3s at; Tris tris; V3s mid; Rows rows; StandBoxes boxes; } Making;
static void split(Making *w, size_t from, size_t to) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX), a = lo, b = hi;
    for (size_t i = from; i < to; i++) {
        uint32_t t = AT(w->rows, i).v;
        for (int k = 0; k < 3; k++) { V3 p = AT(w->at, AT(w->tris, t).v[k]); lo = lower(lo, p); hi = upper(hi, p); }
        a = lower(a, AT(w->mid, t));
        b = upper(b, AT(w->mid, t));
    }
    size_t here = w->boxes.n;
    PUSH(w->m, w->boxes, (StandBox){lo, hi, (uint32_t)from, (uint32_t)(to - from)});
    if (to - from <= LEAF) return;
    int k = 0;
    for (int x = 1; x < 3; x++) if (rank(b.c[x] - a.c[x]) >= rank(b.c[k] - a.c[k])) k = x;
    size_t half = (to - from) / 2;
    for (size_t i = from; i < to; i++) AT(w->rows, i).key = rank(AT(w->mid, AT(w->rows, i).v).c[k]);
    select_at(cut(w->rows, from, to), half);
    split(w, from, from + half);
    AT(w->boxes, here).at = (uint32_t)w->boxes.n;
    AT(w->boxes, here).many = 0;
    split(w, from + half, to);
}
static StandTree tree_new(Mem *m, V3s at, Tris tris, Flags fine) {
    Making w = {.m = m, .at = at, .tris = tris};
    for (size_t i = 0; i < tris.n; i++) {
        const Tri *t = &AT(tris, i);
        PUSH(m, w.mid, mul(add(AT(at, t->v[0]), add(AT(at, t->v[1]), AT(at, t->v[2]))), 1.f / 3.f));
        PUSH(m, w.rows, (Row){0, (uint32_t)i});
    }
    split(&w, 0, tris.n);
    StandTree o = {.boxes = w.boxes};
    for (size_t i = 0; i < tris.n; i++) {
        uint32_t t = AT(w.rows, i).v;
        const uint32_t *v = AT(tris, t).v;
        PUSH(m, o.tri, (Tri3){{AT(at, v[0]), AT(at, v[1]), AT(at, v[2])}});
        PUSH(m, o.id, t);
        PUSH(m, o.fine, fine.n && (AT(fine, v[0]) || AT(fine, v[1]) || AT(fine, v[2])));
    }
    for (size_t i = 0; i < o.boxes.n; i++) {
        const StandBox *b = &AT(o.boxes, i);
        PUSH(m, o.leaf, (uint32_t)o.fours.n);
        if (!b->many) continue;
        StandFour q;
        for (uint32_t j = 0; j < 4; j++) {
            // What there is too little of is its first once more, and not looked at.
            const V3 *t = AT(o.tri, b->at + (j < b->many ? j : 0)).p;
            V3 ab = sub(t[1], t[0]), ac = sub(t[2], t[0]);
            for (int k = 0; k < 3; k++) { q.a[k][j] = t[0].c[k]; q.b[k][j] = t[1].c[k]; q.c[k][j] = t[2].c[k]; q.ab[k][j] = ab.c[k]; q.ac[k][j] = ac.c[k]; }
        }
        PUSH(m, o.fours, q);
    }
    return o;
}

static inline float off_at(V3 ap, V3 ab, V3 ac, float v, float w) { V3 d = sub(ap, add(mul(ab, v), mul(ac, w))); return dot(d, d); }
/// How far a point is from a triangle, squared.
static float near_tri(V3 p, const Tri3 *t) {
    V3 ab = sub(t->p[1], t->p[0]), ac = sub(t->p[2], t->p[0]), ap = sub(p, t->p[0]);
    float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0.f && d2 <= 0.f) return off_at(ap, ab, ac, 0.f, 0.f);
    V3 bp = sub(p, t->p[1]);
    float d3_ = dot(ab, bp), d4 = dot(ac, bp);
    if (d3_ >= 0.f && d4 <= d3_) return off_at(ap, ab, ac, 1.f, 0.f);
    float vc = d1 * d4 - d3_ * d2;
    if (vc <= 0.f && d1 >= 0.f && d3_ <= 0.f) return off_at(ap, ab, ac, d1 / (d1 - d3_), 0.f);
    V3 cp = sub(p, t->p[2]);
    float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0.f && d5 <= d6) return off_at(ap, ab, ac, 0.f, 1.f);
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.f && d2 >= 0.f && d6 <= 0.f) return off_at(ap, ab, ac, 0.f, d2 / (d2 - d6));
    float va = d3_ * d6 - d5 * d4;
    if (va <= 0.f && d4 - d3_ >= 0.f && d5 - d6 >= 0.f) {
        float w = (d4 - d3_) / ((d4 - d3_) + (d5 - d6));
        return off_at(ap, ab, ac, 1.f - w, w);
    }
    float k = va + vb + vc;
    return k <= 0.f ? off_at(ap, ab, ac, 0.f, 0.f) : off_at(ap, ab, ac, vb / k, vc / k);
}
_Static_assert(LEAF == 4, "a box at the bottom has four triangles at most");
/// `near_tri` of four at once, by the same sums: every way out of it is worked out as what it divides by what, the first that holds is taken.
static F4 near_four(V3 p, const StandFour *t) {
    const F4 none = all4(0.f), one = all4(1.f);
    F4 ab[3], ac[3], ap[3], bp[3], cp[3];
    for (int k = 0; k < 3; k++) { F4 x = all4(p.c[k]); ab[k] = four(t->ab[k]); ac[k] = four(t->ac[k]); ap[k] = x - four(t->a[k]); bp[k] = x - four(t->b[k]); cp[k] = x - four(t->c[k]); }
    F4 d1 = dot4(ab, ap), d2 = dot4(ac, ap), d3_ = dot4(ab, bp), d4 = dot4(ac, bp), d5 = dot4(ab, cp), d6 = dot4(ac, cp);
    F4 vc = d1 * d4 - d3_ * d2, vb = d5 * d2 - d1 * d6, va = d3_ * d6 - d5 * d4, k = va + vb + vc;
    I4 flat = k <= none, edge = (va <= none) & (d4 - d3_ >= none) & (d5 - d6 >= none), is;
    F4 v = which(flat, none, vb), vd = which(flat, one, k), w = which(flat, none, vc), wd = vd;
    w = which(edge, d4 - d3_, w); wd = which(edge, (d4 - d3_) + (d5 - d6), wd);
#define TAKE(when, v1, v2, w1, w2) is = when; v = which(is, v1, v); vd = which(is, v2, vd); w = which(is, w1, w); wd = which(is, w2, wd); edge &= ~is
    TAKE((vb <= none) & (d2 >= none) & (d6 <= none), none, one, d2, d2 - d6);
    TAKE((d6 >= none) & (d5 <= d6), none, one, one, one);
    TAKE((vc <= none) & (d1 >= none) & (d3_ <= none), d1, d1 - d3_, none, one);
    TAKE((d3_ >= none) & (d4 <= d3_), one, one, none, one);
    TAKE((d1 <= none) & (d2 <= none), none, one, none, one);
#undef TAKE
    v = v / vd;
    w = w / wd;
    v = which(edge, one - w, v);
    F4 d[3];
    for (int i = 0; i < 3; i++) d[i] = ap[i] - (ab[i] * v + ac[i] * w);
    return dot4(d, d);
}
/// How far a point is from a box, squared.
static inline float off_box(const StandBox *b, F4 p) {
    const I4 three = {-1, -1, -1, 0};
    F4 lo, hi;
    _Static_assert(offsetof(StandBox, hi) == 12 && sizeof(StandBox) == 32, "four numbers are read from each corner");
    memcpy(&lo, b, sizeof lo);
    memcpy(&hi, (const char *)b + offsetof(StandBox, hi), sizeof hi);
    lo = (F4)((I4)lo & three) - p;
    hi = p - (F4)((I4)hi & three);
    F4 x = which(lo > hi, lo, hi);
    x = (F4)((I4)x & (x > all4(0.f)));
    x = x * x;
    return x[0] + x[1] + x[2];
}
typedef struct { size_t tri; float d; } Best;
/// The nearest triangle and how far it is, squared, looked for from one that is known to be near.
static Best tree_nearest(const StandTree *t, V3 p, size_t from) {
    Best best = {from, near_tri(p, &AT(t->tri, from))};
    const F4 at = {p.c[0], p.c[1], p.c[2], 0.f};
    struct { uint32_t i; float d; } stack[48];
    size_t n = 1;
    stack[0].i = 0;
    stack[0].d = 0.f;
    while (n) {
        n--;
        uint32_t i = stack[n].i;
        if (stack[n].d >= best.d) continue;
        const StandBox *b = &AT(t->boxes, i);
        if (b->many) {
            F4 d = near_four(p, &AT(t->fours, AT(t->leaf, i)));
            for (uint32_t k = 0; k < b->many; k++) if (d[k] < best.d) best = (Best){b->at + k, d[k]};
            continue;
        }
        uint32_t l = i + 1, r = b->at;
        float dl = off_box(&AT(t->boxes, l), at), dr = off_box(&AT(t->boxes, r), at);
        bool left = dl < dr;
        SPOT(stack, n).i = left ? r : l; SPOT(stack, n).d = left ? dr : dl; n++;
        SPOT(stack, n).i = left ? l : r; SPOT(stack, n).d = left ? dl : dr; n++;
    }
    return best;
}
// ---- eight places at once: how far each is, and no more
static inline __attribute__((always_inline)) void dot8(const F8 a[3], const F8 b[3], F8 *o) { *o = a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
/// `near_four` the other way round: eight places and one triangle, by the same sums.
static inline __attribute__((always_inline)) void near_eight(const P8 *p, const StandFour *t, int j, F8 *out) {
    const F8 none = ALL8(0.f), one = ALL8(1.f);
    F8 ab[3], ac[3], ap[3], bp[3], cp[3], d1, d2, d3_, d4, d5, d6;
    for (int k = 0; k < 3; k++) { ab[k] = ALL8(t->ab[k][j]); ac[k] = ALL8(t->ac[k][j]); ap[k] = p->c[k] - ALL8(t->a[k][j]); bp[k] = p->c[k] - ALL8(t->b[k][j]); cp[k] = p->c[k] - ALL8(t->c[k][j]); }
    dot8(ab, ap, &d1); dot8(ac, ap, &d2); dot8(ab, bp, &d3_); dot8(ac, bp, &d4); dot8(ab, cp, &d5); dot8(ac, cp, &d6);
    F8 vc = d1 * d4 - d3_ * d2, vb = d5 * d2 - d1 * d6, va = d3_ * d6 - d5 * d4, k = va + vb + vc;
    I8 flat = k <= none, edge = (va <= none) & (d4 - d3_ >= none) & (d5 - d6 >= none), is;
    F8 v = PICK(flat, none, vb), vd = PICK(flat, one, k), w = PICK(flat, none, vc), wd = vd;
    w = PICK(edge, d4 - d3_, w); wd = PICK(edge, (d4 - d3_) + (d5 - d6), wd);
#define TAKE(when, v1, v2, w1, w2) is = when; v = PICK(is, v1, v); vd = PICK(is, v2, vd); w = PICK(is, w1, w); wd = PICK(is, w2, wd); edge &= ~is
    TAKE((vb <= none) & (d2 >= none) & (d6 <= none), none, one, d2, d2 - d6);
    TAKE((d6 >= none) & (d5 <= d6), none, one, one, one);
    TAKE((vc <= none) & (d1 >= none) & (d3_ <= none), d1, d1 - d3_, none, one);
    TAKE((d3_ >= none) & (d4 <= d3_), one, one, none, one);
    TAKE((d1 <= none) & (d2 <= none), none, one, none, one);
#undef TAKE
    v = v / vd;
    w = w / wd;
    v = PICK(edge, one - w, v);
    F8 d[3];
    for (int i = 0; i < 3; i++) d[i] = ap[i] - (ab[i] * v + ac[i] * w);
    dot8(d, d, out);
}
/// A box round each triangle of a four.
typedef struct { float lo[3][4], hi[3][4]; } FourBox;
LIST(FourBox, FourBoxes);
/// How far eight places are from a box, squared, and a little less: no triangle in it is nearer by the sums above, however they round.
#define OFF_EIGHT(LO, HI, p, out) do { \
    F8 sum_ = ALL8(0.f); \
    for (int k = 0; k < 3; k++) { F8 lo_ = ALL8(LO) - (p)->c[k], hi_ = (p)->c[k] - ALL8(HI), x_ = PICK(lo_ > hi_, lo_, hi_); x_ = (F8)((I8)x_ & (x_ > ALL8(0.f))); sum_ += x_ * x_; } \
    out = sum_ * 0.9999f; } while (0)
static inline __attribute__((always_inline)) float sum8(const F8 *v) { F4 a[2]; memcpy(a, v, sizeof a); a[0] += a[1]; return a[0][0] + a[0][1] + a[0][2] + a[0][3]; }
static inline __attribute__((always_inline)) bool any8(const I8 *is) { int64_t w[4]; memcpy(w, is, sizeof w); return (w[0] | w[1] | w[2] | w[3]) != 0; }
/// The squared way to the nearest triangle from each of eight places near one another. `from`: a four that is known to be near, and the one that was nearest last.
static inline __attribute__((always_inline)) void flesh_eight_body(const StandTree *t, const FourBoxes *each, const P8 *p, uint32_t *from, F8 *out) {
    F8 best = ALL8(FLT_MAX), d;
    struct { F8 d; uint32_t i; } stack[48];
    size_t n = 1;
    const StandFour *f = &AT(t->fours, *from);
    for (int j = 0; j < 4; j++) { near_eight(p, f, j, &d); best = PICK(d < best, d, best); }
    stack[0].i = 0;
    stack[0].d = ALL8(0.f);
    while (n) {
        n--;
        uint32_t i = stack[n].i;
        I8 is = stack[n].d < best;
        if (!any8(&is)) continue;
        const StandBox *b = &AT(t->boxes, i);
        if (b->many) {
            const uint32_t at = AT(t->leaf, i);
            const FourBox *e = &AT(*each, at);
            if (at == *from) continue;
            f = &AT(t->fours, at);
            float was = best[0];
            for (uint32_t j = 0; j < b->many; j++) {
                OFF_EIGHT(e->lo[k][j], e->hi[k][j], p, d);
                is = d < best;
                if (!any8(&is)) continue;
                near_eight(p, f, (int)j, &d);
                best = PICK(d < best, d, best);
            }
            if (best[0] < was) *from = at;
            continue;
        }
        uint32_t l = i + 1, r = b->at;
        const StandBox *bl = &AT(t->boxes, l), *br = &AT(t->boxes, r);
        F8 dl, dr;
        OFF_EIGHT(bl->lo.c[k], bl->hi.c[k], p, dl);
        OFF_EIGHT(br->lo.c[k], br->hi.c[k], p, dr);
        I8 il = dl < best, ir = dr < best;
        bool on_l = any8(&il), on_r = any8(&ir);
        if (on_l && on_r && sum8(&dl) < sum8(&dr)) { SPOT(stack, n).i = r; SPOT(stack, n).d = dr; n++; on_r = false; }
        if (on_l) { SPOT(stack, n).i = l; SPOT(stack, n).d = dl; n++; }
        if (on_r) { SPOT(stack, n).i = r; SPOT(stack, n).d = dr; n++; }
    }
    *out = best;
}
TWICE(flesh_eight, (const StandTree *t, const FourBoxes *each, const P8 *p, uint32_t *from, F8 *out), (t, each, p, from, out))
typedef struct { float z; int32_t goes; } Pass;
LIST(Pass, Passes);
static inline double side(float x, float y, V3 a, V3 b) { return (double)(b.c[0] - a.c[0]) * (double)(y - a.c[1]) - (double)(b.c[1] - a.c[1]) * (double)(x - a.c[0]); }
/// Where a line straight up goes through the skin: how high, and whether it goes in (1) or out (-1) there.
static void through(Mem *m, const StandTree *tree, float x, float y, Passes *out) {
    out->n = 0;
    uint32_t stack[48];
    size_t n = 1;
    stack[0] = 0;
    while (n) {
        uint32_t i = stack[--n];
        const StandBox *b = &AT(tree->boxes, i);
        if (x < b->lo.c[0] || x > b->hi.c[0] || y < b->lo.c[1] || y > b->hi.c[1]) continue;
        if (!b->many) { SPOT(stack, n) = i + 1; n++; SPOT(stack, n) = b->at; n++; continue; }
        for (uint32_t k = b->at; k < b->at + b->many; k++) {
            const V3 *t = AT(tree->tri, k).p;
            double w[3] = {side(x, y, t[1], t[2]), side(x, y, t[2], t[0]), side(x, y, t[0], t[1])}, sum = w[0] + w[1] + w[2], z = -0.;
            if (sum == 0. || !((w[0] >= 0. && w[1] >= 0. && w[2] >= 0.) || (w[0] <= 0. && w[1] <= 0. && w[2] <= 0.))) continue;
            // One on an edge is counted for one of its two triangles: the lines are laid beside round numbers, so it is rare.
            for (int c = 0; c < 3; c++) z += (double)t[c].c[2] * w[c] / sum;
            Pass is = {(float)z, sum < 0. ? 1 : -1};
            PUSH(m, *out, is);
            for (size_t j = out->n - 1; j && rank(is.z) < rank(AT(*out, j - 1).z); j--) { AT(*out, j) = AT(*out, j - 1); AT(*out, j - 1) = is; }
        }
    }
}

LIST(Best, Bests);
/// `near`: by triangle, which of the tree's fours it is in.
typedef struct { Mem *m; SkinStand *s; const StandTree *tree; Bests corner; Ids near; FourBoxes each; } Fill;
/// A column of places one over another: how far each is, less than 0 inside.
static void column(const Fill *w, float x, float y, float z0, float step, float shift, size_t many, size_t *last, Passes *hits, Best *out, size_t stride) {
    float b = w->s->block;
    x = fabsf(x);
    through(w->m, w->tree, mostf(x, 0.f) + b * 1.7e-4f, y + b * 1.3e-4f, hits);
    for (size_t k = 0; k < many; k++) {
        float z = z0 + ((float)k - shift) * step;
        Best t = tree_nearest(w->tree, v3(x, y, z), *last);
        *last = t.tri;
        int32_t in = 0;
        for (size_t h = 0; h < hits->n && AT(*hits, h).z < z; h++) in += AT(*hits, h).goes;
        out[k * stride] = (Best){t.tri, in > 0 ? -sqrtf(t.d) : sqrtf(t.d)};
    }
}
static inline float line(const SkinStand *s, int k, size_t i) { return s->lo.c[k] + (float)i * s->block; }
static void fill_columns(void *of, size_t from, size_t to) {
    const Fill *w = of;
    const size_t *n = w->s->n;
    Passes hits = {0};
    for (size_t c = from; c < to; c++) {
        size_t last = 0;
        AT(w->corner, c + (n[2] - 1) * n[0] * n[1]).tri = 0;
        column(w, line(w->s, 0, c % n[0]), line(w->s, 1, c / n[0]), w->s->lo.c[2], w->s->block, 0.f, n[2], &last, &hits, &AT(w->corner, c), n[0] * n[1]);
    }
}
/// The eight corners of a block, and which of them is nearest the skin.
static Best corners(const Fill *w, size_t i, Best at[8]) {
    const size_t *n = w->s->n;
    Best least_ = {0};
    for (size_t x = 0; x < 8; x++) {
        at[x] = AT(w->corner, i + (x & 1) + (x >> 1 & 1) * n[0] + (x >> 2) * n[0] * n[1]);
        if (!x || rank(fabsf(at[x].d)) < rank(least_.d)) least_ = (Best){at[x].tri, fabsf(at[x].d)};
    }
    return least_;
}
static void find_steps(void *of, size_t from, size_t to) {
    const Fill *w = of;
    const size_t *n = w->s->n;
    for (size_t i = from; i < to; i++) {
        AT(w->s->coarse, i) = AT(w->corner, i).d;
        AT(w->s->fine, i) = (StandBlock){0, 0};
        if (i % n[0] + 1 >= n[0] || i / n[0] % n[1] + 1 >= n[1] || i / n[0] / n[1] + 1 >= n[2]) continue;
        Best at[8], b = corners(w, i, at);
        if (b.d > 1.05f * w->s->block) continue;
        bool fine = AT(w->tree->fine, b.tri);
        for (int x = 0; x < 8; x++) fine = fine || (fabsf(at[x].d) < 1.2f * w->s->block && AT(w->tree->fine, at[x].tri));
        AT(w->s->fine, i).steps = STEPS[fine];
    }
}
static inline size_t least_z(size_t a, size_t b) { return a < b ? a : b; }
static void fill_blocks(void *of, size_t from, size_t to) {
    const Fill *w = of;
    const size_t *n = w->s->n;
    Passes hits = {0};
    enum { MOST = 18 };
    for (size_t i = from; i < to; i++) {
        StandBlock b = AT(w->s->fine, i);
        if (!b.steps) continue;
        Best at[8];
        // One more all round, for the curve through them.
        size_t c[3] = {i % n[0], i / n[0] % n[1], i / n[0] / n[1]}, m = b.steps + 3;
        uint32_t last = AT(w->near, corners(w, i, at).tri);
        float h = w->s->block / (float)b.steps, *out = SPAN(w->s->far, b.at, m * m * m), xs[MOST], ys[MOST], zs[MOST];
        if (m > MOST) give_up("a block of more steps than there are");
        for (size_t k = 0; k < m; k++) {
            float by = ((float)k - 1.f) * h;
            xs[k] = fabsf(line(w->s, 0, c[0]) + by); ys[k] = line(w->s, 1, c[1]) + by; zs[k] = line(w->s, 2, c[2]) + by;
        }
        // Eight that lie together go through the boxes together.
        for (size_t z = 0; z < m; z += 2) for (size_t y = 0; y < m; y += 2) for (size_t x = 0; x < m; x += 2) {
            size_t a[2] = {x, least_z(x + 1, m - 1)}, e[2] = {y, least_z(y + 1, m - 1)}, g[2] = {z, least_z(z + 1, m - 1)};
            P8 p;
            F8 d;
            for (int l = 0; l < LANES; l++) { p.c[0][l] = xs[a[l & 1]]; p.c[1][l] = ys[e[l >> 1 & 1]]; p.c[2][l] = zs[g[l >> 2]]; }
            flesh_eight(w->tree, &w->each, &p, &last, &d);
            for (int l = 0; l < LANES; l++) out[(g[l >> 2] * m + e[l >> 1 & 1]) * m + a[l & 1]] = sqrtf(d[l]);
        }
        // Which of them are inside.
        float s = w->s->block;
        for (size_t y = 0; y < m; y++) for (size_t x = 0; x < m; x++) {
            through(w->m, w->tree, mostf(xs[x], 0.f) + s * 1.7e-4f, ys[y] + s * 1.3e-4f, &hits);
            if (!hits.n) continue;
            for (size_t k = 0; k < m; k++) {
                int32_t in = 0;
                for (size_t q = 0; q < hits.n && AT(hits, q).z < zs[k]; q++) in += AT(hits, q).goes;
                float *v = &out[(k * m + y) * m + x];
                if (in > 0) *v = -*v;
            }
        }
    }
}
const SkinStand *flesh_stand_new(Mem *to, V3s at, Tris tris, Flags fine, float block, unsigned threads) {
    Mem own, *m = &own;                                             // the tree it is measured by goes with it
    mem_open(m);
    LIST(SkinStand, One);
    One one = {0};
    SIZED(m, one, 1);
    SkinStand *s = &AT(one, 0);
    *s = (SkinStand){.block = block};
    if (!tris.n) give_up("a skin of no triangles");
    StandTree tree = tree_new(m, at, tris, fine);
    V3 lo = AT(tree.boxes, 0).lo, hi = AT(tree.boxes, 0).hi;
    s->lo = v3(-0.5f * block, lo.c[1] - 1.5f * block, lo.c[2] - 1.5f * block);
    for (int k = 0; k < 3; k++) s->n[k] = place((double)ceilf((hi.c[k] - s->lo.c[k]) / block)) + 3;
    if ((double)s->n[0] * (double)s->n[1] * (double)s->n[2] > 2e8) give_up("a skin in too many blocks");
    size_t all = s->n[0] * s->n[1] * s->n[2], far = 0;
    Fill w = {.m = m, .s = s, .tree = &tree};
    SIZED(m, w.near, tree.tri.n);
    for (size_t i = 0; i < tree.boxes.n; i++) { const StandBox *b = &AT(tree.boxes, i); for (uint32_t k = 0; k < b->many; k++) AT(w.near, b->at + k) = AT(tree.leaf, i); }
    for (size_t i = 0; i < tree.fours.n; i++) {
        const StandFour *f = &AT(tree.fours, i);
        FourBox e;
        for (int k = 0; k < 3; k++) for (int j = 0; j < 4; j++) { e.lo[k][j] = leastf(leastf(f->a[k][j], f->b[k][j]), f->c[k][j]); e.hi[k][j] = mostf(mostf(f->a[k][j], f->b[k][j]), f->c[k][j]); }
        PUSH(m, w.each, e);
    }
    SIZED(m, w.corner, all);
    SIZED(m, s->coarse, all);
    SIZED(m, s->fine, all);
    share(s->n[0] * s->n[1], 16, threads, fill_columns, &w);
    share(all, 256, threads, find_steps, &w);
    for (size_t i = 0; i < all; i++) {
        StandBlock *b = &AT(s->fine, i);
        size_t e = b->steps + 3;
        if (!b->steps) continue;
        b->at = (uint32_t)far;
        far += e * e * e;
    }
    if (far > UINT32_MAX) give_up("a skin in too many blocks");
    SIZED(m, s->far, far);
    share(all, 64, threads, fill_blocks, &w);
    MEM_KEEP(to, m, MEM_ROOT(s));
    return s;
}
const SkinStand *flesh_stand_with(Mem *m, const SkinStand *s, V3s at, Tris tris, Sixes shares) {
    LIST(SkinStand, One);
    One one = {0};
    PUSH(m, one, *s);
    SkinStand *o = &AT(one, 0);
    o->has_whose = true;
    o->tree = tree_new(m, at, tris, (Flags){0});
    o->by = (Six3s){0};
    for (size_t i = 0; i < o->tree.id.n; i++) {
        const uint32_t *v = AT(tris, AT(o->tree.id, i)).v;
        PUSH(m, o->by, (Six3){{AT(shares, v[0]), AT(shares, v[1]), AT(shares, v[2])}});
    }
    return o;
}
void flesh_stand_open(StandKept *kept) { *kept = (StandKept){0}; mem_open(&kept->mem); }
void flesh_stand_drop(StandKept *kept) { mem_close(&kept->mem); flesh_stand_open(kept); }
const SkinStand *flesh_stand_once(Mem *m, StandKept *kept, V3s at, Tris tris, Flags fine, float block, Sixes shares, unsigned threads) {
    uint8_t key[32];
    blake3_hasher h;
    blake3_hasher_init(&h);
    const uint64_t n[5] = {at.n, tris.n, fine.n, shares.n, 0};
    blake3_hasher_update(&h, n, sizeof n);
    blake3_hasher_update(&h, &block, sizeof block);
    blake3_hasher_update(&h, at.p, at.n * sizeof *at.p);
    blake3_hasher_update(&h, tris.p, tris.n * sizeof *tris.p);
    blake3_hasher_update(&h, fine.p, fine.n * sizeof *fine.p);
    blake3_hasher_update(&h, shares.p, shares.n * sizeof *shares.p);
    blake3_hasher_finalize(&h, key, 32);
    if (kept && kept->is && !memcmp(key, kept->key, 32)) return kept->is;
    Mem *to = kept && !kept->is ? &kept->mem : m;
    const SkinStand *s = flesh_stand_with(to, flesh_stand_new(to, at, tris, fine, block, threads), at, tris, shares);
    if (to != m) { kept->is = s; memcpy(kept->key, key, 32); }
    return s;
}
Six flesh_stand_whose(const SkinStand *s, V3 p) {
    Six o = {{0}};
    if (!s->has_whose) return o;
    size_t t = tree_nearest(&s->tree, p, 0).tri;
    float k[3], sum = -0.f;
    for (int c = 0; c < 3; c++) { V3 d = sub(p, AT(s->tree.tri, t).p[c]); k[c] = 1.f / (dot(d, d) + 1e-9f); sum += k[c]; }
    for (int f = 0; f < 6; f++) {
        float x = -0.f;
        for (int c = 0; c < 3; c++) x += AT(s->by, t).v[c].c[f] * k[c];
        o.c[f] = x / sum;
    }
    return o;
}
static inline float mix(float a, float b, float t) { return a + (b - a) * t; }
float flesh_stand_far(const SkinStand *s, V3 p) {
    V3 q = v3(fabsf(p.c[0]), p.c[1], p.c[2]), off;
    size_t i[3];
    float t[3];
    for (int k = 0; k < 3; k++) {
        float x = (q.c[k] - s->lo.c[k]) / s->block, c = withinf(x, 0.f, (float)(s->n[k] - 1) - 1e-3f);
        off.c[k] = x - c;
        i[k] = place((double)c);
        t[k] = c - (float)i[k];
    }
    size_t here = (i[2] * s->n[1] + i[1]) * s->n[0] + i[0];
    StandBlock b = AT(s->fine, here);
    if (b.steps && off.c[0] == 0.f && off.c[1] == 0.f && off.c[2] == 0.f) {
        // A smooth curve through three numbers each way, so that which way the skin faces has no steps either.
        size_t m = b.steps + 3, j[3];
        float w[3][3];
        for (int k = 0; k < 3; k++) {
            float x = t[k] * (float)b.steps + 1.f, c = floorf(x + 0.5f), u = x - c;
            j[k] = place((double)c) - 1;
            w[k][0] = 0.5f * (0.5f - u) * (0.5f - u);
            w[k][1] = 0.75f - u * u;
            w[k][2] = 0.5f * (0.5f + u) * (0.5f + u);
        }
        const float *far = SPAN(s->far, b.at, m * m * m);
        if (j[0] > m - 3 || j[1] > m - 3 || j[2] > m - 3) give_up("a place that is not in its block");
        float sum = 0.f;
        for (size_t z = 0; z < 3; z++) for (size_t y = 0; y < 3; y++) {
            const float *row = &far[((j[2] + z) * m + j[1] + y) * m + j[0]];
            sum += w[2][z] * w[1][y] * (row[0] * w[0][0] + row[1] * w[0][1] + row[2] * w[0][2]);
        }
        return sum;
    }
    float row[4];
    for (size_t c = 0; c < 4; c++) {
        size_t at = here + (c & 1) * s->n[0] + (c >> 1) * s->n[0] * s->n[1];
        row[c] = mix(AT(s->coarse, at), AT(s->coarse, at + 1), t[0]);
    }
    return mix(mix(row[0], row[1], t[1]), mix(row[2], row[3], t[1]), t[2]) + len(off) * s->block;
}
