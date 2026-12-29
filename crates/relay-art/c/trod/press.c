// What gives way: a sole goes down, what was under it is packed or laid beside it, and what is too steep to stand comes down.
#include "trod/in.h"

Zone trod_bed_zone(const Bed *b, V2 lo, V2 hi) {
    float a[2], z[2]; const float d[2] = {b->dx, b->dy}; const size_t n[2] = {b->nx, b->ny};
    for (int k = 0; k < 2; k++) { a[k] = floorf((lo.c[k] - b->lo[k]) / d[k]); z[k] = ceilf((hi.c[k] - b->lo[k]) / d[k]); if (!(z[k] >= 0.f) || !(a[k] <= (float)(n[k] - 1))) return (Zone){0}; }
    const size_t x = place((double)a[0]), y = place((double)a[1]);
    return (Zone){x, y, lower_n(place((double)z[0]), b->nx - 1) - x + 1, lower_n(place((double)z[1]), b->ny - 1) - y + 1};
}

typedef struct {
    Bed *b; Zone z; Floats sole, now, to, by, much; Ids near, some; float reach, steep, flow; V2 push; Flags in;
} Work;
#define ON(q, i) ((q)->z.y0 + (i) / (q)->z.nx) * (q)->b->nx + (q)->z.x0 + (i) % (q)->z.nx

