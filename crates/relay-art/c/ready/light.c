// A second set of UVs, for light that is baked: each place of the model has a place of its own there, and no piece lies closer to another than a pixel. Where the first set is so
// already, or a second one is there and good, nothing is laid out: what it costs is points that are told twice.
#include "paint/uv.h"
#include "ready/ready.h"

static uint32_t top(Ids *l, uint32_t i) { while (AT(*l, i) != i) { l->p[i] = l->p[l->p[i]]; i = l->p[i]; } return i; }
/// Which piece each triangle is of: those that share a side in the picture hang together.
static Ids pieces_of(Mem *m, Mem *own, const Mesh *b, const V2s *uv, size_t *many) {
    const size_t n = faces_of(b);
    Ids of = {0}, head = {0}, next = {0}, out = {0};
    SIZED(own, of, n);
    for (size_t i = 0; i < n; i++) of.p[i] = (uint32_t)i;
    SIZED(own, head, b->at.n);
    FILL(head, UINT32_MAX);
    SIZED(own, next, b->corners.n);
    for (size_t c = 0; c < b->corners.n; c++) {
        const uint32_t v = AT(b->corners, c);
        for (uint32_t o = AT(head, v); o != UINT32_MAX; o = next.p[o]) {
            const V2 p = AT(*uv, c), q = AT(*uv, o);
            if (fabsf(p.c[0] - q.c[0]) > 1e-5f || fabsf(p.c[1] - q.c[1]) > 1e-5f) continue;
            const uint32_t x = top(&of, (uint32_t)(c / 3)), y = top(&of, o / 3);
            if (x != y) of.p[x > y ? x : y] = x < y ? x : y;
            break;
        }
        next.p[c] = head.p[v];
        head.p[v] = (uint32_t)c;
    }
    *many = 0;
    for (size_t i = 0; i < n; i++) { const uint32_t t = top(&of, (uint32_t)i); *many += t == i; PUSH(m, out, t); }
    return out;
}
/// The picture as wide as `side`: which piece has each pixel's middle, and how many are had twice.
static void laid(Mem *own, const V2s *uv, const Ids *piece, uint32_t side, Ids *of, size_t *full, size_t *twice) {
    SIZED(own, *of, (size_t)side * side);
    FILL(*of, UINT32_MAX);
    *full = *twice = 0;
    for (size_t t = 0; t < piece->n; t++) {
        double p[3][2], lo[2] = {1e9, 1e9}, hi[2] = {-1e9, -1e9};
        for (size_t k = 0; k < 3; k++) for (int c = 0; c < 2; c++) { p[k][c] = (double)uv->p[t * 3 + k].c[c] * side - .5; lo[c] = least(lo[c], p[k][c]); hi[c] = most(hi[c], p[k][c]); }
        const double area = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[1][1] - p[0][1]) * (p[2][0] - p[0][0]);
        if (!(fabs(area) > 1e-9) || !isfinite(area)) continue;
        for (size_t y = place(ceil(lo[1])); (double)y <= hi[1] && y < side; y++) for (size_t x = place(ceil(lo[0])); (double)x <= hi[0] && x < side; x++) {
            bool in = true;
            // A hair within each side, so that two that share one do not both have what lies on it.
            for (size_t k = 0; k < 3 && in; k++) { const double *a = p[k], *b = p[(k + 1) % 3]; in = ((b[0] - a[0]) * ((double)y - a[1]) - (b[1] - a[1]) * ((double)x - a[0])) / area > 1e-4; }
            if (!in) continue;
            uint32_t *q = &AT(*of, y * side + x);
            if (*q == UINT32_MAX) { *q = piece->p[t]; ++*full; } else ++*twice;
        }
    }
}
ReadyLit ready_light_of(Mem *m, const Mesh *b, const char *set) {
    ReadyLit o = {0};
    const Layer *l = mesh_layer(b, set);
    (void)m;
    if (!l) return o;
    const V2s *uv = &l->data.v2;
    Mem own;
    mem_open(&own);
    o.there = true;
    double area = 0.;
    for (size_t i = 0; i < uv->n; i++) for (int k = 0; k < 2; k++) o.out |= !(uv->p[i].c[k] > -1e-3f && uv->p[i].c[k] < 1.001f);
    for (size_t t = 0; t + 2 < uv->n; t += 3) { const V2 *p = uv->p + t; area += fabs((double)((p[1].c[0] - p[0].c[0]) * (p[2].c[1] - p[0].c[1]) - (p[1].c[1] - p[0].c[1]) * (p[2].c[0] - p[0].c[0]))) / 2.; }
    if (area < 1e-6) o.there = false;                                        // all of it in one place, or none written
    if (o.there && !o.out) {
        const Ids piece = pieces_of(&own, &own, b, uv, &o.pieces);
        for (uint32_t side = 1024; side >= 64; side /= 2) {
            Ids of = {0};
            size_t full, twice, beside = 0;
            laid(&own, uv, &piece, side, &of, &full, &twice);
            if (side == 1024) { o.twice = full ? (double)twice / (double)full : 1.; if (o.twice > .002) break; }
            for (size_t y = 0; y + 1 < side; y++) for (size_t x = 0; x + 1 < side; x++) {
                const uint32_t a = of.p[y * side + x], r = of.p[y * side + x + 1], u = of.p[(y + 1) * side + x];
                if (a != UINT32_MAX) beside += (r != UINT32_MAX && r != a) + (u != UINT32_MAX && u != a);
            }
            o.beside = full ? (double)beside / (double)full : 1.;
            // As good as none: a corner that touches is not a seam that shows.
            if (o.beside > .004) break;
            o.side = side;
            LET_GO(&own, of);
        }
    }
    mem_close(&own);
    return o;
}
const char *ready_light(Mem *m, Mesh *b, double density, unsigned threads, uint32_t *side, size_t *pieces) {
    Mem own;
    mem_open(&own);
    Flags on = {0};
    Floats dense = {0};
    double area = 0.;
    const char *why = NULL;
    // Only its form: which UVs it has is no matter, and a seam in them no seam here.
    Mesh form = mesh_of_faces(&own, b->at, b->from, b->corners);
    for (size_t f = 0; f < faces_of(&form); f++) { PUSH(&own, on, 1); PUSH(&own, dense, 1.f); area += (double)len(face_way(&form, f)) / 2.; }
    if (!(area > 0.)) { mem_close(&own); return "it has no surface"; }
    uint32_t size = 64;
    while (size < 1024 && (double)size < sqrt(area / .6) * density) size *= 2;
    Layout l = {0};
    for (;; size *= 2) {
        l = uv_unwrap(&own, &form, on, (UvAsk){.size = size, .margin = 2, .fine = 0}, dense, threads);
        // Many small pieces leave little of a small picture to the model itself.
        if (l.said.coverage > .4f || size >= 1024) break;
    }
    if (l.uv.n != b->corners.n) why = "its surface cannot be laid out flat";
    else {
        V2s uv = {0};
        for (size_t i = 0; i < l.uv.n; i++) PUSH(m, uv, ((V2){{l.uv.p[i].c[0], 1.f - l.uv.p[i].c[1]}}));
        const Data d = {.kind = OF_V2, .v2 = uv};
        if (!mesh_give(m, b, "light", BY_CORNER, &d)) why = "its surface cannot be laid out flat";
        *side = size;
        *pieces = l.said.pieces;
    }
    mem_close(&own);
    return why;
}
