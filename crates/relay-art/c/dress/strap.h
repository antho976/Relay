// The straps that close armour (src/rig/strap.rs), in C, to the last bit: round the open back of a cuisse, under an arm, from a breastplate to
// its backplate over the shoulder and at the side, down from a fauld to the tassets it carries. Each is drawn taut over what is there, skin,
// cloth and plate, and is part of the plate it is riveted to.
#pragma once
#include "dress/plate.h"

typedef struct { const char *name; const PlateMade *made; } StrapPlate;           // a plate made before, by what it is called
typedef struct { size_t plate, lame; } StrapOn;
LIST(StrapOn, StrapOns);
/// `other`: the lames of other plates that the points past the plate's own lames go with (SHEET_HANG, plate_held).
typedef struct { Mesh mesh; StrapOns other; } StrapsMade;
/// The straps of one plate; false: it has none. `under`: the skin and cloth it goes over; `gorget`: whether one is worn; `k`: how large the body
/// is; `mats`: the slots of leather and of the buckles.
bool strap_make(Mem *m, const RPlateRecipe *p, const PlateMade *made, const StrapPlate *plates, size_t many, bool gorget, Tri3s under, float k, const uint32_t mats[2], unsigned threads, StrapsMade *out);
