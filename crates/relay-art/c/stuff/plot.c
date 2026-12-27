#include "stuff/plot.h"
#include "tex/eight.h"

#define N ((size_t)PLOT)

float *plot_plane(Mem *m) { size_t cap = 0; return mem_grow(m, NULL, &cap, PLOT_ALL, sizeof(float)); }

Plot plot_new(Mem *m, float along, float across, uint32_t seed) {
    Plot p = {.mem = m, .along = along, .across = across, .seed = seed};
    p.h = plot_plane(m);
    p.tone = plot_plane(m);
    p.rough = plot_plane(m);
    return p;
}

static float rnd(size_t i, int32_t k, uint32_t salt) { return noise_unit(noise_hash((int32_t)i, k, 77, salt)); }
static float parts(double x) { return (float)(x - trunc(x)); }
/// How many of a size go into the tile, a whole number each way.
static Wrap count(const Plot *p, float along, float across) {
    int32_t x = to_i32(roundf(p->along / along)), y = to_i32(roundf(p->across / across));
    return (Wrap){{x < 1 ? 1 : x, y < 1 ? 1 : y, 0}};
}
static float lies(size_t at, int32_t n) { return ((float)at + 0.5f) / 512.f * (float)n; }

float *plot_cloud(const Plot *p, float along, float across, uint32_t octaves, float gain, float warp, uint32_t salt) {
    Wrap n = count(p, along, across);
    float *out = plot_plane(p->mem);
    Rich r = {octaves, gain, warp, p->seed * 131u + salt, (float)(n.n[0] > n.n[1] ? n.n[0] : n.n[1]) / 512.f};
    V3 at[PLOT];
    for (size_t y = 0; y < N; y++) {
        for (size_t x = 0; x < N; x++) at[x] = v3(lies(x, n.n[0]), lies(y, n.n[1]), 0.37f);
        noise_rich((V3s){at, N, N}, r, n, (Floats){out + y * N, N, N});
    }
    return out;
}

/// One row of cells. The nine neighbours' middles are the same for a run of pixels, so they are looked up once for each.
HOT void plot_cell_row_body(size_t y, Wrap n, const float *a, const float *b, float by, uint32_t seed, PlotCell *out) {
    int32_t had[2] = {INT32_MIN, INT32_MIN};
    float mx[9] = {0}, my[9] = {0};
    uint32_t key[9] = {0};
    for (size_t x = 0; x < N; x++) {
        float px = lies(x, n.n[0]), py = lies(y, n.n[1]);
        if (a) { px += a[x] * by; py += b[x] * by; }
        int32_t xi = to_i32(floorf(px)), yi = to_i32(floorf(py));
        if (xi != had[0] || yi != had[1]) {
            had[0] = xi;
            had[1] = yi;
            for (int32_t k = 0; k < 9; k++) {
                int32_t cx = plus(xi, k % 3 - 1), cy = plus(yi, k / 3 - 1);
                uint32_t h = noise_hash(rest(cx, n.n[0]), rest(cy, n.n[1]), 5, seed);
                key[k] = h;
                mx[k] = (float)cx + 0.08f + 0.84f * ((float)(h & 4095) / 4095.f);
                my[k] = (float)cy + 0.08f + 0.84f * ((float)(h >> 12 & 4095) / 4095.f);
            }
        }
        float one = 9.f, two = 9.f;
        uint32_t own = 0;
        for (int k = 0; k < 9; k++) {
            float ex = mx[k] - px, ey = my[k] - py, d = ex * ex + ey * ey;
            if (d < one) { two = one; one = d; own = key[k]; } else if (d < two) two = d;
        }
        out[x][0] = sqrtf(one);
        out[x][1] = sqrtf(two) - sqrtf(one);
        out[x][2] = noise_unit(noise_hash((int32_t)own, 3, 9, seed));
    }
}
TWICE(plot_cell_row, (size_t y, Wrap n, const float *a, const float *b, float by, uint32_t seed, PlotCell *out), (y, n, a, b, by, seed, out))

