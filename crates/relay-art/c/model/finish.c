// `done()`: a mesh made ready for a game. Welded at 1e-6, sharp edges over `sharp` degrees, weighted normals (by a face's area, larger
// ones counting more, sharp edges kept), how shut in each point is by 14 rays, one linear colour a corner (R wear, G dirt, B the
// part's number, A what wind moves), and its collision. src/finish.rs in C.
#include <float.h>
#include "model/finish.h"
#include "solid/hull.h"

/// Weighted normals at weight 60: within a fan, faces by their area, each area that differs counting this much less than the one before.
static const float STRENGTH = 60.f / 50.f;
/// Point layers a maker may have its own red, green or blue in: they go where wear, dirt and the part's number would.
static const char *const OWN[3] = {"mark:own_r", "mark:own_g", "mark:own_b"};
static const char GRIME[] = "mark:grime";
// 1 at points that lie behind what their faces are seen between, as a wall's mortar has them behind its stones: they say little of what is seen.
static const char HELD[] = "mark:held";

static uint32_t root(Ids *p, uint32_t x) { while (AT(*p, x) != x) { uint32_t up = AT(*p, AT(*p, x)); AT(*p, x) = up; x = up; } return x; }
static void join(Ids *p, uint32_t a, uint32_t b) { a = root(p, a); b = root(p, b); if (a != b) AT(*p, a > b ? a : b) = a < b ? a : b; }
static uint32_t next_in(const Mesh *m, uint32_t c, uint32_t f) { return c + 1 == AT(m->from, f + 1) ? AT(m->from, f) : c + 1; }
typedef struct { const Mesh *m; V3s n; } Ways;
static void ways(void *of, size_t from, size_t to) { Ways *w = of; for (size_t f = from; f < to; f++) AT(w->n, f) = face_way(w->m, f); }

