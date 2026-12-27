// One garment under another, and under a belt or a plate: src/rig/press.rs and cinch.rs in C, to the last bit. What is put on later is cut
// round what is under it pressed flat (press_flat), and what is under it is then pressed to lie within it (press_tucked).
#pragma once
#include "dress/dress.h"

/// A garment as one sheet, and how thick it is.
typedef struct {
    V3s at; Tris tris; float thick;
    Flags arm;                                               // which points are of a sleeve: an arm by the side is not under the coat's side
    float from;                                              // under this nothing of it is pressed: it swings there
} PressLayer;
LIST(PressLayer, PressLayers);
/// A garment that lies over another, as it is once it is thinned.
typedef struct { Bvh tree; Tris tris; V3s up; Flags arm; float room, from; } PressOver;
LIST(const PressOver *, PressOvers);
/// How each place of a garment moves to lie under what is over it.
typedef struct {
    V3s up; Flags arm; float from;                           // the way out at its points; a sleeve's; and is no part of it that swings
    PressOvers over;
    Bvh tree; Tris tris; V3s by;
} PressMoves;

/// The points of a dressed figure with its clothes pressed towards `bare`, the same with none on.
V3s press_flat(Mem *m, const Figure *f, const Figure *bare, unsigned threads);
PressMoves press_still(Mem *m, const PressLayer *l, unsigned threads);                   // a garment that stays as it lies
void press_within(Mem *m, PressMoves *w, const PressOver *o);                             // keeps it under this too
PressMoves press_along(Mem *m, V3s was, V3s now, Tris tris, unsigned threads);
V3 press_at(const PressMoves *w, V3 p);                                                   // where a point that goes along with the garment is then
V3s press_drawn(Mem *m, V3s at, const Bvh *skin, float flat, unsigned threads);           // cloth as what is strapped over it draws it in
/// How it goes in under the plates strapped over it, `thick` they and it together; false: none is over it. `fork` {mid, high}: between what
/// two legs, and under what height, each trouser leg goes in on its own; NULL: none.
bool press_strapped(Mem *m, const PressLayer *l, const Bvh *plates, const Bvh *skin, float thick, const float fork[2], unsigned threads, PressMoves *out);
/// Moves the points of the part `which` of a mesh along with the garment it is of, `t` thick or 0.
void press_pressed(Mem *m, Mesh *mesh, Ids part, uint32_t which, float t, const PressMoves *by, unsigned threads);
/// Of the outer side of the part `which` of a mesh, `side` 0 there, made of the sheet `l`; false: it has none.
bool press_over(Mem *m, const Mesh *mesh, Ids part, Ids side, uint32_t which, const PressLayer *l, unsigned threads, PressOver *out);
/// A garment's faces kept under those over it, not its points alone; false: it was well.
bool press_faces_in(Mem *m, const Mesh *mesh, Ids part, Ids side, uint32_t which, const PressLayer *l, PressOvers over, const Bvh *skin, unsigned threads, PressMoves *out);
/// Lets a garment, by its number, fall again where it comes out from under another: its points as pressed, and which are under.
typedef struct { void *of; bool (*loosen)(void *of, Mem *m, size_t which, V3s at, Flags under, V3s *out); } PressLoosen;
/// Lays each garment, from the innermost out, within those over it; `at` of each is another list then.
void press_tucked(Mem *m, PressLayers *all, const Bvh *skin, PressLoosen loosen, unsigned threads);

// ---- cinch.c
/// The sheet `l` drawn in by a belt `w` wide whose middle is at `at`, on what is under it; `size`: how large the body is beside a grown one,
/// `room`: what lies between the two; `gown`: a dress, whose skirt goes on down in folds. Whether any of it went. Its points are changed.
bool cinch_drawn(PressLayer *l, const Bvh *skin, V3 at, float w, float size, float room, bool gown);
