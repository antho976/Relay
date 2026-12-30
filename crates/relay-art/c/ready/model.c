// A .glb of anybody's as one body in this tool's own way of standing (metres, Z up), and such a body as a .glb once more. Its materials and all they say stay the tree they were in the
// file: what is not understood here is carried along.
#include <stdlib.h>
#include <strings.h>
#include "probe/pack.h"
#include "ready/ready.h"
#include "small/model.h"

enum { MOST_CORNERS = 12000000, MOST_NODES = 65535, DEEP = 256 };
typedef struct { Mem *m; ReadyModel *t; const Tree *nodes, *meshes, *accessors, *views; const char *why; size_t held; } Taken;
#define NO(r, ...) ((r)->why = jot_fmt((r)->m, __VA_ARGS__), false)
#define SET(m, o, key, v) jot_set(m, o, key, v)

static size_t many(const Tree *l) { return l->kind == JSON_LIST ? l->n : 0; }
static uint64_t whole_or(const Tree *t, uint64_t other) { uint64_t x; return jot_u64(t, &x) ? x : other; }
static float num(const Tree *t, float other) { double x; return jot_f64(t, &x) && fabs(x) < 3e38 ? (float)x : other; }
static const Tree *nth(const Tree *l, uint64_t i) { return jot_at(l, i < SIZE_MAX ? (size_t)i : SIZE_MAX); }
static const char *called(Mem *m, const Tree *t) { Text w; return jot_word(jot_get(t, "name"), &w) && w.n ? jot_word_of(m, w) : NULL; }

// ---- numbers of a file
static const uint8_t *view_of(const Taken *r, uint64_t which, size_t *n, size_t *stride) {
    const Tree *v = nth(r->views, which);
    const uint64_t from = whole_or(jot_get(v, "byteOffset"), 0), long_ = whole_or(jot_get(v, "byteLength"), 0);
    if (v->kind != JSON_OBJECT || whole_or(jot_get(v, "buffer"), 0) || from > r->t->bin_n || long_ > r->t->bin_n - from) return NULL;
    *n = (size_t)long_;
    *stride = (size_t)whole_or(jot_get(v, "byteStride"), 0);
    return r->t->bin + from;
}
static float number(const uint8_t *q, uint64_t kind, bool shares) {
    float x;
    uint32_t four;
    switch (kind) {
        case 5120: x = (float)(int8_t)q[0]; return shares ? mostf(x / 127.f, -1.f) : x;
        case 5121: x = (float)q[0]; return shares ? x / 255.f : x;
        case 5122: x = (float)(int16_t)(q[0] | q[1] << 8); return shares ? mostf(x / 32767.f, -1.f) : x;
        case 5123: x = (float)(q[0] | q[1] << 8); return shares ? x / 65535.f : x;
        case 5125: memcpy(&four, q, 4); return (float)four;
        default: memcpy(&x, q, 4); return isfinite(x) ? x : 0.f;
    }
}
/// `each` numbers a row; those there are fewer of are `other`. None where nothing is named.
static bool numbers(Taken *r, const Tree *which, size_t each, float other, size_t points, Floats *out) {
    static const char *const TYPE[4] = {"SCALAR", "VEC2", "VEC3", "VEC4"};
    uint64_t at;
    *out = (Floats){0};
    if (!jot_u64(which, &at)) return true;
    const Tree *a = nth(r->accessors, at);
    const uint64_t kind = whole_or(jot_get(a, "componentType"), 0), n = whole_or(jot_get(a, "count"), 0), from = whole_or(jot_get(a, "byteOffset"), 0);
    const size_t size = kind == 5120 || kind == 5121 ? 1 : kind == 5122 || kind == 5123 ? 2 : kind == 5125 || kind == 5126 ? 4 : 0;
    const bool shares = jot_yes(jot_get(a, "normalized"));
    size_t wide_ = 0, long_ = 0, stride = 0;
    for (size_t i = 0; i < 4; i++) if (jot_is(jot_get(a, "type"), TYPE[i])) wide_ = i + 1;
    if (!size || !wide_ || n > MOST_CORNERS || (r->held += (size_t)n * each) > (size_t)24 * MOST_CORNERS) return NO(r, "numbers of it are of no kind there is, or too many");
    if (points != SIZE_MAX && n != points) return NO(r, "a surface of it has fewer numbers than points");
    SIZED(r->m, *out, (size_t)n * each);
    FILL(*out, jot_none(jot_get(a, "bufferView")) ? 0.f : other);
    if (jot_none(jot_get(a, "bufferView"))) return true;
    const uint8_t *p = view_of(r, whole_or(jot_get(a, "bufferView"), UINT64_MAX), &long_, &stride);
    if (!stride) stride = size * wide_;
    if (!p || (n && (from > long_ || size * wide_ > long_ - from || (n - 1) > (long_ - from - size * wide_) / stride))) return NO(r, "numbers of it lie outside of it");
    p += from;
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < wide_ && k < each; k++) out->p[i * each + k] = number(p + i * stride + k * size, kind, shares);
    return true;
}
static bool corners_of(Taken *r, const Tree *which, size_t points, Ids *out) {
    uint64_t at;
    *out = (Ids){0};
    if (!jot_u64(which, &at)) { SIZED(r->m, *out, points / 3 * 3); for (size_t i = 0; i < out->n; i++) out->p[i] = (uint32_t)i; return true; }
    const Tree *a = nth(r->accessors, at);
    const uint64_t kind = whole_or(jot_get(a, "componentType"), 0), n = whole_or(jot_get(a, "count"), 0), from = whole_or(jot_get(a, "byteOffset"), 0);
    const size_t size = kind == 5121 ? 1 : kind == 5123 ? 2 : kind == 5125 ? 4 : 0;
    size_t long_ = 0, stride = 0;
    const uint8_t *p = view_of(r, whole_or(jot_get(a, "bufferView"), UINT64_MAX), &long_, &stride);
    if (!size || !p || n > MOST_CORNERS || from > long_ || n > (long_ - from) / size) return NO(r, "corners of it lie outside of it");
    SIZED(r->m, *out, (size_t)n / 3 * 3);
    for (size_t i = 0; i < out->n; i++) {
        const uint8_t *q = p + from + i * size;
        uint32_t x = q[0];
        if (size == 2) x = (uint32_t)(q[0] | q[1] << 8);
        if (size == 4) memcpy(&x, q, 4);
        if (x >= points) return NO(r, "a corner of it is at a point there is not");
        out->p[i] = x;
    }
    return true;
}

