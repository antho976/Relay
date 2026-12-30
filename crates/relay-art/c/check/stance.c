// How it stands: askew on what should be its foot, or far from its own origin; and what is gone from it when it is seen from far off.
#include <float.h>
#include "check/spoilt.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
static Tri3 tri_of(const CheckSpoilt *w, size_t t) { Tri3 o; for (size_t k = 0; k < 3; k++) o.p[k] = AT(w->s->mesh.at, AT(w->s->mesh.corners, t * 3 + k)); return o; }

/// The flat it would stand on, if most of what looks down near the ground lies in one plane and that is not the ground's.
static void askew(CheckSpoilt *w) {
    Mem *m = w->m;
    const ProbeForm *s = w->s;
    const float high = s->hi.c[2] - s->lo.c[2], upto = s->lo.c[2] + .15f * high + .05f * s->big;
    if (w->f->bones || w->f->clips) return;
    V3 way = v3(0.f, 0.f, 0.f);
    double all = 0., flat = 0.;
    for (int pass = 0; pass < 3; pass++) {
        V3 sum = v3(0.f, 0.f, 0.f);
        all = flat = 0.;
        for (size_t t = 0; t < w->way.n; t++) {
            const V3 n = AT(w->way, t);
            if (n.c[2] > -.95f) continue;
            const Tri3 c = tri_of(w, t);
            if (mostf(c.p[0].c[2], mostf(c.p[1].c[2], c.p[2].c[2])) > upto) continue;
            const float a = len(cross(sub(c.p[1], c.p[0]), sub(c.p[2], c.p[0]))) / 2.f;
            all += (double)a;
            if (pass && dot(n, way) < .99985f) continue;
            flat += (double)a;
            sum = add(sum, mul(n, a));
        }
        way = unit(sum);
    }
    const float lean = acosf(withinf(-way.c[2], -1.f, 1.f)) * 57.29578f;
    if (!(all > 0.) || flat < .75 * all || lean < .6f || lean > 12.f) return;
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    float near = FLT_MAX, far = -FLT_MAX;
    ProbeSpots l = {0};
    ProbeMarks marks = {0};
    V3 top = v3(0.f, 0.f, -FLT_MAX);
    for (size_t t = 0; t < w->way.n; t++) {
        if (dot(AT(w->way, t), way) < .99985f) continue;
        const Tri3 c = tri_of(w, t);
        if (mostf(c.p[0].c[2], mostf(c.p[1].c[2], c.p[2].c[2])) > upto) continue;
        for (int k = 0; k < 3; k++) { lo = lower(lo, c.p[k]); hi = upper(hi, c.p[k]); near = leastf(near, dot(c.p[k], way)); far = mostf(far, dot(c.p[k], way)); if (c.p[k].c[2] > top.c[2]) top = c.p[k]; }
        check_face(w, &marks, (uint32_t)t);
    }
    // One plane, and wide enough to stand on.
    if (far - near > .004f * s->big || hi.c[0] - lo.c[0] < .3f * (s->hi.c[0] - s->lo.c[0]) || hi.c[1] - lo.c[1] < .3f * (s->hi.c[1] - s->lo.c[1])) return;
    const V3 up = unit(v3(-way.c[0], -way.c[1], 0.f));
    static const char *const WAY[4] = {"+X", "+Y", "-X", "-Y"};
    const int k = fabsf(up.c[0]) > fabsf(up.c[1]) ? up.c[0] > 0.f ? 0 : 2 : up.c[1] > 0.f ? 1 : 3;
    PUSH(m, l, ((ProbeSpot){top, hi.c[2] - lo.c[2], 1, PROBE_NONE, NULL}));
    check_told(w, "tilted", F("it leans %.1f degrees: the flat it stands on is no level one, its edge at %s is %s over the ground", (double)lean, probe_at(m, top), probe_mm(m, (double)(top.c[2] - s->lo.c[2]))), F("turn it back by that much (it leans towards %s), unless it is to lie on a slope", WAY[k]), l, "m over the ground")->marks = marks;
}
static void away(CheckSpoilt *w) {
    Mem *m = w->m;
    float d2 = 0.f;
    for (int k = 0; k < 3; k++) { const float d = mostf(mostf(w->s->lo.c[k], -w->s->hi.c[k]), 0.f); d2 += d * d; }
    const float far = sqrtf(d2);
    if (far < w->s->big || w->f->bones) return;
    const V3 mid = mul(add(w->s->lo, w->s->hi), .5f);
    ProbeSpots l = {0};
    PUSH(m, l, ((ProbeSpot){mid, far, 1, PROBE_NONE, NULL}));
    check_told(w, "origin", F("all of it lies %s from its own origin, %.2g times its size: its middle is at %s", probe_mm(m, (double)far), (double)(far / w->s->big), probe_at(m, mid)), "move it to (0, 0, 0): a game turns it about that point, and puts that point where it is placed", l, "m from the origin");
}

