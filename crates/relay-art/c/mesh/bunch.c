// Many rays at once, out of one point or from near one another: all go down the tree of fours together, so that a node is looked at once for all that
// come into it. Two rays at a time are held against its four boxes, or a leaf's four triangles; where many are left, all against one box after another.
#include <float.h>
#include <immintrin.h>
#include "base/eight.h"
#include "mesh/bvh.h"

enum { STACK = 192 };
#define HAIR 1e-6f                                           // as in wide.c
typedef struct { uint32_t child, rays; float far2; } Way;
/// All rays side by side, a number of each: where many come to a node each of its boxes is asked for all of them at once, and so are a leaf's triangles.
typedef float F16 __attribute__((vector_size(4 * FAN)));
typedef uint32_t U16 __attribute__((vector_size(4 * FAN)));
typedef union { struct { F16 o[3], d[3], per[3], from[3], room; }; float at[13][FAN]; } Side16;
/// Whether all of them go up an axis, all down it, or some each way: which side of a box comes first.
typedef enum { GOES_UP, GOES_DOWN, GOES_BOTH } Goes;
#ifdef __AVX512F__
enum { MANY_BOXES = 4, MANY_TRIS = 5 };
#else
enum { MANY_BOXES = 5, MANY_TRIS = 8 };                      // from so many on that is quicker than two by two
#endif
#define PICK16(m, a, b) ((F16)(((U16)(m) & (U16)(a)) | (~(U16)(m) & (U16)(b))))
#define LESS16(a, b) ({ F16 p_ = (a), q_ = (b); PICK16(p_ < q_, p_, q_); })
#define MORE16(a, b) ({ F16 p_ = (a), q_ = (b); PICK16(p_ > q_, p_, q_); })
/// What each ray knows: how far its nearest triangle is and which, where it came into the box of that one's leaf, and how far the next nearest is.
typedef struct { float slack, best, into, next; uint32_t id; bool any, maybe; } Best;
/// `apart`: each ray has a point of its own in `o`; else the first is all's.
typedef struct { const Wide *w; const V3 *o; bool apart; const V3 *dirs; size_t n; float reach; BunchHow how; Hit *out; unsigned odd; } Asked;

/// A number of two rays, four times over each, as a box's or a triangle's four lie.
HOT void two(const float x[FAN], int a, int b, F8 *out) { const __m128 p = _mm_set1_ps(x[a & (FAN - 1)]), q = _mm_set1_ps(x[b & (FAN - 1)]); memcpy(out, &p, 16); memcpy((char *)out + 16, &q, 16); }
HOT void twice(const Lanes *x, F8 *out) { const __m128 a = _mm_loadu_ps(x->c); memcpy(out, &a, 16); memcpy((char *)out + 16, &a, 16); }
HOT unsigned bits_of(const U8 *m) {
    __m128 x[2];
    memcpy(x, m, sizeof x);
    return (unsigned)(_mm_movemask_ps(x[0]) | _mm_movemask_ps(x[1]) << 4);
}
HOT unsigned bits_of16(const U16 *m) {
#ifdef __AVX512F__
    __m512i all;
    memcpy(&all, m, sizeof all);
    return _mm512_test_epi32_mask(all, all);
#endif
    U8 x[2];
    memcpy(x, m, sizeof x);
    return bits_of(&x[0]) | bits_of(&x[1]) << LANES;
}
/// Which of the rays come into one box, and how far on.
HOT unsigned box16(const Side16 *r, const Goes goes[3], const Node4 *x, int l, float into[FAN]) {
    F16 t0 = {0.f}, t1 = FLT_MAX - (F16){0.f};
    for (int k = 0; k < 3; k++) {
        const F16 u = x->lo[k].c[l] * r->per[k] - r->from[k], v = x->hi[k].c[l] * r->per[k] - r->from[k];
        if (goes[k] == GOES_UP) { t0 = MORE16(u, t0); t1 = LESS16(v, t1); }
        else if (goes[k] == GOES_DOWN) { t0 = MORE16(v, t0); t1 = LESS16(u, t1); }
        else { t0 = MORE16(LESS16(u, v), t0); t1 = LESS16(MORE16(u, v), t1); }
    }
    const U16 yes = (U16)(t0 <= t1) & (U16)(t0 <= r->room);
    memcpy(into, &t0, sizeof t0);
    return bits_of16(&yes);
}
/// Which of the rays meet one triangle, and how far on.
HOT unsigned tri16(const Side16 *r, const Leaf4 *y, int l, float reach, float ts[FAN]) {
    float e[3], f[3];
    F16 o[3];
    for (int k = 0; k < 3; k++) { e[k] = y->edges[0][k].c[l]; f[k] = y->edges[1][k].c[l]; o[k] = r->o[k] - y->corner[k].c[l]; }
    const F16 *d = r->d;
    const F16 p0 = d[1] * f[2] - d[2] * f[1], p1 = d[2] * f[0] - d[0] * f[2], p2 = d[0] * f[1] - d[1] * f[0];
    const F16 q0 = o[1] * e[2] - o[2] * e[1], q1 = o[2] * e[0] - o[0] * e[2], q2 = o[0] * e[1] - o[1] * e[0];
    const F16 det = e[0] * p0 + e[1] * p1 + e[2] * p2, inv = 1.f / det;
    const F16 t = (f[0] * q0 + f[1] * q1 + f[2] * q2) * inv, u = (o[0] * p0 + o[1] * p1 + o[2] * p2) * inv, v = (d[0] * q0 + d[1] * q1 + d[2] * q2) * inv;
    const U16 hit = (U16)((F16)((U16)det & 0x7fffffffu) >= 1e-14f) & (U16)(u >= 0.f) & (U16)(v >= 0.f) & (U16)(u + v <= 1.f) & (U16)(t > 0.f) & (U16)(t < reach);
    memcpy(ts, &t, sizeof t);
    return bits_of16(&hit);
}
#define LESS8(a, b) ({ F8 p_ = (a), q_ = (b); PICK(p_ < q_, p_, q_); })
#define MORE8(a, b) ({ F8 p_ = (a), q_ = (b); PICK(p_ > q_, p_, q_); })

