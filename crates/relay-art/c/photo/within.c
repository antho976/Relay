// See within.h.
#include "photo/within.h"
#include "review/apart.h"

enum { SIDE = 224, NODE = 12, WAYS = 9, RIM = 4 };
/// Of every channel what it says of which way the picture changes: xx, yy, xy, summed, so that what one does not show another may.
static void change(Mem *m, V3s *to, const Floats *v, const Flags *on, size_t w, size_t h, float by, unsigned threads) {
    const Floats a = sides_blur(m, v, on, w, h, 1.2f, threads);
    for (size_t y = 1; y + 1 < h; y++) {
        const float *t = SPAN(a, (y - 1) * w, w), *c = SPAN(a, y * w, w), *b = SPAN(a, (y + 1) * w, w);
        V3 *o = SPAN(*to, y * w, w);
        for (size_t x = 1; x + 1 < w; x++) {
            const float gx = (t[x + 1] - t[x - 1] + 2.f * (c[x + 1] - c[x - 1]) + b[x + 1] - b[x - 1]) * 0.125f * by, gy = (b[x - 1] + 2.f * b[x] + b[x + 1] - t[x - 1] - 2.f * t[x] - t[x + 1]) * 0.125f * by;
            o[x].c[0] += gx * gx;
            o[x].c[1] += gy * gy;
            o[x].c[2] += gx * gy;
        }
    }
}
static V3s nothing(Mem *m, size_t n) { V3s o = {0}; SIZED(m, o, n); FILL(o, ((V3){{0.f, 0.f, 0.f}})); return o; }
/// Clear of the outline: that was compared already.
static size_t cleared(Mem *m, Flags *in, size_t w, size_t h) {
    const size_t n = w * h;
    size_t held = 0;
    Flags was = {0};
    SIZED(m, was, n);
    for (int k = 0; k < RIM; k++) {
        copy(was.p, in->p, n);
        for (size_t i = 0; i < n; i++) if (was.p[i]) { const size_t x = i % w, y = i / w; in->p[i] = x && y && x + 1 < w && y + 1 < h && was.p[i - 1] && was.p[i + 1] && was.p[i - w] && was.p[i + w]; }
    }
    for (size_t i = 0; i < n; i++) held += in->p[i];
    return held;
}
PhotoWithin photo_within(Mem *m, const CutOf *cut, const Rgbas *px, unsigned threads) {
    PhotoWithin o = {0};
    size_t b[4];
    Mem own;
    mem_open(&own);
    subject_bounds(cut, b);
    if (b[2] <= b[0] || b[3] <= b[1]) { b[0] = b[1] = 0; b[2] = cut->w; b[3] = cut->h; }
    const size_t edge = (b[2] - b[0] > b[3] - b[1] ? b[2] - b[0] : b[3] - b[1]) / 25 + 1;
    for (int i = 0; i < 2; i++) { const size_t end = i ? cut->h : cut->w; b[i] = b[i] > edge ? b[i] - edge : 0; b[i + 2] = b[i + 2] + edge < end ? b[i + 2] + edge : end; }
    const size_t w = b[2] - b[0], h = b[3] - b[1], most_ = w > h ? w : h;
    const float by = leastf((float)SIDE / (float)most_, 1.f);
    o.w = place((double)roundf((float)w * by));
    o.h = place((double)roundf((float)h * by));
    if (!o.w) o.w = 1;
    if (!o.h) o.h = 1;
    for (int i = 0; i < 4; i++) o.box[i] = (float)b[i] / (float)(i % 2 ? cut->h : cut->w);
    Rgbas part = {0}, there = {0};
    SIZED(&own, part, w * h);
    SIZED(&own, there, w * h);
    for (size_t i = 0; i < w * h; i++) { const size_t at = (i / w + b[1]) * cut->w + i % w + b[0]; const uint8_t x = AT(cut->mask, at) ? 255 : 0; part.p[i] = AT(*px, at); there.p[i] = (Rgba){{x, x, x, 255}}; }
    const size_t to[2] = {o.w, o.h}, n = o.w * o.h;
    part = snap_shrink(&own, w, h, &AT(part, 0), to, threads);
    there = snap_shrink(&own, w, h, &AT(there, 0), to, threads);
    Floats l = {0};
    SIZED(m, o.on, n);
    SIZED(&own, l, n);
    for (size_t i = 0; i < n; i++) { o.on.p[i] = AT(there, i).c[0] >= 128; l.p[i] = subject_lab(AT(part, i)).c[0]; }
    Flags in = {0};
    SIZED(&own, in, n);
    copy(in.p, o.on.p, n);
    const float held = (float)cleared(&own, &in, o.w, o.h);
    o.tells = held / (held + 2500.f);
    o.runs = nothing(m, n);
    change(&own, &o.runs, &l, &o.on, o.w, o.h, 1.f, threads);
    mem_close(&own);
    return o;
}

