// The workbench of c/kit, for its own files: what is laid may go on past the piece's ends, and is cut off there.
#pragma once
#include "kit/kit.h"
#include "world/in.h"

/// The kinds of snug_PIECES, by their place there.
typedef enum {
    P_WALL, P_WALL2, P_WINDOW, P_WINDOW2, P_DOOR, P_ARCH, P_ROUND, P_CORNER_OUT, P_CORNER_IN, P_END_LEFT, P_END_RIGHT, P_PILLAR,
    P_BASE, P_BASE_WINDOW, P_BASE_DOOR, P_BASE_OUT, P_BASE_IN,
    P_FLOOR, P_FLOOR2, P_FLOOR_ROUND, P_FLOOR_ROUND_E, P_FLOOR_ROUND_S, P_FLOOR_ROUND_W, P_STAIRS, P_RAIL, P_RAIL_POST,
    P_TRIM, P_TRIM_OUT, P_TRIM_ROUND, P_TOP, P_TOP_OUT, P_TOP_IN, P_TOP_ROUND,
    P_ROOF, P_ROOF_PEAK, P_ROOF_HIP, P_ROOF_VALLEY, P_EAVE, P_EAVE_IN_LEFT, P_EAVE_IN_RIGHT, P_EAVE_IN_BOTH, P_EAVE_HIP, P_EAVE_LEFT, P_EAVE_RIGHT, P_VERGE_LEFT, P_VERGE_RIGHT, P_VERGE_PEAK,
    P_RIDGE, P_RIDGE_END, P_GABLE, P_GABLE_LEFT, P_GABLE_RIGHT, P_GABLE_PEAK, P_CONE,
    P_LEAF, P_PANE, P_PANE2, P_BASE_PANE, P_MANY
} Piece;

typedef struct Bench {
    Works w;
    const RSnap *s;
    double c, t, h, rise, age;              // the cell, how thick and how high a wall is, how much a roof rises a cell
    uint64_t set, own;                      // what two pieces share is drawn from the first, what is its own from the second
    Piece is;
} Bench;

/// What is laid next is drawn from this number: of the whole kit (`shared`), or of this piece alone.
void snug_seed(Bench *b, uint64_t id, bool shared);
#define SHARED true
#define ITS_OWN false

/// How a stone, a beam or a plate is worked: how much of its edges is off, how uneven that is, how far its face stands out in its middle, in how many
/// steps its long edges go, and which of its sides nobody sees: they are left out.
typedef struct { double bevel, rough, pillow; int steps; unsigned bare; int along; } Hew;     // along: the axis its grain goes, -1 its longest
enum { X0 = 1, X1 = 2, Y0 = 4, Y1 = 8, Z0 = 16, Z1 = 32 };
void snug_block(Bench *b, size_t mat, D3 lo, D3 hi, Hew h, Map at);
/// A plate with a bevelled rim: a convex outline over x and z, counter-clockwise seen from its front, which looks to -y; from `y` back to `y + deep`.
void snug_plate(Bench *b, size_t mat, D2s outline, double y, double deep, double bevel, Map at);
void snug_prism(Bench *b, size_t mat, D2s outline, double z0, double z1, double bevel);
D2s snug_oct(Mem *m, double x0, double x1, double z0, double z1, double cut);        // a rectangle with its corners off
/// An outline over y and z drawn along x; `closed`: a whole section, with its ends shut.
void snug_draw(Bench *b, size_t mat, D2s line, double x0, double x1, bool closed, Map at);
void snug_bar(Bench *b, size_t mat, D3s line, double r, size_t seg);
void snug_face(Bench *b, size_t mat, const D3 p[4], V2 from, V2 to);                      // one flat four-cornered face, seen from where it goes counter-clockwise
Map snug_flat(void);