/// A ray has met a triangle `far` on, whose leaf's box it came into at `came`; true when that is its nearest so far.
HOT bool told(const Asked *q, Best *g, float far, float came, uint32_t id, unsigned bit, unsigned *on) {
    if (q->how == BUNCH_ANY) {
        // One whose box begins beyond the end may be met or not.
        if (came <= q->reach) { g->any = true; *on &= ~bit; } else g->maybe = true;
        return false;
    }
    if (far < g->best) {
        // The one that was nearest is the next now.
        if (g->best < q->reach) g->next = g->best;
        g->best = far; g->into = came; g->id = id; g->maybe = false;
        return true;
    }
    if (far == g->best) { g->maybe = true; g->into = leastf(g->into, came); } else g->next = leastf(g->next, far);
    return false;
}

/// Which triangle `wide_ray` ends with hangs on its order in one case only: when the box of the nearest one's leaf is come into, by the last bits,
/// behind another triangle that is met. Every box a ray may come into before its nearest is gone through here, with room for those last bits, so
/// that other one is `next`, and such a ray is `odd`.
HOT void wide_bunch_all_body(Asked *q) {
    const Wide *w = q->w;
    const float reach = q->reach;
    V3 low = q->o[0], high = low;
    if (q->apart) for (size_t i = 1; i < q->n; i++) { low = lower(low, q->o[i]); high = upper(high, q->o[i]); }
    UNMADE Best best[FAN];
    Side16 all = {0};
    Goes goes[3] = {GOES_BOTH, GOES_BOTH, GOES_BOTH};
    for (size_t i = 0; i < q->n; i++) {
        const V3 o = q->o[q->apart ? i : 0], d = q->dirs[i];
        float slack = 0.f;
        for (int k = 0; k < 3; k++) {
            const float per = turned(d.c[k], 1e-30f, 1e30f);
            all.at[k][i] = o.c[k]; all.at[3 + k][i] = d.c[k]; all.at[6 + k][i] = per; all.at[9 + k][i] = o.c[k] * per;
            const Goes its = per < 0.f ? GOES_DOWN : GOES_UP;
            goes[k] = !i || goes[k] == its ? its : GOES_BOTH;
            slack = mostf(slack, fabsf(per) * ((mostf(fabsf(low.c[k]), fabsf(high.c[k])) + reach) * 1e-6f));
        }
        all.at[12][i] = reach * 1.01f + slack;
        SPOT(best, i) = (Best){.slack = slack, .best = reach, .next = FLT_MAX};
    }
    float far2 = reach * reach * 1.02f;
    const __m128 at[3] = {_mm_set1_ps(low.c[0]), _mm_set1_ps(low.c[1]), _mm_set1_ps(low.c[2])}, till[3] = {_mm_set1_ps(high.c[0]), _mm_set1_ps(high.c[1]), _mm_set1_ps(high.c[2])};
    unsigned on = (1u << q->n) - 1;
    UNMADE Way stack[STACK];
    size_t sp = 1;
    stack[0] = (Way){0, on, 0.f};
    while (sp) {
        const Way top = SPOT(stack, --sp);
        unsigned here = top.rays & on;
        if (top.far2 > far2 || !here) continue;
        const Node4 *x = &AT(w->nodes, top.child);
        unsigned in[4] = {0};
        // How far on: by ray and box two by two, by box and ray where all are asked at once.
        const bool many = __builtin_popcount(here) >= MANY_BOXES;
        UNMADE float into[FAN][4], into16[4][FAN];
        // Which rays come into which box.
        if (many) for (int l = 0; l < 4; l++) if (x->child[l] != NO_CHILD) in[l] = here & box16(&all, goes, x, l, into16[l]);
        F8 lo[3], hi[3];
        if (!many) for (int k = 0; k < 3; k++) { twice(&x->lo[k], &lo[k]); twice(&x->hi[k], &hi[k]); }
        while (here && !many) {
            const int a = __builtin_ctz(here);
            here &= here - 1;
            const int b = here ? __builtin_ctz(here) : a;
            here &= here - 1;
            F8 t0 = ALL8(0.f), t1 = ALL8(FLT_MAX), room;
            for (int k = 0; k < 3; k++) {
                F8 per, from;
                two(all.at[6 + k], a, b, &per);
                two(all.at[9 + k], a, b, &from);
                const F8 u = lo[k] * per - from, v = hi[k] * per - from;
                t0 = MORE8(LESS8(u, v), t0);
                t1 = LESS8(MORE8(u, v), t1);
            }
            two(all.at[12], a, b, &room);
            const U8 yes = (U8)(t0 <= t1) & (U8)(t0 <= room);
            memcpy(SPOT(into, a), &t0, 16);
            memcpy(SPOT(into, b), (const char *)&t0 + 16, 16);
            for (unsigned bits = bits_of(&yes); bits; bits &= bits - 1) { const int l = __builtin_ctz(bits); SPOT(in, l & 3) |= 1u << (l < 4 ? a : b); }
        }
        // How far each box is, squared: the nearest first.
        __m128 sum = _mm_setzero_ps();
        for (int k = 0; k < 3; k++) {
            const __m128 off = _mm_max_ps(_mm_max_ps(_mm_sub_ps(_mm_loadu_ps(x->lo[k].c), till[k]), _mm_sub_ps(at[k], _mm_loadu_ps(x->hi[k].c))), _mm_setzero_ps());
            sum = _mm_add_ps(sum, _mm_mul_ps(off, off));
        }
        Lanes away;
        _mm_storeu_ps(away.c, sum);
        int kids[4];
        size_t n = 0, m = 0;
        for (int l = 0; l < 4; l++) {
            if (!in[l] || x->child[l] == NO_CHILD || away.c[l] > far2) continue;
            size_t j = n++;
            for (; j && away.c[SPOT(kids, j - 1)] > away.c[l]; j--) SPOT(kids, j) = SPOT(kids, j - 1);
            SPOT(kids, j) = l;
        }
        UNMADE Way inner[4];
        for (size_t h = 0; h < n; h++) {
            const int l = SPOT(kids, h);
            if (SPOT(away.c, l) > far2) continue;
            const uint32_t child = SPOT(x->child, l);
            if (!(child & LEAF_BIT)) { SPOT(inner, m) = (Way){child, SPOT(in, l), SPOT(away.c, l)}; m++; continue; }
            const Leaf4 *y = &AT(w->leaves, child & WHICH_LEAF);
            const unsigned lanes = (1u << (child >> 28 & 7)) - 1, come = SPOT(in, l) & on;
            bool nearer = false;
#define CAME(i) (many ? SPOT(SPOT(into16, l), i) : SPOT(SPOT(into, i), l))
#define TOLD(i, far_, lane) do { \
    Best *g_ = &SPOT(best, i); \
    const float at_ = (far_); \
    if (told(q, g_, at_, CAME(i), SPOT(y->ids, lane), 1u << (i), &on)) { SPOT(all.at[12], i) = at_ * 1.01f + g_->slack; nearer = true; } \
} while (0)
            if (__builtin_popcount(come) >= MANY_TRIS) {
                for (int lane = 0; lane < 4 && lanes >> lane & 1; lane++) {
                    UNMADE float ts[FAN];
                    for (unsigned bits = tri16(&all, y, lane, reach, ts) & come & on; bits; bits &= bits - 1) { const int i = __builtin_ctz(bits); TOLD(i, SPOT(ts, i), lane); }
                }
            } else if (come) {
                F8 c[3], e[3], f[3];
                for (int k = 0; k < 3; k++) { twice(&y->corner[k], &c[k]); twice(&y->edges[0][k], &e[k]); twice(&y->edges[1][k], &f[k]); }
                for (unsigned left = come; left;) {
                    const int a = __builtin_ctz(left);
                    left &= left - 1;
                    const int b = left ? __builtin_ctz(left) : a;
                    left &= left - 1;
                    F8 o[3], d[3];
                    for (int k = 0; k < 3; k++) { two(all.at[k], a, b, &o[k]); two(all.at[3 + k], a, b, &d[k]); o[k] -= c[k]; }
                    const F8 p0 = d[1] * f[2] - d[2] * f[1], p1 = d[2] * f[0] - d[0] * f[2], p2 = d[0] * f[1] - d[1] * f[0];
                    const F8 q0 = o[1] * e[2] - o[2] * e[1], q1 = o[2] * e[0] - o[0] * e[2], q2 = o[0] * e[1] - o[1] * e[0];
                    const F8 det = e[0] * p0 + e[1] * p1 + e[2] * p2, inv = 1.f / det;
                    const F8 t = (f[0] * q0 + f[1] * q1 + f[2] * q2) * inv, u = (o[0] * p0 + o[1] * p1 + o[2] * p2) * inv, v = (d[0] * q0 + d[1] * q1 + d[2] * q2) * inv;
                    const U8 hit = (U8)(ABS8(det) >= 1e-14f) & (U8)(u >= 0.f) & (U8)(v >= 0.f) & (U8)(u + v <= 1.f) & (U8)(t > 0.f) & (U8)(t < reach);
                    unsigned bits = bits_of(&hit) & (a == b ? lanes : lanes | lanes << 4);
                    if (!bits) continue;
                    UNMADE float ts[LANES];
                    memcpy(ts, &t, sizeof ts);
                    for (; bits; bits &= bits - 1) {
                        const int lane = __builtin_ctz(bits), i = lane < 4 ? a : b;
                        TOLD(i, SPOT(ts, lane), lane & 3);
                    }
                }
            }
            if (!on) { m = sp = 0; break; }
            if (nearer) {
                float most = 0.f;
                for (size_t i = 0; i < q->n; i++) most = mostf(most, SPOT(best, i).best);
                far2 = most * most * 1.02f;
            }
        }
        while (m) { SPOT(stack, sp) = inner[--m]; sp++; }
    }
    for (size_t i = 0; i < q->n; i++) {
        const Best *g = &SPOT(best, i);
        bool odd;
        if (q->how == BUNCH_ANY) {
            q->out[i] = (Hit){g->any ? 0.f : FLT_MAX, 0};
            odd = g->maybe && !g->any;
        } else {
            q->out[i] = (Hit){g->best < reach ? g->best : FLT_MAX, g->id};
            odd = (g->into > g->best && g->next < g->into) || (q->how == BUNCH_WHICH && g->maybe);
        }
        q->odd |= (unsigned)odd << i;
    }
}
TWICE(wide_bunch_all, (Asked *q), (q))

