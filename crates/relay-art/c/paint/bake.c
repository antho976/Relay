// src/tex/bake.rs in C: which face each pixel is on, which way a detailed model faces there, and what rays find round it.
#include "paint/bake.h"
#include "paint/curve.h"
#include "paint/rim.h"
#include "paint/whose.h"
#include <float.h>
#include "base/sort.h"

LIST(Bvh, Bvhs);
static inline float part_of(float x) { return x - truncf(x); }
static inline V2 v2(float x, float y) { return (V2){{x, y}}; }
static const void *layer_of(const Mesh *m, const char *name, uint32_t kind, uint32_t by) {
    const Layer *l = mesh_layer(m, name);
    if (!l || l->data.kind != kind || l->by != by || data_len(&l->data) != mesh_len(m, by)) return NULL;
    return l->data.u32.p;
}
static void of_triangles(const Mesh *m) {
    if (m->corners.n != faces_of(m) * 3) give_up("a model to bake that is not of triangles");
    for (size_t f = 0; f < m->from.n; f++) if (m->from.p[f] != f * 3) give_up("a model to bake that is not of triangles");
}
static inline Tri3 tri_of(const Mesh *m, uint32_t f) {
    const uint32_t *v = SPAN(m->corners, (size_t)f * 3, 3);
    return (Tri3){{AT(m->at, v[0]), AT(m->at, v[1]), AT(m->at, v[2])}};
}
static inline V3 blend(V3 a, V3 b, V3 c, V3 s) {
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = a.c[k] * s.c[0] + b.c[k] * s.c[1] + c.c[k] * s.c[2];
    return o;
}

// ---- the light model
/// Each point's direction with all its faces in it.
static void outs(const Mesh *m, V3s *o) {
    FILL(*o, v3(0.f, 0.f, 0.f));
    for (uint32_t f = 0; f < faces_of(m); f++) {
        Tri3 t = tri_of(m, f);
        V3 n = unit(face_way(m, f));
        for (size_t k = 0; k < 3; k++) {
            // By its angle there, so a face cut in two counts once.
            V3 a = t.p[k], b = t.p[(k + 1) % 3], c = t.p[(k + 2) % 3], *to = &o->p[m->corners.p[f * 3 + k]];
            *to = add(*to, mul(n, acosf(withinf(dot(unit(sub(b, a)), unit(sub(c, a))), -1.f, 1.f))));
        }
    }
    for (size_t i = 0; i < o->n; i++) o->p[i] = unit(o->p[i]);
}
Model bake_model(Mem *mem, const Mesh *m, const Layout *layout, V4s tangent) {
    of_triangles(m);
    size_t faces = faces_of(m);
    if (layout->uv.n != faces * 3 || layout->flat.n != faces * 3 || layout->piece.n != faces || tangent.n != faces * 3) give_up("a layout that is not this model's");
    Model o = {.mesh = m, .layout = layout, .tangent = tangent, .normal = layer_of(m, "normal", OF_V3, BY_CORNER),
        .part = layer_of(m, "part", OF_U32, BY_FACE), .leaf = layer_of(m, "leaf", OF_U32, BY_FACE), .mat = layer_of(m, "mat", OF_U32, BY_FACE)};
    SIZED(mem, o.out, m->at.n);
    outs(m, &o.out);
    return o;
}

typedef struct { V2 p[3]; } Placed;
static inline Placed placed(const Layout *l, uint32_t face, float side) {
    const V2 *u = SPAN(l->uv, (size_t)face * 3, 3);
    Placed o;
    for (int k = 0; k < 3; k++) o.p[k] = v2(u[k].c[0] * side, (1.f - u[k].c[1]) * side);
    return o;
}
/// Where a pixel is on its face: the shares of its three corners, past them outside it.
static inline V3 shares(const Placed *q, float x, float y) {
    V2 a = q->p[0], b = q->p[1], c = q->p[2];
    float d = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]);
    if (fabsf(d) < 1e-12f) return v3(1.f, 0.f, 0.f);
    float v = ((x - a.c[0]) * (c.c[1] - a.c[1]) - (y - a.c[1]) * (c.c[0] - a.c[0])) / d;
    float w = ((b.c[0] - a.c[0]) * (y - a.c[1]) - (b.c[1] - a.c[1]) * (x - a.c[0])) / d;
    return v3(1.f - v - w, v, w);
}
/// The shares of the place on the face that is nearest to a pixel. (Those of a pixel beside a face as thin as a hair are large; cut off
/// at 0 they would be a place far along it.) `s`: its shares as they are.
static V3 nearest(const Placed *q, V3 s, float x, float y) {
    if (s.c[0] >= 0.f && s.c[1] >= 0.f && s.c[2] >= 0.f) return s;
    float best = FLT_MAX;
    V3 at = v3(1.f, 0.f, 0.f);
    for (int k = 0; k < 3; k++) {
        int j = (k + 1) % 3;
        float e0 = q->p[j].c[0] - q->p[k].c[0], e1 = q->p[j].c[1] - q->p[k].c[1], g0 = x - q->p[k].c[0], g1 = y - q->p[k].c[1];
        float t = withinf((e0 * g0 + e1 * g1) / mostf(e0 * e0 + e1 * e1, 1e-20f), 0.f, 1.f), a = e0 * t - g0, b = e1 * t - g1, far = a * a + b * b;
        if (far < best) { best = far; at = v3(0.f, 0.f, 0.f); at.c[k] = 1.f - t; at.c[j] = t; }
    }
    return at;
}

/// How many pixels a place of a face lies in from the nearest of its sides.
static float in_from(const Placed *q, V3 s) {
    const V2 a = q->p[0], b = q->p[1], c = q->p[2];
    const float twice = fabsf((b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]));
    float least_ = FLT_MAX;
    for (int k = 0; k < 3; k++) {
        const V2 e = q->p[(k + 1) % 3], f = q->p[(k + 2) % 3];
        const float x = f.c[0] - e.c[0], y = f.c[1] - e.c[1];
        least_ = leastf(least_, s.c[k] * twice / mostf(sqrtf(x * x + y * y), 1e-9f));
    }
    return least_;
}
/// A ray's way no flatter than 60 degrees off how its place is shaded, which goes on from face to face but for a hard edge. With all faces in it the way out of a blade's edge lies along the blade: such a ray meets the edge itself
/// and not the side its pixel is on, three pixels wide and as each triangle of that edge happens to face. (The way out of a box's corner is 55 off.)
static V3 no_flatter(V3 out, V3 flat) {
    const float up = dot(out, flat);
    if (up >= .5f || len(flat) < .5f) return out;
    const V3 along = unit(sub(out, mul(flat, up)));
    return len(along) > .5f ? add(mul(flat, .5f), mul(along, .8660254f)) : flat;
}
Spot bake_spot(const Model *m, uint32_t face, size_t side, float x, float y, bool on, V3 *out) {
    const Layout *l = m->layout;
    const Mesh *mesh = m->mesh;
    Placed q = placed(l, face, (float)side);
    V3 raw = shares(&q, x, y), h = nearest(&q, raw, x, y), s = h;
    // On its very edge a ray could as well meet the wall below it: a hair further in it is this face's own. Past the edge the surface goes
    // on as it was, but no further than three times the face.
    if (on) {
        if (h.c[0] == 0.f || h.c[1] == 0.f || h.c[2] == 0.f) for (int k = 0; k < 3; k++) s.c[k] = h.c[k] * (1.f - 2e-4f) + 2e-4f / 3.f;
    } else {
        float far = 0.f;
        for (int k = 0; k < 3; k++) far = mostf(far, fabsf(raw.c[k] - h.c[k]));
        float t = leastf(3.f / mostf(far, 1e-12f), 1.f);
        for (int k = 0; k < 3; k++) s.c[k] = h.c[k] + (raw.c[k] - h.c[k]) * t;
    }
    size_t f = (size_t)face * 3;
    const uint32_t *v = &mesh->corners.p[f];
    const V2 *fl = &l->flat.p[f];
    const V3 shaded = unit(m->normal ? blend(m->normal[f], m->normal[f + 1], m->normal[f + 2], h) : unit(face_way(mesh, face)));
    V3 way = {{0.f, 0.f, 0.f}};
    if (out) {
        way = unit(blend(m->out.p[v[0]], m->out.p[v[1]], m->out.p[v[2]], h));
        // On a blade's edge itself there is neither side: what goes on past it is what lies a pixel in from there.
        if (on && dot(way, shaded) < .5f && in_from(&q, h) < 1.f) {
            float dx = 0.f, dy = 0.f;
            for (int k = 0; k < 3; k++) { dx += q.p[k].c[0] * (1.f / 3.f - h.c[k]); dy += q.p[k].c[1] * (1.f / 3.f - h.c[k]); }
            const float t = leastf(1.f / mostf(sqrtf(dx * dx + dy * dy), 1e-6f), 1.f);
            for (int k = 0; k < 3; k++) s.c[k] = h.c[k] + (1.f / 3.f - h.c[k]) * t;
        }
        way = no_flatter(way, shaded);
    }
    Spot o = {.p = blend(mesh->at.p[v[0]], mesh->at.p[v[1]], mesh->at.p[v[2]], s),
        .n = shaded,
        .part = m->part ? m->part[face] : 0, .leaf = m->leaf ? m->leaf[face] : 0, .mat = m->mat ? m->mat[face] : 0};
    for (int k = 0; k < 2; k++) o.flat.c[k] = fl[0].c[k] * s.c[0] + fl[1].c[k] * s.c[1] + fl[2].c[k] * s.c[2];
    if (out) *out = way;
    return o;
}
Round bake_points(const Model *m, uint32_t face, size_t side, float x, float y) {
    Placed q = placed(m->layout, face, (float)side);
    V3 s = nearest(&q, shares(&q, x, y), x, y);
    const uint32_t *v = SPAN(m->mesh->corners, (size_t)face * 3, 3);
    return (Round){{v[0], v[1], v[2]}, {s.c[0], s.c[1], s.c[2]}};
}
void bake_frame(const Model *m, uint32_t face, size_t side, float x, float y, V3 out[3]) {
    Placed q = placed(m->layout, face, (float)side);
    V3 s = nearest(&q, shares(&q, x, y), x, y), flat = {{0.f, 0.f, 0.f}};
    size_t f = (size_t)face * 3;
    if (!m->normal) flat = unit(face_way(m->mesh, face));
    const V4 *g = &m->tangent.p[f];
    V3 n = m->normal ? blend(m->normal[f], m->normal[f + 1], m->normal[f + 2], s) : blend(flat, flat, flat, s), t;
    for (int k = 0; k < 3; k++) t.c[k] = g[0].c[k] * s.c[0] + g[1].c[k] * s.c[1] + g[2].c[k] * s.c[2];
    out[0] = t;
    out[1] = mul(cross(n, t), g[0].c[3]);
    out[2] = n;
}
/// A direction as a normal map holds it: along the tangent, up the picture, and out.
static V3 into_frame(const V3 f[3], V3 way) {
    V3 r0 = cross(f[1], f[2]), r1 = cross(f[2], f[0]), r2 = cross(f[0], f[1]);
    float sign = dot(f[0], r0) < 0.f ? -1.f : 1.f;
    V3 v = unit(v3(dot(way, r0) * sign, dot(way, r1) * sign, dot(way, r2) * sign));
    return len(v) > 0.5f ? v : v3(0.f, 0.f, 1.f);
}

V3 bake_way_in(const V3 frame[3], V3 way) { return into_frame(frame, way); }

