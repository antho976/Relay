// Materials that say what nobody means: all of it metal since nothing was said, solid leaves with a cut out picture, a solid thing laid over what is behind
// it, a painted thing that is a lamp; a normal picture saved as a colour; a line where two pieces of the picture meet.
#include "check/spoilt.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
V2 check_laid(const ProbeTex *t, V2 u) {
    const double c = cos(t->turn), s = sin(t->turn), x = (double)u.c[0] * t->size[0], y = (double)u.c[1] * t->size[1];
    return (V2){{(float)(c * x + s * y + t->by[0]), (float)(c * y - s * x + t->by[1])}};
}
Rgba check_pixel(const Picture *p, V2 u) {
    const double x = (double)u.c[0] - floor((double)u.c[0]), y = (double)u.c[1] - floor((double)u.c[1]);
    size_t i = isfinite(x) ? place(x * (double)p->wide) : 0, k = isfinite(y) ? place(y * (double)p->high) : 0;
    if (i >= p->wide) i = p->wide - 1;
    if (k >= p->high) k = p->high - 1;
    return p->px[k * p->wide + i];
}
/// What a stuff's triangles show of a picture, at about so many places, each by how much of the surface it is.
typedef void (*Seen)(void *of, Rgba px, double much);
static void looked(const CheckSpoilt *w, const Ids *tris, const Picture *p, const ProbeTex *t, double area, Seen seen, void *of) {
    enum { DOTS = 40000 };
    double sum = 0.;
    size_t k = 0;
    for (size_t i = 0; i < tris->n; i++) {
        const Tri *c = &AT(w->f->tris, tris->p[i]);
        const V3 a = AT(w->f->at, c->v[0]), b = AT(w->f->at, c->v[1]), d = AT(w->f->at, c->v[2]);
        const V2 ua = check_laid(t, AT(w->f->uv, c->v[0])), ub = check_laid(t, AT(w->f->uv, c->v[1])), ud = check_laid(t, AT(w->f->uv, c->v[2]));
        sum += (double)len(cross(sub(b, a), sub(d, a))) / 2. / area * (double)DOTS;
        for (size_t n = 0; sum >= 1. && n < DOTS; n++, k++) {
            sum -= 1.;
            double u = fmod(.5 + .7548776662466927 * (double)k, 1.), v = fmod(.5 + .5698402909980532 * (double)k, 1.);
            if (u + v > 1.) { u = 1. - u; v = 1. - v; }
            V2 q;
            for (int j = 0; j < 2; j++) q.c[j] = (float)((double)ua.c[j] + u * ((double)ub.c[j] - (double)ua.c[j]) + v * ((double)ud.c[j] - (double)ua.c[j]));
            seen(of, check_pixel(p, q), 1.);
        }
    }
}
typedef struct { double all, none, full, sum[3]; } Sums;
static void sums(void *of, Rgba px, double much) {
    Sums *s = of;
    s->all += much;
    s->none += px.c[3] < 26 ? much : 0.;
    s->full += px.c[3] > 229 ? much : 0.;
    for (int k = 0; k < 3; k++) s->sum[k] += ((double)px.c[k] / 127.5 - 1.) * much;
}
static ProbeSpots none(void) { return (ProbeSpots){0}; }
static const char *share_of(Mem *m, double x) { return x >= .1 ? F("%.0f %%", x * 100.) : F("%.2g %%", x * 100.); }

