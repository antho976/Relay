// A stuff laid out as it is looked at: places spread evenly over its surface with what its pictures say there, and which of its triangles each pixel shows.
#include "skin_of/in.h"

enum { PLACES = 24000, LEAST = 1200, BAND_ = 64, SIDE = 2048 };
const char *dyed_hex(Mem *m, V3 c) {
    int b[3];
    for (int k = 0; k < 3; k++) b[k] = (int)place((double)(material_to_srgb(withinf(c.c[k], 0.f, 1.f)) * 255.f) + .5);
    return SAY("#%02x%02x%02x", b[0], b[1], b[2]);
}
const char *dyed_share(Mem *m, double x) { x *= 100.; return x >= 10. ? SAY("%.0f %%", x) : SAY("%.2g %%", x); }
void dyed_tell(Dyed *d, const char *check, const char *message, const char *fix, ProbeSpots at, const char *unit, Tri3s faces) {
    const float reach = d->a->s->big * .08f;
    if (at.n) at = probe_grouped(d->m, &at, reach);
    PUSH(d->m, *d->out, ((ProbeFind){check, false, message, fix, at, unit, false, {faces, {0}, faces.n ? reach : 0.f}}));
}
double dyed_metres(const DyedStuff *a, uint32_t i, size_t w, size_t h) {
    const Tri3 p = dyed_tri(a->f, a->tris[i]);
    const V2 *u = a->uv[i];
    const double flat = fabs(((double)u[1].c[0] - (double)u[0].c[0]) * ((double)u[2].c[1] - (double)u[0].c[1]) - ((double)u[1].c[1] - (double)u[0].c[1]) * ((double)u[2].c[0] - (double)u[0].c[0])) / 2. * (double)w * (double)h;
    return flat > 1e-9 ? sqrt(dyed_area(&p) / flat) : 0.;
}
V3 dyed_at(const DyedStuff *a, const DyedGrid *g, size_t x, size_t y) {
    const uint32_t i = AT(g->own, y * g->w + x);
    if (i >= a->n) return v3(0.f, 0.f, 0.f);
    const Tri3 p = dyed_tri(a->f, a->tris[i]);
    const V2 *u = a->uv[i];
    const double X = ((double)x + .5) / (double)g->w - (double)u[0].c[0], Y = ((double)y + .5) / (double)g->h - (double)u[0].c[1], ax = (double)(u[1].c[0] - u[0].c[0]), ay = (double)(u[1].c[1] - u[0].c[1]), bx = (double)(u[2].c[0] - u[0].c[0]), by = (double)(u[2].c[1] - u[0].c[1]), det = ax * by - ay * bx;
    if (!(fabs(det) > 1e-18) || a->tiles) return mul(add(add(p.p[0], p.p[1]), p.p[2]), 1.f / 3.f);
    const float s = (float)within((X * by - Y * bx) / det, 0., 1.), t = (float)within((ax * Y - ay * X) / det, 0., 1.);
    return add(p.p[0], add(mul(sub(p.p[1], p.p[0]), s), mul(sub(p.p[2], p.p[0]), t)));
}