// ---- which face each pixel is on
enum { BAND = 32 };
LIST(size_t, Sizes);
typedef struct { const Layout *l; size_t side; Ids from, faces, out, had; Sizes twice; } Raster;
static void heights(const Placed *p, float *lo, float *hi) {
    *lo = leastf(leastf(p->p[0].c[1], p->p[1].c[1]), p->p[2].c[1]);
    *hi = mostf(mostf(p->p[0].c[1], p->p[1].c[1]), p->p[2].c[1]);
}
/// The first pixel whose middle is not before `x`.
static inline size_t pixel_at(float x) { return place((double)mostf(ceilf(x - 0.5f), 0.f)); }
static void raster_bands(void *of, size_t from, size_t to) {
    Raster *w = of;
    size_t side = w->side;
    for (size_t b = from; b < to; b++) {
        size_t twice = 0, top = b * BAND, end = top + BAND < side ? top + BAND : side;
        for (uint32_t i = w->from.p[b]; i < w->from.p[b + 1]; i++) {
            uint32_t f = w->faces.p[i];
            Placed p = placed(w->l, f, (float)side);
            float lo, hi;
            heights(&p, &lo, &hi);
            size_t first = pixel_at(lo), last = pixel_at(hi);
            if (first < top) first = top;
            if (last > end) last = end;
            for (size_t y = first; y < last; y++) {
                float at = (float)y + 0.5f, left = FLT_MAX, right = -FLT_MAX;
                for (int k = 0; k < 3; k++) {
                    // Either face of an edge works it out the same way, so no pixel falls between them.
                    V2 a = p.p[k], c = p.p[(k + 1) % 3];
                    if (!(a.c[1] < c.c[1] || (a.c[1] == c.c[1] && a.c[0] <= c.c[0]))) { V2 t = a; a = c; c = t; }
                    if (a.c[1] <= at && at < c.c[1]) {
                        float x = a.c[0] + (at - a.c[1]) * ((c.c[0] - a.c[0]) / (c.c[1] - a.c[1]));
                        left = leastf(left, x); right = mostf(right, x);
                    }
                }
                size_t x0 = pixel_at(left), x1 = pixel_at(right);
                if (x1 > side) x1 = side;
                if (x0 >= x1) continue;
                uint32_t *row = SPAN(w->out, y * side, side);
                for (size_t x = x0; x < x1; x++) { twice += row[x] != NONE; row[x] = f; }
            }
        }
        AT(w->twice, b) = twice;
    }
}
static void ring_rows(void *of, size_t from, size_t to) {
    Raster *w = of;
    size_t side = w->side;
    for (size_t y = from; y < to; y++) {
        uint32_t *row = SPAN(w->out, y * side, side);
        // This row, the one above it and the one below, as they were.
        const uint32_t *had[3] = {SPAN(w->had, y * side, side), y ? SPAN(w->had, (y - 1) * side, side) : NULL, y + 1 < side ? SPAN(w->had, (y + 1) * side, side) : NULL};
        for (size_t x = 0; x < side; x++) {
            if (row[x] != NONE) continue;
            for (int d = 0; d < 3 && row[x] == NONE; d++) {
                const uint32_t *h = had[d];
                if (!h) continue;
                if (h[x] != NONE) row[x] = h[x];
                else if (x && h[x - 1] != NONE) row[x] = h[x - 1];
                else if (x + 1 < side) row[x] = h[x + 1];
            }
        }
    }
}
Ids bake_raster(Mem *mem, const Layout *l, size_t side, size_t ring, unsigned threads, size_t *twice) {
    size_t faces = l->piece.n;
    if (l->uv.n != faces * 3) give_up("a layout that is not a corner for each of three");
    Mem own;
    mem_open(&own);
    size_t bands = (side + BAND - 1) / BAND;
    Raster w = {.l = l, .side = side};
    SIZED(mem, w.out, side * side);
    FILL(w.out, NONE);
    SIZED(&own, w.from, bands + 2);
    SIZED(&own, w.twice, bands);
    FILL(w.from, 0);
    // Counted, then put: `from[b + 1]` is where band b's begin until all are in.
    for (int pass = 0; pass < 2 && side; pass++) {
        for (uint32_t f = 0; f < faces; f++) {
            if (l->piece.p[f] == NONE) continue;
            Placed p = placed(l, f, (float)side);
            float lo, hi;
            heights(&p, &lo, &hi);
            if (hi <= 0.f || lo >= (float)side) continue;
            size_t a = place((double)lo) / BAND, b = place((double)hi);
            b = (b < side - 1 ? b : side - 1) / BAND;
            for (; a <= b; a++) { if (pass) w.faces.p[w.from.p[a + 1]++] = f; else AT(w.from, a + 2)++; }
        }
        if (!pass) {
            for (size_t b = 0; b < bands; b++) w.from.p[b + 2] += w.from.p[b + 1];
            SIZED(&own, w.faces, w.from.p[bands + 1]);
        }
    }
    share(bands, 1, threads, raster_bands, &w);
    *twice = 0;
    for (size_t b = 0; b < bands; b++) *twice += w.twice.p[b];
    if (ring) SIZED(&own, w.had, side * side);
    for (size_t r = 0; r < ring; r++) {
        copy(w.had.p, w.out.p, side * side * sizeof *w.out.p);
        share(side, 64, threads, ring_rows, &w);
    }
    mem_close(&own);
    return w.out;
}

// ---- a detailed model

/// Some faces of a mesh. `folds`: it is cloth in folds: a ray may meet the back or the next fold of it before the one it is for.
typedef struct { Wide wide; Ids face; V3s way; bool folds; } Tree;
LIST(Tree, Trees);
/// The parts of a mesh, and each lame of one that has lames, with a tree of its own; `key`: by part and lame, going up.
typedef struct { Trees trees; Ids key; uint32_t leaves; } Kin;
struct High {
    const Mesh *mesh, *low, *round; uint32_t own; float cage; HighWays ways; const V3 *normal; const uint32_t *part, *leaf, *mat;
    Mem trees; bool grown, has_more; Kin parts, light; Tree more; Bvh all; const uint32_t *all_part, *all_mat;      // the last three only while it is grown
    Wide below; V3s below_way; Bvh keen;     // the light mesh for rays, and its hard edges, each as a triangle with no width: these too only while it is grown
    struct Laid { bool is; float band, share; } *laid;          // of each part of its own: another detailed model lies over all of it; how far in from a hard edge its rays lean
    bool judged, any_laid;
    float most_cage;                         // how far it may be made where nobody said how far; 0 where somebody did
    Whose whose;                             // how far out by place, of what is laid over it; empty where somebody said how far
};

static TriPlaces lies_of(const Mesh *m, const Ids *face) {
    TriPlaces t = mesh_places(m->at, m->corners);
    if (face) { t.n = face->n; t.which = face->p; }
    return t;
}
typedef struct { const Mesh *m; Tree *t; } Turned;
static void turned_some(void *of, size_t from, size_t to) { Turned *w = of; for (size_t i = from; i < to; i++) AT(w->t->way, i) = unit(face_way(w->m, AT(w->t->face, i))); }
static Tree tree_of(Mem *mem, const Mesh *m, Ids face, unsigned threads) {
    Tree t = {.face = face};
    SIZED(mem, t.way, face.n);
    share(face.n, 8192, threads, turned_some, &(Turned){m, &t});
    const Layer *sewn = mesh_layer(m, "sewn");
    t.folds = sewn && sewn->data.kind == OF_F32 && face.n && face.p[0] < sewn->data.f32.n && sewn->data.f32.p[face.p[0]] >= 1.f;
    t.wide = bvh_wide_of(mem, lies_of(m, &face), threads);
    return t;
}
typedef struct { Mem *mem; const Mesh *m; Kin *k; unsigned threads; } Planting;
static void plant(void *of, size_t from, size_t to) {
    Planting *w = of;
    for (size_t i = from; i < to; i++) w->k->trees.p[i] = tree_of(w->mem, w->m, w->k->trees.p[i].face, w->threads);
}
/// Of the parts numbered from `from`, less than `below`.
static Kin kin_of(Mem *mem, const Mesh *m, uint32_t from, uint32_t below, unsigned threads) {
    const uint32_t *part = layer_of(m, "part", OF_U32, BY_FACE), *leaf = layer_of(m, "leaf", OF_U32, BY_FACE);
    size_t faces = faces_of(m);
    Kin k = {.leaves = 1};
    if (leaf && faces) { uint32_t top = 0; for (size_t f = 0; f < faces; f++) if (leaf[f] > top) top = leaf[f]; k.leaves = top + 1; }
    Mem own;
    mem_open(&own);
    Keyeds by = {0}, spare = {0};
    for (uint32_t f = 0; f < faces; f++) {
        uint32_t p = part ? part[f] : 0;
        if (p >= from && p < below) PUSH(&own, by, (Keyed){(uint32_t)(p * k.leaves + (leaf ? leaf[f] : 0)), f});
    }
    sort_keyed(&own, &by, &spare, threads);
    for (size_t i = 0, to; i < by.n; i = to) {
        for (to = i + 1; to < by.n && by.p[to].key == by.p[i].key;) to++;
        Tree t = {.wide = {{0}, {0}}};
        SIZED(mem, t.face, to - i);
        for (size_t x = i; x < to; x++) t.face.p[x - i] = by.p[x].v;
        PUSH(mem, k.key, (uint32_t)by.p[i].key);
        PUSH(mem, k.trees, t);
    }
    // A few large ones are made one after another by all threads, many small ones each by one.
    if (k.trees.n < threads) for (size_t i = 0; i < k.trees.n; i++) k.trees.p[i] = tree_of(mem, m, k.trees.p[i].face, threads);
    else { Planting w = {mem, m, &k, threads}; share(k.trees.n, 1, threads, plant, &w); }
    mem_close(&own);
    return k;
}
static const Tree *kin_get(const Kin *k, const Spot *s) {
    if (s->leaf >= k->leaves) return NULL;
    uint32_t key = s->part * k->leaves + s->leaf;
    size_t lo = 0, hi = k->key.n;
    if (key < hi && k->key.p[key] == key) return &k->trees.p[key];        // none left out before it
    while (lo < hi) { size_t i = (lo + hi) / 2; if (k->key.p[i] < key) lo = i + 1; else hi = i; }
    return lo < k->key.n && k->key.p[lo] == key ? &k->trees.p[lo] : NULL;
}

/// Of all that faces a ray, what it meets nearest to `at` along it.
static bool tree_closest(const Tree *t, V3 from, V3 way, float at, Hit *out) {
    float gone = 0.f;
    bool any = false;
    for (int i = 0; i < 8; i++) {
        Hit h;
        if (!wide_ray(&t->wide, add(from, mul(way, gone)), way, at * 2.f - gone, &h)) break;
        float far = gone + h.t;
        if (dot(AT(t->way, h.tri), way) < -0.17f && (!any || fabsf(far - at) < fabsf(out->t - at))) { any = true; *out = (Hit){far, h.tri}; }
        if (far >= at) break;
        gone = far + 2e-5f;
    }
    return any;
}
static bool tree_met(const Tree *t, V3 from, V3 way, float at, Hit *out) {
    return t->folds ? tree_closest(t, from, way, at, out) : wide_ray(&t->wide, from, way, at * 2.f, out);
}

