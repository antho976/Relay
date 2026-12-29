// folk/like.h. The points are MakeHuman's and the head's own net, which both have the same order whoever they are laid out for (human/whole.c,
// `whole_like`).
#include <stdlib.h>
#include "human/head.h"
#include "human/map.h"
#include "fig/people.h"
#include "folk/like.h"

// ---- one person
static void faced(Mem *m, FolkLike *o) {
    SIZED(m, o->up, o->at.n);
    FILL(o->up, v3(0.f, 0.f, 0.f));
    for (size_t t = 0; t < o->tris.n; t++) {
        const uint32_t *v = AT(o->tris, t).v; const V3 a = AT(o->at, v[0]), n = cross(sub(AT(o->at, v[1]), a), sub(AT(o->at, v[2]), a));
        for (int k = 0; k < 3; k++) AT(o->up, v[k]) = add(AT(o->up, v[k]), n);
    }
    // The two halves were laid out each by itself: along the middle they share how they face.
    const size_t half = o->body / 2, head = (o->at.n - o->body) / 2;
    for (size_t i = 0; i < half + head; i++) {
        const size_t a = i < half ? i : o->body + i - half, b = i < half ? i + half : a + head;
        if (len(sub(AT(o->at, a), AT(o->at, b))) > 2e-4f) continue;
        const V3 both = add(AT(o->up, a), AT(o->up, b));
        AT(o->up, a) = AT(o->up, b) = both;
    }
    for (size_t v = 0; v < o->up.n; v++) o->up.p[v] = unit(o->up.p[v]);
}
bool folk_like(Mem *m, const HeadLore *l, const RHumanRecipe *who, unsigned threads, FolkLike *out, const char **why) {
    Mem own; WholeLike w; FolkLike o = {0};
    mem_open(&own);
    HumanRecipe h = fig_told(&own, who);
    const char *bad = NULL;
    if (!whole_like(&own, l, &h, threads, &w, &bad)) { *why = rig_words(m, "%s", bad); mem_close(&own); return false; }
    const uint32_t body = (uint32_t)w.skin.n, head = (uint32_t)w.head.n, first = 2 * body;
    for (int side = 0; side < 2; side++) for (size_t v = 0; v < body; v++) { const V3 p = AT(w.skin, v); PUSH(m, o.at, side ? over_x(p) : p); }
    for (int side = 0; side < 2; side++) for (size_t v = 0; v < head; v++) { const V3 p = side ? over_x(AT(w.head, v)) : AT(w.head, v); PUSH(m, o.at, w.odd ? uneven_on(&w.uneven, p) : p); }
    for (uint32_t side = 0; side < 2; side++) {
#define FACE(from, a, b, c) do { const uint32_t f_ = (from); if (side) PUSH(m, o.tris, ((Tri){{f_ + (a), f_ + (c), f_ + (b)}})); else PUSH(m, o.tris, ((Tri){{f_ + (a), f_ + (b), f_ + (c)}})); } while (0)
        for (size_t i = 0; i < w.faces.n; i++) {
            const uint32_t *f = AT(w.faces, i).v;
            if (!(AT(w.under, f[0]) && AT(w.under, f[1]) && AT(w.under, f[2]) && AT(w.under, f[3]))) continue;
            FACE(side * body, f[0], f[1], f[2]);
            FACE(side * body, f[0], f[2], f[3]);
        }
        for (size_t i = 0; i < w.tris.n; i++) { const HeadTri *t = &AT(w.tris, i); if (!t->wet) FACE(first + side * head, t->t.v[0], t->t.v[1], t->t.v[2]); }
#undef FACE
    }
    o.body = first;
    for (size_t i = 0; i < w.bones.n; i++) { SkelBone b = w.bones.p[i]; b.name = rig_words(m, "%s", b.name); if (b.on) b.on = rig_words(m, "%s", b.on); PUSH(m, o.bones, b); }
    o.eye = w.face.eye; o.ball = w.face.ball; o.cm = w.cm; o.head = body_bone(w.bones, "head");
    faced(m, &o);
    mem_close(&own);
    *out = o;
    return true;
}

