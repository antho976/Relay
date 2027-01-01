// Grain that is one pixel wide. Wood, hide and brushed metal change quickly across their grain and hardly along it; on pixels as long as they are wide the
// grain is then as fine as a pixel one way and twenty pixels long the other, and from near it reads as a smear. The same number of pixels, each narrower
// across the grain and longer along it, draws it sharp: nothing but how the UVs are stretched is wrong.
#include "skin_of/in.h"

enum { SIDE_ = 24, REACH = 7, STEPS_ = 1024 };
/// NEAR_M: a pixel smaller than this is hardly larger than one of the screen's at half a metre.
#define NEAR_M .0008
typedef struct { float across, along, area; uint32_t own, x, y; bool streaky; } Grain;
LIST(Grain, Grains);
typedef struct { const Dyed *d; const Picture *p; const DyedGrid *g; Grains all; size_t wide; } Grained;

static uint32_t owner(const Grained *w, size_t x, size_t y) { return AT(w->g->own, y * w->g->h / w->p->high * w->g->w + x * w->g->w / w->p->wide); }
static float light_(const Picture *p, size_t x, size_t y) { const Rgba c = p->px[y * p->wide + x]; return .2126f * (float)c.c[0] + .7152f * (float)c.c[1] + .0722f * (float)c.c[2]; }
/// How much it changes from a place to one `by` pixels farther `way`, as half of them have it: a nail or the edge of a board is not its grain.
static double change(const Picture *p, size_t x0, size_t y0, V2 way, float by) {
    uint32_t tall[STEPS_] = {0}, n = 0, k = 0;
    const float X = way.c[0] * by, Y = way.c[1] * by, fx = floorf(X), fy = floorf(Y), s = X - fx, t = Y - fy;
    const int64_t dx = (int64_t)fx, dy = (int64_t)fy;
    for (size_t y = y0; y < y0 + SIDE_; y++) for (size_t x = x0; x < x0 + SIDE_; x++) {
        const size_t i = (size_t)((int64_t)x + dx), j = (size_t)((int64_t)y + dy);
        const float there = (light_(p, i, j) * (1.f - s) + light_(p, i + 1, j) * s) * (1.f - t) + (light_(p, i, j + 1) * (1.f - s) + light_(p, i + 1, j + 1) * s) * t;
        const size_t step = place((double)(fabsf(there - light_(p, x, y)) * 4.f));
        SPOT(tall, step < STEPS_ ? step : STEPS_ - 1)++;
    }
    while (k < STEPS_ - 1 && (n += tall[k]) * 2 < SIDE_ * SIDE_) k++;
    return ((double)k + .5) / 4.;
}
static void grains(void *of, size_t from, size_t to) {
    Grained *w = of;
    const DyedStuff *a = w->d->a;
    const Picture *p = w->p;
    for (size_t b = from; b < to; b++) {
        const size_t x0 = REACH + b % w->wide * SIDE_, y0 = REACH + b / w->wide * SIDE_, mid = SIDE_ / 2;
        const uint32_t own = owner(w, x0 + mid, y0 + mid), is = dyed_chart(a, own);
        AT(w->all, b) = (Grain){.own = PROBE_NONE};
        if (own == PROBE_NONE) continue;
        bool whole = true;
        for (size_t k = 0; k < 9 && whole; k++) { const uint32_t o = owner(w, x0 - REACH + k % 3 * (mid + REACH), y0 - REACH + k / 3 * (mid + REACH)); whole = o != PROBE_NONE && dyed_chart(a, o) == is; }
        if (!whole) continue;
        double xx = 0., yy = 0., xy = 0., mean = 0.;
        for (size_t y = y0; y < y0 + SIDE_; y++) for (size_t x = x0; x < x0 + SIDE_; x++) {
            const float c = light_(p, x, y);
            const double gx = (double)(light_(p, x + 1, y) - c), gy = (double)(light_(p, x, y + 1) - c);
            xx += gx * gx; yy += gy * gy; xy += gx * gy; mean += (double)c;
        }
        mean /= (double)(SIDE_ * SIDE_);
        // The way it changes most, and the one it changes least.
        const double turn = .5 * atan2(2. * xy, xx - yy);
        const V2 d = {{(float)cos(turn), (float)sin(turn)}}, e = {{-d.c[1], d.c[0]}};
        // What a pixel is on the surface each way, by its triangle.
        const Tri3 t = dyed_tri(a->f, a->tris[own]);
        const V2 *u = a->uv[own];
        const double W = (double)p->wide, H = (double)p->high, ax = (double)(u[1].c[0] - u[0].c[0]) * W, ay = (double)(u[1].c[1] - u[0].c[1]) * H, bx = (double)(u[2].c[0] - u[0].c[0]) * W, by = (double)(u[2].c[1] - u[0].c[1]) * H, det = ax * by - ay * bx;
        if (!(fabs(det) > 1e-9)) continue;
        const V3 A = sub(t.p[1], t.p[0]), B = sub(t.p[2], t.p[0]), px = mul(sub(mul(A, (float)by), mul(B, (float)ay)), (float)(1. / det)), py = mul(sub(mul(B, (float)ax), mul(A, (float)bx)), (float)(1. / det));
        Grain g = {.across = len(add(mul(px, d.c[0]), mul(py, d.c[1]))), .along = len(add(mul(px, e.c[0]), mul(py, e.c[1]))), .own = own, .x = (uint32_t)(x0 + mid), .y = (uint32_t)(y0 + mid)};
        g.area = (float)(dyed_area(&t) / (fabs(det) / 2.) * (double)(SIDE_ * SIDE_));
        const double one = change(p, x0, y0, d, 1.f);
        // Seen at all; half of it and more gone in one pixel; and five along it changes less than one across does.
        if ((double)g.across > NEAR_M && g.across > .55f * g.along && one > .025 * most(mean, 25.) && one > .67 * change(p, x0, y0, d, 2.f) && change(p, x0, y0, e, 5.f) < .67 * one) {
            // Threads lie as evenly as they were woven, and the next but one or two is the same again: cloth, mail and ribs are no grain.
            g.streaky = true;
            for (int k = 2; k < 7 && g.streaky; k++) g.streaky = change(p, x0, y0, d, (float)k) > .75 * one;
        }
        AT(w->all, b) = g;
    }
}
static int by_across(const void *a, const void *b) { const Grain *x = a, *y = b; return rank(x->across) < rank(y->across) ? -1 : rank(x->across) > rank(y->across) ? 1 : 0; }
void dyed_streaks(Dyed *d) {
    Mem *m = d->m;
    const DyedStuff *a = d->a;
    const Picture *p = a->maps[PROBE_COLOR];
    // Of what is cut out, leaves and strips of hair, the picture is laid out by its strands already; what is laid again and again has other means.
    if (a->mat->clear || a->mat->cut || a->tiles || p->wide < 256 || p->high < 256) return;
    const DyedGrid g = dyed_grid(d, p);
    Grained w = {.d = d, .p = p, .g = &g, .wide = (p->wide - 2 * REACH - 1) / SIDE_};
    SIZED(m, w.all, w.wide * ((p->high - 2 * REACH - 1) / SIDE_));
    share(w.all.n, 32, d->threads, grains, &w);
    double all = 0., bad = 0.;
    Grains is = {0};
    ProbeSpots at = {0};
    Tri3s faces = {0};
    for (size_t i = 0; i < w.all.n; i++) {
        const Grain *x = &w.all.p[i];
        if (x->own == PROBE_NONE) continue;
        all += (double)x->area;
        if (!x->streaky) continue;
        bad += (double)x->area;
        PUSH(m, is, *x);
        const Tri3 t = dyed_tri(d->f, a->tris[x->own]);
        PUSH(m, at, ((ProbeSpot){dyed_at(a, &g, (size_t)x->x * g.w / p->wide, (size_t)x->y * g.h / p->high), x->area, 1, AT(d->f->part, a->tris[x->own]), NULL}));
        if (d->f->marked) PUSH(m, faces, t);
    }
    d->n->streaks = bad / most(all, 1e-12);
    // A fifth of it, and enough squares to be a stuff with a grain and no chance.
    if (is.n < 24 || !(bad > .2 * all) || !(all > .2 * a->area)) return;
    qsort(is.p, is.n, sizeof *is.p, by_across);
    const ProbeSpots seen = probe_grouped(m, &at, a->s->big * .08f);
    dyed_tell(d, "streaks", SAY("%sits grain is one pixel wide, %s, on %s of it, and its pixels are as long along the grain as across: a smear at half a metre. %s", a->of, probe_mm(m, (double)is.p[is.n / 2].across), dyed_share(m, bad / all), probe_where(m, d->f, &seen, 3, NULL)),
        "as many pixels, but 1.7 to 2.5 times narrower across the grain and as much longer along it: unwrap(along=the way it runs), or UVs of your own squeezed along and widened across; then paint by metres as before", at, "m2", faces);
}