typedef struct { const Bvh *tree, *ends; const Mesh *m, *low; size_t every; float most; Floats far; Flags not_; } Reaching;
/// Where the light mesh ends, as triangles that are lines: nothing if it is closed.
static Tri3s ends_of(Mem *m, const Mesh *low, unsigned threads) {
    Tri3s ends = {0};
    const Ids mate = rim_mates(m, low, threads);
    for (size_t c = 0; c < mate.n; c++) if (mate.p[c] == NONE) {
        const V3 a = low->at.p[low->corners.p[c]], b = low->at.p[low->corners.p[c % 3 < 2 ? c + 1 : c - 2]];
        PUSH(m, ends, ((Tri3){{a, b, b}}));
    }
    return ends;
}
static void reach_some(void *of, size_t from, size_t to) {
    Reaching *w = of;
    for (size_t i = from; i < to; i++) {
        const V3 p = w->m->at.p[i * w->every];
        Near n, end;
        w->far.p[i] = 0.f;
        if (w->not_.n && AT(w->not_, i * w->every)) continue;
        if (!bvh_nearest(w->tree, p, w->most, &n)) continue;
        // Beside where the light mesh ends, and not over it: no ray of it goes there, however far that is.
        if (w->ends && n.d > 0.f && fabsf(dot(sub(p, n.at), unit(face_way(w->low, n.tri)))) < .7f * n.d && bvh_nearest(w->ends, p, n.d * 1.0001f, &end)) continue;
        w->far.p[i] = n.d;
    }
}
High *bake_high(Mem *mem, const Mesh *m, uint32_t own_parts, const Mesh *low, float cage, unsigned threads) {
    of_triangles(m);
    of_triangles(low);
    size_t got = 0;
    High *h = mem_grow(mem, NULL, &got, 1, sizeof *h);
    *h = (High){.mesh = m, .low = low, .own = own_parts, .cage = cage, .normal = layer_of(m, "normal", OF_V3, BY_CORNER), .part = layer_of(m, "part", OF_U32, BY_FACE),
        .leaf = layer_of(m, "leaf", OF_U32, BY_FACE), .mat = layer_of(m, "mat", OF_U32, BY_FACE)};
    got = 0;
    h->laid = mem_grow(mem, NULL, &got, own_parts + 1, sizeof *h->laid);
    for (uint32_t p = 0; p <= own_parts; p++) h->laid[p] = (struct Laid){0};
    if (!(cage > 0.f)) {
        // As far as any of it lies from the light mesh, and a little more.
        Mem own;
        mem_open(&own);
        Box3 box = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
        mesh_box(low, &box);
        float most_ = len(sub(box.hi, box.lo)) * 0.1f, far = 0.f;
        Bvh tree = bvh_new(&own, mesh_tri3s(&own, low->at, low->corners), threads);
        size_t every = m->at.n / 6000 > 1 ? m->at.n / 6000 : 1;
        const Tri3s ends = ends_of(&own, low, threads);
        Bvh rims;
        if (ends.n) rims = bvh_new(&own, ends, threads);
        // What is another thing's is no measure of it.
        h->whose = whose_new(mem, &own, m, own_parts, low, most_, threads);
        Flags not_ = {0};
        if (h->whose.other.n) {
            SIZED(&own, not_, m->at.n);
            FILL(not_, 0);
            for (size_t c = 0; c < m->corners.n; c++) if (AT(h->whose.other, c / 3)) AT(not_, m->corners.p[c]) = 1;
        }
        h->whose.other = (Flags){0};
        Reaching w = {.not_ = not_, .tree = &tree, .ends = ends.n ? &rims : NULL, .m = m, .low = low, .every = every, .most = most_};
        SIZED(&own, w.far, (m->at.n + every - 1) / every);
        share(w.far.n, 128, threads, reach_some, &w);
        for (size_t i = 0; i < w.far.n; i++) far = mostf(far, w.far.p[i]);
        h->cage = far * 1.25f + most_ * 0.005f;
        h->most_cage = most_;
        mem_close(&own);
    }
    return h;
}
void bake_high_ways(High *h, HighWays ways) {
    if (ways.point.n > h->mesh->at.n || ways.corner.n > h->mesh->corners.n || ways.corner.n % 3) give_up("ways of more than the detailed model has");
    h->ways = ways;
}
void bake_high_round(High *h, const Mesh *all) { of_triangles(all); h->round = all; }
static void laying(High *h, unsigned threads);
static void grow(High *h, unsigned threads) {
    if (h->grown) return;
    Mem *mem = &h->trees;
    mem_open(mem);
    h->grown = true;
    size_t many = 0, faces = faces_of(h->mesh);
#define OVER(f) ((h->part ? h->part[f] : 0) >= h->own)
    for (uint32_t f = 0; f < faces; f++) many += OVER(f);
    if ((h->has_more = many)) {
        Ids more = {0};
        SIZED(mem, more, many);
        many = 0;
        for (uint32_t f = 0; f < faces; f++) if (OVER(f)) more.p[many++] = f;
        h->more = tree_of(mem, h->mesh, more, threads);
        h->all = bvh_new(mem, mesh_tri3s(mem, h->low->at, h->low->corners), threads);
        h->all_part = layer_of(h->low, "part", OF_U32, BY_FACE);
        h->all_mat = layer_of(h->low, "mat", OF_U32, BY_FACE);
        h->below = bvh_wide_of(mem, lies_of(h->low, NULL), threads);
        SIZED(mem, h->below_way, faces_of(h->low));
        for (uint32_t f = 0; f < faces_of(h->low); f++) h->below_way.p[f] = unit(face_way(h->low, f));
    }
    h->parts = kin_of(mem, h->mesh, 0, h->own, threads);
    h->light = kin_of(mem, h->low, 0, h->own, threads);
    if (h->has_more) laying(h, threads);
}
void bake_high_bare(High *h) {
    if (!h || !h->grown) return;
    mem_close(&h->trees);
    h->grown = h->has_more = false;
    h->parts = h->light = (Kin){0};
    h->more = (Tree){0};
    h->all = h->keen = (Bvh){0};
    h->below = (Wide){0};
    h->below_way = (V3s){0};
}
/// Of all its parts: those of its own have their trees already.
static Kin high_kin(Mem *mem, const High *h, unsigned threads) {
    Kin all = {.leaves = h->parts.leaves};
    const Kin more = kin_of(mem, h->mesh, h->own, UINT32_MAX, threads);
    for (int k = 0; k < 2; k++) for (size_t i = 0; i < (k ? more : h->parts).trees.n; i++) { PUSH(mem, all.trees, (k ? more : h->parts).trees.p[i]); PUSH(mem, all.key, (k ? more : h->parts).key.p[i]); }
    return all;
}
const Mesh *bake_high_mesh(const High *h) { return h->mesh; }
float bake_cage(const High *h) { return h->cage; }
bool bake_high_by_place(const High *h) { return h->whose.cells.n; }
uint32_t bake_high_mat(const High *h, uint32_t face) { if (face >= faces_of(h->mesh)) give_up("a hit on a face that is not there"); return h->mat ? h->mat[face] : NONE; }

