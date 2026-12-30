// Surfaces to each other: two in one plane, of which now the one and now the other is seen; rims that nearly meet; hard edges with light laid round them.
#include <float.h>
#include "ask/look.h"
#include <stdlib.h>
#include "check/spoilt.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
static Tri3 tri_of(const CheckSpoilt *w, uint32_t t) { Tri3 o; for (size_t k = 0; k < 3; k++) o.p[k] = AT(w->s->mesh.at, AT(w->s->mesh.corners, (size_t)t * 3 + k)); return o; }
static V3 mid_of(const Tri3 *t) { return mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f); }
static const char *name_of(const CheckSpoilt *w, uint32_t part) { const ProbePart *p = &AT(w->f->parts, part); return *p->name ? p->name : p->mat < w->f->mats.n ? w->f->mats.p[p->mat].name : "a part"; }
static uint32_t mat_of(const CheckSpoilt *w, uint32_t t) { return AT(w->f->parts, AT(w->home, t)).mat; }
static const char *area_said(Mem *m, double m2) { return m2 >= .1 ? F("%.2g m2", m2) : m2 >= 1e-5 ? F("%.2g cm2", m2 * 1e4) : F("%.2g mm2", m2 * 1e6); }
static const char *area_at(Mem *m, const ProbeSpot *s) { return F("%s%s%s", area_said(m, (double)s->much), s->also ? ", " : "", s->also ? s->also : ""); }

