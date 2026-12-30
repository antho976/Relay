// Numbers and colours between places, and how near another part is.
#include "brush/brush.h"
#include <float.h>

void brush_between(const D3s *at, const double *of, size_t many, size_t each, double sharp, V3s p, float *out) {
    for (size_t i = 0; i < p.n; i++) {
        double sum[4] = {0.}, all = 0.;
        size_t on = SIZE_MAX;
        for (size_t k = 0; k < at->n && k < many && on == SIZE_MAX; k++) {
            const D3 d = dsub(wide(p.p[i]), at->p[k]);
            const double far = ddot(d, d);
            if (far < 1e-16) { on = k; break; }
            const double w = pow(far, -.5 * sharp);
            all += w;
            for (size_t c = 0; c < each && c < 4; c++) sum[c] += w * of[k * each + c];
        }
        for (size_t c = 0; c < each && c < 4; c++) out[i * each + c] = (float)(on != SIZE_MAX ? of[on * each + c] : all > 0. && all < DBL_MAX ? sum[c] / all : 0.);
    }
}

BrushParts brush_parts(Mem *m, const Mesh *body, unsigned threads) {
    BrushParts o = {0};
    const Layer *l = mesh_layer(body, "part");
    if (!l || l->data.kind != OF_U32 || l->data.u32.n < faces_of(body)) return o;
    uint32_t many = 0;
    for (size_t f = 0; f < faces_of(body); f++) if (l->data.u32.p[f] != UINT32_MAX && l->data.u32.p[f] >= many) many = l->data.u32.p[f] + 1;
    if (many < 2 || many > faces_of(body) + 65536) return o;
    Mem own;
    mem_open(&own);
    // Faces by their part, in the order they are in.
    Ids start = {0}, put = {0}, of = {0};
    const Ids *part = &l->data.u32;
    SIZED(&own, start, (size_t)many + 1);
    FILL(start, 0);
    for (size_t f = 0; f < faces_of(body); f++) if (part->p[f] < many) AT(start, part->p[f] + 1)++;
    for (size_t i = 0; i < many; i++) { start.p[i + 1] += start.p[i]; PUSH(&own, put, start.p[i]); }
    SIZED(&own, of, start.p[many]);
    for (size_t f = 0; f < faces_of(body); f++) if (part->p[f] < many) AT(of, AT(put, part->p[f])++) = (uint32_t)f;
    for (uint32_t i = 0; i < many; i++) {
        Tri3s t = {0};
        for (size_t k = start.p[i]; k < start.p[i + 1]; k++) {
            const size_t c = AT(body->from, of.p[k]), e = AT(body->from, of.p[k] + 1);
            for (size_t j = c + 1; j + 1 < e; j++) PUSH(&own, t, ((Tri3){{AT(body->at, AT(body->corners, c)), AT(body->at, AT(body->corners, j)), AT(body->at, AT(body->corners, j + 1))}}));
        }
        if (!t.n) continue;
        BrushPart one = {.tree = bvh_new(m, t, threads), .part = i};
        one.box = bvh_box(&one.tree);
        PUSH(m, o, one);
    }
    mem_close(&own);
    return o;
}
static bool apart(V3 lo, V3 hi, const Box3 *b, float r) { for (int k = 0; k < 3; k++) if (lo.c[k] - r > b->hi.c[k] || hi.c[k] + r < b->lo.c[k]) return true; return false; }
void brush_joint(const BrushParts *all, float r, const Batch *b, Floats out) {
    enum { FEW = 32, MOST = 256 };
    FILL(out, 0.f);
    if (!all->n || b->part.n < b->p.n || !(r > 0.f)) return;
    for (size_t from = 0; from < b->p.n; from += FEW) {
        const size_t n = b->p.n - from < FEW ? b->p.n - from : FEW;
        const V3 *p = SPAN(b->p, from, n);
        V3 lo = p[0], hi = p[0];
        for (size_t i = 1; i < n; i++) { lo = lower(lo, p[i]); hi = upper(hi, p[i]); }
        const BrushPart *near[MOST];
        size_t many = 0;
        for (size_t k = 0; k < all->n && many < MOST; k++) if (!apart(lo, hi, &all->p[k].box, r)) near[many++] = &all->p[k];
        for (size_t i = 0; i < n; i++) {
            float best = r;
            for (size_t k = 0; k < many; k++) {
                Near on;
                if (near[k]->part == AT(b->part, from + i) || apart(p[i], p[i], &near[k]->box, best)) continue;
                if (bvh_nearest(&near[k]->tree, p[i], best, &on)) best = leastf(best, len(sub(on.at, p[i])));
            }
            out.p[from + i] = 1.f - best / r;
        }
    }
}
