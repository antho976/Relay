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
        for (size_t j = y0; j < y1; j++) for (size_t k = x0; k < x1; k++) {
            const uint8_t *p = s->px[j * s->w + k].c;
            for (int q = 0; q < 3; q++) c[q] += (uint64_t)p[q] * p[3];
            a += p[3];
        }
        uint64_t n = (x1 - x0) * (y1 - y0);
        s->to[i] = a ? (Rgba){{(uint8_t)(c[0] / a), (uint8_t)(c[1] / a), (uint8_t)(c[2] / a), (uint8_t)(a / (n ? n : 1))}} : (Rgba){{0}};
    }
}
Rgbas plate_shrink(Mem *m, size_t w, size_t h, const Rgba *px, const size_t to[2], unsigned threads) {
    Rgbas out = {0};
    SIZED(m, out, to[0] * to[1]);
    if (to[0] == w && to[1] == h) copy(out.p, px, out.n * sizeof *px);
    else share(out.n, 512, threads, shrink_some, &(Shrink){w, h, to[0], to[1], px, out.p});
    return out;
}
bool plate_read(Mem *m, const void *file, size_t n, size_t side, unsigned threads, PlateOf *out, const char **why) {
    Mem own;
    mem_open(&own);
    Picture p;
    *out = (PlateOf){0};
    bool good = look_picture(&own, file, n, &p, why);
    if (!good) *why = ask_say(m, "%s", *why);
    else if (p.wide < 16 || p.high < 16) { *why = ask_say(m, "the picture is %zu x %zu pixels: too small to compare", p.wide, p.high); good = false; }
    else {
        float k = mostf((float)(p.wide > p.high ? p.wide : p.high) / (float)side, 1.f);
        size_t to[2] = {place((double)roundf((float)p.wide / k)), place((double)roundf((float)p.high / k))};
        for (int i = 0; i < 2; i++) if (!to[i]) to[i] = 1;
        *out = (PlateOf){to[0], to[1], plate_shrink(m, p.wide, p.high, p.px, to, threads), (float)p.wide / (float)to[0]};
    }
    mem_close(&own);
    return good;
}
