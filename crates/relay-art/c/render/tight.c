// A picture held in less room than four bytes a pixel, every pixel of it as it was and still read by itself. Of each eight by eight the least of each
// channel is kept and how much each pixel is over it, in as few bits as that takes; green and blue by how much they are over red where that takes fewer.
// A painted thing's three pictures come to a third, and a street of them is most of what a scene holds.
#include "render/material.h"

enum { SIDE = 1 << PICTURE_CELL, ALL = SIDE * SIDE };
/// How one cell lies: the least of each channel, the bits of each, and whether green and blue are over red.
typedef struct { uint8_t least[4], bits[4]; bool over; } Cell;
static uint8_t bits_of(int most_) { uint8_t n = 0; while (most_) { n++; most_ >>= 1; } return n; }
/// The pixels of a cell; past the picture's edge the last one there is, which takes no room.
static void cell_in(const Picture *p, size_t cx, size_t cy, Rgba out[ALL]) {
    const size_t wide = p->wide - cx * SIDE < SIDE ? p->wide - cx * SIDE : SIDE, high = p->high - cy * SIDE < SIDE ? p->high - cy * SIDE : SIDE;
    for (size_t y = 0; y < SIDE; y++) {
        const Rgba *row = p->px + (cy * SIDE + (y < high ? y : high - 1)) * p->wide + cx * SIDE;
        for (size_t x = 0; x < SIDE; x++) out[y * SIDE + x] = row[x < wide ? x : wide - 1];
    }
}
static Cell cell_of(Rgba px[ALL]) {
    Cell o = {0};
    int lo[4] = {255, 255, 255, 255}, hi[4] = {0}, less[2] = {127, 127}, more[2] = {-128, -128};
    for (int i = 0; i < ALL; i++) {
        const uint8_t *c = px[i].c;
        for (int k = 0; k < 4; k++) { lo[k] = c[k] < lo[k] ? c[k] : lo[k]; hi[k] = c[k] > hi[k] ? c[k] : hi[k]; }
        for (int k = 0; k < 2; k++) { const int d = (int8_t)(uint8_t)(c[k + 1] - c[0]); less[k] = d < less[k] ? d : less[k]; more[k] = d > more[k] ? d : more[k]; }
    }
    for (int k = 0; k < 4; k++) { o.least[k] = (uint8_t)lo[k]; o.bits[k] = bits_of(hi[k] - lo[k]); }
    const uint8_t g = bits_of(more[0] - less[0]), b = bits_of(more[1] - less[1]);
    if (g + b >= o.bits[1] + o.bits[2]) return o;
    o.over = true;
    o.least[1] = (uint8_t)less[0]; o.least[2] = (uint8_t)less[1];
    o.bits[1] = g; o.bits[2] = b;
    for (int i = 0; i < ALL; i++) { px[i].c[1] = (uint8_t)(px[i].c[1] - px[i].c[0]); px[i].c[2] = (uint8_t)(px[i].c[2] - px[i].c[0]); }
    return o;
}
static uint32_t wide_of(const Cell *c) { return (uint32_t)(c->bits[0] + c->bits[1] + c->bits[2] + c->bits[3]); }
static uint32_t bytes_of(const Cell *c) { return PICTURE_HEAD + wide_of(c) * (ALL / 8); }
static void put(const Cell *c, const Rgba px[ALL], uint8_t *to) {
    memcpy(to, c->least, 4);
    to[4] = (uint8_t)(c->bits[0] | c->bits[1] << 4);
    to[5] = (uint8_t)(c->bits[2] | c->bits[3] << 4);
    to[6] = c->over;
    to[7] = (uint8_t)wide_of(c);
    to += PICTURE_HEAD;
    uint64_t hold = 0;
    uint32_t held = 0;
    for (int i = 0; i < ALL; i++) for (int k = 0; k < 4; k++) {
        hold |= (uint64_t)(uint8_t)(px[i].c[k] - c->least[k]) << held;
        for (held += c->bits[k]; held >= 8; held -= 8, hold >>= 8) *to++ = (uint8_t)hold;
    }
}
typedef struct { const Picture *of; size_t across; Ids size; const Ids *at; uint8_t *to; } Tight;
static void sizes(void *of, size_t from, size_t to) {
    Tight *w = of;
    Rgba px[ALL];
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < w->across; x++) { cell_in(w->of, x, y, px); const Cell c = cell_of(px); AT(w->size, y * w->across + x) = bytes_of(&c); }
}
static void puts_(void *of, size_t from, size_t to) {
    Tight *w = of;
    Rgba px[ALL];
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < w->across; x++) { cell_in(w->of, x, y, px); const Cell c = cell_of(px); put(&c, px, w->to + AT(*w->at, y * w->across + x)); }
}
bool picture_tight(Mem *m, const Picture *of, unsigned threads, Picture *out) {
    const size_t across = (of->wide + SIDE - 1) / SIDE, down = (of->high + SIDE - 1) / SIDE, raw = of->wide * of->high * sizeof(Rgba);
    if (!of->px || raw < 1 << 16 || raw > UINT32_MAX / 2) return false;
    Mem own;
    mem_open(&own);
    Tight w = {.of = of, .across = across};
    SIZED(&own, w.size, across * down);
    share(down, 8, threads, sizes, &w);
    size_t all = 0;
    for (size_t i = 0; i < w.size.n; i++) all += w.size.p[i];
    const bool less = all + across * down * 4 < raw / 4 * 3;
    if (less) {
        Ids at = {0};
        Flags to = {0};
        SIZED(m, at, across * down);
        SIZED(m, to, all + 8);                       // a pixel is read with the seven bytes behind it
        for (size_t i = 0, k = 0; i < at.n; i++) { at.p[i] = (uint32_t)k; k += w.size.p[i]; }
        w.at = &at; w.to = to.p;
        share(down, 8, threads, puts_, &w);
        *out = (Picture){.wide = of->wide, .high = of->high, .cells = at.p, .bits = to.p};
    }
    mem_close(&own);
    return less;
}
const Rgba *picture_whole(Mem *m, const Picture *of) {
    if (of->px) return of->px;
    Rgbas px = {0};
    SIZED(m, px, of->wide * of->high);
    for (size_t y = 0; y < of->high; y++) for (size_t x = 0; x < of->wide; x++) px.p[y * of->wide + x] = picture_dot(of, x, y);
    return px.p;
}
size_t picture_bytes(const Picture *of) {
    if (of->px) return of->wide * of->high * sizeof(Rgba);
    const size_t n = ((of->wide + SIDE - 1) / SIDE) * ((of->high + SIDE - 1) / SIDE);
    const uint8_t *last = of->bits + of->cells[n - 1];
    return n * 4 + of->cells[n - 1] + PICTURE_HEAD + (size_t)last[7] * (ALL / 8) + 8;
}