typedef struct { U64s by_fan; Floats large; const V3s *face_n; V3s out; } Fans;
/// The fans that begin in `from` .. `to`: the largest of a fan's faces first, and what is smaller than the one before it counts for less.
static void fans(void *of, size_t from, size_t to) {
    const Fans *w = of;
    const U64s by_fan = w->by_fan;
    Mem own;
    mem_open(&own);
    Keyeds order = {0}, spare = {0};
    for (size_t i = from, j; i < to; i = j) {
        const uint64_t r = AT(by_fan, i) >> 32;
        j = i;
        // One that began before is another's.
        if (i == from && i && AT(by_fan, i - 1) >> 32 == r) { while (j < to && AT(by_fan, j) >> 32 == r) j++; continue; }
        order.n = 0;
        for (; j < by_fan.n && AT(by_fan, j) >> 32 == r; j++) { uint32_t f = (uint32_t)AT(by_fan, j); PUSH(&own, order, (Keyed){~risingf(AT(w->large, f)), f}); }
        sort_keyed(&own, &order, &spare, 1);
        V3 sum = v3(0.f, 0.f, 0.f);
        float weight = 1.f, prev = NAN;
        for (size_t k = 0; k < order.n; k++) {
            uint32_t f = AT(order, k).v;
            float a = AT(w->large, f);
            if (!isnan(prev) && fabsf(a - prev) > prev * 1e-4f) weight /= STRENGTH;
            prev = a;
            sum = add(sum, mul(unit(AT(*w->face_n, f)), a * weight));
        }
        AT(w->out, r) = unit(sum);
    }
    mem_close(&own);
}
/// A normal for every corner. What it takes to find them is some 90 bytes a corner, and goes with it: the rays that come after want room too.
static V3s corner_ways(Mem *to, const Mesh *m, double sharp, const V3s *face_n, unsigned threads) {
    Mem own_, *mem = &own_;
    mem_open(mem);
    EdgeMap e = edges_of(mem, m, threads);
    size_t faces = faces_of(m), corners = m->corners.n;
    float least_ = cosf((float)turned_deg64(sharp));
    // Soft: thinned from a sculpted body, smooth all over; of two kinds, as a sheet's sides (1) and its rim (2), there is an edge
    // between them still. Hard: a crystal's sides, each flat however little it turns from the next.
    const Floats *soft = f32s(m, "soft");
#define SOFT(f) (soft && (f) < soft->n && AT(*soft, f) > 0.5f)
#define HARD(f) (soft && (f) < soft->n && AT(*soft, f) < -0.5f)
    // Corners joined across smooth edges share one normal; faces in one plane are one face to it, however a cut left them split.
    const Floats *keen = f32s(m, "keen");                    // a part's own `sharp`, where it says one
    Ids fan = {0}, facet = {0};
    SIZED(mem, fan, corners);
    SIZED(mem, facet, faces);
    for (uint32_t c = 0; c < corners; c++) AT(fan, c) = c;
    for (uint32_t f = 0; f < faces; f++) AT(facet, f) = f;
    typedef struct { uint32_t c[2], f[2]; } Bent;
    LIST(Bent, Bents);
    Bents bent = {0};
    for (size_t i = 0; i < e.ends.n; i++) {
        EdgeKind k = edge_kind(&e, m, i);
        if (k != EDGE_WHOLE && k != EDGE_FLIPPED) continue;
        uint32_t c0 = AT(e.corners, AT(e.start, i)), c1 = AT(e.corners, AT(e.start, i) + 1), f0 = AT(e.corner_face, c0), f1 = AT(e.corner_face, c1);
        float turn = dot(unit(AT(*face_n, f0)), unit(AT(*face_n, f1)));
        bool both = SOFT(f0) && SOFT(f1);
        const float k0 = keen ? AT(*keen, f0) : 0.f, k1 = keen ? AT(*keen, f1) : 0.f, own = k0 > 0.f && k1 > 0.f ? leastf(k0, k1) : mostf(k0, k1);
        if (own > 0.f) { if (turn < cosf(turned_deg(own))) continue; both = false; }
        else if ((turn < least_ && !(both && AT(*soft, f0) == AT(*soft, f1))) || (turn < 0.998f && (HARD(f0) || HARD(f1)))) continue;
        if (turn > 0.999999f && f0 != f1) join(&facet, f0, f1);
        else if (k == EDGE_WHOLE && !both) PUSH(mem, bent, (Bent){{c0, next_in(m, c0, f0)}, {f0, f1}});
        uint32_t d0 = next_in(m, c0, f0), d1 = next_in(m, c1, f1);
        join(&fan, c0, k == EDGE_WHOLE ? d1 : c1);
        join(&fan, d0, k == EDGE_WHOLE ? c1 : d1);
    }
    // Of the edges only whose face a corner is of is asked from here on.
    LET_GO(mem, e.start);
    LET_GO(mem, e.ends);
    LET_GO(mem, e.corners);
    LET_GO(mem, e.corner_edge);
    for (uint32_t c = 0; c < corners; c++) { uint32_t r = root(&fan, c); AT(fan, c) = r; }
    for (uint32_t f = 0; f < faces; f++) { uint32_t r = root(&facet, f); AT(facet, f) = r; }
    // A dense scan turns by less than that from each face to the next, all the way round: one plane from end to end it is not, and each of its faces is its own.
    Flags round_ = flags(mem, faces);
    for (uint32_t f = 0; f < faces; f++) if (dot(unit(AT(*face_n, f)), unit(AT(*face_n, AT(facet, f)))) < 0.9999f) AT(round_, AT(facet, f)) = 1;
    for (uint32_t f = (uint32_t)faces; f--;) if (AT(round_, AT(facet, f))) AT(facet, f) = f;
    Floats large = zeroes(mem, faces);
    for (size_t f = 0; f < faces; f++) AT(large, AT(facet, f)) += len(AT(*face_n, f));
    // The faces of each fan, then their weighted sum.
    Keyeds pairs = {0}, spare = {0};
    SIZED(mem, pairs, corners);
    for (size_t c = 0; c < corners; c++) AT(pairs, c) = (Keyed){two(AT(fan, c), AT(facet, AT(e.corner_face, c))), 0};
    sort_keyed(mem, &pairs, &spare, threads);
    U64s by_fan = {0};
    for (size_t i = 0; i < pairs.n; i++) if (!i || AT(pairs, i).key != AT(pairs, i - 1).key) PUSH(mem, by_fan, AT(pairs, i).key);
    LET_GO(mem, pairs);
    LET_GO(mem, spare);
    V3s fan_n = {0}, out = {0};
    SIZED(mem, fan_n, corners);
    FILL(fan_n, v3(0.f, 0.f, 0.f));
    share(by_fan.n, 16384, threads, fans, &(Fans){by_fan, large, face_n, fan_n});
    BentLines lines = {0};
    for (size_t i = 0; i < bent.n; i++) {
        const Bent *b = &AT(bent, i);
        uint32_t g0 = AT(facet, b->f[0]), g1 = AT(facet, b->f[1]);
        if (g0 != g1) PUSH(mem, lines, (BentLine){{AT(fan, b->c[0]), AT(fan, b->c[1])}, {corner_at(m, b->c[0]), corner_at(m, b->c[1])}, {g0, g1}});
    }
    Mem aside;
    mem_open(&aside);
    finish_mend(&aside, &fan_n, by_fan, lines, m, face_n);
    mem_close(&aside);
    // In the same list, from the last on: a fan goes by the number of its first corner, so none is written over before it was read.
    for (size_t c = corners; c--;) AT(fan_n, c) = AT(fan_n, AT(fan, c));
    mem_hand(to, mem, fan_n.p);
    out = fan_n;
    LET_GO(mem, by_fan);
    LET_GO(mem, fan);
    LET_GO(mem, facet);
    // What came with its own (the skin it was thinned from, a leaf's round crown) keeps them where it is soft.
    const Layer *own = mesh_layer(m, "normal");
    if (own && own->by == BY_POINT && own->data.kind == OF_V3) {
        Flags wrong = flags(mem, m->at.n);
        bool any = false;
        for (size_t c = 0; c < corners; c++) { V3 o = AT(own->data.v3, AT(m->corners, c)); if (SOFT(AT(e.corner_face, c)) && dot(o, o) > 0.5f) AT(out, c) = o; }
        // At an edge as thin as a line both sides end in one point, which looks one way: a face of the other side is lit from behind
        // there. It takes the way of the faces round that point that look as it does.
        Ids bad = {0}, count = {0}, face = {0}, next = {0};
        for (size_t c = 0; c < corners; c++) { uint32_t f = AT(e.corner_face, c); if (SOFT(f) && dot(AT(out, c), AT(*face_n, f)) < 0.f) { PUSH(mem, bad, (uint32_t)c); AT(wrong, AT(m->corners, c)) = 1; any = true; } }
        if (any) {
            count = zeroes_u32(mem, m->at.n + 1);
            next = zeroes_u32(mem, m->at.n);
            for (size_t c = 0; c < corners; c++) if (AT(wrong, AT(m->corners, c))) AT(count, AT(m->corners, c) + 1)++;
            for (size_t v = 0; v < m->at.n; v++) AT(count, v + 1) += AT(count, v);
            SIZED(mem, face, AT(count, m->at.n));
            for (size_t c = 0; c < corners; c++) { uint32_t v = AT(m->corners, c); if (AT(wrong, v)) { AT(face, AT(count, v) + AT(next, v)) = AT(e.corner_face, c); AT(next, v)++; } }
            for (size_t i = 0; i < bad.n; i++) {
                uint32_t c = AT(bad, i), v = AT(m->corners, c);
                V3 n = unit(AT(*face_n, AT(e.corner_face, c))), sum = v3(0.f, 0.f, 0.f);
                for (size_t j = AT(count, v); j < AT(count, v + 1); j++) { V3 k = AT(*face_n, AT(face, j)); if (dot(k, n) > 0.6f * len(k)) sum = add(sum, k); }
                if (dot(sum, sum) > 0.f) AT(out, c) = unit(sum);
            }
        }
    }
#undef SOFT
#undef HARD
    // What it had while it was finer (solid/spare.c): a few large faces would each turn the light anew.
    const V3s *had = v3s(m, SPARE_WAYS);
    for (size_t c = 0; had && c < corners; c++) if (dot(AT(*had, c), AT(*had, c)) > .5f) AT(out, c) = AT(*had, c);
    // A sliver a cut left has no way of its own, and shares one with nobody: any that its point has.
    bool bare = false;
    for (size_t c = 0; c < corners && !bare; c++) bare = dot(AT(out, c), AT(out, c)) < 0.5f;
    if (bare) {
        V3s any = {0};
        SIZED(mem, any, m->at.n);
        FILL(any, v3(0.f, 0.f, 0.f));
        for (size_t c = 0; c < corners; c++) { V3 *a = &AT(any, AT(m->corners, c)); if (dot(*a, *a) < 0.5f) *a = AT(out, c); }
        for (size_t c = 0; c < corners; c++) if (dot(AT(out, c), AT(out, c)) < 0.5f) { V3 a = AT(any, AT(m->corners, c)); AT(out, c) = dot(a, a) < 0.5f ? v3(0.f, 0.f, 1.f) : a; }
    }
    mem_close(mem);
    return out;
}

