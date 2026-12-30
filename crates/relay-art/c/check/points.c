// A point drawn out of its place after the picture was laid: all faces round it run to a sharp tip, and the picture is drawn out on every one of them.
#include <stdlib.h>
#include "check/spoilt.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
static int by_size(const void *a, const void *b) { const double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }
void check_points(CheckSpoilt *w) {
    Mem *m = w->m, own;
    const Mesh *s = &w->s->mesh;
    const float big = w->s->big;
    if (!w->f->uv.n) return;
    for (size_t i = 0; i < w->out->n; i++) if (!strcmp(w->out->p[i].check, "spike")) return;
    mem_open(&own);
    // Of each face how many metres of it lie on one of its picture's widths, and what is usual in its part.
    Reals per = {0}, all = {0}, round_ = {0}, usual = {0};
    Floats far = {0};
    Ids many = {0}, wide_ = {0};
    SIZED(&own, per, w->way.n);
    SIZED(&own, usual, w->f->parts.n);
    FILL(usual, 0.);
    for (size_t t = 0; t < per.n; t++) {
        const Tri *c = &AT(w->f->tris, AT(w->s->tri, t));
        const V3 a = AT(w->f->at, c->v[0]), b = AT(w->f->at, c->v[1]), d = AT(w->f->at, c->v[2]);
        const V2 ua = AT(w->f->uv, c->v[0]), ub = AT(w->f->uv, c->v[1]), ud = AT(w->f->uv, c->v[2]);
        const double flat = fabs(((double)ub.c[0] - (double)ua.c[0]) * ((double)ud.c[1] - (double)ua.c[1]) - ((double)ub.c[1] - (double)ua.c[1]) * ((double)ud.c[0] - (double)ua.c[0]));
        per.p[t] = AT(w->f->parts, AT(w->home, t)).has_uv && flat > 1e-12 ? sqrt((double)len(cross(sub(b, a), sub(d, a))) / flat) : 0.;
    }
    for (size_t p = 0; p < usual.n; p++) {
        all.n = 0;
        for (size_t t = 0; t < per.n; t++) if (w->home.p[t] == p && per.p[t] > 0.) PUSH(&own, all, per.p[t]);
        if (!all.n) continue;
        qsort(all.p, all.n, sizeof *all.p, by_size);
        usual.p[p] = all.p[all.n / 2];
    }
    SIZED(&own, round_, s->at.n);
    SIZED(&own, far, s->at.n);
    SIZED(&own, many, s->at.n);
    SIZED(&own, wide_, s->at.n);
    FILL(round_, 0.);
    FILL(far, INFINITY);
    FILL(many, 0);
    FILL(wide_, 0);
    for (size_t t = 0; t < per.n; t++) for (size_t k = 0; k < 3; k++) {
        const uint32_t v = AT(s->corners, t * 3 + k);
        const V3 a = AT(s->at, v), b = sub(AT(s->at, AT(s->corners, t * 3 + (k + 1) % 3)), a), c = sub(AT(s->at, AT(s->corners, t * 3 + (k + 2) % 3)), a);
        AT(round_, v) += (double)acosf(withinf(dot(unit(b), unit(c)), -1.f, 1.f)) * 57.29578;
        AT(far, v) = leastf(AT(far, v), leastf(len(b), len(c)));
        AT(many, v)++;
        AT(wide_, v) += per.p[t] > 1.6 * AT(usual, AT(w->home, t));
    }
    // Of three faces or more, less than a straight line's worth of corner together (a box has 270 degrees), far from all it hangs on, and drawn out.
    ProbeSpots l = {0};
    ProbeMarks marks = {.reach = .15f * big};
    for (size_t v = 0; v < s->at.n; v++) {
        if (many.p[v] < 3 || round_.p[v] > 170. || far.p[v] < .06f * big || wide_.p[v] < 3 || wide_.p[v] * 2 < many.p[v]) continue;
        PUSH(m, l, ((ProbeSpot){s->at.p[v], far.p[v], 1, PROBE_NONE, NULL}));
    }
    // Where there are two or more they are its make.
    if (l.n == 1) {
        for (size_t c = 0; c < s->corners.n; c++) if (len(sub(AT(s->at, s->corners.p[c]), l.p[0].at)) <= 0.f) { l.p[0].part = AT(w->home, c / 3); check_face(w, &marks, (uint32_t)(c / 3)); }
        check_told(w, "spike", F("1 point stands far out of all round it, %s from the next, and the picture is drawn out with it: %s", probe_mm(m, (double)l.p[0].much), probe_where(m, w->f, &l, 3, NULL)), "bring it back to the points round it", l, "m from the next")->marks = marks;
    }
    mem_close(&own);
}
