// The pictures of all a crowd wears laid together on one sheet, so that a hundred people are one material. Each keeps its own layout and only comes to
// lie somewhere else; what it is drawn with there is as fine as its place is large (folk/in.h).
#include <stdio.h>
#include "file/png.h"
#include "folk/in.h"

#define LEAST 64u
typedef struct { uint32_t of, side; } Lot;
LIST(Lot, Lots);
/// Where the `at`th square of the smallest size lies, counted along a curve that fills each larger square before it goes on.
static void curve(uint32_t at, uint32_t *x, uint32_t *y) { *x = *y = 0; for (int i = 0; i < 16; i++) { *x |= (at >> (2 * i) & 1) << i; *y |= (at >> (2 * i + 1) & 1) << i; } }
static float light(uint8_t c) { const float x = (float)c / 255.f; return x <= 0.04045f ? x / 12.92f : powf((x + 0.055f) / 1.055f, 2.4f); }
static uint8_t seen(float x) { x = withinf(x, 0.f, 1.f); return (uint8_t)((x <= 0.0031308f ? x * 12.92f : 1.055f * powf(x, 1.f / 2.4f) - 0.055f) * 255.f + 0.5f); }

typedef struct { const Png *from; const Lot *lot; uint32_t x, y, side; unsigned each; int what; uint8_t *to; const float *lit; } Laying;
/// One picture onto its place: the mean of all that falls on each pixel, of light for a colour and of ways for normals.
static void lay_some(void *of, size_t from, size_t end) {
    const Laying *w = of; const unsigned have = png_channels(w->from->kind);
    for (size_t row = from; row < end; row++) for (uint32_t col = 0; col < w->lot->side; col++) {
        const uint32_t n = w->from->wide / w->lot->side ? w->from->wide / w->lot->side : 1, up = w->lot->side / w->from->wide ? w->lot->side / w->from->wide : 1; float sum[4] = {0.f}, all = 0.f, bare[3] = {0.f};
        for (uint32_t j = 0; j < n; j++) for (uint32_t i = 0; i < n; i++) {
            const size_t y = w->from->wide >= w->lot->side ? row * n + j : row / up, x = w->from->wide >= w->lot->side ? col * n + i : col / up; const uint8_t *p = SPAN(w->from->px, y * w->from->row + x * have, have);
            const float a = have == 4 ? (float)p[3] / 255.f : 1.f;
            // What is not there has no say in the colour of what is, unless none is there.
            for (unsigned k = 0; k < 3; k++) { const uint8_t c = p[have < 3 ? 0 : k]; const float v = w->what == 0 ? w->lit[c] : (float)c; sum[k] += v * a; bare[k] += v; }
            sum[3] += a; all += 1.f;
        }
        uint8_t *to = w->to + ((size_t)(w->y + row) * w->side + w->x + col) * w->each; float c[3];
        for (int k = 0; k < 3; k++) c[k] = sum[3] > 1e-4f ? sum[k] / sum[3] : bare[k] / all;
        if (w->what == 1) { V3 v = unit(v3(c[0] / 127.5f - 1.f, c[1] / 127.5f - 1.f, c[2] / 127.5f - 1.f)); if (len(v) < 0.5f) v = v3(0.f, 0.f, 1.f); for (int k = 0; k < 3; k++) c[k] = (v.c[k] + 1.f) * 127.5f; }
        for (int k = 0; k < 3; k++) to[k] = w->what == 0 ? seen(c[k]) : (uint8_t)withinf(c[k] + 0.5f, 0.f, 255.f);
        // A mask seen from farther off keeps as much of what it hides as it had: thin hair does not go with the size of its picture.
        if (w->each == 4) to[3] = (uint8_t)withinf(sum[3] / all * (1.f + 0.18f * log2f((float)n)) * 255.f + 0.5f, 0.f, 255.f);
    }
}
bool folk_sheet(Mem *m, FolkPics of, uint32_t most_, bool masked, unsigned threads, FolkSheet *out, const char **why) {
    Mem own; Lots lots = {0}; uint64_t cells = 1; uint32_t side = most_; float lit[256];
    mem_open(&own);
    *out = (FolkSheet){0};
    for (int i = 0; i < 256; i++) lit[i] = light((uint8_t)i);
    for (size_t i = 0; i < of.n; i++) { uint32_t s = LEAST; while (s < of.p[i].want && s < most_) s *= 2; PUSH(&own, lots, ((Lot){(uint32_t)i, s})); }
#define CELLS() do { cells = 1; for (size_t i = 0; i < lots.n; i++) cells += (uint64_t)(lots.p[i].side / LEAST) * (lots.p[i].side / LEAST); } while (0)
    // Where it is too much, the largest gives way first, the last of them before the first.
    for (;;) {
        CELLS();
        if (cells <= (uint64_t)(most_ / LEAST) * (most_ / LEAST)) break;
        size_t big = 0;
        for (size_t i = 1; i < lots.n; i++) if (lots.p[i].side >= lots.p[big].side) big = i;
        if (!lots.n || lots.p[big].side <= LEAST) { *why = rig_words(m, "a sheet of %u pixels is too small for the pictures of %zu pieces: size=4096, or fewer pieces", most_, of.n); mem_close(&own); return false; }
        lots.p[big].side /= 2;
    }
    while (side > 4 * LEAST && cells <= (uint64_t)(side / 2 / LEAST) * (side / 2 / LEAST)) { bool fits = true; for (size_t i = 0; i < lots.n; i++) fits &= lots.p[i].side <= side / 2; if (!fits) break; side /= 2; }
    for (size_t i = 1; i < lots.n; i++) for (size_t k = i; k && lots.p[k].side > lots.p[k - 1].side; k--) { const Lot x = lots.p[k]; lots.p[k] = lots.p[k - 1]; lots.p[k - 1] = x; }
    SIZED(m, out->spots, of.n);
    out->side = side;
    Ids where = {0}; uint32_t at = 0;
    for (size_t i = 0; i < lots.n; i++) {
        uint32_t x, y; const uint32_t n = lots.p[i].side / LEAST;
        curve(at, &x, &y);
        at += n * n;
        PUSH(&own, where, x * LEAST); PUSH(&own, where, y * LEAST);
        out->spots.p[lots.p[i].of] = (FolkSpot){(float)lots.p[i].side / (float)side, {{(float)(x * LEAST) / (float)side, 1.f - (float)(y * LEAST + lots.p[i].side) / (float)side}}};      // v goes up, a picture's rows down
    }
    uint32_t wx, wy;
    curve(at, &wx, &wy);
    out->white = (V2){{((float)(wx * LEAST) + 32.f) / (float)side, 1.f - ((float)(wy * LEAST) + 32.f) / (float)side}};
    for (int what = 0; what < 3; what++) {
        const unsigned each = what == 0 && masked ? 4 : 3; Bytes px = {0}; Wrong w;
        SIZED(&own, px, (size_t)side * side * each);
        for (size_t i = 0; i < (size_t)side * side; i++) for (unsigned k = 0; k < each; k++) px.p[i * each + k] = what == 0 ? (k == 3 ? 0 : 128) : what == 1 ? (k == 2 ? 255 : 128) : (uint8_t)(k == 0 ? 255 : k == 1 ? 200 : 0);
        for (uint32_t y = 0; what == 0 && y < LEAST; y++) memset(SPAN(px, ((size_t)(wy * LEAST + y) * side + wx * LEAST) * each, LEAST * each), 255, LEAST * each);
        for (size_t i = 0; i < lots.n; i++) {
            const Bytes *file = &AT(of, lots.p[i].of).png[what]; Mem one; Png pic;
            if (!file->n) continue;
            mem_open(&one);
            if (!png_read(&one, file->p, file->n, true, &pic, &w) || pic.wide != pic.high || pic.wide % (pic.wide < lots.p[i].side ? pic.wide : lots.p[i].side) || lots.p[i].side % (pic.wide < lots.p[i].side ? pic.wide : lots.p[i].side)) { mem_close(&one); *why = "a picture of a piece that is no square one of a power of two"; mem_close(&own); return false; }
            Laying lay = {&pic, &lots.p[i], where.p[2 * i], where.p[2 * i + 1], side, each, what, px.p, lit};
            share(lots.p[i].side, 16, threads, lay_some, &lay);
            mem_close(&one);
        }
        // How light it is, over what is painted.
        double sum = 0., all = 0.;
        for (size_t i = 0; i < lots.n && !what; i++) for (uint32_t y = 0; y < lots.p[i].side; y += 4) for (uint32_t x = 0; x < lots.p[i].side; x += 4) { const uint8_t *p = SPAN(px, ((size_t)(where.p[2 * i + 1] + y) * side + where.p[2 * i] + x) * each, each); const double a = each == 4 ? p[3] / 255. : 1.; sum += a * (double)(0.2126f * lit[p[0]] + 0.7152f * lit[p[1]] + 0.0722f * lit[p[2]]); all += a; }
        if (!what) out->mean = all > 0. ? (float)(sum / all) : 0.f;
        const PngAsk ask = {.wide = side, .high = side, .kind = each == 4 ? PNG_RGBA : PNG_RGB, .bits = 8, .how = PNG_SMALL, .srgb = what == 0};
        if (!png_write(m, &ask, px.p, px.n, &out->png[what], &w)) { *why = "a sheet that cannot be written"; mem_close(&own); return false; }
        MEM_SIFT(&own, MEM_ROOT(lots), MEM_ROOT(where));
    }
    mem_close(&own);
    return true;
}