Round bake_high_points(const High *h, uint32_t face, V3 p) {
    Tri3 t = tri_of(h->mesh, face);
    V3 a = t.p[0], b = t.p[1], c = t.p[2], n = cross(sub(b, a), sub(c, a));
    float l = mostf(dot(n, n), 1e-30f), v = dot(cross(sub(p, a), sub(c, a)), n) / l, w = dot(cross(sub(b, a), sub(p, a)), n) / l;
    // Cut off at 0, and one again on the whole.
    float s[3] = {mostf(1.f - v - w, 0.f), mostf(v, 0.f), mostf(w, 0.f)}, all = s[0] + s[1] + s[2];
    const uint32_t *at = &h->mesh->corners.p[(size_t)face * 3];
    return (Round){{at[0], at[1], at[2]}, {s[0] / all, s[1] / all, s[2] / all}};
}
static V3 high_way(const High *h, uint32_t face, V3 p) {
    Tri3 t = tri_of(h->mesh, face);
    const size_t c = (size_t)face * 3, before = h->mesh->at.n - h->ways.point.n;
    V3 n[3];
    if (c < h->ways.corner.n) for (size_t k = 0; k < 3; k++) n[k] = AT(h->ways.corner, c + k);
    else if (h->ways.point.n) for (size_t k = 0; k < 3; k++) n[k] = AT(h->ways.point, AT(h->mesh->corners, c + k) - before);
    else if (h->normal) for (size_t k = 0; k < 3; k++) n[k] = h->normal[c + k];
    else return unit(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0])));
    Round r = bake_high_points(h, face, p);
    return unit(blend(n[0], n[1], n[2], v3(r.w[0], r.w[1], r.w[2])));
}
typedef struct { float t; uint32_t face; V3 n; } Found;
/// What the first two rays of `own_met` meet, FLT_MAX for nothing: asked for some neighbours together before (`soon_of`).
/// `asked`: `more_met` was, too, along `lean`; whether it `met` anything, and what.
typedef struct { bool is; Hit out, in; bool asked, met; V3 lean; Hit more; } Soon;
/// What of the detailed model's own part is over or under a place.
static bool own_met(const High *h, const Tree *t, const Spot *s, V3 out, V3 from, V3 way, const Soon *soon, Hit *o) {
    if (t->folds) return tree_met(t, from, way, h->cage, o);
    // Under a chin or between two fingers it starts within the other, whose far side, or the inside of a mouth in it, may face the ray
    // too: there what lies nearest to the light surface is what it is of.
    const Tree *l = kin_get(&h->light, s);
    Hit a;
    float hair = h->cage * 1e-3f + 1e-6f;
    if (soon) a = soon->out;
    if (l && (soon ? a.t < FLT_MAX : wide_ray(&l->wide, add(s->p, mul(out, hair)), out, h->cage, &a)) && dot(AT(l->way, a.tri), out) < 0.f && tree_closest(t, from, way, h->cage, o)) return true;
    // A ray that starts within something of the same part, as one from a thigh does in the other, leaves that first: what it finds after is
    // what it is of, if there is anything.
    Hit first;
    if (soon) first = soon->in;
    if (soon ? !(first.t < FLT_MAX) : !wide_ray(&t->wide, from, way, h->cage * 2.f, &first)) return false;
    a = first;
    float on = first.t;
    for (int i = 0; i < 4; i++) {
        if (dot(AT(t->way, a.tri), out) >= 0.f) { *o = (Hit){on, a.tri}; return true; }
        float step = on + h->cage * 1e-3f + 1e-6f;
        Hit next;
        if (!wide_ray(&t->wide, add(from, mul(way, step)), way, h->cage * 2.f - step, &next)) break;
        a = next;
        on = step + next.t;
    }
    *o = first;
    return true;
}
/// Whether what a ray found of the detail that is baked on and not kept is another part's: that one's own surface lies right by it, this one's far off.
/// A bottle's finer glass is so no part of the cork beside it, however far out the rays begin.
static bool of_another(const High *h, const Spot *s, V3 at, float off) {
    Near n;
    return h->all_part && off > 1e-5f && bvh_nearest(&h->all, at, off * 0.5f, &n) && h->all_part[n.tri] != s->part;
}
// What the maker laid over the light mesh as its detail (`more`): walked through from outside, each time a ray comes out of the open into something is a
// place it could be of. With nothing else of the light mesh above, the first of them is: a rivet, not the plate under it. Where another part of the light mesh
// lies above, as the next finger does, or the other wall of a cup, what is past the middle between the two is that one's.
enum { WALK = 64 };
typedef struct { const Tree *t; V3 way; size_t n; bool over; struct { float t; uint32_t tri; bool in; } at[WALK]; } Walk;     // over: there was more than that
static bool walk_on(void *of, const Met *m) {
    Walk *w = of;
    if (w->n == WALK) return false;
    const float faces = dot(AT(w->t->way, m->tri), w->way);
    if (faces == 0.f) return true;
    size_t i = w->n++;
    for (; i && (SPOT(w->at, i - 1).t > m->t || (SPOT(w->at, i - 1).t == m->t && SPOT(w->at, i - 1).tri > m->tri)); i--) SPOT(w->at, i) = SPOT(w->at, i - 1);
    SPOT(w->at, i).t = m->t; SPOT(w->at, i).tri = m->tri; SPOT(w->at, i).in = faces < 0.f;
    return true;
}
static void walks_on(void *of, size_t ray, float t, uint32_t tri) {
    Walk *w = (Walk *)of + ray;
    const Met m = {.t = t, .tri = tri};
    w->over = w->over || !walk_on(w, &m);
}
/// Whether what a ray met is another part's own detail, by its stuff: the light mesh has a part of that stuff, and it is the nearest to it.
static bool others_own(const High *h, uint32_t mat, uint32_t face, V3 at, float off) {
    if (!h->mat || !h->all_mat || h->mat[face] == mat || h->mat[face] == NONE) return false;
    Near n;
    return bvh_nearest(&h->all, at, off + h->cage * 0.05f, &n) && h->all_mat[n.tri] == h->mat[face];
}
/// `start`: how far out the ray begins; what it meets is told as if it had begun `cage` out.
static bool more_from(const High *h, V3 p, uint32_t mat, V3 out, float start, const Walk *soon, Hit *o) {
    const Tree *t = &h->more;
    const float cage = h->cage, hair = cage * 1e-3f + 1e-6f, in_ = cage - start;
    const V3 from = add(p, mul(out, cage)), way = mul(out, -1.f);
    Walk w;
    w.t = t; w.way = way; w.n = 0;
    if (soon) {
        if (soon->over) return tree_met(t, from, way, cage, o);
        for (w.n = 0; w.n < soon->n; w.n++) SPOT(w.at, w.n) = SPOT(soon->at, w.n);
    } else if (!wide_passes(&t->wide, 0, add(p, mul(out, start)), way, start + cage, walk_on, &w)) return tree_met(t, from, way, cage, o);
    if (!w.n) return false;
    for (size_t i = 0; i < w.n; i++) SPOT(w.at, i).t += in_;
    // A ray through the edge between two faces meets both.
    size_t n = 0;
    for (size_t i = 0; i < w.n; i++) {
        if (n && SPOT(w.at, i).in == SPOT(w.at, n - 1).in && SPOT(w.at, i).t - SPOT(w.at, n - 1).t < cage * 1e-5f + 1e-8f) continue;
        SPOT(w.at, n) = SPOT(w.at, i);
        n++;
    }
    int deep = 0, open = 0;
    for (size_t i = 0; i < n; i++) { deep += SPOT(w.at, i).in ? 1 : -1; if (deep < open) open = deep; }
    // The first that is no higher than half way to what lies above it; else the one nearest to the light surface. Of one alone that comes to the same, and nobody asks what lies above.
    float most_ = -1.f;
    const Hit none = {FLT_MAX, NONE};
    Hit first = none, near = none, any = none, alone = none;
    deep = 0;
    for (size_t i = 0; i < n; i++) {
        const float at = SPOT(w.at, i).t;
        const bool in = SPOT(w.at, i).in, free_ = deep == open;
        deep += in ? 1 : -1;
        if (!in) continue;
        const Hit is = {at, SPOT(w.at, i).tri};
        if (others_own(h, mat, AT(t->face, is.tri), add(from, mul(way, at)), fabsf(at - cage))) continue;
        if (any.tri == NONE || fabsf(at - cage) < fabsf(any.t - cage)) any = is;
        if (!free_) continue;
        if (first.tri == NONE && near.tri == NONE) { alone = is; }
        else if (first.tri == NONE) {
            if (most_ < 0.f) {
                Hit above;
                most_ = wide_ray(&h->below, add(p, mul(out, hair)), out, cage * 2.f, &above) && dot(AT(h->below_way, above.tri), out) < 0.f ? (above.t + hair) * 0.5f : cage * 2.f;
                if (cage - alone.t <= most_) first = alone;
            }
            if (first.tri == NONE && cage - at <= most_) first = is;
        }
        if (near.tri == NONE || fabsf(at - cage) < fabsf(near.t - cage)) near = is;
    }
    *o = first.tri != NONE ? first : near.tri != NONE ? near : any;
    return o->tri != NONE;
}
/// Where what was found lies `far` off, more than a thirtieth of the thing, and there is air under it and then the heavy surface, right there: that is it, and the other is the next fin's,
/// whose own light side is not given when one part of a thing is baked against the whole of it. What stands on it, or hangs close over it, is its detail, however high.
static bool right_there(const High *h, V3 p, uint32_t mat, V3 out, float far, const Walk *soon, Hit *o) {
    const Tree *t = &h->more;
    const float near = far * .1f, clear = far * .25f, top = far + near;
    const V3 from = add(p, mul(out, top)), way = mul(out, -1.f);
    Walk own;
    own.t = t; own.way = way; own.n = 0;
    if (soon ? soon->over : !wide_passes(&t->wide, 0, from, way, top + near, walk_on, &own)) return false;
    const Walk w = soon ? *soon : own;
    Hit best = {FLT_MAX, NONE};
    for (size_t i = 1; i < w.n; i++) {
        const float up = top - SPOT(w.at, i).t;
        if (!SPOT(w.at, i).in || fabsf(up) > near) continue;
        if (SPOT(w.at, i - 1).in || SPOT(w.at, i).t - SPOT(w.at, i - 1).t < clear) continue;
        if (others_own(h, mat, AT(t->face, SPOT(w.at, i).tri), add(p, mul(out, up)), fabsf(up))) continue;
        if (best.tri == NONE || fabsf(up) < fabsf(h->cage - best.t)) best = (Hit){h->cage - up, SPOT(w.at, i).tri};
    }
    if (best.tri == NONE) return false;
    *o = best;
    return true;
}
static bool more_met(const High *h, V3 p, uint32_t mat, V3 out, Hit *o) {
    if (h->more.folds) return tree_met(&h->more, add(p, mul(out, h->cage)), mul(out, -1.f), h->cage, o);
    // From no farther out than its detail lies there: past that is the next layer, or another spike's side. What finds nothing so looks from farther.
    const Reach r = whose_reach(&h->whose, p);
    if (!((r.from < h->cage && more_from(h, p, mat, out, r.from, NULL, o)) || more_from(h, p, mat, out, leastf(r.most, h->cage), NULL, o))) return false;
    const float far = fabsf(h->cage - o->t);
    if (h->whose.cells.n && far > h->most_cage * .3f) (void)right_there(h, p, mat, out, far, NULL, o);
    return true;
}
/// The same of up to FAN places side by side, whose rays go together; and where those begin, `start` out, and how far they go.
typedef struct { V3 from[FAN], way[FAN]; float far[FAN], start[FAN]; size_t who[FAN], n; Walk walk[FAN]; } Going;
static void going(Going *g, const Tree *t, size_t who, V3 p, V3 out, float start, float far) {
    const size_t i = g->n++;
    SPOT(g->who, i) = who; SPOT(g->from, i) = add(p, mul(out, start)); SPOT(g->start, i) = start; SPOT(g->far, i) = far; SPOT(g->way, i) = mul(out, -1.f);
    Walk *w = &SPOT(g->walk, i);
    w->t = t; w->way = g->way[i]; w->n = 0; w->over = false;
}
static void more_met_all(const High *h, const Spot *s, size_t n, Soon *soon) {
    const Tree *t = &h->more;
    UNMADE Going g;
    float most_[FAN];
    for (int turn = 0; turn < 2; turn++) {
        g.n = 0;
        for (size_t i = 0; i < n; i++) {
            Soon *q = &soon[i];
            if (!turn) {
                const Reach r = whose_reach(&h->whose, s[i].p);
                q->asked = true; q->met = false;
                SPOT(most_, i) = leastf(r.most, h->cage);
                if (!(r.from < h->cage)) continue;
                going(&g, t, i, s[i].p, q->lean, r.from, r.from + h->cage);
            } else if (!q->met) going(&g, t, i, s[i].p, q->lean, most_[i], most_[i] + h->cage);
        }
        wide_all(&t->wide, g.from, g.way, g.far, g.n, walks_on, g.walk);
        for (size_t k = 0; k < g.n; k++) { Soon *q = &soon[g.who[k]]; const Spot *at = &s[g.who[k]]; q->met = more_from(h, at->p, at->mat, q->lean, g.start[k], &g.walk[k], &q->more); }
    }
    if (!h->whose.cells.n) return;
    g.n = 0;
    for (size_t i = 0; i < n; i++) {
        const float far = fabsf(h->cage - soon[i].more.t), top = far + far * .1f;
        if (soon[i].met && far > h->most_cage * .3f) going(&g, t, i, s[i].p, soon[i].lean, top, top + far * .1f);
    }
    wide_all(&t->wide, g.from, g.way, g.far, g.n, walks_on, g.walk);
    for (size_t k = 0; k < g.n; k++) { Soon *q = &soon[g.who[k]]; const Spot *at = &s[g.who[k]]; (void)right_there(h, at->p, at->mat, q->lean, fabsf(h->cage - q->more.t), &g.walk[k], &q->more); }
}
/// Whether a place of the light mesh lies within another piece of it, as the root of a finger does in a palm: nobody sees it.
static bool buried(const High *h, V3 p, V3 n) {
    Hit a;
    return wide_ray(&h->below, add(p, mul(n, h->cage * 1e-3f + 1e-6f)), n, FLT_MAX, &a) && dot(AT(h->below_way, a.tri), n) > 0.f;
}
/// Whether it lies in a slit: another side of the light mesh stands over it nearer than `gap`.
static bool in_slit(const High *h, V3 p, V3 n, float gap) { Hit a; return wide_ray(&h->below, add(p, mul(n, h->cage * 1e-3f + 1e-6f)), n, gap, &a); }
static bool is_laid(const High *h, uint32_t part) { return h->any_laid && part < h->own && h->laid[part].is; }
/// Which way the rays of a place go. Out of a hard edge they lean, so that both its sides see all of a bevel between them; further in than the detail is high they
/// go as it is shaded, or a bolt on a flat side is drawn beside where it stands. `free_`: 1 where no hard edge is so near.
static V3 lean(const High *h, const Spot *s, V3 out, float *free_) {
    float k = 1.f;
    if (free_) *free_ = 1.f;
    if (!is_laid(h, s->part)) return out;
    const float band = h->laid[s->part].band;
    Near n;
    if (h->keen.tris.n && band > 0.f && bvh_nearest(&h->keen, s->p, band, &n)) { k = n.d / band; k = k * k * (3.f - 2.f * k); }
    if (free_) *free_ = k;
    const V3 is = unit(add(mul(out, 1.f - k), mul(s->n, k)));
    return len(is) > 0.5f ? is : out;
}
static bool high_met(const High *h, const Spot *s, V3 out, const Soon *soon, Found *o) {
    Hit a;
    const Tree *t = NULL;
    if (h->has_more) {
        const bool known = soon && soon->asked;
        out = known ? soon->lean : lean(h, s, out, NULL);
        if (known) a = soon->more;
        if ((known ? soon->met : more_met(h, s->p, s->mat, out, &a)) && (is_laid(h, s->part) || !of_another(h, s, add(s->p, mul(out, h->cage - a.t)), fabsf(a.t - h->cage)))) t = &h->more;
        else if (is_laid(h, s->part)) return false;
    }
    const V3 from = add(s->p, mul(out, h->cage)), way = mul(out, -1.f);
    if (!t) {
        t = kin_get(&h->parts, s);
        if (!t || !own_met(h, t, s, out, from, way, soon && soon->is ? soon : NULL, &a)) return false;
    }
    uint32_t face = AT(t->face, a.tri);
    *o = (Found){a.t, face, high_way(h, face, add(from, mul(way, a.t)))};
    return true;
}
static bool high_hit(const High *h, const Spot *s, V3 out, Found *o) { return high_met(h, s, out, NULL, o); }
bool bake_reached(const High *h, const Spot *s, V3 out, Spot *there, float *up, float *free_) {
    Found f;
    if (free_) (void)lean(h, s, out, free_);
    if (!high_met(h, s, out, NULL, &f)) return false;
    *there = bake_moved(h, *s, out, &(Under){f.t, f.face, {{0.f, 0.f}}});
    *up = h->cage - f.t;
    return true;
}
void bake_high_grown(High *h, unsigned threads) { grow(h, threads); }
bool bake_buried(const High *h, V3 p, V3 n) { return buried(h, p, n); }
bool bake_slit(const High *h, V3 p, V3 n, float gap) { return in_slit(h, p, n, gap); }
bool bake_hidden(const High *h, V3 p, V3 n) {
    enum { LOOKS = 24 };
    const V3 from = add(p, mul(n, h->cage * 1e-3f + 1e-6f)), side = unit(fabsf(n.c[2]) < .9f ? cross(v3(0.f, 0.f, 1.f), n) : cross(v3(1.f, 0.f, 0.f), n)), up = cross(n, side);
    for (int i = 0; i < LOOKS; i++) {
        const float u = ((float)i + .5f) / (float)LOOKS, a = 2.399963f * (float)i, r = sqrtf(u);
        Hit hit;
        if (!wide_ray(&h->below, from, add(add(mul(side, cosf(a) * r), mul(up, sinf(a) * r)), mul(n, sqrtf(1.f - u))), FLT_MAX, &hit)) return false;
    }
    return true;
}
bool bake_beside(const High *h, V3 p, float reach) {
    enum { LOOKS = 48 };
    for (int i = 0; i < LOOKS && h->has_more; i++) {
        const float z = 1.f - ((float)i + .5f) * 2.f / (float)LOOKS, a = 2.399963f * (float)i, r = sqrtf(mostf(1.f - z * z, 0.f));
        Hit hit;
        if (wide_ray(&h->more.wide, p, v3(cosf(a) * r, sinf(a) * r, z), reach, &hit)) return true;
    }
    return false;
}
float bake_off(const High *h, V3 p, V3 out, float reach) {
    float best = 0.f;
    for (int k = 0; k < 2 && h->has_more; k++) {
        const V3 way = mul(out, k ? -1.f : 1.f);
        // Out of a plate its other side comes first.
        float gone = 0.f;
        for (int i = 0; i < 4 && gone < reach; i++) {
            Hit hit;
            if (!wide_ray(&h->more.wide, add(p, mul(way, gone)), way, reach - gone, &hit)) break;
            gone += hit.t + h->cage * 1e-3f + 1e-6f;
            if (dot(AT(h->more.way, hit.tri), out) < .3f) continue;
            if (best == 0.f || gone < best) best = gone;
            break;
        }
    }
    return best;
}
uint32_t bake_near(const High *h, V3 p, V3 n, float reach, V3 *at) {
    enum { LOOKS = 96 };
    uint32_t best = NONE;
    for (int i = 0; i < LOOKS && h->has_more; i++) {
        const float z = 1.f - ((float)i + .5f) * 2.f / (float)LOOKS, a = 2.399963f * (float)i, r = sqrtf(mostf(1.f - z * z, 0.f));
        const V3 way = v3(cosf(a) * r, sinf(a) * r, z);
        Hit hit;
        if (!wide_ray(&h->more.wide, p, way, reach, &hit) || dot(AT(h->more.way, hit.tri), n) < .3f) continue;
        best = AT(h->more.face, hit.tri); *at = add(p, mul(way, hit.t)); reach = hit.t;
    }
    return best;
}
bool bake_high_laid(const High *h, uint32_t part) { return is_laid(h, part); }
float bake_high_share(const High *h, uint32_t part) { return part < h->own ? h->laid[part].share : 0.f; }
size_t bake_high_own(const High *h) { return h->own; }
const Bvh *bake_high_keen(const High *h) { return &h->keen; }
/// The first rays of up to FAN neighbours, those of each part together.
static void soon_of(const High *h, const Spot *s, const V3 *out, size_t n, Soon *soon) {
    const float hair = h->cage * 1e-3f + 1e-6f;
    for (size_t i = 0; i < n; i++) soon[i].is = soon[i].asked = false;
    if (h->has_more && !h->more.folds && n > 2) {
        for (size_t i = 0; i < n; i++) soon[i].lean = lean(h, &s[i], out[i], NULL);
        more_met_all(h, s, n, soon);
    }
    for (size_t from = 0, to; from < n; from = to) {
        for (to = from + 1; to < n && s[to].part == s[from].part && s[to].leaf == s[from].leaf; to++) {}
        const Tree *t = kin_get(&h->parts, &s[from]), *l = kin_get(&h->light, &s[from]);
        // Where all of a part's detail was laid over it, its own is never asked for.
        if (!t || t->folds || to - from < 3 || (h->has_more && is_laid(h, s[from].part))) continue;
        const size_t many = to - from;
        V3 o[FAN], way[FAN];
        Hit hit[FAN];
        if (l) {
            for (size_t i = 0; i < many; i++) SPOT(o, i) = add(s[from + i].p, mul(out[from + i], hair));
            wide_near(&l->wide, o, out + from, many, h->cage, BUNCH_WHICH, hit);
            for (size_t i = 0; i < many; i++) soon[from + i].out = SPOT(hit, i);
        }
        for (size_t i = 0; i < many; i++) { SPOT(o, i) = add(s[from + i].p, mul(out[from + i], h->cage)); SPOT(way, i) = mul(out[from + i], -1.f); }
        wide_near(&t->wide, o, way, many, h->cage * 2.f, BUNCH_WHICH, hit);
        for (size_t i = 0; i < many; i++) { soon[from + i].in = SPOT(hit, i); soon[from + i].is = true; }
    }
}
Spot bake_moved(const High *h, Spot s, V3 out, const Under *u) {
    if (u->face == NONE) return s;
    if (h->has_more) out = lean(h, &s, out, NULL);
    V3 p = add(s.p, mul(out, h->cage - u->t));
    uint32_t f = u->face;
    return (Spot){p, high_way(h, f, p), s.flat, h->part ? h->part[f] : 0, h->leaf ? h->leaf[f] : 0, h->mat ? h->mat[f] : 0};
}

