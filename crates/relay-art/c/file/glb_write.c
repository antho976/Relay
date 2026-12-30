#include "file/glb.h"
#include <math.h>
#include <stdio.h>

typedef struct { uint32_t place, next; float normal[3], uv[2]; uint8_t color[4]; float tangent[4], uv2[2]; } Made;
uint32_t grain_library_of(const void *png, size_t n);       // stuff/grain.h
enum { SAME_FROM = offsetof(Made, normal), FLOAT = 5126 };
_Static_assert(sizeof(Made) == 56, "no holes: what makes two corners one vertex is compared as bytes");
LIST(Made, Mades);
LIST(uint32_t, Whole);

typedef struct { const uint8_t *p; size_t n, at; } Shown;
LIST(Shown, Showns);
typedef struct {
    Mem *m;
    Bytes bin;
    Showns shown;                    // the pictures that are in it, each once however many materials it is handed in with
    JsonOut views, says, images;     // what is held where, what it is, and the pictures
    size_t n_views, n_says, n_images;
} Buf;

static size_t view(Buf *b, const void *p, size_t n, unsigned target) {
    while (b->bin.n % 4) PUSH(b->m, b->bin, 0);
    json_open(&b->views, '{');
    json_key(&b->views, "buffer"); json_whole(&b->views, 0);
    json_key(&b->views, "byteOffset"); json_whole(&b->views, b->bin.n);
    json_key(&b->views, "byteLength"); json_whole(&b->views, n);
    if (target) { json_key(&b->views, "target"); json_whole(&b->views, target); }
    json_close(&b->views, '}');
    bytes_put(b->m, &b->bin, p, n);
    return b->n_views++;
}
static JsonOut *says(Buf *b, size_t at, unsigned kind, bool share_of_one, size_t count, const char *type) {
    JsonOut *o = &b->says;
    json_open(o, '{');
    json_key(o, "bufferView"); json_whole(o, at);
    json_key(o, "componentType"); json_whole(o, kind);
    if (share_of_one) { json_key(o, "normalized"); json_word(o, "true"); }
    json_key(o, "count"); json_whole(o, count);
    json_key(o, "type"); json_say(o, type);
    return o;
}
static size_t floats(Buf *b, const float *p, size_t count, size_t each, bool ends) {
    static const char *const TYPE[5] = {"", "", "VEC2", "VEC3", "VEC4"};
    size_t at = view(b, p, count * each * sizeof *p, 34962);
    JsonOut *o = says(b, at, FLOAT, false, count, TYPE[each]);
    if (ends && count) for (int high = 0; high < 2; high++) {
        json_key(o, high ? "max" : "min");
        json_open(o, '[');
        for (size_t k = 0; k < each; k++) {
            float far = high ? -3.40282347e+38f : 3.40282347e+38f;
            // Of 0 and -0, which are equal, the last: so does Rust's `min` as it is built for this processor.
            for (size_t i = 0; i < count; i++) { float x = p[i * each + k]; if (high ? x >= far : x <= far) far = x; }
            json_real32(o, far);
        }
        json_close(o, ']');
    }
    json_close(o, '}');
    return b->n_says++;
}
static size_t indices(Buf *b, const uint32_t *p, size_t n, size_t vertices) {
    size_t at;
    bool small = vertices <= UINT16_MAX;
    if (small) {
        LIST(uint16_t, Shorts);
        Shorts s = {0};
        SIZED(b->m, s, n);
        for (size_t i = 0; i < n; i++) s.p[i] = (uint16_t)p[i];
        at = view(b, s.p, n * 2, 34963);
    } else at = view(b, p, n * 4, 34963);
    json_close(says(b, at, small ? 5123 : 5125, false, n, "SCALAR"), '}');
    return b->n_says++;
}

// ---- looks

static float length(const float *v) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
static void y_up(float *to, const float *p) { to[0] = p[0]; to[1] = p[2]; to[2] = -p[1]; }

