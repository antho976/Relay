// The inner side of cloth with a thickness, and of plates, shoes and gloves: src/rig/lining.rs in C.
#include "dress/in.h"
#include "dress/moves.h"

#define FAR_OUT 0.008f                                       // how far out a lining comes at most, metres
#define BELOW 0.0004f                                        // so far below a plate's outer side its inner one is laid where it came through that
#define THROUGH 0.006f                                       // and so far out it is looked for

static const Ids *layer_of(const Mesh *m, const char *name) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
static uint32_t largest(const Ids *l) { uint32_t o = 0; for (size_t i = 0; i < l->n; i++) if (l->p[i] > o) o = l->p[i]; return o; }
static V3 way_of(const Tri3 *t) { return unit(side_out(t)); }

bool lining_all(const Figure *f, const char *mat) {
    const Ids *worn = layer_of(&f->mesh, "worn"), *mats = layer_of(&f->mesh, "mat");
    if (!worn || !mats) return false;
    size_t k = 0;
    while (k < f->mats.n && strcmp(f->mats.p[k], mat)) k++;
    if (k == f->mats.n) return false;
    bool any = false;
    // Each garment of it must have an inner side.
    size_t n = worn->n < mats->n ? worn->n : mats->n;
    for (uint32_t g = 0, most_ = largest(worn) / 2; g <= most_; g++) {
        bool is = false, in = false;
        for (size_t t = 0; t < n; t++) if (worn->p[t] > 0 && worn->p[t] / 2 == g && mats->p[t] == k) { is = true; in = in || worn->p[t] % 2 == 1; }
        if (is && !in) return false;
        any = any || is;
    }
    return any;
}

typedef struct { const Ids *worn; Tris tris; V3s at; const Bvh *tree; uint32_t g; Flags out; } Outing;
static void out_some(void *of, size_t from, size_t to) {
    Outing *w = of;
    for (size_t t = from; t < to; t++) {
        if (AT(*w->worn, t) != w->g * 2 + 1) continue;
        Tri3 p = tri_at(w->at, AT(w->tris, t));
        V3 n = way_of(&p), mid = mul(add(add(p.p[0], p.p[1]), p.p[2]), 1.f / 3.f);
        if (len(n) < 0.5f) continue;
        // Its own outer side in front of a face that looks inward: it is on the wrong side of that.
        for (int k = 0; k < 4; k++) {
            Hit h;
            if (!bvh_ray(w->tree, k ? add(mul(mid, 0.1f), mul(p.p[k - 1], 0.9f)) : mid, n, FAR_OUT, &h)) continue;
            Tri3 is = AT(w->tree->tris, h.tri);
            if (dot(way_of(&is), n) < 0.f) { AT(w->out, t) = 1; break; }
        }
    }
}
Ids lining_out(Mem *m, const Figure *f, V3s at, unsigned threads) {
    Ids o = {0};
    const Ids *worn = layer_of(&f->mesh, "worn");
    bool any = false;
    for (size_t i = 0; worn && i < worn->n; i++) any = any || worn->p[i] % 2 == 1;
    if (!any) return o;
    Outing w = {.worn = worn, .tris = dress_tris(m, &f->mesh), .at = at};
    ZEROES(m, w.out, w.tris.n);
    uint32_t most_ = largest(worn) / 2;
    for (w.g = 1; w.g <= most_; w.g++) {
        Tri3s own = {0};
        for (size_t t = 0; t < w.tris.n; t++) if (AT(*worn, t) == w.g * 2) PUSH(m, own, tri_at(at, w.tris.p[t]));
        if (!own.n) continue;
        Bvh tree = bvh_new(m, own, threads);
        w.tree = &tree;
        share(w.tris.n, 1024, threads, out_some, &w);
    }
    for (size_t t = 0; t < w.out.n; t++) if (w.out.p[t]) PUSH(m, o, (uint32_t)t);
    return o;
}
Mesh lining_posed(Mem *m, const Figure *f, Pose pose, Floats amounts, unsigned threads) {
    Mesh o = rig_posed_mesh(m, f, pose, amounts, threads);
    Ids gone = lining_out(m, f, o.at, threads);
    if (gone.n) o.corners = SAME_OF(m, o.corners);
    for (size_t i = 0; i < gone.n; i++) { size_t t = (size_t)gone.p[i] * 3; AT(o.corners, t + 1) = AT(o.corners, t + 2) = AT(o.corners, t); }
    return o;
}

