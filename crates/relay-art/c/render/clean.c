// The cleaning of a film, and its halo: the rest of src/render/shoot.rs, up to where it goes to a screen.
#include "render/shoot.h"

typedef struct { float c[5]; } V5;     // light with its colour divided out, how much is clear, and the noise of the light
LIST(V5, V5s);
/// A film's colours evened out where they were found by luck, and how unsure each is then. `none`: there is nothing at a pixel: no sample
/// met a thing, nor any light. It has no part in the cleaning. Light given to it is a dot beside the thing, as far off as the cleaning
/// looks, and what it gave would be missing on the edge. Its colour says nothing: a ray that met nothing brings white.
typedef struct { const Film *f; int w, h; size_t n; unsigned threads; V3s color, unsure, next; Flags none; int step; V3s base; V5s light, light2; V2s over, shade, shade2, near; V3s work; int level; int rest[60][2]; } Clean;

/// The pixels round one, `reach` each way and `step_` apart, each with its part of a bell, `q.k`. `continue` goes on to the next.
typedef struct { size_t j; float k; bool on; } Round;
static const float BELL[3] = {.375f, .25f, .0625f};
static inline Round spot(const Clean *a, int x, int y, int dx, int dy, int step) {
    int qx = x + dx * step, qy = y + dy * step;
    bool on = qx >= 0 && qy >= 0 && qx < a->w && qy < a->h;
    return (Round){on ? (size_t)qy * (size_t)a->w + (size_t)qx : 0, BELL[dx < 0 ? -dx : dx] * BELL[dy < 0 ? -dy : dy], on};
}
#define ROUND(a, i, reach, step_) for (int x_ = (int)((i) % (size_t)a->w), y_ = (int)((i) / (size_t)a->w), dy_ = -(reach); dy_ <= (reach); dy_++) for (int dx_ = -(reach); dx_ <= (reach); dx_++) for (Round q = spot(a, x_, y_, dx_, dy_, step_); q.on; q.on = false)

static inline float sq(float x) { return x * x; }
static inline float over(float d, float a, float b) { return mostf(d - 4.f * (a + b), 0.f); }
static inline float far_(V3 a, V3 b) { return sq(a.c[0] - b.c[0]) + sq(a.c[1] - b.c[1]) + sq(a.c[2] - b.c[2]); }
/// How unlike two pixels are in colour, the way they face and how much shows through; as much as they may differ by luck is no difference.
static inline float apart(const Clean *s, size_t i, size_t j) {
    const Film *f = s->f;
    V3 a = s->unsure.p[i], b = s->unsure.p[j];
    V2 g = f->hair.p[i], h = f->hair.p[j];
    // Hair is not like what it hangs before, nor like hair that crosses it.
    return over(far_(f->normal.p[i], f->normal.p[j]), a.c[1], b.c[1]) * 24.f + over(far_(s->color.p[i], s->color.p[j]), a.c[0], b.c[0]) * 60.f
        + over(sq(f->clear.p[i] - f->clear.p[j]), a.c[2], b.c[2]) * 60.f + (sq(g.c[0] - h.c[0]) + sq(g.c[1] - h.c[1])) * 4.f;
}
static inline V3 lit(const V5 *q) { return v3(q->c[0], q->c[1], q->c[2]); }
/// How bright light is once the colour is back in it: a little red on a green thing is a great deal of light with the green divided out,
/// and nothing to see.
static inline float bright(const V5 *q, V3 b) { return lum(each_mul(lit(q), b)) / lum(b); }

/// The way hair goes at a pixel that is mostly hair of one way.
static bool strand(const Film *f, size_t i, float way[2]) {
    float a = f->hair.p[i].c[0], b = f->hair.p[i].c[1], all = sqrtf(a * a + b * b);
    if (!(all > .35f)) return false;
    way[0] = sqrtf(mostf((1.f + a / all) / 2.f, 0.f)); way[1] = copysignf(sqrtf(mostf((1.f - a / all) / 2.f, 0.f)), b);
    return true;
}
/// The pixel so many further on along a hair, or none.
static size_t on(const Clean *s, size_t i, const float way[2], int by) {
    int x = (int)(i % (size_t)s->w) + (int)floorf(way[0] * (float)by + .5f), y = (int)(i / (size_t)s->w) + (int)floorf(way[1] * (float)by + .5f);
    return x >= 0 && y >= 0 && x < s->w && y < s->h ? (size_t)y * (size_t)s->w + (size_t)x : SIZE_MAX;
}