/// `first`, `which`: the triangles that reach into each band, in their order: of thousands few lie in one.
typedef struct { const DyedStuff *a; DyedGrid *g; Ids first, which; } Raster;
static void raster(void *of, size_t from, size_t to) {
    const Raster *r = of;
    const DyedStuff *a = r->a;
    const size_t w = r->g->w;
    uint32_t *own = SPAN(r->g->own, from * w, (to - from) * w);
    for (size_t i = 0; i < (to - from) * w; i++) own[i] = PROBE_NONE;
    for (uint32_t q = AT(r->first, from / BAND_); q < AT(r->first, from / BAND_ + 1); q++) {
        const uint32_t t = AT(r->which, q);
        double x[3], y[3];
        for (int k = 0; k < 3; k++) { x[k] = (double)a->uv[t][k].c[0] * (double)w; y[k] = (double)a->uv[t][k].c[1] * (double)r->g->h; }
        const double ylo = least(y[0], least(y[1], y[2])), yhi = most(y[0], most(y[1], y[2]));
        if (!(yhi > (double)from - 1.) || !(ylo < (double)to + 1.)) continue;
        double all = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
        if (!(fabs(all) > 1e-12)) continue;
        if (all < 0.) { double b = x[1]; x[1] = x[2]; x[2] = b; b = y[1]; y[1] = y[2]; y[2] = b; }
        const size_t x0 = place(floor(least(x[0], least(x[1], x[2])))), x1 = place(least(ceil(most(x[0], most(x[1], x[2]))), (double)w));
        const size_t y0 = place(most(floor(ylo), (double)from)), y1 = place(least(ceil(yhi), (double)to));
        for (size_t j = y0; j < y1; j++) {
            const double Y = (double)j + .5000071;
            for (size_t i = x0; i < x1; i++) {
                const double X = (double)i + .5000131;
                if ((x[1] - x[0]) * (Y - y[0]) - (X - x[0]) * (y[1] - y[0]) >= 0. && (x[2] - x[1]) * (Y - y[1]) - (X - x[1]) * (y[2] - y[1]) >= 0. && (x[0] - x[2]) * (Y - y[2]) - (X - x[2]) * (y[0] - y[2]) >= 0.) own[(j - from) * w + i] = t;
            }
        }
    }
}
DyedGrid dyed_grid(Dyed *d, const Picture *p) {
    Mem *m = d->m;
    const DyedStuff *a = d->a;
    DyedGrid g = {p->wide, p->high, {0}};
    while (g.w > SIDE || g.h > SIDE) { g.w = g.w > 1 ? g.w / 2 : 1; g.h = g.h > 1 ? g.h / 2 : 1; }
    if (a->tiles) { SIZED(m, g.own, g.w * g.h); FILL(g.own, 0); return g; }
    // Thousands of faces that each show most of one picture are looked at more coarsely, or it would take minutes.
    double boxes = 0.;
    for (size_t i = 0; i < a->n; i++) {
        double side[2];
        for (int c = 0; c < 2; c++) { const V2 *u = a->uv[i]; side[c] = within((double)mostf(u[0].c[c], mostf(u[1].c[c], u[2].c[c])), 0., 1.) - within((double)leastf(u[0].c[c], leastf(u[1].c[c], u[2].c[c])), 0., 1.); }
        boxes += side[0] * side[1];
    }
    while (boxes * (double)g.w * (double)g.h > 5e8 && g.w > 64 && g.h > 64) { g.w /= 2; g.h /= 2; }
    if (d->grid.own.n && d->grid.w == g.w && d->grid.h == g.h) return d->grid;
    SIZED(m, g.own, g.w * g.h);
    Raster r = {.a = a, .g = &g};
    const size_t bands = (g.h + BAND_ - 1) / BAND_;
    SIZED(m, r.first, bands + 1);
    FILL(r.first, 0);
    // Counted, then laid down: twice the same walk.
    for (int pass = 0; pass < 2; pass++) {
        for (size_t t = 0; t < a->n; t++) {
            const V2 *u = a->uv[t];
            const double h = (double)g.h, lo = (double)leastf(u[0].c[1], leastf(u[1].c[1], u[2].c[1])) * h - 2., hi = (double)mostf(u[0].c[1], mostf(u[1].c[1], u[2].c[1])) * h + 2.;
            if (!(hi > 0.) || !(lo < h)) continue;
            const size_t b0 = place(most(lo, 0.)) / BAND_, b1 = place(least(hi, h - 1.)) / BAND_;
            for (size_t b = b0; b <= b1 && b < bands; b++) { if (pass) AT(r.which, r.first.p[b]++) = (uint32_t)t; else AT(r.first, b + 1)++; }
        }
        if (!pass) { for (size_t b = 0; b < bands; b++) r.first.p[b + 1] += r.first.p[b]; SIZED(m, r.which, r.first.p[bands]); }
        else { for (size_t b = bands; b > 0; b--) r.first.p[b] = r.first.p[b - 1]; r.first.p[0] = 0; }
    }
    share(g.h, BAND_, d->threads, raster, &r);
    return d->grid = g;
}

