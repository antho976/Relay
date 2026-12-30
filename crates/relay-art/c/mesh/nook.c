// The few triangles round a place, laid side by side: light under a skin takes some twenty short ways in one spot, and each went down the whole tree from its top.
#include <float.h>
#include "mesh/bvh.h"

typedef float F16 __attribute__((vector_size(64)));
typedef uint32_t U16 __attribute__((vector_size(64)));
enum { AT_ONCE = 16, STACK = 192 };
_Static_assert(NOOK % AT_ONCE == 0, "a nook is looked at sixteen at a time");
#define SO16(x) ((x) - (F16){0.f})

bool wide_nook(const Wide *w, V3 mid, float reach, Nook *out) {
    out->n = 0; out->mid = mid; out->reach = 0.f;
    if (!w->leaves.n) { out->reach = reach; return true; }
    float lo[3], hi[3];
    // Wider than it says by more than the numbers of a ray's end can be off.
    for (int k = 0; k < 3; k++) { const float more = reach * 1.01f + fabsf(mid.c[k]) * 1e-6f; lo[k] = mid.c[k] - more; hi[k] = mid.c[k] + more; }
    UNMADE uint32_t stack[STACK];
    stack[0] = 0;
    for (size_t sp = 1; sp;) {
        const Node4 *x = &AT(w->nodes, SPOT(stack, --sp));
        for (int l = 0; l < 4; l++) {
            const uint32_t c = x->child[l];
            if (c == NO_CHILD) continue;
            bool off = false;
            for (int k = 0; k < 3; k++) off |= !(x->lo[k].c[l] <= hi[k]) | !(x->hi[k].c[l] >= lo[k]);
            if (off) continue;
            if (!(c & LEAF_BIT)) { SPOT(stack, sp) = c; sp++; continue; }
            const Leaf4 *y = &AT(w->leaves, c & WHICH_LEAF);
            for (uint32_t i = 0; i < (c >> 28 & 7); i++) {
                for (int k = 0; k < 3; k++) {
                    const float a = y->corner[k].c[i], e = y->edges[0][k].c[i], f = y->edges[1][k].c[i], from = leastf(a, leastf(a + e, a + f)), to = mostf(a, mostf(a + e, a + f)), hair = (to - from) * 1e-5f;
                    off |= from - hair > hi[k] || to + hair < lo[k];
                }
                if (off) { off = false; continue; }
                if (out->n == NOOK) return false;
                const size_t at = out->n++;
                for (int k = 0; k < 3; k++) { SPOT(out->corner[k], at) = y->corner[k].c[i]; for (int e = 0; e < 2; e++) SPOT(out->edges[e][k], at) = y->edges[e][k].c[i]; }
                SPOT(out->ids, at) = y->ids[i];
            }
        }
    }
    // What is behind the last is met by none: it has no size.
    for (size_t at = out->n; at % AT_ONCE; at++) for (int k = 0; k < 3; k++) SPOT(out->corner[k], at) = SPOT(out->edges[0][k], at) = SPOT(out->edges[1][k], at) = 0.f;
    out->reach = reach;
    return true;
}
bool nook_holds(const Nook *a, V3 o, V3 d, float far) {
    const V3 p = sub(o, a->mid), q = add(p, mul(d, far));
    const float r = a->reach * a->reach;
    return a->reach > 0.f && dot(p, p) <= r && dot(q, q) <= r;
}
int nook_first(const Nook *a, V3 o, V3 d, float far, Sees sees, void *of, Met *out) {
    static const float HAIR = 1e-6f;                      // as wide.c has it, and all the sums too: the same numbers come out
    int any = 0;
    for (size_t from = 0; from < a->n; from += AT_ONCE) {
        F16 s[3], e[3], f[3], p[3], q[3];
        for (int k = 0; k < 3; k++) {
            F16 c;
            memcpy(&c, a->corner[k] + from, sizeof c); memcpy(&e[k], a->edges[0][k] + from, sizeof c); memcpy(&f[k], a->edges[1][k] + from, sizeof c);
            s[k] = o.c[k] - c;
        }
        for (int k = 0; k < 3; k++) { const int i = (k + 1) % 3, j = (k + 2) % 3; p[k] = d.c[i] * f[j] - d.c[j] * f[i]; q[k] = s[i] * e[j] - s[j] * e[i]; }
        const F16 det = e[0] * p[0] + e[1] * p[1] + e[2] * p[2], inv = 1.f / det;
        const F16 t = (f[0] * q[0] + f[1] * q[1] + f[2] * q[2]) * inv, u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) * inv, v = (d.c[0] * q[0] + d.c[1] * q[1] + d.c[2] * q[2]) * inv;
        const U16 on = (U16)(u >= -HAIR) & (U16)(v >= -HAIR) & (U16)(u + v <= 1.f + HAIR) & (U16)(t > 0.f) & (U16)(t <= far);
        uint32_t is[AT_ONCE], one = 0;
        memcpy(is, &on, sizeof is);
        for (int l = 0; l < AT_ONCE; l++) one |= is[l];
        if (!one) continue;
        float ts[AT_ONCE], us[AT_ONCE], vs[AT_ONCE];
        memcpy(ts, &t, sizeof ts); memcpy(us, &u, sizeof us); memcpy(vs, &v, sizeof vs);
        for (size_t l = 0; l < AT_ONCE; l++) {
            if (!is[l]) continue;
            // Two as near as each other: which of them it is goes by the order of the tree.
            if (any && ts[l] == out->t) return -1;
            if (!(ts[l] < far)) continue;
            const Met m = {ts[l], us[l], vs[l], SPOT(a->ids, from + l)};
            if (!sees(of, &m)) continue;
            *out = m; far = m.t; any = 1;
        }
    }
    return any;
}