// ---- how shut in
enum { RAYS = 14,
       CROWD = 128,            // past this many triangles near a point its rays go down the tree
       THICKET = 60000 };      // more points of leaves than this are not asked one by one: what a ray tells of one needle is chance
/// 14 ways round +Z: a spiral over the half, cosine-weighted.
static void rays(V3 out[RAYS]) {
    for (int i = 0; i < RAYS; i++) {
        float u = ((float)i + 0.5f) / 14.f, c = sqrtf(1.f - u), s = sqrtf(u);
        V2 a = way_f(2.39996f * (float)i);
        out[i] = v3(a.c[0] * s, a.c[1] * s, c);
    }
}
/// The shortest turn that takes +Z to `n`, done to `d` (Rodrigues).
static V3 from_z(V3 n, V3 d) {
    float c = n.c[2];
    if (c < -0.999999f) return v3(d.c[0], -d.c[1], -d.c[2]);
    V3 axis = cross(v3(0.f, 0.f, 1.f), n);
    float k = 1.f / (1.f + c);
    return add(add(mul(d, c), cross(axis, d)), mul(axis, dot(axis, d) * k));
}
typedef struct { const Wide *tree; V3s at, vn; float reach; Floats out; } Rays;
static void asked(void *of, size_t from, size_t to) {
    Rays *r = of;
    Mem own;
    mem_open(&own);
    Ids near = {0};
    V3 dirs[RAYS], turned_[RAYS];
    rays(dirs);
    for (size_t v = from; v < to; v++) {
        V3 n = AT(r->vn, v);
        AT(r->out, v) = 0.f;
        if (len(n) < 0.1f) continue;
        V3 o = add(AT(r->at, v), mul(n, 4e-4f));
        for (int i = 0; i < RAYS; i++) turned_[i] = from_z(n, dirs[i]);
        // All of them at once against what lies near and above its plane, or, where that is a crowd, down the tree together.
        float hits[FAN], sum = -0.f;
        Hit h[FAN];
        if (!wide_fan(&own, r->tree, o, n, turned_, RAYS, r->reach, CROWD, &near, hits)) {
            wide_bunch(r->tree, o, turned_, RAYS, r->reach, BUNCH_FAR, h);
            for (int i = 0; i < RAYS; i++) hits[i] = h[i].t;
        }
        for (int i = 0; i < RAYS; i++) if (hits[i] < r->reach) sum += 1.f - hits[i] / r->reach;
        AT(r->out, v) = sum / 14.f;
    }
    mem_close(&own);
}
Floats finish_asked(Mem *mem, const Wide *tree, V3s at, V3s vn, float reach, unsigned threads) {
    Rays r = {tree, at, vn, reach, {0}};
    SIZED(mem, r.out, at.n);
    share(at.n, 256, threads, asked, &r);
    return r.out;
}
Floats finish_rays(Mem *mem, V3s from, Tris tris, V3s at, V3s n, float reach, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mesh m = mesh_of_tris(&own, from, tris);
    Bvh tree = solid_tree(&own, &m, threads);
    Wide wide_ = bvh_wide(&own, &tree, threads);
    Floats out = finish_asked(mem, &wide_, at, n, reach, threads);
    mem_close(&own);
    return out;
}

