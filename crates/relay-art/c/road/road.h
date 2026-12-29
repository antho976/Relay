// Roads, paths, rails, walls and fences laid on land, the ground shaped under them, bridges where they cross water, towns along them.
//
//   lines (a recipe's) -> town.c: a town's streets by its seed -> plan.c: curves, knots, heights, bridges -> bed.c: the ground under them
//   -> lay.c: what lies on it; bridge.c, line.c: what stands over it and along it. plots.c: where a town's houses, lamps and trees go.
#pragma once
#include "recipe/recipe.h"
#include "road/net.h"
#include "world/course.h"
#include "world/in.h"

/// What one is, when nothing is said of it: how wide (a wall: how thick), its pavement, the steepest it goes, how tight it bends, over how many
/// metres it evens out what is under it, the ground beside it that is its own, the depth of its ditch, the radius of a corner where two meet,
/// how high it goes over water; what it is bridged with; its rank where several meet.
typedef struct { const char *name; double width, walk, grade, bend, ease, side, ditch, corner, clear, high; RoadBridge bridge; int rank; } RoadKind;
extern const RoadKind road_kinds[ROAD_KINDS];
extern const char *const road_bridges[ROAD_BRIDGES];
/// ROAD_KINDS for a name that is none.
RoadIs road_kind(Text name);
static inline bool road_line(uint32_t is) { return is >= ROAD_WALL && is <= ROAD_BANK; }       // stands along a line, and nobody goes on it
static inline bool road_paved(uint32_t is) { return is <= ROAD_LANE; }

/// What its model is of, in the order of recipe_road_parts.
typedef enum { R_ASPHALT, R_PAINT, R_KERB, R_SLABS, R_SETTS, R_GRAVEL, R_EARTH, R_BALLAST, R_SLEEPER, R_STEEL, R_STONE, R_WOOD, R_CONCRETE, R_IRON, R_MASONRY, R_MATS } RoadMat;
_Static_assert((int)R_MATS == (int)ROAD_PARTS, "a name for each");

// ---- town.c
/// Lines that say "town" become its streets and its square.
Why road_towns(Mem *m, const RRoads *said, const Ground *g, RRoads *out);
// ---- plan.c
Why road_plan(Mem *m, const RRoads *said, const Ground *g, uint32_t seed, RoadNet *out);
// ---- bed.c
void road_bed(Ground *g, const RoadNet *net, uint32_t seed);
/// All three, in turn: what world/land.c asks for.
Why road_lay(Mem *m, Ground *g, const RRoads *said, uint32_t seed);
void road_pack(Mem *m, Bytes *to, const RoadNet *n);
bool road_unpack(Mem *m, ShelfRead *r, RoadNet *out);

// ---- way.c: a way as a line one goes along
float lane_long(const RoadWay *w);
V2 lane_place(const RoadWay *w, float s);
V2 lane_on(const RoadWay *w, float s);                            // the way it goes there, a metre of it
float lane_high(const RoadWay *w, float s);
float lane_bank(const RoadWay *w, float s);
/// The place `x` metres to its left, `up` over it.
D3 lane_at(const RoadWay *w, double s, double x, double up);
bool lane_over(const RoadWay *w, float s);                        // on a bridge there
Course lane_course(const RoadWay *w);
/// A place of the map seen from a way: how far along it the nearest is, and how far to its left (below zero: right).
void lane_seen(const RoadWay *w, V2 p, float *s, float *x);
/// A way's outer edge, with its verge or pavement.
float lane_edge(const RoadWay *w);
float road_kerb(const RoadWay *w);                              // how high the pavement beside it is
/// The outline of a knot, its pavements with it, to the left round.
V2s lane_rim(Mem *m, const RoadNet *n, size_t knot, bool outer);
bool lane_holds(V2s rim, float x, float y);
/// The end of a way as seen from the knot it is an arm of.
typedef struct { const RoadWay *w; uint32_t way; bool end; float cut; V2 at, on; } Arm;
Arm lane_arm(const RoadNet *n, uint32_t arm);
D3 lane_mouth(const Arm *a, double x, double up);                    // at its cut, `x` to the left of who leaves the knot
/// The curve round a corner from one place to another, by the ways they are left and met: its place at `t`, 0 to 1.
D3 lane_corner(D3 a, V2 out, D3 b, V2 in, double t);

// ---- lay.c, bridge.c, line.c
Why road_mesh(Mem *m, const RRoadwork *of, uint8_t part, uint8_t level, const WorldNeeds *needs, Mesh *out);
/// What is being built of all that: only what is of the material that was asked for, `want`, is made.
typedef struct { Works w; uint32_t want; const Ground *g; const RoadNet *net; Rolls d; } Site;
/// As mason_block and mason_slab, where it is of what is wanted.
void spar_block(Site *q, RoadMat of, D3 lo, D3 hi, const Cut *c, Map at);
void spar_slab(Site *q, RoadMat of, const D2s *loops, size_t n, double y0, double y1, Map at);
/// A place on a way as a Map has it: x along it from `s`, y to its left, z over it (`level`: over the height it has at `s`).
typedef struct { const RoadWay *w; double s; bool level; } Along;
D3 spar_along(const void *of, D3 p);
double road_deck(const RoadWay *w);                              // half of what a bridge carries of it, between its parapets
void road_bridge(Site *q, const RoadWay *way, RoadSpan span);
void road_fence(Site *q, const RoadWay *way);

// ---- plots.c
/// How much ground a thing takes, seen from above as it was made: from one side to the other, how far its front is before its middle (it looks to
/// -y) and its back behind it.
typedef struct { double left, right, front, back; } RoadFoot;
LIST(RoadFoot, RoadFeet);
typedef enum { ROAD_HOUSES, ROAD_LAMPS, ROAD_TREES, ROAD_SIGNS, ROAD_GOODS } RoadGoods;
/// One of them put: the `which`th of its list, its foot at `at`, turned by `yaw` degrees.
typedef struct { uint32_t of, which; D3 at; double yaw; } RoadSpot;
LIST(RoadSpot, RoadSpots);
/// Along all that has ground laid out to build on: houses that face their street, lamps along the kerbs, trees round squares and along wide
/// pavements, a sign where ways part. `every`: metres from one lamp to the next.
RoadSpots road_plots(Mem *m, const Ground *g, const RoadFeet of[ROAD_GOODS], double gap, double every, uint32_t seed);
