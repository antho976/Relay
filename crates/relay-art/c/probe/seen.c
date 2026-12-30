// What of a shape somebody who goes round it sees from its wrong side: a game draws most faces from one side only, so there one looks through it.
// That, and not that an edge is open, is what a hole, a leaf or a turned face does wrong: most open ends are buried in another part or lie below.
#include <float.h>
#include "probe/probe.h"

enum { SIDE = 128, ROUND = 8, HIGH = 3, VIEWS = ROUND * HIGH + 1 };
/// How often the tree is looked at in one view: many times what a million triangles take. Where thousands lie in one place it ends sooner, with what was seen.
static const size_t LOOKS = 6000000;
static const float LIFT[HIGH] = {3.f, 28.f, 55.f};
typedef struct { const ProbeFile *f; const ProbeForm *o; Wide tree; float near_; } Eye;
typedef struct { Mem mem; ProbeWrongs l; Ids right; size_t shown; float cell; } Look;
LIST(Look, Looks);
typedef struct { Eye e; Looks all; } Eyes;
static const ProbeMat *mat_at(const Eye *e, uint32_t t) {
    const uint32_t i = AT(e->f->parts, AT(e->f->part, AT(e->o->tri, t))).mat;
    return i < e->f->mats.n ? &e->f->mats.p[i] : NULL;
}
typedef struct { const Eye *e; V3 way; } Ask;
static bool drawn(const Eye *e, uint32_t t, V3 way) { const ProbeMat *m = mat_at(e, t); return (m && m->both) || dot(face_way(&e->o->mesh, t), way) < 0.f; }
static bool shows(void *of, const Met *h) { const Ask *a = of; return drawn(a->e, h->tri, a->way); }
/// What one sees through hides what is behind it all the same: skin and amber are said so too. Its own far side is no fault.
static bool there(void *of, const Met *h) { const Ask *a = of; const ProbeMat *m = mat_at(a->e, h->tri); return !m || !m->clear || drawn(a->e, h->tri, a->way); }
static V3 from_where(size_t v) {
    if (v == VIEWS - 1) return v3(0.f, 0.f, 1.f);
    const float up = LIFT[v / ROUND] * .01745329252f, at = ((float)(v % ROUND) + (v / ROUND % 2 ? .5f : .1f)) * (6.283185307f / (float)ROUND);
    return v3(cosf(up) * sinf(at), -cosf(up) * cosf(at), sinf(up));
}
static void look(void *of, size_t from, size_t to) {
    Eyes *all = of;
    const Eye *e = &all->e;
    for (size_t v = from; v < to; v++) {
        Look *o = &AT(all->all, v);
        const V3 back = from_where(v), way = mul(back, -1.f), side = fabsf(back.c[2]) > .999f ? v3(1.f, 0.f, 0.f) : unit(cross(v3(0.f, 0.f, 1.f), back)), up = cross(back, side);
        float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX}, far = -FLT_MAX;
        for (int c = 0; c < 8; c++) {
            const V3 p = v3(c & 1 ? e->o->hi.c[0] : e->o->lo.c[0], c & 2 ? e->o->hi.c[1] : e->o->lo.c[1], c & 4 ? e->o->hi.c[2] : e->o->lo.c[2]);
            const float x = dot(p, side), y = dot(p, up);
            lo[0] = leastf(lo[0], x); hi[0] = mostf(hi[0], x); lo[1] = leastf(lo[1], y); hi[1] = mostf(hi[1], y);
            far = mostf(far, dot(p, back));
        }
        const float cell = mostf(hi[0] - lo[0], hi[1] - lo[1]) / (float)SIDE, begin = far + .01f * e->o->big, reach = 4.f * e->o->big + begin - far;
        Ask a = {e, way};
        size_t left = LOOKS;
        o->cell = cell;
        if (!(cell > 0.f)) continue;
        for (int j = 0; j < SIDE; j++) for (int i = 0; i < SIDE; i++) {
            // Not where edges of what stands straight lie.
            const float x = lo[0] + ((float)i + .4837f) * cell, y = lo[1] + ((float)j + .5211f) * cell;
            if (!left || x > hi[0] || y > hi[1]) continue;
            const V3 p = add(add(mul(side, x), mul(up, y)), mul(back, begin));
            Met h, n;
            if (!wide_first_of(&e->tree, p, way, reach, there, &a, &left, &h) || !left) continue;
            o->shown++;
            if (drawn(e, h.tri, way)) { PUSH(&o->mem, o->right, h.tri); continue; }
            // What is drawn right behind it hides that it is not.
            if (wide_first_of(&e->tree, p, way, h.t + e->near_, shows, &a, &left, &n)) { PUSH(&o->mem, o->right, n.tri); continue; }
            if (!left) continue;
            PUSH(&o->mem, o->l, ((ProbeWrong){h.tri, (uint32_t)v, add(p, mul(way, h.t))}));
        }
    }
}
ProbeSeen probe_seen(Mem *m, const ProbeFile *f, const ProbeForm *o, unsigned threads) {
    ProbeSeen out = {0};
    Mem own;
    if (!faces_of(&o->mesh)) return out;
    mem_open(&own);
    Eyes all = {.e = {.f = f, .o = o, .near_ = .005f * o->big}};
    all.e.tree = bvh_wide(&own, &o->tree, threads);
    SIZED(&own, all.all, VIEWS);
    for (size_t v = 0; v < VIEWS; v++) { all.all.p[v] = (Look){0}; mem_open(&all.all.p[v].mem); }
    share(VIEWS, 1, threads, look, &all);
    SIZED(m, out.looks, faces_of(&o->mesh));
    FILL(out.looks, 0);
    for (size_t v = 0; v < VIEWS; v++) {
        Look *l = &all.all.p[v];
        PUSH(m, out.views, ((ProbeView){from_where(v), l->cell, l->shown}));
        for (size_t i = 0; i < l->l.n; i++) PUSH(m, out.wrong, l->l.p[i]);
        for (size_t i = 0; i < l->right.n; i++) AT(out.looks, l->right.p[i])++;
        out.shown += l->right.n + l->l.n;
        mem_close(&l->mem);
    }
    mem_close(&own);
    return out;
}