// ---- the base: which of its points are asked
/// Of `from`, one in each cell of space so large.
static Ids thinned(Mem *m, V3s at, Ids from, float cell) {
    Map3 had = {0}; Ids o = {0}; Mem own;
    mem_open(&own);
    map_room(&own, &had, from.n);
    for (size_t i = 0; i < from.n; i++) {
        const V3 p = AT(at, from.p[i]); uint32_t k[3];
        for (int a = 0; a < 3; a++) k[a] = (uint32_t)(int32_t)floorf(p.c[a] / cell);
        if (map_get(&had, k[0], k[1], k[2]) != UINT32_MAX) continue;
        map_set(&own, &had, k[0], k[1], k[2], (uint32_t)i);
        PUSH(m, o, from.p[i]);
    }
    mem_close(&own);
    return o;
}
typedef struct { float d; uint32_t v; } Off;
enum { ABOUT = 24, ROUND = 72 };
/// Those of `some` that lie nearest to a place, at most `most_`, in order.
static size_t about(V3s at, Ids some, V3 p, size_t most_, Off *out) {
    size_t n = 0;
    for (size_t i = 0; i < some.n; i++) {
        const V3 d = sub(AT(at, some.p[i]), p); const float far = dot(d, d);
        if (n == most_ && !(far < out[n - 1].d)) continue;
        size_t k = n < most_ ? n++ : n - 1;
        for (; k && out[k - 1].d > far; k--) out[k] = out[k - 1];
        out[k] = (Off){far, some.p[i]};
    }
    return n;
}
FolkBase folk_base(Mem *m, const FolkLike *like, unsigned threads) {
    FolkBase o = {.like = like}; Ids all = {0}; Flags is = {0}; Mem own;
    (void)threads;
    mem_open(&own);
    SIZED(&own, is, like->at.n);
    FILL(is, 0);
    for (size_t t = 0; t < like->tris.n; t++) for (int k = 0; k < 3; k++) AT(is, like->tris.p[t].v[k]) = 1;
    for (size_t v = 0; v < is.n; v++) if (is.p[v]) PUSH(&own, all, (uint32_t)v);
    o.some = thinned(m, like->at, all, 0.0105f);
    o.nodes = thinned(m, like->at, o.some, 0.036f);
    Ids round_ = thinned(&own, like->at, o.some, 0.018f);
    for (size_t i = 0; i < o.nodes.n; i++) {
        Off near[ROUND];
        const size_t n = about(like->at, round_, AT(like->at, o.nodes.p[i]), ROUND, near);
        PUSH(m, o.from, (uint32_t)o.round.n);
        for (size_t k = 0; k < n && near[k].d < 0.10f * 0.10f; k++) PUSH(m, o.round, near[k].v);
    }
    PUSH(m, o.from, (uint32_t)o.round.n);
    mem_close(&own);
    return o;
}

