// src/rig/glb.rs, `read`: a `.glb` as a figure. Where the Rust stops at numbers that are not in the file as it says (a point's normal, a
// place cut short), this one refuses it in words.
#include "fig/fig.h"
#include <stdlib.h>

static const Xf UP = {{{1., 0., 0., 0.}, {0., 0., -1., 0.}, {0., 1., 0., 0.}}}, DOWN = {{{1., 0., 0., 0.}, {0., 0., 1., 0.}, {0., -1., 0., 0.}}};
/// A matrix of glTF's space as the same matrix of the figure's.
static Xf as_ours(const Xf *m) { Xf a = xf_after(&UP, m); return xf_after(&a, &DOWN); }
static V3 z_up(const float *p) { return v3(p[0], -p[2], p[1]); }
static Xf matrix(const float *m) { Xf o; for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) o.m[r][c] = (double)m[c * 4 + r]; return o; }

typedef struct { Mem *m; Json doc; const uint8_t *bin; size_t n, whole, read, empty; const char *why; } File;       // read: numbers, in all; empty: those that no byte of it holds
typedef struct { Floats v; size_t each; bool is; } Nums;
static bool no(File *f, const char *why) { f->why = why; return false; }
#define CUT "cut short"
#define ODD "its numbers do not fit each other: a point has fewer than it needs"

static uint32_t u32_of(float x) { return x >= 4294967296.f ? UINT32_MAX : x > 0.f ? (uint32_t)x : 0; }
static uint8_t byte_of(float x) { float b = withinf(x, 0.f, 1.f) * 255.f + 0.5f; return b >= 255.f ? 255 : b > 0.f ? (uint8_t)b : 0; }
static const char *text(File *f, const Json *j, const char *or) {
    if (j->kind != JSON_TEXT) return or;
    char *t = NULL;
    size_t cap = 0;
    t = mem_grow(f->m, t, &cap, j->n + 1, 1);
    copy(t, j->text, j->n);
    return t;
}
static bool is_true(const Json *j) { return j->kind == JSON_TRUE; }
static const Json *path3(const Json *j, const char *a, const char *b, const char *c) { return json_get(json_get(json_get(j, a), b), c); }
static size_t many(const Json *j) { return j->kind == JSON_LIST ? j->n : 0; }

