// One asset made, and kept as the model it is and not only as its files (built.h): `Engine::asset` of src/engine.rs.
//
// c/make/asset.c makes it, the very same text: it is read into this file with another name for its doors, `make_glb`, which is handed each
// finished model on its way to a file, `solid_shatter`, which knows where the pieces stood, and `make_asset`, whose place built_asset takes. So
// there is one way an asset is made, and what is checked and measured is what is written.
#include "built/built.h"

/// What is caught of one asset. `out` and `own` come first in what the makers are handed, so that they are found again by it.
typedef struct { Mem out; Built *b; Mem *m; unsigned threads; pthread_mutex_t lock; const RAssetRecipe *a; } Caught;
typedef struct { Mem own; V3s *middles; Mem *m; } Inner;
static Bytes caught_glb(Mem *m, const char *name, const Mesh *mesh, Words mats, const Meshes *collision, const Maps *maps, const RStuffs *worn, const RSockets *sockets, Why *why);
static Why caught_shatter(Mem *mem, const Mesh *const *parts, size_t many, size_t n, uint64_t seed, D3 along, const D3 *hit, uint32_t slot, unsigned threads, Meshes *out, V3s *middles);
#define make_glb caught_glb
#define solid_shatter caught_shatter
#define make_asset asset_in_files
#define make_built asset_as_built
#define make_high asset_high
// Of this file alone, and never called.
static Why asset_high(MakeTool *t, Mem *m, MakeNeeds *needs, const char *name, const RTexture *tex, const Words *mats, double sharp, Mesh *out, Words *names, RSpan *at) __attribute__((unused));
static Why asset_as_built(MakeTool *t, Mem *m, const RAssetRecipe *a, MakeNeeds *needs, MakeBuilt *out, RSpan *at) __attribute__((unused));
static Why asset_in_files(MakeTool *t, Mem *m, const RAssetRecipe *a, MakeNeeds *needs, MakeFiles *out, RSpan *at) __attribute__((unused));
static Why asset_as_built(MakeTool *t, Mem *m, const RAssetRecipe *a, MakeNeeds *needs, MakeBuilt *out, RSpan *at) __attribute__((unused));
static Why asset_high(MakeTool *t, Mem *m, MakeNeeds *needs, const char *name, const RTexture *tex, const Words *mats, double sharp, Mesh *out, Words *names, RSpan *at) __attribute__((unused));
#include "make/asset.c"
#undef make_glb
#undef solid_shatter
#undef make_asset
#undef make_built
#undef make_high

