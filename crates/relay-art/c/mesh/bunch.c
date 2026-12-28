// Many rays at once, out of one point or from near one another: all go down the tree of fours together, so that a node is looked at once for all that
// come into it. Two rays at a time are held against its four boxes, or a leaf's four triangles.
#include <float.h>
#include <emmintrin.h>
#include "base/eight.h"
#include "mesh/bvh.h"

enum { STACK = 192 };
typedef struct { uint32_t child, rays; float far2; } Way;
/// One number of a ray, four times over, as a box's or a triangle's four lie.
typedef struct { __m128 o[3], d[3], per[3], from[3], room; } Ray4;
/// What each ray knows: how far its nearest triangle is and which, where it came into the box of that one's leaf, and how far the next nearest is.
typedef struct { float slack, best, into, next; uint32_t id; bool any, maybe; } Best;
/// `apart`: each ray has a point of its own in `o`; else the first is all's.
typedef struct { const Wide *w; const V3 *o; bool apart; const V3 *dirs; size_t n; float reach; BunchHow how; Hit *out; unsigned odd; } Asked;

HOT void two(const __m128 *a, const __m128 *b, F8 *out) { memcpy(out, a, 16); memcpy((char *)out + 16, b, 16); }
HOT void twice(const Lanes *x, F8 *out) { const __m128 a = _mm_loadu_ps(x->c); two(&a, &a, out); }
HOT unsigned bits_of(const U8 *m) {
    __m128 x[2];
    memcpy(x, m, sizeof x);
    return (unsigned)(_mm_movemask_ps(x[0]) | _mm_movemask_ps(x[1]) << 4);
}
#define LESS8(a, b) ({ F8 p_ = (a), q_ = (b); PICK(p_ < q_, p_, q_); })
#define MORE8(a, b) ({ F8 p_ = (a), q_ = (b); PICK(p_ > q_, p_, q_); })

