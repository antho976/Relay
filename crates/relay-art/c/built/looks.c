// What a mesh says of itself that a picture would show (built.h): `looks` of src/check.rs, `Parts` of src/rig/pieces.rs.
#include "built/built.h"
#include <float.h>

BuiltParts built_parts(Mem *m, const Mesh *of, const Ids *part, size_t n) {
    BuiltParts all = {0};
    SIZED(m, all, n);
    FILL(all, ((BuiltPart){.lo = {{FLT_MAX, FLT_MAX, FLT_MAX}}, .hi = {{-FLT_MAX, -FLT_MAX, -FLT_MAX}}}));
    for (size_t f = 0; f < faces_of(of); f++) {
        uint32_t from = AT(of->from, f), to = AT(of->from, f + 1);
        BuiltPart *o = &AT(all, AT(*part, f));
        for (uint32_t k = from + 1; k + 1 < to; k++) {
            Tri3 t = {{AT(of->at, AT(of->corners, from)), AT(of->at, AT(of->corners, k)), AT(of->at, AT(of->corners, k + 1))}};
            for (int c = 0; c < 3; c++) { o->lo = lower(o->lo, t.p[c]); o->hi = upper(o->hi, t.p[c]); }
            PUSH(m, o->tris, t);
        }
    }
    return all;
}
static float clear_of(const BuiltPart *a, const BuiltPart *b) {
    float most_ = 0.f;
    for (int k = 0; k < 3; k++) most_ = mostf(most_, mostf(mostf(b->lo.c[k] - a->hi.c[k], a->lo.c[k] - b->hi.c[k]), 0.f));
    return most_;
}
/// No more of them than so many, spread over all.
static size_t step_of(size_t n, size_t most_) { size_t s = (n + most_ - 1) / most_; return s ? s : 1; }
static float apart(const BuiltPart *a, const BuiltPart *b, float enough) {
    const BuiltPart *two[2][2] = {{a, b}, {b, a}};
    float least_ = FLT_MAX;
    for (int w = 0; w < 2; w++) {
        const BuiltPart *p = two[w][0];
        for (size_t i = 0, by = step_of(p->tris.n, 4000); i < p->tris.n; i += by) for (int c = 0; c < 3; c++) {
            Near near;
            if (bvh_nearest(&two[w][1]->tree, p->tris.p[i].p[c], least_, &near)) least_ = leastf(least_, near.d);
            if (least_ <= enough) return least_;
        }
    }
    // A long bar through a ball, or a ball in a box: no point of the one is near the other's skin.
    for (int w = 0; w < 2; w++) {
        const BuiltPart *p = two[w][0];
        const Bvh *tree = &two[w][1]->tree;
        Hit h;
        for (size_t i = 0, by = step_of(p->tris.n, 4000); i < p->tris.n; i += by) for (int k = 0; k < 3; k++) if (bvh_between(tree, p->tris.p[i].p[k], p->tris.p[i].p[(k + 1) % 3], &h)) return 0.f;
        V3 from = p->tris.p[0].p[0];
        bool in = false;
        while (bvh_ray(tree, from, v3(0.0131f, 0.0071f, 1.f), 1e4f, &h)) {
            in = !in;
            float on = h.t + 1e-4f;
            from = v3(from.c[0] + 0.0131f * on, from.c[1] + 0.0071f * on, from.c[2] + on);
        }
        if (in) return 0.f;
    }
    return least_;
}
float built_gap(Mem *m, BuiltParts *of, size_t a, size_t b, float enough) {
    BuiltPart *x = &AT(*of, a), *y = &AT(*of, b);
    float clear = clear_of(x, y);
    if ((clear > enough && enough > 0.f) || !x->tris.n || !y->tris.n) return clear;
    if (!x->treed) { x->tree = bvh_new(m, x->tris, 1); x->treed = true; }
    if (!y->treed) { y->tree = bvh_new(m, y->tris, 1); y->treed = true; }
    return apart(x, y, enough);
}

typedef struct { V3 lo, hi; size_t face; } PartBox;
LIST(PartBox, PartBoxes);
typedef struct { float gap; size_t own, other; } Beside;
LIST(Beside, Besides);
static size_t top(Ids *up, size_t x) { while (AT(*up, x) != x) { AT(*up, x) = AT(*up, AT(*up, x)); x = AT(*up, x); } return x; }
static float gap(const PartBoxes *b, size_t x, size_t y) {
    float most_ = 0.f;
    const PartBox *p = &AT(*b, x), *q = &AT(*b, y);
    for (int k = 0; k < 3; k++) most_ = mostf(most_, mostf(mostf(q->lo.c[k] - p->hi.c[k], p->lo.c[k] - q->hi.c[k]), 0.f));
    return most_;
}
static float volume(const PartBox *b) { float v = 1.f; for (int k = 0; k < 3; k++) v *= mostf(b->hi.c[k] - b->lo.c[k], 1e-4f); return v; }

