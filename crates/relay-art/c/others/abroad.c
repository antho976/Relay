#include <math.h>
#include "base/vec.h"
#include "others/abroad.h"

#define BAD "not a .glb of ours: "
typedef struct { Mem *m; Tree *doc; const uint8_t *bin; size_t n; Bytes to; Tree *views; Ids textures; const AbroadSheet *sheets; size_t n_sheets; AbroadGuess guess; Ids had; } Going;

static uint32_t word_at(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put_word(Mem *m, Bytes *to, size_t x) { const uint8_t b[4] = {(uint8_t)x, (uint8_t)(x >> 8), (uint8_t)(x >> 16), (uint8_t)(x >> 24)}; bytes_put(m, to, b, 4); }
static size_t many(const Tree *l) { return l && l->kind == JSON_LIST ? l->n : 0; }
static Tree *in(Tree *t, const char *key) { return t && t->kind == JSON_OBJECT ? jot_there(t, key) : NULL; }
static Tree *nth(const Tree *l, uint64_t i) { return i < many(l) ? l->p[i].is : NULL; }
static bool object(const Tree *t) { return t && t->kind == JSON_OBJECT; }
static const Tree *relay(const Tree *mat, const char *what) { return jot_get(jot_get(jot_get(mat, "extras"), "relay"), what); }
/// The same thing is called M_Axe, T_Axe and SM_Axe.
static Text bare(Text t) {
    static const char *const FRONT[] = {"SM_", "SK_", "M_", "T_", "S_"};
    for (size_t i = 0; i < 5; i++) if (jot_starts(t, FRONT[i])) { const size_t k = strlen(FRONT[i]); return (Text){t.p + k, t.n - k}; }
    return t;
}

// ---- what is not there is not said
/// "normalTexture": null is a word three.js reads on from, and stops.
static void no_nulls(Tree *t, unsigned deep) {
    if (!t || deep > 200 || (t->kind != JSON_OBJECT && t->kind != JSON_LIST)) return;
    size_t to = 0;
    for (size_t i = 0; i < t->n; i++) { if (t->kind == JSON_OBJECT && jot_none(t->p[i].is)) continue; no_nulls(t->p[i].is, deep + 1); t->p[to++] = t->p[i]; }
    t->n = to;
}

// ---- what stays: each list of the file with only what something names
typedef struct { Ids is; } Kept;                    // where each went, UINT32_MAX for what goes
static Kept nothing_kept(Mem *m, size_t n) { Kept k = {0}; SIZED(m, k.is, n); FILL(k.is, UINT32_MAX); return k; }
static void want(Kept *k, const Tree *i) { uint64_t x; if (i && jot_u64(i, &x) && x < k->is.n) AT(k->is, x) = 0; }
/// Counts them anew and takes the others out of the list.
static void only(Kept *k, Tree *list) { uint32_t to = 0; for (size_t i = 0; i < k->is.n; i++) if (AT(k->is, i) != UINT32_MAX) { if (list) list->p[to] = list->p[i]; AT(k->is, i) = to++; } if (list) list->n = to; }
/// The number under a key as it is counted now; it goes where what it names is gone.
static void moved(Mem *m, const Kept *k, Tree *of, const char *key) {
    uint64_t x;
    const Tree *i = object(of) ? jot_get(of, key) : NULL;
    if (!i || jot_none(i)) return;
    if (jot_u64(i, &x) && x < k->is.n && AT(k->is, x) != UINT32_MAX) jot_set(m, of, key, jot_whole(m, AT(k->is, x))); else jot_drop(of, key);
}
static void moved_all(Mem *m, const Kept *k, Tree *list) {
    size_t to = 0;
    for (size_t i = 0; i < many(list); i++) { uint64_t x; if (jot_u64(list->p[i].is, &x) && x < k->is.n && AT(k->is, x) != UINT32_MAX) list->p[to++].is = jot_whole(m, AT(k->is, x)); }
    if (list && list->kind == JSON_LIST) list->n = to;
}

/// The hulls a game collides with are boxes round the thing to anybody else.
static void no_hulls(Going *g) {
    Mem *m = g->m;
    Tree *nodes = in(g->doc, "nodes"), *meshes = in(g->doc, "meshes"), *l;
    Kept node = nothing_kept(m, many(nodes)), mesh = nothing_kept(m, many(meshes));
    Text t;
    for (size_t i = 0; i < node.is.n; i++) if (!jot_word(jot_get(nodes->p[i].is, "name"), &t) || !jot_starts(t, "UCX_")) { AT(node.is, i) = 0; want(&mesh, in(nodes->p[i].is, "mesh")); }
    only(&node, nodes);
    only(&mesh, meshes);
    for (size_t i = 0; i < many(nodes); i++) { moved(m, &mesh, nodes->p[i].is, "mesh"); l = in(nodes->p[i].is, "children"); if (l) { moved_all(m, &node, l); if (!l->n) jot_drop(nodes->p[i].is, "children"); } }
    l = in(g->doc, "scenes");
    for (size_t i = 0; i < many(l); i++) moved_all(m, &node, in(l->p[i].is, "nodes"));
    l = in(g->doc, "skins");
    for (size_t i = 0; i < many(l); i++) { moved_all(m, &node, in(l->p[i].is, "joints")); moved(m, &node, l->p[i].is, "skeleton"); }
    l = in(g->doc, "animations");
    for (size_t i = 0; i < many(l); i++) { Tree *c = in(l->p[i].is, "channels"); for (size_t k = 0; k < many(c); k++) moved(m, &node, in(c->p[k].is, "target"), "node"); }
}

/// Drawn ink is a second skin, inside out, that shows only where a program leaves out what faces away. Many do not (Blender's Cycles, most viewers' solid view): there the
/// whole thing is black. So it goes; then the materials that nothing wears.
static void no_ink(Going *g) {
    Mem *m = g->m;
    Tree *meshes = in(g->doc, "meshes"), *mats = in(g->doc, "materials");
    Kept mat = nothing_kept(m, many(mats));
    for (size_t i = 0; i < many(meshes); i++) {
        Tree *prims = in(meshes->p[i].is, "primitives");
        size_t to = 0, ink = 0;
        for (size_t k = 0; k < many(prims); k++) { uint64_t at; ink += jot_u64(jot_get(prims->p[k].is, "material"), &at) && at < many(mats) && jot_yes(relay(mats->p[at].is, "ink")); }
        for (size_t k = 0; k < many(prims); k++) {
            uint64_t at;
            const bool is = jot_u64(jot_get(prims->p[k].is, "material"), &at) && at < many(mats) && jot_yes(relay(mats->p[at].is, "ink"));
            if (is && ink < prims->n) continue;
            want(&mat, in(prims->p[k].is, "material"));
            prims->p[to++] = prims->p[k];
        }
        if (prims && prims->kind == JSON_LIST) prims->n = to;
    }
    only(&mat, mats);
    for (size_t i = 0; i < many(meshes); i++) { Tree *prims = in(meshes->p[i].is, "primitives"); for (size_t k = 0; k < many(prims); k++) moved(m, &mat, prims->p[k].is, "material"); }
}

// ---- how it looks
static uint32_t view_of(Going *g, const void *p, size_t n, const Tree *like) {
    Mem *m = g->m;
    while (g->to.n % 4) PUSH(m, g->to, 0);
    Tree *v = like ? jot_copy(m, like) : jot_object(m);
    jot_set(m, v, "buffer", jot_whole(m, 0));
    jot_set(m, v, "byteOffset", jot_whole(m, (int64_t)g->to.n));
    jot_set(m, v, "byteLength", jot_whole(m, (int64_t)n));
    bytes_put(m, &g->to, p, n);
    jot_push(m, g->views, v);
    return (uint32_t)g->views->n - 1;
}
static Tree *list_in(Going *g, const char *key) { Tree *l = in(g->doc, key); if (!l || l->kind != JSON_LIST) { l = jot_list(g->m); jot_set(g->m, g->doc, key, l); } return l; }
/// A texture of the file showing this picture: once a picture, whoever wears it. `hard`: its pixels are to be seen.
static Tree *shown(Going *g, size_t sheet, size_t kind, bool hard) {
    static const char *const END[ABROAD_PICTURES] = {"BC", "N", "ORM", "E"};
    Mem *m = g->m;
    const AbroadSheet *s = &g->sheets[sheet];
    uint32_t *at = &AT(g->textures, sheet * ABROAD_PICTURES + kind);
    if (*at == UINT32_MAX) {
        Tree *images = list_in(g, "images"), *textures = list_in(g, "textures"), *i = jot_object(m), *t = jot_object(m);
        jot_set(m, i, "mimeType", jot_words(m, jot_t("image/png")));
        jot_set(m, i, "name", jot_say(m, "T_%.*s_%s", TREE_T(bare(jot_t(s->material))), END[kind]));
        jot_set(m, i, "new", jot_whole(m, view_of(g, s->pic[kind].p, s->pic[kind].n, NULL)));      // among the views of the new file already
        jot_push(m, images, i);
        jot_set(m, t, "source", jot_whole(m, (int64_t)images->n - 1));
        if (hard) {
            Tree *samplers = list_in(g, "samplers"), *q = jot_object(m);
            jot_set(m, q, "magFilter", jot_whole(m, 9728));
            jot_set(m, q, "minFilter", jot_whole(m, 9984));
            jot_push(m, samplers, q);
            jot_set(m, t, "sampler", jot_whole(m, (int64_t)samplers->n - 1));
        }
        jot_push(m, textures, t);
        *at = (uint32_t)textures->n - 1;
    }
    Tree *o = jot_object(m);
    jot_set(m, o, "index", jot_whole(m, *at));
    if (s->metres > 0. && s->metres != 1.) {
        // Ours count up from the foot of a picture, glTF's down from its top.
        const double by = 1. / s->metres;
        Tree *x = jot_object(m), *is = jot_object(m), *scale = jot_list(m), *to = jot_list(m);
        jot_push(m, to, jot_whole(m, 0));
        jot_push(m, to, jot_real(m, 1. - by));
        jot_push(m, scale, jot_real(m, by));
        jot_push(m, scale, jot_real(m, by));
        jot_set(m, is, "offset", to);
        jot_set(m, is, "scale", scale);
        jot_set(m, x, "KHR_texture_transform", is);
        jot_set(m, o, "extensions", x);
    }
    return o;
}
static Tree *object_in(Mem *m, Tree *of, const char *key) { Tree *t = in(of, key); if (!object(t)) { t = jot_object(m); jot_set(m, of, key, t); } return t; }
/// Dressed in the pictures that lie beside the model, over what it says it is.
static void worn(Going *g, Tree *mat, size_t sheet) {
    Mem *m = g->m;
    const AbroadSheet *s = &g->sheets[sheet];
    const bool hard = jot_yes(relay(mat, "crisp")), hair = object(relay(mat, "hair"));
    Tree *pbr = object_in(m, mat, "pbrMetallicRoughness");
    double there = 1.;
    if (s->pic[ABROAD_COLOR].p) {
        // The colour it had stood for the picture. How far it is seen through does not.
        if (jot_f64(jot_at(jot_get(pbr, "baseColorFactor"), 3), &there) && there < 1.) jot_set(m, pbr, "baseColorFactor", jot_reals32(m, (const float[]){1.f, 1.f, 1.f, (float)there}, 4));
        else jot_drop(pbr, "baseColorFactor");
        jot_set(m, pbr, "baseColorTexture", shown(g, sheet, ABROAD_COLOR, hard));
        const uint8_t *p = s->pic[ABROAD_COLOR].p;
        if (s->pic[ABROAD_COLOR].n > 25 && p[25] == 6 && jot_none(jot_get(mat, "alphaMode"))) {
            jot_set(m, mat, "alphaMode", jot_words(m, jot_t(s->over || there < 1. ? "BLEND" : "MASK")));
            if (!s->over) jot_set(m, mat, "doubleSided", jot_bool(m, true));
        }
    }
    if (s->pic[ABROAD_ORM].p) {
        jot_drop(pbr, "roughnessFactor");
        // Hair is no metal, and says in that channel which hair is which.
        if (hair) jot_set(m, pbr, "metallicFactor", jot_whole(m, 0)); else jot_drop(pbr, "metallicFactor");
        jot_set(m, pbr, "metallicRoughnessTexture", shown(g, sheet, ABROAD_ORM, hard));
        jot_set(m, mat, "occlusionTexture", shown(g, sheet, ABROAD_ORM, hard));
    }
    if (s->pic[ABROAD_NORMAL].p) jot_set(m, mat, "normalTexture", shown(g, sheet, ABROAD_NORMAL, hard));
    if (s->pic[ABROAD_GLOW].p) {
        jot_set(m, mat, "emissiveTexture", shown(g, sheet, ABROAD_GLOW, hard));
        if (jot_none(jot_get(mat, "emissiveFactor"))) jot_set(m, mat, "emissiveFactor", jot_reals32(m, (const float[]){1.f, 1.f, 1.f}, 3));
    }
}
/// A material that is only a name is white metal to whoever reads glTF: it gets the colour that render and view here give that name.
static void named(Going *g, Tree *mat) {
    Mem *m = g->m;
    float color[3], metal, rough, glass;
    Text name = {"", 0};
    jot_word(jot_get(mat, "name"), &name);
    g->guess(name, color, &metal, &rough, &glass);
    Tree *pbr = object_in(m, mat, "pbrMetallicRoughness");
    if (!jot_none(jot_get(pbr, "baseColorFactor"))) return;
    jot_set(m, pbr, "baseColorFactor", jot_reals32(m, (const float[]){color[0], color[1], color[2], 1.f}, 4));
    if (jot_none(jot_get(pbr, "metallicFactor"))) jot_set(m, pbr, "metallicFactor", jot_real32(m, metal));
    if (jot_none(jot_get(pbr, "roughnessFactor"))) jot_set(m, pbr, "roughnessFactor", jot_real32(m, rough));
    if (glass > 0.f && !object(jot_get(mat, "extensions"))) { Tree *x = jot_object(m); jot_set(m, x, "transmissionFactor", jot_real32(m, glass)); jot_set(m, object_in(m, mat, "extensions"), "KHR_materials_transmission", x); }
}
/// Every place in a material that names a picture.
typedef void (*Naming)(void *of, Tree *t);
static void each_picture(Tree *mat, Naming to, void *of, unsigned deep) {
    if (!object(mat) || deep > 100) return;
    for (size_t i = 0; i < mat->n; i++) { if (jot_alike(mat->p[i].key, jot_t("extras"))) continue; if (jot_ends(mat->p[i].key, "Texture") && object(mat->p[i].is)) to(of, mat->p[i].is); each_picture(mat->p[i].is, to, of, deep + 1); }
}
typedef struct { Mem *m; Kept *k; bool seconds[8]; } Named;
static void picture_wanted(void *of, Tree *t) {
    Named *n = of;
    uint64_t c = 0;
    want(n->k, in(t, "index"));
    const Tree *x = jot_get(jot_get(jot_get(t, "extensions"), "KHR_texture_transform"), "texCoord");
    if ((jot_u64(jot_none(x) ? jot_get(t, "texCoord") : x, &c)) && c < 8) n->seconds[c] = true;
}
static void picture_moved(void *of, Tree *t) { Named *n = of; moved(n->m, n->k, t, "index"); }

/// What the points say that only our own shaders understand.
static void plain_points(Going *g) {
    Tree *meshes = in(g->doc, "meshes"), *mats = in(g->doc, "materials");
    for (size_t i = 0; i < many(meshes); i++) {
        Tree *prims = in(meshes->p[i].is, "primitives");
        for (size_t k = 0; k < many(prims); k++) {
            uint64_t at = UINT64_MAX;
            Tree *a = in(prims->p[k].is, "attributes"), *mat;
            jot_u64(jot_get(prims->p[k].is, "material"), &at);
            mat = nth(mats, at);
            if (!object(a)) continue;
            Kept none;
            memset(&none, 0, sizeof none);
            Named n = {.m = g->m, .k = &none};
            if (mat) each_picture(mat, picture_wanted, &n, 0);
            // A crowd's dye and the layers of a pelt are colours; else they are wear and dirt.
            const bool dyed = mat && (jot_yes(relay(mat, "tint")) || object(relay(mat, "fur")));
            size_t to = 0;
            for (size_t q = 0; q < a->n; q++) {
                const Text key = a->p[q].key;
                bool stays = !jot_starts(key, "_") && (dyed || !jot_starts(key, "COLOR_"));
                for (size_t c = 1; c < 8; c++) stays &= n.seconds[c] || !jot_alike(key, jot_t(jot_fmt(g->m, "TEXCOORD_%zu", c)));
                if (stays) a->p[to++] = a->p[q];
            }
            a->n = to;
        }
    }
}
/// A point hangs on up to eight bones here. three.js, many viewers and Windows read four: the four that hold it most, which ours stand first, hold it alone then.
static void four_bones(Going *g) {
    Mem *m = g->m;
    Tree *meshes = in(g->doc, "meshes"), *numbers = in(g->doc, "accessors"), *views = in(g->doc, "bufferViews");
    Ids now = {0};
    SIZED(m, now, many(numbers));
    FILL(now, UINT32_MAX);
    for (size_t i = 0; i < many(meshes); i++) {
        Tree *prims = in(meshes->p[i].is, "primitives");
        for (size_t k = 0; k < many(prims); k++) {
            Tree *a = in(prims->p[k].is, "attributes");
            uint64_t at, view, from = 0, more = 0, count, kind, wide = 16;
            if (!object(a) || jot_none(jot_get(a, "JOINTS_1")) || !jot_u64(jot_get(a, "WEIGHTS_0"), &at) || at >= now.n) continue;
            if (AT(now, at) == UINT32_MAX) {
                const Tree *was = numbers->p[at].is, *v = jot_u64(jot_get(was, "bufferView"), &view) ? nth(views, view) : NULL;
                if (!v || !jot_none(jot_get(was, "sparse")) || !jot_is(jot_get(was, "type"), "VEC4") || !jot_u64(jot_get(was, "componentType"), &kind) || kind != 5126 || !jot_u64(jot_get(was, "count"), &count)) continue;
                jot_u64(jot_get(v, "byteOffset"), &from);
                jot_u64(jot_get(was, "byteOffset"), &more);
                jot_u64(jot_get(v, "byteStride"), &wide);
                if (wide < 16 || wide > 255 || !count || count > g->n / 16 || from > g->n || more > g->n - from || (count - 1) * wide + 16 > g->n - from - more) continue;
                Floats w = {0};
                SIZED(m, w, count * 4);
                for (size_t p = 0; p < count; p++) {
                    float *x = SPAN(w, p * 4, 4), sum = 0.f;
                    memcpy(x, g->bin + from + more + p * wide, 16);
                    for (int q = 0; q < 4; q++) sum += x[q];
                    if (sum > 0.f && isfinite(sum)) for (int q = 0; q < 4; q++) x[q] /= sum;
                }
                Tree *is = jot_object(m), *like = jot_object(m);
                jot_set(m, like, "target", jot_whole(m, 34962));
                jot_set(m, is, "new", jot_whole(m, view_of(g, w.p, w.n * sizeof *w.p, like)));
                jot_set(m, is, "componentType", jot_whole(m, 5126));
                jot_set(m, is, "count", jot_whole(m, (int64_t)count));
                jot_set(m, is, "type", jot_words(m, jot_t("VEC4")));
                jot_push(m, numbers, is);
                now.p[at] = (uint32_t)numbers->n - 1;
            }
            jot_set(m, a, "WEIGHTS_0", jot_whole(m, AT(now, at)));
            size_t to = 0;
            for (size_t q = 0; q < a->n; q++) {
                const Text key = a->p[q].key;
                if ((!jot_starts(key, "JOINTS_") && !jot_starts(key, "WEIGHTS_")) || jot_ends(key, "_0")) a->p[to++] = a->p[q];
            }
            a->n = to;
        }
    }
}
static void looks(Going *g) {
    Mem *m = g->m;
    Tree *mats = in(g->doc, "materials");
    for (size_t i = 0; i < many(mats); i++) {
        Tree *mat = mats->p[i].is, *extras = in(mat, "extras");
        Text name;
        if (!object(mat)) continue;
        if (object(extras)) jot_drop(extras, "relay_grain");
        if (object(extras) && !extras->n) jot_drop(mat, "extras");
        if (jot_word(jot_get(mat, "name"), &name) && jot_none(jot_get(jot_get(mat, "pbrMetallicRoughness"), "baseColorTexture")))
            for (size_t k = 0; k < g->n_sheets; k++) if (jot_alike(bare(name), bare(jot_t(g->sheets[k].material)))) { worn(g, mat, k); break; }
        const Tree *pbr = jot_get(mat, "pbrMetallicRoughness");
        if (jot_none(jot_get(pbr, "baseColorTexture")) && jot_none(jot_get(pbr, "baseColorFactor"))) named(g, mat);
    }
    (void)m;
}

// ---- the points of each part
/// `n` rows of `wide` bytes, `step` apart, in the file or among what is new.
typedef struct { const uint8_t *p; size_t n, step, wide; uint64_t kind; int many; } Row;
static size_t bytes_of(uint64_t kind) { return kind == 5120 || kind == 5121 ? 1 : kind == 5122 || kind == 5123 ? 2 : kind == 5125 || kind == 5126 ? 4 : 0; }
static bool row_of(const Going *g, const Tree *at, uint64_t kind, int numbers, uint64_t count, Row *r) {
    uint64_t i, from = 0, more = 0, step;
    const bool new = jot_u64(jot_get(at, "new"), &i);
    const Tree *v = new ? nth(g->views, i) : jot_u64(jot_get(at, "bufferView"), &i) ? nth(jot_get(g->doc, "bufferViews"), i) : NULL;
    const size_t n = new ? g->to.n : g->n, wide = bytes_of(kind) * (size_t)numbers;
    if (!v || !wide || !count) return false;
    jot_u64(jot_get(v, "byteOffset"), &from);
    if (!new) jot_u64(jot_get(at, "byteOffset"), &more);
    step = wide;
    jot_u64(jot_get(v, "byteStride"), &step);
    if (step < wide || step > 255 || wide > n || count > n / wide || from > n || more > n - from || (count - 1) * step + wide > n - from - more) return false;
    *r = (Row){(new ? g->to.p : g->bin) + from + more, count, step, wide, kind, numbers};
    return true;
}
static bool row(const Going *g, const Tree *a, Row *r) {
    static const char *const TYPE[] = {"SCALAR", "VEC2", "VEC3", "VEC4"};
    uint64_t kind, count;
    for (int k = 0; a && k < 4; k++) if (jot_is(jot_get(a, "type"), TYPE[k])) return jot_u64(jot_get(a, "componentType"), &kind) && jot_u64(jot_get(a, "count"), &count) && row_of(g, a, kind, k + 1, count, r);
    return false;
}
static double number_at(const Row *r, size_t i, int c) {
    const uint8_t *p = r->p + i * r->step + (size_t)c * bytes_of(r->kind);
    float f;
    switch (r->kind) {
        case 5126: memcpy(&f, p, 4); return (double)f;
        case 5125: return (double)word_at(p);
        case 5123: return (double)(p[0] | p[1] << 8);
        case 5122: return (double)(int16_t)(p[0] | p[1] << 8);
        case 5120: return (double)(int8_t)p[0];
        default: return (double)p[0];
    }
}
static Tree *new_view(Going *g, const Bytes *b, int target, size_t step) {
    Tree *like = target || step ? jot_object(g->m) : NULL;
    if (target) jot_set(g->m, like, "target", jot_whole(g->m, target));
    if (step) jot_set(g->m, like, "byteStride", jot_whole(g->m, (int64_t)step));
    return jot_whole(g->m, view_of(g, b->p, b->n, like));
}
/// The least and the most of a list of numbers as it is now, where they were told before; `with_none`: of points that do not move too.
static void ends(Going *g, Tree *a, const Row *r, bool with_none) {
    Mem *m = g->m;
    if (jot_none(jot_get(a, "min")) || jot_none(jot_get(a, "max"))) return;
    Tree *lo = jot_list(m), *hi = jot_list(m);
    for (int c = 0; c < r->many; c++) {
        double x = with_none ? 0. : HUGE_VAL, y = with_none ? 0. : -HUGE_VAL;
        for (size_t i = 0; i < r->n; i++) { const double v = number_at(r, i, c); x = v < x ? v : x; y = v > y ? v : y; }
        if (!(x <= y) || !isfinite(x) || !isfinite(y)) x = y = 0.;
        jot_push(m, lo, r->kind == 5126 ? jot_real32(m, (float)x) : jot_whole(m, (int64_t)x));
        jot_push(m, hi, r->kind == 5126 ? jot_real32(m, (float)y) : jot_whole(m, (int64_t)y));
    }
    jot_set(m, a, "min", lo);
    jot_set(m, a, "max", hi);
}
/// Where each point of the old list goes, UINT32_MAX for what nothing names; those that stay keep their order.
typedef struct { Ids to; size_t n; Floats shift; } Goes;
/// One list of numbers for the points that stay, among the accessors; UINT32_MAX for one that is not understood. `still`: a shape that moves none of them.
static uint32_t gathered(Going *g, uint64_t at, const Goes *w, bool places, bool *still) {
    Mem *m = g->m;
    Tree *numbers = in(g->doc, "accessors"), *was = nth(numbers, at), *few = in(was, "sparse"), *a;
    Bytes b = {0}, which = {0};
    uint64_t kind, count, some = 0, index;
    Row r = {0}, i;
    if (!object(was) || !jot_u64(jot_get(was, "count"), &count) || count != w->to.n) return UINT32_MAX;
    a = jot_copy(m, was);
    jot_drop(a, "bufferView"); jot_drop(a, "byteOffset"); jot_drop(a, "sparse"); jot_drop(a, "new");
    if (few) {
        // Only what a face's shape moves is said: of that, what stays.
        if (!jot_none(jot_get(was, "bufferView")) || !jot_is(jot_get(was, "type"), "VEC3") || !jot_u64(jot_get(was, "componentType"), &kind) || kind != 5126 || !jot_u64(jot_get(few, "count"), &some) ||
            !jot_u64(jot_get(jot_get(few, "indices"), "componentType"), &index) || !row_of(g, jot_get(few, "values"), kind, 3, some, &r) || !row_of(g, jot_get(few, "indices"), index, 1, some, &i)) return UINT32_MAX;
        for (size_t k = 0; k < some; k++) {
            const double v = number_at(&i, k, 0);
            if (!(v >= 0. && v < (double)count)) return UINT32_MAX;
            const uint32_t to = AT(w->to, (size_t)v);
            if (to != UINT32_MAX) { bytes_put(m, &b, r.p + k * r.step, r.wide); put_word(m, &which, to); }
        }
        // Nothing of it: one point says that it stays, for assimp reads no list that has no numbers.
        *still = !b.n;
        if (!b.n) { put_word(m, &which, 0); for (int k = 0; k < 3; k++) put_word(m, &b, 0); }
        Tree *s = jot_object(m), *x = jot_object(m), *y = jot_object(m);
        jot_set(m, x, "new", new_view(g, &which, 0, 0));
        jot_set(m, x, "componentType", jot_whole(m, 5125));
        jot_set(m, y, "new", new_view(g, &b, 0, 0));
        jot_set(m, s, "count", jot_whole(m, (int64_t)(b.n / 12)));
        jot_set(m, s, "indices", x);
        jot_set(m, s, "values", y);
        jot_set(m, a, "sparse", s);
        r = (Row){b.p, b.n / 12, 12, 12, kind, 3};
        ends(g, a, &r, b.n / 12 < w->n);
    } else {
        if (!row(g, was, &r)) return UINT32_MAX;
        const size_t step = (r.wide + 3) / 4 * 4;                // each on a word of four bytes
        for (size_t k = 0; k < count; k++) {
            if (AT(w->to, k) == UINT32_MAX) continue;
            bytes_put(m, &b, r.p + k * r.step, r.wide);
            for (size_t q = r.wide; q < step; q++) PUSH(m, b, 0);
            if (places && w->shift.n && r.kind == 5126 && r.many == 3) {
                float x[3];
                uint8_t *to = SPAN(b, b.n - 12, 12);
                memcpy(x, to, 12);
                for (size_t c = 0; c < 3; c++) x[c] += AT(w->shift, k * 3 + c);
                memcpy(to, x, 12);
            }
        }
        r = (Row){b.p, w->n, step, r.wide, r.kind, r.many};
        ends(g, a, &r, false);
        jot_set(m, a, "new", new_view(g, &b, 34962, step == r.wide ? 0 : step));
    }
    jot_set(m, a, "count", jot_whole(m, (int64_t)w->n));
    jot_push(m, numbers, a);
    return (uint32_t)numbers->n - 1;
}
/// A coat is up to twelve skins over each other, each seen through where it has no hair. A program that follows light goes through eight such at most (Blender's Cycles as it
/// comes) and is black behind them: four are left, from the skin out, and hardly look otherwise. They stand one behind the other, each the first one again.
enum { COATS = 4, MOST_COATS = 24 };
static size_t coats(Going *g, Ids *corners) {
    const size_t tris = corners->n / 3;
    for (size_t l = MOST_COATS; l > COATS; l--) {
        const size_t each = tris / l * 3;
        if (tris % l || !each) continue;
        bool is = true;
        for (size_t k = 1; k < l && is; k++) {
            const uint32_t *a = SPAN(*corners, 0, each), *b = SPAN(*corners, k * each, each);
            const uint32_t on = b[0] - a[0];
            for (size_t i = 0; i < each && is; i++) is = b[i] - a[i] == on && on;
        }
        if (!is) continue;
        Ids few = {0};
        for (size_t q = 0; q < COATS; q++) { const size_t k = (2 * q + 1) * l / (2 * COATS); for (size_t i = 0; i < each; i++) PUSH(g->m, few, AT(*corners, k * each + i)); }
        *corners = few;
        return COATS;
    }
    return 0;
}
/// A card with a face each way, in one place: whoever draws both sides cannot tell which is in front, and shows them in each other's shade. Each goes a hair's breadth out its own way.
enum { MOST_CARDS = 1024 };
static void cards(Going *g, const Row *at, const Ids *corners, Goes *w) {
    const size_t n = corners->n / 3;
    if (!n || n > MOST_CARDS || at->kind != 5126 || at->many != 3) return;
    Floats p = {0}, way = {0}, shift = {0};
    float lo[3] = {INFINITY, INFINITY, INFINITY}, hi[3] = {-INFINITY, -INFINITY, -INFINITY}, span = 0.f;
    for (size_t i = 0; i < n * 3; i++) for (int c = 0; c < 3; c++) { const float x = (float)number_at(at, AT(*corners, i), c); if (!isfinite(x)) return; PUSH(g->m, p, x); lo[c] = leastf(lo[c], x); hi[c] = mostf(hi[c], x); }
    for (int c = 0; c < 3; c++) span += (hi[c] - lo[c]) * (hi[c] - lo[c]);
    span = 2e-4f * sqrtf(span);
    for (size_t t = 0; t < n; t++) {
        const float *a = SPAN(p, t * 9, 9), u[3] = {a[3] - a[0], a[4] - a[1], a[5] - a[2]}, v[3] = {a[6] - a[0], a[7] - a[1], a[8] - a[2]}, x[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        const float l = sqrtf(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
        if (!(l > 0.f) || !isfinite(l)) return;
        for (int c = 0; c < 3; c++) PUSH(g->m, way, x[c] / l);
    }
    for (size_t t = 0; t < n; t++) {
        const float *a = SPAN(p, t * 9, 9);
        bool twin = false;
        for (size_t o = 0; o < n && !twin; o++) {
            const float *b = SPAN(p, o * 9, 9);
            for (int k = 0; k < 3 && !twin; k++) { twin = o != t; for (int q = 0; q < 3 && twin; q++) twin = !memcmp(a + 3 * q, b + 3 * ((k + 3 - q) % 3), 12); }
        }
        if (!twin) return;
    }
    SIZED(g->m, shift, at->n * 3);
    for (size_t t = 0; t < n; t++) for (size_t k = 0; k < 3; k++) for (size_t c = 0; c < 3; c++) AT(shift, (size_t)AT(*corners, t * 3 + k) * 3 + c) += AT(way, t * 3 + c);
    for (size_t i = 0; i < at->n; i++) { float *x = SPAN(shift, i * 3, 3); const float l = sqrtf(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]); for (int c = 0; c < 3; c++) x[c] = l > .1f ? x[c] / l * span : 0.f; }
    w->shift = shift;
}
/// Every part has the points it names and no others. In our files all parts of a thing name theirs in one list, which is as good glTF; assimp falls over it where one part of
/// several has colours at its points, and what no part names any more is weight that is carried about.
static void own_points(Going *g, Tree *prim) {
    Mem *m = g->m;
    Tree *numbers = in(g->doc, "accessors"), *a = in(prim, "attributes"), *shapes = in(prim, "targets"), *mat = NULL;
    uint64_t at, mode = 4, i;
    Row places, r;
    Ids corners = {0};
    Goes w = {0};
    jot_u64(jot_get(prim, "mode"), &mode);
    if (mode != 4 || !object(a) || !jot_u64(jot_get(a, "POSITION"), &at) || !row(g, nth(numbers, at), &places) || !jot_u64(jot_get(prim, "indices"), &i) || !row(g, nth(numbers, i), &r) || r.many != 1 || r.kind == 5126 || r.n % 3) return;
    for (size_t k = 0; k < r.n; k++) { const double v = number_at(&r, k, 0); if (!(v >= 0. && v < (double)places.n)) return; PUSH(m, corners, (uint32_t)v); }
    if (jot_u64(jot_get(prim, "material"), &i)) mat = nth(in(g->doc, "materials"), i);
    size_t left = 0;
    if (mat && object(relay(mat, "fur")) && (left = coats(g, &corners))) jot_set(m, in(in(in(mat, "extras"), "relay"), "fur"), "layers", jot_whole(m, (int64_t)left));
    cards(g, &places, &corners, &w);
    SIZED(m, w.to, places.n);
    FILL(w.to, UINT32_MAX);
    for (size_t k = 0; k < corners.n; k++) AT(w.to, AT(corners, k)) = 0;
    for (size_t k = 0; k < w.to.n; k++) if (AT(w.to, k) != UINT32_MAX) AT(w.to, k) = (uint32_t)w.n++;
    if (w.n == places.n && !left && !w.shift.n) return;
    // All of them or none.
    Tree *is = jot_object(m), *move = shapes ? jot_list(m) : NULL;
    bool none = false;
    uint32_t still[2] = {UINT32_MAX, UINT32_MAX};
    for (size_t k = 0; k < a->n; k++) {
        const uint32_t to = jot_u64(a->p[k].is, &at) ? gathered(g, at, &w, jot_alike(a->p[k].key, jot_t("POSITION")), &none) : UINT32_MAX;
        if (to == UINT32_MAX) return;
        jot_set_text(m, is, a->p[k].key, jot_whole(m, to));
    }
    for (size_t s = 0; s < many(shapes); s++) {
        Tree *one = jot_object(m), *was = shapes->p[s].is;
        if (!object(was)) return;
        for (size_t k = 0; k < was->n; k++) {
            none = false;
            uint32_t to = jot_u64(was->p[k].is, &at) ? gathered(g, at, &w, false, &none) : UINT32_MAX;
            if (to == UINT32_MAX) return;
            // Most shapes of a face move nothing of its hair: one list says so for all of them.
            const Tree *now = nth(numbers, to);
            uint32_t *same = &still[jot_none(jot_get(now, "min"))];
            if (none) { if (*same == UINT32_MAX) *same = to; else { numbers->n--; to = *same; } }
            jot_set_text(m, one, was->p[k].key, jot_whole(m, to));
        }
        jot_push(m, move, one);
    }
    Bytes b = {0};
    Tree *new = jot_object(m);
    const bool small = w.n < 65535;
    for (size_t k = 0; k < corners.n; k++) { const uint32_t v = AT(w.to, AT(corners, k)); if (small) { PUSH(m, b, (uint8_t)v); PUSH(m, b, (uint8_t)(v >> 8)); } else put_word(m, &b, v); }
    jot_set(m, new, "new", new_view(g, &b, 34963, 0));
    jot_set(m, new, "componentType", jot_whole(m, small ? 5123 : 5125));
    jot_set(m, new, "count", jot_whole(m, (int64_t)corners.n));
    jot_set(m, new, "type", jot_words(m, jot_t("SCALAR")));
    jot_push(m, numbers, new);
    jot_set(m, prim, "indices", jot_whole(m, (int64_t)numbers->n - 1));
    jot_set(m, prim, "attributes", is);
    if (move) jot_set(m, prim, "targets", move);
}
static void each_part(Going *g) { Tree *l = in(g->doc, "meshes"); for (size_t i = 0; i < many(l); i++) { Tree *p = in(l->p[i].is, "primitives"); for (size_t k = 0; k < many(p); k++) own_points(g, p->p[k].is); } }

// ---- the file, of what is left
static void numbers_wanted(Going *g, Kept *k, bool move) {
    Mem *m = g->m;
#define ONE(of, key) do { if (move) moved(m, k, of, key); else want(k, in(of, key)); } while (0)
    Tree *l = in(g->doc, "meshes");
    for (size_t i = 0; i < many(l); i++) {
        Tree *p = in(l->p[i].is, "primitives");
        for (size_t q = 0; q < many(p); q++) {
            Tree *a = in(p->p[q].is, "attributes"), *t = in(p->p[q].is, "targets");
            ONE(p->p[q].is, "indices");
            for (size_t c = 0; object(a) && c < a->n; c++) { const char *key = jot_word_of(m, a->p[c].key); ONE(a, key); }
            for (size_t s = 0; s < many(t); s++) for (size_t c = 0; object(t->p[s].is) && c < t->p[s].is->n; c++) { const char *key = jot_word_of(m, t->p[s].is->p[c].key); ONE(t->p[s].is, key); }
        }
    }
    l = in(g->doc, "skins");
    for (size_t i = 0; i < many(l); i++) ONE(l->p[i].is, "inverseBindMatrices");
    l = in(g->doc, "animations");
    for (size_t i = 0; i < many(l); i++) { Tree *s = in(l->p[i].is, "samplers"); for (size_t q = 0; q < many(s); q++) { ONE(s->p[q].is, "input"); ONE(s->p[q].is, "output"); } }
#undef ONE
}
/// A view of the old file in the new one, its numbers with it.
static bool taken(Going *g, Tree *of) {
    uint64_t i, from = 0, n;
    const Tree *was = in(of, "bufferView"), *views = jot_get(g->doc, "bufferViews");
    if (!was) return true;
    const Tree *v = jot_u64(was, &i) ? nth(views, i) : NULL;
    if (!v) return false;
    jot_u64(jot_get(v, "byteOffset"), &from);
    if (!jot_u64(jot_get(v, "byteLength"), &n) || from > g->n || n > g->n - from) return false;
    uint32_t *at = &AT(g->had, i);
    if (*at == UINT32_MAX) *at = view_of(g, g->bin + from, n, v);
    jot_set(g->m, of, "bufferView", jot_whole(g->m, *at));
    return true;
}
static void names_in(const Tree *t, Mem *m, Tree *all, unsigned deep) {
    if (deep > 200 || (t->kind != JSON_OBJECT && t->kind != JSON_LIST)) return;
    for (size_t i = 0; i < t->n; i++) {
        if (t->kind == JSON_OBJECT && jot_alike(t->p[i].key, jot_t("extras"))) continue;
        if (t->kind == JSON_OBJECT && jot_alike(t->p[i].key, jot_t("extensions")) && object(t->p[i].is)) for (size_t k = 0; k < t->p[i].is->n; k++) {
            bool had = false;
            for (size_t q = 0; q < all->n; q++) had |= jot_is(all->p[q].is, jot_word_of(m, t->p[i].is->p[k].key));
            if (!had) jot_push(m, all, jot_words(m, t->p[i].is->p[k].key));
        }
        names_in(t->p[i].is, m, all, deep + 1);
    }
}
static const char *gone(Going *g) {
    Mem *m = g->m;
    // Which pictures are still worn.
    Tree *mats = in(g->doc, "materials"), *textures = in(g->doc, "textures"), *images = in(g->doc, "images"), *accessors = in(g->doc, "accessors");
    Kept texture = nothing_kept(m, many(textures)), image = nothing_kept(m, many(images)), number = nothing_kept(m, many(accessors));
    Named n = {.m = m, .k = &texture};
    for (size_t i = 0; i < many(mats); i++) each_picture(mats->p[i].is, picture_wanted, &n, 0);
    only(&texture, textures);
    for (size_t i = 0; i < many(mats); i++) each_picture(mats->p[i].is, picture_moved, &n, 0);
    for (size_t i = 0; i < many(textures); i++) want(&image, in(textures->p[i].is, "source"));
    only(&image, images);
    for (size_t i = 0; i < many(textures); i++) moved(m, &image, textures->p[i].is, "source");
    numbers_wanted(g, &number, false);
    only(&number, accessors);
    numbers_wanted(g, &number, true);
    SIZED(m, g->had, many(in(g->doc, "bufferViews")));
    FILL(g->had, UINT32_MAX);
    for (size_t i = 0; i < many(accessors); i++) {
        Tree *few = in(accessors->p[i].is, "sparse"), *new = in(accessors->p[i].is, "new");
        for (int k = 0; few && k < 2; k++) { Tree *q = in(few, k ? "values" : "indices"), *is = in(q, "new"); if (is) { jot_set(m, q, "bufferView", is); jot_drop(q, "new"); if (k) few = NULL; } }
        if (new) { jot_set(m, accessors->p[i].is, "bufferView", new); jot_drop(accessors->p[i].is, "new"); continue; }
        if (!taken(g, accessors->p[i].is) || (few && (!taken(g, in(few, "indices")) || !taken(g, in(few, "values"))))) return BAD "it is cut short";
    }
    for (size_t i = 0; i < many(images); i++) {
        Tree *x = images->p[i].is, *new = in(x, "new");
        if (new) { jot_set(m, x, "bufferView", new); jot_drop(x, "new"); } else if (!taken(g, x)) return BAD "it is cut short";
    }
    static const char *const LISTS[] = {"nodes", "meshes", "materials", "textures", "images", "samplers", "skins", "animations", "accessors"};
    for (size_t i = 0; i < sizeof LISTS / sizeof *LISTS; i++) { const Tree *l = in(g->doc, LISTS[i]); if (l && !many(l)) jot_drop(g->doc, LISTS[i]); }
    return NULL;
}

/// What was made on the way and then made anew is in nothing that is named: the numbers as they lie, without it.
static void close_up(Going *g) {
    Mem *m = g->m;
    Tree *accessors = in(g->doc, "accessors"), *images = in(g->doc, "images"), *views = g->views;
    Kept view = nothing_kept(m, many(views));
    for (int move = 0; move < 2; move++) {
        for (size_t i = 0; i < many(accessors) + many(images); i++) {
            Tree *x = i < many(accessors) ? accessors->p[i].is : images->p[i - many(accessors)].is, *few = in(x, "sparse"), *at[3] = {x, in(few, "indices"), in(few, "values")};
            for (int k = 0; k < 3; k++) if (at[k]) { if (move) moved(m, &view, at[k], "bufferView"); else want(&view, in(at[k], "bufferView")); }
        }
        if (!move) only(&view, views);
    }
    Bytes to = {0};
    for (size_t i = 0; i < many(views); i++) {
        uint64_t from = 0, n = 0;
        jot_u64(jot_get(views->p[i].is, "byteOffset"), &from);
        jot_u64(jot_get(views->p[i].is, "byteLength"), &n);
        while (to.n % 4) PUSH(m, to, 0);
        jot_set(m, views->p[i].is, "byteOffset", jot_whole(m, (int64_t)to.n));
        bytes_put(m, &to, SPAN(g->to, from, n), n);
    }
    g->to = to;
}

const char *abroad_glb(Mem *m, const void *glb, size_t n, const AbroadSheet *sheets, size_t n_sheets, AbroadGuess guess, Bytes *out) {
    const uint8_t *p = glb;
    JsonWrong w;
    Mem own;
    *out = (Bytes){0};
    if (n < 28 || memcmp(p, "glTF", 4)) return BAD "it does not begin as one";
    const size_t text = word_at(p + 12);
    if (text > n - 28) return BAD "it is cut short";
    size_t bin = word_at(p + 20 + text);
    if (bin > n - 28 - text) return BAD "it is cut short";
    mem_open(&own);
    Going g = {.m = &own, .bin = p + 28 + text, .n = bin, .sheets = sheets, .n_sheets = n_sheets, .guess = guess};
    const char *why = NULL;
    g.doc = jot_read(&own, (Text){(const char *)p + 20, text}, &w);
    if (!object(g.doc)) why = BAD "what it says of itself is no JSON";
    else {
        g.views = jot_list(&own);
        SIZED(&own, g.textures, n_sheets * ABROAD_PICTURES);
        FILL(g.textures, UINT32_MAX);
        no_nulls(g.doc, 0);
        // The word by which a new one is known here (`gone`) is nobody else's.
        for (int k = 0; k < 2; k++) { Tree *l = in(g.doc, k ? "images" : "accessors"); for (size_t i = 0; i < many(l); i++) if (object(l->p[i].is)) { jot_drop(l->p[i].is, "new"); Tree *few = in(l->p[i].is, "sparse"); for (int q = 0; q < 2; q++) { Tree *x = in(few, q ? "values" : "indices"); if (object(x)) jot_drop(x, "new"); } } }
        no_hulls(&g);
        no_ink(&g);
        looks(&g);
        plain_points(&g);
        four_bones(&g);
        each_part(&g);
        why = gone(&g);
        if (!why) close_up(&g);
    }
    if (!why) {
        Tree *used = jot_list(&own), *buffers = jot_list(&own), *one = jot_object(&own);
        while (g.to.n % 4) PUSH(&own, g.to, 0);
        jot_set(&own, one, "byteLength", jot_whole(&own, (int64_t)g.to.n));
        jot_push(&own, buffers, one);
        jot_set(&own, g.doc, "bufferViews", g.views);
        jot_set(&own, g.doc, "buffers", buffers);
        names_in(g.doc, &own, used, 0);
        jot_drop(g.doc, "extensionsUsed");
        if (used->n) jot_set(&own, g.doc, "extensionsUsed", used);
        const Text t = jot_text(&own, g.doc, false);
        const size_t long_ = (t.n + 3) / 4 * 4, total = 28 + long_ + g.to.n;
        if (total > UINT32_MAX) why = "a .glb holds no more than 4 GB";
        else {
            bytes_put(m, out, "glTF", 4); put_word(m, out, 2); put_word(m, out, total); put_word(m, out, long_); bytes_put(m, out, "JSON", 4);
            bytes_put(m, out, t.p, t.n);
            for (size_t i = t.n; i < long_; i++) PUSH(m, *out, ' ');
            put_word(m, out, g.to.n); bytes_put(m, out, "BIN\0", 4); bytes_put(m, out, g.to.p, g.to.n);
        }
    }
    mem_close(&own);
    return why;
}