// ---- two in one plane
typedef struct { const CheckSpoilt *w; float eps; Ids tri; V3s at; Ids hit; } Flush;
static float gap_to(const BvhNode *n, V3 p) { float d2 = 0.f; for (int k = 0; k < 3; k++) { const float d = mostf(mostf(n->lo.c[k] - p.c[k], p.c[k] - n->hi.c[k]), 0.f); d2 += d * d; } return d2; }
/// Of each point: another stuff's face that lies in the same place and looks the same way, both of them seen.
static void flush(void *of, size_t from, size_t to) {
    Flush *x = of;
    const CheckSpoilt *w = x->w;
    const Bvh *b = &w->s->tree;
    uint32_t stack[128];
    for (size_t i = from; i < to; i++) {
        const V3 p = AT(x->at, i);
        const uint32_t own = AT(x->tri, i);
        const V3 way = AT(w->way, own);
        size_t n = 1, looks = 4000;
        stack[0] = 0;
        AT(x->hit, i) = PROBE_NONE;
        while (n && looks && x->hit.p[i] == PROBE_NONE) {
            n--; looks--;
            const BvhNode *q = &AT(b->nodes, SPOT(stack, n));
            if (gap_to(q, p) > x->eps * x->eps) continue;
            if (!q->count) { SPOT(stack, n) = q->first; n++; SPOT(stack, n) = q->right; n++; continue; }
            for (uint32_t k = q->first; k < q->first + q->count; k++) {
                const uint32_t t = AT(b->order, k);
                if (t == own || mat_of(w, t) == mat_of(w, own) || dot(AT(w->way, t), way) < .9998f) continue;
                const V3 d = sub(nearest_on(p, &AT(b->tris, t)), p);
                if (dot(d, d) <= x->eps * x->eps) { x->hit.p[i] = t; break; }
            }
        }
        // Under a lid or in a joint nobody sees it.
        if (x->hit.p[i] != PROBE_NONE && bvh_meets(b, add(p, mul(way, 8.f * x->eps)), way, 4.f * w->s->big)) x->hit.p[i] = PROBE_NONE;
    }
}
static bool one_stuff(const CheckSpoilt *w) { for (size_t i = 1; i < w->f->parts.n; i++) if (w->f->parts.p[i].mat != w->f->parts.p[0].mat) return false; return true; }
static void flicker(CheckSpoilt *w) {
    enum { DOTS = 60000 };
    Mem *m = w->m, own;
    if (one_stuff(w)) return;
    mem_open(&own);
    Flush x = {.w = w, .eps = mostf(2e-5f * w->s->big, 2e-6f)};
    const double each = w->s->area / (double)DOTS;
    double sum = 0.;
    // So many points for so much of the surface, each somewhere else in its triangle.
    for (size_t t = 0; t < w->way.n; t++) {
        const Tri3 c = tri_of(w, (uint32_t)t);
        const double a = (double)len(cross(sub(c.p[1], c.p[0]), sub(c.p[2], c.p[0]))) / 2.;
        size_t n = 0;
        for (sum += a; sum >= each && n < 4096; n++) {
            sum -= each;
            const size_t k = x.at.n;
            double u = fmod(.5 + .7548776662466927 * (double)k, 1.), v = fmod(.5 + .5698402909980532 * (double)k, 1.);
            if (u + v > 1.) { u = 1. - u; v = 1. - v; }
            u = .02 + .94 * u; v = .02 + .94 * v;
            PUSH(&own, x.at, add(c.p[0], add(mul(sub(c.p[1], c.p[0]), (float)u), mul(sub(c.p[2], c.p[0]), (float)v))));
            PUSH(&own, x.tri, (uint32_t)t);
        }
        if (n == 4096) sum = fmod(sum, each);
    }
    SIZED(&own, x.hit, x.at.n);
    share(x.at.n, 512, w->threads, flush, &x);
    ProbeSpots l = {0};
    ProbeMarks marks = {0};
    double all = 0.;
    for (size_t i = 0; i < x.hit.n; i++) {
        if (x.hit.p[i] == PROBE_NONE) continue;
        // Each place is met from both sides: from the one whose number is lower.
        const uint32_t a = AT(w->home, x.tri.p[i]), b = AT(w->home, x.hit.p[i]);
        if (a > b) continue;
        all += each;
        PUSH(m, l, ((ProbeSpot){x.at.p[i], (float)each, 1, a, a != b ? F("%s and %s", name_of(w, a), name_of(w, b)) : NULL}));
        check_face(w, &marks, x.hit.p[i]);
    }
    if (l.n >= 4 && all > 2e-4 * w->s->area) {
        const ProbeSpots g = probe_grouped(m, &l, w->s->big * .08f);
        marks.reach = w->s->big * .08f;
        check_told(w, "flicker", F("%s of two materials lie in one plane and look the same way: %s", area_said(m, all), probe_where(m, w->f, &g, 3, area_at)), F("lift the one that is to be seen by %s, or cut the other away under it: as one walks by, now the one shows and now the other", probe_mm(m, (double)mostf(.001f * w->s->big, .0005f))), g, "m2")->marks = marks;
    }
    mem_close(&own);
}