// ---- places on the surface
static float dice(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return (float)(*s >> 8) / 16777216.f; }
static size_t wrapped(double x, size_t n) { x -= floor(x); const size_t i = place(x * (double)n); return i < n ? i : n - 1; }
/// The mean of a pixel and four near it, each of the four numbers from 0 to 1; `light`: the first three in linear light.
static void taps(const Picture *p, const Linear *line, V2 u, bool light, float out[4]) {
    static const int BY[5][2] = {{0, 0}, {2, 0}, {-2, 0}, {0, 2}, {0, -2}};
    for (int k = 0; k < 4; k++) out[k] = 0.f;
    for (int i = 0; i < 5; i++) {
        const int far = p->wide >= 256 && p->high >= 256 ? 1 : 0;
        const Rgba c = p->px[wrapped((double)u.c[1] + (double)(BY[i][1] * far) / (double)p->high, p->high) * p->wide + wrapped((double)u.c[0] + (double)(BY[i][0] * far) / (double)p->wide, p->wide)];
        for (int k = 0; k < 4; k++) out[k] += (light && k < 3 ? line->t[c.c[k]] : (float)c.c[k] / 255.f) * .2f;
    }
}
static double flat_in(const DyedStuff *a, size_t i) { const V2 *u = a->uv[i]; return fabs(((double)u[1].c[0] - (double)u[0].c[0]) * ((double)u[2].c[1] - (double)u[0].c[1]) - ((double)u[1].c[1] - (double)u[0].c[1]) * ((double)u[2].c[0] - (double)u[0].c[0])) / 2.; }
static void places(Dyed *d) {
    Mem *m = d->m;
    const DyedStuff *a = d->a;
    const ProbeMat *mat = a->mat;
    const size_t want = place(within((double)PLACES * a->area / most(a->s->area, 1e-12), (double)LEAST, (double)PLACES));
    const double each = a->area / (double)want;
    double left = .5;
    uint32_t seed = 7;
    size_t asked = 0;
    float most_ = 0.f;
    if (!(each > 0.)) return;
    for (size_t i = 0; i < a->n; i++) {
        const Tri3 p = dyed_tri(d->f, a->tris[i]);
        const uint32_t *v = AT(d->f->tris, a->tris[i]).v;
        const bool plain = !a->maps[PROBE_COLOR] || flat_in(a, i) * (double)a->maps[PROBE_COLOR]->wide * (double)a->maps[PROBE_COLOR]->high < 4.;
        for (left += dyed_area(&p) / each; left >= 1.; left -= 1.) {
            float s = dice(&seed), t = dice(&seed), c[4], o[4];
            if (s + t > 1.f) { s = 1.f - s; t = 1.f - t; }
            const float r = 1.f - s - t;
            const V2 u = {{a->uv[i][0].c[0] * r + a->uv[i][1].c[0] * s + a->uv[i][2].c[0] * t, a->uv[i][0].c[1] * r + a->uv[i][1].c[1] * s + a->uv[i][2].c[1] * t}};
            DyedSpot x = {.at = add(add(mul(p.p[0], r), mul(p.p[1], s)), mul(p.p[2], t)), .way = unit(cross(sub(p.p[1], p.p[0]), sub(p.p[2], p.p[0]))), .light = v3(mat->color[0], mat->color[1], mat->color[2]), .rough = mat->rough, .metal = mat->metal, .shade = 1.f, .tri = a->tris[i], .plain = plain};
            float there = mat->color[3];
            if (a->maps[PROBE_COLOR]) { taps(a->maps[PROBE_COLOR], &d->line, u, true, c); for (int k = 0; k < 3; k++) x.light.c[k] *= c[k]; there *= c[3]; }
            for (int k = 0; k < 3; k++) x.light.c[k] *= (d->line.t[AT(d->f->color, v[0]).c[k]] + d->line.t[AT(d->f->color, v[1]).c[k]] + d->line.t[AT(d->f->color, v[2]).c[k]]) / 3.f;
            asked++;
            most_ = mostf(most_, there);
            if (mat->cut && there < .5f) continue;
            if (a->maps[PROBE_ROUGH]) { taps(a->maps[PROBE_ROUGH], &d->line, u, false, o); x.rough *= o[1]; x.metal *= o[2]; }
            if (a->maps[PROBE_DARK]) { taps(a->maps[PROBE_DARK], &d->line, u, false, o); x.shade = o[0]; }
            // What shines by itself is black by right where no light falls on it.
            if (mat->glows && a->maps[PROBE_GLOW]) { taps(a->maps[PROBE_GLOW], &d->line, u, false, o); if (o[0] + o[1] + o[2] > .15f) continue; }
            x.seen = .2126f * x.light.c[0] + .7152f * x.light.c[1] + .0722f * x.light.c[2];
            PUSH(m, d->spots, x);
        }
    }
    // Whatever the file cuts at, of what has no more than that nothing is drawn.
    const ProbeSpots none = {0};
    const Tri3s bare = {0};
    if (mat->cut && asked >= 100 && most_ < .02f) dyed_tell(d, "cut_empty", SAY("%snothing of it is drawn: it is cut out by its alpha, and that is 0 all over it", a->of), a->maps[PROBE_COLOR] ? "alpha 255 in its colour picture where it is to be seen, or its UVs where the picture has something" : "an alpha of 1 in its colour, or no cut-out", none, NULL, bare);
}