PlotCell *plot_cells(const Plot *p, float along, float across, const float *a, const float *b, float by, uint32_t salt) {
    Wrap n = count(p, along, across);
    size_t cap = 0;
    PlotCell *out = mem_grow(p->mem, NULL, &cap, PLOT_ALL, sizeof(PlotCell));
    for (size_t y = 0; y < N; y++) plot_cell_row(y, n, a ? a + y * N : NULL, b ? b + y * N : NULL, by, p->seed * 977u + salt, out + y * N);
    return out;
}

float *plot_strokes(const Plot *p, Strokes s, const float *likely) {
    float *out = plot_plane(p->mem);
    float px[2] = {p->along / 512.f, p->across / 512.f};
    uint32_t salt = p->seed * 613u + s.salt;
    for (size_t i = 0; i < s.n; i++) {
        // Even over the tile without a grid: steps of the plastic number, each a little off.
        float ax = parts((double)i * 0.754877666246693 + (double)rnd(i, 1, salt) * 0.06), ay = parts((double)i * 0.569840290998053 + (double)rnd(i, 2, salt) * 0.06);
        if (likely && likely[place((double)(ay * 512.f)) % N * N + place((double)(ax * 512.f)) % N] < rnd(i, 3, salt)) continue;
        float a = rnd(i, 4, salt), b = rnd(i, 5, salt);
        float half = 0.5f * (s.from + (s.to - s.from) * a * a), thin = 0.5f * (s.thin + (s.thick - s.thin) * b * b);
        float wx = 1.f, wy = 0.f;
        if (s.lean >= 9.f) {
            // Any way: a place in a square, the corners left out.
            for (int32_t k = 0; k < 8; k++) {
                float x = rnd(i, 20 + 2 * k, salt) * 2.f - 1.f, y = rnd(i, 21 + 2 * k, salt) * 2.f - 1.f, l = x * x + y * y;
                if (l >= 0.01f && l < 1.f) { wx = x; wy = y; break; }
            }
        } else wy = (rnd(i, 6, salt) * 2.f - 1.f) * s.lean;
        float l = sqrtf(wx * wx + wy * wy);
        wx /= l;
        wy /= l;
        float bend = (rnd(i, 7, salt) * 2.f - 1.f) * s.bend * 2.f / at_least(half, 1e-9f), bold = 0.35f + 0.65f * rnd(i, 8, salt);
        // One thinner than a pixel is as wide as one, and so much the fainter.
        float over = fmost(fabsf(px[0] * wy), fabsf(px[1] * wx)) * 0.75f, w = fmost(thin, over);
        bold = bold * at_most(thin / over, 1.f);
        float sway = fabsf(bend) * half * half;
        float far[2] = {half * fabsf(wx) + (w + sway) * fabsf(wy) + w, half * fabsf(wy) + (w + sway) * fabsf(wx) + w};
        int32_t rx = to_i32(ceilf(far[0] / px[0])) + 1, ry = to_i32(ceilf(far[1] / px[1])) + 1;
        float cx = ax * 512.f, cy = ay * 512.f;
        for (int32_t y = -ry; y <= ry; y++) {
            int32_t qy = to_i32(cy) + y;
            float *row = out + (size_t)rest(qy, PLOT) * N, dy = ((float)qy + 0.5f - cy) * px[1];
            for (int32_t x = -rx; x <= rx; x++) {
                int32_t qx = to_i32(cx) + x;
                float dx = ((float)qx + 0.5f - cx) * px[0], along = dx * wx + dy * wy, t = along / (half + w);
                if (fabsf(t) >= 1.f) continue;
                float across = dy * wx - dx * wy + bend * along * along, q = across / (w * at_least(1.f - t * t * t * t, 0.05f));
                if (fabsf(q) >= 1.f) continue;
                float *o = row + rest(qx, PLOT);
                *o = fmost(*o, bold * (1.f - q * q) * (1.f - t * t * t * t));
            }
        }
    }
    return out;
}