/// A tangent as glTF wants it: of unit length. Where a triangle's UVs have no area there is none to find, and any
/// direction across the normal is as good.
static void tangent(float *to, const float *t, const float *n) {
    // One that was found is kept to the bit: the normal map was baked against it.
    float l = length(t);
    if (fabsf(l - 1.f) < 1e-3f) { memcpy(to, t, 12); return; }
    if (l > 1e-6f && isfinite(l)) { for (int k = 0; k < 3; k++) to[k] = t[k] / l; return; }
    // The axis least like the normal, made square to it.
    float a[3] = {0.f, 1.f, 0.f};
    if (fabsf(n[0]) < 0.9f) { a[0] = 1.f; a[1] = 0.f; }
    float d = a[0] * n[0] + a[1] * n[1] + a[2] * n[2];
    for (int k = 0; k < 3; k++) to[k] = a[k] - n[k] * d;
    l = length(to);
    if (!(l > 1e-12f)) l = 1e-12f;
    for (int k = 0; k < 3; k++) to[k] = to[k] / l;
}

/// A colour for a number, the same each time.
static void palette(uint64_t seed, float to[3]) {
    float h = (float)((seed * 0x9E3779B97F4A7C15u) >> 40) / (float)(1u << 24);
    // One saturation and one value, so every colour is seen on grey.
    const float s = 0.45f, v = 0.85f;
    float i = floorf(h * 6.f), f = h * 6.f - i, p = v * (1.f - s), q = v * (1.f - s * f), t = v * (1.f - s * (1.f - f));
    const float is[6][3] = {{v, t, p}, {q, v, p}, {p, v, t}, {p, q, v}, {t, p, v}, {v, p, q}};
    memcpy(to, is[(int)i % 6], 12);
}
static uint64_t seed_of(const char *text) {
    uint64_t h = 0xcbf29ce484222325u;
    for (; *text; text++) h = (h ^ (uint8_t)*text) * 0x100000001b3u;
    return h;
}

static void color_of(const GlbMesh *g, GlbLook look, size_t c, uint8_t to[4]) {
    static const uint8_t white[4] = {255, 255, 255, 255}, none[4] = {0};
    const uint8_t *k = g->color ? g->color[c] : look == GLB_GAME ? white : none;
    to[3] = 255;
    switch (look) {
        case GLB_GAME: memcpy(to, k, 4); return;
        case GLB_MATERIALS: memcpy(to, white, 4); return;
        case GLB_WEAR: memset(to, k[0] > 40 ? k[0] : 40, 3); return;
        case GLB_DIRT: memset(to, 255 - k[1], 3); return;
        case GLB_PARTS: {
            float p[3];
            palette((uint64_t)(g->part ? g->part[c / 3] : 0) + 1, p);
            for (int i = 0; i < 3; i++) to[i] = (uint8_t)(p[i] * 255.f);
            return;
        }
        default: give_up("a look there is not");
    }
}

// ---- materials

/// `SM_Axe` is painted with `M_Axe`.
static const char *bare(const char *name) {
    static const char *const OF[4] = {"SM_", "SK_", "S_", "M_"};
    for (int i = 0; i < 4; i++) if (!strncmp(name, OF[i], strlen(OF[i]))) return name + strlen(OF[i]);
    return name;
}
static const GlbMaps *maps_of(const GlbAsk *a, const char *material) {
    for (size_t i = 0; i < a->n_maps; i++) if (!strcmp(a->maps[i].material, material)) return &a->maps[i];
    return NULL;
}
/// A leaf is one sheet, seen from both its sides.
static bool is_leaf(const char *name) {
    static const char *const OF[5] = {"leaves", "leaf", "grass", "fern", "reed"};
    for (; *name; name++) for (int i = 0; i < 5; i++) {
        size_t k = 0;
        while (OF[i][k] && (name[k] >= 'A' && name[k] <= 'Z' ? name[k] + 32 : name[k]) == OF[i][k]) k++;
        if (!OF[i][k]) return true;
    }
    return false;
}

