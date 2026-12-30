// The body of an RHewn. Each outline is laid on a raster with how far every pixel is from it. A place is in the body if it lies within all outlines and, where two of them tell the form,
// within the oval that touches the four sides which the two leave it in each plane through both cameras: by how far along its row it lies in the one and in the other. See hewn.h.
#include <stdlib.h>
#include "hull/in.h"
#include "review/cut.h"

enum { EDGE = 4 };                          // pixels round the outline on a plate
static const double FINEST = 1200.;        // pixels along a picture where the body's shadow is laid on it, at the most
static const double EVEN = .02;             // over how much of its length, to each side and twice, the ovals are evened out
double hewn_at(const RHewnView *v, D3 p, double at[2]) {
    const D3 to = dsub(p, v->from);
    const double deep = most(-ddot(to, v->back), 1e-6 * v->away);
    at[0] = v->mid.c[0] + v->f * ddot(to, v->right) / deep;
    at[1] = v->mid.c[1] - v->f * ddot(to, v->up) / deep;
    return deep / v->f;
}
/// Between the middles of the raster's pixels, evenly; past its edge as at it.
static float on_plate(const Floats *f, size_t w, size_t h, double x, double y) {
    x = within(x - .5, 0., (double)w - 1.); y = within(y - .5, 0., (double)h - 1.);
    const size_t i = place(x), j = place(y), i1 = i + 1 < w ? i + 1 : i, j1 = j + 1 < h ? j + 1 : j;
    const float a = (float)(x - (double)i), b = (float)(y - (double)j);
    const float up = AT(*f, j * w + i) * (1.f - a) + AT(*f, j * w + i1) * a, low = AT(*f, j1 * w + i) * (1.f - a) + AT(*f, j1 * w + i1) * a;
    return up * (1.f - b) + low * b;
}
static void in_plate(const HewnPlate *p, const double at[2], double out[2]) { for (int k = 0; k < 2; k++) out[k] = (at[k] - p->from[k]) / p->by; }
/// How far within the outline, in the plate's pixels, also of places beside the plate.
static double off_at(const HewnPlate *p, const double q[2]) {
    const double dx = q[0] - within(q[0], .5, (double)p->w - .5), dy = q[1] - within(q[1], .5, (double)p->h - .5);
    return (double)on_plate(&p->off, p->w, p->h, q[0], q[1]) - sqrt(dx * dx + dy * dy);
}

typedef struct { HewnPlate *p; const RHewnView *other; D3 mid; const RD2sList *loops; Flags *on; } Row;
/// Which pixels of these rows lie within, by how often a line from the left goes over the outline.
static void rows(void *of, size_t from, size_t to) {
    const Row *r = of;
    const HewnPlate *p = r->p;
    for (size_t j = from; j < to; j++) {
        const double y = p->from[1] + ((double)j + .5) * p->by;
        uint8_t *line = SPAN(*r->on, j * p->w, p->w);
        for (size_t l = 0; l < r->loops->n; l++) {
            const D2s *q = &r->loops->p[l];
            for (size_t i = 0; i < q->n; i++) {
                const D2 a = q->p[i], b = q->p[i + 1 == q->n ? 0 : i + 1];
                if ((a.c[1] > y) == (b.c[1] > y)) continue;
                const double x = a.c[0] + (y - a.c[1]) / (b.c[1] - a.c[1]) * (b.c[0] - a.c[0]);
                // From the first pixel whose middle is past it.
                for (size_t k = place(ceil((x - p->from[0]) / p->by - .5)); k < p->w; k++) line[k] ^= 1;
            }
        }
    }
}
HewnPlate hewn_plate(Mem *m, const RHewnView *v, double side, unsigned threads) {
    HewnPlate p = {.of = v, .by = 1.};
    double lo[2] = {INFINITY, INFINITY}, hi[2] = {-INFINITY, -INFINITY};
    for (size_t l = 0; l < v->loops.n; l++) for (size_t i = 0; i < v->loops.p[l].n; i++) for (int k = 0; k < 2; k++) {
        const double x = v->loops.p[l].p[i].c[k];
        lo[k] = least(lo[k], x); hi[k] = most(hi[k], x);
    }
    for (int k = 0; k < 2; k++) if (!(hi[k] >= lo[k])) lo[k] = hi[k] = 0.;
    p.by = most(most(hi[0] - lo[0], hi[1] - lo[1]) / side, 1e-6);
    p.w = place(ceil((hi[0] - lo[0]) / p.by)) + 2 * EDGE;
    p.h = place(ceil((hi[1] - lo[1]) / p.by)) + 2 * EDGE;
    for (int k = 0; k < 2; k++) p.from[k] = (lo[k] + hi[k]) / 2. - (double)(k ? p.h : p.w) / 2. * p.by;
    const size_t n = p.w * p.h;
    Mem own;
    mem_open(&own);
    Flags on = {0}, rim = {0};
    Floats far = {0}, near = {0};
    Ids at = {0};
    SIZED(&own, on, n); FILL(on, 0);
    SIZED(&own, rim, n); FILL(rim, 0);
    SIZED(&own, near, n); FILL(near, INFINITY);
    Row r = {.p = &p, .loops = &v->loops, .on = &on};
    share(p.h, 16, threads, rows, &r);
    // By the outline itself where it is near.
    for (size_t l = 0; l < v->loops.n; l++) {
        const D2s *q = &v->loops.p[l];
        for (size_t i = 0; i < q->n; i++) {
            double a[2], b[2];
            in_plate(&p, q->p[i].c, a);
            in_plate(&p, q->p[i + 1 == q->n ? 0 : i + 1].c, b);
            const size_t x0 = place(floor(least(a[0], b[0]) - 2.)), x1 = place(ceil(most(a[0], b[0]) + 2.)), y0 = place(floor(least(a[1], b[1]) - 2.)), y1 = place(ceil(most(a[1], b[1]) + 2.));
            const double d[2] = {b[0] - a[0], b[1] - a[1]}, over = d[0] * d[0] + d[1] * d[1];
            for (size_t y = y0; y < y1 && y < p.h; y++) for (size_t x = x0; x < x1 && x < p.w; x++) {
                const double u = (double)x + .5 - a[0], w = (double)y + .5 - a[1], t = over > 0. ? within((u * d[0] + w * d[1]) / over, 0., 1.) : 0.;
                const float is = (float)hypot(u - t * d[0], w - t * d[1]);
                float *had = &AT(near, y * p.w + x);
                if (is < *had) *had = is;
                if (is < 1.5f) AT(rim, y * p.w + x) = 1;
            }
        }
    }
    subject_far(&own, rim.p, p.w, p.h, threads, &far, &at);
    SIZED(m, p.off, n);
    for (size_t i = 0; i < n; i++) {
        const float is = AT(rim, i) || AT(at, i) == UINT32_MAX ? AT(near, i) : AT(far, i) + AT(near, AT(at, i));
        AT(p.off, i) = (AT(on, i) ? 1.f : -1.f) * leastf(is, 1e6f);
        p.most = mostf(p.most, AT(p.off, i));
    }
    // For places a little outside: which of those within is the nearest.
    subject_far(m, on.p, p.w, p.h, threads, &far, &p.near);
    mem_close(&own);
    return p;
}