// ---- its nodes
/// The file's (x, y, z) is (x, -z, y) here.
static V3 stood(const float *p) { return v3(p[0], -p[2], p[1]); }
static void lying(V3 p, float *to) { to[0] = p.c[0]; to[1] = p.c[2]; to[2] = -p.c[1]; }
static Xf placed(const Tree *n) {
    const Tree *t = jot_get(n, "translation"), *q = jot_get(n, "rotation"), *s = jot_get(n, "scale"), *all = jot_get(n, "matrix");
    Xf o = xf_none();
    if (many(all) == 16) { for (size_t i = 0; i < 3; i++) for (size_t k = 0; k < 4; k++) o.m[i][k] = (double)num(jot_at(all, k * 4 + i), i == k ? 1.f : 0.f); return o; }
    float by[3], turn[4], size[3];
    for (size_t k = 0; k < 3; k++) { by[k] = num(jot_at(t, k), 0.f); size[k] = num(jot_at(s, k), 1.f); }
    for (size_t k = 0; k < 4; k++) turn[k] = num(jot_at(q, k), k == 3 ? 1.f : 0.f);
    return slim_placed(by, turn, size);
}
/// What moves things in the file's way of standing, in this one's.
static Xf turned(const Xf *of) {
    static const Xf UP = {{{1., 0., 0., 0.}, {0., 0., -1., 0.}, {0., 1., 0., 0.}}}, BACK = {{{1., 0., 0., 0.}, {0., 0., 1., 0.}, {0., -1., 0., 0.}}};
    const Xf first = xf_after(of, &BACK);
    return xf_after(&UP, &first);
}
static bool is_hull(const char *name) {
    static const char *const FRONT[4] = {"UCX_", "UBX_", "USP_", "UCP_"}, *const END[3] = {"-col", "-colonly", "-convcolonly"};
    for (int i = 0; name && i < 4; i++) if (!strncmp(name, FRONT[i], 4)) return true;
    for (int i = 0; name && i < 3; i++) if (jot_ends(jot_t(name), END[i])) return true;
    return false;
}
/// Which sparser version a name says it is: 0 for none.
static int far_of(const char *name) {
    const size_t n = name ? strlen(name) : 0;
    if (n < 5 || name[n - 1] < '1' || name[n - 1] > '9') return 0;
    const size_t cut = name[n - 2] == '_' ? 6 : 5;                          // _LOD1, _LOD_1
    return n >= cut && !strncasecmp(name + n - cut, cut == 6 ? "_LOD_" : "_LOD", cut - 1) ? name[n - 1] - '0' : 0;
}

