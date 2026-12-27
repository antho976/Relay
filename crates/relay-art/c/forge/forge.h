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

// ---- a weapon with a haft, a string or a strap: what its moving parts are and where hands hold it
typedef struct { const char *name, *on; V3 at; } ArmJoint;                  // where a moving part turns, and what it hangs on
typedef struct { const char *name, *on; V3 at, rot; } ArmPoint;             // where a hand holds, an arrow lies, it strikes; `rot`: a hand's, whose bar is along z
typedef struct { double t; const char *part; V3 by; } ArmTurn;              // when, which part, how far it is turned about the model's axes
LIST(ArmTurn, ArmTurns);
typedef struct { const char *name; double seconds; ArmTurns turns, slides; } ArmMotion;     // `slides`: those that move a part along instead
typedef struct { const char *mat; V3 at, way; } ArmLies;
LIST(ArmJoint, ArmJoints);
LIST(ArmPoint, ArmPoints);
LIST(ArmMotion, ArmMotions);
LIST(ArmLies, ArmLiesAll);
LIST(const char *, ArmWords);
/// `bends`: stuffs bent by the bones nearest each point; `lies`: stuffs that are painted by where on them a place is, from where and which way.
/// `on`: the moving parts that have anything of their own, one name for each stuff they have.
typedef struct { ArmJoints joints; ArmPoints points; ArmMotions motions; ArmWords bends, on; ArmLiesAll lies; } ForgeWeapon;
/// `light`: drawn as lightly as may be, to know what it has.
const char *forge_weapon(Mem *m, const RArm *a, bool light, ForgeWeapon *out);
