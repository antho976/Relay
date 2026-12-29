// Cloth that fell, on a figure: src/rig/make.rs from "garments that fell" on. Which lies within which, what a belt draws in, what each hangs on,
// what swings, what is covered, and how they are numbered for what looks at them later. By part of the recipe throughout.
#pragma once
#include "fig/fallen.h"
#include "fig/wear.h"
#include "fig/plated.h"
#include "rig/mount.h"

typedef struct { size_t part; PressMoves goes; } GarbMove;
LIST(GarbMove, GarbMoves);
LIST(const RSwing *, GarbSwings);
LIST(const DressSewn *, GarbSewns);
LIST(V3s, GarbLies);
/// What a mesh is held by, as far as garments ask.
typedef enum { GARB_SKIN, GARB_BONE, GARB_SEAT, GARB_OTHER } GarbHold;
typedef struct { GarbHold is; size_t bone; } GarbHolder;
LIST(GarbHolder, GarbHolders);
typedef struct {
    const RFigureRecipe *r; const FigNeeds *n; const Fits *fits; bool quick;
    size_t shod, base, first;                                // the first mesh of a shoe, of a plate and of a part
    Ids fall;                                                // which cloth each part is of, from 1; 0 for none
    GarbSwings swing;                                        // how each part swings; NULL: not
    Ats own; PressLayers layers; GarbLies lies;              // garments with others over or under them, the innermost first
    Ats alone; PressLayers sheets;                           // the one there is, where plates are strapped over it
    Ats belted; size_t only; V3s only_at;
    Bvh skin;
    GarbSewns worn;                                          // of each part put on so far, how it fell; NULL: it is not worn
    Xfs at;
    GarbMoves pressed;
    Sways sways; Ids sway;                                   // what swings, and of each mesh which of those it is or goes along with, from 1
    Ids sheet_of; GarbSewns sheet;                           // the garments that swing already, for cords along them
    Mesh one; size_t one_of; uint16_t one_by;                // the last thing that hangs by a bone, all its parts so far, the mesh of its last and that bone
} FigGarb;
FigGarb fig_garb(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *f, Pose g, const Fits *fits, const FigMeshes *meshes, size_t shod, size_t base);
bool fig_garb_any(const FigGarb *b);
/// The shape of a part as it is put on: where it lies under others, finer where it swings, with holes for its buttons.
RShape fig_garb_shape(FigGarb *b, Mem *m, const Figure *f, size_t part);
void fig_garb_put(FigGarb *b, Mem *m, Figure *f, const RShape *made, Xf at);
/// Whether a mesh is worn and a place on it is no part of a sleeve.
bool fig_garb_far(const FigGarb *b, size_t mesh, V3 p);
/// Each garment within those over it and within plates.
void fig_garb_press(FigGarb *b, Mem *m, const Figure *f, Pose g, Mesh *mesh, Ids part, Ids side, const FigPlates *plates);
/// In what order what is there is hung: the numbers of the meshes.
Ats fig_garb_order(const FigGarb *b, Mem *m, Flags seats);
/// The cloth a cord hangs along, as a mesh; NO_BONE for none.
size_t fig_garb_edge(const FigGarb *b, size_t mesh);
bool fig_garb_worn(const FigGarb *b, size_t mesh);
/// What `mesh` hangs on when it is a garment on something. False with nothing in `why`: it is none, or lies on nothing.
bool fig_garb_hang(FigGarb *b, Mem *m, const Figure *f, const Mesh *all, Hangs skin, Ids part, Ids side, Flags hung, size_t mesh, const Mesh *alone, SharesList *out, const char **why);
/// Of something else that swings.
bool fig_garb_sways(FigGarb *b, Mem *m, const Figure *f, Pose g, const Mesh *all, Hangs skin, Ids part, Ids side, Flags hung, size_t mesh, const Mesh *alone, GarbHolder by, const char **why);
/// Buttons and epaulettes go whole with the cloth they are on.
void fig_garb_whole(const FigGarb *b, Mem *m, const Mesh *all, Hangs *skin, Ids part, Ids side, Ids of);
/// Of each mesh how many parts a plate must have been put on after to press it, NO_BONE for none. `cut`: those that are cut from the skin.
Ats fig_garb_after(const FigGarb *b, Mem *m, Flags cut);
/// Of each mesh how many a plate must have been put on after to cover it for good.
Ats fig_garb_below(const FigGarb *b, Mem *m, size_t many);
/// Which way each face looks, seen from what is over it: -1 the inner side of a garment.
Floats fig_garb_turned(const FigGarb *b, Mem *m, const Mesh *all, Ids part);
void fig_garb_hides(FigGarb *b, Mem *m, const Figure *f, Pose g, const Mesh *all, Hangs skin, Ids part, Ids side, Ids *covered);
/// What was left out of `all` for good and under what, for who looks into the hole (`covered`: by face the mesh over it, from 1).
RigHids fig_garb_hid(Mem *m, const Mesh *all, Ids covered);
/// The tail of a shirt in trousers.
void fig_garb_tails(const FigGarb *b, Mem *m, const Figure *f, const Mesh *all, Hangs skin, Ids part, Ids *covered);
/// Layer `worn`: which garment, shoe or glove each face is of; and `swing`, with what swings into the figure.
void fig_garb_marks(FigGarb *b, Mem *m, Figure *f, Mesh *all, Ids part, Ids side, size_t many);
/// The body so far as something to read weights off: what was there, and the faces to keep, each with the part it is of from 1.
Figure fig_garb_bare(const FigGarb *b, Mem *m, const Figure *f, const Mesh *all, Hangs skin, Ids part, Flags keep);
/// As fine as they fell, for their pictures.
bool fig_garb_fine(FigGarb *b, Mem *m, const Words *names, FineParts *out, RSpan *at, const char **why);