/// Which of its own parts have all of their detail in what was laid over them: the light mesh is then only what wears the pictures. It stands for nothing where
/// a ray finds none, and shades nothing: what of the detail lies a hair below it was black.
typedef struct { High *h; V3s p, n; Ids part, mat; Floats off; } Sounding;
static void sound_some(void *of, size_t from, size_t to) {
    Sounding *w = of;
    for (size_t i = from; i < to; i++) { Hit a; w->off.p[i] = more_met(w->h, w->p.p[i], w->mat.p[i], w->n.p[i], &a) ? fabsf(a.t - w->h->cage) : -1.f; }
}
static void laying(High *h, unsigned threads) {
    enum { SOUNDED = 1500 };
    const Mesh *m = h->low;
    const size_t faces = faces_of(m);
    const V3 *normal = layer_of(m, "normal", OF_V3, BY_CORNER);
    Mem own;
    mem_open(&own);
    if (!h->judged) {
        V3s out = {0};
        SIZED(&own, out, m->at.n);
        outs(m, &out);
        Reals area = {0};
        SIZED(&own, area, h->own);
        FILL(area, 0.);
        Sounding w = {.h = h};
#define PART(f) (h->all_part ? h->all_part[f] : 0)
        for (uint32_t f = 0; f < faces; f++) if (PART(f) < h->own) area.p[PART(f)] += (double)len(face_way(m, f));
        // Evenly over each part's surface, in the order of its faces.
        Reals gone = {0};
        SIZED(&own, gone, h->own);
        FILL(gone, 0.);
        uint32_t turn_ = 0;
        for (uint32_t f = 0; f < faces; f++) {
            const uint32_t p = PART(f);
            if (p >= h->own || !(area.p[p] > 0.)) continue;
            const double each = area.p[p] / (double)SOUNDED, a = (double)len(face_way(m, f));
            const uint32_t *v = &m->corners.p[(size_t)f * 3];
            for (double x = ceil(gone.p[p] / each - .5) + .5; x * each < gone.p[p] + a; x += 1.) {
                const uint32_t i = turn_++;
                float u = part_of((float)(i % 65521) * 0.7548777f), q = part_of((float)(i % 65521) * 0.5698403f);
                if (u + q > 1.f) { u = 1.f - u; q = 1.f - q; }
                const V3 s = v3(1.f - u - q, u, q);
                const V3 at = blend(m->at.p[v[0]], m->at.p[v[1]], m->at.p[v[2]], s);
                if (buried(h, at, unit(face_way(m, f)))) continue;
                PUSH(&own, w.p, at);
                PUSH(&own, w.n, unit(blend(out.p[v[0]], out.p[v[1]], out.p[v[2]], s)));
                PUSH(&own, w.part, p);
                PUSH(&own, w.mat, h->all_mat ? h->all_mat[f] : 0);
            }
            gone.p[p] += a;
        }
        SIZED(&own, w.off, w.p.n);
        share(w.p.n, 64, threads, sound_some, &w);
        // How far out was told by how far the detail lies from the light mesh. A corner of that which stands out over a round one is farther from it: those that
        // found nothing try again from as far as may be, and what they need all rays get.
        if (h->most_cage > h->cage) {
            const float was = h->cage;
            Sounding far = {.h = h};
            for (size_t i = 0; i < w.p.n; i++) if (w.off.p[i] < 0.f && !in_slit(h, w.p.p[i], w.n.p[i], h->most_cage * .3f)) { PUSH(&own, far.p, w.p.p[i]); PUSH(&own, far.n, w.n.p[i]); PUSH(&own, far.part, w.part.p[i]); PUSH(&own, far.mat, w.mat.p[i]); }
            SIZED(&own, far.off, far.p.n);
            h->cage = leastf(h->most_cage, was * 3.f);
            share(far.p.n, 64, threads, sound_some, &far);
            float need = was;
            for (size_t i = 0; i < far.p.n; i++) need = mostf(need, far.off.p[i] * 1.1f);
            h->cage = leastf(need, h->cage);
            if (h->cage > was) share(w.p.n, 64, threads, sound_some, &w);
        }
        h->most_cage = 0.f;
        for (uint32_t p = 0; p < h->own; p++) {
            Keyeds off = {0}, spare = {0};
            size_t all = 0;
            for (size_t i = 0; i < w.p.n; i++) if (w.part.p[i] == p) { all++; if (w.off.p[i] >= 0.f) PUSH(&own, off, ((Keyed){(uint64_t)(uint32_t)rank(w.off.p[i]), (uint32_t)i})); }
            h->laid[p].share = all ? (float)off.n / (float)all : 1.f;
            // A badge or a row of rivets covers little of a part, and is meant to; one that covers most of it is meant for all of it.
            if (!all || off.n * 10 < all * 6) continue;
            sort_keyed(&own, &off, &spare, 1);
            // A ray that leans by a right angle's half lands as far aside as the detail is high: within twice that none crosses its neighbour.
            h->laid[p] = (struct Laid){true, w.off.p[AT(off, off.n * 9 / 10).v] * 2.f, h->laid[p].share};
            h->any_laid = true;
        }
        h->judged = true;
    }
    // Where the light mesh is shaded with an edge the two sides' normals part.
    if (h->any_laid && normal) {
        const EdgeMap e = edges_of(&own, m, threads);
        Tri3s keen = {0};
        for (size_t i = 0; i < e.ends.n; i++) {
            uint32_t f[2];
            if (!edge_twins(&e, i, f) || !(PART(f[0]) < h->own && h->laid[PART(f[0])].is)) continue;
            const uint32_t *a = &m->corners.p[(size_t)f[0] * 3], *b = &m->corners.p[(size_t)f[1] * 3];
            Tri3 one = {0};
            size_t both = 0, apart = 0;
            for (size_t k = 0; k < 3; k++) for (size_t j = 0; j < 3; j++) if (a[k] == b[j] && both < 2) {
                SPOT(one.p, both) = AT(m->at, a[k]);
                both++;
                apart += dot(normal[(size_t)f[0] * 3 + k], normal[(size_t)f[1] * 3 + j]) < 0.97f;
            }
            if (both < 2 || !apart) continue;
            one.p[2] = mul(add(one.p[0], one.p[1]), 0.5f);
            PUSH(&own, keen, one);
        }
        if (keen.n) h->keen = bvh_new(&h->trees, keen, threads);
    }
#undef PART
    mem_close(&own);
}

