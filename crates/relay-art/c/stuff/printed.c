#include "stuff/printed.h"
#include "paint/bake.h"

static const LithoPic *pic_of(const PrintAsk *a, float px) {
    if (!a->kit->prints) return NULL;
    LithoWord words[16]; const size_t n = a->of->words.n < 16 ? a->of->words.n : 16;
    for (size_t i = 0; i < n; i++) words[i] = (LithoWord){a->of->words.p[i].p, a->of->words.p[i].n};
    const LithoAsk ask = {.kind = {a->of->kind.p, a->of->kind.n}, .words = {words, n, n}, .inks = a->of->inks, .size = a->of->size, .fold = a->of->fold, .seed = a->of->seed, .age = a->of->age};
    return litho_find(a->kit->prints, &ask, a->what.said, (double)px);
}
typedef struct { const PrintAsk **all; float px; } Drawing;
static void draw_some(void *of, size_t from, size_t to) { const Drawing *d = of; for (size_t i = from; i < to; i++) (void)pic_of(d->all[i], d->px); }
void printed_ready(const Painting *p, V2s *uv) {
    LIST(const PrintAsk *, Asks);
    Asks all = {0}; Mem own;
    mem_open(&own);
    for (size_t i = 0; i < p->named.n; i++) if (p->named.p[i]->is == F_ABOVE && ((const What *)p->named.p[i]->what)->is == STUFF_PRINT) PUSH(&own, all, (const PrintAsk *)(const void *)p->named.p[i]->what);
    for (size_t i = 0; i < p->coats.n; i++) { const Paint *c = &p->coats.p[i]->color; if (c->is == PAINT_SCAN && ((const What *)c->scan)->is == STUFF_PRINT) PUSH(&own, all, (const PrintAsk *)c->scan); }
    const Layer *l = p->body ? mesh_layer(p->body, "uv") : NULL;
    if (all.n && l && l->by == BY_CORNER && l->data.kind == OF_V2 && l->data.v2.n == p->body->corners.n) {
        SIZED(p->m, *uv, p->body->at.n);
        FILL(*uv, ((V2){{-1.f, -1.f}}));
        for (size_t i = 0; i < p->body->corners.n; i++) AT(*uv, AT(p->body->corners, i)) = l->data.v2.p[i];
    }
    share(all.n, 1, p->threads, draw_some, &(Drawing){all.p, p->px});
    mem_close(&own);
}
static V2 paper_at(const V2s *uv, const Batch *b, size_t i) {
    const Round *r = &AT(b->of, i); V2 o = {{0.f, 0.f}};
    for (int k = 0; k < 3; k++) { const V2 at = AT(*uv, r->v[k]); if (at.c[0] < 0.f) return (V2){{-1.f, -1.f}}; for (int c = 0; c < 2; c++) o.c[c] += at.c[c] * r->w[k]; }
    return o;
}
static LithoDot dot_at(const LithoPic *p, const V2s *uv, const PrintAsk *a, const Batch *b, size_t i) { const V2 at = paper_at(uv, b, i); return litho_at(p, withinf(at.c[0], -1.f, 1.f), withinf(at.c[1], -1.f, 1.f), b->px / mostf((float)a->of->size.c[1], 1e-6f)); }
void printed_run(const V2s *uv, const PrintAsk *a, Batch *b, Floats out) {
    const LithoPic *p = pic_of(a, b->px); const bool any = uv && p && b->of.n >= b->p.n; const float usual = p ? litho_mean(p).c[3] : 0.f;
    for (size_t i = 0; i < out.n; i++) out.p[i] = any ? dot_at(p, uv, a, b, i).c[3] : usual;
}
void printed_color(const V2s *uv, const PrintAsk *a, Batch *b, V3s out) {
    const LithoPic *p = pic_of(a, b->px); const bool any = uv && p && b->of.n >= b->p.n; const LithoDot usual = p ? litho_mean(p) : (LithoDot){{.6f, .55f, .45f, 1.f}};
    for (size_t i = 0; i < out.n; i++) { const LithoDot d = any ? dot_at(p, uv, a, b, i) : usual; out.p[i] = v3(d.c[0], d.c[1], d.c[2]); }
}