BuiltLooks built_looks(Mem *m, const Mesh *of) {
    BuiltLooks out = {0};
    Box3 all;
    if (!mesh_box(of, &all)) return out;
    float size = 0.f;
    for (int k = 0; k < 3; k++) size = mostf(size, all.hi.c[k] - all.lo.c[k]);
    const Layer *l = mesh_layer(of, "part");
    if (size <= 0.f || !l || l->data.kind != OF_U32) return out;
    const Ids *part = &l->data.u32;
    Mem own;
    mem_open(&own);
    size_t n = 0, faces = faces_of(of), big = 0, many = 0, first = SIZE_MAX;
    float far = 0.f;
    for (size_t i = 0; i < part->n; i++) if ((size_t)part->p[i] + 1 > n) n = (size_t)part->p[i] + 1;
    PartBoxes boxes = {0};
    SIZED(&own, boxes, n);
    FILL(boxes, ((PartBox){{{FLT_MAX, FLT_MAX, FLT_MAX}}, {{-FLT_MAX, -FLT_MAX, -FLT_MAX}}, SIZE_MAX}));
    for (size_t t = 0; t < faces; t++) {
        PartBox *b = &AT(boxes, AT(*part, t));
        if (t < b->face) b->face = t;
        for (uint32_t c = AT(of->from, t); c < AT(of->from, t + 1); c++) { V3 p = AT(of->at, AT(of->corners, c)); b->lo = lower(b->lo, p); b->hi = upper(b->hi, p); }
    }
    Ids used = {0};
    for (size_t p = 0; p < n; p++) if (boxes.p[p].face != SIZE_MAX) PUSH(&own, used, (uint32_t)p);
    if (used.n < 2) goto end;
    float tol = mostf(size * 0.002f, 0.001f);
    BuiltParts real = built_parts(&own, of, part, n);
    // Parts that touch, gathered: a group that neither stands on the floor nor holds the largest part floats.
    Ids group = {0};
    Flags held = {0}, said = {0};
    SIZED(&own, group, n);
    SIZED(&own, held, n);
    SIZED(&own, said, n);
    FILL(held, 0);
    FILL(said, 0);
    for (size_t i = 0; i < n; i++) group.p[i] = (uint32_t)i;
    for (size_t i = 0; i < used.n; i++) for (size_t k = i + 1; k < used.n; k++) {
        size_t a = used.p[i], b = used.p[k], x = top(&group, a), y = top(&group, b);
        if (x != y && gap(&boxes, a, b) <= tol && built_gap(&own, &real, a, b, tol) <= tol) group.p[x] = (uint32_t)y;
    }
    big = used.p[0];
    for (size_t i = 1; i < used.n; i++) if (rank(volume(&boxes.p[used.p[i]])) >= rank(volume(&boxes.p[big]))) big = used.p[i];
    big = top(&group, big);
    for (size_t i = 0; i < used.n; i++) { size_t r = top(&group, used.p[i]); if (r == big || boxes.p[used.p[i]].lo.c[2] <= all.lo.c[2] + tol) held.p[r] = 1; }
    for (size_t i = 0; i < used.n; i++) {
        size_t p = used.p[i], r = top(&group, p);
        if (held.p[r] || said.p[r]) continue;
        said.p[r] = 1;
        // All of what hangs together, to all else: the nearest by their boxes first.
        Besides near = {0};
        float d = FLT_MAX;
        for (size_t a = 0; a < used.n; a++) {
            if (top(&group, used.p[a]) != r) continue;
            d = leastf(d, boxes.p[used.p[a]].lo.c[2] - all.lo.c[2]);
            for (size_t b = 0; b < used.n; b++) if (top(&group, used.p[b]) != r) PUSH(&own, near, (Beside){gap(&boxes, used.p[a], used.p[b]), used.p[a], used.p[b]});
        }
        // The first dozen in the order a stable sort gives them.
        for (size_t k = 0; k < 12 && k < near.n; k++) {
            size_t least_ = k;
            for (size_t j = k + 1; j < near.n; j++) if (rank(near.p[j].gap) < rank(near.p[least_].gap)) least_ = j;
            Beside b = near.p[least_];
            memmove(near.p + k + 1, near.p + k, (least_ - k) * sizeof b);
            near.p[k] = b;
            if (b.gap >= d) break;
            d = leastf(d, built_gap(&own, &real, b.own, b.other, 0.f));
        }
        // A hair's gap is a seam, not a float: only what stands clear of the rest.
        if (d > mostf(size * 0.003f, 0.0015f)) { if (first == SIZE_MAX) { first = p; far = d; } }
        else said.p[r] = 0;
    }
    for (size_t i = 0; i < n; i++) many += said.p[i];
    if (first != SIZE_MAX) {
        const char *more = many > 1 ? tree_fmt(m, " (%zu such)", many) : "";
        PUSH(m, out, (BuiltLook){"floats", tree_fmt(m, "a part floats %s cm from everything else%s", tree_f32(m, roundf(far * 1000.f) / 10.f), more), "move it onto what holds it, or join it to it", boxes.p[first].face});
    }
end:
    mem_close(&own);
    return out;
}