typedef struct { const Model *model; const High *high; Ids faces; size_t side; Unders out; Sizes all, lost; Flags fine; Ids asked; Floats left; bool ways; } Undering;      // fine: of each part
/// 1 << `fine` rays over a pixel, evenly from a place at random: the sum of the ways they find, and how many found anything. Past the edge of its face the surface goes on as it was, where
/// they mostly find nothing: held to the edge all of those would find what is on it. A pixel whose middle is past the edge is taken as the last one before.
static V3 many_ways(const Undering *w, size_t x, size_t y, unsigned fine, float *many) {
    const uint32_t face = AT(w->faces, y * w->side + x), dice = noise_hash((int32_t)x, (int32_t)y, 84, fine);
    const float from[2] = {(float)(dice >> 8 & 4095) / 4096.f, (float)(dice >> 20) / 4096.f};
    const Round in = bake_points(w->model, face, w->side, (float)x + .5f, (float)y + .5f);
    const V2 *uv = &w->model->layout->uv.p[(size_t)face * 3];
    float mid[2] = {0.f, 0.f};
    for (int k = 0; k < 3; k++) { mid[0] += uv[k].c[0] * in.w[k] * (float)w->side; mid[1] += (1.f - uv[k].c[1]) * in.w[k] * (float)w->side; }
    V3 n = v3(0.f, 0.f, 0.f), frame[3];
    Found h;
    *many = 0.f;
    // So many at a time, whose rays go together.
    Spot spot[FAN];
    V3 out[FAN];
    Soon soon[FAN];
    float at[FAN][2];
    for (uint32_t first = 0, next; first < 1u << fine; first = next) {
        for (next = first; next < 1u << fine && next < first + FAN; next++) {
            uint32_t back = 0;
            for (unsigned b = 0; b < fine; b++) back = back << 1 | (next >> b & 1);
            float *a = SPOT(at, next - first);
            a[0] = mid[0] - .5f + part_of(from[0] + (float)next / (float)(1u << fine)); a[1] = mid[1] - .5f + part_of(from[1] + (float)back / (float)(1u << fine));
            SPOT(spot, next - first) = bake_spot(w->model, face, w->side, a[0], a[1], false, &SPOT(out, next - first));
        }
        soon_of(w->high, spot, out, next - first, soon);
        for (uint32_t k = 0; k < next - first; k++) {
            if (!high_met(w->high, &SPOT(spot, k), SPOT(out, k), &SPOT(soon, k), &h)) continue;
            bake_frame(w->model, face, w->side, at[k][0], at[k][1], frame);
            n = add(n, into_frame(frame, h.n));
            *many += 1.f;
        }
    }
    return n;
}
static void fine_some(void *of, size_t from, size_t to) {
    Undering *w = of;
    for (size_t i = from; i < to; i++) {
        float many;
        const V3 n = many_ways(w, AT(w->asked, i) % w->side, AT(w->asked, i) / w->side, 4, &many);
        w->left.p[i] = many > 7.f ? len(n) / many : 1.f;
    }
}
/// Which parts have detail finer than their pixels. Four rays of one pixel fall on the same side of threads as fine as that now and then, whole rows of pixels at once, and say it is all
/// one slope: in such a part no pixel is taken by its four.
static void fine_parts(Undering *w, Mem *own, unsigned threads) {
    enum { ASKED = 6000 };
    SIZED(own, w->fine, w->high->own + 1);
    FILL(w->fine, 0);
    size_t on = 0, k = 0;
    for (size_t i = 0; i < w->faces.n; i++) on += w->faces.p[i] != NONE;
    const size_t every = on / ASKED + 1;
    for (size_t i = 0; i < w->faces.n; i++) {
        if (w->faces.p[i] == NONE) continue;
        if (k % every == noise_hash((int32_t)(k / every), 84, 0, 0) % every) PUSH(own, w->asked, (uint32_t)i);
        k++;
    }
    SIZED(own, w->left, w->asked.n);
    share(w->asked.n, 32, threads, fine_some, w);
    Sizes all = {0}, low = {0};
    SIZED(own, all, w->fine.n); SIZED(own, low, w->fine.n);
    FILL(all, 0); FILL(low, 0);
#define PART(i) (w->model->part ? w->model->part[AT(w->faces, AT(w->asked, i))] : 0)
    for (size_t i = 0; i < w->asked.n; i++) if (is_laid(w->high, PART(i))) { AT(all, PART(i))++; AT(low, PART(i)) += w->left.p[i] < .9f; }
#undef PART
    for (size_t p = 0; p < all.n; p++) w->fine.p[p] = low.p[p] * 12 > all.p[p];
}
static void under_rows(void *of, size_t from, size_t to) {
    Undering *w = of;
    size_t side = w->side;
    static const float TRY[4][2] = {{-0.125f, -0.375f}, {0.375f, -0.125f}, {0.125f, 0.375f}, {-0.375f, 0.125f}};
    for (size_t y = from; y < to; y++) {
        const uint32_t *faces = SPAN(w->faces, y * side, side);
        Under *row = SPAN(w->out, y * side, side);
        size_t all = 0, lost = 0;
        // A few pixels at a time: the middle of each and four places round it, whose rays go together.
        enum { AT_ONCE = 3, EACH = 5 };
        const size_t each = w->ways ? EACH : 1;
        for (size_t x = 0; x < side;) {
            size_t xs[AT_ONCE], many = 0;
            Spot s[AT_ONCE * EACH];
            V3 way[AT_ONCE * EACH];
            Soon soon[AT_ONCE * EACH];
            for (; x < side && many < AT_ONCE; x++) {
                row[x] = (Under){0.f, NONE, {{0.f, 0.f}}};
                if (faces[x] == NONE) continue;
                for (size_t k = 0; k < each; k++) {
                    const float ax = (float)x + 0.5f + (k ? TRY[k - 1][0] : 0.f), ay = (float)y + 0.5f + (k ? TRY[k - 1][1] : 0.f);
                    SPOT(s, many * each + k) = bake_spot(w->model, faces[x], side, ax, ay, true, &SPOT(way, many * each + k));
                }
                SPOT(xs, many) = x;
                many++;
            }
            soon_of(w->high, s, way, many * each, soon);
            for (size_t i = 0; i < many; i++) {
                const size_t at = SPOT(xs, i), first = i * each;
                V3 n = {{0.f, 0.f, 0.f}}, frame[3];
                Found hit, h;
                all++;
                if (!high_met(w->high, &SPOT(s, first), SPOT(way, first), &SPOT(soon, first), &hit)) {
                    // What lies within another piece, or has one close over it, nobody sees: nothing is lost there.
                    const V3 flat = unit(face_way(w->model->mesh, faces[at]));
                    lost += !w->high->has_more || !(bake_buried(w->high, SPOT(s, first).p, flat) || bake_slit(w->high, SPOT(s, first).p, flat, w->high->cage));
                    continue;
                }
                if (!w->ways) { row[at] = (Under){hit.t, hit.face, {{0.f, 0.f}}}; continue; }
                for (size_t k = 1; k < EACH; k++) {
                    if (!high_met(w->high, &SPOT(s, first + k), SPOT(way, first + k), &SPOT(soon, first + k), &h)) continue;
                    bake_frame(w->model, faces[at], side, (float)at + 0.5f + TRY[k - 1][0], (float)y + 0.5f + TRY[k - 1][1], frame);
                    n = add(n, into_frame(frame, h.n));
                }
                // Threads finer than a pixel would be whichever of them four rays met by chance, in blotches: where they face all ways more rays are sent, and what comes is their mean.
                const bool fine = w->high->has_more && AT(w->fine, SPOT(s, first).part < w->high->own ? SPOT(s, first).part : w->high->own);
                if (w->high->has_more && (fine || len(n) < 3.7f)) {
                    float met;
                    V3 mean = many_ways(w, at, y, 4, &met);
                    if (len(mean) < met * .85f) mean = many_ways(w, at, y, 6, &met);
                    if (len(mean) < met * .6f) mean = many_ways(w, at, y, 8, &met);
                    if (met > 0.f) n = mean;
                }
                // Never quite flat along the surface: such a place has no light of its own.
                n = unit(v3(n.c[0], n.c[1], mostf(n.c[2], len(n) * 0.05f)));
                row[at] = (Under){hit.t, hit.face, {{n.c[0], n.c[1]}}};
            }
        }
        AT(w->all, y) = all;
        AT(w->lost, y) = lost;
    }
}
Unders bake_under(Mem *mem, const Model *model, High *high, Ids faces, size_t side, bool ways, unsigned threads, float *missed) {
    grow(high, threads);
    Mem own;
    mem_open(&own);
    Undering w = {.model = model, .high = high, .faces = faces, .side = side, .ways = ways};
    SIZED(mem, w.out, side * side);
    SIZED(&own, w.all, side);
    SIZED(&own, w.lost, side);
    if (high->has_more && ways) fine_parts(&w, &own, threads);
    share(side, 4, threads, under_rows, &w);
    size_t all = 0, lost = 0;
    for (size_t y = 0; y < side; y++) { all += w.all.p[y]; lost += w.lost.p[y]; }
    *missed = (float)lost / (float)(all ? all : 1);
    mem_close(&own);
    return w.out;
}

// ---- rays round a place

/// A number of each pixel's own that is spread evenly over any few neighbours.
static inline float scatter(size_t x, size_t y) { return part_of(52.982918f * part_of(0.06711056f * (float)x + 0.00583715f * (float)y)); }