/// How much leaf a cubic metre holds, in cells half as wide as the reach, with one to spare on every side.
typedef struct { const Mesh *tri; const V3s *vn; const Floats *wind; V3 low; float cell, reach; size_t n[3]; Floats held, out; } Thicket;
typedef struct { size_t c[3]; V3 f; } Spot;
static Spot spot_of(const Thicket *t, V3 p) {
    Spot s;
    for (int k = 0; k < 3; k++) { float g = withinf((p.c[k] - t->low.c[k]) / t->cell + 1.f, 0.f, (float)t->n[k] - 1.001f); s.c[k] = place((double)g); s.f.c[k] = g - truncf(g); }
    return s;
}
static size_t part_of(const Thicket *t, const Spot *s, int i, float *much) {
    const int on[3] = {i & 1, i >> 1 & 1, i >> 2};
    *much = 1.f;
    for (int k = 0; k < 3; k++) *much *= on[k] ? s->f.c[k] : 1.f - s->f.c[k];
    return ((s->c[2] + (size_t)on[2]) * t->n[1] + s->c[1] + (size_t)on[1]) * t->n[0] + s->c[0] + (size_t)on[0];
}
static float thick(const Thicket *t, V3 p) { Spot s = spot_of(t, p); float sum = -0.f, w; for (int i = 0; i < 8; i++) { size_t k = part_of(t, &s, i, &w); sum += AT(t->held, k) * w; } return sum; }
static void in_leaves(void *of, size_t from, size_t to) {
    Thicket *t = of;
    V3 dirs[RAYS];
    rays(dirs);
    for (size_t v = from; v < to; v++) {
        V3 p = AT(t->tri->at, v), n = AT(*t->vn, v);
        if (!(AT(*t->wind, v) > 0.f) || len(n) < 0.1f) continue;
        // Leaves lie every way, so half of each is across the light: what a ray is stopped by, the near more than the far.
        float sum = -0.f;
        for (int i = 0; i < RAYS; i += 2) {
            V3 d = from_z(n, dirs[i]);
            float near = thick(t, add(p, mul(d, t->reach * 0.25f))), deep = (near + thick(t, add(p, mul(d, t->reach * 0.7f)))) * 0.25f * t->reach;
            sum += deep < 1e-3f ? 0.f : 1.f - (1.f - expf(-deep)) / deep;
        }
        AT(t->out, v) = sum / 7.f;
    }
}
/// How shut in each point is. The leaves of a great crown ask how much leaf there is about them; all else sends rays.
static Floats shut_in(Mem *mem, const Mesh *tri, const V3s *vn, float reach, Hollows *kept, unsigned threads) {
    const Floats *wind = f32s(tri, WIND_LAYER);
    size_t leaves = 0;
    for (size_t i = 0; wind && i < wind->n; i++) leaves += AT(*wind, i) > 0.f;
    if (leaves <= THICKET) return hollow_all(mem, tri, *vn, reach, kept, threads);
    V3s wood = {0};
    for (size_t i = 0; i < vn->n; i++) PUSH(mem, wood, AT(*wind, i) > 0.f ? v3(0.f, 0.f, 0.f) : AT(*vn, i));
    Thicket t = {.tri = tri, .vn = vn, .wind = wind, .reach = reach, .out = hollow_all(mem, tri, wood, reach, kept, threads)};
    Box3 b;
    if (!mesh_box(tri, &b)) return t.out;
    float long_ = 0.f;
    for (int k = 0; k < 3; k++) long_ = mostf(long_, b.hi.c[k] - b.lo.c[k]);
    t.low = b.lo;
    t.cell = mostf(reach * 0.5f, long_ / 250.f);
    for (int k = 0; k < 3; k++) t.n[k] = place((double)((b.hi.c[k] - b.lo.c[k]) / t.cell)) + 4;
    if ((double)t.n[0] * (double)t.n[1] * (double)t.n[2] > 1e9) return t.out;       // of what has no bounds
    t.held = zeroes(mem, t.n[0] * t.n[1] * t.n[2]);
    for (size_t f = 0; f < faces_of(tri); f++) {
        Tri3 q = tri3_at(tri, f);
        Spot s = spot_of(&t, mul(add(add(q.p[0], q.p[1]), q.p[2]), 1.f / 3.f));
        float area = len(face_way(tri, f)) / (t.cell * t.cell * t.cell), w;
        for (int i = 0; i < 8; i++) { size_t k = part_of(&t, &s, i, &w); AT(t.held, k) += area * w; }
    }
    share(tri->at.n, 1024, threads, in_leaves, &t);
    return t.out;
}

