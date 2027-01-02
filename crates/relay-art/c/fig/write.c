// src/rig/glb.rs, `write_with`: a figure as a `.glb`. What the file says is one `Doc`, since materials are told over in it.
#include <ctype.h>
#include <stdio.h>
#include "fig/fig.h"
#include "retarget/retarget.h"
#include "motion/move.h"
#include "stuff/stuff.h"

uint32_t grain_library_of(const void *png, size_t n);       // stuff/grain.h
enum { FLOAT = 5126, SHORT = 5123, VERTEX = 34962, CORNER = 34963 };
typedef struct { Mem *m; Bytes bin; Doc *views, *says; } Buf;
#define SET(d, key, is) stuff_doc_set(b->m, d, key, is)
#define WHOLE(x) stuff_doc_whole(b->m, (uint64_t)(x))

static const Xf UP = {{{1., 0., 0., 0.}, {0., 0., -1., 0.}, {0., 1., 0., 0.}}}, DOWN = {{{1., 0., 0., 0.}, {0., 0., 1., 0.}, {0., -1., 0., 0.}}};
static V3 y_up(V3 p) { return v3(p.c[0], p.c[2], -p.c[1]); }
static Quat quat_up(Quat q) { return (Quat){{q.c[0], q.c[2], -q.c[1], q.c[3]}}; }
static V3 size_up(V3 s) { return v3(s.c[0], s.c[2], s.c[1]); }

static Doc *real32(Mem *m, float x) {
    char t[REAL_ROOM];
    if (!isfinite(x)) return stuff_doc_none(m);
    size_t n = real32_text(x, t);
    Doc *d = stuff_doc_word(m, t, n);
    d->kind = JSON_NUMBER;
    return d;
}
static Doc *reals(Mem *m, const float *p, size_t n) {
    Doc *l = stuff_doc_list(m);
    for (size_t i = 0; i < n; i++) stuff_doc_add(m, l, real32(m, p[i]));
    return l;
}

// ---- numbers and what is said of them
static size_t view(Buf *b, const void *p, size_t n, unsigned target) {
    while (b->bin.n % 4) PUSH(b->m, b->bin, 0);
    Doc *v = stuff_doc_object(b->m);
    SET(v, "buffer", WHOLE(0));
    SET(v, "byteOffset", WHOLE(b->bin.n));
    SET(v, "byteLength", WHOLE(n));
    if (target) SET(v, "target", WHOLE(target));
    bytes_put(b->m, &b->bin, p, n);
    stuff_doc_add(b->m, b->views, v);
    return b->views->of.n - 1;
}
static Doc *says(Buf *b, size_t at, unsigned kind, bool shares, size_t count, const char *type) {
    Doc *a = stuff_doc_object(b->m);
    SET(a, "bufferView", WHOLE(at));
    SET(a, "componentType", WHOLE(kind));
    if (shares) SET(a, "normalized", stuff_doc_true(b->m, true));
    SET(a, "count", WHOLE(count));
    SET(a, "type", stuff_doc_text(b->m, type));
    stuff_doc_add(b->m, b->says, a);
    return a;
}
static size_t last_of(const Buf *b) { return b->says->of.n - 1; }
static void ends_of(Buf *b, Doc *a, const float *p, size_t n, size_t each) {
    float lo[4], hi[4];
    for (size_t k = 0; k < each; k++) {
        float l = 3.40282347e+38f, h = -3.40282347e+38f;
        for (size_t i = k; i < n; i += each) { l = leastf(l, p[i]); h = mostf(h, p[i]); }
        SPOT(lo, k) = l; SPOT(hi, k) = h;
    }
    SET(a, "min", reals(b->m, lo, each));
    SET(a, "max", reals(b->m, hi, each));
}
static size_t floats(Buf *b, const Floats *d, size_t each, bool ends, unsigned target) {
    static const char *const TYPE[5] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
    size_t at = view(b, d->p, d->n * sizeof(float), target);
    Doc *a = says(b, at, FLOAT, false, d->n / each, SPOT(TYPE, each));
    if (ends) ends_of(b, a, d->p, d->n, each);
    return last_of(b);
}
/// Its ends told of 0 and -0, which are equal, by the first, where those of points are by the last: the Rust leaves it open, and so its compiler has them.
static size_t scalar(Buf *b, const Floats *d) {
    float lo = 3.40282347e+38f, hi = -3.40282347e+38f;
    for (size_t i = 0; i < d->n; i++) { lo = leastf(AT(*d, i), lo); hi = mostf(AT(*d, i), hi); }
    size_t at = floats(b, d, 1, false, 0);
    Doc *a = AT(b->says->of, at).is;
    SET(a, "min", reals(b->m, &lo, 1));
    SET(a, "max", reals(b->m, &hi, 1));
    return at;
}
static void put3(Mem *m, Floats *to, V3 p) { for (int k = 0; k < 3; k++) PUSH(m, *to, p.c[k]); }

// ---- the mesh
/// src/gltf.rs, `tangent`: one that was found is kept to the bit, since the normal map was baked against it.
static V3 tangent(V3 t, V3 n) {
    float l = len(t);
    if (fabsf(l - 1.f) < 1e-3f) return t;
    if (l > 1e-6f && isfinite(l)) return v3(t.c[0] / l, t.c[1] / l, t.c[2] / l);
    V3 a = fabsf(n.c[0]) < 0.9f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f);
    float d = dot(a, n);
    V3 v = v3(a.c[0] - n.c[0] * d, a.c[1] - n.c[1] * d, a.c[2] - n.c[2] * d);
    l = mostf(len(v), 1e-12f);
    return v3(v.c[0] / l, v.c[1] / l, v.c[2] / l);
}
typedef struct { uint32_t v; V3 normal; V2 uv; Rgba color; float tangent[4]; V2 uv2; } Vert;
_Static_assert(sizeof(Vert) == 52, "no holes: what makes two corners one vertex is compared as bytes");
LIST(Vert, Verts);
typedef struct { Verts verts; Ids corner; } Cut;

