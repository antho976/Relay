// The pictures of a set in one: each once, what is clear round them left out, close by each other. See deck.h.
#include "render/material.h"
#include "sheet2d/deck.h"

enum { MOST = 8192 };                    // pixels a side: what every card of today takes, phones too
static bool there(const RenderPixel *p) { return p->c[3] >= .5f / 255.f; }
static void cut(DeckCell *c) {
    const size_t w = c->size[0], h = c->size[1];
    size_t lo[2] = {w, h}, hi[2] = {0, 0};
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) if (there(&AT(c->pic.px, y * w + x))) {
        if (x < lo[0]) lo[0] = x;
        if (y < lo[1]) lo[1] = y;
        if (x >= hi[0]) hi[0] = x + 1;
        if (y >= hi[1]) hi[1] = y + 1;
    }
    // One with nothing in it is a single clear pixel.
    const bool none = !hi[0];
    for (int k = 0; k < 2 && none; k++) lo[k] = 0, hi[k] = 1;
    for (int k = 0; k < 2; k++) c->off[k] = lo[k], c->cut[k] = hi[k] - lo[k];
}
static bool alike(const DeckCell *a, const DeckCell *b) {
    for (int k = 0; k < 2; k++) if (a->cut[k] != b->cut[k]) return false;
    if (!a->normal.px.n != !b->normal.px.n) return false;
    for (size_t y = 0; y < a->cut[1]; y++) for (size_t x = 0; x < a->cut[0]; x++) {
        const size_t i = (a->off[1] + y) * a->size[0] + a->off[0] + x, j = (b->off[1] + y) * b->size[0] + b->off[0] + x;
        if (memcmp(AT(a->pic.px, i).c, AT(b->pic.px, j).c, sizeof(RenderPixel))) return false;
        if (a->normal.px.n && memcmp(AT(a->normal.px, i).c, AT(b->normal.px, j).c, sizeof(RenderPixel))) return false;
    }
    return true;
}
/// Rows, the tallest first: how high all comes to be at such a width; the places too where `set` is said.
static size_t shelved(DeckCells *c, const Ids *order, size_t gap, size_t wide_, bool set) {
    size_t x = gap, y = gap, tall = 0;
    for (size_t i = 0; i < order->n; i++) {
        DeckCell *q = &AT(*c, order->p[i]);
        if (x > gap && x + q->cut[0] + gap > wide_) { x = gap; y += tall + gap; tall = 0; }
        if (set) q->at[0] = x, q->at[1] = y;
        x += q->cut[0] + gap;
        if (q->cut[1] > tall) tall = q->cut[1];
    }
    return y + tall + gap;
}
static size_t by_four(size_t n) { return (n + 3) / 4 * 4; }                  // block compression goes by fours
const char *deck_pack(Mem *m, DeckCells *c, size_t gap, bool trim, size_t size[2]) {
    Ids order = {0};
    size_t area = 0, widest = 1;
    for (size_t i = 0; i < c->n; i++) {
        DeckCell *q = &c->p[i];
        q->as = i;
        if (trim) cut(q); else for (int k = 0; k < 2; k++) q->off[k] = 0, q->cut[k] = q->size[k];
        for (size_t k = 0; k < i && trim && q->as == i; k++) if (c->p[k].as == k && alike(q, &c->p[k])) q->as = k;
        if (q->as != i) continue;
        size_t at = order.n;
        PUSH(m, order, (uint32_t)i);
        for (; trim && at; at--) {
            const DeckCell *o = &c->p[order.p[at - 1]];
            if (o->cut[1] > q->cut[1] || (o->cut[1] == q->cut[1] && o->cut[0] >= q->cut[0])) break;
            order.p[at] = order.p[at - 1];
            order.p[at - 1] = (uint32_t)i;
        }
        area += (q->cut[0] + gap) * (q->cut[1] + gap);
        if (q->cut[0] > widest) widest = q->cut[0];
    }
    size_t best = 0, least_ = SIZE_MAX;
    if (!trim && order.n) {
        // In rows, as near a square as they come.
        size_t cols = place(ceil(sqrt((double)order.n * (double)c->p[0].size[1] / (double)c->p[0].size[0])));
        cols = cols < 1 ? 1 : cols > order.n ? order.n : cols;
        best = by_four(cols * (widest + gap) + gap);
    }
    for (size_t w = by_four(widest + 2 * gap); trim && w <= MOST; w += w < 1024 ? 4 : 32) {
        if (w * MOST < area) continue;
        const size_t h = by_four(shelved(c, &order, gap, w, false)), long_ = w > h ? w : h;
        if (h > MOST) continue;
        // The least room, and of about as much the more square.
        const size_t cost = w * h + w * h / 16 * (long_ * 4 / (w + h));
        if (cost < least_) { least_ = cost; best = w; }
        if (w > 4 * h) break;
    }
    if (best) { size[0] = best; size[1] = by_four(shelved(c, &order, gap, best, true)); }
    for (size_t i = 0; i < c->n; i++) { DeckCell *q = &c->p[i]; for (int k = 0; k < 2; k++) q->at[k] = c->p[q->as].at[k]; }
    return best && size[0] <= MOST && size[1] <= MOST ? NULL : "the pictures do not fit into one of 8192 by 8192 pixels";
}

