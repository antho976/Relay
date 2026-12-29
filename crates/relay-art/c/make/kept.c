// An asset that took long to make, kept whole: its files, on the shelf that painted sheets lie on (paint/shelf.h), by a key of all it was made
// from. The keys are src/cache.rs's; what lies there is told whole or not at all, by its own hash.
#include "make/in.h"
#include "paint/walk.h"

static uint32_t slot(Words *mats, Mem *m, Text name) {
    for (size_t i = 0; i < mats->n; i++) if (recipe_is(name, mats->p[i])) return (uint32_t)i;
    PUSH(m, *mats, make_word(m, name));
    return (uint32_t)mats->n - 1;
}
static ShelfKey key_of(Mem *m, const RAssetRecipe *a, const MakeReads *read, bool high) {
    LIST(RecipeKey, Keys);
    LIST(RecipeFile, Files);
    Keys parts = {0};
    Files files = {0};
    Words mats = {0};
    Bytes all = {0};
    for (size_t i = 0; i < read->n; i++) { RecipeFile f = {read->p[i].path, read->p[i].key}; PUSH(m, files, f); }
    for (uint32_t i = 0; i < a->parts.n; i++) {
        const RPart *p = &a->parts.p[i];
        uint32_t s = slot(&mats, m, p->mat), in = p->inside.is ? slot(&mats, m, p->inside.v) : s;
        PUSH(m, parts, recipe_part_key(m, a->name, i, s, in, p, files.p, files.n));
    }
    RecipeKey key = recipe_asset_key(m, a, parts.p, parts.n);
    bytes_put(m, &all, key.c, sizeof key.c);
    for (uint32_t i = 0; high && a->texture && i < a->texture->high.n; i++) { RecipeKey k = recipe_part_key(m, a->name, i, 0, 0, &a->texture->high.p[i], files.p, files.n); bytes_put(m, &all, k.c, sizeof k.c); }
    // What stands for others says nothing of the files those read.
    if (a->stand) for (size_t i = 0; i < read->n; i++) bytes_put(m, &all, read->p[i].key.c, sizeof read->p[i].key.c);
    // A paint out of a file says its path alone.
    if (high && a->texture) {
        const Text said = recipe_texture_text(m, a->texture);
        if (memmem(said.p, said.n, "\"Adopt\"", 7)) for (size_t i = 0; i < read->n; i++) bytes_put(m, &all, read->p[i].key.c, sizeof read->p[i].key.c);
    }
    return shelf_key(all.p, all.n);
}
ShelfKey make_key(Mem *m, const RAssetRecipe *a, const MakeReads *read) { return key_of(m, a, read, true); }
/// Which pictures its shape was laid out for, whatever is painted in them.
static ShelfKey laid_key(Mem *m, const RAssetRecipe *a, const MakeReads *read) {
    RAssetRecipe bare = *a;
    RTexture t = *a->texture;
    t.mats = (typeof(t.mats)){0};
    t.over = (typeof(t.over)){0};
    t.quick.is = t.shown.is = false;
    bare.texture = &t;
    bare.stuffs = (RStuffs){0};
    return key_of(m, &bare, read, false);
}
bool make_as_painted(const RTexture *t, uint32_t px) {
    if (!t) return true;
    bool is = px && t->size <= px && !t->auto_;
    for (size_t i = 0; i < t->sets.n; i++) is &= t->sets.p[i].size <= px && t->sets.p[i].margin <= 4;
    return is;
}
bool make_sized(const Shelf *s, const RAssetRecipe *a, const MakeReads *read) {
    Mem own;
    Bytes b;
    if (!a->texture || !s->dir) return false;
    mem_open(&own);
    const ShelfKey key = laid_key(&own, a, read);
    const bool is = shelf_get(&own, s, "size", &key, &b);
    mem_close(&own);
    return is;
}
void make_sized_put(Shelf *s, const RAssetRecipe *a, const MakeReads *read) {
    Mem own;
    Bytes b = {0};
    if (!s->dir || make_as_painted(a->texture, MAKE_QUICK) || make_sized(s, a, read)) return;
    mem_open(&own);
    const ShelfKey key = laid_key(&own, a, read);
    bytes_put(&own, &b, &a->texture->size, sizeof a->texture->size);
    shelf_put(s, "size", &key, &b);
    mem_close(&own);
}
bool make_had(Mem *m, const Shelf *s, const ShelfKey *key, MakeFiles *out) {
    Bytes b;
    uint64_t many;
    *out = (MakeFiles){0};
    if (!shelf_get(m, s, "asset", key, &b)) return false;
    ShelfRead r = {b.p, b.n};
    bool ok = SHELF_THAT(&r, many);
    for (uint64_t i = 0; ok && i < many; i++) {
        Bytes name, of;
        ok = SHELF_NEXT(m, &r, name) && SHELF_NEXT(m, &r, of) && name.n && !name.p[name.n - 1];
        if (ok) { MakeFile f = {(const char *)name.p, of}; PUSH(m, *out, f); }
    }
    if (!ok) *out = (MakeFiles){0};
    return ok;
}
void make_keep(Mem *m, Shelf *s, const ShelfKey *key, const MakeFiles *files) {
    Bytes b = {0};
    uint64_t many = files->n, all = 0;
    for (size_t i = 0; i < files->n; i++) all += files->p[i].b.n;
    if (all > SHELF_MOST / 2) return;
    SHELF_ONE(m, &b, many);
    for (size_t i = 0; i < files->n; i++) { shelf_list(m, &b, files->p[i].name, strlen(files->p[i].name) + 1, 1); SHELF_LIST(m, &b, files->p[i].b); }
    shelf_put(s, "asset", key, &b);
}

// ---- sculpted parts
bool make_fine_key(Mem *m, const RShape *s, const MakeReads *read, ShelfKey *key) {
    LIST(RecipeFile, Files);
    Files files = {0};
    RPart part = {.shape = *s};
    JsonOut o = json_out(m, false);
    recipe_json_unplaced(&o, recipe_way_RPart(), &part);
    static const char *const OTHERS[] = {"\"Cloth\"", "\"Body\"", "\"Hat\""};
    for (size_t i = 0; i < 3; i++) if (o.to.n && memmem(o.to.p, o.to.n, OTHERS[i], strlen(OTHERS[i]))) return false;
    for (size_t i = 0; i < read->n; i++) { RecipeFile f = {read->p[i].path, read->p[i].key}; PUSH(m, files, f); }
    RecipeKey k = recipe_part_key(m, (Text){"", 0}, 0, 0, 0, &part, files.p, files.n);
    *key = shelf_key(k.c, sizeof k.c);
    return true;
}
bool make_fine_had(Mem *m, const Shelf *s, const ShelfKey *key, Mesh *out) {
    Bytes b;
    if (!shelf_get(m, s, "sculpted", key, &b)) return false;
    Io o = {.m = m, .from = {b.p, b.n}, .ok = true};
    *out = (Mesh){0};
    mesh_io(&o, out);
    return o.ok && !o.from.n;
}
void make_fine_keep(Shelf *s, const ShelfKey *key, const Mesh *of) {
    Mem own;
    Mesh one = *of;
    if (!s->dir || mesh_bytes(of) > SHELF_MOST / 2) return;
    mem_open(&own);
    Bytes b = {0};
    shelf_begin(&own, &b, mesh_bytes(of) + 4096);
    Io o = {.m = &own, .to = &b, .ok = true};
    mesh_io(&o, &one);
    shelf_end(&own, s, "sculpted", key, &b);
    mem_close(&own);
}
