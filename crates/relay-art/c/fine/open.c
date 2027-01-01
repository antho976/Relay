// See open.h. Whoever made the file may mean ill: each number is looked at before it is a place.
#include "fine/open.h"
#include <stdarg.h>
#include <stdio.h>

bool weft_no(FineFile *f, const char *how, ...) {
    char b[400];
    va_list l;
    if (f->why) return false;
    va_start(l, how);
    vsnprintf(b, sizeof b, how, l);
    va_end(l);
    f->why = jot_fmt(f->m, "%s", b);
    return false;
}
size_t weft_many(const Tree *t) { return t && t->kind == JSON_LIST ? t->n : 0; }
static Tree *nth(const Tree *t, uint64_t i) { return i < weft_many(t) ? t->p[i].is : NULL; }
static Tree *there(Tree *t, const char *key) { return t && t->kind == JSON_OBJECT ? jot_there(t, key) : NULL; }
static uint64_t whole_or(const Tree *t, uint64_t other) { uint64_t x; return t && jot_u64(t, &x) ? x : other; }
Tree *weft_list(FineFile *f, const char *key) {
    Tree *l = there(f->doc, key);
    if (!l || l->kind != JSON_LIST) { l = jot_list(f->m); jot_set(f->m, f->doc, key, l); }
    return l;
}
Tree *weft_in(FineFile *f, Tree *of, const char *key) {
    Tree *o = there(of, key);
    if (!o || o->kind != JSON_OBJECT) { o = jot_object(f->m); jot_set(f->m, of, key, o); }
    return o;
}
const char *weft_called(FineFile *f, const Tree *t, const char *other) { Text w; return t && jot_word(jot_get(t, "name"), &w) && w.n ? jot_word_of(f->m, w) : other; }

/// Where an accessor's numbers lie. `kind`: 5126 for floats, 0 for any whole ones.
typedef struct { const uint8_t *p; size_t count, stride, each; uint32_t kind; } Lies;
static bool lies(FineFile *f, uint64_t which, size_t each, Lies *o) {
    static const char *const TYPE[] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
    Tree *a = nth(there(f->doc, "accessors"), which), *v = a ? nth(there(f->doc, "bufferViews"), whole_or(jot_get(a, "bufferView"), UINT64_MAX)) : NULL;
    if (!a || a->kind != JSON_OBJECT || !v || v->kind != JSON_OBJECT || !jot_none(jot_get(a, "sparse")) || each > 4 || !jot_is(jot_get(a, "type"), TYPE[each]) || whole_or(jot_get(v, "buffer"), 1)) return weft_no(f, "its numbers are packed or lie elsewhere: export it as one plain .glb");
    o->kind = (uint32_t)whole_or(jot_get(a, "componentType"), 0);
    const size_t wide_ = o->kind == 5126 || o->kind == 5125 ? 4 : o->kind == 5123 ? 2 : o->kind == 5121 ? 1 : 0;
    if (!wide_ || (each > 1) != (o->kind == 5126)) return weft_no(f, "its numbers are packed: export it without quantizing");
    const uint64_t off = whole_or(jot_get(v, "byteOffset"), 0), long_ = whole_or(jot_get(v, "byteLength"), 0), in = whole_or(jot_get(a, "byteOffset"), 0), count = whole_or(jot_get(a, "count"), 0);
    o->each = each; o->count = count; o->stride = whole_or(jot_get(v, "byteStride"), 0);
    if (!o->stride) o->stride = each * wide_;
    if (off > f->bin.n || long_ > f->bin.n - off || in > long_ || o->stride > 4096 || o->stride < each * wide_ || count > long_ || (count && (count - 1) * o->stride + each * wide_ > long_ - in)) return weft_no(f, "it is cut short");
    // Several surfaces may have the same ones, and a small file thousands that have the same thousands.
    if ((f->read += count * each) > 24000000 + 16 * f->bin.n) return weft_no(f, "it says the same numbers over and over: more than are read");
    o->p = f->bin.p + off + in;
    return true;
}
static float float_at(const Lies *l, size_t i, size_t k) { float x; memcpy(&x, l->p + i * l->stride + k * 4, 4); return isfinite(x) ? withinf(x, -1e6f, 1e6f) : 0.f; }
static uint32_t whole_at(const Lies *l, size_t i) {
    const uint8_t *p = l->p + i * l->stride;
    uint32_t x = 0;
    memcpy(&x, p, l->kind == 5125 ? 4 : l->kind == 5123 ? 2 : 1);
    return x;
}