bool folk_mean(Mem *m, const Bytes *png, const Mesh *mesh, Flags on, D3 *out, D3s *each) {
    const Layer *uv = mesh_layer(mesh, "uv"); Mem own; Png pic; Wrong w; double sum[3] = {0.}, all = 0.;
    if (!uv || uv->data.kind != OF_V2 || !png->n) return false;
    mem_open(&own);
    if (png_read(&own, png->p, png->n, true, &pic, &w)) {
        const unsigned have = png_channels(pic.kind);
        for (size_t f = 0; f < faces_of(mesh); f++) {
            const uint32_t c = mesh->from.p[f]; double here[4] = {0.};
            if (each) PUSH(m, *each, d3(.4, .4, .4));
            if (!AT(on, f) || mesh->from.p[f + 1] - c < 3) continue;
            const V2 a = AT(uv->data.v2, c), b = AT(uv->data.v2, c + 1), d = AT(uv->data.v2, c + 2); const double by = (double)len(face_way(mesh, f));
            for (int k = 0; k < 6; k++) {
                static const float S[6][2] = {{.33f, .33f}, {.1f, .1f}, {.8f, .1f}, {.1f, .8f}, {.45f, .45f}, {.2f, .4f}};
                const float u = a.c[0] + (b.c[0] - a.c[0]) * S[k][0] + (d.c[0] - a.c[0]) * S[k][1], v = a.c[1] + (b.c[1] - a.c[1]) * S[k][0] + (d.c[1] - a.c[1]) * S[k][1];
                const size_t x = place((double)withinf(u - floorf(u), 0.f, 0.9999f) * pic.wide), y = place((double)withinf(1.f - (v - floorf(v)), 0.f, 0.9999f) * pic.high); const uint8_t *p = SPAN(pic.px, y * pic.row + x * have, have);
                const double much = by * (have == 4 ? p[3] / 255. : 1.);
                for (unsigned i = 0; i < 3; i++) { const double x_ = (double)light(p[have < 3 ? 0 : i]) * much; sum[i] += x_; here[i] += x_; }
                all += much; here[3] += much;
            }
            if (each && here[3] > 0.) each->p[f] = d3(here[0] / here[3], here[1] / here[3], here[2] / here[3]);
        }
    }
    mem_close(&own);
    if (!(all > 0.)) return false;
    *out = d3(sum[0] / all, sum[1] / all, sum[2] / all);
    return true;
}
