// src/cache.rs, the keys: what a part, a texture and an asset are made from, as 32 bytes that change with any of it.
#include "recipe/recipe.h"
#include "other/blake3/blake3.h"

static const char VERSION[] = "relay-art 311";             // ENGINE_VERSION

static void one_file(Mem *m, RTexts *out, Text path) { for (size_t i = 0; i < out->n; i++) if (recipe_alike(out->p[i], path)) return; PUSH(m, *out, path); }
static void every(Mem *m, const RShapes *s, RTexts *out) { for (size_t i = 0; i < s->n; i++) recipe_files(m, &s->p[i], out); }
static void of_model(Mem *m, const ROp *o, RTexts *out) {
    switch (o->is) {
        case OP_COPIES: every(m, &o->copies.of, out); break;
        case OP_SCATTER: every(m, &o->scatter.of, out); recipe_files(m, &o->scatter.on, out); break;
        case OP_COMB: recipe_files(m, &o->comb.on, out); every(m, &o->comb.cut, out); every(m, &o->comb.within, out); if (o->comb.skin.is) PUSH(m, *out, o->comb.skin.v); break;
        case OP_STUDS: recipe_files(m, &o->studs.of, out); recipe_files(m, &o->studs.on, out); break;
        case OP_LATTICE: recipe_files(m, &o->lattice.of, out); break;
        case OP_FOLLOW: recipe_files(m, &o->follow.of, out); break;
        case OP_FASTEN: recipe_files(m, &o->fasten.a, out); recipe_files(m, &o->fasten.b, out); break;
        case OP_TIED: recipe_files(m, &o->tied.on, out); break;
        case OP_WRAP: recipe_files(m, &o->wrap.of, out); recipe_files(m, &o->wrap.on, out); break;
        case OP_PANEL: recipe_files(m, &o->panel.of, out); break;
        case OP_GROOVES: recipe_files(m, &o->grooves.of, out); break;
        case OP_GREEBLE: recipe_files(m, &o->greeble.on, out); break;
        case OP_FUSE: every(m, &o->fuse.of, out); break;
        case OP_HALVES: recipe_files(m, &o->halves.of, out); break;
        case OP_REMESH: recipe_files(m, &o->remesh.of, out); break;
        case OP_FLAT: recipe_files(m, &o->flat, out); break;
        case OP_MEND: recipe_files(m, &o->mend.of, out); break;
        case OP_FIT: recipe_files(m, &o->fit.of, out); break;
        case OP_CLAY: for (size_t i = 0; i < o->clay.steps.n; i++) every(m, &o->clay.steps.p[i].of, out); break;
        case OP_EDIT: recipe_files(m, &o->edit.of, out); for (size_t i = 0; i < o->edit.steps.n; i++) every(m, &o->edit.steps.p[i].with, out); break;
        case OP_TRIM: recipe_files(m, &o->trim.of, out); break;
        case OP_ADOPT: one_file(m, out, o->adopt.path); break;
        case OP_GROWN: if (o->grown.what.is == GROWN_KIND_GROUND) for (size_t i = 0; i < o->grown.what.ground->pressed.n; i++) every(m, &o->grown.what.ground->pressed.p[i].of, out); break;
        case OP_TAKEN: for (size_t i = 0; i < o->taken.files.n; i++) one_file(m, out, o->taken.files.p[i]); break;
        case OP_PIECES: recipe_files(m, &o->pieces.of, out); break;
        case OP_HAT: if (o->hat->with.is) recipe_files(m, &o->hat->with.v.a, out); break;
        default: break;                                    // the rest are made of numbers alone
    }
}
static size_t asked_at(Text name) {
    static const char IS[] = " settled {";
    const size_t n = sizeof IS - 1;
    if (name.n > n && name.p[name.n - 1] == '}') for (size_t i = 0; i + n < name.n; i++) if (!memcmp(name.p + i, IS, n)) return i;
    return name.n;
}
Text recipe_file_path(Text name) { return (Text){name.p, asked_at(name)}; }
Text recipe_file_asked(Text name) { const size_t i = asked_at(name); return i < name.n ? (Text){name.p + i + 9, name.n - i - 9} : (Text){0}; }
void recipe_files(Mem *m, const RShape *s, RTexts *out) {
    if (s->is != SHAPE_SOLID) return;
    const RSolid *o = s->solid;
    switch (o->is) {
        case SOLID_FILE: one_file(m, out, o->file.path); break;
        case SOLID_MIX: recipe_files(m, &o->mix.of, out); every(m, &o->mix.with, out); break;
        case SOLID_MOVED: recipe_files(m, &o->moved.of, out); break;
        case SOLID_BEVEL: recipe_files(m, &o->bevel.of, out); break;
        case SOLID_THICKEN: recipe_files(m, &o->thicken.of, out); break;
        case SOLID_SMOOTH: recipe_files(m, &o->smooth.of, out); break;
        case SOLID_FEWER: recipe_files(m, &o->fewer.of, out); break;
        case SOLID_DENSE: recipe_files(m, &o->dense.of, out); break;
        case SOLID_WARP: recipe_files(m, &o->warp.of, out); break;
        case SOLID_BURST: recipe_files(m, &o->burst.of, out); break;
        case SOLID_STRUCK: recipe_files(m, &o->struck.of, out); break;
        case SOLID_ROUGH: recipe_files(m, &o->rough.of, out); break;
        case SOLID_SCULPT: recipe_files(m, &o->sculpt->of, out); break;
        case SOLID_CLOTH: {
            const RClothFall *f = &o->cloth->fall;
            every(m, &f->on, out);
            if (f->cut.is == CUT_WEAR) recipe_files(m, &f->cut.wear->on, out);
            if (f->cut.is == CUT_SEWN && f->cut.sewn->edge) recipe_files(m, f->cut.sewn->edge, out);
            break;
        }
        case SOLID_SPILL: every(m, &o->spill.on, out); break;
        case SOLID_BODY:
            if (o->body->base) one_file(m, out, o->body->base->path);
            if (o->body->weights.is) one_file(m, out, o->body->weights.v);
            for (size_t i = 0; i < o->body->parts.n; i++) recipe_files(m, &o->body->parts.p[i].part.shape, out);
            for (size_t i = 0; i < o->body->opens.n; i++) if (o->body->opens.p[i].put) recipe_files(m, o->body->opens.p[i].put, out);
            break;
        case SOLID_MODEL: of_model(m, o->model, out); break;
        default: break;                                    // an openwork holds none
    }
}