/// Rays a pixel: its eight neighbours sent theirs other ways, and are averaged with it.
enum { OUT = 16, IN = 18, DOWN = 14, SPARSE = 1024 };
/// What the rays round a place are asked for. `metal`: for each field that asks what metal is near, its faces; none for no tree.
typedef struct { uint32_t part, leaf; } Lame;
LIST(Lame, Lames);
typedef struct {
    Fields wanted;
    Bvhs metal;
    float lift, far_out, far_in;
    bool has_whole, has_parts, has_round, edges, thins;
    Wide whole, round;               // `round`: the smooth form it stands for, for hollows
    Curved curved;
    Ids stands;                      // which faces `whole` is of, where not all
    Lames lames;                     // of each face, where it has lames: one slides over the next, and where it lay it leaves no shadow
    Kin parts;
    V3 outs[OUT], ins[IN], downs[DOWN];
} Rays;
static inline bool outer(const Field *f) { return f->is == F_AO || f->is == F_CAVITY || f->is == F_PROUD; }
/// The rays that go out look at the whole of a mesh, those that go in at the part they are in: of a detailed model either is a gigabyte of trees, and
/// no field asks for both, so one is made, asked and gone before the other. RAYS_BOTH is for a small one.
typedef enum { RAYS_OUT = 1, RAYS_IN = 2, RAYS_BOTH = 3 } RaysWhich;
/// `high`: whose mesh it is, NULL for a plain one. `model`: whose it is where there is no finer one, NULL for a mesh that is not painted.
static Rays rays_of(Mem *mem, const Mesh *m, const High *high, const Model *model, Fields wanted, RaysWhich which, unsigned threads) {
    Mem own;
    mem_open(&own);
    size_t faces = faces_of(m);
    const uint32_t *slot = layer_of(m, "mat", OF_U32, BY_FACE), *part = layer_of(m, "part", OF_U32, BY_FACE), *leaf = layer_of(m, "leaf", OF_U32, BY_FACE);
    Rays r = {.wanted = wanted};
    Box3 box = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    mesh_box(m, &box);
    r.lift = len(sub(box.hi, box.lo)) * 3e-5f + 2e-5f;
    SIZED(mem, r.metal, wanted.n);
    for (size_t i = 0; i < wanted.n; i++) {
        const Field *f = &wanted.p[i];
        r.metal.p[i] = (Bvh){0};
        if (f->is < F_AO || f->is > F_BESIDE) continue;
        if (f->is != F_BESIDE) { float *far = outer(f) ? &r.far_out : &r.far_in; *far = mostf(*far, (float)f->a); }
        r.edges |= f->is == F_EDGE;
        r.thins |= f->is == F_THIN;
        if (f->is != F_BESIDE || !f->mats.n || !slot || !(which & RAYS_OUT)) continue;
        Tri3s t = {0};
        for (uint32_t x = 0; x < faces; x++) for (size_t k = 0; k < f->mats.n; k++) if (f->mats.p[k] == slot[x]) { PUSH(&own, t, tri_of(m, x)); break; }
        if (t.n) r.metal.p[i] = bvh_new(mem, t, threads);
    }
    float hollow = 0.f;
    for (size_t i = 0; i < wanted.n; i++) if (wanted.p[i].is == F_CAVITY) hollow = mostf(hollow, (float)wanted.p[i].a);
    if (model && !high && !leaf && hollow > 0.f) r.curved = smoothed_new(mem, model, hollow, threads);
    r.has_round = r.curved.patches.n;
    if (r.far_out > 0.f && which & RAYS_OUT) {
        // What is printed on a thing is as thin as its ink: no dirt gathers under a letter.
        const Layer *ink = mesh_layer(m, "mark:print");
        if (ink && (ink->data.kind != OF_F32 || ink->data.f32.n != m->at.n)) ink = NULL;
        TriPlaces t = lies_of(m, NULL);
        Mem in;
        mem_open(&in);
        if (high && high->any_laid) {
            for (uint32_t f = 0; f < faces; f++) if (!is_laid(high, part ? part[f] : 0)) PUSH(mem, r.stands, f);
            t = lies_of(m, &r.stands);
        }
        Ids flat = {0};
        if (ink) {
            SIZED(&in, flat, faces * 3);
            for (uint32_t f = 0; f < faces; f++) {
                const uint32_t *v = &m->corners.p[f * 3];
                const bool is = ink->data.f32.p[v[0]] > 0.5f && ink->data.f32.p[v[1]] > 0.5f && ink->data.f32.p[v[2]] > 0.5f;
                for (size_t k = 0; k < 3; k++) flat.p[f * 3 + k] = v[is ? 0 : k];
            }
            t.corner = flat.p;
        }
        if (r.has_round) {
            Mem bent_;
            mem_open(&bent_);
            Tri3s all = {0};
            for (uint32_t f = 0; f < faces; f++) {
                const uint32_t patch = r.curved.of.p[f];
                const Tri3 is = tri_place(&t, f);
                const V3 *q = is.p;
                if (patch == NONE || (memcmp(&q[0], &q[1], sizeof *q) == 0 && memcmp(&q[0], &q[2], sizeof *q) == 0)) PUSH(&bent_, all, is);
                else smoothed_put(&bent_, &AT(r.curved.patches, patch), &all);
            }
            r.round = bvh_wide_of(mem, tri_places(all), threads);
            mem_close(&bent_);
        }
        r.whole = bvh_wide_of(mem, t, threads);
        mem_close(&in);
        r.has_whole = true;
    }
    if (leaf && which & RAYS_OUT) for (size_t f = 0; f < faces; f++) if (leaf[f] > 1) {
        SIZED(mem, r.lames, faces);
        for (size_t x = 0; x < faces; x++) r.lames.p[x] = (Lame){part ? part[x] : 0, leaf[x]};
        break;
    }
    if (r.far_in > 0.f && which & RAYS_IN) { r.parts = high ? high_kin(mem, high, threads) : kin_of(mem, m, 0, UINT32_MAX, threads); r.has_parts = true; }
    // Out: spread as light falls. In: two cones close under the surface, that leave by a near edge soon, and a few straight in for how
    // thick it is.
    for (int i = 0; i < OUT; i++) {
        float u = ((float)i + 0.5f) / (float)OUT, a = 2.399963f * (float)i;
        r.outs[i] = v3(cosf(a) * sqrtf(u), sinf(a) * sqrtf(u), sqrtf(1.f - u));
    }
    for (int i = 0; i < IN; i++) {
        float down = i < 8 ? 14.f : i < 14 ? 38.f : 70.f, k = (float)(i < 8 ? i : i < 14 ? i - 8 : i - 14), n = i < 8 ? 8.f : i < 14 ? 6.f : 4.f;
        float a = k * 6.28318530717958647692528676655900577f / n + down, turn = down * (3.14159265358979323846264338327950288f / 180.f), s = sinf(turn), c = cosf(turn);
        r.ins[i] = v3(cosf(a) * c, sinf(a) * c, -s);
    }
    for (int i = 0; i < DOWN; i++) {
        float down = 0.5f + 0.42f * ((float)i + 0.5f) / (float)DOWN, a = 2.399963f * (float)i, c = sqrtf(1.f - down * down);
        r.downs[i] = v3(cosf(a) * c, sinf(a) * c, -down);
    }
    mem_close(&own);
    return r;
}
/// Adds what the rays from a place say to a number for each field. `a`: how far round they are turned. `lies`: where it is on the smooth form, and which way that faces.
static void rays_look(const Rays *r, const Spot *s, const V3 lies[2], float a, Mem *mem, Ids *near, float *got) {
    const Field *w = r->wanted.p;
    size_t many = r->wanted.n;
    V3 side_way = unit(fabsf(s->n.c[2]) < 0.9f ? cross(v3(0.f, 0.f, 1.f), s->n) : cross(v3(1.f, 0.f, 0.f), s->n)), up = cross(s->n, side_way);
    float si = sinf(a), co = cosf(a);
    V3 t = add(mul(side_way, co), mul(up, si)), b = sub(mul(up, co), mul(side_way, si));
#define WAY(d) add(add(mul(t, (d).c[0]), mul(b, (d).c[1])), mul(s->n, (d).c[2]))
    for (size_t i = 0; i < many; i++) {
        if (!r->metal.p[i].tris.n) continue;
        Near n;
        float far = (float)w[i].a;
        if (bvh_nearest(&r->metal.p[i], s->p, far, &n)) got[i] += mostf(1.f - n.d / far, 0.f);
    }
    if (r->has_whole) {
        V3 from = add(s->p, mul(s->n, r->lift)), ways[OUT];
        float ts[OUT];
        for (int i = 0; i < OUT; i++) ways[i] = WAY(r->outs[i]);
        bool lamed = r->lames.n && s->leaf > 0 && s->leaf != NONE;
        // Against the little that lies near, else down the tree: the same answers.
        if (lamed || !wide_fan(mem, &r->whole, from, s->n, ways, OUT, r->far_out, 48, near, ts)) {
            Hit h[FAN];
            wide_bunch(&r->whole, from, ways, OUT, r->far_out, lamed ? BUNCH_WHICH : BUNCH_FAR, h);
            for (int i = 0; i < OUT; i++) {
                ts[i] = h[i].t;
                if (lamed && ts[i] < FLT_MAX) { Lame l = AT(r->lames, r->stands.n ? AT(r->stands, h[i].tri) : h[i].tri); if (l.part == s->part && l.leaf != 0 && l.leaf != s->leaf) ts[i] = FLT_MAX; }
            }
        }
        for (size_t i = 0; i < many; i++) {
            if (w[i].is != F_AO && (w[i].is != F_CAVITY || (r->has_round && lies))) continue;
            float far = (float)w[i].a, sum = got[i];
            for (int k = 0; k < OUT; k++) sum += mostf(1.f - ts[k] / far, 0.f) / (float)OUT;
            got[i] = sum;
        }
        if (r->has_round && lies) {
            from = lies[0];
            const V3 n = lies[1];
            side_way = unit(fabsf(n.c[2]) < 0.9f ? cross(v3(0.f, 0.f, 1.f), n) : cross(v3(1.f, 0.f, 0.f), n));
            up = cross(n, side_way);
            const V3 tn = add(mul(side_way, co), mul(up, si)), bn = sub(mul(up, co), mul(side_way, si));
            for (int i = 0; i < OUT; i++) ways[i] = add(add(mul(tn, r->outs[i].c[0]), mul(bn, r->outs[i].c[1])), mul(n, r->outs[i].c[2]));
            if (!wide_fan(mem, &r->round, from, n, ways, OUT, r->far_out, 48, near, ts)) {
                Hit h[FAN];
                wide_bunch(&r->round, from, ways, OUT, r->far_out, BUNCH_FAR, h);
                for (int i = 0; i < OUT; i++) ts[i] = h[i].t;
            }
            for (size_t i = 0; i < many; i++) if (w[i].is == F_CAVITY) for (int k = 0; k < OUT; k++) got[i] += mostf(1.f - ts[k] / (float)w[i].a, 0.f) / (float)OUT;
        }
        for (size_t i = 0; i < many; i++) {
            if (w[i].is != F_PROUD) continue;
            float far = (float)w[i].a;
            int gone = 0;
            from = add(s->p, mul(s->n, far * 0.25f + r->lift));
            V3 down[DOWN];
            Hit h[FAN];
            for (int k = 0; k < DOWN; k++) down[k] = WAY(r->downs[k]);
            wide_bunch(&r->whole, from, down, DOWN, far * 1.6f, BUNCH_ANY, h);
            for (int k = 0; k < DOWN; k++) gone += !(h[k].t < FLT_MAX);
            got[i] += (float)gone / (float)DOWN;
        }
    }
    const Tree *tree = r->has_parts ? kin_get(&r->parts, s) : NULL;
    if (tree) {
        V3 from = sub(s->p, mul(s->n, r->lift)), ways[IN];
        Hit in[IN + FAN];
        const int first = r->edges ? 0 : 8, last = r->thins ? IN : r->edges ? 14 : 8;
        for (int i = first; i < last; i++) ways[i] = WAY(r->ins[i]);
        for (int i = first; i < last; i += FAN) wide_bunch(&tree->wide, from, &SPOT(ways, i), (size_t)(last - i < FAN ? last - i : FAN), r->far_in, BUNCH_WHICH, &SPOT(in, i));
        for (int i = first; i < last; i++) {
            const Hit h = SPOT(in, i);
            if (!(h.t < FLT_MAX)) continue;
            // The far side of a thin sheet is no edge; what turns away from here is.
            float turned_ = withinf((dot(AT(tree->way, h.tri), s->n) + 0.985f) / 0.12f, 0.f, 1.f);
            // Met from its front it is another piece that goes in here, a post in a board, and its wall is no edge of this one: on through it, to where the ray comes out of something.
            float out_ = h.t;
            if (i < 14 && r->edges && turned_ > 0.f && dot(AT(tree->way, h.tri), SPOT(ways, i)) < 0.f) {
                Hit q = h;
                for (int n = 0; n < 6 && q.t < FLT_MAX && dot(AT(tree->way, q.tri), SPOT(ways, i)) < 0.f; n++) {
                    const float on = out_ + r->lift;
                    if (on >= r->far_in) { q.t = FLT_MAX; break; }
                    if (!wide_ray(&tree->wide, add(from, mul(SPOT(ways, i), on)), SPOT(ways, i), r->far_in - on, &q)) q.t = FLT_MAX;
                    if (q.t < FLT_MAX) out_ = on + q.t;
                }
                turned_ = q.t < FLT_MAX && dot(AT(tree->way, q.tri), SPOT(ways, i)) >= 0.f ? withinf((dot(AT(tree->way, q.tri), s->n) + 0.985f) / 0.12f, 0.f, 1.f) : 0.f;
            }
            for (size_t k = 0; k < many; k++) {
                if (w[k].is == F_EDGE && i < 14) got[k] += mostf(1.f - out_ / (float)w[k].a, 0.f) * turned_ / 14.f;
                else if (w[k].is == F_THIN && i >= 8) got[k] += mostf(1.f - h.t / (float)w[k].a, 0.f) / 10.f;
            }
        }
    }
#undef WAY
}
/// What a field says of what its rays met, averaged over a few neighbours.
static float rays_told(FieldIs is, float got) {
    switch (is) {
        case F_AO: return 1.f - got;
        case F_EDGE: return leastf(got * 2.2f, 1.f);         // a square edge's rays are half of them soon out, a corner's more
        case F_CAVITY: return leastf(got * 2.4f, 1.f);
        // All meet a flat side, nearly all the walls and floor of a slot; on the round of a square corner a third miss, beside it half.
        case F_PROUD: return withinf((got - 0.12f) / 0.34f, 0.f, 1.f);
        default: return leastf(got, 1.f);
    }
}