/// The same number for all that lies in one place (and has the same `with`), in the order they are met. `head`, `next`: the table.
typedef struct { Ids head, next; V3s at; Ids with; } SpotBook;
static uint32_t bits_of(float x) { uint32_t b; x += 0.f; memcpy(&b, &x, 4); return b; }
static SpotBook spots_of(Mem *m, size_t about) { SpotBook b = {0}; size_t n = 16; while (n < about * 2) n *= 2; SIZED(m, b.head, n); FILL(b.head, NO_POINT); return b; }
static uint32_t spot_at(Mem *m, SpotBook *b, V3 p, uint32_t with) {
    uint32_t k[3] = {bits_of(p.c[0]), bits_of(p.c[1]), bits_of(p.c[2])};
    uint64_t h = with * 0x9E3779B97F4A7C15u;
    for (int i = 0; i < 3; i++) h = (h ^ k[i]) * 0xC2B2AE3D27D4EB4Fu, h ^= h >> 29;
    uint32_t *at = &AT(b->head, (size_t)h & (b->head.n - 1));
    for (uint32_t i = *at; i != NO_POINT; i = AT(b->next, i)) { V3 q = AT(b->at, i); if (AT(b->with, i) == with && bits_of(q.c[0]) == k[0] && bits_of(q.c[1]) == k[1] && bits_of(q.c[2]) == k[2]) return i; }
    PUSH(m, b->next, *at);
    PUSH(m, b->at, p);
    PUSH(m, b->with, with);
    return *at = (uint32_t)b->at.n - 1;
}

/// Which side of something stiff each face is: 1 its outer one, 2 its inner one, 0 of nothing such.
static Flags sides_of(Mem *m, const Mesh *mesh, const uint32_t shod[2]) {
    const Ids *plate = layer_of(mesh, "plate"), *worn = layer_of(mesh, "worn"), *part = layer_of(mesh, "part");
    Flags o = {0};
    SIZED(m, o, faces_of(mesh));
    for (size_t t = 0; t < o.n; t++) {
        uint32_t p = plate ? AT(*plate, t) : 0, w = worn ? AT(*worn, t) : 0;
        if (p) o.p[t] = p == UINT32_MAX ? 2 : 1;
        else o.p[t] = w && part && AT(*part, t) >= shod[0] && AT(*part, t) < shod[1] ? (uint8_t)(1 + w % 2) : 0;
    }
    return o;
}
typedef struct { uint32_t face; float far; } Out;
LIST(Out, Outs);
typedef struct { V3s at; Tris tris; Ids faces, piece; Flags side; Ids tree; const Bvh *trees; float k; bool fine; Floats far; } Coming;
static size_t every_of(const Coming *w, const Tri3 *q) {
    if (!w->fine) return 1;
    float l = 0.f;
    for (int i = 0; i < 3; i++) l = mostf(l, len(sub(q->p[i], q->p[(i + 1) % 3])));
    return place((double)withinf(ceilf(l / (0.008f * w->k)), 2.f, 12.f));
}
static void through_some(void *of, size_t from, size_t to) {
    Coming *w = of;
    for (size_t i = from; i < to; i++) {
        uint32_t t = AT(w->faces, i), tree = AT(w->tree, AT(w->piece, i));
        AT(w->far, i) = 0.f;
        if (AT(w->side, t) != 2 || tree == NO_POINT) continue;
        Tri3 q = tri_at(w->at, AT(w->tris, t));
        V3 n = way_of(&q);
        if (len(n) < 0.5f) continue;
        size_t e = every_of(w, &q);
        for (size_t x = 0; x < e; x++) for (size_t y = 0; y < e - x; y++) {
            float a = ((float)x + 1.f / 3.f) / (float)e, b = ((float)y + 1.f / 3.f) / (float)e;
            Hit h;
            if (!bvh_ray(&w->trees[tree], add(mul(q.p[0], 1.f - a - b), add(mul(q.p[1], a), mul(q.p[2], b))), n, THROUGH * w->k, &h)) continue;
            Tri3 is = AT(w->trees[tree].tris, h.tri);
            if (dot(way_of(&is), n) < -0.5f) w->far.p[i] = mostf(w->far.p[i], h.t);
        }
    }
}
static uint32_t root_of(Ids up, uint32_t a) { while (AT(up, a) != a) { up.p[a] = AT(up, up.p[a]); a = up.p[a]; } return a; }
LIST(Bvh, Trees);
LIST(Tri3s, Outers);
/// The inner side of what is stiff: where each face comes out through the outer side of its own piece, and how far. `fine`: at several places of each.
static Outs through(Mem *m, const Mesh *mesh, V3s at, Flags side, float k, bool fine, unsigned threads) {
    Outs o = {0};
    const Ids *part = layer_of(mesh, "part");
    if (!part) return o;
    Coming w = {.at = at, .tris = dress_tris(m, mesh), .side = side, .k = k, .fine = fine};
    for (size_t t = 0; t < w.tris.n; t++) if (AT(side, t)) PUSH(m, w.faces, (uint32_t)t);
    // What hangs together by its places: each lame is a piece, and lies over the next one as it may.
    SpotBook book = spots_of(m, w.faces.n);
    Ids up = {0};
    SIZED(m, w.piece, w.faces.n);
    for (size_t i = 0; i < w.faces.n; i++) {
        uint32_t t = w.faces.p[i], id[3];
        for (int c = 0; c < 3; c++) { id[c] = spot_at(m, &book, AT(at, w.tris.p[t].v[c]), AT(*part, t)); if (id[c] == up.n) PUSH(m, up, id[c]); }
        for (int c = 1; c < 3; c++) { uint32_t a = root_of(up, id[0]), x = root_of(up, id[c]); AT(up, high_of(a, x)) = low_of(a, x); }
        w.piece.p[i] = id[0];
    }
    SIZED(m, w.tree, up.n);
    FILL(w.tree, NO_POINT);
    Outers outer = {0};
    for (size_t i = 0; i < w.faces.n; i++) {
        uint32_t p = w.piece.p[i] = root_of(up, w.piece.p[i]);
        if (AT(side, w.faces.p[i]) != 1) continue;
        if (AT(w.tree, p) == NO_POINT) { w.tree.p[p] = (uint32_t)outer.n; PUSH(m, outer, (Tri3s){0}); }
        PUSH(m, AT(outer, w.tree.p[p]), tri_at(at, w.tris.p[w.faces.p[i]]));
    }
    Trees trees = {0};
    for (size_t i = 0; i < outer.n; i++) PUSH(m, trees, bvh_new(m, outer.p[i], threads));
    w.trees = trees.p;
    SIZED(m, w.far, w.faces.n);
    share(w.faces.n, 256, threads, through_some, &w);
    for (size_t i = 0; i < w.faces.n; i++) if (w.far.p[i] > 0.f) PUSH(m, o, (Out){w.faces.p[i], w.far.p[i]});
    return o;
}