static const Data *layer(const Mesh *m, const char *name, uint32_t kind) {
    const Layer *l = mesh_layer(m, name);
    return l && l->data.kind == kind ? &l->data : NULL;
}
static Cut cut_up(Mem *m, const Mesh *mesh, const Data *normal, const Data *uv, const Data *color, const Data *tan, const Data *hand, const Data *uv2) {
    Cut o = {0};
    Ids first = {0}, next = {0};
    SIZED(m, first, mesh->at.n);
    FILL(first, UINT32_MAX);
    SIZED(m, o.corner, mesh->corners.n);
    for (size_t c = 0; c < mesh->corners.n; c++) {
        Vert v = {.v = AT(mesh->corners, c), .normal = normal ? AT(normal->v3, c) : v3(0.f, 0.f, 1.f), .color = {{255, 255, 255, 255}}};
        if (uv) v.uv = AT(uv->v2, c);
        if (color) v.color = AT(color->rgba, c);
        if (tan) {
            V3 t = y_up(tangent(AT(tan->v3, c), v.normal));
            memcpy(v.tangent, &t, sizeof t);
            v.tangent[3] = AT(hand->f32, c) < 0.f ? -1.f : 1.f;
        }
        if (uv2) v.uv2 = AT(uv2->v2, c);
        uint32_t *link = &AT(first, v.v), was = UINT32_MAX;
        for (uint32_t i = *link; i != UINT32_MAX && was == UINT32_MAX; i = AT(next, i)) if (!memcmp(&AT(o.verts, i), &v, sizeof v)) was = i;
        if (was == UINT32_MAX) {
            was = (uint32_t)o.verts.n;
            PUSH(m, o.verts, v);
            PUSH(m, next, *link);
            *link = was;
        }
        AT(o.corner, c) = was;
    }
    return o;
}
static const Doc *material_at(const Doc *all, size_t s) { return stuff_doc_at(all, s); }
static const Doc *relay_of(const Doc *mat, const char *what) { return stuff_doc_get(stuff_doc_get(stuff_doc_get(mat, "extras"), "relay"), what); }
static bool open_hair(const Doc *mat) { return stuff_doc_is(stuff_doc_get(relay_of(mat, "hair"), "open"), JSON_TRUE); }
static bool pelt(const Doc *mat) { return stuff_doc_is(relay_of(mat, "fur"), JSON_OBJECT); }
/// A crowd's (c/folk): one light picture for all, and who has it on what in which colour in the points.
static bool tinted(const Doc *mat) { return relay_of(mat, "tint") != NULL; }
static bool within_file(const FigMaps *maps, const char *material) {
    for (size_t i = 0; i < maps->n; i++) if (!strcmp(AT(*maps, i).material, material)) return AT(*maps, i).within;
    return false;
}