static void one(CheckSpoilt *w, const ProbeMat *x, const Ids *tris, double area, bool uv, bool lone) {
    Mem *m = w->m, own;
    const char *of = lone ? "" : F("%s: ", x->name);
    const double share_ = area / w->s->area;
    const bool drawn = x->tex[PROBE_COLOR].image != PROBE_NONE;
    bool twice = false;                                        // skin_of/colour.c may have said it of the same stuff
    for (size_t i = 0; i < w->out->n; i++) twice |= !strcmp(w->out->p[i].check, "metal_unsaid") && !strncmp(w->out->p[i].message, of, strlen(of));
    if (!x->metal_said && !x->bare_light && share_ > .02 && !twice) check_told(w, "metal_unsaid", F("%sit says neither how metal nor how rough it is, and glTF takes 1 for both: a rough metal, dark but where it mirrors something", of), "metallicFactor 0 for all that is no metal, and a roughnessFactor", none(), NULL);
    const float glow = mostf(x->glow[0], mostf(x->glow[1], x->glow[2]));
    if (glow > .45f && x->tex[PROBE_GLOW].image == PROBE_NONE && drawn && share_ > .2 && !x->bare_light) check_told(w, "glow_all", F("%sall of it glows (emissiveFactor %.2g, no picture of what does), over its colour picture, on %s of the surface: it is flat and bright in the dark", of, (double)glow, share_of(m, share_)), "emissiveFactor 0, or an emissiveTexture that is black where nothing glows", none(), NULL);
    if (!uv) { if (x->blend && !drawn && x->color[3] > .985f && share_ > .02) check_told(w, "blend", F("%salphaMode is BLEND and nothing of it can be seen through (alpha %.2g)", of, (double)x->color[3]), "alphaMode OPAQUE: what is blended is drawn in no sure order, so its far side shows through its near one, and it casts no shadow", none(), NULL); return; }
    mem_open(&own);
    const Picture *p = NULL;
    // The colour last: what is held of it serves the seams.
    if (x->tex[PROBE_NORMAL].image != PROBE_NONE && share_ > .02 && (p = check_picture(w, x->tex[PROBE_NORMAL].image))) {
        Sums s = {0};
        looked(w, tris, p, &x->tex[PROBE_NORMAL], area, sums, &s);
        const double a = s.sum[0] / most(s.all, 1.), b = s.sum[1] / most(s.all, 1.);
        // 128 made lighter as a colour is, is 188: (0.47, 0.47).
        if (a > .3 && b > .3 && fabs(a - b) < .15) check_told(w, "normal_broken", F("%sits normal picture leans %.0f degrees to one side all over, as one does that was saved as a colour (sRGB: 128 became %.0f)", of, atan(hypot(a, b)) * 57.29578, 127.5 + 63.75 * (a + b)), "write it as plain numbers, flat is (128, 128, 255)", none(), NULL);
    }
    if (drawn && share_ > .005 && (x->blend || (!x->cut && !x->clear)) && (p = check_picture(w, x->tex[PROBE_COLOR].image))) {
        Sums s = {0};
        looked(w, tris, p, &x->tex[PROBE_COLOR], area, sums, &s);
        if (x->blend && s.all > 0. && s.full > .999 * s.all && x->color[3] > .985f) check_told(w, "blend", F("%salphaMode is BLEND and nothing of it can be seen through: %s of its picture is solid", of, share_of(m, s.full / s.all)), "alphaMode OPAQUE: what is blended is drawn in no sure order, so its far side shows through its near one, and it casts no shadow", none(), NULL);
        if (!x->blend && s.none > .05 * s.all && s.none < .97 * s.all && s.none + s.full > .8 * s.all) check_told(w, "cut_lost", F("%s%s of its picture is cut out (alpha 0) where it lies on the model, and its alphaMode is OPAQUE: it is drawn solid there", of, share_of(m, s.none / s.all)), "alphaMode MASK for leaves, hair and lace, BLEND for glass; or no alpha in the picture, if nothing is meant by it", none(), NULL);
    }
    mem_close(&own);
}