// ---- its surfaces
typedef struct { V3s at; Tris tris; V3s way, tan, color; V2s uv[READY_SETS]; Floats hand, alpha; Ids mat; bool ways, tans, colors; int sets; } Whole;
static bool surface(Taken *r, const Tree *p, const Xf *at, Whole *o) {
    Mem *m = r->m;
    const Tree *a = jot_get(p, "attributes");
    Floats place_, way, tan, color, uv[READY_SETS];
    Ids c;
    if (whole_or(jot_get(p, "mode"), 4) != 4) return true;
    if (!numbers(r, jot_get(a, "POSITION"), 3, 0.f, SIZE_MAX, &place_)) return false;
    const size_t n = place_.n / 3, first = o->at.n;
    if (!corners_of(r, jot_get(p, "indices"), n, &c) || !numbers(r, jot_get(a, "NORMAL"), 3, 0.f, n, &way) || !numbers(r, jot_get(a, "TANGENT"), 4, 1.f, n, &tan) || !numbers(r, jot_get(a, "COLOR_0"), 4, 1.f, n, &color)) return false;
    for (int s = 0; s < READY_SETS; s++) { if (!numbers(r, jot_get(a, jot_fmt(m, "TEXCOORD_%d", s)), 2, 0.f, n, &uv[s])) return false; if (uv[s].n && s >= o->sets) o->sets = s + 1; }
    if (first + n > MOST_CORNERS || o->tris.n * 3 + c.n > MOST_CORNERS) return NO(r, "it has too many points");
    double ways[3][3];
    xf_ways(at, ways);
    const bool back = xf_size(at) < 0.;
    const uint64_t mat = whole_or(jot_get(p, "material"), READY_BARE);
    const uint32_t wears = mat < many(jot_get(r->t->doc, "materials")) ? (uint32_t)mat : READY_BARE;
    for (size_t i = 0; i < n; i++) PUSH(m, o->at, xf_point(at, stood(&place_.p[i * 3])));
    o->ways |= way.n > 0; o->tans |= tan.n > 0; o->colors |= color.n > 0;
    for (size_t f = 0; f + 2 < c.n; f += 3) {
        uint32_t v[3] = {c.p[f], c.p[f + 1], c.p[f + 2]};
        if (back) { const uint32_t x = v[1]; v[1] = v[2]; v[2] = x; }
        const V3 p0 = AT(o->at, first + v[0]), flat = unit(cross(sub(AT(o->at, first + v[1]), p0), sub(AT(o->at, first + v[2]), p0)));
        PUSH(m, o->tris, ((Tri){{(uint32_t)first + v[0], (uint32_t)first + v[1], (uint32_t)first + v[2]}}));
        PUSH(m, o->mat, wears);
        for (int k = 0; k < 3; k++) {
            // One without normals is flat by the letter of glTF.
            V3 w = flat, t = v3(0.f, 0.f, 0.f);
            if (way.n) { const V3 q = stood(&way.p[(size_t)v[k] * 3]); w = unit(v3((float)(ways[0][0] * (double)q.c[0] + ways[0][1] * (double)q.c[1] + ways[0][2] * (double)q.c[2]), (float)(ways[1][0] * (double)q.c[0] + ways[1][1] * (double)q.c[1] + ways[1][2] * (double)q.c[2]), (float)(ways[2][0] * (double)q.c[0] + ways[2][1] * (double)q.c[1] + ways[2][2] * (double)q.c[2]))); }
            if (tan.n) { const V3 q = stood(&tan.p[(size_t)v[k] * 4]); t = unit(v3((float)(at->m[0][0] * (double)q.c[0] + at->m[0][1] * (double)q.c[1] + at->m[0][2] * (double)q.c[2]), (float)(at->m[1][0] * (double)q.c[0] + at->m[1][1] * (double)q.c[1] + at->m[1][2] * (double)q.c[2]), (float)(at->m[2][0] * (double)q.c[0] + at->m[2][1] * (double)q.c[1] + at->m[2][2] * (double)q.c[2]))); }
            PUSH(m, o->way, w);
            PUSH(m, o->tan, t);
            PUSH(m, o->hand, tan.n ? ((tan.p[(size_t)v[k] * 4 + 3] < 0.f) != back ? -1.f : 1.f) : 0.f);
            const float *l = color.n ? &color.p[(size_t)v[k] * 4] : NULL;
            PUSH(m, o->color, l ? v3(l[0], l[1], l[2]) : v3(1.f, 1.f, 1.f));
            PUSH(m, o->alpha, l ? l[3] : 1.f);
            for (int s = 0; s < READY_SETS; s++) PUSH(m, o->uv[s], uv[s].n ? (V2){{uv[s].p[(size_t)v[k] * 2], uv[s].p[(size_t)v[k] * 2 + 1]}} : (V2){{0.f, 0.f}});
        }
    }
    return true;
}
static void layer(Mem *m, Mesh *o, const char *name, uint32_t by, Data d) { if (!mesh_give(m, o, name, by, &d)) give_up("a layer that does not fit its body"); }
static const char *const SETS[READY_SETS] = {"uv", "uv1", "uv2", "uv3", "uv4", "uv5"};
static Mesh meshed(Mem *m, Mem *own, const Whole *w, unsigned threads) {
    Mesh o = mesh_of_tris(own, w->at, w->tris);
#define GIVEN(T, list) ({ T l_ = {0}; for (size_t i_ = 0; i_ < (list).n; i_++) PUSH(own, l_, (list).p[i_]); l_; })
    if (w->ways) layer(own, &o, "normal", BY_CORNER, (Data){.kind = OF_V3, .v3 = GIVEN(V3s, w->way)});
    if (w->tans) { layer(own, &o, "tan", BY_CORNER, (Data){.kind = OF_V3, .v3 = GIVEN(V3s, w->tan)}); layer(own, &o, "tan_w", BY_CORNER, (Data){.kind = OF_F32, .f32 = GIVEN(Floats, w->hand)}); }
    if (w->colors) { layer(own, &o, "color", BY_CORNER, (Data){.kind = OF_V3, .v3 = GIVEN(V3s, w->color)}); layer(own, &o, "alpha", BY_CORNER, (Data){.kind = OF_F32, .f32 = GIVEN(Floats, w->alpha)}); }
    for (int s = 0; s < w->sets; s++) layer(own, &o, SETS[s], BY_CORNER, (Data){.kind = OF_V2, .v2 = GIVEN(V2s, w->uv[s])});
    layer(own, &o, "mat", BY_FACE, (Data){.kind = OF_U32, .u32 = GIVEN(Ids, w->mat)});
#undef GIVEN
    // Points that lie in one place are one: what tells them apart is by corner. A triangle that is none after that goes.
    return mesh_weld(m, &o, 0.f, threads);
}

