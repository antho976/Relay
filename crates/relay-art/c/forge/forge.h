// Hard things made as they are made: weapons, guns, armour of the head, fittings, boards, lamps and what holds one part to another
// (docs/ART.md, "Hard things"). The C of src/forge.
//
// What a recipe says of one is an RForged of recipe/recipe.h: a thing, and which of its stuffs. `forge_make` gives that part's mesh.
//
// Handed in, `ForgeNeeds`: how letters are written (`forge_written` of forge/write.h does it with c/model, whose header cannot stand
// beside recipe.h).
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"

LIST(D2s, ForgeLoops);
typedef struct { D2s outer; ForgeLoops holes; } ForgeLetter;                // as c/model's Letter
LIST(ForgeLetter, ForgeLetters);

struct ForgeNeeds {
    unsigned threads;
    void *of;
    /// A text's outlines, capitals `size` high, about x = 0; what is wrong in words, or NULL.
    const char *(*written)(void *of, Mem *m, const char *text, double size, const char *font, double spacing, double align, double wide, void *out);      // a ForgeLetters
};
typedef struct ForgeNeeds ForgeNeeds;

typedef struct { uint8_t part; const char *name; } ForgeMat;
LIST(ForgeMat, ForgeMats);
/// A thing's stuffs, those there is anything of, each by its number.
ForgeMats forge_mats(Mem *m, const RForgedThing *t);
/// What it is called where it hangs from a belt; NULL if it does not.
const char *forge_hangs(const RForgedThing *t);
const char *forge_make(Mem *m, const RForged *f, const ForgeNeeds *by, Mesh *out);

/// A wire or a strap and its two ends, on what they are fastened to; what holds `a` to `b`. Those meshes are handed in, as they are in
/// the Rust's `model::work`.
const char *forge_tied(Mem *m, const RTie *t, const Mesh *on, const ForgeNeeds *by, Mesh *out);
const char *forge_fastened(Mem *m, const RFasten *f, const Mesh *a, const Mesh *b, const ForgeNeeds *by, Mesh *out);