float *plot_pits(const Plot *p, size_t n, float from, float to, uint32_t salt) {
    float *out = plot_plane(p->mem);
    float px[2] = {p->along / 512.f, p->across / 512.f};
    const float *rag = plot_cloud(p, to * 0.45f, to * 0.45f, 3, 0.7f, 0.f, salt ^ 0x3333u);
    salt = p->seed * 419u + salt;
    for (size_t i = 0; i < n; i++) {
        float ax = parts((double)i * 0.754877666246693 + (double)rnd(i, 1, salt) * 0.09) * 512.f, ay = parts((double)i * 0.569840290998053 + (double)rnd(i, 2, salt) * 0.09) * 512.f;
        float k = rnd(i, 3, salt), r = 0.5f * (from + (to - from) * k * k * k);
        // Longer one way than the other, and turned.
        float a = rnd(i, 4, salt) * 2.f - 1.f, b = rnd(i, 5, salt) * 2.f - 1.f, l = at_least(sqrtf(a * a + b * b), 1e-3f);
        float wx = a / l, wy = b / l, along = 1.f + 0.7f * rnd(i, 6, salt), bold = 0.45f + 0.55f * rnd(i, 7, salt), root = sqrtf(along);
        int32_t rx = to_i32(ceilf(r * 1.9f / px[0])) + 1, ry = to_i32(ceilf(r * 1.9f / px[1])) + 1;
        for (int32_t y = -ry; y <= ry; y++) for (int32_t x = -rx; x <= rx; x++) {
            int32_t qx = to_i32(ax) + x, qy = to_i32(ay) + y;
            float dx = ((float)qx + 0.5f - ax) * px[0], dy = ((float)qy + 0.5f - ay) * px[1];
            float e = (dx * wx + dy * wy) / (r * along), f = (dy * wx - dx * wy) * root / r;
            size_t o = (size_t)rest(qy, PLOT) * N + (size_t)rest(qx, PLOT);
            float t = sqrtf(e * e + f * f) + 0.17f * rag[o];
            if (t < 1.f) out[o] = fmost(out[o], bold * plot_ease(1.f, 0.35f, t));
        }
    }
    return out;
}

/// The mean of so many pixels to each side, along the rows.
static void rows(const float *a, size_t r, float *out) {
    if (!r) { copy(out, a, PLOT_ALL * sizeof *a); return; }
    for (size_t y = 0; y < N; y++, a += N, out += N) {
        double sum = 0.;
        for (size_t k = 0; k <= 2 * r; k++) sum += (double)a[(k + N - r) % N];
        for (size_t x = 0; x < N; x++) {
            out[x] = (float)(sum / (double)(2 * r + 1));
            sum += (double)a[(x + r + 1) % N] - (double)a[(x + N - r) % N];
        }
    }
}
static void turned(const float *a, float *out) {
    // Square by square, so that a row of the one stays near a row of the other.
    for (size_t by = 0; by < N; by += 16) for (size_t bx = 0; bx < N; bx += 16)
        for (size_t y = by; y < by + 16; y++) for (size_t x = bx; x < bx + 16; x++) out[y * N + x] = a[x * N + y];
}
static size_t reach(float r, float px) { size_t n = place((double)(r / px)); return n < N / 2 - 1 ? n : N / 2 - 1; }

void plot_fine(const Plot *p, float *a, float r) {
    size_t along = reach(r, p->along / 512.f), across = reach(r, p->across / 512.f);
    float *b = plot_plane(p->mem), *c = plot_plane(p->mem);
    copy(b, a, PLOT_ALL * sizeof *a);
    for (int k = 0; k < 3; k++) {
        rows(b, along, c);
        turned(c, b);
        rows(b, across, c);
        turned(c, b);
    }
    for (size_t i = 0; i < PLOT_ALL; i++) a[i] -= b[i];
}

// ---- threads