/// The places the lines are gathered at, `NODE` pixels apart, each from all round it.
typedef struct { size_t w, h; } Net;
static size_t reached(size_t at, float k[4]) {
    const float u = ((float)at + 0.5f) / (float)NODE, f = u - floorf(u), g = 1.f - f;
    k[0] = g * g * g / 6.f;
    k[1] = (3.f * f * f * f - 6.f * f * f + 4.f) / 6.f;
    k[2] = (3.f * g * g * g - 6.f * g * g + 4.f) / 6.f;
    k[3] = f * f * f / 6.f;
    return place((double)floorf(u));
}
/// `v`, of which there are `many` a pixel, gathered at the net's places, `many` each.
static void gathered(const Net *n, const float *v, size_t many, size_t x, size_t y, Floats *out) {
    float kx[4], ky[4];
    const size_t cx = reached(x, kx), cy = reached(y, ky);
    for (size_t j = 0; j < 4; j++) for (size_t i = 0; i < 4; i++) { const float k = kx[i] * ky[j]; float *o = SPAN(*out, ((cy + j) * n->w + cx + i) * many, many); for (size_t q = 0; q < many; q++) o[q] += k * v[q]; }
}
/// Softened over the net, five places wide.
static void soften(Mem *m, const Net *n, Floats *v) {
    static const float K[5] = {1.f / 16.f, 4.f / 16.f, 6.f / 16.f, 4.f / 16.f, 1.f / 16.f};
    Floats a = {0};
    SIZED(m, a, v->n);
    for (int way = 0; way < 2; way++) {
        for (size_t y = 0; y < n->h; y++) for (size_t x = 0; x < n->w; x++) {
            float s = 0.f;
            for (int64_t k = -2; k < 3; k++) {
                const int64_t u = (int64_t)x + (way ? 0 : k), t = (int64_t)y + (way ? k : 0);
                if (u >= 0 && t >= 0 && u < (int64_t)n->w && t < (int64_t)n->h) s += K[k + 2] * AT(*v, (size_t)t * n->w + (size_t)u);
            }
            a.p[y * n->w + x] = s;
        }
        copy(v->p, a.p, v->n * sizeof *v->p);
    }
}
/// At each place of the net how much runs each way, once what is strong there is made as strong as elsewhere and what runs so everywhere is taken off.
static Floats lines_of(Mem *m, const Net *n, const V3s *runs, const Flags *in, const Floats *holds, const Floats *round, float held, size_t w, size_t h) {
    Floats much = {0}, all = {0}, out = {0};
    SIZED(m, much, w * h);
    SIZED(m, all, n->w * n->h);
    SIZED(m, out, n->w * n->h * WAYS);
    FILL(all, 0.f);
    FILL(out, 0.f);
    for (size_t i = 0; i < w * h; i++) {
        much.p[i] = 0.f;
        if (!in->p[i]) continue;
        const V3 t = AT(*runs, i);
        const float d = t.c[0] - t.c[1];
        much.p[i] = sqrtf(sqrtf(d * d + 4.f * t.c[2] * t.c[2]));
        gathered(n, &much.p[i], 1, i % w, i / w, &all);
    }
    soften(m, n, &all);
    for (size_t i = 0; i < w * h; i++) {
        if (!in->p[i] || !(much.p[i] > 0.f)) continue;
        // How much there is round here on the whole: between the places of the net.
        const float u = ((float)(i % w) + 0.5f) / (float)NODE + 1.f, v = ((float)(i / w) + 0.5f) / (float)NODE + 1.f, fu = u - floorf(u), fv = v - floorf(v);
        const size_t at = place((double)floorf(v)) * n->w + place((double)floorf(u));
        const float a = (AT(all, at) * (1.f - fu) + AT(all, at + 1) * fu) * (1.f - fv) + (AT(all, at + n->w) * (1.f - fu) + AT(all, at + n->w + 1) * fu) * fv;
        const float c = (AT(*round, at) * (1.f - fu) + AT(*round, at + 1) * fu) * (1.f - fv) + (AT(*round, at + n->w) * (1.f - fu) + AT(*round, at + n->w + 1) * fu) * fv;
        const float k = leastf(much.p[i] / (a / mostf(c, 0.05f * (float)(NODE * NODE)) + 0.004f), 3.f);
        const V3 t = runs->p[i];
        float way = 0.5f * atan2f(2.f * t.c[2], t.c[0] - t.c[1]) / 3.14159265f * (float)WAYS, by[WAYS] = {0.f};
        if (way < 0.f) way += (float)WAYS;
        const float f = way - floorf(way);
        const size_t q = place((double)way) % WAYS;
        by[q] = k * (1.f - f);
        by[(q + 1) % WAYS] = k * f;
        gathered(n, by, WAYS, i % w, i / w, &out);
    }
    float mean[WAYS] = {0.f};
    for (size_t i = 0; i < out.n; i++) mean[i % WAYS] += out.p[i];
    for (size_t i = 0; i < out.n; i++) out.p[i] -= mean[i % WAYS] / held * AT(*holds, i / WAYS);
    return out;
}
float photo_alike(const PhotoWithin *p, const BodyOf *b, const Mesh *s, const Eye *eye, unsigned threads) {
    Mem own;
    mem_open(&own);
    const size_t w = p->w, h = p->h, n = w * h;
    const SeeCam all = {*eye, {0.f, 0.f}}, cam = see_crop(&all, p->box);
    const SeePhoto mine = see_photo(&own, b, s, &cam, (size_t[2]){w, h}, 1, (SeeLight){0.f, 50.f, 1.f, false}, threads);
    const SeeSeen seen = see_seen(&own, s, &cam, (size_t[2]){w, h}, NULL, threads);
    const V3s face = see_facing(&own, s, &cam, &seen, threads);
    Flags on = {0}, in = {0};
    Floats v = {0};
    V3s runs = nothing(&own, n);
    SIZED(&own, on, n);
    SIZED(&own, in, n);
    SIZED(&own, v, n);
    for (size_t i = 0; i < n; i++) { on.p[i] = seen.tri.p[i] != SEE_NONE; in.p[i] = on.p[i] && p->on.p[i]; v.p[i] = on.p[i] ? subject_lab(mine.px.p[i]).c[0] : 0.f; }
    change(&own, &runs, &v, &on, w, h, 1.f, threads);
    for (int k = 0; k < 3; k++) { for (size_t i = 0; i < n; i++) v.p[i] = face.p[i].c[k]; change(&own, &runs, &v, &on, w, h, 0.3f, threads); }
    const float held = (float)cleared(&own, &in, w, h);
    const Net net = {w / NODE + 5, h / NODE + 5};
    Floats holds = {0};
    SIZED(&own, holds, net.w * net.h);
    FILL(holds, 0.f);
    const float one = 1.f;
    for (size_t i = 0; i < n; i++) if (in.p[i]) gathered(&net, &one, 1, i % w, i / w, &holds);
    double k[3] = {0., 0., 0.};
    if (held > 60.f) {
        Floats round_ = {0};
        SIZED(&own, round_, holds.n);
        copy(round_.p, holds.p, holds.n * sizeof *holds.p);
        soften(&own, &net, &round_);
        const Floats a = lines_of(&own, &net, &p->runs, &in, &holds, &round_, held, w, h), c = lines_of(&own, &net, &runs, &in, &holds, &round_, held, w, h);
        for (size_t i = 0; i < a.n; i++) { const double x = (double)a.p[i], y = (double)AT(c, i); k[0] += x * x; k[1] += y * y; k[2] += x * y; }
    }
    mem_close(&own);
    return k[0] > 0. && k[1] > 0. ? (float)(k[2] / sqrt(k[0] * k[1])) : 0.f;
}
