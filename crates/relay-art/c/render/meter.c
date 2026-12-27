// A place is looked at as an engine's camera or an eye does it: under trees it opens, on snow it closes, and not all the way, so that
// night stays night. What it sees is measured on a small picture of the whole view: a part of it, or the same view at another size, is as
// light as the whole. The C of src/render/meter.rs, and of local.rs.
#include "render/shoot.h"

/// How light a view is that is left as it is, in stops: a valley under a fair sky.
#define MIDDLE -2.6f
#define BLOCK 3
/// How bright a sky may get by it, in stops.
#define SKY 1.f

void meter_small(const uint32_t size[2], uint32_t out[2]) {
    uint32_t long_ = size[0] > size[1] ? size[0] : size[1];
    for (int k = 0; k < 2; k++) { uint32_t s = (uint32_t)roundf((float)size[k] / (float)(long_ > 1 ? long_ : 1) * (float)METER_LONG); out[k] = s > BLOCK * 2 ? s : BLOCK * 2; }
}
/// Of a block how light it is, how much it counts, and how much of it is things, not sky.
typedef struct { float light, counts, there; } Spot3;
LIST(Spot3, Spot3s);
typedef enum { ALL, GROUND, SKY_, SEEN } Which;
static float counts(const Spot3 *o, Which how, float part) { return how == ALL ? o->counts : how == GROUND ? o->counts * o->there : how == SKY_ ? o->counts * (1.f - o->there) : o->counts * (1.f - part * (1.f - o->there)); }
/// Neither the darkest tenth nor what is brightest, the sun and a hole in the leaves.
static bool mean(const Spot3s *of, Which how, float part, float out[2]) {
    float all = -0.f, at = 0.f, sum = 0.f, much = 0.f;
    for (size_t i = 0; i < of->n; i++) all += counts(&of->p[i], how, part);
    for (size_t i = 0; i < of->n; i++) {
        float k = counts(&of->p[i], how, part);
        if (at >= all * .10f && at < all * .85f) { sum += of->p[i].light * k; much += k; }
        at += k;
    }
    if (!(much > 0.f)) return false;
    out[0] = sum / much; out[1] = all;
    return true;
}
static float eighths(float x) { return roundf(x * 8.f) / 8.f; }     // so that what draws it matters nothing
/// How it is to be shown, going `by` (0..1) of the way.
MeterLook meter_look(Mem *m, const Film *f, float exposure, float by) {
    size_t w = f->size[0], nx = w / BLOCK, ny = f->size[1] / BLOCK;
    Spot3s of = {0};
    SIZED(m, of, nx * ny);
    for (size_t i = 0; i < of.n; i++) {
        size_t x = i % nx, y = i / nx, k = 0;
        float l = 0.f, there = 0.f, n = (float)(BLOCK * BLOCK);
        for (; k < BLOCK * BLOCK; k++) {
            size_t at = (y * BLOCK + k / BLOCK) * w + x * BLOCK + k % BLOCK;
            l += mostf(lum(AT(f->light, at)), 0.f);
            there += at < f->subject.n ? withinf(f->subject.p[at], 0.f, 1.f) : 1.f;
        }
        // The middle counts most, and what is low a little more than what is high.
        float u = ((float)x + .5f) / (float)nx * 2.f - 1.f, v = ((float)y + .5f) / (float)ny * 2.f - 1.f;
        Spot3 s = {log2f(mostf(l / n * exposure, 1e-6f)), (1.f - .35f * (u * u + v * v)) * (1.f + .3f * v), there / n};
        for (k = i; k && rank(of.p[k - 1].light) > rank(s.light); k--) of.p[k] = of.p[k - 1];
        of.p[k] = s;
    }
    float all[2], ground[2], sky[2], seen[2];
    if (!mean(&of, ALL, 0.f, all)) return (MeterLook){0.f, 0.f};
    // One looks at what is there: half a picture of bright sky does not make a dark valley bright. With next to nothing there, at the sky.
    bool g = mean(&of, GROUND, 0.f, ground) && ground[1] > all[1] * .12f, s = mean(&of, SKY_, 0.f, sky) && sky[1] > all[1] * .05f;
    if (!mean(&of, SEEN, g ? .8f : 0.f, seen)) return (MeterLook){0.f, 0.f};
    float stops = eighths(withinf((MIDDLE - seen[0]) * by, -1.5f, 3.f)), hold = 0.f;
    if (s && g && stops > 0.f) stops = leastf(stops, mostf(eighths(SKY - sky[0]), 0.f));
    if (g && s) hold = withinf((MIDDLE - ground[0] - stops - 1.5f) * .16f * by, 0.f, .3f);
    return (MeterLook){stops, roundf(hold * 40.f) / 40.f};
}