// ---- the lines another camera draws through a picture
/// Which way it goes through a pixel of the plate, one long, towards that camera.
static void way_of(const Row *r, double x, double y, double out[2]) {
    const RHewnView *v = r->p->of;
    const double px = r->p->from[0] + x * r->p->by, py = r->p->from[1] + y * r->p->by;
    const D3 along = dsub(dadd(dmul(v->right, (px - v->mid.c[0]) / v->f), dmul(v->up, (v->mid.c[1] - py) / v->f)), v->back);
    const D3 at = dadd(v->from, dmul(along, -ddot(dsub(r->mid, v->from), v->back)));
    D3 to = dsub(r->other->from, at);
    to = dadd(at, dmul(to, 1e-3 * v->away / most(dlen(to), 1e-30)));
    double a[2], b[2];
    hewn_at(v, at, a); hewn_at(v, to, b);
    const double long_ = hypot(b[0] - a[0], b[1] - a[1]);
    out[0] = long_ > 1e-12 ? (b[0] - a[0]) / long_ : 1.;
    out[1] = long_ > 1e-12 ? (b[1] - a[1]) / long_ : 0.;
}
/// From a pixel within on to where the outline ends; `widest`: half of the widest run beyond that.
static float ends_at(const HewnPlate *p, double x, double y, const double way[2], float *widest) {
    float was = on_plate(&p->off, p->w, p->h, x, y), end = -1.f;
    double begun = 0.;
    for (size_t k = 1;; k++) {
        const double u = x + way[0] * (double)k, w = y + way[1] * (double)k;
        if (!(u > 0. && w > 0. && u < (double)p->w && w < (double)p->h)) return end < 0.f ? (float)(k - 1) : end;
        const float is = on_plate(&p->off, p->w, p->h, u, w);
        if ((was >= 0.f) != (is >= 0.f)) {
            const double cut = (double)(k - 1) + (double)(was / (was - is));
            if (is >= 0.f) begun = cut;
            else if (end < 0.f) end = (float)cut;
            else *widest = mostf(*widest, (float)((cut - begun) / 2.));
        }
        was = is;
    }
}
static void runs_some(void *of, size_t from, size_t to) {
    const Row *r = of;
    HewnPlate *p = r->p;
    for (size_t i = from; i < to; i++) {
        if (!(AT(p->off, i) >= 0.f)) continue;
        const double x = (double)(i % p->w) + .5, y = (double)(i / p->w) + .5;
        double way[2];
        way_of(r, x, y, way);
        const double other[2] = {-way[0], -way[1]};
        float widest = 0.f;
        const float on = ends_at(p, x, y, way, &widest), back = ends_at(p, x, y, other, &widest);
        AT(p->on, i) = on; AT(p->back, i) = back;
        AT(p->widest, i) = mostf(widest, (on + back) / 2.f);
    }
}
static void runs_beside(void *of, size_t from, size_t to) {
    const Row *r = of;
    HewnPlate *p = r->p;
    for (size_t i = from; i < to; i++) {
        if (AT(p->off, i) >= 0.f) continue;
        const uint32_t k = AT(p->near, i);
        if (k == UINT32_MAX || !(AT(p->off, k) >= 0.f)) { AT(p->on, i) = AT(p->back, i) = AT(p->widest, i) = 1.f; continue; }
        const double x = (double)(k % p->w) + .5, y = (double)(k / p->w) + .5;
        double way[2];
        way_of(r, x, y, way);
        const float d = (float)(((double)(i % p->w) + .5 - x) * way[0] + ((double)(i / p->w) + .5 - y) * way[1]);
        AT(p->on, i) = AT(p->on, k) - d; AT(p->back, i) = AT(p->back, k) + d;
        AT(p->widest, i) = AT(p->widest, k);
    }
}
void hewn_runs(Mem *m, HewnPlate *p, const RHewnView *other, D3 mid, unsigned threads) {
    const size_t n = p->w * p->h;
    SIZED(m, p->on, n); SIZED(m, p->back, n); SIZED(m, p->widest, n);
    Row r = {.p = p, .other = other, .mid = mid};
    share(n, 512, threads, runs_some, &r);
    share(n, 4096, threads, runs_beside, &r);
}

