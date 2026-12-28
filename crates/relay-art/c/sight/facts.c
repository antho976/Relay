// See in.h.
#include "sight/in.h"

static const Data *layer(const Mesh *s, const char *name, uint32_t kind) { const Layer *l = mesh_layer(s, name); return l && l->data.kind == kind ? &l->data : NULL; }
static uint64_t mixed(uint64_t h, uint32_t x) { h = (h ^ x) * 0x9e3779b97f4a7c15u; return h ^ h >> 29; }
static uint32_t bits(float x) { uint32_t b; x += 0.f; memcpy(&b, &x, 4); return b; }
/// Which triangles share an edge: a table by what its two ends are. `first`: the triangle that came first, `more`: how many came.
typedef struct { uint64_t key; uint32_t tri, many; bool ahead; } Side;
typedef struct { Side *p; size_t mask; } Sides;
static Sides sides_of(Mem *m, size_t n) { size_t many = 16; while (many < n * 2) many *= 2; Sides t = {mem_grow(m, NULL, &(size_t){0}, many, sizeof *t.p), many - 1}; for (size_t i = 0; i < many; i++) t.p[i] = (Side){0}; return t; }
static Side *side_at(const Sides *t, uint64_t a, uint64_t b) {
    const uint64_t key = (a < b ? a * 31 + b : b * 31 + a) | 1;
    size_t i = (size_t)(key * 0x9e3779b97f4a7c15u >> 20) & t->mask;
    while (t->p[i].key && t->p[i].key != key) i = (i + 1) & t->mask;
    t->p[i].key = key;
    return &t->p[i];
}
/// The first of a triangle's own; `odd`: whether it is turned the other way than that one.
static uint32_t root_of(Ids *up, Flags *odd, uint32_t t) {
    uint32_t r = t;
    uint8_t o = 0;
    while (up->p[r] != r) { o ^= odd->p[r]; r = up->p[r]; }
    // Shorter for the next.
    while (up->p[t] != r && t != r) { const uint32_t n = up->p[t]; const uint8_t was = odd->p[t]; up->p[t] = r; odd->p[t] = o; o ^= was; t = n; }
    return r;
}
static void joined(Ids *up, Flags *odd, uint32_t a, uint32_t b, uint8_t other) {
    const uint32_t x = root_of(up, odd, a), y = root_of(up, odd, b);
    if (x == y) return;
    const uint8_t oa = a == x ? 0 : odd->p[a], ob = b == y ? 0 : odd->p[b];
    up->p[y] = x;
    odd->p[y] = (uint8_t)(oa ^ ob ^ other);
}
static float share_of(Mem *m, const Floats *v, const Floats *area, float share_) {
    // By a tally of 400 steps of its logarithm: near enough, and no sorting.
    enum { STEPS = 400 };
    double tally[STEPS] = {0.}, all = 0., sum = 0.;
    (void)m;
    for (size_t i = 0; i < v->n; i++) if (v->p[i] > 0.f) { tally[place(within((double)log2f(v->p[i]) * 10. + 100., 0., (double)STEPS - 1.))] += (double)area->p[i]; all += (double)area->p[i]; }
    if (all <= 0.) return 0.f;
    for (size_t k = 0; k < STEPS; k++) if ((sum += tally[k]) >= all * (double)share_) return exp2f(((float)k + 0.5f - 100.f) / 10.f);
    return 0.f;
}
SightFacts sight_facts(Mem *m, const BodyOf *b, const Mesh *s) {
    SightFacts f = {0};
    const size_t n = s->corners.n / 3;
    const Data *uv = layer(s, "uv", OF_V2), *mat = layer(s, "mat", OF_U32);
    Mem own;
    mem_open(&own);
    f.laid = uv != NULL;
    SIZED(m, f.area, n);
    SIZED(m, f.stretch, n);
    SIZED(m, f.texels, n);
    SIZED(m, f.piece, n);
    SIZED(m, f.turned, n);
    SIZED(m, f.slot, n);
    for (size_t i = 0; i < b->looks.n && i < 255; i++) {
        const Material *a = &b->looks.p[i];
        const Picture *p = a->color_map.of ? a->color_map.of : a->normal_map.of ? a->normal_map.of : a->orm_map.of;
        if (p) { f.size[i][0] = p->wide; f.size[i][1] = p->high; }
    }
    Ids up = {0}, whole_ = {0};
    Flags odd = {0}, same = {0};
    SIZED(&own, up, n);
    SIZED(&own, whole_, n);
    SIZED(&own, odd, n);
    SIZED(&own, same, n);
    Ids of = {0};
    SIZED(&own, of, n * 3);
    SIZED(m, f.rim, n * 3);
    const Sides laid = sides_of(&own, n * 3), solid = sides_of(&own, n * 3);
    for (size_t t = 0; t < n; t++) {
        const Tri3 q = review_tri(s, t);
        const V3 a = sub(q.p[1], q.p[0]), c = sub(q.p[2], q.p[0]), up_ = cross(a, c);
        const uint32_t slot = mat ? AT(mat->u32, t) : 0;
        uint64_t at[3], on[3];
        up.p[t] = whole_.p[t] = (uint32_t)t;
        odd.p[t] = same.p[t] = 0;
        f.area.p[t] = len(up_) / 2.f;
        if (!isfinite(f.area.p[t])) f.area.p[t] = 0.f;
        f.slot.p[t] = slot < 255 && slot < b->looks.n ? (uint8_t)slot : 255;
        f.stretch.p[t] = 1.f;
        f.texels.p[t] = 0.f;
        f.turned.p[t] = 0;
        for (size_t k = 0; k < 3; k++) {
            at[k] = 7;
            for (size_t j = 0; j < 3; j++) at[k] = mixed(at[k], bits(q.p[k].c[j]));
            on[k] = mixed(at[k], slot);
            for (size_t j = 0; uv && j < 2; j++) on[k] = mixed(on[k], bits(AT(uv->v2, t * 3 + k).c[j]));
        }
        for (size_t k = 0; k < 3; k++) {
            const size_t l = (k + 1) % 3;
            of.p[t * 3 + k] = UINT32_MAX;
            if (at[k] == at[l]) continue;
            Side *e = side_at(&solid, at[k], at[l]), *u = side_at(&laid, on[k], on[l]);
            of.p[t * 3 + k] = (uint32_t)(u - laid.p);
            const bool ahead = at[k] < at[l];
            if (!e->many++) { e->tri = (uint32_t)t; e->ahead = ahead; }
            else if (e->many == 2) joined(&whole_, &odd, e->tri, (uint32_t)t, e->ahead == ahead);
            if (!u->many++) u->tri = (uint32_t)t; else joined(&up, &same, u->tri, (uint32_t)t, 0);
        }
        if (!uv || !(f.area.p[t] > 0.f)) continue;
        // How its picture's two ways lie on it, in texels.
        const V2 x = AT(uv->v2, t * 3), y = AT(uv->v2, t * 3 + 1), z = AT(uv->v2, t * 3 + 2);
        const float w = slot < 255 && f.size[slot][0] ? (float)f.size[slot][0] : 1.f, h = slot < 255 && f.size[slot][0] ? (float)f.size[slot][1] : 1.f;
        const float u1 = (y.c[0] - x.c[0]) * w, v1 = (y.c[1] - x.c[1]) * h, u2 = (z.c[0] - x.c[0]) * w, v2 = (z.c[1] - x.c[1]) * h, det = u1 * v2 - u2 * v1;
        f.texels.p[t] = sqrtf(fabsf(det) / 2.f / f.area.p[t]);
        if (!isfinite(f.texels.p[t])) f.texels.p[t] = 0.f;
        const V3 du = mul(sub(mul(a, v2), mul(c, v1)), 1.f / det), dv = mul(sub(mul(c, u1), mul(a, u2)), 1.f / det);
        const float e = dot(du, du), g = dot(dv, dv), o = dot(du, dv), mid = (e + g) / 2.f, off = sqrtf(mostf((e - g) * (e - g) / 4.f + o * o, 0.f));
        const float ratio = sqrtf((mid + off) / mostf(mid - off, 1e-30f));
        f.stretch.p[t] = isfinite(ratio) ? leastf(ratio, 99.f) : 99.f;
    }
    for (size_t i = 0; i < n * 3; i++) f.rim.p[i] = of.p[i] != UINT32_MAX && laid.p[of.p[i]].many == 1;
    // The pieces of the layout, by number.
    Ids number = {0};
    SIZED(&own, number, n);
    FILL(number, UINT32_MAX);
    for (size_t t = 0; t < n; t++) { const uint32_t r = root_of(&up, &same, (uint32_t)t); if (number.p[r] == UINT32_MAX) number.p[r] = (uint32_t)f.pieces++; f.piece.p[t] = number.p[r]; }
    // Which way a shell looks: as most of its surface does; one that is closed, outward.
    Reals way = {0}, holds = {0};
    Flags open = {0};
    SIZED(&own, way, n);
    SIZED(&own, holds, n);
    SIZED(&own, open, n);
    for (size_t t = 0; t < n; t++) { way.p[t] = holds.p[t] = 0.; open.p[t] = 0; }
    for (size_t i = 0; i <= solid.mask; i++) if (solid.p[i].key && solid.p[i].many != 2) open.p[root_of(&whole_, &odd, solid.p[i].tri)] = 1;
    for (size_t t = 0; t < n; t++) {
        const uint32_t r = root_of(&whole_, &odd, (uint32_t)t);
        const uint8_t o = r == t ? 0 : odd.p[t];
        const Tri3 q = review_tri(s, t), z = review_tri(s, r);
        const double six = (double)dot(sub(q.p[0], z.p[0]), cross(sub(q.p[1], z.p[0]), sub(q.p[2], z.p[0])));
        way.p[r] += o ? -(double)f.area.p[t] : (double)f.area.p[t];
        holds.p[r] += o ? -six : six;
    }
    // A closed shell that holds less than nothing is inside out, unless it is the hollow of one it lies in.
    LIST(Box3, Boxes);
    Boxes box = {0};
    Ids out = {0}, in = {0};
    SIZED(&own, box, n);
    FILL(box, ((Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)}));
