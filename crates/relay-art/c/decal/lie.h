// Where marks come to lie in a level: thrown at a place, strewn by a rule, or along a line; and the skin of what is there that each covers, for our
// own pictures. An engine lays them itself, from the box of each.
//
//   DecalOns there; PUSH(m, there, ((DecalOn){name, &mesh, xf_at(at, rot)})) ..
//   if (!decal_lie(m, &recipe, &there, threads, &lots, &said, &wrong)) .. wrong.at, wrong.message, wrong.fix ..
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"

/// Something that stands there: three corners a face.
typedef struct { Text name; const Mesh *mesh; Xf xf; } DecalOn;
LIST(DecalOn, DecalOns);
/// One that lies: the middle of its box and its ways, `right` and `up` as the picture has them, `out` of what it is on; its size, how deep the box
/// goes to either side, and where on the sheet it is, 0 to 1 from the upper left: left, top, right, bottom.
typedef struct { V3 at, right, up, out; float wide, tall, deep, cell[4]; uint32_t pick; } DecalLaid;
LIST(DecalLaid, DecalLaids);
/// All of one sheet; `at`, `normal` and `uv`, three a triangle, are the skin they cover, `uv` in metres of the sheet as its material lays it.
typedef struct { Text sheet; DecalLaids laid; V3s at, normal; V2s uv; } DecalLot;
LIST(DecalLot, DecalLots);
typedef struct { RSpan at; Text message, fix; } DecalWrong;
/// `said`: JSON, a line for each `put()` that found less room than was asked for. False and `wrong`: a mark that would lie nowhere.
bool decal_lie(Mem *m, const RRecipe *r, const DecalOns *there, unsigned threads, DecalLots *out, RTexts *said, DecalWrong *wrong);

// ---- skin.c
LIST(Mesh, DecalSkins);
/// What the material of a sheet is called: T_Rust is Marks_Rust, for a wall may be of Rust.
const char *decal_mat(Mem *m, Text sheet);
/// A sheet's marks as a mesh of one material, raised by `lift` metres. `metres`: how wide the sheet is, for UVs of 0 to 1 over it; 0 leaves them in metres.
Mesh decal_skin(Mem *m, const DecalLot *l, double metres, float lift);
/// The same in pieces where the level is large, as an engine is to have it.
DecalSkins decal_skins(Mem *m, const DecalLot *l, double metres, float lift);