static Doc *attributes(Buf *b, const Figure *f, const Cut *cut, const Data *color, bool tan, bool uv2, const Doc *look, size_t *open) {
    Mem *m = b->m;
    const Verts *vs = &cut->verts;
    Doc *o = stuff_doc_object(m);
    Floats d = {0};
#define EACH(...) do { d.n = 0; for (size_t each_ = 0; each_ < vs->n; each_++) { const Vert *v = &AT(*vs, each_); __VA_ARGS__ } } while (0)
    EACH(put3(m, &d, y_up(AT(f->mesh.at, v->v))););
    SET(o, "POSITION", WHOLE(floats(b, &d, 3, d.n > 0, VERTEX)));
    EACH(put3(m, &d, y_up(v->normal)););
    SET(o, "NORMAL", WHOLE(floats(b, &d, 3, false, VERTEX)));
    EACH(PUSH(m, d, v->uv.c[0]); PUSH(m, d, 1.f - v->uv.c[1]););
    SET(o, "TEXCOORD_0", WHOLE(floats(b, &d, 2, false, VERTEX)));
    if (color) {
        Rgbas c = {0};
        EACH(PUSH(m, c, v->color););
        size_t at = view(b, c.p, c.n * sizeof *c.p, VERTEX);
        says(b, at, 5121, true, c.n, "VEC4");
        SET(o, "COLOR_0", WHOLE(last_of(b)));
    }
    if (tan) { EACH(for (int k = 0; k < 4; k++) PUSH(m, d, v->tangent[k]);); SET(o, "TANGENT", WHOLE(floats(b, &d, 4, false, VERTEX))); }
    if (uv2) { EACH(PUSH(m, d, v->uv2.c[0]); PUSH(m, d, 1.f - v->uv2.c[1]);); SET(o, "TEXCOORD_1", WHOLE(floats(b, &d, 2, false, VERTEX))); }
    // Of hair how deep it lies in the rest goes along as one more pair of UVs, as what else a point says does.
    *open = SIZE_MAX;
    bool any = false;
    for (size_t i = 0; i < look->of.n; i++) any |= open_hair(material_at(look, i));
    if (color && any) { EACH(PUSH(m, d, (float)v->color.c[0] / 255.f); PUSH(m, d, 0.f);); *open = floats(b, &d, 2, false, VERTEX); }
    size_t most_ = f->skin.n ? 0 : 1;
    for (size_t i = 0; i < f->skin.n; i++) { size_t k = 0; for (int h = 0; h < HANGS; h++) k += AT(f->skin, i).c[h].by > 0.f; if (k > most_) most_ = k; }
    for (size_t set = 0; set < (most_ + 3) / 4; set++) {
        LIST(uint16_t, Shorts);
        Shorts j = {0};
        d.n = 0;
        for (size_t i = 0; i < vs->n; i++) for (size_t k = 0; k < 4; k++) {
            const Share *s = &SPOT(AT(f->skin, AT(*vs, i).v).c, set * 4 + k);
            PUSH(m, j, s->bone);
            PUSH(m, d, s->by);
        }
        size_t at = view(b, j.p, j.n * sizeof *j.p, VERTEX);
        says(b, at, SHORT, false, vs->n, "VEC4");
        SET(o, set ? "JOINTS_1" : "JOINTS_0", WHOLE(last_of(b)));
        SET(o, set ? "WEIGHTS_1" : "WEIGHTS_0", WHOLE(floats(b, &d, 4, false, VERTEX)));
    }
    return o;
}
/// Three numbers a point of `many`, of which all but those given are none.
static size_t few_of(Buf *b, const Ids *which, const Floats *d, size_t many) {
    Mem *m = b->m;
    const uint32_t first = 0;
    const float none[3] = {0.f, 0.f, 0.f};
    const size_t n = which->n ? which->n : 1, at = view(b, which->n ? which->p : &first, n * sizeof first, 0), by = view(b, which->n ? d->p : none, n * sizeof none, 0);
    Doc *a = stuff_doc_object(m), *few = stuff_doc_object(m), *is = stuff_doc_object(m), *to = stuff_doc_object(m);
    float lo[3] = {0.f, 0.f, 0.f}, hi[3] = {0.f, 0.f, 0.f};
    for (size_t i = 0; i < d->n; i++) { size_t k = i % 3; SPOT(lo, k) = leastf(SPOT(lo, k), AT(*d, i)); SPOT(hi, k) = mostf(SPOT(hi, k), AT(*d, i)); }
    SET(is, "bufferView", WHOLE(at));
    SET(is, "componentType", WHOLE(5125));
    SET(to, "bufferView", WHOLE(by));
    SET(few, "count", WHOLE(n));
    SET(few, "indices", is);
    SET(few, "values", to);
    SET(a, "componentType", WHOLE(FLOAT));
    SET(a, "count", WHOLE(many));
    SET(a, "type", stuff_doc_text(m, "VEC3"));
    SET(a, "min", reals(m, lo, 3));
    SET(a, "max", reals(m, hi, 3));
    SET(a, "sparse", few);
    stuff_doc_add(m, b->says, a);
    return last_of(b);
}
/// The moves of a face to be seen close: only the points that go, and how the light on them turns, without which a fold is a stretched picture.
static Doc *targets_close(Buf *b, const Figure *f, const Verts *vs) {
    Doc *all = stuff_doc_list(b->m);
    for (size_t k = 0; k < f->morphs.n; k++) {
        const MoveList *moves = &AT(f->morphs, k).moves;
        Mem own;
        mem_open(&own);
        V3s by = {0};
        Flags is = {0}, leant = {0};
        SIZED(&own, by, f->mesh.at.n);
        FILL(by, v3(0.f, 0.f, 0.f));
        SIZED(&own, is, f->mesh.at.n);
        FILL(is, 0);
        // What goes less than a fiftieth of a millimetre stays.
        for (size_t i = 0; i < moves->n; i++) { const Move *x = &AT(*moves, i); if (x->v < by.n && len(x->by) > 2e-5f) { AT(by, x->v) = x->by; AT(is, x->v) = 1; } }
        const Leans leans = rig_leans(&own, f, by, is, &leant);
        Ids go = {0}, turn = {0};
        Floats far = {0}, way = {0};
        for (size_t i = 0; i < vs->n; i++) {
            const Vert *v = &AT(*vs, i);
            if (v->v < is.n && AT(is, v->v)) { PUSH(&own, go, (uint32_t)i); put3(&own, &far, y_up(AT(by, v->v))); }
            if (v->v >= leant.n || !AT(leant, v->v)) continue;
            const V3 d = sub(quat_leant(AT(leans, v->v).was, AT(leans, v->v).now, v->normal), v->normal);
            if (len(d) > 0.02f) { PUSH(&own, turn, (uint32_t)i); put3(&own, &way, y_up(d)); }
        }
        Doc *t = stuff_doc_object(b->m);
        SET(t, "POSITION", WHOLE(few_of(b, &go, &far, vs->n)));
        SET(t, "NORMAL", WHOLE(few_of(b, &turn, &way, vs->n)));
        stuff_doc_add(b->m, all, t);
        mem_close(&own);
    }
    return all;
}
static Doc *targets_of(Buf *b, const Figure *f, const Verts *vs) {
    if (f->close) return targets_close(b, f, vs);
    for (size_t k = 0; k < f->morphs.n; k++) if (!strcmp(AT(f->morphs, k).name, "jawOpen")) return targets_close(b, f, vs);
    Mem *m = b->m;
    Doc *all = stuff_doc_list(m);
    V3s by = {0};
    SIZED(m, by, f->mesh.at.n);
    for (size_t k = 0; k < f->morphs.n; k++) {
        const MoveList *moves = &AT(f->morphs, k).moves;
        FILL(by, v3(0.f, 0.f, 0.f));
        for (size_t i = 0; i < moves->n; i++) { const Move *x = &AT(*moves, i); if (x->v < by.n) AT(by, x->v) = x->by; }
        Floats d = {0};
        for (size_t i = 0; i < vs->n; i++) put3(m, &d, y_up(AT(by, AT(*vs, i).v)));
        Doc *t = stuff_doc_object(m);
        SET(t, "POSITION", WHOLE(floats(b, &d, 3, d.n > 0, VERTEX)));
        stuff_doc_add(m, all, t);
    }
    return all;
}
static size_t indices(Buf *b, const Ids *idx, size_t points) {
    size_t at;
    if (points <= UINT16_MAX) {
        LIST(uint16_t, Shorts);
        Shorts s = {0};
        SIZED(b->m, s, idx->n);
        for (size_t i = 0; i < idx->n; i++) AT(s, i) = (uint16_t)AT(*idx, i);
        at = view(b, s.p, s.n * sizeof *s.p, CORNER);
    } else at = view(b, idx->p, idx->n * sizeof *idx->p, CORNER);
    says(b, at, points <= UINT16_MAX ? SHORT : 5125, false, idx->n, "SCALAR");
    return last_of(b);
}
/// How freely each point swings: 0 on the body, 1 at the free end of its chain of bones.
static Floats freely(Mem *m, const Figure *f, const Verts *vs) {
    Floats bone = {0}, o = {0};
    SIZED(m, bone, f->joints.n);
    FILL(bone, 0.f);
    for (size_t c = 0; c < f->chains.n; c++) {
        const Words *of = &AT(f->chains, c).bones;
        for (size_t i = 0; i < of->n; i++) for (size_t j = 0; j < f->joints.n; j++) if (!strcmp(AT(f->joints, j).name, AT(*of, i))) AT(bone, j) = (float)(i + 1) / (float)of->n;
    }
    for (size_t i = 0; i < vs->n; i++) {
        float by = 0.f;
        if (AT(*vs, i).v < f->skin.n) for (int h = 0; h < HANGS; h++) { const Share *s = &AT(f->skin, AT(*vs, i).v).c[h]; if (s->by > 0.f && s->bone < bone.n) by += s->by * AT(bone, s->bone); }
        PUSH(m, o, leastf(by, 1.f));
    }
    return o;
}
static Doc *mesh_doc(Buf *b, const Figure *f, const FigMaps *maps, const Doc *look) {
    Mem *m = b->m;
    const Mesh *x = &f->mesh;
    const Data *color = layer(x, "color", OF_RGBA8), *mat = layer(x, "mat", OF_U32), *tan = layer(x, "tangent", OF_V3), *hand = layer(x, "tangent_w", OF_F32), *uv2 = layer(x, "uv2", OF_V2), *tiled = layer(x, "uv_fine", OF_V2);
    if (tiled) uv2 = tiled;
    if (!hand) tan = NULL;
    Cut cut = cut_up(m, x, layer(x, "normal", OF_V3), layer(x, "uv", OF_V2), color, tan, hand, uv2);
    size_t open;
    Doc *attrs = attributes(b, f, &cut, color, tan != NULL, uv2 != NULL, look, &open), *targets = targets_of(b, f, &cut.verts), *prims = stuff_doc_list(m);
    // For an engine that lets cloth fall itself: what of it is held and what is free, white with that as its alpha.
    const Floats free_ = f->chains.n && color ? freely(m, f, &cut.verts) : (Floats){0};
    size_t swings = SIZE_MAX;
    for (size_t s = 0; s < (f->mats.n ? f->mats.n : 1); s++) {
        Ids idx = {0};
        for (size_t t = 0; t < faces_of(x); t++) if ((mat ? AT(mat->u32, t) : 0) == s) for (size_t k = 0; k < 3; k++) PUSH(m, idx, AT(cut.corner, t * 3 + k));
        if (!idx.n) continue;
        Doc *own = stuff_doc_copy(m, attrs);
        // As in an asset: the vertex colour would be multiplied into the picture.
        if (s < f->mats.n && within_file(maps, AT(f->mats, s)) && !pelt(material_at(look, s)) && !tinted(material_at(look, s))) {
            stuff_doc_take(own, "COLOR_0");
            bool any = false;
            for (size_t i = 0; free_.n && i < idx.n && !any; i++) any = AT(free_, AT(idx, i)) > 0.f;
            if (any && !stuff_doc_get(material_at(look, s), "alphaMode")) {
                if (swings == SIZE_MAX) {
                    Rgbas c = {0};
                    for (size_t i = 0; i < free_.n; i++) PUSH(m, c, ((Rgba){{255, 255, 255, (uint8_t)(AT(free_, i) * 255.f + 0.5f)}}));
                    const size_t at = view(b, c.p, c.n * sizeof *c.p, VERTEX);
                    says(b, at, 5121, true, c.n, "VEC4");
                    swings = last_of(b);
                }
                SET(own, "COLOR_0", WHOLE(swings));
            }
        }
        if (open != SIZE_MAX && open_hair(material_at(look, s))) SET(own, "TEXCOORD_1", WHOLE(open));
        Doc *p = stuff_doc_object(m);
        SET(p, "attributes", own);
        SET(p, "indices", WHOLE(indices(b, &idx, cut.verts.n)));
        SET(p, "material", WHOLE(s));
        if (targets->of.n) SET(p, "targets", stuff_doc_copy(m, targets));
        stuff_doc_add(m, prims, p);
    }
    Doc *o = stuff_doc_object(m);
    SET(o, "name", stuff_doc_text(m, f->name));
    SET(o, "primitives", prims);
    if (targets->of.n) {
        Doc *w = stuff_doc_list(m), *names = stuff_doc_list(m);
        for (size_t i = 0; i < f->morphs.n; i++) { stuff_doc_add(m, w, WHOLE(0)); stuff_doc_add(m, names, stuff_doc_text(m, AT(f->morphs, i).name)); }
        SET(o, "weights", w);
        SET(stuff_doc_in(m, o, "extras"), "targetNames", names);
    }
    return o;
}