/// Which picture it is in the file.
static size_t image(Buf *b, const GlbMaps *x, MapKind kind, const char *end) {
    for (size_t i = 0; i < b->shown.n; i++) if (b->shown.p[i].p == x->file[kind].p && b->shown.p[i].n == x->file[kind].n) return b->shown.p[i].at;
    PUSH(b->m, b->shown, ((Shown){x->file[kind].p, x->file[kind].n, b->n_images}));
    size_t at = view(b, x->file[kind].p, x->file[kind].n, 0);
    JsonOut *o = &b->images;
    Bytes name = {0};
    bytes_put(b->m, &name, "T_", 2);
    bytes_put(b->m, &name, bare(x->material), strlen(bare(x->material)));
    PUSH(b->m, name, '_');
    bytes_put(b->m, &name, end, strlen(end));
    json_open(o, '{');
    json_key(o, "mimeType"); json_say(o, "image/png");
    json_key(o, "name"); json_say_n(o, (const char *)name.p, name.n);
    json_key(o, "bufferView"); json_whole(o, at);
    json_close(o, '}');
    return b->n_images++;
}
/// Nothing is said of a picture there is not: "normalTexture": null is an error, and three.js stops at it.
static void points_at(JsonOut *o, const char *key, bool is, size_t at) {
    if (!is) return;
    json_key(o, key);
    json_open(o, '{'); json_key(o, "index"); json_whole(o, at); json_close(o, '}');
}
static double rounded(float x, double by) { return round((double)x * by) / by; }

static void material(Buf *b, JsonOut *o, const char *name, const GlbMaps *x, GlbLook look) {
    json_open(o, '{');
    json_key(o, "name"); json_say(o, name);
    bool two = is_leaf(name), painted = x && x->within;
    bool holes = painted && x->file[MAP_COLOR].n > 25 && x->file[MAP_COLOR].p[25] == 6;
    if (two) { json_key(o, "doubleSided"); json_word(o, "true"); }
    if (painted) {
        static const char *const END[MAP_KINDS] = {"BC", "N", "ORM", "E", "Grain", "T"};
        bool is[MAP_KINDS];
        size_t at[MAP_KINDS] = {0};
        for (int k = 0; k < MAP_KINDS; k++) {
            is[k] = x->file[k].p != NULL;
            if (!is[k]) continue;
            at[k] = image(b, x, (MapKind)k, END[k]);
        }
        json_key(o, "pbrMetallicRoughness");
        json_open(o, '{');
        points_at(o, "baseColorTexture", is[MAP_COLOR], at[MAP_COLOR]);
        points_at(o, "metallicRoughnessTexture", is[MAP_ORM], at[MAP_ORM]);
        json_close(o, '}');
        points_at(o, "normalTexture", is[MAP_NORMAL], at[MAP_NORMAL]);
        points_at(o, "occlusionTexture", is[MAP_ORM], at[MAP_ORM]);
        if (is[MAP_GLOW]) {
            points_at(o, "emissiveTexture", true, at[MAP_GLOW]);
            json_key(o, "emissiveFactor");
            json_open(o, '[');
            for (int k = 0; k < 3; k++) json_real(o, 1.);
            json_close(o, ']');
        }
        if (holes) {
            json_key(o, "alphaMode"); json_say(o, x->over ? "BLEND" : "MASK");
            if (!two && !x->over) { json_key(o, "doubleSided"); json_word(o, "true"); }
        }
        // How much of it is glass is said by its material, which is put over this (stuff_onto).
        if (is[MAP_CLEAR]) {
            json_key(o, "extensions"); json_open(o, '{');
            json_key(o, "KHR_materials_transmission"); json_open(o, '{');
            points_at(o, "transmissionTexture", true, at[MAP_CLEAR]);
            json_close(o, '}');
            json_close(o, '}');
        }
        // No part of a glTF material: other tools pass over it.
        if (is[MAP_GRAIN] && x->grained) {
            json_key(o, "extras"); json_open(o, '{');
            json_key(o, "relay_grain"); json_open(o, '{');
            json_key(o, "metres"); json_real(o, rounded(x->metres, 1e5));
            json_key(o, "strength"); json_real(o, rounded(x->strength, 1e3));
            json_key(o, "library"); json_whole(o, grain_library_of(x->file[MAP_GRAIN].p, x->file[MAP_GRAIN].n));
            json_key(o, "texture"); json_whole(o, at[MAP_GRAIN]);
            json_close(o, '}');
            json_close(o, '}');
        }
    }
    if (look != GLB_GAME) {
        float base[3] = {1.f, 1.f, 1.f};
        if (look == GLB_MATERIALS) palette(seed_of(name), base);
        json_key(o, "pbrMetallicRoughness"); json_open(o, '{');
        json_key(o, "baseColorFactor"); json_open(o, '[');
        for (int k = 0; k < 3; k++) json_real32(o, base[k]);
        json_real(o, 1.);
        json_close(o, ']');
        json_key(o, "metallicFactor"); json_real(o, 0.);
        json_key(o, "roughnessFactor"); json_real(o, 0.8);
        json_close(o, '}');
    }
    json_close(o, '}');
}