// ---- what a thing goes with
typedef struct { const FolkBase *base; Ids nodes_, some; V3s at; Flags close; const Bvh *tree; FolkShare (*on)[ABOUT], (*node)[ABOUT]; uint8_t *many, *nodes; } Tying;
/// The shares of those about a place: they fall to nothing where the list ends, so that none comes or goes at once.
static size_t shared(V3s at, Ids some, V3 p, float wide, FolkShare *out) {
    Off near[ABOUT];
    const size_t n = about(at, some, p, ABOUT, near);
    if (!n) return 0;
    const float first = sqrtf(near[0].d), last = sqrtf(near[n - 1].d); float r = leastf(first * 1.3f + wide, last * 1.0001f + 1e-5f), sum = 0.f; size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        const float x = near[i].d / (r * r);
        if (x >= 1.f) break;
        const float by = (1.f - x) * (1.f - x);
        out[k++] = (FolkShare){near[i].v, by};
        sum += by;
    }
    if (!k || !(sum > 1e-12f)) { out[0] = (FolkShare){near[0].v, 1.f}; return 1; }
    for (size_t i = 0; i < k; i++) out[i].by /= sum;
    return k;
}
static void tie_some(void *of, size_t from, size_t to) {
    Tying *w = of; const FolkLike *l = w->base->like;
    for (size_t v = from; v < to; v++) {
        const V3 p = w->at.p[v]; Near near;
        w->nodes[v] = (uint8_t)shared(l->at, w->nodes_, p, 0.05f, w->node[v]);
        if (v < w->close.n && w->close.p[v] && bvh_nearest(w->tree, p, 1.f, &near)) {
            const Tri t = AT(l->tris, near.tri); const Carried c = skull_shares(near.at, t, l->at);
            for (int k = 0; k < 3; k++) w->on[v][k] = (FolkShare){t.v[k], c.by.c[k]};
            w->many[v] = 3;
        } else w->many[v] = (uint8_t)shared(l->at, w->some, p, 0.022f, w->on[v]);
    }
}
FolkTies folk_ties(Mem *m, const FolkBase *base, V3s at, Flags close, bool head, unsigned threads) {
    Mem own; FolkTies o = {0}; Bvh tree = {0}; Ids corners = {0}; size_t caps[4] = {0}; bool any = false; const FolkLike *l = base->like;
    mem_open(&own);
    for (size_t i = 0; i < close.n; i++) any |= close.p[i];
    if (any) { for (size_t t = 0; t < l->tris.n; t++) for (int k = 0; k < 3; k++) PUSH(&own, corners, l->tris.p[t].v[k]); tree = bvh_new(&own, mesh_tri3s(&own, l->at, corners), threads); }
    Ids nodes = base->nodes, some = base->some;
    if (head) {
        nodes = some = (Ids){0};
        for (size_t i = 0; i < base->nodes.n; i++) if (base->nodes.p[i] >= l->body) PUSH(&own, nodes, base->nodes.p[i]);
        for (size_t i = 0; i < base->some.n; i++) if (base->some.p[i] >= l->body) PUSH(&own, some, base->some.p[i]);
        if (!nodes.n || !some.n) { nodes = base->nodes; some = base->some; }
    }
    Tying w = {base, nodes, some, at, close, &tree, NULL, NULL, NULL, NULL};
    w.on = mem_grow(&own, NULL, &caps[0], at.n + 1, sizeof *w.on); w.node = mem_grow(&own, NULL, &caps[1], at.n + 1, sizeof *w.node);
    w.many = mem_grow(&own, NULL, &caps[2], at.n + 1, 1); w.nodes = mem_grow(&own, NULL, &caps[3], at.n + 1, 1);
    share(at.n, 64, threads, tie_some, &w);
    for (size_t v = 0; v < at.n; v++) {
        PUSH(m, o.from, (uint32_t)o.on.n); PUSH(m, o.node_from, (uint32_t)o.node.n);
        for (size_t k = 0; k < w.many[v]; k++) PUSH(m, o.on, w.on[v][k]);
        // A node is told by its place in the list of them.
        for (size_t k = 0; k < w.nodes[v]; k++) PUSH(m, o.node, w.node[v][k]);
        PUSH(m, o.close, v < close.n && close.p[v]);
    }
    PUSH(m, o.from, (uint32_t)o.on.n); PUSH(m, o.node_from, (uint32_t)o.node.n);
    Ids is = {0};
    SIZED(&own, is, l->at.n);
    FILL(is, 0);
    for (size_t i = 0; i < base->nodes.n; i++) AT(is, base->nodes.p[i]) = (uint32_t)i;
    for (size_t i = 0; i < o.node.n; i++) o.node.p[i].v = AT(is, o.node.p[i].v);
    mem_close(&own);
    return o;
}