/// The way out of the inner side at each of its places, with where its points are `p`; 0 0 0 beside `has` 0: it is of none.
typedef struct { V3s at, way; } PosedInner;
LIST(PosedInner, PosedInners);
typedef struct { Tris inner; Ids spot; Flags still, has, deep_is; Floats deep; size_t many; } Deepening;
static V3s ways_of(Mem *m, const Deepening *w, V3s p) {
    V3s o = {0};
    ZEROES(m, o, w->many);
    for (size_t t = 0; t < w->inner.n; t++) {
        Tri3 q = tri_at(p, w->inner.p[t]);
        V3 n = side_out(&q);
        for (int c = 0; c < 3; c++) { V3 *to = &AT(o, AT(w->spot, w->inner.p[t].v[c])); *to = add(*to, n); }
    }
    for (size_t i = 0; i < o.n; i++) o.p[i] = unit(o.p[i]);
    return o;
}
static V3s moved_by(Mem *m, const Deepening *w, V3s p, V3s way) {
    V3s o = SAME_OF(m, p);
    for (size_t v = 0; v < o.n; v++) { uint32_t s = AT(w->spot, v); if (!AT(w->still, v) && AT(w->deep_is, s) && AT(w->has, s)) o.p[v] = add(o.p[v], mul(AT(way, s), AT(w->deep, s))); }
    return o;
}