static void put(blake3_hasher *h, const void *p, size_t n) { if (n) blake3_hasher_update(h, p, n); }
static void put_u32(blake3_hasher *h, uint32_t x) { const uint8_t b[4] = {(uint8_t)x, (uint8_t)(x >> 8), (uint8_t)(x >> 16), (uint8_t)(x >> 24)}; put(h, b, 4); }
static void put_json(Mem *m, blake3_hasher *h, const Way *w, const void *of) { JsonOut o = json_out(m, false); recipe_json(&o, w, of); put(h, o.to.p, o.to.n); }
static RecipeKey ended(const blake3_hasher *h) { RecipeKey k; blake3_hasher_finalize(h, k.c, sizeof k.c); return k; }

RecipeKey recipe_part_key(Mem *m, Text asset, uint32_t index, uint32_t slot, uint32_t slots, const RPart *part, const RecipeFile *files, size_t n) {
    static const RecipeKey NONE;
    blake3_hasher h; RTexts read = {0}; JsonOut o = json_out(m, false);
    blake3_hasher_init(&h);
    put(&h, VERSION, sizeof VERSION);                      // and its zero
    put(&h, asset.p, asset.n); put(&h, "", 1);
    put_u32(&h, index); put_u32(&h, slot);
    if (slots != slot) put_u32(&h, slots);
    recipe_files(m, &part->shape, &read);
    for (size_t i = 0; i < read.n; i++) { const RecipeKey *k = &NONE; for (size_t f = 0; f < n; f++) if (recipe_alike(files[f].path, read.p[i])) k = &files[f].key; put(&h, k->c, sizeof k->c); }
    recipe_json_unplaced(&o, recipe_way_RPart(), part);
    put(&h, o.to.p, o.to.n);
    return ended(&h);
}
Text recipe_texture_text(Mem *m, const RTexture *t) { JsonOut o = json_out(m, false); recipe_json_unplaced(&o, recipe_way_RTexture(), t); return (Text){(const char *)o.to.p, o.to.n}; }
bool recipe_texture_reads(Mem *m, const RTexture *t) {
    const Text said = recipe_texture_text(m, t);
    return memmem(said.p, said.n, "\"adopt\"", 7) || memmem(said.p, said.n, "\"ownpaint\"", 10);
}
RecipeKey recipe_asset_key(Mem *m, const RAssetRecipe *a, const RecipeKey *parts, size_t n) {
    blake3_hasher h;
    blake3_hasher_init(&h);
    put(&h, VERSION, sizeof VERSION - 1);
    put(&h, a->name.p, a->name.n); put(&h, "", 1);
    for (size_t i = 0; i < n; i++) put(&h, parts[i].c, sizeof parts[i].c);
    put_json(m, &h, recipe_way_RDoneMay(), &a->done);
    put_json(m, &h, recipe_way_RHullBoxs(), &a->hulls);
    if (a->texture) { Text t = recipe_texture_text(m, a->texture); put(&h, "texture", 7); put(&h, t.p, t.n); }
    if (a->stand) { put(&h, "stand 1", 7); put_json(m, &h, recipe_way_RStandMay(), &a->stand); }
    if (a->stuffs.n) { put(&h, "stuffs", 6); put_json(m, &h, recipe_way_RStuffs(), &a->stuffs); }
    if (a->stage) { put(&h, "stage", 5); put_json(m, &h, recipe_way_RStageMay(), &a->stage); }
    if (a->look) { put(&h, "look", 4); put_json(m, &h, recipe_way_RGuiseMay(), &a->look); }
    return ended(&h);
}