// ---- what it is painted with
/// A leaf is one sheet, seen from both its sides. (Letters outside ASCII are in none of these words in either case, but for the Kelvin sign.)
static bool is_leaf(const char *name) {
    static const char *const WORDS[] = {"leaves", "leaf", "grass", "fern", "reed"};
    for (; *name; name++) for (size_t i = 0; i < 5; i++) {
        size_t k = 0;
        const char *w = SPOT(WORDS, i);
        while (w[k] && tolower((unsigned char)name[k]) == w[k]) k++;
        if (!w[k]) return true;
    }
    return false;
}
/// src/tex/mod.rs, `bare`: `SM_Axe` is painted with `M_Axe`.
static const char *bare(const char *name) {
    static const char *const FRONT[] = {"SM_", "SK_", "S_", "M_"};
    for (size_t i = 0; i < 4; i++) if (!strncmp(name, SPOT(FRONT, i), strlen(SPOT(FRONT, i)))) return name + strlen(SPOT(FRONT, i));
    return name;
}
/// src/tex/mod.rs, `Maps::put`: the material whole, its pictures at the end of `images`; `at`: how many textures the file has already.
/// `sheer`: it is seen through, and how far its picture says; it is not cut out by that.
static Doc *painted(Buf *b, const FigMap *x, size_t at, bool sheer, Doc *images) {
    Mem *m = b->m;
    Doc *mat = stuff_doc_object(m);
    SET(mat, "name", stuff_doc_text(m, x->material));
    if (is_leaf(x->material)) SET(mat, "doubleSided", stuff_doc_true(m, true));
    if (!x->within) return mat;
    size_t had = images->of.n;
#define POINTS(k, end) ({ const Bytes *p_ = &SPOT(x->file, k); Doc *d_ = stuff_doc_none(m); if (p_->n) { \
        Doc *i_ = stuff_doc_object(m); \
        SET(i_, "mimeType", stuff_doc_text(m, "image/png")); \
        SET(i_, "name", stuff_doc_text(m, rig_words(m, "T_%s_%s", bare(x->material), end))); \
        SET(i_, "bufferView", WHOLE(view(b, p_->p, p_->n, 0))); \
        stuff_doc_add(m, images, i_); \
        SET(d_, "index", WHOLE(at + images->of.n - had - 1)); } d_; })
    Doc *color = POINTS(FIG_COLOR, "BC"), *normal = POINTS(FIG_NORMAL, "N"), *orm = POINTS(FIG_ORM, "ORM"), *pbr = stuff_doc_object(m);
    SET(pbr, "baseColorTexture", color);
    SET(pbr, "metallicRoughnessTexture", stuff_doc_copy(m, orm));
    SET(mat, "pbrMetallicRoughness", pbr);
    SET(mat, "normalTexture", normal);
    SET(mat, "occlusionTexture", orm);
    Doc *glow = POINTS(FIG_GLOW, "E");
    if (glow->kind == JSON_OBJECT) {
        Doc *one = stuff_doc_list(m);
        for (int k = 0; k < 3; k++) stuff_doc_add(m, one, stuff_doc_real(m, 1.));
        SET(mat, "emissiveTexture", glow);
        SET(mat, "emissiveFactor", one);
    }
    if (!sheer && x->file[FIG_COLOR].n > 25 && x->file[FIG_COLOR].p[25] == 6) { SET(mat, "alphaMode", stuff_doc_text(m, "MASK")); SET(mat, "doubleSided", stuff_doc_true(m, true)); }
    Doc *clear = POINTS(FIG_CLEAR, "T");
    if (clear->kind == JSON_OBJECT) SET(stuff_doc_in(m, stuff_doc_in(m, mat, "extensions"), "KHR_materials_transmission"), "transmissionTexture", clear);
    // No part of a glTF material: other tools pass over it.
    Doc *grain = POINTS(FIG_GRAIN, "Grain");
    if (x->grained && grain->kind == JSON_OBJECT) {
        Doc *g = stuff_doc_object(m);
        SET(g, "metres", stuff_doc_real(m, round((double)x->metres * 1e5) / 1e5));
        SET(g, "strength", stuff_doc_real(m, round((double)x->strength * 1e3) / 1e3));
        SET(g, "library", WHOLE(grain_library_of(x->file[FIG_GRAIN].p, x->file[FIG_GRAIN].n)));
        SET(g, "texture", stuff_doc_get(grain, "index"));
        SET(stuff_doc_in(m, mat, "extras"), "relay_grain", g);
    }
    return mat;
}
static Doc *jsons(Mem *m, const Jsons *of) { Doc *l = stuff_doc_list(m); for (size_t i = 0; i < of->n; i++) stuff_doc_add(m, l, stuff_doc(m, &AT(*of, i))); return l; }
/// A picture out of a file that gave it no name is called as our own are, by what wears it first and for what: an engine names it so, and only by its name is it
/// found again there for its material.
static const char *worn_as(Mem *m, const Figure *f, const Doc *textures, const Doc *mats, size_t image) {
    static const struct { const char *in, *key, *end; } AS[] = {{"pbrMetallicRoughness", "baseColorTexture", "BC"}, {"pbrMetallicRoughness", "metallicRoughnessTexture", "ORM"}, {NULL, "normalTexture", "N"}, {NULL, "emissiveTexture", "E"}, {NULL, "occlusionTexture", "AO"}};
    for (size_t i = 0; i < mats->of.n; i++) for (size_t k = 0; k < sizeof AS / sizeof *AS; k++) {
        uint64_t is;
        const Doc *in = AS[k].in ? stuff_doc_get(AT(mats->of, i).is, AS[k].in) : AT(mats->of, i).is, *at = stuff_doc_get(stuff_doc_get(in, AS[k].key), "index");
        if (at && stuff_doc_u64(at, &is) && stuff_doc_u64(stuff_doc_get(stuff_doc_at(textures, is), "source"), &is) && is == image) return rig_words(m, "T_%s_%s_%s", bare(f->name), bare(AT(f->mats, i)), AS[k].end);
    }
    return "";
}
/// Each texture a material reads, in its extensions too, in the order they are met: to.p[i] is its new number, UINT32_MAX for one that nothing reads.
static void reads(Mem *m, Doc *d, Ids to, uint32_t *n) {
    for (size_t i = 0; i < d->of.n; i++) {
        const DocPart *x = &AT(d->of, i);
        uint64_t is;
        if (x->key && x->len > 7 && !memcmp(x->key + x->len - 7, "Texture", 7) && stuff_doc_u64(stuff_doc_get(x->is, "index"), &is) && is < to.n) {
            if (AT(to, is) == UINT32_MAX) AT(to, is) = (*n)++;
            stuff_doc_set(m, x->is, "index", stuff_doc_whole(m, AT(to, is)));
        }
        reads(m, x->is, to, n);
    }
}
/// What of a file's stuffs is on none of its triangles any more (base(drop=)) goes without its pictures: megabytes nobody sees.
/// Answers which pictures stay.
static Flags worn_only(Mem *m, const Figure *f, Doc *mats, Doc **textures) {
    Flags worn = {0}, stays = {0};
    SIZED(m, stays, f->look.images.n);
    FILL(stays, 1);
    const Data *on = layer(&f->mesh, "mat", OF_U32);
    if (!on || !stays.n) return stays;
    SIZED(m, worn, mats->of.n);
    FILL(worn, 0);
    for (size_t t = 0; t < on->u32.n; t++) if (AT(on->u32, t) < worn.n) AT(worn, AT(on->u32, t)) = 1;
    bool all = true;
    for (size_t i = 0; i < worn.n; i++) all &= AT(worn, i) != 0;
    if (all) return stays;
    Ids to = {0};
    uint32_t many = 0;
    SIZED(m, to, (*textures)->of.n);
    FILL(to, UINT32_MAX);
    for (size_t i = 0; i < worn.n; i++) {
        if (AT(worn, i)) { reads(m, AT(mats->of, i).is, to, &many); continue; }
        Doc *bare_ = stuff_doc_object(m), *name = stuff_doc_get(AT(mats->of, i).is, "name");
        if (name) stuff_doc_set(m, bare_, "name", name);
        AT(mats->of, i).is = bare_;
    }
    FILL(stays, 0);
    Doc *less = stuff_doc_list(m);
    for (uint32_t k = 0; k < many; k++) for (size_t i = 0; i < to.n; i++) if (AT(to, i) == k) {
        uint64_t is;
        Doc *t = AT((*textures)->of, i).is;
        stuff_doc_add(m, less, t);
        if (stuff_doc_u64(stuff_doc_get(t, "source"), &is) && is < stays.n) AT(stays, is) = 1;
        break;
    }
    *textures = less;
    return stays;
}
static void looks(Buf *b, const Figure *f, const FigMaps *maps, Doc *look, Doc *doc) {
    Mem *m = b->m;
    Doc *mats = look, *images = stuff_doc_list(m), *textures = jsons(m, &f->look.textures);
    if (look->of.n != f->mats.n) {
        mats = stuff_doc_list(m);
        for (size_t i = 0; i < f->mats.n; i++) { Doc *x = stuff_doc_object(m); SET(x, "name", stuff_doc_text(m, AT(f->mats, i))); stuff_doc_add(m, mats, x); }
    }
    SET(doc, "materials", mats);
    const Flags stays = worn_only(m, f, mats, &textures);
    Ids now = {0};
    for (size_t i = 0; i < f->look.images.n; i++) {
        PUSH(m, now, (uint32_t)images->of.n);
        if (!AT(stays, i)) continue;
        const FileImage *x = &AT(f->look.images, i);
        Doc *o = stuff_doc_object(m);
        SET(o, "mimeType", stuff_doc_text(m, x->kind));
        SET(o, "name", stuff_doc_text(m, x->name && *x->name ? x->name : worn_as(m, f, textures, mats, i)));
        SET(o, "bufferView", WHOLE(view(b, x->bytes.p, x->bytes.n, 0)));
        stuff_doc_add(m, images, o);
    }
    for (size_t i = 0; i < textures->of.n; i++) { uint64_t is; Doc *t = AT(textures->of, i).is; if (stuff_doc_u64(stuff_doc_get(t, "source"), &is) && is < now.n) SET(t, "source", WHOLE(AT(now, is))); }
    for (size_t k = 0; k < maps->n; k++) {
        const FigMap *x = &AT(*maps, k);
        size_t s = 0, had = images->of.n;
        while (s < f->mats.n && strcmp(AT(f->mats, s), x->material)) s++;
        if (s == f->mats.n) continue;
        const Doc *mode = stuff_doc_get(AT(mats->of, s).is, "alphaMode");
        Doc *mat = painted(b, x, textures->of.n, stuff_doc_is(mode, JSON_TEXT) && mode->n == 5 && !memcmp(mode->text, "BLEND", 5), images);
        AT(mats->of, s).is = stuff_over(m, AT(mats->of, s).is, mat);
        for (size_t i = had; i < images->of.n; i++) { Doc *t = stuff_doc_object(m); SET(t, "source", WHOLE(i)); stuff_doc_add(m, textures, t); }
    }
    if (!images->of.n) return;
    SET(doc, "images", images);
    SET(doc, "textures", textures);
    if (f->look.samplers.n) SET(doc, "samplers", jsons(m, &f->look.samplers));
}