static double real_at(const Tree *l, size_t i, double other) { double x; return jot_f64(jot_at(l, i), &x) && fabs(x) < 1e9 ? x : other; }
static Xf node_xf(const Tree *n) {
    Xf o = xf_none();
    const Tree *mat = jot_get(n, "matrix"), *t = jot_get(n, "translation"), *r = jot_get(n, "rotation"), *s = jot_get(n, "scale");
    if (weft_many(mat) == 16) { for (size_t c = 0; c < 4; c++) for (size_t k = 0; k < 3; k++) o.m[k][c] = real_at(mat, c * 4 + k, c == k ? 1. : 0.); return o; }
    const double x = real_at(r, 0, 0.), y = real_at(r, 1, 0.), z = real_at(r, 2, 0.), w = real_at(r, 3, 1.);
    const double q[3][3] = {{1. - 2. * (y * y + z * z), 2. * (x * y - z * w), 2. * (x * z + y * w)}, {2. * (x * y + z * w), 1. - 2. * (x * x + z * z), 2. * (y * z - x * w)}, {2. * (x * z - y * w), 2. * (y * z + x * w), 1. - 2. * (x * x + y * y)}};
    for (size_t k = 0; k < 3; k++) { for (size_t c = 0; c < 3; c++) o.m[k][c] = q[k][c] * real_at(s, c, 1.); o.m[k][3] = real_at(t, k, 0.); }
    return o;
}
static V3 z_up(V3 p) { return v3(p.c[0], -p.c[2], p.c[1]); }
LIST(Xf, Places);
typedef struct { uint32_t node; Xf in; } Step;
LIST(Step, Steps);
/// The nodes of its scene, each once, and where each is.
static void stand(FineFile *f, Places *at, Flags *seen) {
    Tree *nodes = there(f->doc, "nodes"), *scene = nth(there(f->doc, "scenes"), whole_or(jot_get(f->doc, "scene"), 0));
    const Tree *roots = scene ? jot_get(scene, "nodes") : NULL;
    const size_t n = weft_many(nodes);
    Steps go = {0};
    Flags below = {0};
    SIZED(f->m, *at, n); SIZED(f->m, *seen, n); SIZED(f->m, below, n);
    FILL(*at, xf_none()); FILL(*seen, 0); FILL(below, 0);
    uint64_t k;
    if (weft_many(roots)) { for (size_t i = 0; i < roots->n; i++) if (jot_u64(roots->p[i].is, &k) && k < n) PUSH(f->m, go, ((Step){(uint32_t)k, xf_none()})); }
    else {
        for (size_t i = 0; i < n; i++) { const Tree *l = jot_get(nodes->p[i].is, "children"); for (size_t c = 0; c < weft_many(l); c++) if (jot_u64(l->p[c].is, &k) && k < n) below.p[k] = 1; }
        for (size_t i = 0; i < n; i++) if (!below.p[i]) PUSH(f->m, go, ((Step){(uint32_t)i, xf_none()}));
    }
    while (go.n) {
        const Step s = go.p[--go.n];
        if (AT(*seen, s.node)) continue;
        AT(*seen, s.node) = 1;
        const Xf own = node_xf(nodes->p[s.node].is);
        AT(*at, s.node) = xf_after(&s.in, &own);
        const Tree *l = jot_get(nodes->p[s.node].is, "children");
        for (size_t c = 0; c < weft_many(l); c++) if (jot_u64(l->p[c].is, &k) && k < n && !AT(*seen, k)) PUSH(f->m, go, ((Step){(uint32_t)k, AT(*at, s.node)}));
    }
}
/// One with bones stands where those have it: by its first, which is right for its size and its way up.
static Xf by_bones(FineFile *f, const Tree *node, const Places *at) {
    Tree *skin = nth(there(f->doc, "skins"), whole_or(jot_get(node, "skin"), UINT64_MAX)), *inv;
    Xf back = xf_none();
    const uint64_t bone = skin ? whole_or(jot_at(jot_get(skin, "joints"), 0), UINT64_MAX) : UINT64_MAX;
    if (bone >= at->n) return back;
    inv = nth(there(f->doc, "accessors"), whole_or(jot_get(skin, "inverseBindMatrices"), UINT64_MAX));
    Tree *v = inv ? nth(there(f->doc, "bufferViews"), whole_or(jot_get(inv, "bufferView"), UINT64_MAX)) : NULL;
    if (v && whole_or(jot_get(inv, "componentType"), 0) == 5126) {
        const uint64_t off = whole_or(jot_get(v, "byteOffset"), 0), in = whole_or(jot_get(inv, "byteOffset"), 0);
        if (off <= f->bin.n && in <= f->bin.n - off && f->bin.n - off - in >= 64) for (size_t c = 0; c < 4; c++) for (size_t k = 0; k < 3; k++) { float x; memcpy(&x, f->bin.p + off + in + (c * 4 + k) * 4, 4); back.m[k][c] = isfinite(x) && fabsf(x) < 1e6f ? (double)x : c == k ? 1. : 0.; }
    }
    return xf_after(&AT(*at, bone), &back);
}
static bool part(FineFile *f, FinePart *o, const Xf *put) {
    Tree *at = there(o->is, "attributes");
    Lies pos, uv, idx;
    uint64_t which;
    if (whole_or(jot_get(o->is, "mode"), 4) != 4) return true;
    if (!at || !jot_u64(jot_get(at, "POSITION"), &which) || !lies(f, which, 3, &pos)) return weft_no(f, "a surface without points");
    if (pos.count > UINT32_MAX / 4) return weft_no(f, "more points than are read");
    const bool over = xf_size(put) < 0.;
    SIZED(f->m, o->at, pos.count);
    for (size_t i = 0; i < pos.count; i++) o->at.p[i] = z_up(xf_point(put, v3(float_at(&pos, i, 0), float_at(&pos, i, 1), float_at(&pos, i, 2))));
    SIZED(f->m, o->uv, pos.count);
    FILL(o->uv, ((V2){{0.f, 0.f}}));
    if (jot_u64(jot_get(at, "TEXCOORD_0"), &which)) {
        if (!lies(f, which, 2, &uv)) return false;
        if (uv.count < pos.count) return weft_no(f, "it is cut short");
        for (size_t i = 0; i < pos.count; i++) o->uv.p[i] = (V2){{float_at(&uv, i, 0), float_at(&uv, i, 1)}};
    }
    const bool said = jot_u64(jot_get(o->is, "indices"), &which);
    if (said && !lies(f, which, 1, &idx)) return false;
    const size_t n = said ? idx.count : pos.count;
    for (size_t i = 0; i + 2 < n; i += 3) {
        Tri t = {{said ? whole_at(&idx, i) : (uint32_t)i, said ? whole_at(&idx, i + 1) : (uint32_t)i + 1, said ? whole_at(&idx, i + 2) : (uint32_t)i + 2}};
        for (int k = 0; k < 3; k++) if (t.v[k] >= pos.count) return weft_no(f, "a face of a point it has not");
        if (over) { const uint32_t v = t.v[1]; t.v[1] = t.v[2]; t.v[2] = v; }
        PUSH(f->m, o->tris, t);
    }
    return true;
}
// What is added goes last in its list: a number past the end, which named nothing, would name that. So such a file is refused.
/// Whether `at`, a number or some of them, names only what is in the list `of`.
static bool in_list(FineFile *f, const Tree *at, const char *of, const char *who) {
    if (!at) return true;
    if (at->kind == JSON_LIST || at->kind == JSON_OBJECT) {
        for (size_t i = 0; i < at->n; i++) if (at->p[i].is->kind != JSON_LIST && at->p[i].is->kind != JSON_OBJECT && !in_list(f, at->p[i].is, of, who)) return false;
        return true;
    }
    uint64_t x;
    if (!jot_u64(at, &x)) return true;
    const size_t many = weft_many(there(f->doc, of));
    return x < many || weft_no(f, "one of its %s names number %llu of its %s, and there are %zu", who, (unsigned long long)x, of, many);
}
static bool textures_in(FineFile *f, Tree *t, int deep) {
    if (deep > 6 || (t->kind != JSON_OBJECT && t->kind != JSON_LIST)) return true;
    if (t->kind == JSON_OBJECT && !in_list(f, there(t, "index"), "textures", "materials")) return false;
    for (size_t i = 0; i < t->n; i++) if (!textures_in(f, t->p[i].is, deep + 1)) return false;
    return true;
}
static bool all_there(FineFile *f) {
    Tree *nodes = there(f->doc, "nodes"), *scenes = there(f->doc, "scenes"), *meshes = there(f->doc, "meshes"), *mats = there(f->doc, "materials");
    for (size_t i = 0; i < weft_many(nodes); i++) if (!in_list(f, there(nodes->p[i].is, "children"), "nodes", "nodes") || !in_list(f, there(nodes->p[i].is, "mesh"), "meshes", "nodes")) return false;
    for (size_t i = 0; i < weft_many(scenes); i++) if (!in_list(f, there(scenes->p[i].is, "nodes"), "nodes", "scenes")) return false;
    for (size_t i = 0; i < weft_many(meshes); i++) {
        Tree *prims = there(meshes->p[i].is, "primitives");
        for (size_t k = 0; k < weft_many(prims); k++) {
            if (!in_list(f, there(prims->p[k].is, "attributes"), "accessors", "meshes") || !in_list(f, there(prims->p[k].is, "indices"), "accessors", "meshes")) return false;
            Tree *targets = there(prims->p[k].is, "targets");
            for (size_t t = 0; t < weft_many(targets); t++) if (!in_list(f, targets->p[t].is, "accessors", "meshes")) return false;
        }
    }
    static const char *const NAMES[][3] = {{"skins", "inverseBindMatrices", "accessors"}, {"skins", "joints", "nodes"}, {"skins", "skeleton", "nodes"}, {"accessors", "bufferView", "bufferViews"}, {"images", "bufferView", "bufferViews"}, {"textures", "source", "images"}, {"textures", "sampler", "samplers"}};
    for (size_t k = 0; k < sizeof NAMES / sizeof *NAMES; k++) {
        Tree *l = there(f->doc, NAMES[k][0]);
        for (size_t i = 0; i < weft_many(l); i++) if (!in_list(f, there(l->p[i].is, NAMES[k][1]), NAMES[k][2], NAMES[k][0])) return false;
    }
    Tree *moves = there(f->doc, "animations");
    for (size_t i = 0; i < weft_many(moves); i++) {
        Tree *l = there(moves->p[i].is, "samplers"), *to = there(moves->p[i].is, "channels");
        for (size_t k = 0; k < weft_many(to); k++) if (!in_list(f, there(there(to->p[k].is, "target"), "node"), "nodes", "animations")) return false;
        for (size_t k = 0; k < weft_many(l); k++) if (!in_list(f, there(l->p[k].is, "input"), "accessors", "animations") || !in_list(f, there(l->p[k].is, "output"), "accessors", "animations")) return false;
    }
    for (size_t i = 0; i < weft_many(mats); i++) if (!textures_in(f, mats->p[i].is, 0)) return false;
    return true;
}
/// What stands for a thing where others bump into it is not seen, by the names Unreal has for it.
static bool hull(const char *name) { return !strncmp(name, "UCX_", 4) || !strncmp(name, "UBX_", 4) || !strncmp(name, "USP_", 4) || !strncmp(name, "UCP_", 4); }
bool weft_open(Mem *m, const uint8_t *glb, size_t n, FineFile *f) {
    JsonWrong w;
    *f = (FineFile){.m = m};
    uint32_t head[5];
    if (n < 20) return weft_no(f, "it is no .glb");
    memcpy(head, glb, 20);
    if (memcmp(glb, "glTF", 4) || head[1] != 2 || head[3] > n - 20 || head[4] != 0x4e4f534a) return weft_no(f, "it is no .glb");
    f->doc = jot_read(m, (Text){(const char *)glb + 20, head[3]}, &w);
    if (!f->doc || f->doc->kind != JSON_OBJECT) return weft_no(f, "its JSON cannot be read");
    const size_t at = 20 + (size_t)head[3];
    if (n - at >= 8) {
        uint32_t long_;
        memcpy(&long_, glb + at, 4);
        const size_t had = long_ < n - at - 8 ? long_ : n - at - 8;
        SIZED(m, f->bin, had);
        copy(f->bin.p, glb + at + 8, had);
    }
    if (!all_there(f)) return false;
    Places put = {0};
    Flags seen = {0}, done = {0};
    stand(f, &put, &seen);
    Tree *nodes = there(f->doc, "nodes"), *meshes = there(f->doc, "meshes");
    SIZED(m, done, weft_many(meshes));
    FILL(done, 0);
    for (size_t i = 0; i < weft_many(nodes); i++) {
        const Tree *node = nodes->p[i].is;
        const uint64_t which = whole_or(jot_get(node, "mesh"), UINT64_MAX);
        Tree *mesh = nth(meshes, which);
        if (!seen.p[i] || !mesh || done.p[which]) continue;
        done.p[which] = 1;
        if (hull(weft_called(f, node, "")) || hull(weft_called(f, mesh, ""))) continue;
        const Xf in = jot_none(jot_get(node, "skin")) ? put.p[i] : by_bones(f, node, &put);
        Tree *prims = there(mesh, "primitives");
        for (size_t k = 0; k < weft_many(prims); k++) {
            FinePart o = {.mesh = which, .prim = k, .mat = (uint32_t)within((double)whole_or(jot_get(prims->p[k].is, "material"), UINT32_MAX), 0., (double)UINT32_MAX), .node = weft_called(f, node, ""), .mesh_name = weft_called(f, mesh, ""), .is = prims->p[k].is};
            if (o.is->kind != JSON_OBJECT) continue;
            // A material that is not there would be the first one made here.
            if (o.mat != UINT32_MAX && o.mat >= weft_many(there(f->doc, "materials"))) return weft_no(f, "%s has material %u, and the file has %zu", o.mesh_name, o.mat, weft_many(there(f->doc, "materials")));
            if (o.mat != UINT32_MAX && nth(there(f->doc, "materials"), o.mat)->kind != JSON_OBJECT) return weft_no(f, "material %u is no material", o.mat);
            if (!part(f, &o, &in)) return false;
            if (o.tris.n) PUSH(m, f->parts, o);
        }
    }
    return f->parts.n || weft_no(f, "it has no surface");
}

