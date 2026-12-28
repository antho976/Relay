// Of a level what an engine gets: the C of what `export` of src/service.rs writes of a place, and of `glows` of src/gltf.rs.
#include "level/level.h"
#include "ask/look.h"
#include "world/course.h"

PlaceGlows level_glows(Mem *m, const Bytes *glb) {
    PlaceGlows out = {0}; Json doc; JsonWrong w; uint32_t n = 0;
    if (glb->n < 20) return out;
    for (size_t k = 4; k-- > 0;) n = n << 8 | glb->p[12 + k];
    if (n > glb->n - 20 || !json_read(m, glb->p + 20, n, &doc, &w)) return out;
    const Json *all = json_get(&doc, "materials");
    for (size_t i = 0; all->kind == JSON_LIST && i < all->n; i++) {
        const Json *a = &all->list[i], *ext = json_get(a, "extensions");
        double power = 1.; PlaceGlow g;
        if (!json_f64(json_get(json_get(ext, "KHR_materials_emissive_strength"), "emissiveStrength"), &power)) power = 1.;
        for (uint64_t k = 0; k < 3; k++) { double x = 0.; if (!json_f64(json_at(json_get(a, "emissiveFactor"), k), &x)) x = 0.; g.light.c[k] = (float)(x * power); }
        g.glass = json_get(ext, "KHR_materials_transmission")->kind == JSON_OBJECT || json_is(json_get(a, "alphaMode"), "BLEND");
        PUSH(m, out, g);
    }
    return out;
}
float level_low(const Mesh *land) {
    float low = 3.40282347e+38f;
    for (size_t i = 0; i < land->at.n; i++) low = leastf(low, land->at.p[i].c[2]);
    return low;
}
static void three(JsonOut *o, const char *key, D3 v) { json_key(o, key); json_open(o, '['); for (int k = 0; k < 3; k++) json_real(o, v.c[k]); json_close(o, ']'); }
void level_placed(JsonOut *o, const RPlaceds *placed) {
    json_open(o, '[');
    for (size_t i = 0; i < placed->n; i++) {
        const RPlaced *p = &placed->p[i];
        json_open(o, '{');
        json_key(o, "asset"); json_say_n(o, p->mesh.p, p->mesh.n);
        three(o, "at", p->at);
        three(o, "rot", p->rot);
        json_key(o, "kind"); json_say_n(o, p->kind.p, p->kind.n);
        json_key(o, "props"); json_put(o, &p->props);
        json_key(o, "unreal"); stead_there(o, p->at, p->rot);
        json_close(o, '}');
    }
    json_close(o, ']');
}
static bool plain(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
const char *level_scene_name(Mem *m, const char *path) {
    // `Path::file_stem`, whose names are no longer than what is after the last slash but those at the end.
    size_t to = strlen(path), from; Bytes b = {0};
    while (to && path[to - 1] == '/') to--;
    for (from = to; from && path[from - 1] != '/'; from--) { }
    if (to - from == 2 && path[from] == '.' && path[from + 1] == '.') from = to;
    for (size_t i = to; i > from + 1; i--) if (path[i - 1] == '.') { to = i - 1; break; }
    for (size_t i = from; i < to; i++) {
        char c = path[i];
        if (!plain(c)) continue;
        if ((i == from || !plain(path[i - 1])) && c >= 'a' && c <= 'z') c = (char)(c - 32);
        PUSH(m, b, (uint8_t)c);
    }
    PUSH(m, b, 0);
    return (const char *)b.p;
}
void level_scene(Mem *m, const char *recipe, const RRecipe *r, const LevelAll *l, float low, const PlaceShines *shines, const Json *had, unsigned threads, LevelFiles *files, JsonOut *to) {
    SkyAsk sky; PlaceFiles made = {0}; PlaceLaid all = l->of;
    all.placed = (PlacePlaceds){0};                         // a list of its own: the rest is shared, and only read
    const bool is = level_sky(m, r->place, &sky);
    // Its lamps shine from where each thing came to lie, what fell too.
    for (size_t i = 0; i < l->placed.n; i++) { const RPlaced *p = &l->placed.p[i]; PUSH(m, all.placed, (PlacePlaced){.mesh = p->mesh, .at = p->at, .rot = p->rot, .kind = p->kind, .props = p->props, .span = p->span}); }
    stead_written(m, recipe_words(level_scene_name(m, recipe)), r->place, &all, is ? &sky : NULL, NULL, low, shines, had, threads, &made, to);
    for (size_t i = 0; i < made.n; i++) { Bytes name = {0}; bytes_put(m, &name, made.p[i].name.p, made.p[i].name.n); bytes_put(m, &name, "", 1); PUSH(m, *files, (LevelFile){(const char *)name.p, made.p[i].data}); }
}

// ---- lands
const char *level_land(Mem *m, const RTextLand *l, const WorldNeeds *world, LevelFiles *out, JsonOut *to) {
    LandFiles files = {0};
    Why why = land_written(m, l->a, &l->b, world, &files, to);
    if (why) return ask_say(m, "%.*s: %s", (int)l->a.n, l->a.p, why);
    for (size_t i = 0; i < files.n; i++) PUSH(m, *out, (LevelFile){ask_say(m, "%.*s", (int)files.p[i].name.n, files.p[i].name.p), files.p[i].data});
    return NULL;
}

// ---- effects
static uint32_t slot(Mem *m, RTexts *all, Text t) {
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i], t)) return (uint32_t)i;
    PUSH(m, *all, t);
    return (uint32_t)(all->n - 1);
}
LevelThing level_thing(Mem *m, const RAssetRecipe *a, const LevelBuilt *b) {
    LevelThing t = {.name = a->name, .mesh = &b->mesh};
    const Layer *part = mesh_layer(&b->mesh, "part"), *mat = mesh_layer(&b->mesh, "mat");
    if (part && part->data.kind == OF_U32) {
        Ids own = {0};
        for (size_t i = 0; i < a->parts.n; i++) { PUSH(m, own, slot(m, &t.mats, a->parts.p[i].mat)); if (a->parts.p[i].inside.is) slot(m, &t.mats, a->parts.p[i].inside.v); }
        for (size_t i = 0; i < part->data.u32.n; i++) { const uint32_t p = part->data.u32.p[i]; PUSH(m, t.slot, p < own.n ? own.p[p] : UINT32_MAX); }
        return t;
    }
    t.mats = b->mats;
    if (mat && mat->data.kind == OF_U32) t.slot = mat->data.u32;
    return t;
}
const char *level_effect(Mem *m, const REffectRecipe *e, const LevelThings *on, unsigned threads, LevelFiles *files, JsonOut *to) {
    Star *s = star_open(m, NULL);
    FxAsk a; FxPictures pics = {0};
    LIST(FxThing, FxThings);
    FxThings all = {0};
    if (!fx_read(s, &e->ask, e->name, &a)) return ask_say(m, "%.*s", (int)star_wrong(s)->why.n, star_wrong(s)->why.p);
    JsonOut o = json_out(m, false);
    Json facts; JsonWrong w;
    fx_written(m, &a, NULL, threads, &o, &pics);
    if (!json_read(m, o.to.p, o.to.n, &facts, &w)) give_up("the facts of an effect are no JSON");
    json_open(to, '{');
    for (size_t i = 0; i < facts.n; i++) { json_key_n(to, facts.pairs[i].key, facts.pairs[i].len); json_put(to, &facts.pairs[i].is); }
    for (size_t i = 0; i < on->n; i++) { const LevelThing *t = &on->p[i]; PUSH(m, all, (FxThing){t->name, t->mesh, t->mats.p, t->mats.n, t->slot.p, t->slot.n}); }
    const FxSeats seats = fx_seats(m, &a, all.p, all.n);
    if (seats.n) { json_key(to, "seats"); json_open(to, '['); }
    for (size_t i = 0; i < seats.n; i++) {
        json_open(to, '[');
        for (int k = 0; k < 2; k++) { json_open(to, '['); for (int x = 0; x < 3; x++) json_real(to, round((double)seats.p[i].at[k].c[x] * 1e4) / 1e4); json_close(to, ']'); }
        json_close(to, ']');
    }
    if (seats.n) json_close(to, ']');
    json_close(to, '}');
    for (size_t i = 0; i < pics.n; i++) PUSH(m, *files, (LevelFile){pics.p[i].name, pics.p[i].png});
    return NULL;
}
