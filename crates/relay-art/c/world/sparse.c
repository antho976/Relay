// A solid said by how far out of it a place is, worked out where its skin runs and nowhere else: src/world/sparse.rs. Every fourth place is
// worked out first; from where those change sign the skin is followed from one block to the next, so no part of it that hangs together
// is lost, however it winds between them.
#include "world/ground.h"

enum { W = 4, ALL = W * W * W };            // cells along a block, and from one of the first places to the next
#define NONE UINT32_MAX
typedef struct { float v[ALL]; } Block_;
LIST(Block_, Blocks);
typedef struct {
    size_t n[3], c[3];
    V3 lo;
    float cell, (*f)(const void *of, V3 p, const size_t i[3]);
    const void *of;
    Floats first, out;
    Ids known, next;                        // which of `made` a block is; those worked out now
    Flags asked;
    Blocks made;
    size_t from;
} Field;

void sparse_whole(size_t n[3]) { for (int k = 0; k < 3; k++) n[k] = (upper_n(n[k], 2) - 1 + W - 1) / W * W + 1; }
static float asked_at(const Field *q, const size_t i[3]) { return q->f(q->of, v3(q->lo.c[0] + (float)i[0] * q->cell, q->lo.c[1] + (float)i[1] * q->cell, q->lo.c[2] + (float)i[2] * q->cell), i); }
static void firsts(void *of, size_t from, size_t to) { Field *q = of; const size_t *c = q->c; for (size_t i = from; i < to; i++) AT(q->first, i) = asked_at(q, (size_t[]){i % c[0] * W, i / c[0] % c[1] * W, i / (c[0] * c[1]) * W}); }
/// The last places of all are a block of their own, one thick.
static void block_of(const Field *q, size_t i, size_t b[3]) { b[0] = i % q->c[0]; b[1] = i / q->c[0] % q->c[1]; b[2] = i / (q->c[0] * q->c[1]); }
static void corners(const Field *q, const size_t b[3], float v[8]) {
    const size_t *c = q->c;
    for (size_t k = 0; k < 8; k++) { size_t a[3]; for (int x = 0; x < 3; x++) a[x] = lower_n(b[x] + (k >> x & 1), c[x] - 1); v[k] = AT(q->first, (a[2] * c[1] + a[1]) * c[0] + a[0]); }
}
/// Between the first places.
static void guess(const Field *q, const size_t b[3], float out[ALL]) {
    float v[8];
    corners(q, b, v);
    for (int i = 0; i < ALL; i++) {
        float t[3] = {(float)(i % W) / 4.f, (float)(i / W % W) / 4.f, (float)(i / (W * W)) / 4.f}, x[4], y[2];
        for (int k = 0; k < 4; k++) x[k] = v[k * 2] + (v[k * 2 + 1] - v[k * 2]) * t[0];
        for (int k = 0; k < 2; k++) y[k] = x[k * 2] + (x[k * 2 + 1] - x[k * 2]) * t[1];
        out[i] = y[0] + (y[1] - y[0]) * t[2];
    }
}
static bool there(const Field *q, const size_t b[3], size_t i, size_t at[3]) { at[0] = b[0] * W + i % W; at[1] = b[1] * W + i / W % W; at[2] = b[2] * W + i / (W * W); return at[0] < q->n[0] && at[1] < q->n[1] && at[2] < q->n[2]; }
/// Where the skin may run: the first places differ, or one is so near it that a crack may come between.
static void may(void *of, size_t from, size_t to) {
    Field *q = of; float near = 4.f * q->cell, v[8];
    for (size_t i = from; i < to; i++) {
        size_t b[3]; float lo = 3.40282347e38f, hi = -3.40282347e38f;
        block_of(q, i, b);
        corners(q, b, v);
        for (int k = 0; k < 8; k++) { lo = leastf(lo, v[k]); hi = mostf(hi, v[k]); }
        AT(q->asked, i) = lo < near && hi > -near;
    }
}
static void worked(void *of, size_t from, size_t to) {
    Field *q = of;
    for (size_t i = from; i < to; i++) {
        size_t b[3], at[3]; Block_ *o = &AT(q->made, q->from + i);
        block_of(q, AT(q->next, i), b);
        for (size_t k = 0; k < ALL; k++) o->v[k] = there(q, b, k, at) ? asked_at(q, at) : 3.40282347e38f;
    }
}
/// The block over that side when the skin goes on across it, else NONE.
static uint32_t over(const Field *q, const size_t b[3], const float *v, int side) {
    static const size_t STEP[3] = {1, W, W * W}; int axis = side / 2, u = (axis + 1) % 3, w = (axis + 2) % 3; bool on = side % 2, signs[2] = {false, false}; size_t to[3] = {b[0], b[1], b[2]}, at[3], own = on ? W - 1 : 0, other = on ? 0 : W - 1; float theirs[ALL];
    if (on ? b[axis] + 1 >= q->c[axis] : b[axis] == 0) return NONE;
    to[axis] = on ? to[axis] + 1 : to[axis] - 1;
    size_t j = (to[2] * q->c[1] + to[1]) * q->c[0] + to[0];
    if (AT(q->asked, j)) return NONE;
    guess(q, to, theirs);
    for (size_t p = 0; p < W; p++) for (size_t r = 0; r < W; r++) {
        size_t k = p * STEP[u] + r * STEP[w], mine = k + own * STEP[axis];
        if (!there(q, b, mine, at)) continue;
        signs[v[mine] < 0.f] = true;
        signs[theirs[k + other * STEP[axis]] < 0.f] = true;
    }
    return signs[0] && signs[1] ? (uint32_t)j : NONE;
}
static void laid(void *of, size_t from, size_t to) {
    Field *q = of; const size_t *c = q->c, *n = q->n;
    for (size_t bz = from; bz < to; bz++) for (size_t by = 0; by < c[1]; by++) for (size_t bx = 0; bx < c[0]; bx++) {
        size_t b[3] = {bx, by, bz}, at[3]; uint32_t which = AT(q->known, (bz * c[1] + by) * c[0] + bx); float own[ALL]; const float *v = own;
        if (which == NONE) guess(q, b, own); else v = AT(q->made, which).v;
        for (size_t i = 0; i < ALL; i++) if (there(q, b, i, at)) AT(q->out, (at[2] * n[1] + at[1]) * n[0] + at[0]) = v[i];
    }
}
Floats sparse_field(Mem *m, const size_t n[3], V3 lo, float cell, float (*f)(const void *of, V3 p, const size_t i[3]), const void *of, unsigned threads) {
    Field q = {.lo = lo, .cell = cell, .f = f, .of = of}; size_t count = 1;
    for (int k = 0; k < 3; k++) { q.n[k] = n[k]; q.c[k] = (n[k] - 1) / W + 1; count *= q.c[k]; }
    SIZED(m, q.first, count); SIZED(m, q.known, count); SIZED(m, q.asked, count);
    share(count, 64, threads, firsts, &q);
    share(count, 1024, threads, may, &q);
    FILL(q.known, NONE);
    for (size_t i = 0; i < count; i++) if (q.asked.p[i]) PUSH(m, q.next, (uint32_t)i);
    while (q.next.n) {
        Ids more = {0};
        q.from = q.made.n;
        SIZED(m, q.made, q.from + q.next.n);
        share(q.next.n, 8, threads, worked, &q);
        for (size_t i = 0; i < q.next.n; i++) AT(q.known, q.next.p[i]) = (uint32_t)(q.from + i);
        // Across which sides it goes on.
        for (size_t i = 0; i < q.next.n; i++) for (int side = 0; side < 6; side++) {
            size_t b[3]; uint32_t j;
            block_of(&q, q.next.p[i], b);
            j = over(&q, b, q.made.p[q.from + i].v, side);
            if (j != NONE) { q.asked.p[j] = true; PUSH(m, more, j); }
        }
        q.next = more;
    }
    SIZED(m, q.out, n[0] * n[1] * n[2]);
    share(q.c[2], 1, threads, laid, &q);
    return q.out;
}
