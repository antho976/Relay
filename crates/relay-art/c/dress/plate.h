// Armour that fits (src/rig/plate.rs and plates.rs), in C, to the last bit: a plate is a sheet stood round a line along some bones, or round a
// point, as near the skin under it as its thickness and room allow, and stiff: it spans hollows, never dips into them. It ends in a rolled rim,
// may be cut into lames that slide over each other, and hangs on the bones it is of, each lame by its own share, so it never bends.
//
//   PlatesMade all; size_t which; const char *why;
//   if (!plate_all(m, r->plates, f, g, skins, worn, slots, few, asks, threads, &all, &which, &why)) ..;     // `which` of them cannot be made
#pragma once
#include "dress/harness.h"
#include "forge/sheet.h"
#include "recipe/recipe.h"
#include "rig/mount.h"

typedef struct {
    Mesh mesh, light;                                        // `light`: the same by the few triangles a game gets, if `has_light`
    bool has_light;
    SharesList lames;                                        // what each of its lames hangs on
    V3s rim;
    Tri3s outer;                                             // the outer side alone, which later plates lie over
    float through; V3 through_at;                            // how far what is under it comes out through it, metres, and where
    LameFrames frames;
} PlateMade;
LIST(PlateMade, PlatesMade);
typedef struct { const Figure *const *p; size_t n; } PlateSkins;          // a NULL among them is nothing
typedef struct { uint32_t mat, trim; } PlateSlots;
/// Handed in: what a misspelt bone may be meant to be, and how a place with degrees round it is read (NULL: such a place is a mistake).
typedef struct { NearAsk near; const PlaceAsk *place; } PlateAsk;

/// Where a place such as `clavicle_l:0.5+0,0,.02` is: a bone, how far along it, and how far from there; `pelvis:.2@30` is on the outermost
/// of what is there.
bool plate_place(Mem *m, const Figure *f, Pose g, const char *s, const PlateAsk *ask, unsigned threads, V3 *out, const char **why);
/// Makes one over what is `under` it and the outer sides of what it lies on.
bool plate_make(Mem *m, const RPlateRecipe *p, const Figure *f, Pose g, PlateSkins under, Tri3s over, PlateSlots slots, bool few, const PlateAsk *ask, unsigned threads, PlateMade *out, const char **why);
/// All of a suit. `skins`: the body and what is of it; `worn`: what else is worn, by its place among the parts, as it falls and as what is
/// strapped over it draws it in; false: the first that cannot be made and why.
bool plate_all(Mem *m, RPlateRecipes plates, const Figure *f, Pose g, PlateSkins skins, const PlateSkins worn[2], const PlateSlots *slots, bool few, const PlateAsk *ask, unsigned threads, PlatesMade *out, size_t *which, const char **why);
/// The number of a point that goes with two lames, as leather between them does: `share` of it with the second.
float plate_between(float a, float b, float share);
SharesList plate_held(Mem *m, Floats of, SharesList lames);               // what each point of a plate hangs on, by its lame