/// Where on a detailed model a pixel looks from: found once, by its trees, and asked again when they are gone.
typedef struct { V3 p, n; uint32_t part, leaf; } Stand;
LIST(Stand, Stands);
/// `begins`: the first time over the pixels, which finds what is left out and where the others stand. `rays` NULL: no more than that.
typedef struct { const Model *model; const High *high; const Rays *rays; Ids faces; size_t side, n; Floats found; Probes *out; Flags left_out; bool begins; Stands at; Fields wanted; } Probing;
static inline uint32_t piece_at(const Probing *w, size_t x, size_t y) { uint32_t f = w->faces.p[y * w->side + x]; return f == NONE ? NONE : w->model->layout->piece.p[f]; }
/// On a large picture the averaging has rays enough from every other pixel, as on a chess board: each has four beside it that were worked
/// out. One that is alone in its piece is worked out whichever it is.
static bool left_out(const Probing *w, size_t x, size_t y) {
    size_t side = w->side;
    if (side < SPARSE || (x + y) % 2 != 1) return false;
    uint32_t own = piece_at(w, x, y);
    return (x > 0 && piece_at(w, x - 1, y) == own) || (y > 0 && piece_at(w, x, y - 1) == own) || (x + 1 < side && piece_at(w, x + 1, y) == own) || (y + 1 < side && piece_at(w, x, y + 1) == own);
}
static void probe_rows(void *of, size_t from, size_t to) {
    Probing *w = of;
    size_t side = w->side, n = w->n;
    Mem own;
    mem_open(&own);
    Ids near = {0};
    for (size_t y = from; y < to; y++) {
        const uint32_t *faces = SPAN(w->faces, y * side, side);
        float *row = SPAN(w->found, y * side * n, side * n);
        uint8_t *out = SPAN(w->left_out, y * side, side);
        if (w->begins) memset(row, 0, side * n * sizeof *row);
        for (size_t x = 0; x < side; x++) {
            if (w->begins) out[x] = faces[x] != NONE && left_out(w, x, y);
            if (faces[x] == NONE || out[x]) continue;
            Stand *at = w->high ? &AT(w->at, y * side + x) : NULL;
            const float turn = scatter(x, y) * 6.28318530717958647692528676655900577f;
            if (!w->begins && at) {
                const Spot s = {.p = at->p, .n = at->n, .part = at->part, .leaf = at->leaf};
                const V3 stands[2] = {add(s.p, mul(s.n, w->rays->lift)), s.n};
                rays_look(w->rays, &s, stands, turn, &own, &near, &row[x * n]);
                continue;
            }
            float dx = 0.f, dy = 0.f;
            // Where in itself a pixel reads the detailed model: any three by three together read nine even places. All in their middles would
            // beat with wire or mail as fine as the pixels, in dark bands across it.
            if (w->high) { size_t k = x % 3 + 3 * (y % 3); dx = (float)(k * 4 % 9) / 9.f - 4.f / 9.f; dy = (float)k / 9.f - 4.f / 9.f; }
            V3 way;
            Spot s = bake_spot(w->model, faces[x], side, (float)x + 0.5f + dx, (float)y + 0.5f + dy, true, &way);
            Found h;
            if (w->high && high_hit(w->high, &s, way, &h)) s = bake_moved(w->high, s, way, &(Under){h.t, h.face, {{0.f, 0.f}}});
            if (at) *at = (Stand){s.p, s.n, s.part, s.leaf};
            if (!w->rays) continue;                              // of a detailed model nothing asks for what is in it
            V3 lies[2] = {add(s.p, mul(s.n, w->rays->lift)), s.n};
            const uint32_t patch = w->rays->has_round ? AT(w->rays->curved.of, faces[x]) : NONE;
            if (patch != NONE) {
                const Mesh *m = w->model->mesh;
                const uint32_t *v = SPAN(m->corners, (size_t)faces[x] * 3, 3);
                const Patch *q = &AT(w->rays->curved.patches, patch);
                const V3 on = smoothed_at(q, (V3[3]){m->at.p[v[0]], m->at.p[v[1]], m->at.p[v[2]]}, s.p, &lies[1]);
                lies[0] = add(on, mul(lies[1], w->rays->lift + q->bow));
            }
            rays_look(w->rays, &s, lies, turn, &own, &near, &row[x * n]);
        }
    }
    mem_close(&own);
}
/// Neighbours of the same piece, which sent their rays other ways, are averaged.
static void smooth_rows(void *of, size_t from, size_t to) {
    Probing *w = of;
    size_t side = w->side, n = w->n;
    const uint32_t *piece = w->model->layout->piece.p;
    Mem own_;
    mem_open(&own_);
    Floats sums = {0};
    SIZED(&own_, sums, n);
    float *sum = sums.p;
    for (size_t y = from; y < to; y++) {
        for (size_t x = 0; x < side; x++) {
            uint32_t face = w->faces.p[y * side + x], own = face == NONE ? NONE : piece[face];
            float all = 0.f;
            for (size_t k = 0; k < n; k++) sum[k] = 0.f;
            for (size_t j = y ? y - 1 : 0; j <= y + 1 && j < side; j++) for (size_t i = x ? x - 1 : 0; i <= x + 1 && i < side; i++) {
                uint32_t g = w->faces.p[j * side + i];
                // An empty pixel takes from any beside it, for what is read between two.
                if (g == NONE || w->left_out.p[j * side + i] || (face != NONE && piece[g] != own)) continue;
                const float *f = &w->found.p[(j * side + i) * n];
                for (size_t k = 0; k < n; k++) sum[k] += f[k];
                all += 1.f;
            }
            for (size_t k = 0; k < n; k++) w->out->p[k].small.v.p[y * side + x] = rays_told(w->wanted.p[k].is, all > 0.f ? sum[k] / all : 0.f);
        }
    }
    mem_close(&own_);
}
static Probes probed(Mem *mem, const Model *model, High *high, Fields wanted, size_t side, bool last, unsigned threads) {
    Probes out = {0};
    if (!wanted.n) return out;
    if (high) grow(high, threads);
    Mem own;
    mem_open(&own);
    size_t twice;
    Ids faces = bake_raster(&own, model->layout, side, 1, threads, &twice);
    for (size_t k = 0; k < wanted.n; k++) {
        Probe p = {.f = wanted.p[k], .small = {.side = side}};
        SIZED(mem, p.small.v, side * side);
        PUSH(mem, out, p);
    }
    Probing w = {.model = model, .high = high, .begins = true, .wanted = wanted, .faces = faces, .side = side, .n = wanted.n, .out = &out};
    SIZED(&own, w.found, side * side * wanted.n);
    SIZED(&own, w.left_out, side * side);
    Mem trees;
    mem_open(&trees);
    Rays rays = rays_of(&trees, high ? high->mesh : model->mesh, high, model, wanted, high ? RAYS_IN : RAYS_BOTH, threads);
    if (high) SIZED(&own, w.at, side * side);
    w.rays = high && !rays.has_parts ? NULL : &rays;
    share(side, 4, threads, probe_rows, &w);
    mem_close(&trees);
    if (high) {
        if (last) bake_high_bare(high);
        mem_open(&trees);
        rays = rays_of(&trees, high->round ? high->round : high->mesh, high, model, wanted, RAYS_OUT, threads);
        w.rays = &rays;
        w.begins = false;
        share(side, 4, threads, probe_rows, &w);
        mem_close(&trees);
    }
    share(side, 16, threads, smooth_rows, &w);
    mem_close(&own);
    return out;
}

Probes bake_probes(Mem *mem, const Model *model, High *high, Fields wanted, size_t side, unsigned threads) { return probed(mem, model, high, wanted, side, false, threads); }
Probes bake_probes_last(Mem *mem, const Model *model, High *high, Fields wanted, size_t side, unsigned threads) { return probed(mem, model, high, wanted, side, true, threads); }

// ---- the same for places of a mesh that has no picture yet
typedef struct { const Rays *rays; V3s p, n; Floats *got; } Asking;
static void ask_some(void *of, size_t from, size_t to) {
    const Asking *w = of;
    size_t n = w->rays->wanted.n;
    Mem own;
    mem_open(&own);
    Ids near = {0};
    for (size_t v = from; v < to; v++) {
        Spot s = {.p = w->p.p[v], .n = AT(w->n, v)};
        rays_look(w->rays, &s, NULL, noise_unit(noise_hash((int32_t)v, 5, 1, 9)) * 6.28318530717958647692528676655900577f, &own, &near, SPAN(*w->got, v * n, n));
    }
    mem_close(&own);
}
Floats bake_asked(Mem *m, const Mesh *mesh, Fields wanted, V3s p, V3s n, unsigned threads) {
    Mem own;
    mem_open(&own);
    Rays r = rays_of(&own, mesh, NULL, NULL, wanted, RAYS_BOTH, threads);
    Floats got = {0};
    SIZED(m, got, p.n * wanted.n);
    FILL(got, 0.f);
    Asking w = {&r, p, n, &got};
    share(p.n, 256, threads, ask_some, &w);
    mem_close(&own);
    return got;
}
float bake_told(FieldIs is, float got) { return rays_told(is, got); }