// ---- clips
/// The rows of a channel that must be said: the rest lie on the way from one said to the next.
static bool on_way(const float *a, const float *b, const float *k, float x, size_t wide_) {
    if (wide_ == 4) {
        Quat p, q;
        memcpy(&p, a, sizeof p);
        memcpy(&q, b, sizeof q);
        p = quat_slerp(p, q, x);
        for (int i = 0; i < 4; i++) if (!(fabsf(p.c[i] - k[i]) < 4e-6f)) return false;
        return true;
    }
    for (size_t i = 0; i < wide_; i++) if (!(fabsf(a[i] + (b[i] - a[i]) * x - k[i]) < 2e-6f + fabsf(k[i]) * 1e-6f)) return false;
    return true;
}
static Ids told(Mem *m, const Floats *d, size_t each) {
    size_t n = d->n / each;
    Ids keep = {0};
    PUSH(m, keep, 0);
    for (size_t b = 2; b < n; b++) {
        size_t a = AT(keep, keep.n - 1);
        bool all = true;
        for (size_t k = a + 1; k < b && all; k++) all = on_way(SPAN(*d, a * each, each), SPAN(*d, b * each, each), SPAN(*d, k * each, each), (float)(k - a) / (float)(b - a), each);
        if (!all) PUSH(m, keep, (uint32_t)(b - 1));
    }
    if (n > 1) PUSH(m, keep, (uint32_t)(n - 1));
    return keep;
}
typedef struct { Ids rows; size_t at; } Fewer;
LIST(Fewer, Fewers);
typedef struct { Buf *b; const Clip *c; Floats times; size_t all, ends, still; Fewers fewer; Doc *samplers, *channels; } Said2;