typedef struct { uint32_t node; Xf at; size_t deep, thing; } Visit;
LIST(Visit, Visits);
/// Whether a mesh of its own hangs on it or under it.
static bool holds(const Taken *r, uint64_t node, int deep) {
    const Tree *n = nth(r->nodes, node), *under = jot_get(n, "children");
    if (n->kind != JSON_OBJECT || deep > 32) return false;
    if (!jot_none(jot_get(n, "mesh"))) return true;
    for (size_t i = 0; i < many(under); i++) if (holds(r, whole_or(under->p[i].is, UINT64_MAX), deep + 1)) return true;
    return false;
}
static bool read_in(Taken *r, Mem *to, size_t only, unsigned threads) {
    Mem *m = r->m;
    ReadyModel *t = r->t;
    const Tree *scenes = jot_get(t->doc, "scenes"), *top = jot_get(nth(scenes, whole_or(jot_get(t->doc, "scene"), 0)), "nodes"), *skins = jot_get(t->doc, "skins"), *clips = jot_get(t->doc, "animations");
    const size_t nodes = many(r->nodes);
    Text by;
    if (nodes > MOST_NODES) return NO(r, "it has more than %d nodes", MOST_NODES);
    t->ours = jot_word(jot_get(jot_get(t->doc, "asset"), "generator"), &by) && jot_starts(by, "relay-art");
    t->clips = many(clips);
    Flags seen = {0}, bone = {0}, lod = {0};
    SIZED(m, seen, nodes); FILL(seen, 0);
    SIZED(m, bone, nodes); FILL(bone, 0);
    SIZED(m, lod, nodes); FILL(lod, 0);
    for (size_t s = 0; s < many(skins); s++) { const Tree *l = jot_get(skins->p[s].is, "joints"); for (size_t k = 0; k < many(l); k++) { const uint64_t x = whole_or(l->p[k].is, UINT64_MAX); if (x < nodes && !bone.p[x]) { bone.p[x] = 1; t->bones++; } } }
    for (size_t i = 0; i < nodes; i++) { const Tree *ids = jot_get(jot_get(jot_get(r->nodes->p[i].is, "extensions"), "MSFT_lod"), "ids"); for (size_t k = 0; k < many(ids) && k < 9; k++) { const uint64_t x = whole_or(ids->p[k].is, UINT64_MAX); if (x < nodes) lod.p[x] = (uint8_t)(k + 1); } }
    Visits open = {0};
    Whole all[10] = {{{0}, {0}, {0}, {0}, {0}, {{0}}, {0}, {0}, {0}, 0, 0, 0, 0}};
    const char *names[10] = {NULL};
    // Down the one branch there is, to where it parts.
    Xf stem = xf_none();
    for (int deep = 0; deep < 32; deep++) {
        uint64_t down = UINT64_MAX;
        size_t full = 0;
        for (size_t i = 0; i < many(top); i++) { const uint64_t x = whole_or(top->p[i].is, UINT64_MAX); const char *q = called(m, nth(r->nodes, x)); if (!is_hull(q) && !far_of(q) && holds(r, x, 0)) { full++; down = x; } }
        const Tree *n = nth(r->nodes, down);
        if (full != 1 || !jot_none(jot_get(n, "mesh")) || many(top) != 1) break;
        const Xf own = placed(n);
        stem = xf_after(&stem, &own);
        if (seen.p[down]) return NO(r, "its nodes are no tree");
        seen.p[down] = 1;
        top = jot_get(n, "children");
    }
    Ids thing_of = {0};
    SIZED(m, thing_of, many(top));
    for (size_t i = 0; i < many(top); i++) {
        const uint64_t x = whole_or(top->p[i].is, UINT64_MAX);
        const char *q = called(m, nth(r->nodes, x));
        thing_of.p[i] = READY_BARE;
        if (x >= nodes || is_hull(q) || far_of(q) || !holds(r, x, 0)) continue;
        thing_of.p[i] = (uint32_t)t->things.n;
        PUSH(to, t->things, ((ReadyThing){q ? jot_fmt(to, "%s", q) : NULL, {v3(3e38f, 3e38f, 3e38f), v3(-3e38f, -3e38f, -3e38f)}, 0}));
    }
    if (only != SIZE_MAX && only >= t->things.n) return NO(r, "it has no such thing");
    for (size_t i = many(top); i--;) {
        const uint64_t x = whole_or(top->p[i].is, UINT64_MAX);
        const char *q = called(m, nth(r->nodes, x)), *of = only != SIZE_MAX ? AT(t->things, only).name : NULL;
        // What goes with a thing by its name: what it is bumped into by, its sparser versions.
        const bool with = thing_of.p[i] == READY_BARE && q && of && strstr(q, of);
        if (x < nodes && (only == SIZE_MAX || thing_of.p[i] == only || with)) PUSH(m, open, ((Visit){(uint32_t)x, stem, 0, thing_of.p[i]}));
    }
    if (!many(scenes)) return NO(r, "it has no scene");
    while (open.n) {
        const Visit v = open.p[--open.n];
        if (seen.p[v.node]) return NO(r, "its nodes are no tree");
        if (v.deep > DEEP) return NO(r, "its nodes are more than %d deep", DEEP);
        seen.p[v.node] = 1;
        const Tree *n = r->nodes->p[v.node].is, *under = jot_get(n, "children");
        const Xf own = placed(n), at = xf_after(&v.at, &own), here = turned(&at);
        const uint64_t which = whole_or(jot_get(n, "mesh"), UINT64_MAX);
        const Tree *mesh = nth(r->meshes, which);
        const char *name = called(m, n), *of_mesh = called(m, mesh);
        for (size_t i = many(under); i--;) { const uint64_t x = whole_or(under->p[i].is, UINT64_MAX); if (x < nodes) PUSH(m, open, ((Visit){(uint32_t)x, at, v.deep + 1, v.thing})); }
        t->cameras += !jot_none(jot_get(n, "camera"));
        const bool lamp = !jot_none(jot_get(jot_get(n, "extensions"), "KHR_lights_punctual"));
        t->lights += lamp;
        if (mesh->kind != JSON_OBJECT) {
            // An empty one at the end of its branch, with a name somebody gave it, marks a place.
            const bool socket = name && !strncmp(name, "SOCKET_", 7);
            if (name && !many(under) && !bone.p[v.node] && !lamp && jot_none(jot_get(n, "camera")) && (socket || !ready_plain_name(name))) PUSH(to, t->spots, ((ReadySpot){jot_fmt(to, "%s", socket ? name + 7 : name), here, socket}));
            continue;
        }
        const Tree *prims = jot_get(mesh, "primitives");
        if (is_hull(name) || is_hull(of_mesh)) {
            Whole w = {.sets = 0};
            for (size_t k = 0; k < many(prims); k++) if (!surface(r, prims->p[k].is, &here, &w)) return false;
            V3s p = {0};
            for (size_t k = 0; k < w.tris.n; k++) for (int c = 0; c < 3; c++) PUSH(to, p, AT(w.at, w.tris.p[k].v[c]));
            if (p.n) PUSH(to, t->hulls, ((ReadyOwn){jot_fmt(to, "%s", is_hull(name) ? name : of_mesh), p}));
            continue;
        }
        int far = lod.p[v.node] ? lod.p[v.node] : far_of(name);
        if (!far) far = far_of(of_mesh);
        if (!far) { t->meshes++; if (!jot_none(jot_get(n, "skin"))) t->moves = true; }
        if (!names[far]) names[far] = of_mesh && !ready_plain_name(of_mesh) ? of_mesh : name ? name : of_mesh;
        for (size_t k = 0; k < many(prims); k++) {
            const size_t shapes = many(jot_get(prims->p[k].is, "targets"));
            if (shapes > t->shapes) t->shapes = shapes;
            const size_t from = all[far].at.n, tris = all[far].tris.n;
            if (!surface(r, prims->p[k].is, &here, &all[far])) return false;
            if (v.thing == READY_BARE || far) continue;
            ReadyThing *q = &AT(t->things, v.thing);
            for (size_t p = from; p < all[far].at.n; p++) for (int c = 0; c < 3; c++) { q->box.lo.c[c] = leastf(q->box.lo.c[c], all[far].at.p[p].c[c]); q->box.hi.c[c] = mostf(q->box.hi.c[c], all[far].at.p[p].c[c]); }
            q->tris += all[far].tris.n - tris;
        }
    }
    // Sparser versions that are not in the scene hang on nothing: their nodes are only named by the first.
    for (size_t i = 0; i < nodes; i++) if (lod.p[i] && !seen.p[i]) {
        const Tree *n = r->nodes->p[i].is, *mesh = nth(r->meshes, whole_or(jot_get(n, "mesh"), UINT64_MAX)), *prims = jot_get(mesh, "primitives");
        const Xf own = placed(n), here = turned(&own);
        for (size_t k = 0; k < many(prims); k++) if (!surface(r, prims->p[k].is, &here, &all[lod.p[i]])) return false;
    }
    if (!all[0].tris.n) return NO(r, "it holds no triangles that are seen");
    t->moves |= t->clips > 0 || t->shapes > 0;
    if (names[0]) t->name = jot_fmt(to, "%s", names[0]);
    t->body = meshed(to, m, &all[0], threads);
    if (!faces_of(&t->body)) return NO(r, "its triangles are all of no size");
    for (int k = 1; k < 10; k++) if (all[k].tris.n) PUSH(to, t->far, ((ReadyFar){jot_fmt(to, "LOD%d", k), meshed(to, m, &all[k], threads)}));
    return true;
}
const char *ready_read(Mem *m, const uint8_t *file, size_t n, size_t only, unsigned threads, ReadyModel *out) {
    JsonWrong w;
    *out = (ReadyModel){0};
    if (n < 20 || memcmp(file, "glTF", 4)) return "it is no .glb";
    const size_t long_ = slim_u32(file + 12);
    if (long_ > n - 20) return "it is cut short";
    out->doc = jot_read(m, (Text){(const char *)file + 20, long_}, &w);
    if (!out->doc || out->doc->kind != JSON_OBJECT) return "its JSON is broken";
    if (n - 20 - long_ >= 8) { const size_t says = slim_u32(file + 20 + long_), there = n - 28 - long_; out->bin = file + 28 + long_; out->bin_n = says < there ? says : there; }
    Mem own;
    mem_open(&own);
    Taken r = {.m = &own, .t = out, .nodes = jot_get(out->doc, "nodes"), .meshes = jot_get(out->doc, "meshes"), .accessors = jot_get(out->doc, "accessors"), .views = jot_get(out->doc, "bufferViews")};
    const char *why = read_in(&r, m, only, threads) ? NULL : jot_fmt(m, "%s", r.why);
    mem_close(&own);
    return why;
}

