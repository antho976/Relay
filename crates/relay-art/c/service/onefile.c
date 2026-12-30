// A placed recipe as one .glb: every thing that put() puts, where it stands, with a node and a name of its own. `art_convert("room.star", "room.glb")`.
// Four of twenty who had never seen this program tried just that and got one file for each model and none of the room.
// What stands in several places has its mesh in the file once, a picture that several wear is in it once, a figure in each place has bones of its own, and what
// shines is a light too. The hulls a game bumps into and the sparser versions stay in the files of an export.
#include "service/in.h"
#include "service/packed.h"
#include "service/body.h"
#include "service/onefile.h"
#include "service/small.h"
#include "make/figure.h"
#include "place/out.h"
#include "file/png.h"
#include <math.h>
#include <string.h>

enum { O_IMAGES, O_SAMPLERS, O_TEXTURES, O_MATERIALS, O_MESHES, O_SKINS, O_NODES, O_ANIMATIONS, O_LISTS };
static const char *const LIST_IS[O_LISTS] = {"images", "samplers", "textures", "materials", "meshes", "skins", "nodes", "animations"};
typedef struct { size_t from, n; uint8_t key[32]; uint64_t stride; } Lump;
LIST(Lump, Lumps);
typedef struct { Mem *m; Bytes bin; Lumps lumps; Tree *views, *numbers, *all[O_LISTS], *roots, *lights; Words names; size_t shared; } OneFile;