// ------------------------------------------------------------------ colours found by luck
static void unsures(void *of, size_t from, size_t to) {
    const Clean *s = of;
    const V3 *u = s->f->unsure.p;
    for (size_t i = from; i < to; i++) {
        // A pixel that by luck never saw what those round it saw now and then is no surer than they are. More than a straight edge's three
        // must say so, or a solid thing by glass would lose its edge.
        float sum[3] = {0.f};
        int count[3] = {0};
        ROUND(s, i, 1, 1) for (int k = 0; k < 3; k++) if (u[q.j].c[k] >= 1e-6f) { sum[k] += u[q.j].c[k]; count[k]++; }
        for (int k = 0; k < 3; k++) s->unsure.p[i].c[k] = count[k] >= 4 ? mostf(u[i].c[k], sum[k] / (float)count[k]) : u[i].c[k];
        V3 l = s->f->light.p[i];
        s->none.p[i] = s->f->clear.p[i] > 1.f - 1e-6f && l.c[0] == 0.f && l.c[1] == 0.f && l.c[2] == 0.f;
    }
}
static void settles(void *of, size_t from, size_t to) {
    const Clean *s = of;
    for (size_t i = from; i < to; i++) {
        if (s->unsure.p[i].c[0] < 1e-6f || s->none.p[i]) { s->next.p[i] = s->color.p[i]; continue; }
        V3 sum = {{0.f, 0.f, 0.f}};
        float all = 0.f;
        ROUND(s, i, 2, s->step) {
            if (s->none.p[q.j]) continue;
            // What is sure of its colour is another thing beside it.
            float k = q.k * expf(-apart(s, i, q.j)) * (s->unsure.p[q.j].c[0] < 1e-6f ? .02f : 1.f);
            sum = add(sum, mul(s->color.p[q.j], k)); all += k;
        }
        s->next.p[i] = mul(sum, 1.f / all);
    }
}

// ------------------------------------------------------------------ specks
static void begins(void *of, size_t from, size_t to) {
    const Clean *s = of;
    const Film *f = s->f;
    for (size_t i = from; i < to; i++) {
        V3 b, l = f->light.p[i];
        // What a pixel's colour takes of the light; as much as shows of it, so an edge has none of its own.
        for (int c = 0; c < 3; c++) b.c[c] = mostf(s->color.p[i].c[c], 0.f) + .02f;
        s->base.p[i] = b;
        s->light.p[i] = (V5){{l.c[0] / b.c[0], l.c[1] / b.c[1], l.c[2] / b.c[2], f->clear.p[i], f->spread.p[i] / (lum(b) * lum(b))}};
        V2 d = f->shade.p[i];
        s->shade.p[i] = d.c[1] > 0.f ? (V2){{withinf(d.c[0] / d.c[1], 0.f, 1.f), f->doubt.p[i]}} : (V2){{1.f, 0.f}};
    }
}
/// One sample too bright in a hundred leaves a speck no filter believes: it is brought down to the brightest it stands by, where noise
/// explains it, and what it had over that goes to those round it. Thrown away, a room lit by few such samples would come out darker than
/// it is.
static void specks(void *of, size_t from, size_t to) {
    const Clean *s = of;
    for (size_t i = from; i < to; i++) {
        s->over.p[i] = (V2){{1.f, 0.f}};
        if (s->none.p[i]) continue;
        float near[8], way[2];
        int k = 0;
        if (strand(s->f, i, way)) {
            // A hair is as bright as itself further on, not as the next one.
            for (int o = -4; o <= 4; o++) { size_t j = o ? on(s, i, way, o) : SIZE_MAX; if (j != SIZE_MAX && !s->none.p[j]) near[k++] = bright(&s->light.p[j], s->base.p[i]); }
        } else ROUND(s, i, 1, 1) if (q.j != i && !s->none.p[q.j]) near[k++] = bright(&s->light.p[q.j], s->base.p[i]);
        for (int a = 1; a < k; a++) { float x = near[a]; int b = a; for (; b && rank(near[b - 1]) > rank(x); b--) near[b] = near[b - 1]; near[b] = x; }
        const V5 *p = &s->light.p[i];
        float l = bright(p, s->base.p[i]), top = k > 2 ? near[k - 2] : l, all = 0.f;
        if (!(l > top * 1.2f && sqrtf(p->c[4]) > l * .15f)) continue;
        ROUND(s, i, 2, 1) if (!s->none.p[q.j]) all += q.k * expf(-apart(s, i, q.j));
        s->over.p[i] = (V2){{top / mostf(l, 1e-9f), 1.f / all}};
    }
}
static void shares(void *of, size_t from, size_t to) {
    const Clean *s = of;
    for (size_t i = from; i < to; i++) {
        const V5 *p = &s->light.p[i];
        float k0 = s->over.p[i].c[0];
        V5 o = {{p->c[0] * k0, p->c[1] * k0, p->c[2] * k0, p->c[3], p->c[4] * k0 * k0}};
        if (!s->none.p[i]) ROUND(s, i, 2, 1) {
            V2 v = s->over.p[q.j];
            if (!(v.c[1] > 0.f)) continue;
            float k = q.k * expf(-apart(s, i, q.j)) * v.c[1] * (1.f - v.c[0]);
            for (int c = 0; c < 3; c++) o.c[c] += s->light.p[q.j].c[c] * k;
        }
        s->light2.p[i] = o;
    }
}