void dyed_look(Mem *m, const DyedStuff *a, unsigned threads, DyedWhole *whole_, DyedNumbers *numbers, ProbeFinds *out) {
    if (!a->n || !a->mat) return;
    DyedNumbers none = {0};
    Mem own;
    ProbeFinds found = {0};
    mem_open(&own);
    Dyed d = {.m = &own, .a = a, .f = a->f, .threads = threads, .n = numbers ? numbers : &none, .out = &found};
    material_linear(&d.line);
    places(&d);
    for (size_t i = 0; i < d.spots.n; i++) d.n->plain += (d.spots.p[i].plain ? 1. : 0.) / (double)d.spots.n;
    dyed_colours(&d);
    if (a->maps[PROBE_NORMAL]) dyed_relief(&d);
    if (a->maps[PROBE_COLOR]) { dyed_edges(&d); dyed_streaks(&d); dyed_again(&d); }
    // Of a palette of plain colours nothing can be told: each face has one of its own.
    // Glass, and what is shown as it was painted whatever the light, say nothing of light painted in.
    // A card cut out by its picture is hair, feathers or a leaf: from root to tip it is of more than one colour, and how it bends is how it grew.
    if (whole_ && !a->mat->clear && !a->mat->unlit && !a->mat->cut) for (size_t i = 0; i < d.spots.n; i++) if (!d.spots.p[i].plain) PUSH(whole_->m, whole_->spots, d.spots.p[i]);
    MEM_KEEP(m, &own, MEM_ROOT(found));
    for (size_t i = 0; i < found.n; i++) PUSH(m, *out, found.p[i]);
}
void dyed_normals(Mem *m, const DyedStuff *a, unsigned threads, ProbeFinds *out) {
    DyedNumbers none = {0};
    Mem own;
    ProbeFinds found = {0};
    if (!a->n || !a->maps[PROBE_NORMAL]) return;
    mem_open(&own);
    Dyed d = {.m = &own, .a = a, .f = a->f, .threads = threads, .n = &none, .out = &found};
    dyed_relief(&d);
    MEM_KEEP(m, &own, MEM_ROOT(found));
    for (size_t i = 0; i < found.n; i++) PUSH(m, *out, found.p[i]);
}
