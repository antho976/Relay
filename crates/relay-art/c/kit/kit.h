// Sets of pieces on a grid for whoever builds levels by hand: walls, corners in and out, doors, windows, floors, roofs, stairs, pillars, trims, all of
// one style and one set of pictures. New, no Rust before it.
//
// How they fit. A wall runs along x from 0 to the cell's width, its inner face at y = 0 looks to -y and it stands outside the cell, as the walls of
// c/room do; its ends are open. Whatever goes on past an end (a stone, a post, a board) is drawn whole, by the kit's seed alone, and cut off
// where the piece ends (bench.c): so its other half is in every piece that can stand beside it, and no joint shows. What has ends that
// lie one in another at an inner corner has no level tops, so no two faces lie in one plane there.
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"
#include "world/world.h"

/// What a piece is to its neighbours: which of the others may stand at each side of it, and so what `fit.c` tries together.
typedef enum { SNUG_WALL, SNUG_ROUND, SNUG_POST, SNUG_END, SNUG_FLOOR, SNUG_STAIRS, SNUG_TOP, SNUG_ROOF, SNUG_GABLE, SNUG_ALONE } SnugIs;
typedef struct { const char *name; SnugIs is; const char *so; } SnugPiece;             // `so`: what it is for, in a few words
extern const char *const snug_STYLES[3];
size_t snug_many(void);
const SnugPiece *snug_piece(size_t i);
size_t snug_which(Text what);                                                          // its place among them, or snug_many()
/// Whether a style has that piece.
bool snug_has(Text style, size_t piece);
/// What a style is when nothing is said: its cell, how thick and how high its walls are, and how much a roof rises over one cell (0: it is flat).
typedef struct { double cell, thick, high, rise, age; } SnugUsual;
SnugUsual snug_usual(Text style);
size_t snug_run(const RSnap *s);                                                       // how many cells its stairs go over
double snug_deep(const RSnap *s);                                                      // how far a floor goes down from its top

/// The stuffs of a style; a part of a piece is one of them, by its place.
const char *snug_stuff(Text style, size_t part);                                       // NULL past the last
/// The parts a piece has anything of.
Why snug_parts(Mem *m, const RSnap *s, Ids *out);
/// One part of a piece, the farther off the fewer triangles: levels 0 to 3.
Why snug_grow(Mem *m, const RSnap *s, uint8_t part, uint8_t level, Mesh *out);
Why snug_grown(Mem *m, const RGrown *g, const WorldNeeds *needs, Mesh *out);             // the same for c/room, out of what is kept

/// What a body runs into: boxes, turned where it is a slope.
typedef struct { D3 size; Xf xf; } SnugBox;
LIST(SnugBox, SnugBoxes);
SnugBoxes snug_boxes(Mem *m, const RSnap *s);
/// Where another piece's origin goes, and how it is turned there.
typedef struct { const char *name; D3 at; double yaw; } SnugSocket;
LIST(SnugSocket, SnugSockets);
SnugSockets snug_sockets(Mem *m, const RSnap *s);

/// How a stuff is painted: the coats of its tile, how many metres that is wide, and how light lies on it. False: there is none of that name.
typedef struct { RLayers coats; double metres; uint32_t size; bool tiled; RStuff stuff; } SnugLook;
bool snug_look(Mem *m, const RSnap *s, const char *stuff, const RD3Opt *color, SnugLook *out);

// ---- lay.c: a building of them
typedef struct { size_t piece; D3 at; double yaw; } SnugPut;
LIST(SnugPut, SnugPuts);
typedef struct { int32_t x, y; char side; uint32_t storey; size_t piece; } SnugMark;       // side: n e s w
LIST(SnugMark, SnugMarks);
/// `rows`: from the north down, a letter a cell: # a room, o a round corner, S where stairs begin, going north; a space or a dot is outside.
typedef struct { RTexts rows; uint32_t storeys; SnugMarks marks; double windows; Text roof; uint64_t seed; Ids likes; } SnugPlan;    // likes: of the recipe's own pieces, which come after the last: what each stands in for
/// Where a piece goes on a side of a cell (of a post: the corner after that side; of a floor and a slope: the way it rises), and what goes into it.
void snug_where(const RSnap *s, size_t piece, double x, double y, double storey, char side, D3 *at, double *yaw);
size_t snug_sided(size_t piece, char side);                                             // FloorRound is another for each side
size_t snug_filled(Mem *m, const RSnap *s, size_t piece, D3 *at);
Why snug_lay(Mem *m, const RSnap *s, const SnugPlan *plan, SnugPuts *out);

// ---- fit.c: whether what should meet does
typedef struct { const char *name; const Mesh *mesh; size_t like; } SnugOf;                  // `like`: which of the pieces it stands in for
LIST(SnugOf, SnugOfs);
typedef struct { const char *a, *b, *how; const char *wrong; double mm; V3 at; } SnugFault;     // `wrong`: gap, step, double, or open where nothing stands
LIST(SnugFault, SnugFaults);
typedef struct { size_t pairs, places; double worst; SnugFaults faults; } SnugFit;         // places: looked at; worst: the largest step there is, in millimetres
SnugFit snug_fit(Mem *m, const RSnap *s, SnugOfs of, unsigned threads);
SnugFit snug_fit_placed(Mem *m, const RSnap *s, SnugOfs of, const SnugPuts *puts, unsigned threads);     // the same of what somebody put
/// So many looks at a building from outside and from its rooms: how many met something, and how many of those a face from behind, which an engine does not
/// draw. `worst`: the piece that shows the most of them; NULL for none.
typedef struct { size_t met, behind; const char *worst; } SnugSeen;
SnugSeen snug_seen(Mem *m, const RSnap *s, SnugOfs of, const SnugPlan *plan, size_t looks, unsigned threads);
