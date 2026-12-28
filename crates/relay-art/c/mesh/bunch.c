// Many rays at once, out of one point or from near one another: all go down the tree of fours together, and each box and triangle is held against eight of them at a time.
#include <float.h>
#include <xmmintrin.h>
#include "base/eight.h"
#include "mesh/bvh.h"

#define LESS8(a, b) ({ F8 p_ = (a), q_ = (b); PICK(p_ < q_, p_, q_); })
#define MORE8(a, b) ({ F8 p_ = (a), q_ = (b); PICK(p_ > q_, p_, q_); })
enum { STACK = 192, HALVES = FAN / LANES };
_Static_assert(FAN == 16, "a lane for each ray");

/// Which lanes are all ones, as bits.
HOT unsigned bits_of(const U8 *m) {
    __m128 x[2];
    memcpy(x, m, sizeof x);
    return (unsigned)(_mm_movemask_ps(x[0]) | _mm_movemask_ps(x[1]) << 4);
}
HOT float most_of(const F8 *x) {
    __m128 l[2], a;
    memcpy(l, x, sizeof l);
    a = _mm_max_ps(l[0], l[1]);
    a = _mm_max_ps(a, _mm_movehl_ps(a, a));
    return _mm_cvtss_f32(_mm_max_ss(a, _mm_shuffle_ps(a, a, 1)));
}

typedef struct { uint32_t child; float far2; } Way;
/// What each of eight rays knows: its way, one over it and where it comes from by that, how far and with how much room it still looks (`on`: if it does);
/// how far its nearest triangle is and which, where the ray came into the box of that one's leaf, and how far the next nearest is.
typedef struct { P8 o, d, per, from; F8 slack, room, best, into, next; U8 on, id, maybe; } Rays8;
/// `apart`: each ray has a point of its own in `o`; else the first is all's.
typedef struct { const Wide *w; const V3 *o; bool apart; const V3 *dirs; size_t n; float reach; BunchHow how; Hit *out; unsigned odd; } Asked;