// ---- one picture alone
/// Each pixel evened out with its neighbours.
static void smoothed(Mem *m, Floats *f, size_t w, size_t h) {
    Floats o = {0};
    SIZED(m, o, f->n);
    for (size_t i = 0; i < f->n; i++) {
        const size_t x = i % w, y = i / w;
        AT(o, i) = (AT(*f, i) * 4.f + AT(*f, x ? i - 1 : i) + AT(*f, x + 1 < w ? i + 1 : i) + AT(*f, y ? i - w : i) + AT(*f, y + 1 < h ? i + w : i)) / 8.f;
    }
    copy(f->p, o.p, f->n * sizeof *f->p);
}
/// Half as thick as the largest balls that fit into the outline, put side by side along its middle.
typedef struct { const HewnPlate *p; const Ids *mid; Floats *out; } Rounds;
static void balls_some(void *of, size_t from, size_t to) {
    const Rounds *b = of;
    const HewnPlate *p = b->p;
    // Each piece of work has rows of its own, and takes what of each ball reaches them.
    for (size_t k = 0; k < b->mid->n; k++) {
        const uint32_t c = AT(*b->mid, k);
        const float r = AT(p->off, c), cx = (float)(c % p->w), cy = (float)(c / p->w);
        const size_t y0 = (size_t)mostf(cy - r, 0.f), y1 = (size_t)(cy + r) + 1, x0 = (size_t)mostf(cx - r, 0.f), x1 = (size_t)(cx + r) + 1;
        for (size_t y = y0 > from ? y0 : from; y < y1 && y < to; y++) for (size_t x = x0; x < x1 && x < p->w; x++) {
            const float dx = (float)x - cx, dy = (float)y - cy, z = r * r - dx * dx - dy * dy;
            float *had = &AT(*b->out, y * p->w + x);
            if (z > *had) *had = z;
        }
    }
}
void hewn_thick(Mem *m, HewnPlate *p, unsigned threads) {
    const size_t n = p->w * p->h, w = p->w;
    Mem own;
    mem_open(&own);
    Ids mid = {0};
    Floats a = {0};
    for (size_t y = 1; y + 1 < p->h; y++) for (size_t x = 1; x + 1 < w; x++) {
        const size_t i = y * w + x;
        const float is = AT(p->off, i);
        float round_ = 0.f;
        if (!(is > 0.f)) continue;
        for (size_t k = 0; k < 9; k++) round_ = mostf(round_, AT(p->off, i + k % 3 + (k / 3) * w - w - 1));
        if (is >= round_ - .7f) PUSH(&own, mid, (uint32_t)i);
    }
    SIZED(&own, a, n); FILL(a, 0.f);
    Rounds b = {p, &mid, &a};
    share(p->h, 16, threads, balls_some, &b);
    SIZED(m, p->thick, n);
    // Evened out over its neighbours, but never past the outline.
    for (size_t i = 0; i < n; i++) AT(a, i) = sqrtf(AT(a, i));
    for (int times = 0; times < 3; times++) {
        smoothed(&own, &a, w, p->h);
        for (size_t i = 0; i < n; i++) if (!(AT(p->off, i) > 0.f)) AT(a, i) = 0.f;
    }
    copy(p->thick.p, a.p, n * sizeof *a.p);
    mem_close(&own);
}

