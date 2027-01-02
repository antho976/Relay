// A body as numbers on a grid: src/sculpt/grid.rs in C.
#include "base/eight.h"
#include "mesh/close.h"
#include "solid/in.h"
#include "tex/noise.h"

static const Wrap FREE = {{0, 0, 0}};
static float smooth(V3 p, uint32_t seed) { return noise_smooth(p, seed, FREE); }
/// How far the nearest scattered point is, and a number of its own.
static float cell_near(V3 p, uint32_t seed, uint32_t *own) {
    float d = 0.f;
    noise_cells((V3s){&p, 1, 1}, seed, FREE, (Floats){&d, 1, 1}, (Floats){0}, own ? (Numbers){own, 1, 1} : (Numbers){0});
    return d;
}
static float cube(float x) { return x * (x * x); }
static size_t layer_of(const Grid *g) { return g->n[0] * g->n[1]; }

float grid_cell_for(V3 lo, V3 hi, V3 pad, float cell) {
    const double MOST = 1.1e8;              // the most places a grid has
    double size = MOST * 9.;
    // A cell so much coarser makes a block so many fewer, but not a plate or a needle, whose thin way keeps its eight: one of 30,000 cells across
    // had seven thousand million bytes. What is still four times too many after a round goes round again.
    for (int round = 0; size > MOST * (round ? 4. : 1.) && round < 99; round++) {
        size = 1.;
        for (int k = 0; k < 3; k++) size *= (double)((hi.c[k] - lo.c[k] + 2.f * pad.c[k]) / cell) + 8.;
        if (size > MOST * (round ? 4. : 1.)) cell = cell * (float)cbrt(size / MOST) * 1.01f;
    }
    return cell;
}
float grid_smoothstep(float a, float b, float x) {
    float t = withinf((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
float grid_melt(float a, float b, float k) {
    float h = mostf(k - fabsf(a - b), 0.f) / k;
    return leastf(a, b) - h * h * k * 0.25f;
}

Why grid_of(Mem *mem, const Net *n, float cell, V3 pad, float band, unsigned threads, Grid *out) {
    // Never on the lines things are drawn on, so that a flat side falls between two places.
    static const float OFF[3] = {0.137f, 0.211f, 0.173f};
    Box3 b = net_box(n);
    V3 lo;
    size_t many[3];
    band = mostf(band, cell * 4.f);
    for (int k = 0; k < 3; k++) {
        float p = pad.c[k] + cell * 3.5f;
        lo.c[k] = b.lo.c[k] - p - cell * OFF[k];
        many[k] = place((double)ceilf((b.hi.c[k] + p - lo.c[k]) / cell)) + 1;
    }
    return grid_laid(mem, n, cell, lo, many, band, threads, out);
}
Grid grid_filled(const size_t n[3], V3 lo, float cell, Floats d) { return (Grid){{n[0], n[1], n[2]}, lo, cell, d, {0}}; }

enum { SLAB = 8, UNTOLD = 9 };              // `UNTOLD`: with so many lines no side can be told of, all is given up
typedef struct { size_t n, line[UNTOLD]; } Bad;     // lines of a slab, each j + k ny
LIST(Bad, Bads);
typedef struct { const Bvh *tree; const Wide *wide; Grid *g; float band; Bads bad; CloseLeafs leaves; Ids leaf; } Laying;
typedef struct { const Bvh *tree; Mem *mem; Longs met; float cell; } Crossed;
static bool crossing(void *of, const Met *m) {
    Crossed *c = of;
    const V3 *t = AT(c->tree->tris, m->tri).p;
    float x = (t[1].c[1] - t[0].c[1]) * (t[2].c[2] - t[0].c[2]) - (t[1].c[2] - t[0].c[2]) * (t[2].c[1] - t[0].c[1]), at = m->t - c->cell;
    // In order of where, and at one place those that go in first.
    PUSH(c->mem, c->met, two((uint32_t)rank(at) ^ 0x80000000u, x < 0.f ? 0 : 1));
    return true;
}
static void slabs(void *of, size_t from, size_t to) {
    Laying *w = of;
    Grid *g = w->g;
    size_t nx = g->n[0], ny = g->n[1], nz = g->n[2];
    float cell = g->cell, band = w->band, half = (float)(SLAB - 1) / 2.f * cell;
    V3 lo = g->lo;
#define SPOT_AT(i, j, k) v3(lo.c[0] + (float)(i) * cell, lo.c[1] + (float)(j) * cell, lo.c[2] + (float)(k) * cell)
    Mem own;
    mem_open(&own);
    Crossed met = {.tree = w->tree, .mem = &own, .cell = cell};
    CloseRoom room = {0};
    for (size_t s = from; s < to; s++) {
        size_t k0 = s * SLAB, k1 = k0 + SLAB < nz ? k0 + SLAB : nz;
        float *d = SPAN(g->d, k0 * nx * ny, (k1 - k0) * nx * ny);
        for (size_t i = 0; i < (k1 - k0) * nx * ny; i++) d[i] = band;
        // How far: by blocks, most of which are near nothing.
        for (size_t j0 = 0; j0 < ny; j0 += SLAB) for (size_t i0 = 0; i0 < nx; i0 += SLAB) {
            Near h;
            if (!bvh_nearest(w->tree, add(SPOT_AT(i0, j0, k0), v3(half, half, half)), band + half * 1.75f, &h)) continue;
            size_t j1 = j0 + SLAB < ny ? j0 + SLAB : ny, i1 = i0 + SLAB < nx ? i0 + SLAB : nx;
            // No place of the block is farther than its middle is and half the block besides.
            float axis[3][SLAB], far = leastf(h.d + half * 1.75f, band);
            for (size_t i = i0; i < i1; i++) SPOT(axis[0], i - i0) = SPOT_AT(i, 0, 0).c[0];
            for (size_t j = j0; j < j1; j++) SPOT(axis[1], j - j0) = SPOT_AT(0, j, 0).c[1];
            for (size_t k = k0; k < k1; k++) SPOT(axis[2], k - k0) = SPOT_AT(0, 0, k).c[2];
            close_find(&own, w->tree, &w->leaf, v3(axis[0][0], axis[1][0], axis[2][0]), v3(SPOT(axis[0], i1 - i0 - 1), SPOT(axis[1], j1 - j0 - 1), SPOT(axis[2], k1 - k0 - 1)), far, &room.near);
            close_lattice(&own, w->leaves, (CloseAt){axis[0], axis[1], axis[2], i1 - i0, j1 - j0, k1 - k0}, far, CLOSE_ON, &room);
            size_t at = 0;
            for (size_t k = k0; k < k1; k++) for (size_t j = j0; j < j1; j++) {
                float last = band;
                for (size_t i = i0; i < i1; i++, at++) {
                    float most_ = leastf(last + cell * 1.001f, band), far2 = AT(room.out, at);
                    // Where the short list has nothing though there is more room than it was made for, the tree is asked too.
                    if (AT(room.odd, at) || (far2 > far * far && far < band)) last = bvh_nearest(w->tree, SPOT_AT(i, j, k), most_, &h) ? h.d : most_;
                    else last = far2 <= most_ * most_ ? sqrtf(far2) : most_;
                    d[((k - k0) * ny + j) * nx + i] = last;
                }
            }
        }
        // Which side: how many times a line along x has gone in, less how many times out.
        Bad *bad = &AT(w->bad, s);
        bad->n = 0;
        for (size_t k = k0; k < k1; k++) for (size_t j = 0; j < ny; j++) {
            static const float TURN[6] = {0.f, 0.31f, -0.43f, 0.57f, -0.71f, 0.83f};
            float *row = d + ((k - k0) * ny + j) * nx;
            V3 at = SPOT_AT(0, j, k);
            bool fine = false;
            for (int t = 0; t < 6 && !fine; t++) {
                float off = TURN[t] * 2e-3f * cell;
                int64_t sum = 0;
                met.met.n = 0;
                wide_passes(w->wide, 0, v3(at.c[0] - cell, at.c[1] + off, at.c[2] - off * 1.7f), v3(1.f, 0.f, 0.f), (float)(nx + 2) * cell, crossing, &met);
                for (size_t i = 0; i < met.met.n; i++) sum += met.met.p[i] & 1 ? -1 : 1;
                fine = sum == 0;
            }
            if (!fine) { if (bad->n < UNTOLD) SPOT(bad->line, bad->n++) = k * ny + j; continue; }
            if (!met.met.n) continue;
            sort_numbers(met.met.p, met.met.n);
            size_t m = 0;
            int64_t deep = 0;
            for (size_t i = 0; i < nx; i++) {
                for (; m < met.met.n; m++) {
                    int32_t r = (int32_t)((uint32_t)(met.met.p[m] >> 32) ^ 0x80000000u), b = r ^ (int32_t)((uint32_t)(r >> 31) >> 1);
                    float x;
                    memcpy(&x, &b, 4);
                    if (!(x <= (float)i * cell)) break;
                    deep += met.met.p[m] & 1 ? -1 : 1;
                }
                if (deep > 0) row[i] = -row[i];
            }
        }
    }
    mem_close(&own);
#undef SPOT_AT
}
Why grid_laid(Mem *mem, const Net *n, float cell, V3 lo, const size_t many[3], float band, unsigned threads, Grid *out) {
    const size_t MOST = (size_t)1 << 31;
    if (!many[0] || !many[1] || !many[2] || many[0] > MOST || many[1] > MOST / many[0] || many[2] > MOST / many[0] / many[1]) return "a grid of more places than there is room for";
    Mem own;
    mem_open(&own);
    Tri3s tris = {0};
    SIZED(&own, tris, n->tris.n);
    for (size_t f = 0; f < n->tris.n; f++) for (int k = 0; k < 3; k++) tris.p[f].p[k] = AT(n->p, n->tris.p[f].v[k]);
    Bvh tree = bvh_new(&own, tris, threads);
    Wide wide_ = bvh_wide(&own, &tree, threads);
    *out = (Grid){{many[0], many[1], many[2]}, lo, cell, {0}, {0}};
    SIZED(mem, out->d, many[0] * many[1] * many[2]);
    Laying w = {.tree = &tree, .wide = &wide_, .g = out, .band = band};
    size_t slabs_ = (many[2] + SLAB - 1) / SLAB, bad = 0, nx = many[0];
    SIZED(&own, w.bad, slabs_);
    close_of(&own, &tree, &w.leaves, &w.leaf);
    share(slabs_, 1, threads, slabs, &w);
    for (size_t s = 0; s < slabs_; s++) bad += w.bad.p[s].n;
    // A line no try got through whole takes its neighbour's sides.
    if (bad < UNTOLD) for (size_t s = 0; s < slabs_; s++) for (size_t b = 0; b < w.bad.p[s].n; b++) {
        size_t line = w.bad.p[s].line[b];
        for (size_t i = 0; i < nx; i++) {
            size_t to = line * nx + i, from = line % many[1] ? to - nx : to + nx;
            AT(out->d, to) = copysignf(fabsf(AT(out->d, to)), AT(out->d, from));
        }
    }
    mem_close(&own);
    return bad < UNTOLD ? NULL : "its inside cannot be told from its outside";
}

typedef struct { Grid *g; const Net *n; const Bvh *tree; const Floats *h; float band; } Pushing;
static void pushing(void *of, size_t from, size_t to) {
    Pushing *w = of;
    Grid *g = w->g;
    size_t nx = g->n[0], layer = layer_of(g);
    float cell = g->cell;
    for (size_t k = from; k < to; k++) {
        float *d = SPAN(g->d, k * layer, layer);
        for (size_t o = 0; o < layer; o++) {
            Near at;
            if (!(fabsf(d[o]) < w->band)) continue;
            V3 p = v3(g->lo.c[0] + (float)(o % nx) * cell, g->lo.c[1] + (float)(o / nx) * cell, g->lo.c[2] + (float)k * cell);
            if (!bvh_nearest(w->tree, p, fabsf(d[o]) * 1.01f + cell * 0.01f, &at)) continue;
            Tri v = AT(w->n->tris, at.tri);
            V3 s = net_shares(at.at, &AT(w->tree->tris, at.tri));
            float by = -0.f;
            for (int i = 0; i < 3; i++) by += AT(*w->h, v.v[i]) * s.c[i];
            d[o] -= by;
        }
    }
}
Why grid_pushed(Mem *mem, const Net *n, Floats h, float cell, unsigned threads, Grid *out) {
    float most_ = 0.f;
    for (size_t i = 0; i < h.n; i++) most_ = mostf(most_, fabsf(h.p[i]));
    Box3 b = net_box(n);
    V3 pad = v3(most_, most_, most_);
    cell = grid_cell_for(b.lo, b.hi, pad, cell);
    float band = most_ + cell * 3.f;
    Why bad = grid_of(mem, n, cell, pad, band, threads, out);
    if (bad) return bad;
    Mem own;
    mem_open(&own);
    Tri3s tris = {0};
    SIZED(&own, tris, n->tris.n);
    for (size_t f = 0; f < n->tris.n; f++) for (int k = 0; k < 3; k++) tris.p[f].p[k] = AT(n->p, n->tris.p[f].v[k]);
    Bvh tree = bvh_new(&own, tris, threads);
    Pushing w = {out, n, &tree, &h, band};
    share(out->n[2], 1, threads, pushing, &w);
    mem_close(&own);
    return NULL;
}

/// Takes a mark's bytes out, to be put back once written on: the last then stands in its place.
static Flags taken(Mem *mem, Grid *g, const char *name) {
    for (size_t i = 0; i < g->marks.n; i++) if (!strcmp(g->marks.p[i].name, name)) {
        Flags v = g->marks.p[i].v;
        g->marks.p[i] = g->marks.p[--g->marks.n];
        return v;
    }
    return flags(mem, g->d.n);
}

/// Where a place lies between eight: the first of them, and how far on.
static size_t between_(const Grid *g, V3 p, float f[3]) {
    size_t o = 0, step = 1;
    for (int k = 0; k < 3; k++) {
        float x = withinf((p.c[k] - g->lo.c[k]) / g->cell, 0.f, (float)g->n[k] - 1.001f);
        f[k] = x - floorf(x);
        o += place((double)x) * step;
        step *= g->n[k];
    }
    return o;
}
static float mixed3(const float v[8], const float f[3]) {
#define L(a, b, t) ((a) + ((b) - (a)) * (t))
    float r0 = L(v[0], v[1], f[0]), r1 = L(v[2], v[3], f[0]), r2 = L(v[4], v[5], f[0]), r3 = L(v[6], v[7], f[0]), p0 = L(r0, r1, f[1]), p1 = L(r2, r3, f[1]);
    return L(p0, p1, f[2]);
#undef L
}
float grid_value(const Grid *g, V3 p) {
    float f[3], v[8];
    size_t o = between_(g, p, f), nx = g->n[0], layer = layer_of(g);
    for (size_t i = 0; i < 8; i++) v[i] = AT(g->d, o + (i & 1) + (i >> 1 & 1) * nx + (i >> 2) * layer);
    return mixed3(v, f);
}

typedef struct { int64_t off; float w; } Tap;
LIST(Tap, Taps);
/// `out` holds `turns` layers: the one of number k lies at k % turns.
typedef struct { const Grid *g; Taps taps; size_t pad, turns; Floats out; } Blurring;
static void blurring(const Blurring *w, size_t from, size_t to) {
    const Grid *g = w->g;
    size_t nx = g->n[0], ny = g->n[1], nz = g->n[2], layer = nx * ny, pad = w->pad;
    Mem own;
    mem_open(&own);
    Floats tmp_ = {0}, wide_ = {0};
    SIZED(&own, tmp_, layer);
    SIZED(&own, wide_, nx + 2 * pad);
    float *restrict tmp = tmp_.p, *restrict row = wide_.p;
#define NEAR(at, n) (size_t)((int64_t)(at) + t->off < 0 ? 0 : (int64_t)(at) + t->off >= (int64_t)(n) ? (int64_t)(n) - 1 : (int64_t)(at) + t->off)
    for (size_t k = from; k < to; k++) {
        float *restrict out = SPAN(w->out, k % w->turns * layer, layer);
        memset(out, 0, layer * sizeof *out);
        memset(tmp, 0, layer * sizeof *tmp);
        // Up and down, whole layers at a time; then across each layer, and along each row.
        for (const Tap *t = w->taps.p; t < w->taps.p + w->taps.n; t++) {
            const float *a = SPAN(g->d, NEAR(k, nz) * layer, layer), by = t->w;
            for (size_t i = 0; i < layer; i++) out[i] += a[i] * by;
        }
        for (size_t j = 0; j < ny; j++) for (const Tap *t = w->taps.p; t < w->taps.p + w->taps.n; t++) {
            const float *a = out + NEAR(j, ny) * nx, by = t->w;
            float *restrict b = tmp + j * nx;
            for (size_t i = 0; i < nx; i++) b[i] += a[i] * by;
        }
        for (size_t j = 0; j < ny; j++) {
            const float *a = tmp + j * nx;
            float *restrict b = out + j * nx;
            for (size_t i = 0; i < pad; i++) { row[i] = a[0]; row[pad + nx + i] = a[nx - 1]; }
            memcpy(row + pad, a, nx * sizeof *a);
            memset(b, 0, nx * sizeof *b);
            for (const Tap *t = w->taps.p; t < w->taps.p + w->taps.n; t++) {
                const float *c = SPAN(wide_, (size_t)((int64_t)pad + t->off), nx), by = t->w;
                for (size_t i = 0; i < nx; i++) b[i] += c[i] * by;
            }
        }
    }
#undef NEAR
    mem_close(&own);
}
/// How the numbers are to be spread by a bell curve `s` metres wide.
static Blurring blur_of(Mem *own, const Grid *g, float s) {
    // Past four times the grid all but its middle falls on the edges, however wide it is. Its strides are whole numbers of 64 bits: for one of 5e17 m
    // their sum went round, and the rows were made shorter than what was written in them.
    s = leastf(s / g->cell, 4.f * mostf((float)g->n[0], mostf((float)g->n[1], (float)g->n[2])));
    // A wide bell is felt by strides: the numbers change slowly.
    int64_t step = whole((double)mostf(floorf(s / 2.5f), 1.f)), r = whole((double)ceilf(s * 2.6f / (float)step));
    Blurring w = {.g = g};
    float all = -0.f;
    for (int64_t i = -r; i <= r; i++) {
        float x = (float)i * (float)step / s, by = expf(-0.5f * (x * x));
        all += by;
        PUSH(own, w.taps, (Tap){i * step, by});
    }
    for (size_t i = 0; i < w.taps.n; i++) w.taps.p[i].w /= all;
    w.pad = (size_t)(r * step);
    return w;
}

typedef struct { const Blurring *blur; size_t from; } Blurs;
static void blurring_from(void *of, size_t from, size_t to) { const Blurs *w = of; blurring(w->blur, w->from + from, w->from + to); }
typedef struct { Grid *g; const Blurring *blur; size_t from; Flags edge; float r, uneven; uint32_t seed; } Wearing;
static void wearing(void *of, size_t from, size_t to) {
    Wearing *w = of;
    Grid *g = w->g;
    size_t nx = g->n[0], layer = layer_of(g);
    float cell = g->cell, r = w->r, far = 1.f / (r * 14.f), near = 1.f / (r * 3.6f);
    for (size_t k = w->from + from; k < w->from + to; k++) {
        float *d = SPAN(g->d, k * layer, layer);
        const float *soft = SPAN(w->blur->out, k % w->blur->turns * layer, layer);
        uint8_t *edge = SPAN(w->edge, k * layer, layer);
        for (size_t i = 0; i < layer; i++) {
            float by = soft[i] - d[i];
            // Only near the skin, and only where it stands out.
            if (by <= 0.f || d[i] > cell * 2.f || d[i] < -r * 1.6f - cell * 3.f) continue;
            V3 p = v3(g->lo.c[0] + (float)(i % nx) * cell, g->lo.c[1] + (float)(i / nx) * cell, g->lo.c[2] + (float)k * cell);
            float much = 1.f + w->uneven * (1.5f * smooth(mul(p, far), w->seed) + 1.1f * smooth(mul(p, near), w->seed ^ 0x51));
            by = by * withinf(much, 0.12f, 2.4f);
            d[i] += by;
            uint8_t e = u8_of(grid_smoothstep(0.02f, 0.24f, by / r) * 255.f);
            if (e > edge[i]) edge[i] = e;
        }
    }
}
void grid_worn(Mem *mem, Grid *g, float r, float uneven, uint32_t seed, unsigned threads) {
    Mem own;
    mem_open(&own);
    // What is spread takes as much room as the grid. A layer is worn as soon as no other is still to be spread from it, so only as many lie there at once
    // as the bell is wide, and some for each thread.
    const size_t high = g->n[2], some = 8 * (size_t)(threads ? threads : 1), layer = layer_of(g);
    Blurring blur = blur_of(&own, g, r * 0.52f);
    blur.turns = blur.pad + some < high ? blur.pad + some : high;
    SIZED(&own, blur.out, blur.turns * layer);
    Wearing w = {.g = g, .blur = &blur, .r = r, .uneven = uneven, .seed = seed};
    w.edge = taken(mem, g, "edge");
    for (size_t done = 0; w.from < high;) {
        const size_t to = high - done < some ? high : done + some;
        share(to - done, 2, threads, blurring_from, &(Blurs){&blur, done});
        done = to;
        const size_t worn = done == high ? high : done > blur.pad ? done - blur.pad : 0;
        if (worn > w.from) share(worn - w.from, 1, threads, wearing, &w);
        if (worn > w.from) w.from = worn;
    }
    PUSH(mem, g->marks, (GridMark){"edge", w.edge});
    mem_close(&own);
}

// ---- pieces broken off
static float bite_flat(const Bite *b, V3 p) {
    V3 q = sub(p, b->at);
    float h = dot(q, b->n);
    if (b->wide[0] <= 0.f) return h;
    float u = dot(q, b->along), v = len(sub(sub(q, mul(b->n, h)), mul(b->along, u))), off = hypotf(u / b->wide[0], v / b->wide[1]);
    return h + b->deep - 1.5f * b->deep * powf(mostf(off - 0.45f, 0.f), 1.6f);
}
static float fibre(V3 q, V3 across, float size, uint32_t seed) {
    V3 lean, w = mul(q, 0.3f / size);
    for (uint32_t k = 0; k < 3; k++) lean.c[k] = 0.25f * smooth(w, seed + 20 + k);
    uint32_t own;
    float a = cell_near(add(mul(across, 1.f / size), lean), seed, &own), u = noise_unit(own);
    return u * u * mostf(1.f - 1.35f * a, 0.f);
}
static float scoop(V3 q, float size, uint32_t seed) { float a = cell_near(mul(q, 1.f / size), seed, NULL); return 0.42f - a * a; }
static float bite_bumps(const Bite *b, V3 p) {
    V3 q = sub(p, b->at);
    if (b->splinter > 0.f) {
        // Fibres part at different lengths: thick ones, thin ones on them, each to a point.
        V3 across = sub(q, mul(b->n, dot(q, b->n)));
        float bend = smooth(mul(across, 0.22f / b->splinter), b->seed + 9);
        return b->rough * (0.55f * bend + 0.25f - 1.7f * fibre(q, across, b->splinter, b->seed) - 0.75f * fibre(q, across, b->splinter * 0.42f, b->seed + 1) - 0.3f * fibre(q, across, b->splinter * 0.2f, b->seed + 2));
    }
    // Scoops side by side, their ridges sharp: how stone and clay come apart.
    float size = b->rough * 6.5f, bend = smooth(mul(q, 0.32f / size), b->seed + 5);
    return b->rough * (1.1f * bend + 0.95f * scoop(q, size, b->seed) + 0.38f * scoop(q, size * 0.37f, b->seed + 1) + 0.16f * smooth(mul(q, 7.f / size), b->seed + 2));
}
/// Which of the `n` places in a row from `x0` on, `cell` apart, a bite may change: those where no less than what `bite_flat` says, a hair over, reaches what is
/// there. Without its powers, for they are above their tangents.
HOT void grid_near_body(const Bite *b, V3 first, float x0, size_t i0, float cell, const float *d, size_t n, float least_, float bumps, uint8_t *out) {
    const float y = first.c[1] - b->at.c[1], z = first.c[2] - b->at.c[2];
    size_t i = 0;
    for (; i + LANES <= n; i += LANES) {
        F8 step = {0.f}, had;
        for (int l = 0; l < LANES; l++) step[l] = (float)(i0 + i + (size_t)l);
        memcpy(&had, d + i, sizeof had);
        const F8 x = x0 + step * cell - b->at.c[0], h = x * b->n.c[0] + y * b->n.c[1] + z * b->n.c[2], high = ABS8(h);
        F8 top = h + high * 1e-4f;
        if (b->wide[0] > 0.f) {
            const F8 u = x * b->along.c[0] + y * b->along.c[1] + z * b->along.c[2], far = u / b->wide[0];
            const F8 p = x - b->n.c[0] * h - b->along.c[0] * u, q = y - b->n.c[1] * h - b->along.c[1] * u, r = z - b->n.c[2] * h - b->along.c[2] * u;
            const F8 off2 = far * far + (p * p + q * q + r * r) / (b->wide[1] * b->wide[1]);
            F8 off = {0.f};
            for (int l = 0; l < LANES; l++) off[l] = sqrtf(off2[l]);
            off = off * 0.999f - 0.45f;
            const F8 power = MOST8(MOST8(1.6f * off - 0.6f, 0.5f * off - 0.06f), ALL8(0.f));
            top = h + b->deep - 1.5f * b->deep * power * 0.999f + (high + b->deep) * 1e-4f;
        }
        const U8 no = (U8)(had > cell * 2.f) | (U8)(top < MOST8(ALL8(least_), had - bumps));
        for (int l = 0; l < LANES; l++) out[i + (size_t)l] = !no[l];
    }
    for (; i < n; i++) out[i] = 1;
}
TWICE(grid_near, (const Bite *b, V3 first, float x0, size_t i0, float cell, const float *d, size_t n, float least_, float bumps, uint8_t *out), (b, first, x0, i0, cell, d, n, least_, bumps, out))
/// Nor less than `bite_bumps`: its noises go a hair beyond 1, and what is taken from them never below nothing.
static float bite_bumps_most(const Bite *b) { return b->rough * (b->splinter > 0.f ? 0.85f : 1.2f + 0.42f * (0.95f + 0.38f) + 0.2f); }
typedef struct { Grid *g; Flags mark; const Bites *bites; } Biting;
static void biting(void *of, size_t from, size_t to) {
    Biting *w = of;
    Grid *g = w->g;
    size_t nx = g->n[0], layer = layer_of(g);
    float cell = g->cell;
    Mem own;
    mem_open(&own);
    Flags near = flags(&own, nx);
    for (size_t k = from; k < to; k++) {
        float *d = SPAN(g->d, k * layer, layer), z = g->lo.c[2] + (float)k * cell;
        uint8_t *broken = SPAN(w->mark, k * layer, layer);
        for (size_t c = 0; c < w->bites->n; c++) {
            const Bite *b = &w->bites->p[c];
            float h = z - b->at.c[2];
            if (fabsf(h) > b->far) continue;
            const float wide_ = sqrtf(b->far * b->far - h * h) / cell, least_ = -b->rough * 2.6f - cell * 4.f, bumps = bite_bumps_most(b);
            size_t a[2], e[2];
            for (int i = 0; i < 2; i++) {
                float mid = (b->at.c[i] - g->lo.c[i]) / cell;
                a[i] = place((double)mostf(ceilf(mid - wide_), 0.f));
                e[i] = place((double)withinf(floorf(mid + wide_) + 1.f, 0.f, (float)g->n[i]));
            }
            if (a[0] >= e[0]) continue;
            for (size_t j = a[1]; j < e[1]; j++) {
              const size_t row = j * nx, wide = e[0] - a[0];
              grid_near(b, v3(0.f, g->lo.c[1] + (float)j * cell, z), g->lo.c[0], a[0], cell, SPAN(g->d, k * layer + row + a[0], wide), wide, least_, bumps, SPAN(near, 0, wide));
              for (size_t i = a[0]; i < e[0]; i++) {
                size_t o = row + i;
                // Most of what lies near is not reached at all.
                if (!near.p[i - a[0]] || d[o] > cell * 2.f) continue;
                V3 p = v3(g->lo.c[0] + (float)i * cell, g->lo.c[1] + (float)j * cell, z);
                // Rough only near where it breaks: the rest is known without.
                float cut = bite_flat(b, p);
                if (cut < mostf(least_, d[o] - bumps)) continue;
                cut = cut + bite_bumps(b, p);
                if (cut > d[o]) {
                    uint8_t m = u8_of(grid_smoothstep(0.f, cell * 1.2f, cut - d[o]) * 255.f);
                    if (m > broken[o]) broken[o] = m;
                    d[o] = cut;
                }
              }
            }
        }
    }
    mem_close(&own);
}
void grid_broken(Mem *mem, Grid *g, Bites bites, unsigned threads) {
    Biting w = {g, taken(mem, g, "broken"), &bites};
    share(g->n[2], 1, threads, biting, &w);
    PUSH(mem, g->marks, (GridMark){"broken", w.mark});
}

// ---- what runs over it
/// The lower envelope of parabolas, exact. `v` and `z`: room, `z` one longer.
static void envelope(const float *f, float *out, size_t n, size_t *v, float *z) {
    size_t k = 0;
    v[0] = 0;
    z[0] = -3.40282347e+38f;
    z[1] = 3.40282347e+38f;
#define MEET(q, p) (float)(((double)f[q] + (double)((q) * (q)) - (double)f[p] - (double)((p) * (p))) / (2. * ((double)(q) - (double)(p))))
    for (size_t q = 1; q < n; q++) {
        float s = MEET(q, v[k]);
        while (s <= z[k] && k > 0) { k--; s = MEET(q, v[k]); }
        k++;
        v[k] = q;
        z[k] = s;
        z[k + 1] = 3.40282347e+38f;
    }
#undef MEET
    k = 0;
    for (size_t q = 0; q < n; q++) {
        while (z[k + 1] < (float)q) k++;
        float x = (float)q - (float)v[k];
        out[q] = x * x + f[v[k]];
    }
}
/// Metres from the body at height `z`, over the ground.
static Floats off_ground(Mem *mem, const Grid *g, float z) {
    size_t nx = g->n[0], ny = g->n[1], n = nx > ny ? nx : ny;
    Mem own;
    mem_open(&own);
    Floats f = {0}, col = {0}, got = {0}, room = {0};
    LIST(size_t, Tops);
    Tops top = {0};
    SIZED(mem, f, nx * ny);
    SIZED(&own, col, n);
    SIZED(&own, got, n);
    SIZED(&own, room, n + 1);
    SIZED(&own, top, n);
    for (size_t o = 0; o < nx * ny; o++) f.p[o] = grid_value(g, v3(g->lo.c[0] + (float)(o % nx) * g->cell, g->lo.c[1] + (float)(o / nx) * g->cell, z)) < 0.f ? 0.f : 1e12f;
    for (size_t j = 0; j < ny; j++) {
        envelope(f.p + j * nx, got.p, nx, top.p, room.p);
        memcpy(f.p + j * nx, got.p, nx * sizeof *f.p);
    }
    for (size_t i = 0; i < nx; i++) {
        for (size_t j = 0; j < ny; j++) col.p[j] = f.p[j * nx + i];
        envelope(col.p, got.p, ny, top.p, room.p);
        for (size_t j = 0; j < ny; j++) f.p[j * nx + i] = got.p[j];
    }
    for (size_t o = 0; o < nx * ny; o++) f.p[o] = leastf(sqrtf(f.p[o]), 1e4f) * g->cell;
    mem_close(&own);
    return f;
}
typedef struct { Grid *g; Flags mark; const Runs *runs; Box3s box; const Pool *pool; Floats off; } Running;
typedef struct { Drop a, b; float q[4]; } Stretch;
LIST(Stretch, Stretches);
static void put_on(float *d, uint8_t *mark, float v, float k, float cell) {
    if (!(v < *d + k)) return;
    uint8_t m = u8_of(grid_smoothstep(-cell, cell, *d - v) * 255.f);
    if (m > *mark) *mark = m;
    *d = grid_melt(*d, v, k);
}
static void running(void *of, size_t from, size_t to) {
    Running *w = of;
    Grid *g = w->g;
    size_t nx = g->n[0], layer = layer_of(g);
    float cell = g->cell;
    V3 lo = g->lo;
    Mem own;
    mem_open(&own);
    Stretches some = {0};
    for (size_t k = from; k < to; k++) {
        float *d = SPAN(g->d, k * layer, layer), z = lo.c[2] + (float)k * cell;
        uint8_t *mark = SPAN(w->mark, k * layer, layer);
        for (size_t c = 0; c < w->runs->n; c++) {
            const Drops *r = &w->runs->p[c];
            Box3 box = AT(w->box, c);
            if (z < box.lo.c[2] || z > box.hi.c[2]) continue;
            // Each stretch with how thick it is before and after, so that it swells without a ring.
            some.n = 0;
            for (size_t i = 1; i < r->n; i++) {
                Drop a = r->p[i - 1], b = r->p[i];
                float by = mostf(a.r, b.r) * 1.6f + cell;
                if (z > leastf(a.at.c[2], b.at.c[2]) - by && z < mostf(a.at.c[2], b.at.c[2]) + by) PUSH(&own, some, (Stretch){a, b, {r->p[i > 2 ? i - 2 : 0].r, a.r, b.r, r->p[i + 1 < r->n ? i + 1 : r->n - 1].r}});
            }
            if (!some.n) continue;
            size_t a[2], e[2];
            for (int i = 0; i < 2; i++) {
                a[i] = place((double)mostf((box.lo.c[i] - lo.c[i]) / cell, 0.f));
                e[i] = place((double)ceilf((box.hi.c[i] - lo.c[i]) / cell)) + 1;
                if (e[i] > g->n[i]) e[i] = g->n[i];
            }
            for (size_t j = a[1]; j < e[1]; j++) for (size_t i = a[0]; i < e[0]; i++) {
                V3 p = v3(lo.c[0] + (float)i * cell, lo.c[1] + (float)j * cell, z);
                float near = 3.40282347e+38f, thick = 0.f;
                for (size_t s = 0; s < some.n; s++) {
                    const Stretch *x = &some.p[s];
                    const float *q = x->q;
                    V3 u = sub(x->b.at, x->a.at), v = sub(p, x->a.at);
                    float t = withinf(dot(v, u) / mostf(dot(u, u), 1e-12f), 0.f, 1.f), far = len(sub(v, mul(u, t)));
                    if (!(far < near)) continue;
                    near = far;
                    thick = q[1] + 0.5f * t * (q[2] - q[0] + t * (2.f * q[0] - 5.f * q[1] + 4.f * q[2] - q[3] + t * (3.f * (q[1] - q[2]) + q[3] - q[0])));
                }
                put_on(d + j * nx + i, mark + j * nx + i, near - thick, r->p[0].r * 0.45f, cell);
            }
        }
        const Pool *pool = w->pool;
        if (!pool) continue;
        float up = z - pool->z;
        if (up < -2.f * cell || up > pool->high * 3.f) continue;
        for (size_t o = 0; o < layer; o++) {
            V2 p = {{lo.c[0] + (float)(o % nx) * cell, lo.c[1] + (float)(o / nx) * cell}};
            float more = -0.f, off = AT(w->off, o);
            for (size_t i = 0; i < pool->falls.n; i++) {
                Land l = pool->falls.p[i];
                float x = p.c[0] - l.at.c[0], y = p.c[1] - l.at.c[1];
                more += l.r * expf(-(x * x + y * y) / (l.r * l.r * 6.f));
            }
            V3 q = v3(p.c[0] / pool->wide * 0.9f, p.c[1] / pool->wide * 0.9f, 0.37f);
            float wide_ = pool->wide * mostf(0.75f + 0.6f * smooth(q, pool->seed) + 0.07f * smooth(mul(q, 2.7f), pool->seed + 1), 0.25f) + leastf(more, pool->wide * 0.7f);
            // A drop's edge: steep where it ends, nearly flat within.
            float t = off / wide_, high = pool->high * (1.f + 0.35f * smooth(mul(q, 1.9f), pool->seed + 2));
            float v = t < 1.f ? up - high * mostf(sqrtf(1.f - cube(mostf(t, 0.f))), 0.02f) : hypotf(mostf(up, 0.f), off - wide_);
            put_on(d + o, mark + o, mostf(v, (off - wide_) * 0.8f), pool->high * 0.8f, cell);
            // It lies on the ground, and never in it.
            d[o] = mostf(d[o], -up);
        }
    }
    mem_close(&own);
}
void grid_run_over(Mem *mem, Grid *g, Runs runs, const Pool *pool, unsigned threads) {
    Mem own;
    mem_open(&own);
    Running w = {.g = g, .mark = taken(mem, g, "run"), .runs = &runs, .pool = pool};
    for (size_t c = 0; c < runs.n; c++) {
        Box3 b = {{{3.40282347e+38f, 3.40282347e+38f, 3.40282347e+38f}}, {{-3.40282347e+38f, -3.40282347e+38f, -3.40282347e+38f}}};
        for (size_t i = 0; i < runs.p[c].n; i++) for (int k = 0; k < 3; k++) {
            Drop d = runs.p[c].p[i];
            b.lo.c[k] = leastf(b.lo.c[k], d.at.c[k] - d.r * 1.6f - g->cell);
            b.hi.c[k] = mostf(b.hi.c[k], d.at.c[k] + d.r * 1.6f + g->cell);
        }
        PUSH(&own, w.box, b);
    }
    // How far each place of the ground is from what stands on it.
    if (pool) w.off = off_ground(&own, g, pool->z + g->cell * 1.5f);
    share(g->n[2], 1, threads, running, &w);
    PUSH(mem, g->marks, (GridMark){"run", w.mark});
    mem_close(&own);
}

// ---- its skin
typedef struct { Grid *g; Longs gone; pthread_mutex_t lock; Mem *mem; } Tidying;
static void corners8(size_t o, size_t nx, size_t layer, size_t c[8]) { for (size_t i = 0; i < 8; i++) c[i] = o + (i & 1) + (i >> 1 & 1) * nx + (i >> 2) * layer; }
static size_t shallow(const float *d, size_t a, size_t b) { return d[a] > d[b] || (d[a] == d[b] && a > b) ? a : b; }
static void tidying(void *of, size_t from, size_t to) {
    Tidying *w = of;
    const Grid *g = w->g;
    size_t nx = g->n[0], ny = g->n[1], layer = nx * ny;
    const float *d = SPAN(g->d, 0, layer * g->n[2]);
    Mem own;
    mem_open(&own);
    Longs gone = {0};
    for (size_t k = from + 1; k < to + 1; k++) for (size_t j = 1; j + 2 < ny; j++) for (size_t i = 1; i + 2 < nx; i++) {
        size_t o = (k * ny + j) * nx + i, c[8];
        const float *e = d + o;
        unsigned in = (unsigned)(e[0] < 0.f) | (unsigned)(e[1] < 0.f) << 1 | (unsigned)(e[nx] < 0.f) << 2 | (unsigned)(e[nx + 1] < 0.f) << 3
            | (unsigned)(e[layer] < 0.f) << 4 | (unsigned)(e[layer + 1] < 0.f) << 5 | (unsigned)(e[layer + nx] < 0.f) << 6 | (unsigned)(e[layer + nx + 1] < 0.f) << 7;
        if (in == 0 || in == 255) continue;
        corners8(o, nx, layer, c);
        // Two of a square's corners across from each other.
        static const int SQUARE[3][2] = {{1, 2}, {1, 4}, {2, 4}};
        for (int s = 0; s < 3; s++) {
            int u = SQUARE[s][0], v = SQUARE[s][1];
            unsigned a = in & 1, b = in >> u & 1, x = in >> v & 1, f = in >> (u + v) & 1;
            if (a == f && b == x && a != b) PUSH(&own, gone, a ? shallow(d, c[0], c[u + v]) : shallow(d, c[u], c[v]));
        }
        // Two of a cube's.
        for (int a = 0; a < 4; a++) {
            unsigned pair = 1u << a | 1u << (7 - a);
            if (in == pair) PUSH(&own, gone, shallow(d, c[a], c[7 - a]));
            else if (in == (~pair & 255u)) {
                // A tunnel between two corners: one beside the first opens it.
                size_t x = c[a ^ 1];
                for (int b = 1; b < 8; b *= 2) x = shallow(d, x, c[a ^ b]);
                PUSH(&own, gone, x);
            }
        }
    }
    pthread_mutex_lock(&w->lock);
    for (size_t i = 0; i < gone.n; i++) PUSH(w->mem, w->gone, gone.p[i]);
    pthread_mutex_unlock(&w->lock);
    mem_close(&own);
}
/// Fills away the places where the skin would touch itself at an edge or a point, so that it is one sheet.
static void tidied(Grid *g, unsigned threads) {
    if (g->n[2] < 4) return;
    Mem own;
    mem_open(&own);
    Tidying w = {.g = g, .mem = &own};
    if (pthread_mutex_init(&w.lock, NULL)) give_up("no lock to be had");
    for (int t = 0; t < 24; t++) {
        w.gone.n = 0;
        share(g->n[2] - 3, 4, threads, tidying, &w);
        if (!w.gone.n) break;
        for (size_t i = 0; i < w.gone.n; i++) AT(g->d, w.gone.p[i]) = g->cell * 0.02f;
    }
    pthread_mutex_destroy(&w.lock);
    mem_close(&own);
}

/// Where planes through these places meet, pulled to their middle and kept in the cell.
typedef struct { V3 p, n; } Cross;
static V3 corner_of(const Cross *met, size_t n, V3 mid) {
    float pull = 0.06f * (float)n, xx = pull, yy = pull, zz = pull, xy = 0.f, xz = 0.f, yz = 0.f, b[3] = {0.f, 0.f, 0.f};
    for (size_t i = 0; i < n; i++) {
        V3 m = met[i].n;
        float e = dot(m, sub(met[i].p, mid));
        xx += m.c[0] * m.c[0]; yy += m.c[1] * m.c[1]; zz += m.c[2] * m.c[2];
        xy += m.c[0] * m.c[1]; xz += m.c[0] * m.c[2]; yz += m.c[1] * m.c[2];
        for (int k = 0; k < 3; k++) b[k] += m.c[k] * e;
    }
    float c0 = yy * zz - yz * yz, c1 = xz * yz - xy * zz, c2 = xy * yz - xz * yy, det = xx * c0 + xy * c1 + xz * c2;
    if (fabsf(det) < 1e-9f) return mid;
    V3 x = v3(c0 * b[0] + c1 * b[1] + c2 * b[2], c1 * b[0] + (xx * zz - xz * xz) * b[1] + (xy * xz - xx * yz) * b[2], c2 * b[0] + (xy * xz - xx * yz) * b[1] + (xx * yy - xy * xy) * b[2]);
    for (int k = 0; k < 3; k++) x.c[k] = withinf(mid.c[k] + x.c[k] / det, 1e-3f, 0.999f);
    return x;
}
typedef struct { Ids cell; V3s p; } Layered;        // the points of one layer of cells, by cell
LIST(Layered, Layereds);
LIST(Tris, Trises);
typedef struct { const Grid *g; Mem *mem; Layereds at; Ids first; const Net *n; Trises tris; const Flags *mark; Floats out; } Skinning;
static void skinning(void *of, size_t from, size_t to) {
    Skinning *w = of;
    const Grid *g = w->g;
    size_t nx = g->n[0], ny = g->n[1], layer = nx * ny;
    const float *d = SPAN(g->d, 0, layer * g->n[2]);
    for (size_t l = from; l < to; l++) {
        size_t k = l + 1;
        Layered out = {0};
        for (size_t j = 1; j + 2 < ny; j++) for (size_t i = 1; i + 2 < nx; i++) {
            size_t o = (k * ny + j) * nx + i, c[8], n = 0;
            const float *e = d + o;
            int in = (e[0] < 0.f) + (e[1] < 0.f) + (e[nx] < 0.f) + (e[nx + 1] < 0.f) + (e[layer] < 0.f) + (e[layer + 1] < 0.f) + (e[layer + nx] < 0.f) + (e[layer + nx + 1] < 0.f);
            if (in == 0 || in == 8) continue;
            corners8(o, nx, layer, c);
            static const int EDGE[12][3] = {{0, 1, 0}, {2, 3, 0}, {4, 5, 0}, {6, 7, 0}, {0, 2, 1}, {1, 3, 1}, {4, 6, 1}, {5, 7, 1}, {0, 4, 2}, {1, 5, 2}, {2, 6, 2}, {3, 7, 2}};
            Cross met[12];
            V3 mid = v3(0.f, 0.f, 0.f);
            for (int s = 0; s < 12; s++) {
                int a = EDGE[s][0];
                size_t u = c[a], v = c[EDGE[s][1]];
                float x = d[u], y = d[v];
                if ((x < 0.f) == (y < 0.f)) continue;
                float t = x / (x - y);
                V3 p = v3((float)(a & 1), (float)(a >> 1 & 1), (float)(a >> 2)), m;
                p.c[EDGE[s][2]] += t;
                const size_t step[3] = {1, nx, layer};
                for (int q = 0; q < 3; q++) { float gu = d[u + step[q]] - d[u - step[q]], gv = d[v + step[q]] - d[v - step[q]]; m.c[q] = gu + (gv - gu) * t; }
                met[n++] = (Cross){p, unit(m)};
                mid = add(mid, p);
            }
            V3 p = corner_of(met, n, mul(mid, 1.f / (float)n));
            PUSH(w->mem, out.cell, (uint32_t)(j * nx + i));
            PUSH(w->mem, out.p, v3(g->lo.c[0] + ((float)i + p.c[0]) * g->cell, g->lo.c[1] + ((float)j + p.c[1]) * g->cell, g->lo.c[2] + ((float)k + p.c[2]) * g->cell));
        }
        AT(w->at, l) = out;
    }
}
static void laid_out(const Skinning *w, size_t k, Ids *to) {
    FILL(*to, UINT32_MAX);
    if (k < 1 || k > w->at.n) return;
    const Ids *c = &w->at.p[k - 1].cell;
    for (size_t i = 0; i < c->n; i++) AT(*to, c->p[i]) = AT(w->first, k - 1) + (uint32_t)i;
}
static void squares(void *of, size_t from, size_t to) {
    Skinning *w = of;
    const Grid *g = w->g;
    size_t nx = g->n[0], layer = layer_of(g);
    const float *d = SPAN(g->d, 0, layer * g->n[2]);
    Mem own;
    mem_open(&own);
    Ids under = {0}, here = {0};
    SIZED(&own, under, layer);
    SIZED(&own, here, layer);
    Tris out = {0};
    laid_out(w, from, &under);
    for (size_t k = from + 1; k < to + 1; k++) {
        laid_out(w, k, &here);
        const Ids *cells = &AT(w->at, k - 1).cell;
        for (size_t s = 0; s < cells->n; s++) {
            // The three lines that start at this cell's first corner.
            size_t i = cells->p[s], o = k * layer + i;
            const uint32_t *u = under.p, *h = here.p;
            bool a = d[o] < 0.f;
            const size_t step[3] = {1, nx, layer};
            const uint32_t q3[3][4] = {{u[i - nx], u[i], h[i], h[i - nx]}, {u[i - 1], h[i - 1], h[i], u[i]}, {h[i - nx - 1], h[i - nx], h[i], h[i - 1]}};
            for (int t = 0; t < 3; t++) {
                const uint32_t *q = q3[t];
                if (a == (d[o + step[t]] < 0.f) || q[0] == UINT32_MAX || q[1] == UINT32_MAX || q[2] == UINT32_MAX || q[3] == UINT32_MAX) continue;
                uint32_t v[4] = {q[0], a ? q[1] : q[3], q[2], a ? q[3] : q[1]};
                V3 p[4];
                for (int e = 0; e < 4; e++) p[e] = AT(w->n->p, v[e]);
                bool short_ = len(sub(p[0], p[2])) <= len(sub(p[1], p[3]));
                PUSH(w->mem, out, short_ ? (Tri){{v[0], v[1], v[2]}} : (Tri){{v[0], v[1], v[3]}});
                PUSH(w->mem, out, short_ ? (Tri){{v[0], v[2], v[3]}} : (Tri){{v[1], v[2], v[3]}});
            }
        }
        Ids x = under; under = here; here = x;
    }
    AT(w->tris, from / SLAB) = out;
    mem_close(&own);
}
static void marking(void *of, size_t from, size_t to) {
    Skinning *w = of;
    const Grid *g = w->g;
    size_t nx = g->n[0], layer = layer_of(g);
    for (size_t p = from; p < to; p++) {
        float f[3], v[8];
        size_t o = between_(g, AT(w->n->p, p), f), c[8];
        corners8(o, nx, layer, c);
        for (int i = 0; i < 8; i++) v[i] = (float)AT(*w->mark, c[i]) / 255.f;
        AT(w->out, p) = mixed3(v, f);
    }
}
Net grid_net(Mem *mem, Grid *g, bool whole_, unsigned threads) {
    Net n = {0};
    if (g->n[2] > 3) {
        tidied(g, threads);
        Mem own;
        mem_open(&own);
        Skinning w = {.g = g, .mem = &own, .n = &n};
        size_t layers = g->n[2] - 3, points = 0, faces = 0;
        SIZED(&own, w.at, layers);
        share(layers, 2, threads, skinning, &w);
        PUSH(&own, w.first, 0);
        for (size_t l = 0; l < layers; l++) { points += w.at.p[l].p.n; if (points >= UINT32_MAX) give_up("more points than a net can hold"); PUSH(&own, w.first, (uint32_t)points); }
        SIZED(mem, n.p, points);
        for (size_t l = 0; l < layers; l++) copy(n.p.p + w.first.p[l], w.at.p[l].p.p, w.at.p[l].p.n * sizeof *n.p.p);
        // A square over every line between two neighbours that the skin crosses.
        SIZED(&own, w.tris, (layers + SLAB - 1) / SLAB);
        share(layers, SLAB, threads, squares, &w);
        for (size_t l = 0; l < w.tris.n; l++) faces += w.tris.p[l].n;
        SIZED(mem, n.tris, faces);
        for (size_t l = 0, at = 0; l < w.tris.n; at += w.tris.p[l++].n) copy(n.tris.p + at, w.tris.p[l].p, w.tris.p[l].n * sizeof *n.tris.p);
        for (size_t m = 0; m < g->marks.n; m++) {
            w.out = (Floats){0};
            w.mark = &g->marks.p[m].v;
            SIZED(mem, w.out, points);
            share(points, 1024, threads, marking, &w);
            PUSH(mem, n.marks, (NetMark){g->marks.p[m].name, w.out});
        }
        mem_close(&own);
    }
    size_t least_ = n.tris.n / 25;
    net_drop_crumbs(mem, &n, whole_ && least_ > 160 ? least_ : 160);
    return n;
}
