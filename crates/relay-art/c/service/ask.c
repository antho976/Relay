// `query` and `where`: numbers instead of pictures. src/service.rs, `duty_do_query`, `duty_do_where`, `scene`, `one`.
#include "service/body.h"
#include "comb/cost.h"
#include "level/fall.h"
#include "paint/shelf.h"
#include "model/npz.h"
#include <float.h>

/// The placed items of a recipe, or every asset at the origin when it places none.
static bool scene(Duty *a, const char *rel, Made *made, QueryItems *out) {
    Mem *m = a->m;
    *out = (QueryItems){0};
    if (!(duty_figure_file(rel) ? duty_probe_made(a, rel, NULL, made) : duty_made(a, rel, NULL, made))) return false;
    const RRecipe *r = made->r.recipe;
    const LevelAll *level;
    static const RPlaceds UNPLACED;
    const bool file = duty_figure_file(rel);
    if (!file && !duty_level(a, rel, made, &level, NULL)) return false;
    const RPlaceds *placed = file ? &UNPLACED : &level->placed;
    static const Xf STILL = {{{1.f, 0.f, 0.f, 0.f}, {0.f, 1.f, 0.f, 0.f}, {0.f, 0.f, 1.f, 0.f}}};
    unsigned threads = a->tool->threads;
    if (!placed->n) for (size_t i = 0; i < made->ones.n; i++) { const BuiltOne *o = &made->ones.p[i]; PUSH(m, *out, query_item(m, o->name, o->built, duty_asset(r, o->name), &STILL, NULL, threads)); }
    for (size_t i = 0; i < placed->n; i++) {
        const RPlaced *p = &placed->p[i];
        const char *name = jot_word_of(m, p->mesh);
        const BuiltOne *o = duty_one(&made->ones, name);
        if (o) PUSH(m, *out, query_placed(m, p, o->built, duty_asset(r, name), threads));
    }
    return true;
}
/// The first of a recipe's models by this name; NULL with `wrong`.
static const BuiltOne *one(Duty *a, const char *rel, const char *name, Made *made) {
    Words only = {0};
    PUSH(a->m, only, name);
    if (!(duty_figure_file(rel) ? duty_probe_made(a, rel, &only, made) : duty_made(a, rel, &only, made))) return NULL;
    if (made->ones.n) return &made->ones.p[0];
    for (size_t i = 0; made->r.recipe && i < made->r.recipe->figures.n; i++) if (recipe_is(made->r.recipe->figures.p[i].name, name))
        return WRONG(a, "%s has bones, and this is asked of a model: art_rig(path, tree=true) lists the bones and materials take() goes by, \"sizes\" measures a body, \"round\" gives points on its skin, \"parts\" the size and place of each part", name);
    return WRONG(a, "%s is not an asset of %s (or has no done())", name, rel);
}
static Tree *under(Mem *m, const char *key, Tree *is) { Tree *v = jot_object(m); jot_set(m, v, key, is); return v; }
static float r4(float x) { return roundf(x * 1e4f) / 1e4f; }
static Tree *r4v(Mem *m, float x, float y, float z) { return jot_reals32(m, (const float[]){r4(x), r4(y), r4(z)}, 3); }
/// A JSON number as the f32 the questions are asked in.
static bool real32(const Tree *v, float *out) { double x; if (!jot_f64(v, &x)) return false; *out = (float)x; return true; }
/// What is under a key, a null that is said too; NULL where nothing is said.
static const Tree *there(const Tree *of, const char *key) { for (size_t i = 0; of->kind == JSON_OBJECT && i < of->n; i++) if (jot_alike(of->p[i].key, jot_t(key))) return of->p[i].is; return NULL; }
static bool embeds(const void *of, const char *name) { return check_embeds(of, name); }