// ---- the whole
static uint8_t byte_of(float x) { x = withinf(x, 0.f, 1.f) * 255.f + 0.5f; return x >= 255.f ? 255 : x > 0.f ? (uint8_t)x : 0; }
static float high_of(const Mesh *m) { Box3 b; return mesh_box(m, &b) ? b.hi.c[2] - b.lo.c[2] : 0.f; }
static Mesh box_of(Mem *mem, const HullBox *b) {
    V3s at = {0};
    for (int i = 0; i < 8; i++) { V3 p; for (int k = 0; k < 3; k++) { float h = (float)(b->size.c[k] / 2.); p.c[k] = i >> k & 1 ? h : -h; } PUSH(mem, at, p); }
    static const uint32_t SIDES[24] = {0, 2, 3, 1, 4, 5, 7, 6, 0, 1, 5, 4, 2, 6, 7, 3, 0, 4, 6, 2, 1, 3, 7, 5};
    Ids from = {0}, corners = {0};
    for (uint32_t i = 0; i <= 6; i++) PUSH(mem, from, i * 4);
    for (int i = 0; i < 24; i++) PUSH(mem, corners, SIDES[i]);
    Mesh m = mesh_of_faces(mem, at, from, corners);
    mesh_move(mem, &m, &b->xf);
    return mesh_triangulate(mem, &m);
}
/// Its colour, a corner each.
static Rgbas colours(Mem *mem, const Mesh *tri, const Floats *dirt) {
    const Floats *wear = f32s(tri, "wear"), *part = f32s(tri, "rand"), *wind = f32s(tri, WIND_LAYER), *grime = f32s(tri, GRIME), *held = f32s(tri, HELD), *own[3];
    for (int k = 0; k < 3; k++) own[k] = f32s(tri, OWN[k]);
    Rgbas out = {0};
    SIZED(mem, out, tri->corners.n);
    for (size_t c = 0; c < out.n; c++) {
        size_t f = c / 3, v = AT(tri->corners, c);
        // The rock under an ivy and the wood under leaves stand still: only a land's own marks are 0 there and mean it.
        bool still = wind && !own[2];
        for (size_t k = 0; k < 3 && still; k++) still = AT(*wind, AT(tri->corners, f * 3 + k)) <= 0.f;
        float r = own[0] ? AT(*own[0], v) : wear ? AT(*wear, f) : 0.f, b = own[2] ? AT(*own[2], v) : part ? AT(*part, f) : 0.f;
        float g = own[1] ? AT(*own[1], v) : mostf(leastf(AT(*dirt, v) * 1.5f, 1.f) * (held ? 1.f - 0.75f * AT(*held, v) : 1.f), grime ? AT(*grime, v) : 0.f);
        AT(out, c) = (Rgba){{byte_of(r), byte_of(g), byte_of(b), !wind || still ? 255 : byte_of(AT(*wind, v))}};
    }
    return out;
}
Mesh finish_form(Mem *mem, const Mesh *m, double sharp, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mesh mesh = mesh_weld(&own, m, 1e-6f, threads);
    Ways w = {.m = &mesh};
    SIZED(&own, w.n, faces_of(&mesh));
    share(w.n.n, 4096, threads, ways, &w);
    Data normal = {.kind = OF_V3, .v3 = corner_ways(&own, &mesh, sharp, &w.n, threads)};
    if (!mesh_give(&own, &mesh, "normal", BY_CORNER, &normal)) give_up("a normal for each corner that is not");
    Mesh out = mesh_triangulate_last(mem, &own, &mesh);
    mem_close(&own);
    return out;
}
Finished finish_asset(Mem *mem, const char *name, const Mesh *m, const Done *done, const HullBox *boxes, size_t n, Hollows *kept, unsigned threads) {
    return finish_last(mem, name, m, NULL, done, boxes, n, kept, threads);
}
Mesh finish_ways(Mem *mem, const Mesh *m, double sharp, unsigned threads) {
    Mesh mesh = mesh_weld(mem, m, 1e-6f, threads);
    Ways w = {.m = &mesh};
    SIZED(mem, w.n, faces_of(&mesh));
    share(w.n.n, 4096, threads, ways, &w);
    const Data normal = {.kind = OF_V3, .v3 = corner_ways(mem, &mesh, sharp, &w.n, threads)};
    if (!mesh_give(mem, &mesh, "normal", BY_CORNER, &normal)) give_up("a normal for each corner that is not");
    return mesh;
}
Finished finish_last(Mem *mem, const char *name, const Mesh *m, Mem *its, const Done *done, const HullBox *boxes, size_t n, Hollows *kept, unsigned threads) {
    Mem own, welded;
    mem_open(&own);
    mem_open(&welded);
    Finished out = {0};
    Mesh mesh = mesh_weld(&welded, m, 1e-6f, threads);
    if (its) mem_close(its);
    Ways w = {.m = &mesh};
    SIZED(&welded, w.n, faces_of(&mesh));
    share(w.n.n, 4096, threads, ways, &w);
    Data normal = {.kind = OF_V3, .v3 = corner_ways(&welded, &mesh, done->sharp, &w.n, threads)};
    LET_GO(&welded, w.n);
    // A point's way out for the rays: every face at it, by area.
    V3s vn = {0};
    if (done->ao > 0.) vn = solid_normals(&own, &mesh);
    if (!mesh_give(&welded, &mesh, "normal", BY_CORNER, &normal)) give_up("a normal for each corner that is not");
    Mesh tri = mesh_triangulate_last(mem, &welded, &mesh);
    // Gone before the rays, which take more than all of it: a stream with its stones is millions of triangles.
    mem_close(&welded);
    Floats dirt = done->ao > 0. ? shut_in(&own, &tri, &vn, (float)done->ao, kept, threads) : zeroes(&own, tri.at.n);
    Data colour = {.kind = OF_RGBA8, .rgba = colours(mem, &tri, &dirt)};
    size_t many = 0;
    for (size_t i = 0; i < tri.layers.n; i++) if (strcmp(AT(tri.layers, i).name, "soft") && strcmp(AT(tri.layers, i).name, "keen") && strcmp(AT(tri.layers, i).name, SPARE_WAYS)) { Layer l = AT(tri.layers, i); AT(tri.layers, many) = l; many++; }
    tri.layers.n = many;
    if (!mesh_give(mem, &tri, "color", BY_CORNER, &colour)) give_up("a colour for each corner that is not");
    // Leaves and twigs, which sway, stop nobody: only what stands still does.
    const Floats *wind = f32s(&tri, WIND_LAYER);
    const Mesh *body = &tri;
    Mesh still;
    bool bare = false, flat = false;
    if (wind && !f32s(&tri, OWN[2]) && done->collide != COLLIDE_NO && done->collide != COLLIDE_BOXES) {
        Flags keep = flags(&own, faces_of(&tri));
        for (size_t f = 0; f < keep.n; f++) { bool all = true; for (size_t k = 0; k < 3; k++) all &= AT(*wind, AT(tri.corners, f * 3 + k)) < 0.12f; AT(keep, f) = all; }
        still = mesh_keep(&own, &tri, keep);
        body = &still;
        bare = faces_of(&still) < 8 || high_of(&still) < high_of(&tri) * 0.08f;
    }
    if (!bare) switch (done->collide) {
        // The model itself in convex pieces: an engine that reads only such hulls would otherwise wrap it whole in one block.
        case COLLIDE_MESH: { size_t k; Mesh *all = f32s(body, SLAB_SKIN) ? slab_pieces(mem, body, &k) : hull_pieces(mem, body, threads, &k); for (size_t i = 0; i < k; i++) PUSH(mem, out.collision, all[i]); break; }
        case COLLIDE_BOXES: for (size_t i = 0; i < n; i++) PUSH(mem, out.collision, box_of(mem, &boxes[i])); break;
        case COLLIDE_BOX: case COLLIDE_BALL: case COLLIDE_CAPSULE: { Mesh one; if (order_round(mem, body, done->collide == COLLIDE_BOX ? "box" : done->collide == COLLIDE_BALL ? "ball" : "capsule", &one)) PUSH(mem, out.collision, one); break; }
        case COLLIDE_CONVEX: out.collision = order_convex(mem, body, done->pieces, threads); break;
        case COLLIDE_HULL: { Hull h; if (hull_game(mem, body->at, &h)) PUSH(mem, out.collision, mesh_of_tris(mem, h.at, h.tris)); else flat = true; break; }
        case COLLIDE_NO: break;
    }
    if (flat) out.note = solid_why(mem, "%s is flat, so it has no convex hull: use collide=\"boxes\" or \"mesh\"", name);
    out.mesh = tri;
    mem_close(&own);
    return out;
}