// ---- the body
typedef struct {
    const RHewn *h; HewnPlate plate[HEWN_MOST]; size_t n;
    size_t nx, ny; D3 lo; double cell;
    bool skew;                              // what lies beside each other in one tells nothing: others tell it better, the slices they are seen in are not square to the thing, or the two see it from about the same side
    double lean, over;                      // how the two ways to the cameras lean on each other (their cosine, turned round), and what that divides by
    double deep, bulge; float most;         // one alone: half of how deep it is, how much its thickness follows the outline's, and the thickest there
    Floats *d, *g, *r;                      // of each place: how far within all outlines; how far out in its oval (1: on it), and how large that is; metres
    struct Least { size_t w, h; double by, from[2]; Floats g; } low[HEWN_MOST];
} Body;
static D3 spot(const Body *b, size_t i) { return dadd(b->lo, d3((double)(i % b->nx) * b->cell, (double)(i / b->nx % b->ny) * b->cell, (double)(i / b->nx / b->ny) * b->cell)); }
/// How far along its run a place is, -1 to 1 from edge to edge, how long half of that is (metres), and what share of the widest run of its line.
static double along(const HewnPlate *p, const double q[2], double metre, double *half, double *share_) {
    const double back = (double)on_plate(&p->back, p->w, p->h, q[0], q[1]), on = (double)on_plate(&p->on, p->w, p->h, q[0], q[1]), all = most(back + on, 1e-3);
    *half = all / 2. * p->by * metre;
    *share_ = within(all / 2. / most((double)on_plate(&p->widest, p->w, p->h, q[0], q[1]), 1e-6), 0., 1.);
    return (back - on) / all;
}
static void places(void *of, size_t from, size_t to) {
    const Body *b = of;
    const RHewn *h = b->h;
    for (size_t i = from; i < to; i++) {
        const D3 at = spot(b, i);
        double in = INFINITY, q[HEWN_MOST][2], metre[HEWN_MOST];
        for (size_t v = 0; v < b->n; v++) {
            double px[2];
            metre[v] = hewn_at(b->plate[v].of, at, px);
            in_plate(&b->plate[v], px, q[v]);
            in = least(in, off_at(&b->plate[v], q[v]) * b->plate[v].by * metre[v]);
        }
        // Nor past the box it is in, where no outline ends it.
        for (int k = 0; k < 3; k++) in = least(in, (h->hi.c[k] - h->lo.c[k]) / 2. + 1.5 * b->cell - fabs(at.c[k] - (h->lo.c[k] + h->hi.c[k]) / 2.));
        AT(*b->d, i) = (float)in;
        AT(*b->g, i) = 1e9f; AT(*b->r, i) = (float)b->cell;
        if (in < -3. * b->cell) continue;
        if (h->first == h->second) {
            const HewnPlate *p = &b->plate[h->first];
            const double off = (double)on_plate(&p->thick, p->w, p->h, q[h->first][0], q[h->first][1]) / most((double)b->most, 1e-6);
            // Never so thin that no point of the grid falls into it.
            const double half = most(b->deep * (b->bulge > 0. ? pow(most(off, 0.), b->bulge) : 1.), b->cell);
            const D3 mid = dmul(dadd(h->lo, h->hi), .5);
            const double deep = fabs(ddot(dsub(at, mid), p->of->back));
            AT(*b->g, i) = (float)within(deep / half, 0., 1e9); AT(*b->r, i) = (float)half;
            continue;
        }
        double half[2], part[2], s[2];
        for (int k = 0; k < 2; k++) { const size_t v = k ? h->second : h->first; s[k] = along(&b->plate[v], q[v], metre[v], &half[k], &part[k]); }
        // Beside something wider on the same line it is not that one which the other picture shows, an arm beside a chest: it is as much less deep.
        const double a = b->skew ? half[0] : least(half[0], most(half[1], half[0] * part[1])), c = b->skew ? half[1] : least(half[1], most(half[0], half[1] * part[0]));
        s[0] *= half[0] / a; s[1] *= half[1] / c;
        const double square = most(fabs(s[0]), fabs(s[1])), oval = sqrt(most((s[0] * s[0] + s[1] * s[1] - 2. * b->lean * s[0] * s[1]) / b->over, 0.));
        AT(*b->g, i) = (float)within(h->round >= 1. ? oval : square <= 0. ? 0. : pow(square, 1. - h->round) * pow(oval, h->round), 0., 1e9);
        AT(*b->r, i) = (float)least(a, c);
    }
}
/// Where one arm more comes into a row, or two legs become one, the oval would leap from one slice to the next: it is evened out across the slices, over those places that lie within the outlines.
typedef struct { const Floats *d; Floats *g; const size_t *n; float cell; int axis; size_t far; } Even;
static void evened_some(void *of, size_t from, size_t to) {
    const Even *w = of;
    const size_t step[3] = {1, w->n[0], w->n[0] * w->n[1]}, a = (size_t)w->axis, b = (a + 1) % 3, c = (a + 2) % 3, many = w->n[a], far = w->far;
    Mem own;
    mem_open(&own);
    LIST(double, Sums);
    Sums sum = {0}, all = {0};
    SIZED(&own, sum, many + 1); SIZED(&own, all, many + 1);
    for (size_t j = from; j < to; j++) for (size_t i = 0; i < w->n[b]; i++) for (int times = 0; times < 2; times++) {
        const size_t first = i * step[b] + j * step[c];
        AT(sum, 0) = AT(all, 0) = 0.;
        for (size_t k = 0; k < many; k++) {
            const size_t at = first + k * step[a];
            const bool in = AT(*w->d, at) >= -w->cell && AT(*w->g, at) < 1e8f;
            AT(sum, k + 1) = sum.p[k] + (in ? (double)leastf(AT(*w->g, at), 3.f) : 0.);
            AT(all, k + 1) = all.p[k] + (in ? 1. : 0.);
        }
        for (size_t k = 0; k < many; k++) {
            const size_t at = first + k * step[a], lo = k > far ? k - far : 0, hi = k + far + 1 < many ? k + far + 1 : many;
            const double n = AT(all, hi) - AT(all, lo);
            if (n > 0. && AT(*w->g, at) < 1e8f) AT(*w->g, at) = (float)((AT(sum, hi) - AT(sum, lo)) / n);
        }
    }
    mem_close(&own);
}
/// Of each picture's pixels the place under them that is the least far out.
static void leasts(void *of, size_t from, size_t to) {
    Body *b = of;
    for (size_t v = from; v < to; v++) {
        struct Least *l = &b->low[v];
        for (size_t i = 0; i < b->d->n; i++) {
            if (!(AT(*b->d, i) >= 0.f)) continue;
            double px[2];
            hewn_at(b->plate[v].of, spot(b, i), px);
            const size_t x = place((px[0] - l->from[0]) / l->by), y = place((px[1] - l->from[1]) / l->by);
            if (x >= l->w || y >= l->h) continue;
            float *had = &AT(l->g, y * l->w + x);
            *had = leastf(*had, AT(*b->g, i));
        }
    }
}
/// Where the oval leaves out what an outline has, the places that miss it the least are taken in.
static void told(void *of, size_t from, size_t to) {
    const Body *b = of;
    for (size_t i = from; i < to; i++) {
        const float in = AT(*b->d, i);
        double out = 1.;
        if (in >= -3.f * (float)b->cell) for (size_t v = 0; v < b->n; v++) {
            const struct Least *l = &b->low[v];
            double px[2];
            hewn_at(b->plate[v].of, spot(b, i), px);
            const double x = (px[0] - l->from[0]) / l->by, y = (px[1] - l->from[1]) / l->by;
            if (!(x >= 0. && y >= 0. && x < (double)l->w && y < (double)l->h)) continue;
            const double is = (double)on_plate(&l->g, l->w, l->h, x, y);
            if (is > 1. && is < 1e8) out = most(out, is * 1.1);
        }
        AT(*b->d, i) = mostf(-in, (float)within(((double)AT(*b->g, i) / out - 1.) * (double)AT(*b->r, i), -1e6, 1e6));
    }
}
/// One piece of the body by itself: where its places begin in the list of all, how many there are, how far its middle is from the largest one's.
typedef struct { size_t from, n; double off; } Bit;
LIST(Bit, Bits);
static int by_off(const void *a, const void *b) { const Bit *x = a, *y = b; return x->off != y->off ? (x->off > y->off ? -1 : 1) : (x->from > y->from) - (x->from < y->from); }
/// A piece's pixels in one picture, each once: into `now` goes `mark` where it was there. `add` to how many pieces cover each. How many there are, and how many of them no other covers.
static size_t covers(const Body *b, size_t v, const Bit *p, const Ids *at, Ids *now, uint32_t mark, Ids *many, int add, size_t *alone) {
    const struct Least *l = &b->low[v];
    size_t all = 0;
    *alone = 0;
    for (size_t i = p->from; i < p->from + p->n; i++) {
        double px[2];
        hewn_at(b->plate[v].of, spot(b, AT(*at, i)), px);
        const size_t x = place((px[0] - l->from[0]) / l->by), y = place((px[1] - l->from[1]) / l->by), k = y * l->w + x;
        if (x >= l->w || y >= l->h || AT(*now, k) == mark) continue;
        AT(*now, k) = mark;
        all++; *alone += AT(*many, k) == 1;
        AT(*many, k) = (uint32_t)((int64_t)AT(*many, k) + add);
    }
    return all;
}
/// All that hangs together with one place, in the body or out of it, put to the list.
static void flood(Mem *m, const Floats *d, const size_t n[3], size_t from, bool in, Flags *had, Ids *at) {
    const size_t step[3] = {1, n[0], n[0] * n[1]};
    size_t k = at->n;
    AT(*had, from) = 1; PUSH(m, *at, (uint32_t)from);
    for (; k < at->n; k++) {
        const size_t is = at->p[k], c[3] = {is % n[0], is / n[0] % n[1], is / step[2]};
        for (size_t w = 0; w < 6; w++) {
            const size_t a = w / 2;
            if (w % 2 ? c[a] + 1 >= n[a] : !c[a]) continue;
            const size_t to = w % 2 ? is + step[a] : is - step[a];
            if (AT(*had, to) || (AT(*d, to) < 0.f) != in) continue;
            AT(*had, to) = 1; PUSH(m, *at, (uint32_t)to);
        }
    }
}
/// Hollows that no way leads into from outside are filled: no picture shows one.
static void solid_(const Body *b, const size_t n[3]) {
    Mem own;
    mem_open(&own);
    Flags had = {0};
    Ids at = {0};
    SIZED(&own, had, b->d->n); FILL(had, 0);
    flood(&own, b->d, n, 0, false, &had, &at);
    for (size_t i = 0; i < b->d->n; i++) if (!AT(had, i) && AT(*b->d, i) >= 0.f) AT(*b->d, i) = (float)-b->cell / 2.f;
    mem_close(&own);
}
/// Takes out the pieces that no picture asks for: what they cover in each is covered by the others too. Outlines crossing each other leave such where the thing has nothing.
static void unasked(const Body *b, const size_t n[3]) {
    static const double ALONE = .1;                 // which share of a piece's pixels no other covers, in one picture, for it to stay
    Mem own, *m = &own;
    mem_open(m);
    Flags had = {0};
    Ids at = {0};
    Bits all = {0};
    SIZED(m, had, b->d->n); FILL(had, 0);
    for (size_t i = 0; i < b->d->n; i++) {
        if (AT(had, i) || !(AT(*b->d, i) < 0.f)) continue;
        Bit p = {.from = at.n};
        flood(m, b->d, n, i, true, &had, &at);
        p.n = at.n - p.from;
        PUSH(m, all, p);
    }
    if (all.n > 1) {
        Ids now[HEWN_MOST] = {{0}}, many[HEWN_MOST] = {{0}};
        size_t alone;
        for (size_t v = 0; v < b->n; v++) {
            const size_t px = b->low[v].w * b->low[v].h;
            SIZED(m, now[v], px); FILL(now[v], UINT32_MAX);
            SIZED(m, many[v], px); FILL(many[v], 0);
            for (size_t p = 0; p < all.n; p++) (void)covers(b, v, &all.p[p], &at, &now[v], (uint32_t)p, &many[v], 1, &alone);
        }
        // The farthest from the largest first; what is out covers nothing any more.
        D3s mid = {0};
        size_t main_ = 0;
        for (size_t p = 0; p < all.n; p++) {
            D3 sum = {0};
            for (size_t i = all.p[p].from; i < all.p[p].from + all.p[p].n; i++) sum = dadd(sum, spot(b, at.p[i]));
            PUSH(m, mid, dmul(sum, 1. / (double)all.p[p].n));
            if (all.p[p].n > all.p[main_].n) main_ = p;
        }
        for (size_t p = 0; p < all.n; p++) all.p[p].off = p == main_ ? -1. : dlen(dsub(mid.p[p], mid.p[main_]));
        qsort(all.p, all.n, sizeof *all.p, by_off);
        for (size_t p = 0; p + 1 < all.n; p++) {
            bool asked = false;
            for (size_t v = 0; v < b->n && !asked; v++) { const size_t px = covers(b, v, &all.p[p], &at, &now[v], (uint32_t)(all.n + p * 2), &many[v], 0, &alone); asked = (double)alone > ALONE * (double)px; }
            if (asked) continue;
            for (size_t v = 0; v < b->n; v++) (void)covers(b, v, &all.p[p], &at, &now[v], (uint32_t)(all.n + p * 2 + 1), &many[v], -1, &alone);
            for (size_t i = all.p[p].from; i < all.p[p].from + all.p[p].n; i++) AT(*b->d, at.p[i]) = (float)b->cell / 2.f;
        }
    }
    mem_close(m);
}
Grid hewn_grid(Mem *m, const RHewn *h, double cell, double side, unsigned threads, HewnLoose *loose) {
    Mem own;
    mem_open(&own);
    Body b = {.h = h, .n = h->views.n, .cell = cell};
    const D3 mid = dmul(dadd(h->lo, h->hi), .5);
    size_t many[3];
    for (int k = 0; k < 3; k++) {
        many[k] = place(ceil((h->hi.c[k] - h->lo.c[k]) / cell)) + 8;
        // Never on the lines things are drawn on.
        b.lo.c[k] = mid.c[k] - ((double)many[k] / 2. - .5 + .137 * (double)(k + 1) / 3.) * cell;
    }
    b.nx = many[0]; b.ny = many[1];
    const size_t n = many[0] * many[1] * many[2];
    for (size_t v = 0; v < b.n; v++) b.plate[v] = hewn_plate(&own, &h->views.p[v], side, threads);
    if (h->first == h->second) {
        HewnPlate *p = &b.plate[h->first];
        double px[2];
        const double metre = hewn_at(p->of, mid, px) * p->by;
        hewn_thick(&own, p, threads);
        for (size_t i = 0; i < p->thick.n; i++) b.most = mostf(b.most, AT(p->thick, i));
        b.deep = h->deep > 0. ? h->deep / 2. : .85 * (double)b.most * metre;
        b.bulge = (h->deep > 0. ? .75 : 1.) * h->round;
    } else {
        const RHewnView *a = &h->views.p[h->first], *c = &h->views.p[h->second];
        hewn_runs(&own, &b.plate[h->first], c, mid, threads);
        hewn_runs(&own, &b.plate[h->second], a, mid, threads);
        b.lean = -ddot(a->back, c->back);
        b.over = most(1. - b.lean * b.lean, .05);
        const D3 x = dcross(a->back, c->back);
        b.skew = h->views.n > 2 || b.over < .8 || most(fabs(x.c[0]), most(fabs(x.c[1]), fabs(x.c[2]))) < .97 * dlen(x);
    }
    Floats d = {0}, g = {0}, r = {0};
    SIZED(m, d, n);
    SIZED(&own, g, n); SIZED(&own, r, n);
    b.d = &d; b.g = &g; b.r = &r;
    share(n, 4096, threads, places, &b);
    if (h->first != h->second) {
        const D3 x = dcross(h->views.p[h->first].back, h->views.p[h->second].back);
        Even w = {.d = &d, .g = &g, .n = many, .cell = (float)cell};
        for (int k = 1; k < 3; k++) if (fabs(x.c[k]) > fabs(x.c[w.axis])) w.axis = k;
        w.far = place(EVEN * (h->hi.c[w.axis] - h->lo.c[w.axis]) / cell);
        if (w.far) share(many[(w.axis + 2) % 3], 1, threads, evened_some, &w);
    }
    for (size_t v = 0; v < b.n; v++) {
        const HewnPlate *p = &b.plate[v];
        struct Least *l = &b.low[v];
        double px[2];
        // So large that no pixel is missed between two places.
        l->by = most(1.5 * cell / hewn_at(p->of, mid, px), (double)(p->w > p->h ? p->w : p->h) * p->by / FINEST);
        for (int k = 0; k < 2; k++) l->from[k] = p->from[k];
        l->w = place(ceil((double)p->w * p->by / l->by)) + 1;
        l->h = place(ceil((double)p->h * p->by / l->by)) + 1;
        SIZED(&own, l->g, l->w * l->h);
        FILL(l->g, INFINITY);
    }
    share(b.n, 1, threads, leasts, &b);
    for (size_t v = 0; v < b.n; v++) {
        const HewnPlate *p = &b.plate[v];
        struct Least *l = &b.low[v];
        double all = 0., none = 0., sum[2] = {0., 0.};
        for (size_t i = 0; i < l->g.n; i++) {
            const double at[2] = {(double)(i % l->w) + .5, (double)(i / l->w) + .5}, px[2] = {l->from[0] + at[0] * l->by, l->from[1] + at[1] * l->by};
            double q[2];
            in_plate(p, px, q);
            const double off = off_at(p, q) * p->by / l->by;
            float *is = &AT(l->g, i);
            if (off > 0.) all += 1.;
            if (off > 1. && !(*is < 1e8f)) { none += 1.; for (int k = 0; k < 2; k++) sum[k] += px[k]; }
            *is = off < 0. || !(*is < 1e8f) ? 1.f : mostf(*is, 1.f);
        }
        // So that what is taken in there has no rim of its own.
        for (int times = 0; times < 3; times++) smoothed(&own, &l->g, l->w, l->h);
        if (loose) { loose->share[v] = all > 0. ? none / all : 0.; for (int k = 0; k < 2; k++) loose->at[v][k] = none > 0. ? sum[k] / none : 0.; }
    }
    share(n, 4096, threads, told, &b);
    solid_(&b, many);
    unasked(&b, many);
    mem_close(&own);
    return grid_filled(many, v3((float)b.lo.c[0], (float)b.lo.c[1], (float)b.lo.c[2]), (float)cell, d);
}
double hewn_covers(Mem *m, const Grid *g, const RHewnView *v, double *out) {
    Mem own;
    mem_open(&own);
    const HewnPlate p = hewn_plate(&own, v, 256., 1);
    double px[2], in = 0., none = 0., past = 0.;
    const D3 mid = d3((double)g->lo.c[0] + (double)(g->cell * (float)g->n[0]) / 2., (double)g->lo.c[1] + (double)(g->cell * (float)g->n[1]) / 2., (double)g->lo.c[2] + (double)(g->cell * (float)g->n[2]) / 2.);
    const double by = most(1.5 * (double)g->cell / hewn_at(v, mid, px), (double)(p.w > p.h ? p.w : p.h) * p.by / FINEST);
    // The shadow may be larger than the outline: half as much again on each side.
    const double wide = (double)p.w * p.by, high = (double)p.h * p.by, from[2] = {p.from[0] - wide / 2., p.from[1] - high / 2.};
    const size_t w = place(ceil(2. * wide / by)) + 1, h = place(ceil(2. * high / by)) + 1;
    Flags on = {0};
    SIZED(&own, on, w * h); FILL(on, 0);
    for (size_t i = 0; i < g->d.n; i++) {
        if (!(AT(g->d, i) < 0.f)) continue;
        const D3 at = d3((double)g->lo.c[0] + (double)(i % g->n[0]) * (double)g->cell, (double)g->lo.c[1] + (double)(i / g->n[0] % g->n[1]) * (double)g->cell, (double)g->lo.c[2] + (double)(i / g->n[0] / g->n[1]) * (double)g->cell);
        hewn_at(v, at, px);
        const size_t x = place((px[0] - from[0]) / by), y = place((px[1] - from[1]) / by);
        if (x < w && y < h) AT(on, y * w + x) = 1;
    }
    for (size_t i = 0; i < on.n; i++) {
        const double at[2] = {from[0] + ((double)(i % w) + .5) * by, from[1] + ((double)(i / w) + .5) * by};
        double q[2];
        in_plate(&p, at, q);
        const double off = off_at(&p, q) * p.by / by;
        if (off > 0.) in += 1.;
        if (off > 1. && !AT(on, i)) none += 1.;
        if (off < -1. && AT(on, i)) past += 1.;
    }
    mem_close(&own);
    (void)m;
    *out = in > 0. ? past / in : 0.;
    return in > 0. ? 1. - none / in : 0.;
}

