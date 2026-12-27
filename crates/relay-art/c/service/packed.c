#include "service/packed.h"
#include "rig/rig.h"
#include <string.h>

enum { P_IMAGES, P_SAMPLERS, P_TEXTURES, P_MATERIALS, P_MESHES, P_SKINS, P_NODES, P_ANIMATIONS, LISTS_ };
static const char *const NAMES[LISTS_] = {"images", "samplers", "textures", "materials", "meshes", "skins", "nodes", "animations"};
struct Packed { Mem *m; Bytes bin; Tree *views, *numbers, *all[LISTS_], *roots; };
Packed *packed_open(Mem *m) {
    size_t cap = 0;
    Packed *p = mem_grow(m, NULL, &cap, 1, sizeof *p);
    *p = (Packed){.m = m, .views = tree_list(m), .numbers = tree_list(m), .roots = tree_list(m)};
    for (int i = 0; i < LISTS_; i++) p->all[i] = tree_list(m);
    return p;
}
static uint32_t word_at(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put_word(Mem *m, Bytes *to, size_t x) { uint8_t b[4] = {(uint8_t)x, (uint8_t)(x >> 8), (uint8_t)(x >> 16), (uint8_t)(x >> 24)}; bytes_put(m, to, b, 4); }
static uint64_t whole_of(const Tree *v, uint64_t or) { uint64_t n; return tree_u64(v, &n) ? n : or; }
static Tree *number_(Mem *m, uint64_t n) { return tree_whole(m, (int64_t)n); }
/// A .glb's text and its numbers, which lie in it.
static const char *opened(Mem *m, const Bytes *b, Tree **doc, const uint8_t **bin, size_t *n) {
#define BAD "not a .glb that can be shown: "
    JsonWrong w;
    *bin = NULL;
    *n = 0;
    if (b->n < 20 || memcmp(b->p, "glTF", 4)) return BAD "it does not begin as one";
    size_t long_ = word_at(b->p + 12), left;
    if (long_ > b->n - 20) return BAD "cut short";
    *doc = tree_read(m, (Text){(const char *)b->p + 20, long_}, &w);
    if (!*doc) return tree_fmt(m, BAD "%s", w.why);
    if (b->n < 28 + long_) return NULL;
    left = b->n - 28 - long_;
    *n = word_at(b->p + 20 + long_);
    if (*n > left) *n = left;
    *bin = b->p + 28 + long_;
    return NULL;
}
static Tree *under(Tree *v, const char *key) { Tree *x = v ? tree_there(v, key) : NULL; return x; }
/// How many there are to go through: none of what is no list.
static size_t many_of(const Tree *l) { return l && l->kind == JSON_LIST ? l->n : 0; }
static void shift(Mem *m, Tree *v, const char *key, uint64_t by) { uint64_t n; if (v && v->kind == JSON_OBJECT && tree_u64(tree_get(v, key), &n)) tree_set(m, v, key, number_(m, n + by)); }
/// Takes a key out: the last comes in its place, as a map of the Rust's has it.
static void take(Tree *v, const char *key) { for (size_t i = 0; i < v->n; i++) if (tree_alike(v->p[i].key, tree_t(key))) { v->p[i] = v->p[--v->n]; return; } }
/// Every place inside a material that names a picture.
static void shift_pictures(Mem *m, Tree *v, uint64_t by, unsigned deep) {
    if (!v || v->kind != JSON_OBJECT || deep > 200) return;
    for (size_t i = 0; i < v->n; i++) { if (tree_ends(v->p[i].key, "Texture")) shift(m, v->p[i].is, "index", by); shift_pictures(m, v->p[i].is, by, deep + 1); }
}
static Tree *real4(Mem *m, float x) { return tree_real(m, round((double)x * 1e4) / 1e4); }
/// A material that says only its name looks as that name says, as `render` has it.
static void dressed(Mem *m, Tree *mat) {
    if (mat->kind != JSON_OBJECT) return;
    for (size_t i = 0; i < mat->n; i++) { Text k = mat->p[i].key; if (!tree_alike(k, tree_t("name")) && !tree_alike(k, tree_t("extras")) && !tree_alike(k, tree_t("doubleSided"))) return; }
    Text name = {"", 0};
    tree_word(tree_get(mat, "name"), &name);
    float color[3], metal, rough, glass;
    service_guess(name, color, &metal, &rough, &glass);
    Tree *pbr = tree_object(m), *c = tree_list(m);
    for (int k = 0; k < 3; k++) tree_push(m, c, real4(m, color[k]));
    tree_push(m, c, tree_whole(m, 1));
    tree_set(m, pbr, "baseColorFactor", c);
    tree_set(m, pbr, "metallicFactor", tree_real32(m, metal));
    tree_set(m, pbr, "roughnessFactor", real4(m, rough));
    tree_set(m, mat, "pbrMetallicRoughness", pbr);
    if (glass > 0.f) {
        Tree *x = tree_object(m), *t = tree_object(m);
        tree_set(m, t, "transmissionFactor", tree_real32(m, glass));
        tree_set(m, x, "KHR_materials_transmission", t);
        tree_set(m, mat, "extensions", x);
    }
}
static void later(Mem *m, Tree *v, uint64_t by) { for (size_t i = 0; v && v->kind == JSON_OBJECT && i < v->n; i++) v->p[i].is = number_(m, whole_of(v->p[i].is, 0) + by); }
/// All its triangles of one part.
static Tree *one_part(Mem *m, uint32_t part) {
    Tree *x = tree_object(m), *l = tree_list(m), *two = tree_list(m);
    tree_push(m, two, number_(m, part));
    tree_push(m, two, number_(m, UINT32_MAX));
    tree_push(m, l, two);
    tree_set(m, x, "parts", l);
    return x;
}

const char *packed_add(Packed *to, const PackedPiece *p) {
    Mem *m = to->m;
    Tree *doc, *l;
    const uint8_t *bin;
    size_t n, first[LISTS_];
    const char *why = opened(m, &p->glb, &doc, &bin, &n);
    if (why) return why;
    if (doc->kind != JSON_OBJECT) return BAD "it says nothing of itself";
    bool ours = tree_is(tree_get(tree_get(doc, "asset"), "generator"), "relay-art");
    while (to->bin.n % 16) PUSH(m, to->bin, 0);
    uint64_t bytes = to->bin.n, views = to->views->n, numbers = to->numbers->n;
    for (int i = 0; i < LISTS_; i++) first[i] = to->all[i]->n;
    bytes_put(m, &to->bin, bin, n);
    l = under(doc, "bufferViews");
    for (size_t i = 0; i < many_of(l); i++) { Tree *v = l->p[i].is; tree_set(m, v, "byteOffset", number_(m, whole_of(tree_get(v, "byteOffset"), 0) + bytes)); tree_push(m, to->views, v); }
    l = under(doc, "accessors");
    for (size_t i = 0; i < many_of(l); i++) {
        Tree *v = l->p[i].is, *few = v->kind == JSON_OBJECT ? under(v, "sparse") : NULL;
        shift(m, v, "bufferView", views);
        if (few && few->kind == JSON_OBJECT) { shift(m, under(few, "indices"), "bufferView", views); shift(m, under(few, "values"), "bufferView", views); }
        tree_push(m, to->numbers, v);
    }
    l = under(doc, "images");
    for (size_t i = 0; i < many_of(l); i++) { shift(m, l->p[i].is, "bufferView", views); tree_push(m, to->all[P_IMAGES], l->p[i].is); }
    l = under(doc, "samplers");
    for (size_t i = 0; i < many_of(l); i++) tree_push(m, to->all[P_SAMPLERS], l->p[i].is);
    l = under(doc, "textures");
    for (size_t i = 0; i < many_of(l); i++) {
        Tree *v = l->p[i].is, *x = v->kind == JSON_OBJECT ? under(v, "extensions") : NULL;
        shift(m, v, "source", first[P_IMAGES]);
        shift(m, v, "sampler", first[P_SAMPLERS]);
        for (size_t k = 0; x && x->kind == JSON_OBJECT && k < x->n; k++) shift(m, x->p[k].is, "source", first[P_IMAGES]);
        if (x && tree_none(x)) take(v, "extensions");
        tree_push(m, to->all[P_TEXTURES], v);
    }
    l = under(doc, "materials");
    for (size_t i = 0; i < many_of(l); i++) { dressed(m, l->p[i].is); shift_pictures(m, l->p[i].is, first[P_TEXTURES], 0); tree_push(m, to->all[P_MATERIALS], l->p[i].is); }
    Tree *meshes = under(doc, "meshes");
    for (size_t i = 0; i < many_of(meshes); i++) {
        Tree *v = meshes->p[i].is, *prims = v->kind == JSON_OBJECT ? under(v, "primitives") : NULL;
        Text name;
        bool solid = tree_word(tree_get(v, "name"), &name) && tree_starts(name, "UCX_");
        for (size_t k = 0; k < many_of(prims); k++) {
            Tree *q = prims->p[k].is, *with, *more;
            if (q->kind != JSON_OBJECT) continue;
            uint64_t slot = whole_of(tree_get(q, "material"), 0);
            shift(m, q, "material", first[P_MATERIALS]);
            shift(m, q, "indices", numbers);
            with = under(q, "attributes");
            // Ours holds wear and dirt for the game's own shader, not a colour.
            if (ours && with && with->kind == JSON_OBJECT) take(with, "COLOR_0");
            later(m, with, numbers);
            more = under(q, "targets");
            for (size_t t = 0; t < many_of(more); t++) later(m, more->p[t].is, numbers);
            if (solid || p->runs == PACKED_NONE) continue;
            Tree *x = tree_object(m);
            if (p->runs == PACKED_ALL) x = one_part(m, p->all); else tree_set(m, x, "parts", tree_copy(m, tree_at(p->each, slot)));
            tree_set(m, q, "extras", x);
        }
    }
    const Tree *scene = tree_at(tree_get(doc, "scenes"), whole_of(tree_get(doc, "scene"), 0)), *tops = tree_get(scene, "nodes");
    Tree *nodes = under(doc, "nodes"), *held = to->all[P_NODES];
    // One that stands in several places is there once a place, its numbers once.
    for (size_t s = 0; s < p->stands.n; s++) {
        const PackedStand *at = &p->stands.p[s];
        uint64_t mesh0 = to->all[P_MESHES]->n, node0 = held->n, skin0 = to->all[P_SKINS]->n, top;
        for (size_t i = 0; i < many_of(meshes); i++) {
            Tree *v = tree_copy(m, meshes->p[i].is), *prims = v->kind == JSON_OBJECT ? under(v, "primitives") : NULL;
            for (size_t k = 0; at->placed && k < many_of(prims); k++) if (prims->p[k].is->kind == JSON_OBJECT) tree_set(m, prims->p[k].is, "extras", one_part(m, at->part));
            tree_push(m, to->all[P_MESHES], v);
        }
        for (size_t i = 0; i < many_of(nodes); i++) {
            Tree *v = tree_copy(m, nodes->p[i].is), *c;
            if (v->kind == JSON_OBJECT) {
                shift(m, v, "mesh", mesh0);
                shift(m, v, "skin", skin0);
                c = under(v, "children");
                if (c && c->kind == JSON_LIST) for (size_t k = 0; k < c->n; k++) c->p[k].is = number_(m, whole_of(c->p[k].is, 0) + node0); else take(v, "children");
            }
            tree_push(m, held, v);
        }
        Tree *mine = tree_list(m);
        for (size_t i = 0; i < many_of(tops); i++) if (tree_u64(tree_at(tops, i), &top)) tree_push(m, mine, number_(m, top + node0));
        if (!at->placed && at->put.c[0] == 0.f && at->put.c[1] == 0.f && at->put.c[2] == 0.f) { for (size_t i = 0; i < mine->n; i++) tree_push(m, to->roots, mine->p[i].is); continue; }
        Trs put = trs_at(at->put);
        if (at->placed) put = trs_of(&at->by);
        Tree *v = tree_object(m);
        tree_set(m, v, "name", tree_words(m, tree_t(p->name)));
        tree_set(m, v, "translation", tree_reals32(m, (const float[]){put.t.c[0], put.t.c[2], -put.t.c[1]}, 3));
        tree_set(m, v, "rotation", tree_reals32(m, (const float[]){put.r.c[0], put.r.c[2], -put.r.c[1], put.r.c[3]}, 4));
        tree_set(m, v, "children", mine);
        tree_push(m, held, v);
        tree_push(m, to->roots, number_(m, held->n - 1));
    }
    l = under(doc, "skins");
    for (size_t i = 0; i < many_of(l); i++) {
        Tree *v = l->p[i].is, *j = v->kind == JSON_OBJECT ? under(v, "joints") : NULL;
        shift(m, v, "inverseBindMatrices", numbers);
        shift(m, v, "skeleton", first[P_NODES]);
        for (size_t k = 0; k < many_of(j); k++) j->p[k].is = number_(m, whole_of(j->p[k].is, 0) + first[P_NODES]);
        tree_push(m, to->all[P_SKINS], v);
    }
    l = under(doc, "animations");
    for (size_t i = 0; i < many_of(l); i++) {
        Tree *v = l->p[i].is;
        if (v->kind != JSON_OBJECT) continue;
        Tree *x = under(v, "samplers");
        for (size_t k = 0; k < many_of(x); k++) { shift(m, x->p[k].is, "input", numbers); shift(m, x->p[k].is, "output", numbers); }
        x = under(v, "channels");
        for (size_t k = 0; k < many_of(x); k++) if (x->p[k].is->kind == JSON_OBJECT) shift(m, under(x->p[k].is, "target"), "node", first[P_NODES]);
        Text name = tree_t("clip");
        tree_word(tree_get(v, "name"), &name);
        if (p->many) tree_set(m, v, "name", tree_say(m, "%s %.*s", p->name, TREE_T(name)));
        tree_push(m, to->all[P_ANIMATIONS], v);
    }
    return NULL;
}
static Bytes pack(Mem *m, Tree *doc, Bytes *bin, Tree *numbers, Tree *views) {
    Bytes out = {0};
    Tree *buffers = tree_list(m), *one = tree_object(m);
    while (bin->n % 4) PUSH(m, *bin, 0);
    tree_set(m, one, "byteLength", number_(m, bin->n));
    tree_push(m, buffers, one);
    tree_set(m, doc, "accessors", numbers);
    tree_set(m, doc, "bufferViews", views);
    tree_set(m, doc, "buffers", buffers);
    Text t = tree_text(m, doc, false);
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
    Tree *doc = tree_object(m), *asset = tree_object(m), *extras = tree_object(m), *scenes = tree_list(m), *scene = tree_object(m);
    tree_set(m, extras, "parts", parts);
    tree_set(m, asset, "version", tree_words(m, tree_t("2.0")));
    tree_set(m, asset, "generator", tree_words(m, tree_t("relay-art")));
    tree_set(m, asset, "extras", extras);
    tree_set(m, scene, "nodes", p->roots);
    tree_push(m, scenes, scene);
    tree_set(m, doc, "asset", asset);
    tree_set(m, doc, "scene", tree_whole(m, 0));
    tree_set(m, doc, "scenes", scenes);
    for (int i = 0; i < LISTS_; i++) if (p->all[ORDER[i]]->n) tree_set(m, doc, NAMES[ORDER[i]], p->all[ORDER[i]]);
    return pack(m, doc, &p->bin, p->numbers, p->views);
}
const char *packed_gathered(Mem *m, const char *root, const Bytes *glb, const char *path, Bytes *out) {
    Tree *doc, *l, *no = NULL;
    const uint8_t *bin;
    size_t n;
    const char *why = opened(m, glb, &doc, &bin, &n);
    Bytes all = {0};
    Text uri;
    bool any = false;
    *out = *glb;
    if (why) return why;
    l = doc->kind == JSON_OBJECT ? under(doc, "images") : NULL;
    for (size_t i = 0; i < many_of(l); i++) any |= tree_word(tree_get(l->p[i].is, "uri"), &uri);
    if (!any) return NULL;
    Tree *views = tree_there(doc, "bufferViews"), *numbers = tree_there(doc, "accessors");
    views = views && views->kind == JSON_LIST ? views : tree_list(m);
    numbers = numbers && numbers->kind == JSON_LIST ? numbers : tree_list(m);
    bytes_put(m, &all, bin, n);
    for (size_t i = 0; i < l->n; i++) {
        if (!tree_word(tree_get(l->p[i].is, "uri"), &uri) || tree_starts(uri, "data:")) continue;
        Bytes to = {0}, b;
        for (size_t k = 0; k < uri.n; k++) if (uri.n - k >= 3 && !memcmp(uri.p + k, "%20", 3)) { PUSH(m, to, ' '); k += 2; } else PUSH(m, to, (uint8_t)uri.p[k]);
        const char *cut = strrchr(path, '/'), *beside = to.n && to.p[0] == '/' ? tree_word_of(m, (Text){(const char *)to.p, to.n}) : tree_fmt(m, "%.*s/%.*s", cut ? (int)(cut - path) : 0, path, (int)to.n, (const char *)to.p);
        // One that is missing, or lies outside, is left out: the model is still shown.
        const char *p = service_inside(m, root, tree_t(beside), &no);
        if (!p || service_read(m, p, false, &b)) continue;
        while (all.n % 4) PUSH(m, all, 0);
        Tree *v = tree_object(m), *is = tree_object(m);
        tree_set(m, v, "buffer", tree_whole(m, 0));
        tree_set(m, v, "byteOffset", number_(m, all.n));
        tree_set(m, v, "byteLength", number_(m, b.n));
        bytes_put(m, &all, b.p, b.n);
        tree_set(m, is, "bufferView", number_(m, views->n));
        tree_push(m, views, v);
        l->p[i].is = is;
    }
    *out = pack(m, doc, &all, numbers, views);
    return NULL;
}