/// Which triangle `wide_ray` ends with hangs on its order in one case only: when the box of the nearest one's leaf is come into, by the last bits,
/// behind another triangle that is met. Every box a ray may come into before its nearest is gone through here, with room for those last bits, so
/// that other one is `next`, and such a ray is `odd`.
HOT void went(Asked *q, const bool apart) {
    const Wide *w = q->w;
    const V3 o = q->o[0];
    V3 least_ = o, most3 = o;
    if (apart) for (size_t i = 1; i < q->n; i++) { least_ = lower(least_, q->o[i]); most3 = upper(most3, q->o[i]); }
    const float reach = q->reach;
    Rays8 rays[HALVES] = {0};
    const size_t halves = q->n > LANES ? 2 : 1;
    for (size_t i = 0; i < q->n; i++) { Rays8 *r = &SPOT(rays, i / LANES); for (int k = 0; k < 3; k++) { r->d.c[k][i % LANES] = q->dirs[i].c[k]; r->o.c[k][i % LANES] = q->o[apart ? i : 0].c[k]; } r->on[i % LANES] = UINT32_MAX; }
    for (size_t g = 0; g < halves; g++) {
        Rays8 *r = &SPOT(rays, g);
        for (int k = 0; k < 3; k++) {
            const F8 big = (F8)(((U8)r->d.c[k] & 0x80000000u) | (U8)ALL8(1e30f));
            r->per.c[k] = PICK(ABS8(r->d.c[k]) > 1e-30f, 1.f / r->d.c[k], big);
            r->from.c[k] = r->o.c[k] * r->per.c[k];
            r->slack = MORE8(r->slack, ABS8(r->per.c[k]) * ((mostf(fabsf(least_.c[k]), fabsf(most3.c[k])) + reach) * 1e-6f));
        }
        r->best = ALL8(reach);
        r->next = ALL8(FLT_MAX);
        r->room = r->best * 1.01f + r->slack;
    }
    float far2 = reach * reach * 1.02f;
    const __m128 at[3] = {_mm_set1_ps(least_.c[0]), _mm_set1_ps(least_.c[1]), _mm_set1_ps(least_.c[2])}, till[3] = {_mm_set1_ps(most3.c[0]), _mm_set1_ps(most3.c[1]), _mm_set1_ps(most3.c[2])};
    Way stack[STACK];
    size_t sp = 1;
    stack[0] = (Way){0, 0.f};
    while (sp) {
        const Way top = SPOT(stack, --sp);
        if (top.far2 > far2) continue;
        const Node4 *x = &AT(w->nodes, top.child);
        // How far each box is, squared.
        __m128 sum = _mm_setzero_ps();
        for (int k = 0; k < 3; k++) {
            const __m128 off = _mm_max_ps(_mm_max_ps(_mm_sub_ps(_mm_loadu_ps(x->lo[k].c), till[k]), _mm_sub_ps(at[k], _mm_loadu_ps(x->hi[k].c))), _mm_setzero_ps());
            sum = _mm_add_ps(sum, _mm_mul_ps(off, off));
        }
        Lanes away;
        _mm_storeu_ps(away.c, sum);
        int kids[4];
        size_t n = 0;
        for (int l = 0; l < 4; l++) {
            if (x->child[l] == NO_CHILD || away.c[l] > far2) continue;
            size_t j = n++;
            for (; j && away.c[kids[j - 1]] > away.c[l]; j--) kids[j] = kids[j - 1];
            kids[j] = l;
        }
        Way inner[4];
        size_t m = 0;
        for (size_t h = 0; h < n; h++) {
            const int l = kids[h];
            if (away.c[l] > far2) continue;
            F8 into[HALVES];
            U8 in[HALVES];
            unsigned some = 0;
            for (size_t g = 0; g < halves; g++) {
                const Rays8 *r = &SPOT(rays, g);
                F8 t0 = ALL8(0.f), t1 = ALL8(FLT_MAX);
                for (int k = 0; k < 3; k++) {
                    const F8 a = x->lo[k].c[l] * r->per.c[k] - r->from.c[k], c = x->hi[k].c[l] * r->per.c[k] - r->from.c[k];
                    t0 = MORE8(LESS8(a, c), t0);
                    t1 = LESS8(MORE8(a, c), t1);
                }
                SPOT(into, g) = t0;
                SPOT(in, g) = (U8)(t0 <= t1) & (U8)(t0 <= r->room) & r->on;
                some |= (bits_of(&SPOT(in, g)) != 0) << g;
            }
            if (!some) continue;
            const uint32_t child = x->child[l];
            if (!(child & LEAF_BIT)) { SPOT(inner, m) = (Way){child, away.c[l]}; m++; continue; }
            const Leaf4 *y = &AT(w->leaves, child & WHICH_LEAF);
            bool nearer = false;
            for (uint32_t i = 0; i < (child >> 28 & 7) && i < 4; i++) {
                V3 a, e, f;
                for (int k = 0; k < 3; k++) { a.c[k] = y->corner[k].c[i]; e.c[k] = y->edges[0][k].c[i]; f.c[k] = y->edges[1][k].c[i]; }
                const V3 s = sub(o, a), t_ = cross(s, e);
                const float up = dot(f, t_);
                for (size_t g = 0; g < halves; g++) {
                    if (!(some >> g & 1)) continue;
                    Rays8 *r = &SPOT(rays, g);
                    const P8 *d = &r->d;
                    const F8 p0 = d->c[1] * f.c[2] - d->c[2] * f.c[1], p1 = d->c[2] * f.c[0] - d->c[0] * f.c[2], p2 = d->c[0] * f.c[1] - d->c[1] * f.c[0];
                    const F8 det = e.c[0] * p0 + e.c[1] * p1 + e.c[2] * p2, inv = 1.f / det;
                    F8 t, u, v;
                    if (apart) {
                        const F8 s0 = r->o.c[0] - a.c[0], s1 = r->o.c[1] - a.c[1], s2 = r->o.c[2] - a.c[2];
                        const F8 q0 = s1 * e.c[2] - s2 * e.c[1], q1 = s2 * e.c[0] - s0 * e.c[2], q2 = s0 * e.c[1] - s1 * e.c[0];
                        t = (f.c[0] * q0 + f.c[1] * q1 + f.c[2] * q2) * inv;
                        u = (s0 * p0 + s1 * p1 + s2 * p2) * inv;
                        v = (d->c[0] * q0 + d->c[1] * q1 + d->c[2] * q2) * inv;
                    } else {
                        t = up * inv;
                        u = (s.c[0] * p0 + s.c[1] * p1 + s.c[2] * p2) * inv;
                        v = (d->c[0] * t_.c[0] + d->c[1] * t_.c[1] + d->c[2] * t_.c[2]) * inv;
                    }
                    const U8 hit = SPOT(in, g) & (U8)(ABS8(det) >= 1e-14f) & (U8)(u >= 0.f) & (U8)(v >= 0.f) & (U8)(u + v <= 1.f) & (U8)(t > 0.f) & (U8)(t < reach);
                    if (!bits_of(&hit)) continue;
                    if (q->how == BUNCH_ANY) {
                        // One whose box begins beyond the end may be met or not.
                        const U8 sure = hit & (U8)(SPOT(into, g) <= reach);
                        r->id |= sure;
                        r->maybe |= hit;
                        r->on &= ~sure;
                        SPOT(in, g) &= ~sure;
                        continue;
                    }
                    const F8 t0 = SPOT(into, g);
                    const U8 first = hit & (U8)(t < r->best), like = hit & (U8)(t == r->best), later = hit & (U8)(t > r->best);
                    // The one that was nearest is the next now.
                    r->next = PICK(first & (U8)(r->best < reach), r->best, PICK(later, LESS8(t, r->next), r->next));
                    r->maybe = (r->maybe & ~first) | like;
                    r->into = PICK(first, t0, PICK(like, LESS8(t0, r->into), r->into));
                    r->id = (r->id & ~first) | (first & y->ids[i]);
                    r->best = PICK(first, t, r->best);
                    r->room = r->best * 1.01f + r->slack;
                    nearer = true;
                }
            }
            if (q->how == BUNCH_ANY) {
                unsigned on = 0;
                for (size_t g = 0; g < halves; g++) on |= bits_of(&rays[g].on);
                if (!on) { sp = m = 0; break; }
            } else if (nearer) {
                float most_ = 0.f;
                for (size_t g = 0; g < halves; g++) { const F8 far = (F8)((U8)rays[g].best & rays[g].on); most_ = mostf(most_, most_of(&far)); }
                far2 = most_ * most_ * 1.02f;
            }
        }
        while (m) { SPOT(stack, sp) = inner[--m]; sp++; }
    }
    for (size_t i = 0; i < q->n; i++) {
        const Rays8 *r = &SPOT(rays, i / LANES);
        const size_t l = i % LANES;
        const float t = r->best[l];
        bool odd;
        if (q->how == BUNCH_ANY) {
            q->out[i] = (Hit){r->id[l] ? 0.f : FLT_MAX, 0};
            odd = r->maybe[l] && !r->id[l];
        } else {
            q->out[i] = (Hit){t < reach ? t : FLT_MAX, r->id[l]};
            odd = (r->into[l] > t && r->next[l] < r->into[l]) || (q->how == BUNCH_WHICH && r->maybe[l]);
        }
        q->odd |= (unsigned)odd << i;
    }
}
HOT void wide_bunch_all_body(Asked *q) { if (q->apart) went(q, true); else went(q, false); }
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
