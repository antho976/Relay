// Light painted into the colour. A stuff cannot be told from its light at one place; but where a surface bends, and it is one stuff all round the bend, light
// makes the side that looks to it the brighter one, and that in every place of the model alike. So each small place is asked by itself which way it gets
// brighter, the way most of them agree on is taken for the light's, and they are counted again: of a sound model half of those that know say yes.
// (adopt/light.c takes such light out, by what it explains of all the light and dark there is; in a picture with much in it that is little however plain the light.)
#include "skin_of/in.h"

enum { LEAST_ = 14 };
typedef struct { uint64_t cell; uint32_t at; } Placed;
LIST(Placed, Placeds);
typedef struct { size_t from, to; V3 up; bool is; } Spot_;
LIST(Spot_, Spots_);
static int by_cell(const void *a, const void *b) { const Placed *x = a, *y = b; return x->cell < y->cell ? -1 : x->cell > y->cell ? 1 : x->at < y->at ? -1 : x->at > y->at; }
/// How unlike two colours are but for how bright: 0 to 2. In the dark there is no telling.
static float unlike(V3 a, V3 b) {
    const float s = a.c[0] + a.c[1] + a.c[2], t = b.c[0] + b.c[1] + b.c[2], low = leastf(s, t);
    float o = 0.f;
    for (int k = 0; k < 3; k++) o += fabsf(a.c[k] / (s + 1e-4f) - b.c[k] / (t + 1e-4f));
    return o * low / (low + .05f);
}
static float bright(const DyedSpot *s) { return logf(s->seen + .004f); }
/// By how much the logarithm of its light grows along `way` there, and how surely (-1 to 1); false where it does not bend that way.
static bool along(const DyedSpots *l, const Placeds *p, const Spot_ *s, V3 way, float *by, float *sure) {
    double n = 0., x = 0., y = 0., xx = 0., yy = 0., xy = 0.;
    for (size_t i = s->from; i < s->to; i++) { const DyedSpot *q = &l->p[p->p[i].at]; const double a = (double)dot(q->way, way), b = (double)bright(q); n += 1.; x += a; y += b; xx += a * a; yy += b * b; xy += a * b; }
    xx = xx / n - x / n * x / n; yy = yy / n - y / n * y / n; xy = xy / n - x / n * y / n;
    if (!(xx > .03) || !(yy > 1e-5)) return false;
    *by = (float)(xy / xx);
    *sure = (float)(xy / sqrt(xx * yy));
    return true;
}
/// The way it gets brighter in one place, as long as by how much; nothing where it hardly bends.
static V3 uphill(const DyedSpots *l, const Placeds *p, const Spot_ *s) {
    double a[3][4] = {{0.}}, n = 0.;
    D3 w = {{0., 0., 0.}};
    double y = 0.;
    for (size_t i = s->from; i < s->to; i++) { const DyedSpot *q = &l->p[p->p[i].at]; n += 1.; w = dadd(w, wide(q->way)); y += (double)bright(q); }
    for (size_t i = s->from; i < s->to; i++) {
        const DyedSpot *q = &l->p[p->p[i].at];
        const D3 d = dsub(wide(q->way), dmul(w, 1. / n));
        for (int r = 0; r < 3; r++) { for (int k = 0; k < 3; k++) a[r][k] += d.c[r] * d.c[k] / n; a[r][3] += d.c[r] * ((double)bright(q) - y / n) / n; }
    }
    for (int r = 0; r < 3; r++) a[r][r] += .03;
    for (int r = 0; r < 3; r++) for (int q = 0; q < 3; q++) { if (q == r) continue; const double by = a[q][r] / a[r][r]; for (int k = r; k < 4; k++) a[q][k] -= by * a[r][k]; }
    return v3((float)(a[0][3] / a[0][0]), (float)(a[1][3] / a[1][1]), (float)(a[2][3] / a[2][2]));
}
static int by_much(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }

