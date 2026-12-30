// See blank.h. All of it errs one way: a square is blank only where it is sure to be.
#include <float.h>
#include "render/blank.h"

/// Pixels a ray may lie outside its own (one, by `shoot_tent`), and another for what the numbers lose on the way.
#define ROUND 2.f
/// So many boxes are looked at and no more: past them it costs what it saves.
enum { LOOKS = 1 << 18, DEEP = 192 };

typedef struct { const Eye *eye; float size[2]; Blank *to; size_t left, looks; bool lost; } Marks;
/// Where a point is in the picture, in pixels; false: it is not surely before the eye.
static bool seen(const Marks *w, V3 p, float out[2]) {
    const V3 q = sub(p, w->eye->at);
    if (!w->eye->flat && !(-dot(q, w->eye->back) > 1e-4f * (fabsf(q.c[0]) + fabsf(q.c[1]) + fabsf(q.c[2])) + 1e-9f)) return false;
    eye_saw(w->eye, p, out);
    for (int k = 0; k < 2; k++) out[k] *= w->size[k];
    return fabsf(out[0]) < 1e7f && fabsf(out[1]) < 1e7f;
}
/// The squares some places reach, `lo` to `hi`, not past the picture; false where they reach none.
typedef struct { size_t lo[2], hi[2]; } Squares;
static bool squares(const Marks *w, const float (*p)[2], int n, Squares *out) {
    const size_t most_[2] = {w->to->wide - 1, w->to->high - 1};
    for (int k = 0; k < 2; k++) {
        float lo = FLT_MAX, hi = -FLT_MAX;
        for (int i = 0; i < n; i++) { lo = leastf(lo, p[i][k]); hi = mostf(hi, p[i][k]); }
        lo = floorf((lo - ROUND) / (float)BLANK_SIDE); hi = floorf((hi + ROUND) / (float)BLANK_SIDE);
        if (hi < 0.f || lo > (float)most_[k]) return false;
        out->lo[k] = lo > 0.f ? (size_t)lo : 0;
        out->hi[k] = hi < (float)most_[k] ? (size_t)hi : most_[k];
    }
    return true;
}
static void mark(Marks *w, size_t x, size_t y) { uint8_t *at = &AT(w->to->of, y * w->to->wide + x); w->left -= *at; *at = 0; }
static bool any_left(const Marks *w, const Squares *q) {
    for (size_t y = q->lo[1]; y <= q->hi[1]; y++) for (size_t x = q->lo[0]; x <= q->hi[0]; x++) if (AT(w->to->of, y * w->to->wide + x)) return true;
    return false;
}
/// The squares a triangle reaches, by its three sides: a long thin one lies aslant in far more of them than it touches.
static void mark_tri(Marks *w, const V3 at[3]) {
    float p[3][2];
    Squares q;
    for (int i = 0; i < 3; i++) if (!seen(w, at[i], p[i])) { w->lost = true; return; }
    if (!squares(w, p, 3, &q)) return;
    const float all = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1]);
    const bool some = fabsf(all) > 1e-3f;                       // else it is a line, and its box will do
    for (size_t y = q.lo[1]; y <= q.hi[1]; y++) for (size_t x = q.lo[0]; x <= q.hi[0]; x++) {
        const float lo[2] = {(float)(x * BLANK_SIDE) - ROUND, (float)(y * BLANK_SIDE) - ROUND}, hi[2] = {lo[0] + (float)BLANK_SIDE + 2.f * ROUND, lo[1] + (float)BLANK_SIDE + 2.f * ROUND};
        bool in = true;
        for (int i = 0; some && in && i < 3; i++) {
            // How far in from a side that corner of the square lies which is farthest in.
            const float *a = p[i], *b = p[(i + 1) % 3], turn = all > 0.f ? 1.f : -1.f, nx = -(b[1] - a[1]) * turn, ny = (b[0] - a[0]) * turn;
            const float far = nx * ((nx > 0.f ? hi[0] : lo[0]) - a[0]) + ny * ((ny > 0.f ? hi[1] : lo[1]) - a[1]);
            in = far >= -1e-3f * (fabsf(nx) + fabsf(ny));
        }
        if (in) mark(w, x, y);
    }
}
static V3 put_(const Put34 *by, V3 p) { return by ? put_point(by, p) : p; }
/// What hangs under a node, put where `by` has it.
static void mark_under(Marks *w, const Wide *t, uint32_t from, const Put34 *by) {
    uint32_t stack[DEEP];
    size_t n = 1;
    stack[0] = from;
    if (!t->leaves.n) return;
    while (n && w->left && !w->lost) {
        const Node4 *x = &AT(t->nodes, SPOT(stack, --n));
        if (++w->looks > LOOKS) { w->lost = true; return; }
        for (int l = 0; l < 4; l++) {
            const uint32_t child = x->child[l];
            if (child == NO_CHILD) continue;
            float p[8][2];
            bool all = true;
            Squares q;
            for (int c = 0; c < 8; c++) all &= seen(w, put_(by, v3((c & 1 ? x->hi : x->lo)[0].c[l], (c & 2 ? x->hi : x->lo)[1].c[l], (c & 4 ? x->hi : x->lo)[2].c[l])), p[c]);
            if (all) {
                if (!squares(w, p, 8, &q) || !any_left(w, &q)) continue;
                if (q.lo[0] == q.hi[0] && q.lo[1] == q.hi[1]) { mark(w, q.lo[0], q.lo[1]); continue; }
            }
            if (!(child & LEAF_BIT)) { if (n == DEEP) { w->lost = true; return; } stack[n++] = child; continue; }
            const Leaf4 *y = &AT(t->leaves, child & WHICH_LEAF);
            for (uint32_t i = 0; i < (child >> 28 & 7) && !w->lost; i++) {
                V3 at[3];
                for (int k = 0; k < 3; k++) { at[0].c[k] = y->corner[k].c[i]; at[1].c[k] = at[0].c[k] + y->edges[0][k].c[i]; at[2].c[k] = at[0].c[k] + y->edges[1][k].c[i]; }
                for (int c = 0; c < 3; c++) at[c] = put_(by, at[c]);
                mark_tri(w, at);
            }
        }
    }
}

Blank blank_new(Mem *m, const RenderScene *s, const Eye *eye, const uint32_t size[2], const Rules *rules) {
    Blank o = {0};
    if (rules->every || rules->world || s->catch_.is || s->hair || s->wide || s->glows || s->air || s->goes.is || eye->goes || eye->lens > 0.f || !size[0] || !size[1]) return o;
    for (size_t i = 0; i < s->lights.list.n; i++) if (s->lights.list.p[i].seen && !s->lights.list.p[i].ghost) return o;
    o.wide = (size[0] + BLANK_SIDE - 1) / BLANK_SIDE;
    o.high = (size[1] + BLANK_SIDE - 1) / BLANK_SIDE;
    SIZED(m, o.of, o.wide * o.high);
    FILL(o.of, 1);
    Marks w = {.eye = eye, .size = {(float)size[0], (float)size[1]}, .to = &o, .left = o.of.n};
    mark_under(&w, &s->tree, 0, NULL);
    for (size_t i = 0; i < s->crowd.parts.n && w.left && !w.lost; i++) {
        const CrowdPut *p = &AT(s->crowd.put, AT(s->crowd.parts, i).v[0]);
        mark_under(&w, &AT(s->crowd.kinds, p->kind).tree, AT(s->crowd.parts, i).v[1], &p->out);
    }
    if (w.lost || !w.left) o = (Blank){0};
    return o;
}