// ---- what is new
static size_t view(FineFile *f, const void *p, size_t n, int target) {
    static const uint8_t none[4] = {0};
    if (f->bin.n % 4) bytes_put(f->m, &f->bin, none, 4 - f->bin.n % 4);
    Tree *v = jot_object(f->m), *l = weft_list(f, "bufferViews");
    jot_set(f->m, v, "buffer", jot_whole(f->m, 0));
    jot_set(f->m, v, "byteOffset", jot_whole(f->m, (int64_t)f->bin.n));
    jot_set(f->m, v, "byteLength", jot_whole(f->m, (int64_t)n));
    if (target) jot_set(f->m, v, "target", jot_whole(f->m, target));
    bytes_put(f->m, &f->bin, p, n);
    jot_push(f->m, l, v);
    return l->n - 1;
}
static size_t accessor(FineFile *f, size_t view_, int kind, size_t count, const char *type, Tree **out) {
    Tree *a = jot_object(f->m), *l = weft_list(f, "accessors");
    jot_set(f->m, a, "bufferView", jot_whole(f->m, (int64_t)view_));
    jot_set(f->m, a, "componentType", jot_whole(f->m, kind));
    jot_set(f->m, a, "count", jot_whole(f->m, (int64_t)count));
    jot_set(f->m, a, "type", jot_words(f->m, jot_t(type)));
    jot_push(f->m, l, a);
    if (out) *out = a;
    return l->n - 1;
}
size_t weft_floats(FineFile *f, const float *p, size_t count, int each, bool box) {
    Tree *a;
    const size_t at = accessor(f, view(f, p, count * (size_t)each * 4, 34962), 5126, count, each == 2 ? "VEC2" : "VEC3", &a);
    if (box) {
        float lo[3] = {INFINITY, INFINITY, INFINITY}, hi[3] = {-INFINITY, -INFINITY, -INFINITY};
        for (size_t i = 0; i < count; i++) for (int k = 0; k < 3; k++) { lo[k] = leastf(lo[k], p[i * 3 + (size_t)k]); hi[k] = mostf(hi[k], p[i * 3 + (size_t)k]); }
        jot_set(f->m, a, "min", jot_reals32(f->m, lo, 3));
        jot_set(f->m, a, "max", jot_reals32(f->m, hi, 3));
    }
    return at;
}
size_t weft_whole(FineFile *f, const uint32_t *p, size_t count) { return accessor(f, view(f, p, count * 4, 34963), 5125, count, "SCALAR", NULL); }
size_t weft_picture(FineFile *f, const Bytes *png, const char *name, bool near) {
    Tree *i = jot_object(f->m), *t = jot_object(f->m), *images = weft_list(f, "images"), *textures = weft_list(f, "textures"), *samplers = weft_list(f, "samplers"), *s = jot_object(f->m);
    jot_set(f->m, i, "name", jot_words(f->m, jot_t(name)));
    jot_set(f->m, i, "mimeType", jot_words(f->m, jot_t("image/png")));
    jot_set(f->m, i, "bufferView", jot_whole(f->m, (int64_t)view(f, png->p, png->n, 0)));
    jot_push(f->m, images, i);
    jot_set(f->m, s, "magFilter", jot_whole(f->m, near ? 9728 : 9729));
    jot_set(f->m, s, "minFilter", jot_whole(f->m, near ? 9728 : 9987));
    jot_push(f->m, samplers, s);
    jot_set(f->m, t, "sampler", jot_whole(f->m, (int64_t)samplers->n - 1));
    jot_set(f->m, t, "source", jot_whole(f->m, (int64_t)images->n - 1));
    jot_push(f->m, textures, t);
    return textures->n - 1;
}