static void asked(const Wide *w, const V3 *o, bool apart, const V3 *dirs, size_t n, float reach, BunchHow how, Hit out[FAN]) {
    if (n > FAN) give_up("more rays than a fan has");
    for (size_t i = 0; i < n; i++) out[i] = (Hit){FLT_MAX, 0};
    if (!w->leaves.n || !n) return;
    Asked q = {w, o, apart, dirs, n, reach, how, out, 0};
    wide_bunch_all(&q);
    for (unsigned odd = q.odd; odd; odd &= odd - 1) {
        const int i = __builtin_ctz(odd);
        Hit h;
        if ((size_t)i < n) out[i] = wide_ray(w, o[apart ? i : 0], dirs[i], reach, &h) ? h : (Hit){FLT_MAX, 0};
    }
}
void wide_bunch(const Wide *w, V3 o, const V3 *dirs, size_t n, float reach, BunchHow how, Hit out[FAN]) { asked(w, &o, false, dirs, n, reach, how, out); }
void wide_near(const Wide *w, const V3 *o, const V3 *dirs, size_t n, float reach, BunchHow how, Hit out[FAN]) { asked(w, o, true, dirs, n, reach, how, out); }

// ---- everything on the way of each
typedef struct { const Wide *w; const V3 *o, *dirs; const float *far; size_t n; MeetsAt met; void *of; } AskedAll;
/// Box and triangle are held against each ray by the sums of wide.c, `into` and `meet`: a ray comes into the same leaves as it does by itself.
HOT void wide_all_of_body(const AskedAll *q) {
    const Wide *w = q->w;
    F16 o[3], d[3], per[3], end;
    float at[FAN];
    Goes goes[3] = {GOES_BOTH, GOES_BOTH, GOES_BOTH};
    for (int k = 0; k < 3; k++) {
        float a[FAN] = {0}, b[FAN] = {0}, c[FAN] = {0};
        for (size_t i = 0; i < q->n; i++) {
            SPOT(a, i) = q->o[i].c[k]; SPOT(b, i) = q->dirs[i].c[k];
            const float is = SPOT(c, i) = turned(q->dirs[i].c[k], 1e-20f, 1e20f);
            const Goes its = is < 0.f ? GOES_DOWN : GOES_UP;
            goes[k] = !i || goes[k] == its ? its : GOES_BOTH;
        }
        memcpy(&o[k], a, sizeof a); memcpy(&d[k], b, sizeof b); memcpy(&per[k], c, sizeof c);
    }
    for (size_t i = 0; i < FAN; i++) SPOT(at, i) = i < q->n ? q->far[i] : -1.f;
    memcpy(&end, at, sizeof end);
    UNMADE struct { uint32_t child, rays; } stack[STACK];
    size_t sp = 1;
    stack[0].child = 0;
    stack[0].rays = (1u << q->n) - 1;
    while (sp) {
        sp--;
        const uint32_t here = SPOT(stack, sp).child, rays = SPOT(stack, sp).rays;
        const Node4 *x = &AT(w->nodes, here);
        for (int l = 0; l < 4; l++) {
            const uint32_t child = x->child[l];
            if (child == NO_CHILD) continue;
            F16 t0 = {0.f}, t1 = end;
            for (int k = 0; k < 3; k++) {
                const F16 u = (x->lo[k].c[l] - o[k]) * per[k], v = (x->hi[k].c[l] - o[k]) * per[k];
                if (goes[k] == GOES_UP) { t0 = MORE16(u, t0); t1 = LESS16(v, t1); }
                else if (goes[k] == GOES_DOWN) { t0 = MORE16(v, t0); t1 = LESS16(u, t1); }
                else { const U16 down = (U16)(per[k] < 0.f); t0 = MORE16(PICK16(down, v, u), t0); t1 = LESS16(PICK16(down, u, v), t1); }
            }
            const U16 yes = (U16)(t0 <= t1 * 1.0000005f) & ~(U16)(t0 > end);
            const unsigned in = bits_of16(&yes) & rays;
            if (!in) continue;
            if (!(child & LEAF_BIT)) { SPOT(stack, sp).child = child; SPOT(stack, sp).rays = in; sp++; continue; }
            const Leaf4 *y = &AT(w->leaves, child & WHICH_LEAF);
            for (uint32_t lane = 0; lane < (child >> 28 & 7) && lane < 4; lane++) {
                float e[3], f[3], ts[FAN];
                F16 s[3];
                for (int k = 0; k < 3; k++) { e[k] = y->edges[0][k].c[lane]; f[k] = y->edges[1][k].c[lane]; s[k] = o[k] - y->corner[k].c[lane]; }
                const F16 p0 = d[1] * f[2] - d[2] * f[1], p1 = d[2] * f[0] - d[0] * f[2], p2 = d[0] * f[1] - d[1] * f[0];
                const F16 q0 = s[1] * e[2] - s[2] * e[1], q1 = s[2] * e[0] - s[0] * e[2], q2 = s[0] * e[1] - s[1] * e[0];
                const F16 inv = 1.f / (e[0] * p0 + e[1] * p1 + e[2] * p2);
                const F16 t = (f[0] * q0 + f[1] * q1 + f[2] * q2) * inv, u = (s[0] * p0 + s[1] * p1 + s[2] * p2) * inv, v = (d[0] * q0 + d[1] * q1 + d[2] * q2) * inv;
                const U16 on = (U16)(u >= -HAIR) & (U16)(v >= -HAIR) & (U16)(u + v <= 1.f + HAIR) & (U16)(t > 0.f) & (U16)(t < end);
                unsigned bits = bits_of16(&on) & in;
                if (!bits) continue;
                memcpy(ts, &t, sizeof ts);
                for (; bits; bits &= bits - 1) { const int i = __builtin_ctz(bits); q->met(q->of, (size_t)i, SPOT(ts, i), y->ids[lane]); }
            }
        }
    }
}
TWICE(wide_all_of, (const AskedAll *q), (q))
void wide_all(const Wide *w, const V3 *o, const V3 *dirs, const float *far, size_t n, MeetsAt met, void *of) {
    if (n > FAN) give_up("more rays than a fan has");
    if (w->leaves.n && n) wide_all_of(&(AskedAll){w, o, dirs, far, n, met, of});
}
