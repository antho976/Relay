// An asset that took long to make, kept whole: its files, on the shelf that painted sheets lie on (paint/shelf.h), by a key of all it was made
// from. The keys are src/cache.rs's; what lies there is told whole or not at all, by its own hash.
#include "make/in.h"

static uint32_t slot(Words *mats, Mem *m, Text name) {
    for (size_t i = 0; i < mats->n; i++) if (recipe_is(name, mats->p[i])) return (uint32_t)i;
    PUSH(m, *mats, make_word(m, name));
    return (uint32_t)mats->n - 1;
}
ShelfKey make_key(Mem *m, const RAssetRecipe *a, const MakeReads *read) {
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
    for (uint32_t i = 0; a->texture && i < a->texture->high.n; i++) { RecipeKey k = recipe_part_key(m, a->name, i, 0, 0, &a->texture->high.p[i], files.p, files.n); bytes_put(m, &all, k.c, sizeof k.c); }
    return shelf_key(all.p, all.n);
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