static uint8_t byte(float x) { return (uint8_t)(withinf(x, 0.f, 1.f) * 255.f + .5f); }
typedef struct { const DeckCells *c; const size_t *size; Bytes *out; bool normals; } Sheet_;
static void one(void *of, size_t from, size_t to) {
    const Sheet_ *s = of;
    for (size_t i = from; i < to; i++) {
        const DeckCell *q = &AT(*s->c, i);
        const Print *p = s->normals ? &q->normal : &q->pic;
        if (q->as != i || !p->px.n) continue;
        for (size_t y = 0; y < q->cut[1]; y++) for (size_t x = 0; x < q->cut[0]; x++) {
            const RenderPixel *o = &AT(p->px, (q->off[1] + y) * q->size[0] + q->off[0] + x);
            uint8_t *b = SPAN(*s->out, ((q->at[1] + y) * s->size[0] + q->at[0] + x) * 4, 4);
            const float a = withinf(o->c[3], 0.f, 1.f), by = a > 0.f ? 1.f / a : 0.f;
            b[3] = byte(a);
            for (int k = 0; k < 3 && b[3]; k++) b[k] = byte(s->normals ? o->c[k] * by : material_to_srgb(withinf(o->c[k] * by, 0.f, 1.f)));
        }
    }
}
Bytes deck_sheet(Mem *m, const DeckCells *c, const size_t size[2], bool hard, bool normals, unsigned threads) {
    const size_t w = size[0], h = size[1];
    Bytes out = {0}, was = {0};
    SIZED(m, out, w * h * 4);
    FILL(out, 0);
    share(c->n, 1, threads, one, &(Sheet_){c, size, &out, normals});
    if (hard) return out;
    Mem own;
    mem_open(&own);
    SIZED(&own, was, out.n);
    // What is clear has the colour of what is next to it, or a filter between the two would draw a dark edge.
    for (int pass = 0; pass < 4; pass++) {
        copy(was.p, out.p, out.n);
        for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
            const uint8_t *q = &was.p[(y * w + x) * 4];
            unsigned sum[3] = {0}, n = 0;
            if (q[3] || q[0] || q[1] || q[2]) continue;
            for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
                const int64_t nx = (int64_t)x + i, ny = (int64_t)y + j;
                if (nx < 0 || ny < 0 || nx >= (int64_t)w || ny >= (int64_t)h) continue;
                const uint8_t *o = &AT(was, ((size_t)ny * w + (size_t)nx) * 4);
                if (!(o[3] || o[0] || o[1] || o[2])) continue;
                for (int k = 0; k < 3; k++) sum[k] += o[k];
                n++;
            }
            for (int k = 0; k < 3 && n; k++) out.p[(y * w + x) * 4 + (size_t)k] = (uint8_t)(sum[k] / n);
        }
    }
    mem_close(&own);
    return out;
}
Bytes deck_png(Mem *m, const Bytes *rgba, const size_t size[2]) {
    Bytes out = {0};
    Wrong w;
    if (!png_write(m, &(PngAsk){.wide = (uint32_t)size[0], .high = (uint32_t)size[1], .kind = PNG_RGBA, .bits = 8, .how = PNG_SMALL, .srgb = true}, rgba->p, rgba->n, &out, &w)) give_up(w.why);
    return out;
}
