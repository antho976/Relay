// Small ways to put a surface down: strips between lines, fans, cones, balls.
#include "serpent/work.h"

void snake_strip(SnakeSoup *o, uint32_t a, uint32_t b, size_t n, bool shut) {
    for (size_t i = 0; i + (shut ? 0 : 1) < n; i++) {
        const uint32_t k = (uint32_t)i, l = (uint32_t)((i + 1) % n);
        // The shorter way across, so that no fold is laid where a ring leans.
        const float x = len(sub(AT(o->pts, a + k), AT(o->pts, b + l))), y = len(sub(AT(o->pts, a + l), AT(o->pts, b + k)));
        if (x < y) { snake_tri(o, a + k, a + l, b + l); snake_tri(o, a + k, b + l, b + k); }
        else { snake_tri(o, a + k, a + l, b + k); snake_tri(o, a + l, b + l, b + k); }
    }
}
void snake_zip(SnakeSoup *o, uint32_t a, size_t na, uint32_t b, size_t nb) {
    size_t i = 0, j = 0;
    while (i < na || j < nb) {
        const uint32_t p = a + (uint32_t)(i % na), q = b + (uint32_t)(j % nb);
        if (j == nb || (i < na && (i + 1) * nb <= (j + 1) * na)) { snake_tri(o, p, a + (uint32_t)((i + 1) % na), q); i++; }
        else { snake_tri(o, p, b + (uint32_t)((j + 1) % nb), q); j++; }
    }
}
void snake_fan(SnakeSoup *o, uint32_t mid, uint32_t a, size_t n, bool ahead) {
    for (size_t i = 0; i < n; i++) { const uint32_t k = a + (uint32_t)i, l = a + (uint32_t)((i + 1) % n); if (ahead) snake_tri(o, k, l, mid); else snake_tri(o, l, k, mid); }
}
static void ways(V3 way, V3 *x, V3 *y) {
    *x = unit(cross(way, fabsf(way.c[2]) < .8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
    *y = cross(*x, way);
}
void snake_spike(SnakeSoup *o, V3 at, V3 way, V3 bend, float long_, float r, size_t sides, size_t rows) {
    way = unit(way);
    V3 x, y; uint32_t was = 0;
    ways(way, &x, &y);
    for (size_t k = 0; k < rows; k++) {
        const float t = (float)k / (float)rows, thin = r * powf(1.f - t, .72f); const V3 mid = add(add(at, mul(way, long_ * t)), mul(bend, long_ * t * t)); const uint32_t now = (uint32_t)o->pts.n;
        for (size_t i = 0; i < sides; i++) { const float a = 2.f * PIf * (float)i / (float)sides; snake_point(o, add(mid, add(mul(x, cosf(a) * thin), mul(y, sinf(a) * thin)))); }
        if (k) snake_strip(o, was, now, sides, true);
        was = now;
    }
    snake_fan(o, snake_point(o, add(add(at, mul(way, long_)), mul(bend, long_))), was, sides, true);
    // Shut below too, though it stands in flesh: an open edge is told of as a fault.
    const uint32_t first = was - (uint32_t)(sides * (rows - 1));
    snake_fan(o, snake_point(o, sub(at, mul(way, r * .5f))), first, sides, false);
}
void snake_ball(SnakeSoup *o, V3 at, V3 way, V3 size, size_t sides, size_t rows) {
    way = unit(way);
    V3 x, y; uint32_t was = 0;
    ways(way, &x, &y);
    const uint32_t back = snake_point(o, sub(at, mul(way, size.c[2])));
    for (size_t k = 1; k < rows; k++) {
        const float t = PIf * (float)k / (float)rows, s = sinf(t); const uint32_t now = (uint32_t)o->pts.n; const V3 mid = sub(at, mul(way, cosf(t) * size.c[2]));
        for (size_t i = 0; i < sides; i++) { const float a = 2.f * PIf * (float)i / (float)sides; snake_point(o, add(mid, add(mul(x, cosf(a) * s * size.c[0]), mul(y, sinf(a) * s * size.c[1])))); }
        if (k == 1) snake_fan(o, back, now, sides, false); else snake_strip(o, was, now, sides, true);
        was = now;
    }
    snake_fan(o, snake_point(o, add(at, mul(way, size.c[2]))), was, sides, true);
}
Floats snake_spread(Mem *m, float a, float b, size_t n, float (*dense)(const void *of, float t), const void *of) {
    enum { FINE = 256 };
    float sum[FINE + 1] = {0.f}; Floats o = {0};
    for (int i = 0; i < FINE; i++) sum[i + 1] = sum[i] + mostf(dense(of, a + (b - a) * ((float)i + .5f) / 256.f), 1e-3f);
    size_t k = 0;
    for (size_t i = 0; i <= n; i++) {
        const float want = sum[FINE] * (float)i / (float)n;
        while (k + 1 < FINE && sum[k + 1] < want) k++;
        PUSH(m, o, i == n ? b : i ? a + (b - a) * ((float)k + withinf((want - sum[k]) / (sum[k + 1] - sum[k]), 0.f, 1.f)) / 256.f : a);
    }
    return o;
}
