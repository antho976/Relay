// What a person is from afar: one skin round all he wears, of a few hundred triangles, and hair as one shut shape where its strips would be smaller than
// a pixel.
#include "file/png.h"
#include "human/grow.h"
#include "mesh/bvh.h"
#include "solid/solid.h"
#include "folk/far.h"

typedef struct { const Tri3s *tris; float *far; size_t n[3]; V3 lo; float cell, most_; Ids *by; } Filling;
/// How far each place of a slab is from the nearest triangle, as far as `most_`.
static void fill_some(void *of, size_t from, size_t to) {
    const Filling *w = of;
    for (size_t z = from; z < to; z++) for (size_t i = 0; i < w->by[z].n; i++) {
        const Tri3 *t = &AT(*w->tris, w->by[z].p[i]); size_t a[2], b[2];
        for (int k = 0; k < 2; k++) {
            const float lo = leastf(leastf(t->p[0].c[k], t->p[1].c[k]), t->p[2].c[k]) - w->most_, hi = mostf(mostf(t->p[0].c[k], t->p[1].c[k]), t->p[2].c[k]) + w->most_;
            a[k] = place((double)((lo - w->lo.c[k]) / w->cell)); b[k] = place((double)((hi - w->lo.c[k]) / w->cell)) + 1;
            if (b[k] > w->n[k]) b[k] = w->n[k];
        }
        for (size_t y = a[1]; y < b[1]; y++) for (size_t x = a[0]; x < b[0]; x++) {
            const V3 p = add(w->lo, v3((float)x * w->cell, (float)y * w->cell, (float)z * w->cell)); float *to_ = &w->far[(z * w->n[1] + y) * w->n[0] + x]; const float d = len(sub(nearest_on(p, t), p));
            if (d < *to_) *to_ = d;
        }
    }
}
/// How deep each place lies in what is shut in, in cells: 0 outside.
static void deep(Mem *m, const size_t n[3], const uint8_t *in, Floats *out) {
    const size_t all = n[0] * n[1] * n[2]; const float far = 1e6f;
    SIZED(m, *out, all);
    for (size_t i = 0; i < all; i++) out->p[i] = in[i] ? far : 0.f;
    // Two walks over all of it, each cell from the thirteen already seen.
    for (int back = 0; back < 2; back++) for (size_t s = 0; s < all; s++) {
        const size_t i = back ? all - 1 - s : s; const long x = (long)(i % n[0]), y = (long)(i / n[0] % n[1]), z = (long)(i / n[0] / n[1]);
        if (out->p[i] == 0.f) continue;
        for (int c = 0; c < 13; c++) {
            const int q = back ? 26 - c : c; const long dx = q % 3 - 1, dy = q / 3 % 3 - 1, dz = q / 9 - 1, X = x + dx, Y = y + dy, Z = z + dz;
            if (X < 0 || Y < 0 || Z < 0 || X >= (long)n[0] || Y >= (long)n[1] || Z >= (long)n[2]) { out->p[i] = 0.f; break; }
            const float d = AT(*out, ((size_t)Z * n[1] + (size_t)Y) * n[0] + (size_t)X) + sqrtf((float)(dx * dx + dy * dy + dz * dz));
            if (d < out->p[i]) out->p[i] = d;
        }
    }
}
bool folk_round(Mem *m, V3s at, Tris tris, float cell, float reach, float grow, unsigned threads, Mesh *out) {
    Mem own; Tri3s all = {0}; V3 lo = all.n ? at.p[0] : v3(1e9f, 1e9f, 1e9f), hi = v3(-1e9f, -1e9f, -1e9f); size_t n[3], cap = 0; Floats far = {0}, depth = {0}, field = {0};
    *out = (Mesh){0};
    mem_open(&own);
    for (size_t t = 0; t < tris.n; t++) { Tri3 x; for (int k = 0; k < 3; k++) { x.p[k] = AT(at, tris.p[t].v[k]); lo = lower(lo, x.p[k]); hi = upper(hi, x.p[k]); } PUSH(&own, all, x); }
    if (!all.n) { mem_close(&own); return false; }
    const float more = reach + 3.f * cell;
    lo = sub(lo, v3(more, more, more)); hi = add(hi, v3(more, more, more));
    for (int k = 0; k < 3; k++) n[k] = place((double)((hi.c[k] - lo.c[k]) / cell)) + 2;
    const size_t cells = n[0] * n[1] * n[2];
    if (cells > 40000000) { mem_close(&own); return false; }
    SIZED(&own, far, cells);
    FILL(far, reach + cell);
    Ids *by = mem_grow(&own, NULL, &cap, n[2], sizeof *by);
    for (size_t t = 0; t < all.n; t++) {
        const Tri3 *x = &all.p[t]; const float a = leastf(leastf(x->p[0].c[2], x->p[1].c[2]), x->p[2].c[2]) - reach - cell, b = mostf(mostf(x->p[0].c[2], x->p[1].c[2]), x->p[2].c[2]) + reach + cell;
        const size_t first = place((double)((a - lo.c[2]) / cell)), last = place((double)((b - lo.c[2]) / cell)) + 1;
        for (size_t z = first; z < last && z < n[2]; z++) PUSH(&own, by[z], (uint32_t)t);
    }
    Filling w = {&all, far.p, {n[0], n[1], n[2]}, lo, cell, reach + cell, by};
    share(n[2], 1, threads, fill_some, &w);
    // What can be come to from outside without passing within `reach` of anything is outside; all else is in it.
    Flags in = {0}; Ids walk = {0};
    SIZED(&own, in, cells);
    FILL(in, 1);
    PUSH(&own, walk, 0);
    in.p[0] = 0;
    while (walk.n) {
        const size_t i = walk.p[--walk.n], x = i % n[0], y = i / n[0] % n[1], z = i / n[0] / n[1];
#define GO(is, to) do { const size_t t_ = (to); if ((is) && AT(in, t_) && far.p[t_] > reach) { in.p[t_] = 0; PUSH(&own, walk, (uint32_t)t_); } } while (0)
        GO(x > 0, i - 1); GO(x + 1 < n[0], i + 1); GO(y > 0, i - n[0]); GO(y + 1 < n[1], i + n[0]); GO(z > 0, i - n[0] * n[1]); GO(z + 1 < n[2], i + n[0] * n[1]);
#undef GO
    }
    deep(&own, n, in.p, &depth);
    SIZED(&own, field, cells);
    // Back in by as far as it was gone round, but for what it is to stand off; evened out over its neighbours.
    const float back = (reach - grow) / cell;
    for (size_t i = 0; i < cells; i++) {
        const size_t x = i % n[0], y = i / n[0] % n[1], z = i / n[0] / n[1]; float sum = 2.f * depth.p[i], much = 2.f;
        if (x) { sum += depth.p[i - 1]; much += 1.f; }
        if (x + 1 < n[0]) { sum += depth.p[i + 1]; much += 1.f; }
        if (y) { sum += depth.p[i - n[0]]; much += 1.f; }
        if (y + 1 < n[1]) { sum += depth.p[i + n[0]]; much += 1.f; }
        if (z) { sum += depth.p[i - n[0] * n[1]]; much += 1.f; }
        if (z + 1 < n[2]) { sum += depth.p[i + n[0] * n[1]]; much += 1.f; }
        field.p[i] = (back - sum / much) * cell;
    }
    V3s points = {0}; Quads quads = {0}; Tris net = {0}; V3s up = {0};
    grow_net(&own, field, n, lo, cell, &points, &quads, threads);
    for (size_t i = 0; i < quads.n; i++) { const uint32_t *q = quads.p[i].v; PUSH(&own, net, (Tri){{q[0], q[1], q[2]}}); PUSH(&own, net, (Tri){{q[0], q[2], q[3]}}); }
    if (!net.n) { mem_close(&own); return false; }
    SIZED(&own, up, points.n);
    FILL(up, v3(0.f, 0.f, 0.f));
    for (size_t t = 0; t < net.n; t++) { const uint32_t *v = net.p[t].v; const V3 f = cross(sub(AT(points, v[1]), AT(points, v[0])), sub(AT(points, v[2]), AT(points, v[0]))); for (int k = 0; k < 3; k++) AT(up, v[k]) = add(AT(up, v[k]), f); }
    *out = mesh_of_tris(m, points, net);
    Data d = {.kind = OF_V3};
    d.v3 = (V3s){0};
    for (size_t c = 0; c < out->corners.n; c++) PUSH(m, d.v3, unit(AT(up, out->corners.p[c])));
    if (!mesh_set(m, out, "normal", BY_CORNER, &d)) give_up("a layer of another length");
    mem_close(&own);
    return true;
}
Mesh folk_few(Mem *m, const Mesh *of, size_t tris) {
    Mesh out;
    if (faces_of(of) <= tris || solid_fewer(m, of, tris, 0.f, &out)) return mesh_copy(m, of);
    return out;
}

