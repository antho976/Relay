// A map as triangles: each block of it two right triangles, halved wherever a place lies too far off them. A place is the middle of one side
// only, and is never less far off than those of the halves, so that no crack opens between a large one and a small.
#include "trod/in.h"

typedef struct { Halves *h; HalfOff off; const void *of; size_t s; bool cross; } Level;
static float at_of(const Halves *h, size_t x, size_t y) { return AT(h->off, y * h->nx + x); }
static void level_job(void *of, size_t from, size_t to) {
    const Level *q = of; Halves *h = q->h; const size_t s = q->s, nx = h->nx, ny = h->ny;
    for (size_t j = from; j < to; j++) {
        const size_t y = q->cross ? (2 * j + 1) * s : j * s;
        for (size_t x = q->cross || !(j & 1) ? s : 0; x < nx; x += 2 * s) {
            size_t a, b; float o;
            if (q->cross) {
                const bool main_ = ((x - s) / (2 * s) + (y - s) / (2 * s)) % 2 == 0;
                a = (y - s) * nx + (main_ ? x - s : x + s);
                b = (y + s) * nx + (main_ ? x + s : x - s);
            } else if (j & 1) { a = (y - s) * nx + x; b = (y + s) * nx + x; } else { a = y * nx + x - s; b = y * nx + x + s; }
            o = q->off(q->of, a, b, y * nx + x);
            if (q->cross) o = mostf(mostf(o, mostf(at_of(h, x - s, y), at_of(h, x + s, y))), mostf(at_of(h, x, y - s), at_of(h, x, y + s)));
            else if (s > 1) {
                const size_t k = s / 2;
                for (int c = 0; c < 4; c++) { if ((c & 1 ? x + k >= nx : x < k) || (c & 2 ? y + k >= ny : y < k)) continue; o = mostf(o, at_of(h, c & 1 ? x + k : x - k, c & 2 ? y + k : y - k)); }
            }
            AT(h->off, y * nx + x) = o;
        }
    }
}
Halves half_of(Mem *m, size_t nx, size_t ny, size_t side, HalfOff off, const void *of, unsigned threads) {
    Halves h = {.nx = nx, .ny = ny, .side = side};
    SIZED(m, h.off, nx * ny); FILL(h.off, 0.f);
    for (size_t s = 1; 2 * s <= side; s *= 2) for (int k = 0; k < 2; k++) {
        Level q = {&h, off, of, s, k == 1};
        share(k ? (ny - 1) / (2 * s) : (ny - 1) / s + 1, 16, threads, level_job, &q);
    }
    return h;
}
size_t half_count(const Halves *h, float off) {
    size_t n = 2 * ((h->nx - 1) / h->side) * ((h->ny - 1) / h->side);
    for (size_t y = 0; y < h->ny; y++) for (size_t x = 0; x < h->nx; x++) if (AT(h->off, y * h->nx + x) > off) n += x && y && x + 1 < h->nx && y + 1 < h->ny ? 2 : 1;
    return n;
}
typedef struct { uint32_t v[3]; } Half;       // its long side from the first to the second, counter-clockwise
LIST(Half, HalfList);
Tris half_within(Mem *m, const Halves *h, float off) {
    Tris out = {0}; HalfList left = {0}; const uint32_t nx = (uint32_t)h->nx, s = (uint32_t)h->side;
    for (uint32_t y = 0; y + 1 < h->ny; y += s) for (uint32_t x = 0; x + 1 < h->nx; x += s) {
        const uint32_t a = y * nx + x, b = a + s, c = a + s * nx, d = c + s; const bool main_ = (x / s + y / s) % 2 == 0;
        PUSH(m, left, main_ ? (Half){{a, d, c}} : (Half){{b, c, a}});
        PUSH(m, left, main_ ? (Half){{d, a, b}} : (Half){{c, b, d}});
        while (left.n) {
            const Half t = left.p[--left.n]; const uint32_t p = t.v[0], q = t.v[1], r = t.v[2], u = (p % nx + q % nx) / 2, v = (p / nx + q / nx) / 2, mid = v * nx + u;
            const bool least_ = mid == p || mid == q || (p % nx + q % nx) % 2 || (p / nx + q / nx) % 2;
            if (least_ || !(AT(h->off, mid) > off)) { PUSH(m, out, (Tri){{p, q, r}}); continue; }
            PUSH(m, left, (Half){{r, p, mid}});
            PUSH(m, left, (Half){{q, r, mid}});
        }
    }
    return out;
}
Tris half_tris(Mem *m, const Halves *h, size_t most) {
    float lo = 0.f, hi = 0.f;
    if (half_count(h, 0.f) <= most) return half_within(m, h, 0.f);
    for (size_t i = 0; i < h->off.n; i++) hi = mostf(hi, h->off.p[i]);
    for (int k = 0; k < 26; k++) { const float mid = 0.5f * (lo + hi); if (half_count(h, mid) > most) lo = mid; else hi = mid; }
    return half_within(m, h, hi);
}
