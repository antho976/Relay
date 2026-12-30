// Marks of the colour, and what answers them.
#include "caught/in.h"

enum { NEAR_ = 1, WIDE_ = 6, T = CAUGHT_TILE, W = CAUGHT_WIDE, RIM = CAUGHT_RIM };
static const float MARK = .05f, LEAN = .07f /* of 4 degrees */, SHINE = .04f, METAL = .1f, CREASE = .2f /* 11 degrees */;
typedef struct { double in, marks, strong, bare, relief, shine, mesh, flat, ground, rough, metal, dark, lean, lean_all, n; } Tile_;
LIST(Tile_, Tiles_);
typedef struct { const CaughtStuff *s; Tiles_ all; size_t across; uint8_t *marked; } Job_;
/// Whether the surface goes on evenly round a pixel: -1 it ends or another piece begins, 1 the mesh itself has an edge there, 0 neither. What is round all over turns as much
/// further out as it does here, and answers nothing.
static int round_(const CaughtStuff *s, size_t x, size_t y, uint32_t own) {
    static const int BY[4][2] = {{1, 0}, {0, 1}, {1, 1}, {-1, 1}}, FAR[3] = {3, 5, 7};
    int o = 0;
    for (int k = 0; k < 4; k++) {
        uint32_t t[3][2];
        for (int f = 0; f < 3; f++) for (int d = 0; d < 2; d++) {
            const int far = (d ? -1 : 1) * (k < 2 ? FAR[f] : FAR[f] * 5 / 7);
            t[f][d] = caught_own(s, (int64_t)x + BY[k][0] * far, (int64_t)y + BY[k][1] * far);
            if (t[f][d] == CAUGHT_NONE || (!s->tiled && AT(s->chart, t[f][d]) != s->chart.p[own])) return -1;
        }
        if (o || s->tiled || dot(AT(s->face, t[0][0]), AT(s->face, t[0][1])) > .981f) continue;
        float turn[2];
        for (int f = 0; f < 2; f++) { const V3 a = AT(s->face, t[f * 2][0]), b = AT(s->face, t[f * 2][1]); turn[f] = atan2f(len(cross(a, b)), dot(a, b)); }
        if (turn[0] > CREASE && turn[0] > .7f * turn[1]) o = 1;
    }
    return o;
}
static void tiles(void *of, size_t from, size_t to) {
    Job_ *o = of;
    const CaughtStuff *s = o->s;
    CaughtTile t;
    float near[W * W], wide[W * W], n[2][W * W], r[W * W], k[W * W], lean[W * W];
    for (size_t i = from; i < to; i++) {
        Tile_ *q = &AT(o->all, i);
        const size_t tx = i % o->across * T, ty = i / o->across * T;
        if (!caught_tile(s, tx, ty, &t)) continue;
        caught_mean(t.l, NEAR_, near);
        caught_mean(t.l, WIDE_, wide);
        caught_mean(t.r, WIDE_, r);
        caught_mean(t.k, WIDE_, k);
        for (int d = 0; d < 2; d++) caught_mean(t.n[d], WIDE_, n[d]);
        for (int at = 0; at < W * W; at++) { const float a = t.n[0][at] - n[0][at], b = t.n[1][at] - n[1][at]; lean[at] = a * a + b * b; }
        for (size_t y = 0; y < T && ty + y < s->h; y++) for (size_t x = 0; x < T && tx + x < s->w; x++) {
            const uint32_t own = s->own.p[(ty + y) * s->w + tx + x];
            if (own == CAUGHT_NONE) continue;
            const int at = ((int)y + RIM) * W + (int)x + RIM;
            const float by = near[at] - wide[at];
            if (fabsf(by) < .02f) { q->in += 1.; q->ground += 1.; q->flat += fabsf(t.l[at] - near[at]) < .004f; q->lean_all += (double)lean[at]; continue; }
            if (fabsf(by) < MARK) { q->in += 1.; q->lean_all += (double)lean[at]; continue; }
            // Right beside something strong all is a little the other way, only for being beside it: that is no mark.
            bool beside = false;
            for (int j = -6; j <= 6 && !beside; j += 3) for (int u = -6; u <= 6; u += 3) { const int k_ = at + j * W + u; beside |= (near[k_] - wide[at]) * by < 0.f && fabsf(near[k_] - wide[at]) > 2.5f * fabsf(by); }
            if (beside) { q->in += 1.; q->lean_all += (double)lean[at]; continue; }
            const int goes = round_(s, tx + x, ty + y, own);
            if (goes < 0) continue;
            const double w = (double)fabsf(by);
            o->marked[(ty + y) * s->w + tx + x] = (uint8_t)(withinf(fabsf(by) * 254.f, 1.f, 127.f) + (by < 0.f ? 128.f : 0.f));
            float l = 0.f, h = 0.f, e = 0.f;
            for (int j = -2; j <= 2; j++) for (int u = -2; u <= 2; u++) l = mostf(l, lean[at + j * W + u]);
            for (int j = -1; j <= 1; j++) for (int u = -1; u <= 1; u++) { h = mostf(h, fabsf(t.r[at + j * W + u] - r[at])); e = mostf(e, fabsf(t.k[at + j * W + u] - k[at])); }
            q->in += 1.; q->marks += 1.; q->strong += w; q->lean_all += (double)lean[at];
            if (goes) q->mesh += w;
            else if (l > LEAN * LEAN) q->relief += w;
            else if (h > SHINE || e > METAL) q->shine += w;
            else { q->bare += w; q->n += 1.; q->rough += (double)t.r[at]; q->metal += (double)t.k[at]; q->dark += by < 0.f; q->lean += (double)sqrtf(l); }
        }
    }
}
void caught_drawn(Mem *m, const CaughtStuff *s, Flags *marked, CaughtDrawn *out) {
    SIZED(m, *marked, s->w * s->h);
    FILL(*marked, 0);
    Job_ o = {.s = s, .marked = marked->p, .across = (s->w + T - 1) / T};
    Tile_ all = {0};
    size_t many = 0, some = 0;
    double most_ = 0.;
    *out = (CaughtDrawn){0};
    SIZED(m, o.all, o.across * ((s->h + T - 1) / T));
    FILL(o.all, ((Tile_){0}));
    share(o.all.n, 8, s->threads, tiles, &o);
    for (size_t i = 0; i < o.all.n; i++) {
        const Tile_ *q = &o.all.p[i];
        double *to = (double *)&all;
        for (size_t k = 0; k < sizeof all / sizeof(double); k++) to[k] += ((const double *)q)[k];
        if (q->in < T * T * .3) continue;
        many++;
        some += q->n > .02 * q->in;
        if (q->bare * (q->strong > 0. ? q->bare / q->strong : 0.) > most_) { most_ = q->bare * q->bare / q->strong; out->x = (uint32_t)(i % o.across * T); out->y = (uint32_t)(i / o.across * T); out->worst = q->bare / q->strong; }
    }
    if (!(all.in > 0.)) return;
    out->marks = all.marks / all.in;
    out->spread = many ? (double)some / (double)many : 0.;
    out->flat = all.ground > 0. ? all.flat / all.ground : 0.;
    out->lean_all = atan(sqrt(all.lean_all / all.in)) * 57.29578;
    if (all.strong > 0.) { out->bare = all.bare / all.strong; out->relief = all.relief / all.strong; out->shine = all.shine / all.strong; out->mesh = all.mesh / all.strong; }
    if (all.n > 0.) { out->rough = all.rough / all.n; out->metal = all.metal / all.n; out->dark = all.dark / all.n; out->strong = all.bare / all.n; out->lean = atan(all.lean / all.n) * 57.29578; }
}
