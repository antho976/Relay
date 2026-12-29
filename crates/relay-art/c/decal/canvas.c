// The canvas a mark is drawn on: patterns, strokes that run together, outlines filled, and how far off an edge each place is.
#include "decal/in.h"
#include "base/sort.h"

float decal_fbm(float x, float y, float size, int octaves, uint32_t seed) {
    float s = 0.f, a = .5f, all = 0.f, f = 1.f / size;
    for (int i = 0; i < octaves; i++) {
        // Each layer is turned against the last, or their squares show.
        const float u = x * f, v = y * f;
        s += a * flat_noise(u * .8f + v * .6f + (float)i * 17.3f, v * .8f - u * .6f, seed + (uint32_t)i * 131u);
        all += a;
        a *= .5f;
        f *= 2.03f;
    }
    // Layers laid over each other crowd round the middle: drawn out again.
    return withinf(.5f + (s / all - .5f) * 1.55f, 0.f, 1.f);
}
Cells2 decal_cells(float x, float y, float size, uint32_t seed) {
    const float u = x / size, v = y / size, fu = floorf(u), fv = floorf(v);
    Cells2 o = {9.f, 9.f, 0.f, 0.f, 0.f};
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
        const int32_t i = (int32_t)fu + dx, j = (int32_t)fv + dy;
        const float px = (float)i + noise_unit(noise_hash(i, j, 1, seed)) - u, py = (float)j + noise_unit(noise_hash(i, j, 2, seed)) - v, d = sqrtf(px * px + py * py);
        if (d < o.near) { o.next = o.near; o.near = d; o.own = noise_unit(noise_hash(i, j, 3, seed)); o.dx = px; o.dy = py; }
        else if (d < o.next) o.next = d;
    }
    return o;
}
V3 decal_hex(const char *t) {
    uint32_t n = 0;
    for (const char *p = t + 1; *p; p++) n = n << 4 | (uint32_t)(*p <= '9' ? *p - '0' : (*p | 32) - 'a' + 10);
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = (float)paint_light((double)(n >> (16 - 8 * k) & 255) / 255.);
    return o;
}
Field2 decal_none(const Canvas *c, float value) { Field2 f = {0}; SIZED(c->m, f, c->w * c->h); FILL(f, value); return f; }

// ---- strokes
/// The pixels a stroke comes near, `far` metres round it.
typedef struct { size_t x0, x1, y0, y1; } Round2;
static size_t column(const Canvas *c, float x) { const float i = floorf(x / c->px + (float)c->w * .5f); return i <= 0.f ? 0 : i >= (float)c->w ? c->w : (size_t)i; }
static size_t row(const Canvas *c, float y) { const float j = floorf((float)c->h * .5f - y / c->px); return j <= 0.f ? 0 : j >= (float)c->h ? c->h : (size_t)j; }
static Round2 round_of(const Canvas *c, const Stroke *s, float far) {
    const float r = mostf(s->ra, s->rb) + far;
    Round2 o = {column(c, leastf(s->ax, s->bx) - r), column(c, mostf(s->ax, s->bx) + r) + 1, row(c, mostf(s->ay, s->by) + r), row(c, leastf(s->ay, s->by) - r) + 1};
    if (o.x1 > c->w) o.x1 = c->w;
    if (o.y1 > c->h) o.y1 = c->h;
    return o;
}
static inline float off_stroke(const Stroke *s, float x, float y, float *t) {
    const float dx = s->bx - s->ax, dy = s->by - s->ay, l = dx * dx + dy * dy;
    *t = l > 1e-12f ? withinf(((x - s->ax) * dx + (y - s->ay) * dy) / l, 0.f, 1.f) : 0.f;
    const float px = x - s->ax - dx * *t, py = y - s->ay - dy * *t;
    return sqrtf(px * px + py * py) - (s->ra + (s->rb - s->ra) * *t);
}
Field2 decal_blend(const Canvas *c, const Strokes *of, float soft) {
    // A sum has no order, so what runs together does so alike whichever came first.
    const float k = 1.f / mostf(soft, c->px * .25f), far = 7.f / k;
    Field2 f = decal_none(c, 0.f);
    for (size_t n = 0; n < of->n; n++) {
        const Stroke *s = &of->p[n];
        const Round2 r = round_of(c, s, far);
        for (size_t j = r.y0; j < r.y1; j++) for (size_t i = r.x0; i < r.x1; i++) { float t; const float d = off_stroke(s, at_x(c, i), at_y(c, j), &t); if (d < far) f.p[j * c->w + i] += expf(-mostf(d, -40.f / k) * k); }
    }
    for (size_t i = 0; i < f.n; i++) f.p[i] = f.p[i] > 1e-6f ? -logf(f.p[i]) / k : far * 2.f;
    return f;
}
Field2 decal_near(const Canvas *c, const Strokes *of, float far, Field2 *along) {
    Field2 f = decal_none(c, far);
    if (along) *along = decal_none(c, 0.f);
    for (size_t n = 0; n < of->n; n++) {
        const Stroke *s = &of->p[n];
        const Round2 r = round_of(c, s, far);
        for (size_t j = r.y0; j < r.y1; j++) for (size_t i = r.x0; i < r.x1; i++) {
            float t;
            const float d = off_stroke(s, at_x(c, i), at_y(c, j), &t);
            if (d >= f.p[j * c->w + i]) continue;
            f.p[j * c->w + i] = d;
            if (along) along->p[j * c->w + i] = (float)n + leastf(t, .999f);
        }
    }
    return f;
}