// ---- numbers
static bool view(File *f, uint64_t i, const uint8_t **p, size_t *n) {
    const Json *v = json_at(json_get(&f->doc, "bufferViews"), i);
    uint64_t buffer, off = json_u64_or(json_get(v, "byteOffset"), 0), long_;
    if (!json_u64(json_get(v, "buffer"), &buffer) || buffer || json_get(json_at(json_get(&f->doc, "buffers"), 0), "uri")->kind == JSON_TEXT) return no(f, "its numbers are in another file: export it as one .glb");
    if (!json_u64(json_get(v, "byteLength"), &long_)) return no(f, "a view with no length");
    if (off > f->n || long_ > f->n - off) return no(f, CUT);
    *p = f->bin + off;
    *n = long_;
    return true;
}
static float number(const uint8_t *b, uint64_t kind, bool norm) {
    uint32_t w = b[0];
    if (kind >= 5122) w |= (uint32_t)b[1] << 8;
    if (kind >= 5125) w |= (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
    float x;
    switch (kind) {
        case 5120: x = (float)(int8_t)(uint8_t)w; return norm ? mostf(x / 127.f, -1.f) : x;
        case 5121: return (float)w / (norm ? 255.f : 1.f);
        case 5122: x = (float)(int16_t)(uint16_t)w; return norm ? mostf(x / 32767.f, -1.f) : x;
        case 5123: return (float)w / (norm ? 65535.f : 1.f);
        case 5125: return (float)w;
        default: memcpy(&x, &w, 4); return x;
    }
}
/// So many numbers more. Several meshes may have the same ones, and a small file thousands that have the same thousands.
static bool again(File *f, size_t more) { f->read += more; return f->read <= 250000000 || no(f, "it says the same numbers over and over: more than are read"); }
static bool got(File *f, uint64_t from, uint64_t kind, bool norm, uint64_t off, uint64_t stride, size_t count, size_t n, Floats *out) {
    const uint8_t *p;
    size_t size, wide_;
    if (!view(f, from, &p, &size)) return false;
    if (kind == 5120 || kind == 5121) wide_ = 1; else if (kind == 5122 || kind == 5123) wide_ = 2; else if (kind == 5125 || kind == 5126) wide_ = 4;
    else return no(f, rig_words(f->m, "numbers of kind %llu", (unsigned long long)kind));
    if (!stride) stride = n * wide_;
    // Nothing is made ready for numbers that are not there: a file of a few bytes may say it has millions.
    if (count && (off > size || size - off < wide_)) return no(f, CUT);
    for (size_t e = 0; e < count; e++) for (size_t k = 0; k < n; k++) {
        uint64_t at = off + e * stride + k * wide_;
        if (at > size || size - at < wide_) return no(f, CUT);
        PUSH(f->m, *out, number(p + at, kind, norm));
    }
    return true;
}
static bool has(const Json *j, const char *key) {
    size_t n = strlen(key);
    for (size_t i = 0; j->kind == JSON_OBJECT && i < j->n; i++) if (j->pairs[i].len == n && !memcmp(j->pairs[i].key, key, n)) return true;
    return false;
}
static bool sparse(File *f, const Json *s, uint64_t kind, bool norm, size_t n, Floats *out) {
    uint64_t c = json_u64_or(json_get(s, "count"), 0), a, b;
    const Json *at = json_get(s, "indices"), *by = json_get(s, "values");
    Floats i = {0}, v = {0};
    if (!json_u64(json_get(at, "bufferView"), &a)) return no(f, "sparse");
    if (!got(f, a, json_u64_or(json_get(at, "componentType"), 0), norm, json_u64_or(json_get(at, "byteOffset"), 0), 0, c, 1, &i)) return false;
    if (!json_u64(json_get(by, "bufferView"), &b)) return no(f, "sparse");
    if (!got(f, b, kind, norm, json_u64_or(json_get(by, "byteOffset"), 0), 0, c, n, &v)) return false;
    for (size_t k = 0; k < i.n; k++) {
        size_t to = place((double)AT(i, k));
        if (to >= SIZE_MAX / 32 || (to + 1) * n > out->n) return no(f, "sparse out of range");
        copy(SPAN(*out, to * n, n), SPAN(v, k * n, n), n * sizeof(float));
    }
    return true;
}
/// An accessor's numbers, and how many go together.
static bool floats(File *f, const Json *i, Nums *out) {
    static const struct { const char *is; size_t n; } KIND[] = {{"SCALAR", 1}, {"VEC2", 2}, {"VEC3", 3}, {"VEC4", 4}, {"MAT4", 16}};
    uint64_t at, from;
    *out = (Nums){.is = true};
    if (!json_u64(i, &at)) return no(f, "no accessor");
    const Json *a = json_at(json_get(&f->doc, "accessors"), at), *type = json_get(a, "type");
    for (size_t k = 0; k < 5; k++) if (json_is(type, SPOT(KIND, k).is)) out->each = SPOT(KIND, k).n;
    if (!out->each) return no(f, "an accessor of a kind not read");
    uint64_t count = json_u64_or(json_get(a, "count"), 0), kind = json_u64_or(json_get(a, "componentType"), 0);
    if (count > 50000000 / out->each) return no(f, "too many numbers");
    bool norm = is_true(json_get(a, "normalized"));
    if (!again(f, count * out->each)) return false;
    if (json_u64(json_get(a, "bufferView"), &from)) {
        uint64_t stride = json_u64_or(json_get(json_at(json_get(&f->doc, "bufferViews"), from), "byteStride"), 0);
        if (!got(f, from, kind, norm, json_u64_or(json_get(a, "byteOffset"), 0), stride, count, out->each, &out->v)) return false;
    } else {
        // Each of them is nothing, and a file of a few bytes may say it has millions.
        f->empty += count * out->each;
        if (f->empty > 1000000 + 64 * f->whole) return no(f, "it says it has more numbers than a file of its length could");
        SIZED(f->m, out->v, count * out->each);
        FILL(out->v, 0.f);
    }
    return !has(a, "sparse") || sparse(f, json_get(a, "sparse"), kind, norm, out->each, &out->v);
}
/// Whole numbers past 2^24 do not fit a float: indices are read on their own.
static bool indices(File *f, const Json *i, Ids *out) {
    uint64_t at, kind = 0, from;
    if (!json_u64(i, &at)) return no(f, "no accessor");
    const Json *a = json_at(json_get(&f->doc, "accessors"), at);
    if (!json_u64(json_get(a, "componentType"), &kind) || kind != 5125) {
        Nums n;
        if (!floats(f, i, &n)) return false;
        for (size_t k = 0; k < n.v.n; k++) PUSH(f->m, *out, u32_of(AT(n.v, k)));
        return true;
    }
    if (!json_u64(json_get(a, "bufferView"), &from)) return no(f, "indices with no numbers");
    uint64_t off = json_u64_or(json_get(a, "byteOffset"), 0), count = json_u64_or(json_get(a, "count"), 0);
    const uint8_t *p;
    size_t size;
    if (!view(f, from, &p, &size)) return false;
    if (off > size || count > (size - off) / 4) return no(f, CUT);
    if (!again(f, count)) return false;
    for (size_t k = 0; k < count; k++) { const uint8_t *b = p + off + k * 4; PUSH(f->m, *out, (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24); }
    return true;
}
/// As many numbers as are asked for, or those that `out` has.
static void numbers(const Json *v, float *out, size_t n) {
    if (many(v) != n) return;
    for (size_t k = 0; k < n; k++) { double x = 0.; out[k] = json_f64(json_at(v, k), &x) ? (float)x : 0.f; }
}

// ---- the nodes, each after what it hangs on
typedef struct { Ats joints; Xf put; } Skin;
LIST(Skin, Skins);
typedef struct { size_t node; Words of; } Named;
LIST(Named, Nameds);
typedef struct {
    File f;
    Raw raw;
    const Json *nodes;
    Ats up, order, place;           // of the file's nodes: its parent, those in order, and where each is there
    Pose local;
    RawXfs stand;
    Skins skins;
    Nameds morphs;                  // of nodes: what its morphs are called
} In;
static const Json *listed(const In *in, const char *what) { return json_get(&in->f.doc, what); }
static RawXfs worlds(Mem *m, const In *in, const Pose *local) {
    RawXfs w = {0};
    SIZED(m, w, local->n);
    for (size_t k = 0; k < local->n; k++) {
        size_t p = AT(in->up, AT(in->order, k));
        Xf l = trs_xf(&AT(*local, k));
        AT(w, k) = p == NO_BONE ? l : xf_after(&AT(w, AT(in->place, p)), &l);
    }
    return w;
}
static bool nodes_of(In *in) {
    File *f = &in->f;
    Mem *m = f->m;
    in->nodes = listed(in, "nodes");
    size_t n = many(in->nodes);
    SIZED(m, in->up, n);
    FILL(in->up, NO_BONE);
    SIZED(m, in->place, n);
    for (size_t i = 0; i < n; i++) {
        const Json *kids = json_get(json_at(in->nodes, i), "children");
        for (size_t k = 0; k < many(kids); k++) {
            uint64_t c;
            if (!json_u64(json_at(kids, k), &c)) continue;
            if (c >= n) return no(f, "a node hangs a node it has not");
            AT(in->up, c) = i;
        }
    }
    for (size_t i = 0; i < n; i++) if (AT(in->up, i) == NO_BONE) PUSH(m, in->order, i);
    for (size_t k = 0; k < in->order.n; k++) {
        const Json *kids = json_get(json_at(in->nodes, AT(in->order, k)), "children");
        for (size_t j = 0; j < many(kids); j++) { uint64_t c; if (json_u64(json_at(kids, j), &c)) PUSH(m, in->order, c); }
        if (in->order.n > n) return no(f, "its nodes hang in a ring");
    }
    if (n && !in->order.n) return no(f, "its nodes hang in a ring");
    // What hangs in a ring from nothing is never come to: whoever names it gets the first there is (skins_of), as in the Rust.
    FILL(in->place, 0);
    for (size_t k = 0; k < in->order.n; k++) AT(in->place, AT(in->order, k)) = k;
    // One that two hang comes twice, and may come before what it hangs on.
    for (size_t k = 0; k < in->order.n; k++) { size_t p = AT(in->up, AT(in->order, k)); if (p != NO_BONE && AT(in->place, p) >= k) return no(f, "its nodes hang in a ring"); }
    for (size_t k = 0; k < in->order.n; k++) {
        const Json *x = json_at(in->nodes, AT(in->order, k)), *mat = json_get(x, "matrix");
        Trs t = TRS_HERE;
        if (mat->kind == JSON_LIST) { float v[16] = {0}; numbers(mat, v, 16); Xf w = matrix(v); t = trs_of(&w); }
        else { numbers(json_get(x, "translation"), t.t.c, 3); numbers(json_get(x, "rotation"), t.r.c, 4); numbers(json_get(x, "scale"), t.s.c, 3); }
        PUSH(m, in->local, t);
    }
    in->stand = worlds(m, in, &in->local);
    for (size_t k = 0; k < in->order.n; k++) {
        size_t i = AT(in->order, k), p = AT(in->up, i);
        const Json *name = json_get(json_at(in->nodes, i), "name");
        PUSH(m, in->raw.nodes, (RawNode){.name = name->kind == JSON_TEXT ? text(f, name, "") : rig_words(m, "node_%zu", i), .parent = p == NO_BONE ? NO_BONE : AT(in->place, p), .world = as_ours(&AT(in->stand, k))});
    }
    return true;
}

// ---- its materials and pictures
static bool ends(const JsonPair *p, const char *with) { size_t n = strlen(with); return p->len >= n && !memcmp(p->key + p->len - n, with, n); }
/// An object without what points at pictures.
static Json unpainted(Mem *m, const Json *of) {
    LIST(JsonPair, Pairs);
    Pairs left = {0};
    for (size_t i = 0; i < of->n; i++) if (!ends(&of->pairs[i], "Texture")) PUSH(m, left, of->pairs[i]);
    for (size_t i = 0; i < left.n; i++) { JsonPair *p = &AT(left, i); if (p->is.kind == JSON_OBJECT && p->len == 20 && !memcmp(p->key, "pbrMetallicRoughness", 20)) p->is = unpainted(m, &p->is); }
    return (Json){.kind = JSON_OBJECT, .n = left.n, .pairs = left.p};
}
static void all_of(Mem *m, const Json *l, Jsons *out) { for (size_t i = 0; i < many(l); i++) PUSH(m, *out, *json_at(l, i)); }
static bool looks(In *in) {
    File *f = &in->f;
    Mem *m = f->m;
    FileLook *look = &in->raw.look;
    all_of(m, listed(in, "materials"), &look->materials);
    all_of(m, listed(in, "textures"), &look->textures);
    all_of(m, listed(in, "samplers"), &look->samplers);
    for (size_t i = 0; i < look->materials.n; i++) PUSH(m, in->raw.mats, text(f, json_get(&AT(look->materials, i), "name"), "Material"));
    bool away = false;
    const Json *images = listed(in, "images");
    for (size_t i = 0; i < many(images); i++) {
        const Json *im = json_at(images, i);
        uint64_t v;
        if (json_u64(json_get(im, "bufferView"), &v)) {
            const uint8_t *p;
            Bytes own = {0};
            size_t n;
            // Each image has its bytes to itself, and thousands may name the same ones.
            if (!view(f, v, &p, &n) || !again(f, n / 4)) return false;
            bytes_put(m, &own, p, n);
            PUSH(m, look->images, (FileImage){text(f, json_get(im, "mimeType"), "image/png"), text(f, json_get(im, "name"), ""), own});
        } else if (json_is(json_get(listed(in, "asset"), "generator"), "relay-art")) away = true;       // ours for Godot, whose pictures lie beside it
        else return no(f, rig_words(m, "its pictures are in other files, such as %.80s: export it as one .glb", text(f, json_get(im, "uri"), "one with no name")));
    }
    if (!away) return true;
    PUSH(m, in->raw.notes, "its pictures lie beside it and are not read: art_export for Unreal writes them into the .glb");
    look->textures = (Jsons){0};
    look->images = (FileImages){0};
    for (size_t i = 0; i < look->materials.n; i++) { Json *x = &AT(look->materials, i); if (x->kind == JSON_OBJECT) *x = unpainted(m, x); }
    return true;
}

// ---- the skins: where each bone was, and where that puts the mesh
static bool skins_of(In *in) {
    File *f = &in->f;
    Mem *m = f->m;
    const Json *all = listed(in, "skins");
    for (size_t i = 0; i < many(all); i++) {
        const Json *s = json_at(all, i), *joints = json_get(s, "joints"), *inv = json_get(s, "inverseBindMatrices");
        Skin o = {0};
        for (size_t k = 0; k < many(joints); k++) {
            uint64_t j;
            if (!json_u64(json_at(joints, k), &j)) continue;
            if (j >= in->place.n) return no(f, "a skin of a bone it has not");
            PUSH(m, o.joints, AT(in->place, j));
        }
        RawXfs back = {0};
        if (inv->kind == JSON_NULL) for (size_t k = 0; k < o.joints.n; k++) PUSH(m, back, xf_none());
        else {
            Nums v;
            if (!floats(f, inv, &v)) return false;
            if (v.v.n % 16) return no(f, ODD);
            for (size_t k = 0; k < v.v.n; k += 16) PUSH(m, back, matrix(SPAN(v.v, k, 16)));
        }
        if (back.n < o.joints.n || !o.joints.n) return no(f, "a skin without its bones' places");
        if (!in->raw.nodes.n) return no(f, "its nodes hang in a ring");
        // From the bone nearest the root: the one least likely to have been posed.
        size_t first = 0, known = 0;
        for (size_t k = 1; k < o.joints.n; k++) if (AT(o.joints, k) < AT(o.joints, first)) first = k;
        while (known < o.joints.n && !AT(in->raw.nodes, AT(o.joints, known)).bound) known++;
        if (known < o.joints.n) { Xf b = as_ours(&AT(back, known)); o.put = xf_after(&AT(in->raw.nodes, AT(o.joints, known)).bind, &b); }
        else { Xf w = xf_after(&AT(in->stand, AT(o.joints, first)), &AT(back, first)); o.put = as_ours(&w); }
        for (size_t k = 0; k < o.joints.n; k++) {
            RawNode *x = &AT(in->raw.nodes, AT(o.joints, k));
            x->joint = true;
            if (x->bound) continue;
            Xf b = as_ours(&AT(back, k));
            b = trs_invert(&b);
            x->bind = xf_after(&o.put, &b);
            x->bound = true;
        }
        PUSH(m, in->skins, o);
    }
    return true;
}

// ---- the meshes
static bool maybe(In *in, const Json *at, const char *key, Nums *out) {
    const Json *a = json_get(at, key);
    *out = (Nums){0};
    return a->kind == JSON_NULL || floats(&in->f, a, out);
}
static bool marks(In *in, const Json *prim, const Json *at, Nums *out) {
    Nums a, b;
    uint64_t m;
    if (!maybe(in, at, "TEXCOORD_1", &a) || !maybe(in, at, "TEXCOORD_2", &b)) return false;
    if (!a.is || !b.is || a.each != 2 || b.each != 2) return true;
    if (!json_u64(json_get(prim, "material"), &m) || !is_true(path3(json_at(listed(in, "materials"), m), "extras", "relay", "marks"))) return true;
    *out = (Nums){.is = true, .each = 4};
    for (size_t i = 0; i + 1 < a.v.n && i + 1 < b.v.n; i += 2) { PUSH(in->f.m, out->v, AT(a.v, i)); PUSH(in->f.m, out->v, AT(a.v, i + 1)); PUSH(in->f.m, out->v, AT(b.v, i)); PUSH(in->f.m, out->v, AT(b.v, i + 1)); }
    return true;
}
static bool weighed(In *in, const Json *at, const Skin *skin, RawMesh *out) {
    Mem *m = in->f.m;
    out->skinned = true;
    SIZED(m, out->skin, out->at.n);
    FILL(out->skin, (RawShares){0});
    for (int set = 0; set < 4; set++) {
        Nums j, w;
        if (!maybe(in, at, rig_words(m, "JOINTS_%d", set), &j) || !maybe(in, at, rig_words(m, "WEIGHTS_%d", set), &w)) return false;
        if (!j.is || !w.is) break;
        for (size_t i = 0; i < j.v.n && i < w.v.n && i / 4 < out->at.n; i++) {
            if (!(AT(w.v, i) > 0.f)) continue;
            size_t b = place((double)AT(j.v, i));
            if (b >= skin->joints.n) return no(&in->f, "a point on a bone its skin has not");
            PUSH(m, AT(out->skin, i / 4), (RawShare){AT(skin->joints, b), AT(w.v, i)});
        }
    }
    return true;
}
static Nums *none_short(Nums *n, size_t each, size_t points) { return !n->is || n->v.n >= each * points ? n : NULL; }
static bool corners(In *in, const Json *prim, const Json *at, const Xf *put, const Ids *idx, RawMesh *out) {
    Mem *m = in->f.m;
    Nums nrm, tex, tex2 = {0}, col;
    uint64_t second;
    if (json_u64(path3(json_at(listed(in, "materials"), json_u64_or(json_get(prim, "material"), UINT64_MAX)), "extras", "relay_grain", "texCoord"), &second) && second && second < 8) {
        if (!maybe(in, at, rig_words(m, "TEXCOORD_%u", (unsigned)second), &tex2)) return false;
        if (tex2.each != 2) tex2 = (Nums){0};
    }
    if (!maybe(in, at, "NORMAL", &nrm) || !maybe(in, at, "TEXCOORD_0", &tex) || !maybe(in, at, "COLOR_0", &col)) return false;
    if (!col.is && !marks(in, prim, at, &col)) return false;
    double turn[3][3];
    xf_ways(put, turn);
    bool mirrored = xf_size(put) < 0.;
    // Lists are made as long as the greatest of these. One the file does not name is a material with no name, but not the four thousand millionth.
    const uint64_t named = json_u64_or(json_get(prim, "material"), 0);
    const size_t have = many(listed(in, "materials"));
    if (named >= have && named > 65535) return no(&in->f, rig_words(m, "a surface is of material %llu, and the file has %zu", (unsigned long long)named, have));
    uint32_t mat = (uint32_t)named;
    size_t far = 0;
    for (size_t i = 0; i + 2 < idx->n; i += 3) for (size_t k = 0; k < 3; k++) if (AT(*idx, i + k) >= far) far = AT(*idx, i + k) + (size_t)1;
    if (!none_short(&nrm, 3, far) || !none_short(&tex, 2, far) || !none_short(&tex2, 2, far) || !none_short(&col, col.each, far)) return no(&in->f, ODD);
    for (size_t i = 0; i + 2 < idx->n; i += 3) {
        Tri t = {{AT(*idx, i), AT(*idx, i + 1 + mirrored), AT(*idx, i + 2 - mirrored)}};
        PUSH(m, out->tris, t);
        PUSH(m, out->mat, mat);
        for (int k = 0; k < 3; k++) {
            size_t v = t.v[k];
            if (nrm.is) {
                V3 n = z_up(SPAN(nrm.v, v * 3, 3)), o;
                for (int r = 0; r < 3; r++) o.c[r] = (float)(turn[r][0] * (double)n.c[0] + turn[r][1] * (double)n.c[1] + turn[r][2] * (double)n.c[2]);
                PUSH(m, out->normal, unit(o));
            }
            if (tex.is) PUSH(m, out->uv, (V2){{AT(tex.v, v * 2), 1.f - AT(tex.v, v * 2 + 1)}});
            if (tex2.is) PUSH(m, out->uv2, (V2){{AT(tex2.v, v * 2), 1.f - AT(tex2.v, v * 2 + 1)}});
            if (col.is) {
                Rgba c = {{255, 255, 255, 255}};
                for (size_t q = 0; q < 4 && q < col.each; q++) SPOT(c.c, q) = byte_of(AT(col.v, v * col.each + q));
                PUSH(m, out->color, c);
            }
        }
    }
    return true;
}
static bool morphs_of(In *in, const Json *mesh, const Json *prim, const Xf *put, Words *names, RawMesh *out) {
    Mem *m = in->f.m;
    Xf linear = *put;
    for (int r = 0; r < 3; r++) linear.m[r][3] = 0.;
    const Json *all = json_get(prim, "targets"), *said = json_get(json_get(mesh, "extras"), "targetNames");
    for (size_t k = 0; k < many(all); k++) {
        const Json *word = json_at(said, k), *at = json_get(json_at(all, k), "POSITION");
        Morph o = {.name = word->kind == JSON_TEXT ? text(&in->f, word, "") : rig_words(m, "morph_%zu", k)};
        if (names->n <= k) PUSH(m, *names, o.name);
        if (at->kind != JSON_NULL) {
            Nums d;
            if (!floats(&in->f, at, &d)) return false;
            if (d.v.n % 3) return no(&in->f, ODD);
            for (size_t v = 0; v * 3 < d.v.n; v++) {
                V3 by = xf_point(&linear, z_up(SPAN(d.v, v * 3, 3)));
                if (!(len(by) > 1e-7f)) continue;
                if (v >= out->at.n) return no(&in->f, ODD);
                PUSH(m, o.moves, (Move){(uint32_t)v, by});
            }
        }
        PUSH(m, out->morphs, o);
    }
    return true;
}
/// Surfaces of a file may share one list of points, of which each uses its own: what no triangle of this one has is let go, or it is judged and counted once
/// for each surface.
static void used_only(Mem *m, RawMesh *o) {
    Ids now = {0};
    size_t n = 0;
    SIZED(m, now, o->at.n);
    FILL(now, UINT32_MAX);
    for (size_t i = 0; i < o->tris.n; i++) for (int k = 0; k < 3; k++) AT(now, o->tris.p[i].v[k]) = 0;
    for (size_t v = 0; v < now.n; v++) if (now.p[v] != UINT32_MAX) now.p[v] = (uint32_t)n++;
    if (n == now.n || !n) return;
    for (size_t v = 0; v < now.n; v++) if (now.p[v] != UINT32_MAX) { AT(o->at, now.p[v]) = o->at.p[v]; if (o->skin.n) AT(o->skin, now.p[v]) = AT(o->skin, v); }
    o->at.n = n;
    if (o->skin.n) o->skin.n = n;
    for (size_t i = 0; i < o->tris.n; i++) for (int k = 0; k < 3; k++) o->tris.p[i].v[k] = AT(now, o->tris.p[i].v[k]);
    for (size_t i = 0; i < o->morphs.n; i++) {
        Morph *by = &o->morphs.p[i];
        size_t left = 0;
        for (size_t k = 0; k < by->moves.n; k++) if (AT(now, by->moves.p[k].v) != UINT32_MAX) by->moves.p[left++] = (Move){AT(now, by->moves.p[k].v), by->moves.p[k].by};
        by->moves.n = left;
    }
}
static bool meshes_of(In *in) {
    File *f = &in->f;
    Mem *m = f->m;
    for (size_t k = 0; k < in->order.n; k++) {
        const Json *node = json_at(in->nodes, AT(in->order, k));
        uint64_t mi, si;
        if (!json_u64(json_get(node, "mesh"), &mi)) continue;
        const Json *mesh = json_at(listed(in, "meshes"), mi), *name = json_get(mesh, "name"), *prims = json_get(mesh, "primitives");
        if (name->kind != JSON_TEXT) name = json_get(node, "name");
        if (name->kind == JSON_TEXT && name->n >= 4 && !memcmp(name->text, "UCX_", 4)) continue;
        const Skin *skin = json_u64(json_get(node, "skin"), &si) && si < in->skins.n ? &AT(in->skins, si) : NULL;
        Xf put = skin ? skin->put : as_ours(&AT(in->stand, k));
        Named called = {.node = k};
        for (size_t p = 0; p < many(prims); p++) {
            const Json *prim = json_at(prims, p), *at = json_get(prim, "attributes"), *of = json_get(prim, "indices");
            uint64_t mode;
            if (json_u64(json_get(prim, "mode"), &mode) && mode != 4) { PUSH(m, in->raw.notes, "lines or strips in the file were left out"); continue; }
            RawMesh out = {.node = k};
            Nums pos;
            Ids idx = {0};
            if (!floats(f, json_get(at, "POSITION"), &pos)) return false;
            if (pos.v.n % 3) return no(f, ODD);
            for (size_t v = 0; v < pos.v.n; v += 3) PUSH(m, out.at, xf_point(&put, z_up(SPAN(pos.v, v, 3))));
            if (of->kind == JSON_NULL) for (size_t v = 0; v < out.at.n; v++) PUSH(m, idx, (uint32_t)v);
            else if (!indices(f, of, &idx)) return false;
            for (size_t i = 0; i < idx.n; i++) if (AT(idx, i) >= out.at.n) return no(f, "a face of a point it has not");
            if (!corners(in, prim, at, &put, &idx, &out) || (skin && !weighed(in, at, skin, &out)) || !morphs_of(in, mesh, prim, &put, &called.of, &out)) return false;
            used_only(m, &out);
            PUSH(m, in->raw.meshes, out);
        }
        PUSH(m, in->morphs, called);
    }
    return true;
}

// ---- the clips
typedef enum { MOVE, TURN, SIZE_, WEIGHTS } What;
typedef enum { STEP, LINE, CURVE } How;
typedef struct { size_t node; What what; How how; Floats times, values; size_t n; } Track;       // n: numbers a key
LIST(Track, Tracks);
enum { MOST_FRAMES = 18000 };
static const float *value(const Track *t, size_t k, size_t part) { return SPAN(t->values, t->how == CURVE ? (k * 3 + part) * t->n : k * t->n, t->n); }
static void track_at(const Track *t, float time, float *out) {
    // The first key later than `time`, looked for as the Rust does, which tells where keys that go back and forth in time are found.
    size_t last = t->times.n - 1, lo = 0;
    for (size_t n = t->times.n; n > 1; n -= n / 2) if (AT(t->times, lo + n / 2) <= time) lo += n / 2;
    lo += AT(t->times, lo) <= time;
    if (!lo || lo > last) { copy(out, value(t, lo ? last : 0, 1), t->n * sizeof *out); return; }
    size_t i = lo - 1;
    float from = AT(t->times, i), long_ = AT(t->times, lo) - from, s = long_ > 0.f ? (time - from) / long_ : 0.f;
    const float *a = value(t, i, 1), *b = value(t, lo, 1);
    if (t->how == STEP) copy(out, a, t->n * sizeof *out);
    else if (t->how == CURVE) {
        const float *leaves = value(t, i, 2), *into = value(t, lo, 0);
        float s2 = s * s, s3 = s * s * s;
        for (size_t k = 0; k < t->n; k++) out[k] = (2.f * s3 - 3.f * s2 + 1.f) * a[k] + (s3 - 2.f * s2 + s) * long_ * leaves[k] + (3.f * s2 - 2.f * s3) * b[k] + (s3 - s2) * long_ * into[k];
    } else if (t->what == TURN) {
        Quat p, q;
        memcpy(&p, a, sizeof p);
        memcpy(&q, b, sizeof q);
        p = quat_slerp(p, q, s);
        memcpy(out, &p, sizeof p);
    } else for (size_t k = 0; k < t->n; k++) out[k] = a[k] + (b[k] - a[k]) * s;
}
static bool tracks_of(In *in, const Json *anim, Tracks *out) {
    static const char *const PATHS[] = {"translation", "rotation", "scale", "weights"};
    File *f = &in->f;
    const Json *all = json_get(anim, "channels");
    for (size_t i = 0; i < many(all); i++) {
        const Json *ch = json_at(all, i), *to = json_get(ch, "target"), *path = json_get(to, "path");
        uint64_t node;
        size_t what = 0;
        if (!json_u64(json_get(to, "node"), &node) || node >= in->place.n) continue;
        while (what < 4 && !json_is(path, SPOT(PATHS, what))) what++;
        if (what == 4) continue;
        const Json *s = json_at(json_get(anim, "samplers"), json_u64_or(json_get(ch, "sampler"), 0)), *way = json_get(s, "interpolation");
        Nums in_, out_;
        if (!floats(f, json_get(s, "input"), &in_) || !floats(f, json_get(s, "output"), &out_)) return false;
        if (!in_.v.n) continue;
        Track t = {.node = AT(in->place, node), .what = (What)what, .how = json_is(way, "STEP") ? STEP : json_is(way, "CUBICSPLINE") ? CURVE : LINE, .times = in_.v, .values = out_.v};
        t.n = t.values.n / t.times.n / (t.how == CURVE ? 3 : 1);
        if (!t.n || (what < 3 && t.n != (what == 1 ? 4 : 3))) return no(f, "a clip with fewer numbers than keys");
        PUSH(f->m, *out, t);
    }
    return true;
}
static float rate_of(const Json *anim, const Tracks *tracks) {
    static const float RATES[] = {24.f, 25.f, 30.f, 48.f, 50.f, 60.f};
    float step = 3.40282347e+38f, fps = 30.f;
    double said;
    if (json_f64(json_get(json_get(anim, "extras"), "fps"), &said) && (float)said >= 1.f && (float)said <= 240.f) return (float)said;
    // Its own rate, where its keys are evenly set.
    for (size_t i = 0; i < tracks->n; i++) { const Floats *t = &AT(*tracks, i).times; if (t->n > 2) step = leastf(step, (AT(*t, t->n - 1) - AT(*t, 0)) / (float)(t->n - 1)); }
    for (size_t i = 6; i-- > 0;) if (fabsf(step * SPOT(RATES, i) - 1.f) < 0.02f) fps = SPOT(RATES, i);
    return fps;
}
static size_t frames_in(float long_) {
    float r = roundf(long_);
    if (r >= 18446744073709551616.f) return 0;          // the largest number there is and one: none, as the Rust counts
    size_t n = r > 0.f ? (r >= (float)MOST_FRAMES ? MOST_FRAMES : (size_t)r) + 1 : 1;
    return n < MOST_FRAMES ? n : MOST_FRAMES;
}
static void weights(Mem *m, const Named *names, const float *v, size_t n, size_t frame, RawMorphs *to) {
    for (size_t k = 0; k < names->of.n && k < n; k++) {
        // Each name is there once, and mostly at the place it has here.
        size_t i = k < to->n && !strcmp(AT(*to, k).name, AT(names->of, k)) ? k : 0;
        while (i < to->n && strcmp(AT(*to, i).name, AT(names->of, k))) i++;
        if (i == to->n) PUSH(m, *to, (RawMorph){.name = AT(names->of, k)});
        Floats *by = &AT(*to, i).by;
        while (by->n <= frame) PUSH(m, *by, v[k]);
    }
}
static bool clips_of(In *in) {
    File *f = &in->f;
    Mem *m = f->m;
    const Json *all = listed(in, "animations");
    bool moved = false;
    size_t stands = 0;
    Pose l = {0};
    for (size_t a = 0; a < many(all); a++) {
        const Json *anim = json_at(all, a), *name = json_get(anim, "name");
        Tracks tracks = {0};
        if (!tracks_of(in, anim, &tracks)) return false;
        if (!tracks.n) continue;
        float end = 0.f, begin = 3.40282347e+38f;
        size_t wide_ = 4, faces = 0;
        for (size_t i = 0; i < tracks.n; i++) {
            const Track *t = &AT(tracks, i);
            end = mostf(end, AT(t->times, t->times.n - 1));
            begin = leastf(begin, AT(t->times, 0));
            if (t->n > wide_) wide_ = t->n;
            if (t->what == WEIGHTS) faces += t->n;
            // With no skin, what a clip moves is a bone.
            if (t->what != WEIGHTS && !in->skins.n) AT(in->raw.nodes, t->node).joint = moved = true;
        }
        begin = leastf(begin, end);
        RawClip c = {.name = name->kind == JSON_TEXT ? text(f, name, "") : rig_words(m, "Clip_%zu", a), .fps = rate_of(anim, &tracks)};
        size_t count = frames_in((end - begin) * c.fps);
        // How much a morph moves is a number, where a node is are many.
        stands += count * (in->local.n + faces / 16);
        if (stands > FIG_STANDS) return no(f, rig_words(m, FIG_LONG, in->local.n, count));
        Floats v = {0};
        SIZED(m, v, wide_);
        for (size_t i = 0; i < count; i++) {
            float time = begin + (float)i / c.fps;
            SIZED(m, l, in->local.n);
            copy(l.p, in->local.p, l.n * sizeof *l.p);
            for (size_t k = 0; k < tracks.n; k++) {
                const Track *t = &AT(tracks, k);
                track_at(t, time, v.p);
                Trs *to = &AT(l, t->node);
                Quat q;
                switch (t->what) {
                    case MOVE: memcpy(&to->t, v.p, sizeof to->t); break;
                    case TURN: memcpy(&q, v.p, sizeof q); to->r = quat_norm(q); break;
                    case SIZE_: memcpy(&to->s, v.p, sizeof to->s); break;
                    default: for (size_t j = 0; j < in->morphs.n; j++) if (AT(in->morphs, j).node == t->node) weights(m, &AT(in->morphs, j), v.p, t->n, i, &c.morphs);
                }
            }
            RawXfs w = worlds(m, in, &l);
            for (size_t k = 0; k < w.n; k++) AT(w, k) = as_ours(&AT(w, k));
            PUSH(m, c.worlds, w);
        }
        PUSH(m, in->raw.clips, c);
    }
    if (moved) for (size_t i = 0; i < in->raw.meshes.n; i++) AT(in->raw.nodes, AT(in->raw.meshes, i).node).joint = true;
    return true;
}

// ---- what happens in the clips, as serde reads it
static bool float_of(File *f, const Json *j, float *out) {
    if (j->kind != JSON_NUMBER) return false;
    const char *t = rig_words(f->m, "%.*s", (int)(j->n < 4000 ? j->n : 4000), j->text);
    *out = strtof(t, NULL);
    return true;
}
static bool event(File *f, const Json *j, Event *out) {
    const Json *name, *t, *long_, *bone;
    if (j->kind == JSON_OBJECT) { name = json_get(j, "name"); t = json_get(j, "t"); long_ = json_get(j, "long"); bone = json_get(j, "bone"); }
    else if (j->kind == JSON_LIST && j->n >= 2 && j->n <= 4) { name = json_at(j, 0); t = json_at(j, 1); long_ = json_at(j, 2); bone = json_at(j, 3); }
    else return false;
    *out = (Event){.long_ = -1.f};
    if (name->kind != JSON_TEXT || !float_of(f, t, &out->t)) return false;
    // Below nothing it is as short as can be: that is how one that lasts no time is told from one said to last.
    if (long_->kind != JSON_NULL) { if (!float_of(f, long_, &out->long_)) return false; out->long_ = mostf(out->long_, 0.f); }
    if (bone->kind != JSON_NULL && bone->kind != JSON_TEXT) return false;
    out->name = text(f, name, "");
    out->bone = text(f, bone, NULL);
    return true;
}
static void events_of(In *in, Figure *fig) {
    const Json *all = listed(in, "animations");
    for (size_t a = 0; a < many(all); a++) {
        const Json *anim = json_at(all, a), *name = json_get(anim, "name"), *said = json_get(json_get(anim, "extras"), "events");
        if (name->kind != JSON_TEXT || said->kind != JSON_LIST) continue;
        Events e = {0};
        bool good = true;
        for (size_t i = 0; i < said->n && good; i++) { Event x; good = event(&in->f, json_at(said, i), &x); if (good) PUSH(in->f.m, e, x); }
        Clip *c = good ? rig_clip(fig, text(&in->f, name, "")) : NULL;
        if (c) c->events = e;
    }
}
static bool contains(const Json *j, const char *word) { size_t n = strlen(word); for (size_t i = 0; i + n <= j->n; i++) if (!memcmp(j->text + i, word, n)) return true; return false; }

bool fig_glb(Mem *m, const uint8_t *bytes, size_t n, const char *name, unsigned threads, Figure *out, const char **why) {
    In in = {.f = {.m = m}};
    File *f = &in.f;
    JsonWrong wrong;
#define NO(...) do { *why = __VA_ARGS__; return false; } while (0)
    if (n < 20 || memcmp(bytes, "glTF", 4)) NO("not a .glb");
    size_t long_ = (size_t)bytes[12] | (size_t)bytes[13] << 8 | (size_t)bytes[14] << 16 | (size_t)bytes[15] << 24;
    if (long_ > n - 20) NO(CUT);
    if (!json_read(m, bytes + 20, long_, &f->doc, &wrong)) NO(wrong.line ? rig_words(m, "%s at line %zu column %zu", wrong.why, wrong.line, wrong.column) : rig_words(m, "%s", wrong.why));
    const Json *needs = listed(&in, "extensionsRequired");
    for (size_t i = 0; i < many(needs); i++) {
        const Json *x = json_at(needs, i);
        if (x->kind == JSON_TEXT && (contains(x, "draco") || contains(x, "meshopt"))) NO(rig_words(m, "it is packed with %s: export it without mesh compression", text(f, x, "")));
    }
    f->whole = n;
    if (28 + long_ < n) { f->bin = bytes + 28 + long_; f->n = n - 28 - long_; }
    if (!nodes_of(&in) || !looks(&in) || !skins_of(&in) || !meshes_of(&in) || !clips_of(&in)) NO(f->why);
    if ((*why = fig_of_raw(m, &in.raw, name, threads, out))) return false;
    const Json *heels = path3(&f->doc, "asset", "extras", "heels");
    double turned_, lift;
    if (json_f64(json_get(heels, "degrees"), &turned_) && json_f64(json_get(heels, "lift"), &lift)) { out->pitch = withinf((float)turned_, 0.f, 90.f); out->high = (float)lift; }
    out->gait = text(f, path3(&f->doc, "asset", "extras", "gait"), NULL);
    // Which of its materials are strips of hair, said where they were made.
    Words called = {0};
    for (size_t k = 0; k < out->look.materials.n; k++) PUSH(m, called, text(f, json_get(&out->look.materials.p[k], "name"), NULL));
    for (size_t i = 0; i < out->mats.n; i++) for (size_t k = 0; k < called.n; k++) {
        const Json *x = &AT(out->look.materials, k);
        if (!called.p[k] || strcmp(called.p[k], AT(out->mats, i))) continue;
        if (path3(x, "extras", "relay", "hair")->kind != JSON_OBJECT && path3(x, "extras", "relay", "fur")->kind != JSON_OBJECT) continue;
        PUSH(m, out->hairy, AT(out->mats, i));
        break;
    }
    events_of(&in, out);
    return true;
}
bool fig_read(Mem *m, const uint8_t *bytes, size_t n, const char *name, unsigned threads, Figure *out, const char **why) {
    return (n >= 4 && !memcmp(bytes, "glTF", 4) ? fig_glb : fig_fbx)(m, bytes, n, name, threads, out, why);
}