/// The middle of nine, of those a sole is over: its finest form is lost, as the stuff takes it.
static void dull_job(void *of, size_t from, size_t to) {
    const Work *q = of; const size_t nx = q->z.nx, ny = q->z.ny;
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < nx; x++) {
        const size_t i = y * nx + x; float sum = 0.f, n = 0.f;
        if (AT(q->now, i) >= BIG) { AT(q->to, i) = BIG; continue; }
        for (size_t v = y ? y - 1 : 0; v <= lower_n(y + 1, ny - 1); v++) for (size_t u = x ? x - 1 : 0; u <= lower_n(x + 1, nx - 1); u++) { const float s = q->now.p[v * nx + u]; if (s < BIG) { sum += s; n += 1.f; } }
        q->to.p[i] = sum / n;
    }
}
/// A box that slides along each row, and the picture turned over as it is written: twice is back again.
static void smear_row(const float *of, float *to, size_t by, size_t n, size_t r) {
    double sum = 0.; const double all = 1. / (double)(2 * r + 1);
    for (size_t i = 0; i <= r && i < n; i++) sum += (double)of[i];
    for (size_t i = 0; i < n; i++) { to[i * by] = (float)(sum * all); if (i + r + 1 < n) sum += (double)of[i + r + 1]; if (i >= r) sum -= (double)of[i - r]; }
}
typedef struct { Floats a, b; size_t nx, ny, r; } Smear;
static void smear_job(void *of, size_t from, size_t to) { const Smear *q = of; for (size_t y = from; y < to; y++) smear_row(&AT(q->a, y * q->nx), &AT(q->b, y), q->ny, q->nx, q->r); }
void trod_bed_smeared(Mem *m, Floats *v, size_t nx, size_t ny, size_t rx, size_t ry, unsigned threads) {
    Smear q = {.a = *v}; SIZED(m, q.b, v->n);
    for (int k = 0; k < 4; k++) { q.nx = k & 1 ? ny : nx; q.ny = k & 1 ? nx : ny; q.r = k & 1 ? ry : rx; share(q.ny, 32, threads, smear_job, &q); const Floats t = q.a; q.a = q.b; q.b = t; }
    *v = q.a;
}
/// Of each place outside, the nearest one a sole is over: from its neighbours, down and up again.
static void nearest(const Work *q) {
    const int32_t nx = (int32_t)q->z.nx, ny = (int32_t)q->z.ny; const float dx = q->b->dx, dy = q->b->dy; uint32_t *near = q->near.p; float *far = q->much.p;
    for (int32_t i = 0; i < nx * ny; i++) { near[i] = q->in.p[i] ? (uint32_t)i : UINT32_MAX; far[i] = q->in.p[i] ? 0.f : BIG; }
    for (int pass = 0; pass < 2; pass++) for (int32_t k = 0; k < nx * ny; k++) {
        static const int32_t AT_[4][2] = {{-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
        // Rows from the first down, and from the last up; along each both ways.
        const int32_t i = pass ? nx * ny - 1 - k : k, x = i % nx, y = i / nx;
        for (int j = 0; j < 4; j++) {
            const int32_t u = pass ? x - AT_[j][0] : x + AT_[j][0], v = pass ? y - AT_[j][1] : y + AT_[j][1];
            if (u < 0 || v < 0 || u >= nx || v >= ny) continue;
            const uint32_t t = near[v * nx + u];
            if (t == UINT32_MAX) continue;
            const float d = hypotf((float)(x - (int32_t)t % nx) * dx, (float)(y - (int32_t)t / nx) * dy);
            if (d < far[i]) { far[i] = d; near[i] = t; }
        }
        if (k % nx != nx - 1) continue;
        for (int32_t j = nx - 1; j-- > 0;) {
            const int32_t a = pass ? y * nx + nx - 1 - j : y * nx + j, e = pass ? a - 1 : a + 1; const uint32_t t = near[e];
            if (t == UINT32_MAX) continue;
            const float d = hypotf((float)(a % nx - (int32_t)t % nx) * dx, (float)(y - (int32_t)t / nx) * dy);
            if (d < far[a]) { far[a] = d; near[a] = t; }
        }
    }
}
/// How much of the rim a place gets: near the hole most, by how much was pressed away there; more on the side it was pushed to; and broken.
static void rim_job(void *of, size_t from, size_t to) {
    const Work *q = of; const Bed *b = q->b; const Soft *s = &b->s; const size_t nx = q->z.nx;
    for (size_t i = from; i < to; i++) {
        const float d = AT(q->much, i); const size_t at = ON(q, i);
        float w = 0.f;
        if (d > 0.f && d < q->reach * 1.8f && !AT(b->held, at)) {
            const uint32_t t = AT(q->near, i); const float x = trod_bed_x(b, q->z.x0 + i % nx), y = trod_bed_y(b, q->z.y0 + i / nx);
            const float wild = 0.55f * noise_smooth(v3(x * 4.7f, y * 4.7f, 0.3f), b->seed + 33, (Wrap){0}) + 0.6f * noise_smooth(v3(x * 12.f + y * 4.f, y * 12.f - x * 4.f, 0.3f), b->seed + 31, (Wrap){0}) + 0.5f * noise_smooth(v3(x * 34.f, y * 34.f, 0.3f), b->seed + 32, (Wrap){0});
            const float r = q->reach * withinf(1.f + 0.55f * wild, 0.35f, 1.8f), u = d / r;
            if (u < 1.f) {
                const float ox = (float)((int32_t)(i % nx) - (int32_t)(t % nx)) * b->dx / d, oy = (float)((int32_t)(i / nx) - (int32_t)(t / nx)) * b->dy / d;
                w = (u < 0.22f ? 0.62f + 0.38f * ramp(0.f, 0.22f, u) : raisedf(1.f - (u - 0.22f) / 0.78f, 2)) * AT(q->by, t);
                w *= mostf(1.f + 0.9f * (ox * q->push.c[0] + oy * q->push.c[1]), 0.08f) * withinf(0.9f + 0.42f * wild, 0.35f, 1.3f);
                if (s->lumps[0] > 0.f) {
                    // Crumbs of two sizes, some stuck together.
                    float lump = 0.f;
                    for (int k = 0; k < 2; k++) {
                        const float each = k ? 0.0085f : 0.019f; V3 p = v3(x / each, y / each, 0.7f); Floats a = {(float[1]){0}, 1, 0}, e = {(float[1]){0}, 1, 0}; Numbers own = {(uint32_t[1]){0}, 1, 0};
                        noise_cells((V3s){&p, 1, 0}, b->seed + 41 + (uint32_t)k, (Wrap){0}, a, e, own);
                        const float is = noise_unit(own.p[0]);
                        lump += (k ? 0.7f : 1.3f) * (is > 0.35f ? is * ramp(0.f, 0.32f, e.p[0] - a.p[0]) : 0.f);
                    }
                    w *= 1.f - s->lumps[0] + s->lumps[0] * (0.25f + 1.6f * lump);
                }
            }
        }
        AT(q->to, i) = w;
    }
}
/// What is too steep slides down to its neighbours, and wet mud runs together; as much comes to one place as leaves the others.
static void fall_job(void *of, size_t from, size_t to) {
    const Work *q = of; const Bed *b = q->b; const size_t nx = q->z.nx, ny = q->z.ny;
    const float far[3] = {b->dx, b->dy, hypotf(b->dx, b->dy)};
    static const int32_t AT_[8][3] = {{-1, 0, 0}, {1, 0, 0}, {0, -1, 1}, {0, 1, 1}, {-1, -1, 2}, {1, -1, 2}, {-1, 1, 2}, {1, 1, 2}};
    for (size_t e = from; e < to; e++) {
        const size_t i = AT(q->some, e); const int32_t x = (int32_t)(i % nx), y = (int32_t)(i / nx); const float h = AT(q->now, i);
        float sum = 0.f;
        if (!AT(q->in, i)) for (int k = 0; k < 8; k++) {
            const int32_t u = x + AT_[k][0], v = y + AT_[k][1];
            if (u < 0 || v < 0 || u >= (int32_t)nx || v >= (int32_t)ny) continue;
            const size_t j = (size_t)v * nx + (size_t)u;
            if (q->in.p[j]) continue;
            const float d = q->now.p[j] - h, most_ = q->steep * (q->by.p[i] + q->by.p[j]) * far[AT_[k][2]];
            if (d > most_) sum += (d - most_) * 0.11f; else if (d < -most_) sum += (d + most_) * 0.11f;
            if (k < 4) sum += d * q->flow;
        }
        AT(q->to, i) = h + sum;
    }
}
static void uneven_job(void *of, size_t from, size_t to) {
    const Work *q = of; const Bed *b = q->b;
    for (size_t i = from; i < to; i++) { const float x = trod_bed_x(b, q->z.x0 + i % q->z.nx), y = trod_bed_y(b, q->z.y0 + i / q->z.nx); AT(q->by, i) = 0.5f * withinf(1.f + (b->s.lumps[0] < 0.3f ? 0.12f : 0.35f) * noise_smooth(v3(x * 45.f, y * 45.f, 0.9f), b->seed + 51, (Wrap){0}) + 0.45f * noise_smooth(v3(x * 9.f - y * 5.f, y * 9.f + x * 5.f, 0.9f), b->seed + 52, (Wrap){0}) + 0.55f * noise_smooth(v3(x * 3.3f, y * 3.3f, 0.9f), b->seed + 53, (Wrap){0}), 0.4f, 1.7f); }
}

void trod_bed_press(Bed *b, Zone z, Floats sole, const Pressed *how) {
    const size_t n = z.nx * z.ny; Mem own; const float cell = sqrtf(b->dx * b->dy), area = b->dx * b->dy; const Soft *s = &b->s;
    if (!n) return;
    mem_open(&own);
    Work q = {.b = b, .z = z, .push = how->push, .now = sole};
    SIZED(&own, q.to, n); SIZED(&own, q.by, n); SIZED(&own, q.much, n); SIZED(&own, q.near, n); SIZED(&own, q.in, n);
    if (!how->stays) {
        const float turns = s->dull[0] / cell; Floats other = {0};
        SIZED(&own, other, n); copy(other.p, sole.p, n * sizeof(float));
        q.now = other;
        for (size_t k = within_n(place((double)(turns * turns * 1.5f)), 0, 14); k; k--) { share(z.ny, 32, b->threads, dull_job, &q); const Floats t = q.now; q.now = q.to; q.to = t; }
    }
    // Down to it; what sticks to it comes up again a little, torn.
    double went = 0., wet = 0.; size_t many = 0, edge = 0; float deepest = 0.f;
    for (size_t i = 0; i < n; i++) {
        const size_t at = ON(&q, i); float to = AT(q.now, i), *h = &AT(b->h, at);
        q.in.p[i] = to < BIG && *h > to; q.by.p[i] = 0.f;
        if (AT(b->held, at)) { q.in.p[i] = 0; continue; }
        if (!q.in.p[i]) continue;
        if (how->stays) { AT(b->before, at) = *h; b->held.p[at] = 1; to -= 0.0015f; }
        else if (s->sticks[0] > 0.f) {
            const float x = trod_bed_x(b, z.x0 + i % z.nx), y = trod_bed_y(b, z.y0 + i / z.nx), t = noise_smooth(v3(x * 70.f, y * 70.f, 0.1f), b->seed + 21, (Wrap){0}) * 0.5f + noise_smooth(v3(x * 155.f, y * 155.f, 0.4f), b->seed + 22, (Wrap){0}) * 0.35f, some = ramp(-0.15f, 0.45f, noise_smooth(v3(x * 24.f, y * 24.f, 0.6f), b->seed + 23, (Wrap){0}));
            to = leastf(to + s->sticks[0] * mostf(t, 0.f) * 2.2f * some, *h);
        }
        const float d = *h - to;
        *h = to; q.by.p[i] = d; went += (double)d; many++; deepest = mostf(deepest, d);
        float *p = &AT(b->pack, at); *p = mostf(*p, withinf(d / (0.25f * s->deep[0] + 1e-4f), 0.f, 1.f));
    }
    if (many) {
        const float mean = (float)(went / (double)many);
        b->sum.pressed += went * (double)area;
        // As wide as a heap of so much is: by what was pressed away over each metre of the hole's edge.
        for (size_t i = 0; i < n; i++) if (q.in.p[i]) edge += (i % z.nx && !q.in.p[i - 1]) || (i % z.nx + 1 < z.nx && !q.in.p[i + 1]) || (i >= z.nx && !q.in.p[i - z.nx]) || (i + z.nx < n && !q.in.p[i + z.nx]);
        q.reach = withinf(s->reach[0] * sqrtf(s->rim[0] * (how->stays ? 0.45f : 1.f) * mean * (float)many * cell / (float)(edge + 1)) + 0.004f, cell * 3.f, 0.35f);
        // How much was pressed away about each place, for the rim beside it.
        trod_bed_smeared(&own, &q.by, z.nx, z.ny, within_n(place((double)(q.reach * 0.7f / b->dx)), 1, 60), within_n(place((double)(q.reach * 0.7f / b->dy)), 1, 60), b->threads);
        nearest(&q);
        share(n, 4096, b->threads, rim_job, &q);
        for (size_t i = 0; i < n; i++) wet += (double)q.to.p[i];
        if (wet > 0.) {
            // What lay down sank slowly, and packed most of it.
            const double share_ = (double)s->rim[0] * (how->stays ? 0.45 : 1.); const float k = (float)(share_ * went / wet);
            for (size_t i = 0; i < n; i++) if (q.to.p[i] > 0.f) AT(b->h, ON(&q, i)) += q.to.p[i] * k;
            b->sum.beside += share_ * went * (double)area;
        }
        // Then what cannot stand. Under what lies there nothing moves, nor into it.
        Floats h = {0};
        SIZED(&own, h, n);
        for (size_t i = 0; i < n; i++) { h.p[i] = AT(b->h, ON(&q, i)); q.in.p[i] = AT(b->held, ON(&q, i)); }
        share(n, 4096, b->threads, uneven_job, &q);
        copy(q.to.p, h.p, n * sizeof(float));
        q.now = h; q.steep = s->steep[0];
        const float runs = s->flow[0] / cell;
        // As many times over as it is places down to where it may stand, twice; only near the hole.
        const float down = deepest / (cell * mostf(s->steep[0], 0.3f)), near_ = q.reach * 1.9f + down * cell * 1.2f; const size_t turns = within_n(place((double)(down * down * 0.6f)) + 8, 8, 260);
        for (size_t i = 0; i < n; i++) if (q.much.p[i] < near_ && !q.in.p[i]) PUSH(&own, q.some, (uint32_t)i);
        q.flow = leastf(runs * runs / (float)turns, 0.12f);
        for (size_t k = 0; k < turns; k++) { share(q.some.n, 4096, b->threads, fall_job, &q); const Floats t = q.now; q.now = q.to; q.to = t; }
        for (size_t i = 0; i < n; i++) if (!q.in.p[i]) AT(b->h, ON(&q, i)) = q.now.p[i];
    }
    mem_close(&own);
}
Floats trod_bed_beside(Mem *m, const Bed *b, Zone z) {
    Work q = {.b = (Bed *)(uintptr_t)b, .z = z}; const size_t n = z.nx * z.ny;
    SIZED(m, q.much, n); SIZED(m, q.near, n); SIZED(m, q.in, n); SIZED(m, q.to, n);
    for (size_t i = 0; i < n; i++) q.in.p[i] = !AT(b->held, ON(&q, i));
    nearest(&q);
    for (size_t i = 0; i < n; i++) { const uint32_t t = q.near.p[i]; q.to.p[i] = t == UINT32_MAX ? AT(b->before, ON(&q, i)) : AT(b->h, ON(&q, t)); }
    return q.to;
}