// ---- how far off an edge: by columns, then by rows (Felzenszwalb and Huttenlocher), squared until the end
static void spread_line(const float *f, size_t n, size_t step, float *out, uint32_t *at, float *from) {
    size_t k = 0;
    at[0] = 0; from[0] = -INFINITY; from[1] = INFINITY;
    for (size_t q = 1; q < n; q++) {
        for (;;) {
            const float a = (float)at[k], b = (float)q, s = (f[q * step] + b * b - f[at[k] * step] - a * a) / (2.f * b - 2.f * a);
            if (s > from[k]) { k++; at[k] = (uint32_t)q; from[k] = s; from[k + 1] = INFINITY; break; }
            if (!k) { at[0] = (uint32_t)q; from[1] = INFINITY; break; }
            k--;
        }
    }
    k = 0;
    for (size_t q = 0; q < n; q++) {
        while (from[k + 1] < (float)q) k++;
        const float d = (float)q - (float)at[k];
        out[q] = d * d + f[at[k] * step];
    }
}
static void spread(const Canvas *c, Field2 *f) {
    const size_t most_ = c->w > c->h ? c->w : c->h;
    Field2 line = {0}, from = {0};
    Ids at = {0};
    SIZED(c->m, line, most_); SIZED(c->m, from, most_ + 1); SIZED(c->m, at, most_);
    for (size_t i = 0; i < c->w; i++) { spread_line(f->p + i, c->h, c->w, line.p, at.p, from.p); for (size_t j = 0; j < c->h; j++) f->p[j * c->w + i] = line.p[j]; }
    for (size_t j = 0; j < c->h; j++) { spread_line(f->p + j * c->w, c->w, 1, line.p, at.p, from.p); copy(f->p + j * c->w, line.p, c->w * sizeof *line.p); }
}
Field2 decal_edge(const Canvas *c, const Field2 *cover) {
    // A pixel that is half covered is on the edge, and how much of it is says how far the edge is from its middle.
    Field2 out = decal_none(c, 1e12f), in = decal_none(c, 1e12f);
    for (size_t i = 0; i < out.n; i++) {
        const float a = AT(*cover, i), d = .5f - a;
        if (a > 0.f) out.p[i] = d > 0.f ? d * d : 0.f;
        if (a < 1.f) in.p[i] = d < 0.f ? d * d : 0.f;
    }
    spread(c, &out);
    spread(c, &in);
    for (size_t i = 0; i < out.n; i++) out.p[i] = leastf(sqrtf(out.p[i]) - sqrtf(in.p[i]), 1e5f) * c->px;
    return out;
}
void decal_blur(const Canvas *c, Field2 *f, float metres) {
    // Three boxes are as good as a bell.
    const int64_t r = (int64_t)(metres / c->px * .5f + .5f);
    if (r < 1) return;
    Field2 line = {0};
    SIZED(c->m, line, c->w > c->h ? c->w : c->h);
    for (int pass = 0; pass < 3; pass++) for (int way = 0; way < 2; way++) {
        const int64_t n = (int64_t)(way ? c->h : c->w), many = (int64_t)(way ? c->w : c->h);
        const size_t step = way ? c->w : 1, next = way ? 1 : c->w;
        for (int64_t k = 0; k < many; k++) {
            float *p = f->p + (size_t)k * next;
            double s = 0.;
            for (int64_t q = -r; q <= r; q++) s += (double)p[(size_t)(q < 0 ? 0 : q >= n ? n - 1 : q) * step];
            for (int64_t q = 0; q < n; q++) {
                line.p[q] = (float)(s / (double)(2 * r + 1));
                const int64_t in = q + r + 1 >= n ? n - 1 : q + r + 1, out = q - r < 0 ? 0 : q - r;
                s += (double)p[(size_t)in * step] - (double)p[(size_t)out * step];
            }
            for (int64_t q = 0; q < n; q++) p[(size_t)q * step] = line.p[q];
        }
    }
}