/// Everything laid so far (from `mark` on) on that side of a plane is cut off: what is left has n . p <= far. The cut stays open.
typedef struct { size_t tris[16], points[16]; } Mark;
Mark snug_mark(const Bench *b);
void snug_cut(Bench *b, const Mark *from, D3 n, double far);
void snug_between(Bench *b, const Mark *from, int axis, double lo, double hi);
void snug_aslant(Bench *b);                                                          // of a straight wall, before it is bent
void snug_tidy(Bench *b);                                                            // once all is laid
/// Split so that no triangle is longer along an axis than `step`: what is going to be bent.
void snug_split(Bench *b, const Mark *from, int axis, double step);
typedef D3 (*Move)(const void *of, D3 p);
void snug_move(Bench *b, const Mark *from, Move f, const void *of);
void snug_shift(Bench *b, const Mark *from, D3 by);
void snug_lean(Bench *b, const Mark *from, bool both);                                 // the top of what fills a post, as that of the wall beside it is; `both`: round a corner
void snug_swap(Bench *b, const Mark *from);                                          // x for y, and right side out again
D3 snug_by_xf(const void *xf, D3 p);
D3 snug_lying(const void *of, D3 p);                                                 // a plate laid on its back, its front up: (x, y deep, z) to (x, z, -y)
void snug_under(Bench *b, const Mark *from, double z);                               // what was laid face up becomes a ceiling whose highest place is z
/// A low roof of four sides on a rim, from `lo` to `hi` over x and y.
void snug_hipped(Bench *b, size_t mat, D2 lo, D2 hi, double z, double rim, double high);
/// A wall of length c * pi / 2 bent round the origin to a quarter circle from (0, c) to (c, 0).
void snug_round(Bench *b, const Mark *from);
double snug_arc(const Bench *b);                                                     // how long that wall is

// ---- openings
typedef struct { double x, w, z, h; bool arch; } Hole;
LIST(Hole, Holes);

// ---- stone.c: laid stone, for the castle and the foot of the town house
typedef struct { size_t stone, mortar; double course, longest, skirt; bool rubble; } Laid;     // how high a course is, about; `skirt`: how high the plinth is inside
typedef struct { double x0, x1, high; Holes holes; bool inside, outside; } Stretch;
void stone_wall(Bench *b, const Laid *l, const Stretch *s);
void stone_out(Bench *b, const Laid *l, double high);
void stone_in(Bench *b, const Laid *l, double high);
void stone_end(Bench *b, const Laid *l, bool left);
void stone_frame(Bench *b, const Laid *l, const Hole *o, double high);
Hole stone_hole(Bench *b, const Laid *l, Hole h, double high);
Reals stone_courses(Bench *b, const Laid *l, double high);

// ---- what more than one style has
/// Boards or beams side by side over a cell, along `axis`, `n` of them, each with a joint now and then where another goes on: the same at a cell's rim in each floor.
void snug_boards(Bench *b, size_t mat, int axis, size_t n, double z0, double z1, double gap, double longest, Hew h, uint64_t id);
void snug_beams(Bench *b, size_t mat, int axis, size_t n, double wide, double z0, double z1, Hew h, uint64_t id);
/// A plate over a cell from z0 to z1, its sides shut.
void snug_slab(Bench *b, size_t mat, double z0, double z1);
/// Inside the quarter circle of a round corner: the floor's cell is cut off there.
void snug_quarter(Bench *b, const Mark *from);
/// The board that shuts a floor's open side, along x at `y`: it stands out to +y, or to -y where stairs arrive (`back`), its top at z.
void snug_fascia(Bench *b, size_t mat, double y, double z, bool back);
size_t snug_steps(const RSnap *s);                                                    // of a flight of stairs
// ---- one style each: false where it has no such piece
Bench snug_bench(Mem *m, const RSnap *s, uint8_t level);
/// Where the leaf of its door hangs: its hinge.
bool snug_castle_hinge(Bench *b, D3 *at);
bool snug_station_hinge(Bench *b, D3 *at);
bool snug_house_hinge(Bench *b, D3 *at);
/// The hole of a wall that has one a body goes through, and of a window: for what stops it.
bool snug_castle_hole(Bench *b, Hole *o);
bool snug_station_hole(Bench *b, Hole *o);
bool snug_house_hole(Bench *b, Hole *o);
bool snug_castle_make(Bench *b);
bool snug_station_make(Bench *b);
bool snug_house_make(Bench *b);
// ---- slope.c
/// Its stuffs; what lies on it: 0 slates, 1 round tiles, 2 shingles; how far it stands out over the walls; and how the wall under its end is laid.
typedef struct { size_t tile, wood, wall, metal; int kind; double over; void (*gable)(Bench *b, double high, int side); } Slope;   // side: -1 rises to the right, 1 to the left, 0 whole, 2 to its middle
bool slope_make(Bench *b, const Slope *s);
double slope_side(const Bench *b);                                                    // how far a roof goes out over a gable
double slope_lift(const Bench *b);                                                    // how far over the walls' top the roof lies at their inner face