// ---- the file

static bool good_mesh(const GlbMesh *g, const char *name, Wrong *w) {
    if (g->n % 3 || g->n > UINT32_MAX / 2 || g->many > UINT32_MAX / 2) return file_wrong(w, "%s: %zu corners at %zu places are no triangles that can be written", name, g->n, g->many);
    for (size_t c = 0; c < g->n; c++) if (g->corner[c] >= g->many) return file_wrong(w, "%s: corner %zu is at place %u of %zu", name, c, g->corner[c], g->many);
    return true;
}

/// One vertex for each corner that differs in anything. Those at one place are few, so each place keeps a chain of the
/// vertices made from it, and a corner is compared with those alone.
static void vertices(Mem *m, const GlbMesh *g, GlbLook look, bool tangents, bool second, Mades *made, Whole *of) {
    Whole head = {0};
    SIZED(m, head, g->many);
    FILL(head, UINT32_MAX);
    SIZED(m, *of, g->n);
    // Room for a vertex a place and half as many again, so the list is seldom moved as it grows.
    made->p = mem_grow(m, NULL, &made->cap, g->many + g->many / 2, sizeof *made->p);
    static const float zero[3] = {0};
    for (size_t c = 0; c < g->n; c++) {
        Made v;
        v.place = g->corner[c];
        const float *n = g->normal ? g->normal[c] : zero;
        memcpy(v.normal, n, 12);
        memcpy(v.uv, g->uv ? g->uv[c] : zero, 8);
        color_of(g, look, c, v.color);
        memset(v.tangent, 0, sizeof v.tangent);
        memset(v.uv2, 0, sizeof v.uv2);
        if (tangents) {
            float t[3];
            tangent(t, g->tangent[c], n);
            y_up(v.tangent, t);
            v.tangent[3] = g->tangent_w[c] < 0.f ? -1.f : 1.f;
        }
        if (second) memcpy(v.uv2, g->uv2[c], 8);
        uint32_t *first = &AT(head, v.place), id = *first;
        while (id != UINT32_MAX && memcmp((const char *)&AT(*made, id) + SAME_FROM, (const char *)&v + SAME_FROM, sizeof v - SAME_FROM)) id = made->p[id].next;
        if (id == UINT32_MAX) {
            id = (uint32_t)made->n;
            v.next = *first;
            *first = id;
            PUSH(m, *made, v);
        }
        of->p[c] = id;
    }
    LET_GO(m, head);
}