/// Which triangle `wide_ray` ends with hangs on its order in one case only: when the box of the nearest one's leaf is come into, by the last bits,
/// behind another triangle that is met. Every box a ray may come into before its nearest is gone through here, with room for those last bits, so
/// that other one is `next`, and such a ray is `odd`.
HOT void wide_bunch_all_body(Asked *q) {
    const Wide *w = q->w;
    const float reach = q->reach;
    V3 low = q->o[0], high = low;
    if (q->apart) for (size_t i = 1; i < q->n; i++) { low = lower(low, q->o[i]); high = upper(high, q->o[i]); }
    Ray4 rays[FAN];
    Best best[FAN];
    for (size_t i = 0; i < q->n; i++) {
        Ray4 *r = &SPOT(rays, i);
        const V3 o = q->o[q->apart ? i : 0], d = q->dirs[i];
        float slack = 0.f;
        for (int k = 0; k < 3; k++) {
            const float per = turned(d.c[k], 1e-30f, 1e30f);
            r->o[k] = _mm_set1_ps(o.c[k]);
            r->d[k] = _mm_set1_ps(d.c[k]);
            r->per[k] = _mm_set1_ps(per);
            r->from[k] = _mm_set1_ps(o.c[k] * per);
            slack = mostf(slack, fabsf(per) * ((mostf(fabsf(low.c[k]), fabsf(high.c[k])) + reach) * 1e-6f));
        }
        r->room = _mm_set1_ps(reach * 1.01f + slack);
        SPOT(best, i) = (Best){.slack = slack, .best = reach, .next = FLT_MAX};
    }
    float far2 = reach * reach * 1.02f;
    const __m128 at[3] = {_mm_set1_ps(low.c[0]), _mm_set1_ps(low.c[1]), _mm_set1_ps(low.c[2])}, till[3] = {_mm_set1_ps(high.c[0]), _mm_set1_ps(high.c[1]), _mm_set1_ps(high.c[2])};
    unsigned on = (1u << q->n) - 1;
    Way stack[STACK];
    size_t sp = 1;
    stack[0] = (Way){0, on, 0.f};
    while (sp) {
        const Way top = SPOT(stack, --sp);
        unsigned here = top.rays & on;
        if (top.far2 > far2 || !here) continue;
        const Node4 *x = &AT(w->nodes, top.child);
        F8 lo[3], hi[3];
        for (int k = 0; k < 3; k++) { twice(&x->lo[k], &lo[k]); twice(&x->hi[k], &hi[k]); }
        unsigned in[4] = {0};
        float into[FAN][4];
        // Which rays come into which box.
        while (here) {
            const int a = __builtin_ctz(here);
            here &= here - 1;
            const int b = here ? __builtin_ctz(here) : a;
            here &= here - 1;
            const Ray4 *r = &SPOT(rays, a), *s = &SPOT(rays, b);
            F8 t0 = ALL8(0.f), t1 = ALL8(FLT_MAX), room;
            for (int k = 0; k < 3; k++) {
                F8 per, from;
                two(&r->per[k], &s->per[k], &per);
                two(&r->from[k], &s->from[k], &from);
                const F8 u = lo[k] * per - from, v = hi[k] * per - from;
                t0 = MORE8(LESS8(u, v), t0);
                t1 = LESS8(MORE8(u, v), t1);
            }
            two(&r->room, &s->room, &room);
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
        Way inner[4];
        for (size_t h = 0; h < n; h++) {
            const int l = SPOT(kids, h);
            if (SPOT(away.c, l) > far2) continue;
            const uint32_t child = SPOT(x->child, l);
            if (!(child & LEAF_BIT)) { SPOT(inner, m) = (Way){child, SPOT(in, l), SPOT(away.c, l)}; m++; continue; }
            const Leaf4 *y = &AT(w->leaves, child & WHICH_LEAF);
            F8 c[3], e[3], f[3];
            for (int k = 0; k < 3; k++) { twice(&y->corner[k], &c[k]); twice(&y->edges[0][k], &e[k]); twice(&y->edges[1][k], &f[k]); }
            const unsigned lanes = (1u << (child >> 28 & 7)) - 1;
            bool nearer = false;
            for (unsigned left = SPOT(in, l) & on; left;) {
                const int a = __builtin_ctz(left);
                left &= left - 1;
                const int b = left ? __builtin_ctz(left) : a;
                left &= left - 1;
                const Ray4 *r = &SPOT(rays, a), *s = &SPOT(rays, b);
                F8 o[3], d[3];
                for (int k = 0; k < 3; k++) { two(&r->o[k], &s->o[k], &o[k]); two(&r->d[k], &s->d[k], &d[k]); o[k] -= c[k]; }
                const F8 p0 = d[1] * f[2] - d[2] * f[1], p1 = d[2] * f[0] - d[0] * f[2], p2 = d[0] * f[1] - d[1] * f[0];
                const F8 q0 = o[1] * e[2] - o[2] * e[1], q1 = o[2] * e[0] - o[0] * e[2], q2 = o[0] * e[1] - o[1] * e[0];
                const F8 det = e[0] * p0 + e[1] * p1 + e[2] * p2, inv = 1.f / det;
                const F8 t = (f[0] * q0 + f[1] * q1 + f[2] * q2) * inv, u = (o[0] * p0 + o[1] * p1 + o[2] * p2) * inv, v = (d[0] * q0 + d[1] * q1 + d[2] * q2) * inv;
                const U8 hit = (U8)(ABS8(det) >= 1e-14f) & (U8)(u >= 0.f) & (U8)(v >= 0.f) & (U8)(u + v <= 1.f) & (U8)(t > 0.f) & (U8)(t < reach);
                unsigned bits = bits_of(&hit) & (a == b ? lanes : lanes | lanes << 4);
                if (!bits) continue;
                float ts[LANES];
                memcpy(ts, &t, sizeof ts);
                for (; bits; bits &= bits - 1) {
                    const int at_ = __builtin_ctz(bits), i = at_ < 4 ? a : b;
                    Best *g = &SPOT(best, i);
                    const float far = SPOT(ts, at_), came = SPOT(SPOT(into, i), l);
                    if (q->how == BUNCH_ANY) {
                        // One whose box begins beyond the end may be met or not.
                        if (came <= reach) { g->any = true; on &= ~(1u << i); } else g->maybe = true;
                    } else if (far < g->best) {
                        // The one that was nearest is the next now.
                        if (g->best < reach) g->next = g->best;
                        g->best = far; g->into = came; g->id = SPOT(y->ids, at_ & 3); g->maybe = false;
                        SPOT(rays, i).room = _mm_set1_ps(far * 1.01f + g->slack);
                        nearer = true;
                    } else if (far == g->best) { g->maybe = true; g->into = leastf(g->into, came); } else g->next = leastf(g->next, far);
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