static const char *word(Mem *m, const char *w) { return w ? jot_word_of(m, jot_t(w)) : NULL; }
static Words words_kept(Mem *m, const Words *of) { Words o = {0}; for (size_t i = 0; i < of->n; i++) PUSH(m, o, word(m, of->p[i])); return o; }
/// What a sparser version lost of the thing: a kind of its parts, or half of one. A note begins with ! when nobody would take it for the same thing.
static void far_lost(Caught *c, const Mesh *far) {
    Mem own;
    mem_open(&own);
    const SolidGones g = solid_gone(&own, &c->b->mesh, far, make_kinds(&own, c->a, &c->b->mesh), c->threads);
    for (size_t i = 0; i < g.n; i++) {
        const SolidGone *x = &g.p[i];
        if (x->share < .5 || x->kind >= c->a->parts.n) continue;
        const RPart *p = &c->a->parts.p[x->kind];
        PUSH(c->m, c->b->notes, jot_fmt(c->m, "%sLOD%zu, %zu triangles, has lost %.0f%% of %.*s (line %u), such as at (%.3g, %.3g, %.3g)", x->share > .75 && x->of_all > .05 ? "!" : "", c->b->far.n, faces_of(far), x->share * 100.,
            (int)p->mat.n, p->mat.p, p->span.line, (double)x->at.c[0], (double)x->at.c[1], (double)x->at.c[2]));
    }
    mem_close(&own);
}
static Bytes caught_glb(Mem *m, const char *name, const Mesh *mesh, Words mats, const Meshes *collision, const Maps *maps, const RStuffs *worn, const RSockets *sockets, Why *why) {
    Caught *c = (Caught *)(void *)m;
    Bytes b = make_glb(c->m, name, mesh, mats, collision, maps, worn, sockets, why);
    if (*why) return b;
    if (!collision) { pthread_mutex_lock(&c->lock); PUSH(c->m, c->b->far, (BuiltFar){faces_of(mesh), b}); far_lost(c, mesh); pthread_mutex_unlock(&c->lock); return b; }
    // Each is handed the collision of a `Finished`, where a word on it stands beside.
    const Finished *f = (const Finished *)(const void *)((const char *)collision - offsetof(Finished, collision));
    bool whole_one = !strcmp(name, c->b->name);
    Built *to = whole_one ? c->b : NEW(c->m, Built, {0});
    to->name = word(c->m, name);
    // The asset's own lies in what `built_asset` keeps the reached of: it stays where it is. A piece's goes with its step.
    to->mesh = whole_one ? *mesh : mesh_copy(c->m, mesh);
    // The layers' names may be of what is gone when the asset is made.
    for (size_t i = 0; i < to->mesh.layers.n; i++) to->mesh.layers.p[i].name = word(c->m, to->mesh.layers.p[i].name);
    to->mats = words_kept(c->m, &mats);
    for (size_t i = 0; i < collision->n; i++) { Mesh one = mesh_copy(c->m, &collision->p[i]); PUSH(c->m, to->collision, one); }
    if (f->note) PUSH(c->m, to->notes, word(c->m, f->note));
    if (maps) { to->painted = true; to->maps = *maps; }
    to->glb = b;
    if (whole_one) return b;
    pthread_mutex_lock(&c->lock);
    const char *end = strrchr(name, 'S');
    size_t i = end ? (size_t)strtoul(end + 1, NULL, 10) : 0;
    while (c->b->pieces.n <= i) PUSH(c->m, c->b->pieces, (BuiltPiece){NULL, {{0.f, 0.f, 0.f}}});
    c->b->pieces.p[i].is = to;
    pthread_mutex_unlock(&c->lock);
    return b;
}
static Why caught_shatter(Mem *mem, const Mesh *const *parts, size_t many, size_t n, uint64_t seed, D3 along, const D3 *hit, uint32_t slot, unsigned threads, Meshes *out, V3s *middles) {
    Inner *in = (Inner *)(void *)mem;
    Why why = solid_shatter(mem, parts, many, n, seed, along, hit, slot, threads, out, middles);
    if (!why) for (size_t i = 0; i < middles->n; i++) PUSH(in->m, *in->middles, middles->p[i]);
    return why;
}

void built_key(Mem *m, const RAssetRecipe *a, const MakeReads *read, uint8_t out[32]) {
    LIST(RecipeKey, Keys);
    LIST(RecipeFile, Files);
    Keys parts = {0};
    Files files = {0};
    Words mats = {0};
    for (size_t i = 0; i < read->n; i++) { RecipeFile f = {read->p[i].path, read->p[i].key}; PUSH(m, files, f); }
    for (size_t i = 0; i < a->parts.n; i++) { slot_for(m, &mats, a->parts.p[i].mat); if (a->parts.p[i].inside.is) slot_for(m, &mats, a->parts.p[i].inside.v); }
    for (uint32_t i = 0; i < a->parts.n; i++) {
        const RPart *p = &a->parts.p[i];
        PUSH(m, parts, recipe_part_key(m, a->name, i, slot_of(&mats, p->mat), slot_of(&mats, p->inside.is ? p->inside.v : p->mat), p, files.p, files.n));
    }
    RecipeKey key = recipe_asset_key(m, a, parts.p, parts.n);
    memcpy(out, key.c, 32);
    // A paint out of a file says its path alone, and so does what a stand-in stands for.
    const bool own = a->texture && recipe_texture_reads(m, a->texture);
    if (!a->stand && !own && (!a->texture || !a->texture->high.n)) return;
    Bytes all = {0};
    bytes_put(m, &all, key.c, sizeof key.c);
    for (size_t i = 0; (own || a->stand) && i < read->n; i++) bytes_put(m, &all, read->p[i].key.c, sizeof read->p[i].key.c);
    for (uint32_t i = 0; a->texture && i < a->texture->high.n; i++) { RecipeKey k = recipe_part_key(m, a->name, i, 0, 0, &a->texture->high.p[i], files.p, files.n); bytes_put(m, &all, k.c, sizeof k.c); }
    ShelfKey k = shelf_key(all.p, all.n);
    memcpy(out, k.b, 32);
}

