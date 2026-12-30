// The pictures of a file, made ready to be read at any size: see AdoptSteps.
#include "adopt/in.h"

static size_t turned_in(int64_t x, size_t n) { int64_t k = x % (int64_t)n; return (size_t)(k < 0 ? k + (int64_t)n : k); }
/// Marks the pixels a triangle covers, and those its edge runs through. `left`: how many more are looked at of all faces together.
static void cover(Flags *shown, size_t wide_, size_t high, const V2 at[3], double *left) {
    double x[3], y[3], lo[2] = {DBL_MAX, DBL_MAX}, hi[2] = {-DBL_MAX, -DBL_MAX};
    for (int k = 0; k < 3; k++) {
        x[k] = (double)at[k].c[0] * (double)wide_ - .5; y[k] = (double)at[k].c[1] * (double)high - .5;
        if (!isfinite(x[k]) || !isfinite(y[k]) || fabs(x[k]) > 1e7 || fabs(y[k]) > 1e7) return;
        lo[0] = least(lo[0], x[k]); hi[0] = most(hi[0], x[k]); lo[1] = least(lo[1], y[k]); hi[1] = most(hi[1], y[k]);
    }
    if (hi[0] - lo[0] > (double)wide_ * 2. || hi[1] - lo[1] > (double)high * 2.) return;
    *left -= (hi[0] - lo[0] + 2.) * (hi[1] - lo[1] + 2.);
    if (*left < 0.) return;
    double e[3][3], turn = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]), s = turn < 0. ? -1. : 1.;
    for (int k = 0; k < 3; k++) {
        const int j = (k + 1) % 3;
        const double a = -(y[j] - y[k]) * s, b = (x[j] - x[k]) * s;
        e[k][0] = a; e[k][1] = b; e[k][2] = -(a * x[k] + b * y[k]) + (fabs(a) + fabs(b)) * .75;       // three quarters of a pixel past the edge
    }
    for (int64_t j = (int64_t)floor(lo[1] - .75); j <= (int64_t)ceil(hi[1] + .75); j++) for (int64_t i = (int64_t)floor(lo[0] - .75); i <= (int64_t)ceil(hi[0] + .75); i++) {
        bool in = true;
        for (int k = 0; k < 3; k++) in &= e[k][0] * (double)i + e[k][1] * (double)j + e[k][2] >= 0.;
        if (in) AT(*shown, turned_in(j, high) * wide_ + turned_in(i, wide_)) = 1;
    }
}
typedef struct { const Rgba *from; const uint8_t *had; size_t wide, high, w; Rgba *to; uint8_t *has; bool light; const float *bright; const uint8_t *back; } Halving;
enum { BACK = 4096 };
static void halved(void *of, size_t from, size_t to) {
    const Halving *h = of;
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < h->w; x++) {
        float sum[4] = {0.f}, n = 0.f;
        for (size_t k = 0; k < 4; k++) {
            const size_t i = x * 2 + (k & 1), j = y * 2 + (k >> 1), at = (j < h->high ? j : h->high - 1) * h->wide + (i < h->wide ? i : h->wide - 1);
            if (!h->had[at]) continue;
            for (int c = 0; c < 4; c++) sum[c] += h->light && c < 3 ? h->bright[h->from[at].c[c]] : (float)h->from[at].c[c];
            n += 1.f;
        }
        const size_t at = y * h->w + x;
        h->has[at] = n > 0.f;
        for (int c = 0; c < 4; c++) h->to[at].c[c] = n > 0.f ? h->light && c < 3 ? h->back[(size_t)(sum[c] / n * (float)(BACK - 1) + .5f)] : (uint8_t)(sum[c] / n + .5f) : 0;
    }
}
const AdoptSteps *adopt_steps(Mem *m, const Picture *p, bool light, const AdoptUses *uses, unsigned threads) {
    size_t cap = 0, w = p->wide, h = p->high;
    AdoptSteps *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    *o = (AdoptSteps){.light = light};
    Mem own;
    mem_open(&own);
    LIST(Flags, Shows);
    LIST(Rgbas, Pixels);
    Shows shown = {0};
    Pixels px = {0};
    Flags first = {0}, back = {0};
    Rgbas all = {0};
    Linear l;
    material_linear(&l);
    SIZED(&own, back, BACK);
    for (size_t i = 0; i < BACK; i++) back.p[i] = (uint8_t)(material_to_srgb((float)i / (float)(BACK - 1)) * 255.f + .5f);
    SIZED(&own, first, w * h);
    memset(first.p, uses->mesh ? 0 : 1, first.n);
    size_t n = uses->mesh ? faces_of(uses->mesh) : 0, on = 0;
    // Where the faces lie on it so many times over (each brick of a wall shows the whole picture), all of it is shown, and looking at each took minutes.
    double left = 64. * (double)w * (double)h + 1e7;
    for (size_t f = 0; f < n && left >= 0.; f++) {
        const uint32_t s = AT(*uses->mat, f);
        if (s >= uses->uses->n || !uses->uses->p[s]) continue;
        V2 at[3];
        for (size_t k = 0; k < 3; k++) { const V2 t = AT(*uses->uv, f * 3 + k); const float u = t.c[0], v = 1.f - t.c[1]; for (int c = 0; c < 2; c++) at[k].c[c] = uses->by[c][0] * u + uses->by[c][1] * v + uses->by[c][2]; }
        cover(&first, w, h, at, &left);
    }
    if (left < 0.) memset(first.p, 1, first.n);
    for (size_t i = 0; i < first.n; i++) on += first.p[i];
    if (!on) memset(first.p, 1, first.n);
    SIZED(m, all, w * h);
    copy(all.p, picture_whole(&own, p), w * h * sizeof *all.p);
    PUSH(&own, shown, first);
    PUSH(&own, px, all);
    PUSH(m, o->of, (AdoptPic){w, h, all.p});
    while (w > 1 || h > 1) {
        const size_t w2 = w > 1 ? (w + 1) / 2 : 1, h2 = h > 1 ? (h + 1) / 2 : 1;
        Flags has = {0};
        Rgbas to = {0};
        SIZED(&own, has, w2 * h2);
        SIZED(m, to, w2 * h2);
        const Halving job = {AT(px, px.n - 1).p, AT(shown, shown.n - 1).p, w, h, w2, to.p, has.p, light, l.t, back.p};
        share(h2, 32, threads, halved, (void *)(uintptr_t)&job);
        PUSH(&own, shown, has);
        PUSH(&own, px, to);
        PUSH(m, o->of, (AdoptPic){w2, h2, to.p});
        w = w2; h = h2;
    }
    // Down again: what no face shows has what is round it.
    for (size_t k = px.n - 1; k-- > 0;) {
        const AdoptPic a = AT(o->of, k), b = AT(o->of, k + 1);
        Rgbas *to = &AT(px, k);
        for (size_t y = 0; y < a.high; y++) for (size_t x = 0; x < a.wide; x++) if (!AT(AT(shown, k), y * a.wide + x)) {
            const size_t i = x / 2 < b.wide ? x / 2 : b.wide - 1, j = y / 2 < b.high ? y / 2 : b.high - 1;
            const uint8_t clear = to->p[y * a.wide + x].c[3];
            to->p[y * a.wide + x] = AT(px, k + 1).p[j * b.wide + i];
            if (!k) to->p[y * a.wide + x].c[3] = clear;
        }
    }
    mem_close(&own);
    return o;
}
static void at_step(const AdoptPic *p, const float *bright, float u, float v, float out[4]) {
    const float x = u * (float)p->wide - .5f, y = v * (float)p->high - .5f, i = floorf(x), j = floorf(y), fx = x - i, fy = y - j;
    const size_t x0 = turned_in((int64_t)i, p->wide), x1 = x0 + 1 < p->wide ? x0 + 1 : 0, y0 = turned_in((int64_t)j, p->high), y1 = y0 + 1 < p->high ? y0 + 1 : 0;
    const uint8_t *q[4] = {p->px[y0 * p->wide + x0].c, p->px[y0 * p->wide + x1].c, p->px[y1 * p->wide + x0].c, p->px[y1 * p->wide + x1].c};
    const float w[4] = {(1.f - fx) * (1.f - fy), fx * (1.f - fy), (1.f - fx) * fy, fx * fy};
    for (int c = 0; c < 4; c++) { out[c] = 0.f; for (int k = 0; k < 4; k++) out[c] += w[k] * (bright && c < 3 ? bright[q[k][c]] : (float)q[k][c] / 255.f); }
}
void adopt_look_at(const AdoptSteps *p, const Linear *l, float u, float v, float lod, float out[4]) {
    if (!(fabsf(u) < 1e6f) || !(fabsf(v) < 1e6f)) u = v = 0.f;
    const float top = (float)(p->of.n - 1), at = withinf(lod, 0.f, top);
    const size_t k = (size_t)at;
    const float *bright = p->light ? l->t : NULL;
    at_step(&AT(p->of, k), bright, u, v, out);
    if (at - (float)k < .01f || k + 1 >= p->of.n) return;
    float more[4];
    at_step(&AT(p->of, k + 1), bright, u, v, more);
    for (int c = 0; c < 4; c++) out[c] += (more[c] - out[c]) * (at - (float)k);
}

