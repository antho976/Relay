// src/rig/neck.rs in C (judge.h).
#include <float.h>
#include <stdlib.h>
#include "judge/judge.h"

typedef struct { int32_t c[3]; uint32_t v; } Cell;
LIST(Cell, Cells);
static int by_cell(const void *a, const void *b) {
    const Cell *x = a, *y = b;
    for (int k = 0; k < 3; k++) if (x->c[k] != y->c[k]) return x->c[k] < y->c[k] ? -1 : 1;
    return (x->v > y->v) - (x->v < y->v);
}
typedef struct { uint32_t a, b, mat; } Rib;
LIST(Rib, Ribs);
static int by_side(const void *a, const void *b) {
    const Rib *x = a, *y = b;
    return x->a != y->a ? (x->a < y->a ? -1 : 1) : x->b != y->b ? (x->b < y->b ? -1 : 1) : (x->mat > y->mat) - (x->mat < y->mat);
}
static size_t end_of(const Ribs *l, size_t i) { size_t e = i + 1; while (e < l->n && l->p[e].a == l->p[i].a && l->p[e].b == l->p[i].b) e++; return e; }
static int32_t whole_(float x) { return x != x ? 0 : x >= 2147483648.f ? INT32_MAX : x <= -2147483648.f ? INT32_MIN : (int32_t)x; }
static size_t mat_of(const Figure *f, const char *name) { size_t i = 0; while (i < f->mats.n && strcmp(f->mats.p[i], name)) i++; return i; }

bool neck_seam(Mem *out_m, const Figure *f, const char *head, const char *body, NeckSeam *out) {
    (void)out_m;
    size_t h = mat_of(f, head), b = mat_of(f, body), n = f->mesh.at.n;
    const Ids *of = member_layer(&f->mesh, "mat");
    if (h == f->mats.n || b == f->mats.n || !of) return false;
    Mem own, *m = &own;
    mem_open(m);
    // Points at one place are one: a net from a file has them twice where its picture is cut.
    Cells cells = {0};
    Ids one = {0}, first = {0};
    SIZED(m, cells, n);
    SIZED(m, one, n);
    SIZED(m, first, n);
    for (uint32_t v = 0; v < n; v++) { for (int k = 0; k < 3; k++) cells.p[v].c[k] = whole_(roundf(f->mesh.at.p[v].c[k] * 1e5f)); cells.p[v].v = v; }
    if (n) qsort(cells.p, n, sizeof *cells.p, by_cell);
    for (size_t i = 0; i < n; i++) first.p[cells.p[i].v] = i && !memcmp(cells.p[i].c, cells.p[i - 1].c, sizeof cells.p[i].c) ? first.p[cells.p[i - 1].v] : cells.p[i].v;
    V3s place_ = {0};                                        // the last of them says where it is
    for (uint32_t v = 0; v < n; v++) {
        if (first.p[v] == v) { one.p[v] = (uint32_t)place_.n; PUSH(m, place_, f->mesh.at.p[v]); }
        else { one.p[v] = one.p[first.p[v]]; AT(place_, one.p[v]) = f->mesh.at.p[v]; }
    }
    Ribs edges = {0};
    float skin = 0.f, faces = 0.f;
    for (size_t t = 0; t < f->mesh.corners.n / 3; t++) {
        uint32_t v[3], mat = AT(*of, t);
        for (size_t k = 0; k < 3; k++) v[k] = AT(one, f->mesh.corners.p[t * 3 + k]);
        if (v[0] == v[1] || v[1] == v[2] || v[2] == v[0]) continue;
        V3 p = place_.p[v[0]];
        if (mat == h || mat == b) { skin += 0.5f * len(cross(sub(place_.p[v[1]], p), sub(place_.p[v[2]], p))); faces += 1.f; }
        for (int k = 0; k < 3; k++) { uint32_t x = v[k], y = v[(k + 1) % 3]; PUSH(m, edges, (Rib){x < y ? x : y, x < y ? y : x, mat}); }
    }
    if (edges.n) qsort(edges.p, edges.n, sizeof *edges.p, by_side);
    NeckSeam s = {.usual = sqrtf(skin / 0.433f / mostf(faces, 1.f))};
    Flags on = {0};
    SIZED(m, on, place_.n);
    if (on.n) memset(on.p, 0, on.n);
    #define EACH(i, e) for (size_t i = 0, e; i < edges.n && (e = end_of(&edges, i)) > i; i = e)
    #define SPAN_(i) len(sub(place_.p[edges.p[i].a], place_.p[edges.p[i].b]))
    EACH(i, e) {
        bool is[2] = {false, false};
        for (size_t k = i; k < e; k++) { is[0] |= edges.p[k].mat == h; is[1] |= edges.p[k].mat == b; }
        if (is[0] && is[1]) { s.long_ += SPAN_(i); on.p[edges.p[i].a] = on.p[edges.p[i].b] = 1; }
    }
    V3s rim[2] = {{0}, {0}};                                 // open edges of the two
    EACH(i, e) {
        uint32_t x = edges.p[i].a, y = edges.p[i].b;
        bool both = true;
        for (size_t k = i; k < e; k++) both &= edges.p[k].mat == h || edges.p[k].mat == b;
        if (both && on.p[x] != on.p[y] && SPAN_(i) > s.drawn) { s.drawn = SPAN_(i); s.drawn_at = mul(add(place_.p[x], place_.p[y]), 0.5f); }
        if (e == i + 1) for (int k = 0; k < 2; k++) if (edges.p[i].mat == (k ? b : h)) { PUSH(m, rim[k], place_.p[x]); PUSH(m, rim[k], place_.p[y]); }
    }
    // Those that lie along each other, and not on each other.
    float tall = 0.f;
    for (size_t v = 0; v < n; v++) tall = mostf(tall, f->mesh.at.p[v].c[2]);
    float near = 0.006f * tall / 1.8f;
    for (size_t i = 0; i < rim[0].n; i++) {
        float d = FLT_MAX;
        for (size_t k = 0; k < rim[1].n; k += 2) d = leastf(d, to_segment(rim[0].p[i], rim[1].p[k], rim[1].p[k + 1]).far);
        if (d < near && d > s.apart) { s.apart = d; s.apart_at = rim[0].p[i]; }
    }
    mem_close(m);
    *out = s;
    return s.long_ > 0.f || s.apart > 0.f;
}
bool neck_wrong(Mem *m, const Figure *f, const char **said, const char **fix) {
    NeckSeam s;
    if (!neck_seam(m, f, "Head", "Skin", &s)) return false;
    float k = 0.f;
    for (size_t v = 0; v < f->mesh.at.n; v++) k = mostf(k, f->mesh.at.p[v].c[2]);
    k = k / 1.8f;
    *fix = "less flesh there: fat(much=) of chins, jowls and neck, or weight=; if it is a plain human(), it is a fault of the tool";
    #define PLACE(p) (double)(p).c[0], (double)(p).c[1], (double)(p).c[2]
    if (s.apart > 0.001f * k) { *said = rig_words(m, "the rim of the head stands %.1f mm off the body's, at (%.2f, %.2f, %.2f): one sees into it", (double)(s.apart * 1e3f), PLACE(s.apart_at)); return true; }
    // A slack net has edges four times as long as the usual here and there.
    if (!(s.drawn > 8.f * s.usual)) return false;
    *said = rig_words(m, "skin is drawn %.0f mm long to the seam between head and body, at (%.2f, %.2f, %.2f): the two part where they do not lie on each other", (double)(s.drawn * 1e3f), PLACE(s.drawn_at));
    return true;
}