// ---- rims that nearly meet
typedef struct { const Edge *of; const Ids *face, *home; Edge own; const V3 *at; V3 way, along, out; const V3s *ways; uint32_t part; } Rim;
static bool facing(const void *of, uint32_t i) {
    const Rim *r = of;
    const Edge e = r->of[i];
    if (e.v[0] == r->own.v[0] || e.v[0] == r->own.v[1] || e.v[1] == r->own.v[0] || e.v[1] == r->own.v[1]) return false;
    const V3 a = r->at[e.v[0]], b = r->at[e.v[1]];
    return AT(*r->home, AT(*r->face, i)) == r->part && fabsf(dot(unit(sub(b, a)), r->along)) > .97f && dot(AT(*r->ways, AT(*r->face, i)), r->way) > .6f && dot(sub(lerp(a, b, .5f), r->at[r->own.v[0]]), r->out) > 0.f;
}
/// Of cards whose picture cuts their shape out (hair, fur, leaves): their own edges are no rim of anything, and they are shaded as what they stand on is.
static bool of_card(const CheckSpoilt *w, uint32_t tri) { const uint32_t i = AT(w->f->parts, AT(w->home, tri)).mat; return i < w->f->mats.n && w->f->mats.p[i].cut; }
static void cracks(CheckSpoilt *w) {
    Mem *m = w->m, own;
    const EdgeMap *e = &w->s->edges;
    const Mesh *s = &w->s->mesh;
    const float upto = .0035f * w->s->big;
    if (!w->s->open || w->s->open > 200000) return;
    mem_open(&own);
    Edges rim = {0};
    Ids face = {0};
    Tri3s thin = {0};
    for (size_t i = 0; i < e->ends.n; i++) {
        if (edge_kind(e, s, i) != EDGE_OPEN) continue;
        const Edge x = e->ends.p[i];
        const uint32_t side = AT(e->corner_face, AT(e->corners, AT(e->start, i)));
        if (of_card(w, side)) continue;
        PUSH(&own, rim, x);
        PUSH(&own, face, side);
        PUSH(&own, thin, ((Tri3){{AT(s->at, x.v[0]), AT(s->at, x.v[1]), AT(s->at, x.v[1])}}));
    }
    const Bvh tree = bvh_new(&own, thin, w->threads);
    // Rims hang together by the points they share.
    Ids up = {0}, near_ = {0};
    Floats gap = {0};
    SIZED(&own, up, s->at.n);
    for (size_t i = 0; i < up.n; i++) up.p[i] = (uint32_t)i;
    SIZED(&own, gap, rim.n);
    SIZED(&own, near_, rim.n);
    for (size_t i = 0; i < rim.n; i++) {
        const V3 a = thin.p[i].p[0], b = thin.p[i].p[1], p = lerp(a, b, .5f);
        const Tri3 c = tri_of(w, face.p[i]);
        const V3 way = AT(w->way, face.p[i]), dir = unit(sub(b, a));
        V3 out = cross(dir, way);
        if (dot(out, sub(mid_of(&c), p)) > 0.f) out = mul(out, -1.f);
        const uint32_t part = AT(w->home, face.p[i]);
        const Rim r = {rim.p, &face, &w->home, rim.p[i], s->at.p, way, dir, out, &w->way, part};
        Near h;
        gap.p[i] = 0.f;
        near_.p[i] = PROBE_NONE;
        // Across the gap goes on what this side leaves off, and the gap lies straight across.
        if (!(len(sub(b, a)) > 0.f) || !probe_near(&tree, p, upto, facing, &r, &h) || !(h.d > 1e-7f) || fabsf(dot(sub(h.at, p), dir)) > .3f * h.d) continue;
        // A strip or a plank behind it or over it closes it: nothing is seen through.
        const V3 between = lerp(p, h.at, .5f);
        const float deep = 3.f * h.d + .002f * w->s->big;
        Hit shut;
        if (bvh_ray(&w->s->tree, between, way, deep, &shut) || bvh_ray(&w->s->tree, between, mul(way, -1.f), deep, &shut)) continue;
        gap.p[i] = h.d;
        near_.p[i] = h.tri;
        uint32_t x = rim.p[i].v[0], y = rim.p[i].v[1];
        while (up.p[x] != x) x = up.p[x] = AT(up, up.p[x]);
        while (up.p[y] != y) y = up.p[y] = AT(up, up.p[y]);
        AT(up, x < y ? y : x) = x < y ? x : y;
    }
    typedef struct { double along, wide_, square; } Run;
    struct { Run *p; size_t n, cap; } runs = {0};
    SIZED(&own, runs, s->at.n);
    FILL(runs, ((Run){0., 0., 0.}));
    Ids whose = {0};
    SIZED(&own, whose, rim.n);
    for (size_t i = 0; i < rim.n; i++) {
        uint32_t x = rim.p[i].v[0];
        while (up.p[x] != x) x = up.p[x];
        whose.p[i] = x;
        if (near_.p[i] == PROBE_NONE) continue;
        const double l = (double)len(sub(thin.p[i].p[1], thin.p[i].p[0])), g = (double)gap.p[i];
        Run *r = &AT(runs, x);
        r->along += l; r->wide_ += l * g; r->square += l * g * g;
    }
    ProbeSpots l = {0};
    ProbeMarks marks = {0};
    double along = 0., wide_ = 0.;
    for (size_t i = 0; i < rim.n; i++) {
        if (near_.p[i] == PROBE_NONE) continue;
        // One long run, as wide at one end as at the other: gaps that are drawn (letters, tiles, panels, the folds of cloth) are neither.
        const Run *r = &AT(runs, whose.p[i]);
        const double mean = r->wide_ / r->along, uneven = r->square / r->along - mean * mean;
        // A hair in a boat is none either.
        if (r->along < .15 * (double)w->s->big || mean < 2e-4 * (double)w->s->big || uneven > .06 * mean * mean) continue;
        const V3 a = thin.p[i].p[0], b = thin.p[i].p[1];
        const double long_ = (double)len(sub(b, a));
        along += long_;
        wide_ += long_ * (double)gap.p[i];
        PUSH(m, l, ((ProbeSpot){lerp(a, b, .5f), (float)long_ / 2.f, 1, AT(w->home, face.p[i]), NULL}));
        if (w->f->marked) { PUSH(m, marks.lines, a); PUSH(m, marks.lines, b); }
    }
    if (along > 0.) {
        const ProbeSpots g = probe_grouped(m, &l, w->s->big * .15f);
        // On the rim itself: the middle of a bent one lies in the air.
        for (size_t i = 0; i < g.n; i++) {
            size_t best = 0;
            for (size_t k = 1; k < l.n; k++) if (len(sub(AT(l, k).at, AT(g, i).at)) < len(sub(AT(l, best).at, AT(g, i).at))) best = k;
            AT(g, i).at = AT(l, best).at;
        }
        check_told(w, "crack", F("a crack %s wide, %s long: two rims of one surface that do not meet: %s", probe_mm(m, wide_ / along), probe_mm(m, along / 2.), probe_where(m, w->f, &g, 3, NULL)), "bring the points of the two rims together", g, "m long")->marks = marks;
    }
    mem_close(&own);
}

