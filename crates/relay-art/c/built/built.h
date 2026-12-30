// A finished asset with its file and all that is said of it: `Built`, `Outcome` and `Engine::make` of src/engine.rs, `looks` of src/check.rs.
// c/make gives files; whoever checks a model, asks how large it is or lists it wants the model too, which is what this keeps.
//
//   BuiltRecipe r; if (!built_read(tool, &m, file, text, n, &r, &wrong)) ..;
//   BuiltOnes all; if (!built_make(tool, &m, &r, root, only, many, &how, &all, &wrong)) ..;
#pragma once
#include "make/in.h"
#include "tree/tree.h"

/// What a model's shape says of it that a picture would show. `face`: SIZE_MAX where it is about none.
typedef struct { const char *check, *message, *fix; size_t face; } BuiltLook;
LIST(BuiltLook, BuiltLooks);
BuiltLooks built_looks(Mem *m, const Mesh *of);
/// A part of a mesh, its triangles and the box round them; and how far two are apart, as far as their points tell it, no more being found out than
/// that it is less than `enough` (src/rig/pieces.rs, `Parts`).
typedef struct { Tri3s tris; V3 lo, hi; bool treed; Bvh tree; } BuiltPart;
LIST(BuiltPart, BuiltParts);
BuiltParts built_parts(Mem *m, const Mesh *of, const Ids *part, size_t n);
float built_gap(Mem *m, BuiltParts *of, size_t a, size_t b, float enough);

typedef struct Built Built;
typedef struct { const Built *is; V3 at; } BuiltPiece;
LIST(BuiltPiece, BuiltPieces);
typedef struct { size_t tris; Bytes glb; } BuiltFar;
LIST(BuiltFar, BuiltFars);
struct Built {
    const char *name;
    uint8_t key[32];
    Mesh mesh;
    Words mats;
    Meshes collision;
    bool painted;               // `maps` is there
    Maps maps;
    Words worn;                 // the materials that have pictures
    Words notes;                // what could not be made of its collision
    Words spent;                // where done(tris=) left its triangles (make/asset.c)
    Words came;                 // what was wrong with the files it is made of (make/own.c)
    Bytes glb;
    BuiltFars far;              // sparser versions, the nearest first
    BuiltPieces pieces;         // what it breaks in, each with where it stood
    ClothTolds cloth;           // how each in it fell; none of a piece
    RStuffs stuffs;             // what its materials are beyond their pictures
    bool told;                  // the two below are known: they go into its bytes with it
    Report report;
    BuiltLooks looks;
};
/// One of what a build made: an asset, or a piece of one after it. `parts`: how many it is put together of.
typedef struct { const char *name; const Built *built; const RAssetRecipe *recipe; bool cached; size_t made, kept; double ms; bool is_piece; V3 at; } BuiltOne;
LIST(BuiltOne, BuiltOnes);

/// A recipe that was run, and the files it reads.
typedef struct { CallStore said; const RRecipe *recipe; const char *file; Text text; } BuiltRecipe;
/// What is wrong, with the line it is about, 0 for none.
bool built_read(MakeTool *t, Mem *m, const char *file, const char *text, size_t n, BuiltRecipe *out, MakeWrong *wrong);
/// What whoever asks for assets has a hand in meanwhile.
typedef struct {
    void *of;
    bool (*go_on)(void *of);    // false: nobody waits for it any more. NULL: always
    // Finished assets as bytes (said.c), kept by whoever asks from one recipe to the next; and word of which is being made. Each may be NULL, and
    // is called from many threads.
    bool (*had)(void *of, Mem *m, const uint8_t key[32], Bytes *out);
    void (*keep)(void *of, const uint8_t key[32], const Bytes *b);
    uint64_t (*begins)(void *of, const char *asset);
    void (*ends)(void *of, uint64_t);
    // NULL, or the surface under each pixel of the one asset's pictures is wanted and not the asset: it is made as far as that, and `built_make` says no.
    SheetTexels *texels;
    bool said_only;             // for who tells of them and writes nothing: their files are not held on to (`glb`, those of `far`), which are as large as they
} BuiltHow;
/// The assets named, or their pieces; all where `many` is 0. Those of a recipe that was made before are taken as they were left (`BuiltHow` or no).
bool built_make(MakeTool *t, Mem *m, const BuiltRecipe *r, const char *root, const char *const *only, size_t many, const BuiltHow *how, BuiltOnes *out, MakeWrong *wrong);
/// An asset's form alone, for a look at it (make/in.h, make_draft): of the recipe `r`, that asset of it.
bool built_draft(MakeTool *t, Mem *m, const BuiltRecipe *r, const char *root, const RAssetRecipe *a, uint32_t look, const SolidClose *close, Mesh *out, Words *mats, MakeWrong *wrong);
/// For who holds one without knowing how it is laid out.
const BuiltFar *built_far(const Built *b, size_t *n);
size_t built_size(void);                                       // of a BuiltRecipe
bool built_is_piece(const char *name, const char *of);          // `SM_Jug_S03` of `SM_Jug`
/// What stays the same only when an asset is made of the same: src/engine.rs `asset`.
void built_key(Mem *m, const RAssetRecipe *a, const MakeReads *read, uint8_t out[32]);

// ---- made.c
/// One asset made here and now. NULL, and why.
const Built *built_asset(MakeTool *t, Mem *m, const RAssetRecipe *a, MakeNeeds *needs, RSpan *at, Why *why);
/// What is worked out of the rest once it is there: its report and its looks.
void built_whole(Mem *m, Built *b, unsigned threads);

// ---- said.c: one as bytes and back, for the shelf and for a process of its own. What its materials are is not in it: `stuffs` is told anew.
void built_write(Mem *m, Bytes *to, const Built *b);
/// The pictures of a tile alone.
void built_maps_write(Mem *m, Bytes *to, const Maps *x);
bool built_maps_back(Mem *m, const uint8_t *p, size_t n, Maps *out);
const struct Maps *built_maps_new(Mem *m, const uint8_t *p, size_t n);          // for fig/kept.c, which has no words for one: NULL when it is none
bool built_maps_pic(const struct Maps *x, int fig_kind, Bytes *out);            // one of its pictures by fig/maps.h's numbers
/// False: it is not whole, or not of a mesh that can be.
bool built_back(Mem *m, const uint8_t *p, size_t n, const RStuffs *stuffs, unsigned threads, Built *out);
void built_plain(Built *b);
void built_ready(Mem *m, Built *b, const RStuffs *stuffs, unsigned threads);     // what is not in the bytes: what its materials are, how its mesh is