static void channel(Said2 *s, size_t node, const char *path, size_t in, size_t out) {
    Buf *b = s->b;
    Doc *c = stuff_doc_object(b->m), *t = stuff_doc_object(b->m), *x = stuff_doc_object(b->m);
    SET(t, "node", WHOLE(node));
    SET(t, "path", stuff_doc_text(b->m, path));
    SET(c, "sampler", WHOLE(s->samplers->of.n));
    SET(c, "target", t);
    stuff_doc_add(b->m, s->channels, c);
    SET(x, "input", WHOLE(in));
    SET(x, "output", WHOLE(out));
    SET(x, "interpolation", stuff_doc_text(b->m, "LINEAR"));
    stuff_doc_add(b->m, s->samplers, x);
}
/// Of thinned channels, only the frames that say something; those that share them share their times.
static size_t few(Said2 *s, Floats *d, size_t each) {
    Mem *m = s->b->m;
    if (!s->c->thin) return s->all;
    Ids keep = told(m, d, each);
    size_t at = SIZE_MAX;
    for (size_t i = 0; i < s->fewer.n && at == SIZE_MAX; i++) { const Fewer *w = &AT(s->fewer, i); if (w->rows.n == keep.n && !memcmp(w->rows.p, keep.p, keep.n * sizeof *keep.p)) at = w->at; }
    Floats t = {0}, less = {0};
    if (at == SIZE_MAX) {
        for (size_t i = 0; i < keep.n; i++) PUSH(m, t, AT(s->times, AT(keep, i)));
        at = scalar(s->b, &t);
        PUSH(m, s->fewer, (Fewer){keep, at});
    }
    for (size_t i = 0; i < keep.n; i++) for (size_t k = 0; k < each; k++) PUSH(m, less, AT(*d, AT(keep, i) * each + k));
    *d = less;
    return at;
}
static bool alike(const float *a, const float *b, size_t n) { for (size_t i = 0; i < n; i++) if (!(fabsf(a[i] - b[i]) < 1e-6f)) return false; return true; }
/// Whether a channel never changes, which then is said in two keys.
static bool still(Mem *m, Floats *d, size_t each, size_t keys) {
    for (size_t i = 0; i < d->n; i += each) if (!alike(SPAN(*d, i, each), SPAN(*d, 0, each), each)) return false;
    Floats two = {0};
    for (size_t i = 0; i < keys * each; i++) PUSH(m, two, AT(*d, i % each));
    *d = two;
    return true;
}
static void joint_said(Said2 *s, const Joint *rest, size_t j, size_t first) {
    Mem *m = s->b->m;
    const Poses *frames = &s->c->frames;
    Floats d = {0};
    for (size_t i = 0; i < frames->n; i++) put3(m, &d, y_up(AT(AT(*frames, i), j).t));
    V3 at = y_up(rest->rest.t);
    bool rests = still(m, &d, 3, s->still);
    // The first bone always has its keys, so a clip keeps its length and is never empty.
    if (!(rests && alike(d.p, at.c, 3) && j > 0)) {
        size_t in = rests ? s->ends : few(s, &d, 3), out = floats(s->b, &d, 3, false, 0);
        channel(s, j + first, "translation", in, out);
    }
    d = (Floats){0};
    Quat last = {{0.f, 0.f, 0.f, 0.f}}, r0 = quat_up(rest->rest.r);
    for (size_t i = 0; i < frames->n; i++) {
        Quat q = quat_up(AT(AT(*frames, i), j).r);
        if (quat_dot(q, last) < 0.f) for (int k = 0; k < 4; k++) q.c[k] = -q.c[k];
        last = q;
        for (int k = 0; k < 4; k++) PUSH(m, d, q.c[k]);
    }
    rests = still(m, &d, 4, s->still);
    Quat q0;
    memcpy(&q0, SPAN(d, 0, 4), sizeof q0);
    if (!(rests && fabsf(quat_dot(r0, q0)) > 1.f - 1e-7f)) {
        size_t in = rests ? s->ends : few(s, &d, 4), out = floats(s->b, &d, 4, false, 0);
        channel(s, j + first, "rotation", in, out);
    }
    bool sized = false;
    for (size_t i = 0; i < frames->n && !sized; i++) for (int k = 0; k < 3; k++) sized |= fabsf(AT(AT(*frames, i), j).s.c[k] - rest->rest.s.c[k]) > 1e-4f;
    if (!sized) return;
    d = (Floats){0};
    for (size_t i = 0; i < frames->n; i++) put3(m, &d, size_up(AT(AT(*frames, i), j).s));
    size_t out = floats(s->b, &d, 3, false, 0);
    channel(s, j + first, "scale", s->all, out);
}
/// A clip's channels: only what leaves its rest, and one that never changes in two keys.
static Doc *clip_doc(Buf *b, const Figure *f, const Clip *c, size_t first) {
    Mem *m = b->m;
    Said2 s = {.b = b, .c = c, .samplers = stuff_doc_list(m), .channels = stuff_doc_list(m)};
    for (size_t i = 0; i < c->frames.n; i++) PUSH(m, s.times, (float)i / c->fps);
    s.all = scalar(b, &s.times);
    Floats d = {0};
    PUSH(m, d, 0.f);
    // A pose alone is one key: two at one time are no glTF.
    s.still = c->thin && c->frames.n == 1 ? 1 : 2;
    if (s.still > 1) PUSH(m, d, clip_length(c));
    s.ends = scalar(b, &d);
    for (size_t j = 0; j < f->joints.n; j++) joint_said(&s, &AT(f->joints, j), j, first);
    if (first && f->morphs.n && c->morphs.n == c->frames.n) {
        d.n = 0;
        for (size_t i = 0; i < c->morphs.n; i++) { const Floats *w = &AT(c->morphs, i); for (size_t k = 0; k < w->n; k++) PUSH(m, d, AT(*w, k)); }
        size_t out = scalar(b, &d);
        channel(&s, 0, "weights", s.all, out);
    }
    Doc *v = stuff_doc_object(m);
    SET(v, "name", stuff_doc_text(m, c->name));
    SET(v, "samplers", s.samplers);
    SET(v, "channels", s.channels);
    // Not to be told from its keys any more.
    if (c->thin) SET(stuff_doc_in(m, v, "extras"), "fps", real32(m, c->fps));
    if (c->thin && c->looped) SET(stuff_doc_in(m, v, "extras"), "loop", stuff_doc_true(m, true));
    // Feet that land, blows that hit, cues: with the clip itself, for whoever brings it into a game.
    Events e = watch_events(m, f, c);
    if (!e.n) return v;
    Doc *all = stuff_doc_list(m);
    for (size_t i = 0; i < e.n; i++) {
        const Event *x = &AT(e, i);
        Doc *o = stuff_doc_object(m);
        SET(o, "name", stuff_doc_text(m, x->name));
        SET(o, "t", real32(m, x->t));
        if (!(x->long_ < 0.f)) SET(o, "long", real32(m, x->long_));
        if (x->bone) SET(o, "bone", stuff_doc_text(m, x->bone));
        stuff_doc_add(m, all, o);
    }
    SET(stuff_doc_in(m, v, "extras"), "events", all);
    return v;
}