// ---- hard edges with light laid round them
/// How the light falls at a corner's point: its normal in the file.
static V3 lit(const CheckSpoilt *w, uint32_t tri, V3 at) {
    const Tri *t = &AT(w->f->tris, AT(w->s->tri, tri));
    size_t best = 0;
    float near = FLT_MAX;
    for (size_t k = 0; k < 3; k++) { const float d = len(sub(AT(w->f->at, t->v[k]), at)); if (d < near) { near = d; best = k; } }
    return AT(w->f->way, t->v[best]);
}
typedef struct { uint32_t mat, f[2]; size_t edge; float long_; } Smear;
LIST(Smear, Smears);
static int by_mat(const void *a, const void *b) { const Smear *x = a, *y = b; return x->mat != y->mat ? (x->mat > y->mat) - (x->mat < y->mat) : (x->edge > y->edge) - (x->edge < y->edge); }
/// Whether its normal picture leans beside an edge as one does that was baked for these normals: it sets the light right again.
static bool leant(const CheckSpoilt *w, uint32_t mat, size_t edge, const uint32_t f[2]) {
    if (mat >= w->f->mats.n || w->f->mats.p[mat].tex[PROBE_NORMAL].image == PROBE_NONE) return false;
    const ProbeMat *x = &w->f->mats.p[mat];
    const Picture *b = check_picture(w, x->tex[PROBE_NORMAL].image);
    if (!b) return true;
    const Edge *e = &AT(w->s->edges.ends, edge);
    const V3 mid = lerp(AT(w->s->mesh.at, e->v[0]), AT(w->s->mesh.at, e->v[1]), .5f);
    double lean = 0.;
    for (int k = 0; k < 2; k++) {
        const Tri *c = &AT(w->f->tris, AT(w->s->tri, f[k]));
        double by[3] = {0., 0., 0.};
        // The middle of the edge, a little way in.
        size_t third = 0;
        float far = -1.f;
        const V3 along = unit(sub(AT(w->s->mesh.at, e->v[1]), mid));
        for (size_t j = 0; j < 3; j++) { const V3 d = sub(AT(w->f->at, c->v[j]), mid); const float q = len(sub(d, mul(along, dot(d, along)))); if (q > far) { far = q; third = j; } }
        for (size_t j = 0; j < 3; j++) by[j] = j == third ? .04 : .48;
        V2 u = {{0.f, 0.f}};
        for (size_t j = 0; j < 3; j++) { const V2 o = AT(w->f->uv, c->v[j]); for (int q = 0; q < 2; q++) u.c[q] += (float)by[j] * o.c[q]; }
        const Rgba p = check_pixel(b, check_laid(&x->tex[PROBE_NORMAL], u));
        lean += hypot((double)p.c[0] - 127.5, (double)p.c[1] - 127.5) / 127.5 * (double)x->bump / 2.;
    }
    return lean > .2;
}
static void smeared(CheckSpoilt *w) {
    Mem *m = w->m, own;
    const EdgeMap *e = &w->s->edges;
    const Mesh *s = &w->s->mesh;
    const float least_ = .02f * w->s->big;
    double hard = 0., round_ = 0.;
    Smears those = {0};
    mem_open(&own);
    ProbeSpots l = {0};
    ProbeMarks marks = {0};
    for (size_t i = 0; i < e->ends.n; i++) {
        uint32_t f[2];
        if (!edge_twins(e, i, f)) continue;
        const V3 a = AT(s->at, e->ends.p[i].v[0]), b = AT(s->at, e->ends.p[i].v[1]), n0 = AT(w->way, f[0]), n1 = AT(w->way, f[1]);
        const float turn = dot(n0, n1), long_ = len(sub(b, a));
        if (turn > .5f || turn < -.9f || long_ < least_) continue;
        const ProbePart *part = &AT(w->f->parts, AT(w->home, f[0]));
        if (!part->has_way || of_card(w, f[0])) continue;
        bool narrow = false;
        for (int k = 0; k < 2; k++) {
            const Tri3 c = tri_of(w, f[k]);
            const float high = len(cross(sub(c.p[1], c.p[0]), sub(c.p[2], c.p[0]))) / long_;
            narrow = narrow || high < least_;
        }
        if (narrow) continue;
        hard += (double)long_;
        bool one = true;
        for (int k = 0; k < 2; k++) { const V3 p = k ? b : a, x = lit(w, f[0], p), y = lit(w, f[1], p); one = one && dot(x, y) > .95f && dot(x, n0) < .94f; }
        if (one) PUSH(&own, those, ((Smear){part->mat, {f[0], f[1]}, i, long_}));
    }
    // One stuff after another, so that each picture is read once.
    if (those.n) qsort(those.p, those.n, sizeof *those.p, by_mat);
    for (size_t i = 0; i < those.n; i++) {
        const Smear *q = &those.p[i];
        if (leant(w, q->mat, q->edge, q->f)) continue;
        const V3 a = AT(s->at, AT(e->ends, q->edge).v[0]), b = AT(s->at, AT(e->ends, q->edge).v[1]);
        round_ += (double)q->long_;
        PUSH(m, l, ((ProbeSpot){lerp(a, b, .5f), q->long_, 1, AT(w->home, q->f[0]), NULL}));
        if (w->f->marked) { PUSH(m, marks.lines, a); PUSH(m, marks.lines, b); }
    }
    if (round_ > (double)w->s->big && round_ > .3 * hard) {
        const ProbeSpots g = probe_grouped(m, &l, w->s->big * .08f);
        check_told(w, "smeared", F("%s of edges of 60 degrees and more between flat sides are shaded as if they were round, %.0f %% of all such: light smears over the sides: %s", probe_mm(m, round_), round_ / hard * 100., probe_where(m, w->f, &g, 3, NULL)), "split the normals where two faces meet at more than 40 degrees or so", g, "m")->marks = marks;
    }
    mem_close(&own);
}
void check_planes(CheckSpoilt *w) { flicker(w); cracks(w); smeared(w); }