// ---- where two pieces of the picture meet
/// Of a piece of the picture: how much of its rim there is on smooth surface, how much of that steps, and which way the colour goes there, all told.
typedef struct { double rim, steps, by[3], light; } Meet;      // light: how light it is on both sides, by how much of the rim
LIST(Meet, Meets);
/// A stretch of seam: the faces on its two sides, its ends, and how the colour goes from the one to the other.
typedef struct { uint32_t f[2]; V3 end[2]; double by[3], light; bool steps; } Seam;
LIST(Seam, Seams);
static uint32_t top(Ids up, uint32_t v) { while (AT(up, v) != v) { AT(up, v) = AT(up, AT(up, v)); v = AT(up, v); } return v; }
/// A little of the picture just inside a face, beside a place on its edge: the mean of a few pixels.
static bool beside(const Picture *p, const V2 u[2], V2 third, double along, double in, double out[3]) {
    const double w = (double)p->wide, h = (double)p->high;
    const double ex = ((double)u[1].c[0] - (double)u[0].c[0]) * w, ey = ((double)u[1].c[1] - (double)u[0].c[1]) * h, l = hypot(ex, ey);
    const double x = (double)u[0].c[0] * w + ex * along, y = (double)u[0].c[1] * h + ey * along;
    if (!(l > 1.)) return false;
    double nx = -ey / l, ny = ex / l;
    const double deep = ((double)third.c[0] * w - x) * nx + ((double)third.c[1] * h - y) * ny;
    if (deep < 0.) { nx = -nx; ny = -ny; }
    if (fabs(deep) < in + 1.) return false;
    out[0] = out[1] = out[2] = 0.;
    for (int i = -1; i <= 1; i++) { const double t = (double)i, a = x + nx * in + ex / l * t, b = y + ny * in + ey / l * t; const Rgba c = check_pixel(p, (V2){{(float)(a / w), (float)(b / h)}}); for (int k = 0; k < 3; k++) out[k] += (double)c.c[k] / 3.; }
    return true;
}
static void seams(CheckSpoilt *w, uint32_t is, bool lone) {
    Mem *m = w->m, own;
    const ProbeMat *x = &AT(w->f->mats, is);
    const ProbeTex *t = &x->tex[PROBE_COLOR];
    const EdgeMap *e = &w->s->edges;
    const Mesh *s = &w->s->mesh;
    const Picture *p = NULL;
    // Strips of hair and leaves are pieces beside pieces, not one surface.
    if (t->image == PROBE_NONE || (x->cut && x->both)) return;
    mem_open(&own);
    bool read = false;
    Ids up = {0};
    Seams l = {0};
    SIZED(&own, up, w->way.n);
    for (size_t i = 0; i < up.n; i++) up.p[i] = (uint32_t)i;
    for (size_t i = 0; i < e->ends.n; i++) {
        uint32_t f[2];
        if (!edge_twins(e, i, f) || AT(w->f->parts, AT(w->home, f[0])).mat != is || AT(w->f->parts, AT(w->home, f[1])).mat != is) continue;
        if (!w->f->parts.p[w->home.p[f[0]]].has_uv || !w->f->parts.p[w->home.p[f[1]]].has_uv ) continue;
        const V3 end[2] = {AT(s->at, e->ends.p[i].v[0]), AT(s->at, e->ends.p[i].v[1])};
        V2 u[2][2], third[2];
        V3 lit[2][2];
        for (int k = 0; k < 2; k++) {
            const Tri *c = &AT(w->f->tris, AT(w->s->tri, f[k]));
            size_t which[2] = {0, 0};
            for (int q = 0; q < 2; q++) { float near = INFINITY; for (size_t j = 0; j < 3; j++) { const float d = len(sub(AT(w->f->at, c->v[j]), end[q])); if (d < near) { near = d; which[q] = j; } } }
            if (which[0] == which[1]) { u[k][0] = u[k][1] = third[k] = (V2){{0.f, 0.f}}; lit[k][0] = lit[k][1] = v3(0.f, 0.f, 0.f); continue; }
            for (int q = 0; q < 2; q++) { u[k][q] = check_laid(t, AT(w->f->uv, c->v[which[q]])); lit[k][q] = AT(w->f->way, c->v[which[q]]); }
            third[k] = check_laid(t, AT(w->f->uv, c->v[3 - which[0] - which[1]]));
        }
        bool torn = false;
        for (int q = 0; q < 2; q++) for (int k = 0; k < 2; k++) torn = torn || fabsf(u[0][q].c[k] - u[1][q].c[k]) > 1e-4f;
        if (!torn) { const uint32_t x_ = top(up, f[0]), y_ = top(up, f[1]); AT(up, x_ < y_ ? y_ : x_) = x_ < y_ ? x_ : y_; continue; }
        // Shaded as one: an edge that is hard anyway may be painted as two.
        if (dot(AT(w->way, f[0]), AT(w->way, f[1])) < .9f || (w->f->parts.p[w->home.p[f[0]]].has_way && (dot(lit[0][0], lit[1][0]) < .9f || dot(lit[0][1], lit[1][1]) < .9f))) continue;
        if (!read) { read = true; p = check_picture(w, t->image); if (!p) break; }
        double by[3] = {0., 0., 0.}, usual = 0., light = 0.;
        int n = 0;
        for (int k = 0; k < 6; k++) {
            const double at = (.5 + (double)k) / 6.;
            double a[2][3], b[2][3];
            if (!beside(p, u[0], third[0], at, 1.5, a[0]) || !beside(p, u[1], third[1], at, 1.5, a[1])) continue;
            const bool deep = beside(p, u[0], third[0], at, 4.5, b[0]) && beside(p, u[1], third[1], at, 4.5, b[1]);
            n++;
            for (int j = 0; j < 3; j++) { by[j] += a[1][j] - a[0][j]; light += (a[0][j] + a[1][j]) / 6.; if (deep) usual += (fabs(b[0][j] - a[0][j]) + fabs(b[1][j] - a[1][j])) / 6.; }
        }
        if (n < 2) continue;
        Seam one_ = {.f = {f[0], f[1]}, .end = {end[0], end[1]}, .light = light / (double)n};
        for (int j = 0; j < 3; j++) one_.by[j] = by[j] / (double)n;
        const double step = (fabs(one_.by[0]) + fabs(one_.by[1]) + fabs(one_.by[2])) / 3.;
        // The change across it, all along it the same way, and more than there is beside it.
        one_.steps = step > 7. && step > 1.5 * usual / (double)n;
        PUSH(&own, l, one_);
    }
    // A piece that is of another colour than all it meets, all round: what one paints piece by piece. One that is so in places is so by what is drawn there.
    Meets of = {0};
    SIZED(&own, of, w->way.n);
    FILL(of, ((Meet){0., 0., {0., 0., 0.}, 0.}));
    for (size_t i = 0; i < l.n; i++) for (int k = 0; k < 2; k++) {
        const uint32_t c = top(up, l.p[i].f[k]);
        if (c == top(up, l.p[i].f[1 - k])) continue;
        Meet *q = &AT(of, c);
        const double far = (double)len(sub(l.p[i].end[1], l.p[i].end[0]));
        q->rim += far;
        if (!l.p[i].steps) continue;
        q->steps += far;
        q->light += far * l.p[i].light;
        for (int j = 0; j < 3; j++) q->by[j] += (k ? 1. : -1.) * far * l.p[i].by[j];
    }
    ProbeSpots at = {0};
    ProbeMarks marks = {0};
    double long_ = 0., much = 0.;
    for (size_t i = 0; i < l.n; i++) {
        bool told = false;
        double step = 0.;
        for (int k = 0; k < 2; k++) {
            const Meet *q = &AT(of, top(up, l.p[i].f[k]));
            // In a dark picture a small step is a large part of what light there is.
            const double go = (fabs(q->by[0]) + fabs(q->by[1]) + fabs(q->by[2])) / 3. / most(q->steps, 1e-12);
            if (q->rim > .12 * (double)w->s->big && q->steps > .8 * q->rim && (go > 24. || (go > 9. && go > .3 * q->light / most(q->steps, 1e-12)))) { told = true; step = most(step, go); }
        }
        if (!told || !l.p[i].steps) continue;
        const float far = len(sub(l.p[i].end[1], l.p[i].end[0]));
        long_ += (double)far;
        much += step * (double)far;
        PUSH(m, at, ((ProbeSpot){lerp(l.p[i].end[0], l.p[i].end[1], .5f), far, 1, AT(w->home, l.p[i].f[0]), NULL}));
        if (w->f->marked) { PUSH(m, marks.lines, l.p[i].end[0]); PUSH(m, marks.lines, l.p[i].end[1]); }
    }
    if (at.n) {
        const ProbeSpots g = probe_grouped(m, &at, w->s->big * .08f);
        check_told(w, "seam", F("%sa piece of its picture is of another colour than all it meets, by %.0f of 255, along %s of smooth surface: %s", lone ? "" : F("%s: ", x->name), much / long_, probe_mm(m, long_), probe_where(m, w->f, &g, 3, NULL)), "paint both sides of a seam alike, by where they lie on the model and not in the picture", g, "m")->marks = marks;
    }
    mem_close(&own);
}
void check_stuffs(CheckSpoilt *w) {
    Mem own;
    const ProbeFile *f = w->f;
    Reals area = {0};
    Flags uv = {0};
    size_t worn = 0;
    if (!f->mats.n || !(w->s->area > 0.)) return;
    mem_open(&own);
    SIZED(&own, area, f->mats.n);
    FILL(area, 0.);
    SIZED(&own, uv, f->mats.n);
    FILL(uv, 0);
    // The triangles of each, one after another.
    typedef struct { Ids tris; } Those;
    struct { Those *p; size_t n, cap; } those = {0};
    SIZED(&own, those, f->mats.n);
    for (size_t i = 0; i < those.n; i++) those.p[i] = (Those){{0}};
    for (size_t i = 0; i < f->parts.n; i++) {
        const ProbePart *p = &f->parts.p[i];
        if (p->mat >= f->mats.n) continue;
        for (size_t t = p->from; t < p->to; t++) {
            const Tri *c = &AT(f->tris, t);
            const double a = (double)len(cross(sub(AT(f->at, c->v[1]), AT(f->at, c->v[0])), sub(AT(f->at, c->v[2]), AT(f->at, c->v[0])))) / 2.;
            if (!isfinite(a)) continue;
            area.p[p->mat] += a;
            if (p->has_uv) { uv.p[p->mat] = 1; PUSH(&own, AT(those, p->mat).tris, (uint32_t)t); }
        }
    }
    for (size_t i = 0; i < f->mats.n; i++) worn += area.p[i] > 0.;
    for (size_t i = 0; i < f->mats.n; i++) {
        if (!(area.p[i] > 0.)) continue;
        one(w, &f->mats.p[i], &those.p[i].tris, area.p[i], uv.p[i], worn == 1);
        if (uv.p[i] && worn < 200) seams(w, (uint32_t)i, worn == 1);
    }
    mem_close(&own);
}
