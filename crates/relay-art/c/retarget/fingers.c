// Where a hand's fingers are, by its shape alone. From its wrist on, whatever sticks out has a tip that is further off than all about it, and goes on
// by itself until it meets the rest: five such are a thumb and four fingers. The thumb leaves the palm first; the others follow as they lie beside it.
#include <float.h>
#include <stdlib.h>
#include "retarget/in.h"

typedef struct { uint32_t far, i; } Far;
LIST(Far, Fars);
typedef struct { uint32_t tip, root; } Out;               // where it ends, and how far off it leaves the hand
LIST(Out, Outs);
static int further(const void *a, const void *b) { const Far *x = a, *y = b; return x->far != y->far ? (x->far < y->far) - (x->far > y->far) : (x->i > y->i) - (x->i < y->i); }
static uint32_t top_of(Ids up, uint32_t i) { while (AT(up, i) != i) { AT(up, i) = AT(up, AT(up, i)); i = up.p[i]; } return i; }

bool retarget_fingers(Mem *m, const Mesh *mesh, V3 wrist, V3 way, float tall, FitFinger out[5]) {
    const Mesh all = mesh_triangulate(m, mesh); Tris hand = {0}; Box3 b = {.lo = {{FLT_MAX, FLT_MAX, FLT_MAX}}, .hi = {{-FLT_MAX, -FLT_MAX, -FLT_MAX}}}; Crust c;
    for (size_t i = 0; i + 2 < all.corners.n; i += 3) {
        bool in = true;
        for (size_t k = 0; k < 3; k++) { const V3 o = sub(AT(all.at, all.corners.p[i + k]), wrist); in &= dot(o, way) > 0.f && len(o) < 0.16f * tall; }
        if (!in) continue;
        PUSH(m, hand, ((Tri){{all.corners.p[i], all.corners.p[i + 1], all.corners.p[i + 2]}}));
        for (size_t k = 0; k < 3; k++) for (int x = 0; x < 3; x++) { const float v = all.at.p[all.corners.p[i + k]].c[x]; b.lo.c[x] = leastf(b.lo.c[x], v); b.hi.c[x] = mostf(b.hi.c[x], v); }
    }
    if (hand.n < 60) return false;
    const Mesh one = mesh_of_tris(m, all.at, hand);
    if (!retarget_crust(m, &one, b, 0.0017f * tall, &c)) return false;
    // ---- how far off each is, from the wrist
    Ids start = {0}, up = {0}, tip = {0}, near; Fars in = {0}; Outs found = {0};
    for (size_t i = 0; i < c.at.n; i++) if (dot(sub(c.at.p[i], wrist), way) < 0.012f * tall) PUSH(m, start, (uint32_t)i);
    if (!start.n) return false;
    near = retarget_along(m, &c, start);
    for (size_t i = 0; i < c.at.n; i++) { PUSH(m, up, (uint32_t)i); PUSH(m, tip, UINT32_MAX); if (near.p[i] != UINT32_MAX) PUSH(m, in, ((Far){near.p[i], (uint32_t)i})); }
    if (in.n < 100) return false;
    qsort(in.p, in.n, sizeof *in.p, further);
    // ---- from the furthest in: what meets another that reaches further ends there
    const uint32_t least = (uint32_t)(0.011f * tall / c.cell * 10.f); uint32_t last = 0;
    for (size_t k = 0; k < in.n; k++) {
        const uint32_t i = in.p[k].i; const size_t w = AT(c.where, i); const int32_t x = (int32_t)(w % (size_t)c.n[0]), y = (int32_t)(w / (size_t)c.n[0] % (size_t)c.n[1]), z = (int32_t)(w / (size_t)c.n[0] / (size_t)c.n[1]);
        tip.p[i] = i;
        for (int32_t s = 0; s < 27; s++) {
            const int32_t q[3] = {x + s % 3 - 1, y + s / 3 % 3 - 1, z + s / 9 - 1};
            if (q[0] < 0 || q[1] < 0 || q[2] < 0 || q[0] >= c.n[0] || q[1] >= c.n[1] || q[2] >= c.n[2]) continue;
            const uint32_t o = AT(c.of, ((size_t)q[2] * (size_t)c.n[1] + (size_t)q[1]) * (size_t)c.n[0] + (size_t)q[0]);
            if (o == UINT32_MAX || tip.p[o] == UINT32_MAX) continue;
            uint32_t a = top_of(up, i), d = top_of(up, o);
            if (a == d) continue;
            if (near.p[tip.p[a]] < near.p[tip.p[d]]) { const uint32_t t = a; a = d; d = t; }
            if (near.p[tip.p[d]] - in.p[k].far > least) { PUSH(m, found, ((Out){tip.p[d], in.p[k].far})); last = found.n == 1 ? in.p[k].far : last; }
            up.p[d] = a;
        }
    }
    if (found.n != 4) return false;
    PUSH(m, found, ((Out){in.p[0].i, last}));
    // ---- the middle of each, from its tip in
    size_t thumb = 0, rings[5]; V3 root[5], ends[5], mids[5][16], in_way[5]; float along_[5][16], most_ = 0.f; FitFinger got[5];
    for (size_t k = 0; k < 5; k++) {
        const Out *o = &found.p[k]; Ids from = {0}; enum { RINGS = 40 }; V3 sum[RINGS] = {0}; float many[RINGS] = {0}, far[RINGS] = {0}; size_t n = 0; V3 at[RINGS];
        PUSH(m, from, o->tip);
        const Ids d = retarget_along(m, &c, from); const uint32_t long_ = near.p[o->tip] - o->root; const float step = (float)long_ / 16.f;
        for (size_t i = 0; i < c.at.n; i++) if (near.p[i] != UINT32_MAX && near.p[i] >= o->root && d.p[i] < long_ * 11 / 10) { const size_t r = (size_t)((float)d.p[i] / step); if (r < RINGS) { sum[r] = add(sum[r], c.at.p[i]); many[r] += 1.f; } }
        while (n < 16 && many[n] > 0.f) { at[n] = mul(sum[n], 1.f / many[n]); far[n] = n ? far[n - 1] + len(sub(at[n], at[n - 1])) : 0.f; n++; }
        if (n < 8) return false;
        const V3 in_ = unit(sub(at[n - 1], at[n / 2])); ends[k] = c.at.p[o->tip];
        for (size_t r = 0; r < n; r++) { mids[k][r] = at[r]; along_[k][r] = far[r]; }
        in_way[k] = in_; rings[k] = n;
        got[k].tip = ends[k]; root[k] = at[n - 1];
        if (dot(sub(root[k], wrist), way) < dot(sub(root[thumb], wrist), way)) thumb = k;
    }
    // ---- its joints: fingers that touch part late, so how long one is goes by the hand, not by what shows
    for (size_t k = 0; k < 5; k++) most_ = mostf(most_, len(sub(ends[k], wrist)));
    for (size_t k = 0; k < 5; k++) {
        const size_t n = rings[k]; const float *far = along_[k]; const float own = len(sub(ends[k], wrist)), whole = k == thumb ? 0.8f * own : mostf(own - 0.475f * most_, 0.3f * own), share_[3] = {1.f, k == thumb ? 0.52f : 0.57f, 0.235f};
        for (int j = 0; j < 3; j++) {
            const float want = whole * share_[j]; size_t r = 1;
            while (r < n - 1 && far[r] < want) r++;
            got[k].joint[j] = want > far[n - 1] ? add(mids[k][n - 1], mul(in_way[k], want - far[n - 1])) : lerp(mids[k][r - 1], mids[k][r], withinf((want - far[r - 1]) / mostf(far[r] - far[r - 1], 1e-6f), 0.f, 1.f));
        }
    }
    // ---- which is which
    const V3 base = got[thumb].joint[2]; size_t order[4], n = 0;
    for (size_t k = 0; k < 5; k++) if (k != thumb) {
        size_t i = n++;
        for (; i && len(sub(got[order[i - 1]].joint[0], base)) > len(sub(got[k].joint[0], base)); i--) order[i] = order[i - 1];
        order[i] = k;
    }
    out[0] = got[thumb];
    for (size_t i = 0; i < 4; i++) out[i + 1] = got[order[i]];
    return true;
}