static Tree *box(Duty *a, const char *rel, const char *n) {
    Made made;
    const BuiltOne *o = one(a, rel, n, &made);
    if (!o) return NULL;
    V3 lo = o->built->report.lo, hi = o->built->report.hi;
    Tree *b = jot_object(a->m);
    jot_set(a->m, b, "min", r4v(a->m, lo.c[0], lo.c[1], lo.c[2]));
    jot_set(a->m, b, "max", r4v(a->m, hi.c[0], hi.c[1], hi.c[2]));
    jot_set(a->m, b, "size", r4v(a->m, hi.c[0] - lo.c[0], hi.c[1] - lo.c[1], hi.c[2] - lo.c[2]));
    jot_set(a->m, b, "center", r4v(a->m, (hi.c[0] + lo.c[0]) / 2.f, (hi.c[1] + lo.c[1]) / 2.f, (hi.c[2] + lo.c[2]) / 2.f));
    return under(a->m, "bbox", b);
}
void open_bounds(Mem *m, const Mesh *of, V3s *lo, V3s *hi);                                      // open/open.h, whose words for a body are not needed here
/// The pieces a kit of it has, by the names take() knows them by: the largest first in each of its materials.
static Tree *opened(Duty *a, const char *rel, const char *n) {
    enum { TOLD = 80 };
    Made made; Mem *m = a->m; size_t left = 0, told = 0; Words mats = {0}; MakeWrong wrong; Mesh mesh; const Mesh *g = &mesh;
    const BuiltOne *it = one(a, rel, n, &made);
    if (!it) return NULL;
    // As its parts are before their paint, for by their stuffs they are named. A file has no recipe behind it: it is what it is.
    const RAssetRecipe *is = duty_asset(made.r.recipe, n);
    if (!is) { g = &it->built->mesh; mats = it->built->mats; }
    else if (!built_draft(a->tool, m, &made.r, a->root, is, 0, NULL, &mesh, &mats, &wrong)) { a->wrong = duty_told(m, rel, &wrong); return NULL; }
    const Layer *l = mesh_layer(g, "mat"); Tree *all = jot_object(m);
    for (size_t k = 0; k < mats.n; k++) {
        Flags of = {0}; V3s lo = {0}, hi = {0}; bool any = false;
        SIZED(m, of, faces_of(g));
        for (size_t t = 0; t < of.n; t++) { of.p[t] = l && l->data.kind == OF_U32 ? AT(l->data.u32, t) == k : k == 0; any |= of.p[t]; }
        if (!any) continue;
        const Mesh its = mesh_keep(m, g, of);
        open_bounds(m, &its, &lo, &hi);
        for (size_t i = 0; i < lo.n; i++) {
            if (told == TOLD) { left++; continue; }
            told++;
            const V3 s = sub(AT(hi, i), lo.p[i]), c = mul(add(lo.p[i], hi.p[i]), 0.5f); Tree *is = jot_object(m); char name[256];
            jot_set(m, is, "at", r4v(m, c.c[0], c.c[1], c.c[2]));
            jot_set(m, is, "size", r4v(m, s.c[0], s.c[1], s.c[2]));
            snprintf(name, sizeof name, "%s_%zu", mats.p[k], i + 1);
            jot_set(m, all, jot_word_of(m, jot_t(name)), is);
        }
    }
    Tree *v = under(m, "open", all);
    if (left) jot_set(m, v, "smaller", jot_whole(m, (int64_t)left));
    return v;
}
static const QueryItem *find(const QueryItems *l, const Tree *n) { for (size_t i = 0; i < l->n; i++) if (jot_is(n, l->p[i].asset) || jot_is(n, l->p[i].label)) return &l->p[i]; return NULL; }
static Tree *none(Mem *m, const char *key, const char *why) { Tree *v = under(m, key, jot_null(m)); jot_set(m, v, "why", jot_words(m, jot_t(why))); return v; }

