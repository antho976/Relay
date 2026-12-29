// A picture read for looking at: `Plate` of src/review/cut.rs.
#include "review/cut.h"

typedef struct { size_t w, h, tw, th; const Rgba *px; Rgba *to; } Shrink;
static void shrink_some(void *of, size_t from, size_t to) {
    const Shrink *s = of;
    for (size_t i = from; i < to; i++) {
        size_t x = i % s->tw, y = i / s->tw, x0 = x * s->w / s->tw, x1 = ((x + 1) * s->w + s->tw - 1) / s->tw, y0 = y * s->h / s->th, y1 = ((y + 1) * s->h + s->th - 1) / s->th;
        uint64_t c[3] = {0}, a = 0;
        if (x1 > s->w) x1 = s->w;
        if (y1 > s->h) y1 = s->h;
        // A row at a time in small numbers, which go many at once: what a row of 60000 pixels adds up to is still one.
        for (size_t j = y0; j < y1; j++) for (size_t k = x0; k < x1; k += 60000) {
            const Rgba *p = s->px + j * s->w + k;
            uint32_t some[4] = {0};
            for (size_t i_ = 0, n = x1 - k < 60000 ? x1 - k : 60000; i_ < n; i_++) { const uint32_t by = p[i_].c[3]; some[0] += p[i_].c[0] * by; some[1] += p[i_].c[1] * by; some[2] += p[i_].c[2] * by; some[3] += by; }
            for (int q = 0; q < 3; q++) c[q] += some[q];
            a += some[3];
        }
        uint64_t n = (x1 - x0) * (y1 - y0);
        s->to[i] = a ? (Rgba){{(uint8_t)(c[0] / a), (uint8_t)(c[1] / a), (uint8_t)(c[2] / a), (uint8_t)(a / (n ? n : 1))}} : (Rgba){{0}};
    }
}
Rgbas snap_shrink(Mem *m, size_t w, size_t h, const Rgba *px, const size_t to[2], unsigned threads) {
    Rgbas out = {0};
    SIZED(m, out, to[0] * to[1]);
    if (to[0] == w && to[1] == h) copy(out.p, px, out.n * sizeof *px);
    else share(out.n, 512, threads, shrink_some, &(Shrink){w, h, to[0], to[1], px, out.p});
    return out;
}
/// The most pixels a way that are held beside the smaller picture: sixteen megabytes.
enum { WHOLE = 2048 };
bool snap_read(Mem *m, const void *file, size_t n, size_t side, unsigned threads, PlateOf *out, const char **why) { return snap_whole(m, file, n, side, threads, out, NULL, why); }
bool snap_whole(Mem *m, const void *file, size_t n, size_t side, unsigned threads, PlateOf *out, PlateOf *whole, const char **why) {
    Mem own;
    mem_open(&own);
    Picture p;
    *out = (PlateOf){0};
    if (whole) *whole = (PlateOf){0};
    bool good = look_picture(&own, file, n, &p, why);
    if (!good) *why = ask_say(m, "%s", *why);
    else if (p.wide < 16 || p.high < 16) { *why = ask_say(m, "the picture is %zu x %zu pixels: too small to compare", p.wide, p.high); good = false; }
    else {
        float k = mostf((float)(p.wide > p.high ? p.wide : p.high) / (float)side, 1.f);
        size_t to[2] = {place((double)roundf((float)p.wide / k)), place((double)roundf((float)p.high / k))};
        for (int i = 0; i < 2; i++) if (!to[i]) to[i] = 1;
        *out = (PlateOf){to[0], to[1], snap_shrink(m, p.wide, p.high, p.px, to, threads), (float)p.wide / (float)to[0]};
        if (whole && k > 1.f && p.wide <= WHOLE && p.high <= WHOLE) *whole = (PlateOf){p.wide, p.high, snap_shrink(m, p.wide, p.high, p.px, (size_t[2]){p.wide, p.high}, threads), 1.f};
    }
    mem_close(&own);
    return good;
}