// ---- from one to another
static V3 by3(const Folk3 *a, V3 p) { V3 o; for (int i = 0; i < 3; i++) o.c[i] = a->m[i][0] * p.c[0] + a->m[i][1] * p.c[1] + a->m[i][2] * p.c[2]; return o; }
/// The transposed inverse, times what the determinant is: which way what is moved by `a` faces.
static Folk3 faces3(const Folk3 *a) {
    Folk3 o;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) { const int i1 = (i + 1) % 3, i2 = (i + 2) % 3, k1 = (k + 1) % 3, k2 = (k + 2) % 3; o.m[i][k] = a->m[i1][k1] * a->m[i2][k2] - a->m[i1][k2] * a->m[i2][k1]; }
    return o;
}
typedef struct { const FolkBase *base; const FolkLike *to; Folk3 *by; } Going;
/// How what is round a node goes over: the turn and stretch that suits those points best, held to an even growth where they lie flat and tell nothing.
static void go_some(void *of, size_t from, size_t end) {
    const Going *w = of; const FolkBase *b = w->base;
    for (size_t i = from; i < end; i++) {
        const uint32_t a = AT(b->from, i), z = AT(b->from, i + 1); V3 p0 = {{0}}, q0 = {{0}}; float sum = 0.f;
        const V3 mid = AT(b->like->at, b->nodes.p[i]);
#define OF(k) const uint32_t v = AT(b->round, k); const V3 p = AT(b->like->at, v), q = AT(w->to->at, v); const float d = dot(sub(p, mid), sub(p, mid)), by = expf(-d / (0.055f * 0.055f))
        for (uint32_t k = a; k < z; k++) { OF(k); p0 = add(p0, mul(p, by)); q0 = add(q0, mul(q, by)); sum += by; }
        p0 = mul(p0, 1.f / mostf(sum, 1e-12f)); q0 = mul(q0, 1.f / mostf(sum, 1e-12f));
        double g[3][3] = {{0}}, h[3][3] = {{0}}, pp = 0., qq = 0.;
        for (uint32_t k = a; k < z; k++) {
            OF(k); const V3 x = sub(p, p0), y = sub(q, q0);
            for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) { g[r][c] += (double)(by * x.c[r] * x.c[c]); h[r][c] += (double)(by * y.c[r] * x.c[c]); }
            pp += (double)(by * dot(x, x)); qq += (double)(by * dot(y, y));
        }
#undef OF
        const double even = pp > 1e-14 ? within(sqrt(qq / pp), 0.4, 2.) : 1., hold = 0.12 * pp + 1e-9;
        for (int r = 0; r < 3; r++) { g[r][r] += hold; h[r][r] += hold * even; }
        const double c00 = g[1][1] * g[2][2] - g[1][2] * g[2][1], c01 = g[1][2] * g[2][0] - g[1][0] * g[2][2], c02 = g[1][0] * g[2][1] - g[1][1] * g[2][0], det = g[0][0] * c00 + g[0][1] * c01 + g[0][2] * c02;
        const double v[3][3] = {{c00, g[0][2] * g[2][1] - g[0][1] * g[2][2], g[0][1] * g[1][2] - g[0][2] * g[1][1]}, {c01, g[0][0] * g[2][2] - g[0][2] * g[2][0], g[0][2] * g[1][0] - g[0][0] * g[1][2]}, {c02, g[0][1] * g[2][0] - g[0][0] * g[2][1], g[0][0] * g[1][1] - g[0][1] * g[1][0]}};
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) { double s = 0.; for (int k = 0; k < 3; k++) s += h[r][k] * v[k][c]; w->by[i].m[r][c] = det > 1e-30 ? (float)(s / det) : r == c; }
    }
}
FolkGoes folk_goes(Mem *m, const FolkBase *base, const FolkLike *to, unsigned threads) {
    FolkGoes o = {.base = base, .to = to};
    if (to->at.n != base->like->at.n) give_up("two people whose skins are not of the same points");
    SIZED(m, o.by, base->nodes.n);
    Going w = {base, to, o.by.p};
    share(o.by.n, 32, threads, go_some, &w);
    return o;
}
static Folk3 mixed(const FolkGoes *g, const FolkTies *t, size_t v) {
    Folk3 o = {{{0}}};
    for (uint32_t k = AT(t->node_from, v); k < AT(t->node_from, v + 1); k++) { const FolkShare s = t->node.p[k]; const Folk3 *x = &AT(g->by, s.v); for (int i = 0; i < 9; i++) o.m[i / 3][i % 3] += x->m[i / 3][i % 3] * s.by; }
    return o;
}
typedef struct { const FolkGoes *g; const FolkTies *t; V3s at; V3 *out, *under; } Onto;
static void onto_some(void *of, size_t from, size_t to) {
    const Onto *w = of; const FolkLike *a = w->g->base->like, *b = w->g->to;
    for (size_t v = from; v < to; v++) {
        V3 was = {{0}}, now = {{0}}; const Folk3 by = mixed(w->g, w->t, v);
        for (uint32_t k = AT(w->t->from, v); k < AT(w->t->from, v + 1); k++) { const FolkShare s = w->t->on.p[k]; was = add(was, mul(AT(a->at, s.v), s.by)); now = add(now, mul(AT(b->at, s.v), s.by)); }
        w->out[v] = add(now, by3(&by, sub(w->at.p[v], was)));
        if (w->under) w->under[v] = now;
    }
}
V3s folk_onto(Mem *m, const FolkGoes *g, const FolkTies *t, V3s at, V3s *under, unsigned threads) {
    V3s o = {0};
    if (t->from.n != at.n + 1) give_up("points that were not tied");
    SIZED(m, o, at.n);
    if (under) { *under = (V3s){0}; SIZED(m, *under, at.n); }
    Onto w = {g, t, at, o.p, under ? under->p : NULL};
    share(at.n, 256, threads, onto_some, &w);
    return o;
}
V3 folk_up(const FolkGoes *g, const FolkTies *t, size_t v, V3 n) {
    if (AT(t->close, v)) {
        V3 a = {{0}}, b = {{0}};
        for (uint32_t k = AT(t->from, v); k < AT(t->from, v + 1); k++) { const FolkShare s = t->on.p[k]; a = add(a, mul(AT(g->base->like->up, s.v), s.by)); b = add(b, mul(AT(g->to->up, s.v), s.by)); }
        a = unit(a); b = unit(b);
        return dot(a, b) > -0.5f ? unit(quat_leant(a, b, n)) : n;
    }
    const Folk3 by = mixed(g, t, v), way = faces3(&by); const V3 o = unit(by3(&way, n));
    return len(o) > 0.5f ? o : n;
}
