// What lies under something comes out through it as it stands: trousers through a shirt's tail, a body through a shell. Told of any file, by its loose
// pieces, for whoever made it by a program of their own has no word from us for what is worn over what.
//
// A face is under another piece when straight out from it that one's outside is met from behind, and over it when straight in from it that outside
// is met from the front. What is meant to be over (a button, a cuff, a road) is hardly anywhere under it. What came out is an island: a patch that
// lies over, with faces of the same piece that lie under nearly all round it, and many times more of them.
//
// A sleeve sewn into an armhole comes out of it too, and is meant to: such a piece goes in with its open edge, and no more of it than lies beside that edge
// is under the other. A lining or a shirt's tail is under it all the way.
#include <float.h>
#include "probe/probe.h"

enum { LAYERS = 96, SOME = 40, LEAST_FACES = 4 };
static const float UNDER = .035f, OVER = .012f;                 // how far out and in is looked, of its longest side
static const double SMALL = 1e-5, ROUND = .7, TIMES = 6.;       // the least patch, of the longest side squared; how much of its rim is under; how much more of it is
static const float LET_IN = .025f;                              // how far from its edge a piece that is sewn into another lies under it, of the longest side
static const double LET_MOST = .35;                             // so much of what is under it may lie further in: a puffed sleeve hangs over its own seam
typedef struct { const ProbeFile *f; const ProbeForm *o; Wide tree; Flags is; Ids under, over; Floats deep; } Outs;
typedef struct { const Outs *w; uint32_t own; V3 way; bool any; } Met_;
static const ProbeMat *mat_at(const Outs *w, uint32_t t) { const uint32_t i = AT(w->f->parts, AT(w->f->part, AT(w->o->tri, t))).mat; return i < w->f->mats.n ? &w->f->mats.p[i] : NULL; }
/// The outside of another layer, and none that one sees through.
static bool outside(void *of, const Met *h) {
    const Met_ *x = of;
    const uint32_t i = AT(x->w->o->piece, h->tri);
    const ProbeMat *m = mat_at(x->w, h->tri);
    return i != x->own && AT(x->w->is, i) && !(m && (m->clear || m->cut)) && dot(unit(face_way(&x->w->o->mesh, h->tri)), x->way) > .2f;
}
static V3 middle(const Mesh *s, size_t t) { V3 p = {{0.f, 0.f, 0.f}}; for (size_t k = 0; k < 3; k++) p = add(p, AT(s->at, AT(s->corners, t * 3 + k))); return mul(p, 1.f / 3.f); }
static void which(void *of, size_t from, size_t to) {
    Outs *w = of;
    const float big = w->o->big;
    for (size_t t = from; t < to; t++) {
        AT(w->under, t) = AT(w->over, t) = PROBE_NONE;
        AT(w->deep, t) = 0.f;
        const uint32_t own = AT(w->o->piece, t);
        const V3 n = unit(face_way(&w->o->mesh, t)), p = middle(&w->o->mesh, t);
        Met h;
        if (!AT(w->is, own) || !(dot(n, n) > .5f)) continue;
        if (wide_first(&w->tree, 0, p, n, UNDER * big, outside, &(Met_){w, own, n, false}, &h)) { w->under.p[t] = AT(w->o->piece, h.tri); continue; }
        if (wide_first(&w->tree, 0, p, mul(n, -1.f), OVER * big, outside, &(Met_){w, own, n, false}, &h)) { w->over.p[t] = AT(w->o->piece, h.tri); w->deep.p[t] = h.t; }
    }
}
static bool any(void *of, const Met *h) { return h->tri != *(const uint32_t *)of; }
/// Whether one sees it from anywhere: straight out, or a little to one side of that.
static bool seen(const Outs *w, uint32_t t) {
    const V3 n = unit(face_way(&w->o->mesh, t)), a = unit(cross(n, fabsf(n.c[2]) < .9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), b = cross(n, a), p = middle(&w->o->mesh, t);
    for (int i = 0; i < 9; i++) {
        const float at = (float)i * .78539816f;
        const V3 way = i == 8 ? n : unit(add(n, mul(add(mul(a, cosf(at)), mul(b, sinf(at))), .6f)));
        Met h;
        if (!wide_first(&w->tree, 0, p, way, 3.f * w->o->big, any, &t, &h)) return true;
    }
    return false;
}
/// The larger pieces: what lies over and under is of some size, and each of ten thousand hairs or leaves comes out through something.
static size_t layers(Mem *m, Outs *w) {
    size_t n = 0;
    const ProbePieces *l = &w->o->pieces;
    float cut = 0.f;
    Floats all = {0};
    SIZED(m, w->is, l->n);
    FILL(w->is, 0);
    for (size_t i = 0; i < l->n; i++) if (l->p[i].tris >= SOME && l->p[i].area > .004 * w->o->area) PUSH(m, all, (float)l->p[i].area);
    if (all.n > LAYERS) {
        // The largest of them: the least that is still among so many.
        float lo = 0.f, hi = (float)w->o->area;
        for (int k = 0; k < 40; k++) { const float mid = (lo + hi) * .5f; size_t over = 0; for (size_t i = 0; i < all.n; i++) over += all.p[i] >= mid; if (over > LAYERS) lo = mid; else hi = mid; }
        cut = hi;
    }
    for (size_t i = 0; i < l->n; i++) if (l->p[i].tris >= SOME && l->p[i].area > .004 * w->o->area && (float)l->p[i].area >= cut) { w->is.p[i] = 1; n++; }
    return n;
}
static uint32_t face_at(const EdgeMap *e, size_t edge, size_t k) { return AT(e->corner_face, AT(e->corners, AT(e->start, edge) + k)); }
static uint32_t top(Ids up, uint32_t v) { while (AT(up, v) != v) { AT(up, v) = AT(up, AT(up, v)); v = AT(up, v); } return v; }
static const char *who(const Outs *w, uint32_t t) { const uint32_t p = AT(w->f->part, AT(w->o->tri, t)); const ProbeMat *m = mat_at(w, t); return w->f->parts.n > 1 && AT(w->f->parts, p).name ? AT(w->f->parts, p).name : m && m->name ? m->name : "a piece"; }
static const char *much_of(Mem *m, const ProbeSpot *s) { (void)m; return s->also; }

typedef struct { const Outs *w; const V3s *edge; const Ids *of; Flags near; } Beside;
static void beside(void *of, size_t from, size_t to) {
    const Beside *b = of;
    const float far = LET_IN * b->w->o->big;
    for (size_t i = from; i < to; i++) {
        const V3 p = middle(&b->w->o->mesh, AT(*b->of, i));
        bool is = false;
        for (size_t k = 0; k < b->edge->n && !is; k++) { const V3 d = sub(p, b->edge->p[k]); is = dot(d, d) < far * far; }
        b->near.p[i] = is;
    }
}
/// Whether piece `a` is let into piece `b` with an open edge of its own, as one sewn to it is.
static bool let_in(const Outs *w, uint32_t a, uint32_t b, unsigned threads) {
    const ProbeForm *o = w->o;
    Mem own;
    mem_open(&own);
    V3s edge = {0};
    Ids under = {0};
    for (size_t e = 0; e < o->edges.ends.n; e++) {
        if (AT(o->edges.start, e + 1) - AT(o->edges.start, e) != 1 || AT(o->piece, face_at(&o->edges, e, 0)) != a) continue;
        PUSH(&own, edge, mul(add(AT(o->mesh.at, o->edges.ends.p[e].v[0]), AT(o->mesh.at, o->edges.ends.p[e].v[1])), .5f));
    }
    for (size_t t = 0; t < faces_of(&o->mesh); t++) if (AT(o->piece, t) == a && AT(w->under, t) == b) PUSH(&own, under, (uint32_t)t);
    double all = 0., in = 0.;
    if (edge.n && under.n) {
        Beside x = {.w = w, .edge = &edge, .of = &under};
        SIZED(&own, x.near, under.n);
        share(under.n, 256, threads, beside, &x);
        for (size_t i = 0; i < under.n; i++) { const double area = (double)len(face_way(&o->mesh, under.p[i])); all += area; in += x.near.p[i] ? 0. : area; }
    }
    mem_close(&own);
    return all > 0. && in < LET_MOST * all;
}

static bool by_edge(const Outs *w, uint32_t a, V3 at) {
    const ProbeForm *o = w->o;
    for (size_t e = 0; e < o->edges.ends.n; e++) {
        if (AT(o->edges.start, e + 1) - AT(o->edges.start, e) != 1 || AT(o->piece, face_at(&o->edges, e, 0)) != a) continue;
        if (len(sub(AT(o->mesh.at, o->edges.ends.p[e].v[0]), at)) < 2.f * LET_IN * o->big) return true;
    }
    return false;
}

typedef struct { double area, rim, under, shows; V3 at; float deep; uint32_t face, through, faces; } Patch;
LIST(Patch, Patches);
void probe_out(Mem *m, const ProbeFile *f, const ProbeForm *o, unsigned threads, ProbeFinds *out) {
    const size_t n = faces_of(&o->mesh);
    Mem own;
    mem_open(&own);
    Outs w = {.f = f, .o = o};
    if (!n || layers(&own, &w) < 2) { mem_close(&own); return; }
    w.tree = bvh_wide(&own, &o->tree, threads);
    SIZED(&own, w.under, n);
    SIZED(&own, w.over, n);
    SIZED(&own, w.deep, n);
    share(n, 512, threads, which, &w);
    // Patches: faces side by side that lie over one and the same.
    Ids up = {0}, slot = {0};
    Patches l = {0};
    SIZED(&own, up, n);
    SIZED(&own, slot, n);
    for (size_t t = 0; t < n; t++) { up.p[t] = (uint32_t)t; slot.p[t] = PROBE_NONE; }
    for (size_t e = 0; e < o->edges.ends.n; e++) {
        const size_t many = AT(o->edges.start, e + 1) - AT(o->edges.start, e);
        for (size_t k = 1; k < many; k++) {
            const uint32_t a = face_at(&o->edges, e, 0), b = face_at(&o->edges, e, k);
            if (AT(w.over, a) == PROBE_NONE || w.over.p[a] != AT(w.over, b)) continue;
            const uint32_t x = top(up, a), y = top(up, b);
            if (x != y) AT(up, x < y ? y : x) = x < y ? x : y;
        }
    }
    for (size_t t = 0; t < n; t++) {
        if (w.over.p[t] == PROBE_NONE) continue;
        const uint32_t r = top(up, (uint32_t)t);
        if (AT(slot, r) == PROBE_NONE) { slot.p[r] = (uint32_t)l.n; PUSH(&own, l, ((Patch){.face = r, .through = w.over.p[t]})); }
        Patch *p = &AT(l, slot.p[r]);
        const double area = (double)len(face_way(&o->mesh, t));
        slot.p[t] = slot.p[r];
        p->area += area;
        p->faces++;
        p->at = add(p->at, mul(middle(&o->mesh, t), (float)area));
        if (w.deep.p[t] > p->deep) { p->deep = w.deep.p[t]; p->face = (uint32_t)t; }
    }
    for (size_t e = 0; e < o->edges.ends.n; e++) {
        const size_t many = AT(o->edges.start, e + 1) - AT(o->edges.start, e);
        const Edge ends = o->edges.ends.p[e];
        const double along = (double)len(sub(AT(o->mesh.at, ends.v[0]), AT(o->mesh.at, ends.v[1])));
        for (size_t k = 0; k < many; k++) {
            const uint32_t a = face_at(&o->edges, e, k);
            if (AT(slot, a) == PROBE_NONE) continue;
            bool rim = many == 1, below = false;
            for (size_t j = 0; j < many; j++) { const uint32_t b = face_at(&o->edges, e, j); if (j == k || AT(slot, b) == slot.p[a]) continue; rim = true; below |= AT(w.under, b) == w.over.p[a]; }
            if (rim) AT(l, slot.p[a]).rim += along;
            if (below) AT(l, slot.p[a]).under += along;
        }
    }
    // How much of a piece lies under each other one.
    typedef struct { uint32_t a, b; double area; int sewn; } Cover;
    struct { Cover *p; size_t n, cap; } covers = {0};
    for (size_t t = 0; t < n; t++) {
        if (w.under.p[t] == PROBE_NONE) continue;
        size_t k = 0;
        while (k < covers.n && !(covers.p[k].a == AT(o->piece, t) && covers.p[k].b == w.under.p[t])) k++;
        if (k == covers.n) PUSH(&own, covers, ((Cover){AT(o->piece, t), w.under.p[t], 0., -1}));
        AT(covers, k).area += (double)len(face_way(&o->mesh, t));
    }
    const double least_ = SMALL * (double)o->big * (double)o->big;
    Flags told = {0};
    SIZED(&own, told, l.n);
    for (size_t i = 0; i < l.n; i++) {
        const Patch *p = &l.p[i];
        Cover *hid = NULL;
        for (size_t k = 0; k < covers.n; k++) if (covers.p[k].a == AT(o->piece, p->face) && covers.p[k].b == p->through) hid = &covers.p[k];
        // One that reaches as far as is looked goes on past that: a hill out of a lake.
        told.p[i] = p->area >= least_ && p->faces >= LEAST_FACES && p->under >= ROUND * p->rim && hid && hid->area >= TIMES * p->area && p->deep < .95f * OVER * o->big;
        if (!told.p[i]) continue;
        if (hid->sewn < 0) hid->sewn = let_in(&w, hid->a, hid->b, threads);
        if (hid->sewn && by_edge(&w, hid->a, mul(p->at, (float)(1. / p->area)))) told.p[i] = 0;
    }
    for (size_t t = 0; t < n; t++) if (slot.p[t] != PROBE_NONE && AT(told, slot.p[t]) && seen(&w, (uint32_t)t)) AT(l, slot.p[t]).shows += (double)len(face_way(&o->mesh, t));
    // One line for each two of them, the most seen first; its places as they lie.
    typedef struct { const char *a, *b; double area; float deep; ProbeSpots at; } Two;
    struct { Two *p; size_t n, cap; } twos = {0};
    ProbeMarks marks = {.reach = .05f * o->big};
    for (size_t i = 0; i < l.n; i++) {
        const Patch *p = &l.p[i];
        if (!told.p[i] || p->shows < least_) { told.p[i] = 0; continue; }
        uint32_t under = PROBE_NONE;
        for (size_t t = 0; t < n && under == PROBE_NONE; t++) if (AT(o->piece, t) == p->through) under = (uint32_t)t;
        const char *a = who(&w, p->face), *b = who(&w, under);
        size_t k = 0;
        while (k < twos.n && !(!strcmp(twos.p[k].a, a) && !strcmp(twos.p[k].b, b))) k++;
        if (k == twos.n) PUSH(&own, twos, ((Two){a, b, 0., 0.f, {0}}));
        Two *x = &AT(twos, k);
        x->area += p->shows;
        x->deep = mostf(x->deep, p->deep);
        PUSH(m, x->at, ((ProbeSpot){mul(p->at, (float)(1. / p->area)), (float)p->shows, 1, AT(f->part, AT(o->tri, p->face)), jot_fmt(m, "%.2g cm2", p->shows * 1e4)}));
    }
    for (size_t t = 0; f->marked && t < n; t++) if (slot.p[t] != PROBE_NONE && AT(told, slot.p[t])) { Tri3 x; for (size_t k = 0; k < 3; k++) x.p[k] = AT(o->mesh.at, AT(o->mesh.corners, t * 3 + k)); PUSH(m, marks.faces, x); }
    const char *t = "";
    ProbeSpots all = {0};
    for (size_t done = 0; done < twos.n; done++) {
        size_t best = done;
        for (size_t k = done + 1; k < twos.n; k++) if (twos.p[k].area > twos.p[best].area) best = k;
        const Two x = twos.p[best];
        twos.p[best] = twos.p[done];
        twos.p[done] = x;
        const ProbeSpots g = probe_grouped(m, &x.at, 0.f);
        if (done < 4) t = jot_fmt(m, "%s%s%s comes out through %s by up to %s, %.2g cm2 seen: %s", t, done ? "; " : "", x.a, x.b, probe_mm(m, (double)x.deep), x.area * 1e4, probe_where(m, f, &g, 3, g.n > 1 ? much_of : NULL));
        for (size_t i = 0; i < x.at.n; i++) PUSH(m, all, x.at.p[i]);
    }
    if (twos.n) {
        t = twos.n > 4 ? jot_fmt(m, "%s; and %zu more such pairs", t, twos.n - 4) : jot_fmt(m, "%s", t);
        PUSH(m, *out, ((ProbeFind){"shows", false, t, "there, move what lies over it out by as much, or what lies under it in; faces nobody sees under it may go", probe_grouped(m, &all, 0.f), "m2", false, marks}));
    }
    mem_close(&own);
}