#define INWARD(r) (!open.p[r] && isfinite(holds.p[r]) && holds.p[r] != 0. && (holds.p[r] > 0.) == (way.p[r] < 0.))
    for (size_t t = 0; t < n; t++) { const uint32_t r = root_of(&whole_, &odd, (uint32_t)t); const Tri3 q = review_tri(s, t); for (int k = 0; k < 3; k++) { box.p[r].lo = lower(box.p[r].lo, q.p[k]); box.p[r].hi = upper(box.p[r].hi, q.p[k]); } if (r == t) { if (INWARD(r)) PUSH(&own, in, r); else if (!open.p[r]) PUSH(&own, out, r); } }
    Flags bad = {0};
    SIZED(&own, bad, n);
    FILL(bad, 0);
    for (size_t i = 0; i < in.n; i++) {
        const Box3 x = box.p[in.p[i]];
        bool held = false;
        for (size_t k = 0; k < out.n && !held; k++) {
            const Box3 y = box.p[out.p[k]];
            held = true;
            for (int c = 0; c < 3; c++) held &= y.lo.c[c] <= x.lo.c[c] && y.hi.c[c] >= x.hi.c[c];
        }
        bad.p[in.p[i]] = !held;
    }
#undef INWARD
    for (size_t t = 0; t < n; t++) {
        const uint32_t r = root_of(&whole_, &odd, (uint32_t)t);
        const bool few = (r != t && odd.p[t]) != (way.p[r] < 0.);
        f.turned.p[t] = !(f.area.p[t] > 0.f) ? 0 : bad.p[r] ? few ? 0 : 2 : few;
    }
    f.middle = share_of(m, &f.texels, &f.area, 0.5f);
    f.low = share_of(m, &f.texels, &f.area, 0.05f);
    f.high = share_of(m, &f.texels, &f.area, 0.95f);
    mem_close(&own);
    return f;
}
SightSpots sight_spots(Mem *m, const Mesh *s, const SightFacts *f, const Floats *bad, size_t most_) {
    enum { SIDE = 8, ALL = SIDE * SIDE * SIDE };
    SightSpots out = {0};
    struct { double sum, area; float worst; uint32_t tri; } *heap = mem_grow(m, NULL, &(size_t){0}, ALL, sizeof *heap);
    Box3 box;
    if (!mesh_box(s, &box)) return out;
    const float side = mostf(review_size(s), 1e-9f);
    for (size_t i = 0; i < ALL; i++) { heap[i].sum = heap[i].area = 0.; heap[i].worst = 0.f; heap[i].tri = 0; }
    for (size_t t = 0; t < bad->n; t++) {
        if (!(bad->p[t] > 0.f)) continue;
        const Tri3 q = review_tri(s, t);
        const V3 mid = mul(add(add(q.p[0], q.p[1]), q.p[2]), 1.f / 3.f);
        size_t k = 0;
        for (size_t c = 0; c < 3; c++) k = k * SIDE + place(within((double)((mid.c[c] - box.lo.c[c]) / side * (float)SIDE), 0., (double)SIDE - 1.));
        heap[k].sum += (double)bad->p[t] * (double)f->area.p[t];
        heap[k].area += (double)f->area.p[t];
        // The largest of the bad, not the worst sliver.
        const float worth = bad->p[t] * f->area.p[t];
        if (worth > heap[k].worst) { heap[k].worst = worth; heap[k].tri = (uint32_t)t; }
    }
    while (out.n < most_) {
        size_t k = 0;
        for (size_t i = 1; i < ALL; i++) if (heap[i].sum > heap[k].sum) k = i;
        if (!(heap[k].sum > 0.)) break;
        const Tri3 q = review_tri(s, heap[k].tri);
        PUSH(m, out, ((SightSpot){mul(add(add(q.p[0], q.p[1]), q.p[2]), 1.f / 3.f), bad->p[heap[k].tri], (float)heap[k].area, heap[k].tri}));
        heap[k].sum = 0.;
    }
    return out;
}