/// Turned and moved, with all that says a direction.
static void body_moved(Mem *m, Mesh *o, const Xf *by) {
    double ways[3][3];
    xf_ways(by, ways);
    for (size_t i = 0; i < o->at.n; i++) o->at.p[i] = xf_point(by, o->at.p[i]);
    (void)m;
    for (int k = 0; k < 2; k++) {
        Layer *l = mesh_layer(o, k ? "tan" : "normal");
        for (size_t i = 0; l && i < l->data.v3.n; i++) {
            const D3 q = wide(l->data.v3.p[i]);
            D3 w;
            for (int a = 0; a < 3; a++) w.c[a] = k ? by->m[a][0] * q.c[0] + by->m[a][1] * q.c[1] + by->m[a][2] * q.c[2] : ways[a][0] * q.c[0] + ways[a][1] * q.c[1] + ways[a][2] * q.c[2];
            const double n = dlen(w);
            l->data.v3.p[i] = n > 0. ? v3((float)(w.c[0] / n), (float)(w.c[1] / n), (float)(w.c[2] / n)) : v3(0.f, 0.f, 0.f);
        }
    }
}
void ready_moved(Mem *m, ReadyModel *t, const Xf *by) {
    body_moved(m, &t->body, by);
    for (size_t i = 0; i < t->far.n; i++) body_moved(m, &t->far.p[i].body, by);
    for (size_t i = 0; i < t->hulls.n; i++) for (size_t k = 0; k < t->hulls.p[i].at.n; k++) t->hulls.p[i].at.p[k] = xf_point(by, t->hulls.p[i].at.p[k]);
    for (size_t i = 0; i < t->spots.n; i++) t->spots.p[i].at = xf_after(by, &t->spots.p[i].at);
}