static FallThing falls(Mem *m, const RRecipe *r, const BuiltOne *o) {
    const RAssetRecipe *is = duty_asset(r, o->name);
    const Built *b = o->built;
    RTexts *mats = NEW(m, RTexts, {0});
    struct { FallPiece *p; size_t n, cap; } pieces = {0};
    for (size_t i = 0; i < b->mats.n; i++) PUSH(m, *mats, jot_t(b->mats.p[i]));
    for (size_t i = 0; i < b->pieces.n; i++) {
        RTexts *own = NEW(m, RTexts, {0});
        for (size_t k = 0; k < b->pieces.p[i].is->mats.n; k++) PUSH(m, *own, jot_t(b->pieces.p[i].is->mats.p[k]));
        PUSH(m, pieces, ((FallPiece){&b->pieces.p[i].is->mesh, own, b->pieces.p[i].at}));
    }
    return (FallThing){jot_t(o->name), &b->mesh, mats, pieces.p, pieces.n, is && is->done && (is->done->collide.is == COLLIDE_MESH || is->done->collide.is == COLLIDE_NO)};
}
/// Whether a level holds, as it was found once: some seconds of its falling are seconds of ours. What was found goes by each model that is in it and by where each of
/// them lies, so nothing of an older one is taken for this.
static Json holding(Duty *a, const RPlaceds *placed, const BuiltOnes *ones, const FallThing *things, size_t n, double seconds) {
    Mem *m = a->m;
    Shelf *shelf = &a->tool->shelf;
    ShelfKey key = shelf_key("holds", 5);
    Bytes had = {0};
    Json j;
    JsonWrong w;
    for (size_t i = 0; i < n; i++) {
        key = shelf_key_with(&key, ones->p[i].name, strlen(ones->p[i].name) + 1);
        key = shelf_key_with(&key, ones->p[i].built->key, sizeof ones->p[i].built->key);
        for (size_t k = 0; k < ones->p[i].built->mats.n; k++) key = shelf_key_with(&key, ones->p[i].built->mats.p[k], strlen(ones->p[i].built->mats.p[k]) + 1);
        key = shelf_key_with(&key, things[i].level ? "1" : "0", 1);
    }
    for (size_t i = 0; i < placed->n; i++) {
        const RPlaced *p = &placed->p[i];
        JsonOut o = json_out(m, false);
        json_put(&o, &p->props);
        key = shelf_key_with(&key, p->mesh.p, p->mesh.n);
        key = shelf_key_with(&key, p->kind.p, p->kind.n);
        key = shelf_key_with(&key, &p->at, sizeof p->at);
        key = shelf_key_with(&key, &p->rot, sizeof p->rot);
        key = shelf_key_with(&key, o.to.p, o.to.n);
    }
    key = shelf_key_with(&key, &seconds, sizeof seconds);
    if (shelf->dir && shelf_get(m, shelf, "holds", &key, &had) && json_read(m, had.p, had.n, &j, &w)) return j;
    const double begun = service_clock();
    j = level_holds(m, *placed, things, n, seconds, a->tool->threads);
    if (shelf->dir && (service_clock() - begun) * 1e3 >= shelf->worth) { JsonOut o = json_out(m, false); json_put(&o, &j); shelf_put(shelf, "holds", &key, &o.to); }
    return j;
}
static Tree *physics(Duty *a, const char *rel, const Tree *q) {
    Mem *m = a->m;
    const char *n = duty_said(a, q, "physics");
    const unsigned threads = a->tool->threads;
    Made made;
    if (n) {
        Words only = {0};
        double mass;
        const bool heavy = duty_number(q, "mass", &mass);
        PUSH(m, only, n);
        if (!duty_made(a, rel, &only, &made)) return NULL;
        for (size_t i = 0; i < made.r.recipe->figures.n; i++) if (recipe_is(made.r.recipe->figures.p[i].name, n)) return WRONG(a, "%s has bones: rig says what its bodies weigh once a clip has c.ragdoll()", n);
        if (!made.ones.n) return WRONG(a, "%s is not an asset of %s (or has no done())", n, rel);
        const FallThing t = falls(m, made.r.recipe, &made.ones.p[0]);
        const Json j = level_weighed(m, &t, heavy ? &mass : NULL, duty_said(a, q, "made_of"), threads);
        return under(m, "physics", jot_of(m, &j));
    }
    // The level: where all came to rest, and whether it stays so.
    const LevelAll *level;
    if (!duty_made(a, rel, NULL, &made) || !duty_level(a, rel, &made, &level, NULL)) return NULL;
    if (!level->placed.n) return WRONG(a, "the recipe places nothing: {\"physics\": \"SM_X\"} asks of one asset, put() or physics.pile() make a level");
    struct { FallThing *p; size_t n, cap; } all = {0};
    double seconds = 3.;
    duty_number(q, "seconds", &seconds);
    for (size_t i = 0; i < made.ones.n; i++) PUSH(m, all, falls(m, made.r.recipe, &made.ones.p[i]));
    const Json j = holding(a, &level->placed, &made.ones, all.p, all.n, least(most(seconds, 0.1), 30.));
    Tree *v = under(m, "physics", jot_of(m, &j));
    if (jot_yes(jot_get(q, "places"))) {
        Tree *l = jot_list(m);
        for (size_t i = 0; i < level->placed.n; i++) {
            const RPlaced *p = &level->placed.p[i];
            Tree *o = jot_list(m), *at = jot_list(m), *rot = jot_list(m);
            for (int k = 0; k < 3; k++) { jot_push(m, at, jot_real(m, p->at.c[k])); jot_push(m, rot, jot_real(m, p->rot.c[k])); }
            jot_push(m, o, jot_words(m, p->mesh));
            jot_push(m, o, at);
            jot_push(m, o, rot);
            jot_push(m, l, o);
        }
        jot_set(m, v, "places", l);
    }
    return v;
}

