// A piece of sheet metal as a smith leaves it: a patch of any surface with thickness, its edge rolled, roped or filed, holes pierced clean
// through it, rivets where they are asked for. Armour (c/rig's plate) and helmets (helm.c) are made of these. light.c makes the same
// things for a game, of few triangles. The C of src/forge/sheet.rs and light.rs.
//
// Its functions are `smith_..` and, for the light makes, `spare_..`: `sheet_..` are c/paint's and `light_..` c/render's. It knows nothing of recipes: whoever has those beside it includes nothing else of forge/ but this.
#pragma once
#include "mesh/bvh.h"
#include "mesh/mesh.h"

#define SHEET_HANG "mark:lame"                                              // which lame each point of a plate is of, from 1
#define SHEET_BEATEN "mark:beaten"                                          // 1 where a thing was beaten to its shape: steel shows the hammer there
#define SHEET_STRIP "strip"                                                 // where a corner is on the piece it is laid out on: ornament's layer

/// What a rivet's head is; ROSE: domed on a washer of six petals.
typedef enum { HEAD_DOME, HEAD_ROSE, HEAD_FLAT } SheetHead;
/// A place on a sheet: across from -1 to 1, down from 0 to 1.
typedef struct { V2 at; float r; SheetHead head; } SheetRivet;
typedef struct { V3 at; float t; } SheetPlace;                              // on its outer side, and how far along its line that is
/// Asked from many threads at once.
typedef struct { SheetPlace (*at)(const void *of, float s, float v); const void *of; } SheetForm;
LIST(SheetRivet, SheetRivets);
LIST(V2s, SheetHoles);

typedef struct {
    SheetForm surface;
    Floats across, down;                                                    // where its columns and its rows of points are, both rising
    SheetHoles holes;                                                       // loops of places cut out of it
    bool on_ball, two;                                                      // it is on a ball, and goes so far round it that its ornament is laid in two halves
    V3 ball, ball_pole;                                                     // the middle of that and its pole
    bool turn;                                                              // its rows run the other way round what it stands round
    bool pole;                                                              // all of its first row is one point
    bool ends[2];                                                           // whether its upper and lower edges are the plate's own
    float lap;                                                              // how much of it lies under the one above
    float thick, roll, inner;                                               // the radius its edge is rolled to, and an edge between lames; 0 is filed round
    float roped;                                                            // how deep the twist of a roped edge is, a share of its radius
    float number;                                                           // which lame of its plate it is, from 1
    uint32_t mat, trim, edge;                                               // `edge`: what its rolled edge is of
    SheetRivets rivets;
    bool plain;                                                             // for a game: a plain bead, rivets of few sides, and every point faces as the whole make does there
    bool shown;                                                             // its pictures are laid out by this make of it, not by a lighter one
    V3s ways;                                                               // how it looks at each of its points in the make it is thinned from; none for that one
} Sheet;
/// `outer`: the outer side alone, which later plates lie over.
typedef struct { Mesh mesh; Tri3s outer; } SheetMade;

/// Places along a length, no two farther apart than `fine`, with one at each of `marks` (metres).
Floats smith_steps(Mem *m, float long_, float fine, Floats marks);
/// A round hole: its middle, and its radii in shares across and down; and a slot with round ends from one place to another.
V2s smith_round(Mem *m, V2 at, float a, float b, size_t n);
V2s smith_slot(Mem *m, V2 from, V2 to, float a, float b, size_t n);
/// Made. `strip`: the number of the last piece laid out for its pictures, counted on; `rim`: where its edges are is added.
const char *smith_work(Mem *m, const Sheet *s, float *strip, V3s *rim, unsigned threads, SheetMade *out);

/// Triangles being put together, each corner with where it is on its strip.
typedef struct {
    Mem *m;
    V3s pts; Tris tris; V3s say; Ids mats, inner;
    bool told; V3s ways;                                                    // the way out at each point, where those are told and not found
} SheetBench;
void smith_tri(SheetBench *b, Tri t, const V3 say[3], uint32_t mat, uint32_t inner);
/// Rings of points about a line, closed at the end by a point: what is turned on a lathe.
void smith_turned(SheetBench *b, V3 at, V3 up, V3 side, const V2 *prof, size_t many, size_t n, uint32_t mat, float strip, float petals);
void smith_rivet(SheetBench *b, V3 at, V3 up, V3 side, float r, SheetHead head, uint32_t mat, float strip);
/// As a mesh with all the layers a worn plate has; every point of it is of lame `number`.
Mesh smith_mesh(SheetBench *b, float number);

// ---- light.c
#define LIGHT_OFF 0.00015f                                                  // how far a small thing's few triangles may lie from the whole, metres
#define LIGHT_LAID UINT32_MAX                                               // the part of what is laid on others and is in their pictures alone
#define LIGHT_STUD 0.003f                                                   // how small a rivet's head is that a picture shows as well
float spare_off(float across, float down);                                  // how far a sheet's may, by how large it is
/// The same mesh by as few triangles as stay within `off`. Points stay points it had, with all they wear.
Mesh spare_fewer(Mem *m, const Mesh *of, float off);
/// A sheet of metal so; its inner side by fewer still, though never through it, nor down into the lame under it (`next`, light already; or NULL).
Mesh spare_sheet(Mem *m, const Mesh *of, float off, float thick, const Mesh *next, unsigned threads);
/// Tells each face of what is laid on others which of them it lies on, by the part they are.
typedef struct { uint32_t part; const Mesh *mesh; } LightOn;
void spare_lain(Mem *m, Mesh *lies, const LightOn *on, size_t n, unsigned threads);
/// Which faces of some parts are of small things that lie on the rest of them, for each face of a part's two makes. `may`: which parts such
/// things may be of; `shown`: which have pictures, or NULL for all: what lies on another stays, or it would be nowhere.
typedef struct { Flags whole, light; } LightGone;
LIST(LightGone, LightGones);
LightGones spare_laid(Mem *m, const Mesh *const *whole, const Mesh *const *light, const bool *may, const bool *shown, size_t n, unsigned threads);
/// The same sheet for a game, over a `surface` without its small steps.
Sheet spare_of(Mem *m, const Sheet *s, SheetForm surface, float off, unsigned threads);
