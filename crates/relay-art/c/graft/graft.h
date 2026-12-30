// What a body has that a man has not, the C of src/rig/graft: a mouth of any size cut into its skin, eyes with lids anywhere on it, horns,
// claws, spines and tusks that grow out of it, and crusts of bone. Each is put on the skin once that is made, sewn into it where it is cut,
// and hangs on what the skin there hangs on. The paint of what grows is in c/mats (`mats_grown`, `mats_crusted`).
//
//   if (!graft_add(m, &figure, &ask, &span, &why)) ..     // `span`: where the call at fault stands in the recipe
//
// Handed in: the face of a head (`HideFace`, src/rig/human/head.rs) and places on bones (`PlaceAsk`, src/star_lines.rs).
#pragma once
#include "hide/hide.h"
#include "mats/mats.h"

enum { GRAFT_KINDS = 5, GRAFT_CRUSTS = 3 };
/// Kinds of horns: long, thick and bend as they are when nobody says, the first two on a man of 1.8 m, and how it leans.
typedef struct { const char *name; double long_, thick, bend, lean; } GraftKind;
extern const GraftKind graft_KINDS[GRAFT_KINDS];
/// What a kind of crust is: metres across a plate and thick, how wide its cracks are and its edge is rounded (of its width), how far it
/// stands up at its upper end, and how much it is cracked itself.
typedef struct { const char *name; double size, thick; float gap, edge, tilt, cracks; } GraftCrust;
extern const GraftCrust graft_CRUSTS[GRAFT_CRUSTS];
const GraftKind *graft_kind(Text name);                 // NULL for none
const GraftCrust *graft_crust(Text name);

/// The layers that tell a graft's paint where on it a place is.
extern const char *const graft_MARKS[4];
/// Those that tell a face's where on the usual one it is (visage::LAYERS), and what one says that is on none (figure::OFF).
extern const char *const graft_FACE[6];
extern const float graft_OFF[6];

/// All grafts of a recipe. human: a human() or a beast() made the body, base: it began as a file's (`r.base`); fine: it is for its pictures, as fine as
/// can be; face: `hide::face` of the figure, NULL for none, asked for only where `graft_faces` says so; places: on the figure's bones.
typedef struct { const RGrafts *of; bool human, base, fine; const HideFace *face; const PlaceAsk *places; unsigned threads; } GraftAsk;
bool graft_faces(const RGrafts *of);
/// Onto a figure; its mesh is of triangles. False: `span` and `why` say what is wrong with which, and the figure is not to be used.
bool graft_add(Mem *m, Figure *f, const GraftAsk *a, RSpan *span, const char **why);

/// Whether a recipe's place is said well enough to be looked for.
bool graft_placed(Text at);
/// The materials of what grows on a skin or is cut into it.
RTexts graft_mats(Mem *m, const RGrafts *of);
/// Paint for the materials of the grafts that a texture does not name, put to it; false when it names them all.
bool graft_painted(Mem *m, const RGrafts *of, RTextMats *mats);
/// Bone over the paint of whatever skin has a crust; false where no call asks for one. skins: the materials that are skin, empty for those
/// that the body's own faces have.
bool graft_boned(Mem *m, const RGrafts *of, const Figure *f, Words skins, RTextMats *mats);