typedef struct { bool is; float far; V3 n; } Goes;
LIST(Goes, GoesList);
void lining_under(Mem *m, Mesh *mesh, const Mesh *whole_, Ids was, const uint32_t shod[2], const V3s *poses, size_t many, float k, unsigned threads) {
    Flags side = sides_of(m, mesh, shod);
    if (!side.n || !memchr(side.p, 2, side.n)) return;
    Tris tris = dress_tris(m, mesh), old = dress_tris(m, whole_);
    size_t n = mesh->at.n;
    Flags curled = {0}, fixed = {0};
    ZEROES(m, curled, whole_->at.n);
    Outs out = through(m, whole_, whole_->at, sides_of(m, whole_, shod), k, false, threads);
    for (size_t i = 0; i < out.n; i++) for (int c = 0; c < 3; c++) AT(curled, AT(old, out.p[i].face).v[c]) = 1;
    Deepening w = {0};
    SpotBook book = spots_of(m, n);
    SIZED(m, w.spot, n);
    for (size_t v = 0; v < n; v++) w.spot.p[v] = spot_at(m, &book, mesh->at.p[v], 0);
    ZEROES(m, fixed, book.at.n);
    for (size_t t = 0; t < tris.n; t++) if (AT(side, t) != 2) for (int c = 0; c < 3; c++) AT(fixed, AT(w.spot, tris.p[t].v[c])) = 1;
    SIZED(m, w.still, n);
    for (size_t v = 0; v < n; v++) w.still.p[v] = AT(curled, AT(was, v)) || AT(fixed, w.spot.p[v]);
    GoesList goes = {0};
    for (int r = 0; r < 8; r++) {
        out = through(m, mesh, mesh->at, side, k, true, threads);
        // Points of one place go as one, by what the worst of its faces asks.
        book = spots_of(m, n);
        for (size_t v = 0; v < n; v++) w.spot.p[v] = spot_at(m, &book, mesh->at.p[v], 0);
        ZEROES(m, goes, book.at.n);
        bool any = false;
        for (size_t i = 0; i < out.n; i++) {
            Tri t = tris.p[out.p[i].face];
            Tri3 q = tri_at(mesh->at, t);
            V3 way = way_of(&q);
            for (int c = 0; c < 3; c++) if (!AT(w.still, t.v[c])) {
                Goes *g = &AT(goes, AT(w.spot, t.v[c]));
                *g = (Goes){true, mostf(g->far, out.p[i].far + BELOW * k), add(g->n, way)};
                any = true;
            }
        }
        if (!any) break;
        V3s at = SAME_OF(m, mesh->at);
        for (size_t v = 0; v < n; v++) { const Goes *g = &goes.p[w.spot.p[v]]; if (!w.still.p[v] && g->is) at.p[v] = add(at.p[v], mul(unit(g->n), g->far)); }
        mesh->at = at;
    }
    // A plate is stiff: what bends is a shoe or a glove. As deep as each place of its inner side has to be in the worst of those poses.
    const Ids *part = layer_of(mesh, "part");
    Flags soft = {0};
    SIZED(m, soft, part ? (part->n < side.n ? part->n : side.n) : 0);
    for (size_t t = 0; t < soft.n; t++) soft.p[t] = part->p[t] >= shod[0] && part->p[t] < shod[1] ? side.p[t] : 0;
    if (!many || !soft.n || !memchr(soft.p, 2, soft.n)) return;
    V3s at = mesh->at;
    book = spots_of(m, n);
    for (size_t v = 0; v < n; v++) w.spot.p[v] = spot_at(m, &book, at.p[v], 0);
    w.many = book.at.n;
    ZEROES(m, w.has, w.many);
    ZEROES(m, w.deep, w.many);
    ZEROES(m, w.deep_is, w.many);
    for (size_t t = 0; t < soft.n; t++) if (soft.p[t] == 2) { PUSH(m, w.inner, tris.p[t]); for (int c = 0; c < 3; c++) AT(w.has, AT(w.spot, tris.p[t].v[c])) = 1; }
    PosedInners posed = {0};
    for (size_t p = 0; p < many; p++) {
        PosedInner x = {0};
        SIZED(m, x.at, was.n);
        for (size_t i = 0; i < was.n; i++) x.at.p[i] = AT(poses[p], was.p[i]);
        x.way = ways_of(m, &w, x.at);
        PUSH(m, posed, x);
    }
    bool deep = false;
    for (int r = 0; r < 4; r++) {
        Floats more = {0};
        ZEROES(m, more, w.many);
        bool any = false;
        for (size_t p = 0; p < posed.n; p++) {
            out = through(m, mesh, moved_by(m, &w, posed.p[p].at, posed.p[p].way), soft, k, true, threads);
            for (size_t i = 0; i < out.n; i++) for (int c = 0; c < 3; c++) {
                uint32_t v = tris.p[out.p[i].face].v[c];
                if (AT(w.still, v)) continue;
                float *x = &AT(more, w.spot.p[v]);
                *x = mostf(*x, out.p[i].far + BELOW * k);
                any = true;
            }
        }
        if (!any) break;
        deep = true;
        for (size_t i = 0; i < w.many; i++) if (more.p[i] > 0.f) { w.deep.p[i] = leastf(w.deep.p[i] + more.p[i], THROUGH * k); w.deep_is.p[i] = 1; }
    }
    if (deep) mesh->at = moved_by(m, &w, at, ways_of(m, &w, at));
}
