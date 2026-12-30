#include "service/packed.h"
#include "rig/rig.h"
#include <string.h>

enum { P_IMAGES, P_SAMPLERS, P_TEXTURES, P_MATERIALS, P_MESHES, P_SKINS, P_NODES, P_ANIMATIONS, LISTS_ };
static const char *const NAMES[LISTS_] = {"images", "samplers", "textures", "materials", "meshes", "skins", "nodes", "animations"};
struct Packed { Mem *m; Bytes bin; Tree *views, *numbers, *all[LISTS_], *roots; };
Packed *packed_open(Mem *m) {
    size_t cap = 0;
    Packed *p = mem_grow(m, NULL, &cap, 1, sizeof *p);
    *p = (Packed){.m = m, .views = jot_list(m), .numbers = jot_list(m), .roots = jot_list(m)};
    for (int i = 0; i < LISTS_; i++) p->all[i] = jot_list(m);
    return p;
}
static uint32_t word_at(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put_word(Mem *m, Bytes *to, size_t x) { uint8_t b[4] = {(uint8_t)x, (uint8_t)(x >> 8), (uint8_t)(x >> 16), (uint8_t)(x >> 24)}; bytes_put(m, to, b, 4); }
static uint64_t whole_of(const Tree *v, uint64_t or) { uint64_t n; return jot_u64(v, &n) ? n : or; }
static Tree *number_(Mem *m, uint64_t n) { return jot_whole(m, (int64_t)n); }
/// A .glb's text and its numbers, which lie in it.
const char *packed_opened(Mem *m, const Bytes *b, Tree **doc, const uint8_t **bin, size_t *n) {
#define BAD "not a .glb that can be shown: "
    JsonWrong w;
    *bin = NULL;
    *n = 0;
    if (b->n < 20 || memcmp(b->p, "glTF", 4)) return BAD "it does not begin as one";
    size_t long_ = word_at(b->p + 12), left;
    if (long_ > b->n - 20) return BAD "cut short";
    *doc = jot_read(m, (Text){(const char *)b->p + 20, long_}, &w);
    if (!*doc) return w.line ? jot_fmt(m, BAD "%s at line %zu column %zu", w.why, w.line, w.column) : jot_fmt(m, BAD "%s", w.why);
    if (b->n < 28 + long_) return NULL;
    left = b->n - 28 - long_;
    *n = word_at(b->p + 20 + long_);
    if (*n > left) *n = left;
    *bin = b->p + 28 + long_;
    return NULL;
}
static Tree *under(Tree *v, const char *key) { Tree *x = v ? jot_there(v, key) : NULL; return x; }
/// How many there are to go through: none of what is no list.
static size_t many_of(const Tree *l) { return l && l->kind == JSON_LIST ? l->n : 0; }
static void shift(Mem *m, Tree *v, const char *key, uint64_t by) { uint64_t n; if (v && v->kind == JSON_OBJECT && jot_u64(jot_get(v, key), &n)) jot_set(m, v, key, number_(m, n + by)); }
/// Takes a key out: the last comes in its place, as a map of the Rust's has it.
static void take(Tree *v, const char *key) { for (size_t i = 0; i < v->n; i++) if (jot_alike(v->p[i].key, jot_t(key))) { v->p[i] = v->p[--v->n]; return; } }
/// Every place inside a material that names a picture.
static void shift_pictures(Mem *m, Tree *v, uint64_t by, unsigned deep) {
    if (!v || v->kind != JSON_OBJECT || deep > 200) return;
    for (size_t i = 0; i < v->n; i++) { if (jot_ends(v->p[i].key, "Texture")) shift(m, v->p[i].is, "index", by); shift_pictures(m, v->p[i].is, by, deep + 1); }
}
static Tree *real4(Mem *m, float x) { return jot_real(m, round((double)x * 1e4) / 1e4); }
/// A material that says only its name looks as that name says, as `render` has it.
void packed_dressed(Mem *m, Tree *mat) {
    if (mat->kind != JSON_OBJECT) return;
    for (size_t i = 0; i < mat->n; i++) { Text k = mat->p[i].key; if (!jot_alike(k, jot_t("name")) && !jot_alike(k, jot_t("extras")) && !jot_alike(k, jot_t("doubleSided"))) return; }
    Text name = {"", 0};
    jot_word(jot_get(mat, "name"), &name);
    float color[3], metal, rough, glass;
    service_guess(name, color, &metal, &rough, &glass);
    Tree *pbr = jot_object(m), *c = jot_list(m);
    for (int k = 0; k < 3; k++) jot_push(m, c, real4(m, color[k]));
    jot_push(m, c, jot_whole(m, 1));
    jot_set(m, pbr, "baseColorFactor", c);
    jot_set(m, pbr, "metallicFactor", jot_real32(m, metal));
    jot_set(m, pbr, "roughnessFactor", real4(m, rough));
    jot_set(m, mat, "pbrMetallicRoughness", pbr);
    if (glass > 0.f) {
        Tree *x = jot_object(m), *t = jot_object(m);
        jot_set(m, t, "transmissionFactor", jot_real32(m, glass));
        jot_set(m, x, "KHR_materials_transmission", t);
        jot_set(m, mat, "extensions", x);
    }
}
static void later(Mem *m, Tree *v, uint64_t by) { for (size_t i = 0; v && v->kind == JSON_OBJECT && i < v->n; i++) v->p[i].is = number_(m, whole_of(v->p[i].is, 0) + by); }
/// All its triangles of one part.
static Tree *one_part(Mem *m, uint32_t part) {
    Tree *x = jot_object(m), *l = jot_list(m), *two = jot_list(m);
    jot_push(m, two, number_(m, part));
    jot_push(m, two, number_(m, UINT32_MAX));
    jot_push(m, l, two);
    jot_set(m, x, "parts", l);
    return x;
}

const char *packed_add(Packed *to, const PackedPiece *p) {
    Mem *m = to->m;
    Tree *doc, *l;
    const uint8_t *bin;
    size_t n, first[LISTS_];
    const char *why = packed_opened(m, &p->glb, &doc, &bin, &n);
    if (why) return why;
    if (doc->kind != JSON_OBJECT) return BAD "it says nothing of itself";
    bool ours = jot_is(jot_get(jot_get(doc, "asset"), "generator"), "relay-art");
    while (to->bin.n % 16) PUSH(m, to->bin, 0);
    uint64_t bytes = to->bin.n, views = to->views->n, numbers = to->numbers->n;
    for (int i = 0; i < LISTS_; i++) first[i] = to->all[i]->n;
    bytes_put(m, &to->bin, bin, n);
    l = under(doc, "bufferViews");
    for (size_t i = 0; i < many_of(l); i++) if (l->p[i].is->kind != JSON_OBJECT) return BAD "a part of its numbers is not said as one";
    for (size_t i = 0; i < many_of(l); i++) { Tree *v = l->p[i].is; jot_set(m, v, "byteOffset", number_(m, whole_of(jot_get(v, "byteOffset"), 0) + bytes)); jot_push(m, to->views, v); }
    l = under(doc, "accessors");
    for (size_t i = 0; i < many_of(l); i++) {
        Tree *v = l->p[i].is, *few = v->kind == JSON_OBJECT ? under(v, "sparse") : NULL;
        shift(m, v, "bufferView", views);
        if (few && few->kind == JSON_OBJECT) { shift(m, under(few, "indices"), "bufferView", views); shift(m, under(few, "values"), "bufferView", views); }
        jot_push(m, to->numbers, v);
    }
    l = under(doc, "images");
    for (size_t i = 0; i < many_of(l); i++) { shift(m, l->p[i].is, "bufferView", views); jot_push(m, to->all[P_IMAGES], l->p[i].is); }
    l = under(doc, "samplers");
    for (size_t i = 0; i < many_of(l); i++) jot_push(m, to->all[P_SAMPLERS], l->p[i].is);
    l = under(doc, "textures");
    for (size_t i = 0; i < many_of(l); i++) {
        Tree *v = l->p[i].is, *x = v->kind == JSON_OBJECT ? under(v, "extensions") : NULL;
        shift(m, v, "source", first[P_IMAGES]);
        shift(m, v, "sampler", first[P_SAMPLERS]);
        for (size_t k = 0; x && x->kind == JSON_OBJECT && k < x->n; k++) shift(m, x->p[k].is, "source", first[P_IMAGES]);
        if (x && jot_none(x)) take(v, "extensions");
        jot_push(m, to->all[P_TEXTURES], v);
    }
    l = under(doc, "materials");
    for (size_t i = 0; i < many_of(l); i++) { packed_dressed(m, l->p[i].is); shift_pictures(m, l->p[i].is, first[P_TEXTURES], 0); jot_push(m, to->all[P_MATERIALS], l->p[i].is); }
    Tree *meshes = under(doc, "meshes");
    for (size_t i = 0; i < many_of(meshes); i++) {
        Tree *v = meshes->p[i].is, *prims = v->kind == JSON_OBJECT ? under(v, "primitives") : NULL;
        Text name;
        bool solid = jot_word(jot_get(v, "name"), &name) && jot_starts(name, "UCX_");
        for (size_t k = 0; k < many_of(prims); k++) {
            Tree *q = prims->p[k].is, *with, *more;
            if (q->kind != JSON_OBJECT) continue;
            uint64_t slot = whole_of(jot_get(q, "material"), 0);
            shift(m, q, "material", first[P_MATERIALS]);
            shift(m, q, "indices", numbers);
            with = under(q, "attributes");
            // Ours holds wear and dirt for the game's own shader, not a colour; a crowd's are the dyes of what each wears.
            const Tree *wears = jot_at(to->all[P_MATERIALS], first[P_MATERIALS] + slot);
            if (ours && with && with->kind == JSON_OBJECT && !jot_yes(jot_get(jot_get(jot_get(wears, "extras"), "relay"), "tint"))) take(with, "COLOR_0");
            later(m, with, numbers);
            more = under(q, "targets");
            for (size_t t = 0; t < many_of(more); t++) later(m, more->p[t].is, numbers);
            if (solid || p->runs == PACKED_NONE) continue;
            Tree *x = jot_object(m);
            if (p->runs == PACKED_ALL) x = one_part(m, p->all); else jot_set(m, x, "parts", jot_copy(m, jot_at(p->each, slot)));
            jot_set(m, q, "extras", x);
        }
    }
    const Tree *scene = jot_at(jot_get(doc, "scenes"), whole_of(jot_get(doc, "scene"), 0)), *tops = jot_get(scene, "nodes");
    Tree *nodes = under(doc, "nodes"), *held = to->all[P_NODES];
    // One that stands in several places is there once a place, its numbers once.
    for (size_t s = 0; s < p->stands.n; s++) {
        const PackedStand *at = &p->stands.p[s];
        uint64_t mesh0 = to->all[P_MESHES]->n, node0 = held->n, skin0 = to->all[P_SKINS]->n, top;
        for (size_t i = 0; i < many_of(meshes); i++) {
            Tree *v = jot_copy(m, meshes->p[i].is), *prims = v->kind == JSON_OBJECT ? under(v, "primitives") : NULL;
            for (size_t k = 0; at->placed && k < many_of(prims); k++) if (prims->p[k].is->kind == JSON_OBJECT) jot_set(m, prims->p[k].is, "extras", one_part(m, at->part));
            jot_push(m, to->all[P_MESHES], v);
        }
        for (size_t i = 0; i < many_of(nodes); i++) {
            Tree *v = jot_copy(m, nodes->p[i].is), *c;
            if (v->kind == JSON_OBJECT) {
                shift(m, v, "mesh", mesh0);
                shift(m, v, "skin", skin0);
                c = under(v, "children");
                if (c && c->kind == JSON_LIST) for (size_t k = 0; k < c->n; k++) c->p[k].is = number_(m, whole_of(c->p[k].is, 0) + node0); else take(v, "children");
            }
            jot_push(m, held, v);
        }
        Tree *mine = jot_list(m);
        for (size_t i = 0; i < many_of(tops); i++) if (jot_u64(jot_at(tops, i), &top)) jot_push(m, mine, number_(m, top + node0));
        if (!at->placed && at->put.c[0] == 0.f && at->put.c[1] == 0.f && at->put.c[2] == 0.f) { for (size_t i = 0; i < mine->n; i++) jot_push(m, to->roots, mine->p[i].is); continue; }
        Trs put = trs_at(at->put);
        if (at->placed) put = trs_of(&at->by);
        Tree *v = jot_object(m);
        jot_set(m, v, "name", jot_words(m, jot_t(p->name)));
        jot_set(m, v, "translation", jot_reals32(m, (const float[]){put.t.c[0], put.t.c[2], -put.t.c[1]}, 3));
        jot_set(m, v, "rotation", jot_reals32(m, (const float[]){put.r.c[0], put.r.c[2], -put.r.c[1], put.r.c[3]}, 4));
        jot_set(m, v, "children", mine);
        jot_push(m, held, v);
        jot_push(m, to->roots, number_(m, held->n - 1));
    }
    l = under(doc, "skins");
    for (size_t i = 0; i < many_of(l); i++) {
        Tree *v = l->p[i].is, *j = v->kind == JSON_OBJECT ? under(v, "joints") : NULL;
        shift(m, v, "inverseBindMatrices", numbers);
        shift(m, v, "skeleton", first[P_NODES]);
        for (size_t k = 0; k < many_of(j); k++) j->p[k].is = number_(m, whole_of(j->p[k].is, 0) + first[P_NODES]);
        jot_push(m, to->all[P_SKINS], v);
    }
    l = under(doc, "animations");
    for (size_t i = 0; i < many_of(l); i++) {
        Tree *v = l->p[i].is;
        if (v->kind != JSON_OBJECT) continue;
        Tree *x = under(v, "samplers");
        for (size_t k = 0; k < many_of(x); k++) { shift(m, x->p[k].is, "input", numbers); shift(m, x->p[k].is, "output", numbers); }
        x = under(v, "channels");
        for (size_t k = 0; k < many_of(x); k++) if (x->p[k].is->kind == JSON_OBJECT) shift(m, under(x->p[k].is, "target"), "node", first[P_NODES]);
        Text name = jot_t("clip");
        jot_word(jot_get(v, "name"), &name);
        if (p->many) jot_set(m, v, "name", jot_say(m, "%s %.*s", p->name, TREE_T(name)));
        jot_push(m, to->all[P_ANIMATIONS], v);
    }
    return NULL;
}
Bytes packed_bound(Mem *m, Tree *doc, Bytes *bin, Tree *numbers, Tree *views) {
    Bytes out = {0};
    Tree *buffers = jot_list(m), *one = jot_object(m);
    while (bin->n % 4) PUSH(m, *bin, 0);
    jot_set(m, one, "byteLength", number_(m, bin->n));
    jot_push(m, buffers, one);
    jot_set(m, doc, "accessors", numbers);
    jot_set(m, doc, "bufferViews", views);
    jot_set(m, doc, "buffers", buffers);
    Text t = jot_text(m, doc, false);
    size_t n = (t.n + 3) / 4 * 4;
    bytes_put(m, &out, "glTF", 4);
    put_word(m, &out, 2);
    put_word(m, &out, 28 + n + bin->n);
    put_word(m, &out, n);
    bytes_put(m, &out, "JSON", 4);
    bytes_put(m, &out, t.p, t.n);
    for (size_t i = t.n; i < n; i++) PUSH(m, out, ' ');
    put_word(m, &out, bin->n);
    bytes_put(m, &out, "BIN", 4);
    bytes_put(m, &out, bin->p, bin->n);
    return out;
}
Bytes packed_done(Packed *p, Tree *parts) {
    static const int ORDER[LISTS_] = {P_NODES, P_MESHES, P_MATERIALS, P_TEXTURES, P_IMAGES, P_SAMPLERS, P_SKINS, P_ANIMATIONS};
    Mem *m = p->m;
    Tree *doc = jot_object(m), *asset = jot_object(m), *extras = jot_object(m), *scenes = jot_list(m), *scene = jot_object(m);
    jot_set(m, extras, "parts", parts);
    jot_set(m, asset, "version", jot_words(m, jot_t("2.0")));
    jot_set(m, asset, "generator", jot_words(m, jot_t("relay-art")));
    jot_set(m, asset, "extras", extras);
    jot_set(m, scene, "nodes", p->roots);
    jot_push(m, scenes, scene);
    jot_set(m, doc, "asset", asset);
    jot_set(m, doc, "scene", jot_whole(m, 0));
    jot_set(m, doc, "scenes", scenes);
    for (int i = 0; i < LISTS_; i++) if (p->all[ORDER[i]]->n) jot_set(m, doc, NAMES[ORDER[i]], p->all[ORDER[i]]);
    return packed_bound(m, doc, &p->bin, p->numbers, p->views);
}
const char *packed_gathered(Mem *m, const char *root, const Bytes *glb, const char *path, Bytes *out) {
    Tree *doc, *l, *no = NULL;
    const uint8_t *bin;
    size_t n;
    const char *why = packed_opened(m, glb, &doc, &bin, &n);
    Bytes all = {0};
    Text uri;
    bool any = false;
    *out = *glb;
    if (why) return why;
    l = doc->kind == JSON_OBJECT ? under(doc, "images") : NULL;
    for (size_t i = 0; i < many_of(l); i++) any |= jot_word(jot_get(l->p[i].is, "uri"), &uri);
    if (!any) return NULL;
    Tree *views = jot_there(doc, "bufferViews"), *numbers = jot_there(doc, "accessors");
    views = views && views->kind == JSON_LIST ? views : jot_list(m);
    numbers = numbers && numbers->kind == JSON_LIST ? numbers : jot_list(m);
    bytes_put(m, &all, bin, n);
    for (size_t i = 0; i < l->n; i++) {
        if (!jot_word(jot_get(l->p[i].is, "uri"), &uri) || jot_starts(uri, "data:")) continue;
        Bytes to = {0}, b;
        for (size_t k = 0; k < uri.n; k++) if (uri.n - k >= 3 && !memcmp(uri.p + k, "%20", 3)) { PUSH(m, to, ' '); k += 2; } else PUSH(m, to, (uint8_t)uri.p[k]);
        const char *cut = strrchr(path, '/'), *beside = to.n && to.p[0] == '/' ? jot_word_of(m, (Text){(const char *)to.p, to.n}) : jot_fmt(m, "%.*s/%.*s", cut ? (int)(cut - path) : 0, path, (int)to.n, (const char *)to.p);
        // One that is missing, or lies outside, is left out: the model is still shown.
        const char *p = service_inside(m, root, jot_t(beside), &no);
        if (!p || service_read(m, p, false, &b)) continue;
        while (all.n % 4) PUSH(m, all, 0);
        Tree *v = jot_object(m), *is = jot_object(m);
        jot_set(m, v, "buffer", jot_whole(m, 0));
        jot_set(m, v, "byteOffset", number_(m, all.n));
        jot_set(m, v, "byteLength", number_(m, b.n));
        bytes_put(m, &all, b.p, b.n);
        jot_set(m, is, "bufferView", number_(m, views->n));
        jot_push(m, views, v);
        l->p[i].is = is;
    }
    *out = packed_bound(m, doc, &all, numbers, views);
    return NULL;
}
