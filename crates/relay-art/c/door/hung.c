// What hangs on a body: the place of the first mesh that each point of the second is nearest to, by point, or one place for each loose piece of it,
// that of its nearest point: an eye, a buckle and a strip of fur stay as they are made and go where the skin under them goes. `strips`: of a coat.
#include "door/door.h"
#include "mesh/bvh.h"
#include <float.h>
#include <stdlib.h>

#define NOWHERE UINT32_MAX
typedef struct { V3 at; uint32_t id; } Placed;
LIST(Placed, Placeds);
static int apart(const V3 *a, const V3 *b) {
    for (int k = 0; k < 3; k++) if (a->c[k] < b->c[k] || a->c[k] > b->c[k]) return a->c[k] < b->c[k] ? -1 : 1;
    return 0;
}
static int by_place(const void *a, const void *b) {
    const Placed *x = a, *y = b;
    const int is = apart(&x->at, &y->at);
    return is ? is : x->id < y->id ? -1 : x->id > y->id;
}
static uint32_t head(Ids *up, uint32_t i) {
    while (AT(*up, i) != i) { AT(*up, i) = AT(*up, AT(*up, i)); i = AT(*up, i); }
    return i;
}
static void one(Ids *up, uint32_t a, uint32_t b) {
    a = head(up, a);
    b = head(up, b);
    if (a < b) AT(*up, b) = a; else AT(*up, a) = b;
}
typedef struct { uint32_t of[2], id; } Line;
LIST(Line, Lines);
static int by_line(const void *a, const void *b) {
    const Line *x = a, *y = b;
    if (x->of[0] != y->of[0]) return x->of[0] < y->of[0] ? -1 : 1;
    if (x->of[1] != y->of[1]) return x->of[1] < y->of[1] ? -1 : 1;
    return x->id < y->id ? -1 : x->id > y->id;
}
Ids door_loose(Mem *m, const Mesh *of) {
    Ids up = {0}, same = {0};
    Placeds l = {0};
    Lines e = {0};
    for (size_t i = 0; i < of->at.n; i++) { PUSH(m, same, (uint32_t)i); PUSH(m, l, ((Placed){of->at.p[i], (uint32_t)i})); }
    if (l.n) qsort(l.p, l.n, sizeof *l.p, by_place);
    for (size_t i = 1; i < l.n; i++) if (!apart(&l.p[i].at, &l.p[i - 1].at)) AT(same, l.p[i].id) = AT(same, l.p[i - 1].id);
    for (size_t f = 0; f < faces_of(of); f++) {
        const uint32_t from = AT(of->from, f), to = AT(of->from, f + 1);
        PUSH(m, up, (uint32_t)f);
        for (uint32_t c = from; c < to; c++) {
            const uint32_t x = AT(same, AT(of->corners, c)), y = AT(same, AT(of->corners, c + 1 < to ? c + 1 : from));
            if (x != y) PUSH(m, e, ((Line){{x < y ? x : y, x < y ? y : x}, (uint32_t)f}));
        }
    }
    if (e.n) qsort(e.p, e.n, sizeof *e.p, by_line);
    for (size_t i = 1; i < e.n; i++) if (e.p[i].of[0] == e.p[i - 1].of[0] && e.p[i].of[1] == e.p[i - 1].of[1]) one(&up, e.p[i].id, e.p[i - 1].id);
    for (size_t f = 0; f < up.n; f++) { const uint32_t h = head(&up, (uint32_t)f); AT(up, f) = h; }
    return up;
}
/// For each point a number of its piece, each number below that of the points; a point two pieces have goes with the first.
static Ids pieces(Mem *m, const Mesh *of) {
    const Ids up = door_loose(m, of);
    Ids out = {0};
    for (size_t i = 0; i < of->at.n; i++) PUSH(m, out, NOWHERE);
    // A piece is named by the first point it has.
    Ids name = {0};
    for (size_t f = 0; f < up.n; f++) PUSH(m, name, NOWHERE);
    for (size_t f = 0; f < up.n; f++) for (uint32_t c = AT(of->from, f); c < AT(of->from, f + 1); c++) {
        const uint32_t p = AT(of->corners, c);
        uint32_t *is = &AT(name, AT(up, f));
        if (AT(out, p) != NOWHERE) continue;
        if (*is == NOWHERE) *is = p;
        AT(out, p) = *is;
    }
    for (size_t i = 0; i < out.n; i++) if (out.p[i] == NOWHERE) out.p[i] = (uint32_t)i;      // a point of no triangle
    return out;
}
static int by_size(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
/// What is much larger than most pieces is no strip but the coat's ground, a sheet round the whole body: its points go each by itself.
static void grounds(Mem *m, const Mesh *of, Ids *piece) {
    Box3s box = {0};
    Floats size = {0}, all = {0};
    for (size_t i = 0; i < of->at.n; i++) PUSH(m, box, ((Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)}));
    for (size_t i = 0; i < of->at.n; i++) {
        Box3 *b = &AT(box, AT(*piece, i));
        for (int k = 0; k < 3; k++) { b->lo.c[k] = leastf(b->lo.c[k], of->at.p[i].c[k]); b->hi.c[k] = mostf(b->hi.c[k], of->at.p[i].c[k]); }
    }
    for (size_t i = 0; i < of->at.n; i++) {
        PUSH(m, size, AT(*piece, i) == i ? len(sub(box.p[i].hi, box.p[i].lo)) : 0.f);
        if (AT(*piece, i) == i) PUSH(m, all, size.p[i]);
    }
    if (!all.n) return;
    qsort(all.p, all.n, sizeof *all.p, by_size);
    const float usual = AT(all, all.n / 2);
    for (size_t i = 0; i < of->at.n; i++) if (AT(size, AT(*piece, i)) > 6.f * usual) piece->p[i] = NOWHERE;
    for (size_t i = 0; i < of->at.n; i++) if (piece->p[i] == NOWHERE) piece->p[i] = (uint32_t)i;
}
V3 door_shares(const Tri3 *t, V3 p) {
    double e[3][3], area[3], all = 0.;
    for (int k = 0; k < 3; k++) for (int c = 0; c < 3; c++) e[k][c] = (double)t->p[k].c[c] - (double)p.c[c];
    for (int k = 0; k < 3; k++) {
        const double *a = e[(k + 1) % 3], *b = e[(k + 2) % 3];
        const double x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
        area[k] = sqrt(x * x + y * y + z * z);
        all += area[k];
    }
    if (!(all > 0.)) return v3(1.f, 0.f, 0.f);
    return v3((float)(area[0] / all), (float)(area[1] / all), (float)(area[2] / all));
}
const char *door_hung(Door *d) {
    Mem *m = d->m;
    const Mesh *on = &d->in.p[0].mesh, *of = &d->in.p[1].mesh;
    if (!faces_of(on)) return "what it hangs on has no triangles";
    const Tri3s tris = mesh_tri3s(m, on->at, on->corners);
    const Bvh tree = bvh_on(m, tris, d->threads);
    Ids piece = jot_yes(jot_get(d->req, "whole")) ? pieces(m, of) : (Ids){0};
    if (piece.n && jot_yes(jot_get(d->req, "strips"))) grounds(m, of, &piece);
    LIST(Near, Nears);
    Nears best = {0};
    SIZED(m, best, of->at.n);
    FILL(best, ((Near){.d = 1e9f, .tri = NOWHERE}));
    for (size_t i = 0; i < of->at.n; i++) {
        // A piece's later points need only be looked for nearer than the nearest until now.
        Near *b = &AT(best, piece.n ? AT(piece, i) : i), x;
        if (bvh_nearest(&tree, of->at.p[i], b->d, &x) && x.d < b->d) *b = x;
    }
    Ids tri = {0};
    Floats share = {0}, far = {0};
    size_t n = 0;
    for (size_t i = 0; i < of->at.n; i++) {
        const Near *b = &AT(best, piece.n ? AT(piece, i) : i);
        if (b->tri == NOWHERE) return jot_fmt(m, "point %zu of it has no place on the body", i);
        const V3 s = door_shares(&AT(tris, b->tri), b->at);
        PUSH(m, tri, b->tri);
        for (int k = 0; k < 3; k++) PUSH(m, share, s.c[k]);
        PUSH(m, far, b->d);
        n += piece.n && piece.p[i] == i;
    }
    if (!of->at.n) return "what is to hang on it has no points";
    door_give(d, "tri", tri.p, tri.n, 1, 1, 'u', 4);
    door_give(d, "share", share.p, tri.n, 1, 3, 'f', 4);
    door_give(d, "far", far.p, tri.n, 1, 1, 'f', 4);
    if (piece.n) jot_set(m, d->say, "pieces", jot_whole(m, (int64_t)n));
    return NULL;
}