// ------------------------------------------------------------------ fine work
static inline float dot4(const float a[4], const float b[4]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]; }
static inline RenderPixel leans(const Film *f, size_t i) { V3 n = f->normal.p[i]; return (RenderPixel){{n.c[0], n.c[1], n.c[2], f->dull.p[i] * .5f}}; }
/// What of the light goes with fine work: scratches, pores, threads and brushed lines a pixel or a few wide, whose light no single pixel
/// can tell from noise. How light changes with the way a place leans and how dull it is, is the same for those round it: it is found from
/// them all at once (a line through their light, as in Bitterli 2016), taken off before the cleaning and put back after it.
static V3 graven(const Clean *s, size_t i) {
    const Film *film = s->f;
    int x = (int)(i % (size_t)s->w), y = (int)(i / (size_t)s->w);
    RenderPixel own = leans(film, i);
    V5 is = s->light.p[i];
    float dim = lum(lit(&is)) + 1e-6f, way[2];
    V3 none = {{0.f, 0.f, 0.f}};
    // Not on an edge against nothing: how much light is there goes by how much of the thing is.
    if (film->clear.p[i] > .01f || strand(film, i, way)) return none;
    // Everything from the pixel's own, so that small differences keep their digits.
    float all = 1.f, luck = is.c[4], f[4] = {0.f}, l[3] = {0.f}, ff[4][4] = {{0.f}}, fl[4][3] = {{0.f}};
    for (int e = 0; e < 60; e++) {
        int qx = x + s->rest[e][0], qy = y + s->rest[e][1];
        if (qx < 0 || qy < 0 || qx >= s->w || qy >= s->h) continue;
        size_t j = (size_t)qy * (size_t)s->w + (size_t)qx;
        if (film->clear.p[j] > .01f) continue;
        float k = expf(-apart(s, i, j)), v[3];
        if (k < .01f) continue;
        // A lamp mirrored near by is no measure of how a place leans: what is far brighter than it has little to say.
        float much = lum(lit(&s->light.p[j])) / mostf(4.f * dim, 1e-9f);
        if (much > 1.f) k = k / (much * much);
        RenderPixel g = leans(film, j);
        const V5 *p = &s->light.p[j];
        for (int c = 0; c < 4; c++) g.c[c] -= own.c[c];
        for (int c = 0; c < 3; c++) v[c] = p->c[c] - is.c[c];
        all += k; luck += p->c[4] * k;
        for (int c = 0; c < 3; c++) l[c] += v[c] * k;
        for (int a = 0; a < 4; a++) {
            f[a] += g.c[a] * k;
            for (int b = 0; b <= a; b++) ff[a][b] += g.c[a] * g.c[b] * k;
            for (int c = 0; c < 3; c++) fl[a][c] += g.c[a] * v[c] * k;
        }
    }
    for (int a = 0; a < 4; a++) f[a] /= all;
    for (int c = 0; c < 3; c++) l[c] /= all;
    // Nothing leans here, or too few are like it to say.
    if (all < 12.f || dot4(f, f) < 1e-8f) return none;
    for (int a = 0; a < 4; a++) {
        for (int b = 0; b <= a; b++) ff[a][b] = ff[a][b] / all - f[a] * f[b];
        for (int c = 0; c < 3; c++) fl[a][c] = fl[a][c] / all - f[a] * l[c];
        // Leaning by less than this is no work of anybody's.
        ff[a][a] += 1.6e-5f;
    }
    // Square root of a square, then down it and up again.
    for (int a = 0; a < 4; a++) for (int b = 0; b <= a; b++) {
        float sum = -0.f;
        for (int k = 0; k < b; k++) sum += ff[a][k] * ff[b][k];
        float v = ff[a][b] - sum;
        ff[a][b] = a == b ? sqrtf(mostf(v, 1e-9f)) : v / ff[b][b];
    }
    // What one pixel says of its luck is luck too: those round it have their say.
    luck = 3.f * sqrtf(mostf(is.c[4], luck / all));
    V3 o;
    for (int c = 0; c < 3; c++) {
        float v[4];
        for (int a = 0; a < 4; a++) { float sum = -0.f; for (int k = 0; k < a; k++) sum += ff[a][k] * v[k]; v[a] = (fl[a][c] - sum) / ff[a][a]; }
        for (int a = 3; a >= 0; a--) { float sum = -0.f; for (int k = a + 1; k < 4; k++) sum += ff[k][a] * v[k]; v[a] = (v[a] - sum) / ff[a][a]; }
        // No more than the pixel itself may have by luck and what it has.
        o.c[c] = withinf(-dot4(v, f), -l[c] - luck, -l[c] + luck);
    }
    return o;
}
static void works(void *of, size_t from, size_t to) { const Clean *s = of; for (size_t i = from; i < to; i++) s->work.p[i] = graven(s, i); }