// ---- the whole of it
static bool fit(double x, double lo, double hi) { return x >= lo && x <= hi; }
static bool fit3(D3 v, double far) { return fit(v.c[0], -far, far) && fit(v.c[1], -far, far) && fit(v.c[2], -far, far); }
Why hewn_wrong(const RHewn *h) {
    if (!h->views.n || h->views.n > HEWN_MOST) return "a body from pictures has 1 to 12 of them";
    if (h->first >= h->views.n || h->second >= h->views.n) return "a body from pictures: which of them tell its form is none of them";
    if (!fit(h->round, 0., 1.) || !fit(h->deep, 0., 1e4) || !fit(h->fine, 0., 1e4)) return "a body from pictures: round, deep or fine is out of range";
    if (!fit3(h->lo, 1e5) || !fit3(h->hi, 1e5)) return "a body from pictures: its box is out of range";
    for (int k = 0; k < 3; k++) if (!(h->hi.c[k] - h->lo.c[k] >= 1e-5)) return "a body from pictures: its box is empty";
    for (size_t i = 0; i < h->views.n; i++) {
        const RHewnView *v = &h->views.p[i];
        size_t all = 0;
        if (!fit3(v->right, 1.001) || !fit3(v->up, 1.001) || !fit3(v->back, 1.001) || !fit3(v->from, 1e7)) return "a body from pictures: a camera is out of range";
        if (fabs(dlen(v->right) - 1.) > 1e-3 || fabs(dlen(v->up) - 1.) > 1e-3 || fabs(dlen(v->back) - 1.) > 1e-3 || fabs(ddot(v->right, v->up)) > 1e-2 || fabs(ddot(v->right, v->back)) > 1e-2 || fabs(ddot(v->up, v->back)) > 1e-2) return "a body from pictures: a camera's ways are not square to each other";
        if (!fit(v->f, 1e-3, 1e9) || !fit(v->away, 1e-5, 1e7) || !fit(v->mid.c[0], -1e6, 1e6) || !fit(v->mid.c[1], -1e6, 1e6)) return "a body from pictures: a camera is out of range";
        double lo[2] = {INFINITY, INFINITY}, hi[2] = {-INFINITY, -INFINITY};
        for (size_t l = 0; l < v->loops.n; l++) {
            if (v->loops.p[l].n < 3) return "a body from pictures: an outline has less than three points";
            all += v->loops.p[l].n;
            for (size_t k = 0; k < v->loops.p[l].n; k++) for (int c = 0; c < 2; c++) {
                const double x = v->loops.p[l].p[k].c[c];
                if (!fit(x, -1e6, 1e6)) return "a body from pictures: an outline is out of range";
                lo[c] = least(lo[c], x); hi[c] = most(hi[c], x);
            }
        }
        if (!all || !(hi[0] - lo[0] > 1e-3 && hi[1] - lo[1] > 1e-3)) return "a body from pictures: a picture has no outline";
        // Nor may the thing reach to where the camera stands.
        const D3 mid = dmul(dadd(h->lo, h->hi), .5);
        if (!(-ddot(dsub(mid, v->from), v->back) > dlen(dsub(h->hi, h->lo)) / 2.)) return "a body from pictures: a camera stands within it";
    }
    return NULL;
}
Why hewn_made(Mem *m, const RHewn *h, unsigned threads, Mesh *out) {
    static const double MANY = 4e6, LONG = 400.;
    Why why = hewn_wrong(h);
    if (why) return why;
    const D3 size = dsub(h->hi, h->lo);
    const double longest = most(most(size.c[0], size.c[1]), size.c[2]);
    double cell = longest / LONG, all = 1.;
    if (h->fine > 0.) cell = most(h->fine, longest / 1000.);
    for (int k = 0; k < 3; k++) all *= size.c[k] / cell + 8.;
    if (all > MANY * (h->fine > 0. ? 8. : 1.)) cell *= cbrt(all / MANY / (h->fine > 0. ? 8. : 1.));
    Mem own;
    mem_open(&own);
    Grid g = hewn_grid(&own, h, cell, within(longest / cell * 1.5, 64., 640.), threads, NULL);
    const Net n = grid_net(&own, &g, false, threads);
    if (!n.tris.n) { mem_close(&own); return "the outlines of these pictures have no room in common: say which side each shows (front, right, back, left, top), or how it is turned"; }
    *out = net_mesh(m, &n);
    mem_close(&own);
    return NULL;
}
