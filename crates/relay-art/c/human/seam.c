// Where a head's skin and its body's meet. Each has its own material and mostly its own net, and nothing else is so near the face: a rim that
// is not on the other shows as a slit, and one drawn in under the skin as a pit with long flaps round it. The C of src/rig/neck.rs.
#include "base/sort.h"
#include "human/human.h"

typedef struct { uint32_t v[2], first, many; } SeamEdge;            // its two points; its triangles, in `Net.of`
LIST(SeamEdge, SeamEdges);
static uint32_t cell_of(float x) { float r = roundf(x * 1e5f); return (uint32_t)(r != r ? 0 : r >= 2147483648.f ? INT32_MAX : r <= -2147483648.f ? INT32_MIN : (int32_t)r); }
static size_t mat_of(const Figure *f, const char *name) { size_t i = 0; while (i < f->mats.n && strcmp(AT(f->mats, i), name)) i++; return i < f->mats.n ? i : NO_BONE; }
static float tallest(const Figure *f) { float z = 0.f; for (size_t v = 0; v < f->mesh.at.n; v++) z = mostf(z, AT(f->mesh.at, v).c[2]); return z; }

bool seam_of(Mem *m, const Figure *f, const char *head, const char *body, Seam *out) {
    *out = (Seam){0};
    size_t h = mat_of(f, head), b = mat_of(f, body);
    const Layer *l = mesh_layer(&f->mesh, "mat");
    if (h == NO_BONE || b == NO_BONE || !l || l->data.kind != OF_U32) return false;
    Ids mat = l->data.u32, one = {0}, of = {0};
    // Points at one place are one: a net from a file has them twice where its picture is cut.
    Map3 at = {0};
    V3s place_ = {0};
    for (size_t v = 0; v < f->mesh.at.n; v++) {
        V3 p = AT(f->mesh.at, v);
        uint32_t c[3] = {cell_of(p.c[0]), cell_of(p.c[1]), cell_of(p.c[2])}, i = map_get(&at, c[0], c[1], c[2]);
        if (i == UINT32_MAX) { i = (uint32_t)place_.n; map_set(m, &at, c[0], c[1], c[2], i); PUSH(m, place_, p); }
        AT(place_, i) = p;
        PUSH(m, one, i);
    }
    Keyeds keys = {0}, spare = {0};
    float skin = 0.f, faces = 0.f;
    for (size_t t = 0; t < faces_of(&f->mesh); t++) {
        uint32_t v[3], c = AT(f->mesh.from, t);
        for (uint32_t k = 0; k < 3; k++) v[k] = AT(one, AT(f->mesh.corners, c + k));
        if (v[0] == v[1] || v[1] == v[2] || v[2] == v[0]) continue;
        V3 p = AT(place_, v[0]);
        if (AT(mat, t) == h || AT(mat, t) == b) { skin += 0.5f * len(cross(sub(AT(place_, v[1]), p), sub(AT(place_, v[2]), p))); faces += 1.f; }
        for (int k = 0; k < 3; k++) { uint32_t x = v[k], y = v[(k + 1) % 3]; PUSH(m, keys, ((Keyed){x < y ? (uint64_t)x << 32 | y : (uint64_t)y << 32 | x, AT(mat, t)})); }
    }
    sort_keyed(m, &keys, &spare, 1);
    SeamEdges edges = {0};
    for (size_t i = 0; i < keys.n; i++) {
        uint64_t key = AT(keys, i).key;
        if (!i || AT(keys, i - 1).key != key) PUSH(m, edges, ((SeamEdge){{(uint32_t)(key >> 32), (uint32_t)key}, (uint32_t)i, 0}));
        AT(edges, edges.n - 1).many++;
        PUSH(m, of, AT(keys, i).v);
    }
    out->usual = sqrtf(skin / 0.433f / mostf(faces, 1.f));
    Flags on = {0};
    SIZED(m, on, place_.n);
    FILL(on, 0);
#define SPAN_OF(e) len(sub(AT(place_, (e)->v[0]), AT(place_, (e)->v[1])))
    for (size_t i = 0; i < edges.n; i++) {
        const SeamEdge *e = &AT(edges, i);
        bool has_h = false, has_b = false;
        for (uint32_t k = 0; k < e->many; k++) { has_h |= AT(of, e->first + k) == h; has_b |= AT(of, e->first + k) == b; }
        if (!has_h || !has_b) continue;
        out->long_ += SPAN_OF(e);
        AT(on, e->v[0]) = AT(on, e->v[1]) = 1;
    }
    V3s rim[2] = {{0}, {0}};
    for (size_t i = 0; i < edges.n; i++) {
        const SeamEdge *e = &AT(edges, i);
        bool all = true;
        for (uint32_t k = 0; k < e->many; k++) all &= AT(of, e->first + k) == h || AT(of, e->first + k) == b;
        if (AT(on, e->v[0]) != AT(on, e->v[1]) && all) {
            float x = SPAN_OF(e);
            if (x > out->drawn) { out->drawn = x; out->drawn_at = mul(add(AT(place_, e->v[0]), AT(place_, e->v[1])), 0.5f); }
        }
        if (e->many != 1 || !all) continue;
        V3s *r = &rim[AT(of, e->first) == h ? 0 : 1];
        for (int k = 0; k < 2; k++) PUSH(m, *r, AT(place_, e->v[k]));
    }
#undef SPAN_OF
    // Open edges of the two that lie along each other, and not on each other.
    float near = 0.006f * tallest(f) / 1.8f;
    for (size_t i = 0; i < rim[0].n; i++) {
        V3 p = AT(rim[0], i);
        float d = 3.40282347e+38f;
        for (size_t j = 0; j + 1 < rim[1].n; j += 2) d = leastf(d, to_segment(p, AT(rim[1], j), AT(rim[1], j + 1)).far);
        if (d < near && d > out->apart) { out->apart = d; out->apart_at = p; }
    }
    return out->long_ > 0.f || out->apart > 0.f;
}
const char *seam_wrong(Mem *m, const Figure *f, const char **fix) {
    Seam s;
    if (!seam_of(m, f, "Head", "Skin", &s)) return NULL;
    float k = tallest(f) / 1.8f;
    *fix = "less flesh there: fat(much=) of chins, jowls and neck, or weight=; if it is a plain human(), it is a fault of the tool";
#define AT_IT(p) (double)(p).c[0], (double)(p).c[1], (double)(p).c[2]
    if (s.apart > 0.001f * k) return rig_words(m, "the rim of the head stands %.1f mm off the body's, at (%.2f, %.2f, %.2f): one sees into it", (double)(s.apart * 1e3f), AT_IT(s.apart_at));
    // A slack net has edges four times as long as the usual here and there.
    if (s.drawn > 8.f * s.usual) return rig_words(m, "skin is drawn %.0f mm long to the seam between head and body, at (%.2f, %.2f, %.2f): the two part where they do not lie on each other", (double)(s.drawn * 1e3f), AT_IT(s.drawn_at));
#undef AT_IT
    return NULL;
}