static bool write_in(Mem *m, Mem *own, const GlbAsk *a, GlbLook look, Bytes *out, Wrong *w) {
    const GlbMesh *g = &a->mesh;
    if (!good_mesh(g, a->name, w)) return false;
    for (size_t i = 0; i < a->n_collision; i++) if (!good_mesh(&a->collision[i], "its collision", w)) return false;
    bool game = look == GLB_GAME, tangents = game && g->tangent && g->tangent_w, second = game && g->uv2;
    Buf b = {.m = own, .views = json_out(own, false), .says = json_out(own, false), .images = json_out(own, false)};
    json_open(&b.views, '[');
    json_open(&b.says, '[');
    json_open(&b.images, '[');
    Mades made = {0};
    Whole of = {0};
    vertices(own, g, look, tangents, second, &made, &of);
    size_t count = made.n, where[6] = {0};
    Floats f = {0};
    SIZED(own, f, count * 4);
    for (size_t i = 0; i < count; i++) y_up(&f.p[i * 3], g->at[made.p[i].place]);
    where[0] = floats(&b, f.p, count, 3, true);
    for (size_t i = 0; i < count; i++) y_up(&f.p[i * 3], made.p[i].normal);
    where[1] = floats(&b, f.p, count, 3, false);
    for (size_t i = 0; i < count; i++) { f.p[i * 2] = made.p[i].uv[0]; f.p[i * 2 + 1] = 1.f - made.p[i].uv[1]; }
    where[2] = floats(&b, f.p, count, 2, false);
    Bytes col = {0};
    SIZED(own, col, count * 4);
    for (size_t i = 0; i < count; i++) memcpy(&col.p[i * 4], made.p[i].color, 4);
    where[3] = view(&b, col.p, col.n, 34962);
    json_close(says(&b, where[3], 5121, true, count, "VEC4"), '}');
    where[3] = b.n_says++;
    if (tangents) {
        for (size_t i = 0; i < count; i++) memcpy(&f.p[i * 4], made.p[i].tangent, 16);
        where[4] = floats(&b, f.p, count, 4, false);
    }
    if (second) {
        for (size_t i = 0; i < count; i++) { f.p[i * 2] = made.p[i].uv2[0]; f.p[i * 2 + 1] = 1.f - made.p[i].uv2[1]; }
        where[5] = floats(&b, f.p, count, 2, false);
    }
    LET_GO(own, f);
    LET_GO(own, col);
    LET_GO(own, made);

    size_t slots = a->n_mats ? a->n_mats : 1, faces = g->n / 3;
    JsonOut meshes = json_out(own, false), nodes = json_out(own, false), mats = json_out(own, false);
    json_open(&meshes, '[');
    json_open(&meshes, '{');
    json_key(&meshes, "name"); json_say(&meshes, a->name);
    json_key(&meshes, "primitives");
    json_open(&meshes, '[');
    // The faces of each slot, in their order: counted, then put in place.
    Whole from = {0}, sorted = {0};
    SIZED(own, from, slots + 1);
    FILL(from, 0);
    for (size_t t = 0; t < faces; t++) { size_t s = g->mat ? g->mat[t] : 0; if (s < slots) from.p[s + 1] += 3; }
    for (size_t s = 0; s < slots; s++) from.p[s + 1] += from.p[s];
    SIZED(own, sorted, from.p[slots]);
    for (size_t t = 0; t < faces; t++) {
        size_t s = g->mat ? g->mat[t] : 0;
        if (s >= slots) continue;
        memcpy(&sorted.p[from.p[s]], &of.p[t * 3], 12);
        from.p[s] += 3;
    }
    LET_GO(own, of);
    for (size_t s = 0, at = 0; s < slots; at = from.p[s++]) {
        if (from.p[s] == at) continue;
        size_t idx = indices(&b, &sorted.p[at], from.p[s] - at, count);
        const GlbMaps *x = game && s < a->n_mats ? maps_of(a, a->mats[s]) : NULL;
        json_open(&meshes, '{');
        json_key(&meshes, "attributes");
        json_open(&meshes, '{');
        json_key(&meshes, "POSITION"); json_whole(&meshes, where[0]);
        json_key(&meshes, "NORMAL"); json_whole(&meshes, where[1]);
        json_key(&meshes, "TEXCOORD_0"); json_whole(&meshes, where[2]);
        // glTF multiplies a picture by the vertex colour, and ours holds wear and dirt: not on what is painted.
        if (look != GLB_MATERIALS && !(x && x->within && !x->marked)) { json_key(&meshes, "COLOR_0"); json_whole(&meshes, where[3]); }
        if (tangents) { json_key(&meshes, "TANGENT"); json_whole(&meshes, where[4]); }
        if (second) { json_key(&meshes, "TEXCOORD_1"); json_whole(&meshes, where[5]); }
        json_close(&meshes, '}');
        json_key(&meshes, "indices"); json_whole(&meshes, idx);
        json_key(&meshes, "material"); json_whole(&meshes, s);
        json_close(&meshes, '}');
    }
    json_close(&meshes, ']');
    json_close(&meshes, '}');
    LET_GO(own, sorted);

    json_open(&mats, '[');
    bool textured = false;
    for (size_t s = 0; s < slots; s++) {
        const char *name = s < a->n_mats ? a->mats[s] : "Default";
        material(&b, &mats, name, game ? maps_of(a, name) : NULL, look);
        // As the Rust asks it: of the first material's own text.
        if (!s) textured = memmem(mats.to.p, mats.to.n, "Texture\"", 8) != NULL;
    }
    json_close(&mats, ']');

    json_open(&nodes, '[');
    json_open(&nodes, '{');
    json_key(&nodes, "name"); json_say(&nodes, a->name);
    json_key(&nodes, "mesh"); json_whole(&nodes, 0);
    // Named places hang on the mesh: Unreal leaves out those that lie beside it as soon as a file has a second mesh, and a collision hull is one.
    if (game && a->n_sockets) {
        json_key(&nodes, "children"); json_open(&nodes, '[');
        for (size_t i = 0; i < a->n_sockets; i++) json_whole(&nodes, 1 + a->n_collision + i);
        json_close(&nodes, ']');
    }
    json_close(&nodes, '}');
    size_t n_nodes = 1;
    for (size_t i = 0; game && i < a->n_collision; i++) {
        const GlbMesh *c = &a->collision[i];
        Floats p = {0};
        SIZED(own, p, c->many * 3);
        for (size_t k = 0; k < c->many; k++) y_up(&p.p[k * 3], c->at[k]);
        size_t at = floats(&b, p.p, c->many, 3, true), idx = indices(&b, c->corner, c->n, c->many), uv = 0;
        // The model's first material, which it already has: an importer warns of a surface with none, and a collision
        // mesh makes no section of its own. Its textures want UVs, all zero.
        if (textured) { FILL(p, 0.f); uv = floats(&b, p.p, c->many, 2, false); }
        size_t len = strlen(a->name) + 32;
        Bytes name = {0};
        SIZED(own, name, len);
        snprintf((char *)name.p, len, "UCX_%s_%02zu", a->name, i);
        json_open(&meshes, '{');
        json_key(&meshes, "name"); json_say(&meshes, (const char *)name.p);
        json_key(&meshes, "primitives"); json_open(&meshes, '['); json_open(&meshes, '{');
        json_key(&meshes, "attributes"); json_open(&meshes, '{');
        json_key(&meshes, "POSITION"); json_whole(&meshes, at);
        if (textured) { json_key(&meshes, "TEXCOORD_0"); json_whole(&meshes, uv); }
        json_close(&meshes, '}');
        json_key(&meshes, "indices"); json_whole(&meshes, idx);
        json_key(&meshes, "material"); json_whole(&meshes, 0);
        json_close(&meshes, '}'); json_close(&meshes, ']'); json_close(&meshes, '}');
        json_open(&nodes, '{');
        json_key(&nodes, "name"); json_say(&nodes, (const char *)name.p);
        json_key(&nodes, "mesh"); json_whole(&nodes, n_nodes++);
        json_close(&nodes, '}');
    }
    for (size_t i = 0; game && i < a->n_sockets; i++) {
        const GlbSocket *o = &a->sockets[i]; float at[3], turn[3]; Bytes name = {0}; size_t len = strlen(o->name) + 8;
        SIZED(own, name, len);
        snprintf((char *)name.p, len, "SOCKET_%s", o->name);
        y_up(at, o->at); y_up(turn, o->turn);
        json_open(&nodes, '{');
        json_key(&nodes, "name"); json_say(&nodes, (const char *)name.p);
        json_key(&nodes, "translation"); json_open(&nodes, '['); for (int k = 0; k < 3; k++) json_real(&nodes, round((double)at[k] * 1e5) / 1e5 + 0.); json_close(&nodes, ']');
        json_key(&nodes, "rotation"); json_open(&nodes, '['); for (int k = 0; k < 4; k++) json_real(&nodes, k < 3 ? (double)turn[k] + 0. : (double)o->turn[3]); json_close(&nodes, ']');
        json_close(&nodes, '}');
    }
    json_close(&meshes, ']');
    json_close(&nodes, ']');
    json_close(&b.views, ']');
    json_close(&b.says, ']');
    json_close(&b.images, ']');
    while (b.bin.n % 4) PUSH(own, b.bin, 0);

    JsonOut o = json_out(own, false);
#define ALL_OF(key, part) do { json_key(&o, key); json_raw(&o, (part).to.p, (part).to.n); } while (0)
    json_open(&o, '{');
    json_key(&o, "asset"); json_open(&o, '{');
    json_key(&o, "version"); json_say(&o, "2.0");
    json_key(&o, "generator"); json_say(&o, "relay-art");
    json_close(&o, '}');
    json_key(&o, "scene"); json_whole(&o, 0);
    json_key(&o, "scenes"); json_open(&o, '['); json_open(&o, '{'); json_key(&o, "nodes"); json_open(&o, '[');
    for (size_t i = 0; i < n_nodes; i++) json_whole(&o, i);
    json_close(&o, ']'); json_close(&o, '}'); json_close(&o, ']');
    ALL_OF("nodes", nodes);
    ALL_OF("meshes", meshes);
    ALL_OF("materials", mats);
    if (b.n_images) {
        json_key(&o, "textures"); json_open(&o, '[');
        for (size_t i = 0; i < b.n_images; i++) { json_open(&o, '{'); json_key(&o, "source"); json_whole(&o, i); json_close(&o, '}'); }
        json_close(&o, ']');
        ALL_OF("images", b.images);
    }
    ALL_OF("accessors", b.says);
    ALL_OF("bufferViews", b.views);
#undef ALL_OF
    json_key(&o, "buffers"); json_open(&o, '['); json_open(&o, '{'); json_key(&o, "byteLength"); json_whole(&o, b.bin.n);
    json_close(&o, '}'); json_close(&o, ']'); json_close(&o, '}');
    while (o.to.n % 4) PUSH(own, o.to, ' ');

    size_t total = 12 + 8 + o.to.n + 8 + b.bin.n;
    if (total > UINT32_MAX) return file_wrong(w, "%s: a .glb holds no more than 4 GB, and it takes %zu bytes", a->name, total);
    *out = (Bytes){0};
    bytes_more(m, out, total);
    out->n = 0;
    bytes_put(m, out, "glTF", 4);
    bytes_u32(m, out, 2);
    bytes_u32(m, out, (uint32_t)total);
    bytes_u32(m, out, (uint32_t)o.to.n);
    bytes_put(m, out, "JSON", 4);
    bytes_put(m, out, o.to.p, o.to.n);
    bytes_u32(m, out, (uint32_t)b.bin.n);
    bytes_put(m, out, "BIN\0", 4);
    bytes_put(m, out, b.bin.p, b.bin.n);
    return true;
}

bool glb_write(Mem *m, const GlbAsk *ask, GlbLook look, Bytes *out, Wrong *w) {
    Mem own;
    mem_open(&own);
    bool good = write_in(m, &own, ask, look, out, w);
    mem_close(&own);
    return good;
}