void built_whole(Mem *m, Built *b, unsigned threads) {
    if (!b->told) {
        Mem own;
        mem_open(&own);
        const Mesh bare = mesh_bare(&own, &b->mesh, NULL);
        Mesh w = mesh_weld(&own, &bare, 1e-6f, threads);
        b->report = mesh_report(&w, threads);
        mem_close(&own);
        b->looks = built_looks(m, &b->mesh);
        b->told = true;
    }
    b->worn = (Words){0};
    if (b->painted) for (size_t i = 0; i < 1 + b->maps.others.n; i++) PUSH(m, b->worn, i ? b->maps.others.p[i - 1].material : b->maps.material);
}

const Built *built_asset(MakeTool *t, Mem *m, const RAssetRecipe *a, MakeNeeds *needs, RSpan *at, Why *why) {
    Built *b = NEW(m, Built, {0});
    V3s middles = {0};
    // What is caught lives in `caught`, with much that only led to it.
    Mem caught;
    mem_open(&caught);
    Caught c = {.b = b, .m = &caught, .threads = needs->by.threads, .a = a};
    Inner in = {.middles = &middles, .m = &caught};
    mem_open(&c.out);
    mem_open(&in.own);
    if (pthread_mutex_init(&c.lock, NULL)) give_up("no lock to be had");
    Making w = {.t = t, .m = &in.own, .a = a, .reads = &needs->files, .by = &needs->by, .needs = needs, .threads = needs->by.threads, .spent = &b->spent};
    b->name = make_word(m, a->name);
    w.name = b->name;
    w.dress = make_word(&in.own, make_dressed_as(a));
    for (size_t i = 0; i < a->parts.n; i++) {
        slot_for(&in.own, &w.mats, a->parts.p[i].mat);
        if (a->parts.p[i].inside.is) slot_for(&in.own, &w.mats, a->parts.p[i].inside.v);
        PUSH(&in.own, w.shapes, make_shape(&in.own, &a->parts.p[i].shape, &needs->kit));
    }
    MakeFiles files = {0};
    Fault f = made(&w, &c.out, &files);
    if (f.why) { *why = make_say(m, "%s", f.why); *at = f.at; b = NULL; }
    if (b) {
        b->stuffs = stuff_worn(m, make_dressed_as(a), a->texture, &a->stuffs);
        make_cloths_said(needs, &caught, a, &b->cloth);
        make_own_said(needs, &caught, a, &b->came);
        for (size_t i = 0; i < b->pieces.n; i++) if (i < middles.n) b->pieces.p[i].at = middles.p[i];
        // The pictures are of `c.out`, and a name may be of `own`. Only what is reached from the asset stays, as it lies: written out and read back it was
        // there three times for a moment, and a scene's largest asset is what makes its peak.
        mem_over(&caught, &in.own);
        mem_over(&caught, &c.out);
        built_plain(b);
        MEM_SIFT(&caught, MEM_ROOT(*b));
        const RStuffs stuffs = b->stuffs;
        built_ready(&caught, b, &stuffs, t->threads);
        MEM_KEEP(m, &caught, MEM_ROOT(*b));
        mem_open(&caught);
    }
    pthread_mutex_destroy(&c.lock);
    mem_close(&in.own);
    mem_close(&c.out);
    mem_close(&caught);
    if (!b) return NULL;
    built_key(m, a, &needs->files, b->key);
    for (size_t i = 0; i < b->pieces.n; i++) {
        Built *p = (Built *)(uintptr_t)b->pieces.p[i].is;
        ShelfKey k = {{0}};
        memcpy(k.b, b->key, 32);
        k = shelf_key_with(&k, p->name, strlen(p->name));
        memcpy(p->key, k.b, 32);
    }
    return b;
}
