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
enum { FEW = 6 };
static uint32_t least_n(uint32_t a, uint32_t b) { return a < b ? a : b; }
static uint32_t threes(uint32_t n) { return n < 3 ? 0 : n <= FEW ? n * (n - 1) * (n - 2) / 6 : n - 2; }
/// The faces round each point that is in more than one place of its paper.
static void edges(Mem *own, const Painting *p, const V2s *at, Paper *o) {
    const Mesh *b = p->body; Ids many = {0};
    SIZED(own, many, b->at.n);
    FILL(many, 0u);
    for (size_t i = 0; i < b->corners.n; i++) { const V2 a = AT(o->uv, AT(b->corners, i)), c = AT(*at, i); if (fabsf(a.c[0] - c.c[0]) + fabsf(a.c[1] - c.c[1]) > 1e-5f) AT(many, AT(b->corners, i)) = 1; }
    size_t all = 0;
    for (size_t i = 0; i < many.n; i++) all += many.p[i];
    if (!all) return;
    SIZED(p->m, o->first, b->at.n + 1);
    FILL(o->first, 0u);
    for (size_t f = 0; f + 1 < b->from.n; f++) for (uint32_t c = AT(b->from, f); c < AT(b->from, f + 1); c++) { const uint32_t v = AT(b->corners, c); if (many.p[v]) AT(o->first, v + 1) += threes(AT(b->from, f + 1) - AT(b->from, f)); }
    for (size_t i = 0; i < b->at.n; i++) AT(o->first, i + 1) += AT(o->first, i);
    SIZED(p->m, o->edge, AT(o->first, b->at.n));
    Ids put = {0};
    SIZED(own, put, b->at.n);
    for (size_t i = 0; i < b->at.n; i++) put.p[i] = AT(o->first, i);
    // Any three corners of a face: whoever cut it in triangles since did it by a line of its own.
    for (size_t f = 0; f + 1 < b->from.n; f++) {
        const uint32_t from = AT(b->from, f), n = AT(b->from, f + 1) - from; const bool all_ = n <= FEW;
        for (uint32_t i = 0; i < (all_ ? n : 1); i++) for (uint32_t j = i + 1; j < n; j++) for (uint32_t k = j + 1; k < (all_ ? n : least_n(j + 2, n)); k++) {
            const uint32_t c[3] = {from + i, from + j, from + k}; PaperFace one;
            for (int q = 0; q < 3; q++) { one.v[q] = AT(b->corners, c[q]); one.at[q] = AT(*at, c[q]); }
            for (uint32_t q = 0; q < n; q++) { const uint32_t v = AT(b->corners, from + q); if (many.p[v]) AT(o->edge, AT(put, v)++) = one; }
        }
    }
}
void printed_ready(const Painting *p, Paper *paper) {
    LIST(const PrintAsk *, Asks);
    Asks all = {0}; Mem own;
    mem_open(&own);
    for (size_t i = 0; i < p->named.n; i++) if (p->named.p[i]->is == F_ABOVE && ((const What *)p->named.p[i]->what)->is == STUFF_PRINT) PUSH(&own, all, (const PrintAsk *)(const void *)p->named.p[i]->what);
    for (size_t i = 0; i < p->coats.n; i++) { const Paint *c = &p->coats.p[i]->color; if (c->is == PAINT_SCAN && ((const What *)c->scan)->is == STUFF_PRINT) PUSH(&own, all, (const PrintAsk *)c->scan); }
    const Layer *l = p->body ? mesh_layer(p->body, "uv") : NULL;
    if (all.n && l && l->by == BY_CORNER && l->data.kind == OF_V2 && l->data.v2.n == p->body->corners.n) {
        SIZED(p->m, paper->uv, p->body->at.n);
        FILL(paper->uv, ((V2){{-1.f, -1.f}}));
        for (size_t i = 0; i < p->body->corners.n; i++) AT(paper->uv, AT(p->body->corners, i)) = l->data.v2.p[i];
        edges(&own, p, &l->data.v2, paper);
    }
    share(all.n, 1, p->threads, draw_some, &(Drawing){all.p, p->px});
    mem_close(&own);
}
/// Where the three points of a place are, on the paper of the face it is on.
static void corners_at(const Paper *p, const Round *r, V2 out[3]) {
    for (int k = 0; k < 3; k++) out[k] = AT(p->uv, r->v[k]);
    if (!p->first.n) return;
    for (int k = 0; k < 3; k++) for (uint32_t i = AT(p->first, r->v[k]); i < AT(p->first, r->v[k] + 1); i++) {
        const PaperFace *f = &AT(p->edge, i); int has = 0; V2 at[3];
        for (int a = 0; a < 3; a++) for (int c = 0; c < 3; c++) if (f->v[c] == r->v[a]) { at[a] = f->at[c]; has++; break; }
        if (has == 3) { copy(out, at, sizeof at); return; }
    }
}
static V2 paper_at(const Paper *p, const Batch *b, size_t i) {
    const Round *r = &AT(b->of, i); V2 o = {{0.f, 0.f}}, all[3];
    corners_at(p, r, all);
    for (int k = 0; k < 3; k++) { const V2 at = all[k]; if (at.c[0] < 0.f) return (V2){{-1.f, -1.f}}; for (int c = 0; c < 2; c++) o.c[c] += at.c[c] * r->w[k]; }
    return o;
}
static LithoDot dot_at(const LithoPic *p, const Paper *uv, const PrintAsk *a, const Batch *b, size_t i) { const V2 at = paper_at(uv, b, i); return litho_at(p, withinf(at.c[0], -1.f, 1.f), withinf(at.c[1], -1.f, 1.f), b->px / mostf((float)a->of->size.c[1], 1e-6f)); }
void printed_run(const Paper *uv, const PrintAsk *a, Batch *b, Floats out) {
    const LithoPic *p = pic_of(a, b->px); const bool any = uv && p && b->of.n >= b->p.n; const float usual = p ? litho_mean(p).c[3] : 0.f;
    for (size_t i = 0; i < out.n; i++) out.p[i] = any ? dot_at(p, uv, a, b, i).c[3] : usual;
}
void printed_color(const Paper *uv, const PrintAsk *a, Batch *b, V3s out) {
    const LithoPic *p = pic_of(a, b->px); const bool any = uv && p && b->of.n >= b->p.n; const LithoDot usual = p ? litho_mean(p) : (LithoDot){{.6f, .55f, .45f, 1.f}};
    for (size_t i = 0; i < out.n; i++) { const LithoDot d = any ? dot_at(p, uv, a, b, i) : usual; out.p[i] = v3(d.c[0], d.c[1], d.c[2]); }
}