// ------------------------------------------------------------------ wider and wider
/// The noise said of one pixel is itself a guess: that of its neighbours with it.
static void nears(void *of, size_t from, size_t to) {
    const Clean *a = of;
    for (size_t i = from; i < to; i++) {
        float s = 0.f, d = 0.f, c = 0.f, some = 0.f;
        ROUND(a, i, 1, 1) {
            d += a->shade.p[q.j].c[1] * q.k; c += q.k;
            if (!a->none.p[q.j]) { s += a->light.p[q.j].c[4] * q.k; some += q.k; }
        }
        float noise = s / mostf(some, 1e-9f);
        // Where few samples in a hundred bring most of the light, a pixel that had none of them takes itself for dark and sure, and stays
        // as a black speck: it is no surer than what is like it is on the whole.
        if (a->level < 2 && !a->none.p[i]) {
            float far = 0.f, all = 0.f;
            int x = (int)(i % (size_t)a->w), y = (int)(i / (size_t)a->w);
            for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) {
                int qx = x + dx * 2, qy = y + dy * 2;
                if (qx < 0 || qy < 0 || qx >= a->w || qy >= a->h) continue;
                size_t j = (size_t)qy * (size_t)a->w + (size_t)qx;
                if (a->none.p[j]) continue;
                float k = expf(-apart(a, i, j));
                far += a->light.p[j].c[4] * k; all += k;
            }
            noise = mostf(noise, .6f * far / mostf(all, 1e-9f));
        }
        a->near.p[i] = (V2){{noise, d / c}};
    }
}
/// What a pixel is evened out to, so far.
typedef struct { float sum[5], all, dark[2], darks; } Mix;
static inline void mixes(const Clean *a, size_t i, float lp, bool floor, size_t j, float k, Mix *o) {
    const Film *f = a->f;
    if (floor && f->shade.p[j].c[1] > 0.f) {
        float d = fabsf(a->shade.p[i].c[0] - a->shade.p[j].c[0]) / (3.f * sqrtf(leastf(a->near.p[i].c[1], a->near.p[j].c[1] * 4.f)) + .003f), s = k * expf(-d);
        o->dark[0] += a->shade.p[j].c[0] * s; o->dark[1] += a->shade.p[j].c[1] * s * s;
        o->darks += s;
    }
    if (a->none.p[i] || a->none.p[j]) return;
    const V5 *q = &a->light.p[j];
    // An edge looks as noise does, but only where it is: what is sure of itself on both sides of it is left out of it.
    float noise = leastf(a->near.p[i].c[0], a->near.p[j].c[0] * 2.f), l = fabsf(lp - bright(q, a->base.p[i])) / (2.5f * sqrtf(noise) + 1e-4f + fabsf(lp) * .004f);
    k = k * expf(-(apart(a, i, j) + l));
    for (int c = 0; c < 4; c++) o->sum[c] += q->c[c] * k;
    o->sum[4] += q->c[4] * k * k;
    o->all += k;
}
static void evens(void *of, size_t from, size_t to) {
    const Clean *a = of;
    int step = 1 << a->level;
    for (size_t i = from; i < to; i++) {
        V5 *p = &a->light2.p[i];
        *p = a->light.p[i]; a->shade2.p[i] = a->shade.p[i];
        float lp = bright(p, a->base.p[i]), way[2];
        bool floor = a->f->shade.p[i].c[1] > 0.f, hair = strand(a->f, i, way);
        if (hair && a->level > 3) continue;
        Mix o = {0};
        // Of hair only those along it. Across it each pixel is other hairs, and a picture without them is one of felt.
        if (hair) { for (int e = -2; e <= 2; e++) { size_t j = on(a, i, way, e * step); if (j != SIZE_MAX) mixes(a, i, lp, floor, j, BELL[e < 0 ? -e : e], &o); } }
        else ROUND(a, i, 2, step) mixes(a, i, lp, floor, q.j, q.k, &o);
        if (o.all > 0.f) { for (int c = 0; c < 4; c++) p->c[c] = o.sum[c] / o.all; p->c[4] = o.sum[4] / (o.all * o.all); }
        if (o.darks > 0.f) a->shade2.p[i] = (V2){{o.dark[0] / o.darks, o.dark[1] / (o.darks * o.darks)}};
    }
}