void dyed_light(Mem *to, const ProbeForm *s, DyedWhole *whole_, DyedNumbers *numbers, ProbeFinds *out) {
    const DyedSpots l = whole_->spots;
    whole_->spots.n = 0;
    if (l.n < 1000 || !(s->big > 0.f)) return;
    Mem own, *m = &own;
    mem_open(m);
    Placeds p = {0};
    Spots_ all = {0};
    const float side = s->big * .07f;
    for (size_t i = 0; i < l.n; i++) { uint64_t c = 0; for (int k = 0; k < 3; k++) c = c << 16 | (uint64_t)withinf((l.p[i].at.c[k] - s->lo.c[k]) / side, 0.f, 65535.f); PUSH(m, p, ((Placed){c, (uint32_t)i})); }
    qsort(p.p, p.n, sizeof *p.p, by_cell);
    for (size_t i = 0; i < p.n;) {
        size_t j = i + 1;
        while (j < p.n && p.p[j].cell == p.p[i].cell) j++;
        // Of one hue alone: what most of the place is like.
        if (j - i >= LEAST_) {
            size_t best = 0, most_ = 0;
            for (size_t a = i; a < j; a += 1 + (j - i) / 12) { size_t n = 0; for (size_t b = i; b < j; b++) n += unlike(l.p[p.p[a].at].light, l.p[p.p[b].at].light) < .06f; if (n > most_) { most_ = n; best = a; } }
            const V3 hue = l.p[p.p[best].at].light;
            size_t n = i;
            for (size_t b = i; b < j; b++) if (unlike(l.p[p.p[b].at].light, hue) < .06f) { const Placed t = p.p[n]; p.p[n] = p.p[b]; p.p[b] = t; n++; }
            if (n - i >= LEAST_) PUSH(m, all, ((Spot_){.from = i, .to = n}));
        }
        i = j;
    }
    for (size_t i = 0; i < all.n; i++) all.p[i].up = uphill(&l, &p, &all.p[i]);
    // Begun from every way there is, each place votes for the ways it gets brighter in.
    V3 way = v3(0.f, 0.f, 1.f);
    float most_ = -1.f;
    for (int k = 0; k < 200; k++) {
        const float z = 1.f - 2.f * ((float)k + .5f) / 200.f, r = sqrtf(1.f - z * z), t = 2.3999632f * (float)k;
        const V3 w = v3(r * cosf(t), r * sinf(t), z);
        float sum = 0.f;
        for (size_t i = 0; i < all.n; i++) { const float x = dot(all.p[i].up, w); sum += withinf(x, -.4f, .4f); }
        if (sum > most_) { most_ = sum; way = w; }
    }
    size_t yes = 0, no = 0, dull = 0;
    Floats much = {0};
    for (size_t i = 0; i < all.n; i++) {
        float by, sure;
        if (!along(&l, &p, &all.p[i], way, &by, &sure)) continue;
        PUSH(m, much, by);
        if (sure > .25f && by > .08f) yes++; else if (sure < -.25f && by < -.08f) no++; else dull++;
    }
    const double n = (double)(yes + no + dull);
    float half = 0.f;
    if (much.n) { qsort(much.p, much.n, sizeof *much.p, by_much); half = much.p[much.n / 2]; }
    // From one that looks half away to one that looks straight at it.
    const double times = exp((double)half * 1.5);
    if (numbers) { numbers->lit = n > 0. ? (double)yes / n : 0.; numbers->lit_no = n > 0. ? (double)no / n : 0.; numbers->lit_of = n; numbers->lit_by = times; }
    const ProbeSpots none = {0};
    // (A beard, the shade under a chin and hair painted on a scalp make one 1.7 times.)
    // Light comes from above. What is brighter below or to one side is an animal's pale belly and chest, or a front that was painted so.
    if (way.c[2] > .25f && n >= 40. && (double)yes > .58 * n && (double)yes > .85 * (double)(yes + no) && times > 1.8) {
        const char *t = jot_fmt(to, "light is painted into its colour: in %.0f of %.0f places where one stuff bends, the side towards %s is the brighter one, about %.1f times", (double)yes, n, probe_at(to, way), times);
        PUSH(to, *out, ((ProbeFind){"light_painted", false, t, "the stuff's own colour alone: the game lights it, and from another side", none, NULL, false, {{0}, {0}, 0.f}}));
    }
    mem_close(m);
}