static float roll(uint32_t *d) { *d = *d * 1664525u + 1013904223u; return (float)(*d >> 8) / 16777216.f; }
static float light_of(float x) { return x <= 0.04045f ? x / 12.92f : (float)pow(((double)x + 0.055) / 1.055, 2.4); }
FolkPic folk_strands(Mem *m, uint32_t side, float *mean) {
    Mem own; Bytes px[3] = {{0}}; Floats sum = {0}; FolkPic o = {.want = side}; uint32_t d = 9;
    mem_open(&own);
    SIZED(&own, sum, (size_t)side * side);
    FILL(sum, 0.f);
    // Locks of three widths, each darker at its sides and wandering a little on its way down; the picture goes on where it ends at either side.
    for (int width = 0; width < 3; width++) for (uint32_t k = 0; k < side >> (2 - width); k++) {
        const float x0 = roll(&d) * (float)side, wide_ = (float)side / (float)(12 << width) * (0.6f + 0.8f * roll(&d)), much = (roll(&d) - 0.45f) * 0.5f, wave = roll(&d) * 6.283f;
        for (uint32_t y = 0; y < side; y++) {
            const float t = 6.2831853f * (float)y / (float)side, x = x0 + 0.02f * (float)side * sinf(t + wave);
            for (float q = -wide_; q <= wide_; q += 1.f) { const float e = 1.f - fabsf(q) / wide_; const int64_t at = whole((double)floorf(x + q)); sum.p[(size_t)y * side + (size_t)(((at % side) + side) % side)] += much * e; }
        }
    }
    for (int k = 0; k < 3; k++) SIZED(&own, px[k], (size_t)side * side * 3);
    for (uint32_t y = 0; y < side; y++) for (uint32_t x = 0; x < side; x++) {
        const size_t i = (size_t)y * side + x; const float v = withinf(0.74f + 0.24f * sum.p[i], 0.42f, 1.f), right = sum.p[(size_t)y * side + (x + 1) % side];
        const V3 n = unit(v3(-(right - sum.p[i]) * 0.7f, 0.f, 1.f));
        for (int k = 0; k < 3; k++) { px[0].p[i * 3 + (size_t)k] = (uint8_t)(v * 255.f); px[1].p[i * 3 + (size_t)k] = (uint8_t)withinf((n.c[k] + 1.f) * 127.5f + 0.5f, 0.f, 255.f); }
        px[2].p[i * 3] = (uint8_t)(withinf(0.6f + 0.5f * v, 0.f, 1.f) * 255.f); px[2].p[i * 3 + 1] = 190; px[2].p[i * 3 + 2] = 0;
    }
    double all = 0.;
    for (size_t i = 0; i < px[0].n; i += 3) all += (double)light_of((float)px[0].p[i] / 255.f);
    *mean = (float)(all * 3. / (double)px[0].n);
    for (int k = 0; k < 3; k++) { Wrong w; const PngAsk ask = {.wide = side, .high = side, .kind = PNG_RGB, .bits = 8, .how = PNG_QUICK, .srgb = k == 0}; if (!png_write(m, &ask, px[k].p, px[k].n, &o.png[k], &w)) give_up("a picture that cannot be written"); }
    mem_close(&own);
    return o;
}
