// How it stands: askew on what should be its foot, or far from its own origin; and what is gone from it when it is seen from far off.
#include <float.h>
#include "check/spoilt.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
static Tri3 tri_of(const CheckSpoilt *w, size_t t) { Tri3 o; for (size_t k = 0; k < 3; k++) o.p[k] = AT(w->s->mesh.at, AT(w->s->mesh.corners, t * 3 + k)); return o; }

/// The plane z = x[0] x + x[1] y + x[2] that lies under all points and is highest at `under`: what it would come to rest on, let go. False where none is found.
static bool rests(const V3 *at, size_t n, D3 under, double big, double x[3]) {
    D3 few[40];
    size_t have = 0;
    // Of a few points the best plane, and the point that is furthest under it comes to them, till none is.
    const double far = 50. * big;
    for (int k = 0; k < 4; k++) few[have++] = d3(under.c[0] + (k & 1 ? far : -far), under.c[1] + (k & 2 ? far : -far), under.c[2] + far);
    for (int turn = 0; turn < 36; turn++) {
        double best = INFINITY;
        for (size_t i = 0; i < have; i++) for (size_t j = i + 1; j < have; j++) for (size_t k = j + 1; k < have; k++) {
            const D3 u = dsub(few[j], few[i]), v = dsub(few[k], few[i]), p = dsub(under, few[i]);
            const double all = u.c[0] * v.c[1] - u.c[1] * v.c[0];
            if (fabs(all) < 1e-9 * big * big) continue;
            const double q = (p.c[0] * v.c[1] - p.c[1] * v.c[0]) / all, r = (u.c[0] * p.c[1] - u.c[1] * p.c[0]) / all;
            // The three that hold it up lie round what weighs on them, and of all such the lowest is what all of them hold.
            if (q < 0. || r < 0. || q + r > 1.) continue;
            const double z = few[i].c[2] + q * u.c[2] + r * v.c[2];
            if (z >= best) continue;
            best = z;
            x[0] = (u.c[2] * v.c[1] - v.c[2] * u.c[1]) / all;
            x[1] = (u.c[0] * v.c[2] - v.c[0] * u.c[2]) / all;
            x[2] = few[i].c[2] - x[0] * few[i].c[0] - x[1] * few[i].c[1];
        }
        if (!isfinite(best)) return false;
        double low = -1e-6 * big;
        size_t next = n;
        for (size_t i = 0; i < n; i++) {
            const double d = (double)at[i].c[2] - (x[0] * (double)at[i].c[0] + x[1] * (double)at[i].c[1] + x[2]);
            if (d < low) { low = d; next = i; }
        }
        if (next == n) return true;
        few[have++] = wide(at[next]);
    }
    return false;
}
/// Twice the area of a triangle seen from above, less than 0 where it runs with the clock.
static float turned2(V3 a, V3 b, V3 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
/// Whether what it would come to rest on is no level one. A stone rests on three points of its own, so there have to be more of them in the one plane.
static void askew(CheckSpoilt *w) {
    Mem *m = w->m;
    const ProbeForm *s = w->s;
    const Mesh *o = &s->mesh;
    if (w->f->bones) return;
    D3 mid = d3(0., 0., 0.);
    double all = 0., x[3] = {0};
    for (size_t t = 0; t < w->way.n; t++) {
        const V3 a = AT(o->at, AT(o->corners, t * 3)), b = AT(o->at, AT(o->corners, t * 3 + 1)), c = AT(o->at, AT(o->corners, t * 3 + 2));
        const double area = (double)len(cross(sub(b, a), sub(c, a)));
        mid = dadd(mid, dmul(dadd(dadd(wide(a), wide(b)), wide(c)), area / 3.));
        all += area;
    }
    if (!(all > 0.) || !rests(o->at.p, o->at.n, dmul(mid, 1. / all), (double)s->big, x)) return;
    const double steep = sqrt(x[0] * x[0] + x[1] * x[1]), lean = atan(steep) * 57.29578;
    if (lean < 1. || lean > 12.) return;
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX), top = v3(0.f, 0.f, -FLT_MAX);
    V3s on = {0};
    for (size_t i = 0; i < o->at.n; i++) {
        const V3 p = AT(o->at, i);
        if ((double)p.c[2] - (x[0] * (double)p.c[0] + x[1] * (double)p.c[1] + x[2]) > .0004 * (double)s->big) continue;
        lo = lower(lo, p);
        hi = upper(hi, p);
        if (p.c[2] > top.c[2]) top = p;
        bool new = true;
        for (size_t k = 0; k < on.n && k < 64 && new; k++) new = len(sub(on.p[k], p)) > .004f * s->big;
        if (new) PUSH(m, on, p);
    }
    // Whatever comes to rest touches at three places, whichever way it lies: a pot and the tip of a leaf beside it, three paws, a rim that swings up and down.
    // Only what was made level and then tipped has more of itself in that plane, beside the widest three.
    const size_t n = on.n < 160 ? on.n : 160;
    float widest = 0.f, beside = 0.f;
    size_t best[3] = {0, 0, 0};
    for (size_t a = 0; a < n; a++) for (size_t b = a + 1; b < n; b++) for (size_t c = b + 1; c < n; c++) {
        const float two = fabsf(turned2(on.p[a], on.p[b], on.p[c]));
        if (two > widest) { widest = two; best[0] = a; best[1] = b; best[2] = c; }
    }
    if (!(widest > 0.f)) return;
    if (turned2(on.p[best[0]], on.p[best[1]], on.p[best[2]]) < 0.f) { const size_t k = best[1]; best[1] = best[2]; best[2] = k; }
    for (size_t i = 0; i < on.n; i++) for (size_t k = 0; k < 3; k++) {
        const V3 a = AT(on, SPOT(best, k)), b = AT(on, SPOT(best, (k + 1) % 3));
        beside = mostf(beside, -turned2(a, b, AT(on, i)) / hypotf(b.c[0] - a.c[0], b.c[1] - a.c[1]));
    }
    if (beside < .1f * mostf(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1])) return;
    // And sides that lie in it, from about one end to the other: soles. The rim of a helmet or of a boot's leg is a rounded edge that slants because it was drawn so.
    V3 flat[2] = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
    const V3 down = unit(v3((float)x[0], (float)x[1], -1.f));
    for (size_t t = 0; t < w->way.n; t++) {
        const Tri3 c = tri_of(w, t);
        bool lies = dot(AT(w->way, t), down) > .9999f;
        for (int k = 0; k < 3; k++) lies = lies && (double)c.p[k].c[2] - (x[0] * (double)c.p[k].c[0] + x[1] * (double)c.p[k].c[1] + x[2]) <= .001 * (double)s->big;
        for (int k = 0; k < 3 && lies; k++) { flat[0] = lower(flat[0], c.p[k]); flat[1] = upper(flat[1], c.p[k]); }
    }
    for (int k = 0; k < 2; k++) if (!(flat[1].c[k] - flat[0].c[k] > .5f * (hi.c[k] - lo.c[k]))) return;
    // Wide enough to stand on.
    if (on.n < 6 || hi.c[0] - lo.c[0] < .3f * (s->hi.c[0] - s->lo.c[0]) || hi.c[1] - lo.c[1] < .3f * (s->hi.c[1] - s->lo.c[1])) return;
    static const char *const WAY[4] = {"+X", "+Y", "-X", "-Y"};
    // It leans to where what it stands on is lowest.
    const int k = fabs(x[0]) > fabs(x[1]) ? x[0] < 0. ? 0 : 2 : x[1] < 0. ? 1 : 3;
    ProbeSpots l = {0};
    PUSH(m, l, ((ProbeSpot){top, top.c[2] - s->lo.c[2], 1, PROBE_NONE, NULL}));
    ProbeFind *told = check_told(w, "tilted", F("it leans %.1f degrees: what it stands on lies in one plane, and that is not level: at %s it is %s over the ground", lean, probe_at(m, top), probe_mm(m, (double)(top.c[2] - s->lo.c[2]))), F("turn it back by that much (it leans towards %s), unless it is to lie on a slope", WAY[k]), l, "m over the ground");
    for (size_t t = 0; t < w->way.n && w->f->marked; t++) {
        const V3 p = AT(o->at, AT(o->corners, t * 3));
        if (AT(w->way, t).c[2] < -.9f && (double)p.c[2] - (x[0] * (double)p.c[0] + x[1] * (double)p.c[1] + x[2]) < .003 * (double)s->big) check_face(w, &told->marks, (uint32_t)t);
    }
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
        for (size_t k = i; k < f->fars.n; k++) {
            if (strcmp(f->fars.p[k].name, name)) continue;
            const Mesh *q = &f->fars.p[k].mesh;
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
        mem_close(&own);
    }
}
void check_stance(CheckSpoilt *w) { askew(w); away(w); far_off(w); }