/// The surface under every pixel of an asset's pictures, for a painter of the maker's own (stuff/own.h).
static Tree *texels(Duty *a, const char *rel, const Tree *q) {
    Mem *m = a->m;
    const char *name = duty_said(a, q, "texels"), *to = duty_said(a, q, "to"), *why;
    if (!name) return WRONG(a, "texels is an asset's name: {\"texels\": \"SM_X\", \"to\": \"w/texels.npz\"}");
    if (!to) to = "w/texels.npz";
    size_t n = strlen(to);
    if (n < 5 || strcmp(to + n - 4, ".npz")) return WRONG(a, "to is a .npz, numpy's: \"w/texels.npz\"");
    SheetTexels got = {.m = m};
    if (!duty_texels(a, rel, name, &got)) return NULL;
    Tree *all = jot_list(m);
    for (size_t i = 0; i < got.of.n; i++) {
        const SheetTexel *t = &got.of.p[i];
        const char *file = t->set ? jot_fmt(m, "%.*s_%s.npz", (int)(n - 4), to, t->set) : to, *path = service_inside(m, a->root, jot_t(file), &a->wrong);
        if (!path) return NULL;
        Mem own;
        mem_open(&own);
        const size_t side = t->side;
        struct { uint16_t *p; size_t n, cap; } ways = {0};
        V2s uv = {0};
        SIZED(&own, ways, t->n.n * 3);
        for (size_t k = 0; k < t->n.n; k++) for (size_t c = 0; c < 3; c++) ways.p[k * 3 + c] = import_half(t->n.p[k].c[c]);
        // As the rows of a picture go: down.
        for (size_t k = 0; k < t->uv.n; k++) PUSH(&own, uv, ((V2){{t->uv.p[k].c[0], 1.f - t->uv.p[k].c[1]}}));
        const ImportArray of[] = {
            {.name = "tri", .p = (const uint8_t *)t->tri.p, .rows = t->tri.n, .deep = 3, .each = 3, .kind = 'f', .size = 4},
            {.name = "uv", .p = (const uint8_t *)uv.p, .rows = t->tri.n, .deep = 3, .each = 2, .kind = 'f', .size = 4},
            {.name = "position", .p = (const uint8_t *)t->p.p, .rows = side, .deep = side, .each = 3, .kind = 'f', .size = 4},
            {.name = "normal", .p = (const uint8_t *)ways.p, .rows = side, .deep = side, .each = 3, .kind = 'f', .size = 2},
            {.name = "part", .p = (const uint8_t *)t->part.p, .rows = side, .deep = side, .each = 1, .kind = 'i', .size = 2},
            {.name = "material", .p = (const uint8_t *)t->mat.p, .rows = side, .deep = side, .each = 1, .kind = 'i', .size = 2}};
        const Bytes b = import_npz_of(&own, of, sizeof of / sizeof *of);
        why = service_write(m, path, b.p, b.n);
        const double mb = (double)b.n / 1e6;
        mem_close(&own);
        if (why) return WRONG(a, "%s: %s", file, why);
        Tree *o = jot_object(m), *mats = jot_list(m);
        jot_set(m, o, "path", jot_words(m, jot_t(file)));
        jot_set(m, o, "size", jot_whole(m, (int64_t)side));
        jot_set(m, o, "mb", jot_real(m, round(mb)));
        for (size_t k = 0; k < t->names.n; k++) jot_push(m, mats, jot_words(m, jot_t(t->names.p[k])));
        jot_set(m, o, "materials", mats);
        if (got.of.n > 1) {
            // Which of them this file is of: the numbers go through all.
            Tree *holds = jot_list(m);
            for (size_t k = 0; k < t->names.n; k++) { bool is = false; for (size_t j = 0; j < t->mat.n && !is; j++) is = t->mat.p[j] == (int16_t)k; if (is) jot_push(m, holds, jot_words(m, jot_t(t->names.p[k]))); }
            jot_set(m, o, "holds", holds);
        }
        jot_push(m, all, o);
    }
    Tree *v = under(m, "texels", all->n == 1 ? jot_copy(m, jot_at(all, 0)) : all);
    jot_set(m, v, "arrays", jot_words(m, jot_t("position, normal [row, column, xyz] of the dense surface; part, material [row, column], -1: nothing there; material counts through materials from 0")));
    jot_set(m, v, "then", jot_words(m, jot_t("t = np.load(path); np.savez(\"w/paint.npz\", tri=t[\"tri\"], uv=t[\"uv\"], color=.. as on a screen, rough=, metal=, height= metres, mask=), any of them; in the recipe tex.own(\"w/paint.npz\")")));
    if (all->n > 1) jot_set(m, v, "sets", jot_words(m, jot_t("one file a set, its materials in holds: paint each by itself, and give those materials tex.own(<its npz>)")));
    return v;
}
/// What combed hair costs as strands, strips and shells, and from afar.
static Tree *combed_way(Mem *m, const CombWay *w) {
    Tree *o = jot_object(m);
    if (w->why) { jot_set(m, o, "refused", jot_words(m, jot_t(w->why))); return o; }
    jot_set(m, o, "tris", jot_whole(m, (int64_t)w->tris));
    if (w->how == COMB_STRANDS) jot_set(m, o, "hairs", jot_whole(m, (int64_t)w->of.hairs));
    else if (w->how == COMB_STRIPS) jot_set(m, o, "strips", jot_whole(m, (int64_t)w->of.locks));
    else jot_set(m, o, "slices", jot_whole(m, (int64_t)w->of.slices));
    if (w->of.fewer) jot_set(m, o, "tris_too_few", jot_bool(m, true));
    return o;
}
static Tree *combed(Duty *a, const char *rel, const char *name) {
    Mem *m = a->m;
    Made made;
    CombTolds all;
    if (!duty_recipe(a, rel, &made)) return NULL;
    const char *why = comb_costs(m, a->tool, a->root, made.r.recipe, &made.r.said, name, &all);
    if (why) return WRONG(a, "%s", why);
    if (!all.n) return WRONG(a, "%s has no combed hair: a.add(solid.ball(.1).comb(\"fur\", .02), \"Fur\")", name);
    Tree *l = jot_list(m);
    for (size_t i = 0; i < all.n; i++) {
        const CombTold *t = &all.p[i];
        Tree *o = jot_object(m), *far = jot_list(m);
        jot_set(m, o, "of", jot_words(m, jot_t(t->mat)));
        jot_set(m, o, "kind", jot_words(m, t->is->kind));
        jot_set(m, o, "now", jot_words(m, jot_t(comb_hows[t->as.how])));
        jot_set(m, o, "area_m2", jot_real(m, round((double)t->as.of.area * 1e4) / 1e4));
        jot_set(m, o, "longest_mm", jot_real(m, round((double)t->as.of.longest * 1e4) / 10.));
        if (t->alone) jot_set(m, o, comb_hows[t->as.how], combed_way(m, &t->as));
        else for (int k = 0; k < COMB_HOWS; k++) jot_set(m, o, comb_hows[k], combed_way(m, &t->ways[k]));
        for (int k = 0; k < 3; k++) jot_push(m, far, combed_way(m, &t->far[k]));
        jot_set(m, o, "lods", far);
        jot_push(m, l, o);
    }
    return under(m, "comb", l);
}
Tree *duty_do_query(Duty *a) {
    Mem *m = a->m;
    const char *rel = duty_said(a, a->req, "recipe"), *n;
    if (!rel) return WRONG(a, "query needs recipe");
    if (!there(a->req, "q")) return WRONG(a, "query needs q, such as {\"bbox\": \"SM_X\"}");
    const Tree *q = jot_get(a->req, "q"), *v;
    Made made;
    QueryItems items;
    float max;
    if ((n = duty_said(a, q, "bbox"))) return box(a, rel, n);
    if ((n = duty_said(a, q, "open"))) return opened(a, rel, n);
    if (there(q, "turn")) return duty_figure_file(rel) ? duty_turned(a, rel, q) : WRONG(a, "turn is asked of a .glb or .gltf: what a node and all that hangs on it meet when it goes round");
    v = jot_get(q, "clearance");
    if (v->kind == JSON_LIST && v->n == 2) {
        float near = 0.01f;
        real32(jot_get(q, "near"), &near);
        if (!scene(a, rel, &made, &items)) return NULL;
        const QueryItem *two[2];
        for (size_t i = 0; i < 2; i++) if (!(two[i] = find(&items, jot_at(v, i)))) { Text t = jot_text(m, jot_at(v, i), false); return WRONG(a, "%s is not in the scene", jot_word_of(m, t)); }
        return under(m, "clearance", query_clearance(m, two[0], two[1], near));
    }
    v = jot_get(q, "section");
    if (v->kind == JSON_LIST) {
        float z;
        Text name;
        if (!jot_word(jot_at(v, 0), &name) || !real32(jot_at(v, 1), &z)) return WRONG(a, "section is [asset, z]");
        n = jot_word_of(m, name);
        const BuiltOne *o = one(a, rel, n, &made);
        if (!o) return NULL;
        static const Xf STILL = {{{1.f, 0.f, 0.f, 0.f}, {0.f, 1.f, 0.f, 0.f}, {0.f, 0.f, 1.f, 0.f}}};
        QueryItem i = query_item(m, n, o->built, duty_asset(made.r.recipe, n), &STILL, NULL, a->tool->threads);
        return under(m, "section", query_section(m, &i, z));
    }
    if ((v = there(q, "ray"))) {
        V3 from, dir;
        if (!duty_place(jot_get(v, "from"), &from)) return WRONG(a, "ray needs from [x,y,z]");
        if (!duty_place(jot_get(v, "dir"), &dir)) return WRONG(a, "ray needs dir [x,y,z]");
        if (!scene(a, rel, &made, &items)) return NULL;
        bool said = real32(jot_get(v, "max"), &max);
        Tree *hit = query_ray(m, &items, from, dir, said ? max : query_across(&items, from));
        return hit ? under(m, "ray", hit) : none(m, "ray", query_missed(m, &items, made.r.recipe, said ? &max : NULL));
    }
    if ((v = there(q, "height"))) {
        float x, y, top = -FLT_MAX;
        if (v->kind != JSON_LIST || !real32(jot_at(v, 0), &x) || !real32(jot_at(v, 1), &y)) return WRONG(a, "height is [x, y]: how high the topmost thing there is, and the ground");
        if (!scene(a, rel, &made, &items)) return NULL;
        for (size_t k = 0; k < items.n; k++) top = mostf(top, items.p[k].box.hi.c[2]);
        V3 from = v3(x, y, top + 1.f);
        Tree *hit = query_ray(m, &items, from, v3(0.f, 0.f, -1.f), query_across(&items, from));
        if (!hit) return none(m, "height", query_missed(m, &items, made.r.recipe, NULL));
        Tree *o = under(m, "height", jot_copy(m, jot_at(jot_get(hit, "point"), 2)));
        jot_set(m, o, "on", hit);
        // Under a tree or a roof: how high the ground is, which is what z= and look= want.
        const RPlace *place = made.r.recipe->place;
        QueryItems land = {0};
        for (size_t k = 0; place && k < items.n; k++) if (recipe_is(place->land, items.p[k].asset)) PUSH(m, land, items.p[k]);
        if (land.n && (hit = query_ray(m, &land, from, v3(0.f, 0.f, -1.f), query_across(&items, from)))) jot_set(m, o, "ground", jot_copy(m, jot_at(jot_get(hit, "point"), 2)));
        return o;
    }
    V3 p;
    if (duty_place(jot_get(q, "at"), &p)) {
        if (!scene(a, rel, &made, &items)) return NULL;
        bool said = real32(jot_get(q, "max"), &max);
        return query_nearest(m, &items, made.r.recipe, "at", p, said ? &max : NULL);
    }
    if (there(q, "layout")) {
        CheckConfig cfg;
        float gap;
        if (!duty_config(a, &cfg) || !scene(a, rel, &made, &items)) return NULL;
        if (!real32(jot_get(q, "gap"), &gap)) gap = cfg.has_gap ? cfg.gap : 0.002f;
        Tree *found = query_layout(m, &items, cfg.has_room ? cfg.room : NULL, gap, embeds, &cfg), *o = jot_object(m);
        jot_set(m, o, "placed", jot_whole(m, made.r.recipe->placed.n || made.r.recipe->falls.n || made.r.recipe->place ? (int64_t)items.n : 0));
        jot_set(m, o, "ok", jot_bool(m, !found->n));
        jot_set(m, o, "findings", found);
        return o;
    }
    if (there(q, "walk")) return duty_figure_file(rel) ? WRONG(a, "walk is asked of a recipe") : duty_walk(a, rel, q);
    if (there(q, "physics")) return duty_figure_file(rel) ? WRONG(a, "physics is asked of a recipe") : physics(a, rel, q);
    if (there(q, "texels")) return duty_figure_file(rel) ? WRONG(a, "texels are of a recipe's asset") : texels(a, rel, q);
    if ((n = duty_said(a, q, "comb"))) return duty_figure_file(rel) ? WRONG(a, "comb is asked of a recipe") : combed(a, rel, n);
    if (there(q, "kit")) return duty_figure_file(rel) ? WRONG(a, "kit is asked of a recipe") : duty_pieces(a, rel, q);
    // The right question, asked in another shape.
    if (there(q, "clearance")) return WRONG(a, "clearance is of two assets: {\"clearance\": [\"SM_A\", \"SM_B\"]}, and near= how near counts, in metres");
    if (there(q, "section")) return WRONG(a, "section is an asset and a height: {\"section\": [\"SM_A\", 0.2]}, in metres");
    if (there(q, "at")) return WRONG(a, "at is a place: {\"at\": [x, y, z]}, in metres");
    static const char *const PARTS[] = {"fit", "sweep", "parts", "sizes", "sym", "see"};
    for (size_t k = 0; k < sizeof PARTS / sizeof *PARTS; k++) if (there(q, PARTS[k])) return duty_measure(a, rel, q);
    static const char *const ALL[] = {"bbox", "open", "clearance", "section", "ray", "at", "height", "layout", "physics", "texels", "comb", "walk", "kit", "turn", "fit", "sweep", "parts", "sizes", "sym", "see"};
    static const char *const SAME[][2] = {{"bounds", "bbox"}, {"box", "bbox"}, {"size", "bbox"}, {"dimensions", "bbox"}, {"distance", "clearance"}, {"gap", "clearance"}, {"between", "clearance"}, {"slice", "section"}, {"cut", "section"}, {"cast", "ray"}, {"point", "at"}, {"nearest", "at"}, {"ground", "height"}, {"overlaps", "layout"}, {"symmetry", "sym"}, {"part", "parts"}};
    if (q->kind == JSON_OBJECT && q->n) {
        const Text odd = q->p[0].key;
        const char *near = NULL;
        for (size_t k = 0; k < sizeof SAME / sizeof *SAME; k++) if (jot_alike(odd, jot_t(SAME[k][0]))) near = SAME[k][1];
        if (!near) near = service_nearest(m, odd, ALL, sizeof ALL / sizeof *ALL);
        if (near) return WRONG(a, "there is no query `%s`; did you mean `%s`?", jot_word_of(m, odd), near);
    }
    return WRONG(a, "q is one of bbox, clearance, section, ray, at, height, layout, physics, texels, comb, walk, kit, turn (of a .glb), and of parts: fit, sweep, parts, sizes, sym, see");
}

Tree *duty_do_where(Duty *a) {
    const char *rel = duty_said(a, a->req, "recipe");
    V3 p;
    Made made;
    QueryItems items;
    float max;
    if (!rel) return WRONG(a, "where needs recipe");
    if (!duty_place(jot_get(a->req, "point"), &p)) return WRONG(a, "where needs point [x,y,z]");
    if (!scene(a, rel, &made, &items)) return NULL;
    bool said = real32(jot_get(a->req, "max"), &max);
    return query_nearest(a->m, &items, made.r.recipe, "where", p, said ? &max : NULL);
}