static int32_t some(int32_t x) { return x < 1 ? 1 : x; }
/// Threads are not quite in their places.
static float sway(const Weave *w, uint32_t seed, float along, float across, int32_t n, int32_t m) {
    return across * (float)n + w->wild * 0.22f * noise_smooth(v3(along * (float)some(m / 5), across * (float)some(n / 2), 0.5f), seed, (Wrap){{some(m / 5), some(n / 2), 0}});
}
/// One thread: across it -.5 to .5, along it in crossings, its number, how many there are, its share of its place.
static V3 thread(const Weave *w, uint32_t seed, float c, float along, int32_t own, int32_t n, int32_t many, float fill) {
    own = rest(own, n);
    float o = (float)own, slub = 1.f;
    // Thick here and thin there, and dyed so: one that is so all along is a line through every tile, and those are a plaid.
    if (many >= 14) slub = 1.f + w->wild * (0.30f * noise_smooth(v3(along / 7.f, o * 7.31f, 0.5f), seed, (Wrap){{some(many / 7), 0, 0}}) + 0.14f * noise_smooth(v3(along / 4.f, o * 5.93f, 0.5f), seed ^ 0x2fu, (Wrap){{some(many / 4), 0, 0}}));
    float q = c / (0.5f * fill * slub);
    // Its fibres run round it, seen as slanted lines.
    float fine = noise_smooth(v3(along * 2.f, c * 9.f + along * w->twist * 2.f + o * 5.17f, 0.5f), seed ^ 0x51u, (Wrap){{2 * many, 0, 0}})
        + 0.6f * noise_smooth(v3(along * 5.f, c * 19.f + along * w->twist * 4.f + o * 3.3f, 0.5f), seed ^ 0x77u, (Wrap){{5 * many, 0, 0}});
    return v3(plot_dome(q), fine, 0.6f * noise_smooth(v3(along / 5.f, o * 3.77f, 0.5f), seed ^ 0x3du, (Wrap){{some(many / 5), 0, 0}}));
}

void plot_weave(Plot *p, const Weave *w) {
    int32_t nx = w->n[0], ny = w->n[1];
#define UP(i, j) w->up(rest(i, ny), rest(j, nx))
    for (size_t k = 0; k < PLOT_ALL; k++) {
        float x = ((float)(k % N) + 0.5f) / 512.f, y = ((float)(k / N) + 0.5f) / 512.f;
        float a = sway(w, p->seed ^ 11u, x, y, ny, nx), b = sway(w, p->seed ^ 23u, y, x, nx, ny);
        int32_t i = to_i32(floorf(a)), j = to_i32(floorf(b));
        float u = a - (float)i - 0.5f, v = b - (float)j - 0.5f;
        bool over = UP(i, j);
        V3 warp = thread(w, p->seed ^ 101u, u, b, i, ny, nx, w->fill[0]), weft = thread(w, p->seed ^ 202u, v, a, j, nx, ny, w->fill[1]);
        // How far along its run over the others the one on top is: it dives at both ends.
        int32_t back = 0, on = 0;
        if (over) {
            while (back < 16 && UP(i, j - back - 1) == over) back++;
            while (on < 16 && UP(i, j + on + 1) == over) on++;
        } else {
            while (back < 16 && UP(i - back - 1, j) == over) back++;
            while (on < 16 && UP(i + on + 1, j) == over) on++;
        }
        float t = (((float)back + (over ? v : u) + 0.5f) / (float)(back + on + 1)) * 2.f - 1.f;
        float arch = 0.42f + 0.58f * (1.f - t * t * t * t);
        V3 top = over ? warp : weft, under = over ? weft : warp;
        float tint = over ? w->warp : -w->warp, h = top.c[0] * arch, low = under.c[0] * 0.30f;
        bool above = h >= low;
        V3 it = above ? top : under;
        float high = fmost(h, low), shade = plot_ease(0.10f, 0.75f, high);
        p->h[k] = high * w->deep + it.c[1] * w->deep * 0.10f * w->fibre * it.c[0];
        p->tone[k] = (above ? tint : -tint) + 0.34f * (shade - 0.8f) + it.c[1] * 0.16f * w->fibre + it.c[2] * 0.16f * w->wild;
        p->rough[k] = 0.10f * (1.f - shade) - 0.05f * it.c[1] * w->fibre;
    }
#undef UP
}