// ---- what colours it has
static float as_seen(float x) { return x <= .0031308f ? 12.92f * x : 1.055f * powf(x, 1.f / 2.4f) - .055f; }
static float as_light(float x) { return x <= .04045f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f); }
size_t adopt_colours(const AdoptFile *f, float flat, V3 out[ADOPT_COLOURS], float shares[ADOPT_COLOURS]) {
    enum { LOOKS = 6000, MANY = ADOPT_COLOURS };
    const float NEAR = .16f;                     // nearer than that they are one to whoever says a colour
    Mem own;
    mem_open(&own);
    V3s c = {0};
    Floats w = {0};
    const size_t step = faces_of(&f->mesh) / LOOKS + 1;
    float all = 0.f;
    for (size_t t = 0; t < faces_of(&f->mesh); t += step) {
        const AdoptSpot s = {(uint32_t)t, {1.f / 3.f, 1.f / 3.f, 1.f / 3.f}, 1.f};
        const float area = len(face_way(&f->mesh, t));
        V3 x = adopt_color(f, &s, 0.f, flat);
        for (int k = 0; k < 3; k++) x.c[k] = as_seen(withinf(x.c[k], 0.f, 1.f));
        if (!isfinite(area)) continue;
        PUSH(&own, c, x); PUSH(&own, w, area);
        all += area;
    }
    V3 mid[MANY];
    float much[MANY] = {0.f};
    size_t n = 0;
    // The first is the mean; each next is what is farthest from all there are, then all settle.
    if (c.n && all > 0.f) for (n = 1, mid[0] = v3(0.f, 0.f, 0.f); ;) {
        for (int turn = 0; turn < 6; turn++) {
            V3 sum[MANY];
            float has[MANY] = {0.f};
            for (size_t k = 0; k < n; k++) sum[k] = v3(0.f, 0.f, 0.f);
            for (size_t i = 0; i < c.n; i++) {
                size_t best = 0;
                for (size_t k = 1; k < n; k++) if (len(sub(c.p[i], mid[k])) < len(sub(c.p[i], mid[best]))) best = k;
                sum[best] = add(sum[best], mul(c.p[i], w.p[i])); has[best] += w.p[i];
            }
            for (size_t k = 0; k < n; k++) { if (has[k] > 0.f) mid[k] = mul(sum[k], 1.f / has[k]); much[k] = has[k] / all; }
        }
        if (n == MANY) break;
        // Not one stray speck: what is far off, and as large as anything of its colour.
        float far = 0.f;
        size_t next = SIZE_MAX;
        for (size_t i = 0; i < c.n; i++) { float d = FLT_MAX; for (size_t k = 0; k < n; k++) d = leastf(d, len(sub(c.p[i], mid[k]))); if (d > far) { far = d; next = i; } }
        if (far < NEAR || next == SIZE_MAX) break;
        mid[n++] = c.p[next];
    }
    size_t o = 0;
    for (size_t i = 0; i < n; i++) {
        size_t best = 0;
        for (size_t k = 1; k < n; k++) if (much[k] > much[best]) best = k;
        const float is = much[best];
        much[best] = -1.f;
        bool alike = false;
        if (is < .03f) break;
        for (size_t k = 0; k < o && !alike; k++) if (len(sub(out[k], mid[best])) < NEAR * .75f) { shares[k] += is; alike = true; }
        if (!alike) { out[o] = mid[best]; shares[o++] = is; }
    }
    for (size_t i = 0; i < o; i++) for (int k = 0; k < 3; k++) out[i].c[k] = as_light(out[i].c[k]);
    mem_close(&own);
    return o;
}