// ---- outlines filled: how much of each pixel is inside, by how often they go round it. Four rows to a pixel, exact along each.
#define ROWS 4
typedef struct { float x; int32_t up; } Crossed;
LIST(Crossed, Crosseds);
void decal_fill(const Canvas *c, const Loops2 *of, Field2 *to) {

    LIST(Crosseds, Rows);
    Rows rows = {0};
    SIZED(c->m, rows, c->h * ROWS);
    for (size_t i = 0; i < rows.n; i++) rows.p[i] = (Crosseds){0};
    for (size_t l = 0; l < of->n; l++) {
        const Loop2 *p = &of->p[l];
        for (size_t i = 0; i < p->n; i++) {
            V2 a = p->p[i], b = p->p[(i + 1) % p->n];
            const float ya = ((float)c->h * .5f - a.c[1] / c->px) * (float)ROWS - .5f, yb = ((float)c->h * .5f - b.c[1] / c->px) * (float)ROWS - .5f, xa = a.c[0] / c->px + (float)c->w * .5f, xb = b.c[0] / c->px + (float)c->w * .5f;
            if (ya == yb) continue;
            const float lo = leastf(ya, yb), hi = mostf(ya, yb), last = (float)rows.n;
            for (float r = mostf(ceilf(lo), 0.f); r < hi && r < last; r += 1.f) PUSH(c->m, rows.p[(size_t)r], ((Crossed){xa + (xb - xa) * (r - ya) / (yb - ya), ya < yb ? 1 : -1}));
        }
    }
    for (size_t r = 0; r < rows.n; r++) {
        Crosseds *q = &rows.p[r];
        for (size_t i = 1; i < q->n; i++) { const Crossed x = q->p[i]; size_t k = i; for (; k && q->p[k - 1].x > x.x; k--) q->p[k] = q->p[k - 1]; q->p[k] = x; }
        int32_t round_ = 0;
        float *line = to->p + r / ROWS * c->w;
        for (size_t i = 0; i + 1 < q->n; i++) {
            round_ += q->p[i].up;
            if (!round_) continue;
            const float a = withinf(q->p[i].x, 0.f, (float)c->w), b = withinf(q->p[i + 1].x, 0.f, (float)c->w);
            for (size_t x = (size_t)a; x < c->w && (float)x < b; x++) line[x] = leastf(line[x] + (leastf(b, (float)x + 1.f) - mostf(a, (float)x)) / (float)ROWS, 1.f);
        }
    }
}