static uint64_t count_of(const Tree *v, uint64_t or) { uint64_t n; return jot_u64(v, &n) ? n : or; }
static size_t long_(const Tree *l) { return l->kind == JSON_LIST ? l->n : 0; }
static Tree *inside(Tree *v, const char *key) { return v && v->kind == JSON_OBJECT ? jot_there(v, key) : NULL; }
/// A number that says which of a list becomes the one that list's own entry went to.
static void to_new(Mem *m, Tree *v, const char *key, const Ids *map) { uint64_t n; if (v && v->kind == JSON_OBJECT && jot_u64(jot_get(v, key), &n) && n < map->n) jot_set(m, v, key, jot_whole(m, map->p[n])); }
static void all_to_new(Mem *m, Tree *v, const Ids *map) { for (size_t i = 0; v && v->kind == JSON_OBJECT && i < v->n; i++) { const uint64_t n = count_of(v->p[i].is, UINT32_MAX); if (n < map->n) v->p[i].is = jot_whole(m, map->p[n]); } }
static void pictures_to_new(Mem *m, Tree *v, const Ids *map, int deep) {
    if (!v || v->kind != JSON_OBJECT || deep > 40) return;
    for (size_t i = 0; i < v->n; i++) { if (jot_ends(v->p[i].key, "Texture")) to_new(m, v->p[i].is, "index", map); pictures_to_new(m, v->p[i].is, map, deep + 1); }
}
static Flags marks_of(Mem *m, size_t n) {
    Flags o = {0};
    SIZED(m, o, n);
    FILL(o, 0);
    return o;
}
/// How it is turned, as a file has it: Y up.
static void quat_of(const Xf *x, float out[4]) {
    const double (*r)[4] = x->m, tr = r[0][0] + r[1][1] + r[2][2];
    double q[4], n = 0.;
    int i = 0;
    for (int k = 1; k < 3; k++) if (r[k][k] > r[i][i]) i = k;
    const int j = (i + 1) % 3, k = (i + 2) % 3;
    if (tr > 0.) { q[0] = r[2][1] - r[1][2]; q[1] = r[0][2] - r[2][0]; q[2] = r[1][0] - r[0][1]; q[3] = 1. + tr; }
    else { q[i] = 1. + r[i][i] - r[j][j] - r[k][k]; q[j] = r[j][i] + r[i][j]; q[k] = r[k][i] + r[i][k]; q[3] = r[k][j] - r[j][k]; }
    for (int c = 0; c < 4; c++) n += q[c] * q[c];
    n = 1. / sqrt(most(n, 1e-300));
    out[0] = (float)(q[0] * n); out[1] = (float)(q[2] * n); out[2] = (float)(-q[1] * n); out[3] = (float)(q[3] * n);
}
static bool a_hull(const Tree *v) { Text n; return jot_word(jot_get(v, "name"), &n) && jot_starts(n, "UCX_"); }
static const char *named(OneFile *o, const char *name) {
    const char *as = name;
    for (int i = 2; duty_among(&o->names, as); i++) as = jot_fmt(o->m, "%s_%d", name, i);
    PUSH(o->m, o->names, as);
    return as;
}
/// The same bytes once, whoever has them.
static uint32_t lump_of(OneFile *o, const uint8_t *p, size_t n, uint64_t stride, Tree *view) {
    const ShelfKey k = shelf_key(p, n);
    for (size_t i = 0; i < o->lumps.n; i++) { const Lump *l = &o->lumps.p[i]; if (l->n == n && l->stride == stride && !memcmp(l->key, k.b, 32)) { o->shared += n; return (uint32_t)i; } }
    while (o->bin.n % 16) PUSH(o->m, o->bin, 0);
    Lump l = {.from = o->bin.n, .n = n, .stride = stride};
    memcpy(l.key, k.b, 32);
    PUSH(o->m, o->lumps, l);
    bytes_put(o->m, &o->bin, p, n);
    jot_set(o->m, view, "buffer", jot_whole(o->m, 0));
    jot_set(o->m, view, "byteOffset", jot_whole(o->m, (int64_t)l.from));
    jot_push(o->m, o->views, view);
    return (uint32_t)(o->lumps.n - 1);
}
/// Its lamps as lights of that node. How strongly is in candela, as an Unreal level gets them.
static void lit(OneFile *o, Tree *held, const char *name, const PlaceLamps *lamps) {
    Mem *m = o->m;
    for (size_t i = 0; i < lamps->n; i++) {
        const PlaceLamp *l = &lamps->p[i];
        double top = 1e-9;
        for (int k = 0; k < 3; k++) top = most(top, l->cd.c[k]);
        if (top < .01) continue;
        Tree *v = jot_object(m), *node = jot_object(m), *x = jot_object(m), *is = jot_object(m), *color = jot_list(m);
        // Out of the face it shines from, so that it is not inside what it lights.
        const D3 at = l->faces ? dadd(l->at, dmul(l->way, .02)) : l->at;
        for (int k = 0; k < 3; k++) jot_push(m, color, jot_real(m, round(l->cd.c[k] / top * 1e4) / 1e4));
        jot_set(m, v, "type", jot_words(m, jot_t("point")));
        jot_set(m, v, "color", color);
        jot_set(m, v, "intensity", jot_real(m, round(top * 1e4) / 1e4));
        jot_set(m, is, "light", jot_whole(m, (int64_t)o->lights->n));
        jot_push(m, o->lights, v);
        jot_set(m, x, "KHR_lights_punctual", is);
        jot_set(m, node, "name", jot_words(m, jot_t(named(o, jot_fmt(m, "%s_Light", name)))));
        jot_set(m, node, "translation", jot_reals32(m, (const float[]){(float)at.c[0], (float)at.c[2], (float)-at.c[1]}, 3));
        jot_set(m, node, "extensions", x);
        jot_push(m, held, jot_whole(m, (int64_t)o->all[O_NODES]->n));
        jot_push(m, o->all[O_NODES], node);
    }
}
LIST(Xf, Xfs);
/// Flames beside each other as one light where their middle is: a game draws each light over all it reaches.
static PlaceLamps gathered(Mem *m, const PlaceLamps *all) {
    static const double NEAR = .3;
    PlaceLamps o = {0};
    for (size_t i = 0; i < all->n; i++) {
        PlaceLamp l = all->p[i];
        const double b = l.cd.c[0] + l.cd.c[1] + l.cd.c[2];
        size_t k = 0;
        if (!(b > 0.)) continue;
        while (k < o.n && dlen(dsub(o.p[k].at, l.at)) > NEAR) k++;
        if (k == o.n) { PUSH(m, o, l); continue; }
        PlaceLamp *q = &o.p[k];
        const double a = q->cd.c[0] + q->cd.c[1] + q->cd.c[2];
        q->at = dadd(dmul(q->at, a / (a + b)), dmul(l.at, b / (a + b)));
        q->cd = dadd(q->cd, l.cd);
        q->faces = false;
    }
    return o;
}
/// What of an asset shines. A painted one is of one material with a picture that says where: only the triangles that it lights up count, or each wall of a
/// lit house would be a lamp.
static PlaceLamps lamps_of(Mem *m, const Built *b, unsigned threads) {
    PlaceGlows g = level_glows(m, &b->glb);
    const size_t slots = g.n, n = faces_of(&b->mesh);
    bool shines = false;
    for (size_t k = 0; k < slots; k++) for (int c = 0; c < 3; c++) shines |= g.p[k].light.c[c] > 0.f;
    if (!shines) return (PlaceLamps){0};
    Mesh mesh = b->mesh;
    const Layer *mat = mesh_layer(&mesh, "mat"), *uv = mesh_layer(&mesh, "uv");
    if (b->painted && uv && uv->data.kind == OF_V2 && uv->by == BY_CORNER) {
        Ids of = {0};
        SIZED(m, of, n);
        for (size_t f = 0; f < n; f++) of.p[f] = mat && mat->data.kind == OF_U32 ? AT(mat->data.u32, f) : 0;
        for (size_t s = 0; s < slots; s++) {
            const Maps *x = s < b->mats.n ? sheet_of(&b->maps, b->mats.p[s]) : NULL;
            const Bytes *png = x ? sheet_pic(x, PIC_GLOW) : NULL;
            Png pic;
            Wrong w;
            D3 sum = d3(0., 0., 0.);
            size_t lit_ = 0;
            if (!png || !png_rgba(m, png->p, png->n, &pic, &w)) continue;
            for (size_t f = 0; f < n; f++) {
                if (of.p[f] != s) continue;
                const size_t a = AT(mesh.from, f), many = AT(mesh.from, f + 1) - a;
                float u = 0.f, v = 0.f;
                for (size_t k = 0; k < many; k++) { u += AT(uv->data.v2, a + k).c[0] / (float)many; v += AT(uv->data.v2, a + k).c[1] / (float)many; }
                const size_t px = place((double)withinf((u - floorf(u)) * (float)pic.wide, 0.f, (float)pic.wide - 1.f)), py = place((double)withinf((1.f - (v - floorf(v))) * (float)pic.high, 0.f, (float)pic.high - 1.f));
                const uint8_t *p = pic.px.p + (py * pic.wide + px) * 4;
                if (p[0] < 40 && p[1] < 40 && p[2] < 40) continue;
                for (int c = 0; c < 3; c++) sum.c[c] += pow(p[c] / 255., 2.2);
                of.p[f] = (uint32_t)(slots + s);
                lit_++;
            }
            while (g.n < slots * 2) PUSH(m, g, ((PlaceGlow){.glass = false}));
            for (int c = 0; c < 3 && lit_; c++) g.p[slots + s].light.c[c] = (float)(sum.c[c] / (double)lit_) * g.p[s].light.c[c];
            g.p[s].light = v3(0.f, 0.f, 0.f);
        }
        const Data d = {.kind = OF_U32, .u32 = of};
        mesh.layers = (Layers){0};
        for (size_t i = 0; i < b->mesh.layers.n; i++) PUSH(m, mesh.layers, b->mesh.layers.p[i]);
        (void)mesh_set(m, &mesh, "mat", BY_FACE, &d);
    }
    const PlaceLamps l = stead_lamps(m, &mesh, &g, threads);
    return gathered(m, &l);
}
typedef struct { const char *name; Bytes glb; PlaceLamps lamps; Xfs at; } OneThing;
/// One of them, and it in each place. NULL, or why not.
static const char *one_more(OneFile *o, const OneThing *t) {
    Mem *m = o->m;
    Tree *doc, *l;
    const uint8_t *bin;
    size_t n;
    Ids map[O_LISTS] = {{0}}, view = {0}, number = {0}, root = {0};
    const char *why = packed_opened(m, &t->glb, &doc, &bin, &n);
    if (why) return why;
    const Tree *old = jot_get(doc, "bufferViews"), *acc = jot_get(doc, "accessors"), *nodes = jot_get(doc, "nodes"), *meshes = jot_get(doc, "meshes");
    // What only a hull has goes with it.
    Flags hull = marks_of(m, long_(nodes)), told = marks_of(m, long_(acc)), seen = marks_of(m, long_(old));
    for (size_t i = 0; i < long_(nodes); i++) hull.p[i] = a_hull(nodes->p[i].is);
    for (size_t i = 0; i < long_(meshes); i++) {
        const Tree *prims = jot_get(meshes->p[i].is, "primitives");
        if (!a_hull(meshes->p[i].is)) continue;
        for (size_t k = 0; k < long_(prims); k++) {
            const Tree *with = jot_get(prims->p[k].is, "attributes");
            uint64_t q = count_of(jot_get(prims->p[k].is, "indices"), UINT64_MAX);
            if (q < told.n) told.p[q] = 1;
            for (size_t e = 0; e < with->n; e++) if ((q = count_of(with->p[e].is, UINT64_MAX)) < told.n) told.p[q] = 1;
        }
    }
    for (size_t i = 0; i < told.n; i++) { const uint64_t q = count_of(jot_get(acc->p[i].is, "bufferView"), UINT64_MAX); if (!told.p[i] && q < seen.n) seen.p[q] = 1; }
    l = inside(doc, "images");
    for (size_t i = 0; l && i < long_(l); i++) { const uint64_t q = count_of(jot_get(l->p[i].is, "bufferView"), UINT64_MAX); if (q < seen.n) seen.p[q] = 1; }
    for (size_t i = 0; i < long_(old); i++) {
        const Tree *v = old->p[i].is;
        const uint64_t from = count_of(jot_get(v, "byteOffset"), 0), many = count_of(jot_get(v, "byteLength"), 0);
        if (from > n || many > n - from) return "a part of its numbers lies outside the file";
        PUSH(m, view, seen.p[i] ? lump_of(o, bin + from, many, count_of(jot_get(v, "byteStride"), 0), jot_copy(m, v)) : 0);
    }
    for (size_t i = 0; i < long_(acc); i++) {
        if (told.p[i]) { PUSH(m, number, 0); continue; }
        Tree *v = jot_copy(m, acc->p[i].is), *few = inside(v, "sparse");
        to_new(m, v, "bufferView", &view);
        to_new(m, inside(few, "indices"), "bufferView", &view);
        to_new(m, inside(few, "values"), "bufferView", &view);
        PUSH(m, number, (uint32_t)o->numbers->n);
        jot_push(m, o->numbers, v);
    }
    for (size_t i = 0; l && i < long_(l); i++) {
        Tree *v = l->p[i].is, *was = o->all[O_IMAGES];
        size_t k = 0;
        to_new(m, v, "bufferView", &view);
        while (k < was->n && !jot_same(jot_get(was->p[k].is, "bufferView"), jot_get(v, "bufferView"))) k++;
        if (k == was->n) jot_push(m, was, v);
        PUSH(m, map[O_IMAGES], (uint32_t)k);
    }
    static const int SOME[4] = {O_SAMPLERS, O_TEXTURES, O_MATERIALS, O_MESHES};
    for (int s = 0; s < 4; s++) {
        const int is = SOME[s];
        l = inside(doc, LIST_IS[is]);
        for (size_t i = 0; l && i < long_(l); i++) {
            Tree *v = l->p[i].is, *to = o->all[is];
            if (is == O_MESHES && a_hull(v)) { PUSH(m, map[is], 0); continue; }
            if (is == O_TEXTURES) { to_new(m, v, "source", &map[O_IMAGES]); to_new(m, v, "sampler", &map[O_SAMPLERS]); }
            if (is == O_MATERIALS) { packed_dressed(m, v); pictures_to_new(m, v, &map[O_TEXTURES], 0); }
            Tree *prims = is == O_MESHES ? inside(v, "primitives") : NULL;
            for (size_t k = 0; prims && k < long_(prims); k++) {
                Tree *q = prims->p[k].is, *with = inside(q, "attributes"), *more = inside(q, "targets");
                to_new(m, q, "material", &map[O_MATERIALS]);
                // Ours holds wear and dirt for the game's own shader, not a colour; a crowd's are the dyes of what each wears.
                const Tree *wears = jot_at(o->all[O_MATERIALS], count_of(jot_get(q, "material"), UINT32_MAX));
                if (with && !jot_yes(jot_get(jot_get(jot_get(wears, "extras"), "relay"), "tint"))) jot_drop(with, "COLOR_0");
                to_new(m, q, "indices", &number);
                all_to_new(m, with, &number);
                for (size_t e = 0; more && e < long_(more); e++) all_to_new(m, more->p[e].is, &number);
            }
            // The same once: a tile that ten things wear is one material.
            size_t k = is == O_MESHES ? to->n : 0;
            while (k < to->n && !jot_same(to->p[k].is, v)) k++;
            if (k == to->n) jot_push(m, to, v);
            PUSH(m, map[is], (uint32_t)k);
        }
    }
    const Tree *scene = jot_at(jot_get(doc, "scenes"), count_of(jot_get(doc, "scene"), 0)), *tops = jot_get(scene, "nodes"), *skins = jot_get(doc, "skins"), *clips = jot_get(doc, "animations");
    const size_t clip0 = o->all[O_ANIMATIONS]->n;
    for (size_t s = 0; s < t->at.n; s++) {
        Ids node = {0}, skin = {0};
        size_t next = o->all[O_NODES]->n;
        const char *name = named(o, t->name);
        for (size_t i = 0; i < long_(nodes); i++) PUSH(m, node, hull.p[i] ? 0 : (uint32_t)next++);
        for (size_t i = 0; i < long_(skins); i++) PUSH(m, skin, (uint32_t)(o->all[O_SKINS]->n + i));
        for (size_t i = 0; i < long_(nodes); i++) {
            if (hull.p[i]) continue;
            Tree *v = jot_copy(m, nodes->p[i].is), *c = inside(v, "children");
            to_new(m, v, "mesh", &map[O_MESHES]);
            to_new(m, v, "skin", &skin);
            for (size_t k = 0; c && k < long_(c); k++) c->p[k].is = jot_whole(m, AT(node, count_of(c->p[k].is, 0)));
            jot_push(m, o->all[O_NODES], v);
        }
        for (size_t i = 0; i < long_(skins); i++) {
            Tree *v = jot_copy(m, skins->p[i].is), *j = inside(v, "joints");
            to_new(m, v, "inverseBindMatrices", &number);
            to_new(m, v, "skeleton", &node);
            for (size_t k = 0; j && k < long_(j); k++) j->p[k].is = jot_whole(m, AT(node, count_of(j->p[k].is, 0)));
            jot_push(m, o->all[O_SKINS], v);
        }
        for (size_t i = 0; i < long_(clips); i++) {
            // In each place the same clip, so it is one that moves them all.
            Tree *v = jot_copy(m, clips->p[i].is), *x = inside(v, "samplers"), *c = inside(v, "channels");
            for (size_t k = 0; c && k < long_(c); k++) to_new(m, inside(c->p[k].is, "target"), "node", &node);
            if (s) { Tree *to = inside(o->all[O_ANIMATIONS]->p[clip0 + i].is, "channels"); for (size_t k = 0; to && c && k < long_(c); k++) jot_push(m, to, c->p[k].is); continue; }
            Text is = jot_t("clip");
            for (size_t k = 0; x && k < long_(x); k++) { to_new(m, x->p[k].is, "input", &number); to_new(m, x->p[k].is, "output", &number); }
            jot_word(jot_get(v, "name"), &is);
            jot_set(m, v, "name", jot_say(m, "%s %.*s", t->name, TREE_T(is)));
            jot_push(m, o->all[O_ANIMATIONS], v);
        }
        Tree *mine = jot_list(m), *v = jot_object(m);
        for (size_t i = 0; i < long_(tops); i++) { const uint64_t q = count_of(jot_at(tops, i), UINT64_MAX); if (q < hull.n && !hull.p[q]) jot_push(m, mine, jot_whole(m, node.p[q])); }
        lit(o, mine, name, &t->lamps);
        const Xf *put = &t->at.p[s];
        float turn[4];
        quat_of(put, turn);
        jot_set(m, v, "name", jot_words(m, jot_t(name)));
        jot_set(m, v, "translation", jot_reals32(m, (const float[]){(float)put->m[0][3], (float)put->m[2][3], (float)-put->m[1][3]}, 3));
        jot_set(m, v, "rotation", jot_reals32(m, turn, 4));
        jot_set(m, v, "children", mine);
        jot_push(m, o->all[O_NODES], v);
        PUSH(m, root, (uint32_t)(o->all[O_NODES]->n - 1));
    }
    for (size_t i = 0; i < root.n; i++) jot_push(m, o->roots, jot_whole(m, root.p[i]));
    return NULL;
}
bool duty_one_file_is(Duty *a, const char *rel, Made *made) {
    const char *out = duty_said(a, a->req, "out");
    if (!jot_ends(jot_t(rel), ".star") || duty_said(a, a->req, "figure") || !out || !jot_ends(jot_t(out), ".glb") || !duty_recipe(a, rel, made)) return false;
    const RRecipe *r = made->r.recipe;
    if (!r->figures.n) return true;
    // One body, and nothing put but that: it is the body that is asked for.
    for (size_t i = 0; i < r->placed.n; i++) { bool body = false; for (size_t k = 0; k < r->figures.n; k++) body |= recipe_alike(r->figures.p[k].name, r->placed.p[i].mesh); if (!body) return true; }
    return r->figures.n > 1 && r->placed.n;
}
Tree *duty_one_file(Duty *a, const char *rel, Made *made) {
    Mem *m = a->m;
    const RRecipe *r = made->r.recipe;
    const Words all = {0};
    const LevelAll *level;
    DutyBodies bodies;
    ServiceSmall light;
    const char *out = duty_said(a, a->req, "out"), *why, *to;
    if ((why = service_small_ask(m, a->req, false, a->tool->threads, &light))) return WRONG(a, "%s", why);
    light.want.plain = false;
    if (!(to = service_inside(m, a->root, jot_t(out), &a->wrong)) || !duty_make(a, rel, &all, made) || !duty_bodies(a, rel, made, &all, false, &bodies) || !duty_level(a, rel, made, &level, NULL)) return NULL;
    const size_t assets = made->ones.n;
    if (!level->placed.n && assets + bodies.n > 1) return WRONG(a, "%s puts nothing anywhere, so there is no one place to write: put(asset, at=, yaw=) them first; art_export writes each as a file of its own", rel);
    LIST(Text, Texts);
    Texts names = {0};
    for (size_t i = 0; i < assets; i++) PUSH(m, names, jot_t(made->ones.p[i].name));
    for (size_t i = 0; i < bodies.n; i++) PUSH(m, names, jot_t(bodies.p[i].name));
    const LevelItems items = level_items(m, names.p, names.n, level);
    OneFile o = {.m = m, .views = jot_list(m), .numbers = jot_list(m), .roots = jot_list(m), .lights = jot_list(m)};
    for (int i = 0; i < O_LISTS; i++) o.all[i] = jot_list(m);
    size_t things = 0, tris = 0;
    for (size_t i = 0; i < names.n; i++) {
        OneThing t = {.name = jot_word_of(m, names.p[i])};
        for (size_t k = 0; k < items.n; k++) if (items.p[k].which == i) PUSH(m, t.at, items.p[k].put);
        if (!t.at.n) continue;
        if (i < assets) {
            const Built *b = made->ones.p[i].built;
            if (!duty_file(a, b, &t.glb)) return NULL;
            t.lamps = lamps_of(m, b, a->tool->threads);
            tris += b->report.tris * t.at.n;
        } else {
            const DutyBody *b = &bodies.p[i - assets];
            FigMaps worn = {0};
            if (b->maps) { const Maps in = duty_within(m, b->maps); make_figure_maps(m, &in, &worn, a->tool->threads); }
            t.glb = service_glb(m, b->all.is, &worn);
            tris += faces_of(service_mesh(b->all.is).mesh) * t.at.n;
        }
        things++;
        if ((why = one_more(&o, &t))) return WRONG(a, "%s: %s", t.name, why);
    }
    if (!things) return WRONG(a, "%s puts nothing that it makes", rel);
    Tree *doc = jot_object(m), *asset = jot_object(m), *scenes = jot_list(m), *scene = jot_object(m), *v = jot_object(m), *notes = jot_list(m);
    const char *called = level_scene_name(m, rel);
    jot_set(m, asset, "version", jot_words(m, jot_t("2.0")));
    jot_set(m, asset, "generator", jot_words(m, jot_t("relay-art")));
    jot_set(m, scene, "name", jot_words(m, jot_t(called)));
    jot_set(m, scene, "nodes", o.roots);
    jot_push(m, scenes, scene);
    jot_set(m, doc, "asset", asset);
    Tree *uses = jot_list(m);
    for (size_t i = 0; i < o.all[O_MATERIALS]->n; i++) {
        const Tree *x = jot_get(o.all[O_MATERIALS]->p[i].is, "extensions");
        for (size_t k = 0; x->kind == JSON_OBJECT && k < x->n; k++) { bool had = false; for (size_t q = 0; q < uses->n; q++) { Text t; had |= jot_word(uses->p[q].is, &t) && jot_alike(t, x->p[k].key); } if (!had) jot_push(m, uses, jot_words(m, x->p[k].key)); }
    }
    if (o.lights->n) {
        Tree *x = jot_object(m), *l = jot_object(m);
        jot_set(m, l, "lights", o.lights);
        jot_set(m, x, "KHR_lights_punctual", l);
        jot_set(m, doc, "extensions", x);
        jot_push(m, uses, jot_words(m, jot_t("KHR_lights_punctual")));
    }
    if (uses->n) jot_set(m, doc, "extensionsUsed", uses);
    jot_set(m, doc, "scene", jot_whole(m, 0));
    jot_set(m, doc, "scenes", scenes);
    static const int ORDER[O_LISTS] = {O_NODES, O_MESHES, O_MATERIALS, O_TEXTURES, O_IMAGES, O_SAMPLERS, O_SKINS, O_ANIMATIONS};
    for (int i = 0; i < O_LISTS; i++) if (o.all[ORDER[i]]->n) jot_set(m, doc, LIST_IS[ORDER[i]], o.all[ORDER[i]]);
    Bytes b = packed_bound(m, doc, &o.bin, o.numbers, o.views);
    if (light.is) {
        ServiceMade one;
        if ((why = service_small_of(m, &light, &called, &b, 1, &one))) return WRONG(a, "%s: %s", rel, why);
        b = one.glb;
        v = jot_copy(m, one.said);
    }
    if ((why = service_write(m, to, b.p, b.n))) return WRONG(a, "%s: %s", out, why);
    jot_set(m, v, "written", jot_words(m, jot_t(out)));
    jot_set(m, v, "bytes", jot_whole(m, (int64_t)b.n));
    if (!light.is) {
        jot_set(m, v, "things", jot_whole(m, (int64_t)things));
        jot_set(m, v, "places", jot_whole(m, (int64_t)o.roots->n));
        jot_set(m, v, "tris", jot_whole(m, (int64_t)tris));
        if (o.lights->n) jot_set(m, v, "lights", jot_whole(m, (int64_t)o.lights->n));
        if (o.all[O_ANIMATIONS]->n) jot_set(m, v, "clips", jot_whole(m, (int64_t)o.all[O_ANIMATIONS]->n));
    }
    jot_push(m, notes, jot_words(m, jot_t("collision, LODs and what an engine is told are not in it: art_export writes those, a file for each thing")));
    if (r->place) jot_push(m, notes, jot_words(m, jot_t("its sky, fog, strewn copies and water are not in it")));
    jot_set(m, v, "notes", notes);
    duty_warned(m, r, v);
    return v;
}
