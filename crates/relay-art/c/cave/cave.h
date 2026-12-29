// Closed places one walks into: caves, mines and built dungeons. All of a cave is one field, how deep in the rock a place lies; its pieces are cut
// out of that one after another, and those that meet have the very same points where they do, near by and far away.
//
//   CavernPlan plan = cavern_plan(m, &cave);          // its ways as beads, its rooms, where each piece is
//   why = cavern_mesh(m, &cave, part, level, needs, &mesh);
//
// Lengths are metres, z is up, a floor's height is where one stands.
#pragma once
#include "world/built.h"

/// A place on a way: the middle of its floor, half its width, its height; how far on its way it is.
typedef struct { V3 at; float half, high, run; } Bead;
LIST(Bead, Beads);
/// `from`, `to`: whether it comes out into the open there. `n` beads from `first` on.
typedef struct { size_t first, n; bool from, to; } CavernWay;
LIST(CavernWay, CavernWays);
/// A room: the middle of its floor, how far round, how high; how wide a hole goes up to the sky from where; where its pool is, and how far round.
typedef struct { V3 at; float r, high, sky; V2 hole; V2 pool; float wet; } CavernRoom;
LIST(CavernRoom, CavernRooms);
/// An end in the open: where, and which way is out.
typedef struct { V3 at; V2 out; float half, high; } CavernMouth;
LIST(CavernMouth, CavernMouths);
/// How far out of a mouth a place is, less than 0 within it; far off from it, far within.
static inline float cavern_out(const CavernMouth *a, V3 q) { const float x = q.c[0] - a->at.c[0], y = q.c[1] - a->at.c[1]; return hypotf(x, y) < 16.f && fabsf(q.c[2] - a->at.c[2]) < 12.f ? x * a->out.c[0] + y * a->out.c[1] : -1e9f; }
/// Which piece a place belongs to: the one whose seat is nearest, a room's by so much nearer as it is wide.
typedef struct { V3 at; float r; } CavernSeat;
LIST(CavernSeat, CavernSeats);
typedef struct { bool mine; float rough, cell; uint32_t seed; Beads beads; CavernWays ways; CavernRooms rooms; CavernMouths mouths; CavernSeats seats; } CavernPlan;
CavernPlan cavern_plan(Mem *m, const RCave *c);
size_t cavern_seat(const CavernPlan *p, V3 at);

// ---- rock.c: the field
/// What of a plan is near a box, for asking of places in it.
typedef struct { const CavernPlan *of; Beads beads; Ids way; CavernRooms rooms; CavernMouths mouths; bool plain; } CavernNear;
CavernNear cavern_near(Mem *m, const CavernPlan *p, V3 lo, V3 hi);
/// How deep in the rock a place is: under 0 it is in the open. As it was drawn, and as it is with all its breaks.
float cavern_deep(const CavernNear *n, V3 p);
float cavern_floor(const CavernNear *n, V3 p, float down);       // the height of the floor under a place, no more than `down` under it; -FLT_MAX: none
float cavern_roof(const CavernNear *n, V3 p, float up);          // FLT_MAX: none
float cavern_way(const CavernNear *n, V3 p);                     // how far a place is from the middle of the nearest way, on the map

/// How one gets on in it, asked of the field along its ways: the least height and width, where, the steepest stretch, and the ends that lead nowhere.
typedef struct { float high, wide, steep; V3 low, narrow, steepest; V3s ends; float length, drop; } CavernTold;
CavernTold cavern_told(Mem *m, const CavernPlan *p);

// ---- what stands and hangs in it
enum { CAVERN_ROCK, CAVERN_DRIP, CAVERN_WOOD, CAVERN_IRON, CAVERN_GLASS, CAVERN_LAMP, CAVERN_WATER, CAVERN_PARTS };
extern const char *const cavern_mats[CAVERN_PARTS + 1];          // what each part is of. The water is all of a cave's, whichever piece is asked
Why cavern_mesh(Mem *m, const RCave *c, uint8_t part, uint8_t level, const WorldNeeds *needs, Mesh *out);

/// Where a piece lies: what of the cave has it for its nearest seat, and some more. False: it has nothing.
bool cavern_box(const CavernPlan *p, size_t piece, V3 *lo, V3 *hi);
// drip.c
bool cavern_dripping(Mem *m, const CavernPlan *p, const RCave *c, size_t piece);        // whether a piece has any dripstone
Mesh cavern_drip(Mem *m, const CavernPlan *p, const RCave *c, size_t piece, uint8_t level), cavern_water(Mem *m, const CavernPlan *p, const RCave *c, uint8_t level);

Mesh cavern_sheet(Mem *m, V3s at, Tris tris);                     // still water of these triangles
// mine.c
#define CAVERN_HOOK 0.23                                        // from a lantern's hook down to its flame
uint32_t cavern_timbered(Mem *m, const CavernPlan *p, const RCave *c, size_t piece, V3s *lamps, V3s *ways);     // which of its parts a piece has, a bit each; where its lamps' flames are, and which way the light goes
Mesh cavern_timber(Mem *m, const CavernPlan *p, const RCave *c, size_t piece, uint8_t part, uint8_t level);

// ---- crypt.c: the bays of a dungeon
enum { CRYPT_PARTS = 6 };
extern const char *const crypt_mats[CRYPT_PARTS];
Mesh crypt_mesh(Mem *m, const RCrypt *c, uint8_t part, uint8_t level);
uint32_t crypt_parts(Text what);                                 // which of them a piece has, a bit each; 0: there is no such piece
