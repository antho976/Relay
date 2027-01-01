// What lines lie on: each loose piece of a mesh by itself, so that a place deep in two crossed poles is told the way out of each. A piece that shuts something in, open ends or not, is solid;
// any other is a sheet, and lies between what is on its two sides.
#include "cord/in.h"
#include <stdlib.h>

static int by_piece(const void *a, const void *b) { const uint32_t *x = a, *y = b; return x[0] != y[0] ? (x[0] > y[0]) - (x[0] < y[0]) : (x[1] > y[1]) - (x[1] < y[1]); }
static uint32_t head(const Ids *up, uint32_t i) { while (AT(*up, i) != i) { AT(*up, i) = AT(*up, AT(*up, i)); i = AT(*up, i); } return i; }
/// By how large its holes are beside it: each rim is taken for a circle. The ends of a pole are two hundredths of it, a cloth's one rim encloses more than the cloth.
static bool solid(Mem *to, Tri3s t, unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    V3s at = {0};
    Tris f = {0};
    double area = 0., holes = 0.;
    for (size_t i = 0; i < t.n; i++) {
        PUSH(m, f, ((Tri){{(uint32_t)at.n, (uint32_t)at.n + 1, (uint32_t)at.n + 2}}));
        for (int k = 0; k < 3; k++) PUSH(m, at, t.p[i].p[k]);
        area += .5 * (double)len(cross(sub(t.p[i].p[1], t.p[i].p[0]), sub(t.p[i].p[2], t.p[i].p[0])));
    }
    const Mesh all = mesh_of_tris(m, at, f), w = mesh_weld(m, &all, 1e-6f, threads);
    const EdgeMap e = edges_of(m, &w, threads);
    Ids up = {0};
    Reals rim = {0};
    SIZED(m, up, w.at.n); SIZED(m, rim, w.at.n);
    for (size_t i = 0; i < up.n; i++) { up.p[i] = (uint32_t)i; rim.p[i] = 0.; }
    for (size_t i = 0; i < e.ends.n; i++) if (edge_kind(&e, &w, i) == EDGE_OPEN) { const uint32_t a = head(&up, e.ends.p[i].v[0]), b = head(&up, e.ends.p[i].v[1]); AT(up, a > b ? a : b) = a > b ? b : a; }
    for (size_t i = 0; i < e.ends.n; i++) if (edge_kind(&e, &w, i) == EDGE_OPEN) AT(rim, head(&up, e.ends.p[i].v[0])) += (double)len(sub(AT(w.at, e.ends.p[i].v[0]), AT(w.at, e.ends.p[i].v[1])));
    for (size_t i = 0; i < rim.n; i++) holes += rim.p[i] * rim.p[i] / 12.566370614359172;
    mem_close(m);
    (void)to;
    return holes < .2 * area;
}
CordWorld cord_world(Mem *m, const CordThings *on, Box3 about, unsigned threads) {
    CordWorld w = {0};
    for (size_t i = 0; i < on->n; i++) {
        const CordThing *o = &on->p[i];
        LIST(struct { uint32_t c[2]; }, Twos);
        Twos by = {0};
        for (size_t f = 0; f < o->piece.n; f++) { PUSH(m, by, (__typeof__(*by.p)){{o->piece.p[f], (uint32_t)f}}); }
        if (by.n) qsort(by.p, by.n, sizeof *by.p, by_piece);
        for (size_t a = 0, b; a < by.n; a = b) {
            Tri3s t = {0};
            Box3 box = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
            for (b = a; b < by.n && by.p[b].c[0] == by.p[a].c[0]; b++) for (size_t k = 0; k < 3; k++) { const V3 p = AT(o->of->at, AT(o->of->corners, (size_t)by.p[b].c[1] * 3 + k)); box.lo = lower(box.lo, p); box.hi = upper(box.hi, p); }
            bool far = false;
            for (int k = 0; k < 3; k++) far |= box.lo.c[k] > about.hi.c[k] || box.hi.c[k] < about.lo.c[k];
            if (far) continue;
            SIZED(m, t, b - a);
            for (size_t j = a; j < b; j++) for (size_t k = 0; k < 3; k++) t.p[j - a].p[k] = AT(o->of->at, AT(o->of->corners, (size_t)by.p[j].c[1] * 3 + k));
            CordPiece p = {.solid = solid(m, t, threads), .box = box, .thing = (uint32_t)i};
            p.tree = bvh_new(m, t, threads);
            if (p.solid) p.in = winding_new(m, t, threads);
            PUSH(m, w.all, p);
        }
    }
    return w;
}
bool cord_off(const CordPiece *w, D3 p, double reach, bool outside, double *off, D3 *out, D3 *at, uint32_t *tri) {
    const V3 q = narrow(p);
    double gap = 0.;
    for (int k = 0; k < 3; k++) { const double d = most(most((double)w->box.lo.c[k] - p.c[k], p.c[k] - (double)w->box.hi.c[k]), 0.); gap += d * d; }
    if (gap > reach * reach) return false;
    Near x;
    // Within it the way out may be long: it is looked for as far as the piece is large.
    const bool in = !outside && w->solid && gap <= 0. && fabsf(winding_at(&w->in, q)) > .5f;
    if (!bvh_nearest(&w->tree, q, in ? FLT_MAX : (float)reach, &x)) return false;
    *at = wide(x.at);
    *tri = x.tri;
    const D3 d = dsub(p, *at);
    const double far = dlen(d);
    *off = in ? -far : far;
    if (far > 1e-7) *out = dmul(d, (in ? -1. : 1.) / far);
    else { const Tri3 *t = &AT(w->tree.tris, x.tri); *out = dunit(wide(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])))); }
    return true;
}