// ------------------------------------------------------------------ local.rs
/// A dark foreground under a bright sky is opened and the sky held, as an engine and an eye do it. What is light and dark over a large part
/// of the picture is brought nearer to the middle; what is fine keeps all its contrast. GREY: what the light is brought toward; LOW, STEPS:
/// from where the net's third way goes, a stop a step.
#define GREY -2.474f
#define LOW -14.f
#define STEPS 26
static float stops_of(V3 l, float exposure) { return withinf(log2f(mostf(lum(l) * exposure, 1e-6f)), LOW, LOW + 1.f * (float)(STEPS - 1) - .01f); }
typedef struct { Film *f; float by, exposure, cell; size_t nx, ny, stride; const V2s *old; V2s *net; } Even;
static void spreads(void *of, size_t from, size_t to) {
    const Even *a = of;
    size_t s = a->stride, n = s == 1 ? STEPS : s == STEPS ? a->nx : a->ny;
    for (size_t i = from; i < to; i++) {
        size_t at = i / s % n;
        V2 x = {{0.f, 0.f}}, y = x, z = AT(*a->old, i);
        if (at > 0) x = AT(*a->old, i - s);
        if (at + 1 < n) y = AT(*a->old, i + s);
        for (int k = 0; k < 2; k++) AT(*a->net, i).c[k] = .25f * x.c[k] + .5f * z.c[k] + .25f * y.c[k];
    }
}
static void opens(void *of, size_t from, size_t to) {
    const Even *a = of;
    size_t w = a->f->size[0];
    for (size_t i = from; i < to; i++) {
        V3 *l = &AT(a->f->light, i);
        float q[3] = {((float)(i % w) + .5f) / a->cell, ((float)(i / w) + .5f) / a->cell, (stops_of(*l, a->exposure) - LOW) / 1.f}, part[3], sum[2] = {0.f};
        size_t at[3];
        for (int k = 0; k < 3; k++) { float b = floorf(q[k]); part[k] = q[k] - b; at[k] = place((double)b); }
        for (size_t k = 0; k < 8; k++) {
            size_t c[3];
            float share_ = 1.f;
            for (size_t e = 0; e < 3; e++) { size_t on = k >> e & 1; c[e] = at[e] + on; share_ *= on ? part[e] : 1.f - part[e]; }
            size_t p = ((c[1] < a->ny - 1 ? c[1] : a->ny - 1) * a->nx + (c[0] < a->nx - 1 ? c[0] : a->nx - 1)) * STEPS + (c[2] < STEPS - 1 ? c[2] : STEPS - 1);
            V2 v = AT(*a->net, p);
            for (int e = 0; e < 2; e++) sum[e] += v.c[e] * share_;
        }
        if (sum[1] <= 1e-6f) continue;
        // Dark is opened, and by no more than two stops; what is bright is held a little less than that.
        float off = sum[0] / sum[1] - GREY, to_ = exp2f(off < 0.f ? leastf(-off * a->by, 2.2f) : -leastf(off * a->by * .7f, 1.6f));
        *l = mul(*l, to_);
    }
}
void meter_even(Film *f, float by, float exposure, float long_, unsigned threads) {
    size_t w = f->size[0], h = f->size[1];
    Mem own, *m = &own;
    mem_open(m);
    float cell = mostf(long_ / 28.f, 4.f);
    size_t nx = place((double)ceilf((float)w / cell)) + 2, ny = place((double)ceilf((float)h / cell)) + 2;
    // A net over the picture and over its light: means are taken among what is near in both, so no edge has a halo.
    V2s net = {0}, old = {0};
    SIZED(m, net, nx * ny * STEPS); SIZED(m, old, net.n); FILL(net, ((V2){{0.f, 0.f}}));
    for (size_t i = 0; i < f->light.n; i++) {
        float there = 1.f - withinf(AT(f->clear, i), 0.f, 1.f);
        if (there <= .01f) continue;
        float s = stops_of(f->light.p[i], exposure), x = ((float)(i % w) + .5f) / cell + .5f, y = ((float)(i / w) + .5f) / cell + .5f, z = (s - LOW) / 1.f;
        V2 *to = &AT(net, (place((double)y) * nx + place((double)x)) * STEPS + place((double)(z + .5f)));
        to->c[0] += s * there; to->c[1] += there;
    }
    // Spread: one step each way over the picture twice, and over the light.
    Even a = {f, by, exposure, cell, nx, ny, 0, &old, &net};
    const size_t strides[6] = {STEPS, nx * STEPS, STEPS, nx * STEPS, 1, 1};
    for (int k = 0; k < 6; k++) { V2s t = old; old = net; net = t; a.stride = strides[k]; share(net.n, 4096, threads, spreads, &a); }
    share(f->light.n, 4096, threads, opens, &a);
    mem_close(m);
}