/// Noise taken out by looking wider and wider round each pixel (an a-trous filter, as in Dammertz 2010 and Schied 2017): what is of the
/// same colour, faces the same way and is no brighter than the noise there explains counts as the same surface. Colour is divided out
/// first and put back, so pictures on surfaces stay sharp.
void shoot_cleaned(Mem *out, const Film *f, unsigned threads, V3s *light, Floats *clear, V2s *shade) {
    size_t n = f->size[0] * f->size[1];
    if (f->size[0] > 1 << 20 || f->size[1] > 1 << 20) give_up("a picture too large to clean");
    const size_t is[12] = {f->light.n, f->spread.n, f->clear.n, f->shade.n, f->doubt.n, f->color.n, f->normal.n, f->dull.n, f->hair.n, f->unsure.n, n, n};
    for (int k = 0; k < 12; k++) if (is[k] != n) give_up("a film without all its lists");
    Mem own, *m = &own;
    mem_open(m);
    Clean s = {.f = f, .w = (int)f->size[0], .h = (int)f->size[1], .n = n, .threads = threads};
    #define GO(job) share(n, 1024, threads, job, &s)
    SIZED(m, s.color, n); copy(s.color.p, f->color.p, n * sizeof(V3));
    SIZED(m, s.unsure, n); SIZED(m, s.next, n); SIZED(m, s.none, n); SIZED(m, s.base, n); SIZED(m, s.light, n); SIZED(m, s.light2, n);
    SIZED(m, s.over, n); SIZED(m, s.shade, n); SIZED(m, s.shade2, n); SIZED(m, s.near, n); SIZED(m, s.work, n);
    GO(unsures);
    for (s.step = 1; s.step <= 2; s.step++) { GO(settles); V3s t = s.color; s.color = s.next; s.next = t; }
    GO(begins); GO(specks); GO(shares);
    V5s t = s.light; s.light = s.light2; s.light2 = t;
    // Sixty places in a round of nine pixels, on no lattice that threads could fall in step with.
    for (int k = 1; k <= 60; k++) { float far = 9.f * sqrtf((float)k / 60.f), turn = (float)k * 2.399963f; s.rest[k - 1][0] = (int)roundf(far * cosf(turn)); s.rest[k - 1][1] = (int)roundf(far * sinf(turn)); }
    GO(works);
    for (size_t i = 0; i < n; i++) for (int c = 0; c < 3; c++) s.light.p[i].c[c] -= s.work.p[i].c[c];
    for (s.level = 0; s.level < 5; s.level++) {
        GO(nears); GO(evens);
        t = s.light; s.light = s.light2; s.light2 = t;
        V2s d = s.shade; s.shade = s.shade2; s.shade2 = d;
    }
    SIZED(out, *light, n); SIZED(out, *clear, n); SIZED(out, *shade, n);
    for (size_t i = 0; i < n; i++) {
        for (int c = 0; c < 3; c++) light->p[i].c[c] = mostf(s.light.p[i].c[c] + s.work.p[i].c[c], 0.f) * s.base.p[i].c[c];
        clear->p[i] = s.light.p[i].c[3];
        V2 d = f->shade.p[i];
        shade->p[i] = d.c[1] > 0.f ? (V2){{s.shade.p[i].c[0] * d.c[1], d.c[1]}} : d;
    }
    mem_close(m);
}