// ---- the whole
static Doc *node_doc(Buf *b, const Figure *f, size_t i, size_t first) {
    Mem *m = b->m;
    const Joint *j = &AT(f->joints, i);
    Doc *n = stuff_doc_object(m), *kids = stuff_doc_list(m);
    V3 t = y_up(j->rest.t), s = size_up(j->rest.s);
    Quat q = quat_up(j->rest.r);
    SET(n, "name", stuff_doc_text(m, j->name));
    SET(n, "translation", reals(m, t.c, 3));
    SET(n, "rotation", reals(m, q.c, 4));
    if (!(j->rest.s.c[0] == 1.f && j->rest.s.c[1] == 1.f && j->rest.s.c[2] == 1.f)) SET(n, "scale", reals(m, s.c, 3));
    for (size_t k = 0; k < f->joints.n; k++) if (AT(f->joints, k).parent == i) stuff_doc_add(m, kids, WHOLE(k + first));
    if (kids->of.n) SET(n, "children", kids);
    return n;
}
static void skin_doc(Buf *b, const Figure *f, size_t first, Doc *doc) {
    Mem *m = b->m;
    Pose stands = rig_stands(m, f);
    Floats back = {0};
    for (size_t i = 0; i < stands.n; i++) {
        Xf g = trs_xf(&AT(stands, i)), x = trs_invert(&g);
        x = xf_after(&DOWN, &x);
        x = xf_after(&x, &UP);
        for (int k = 0; k < 16; k++) PUSH(m, back, k % 4 == 3 ? (k / 4 == 3 ? 1.f : 0.f) : (float)x.m[k % 4][k / 4]);
    }
    size_t at = view(b, back.p, back.n * sizeof *back.p, 0), root = 0;
    says(b, at, FLOAT, false, f->joints.n, "MAT4");
    while (root < f->joints.n && AT(f->joints, root).parent != NO_BONE) root++;
    if (root == f->joints.n) root = 0;
    Doc *s = stuff_doc_object(m), *all = stuff_doc_list(m), *l = stuff_doc_list(m);
    for (size_t i = 0; i < f->joints.n; i++) stuff_doc_add(m, all, WHOLE(first + i));
    SET(s, "joints", all);
    SET(s, "inverseBindMatrices", WHOLE(last_of(b)));
    SET(s, "skeleton", WHOLE(root + first));
    stuff_doc_add(m, l, s);
    SET(doc, "skins", l);
}
static Bytes pack(Buf *b, Doc *doc) {
    Mem *m = b->m;
    while (b->bin.n % 4) PUSH(m, b->bin, 0);
    Doc *one = stuff_doc_object(m), *l = stuff_doc_list(m);
    SET(one, "byteLength", WHOLE(b->bin.n));
    stuff_doc_add(m, l, one);
    SET(doc, "accessors", b->says);
    SET(doc, "bufferViews", b->views);
    SET(doc, "buffers", l);
    JsonOut text = json_out(m, false);
    stuff_doc_put(&text, doc);
    while (text.to.n % 4) PUSH(m, text.to, ' ');
    Bytes out = {0};
    bytes_put(m, &out, "glTF", 4);
    bytes_u32(m, &out, 2);
    bytes_u32(m, &out, (uint32_t)(28 + text.to.n + b->bin.n));
    bytes_u32(m, &out, (uint32_t)text.to.n);
    bytes_put(m, &out, "JSON", 4);
    bytes_put(m, &out, text.to.p, text.to.n);
    bytes_u32(m, &out, (uint32_t)b->bin.n);
    bytes_put(m, &out, "BIN", 4);
    bytes_put(m, &out, b->bin.p, b->bin.n);
    return out;
}
Bytes fig_write(Mem *m, const Figure *f, const FigMaps *maps, bool skinned) {
    // A body from elsewhere goes back with its own bones, for its own game.
    Figure theirs;
    if (f->guest.n) { theirs = retarget_out(m, f); f = &theirs; }
    Buf buf = {.m = m, .views = stuff_doc_list(m), .says = stuff_doc_list(m)}, *b = &buf;
    bool meshed = skinned && faces_of(&f->mesh);
    size_t first = meshed;
    Doc *look = jsons(m, &f->look.materials), *mesh = meshed ? mesh_doc(b, f, maps, look) : NULL, *nodes = stuff_doc_list(m), *roots = stuff_doc_list(m);
    if (meshed) {
        Doc *n = stuff_doc_object(m);
        SET(n, "name", stuff_doc_text(m, f->name));
        SET(n, "mesh", WHOLE(0));
        SET(n, "skin", WHOLE(0));
        stuff_doc_add(m, nodes, n);
        stuff_doc_add(m, roots, WHOLE(0));
    }
    for (size_t i = 0; i < f->joints.n; i++) {
        stuff_doc_add(m, nodes, node_doc(b, f, i, first));
        if (AT(f->joints, i).parent == NO_BONE) stuff_doc_add(m, roots, WHOLE(i + first));
    }
    Doc *doc = stuff_doc_object(m), *asset = stuff_doc_object(m);
    SET(asset, "version", stuff_doc_text(m, "2.0"));
    SET(asset, "generator", stuff_doc_text(m, "relay-art"));
    SET(doc, "asset", asset);
    SET(doc, "scene", WHOLE(0));
    Words owed = taken_owed(m, f);
    if (owed.n) {
        const char *all = AT(owed, 0);
        for (size_t i = 1; i < owed.n; i++) all = rig_words(m, "%s; %s", all, AT(owed, i));
        SET(asset, "copyright", stuff_doc_text(m, rig_words(m, "Movement made from recordings: %s", all)));
    }
    // For whoever takes its clips: the feet are turned down and the body is up by its heels.
    if (f->pitch != 0.f) {
        Doc *h = stuff_doc_object(m);
        SET(h, "degrees", real32(m, f->pitch));
        SET(h, "lift", real32(m, f->high));
        SET(stuff_doc_in(m, asset, "extras"), "heels", h);
    }
    // And how it goes on its four legs, where its kind does not go as a dog and a horse do.
    if (f->gait) SET(stuff_doc_in(m, asset, "extras"), "gait", stuff_doc_text(m, f->gait));
    if (meshed) { skin_doc(b, f, first, doc); looks(b, f, maps, look, doc); }
    Doc *clips = stuff_doc_list(m);
    for (size_t i = 0; i < f->clips.n; i++) if (AT(f->clips, i).frames.n) stuff_doc_add(m, clips, clip_doc(b, f, &AT(f->clips, i), first));
    if (clips->of.n) SET(doc, "animations", clips);
    Doc *scene = stuff_doc_object(m), *scenes = stuff_doc_list(m);
    SET(scene, "nodes", roots);
    stuff_doc_add(m, scenes, scene);
    SET(doc, "scenes", scenes);
    SET(doc, "nodes", nodes);
    if (mesh) {
        Doc *l = stuff_doc_list(m);
        stuff_doc_add(m, l, mesh);
        SET(doc, "meshes", l);
        stuff_uncoloured(m, doc, b->says, b->views);
        stuff_listed(m, doc);
        stuff_unsaid(doc);
    }
    return pack(b, doc);
}