// ---- written again
typedef struct { Mem *m; Tree *doc, *views, *says, *nodes, *meshes; Bytes bin; } File;
#define WHOLE(f, x) jot_whole((f)->m, (int64_t)(x))
static size_t view(File *f, const void *p, size_t n, int target) {
    while (f->bin.n % 4) PUSH(f->m, f->bin, 0);
    Tree *v = jot_object(f->m);
    SET(f->m, v, "buffer", WHOLE(f, 0));
    SET(f->m, v, "byteOffset", WHOLE(f, f->bin.n));
    SET(f->m, v, "byteLength", WHOLE(f, n));
    if (target) SET(f->m, v, "target", WHOLE(f, target));
    bytes_put(f->m, &f->bin, p, n);
    jot_push(f->m, f->views, v);
    return f->views->n - 1;
}
static Tree *says(File *f, size_t at, int kind, size_t count, const char *type) {
    Tree *a = jot_object(f->m);
    SET(f->m, a, "bufferView", WHOLE(f, at));
    SET(f->m, a, "componentType", WHOLE(f, kind));
    SET(f->m, a, "count", WHOLE(f, count));
    SET(f->m, a, "type", jot_words(f->m, jot_t(type)));
    jot_push(f->m, f->says, a);
    return a;
}
static Tree *floats(File *f, const Floats *l, size_t each, bool ends) {
    static const char *const TYPE[5] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
    Tree *a = says(f, view(f, l->p, l->n * 4, 34962), 5126, l->n / each, TYPE[each]);
    if (ends && l->n) for (int high = 0; high < 2; high++) {
        float far[4];
        for (size_t k = 0; k < each; k++) { far[k] = l->p[k]; for (size_t i = k; i < l->n; i += each) far[k] = high ? mostf(far[k], l->p[i]) : leastf(far[k], l->p[i]); }
        SET(f->m, a, high ? "max" : "min", jot_reals32(f->m, far, each));
    }
    return WHOLE(f, f->says->n - 1);
}
static Tree *corners_in(File *f, const Ids *l, size_t points) {
    if (points > 65535) { (void)says(f, view(f, l->p, l->n * 4, 34963), 5125, l->n, "SCALAR"); return WHOLE(f, f->says->n - 1); }
    Bytes b = {0};
    for (size_t i = 0; i < l->n; i++) { PUSH(f->m, b, (uint8_t)l->p[i]); PUSH(f->m, b, (uint8_t)(l->p[i] >> 8)); }
    (void)says(f, view(f, b.p, b.n, 34963), 5123, l->n, "SCALAR");
    return WHOLE(f, f->says->n - 1);
}
static Tree *named(File *f, const char *name) { Tree *t = jot_object(f->m); SET(f->m, t, "name", jot_words(f->m, jot_t(name))); return t; }
static const Data *layer_of(const Mesh *b, const char *name) { const Layer *l = mesh_layer(b, name); return l ? &l->data : NULL; }
/// A body as a mesh, a surface for each of its materials; which mesh it is.
static size_t mesh_in(File *f, const Mesh *b, const char *name) {
    Mem *m = f->m;
    enum { MOST_SETS = READY_SETS + 1 };
    const Data *way = layer_of(b, "normal"), *tan = layer_of(b, "tan"), *hand = layer_of(b, "tan_w"), *color = layer_of(b, "color"), *alpha = layer_of(b, "alpha"), *mat = layer_of(b, "mat"), *uv[MOST_SETS];
    int sets = 0;
    for (int s = 0; s < READY_SETS; s++) if ((uv[sets] = layer_of(b, SETS[s]))) sets++;
    if ((uv[sets] = layer_of(b, "light"))) sets++;
    const size_t faces = faces_of(b), corners = b->corners.n;
    size_t most_ = 0;
    bool bare = false;
    for (size_t t = 0; t < faces; t++) { const uint32_t w = AT(mat->u32, t); if (w == READY_BARE) bare = true; else if (w >= most_) most_ = w + 1; }
    // Colours that are whole parts of 255 stay so.
    bool eight = true;
    for (size_t c = 0; color && c < corners && eight; c++) for (int k = 0; k < 4 && eight; k++) { const float x = (k < 3 ? color->v3.p[c].c[k] : alpha->f32.p[c]) * 255.f; eight = fabsf(x - roundf(x)) < 2e-3f; }
    Tree *mesh = named(f, name), *prims = jot_list(m);
    Ids head = {0};
    SIZED(m, head, b->at.n);
    for (size_t slot = 0; slot < most_ + bare; slot++) {
        const uint32_t is = slot < most_ ? (uint32_t)slot : READY_BARE;
        Ids from = {0}, next = {0}, out = {0};                              // of each point that is written: a corner that has it, and the next one at its place
        FILL(head, UINT32_MAX);
        for (size_t t = 0; t < faces; t++) if (AT(mat->u32, t) == is) for (size_t c = t * 3; c < t * 3 + 3; c++) {
            const uint32_t v = AT(b->corners, c);
            uint32_t id = AT(head, v);
            for (; id != UINT32_MAX; id = next.p[id]) {
                const size_t o = from.p[id];
                bool same = (!way || !memcmp(&way->v3.p[o], &way->v3.p[c], sizeof(V3))) && (!tan || (!memcmp(&tan->v3.p[o], &tan->v3.p[c], sizeof(V3)) && hand->f32.p[o] == hand->f32.p[c])) && (!color || (!memcmp(&color->v3.p[o], &color->v3.p[c], sizeof(V3)) && alpha->f32.p[o] == alpha->f32.p[c]));
                for (int s = 0; s < sets && same; s++) same = !memcmp(&uv[s]->v2.p[o], &uv[s]->v2.p[c], sizeof(V2));
                if (same) break;
            }
            if (id == UINT32_MAX) { id = (uint32_t)from.n; PUSH(m, from, (uint32_t)c); PUSH(m, next, head.p[v]); head.p[v] = id; }
            PUSH(m, out, id);
        }
        if (!out.n) continue;
        Tree *a = jot_object(m), *p = jot_object(m);
        Floats l = {0};
        for (size_t i = 0; i < from.n; i++) { float q[3]; lying(AT(b->at, AT(b->corners, from.p[i])), q); for (int k = 0; k < 3; k++) PUSH(m, l, q[k]); }
        SET(m, a, "POSITION", floats(f, &l, 3, true));
        if (way) { l.n = 0; for (size_t i = 0; i < from.n; i++) { float q[3]; lying(AT(way->v3, from.p[i]), q); for (int k = 0; k < 3; k++) PUSH(m, l, q[k]); } SET(m, a, "NORMAL", floats(f, &l, 3, false)); }
        if (tan) { l.n = 0; for (size_t i = 0; i < from.n; i++) { float q[3]; lying(AT(tan->v3, from.p[i]), q); for (int k = 0; k < 3; k++) PUSH(m, l, q[k]); PUSH(m, l, AT(hand->f32, from.p[i])); } SET(m, a, "TANGENT", floats(f, &l, 4, false)); }
        for (int s = 0; s < sets; s++) { l.n = 0; for (size_t i = 0; i < from.n; i++) for (int k = 0; k < 2; k++) PUSH(m, l, AT(uv[s]->v2, from.p[i]).c[k]); SET(m, a, jot_fmt(m, "TEXCOORD_%d", s), floats(f, &l, 2, false)); }
        if (color) {
            Bytes c = {0};
            for (size_t i = 0; i < from.n; i++) for (int k = 0; k < 4; k++) {
                const float x = withinf(k < 3 ? AT(color->v3, from.p[i]).c[k] : AT(alpha->f32, from.p[i]), 0.f, 1.f);
                const uint32_t y = (uint32_t)(x * (eight ? 255.f : 65535.f) + .5f);
                PUSH(m, c, (uint8_t)y);
                if (!eight) PUSH(m, c, (uint8_t)(y >> 8));
            }
            Tree *how = says(f, view(f, c.p, c.n, 34962), eight ? 5121 : 5123, from.n, "VEC4");
            SET(m, how, "normalized", jot_bool(m, true));
            SET(m, a, "COLOR_0", WHOLE(f, f->says->n - 1));
        }
        SET(m, p, "attributes", a);
        SET(m, p, "indices", corners_in(f, &out, from.n));
        if (is != READY_BARE) SET(m, p, "material", WHOLE(f, is));
        jot_push(m, prims, p);
    }
    SET(m, mesh, "primitives", prims);
    jot_push(m, f->meshes, mesh);
    return f->meshes->n - 1;
}
static void hull_in(File *f, const ReadyHull *h, const char *name, bool worn, Tree *scene) {
    Mem *m = f->m;
    Floats l = {0};
    Ids c = {0};
    Tree *a = jot_object(m), *p = jot_object(m), *prims = jot_list(m), *mesh = named(f, name), *n = named(f, name);
    for (size_t i = 0; i < h->at.n; i++) { float q[3]; lying(h->at.p[i], q); for (int k = 0; k < 3; k++) PUSH(m, l, q[k]); }
    for (size_t i = 0; i < h->tris.n; i++) for (int k = 0; k < 3; k++) PUSH(m, c, h->tris.p[i].v[k]);
    SET(m, a, "POSITION", floats(f, &l, 3, true));
    // A material and UVs as this tool's other hulls have them: an importer warns of a surface with none.
    if (worn) { l.n = 0; for (size_t i = 0; i < h->at.n * 2; i++) PUSH(m, l, 0.f); SET(m, a, "TEXCOORD_0", floats(f, &l, 2, false)); }
    SET(m, p, "attributes", a);
    SET(m, p, "indices", corners_in(f, &c, h->at.n));
    if (worn) SET(m, p, "material", WHOLE(f, 0));
    jot_push(m, prims, p);
    SET(m, mesh, "primitives", prims);
    SET(m, n, "mesh", WHOLE(f, f->meshes->n));
    jot_push(m, f->meshes, mesh);
    jot_push(m, scene, WHOLE(f, f->nodes->n));
    jot_push(m, f->nodes, n);
}
/// A turn as four numbers, what is mirrored or leans left out.
static void turn_of(const Xf *x, double q[4]) {
    D3 a = d3(x->m[0][0], x->m[1][0], x->m[2][0]), b = d3(x->m[0][1], x->m[1][1], x->m[2][1]);
    const double la = dlen(a);
    q[0] = q[1] = q[2] = 0.; q[3] = 1.;
    if (!(la > 0.)) return;
    a = dmul(a, 1. / la);
    b = dsub(b, dmul(a, ddot(a, b)));
    const double lb = dlen(b);
    if (!(lb > 0.)) return;
    b = dmul(b, 1. / lb);
    const D3 c = dcross(a, b);
    const double r[3][3] = {{a.c[0], b.c[0], c.c[0]}, {a.c[1], b.c[1], c.c[1]}, {a.c[2], b.c[2], c.c[2]}}, trace = r[0][0] + r[1][1] + r[2][2];
    if (trace > 0.) { const double s = sqrt(trace + 1.) * 2.; q[3] = s / 4.; q[0] = (r[2][1] - r[1][2]) / s; q[1] = (r[0][2] - r[2][0]) / s; q[2] = (r[1][0] - r[0][1]) / s; return; }
    int i = r[1][1] > r[0][0] ? 1 : 0;
    if (r[2][2] > r[i][i]) i = 2;
    const int j = (i + 1) % 3, k = (i + 2) % 3;
    const double s = sqrt(most(1. + r[i][i] - r[j][j] - r[k][k], 1e-20)) * 2.;
    q[3] = (r[k][j] - r[j][k]) / s; q[i] = s / 4.; q[j] = (r[j][i] + r[i][j]) / s; q[k] = (r[k][i] + r[i][k]) / s;
}
static Tree *reals(Mem *m, const double *p, size_t n) { Tree *l = jot_list(m); for (size_t i = 0; i < n; i++) jot_push(m, l, jot_real(m, round(p[i] * 1e6) / 1e6 + 0.)); return l; }
/// It hangs on the mesh: beside it Unreal sees none in a file of more than one mesh, and a hull is one.
static void socket_in(File *f, const ReadySpot *s, Tree *under) {
    Tree *n = named(f, jot_fmt(f->m, "SOCKET_%s", s->name));
    double q[4];
    turn_of(&s->at, q);
    const double at[3] = {s->at.m[0][3], s->at.m[2][3], -s->at.m[1][3]}, turn[4] = {q[0], q[2], -q[1], q[3]};
    SET(f->m, n, "translation", reals(f->m, at, 3));
    SET(f->m, n, "rotation", reals(f->m, turn, 4));
    jot_push(f->m, under, WHOLE(f, f->nodes->n));
    jot_push(f->m, f->nodes, n);
}
static void pictures_in(File *f, const ReadyPics *pics) {
    Tree *l = jot_list(f->m);
    for (size_t i = 0; i < pics->n; i++) {
        const ReadyPic *p = &pics->p[i];
        Tree *t = jot_object(f->m);
        if (p->name) SET(f->m, t, "name", jot_words(f->m, jot_t(p->name)));
        SET(f->m, t, "mimeType", jot_words(f->m, jot_t(p->mime)));
        SET(f->m, t, "bufferView", WHOLE(f, view(f, p->p, p->n, 0)));
        jot_push(f->m, l, t);
    }
    if (l->n) SET(f->m, f->doc, "images", l); else jot_drop(f->doc, "images");
}
/// Only what is still named of the extensions a file says it uses.
static bool names_it(const Tree *t, Text key) {
    if (t->kind == JSON_OBJECT) for (size_t i = 0; i < t->n; i++) if (jot_alike(t->p[i].key, key) || names_it(t->p[i].is, key)) return true;
    if (t->kind == JSON_LIST) for (size_t i = 0; i < t->n; i++) if (names_it(t->p[i].is, key)) return true;
    return false;
}
/// Each extension something in it has, where the list has it not.
static void extensions_of(Mem *m, const Tree *t, Tree *to) {
    for (size_t i = 0; (t->kind == JSON_OBJECT || t->kind == JSON_LIST) && i < t->n; i++) {
        const Tree *is = t->p[i].is;
        for (size_t k = 0; t->kind == JSON_OBJECT && is->kind == JSON_OBJECT && jot_alike(t->p[i].key, jot_t("extensions")) && k < is->n; k++) { bool had = false; for (size_t q = 0; q < to->n && !had; q++) had = jot_is(to->p[q].is, jot_word_of(m, is->p[k].key)); if (!had) jot_push(m, to, jot_words(m, is->p[k].key)); }
        if (t->kind == JSON_LIST || !jot_alike(t->p[i].key, jot_t("extras"))) extensions_of(m, is, to);
    }
}
static void extended(File *f) {
    static const char *const LISTS[2] = {"extensionsUsed", "extensionsRequired"}, *const IN[6] = {"materials", "textures", "nodes", "meshes", "extensions", "accessors"};
    for (int k = 0; k < 2; k++) {
        const Tree *was = jot_get(f->doc, LISTS[k]);
        Tree *l = jot_list(f->m);
        for (size_t i = 0; i < many(was); i++) { Text t; bool is = false; if (!jot_word(was->p[i].is, &t)) continue; for (int q = 0; q < 6; q++) is |= names_it(jot_get(f->doc, IN[q]), t); if (is) jot_push(f->m, l, was->p[i].is); }
        if (!k) for (int q = 0; q < 2; q++) extensions_of(f->m, jot_get(f->doc, IN[q]), l);
        if (l->n) SET(f->m, f->doc, LISTS[k], l); else jot_drop(f->doc, LISTS[k]);
    }
}
static void signed_(File *f) {
    Tree *a = jot_there(f->doc, "asset");
    if (!a || a->kind != JSON_OBJECT) { a = jot_object(f->m); SET(f->m, f->doc, "asset", a); }
    SET(f->m, a, "version", jot_words(f->m, jot_t("2.0")));
    SET(f->m, a, "generator", jot_words(f->m, jot_t("ready, by relay-art")));
}
const char *ready_written(Mem *to, const ReadyModel *t, const char *name, const ReadyHulls *hulls, const ReadySpots *sockets, const ReadyPics *pics, Bytes *out) {
    Mem own;
    mem_open(&own);
    File f = {.m = &own, .doc = jot_copy(&own, t->doc)};
    f.views = jot_list(&own);
    f.says = jot_list(&own);
    f.nodes = jot_list(&own);
    f.meshes = jot_list(&own);
    if (!t->moves) {
        static const char *const GONE[] = {"cameras", "animations", "skins", "extensions"};
        Tree *scene = jot_list(&own), *scenes = jot_list(&own), *one = jot_object(&own), *n = named(&f, name), *under = jot_list(&own);
        const bool worn = many(jot_get(f.doc, "materials")) > 0;
        for (size_t i = 0; i < 4; i++) jot_drop(f.doc, GONE[i]);
        SET(&own, n, "mesh", WHOLE(&f, mesh_in(&f, &t->body, name)));
        jot_push(&own, scene, WHOLE(&f, 0));
        jot_push(&own, f.nodes, n);
        for (size_t i = 0; i < hulls->n; i++) hull_in(&f, &hulls->p[i], jot_fmt(&own, "UCX_%s_%02zu", name, i), worn, scene);
        for (size_t i = 0; i < sockets->n; i++) socket_in(&f, &sockets->p[i], under);
        if (under->n) SET(&own, n, "children", under);
        for (size_t i = 0; i < t->far.n; i++) {
            const char *far = jot_fmt(&own, "%s_%s", name, t->far.p[i].name);
            Tree *q = named(&f, far);
            SET(&own, q, "mesh", WHOLE(&f, mesh_in(&f, &t->far.p[i].body, far)));
            jot_push(&own, scene, WHOLE(&f, f.nodes->n));
            jot_push(&own, f.nodes, q);
        }
        SET(&own, one, "nodes", scene);
        jot_push(&own, scenes, one);
        SET(&own, f.doc, "scene", WHOLE(&f, 0));
        SET(&own, f.doc, "scenes", scenes);
        SET(&own, f.doc, "nodes", f.nodes);
        SET(&own, f.doc, "meshes", f.meshes);
        SET(&own, f.doc, "accessors", f.says);
    } else {
        // What moves keeps all its numbers as they are; only its pictures and what is said of them is new.
        Tree *all = jot_there(f.doc, "accessors");
        const Tree *views = jot_get(f.doc, "bufferViews");
        Ids became = {0};
        SIZED(&own, became, many(views));
        FILL(became, UINT32_MAX);
        for (size_t i = 0; all && i < many(all); i++) {
            uint64_t v;
            if (!jot_u64(jot_get(all->p[i].is, "bufferView"), &v) || v >= many(views)) continue;
            if (became.p[v] == UINT32_MAX) {
                const Tree *w = views->p[v].is;
                const uint64_t from = whole_or(jot_get(w, "byteOffset"), 0), n = whole_or(jot_get(w, "byteLength"), 0);
                if (from > t->bin_n || n > t->bin_n - from) { mem_close(&own); return "it is cut short"; }
                Tree *q = jot_copy(&own, w);
                became.p[v] = (uint32_t)view(&f, t->bin + from, (size_t)n, 0);
                SET(&own, q, "buffer", WHOLE(&f, 0));
                SET(&own, q, "byteOffset", jot_copy(&own, jot_get(f.views->p[became.p[v]].is, "byteOffset")));
                f.views->p[became.p[v]].is = q;
            }
            SET(&own, all->p[i].is, "bufferView", WHOLE(&f, became.p[v]));
        }
    }
    pictures_in(&f, pics);
    SET(&own, f.doc, "bufferViews", f.views);
    static const char *const LISTS[] = {"materials", "textures", "samplers"};
    for (size_t i = 0; i < 3; i++) if (!many(jot_get(f.doc, LISTS[i]))) jot_drop(f.doc, LISTS[i]);
    extended(&f);
    signed_(&f);
    while (f.bin.n % 4) PUSH(&own, f.bin, 0);
    Tree *b = jot_object(&own), *l = jot_list(&own);
    SET(&own, b, "byteLength", WHOLE(&f, f.bin.n));
    jot_push(&own, l, b);
    SET(&own, f.doc, "buffers", l);
    const char *why = probe_bound(to, f.doc, &f.bin, out);
    mem_close(&own);
    return why;
}