// ------------------------------------------------------------------ the halo
enum { SOME = 16 };
/// Rows blurred and laid down as columns: twice over, both ways are done and it stands as it did.
typedef struct { const V3 *px; V3 *out; size_t w, h, r; } Box;
static void boxes(void *of, size_t from, size_t to) {
    const Box *b = of;
    size_t w = b->w, h = b->h, r = b->r;
    double all = (double)(2 * r + 1);
    for (size_t g = from; g < to; g++) for (size_t y = g * SOME; y < h && y < (g + 1) * SOME; y++) {
        const V3 *row = b->px + y * w;
        bool any = false;
        for (size_t x = 0; x < w && !any; x++) any = row[x].c[0] != 0.f || row[x].c[1] != 0.f || row[x].c[2] != 0.f;
        if (!any) { for (size_t x = 0; x < w; x++) b->out[x * h + y] = v3(0.f, 0.f, 0.f); continue; }
        double sum[3] = {0.};
        for (size_t x = 0; x < r && x < w; x++) for (int k = 0; k < 3; k++) sum[k] += (double)row[x].c[k];
        for (size_t x = 0; x < w; x++) {
            if (x + r < w) for (int k = 0; k < 3; k++) sum[k] += (double)row[x + r].c[k];
            if (x > r) for (int k = 0; k < 3; k++) sum[k] -= (double)row[x - r - 1].c[k];
            b->out[x * h + y] = v3((float)(sum[0] / all), (float)(sum[1] / all), (float)(sum[2] / all));
        }
    }
}
/// The light over white, spread over the picture. Past the edge is dark.
void shoot_bloom(Film *f, float by, float exposure, float long_, unsigned threads) {
    size_t w = f->size[0], h = f->size[1], n = w * h;
    if (f->light.n != n) give_up("a film without its light");
    if (!n) return;
    Mem own, *m = &own;
    mem_open(m);
    V3s all = {0}, over_ = {0}, a = {0}, b = {0};
    SIZED(m, all, n); SIZED(m, over_, n); SIZED(m, a, n); SIZED(m, b, n);
    for (size_t i = 0; i < n; i++) {
        V3 l = f->light.p[i];
        float top = mostf(mostf(l.c[0], l.c[1]), l.c[2]) * exposure;
        all.p[i] = v3(0.f, 0.f, 0.f);
        over_.p[i] = mul(l, leastf(mostf(top - 1.f, 0.f) / mostf(top, 1e-6f), 8.f / mostf(top, 1e-6f)));
    }
    static const float share_[4] = {.004f, .012f, .035f, .08f};
    for (int s = 0; s < 4; s++) {
        size_t r = place((double)mostf(roundf(share_[s] * long_), 1.f));
        // Three boxes one after another are as good as a bell.
        for (int k = 0; k < 3; k++) {
            share((h + SOME - 1) / SOME, 1, threads, boxes, &(Box){k ? b.p : over_.p, a.p, w, h, r});
            share((w + SOME - 1) / SOME, 1, threads, boxes, &(Box){a.p, b.p, h, w, r});
        }
        for (size_t i = 0; i < n; i++) all.p[i] = add(all.p[i], mul(b.p[i], .25f));
    }
    for (size_t i = 0; i < n; i++) f->light.p[i] = add(f->light.p[i], mul(all.p[i], by));
    mem_close(m);
}
