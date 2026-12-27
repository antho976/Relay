// src/tex/sewn.rs in C: where cloth was sewn, told by the cloth itself: every place of the picture is told how far it is from the nearest
// seam, hem and edge on the flat cloth, and `sewn_coats` makes the work of it for any cloth or leather.
#pragma once
#include "mesh/mesh.h"
#include "paint/paint.h"

#define SEWN_LAYER "sewn"          // a mesh's layer by face: what a side of a cloth is, and to it how far in it is stitched, in metres
#define SEWN_SHEET 1.f             // a garment or a sheet: where it ends it is turned in and stitched
#define SEWN_PATCH 2.f             // a piece sewn on another along its edge
#define SEWN_WHOLE 3.f             // cloth all round, with no edge to stitch

typedef enum { SEWN_HEM, SEWN_SEAM, SEWN_EDGE } SewnKind;
/// What of it a field tells: 1 on what is made of pieces of cloth; metres from it, 1 where there is none near; how far within its row of
/// stitches a place is, -1 where there is none near; how high thread stands; folds drawn together by it, .5 where it is flat.
typedef enum { SEWN_CLOTH, SEWN_OFF, SEWN_IN, SEWN_THREAD, SEWN_PUCKER } SewnIs;
/// `by`, `length`, `gap`, `wide` of a thread; `size` and `by` of a pucker.
typedef struct { What what; SewnKind kind; SewnIs is; double by, length, gap, wide, size; } SewnAsk;

typedef struct Seams Seams;
/// Every seam and edge of a model, on the flat pieces they are of; NULL of one with nothing sewn. It is of triangles.
Seams *sewn_seams(Mem *m, const Mesh *mesh);
/// The piece of cloth a place is on, UINT32_MAX for none, and where on it.
typedef struct { uint32_t piece; V2 at; } SewnPlace;
SewnPlace sewn_place(const Seams *s, uint32_t face, const float share_of[3]);
/// For a place its hem, seam and edge: each how far off, how far along, how far in it is stitched, and whether on the side that is.
typedef struct { struct { float off, along, deep; bool lead; } of[3]; } SewnNear;
SewnNear sewn_near(const Seams *s, SewnPlace at);
/// A field of it at each place; `px` metres a pixel.
void sewn_run(const SewnAsk *ask, float px, const SewnPlace *at, const SewnNear *near, Floats out);
/// The same where nothing was sewn.
void sewn_none(const SewnAsk *ask, Floats out);