// ---- from far off
typedef struct { const CheckSpoilt *w; const Bvh *tree; float upto; V3s at; Floats far; } Left;
static void left(void *of, size_t from, size_t to) {
    Left *x = of;
    for (size_t i = from; i < to; i++) { Near h; AT(x->far, i) = bvh_nearest(x->tree, AT(x->at, i), x->upto, &h) ? h.d : x->upto; }
}
static void far_off(CheckSpoilt *w) {
    enum { MOST_EACH = 60 };
    Mem *m = w->m;
    const ProbeFile *f = w->f;
    const ProbeForm *s = w->s;
    for (size_t i = 0; i < f->fars.n; i++) {
        // All meshes of one level together.
        const char *name = f->fars.p[i].name;
        bool before = false;
        for (size_t k = 0; k < i; k++) before = before || !strcmp(f->fars.p[k].name, name);
        if (before) continue;
        Mem own;
        mem_open(&own);
        Tri3s tris = {0};
        size_t parts = 0;
        for (size_t k = i; k < f->fars.n; k++) {
            if (strcmp(f->fars.p[k].name, name)) continue;
            const Mesh *q = &f->fars.p[k].mesh;
            parts += k == i || f->fars.p[k].of != f->fars.p[k - 1].of;
            for (size_t t = 0; t + 2 < q->corners.n; t += 3) PUSH(&own, tris, ((Tri3){{AT(q->at, AT(q->corners, t)), AT(q->at, AT(q->corners, t + 1)), AT(q->at, AT(q->corners, t + 2))}}));
        }
        const Bvh tree = bvh_new(&own, tris, w->threads);
        // Points of each loose piece: how far is what is left of it?
        Left x = {.w = w, .tree = &tree, .upto = .5f * s->big};
        Ids piece = {0}, had = {0};
        SIZED(&own, had, s->pieces.n);
        FILL(had, 0);
        for (size_t t = 0; tris.n && t < w->way.n; t++) {
            const uint32_t p = AT(s->piece, t), all = (uint32_t)AT(s->pieces, p).tris;
            const Tri3 c = tri_of(w, t);
            if (AT(had, p)++ % (all / MOST_EACH + 1)) continue;
            for (int k = 0; k < (all < 20 ? 3 : 1); k++) { PUSH(&own, x.at, all < 20 ? lerp(c.p[k], mul(add(add(c.p[0], c.p[1]), c.p[2]), 1.f / 3.f), .3f) : mul(add(add(c.p[0], c.p[1]), c.p[2]), 1.f / 3.f)); PUSH(&own, piece, p); }
        }
        SIZED(&own, x.far, x.at.n);
        share(x.at.n, 256, w->threads, left, &x);
        Floats sum = {0}, out = {0};
        Ids many = {0};
        SIZED(&own, sum, s->pieces.n); FILL(sum, 0.f);
        SIZED(&own, out, s->pieces.n); FILL(out, 0.f);
        SIZED(&own, many, s->pieces.n); FILL(many, 0);
        for (size_t k = 0; k < x.at.n; k++) { const uint32_t p = piece.p[k]; AT(many, p)++; AT(sum, p) += x.far.p[k] > .02f * s->big; AT(out, p) = mostf(out.p[p], x.far.p[k]); }
        ProbeSpots l = {0};
        ProbeMarks marks = {0};
        for (size_t p = 0; p < s->pieces.n; p++) {
            const ProbePiece *q = &s->pieces.p[p];
            // Gone, and large enough that its going is seen as the versions change.
            if (!many.p[p] || sum.p[p] < .6f * (float)many.p[p] || out.p[p] < .035f * s->big) continue;
            PUSH(m, l, ((ProbeSpot){q->mid, out.p[p], 1, q->part, NULL}));
            for (size_t t = 0; f->marked && t < w->way.n; t++) if (AT(s->piece, t) == p) check_face(w, &marks, (uint32_t)t);
        }
        if (l.n || !tris.n) {
            const ProbeSpots g = probe_grouped(m, &l, .05f * s->big);
            check_told(w, "lod_lost", !tris.n ? F("%s has no triangles: from far off it is not there", name) : F("%s, %zu triangles, has lost %zu piece%s that stand%s out: %s", name, tris.n, l.n, l.n == 1 ? "" : "s", l.n == 1 ? "s" : "", probe_where(m, f, &g, 3, NULL)), "keep a few triangles of it there: as one walks away it is gone at once", g, "m out")->marks = marks;
        }
        (void)parts;
        mem_close(&own);
    }
}
void check_stance(CheckSpoilt *w) { askew(w); away(w); far_off(w); }
