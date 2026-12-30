// What the files of c/beside share: a model as parts that can each be changed in a few ways, and the photographs it is held against.
#pragma once
#include "beside/beside.h"

/// A piece that hangs together, or a part of many: its own ways (the first the longest), its middle, half its size along each. `round`: as wide as deep across the first. `bent`: how far its
/// middle line leaves the straight, in shares of its length. `thick`: half as thick as its stuff is, where it is a rod. `low`, `high`: whether something hangs on that end.
typedef struct { uint32_t thing, part; V3 mid, ax[3]; float half[3], bent, thick, area; bool round, rod, low, high; } BesidePiece;
LIST(BesidePiece, BesidePieces);
enum { BESIDE_SLICES = 25, BESIDE_KNOTS = 6 };
/// How a piece goes along its first way: at each slice its middle across and how far it goes out from that; `knot`: where that turns: its ends, its widest and its narrowest places.
typedef struct { V3 mid[BESIDE_SLICES]; float out[BESIDE_SLICES]; float knot[BESIDE_KNOTS]; int8_t turn[BESIDE_KNOTS]; size_t knots; float bend; } BesideRun;
LIST(BesideRun, BesideRuns);
/// What is changed as one: a piece, or several that are alike (four legs). `name`: how it is called.
typedef struct { const char *name; Ids of; float area; bool many; } BesideThing;
LIST(BesideThing, BesideThings);
/// Two pieces that touch, and where.
typedef struct { uint32_t a, b; V3 at; } BesideTouch;
LIST(BesideTouch, BesideTouches);
/// `mesh`: light enough to be drawn hundreds of times; `piece`: of each point; `way`: out, at each point; `from`: a triangle of the model for each of its own. `reach`: half the size of all of it. `edges`: each edge once, four numbers: its
/// ends and the triangles on both sides, `UINT32_MAX` where there is none. `soft`: the pieces that have no edge of their own, a flame, smoke: nothing is measured by them and nothing said of them.
typedef struct { Mesh mesh; Ids piece, from; V3s way; BesidePieces pieces; BesideRuns runs; BesideThings things; BesideTouches touch; float reach; Ids edges; Flags soft; } BesideModel;
BesideModel differ_model(Mem *m, const BodyOf *b, const Mesh *s, unsigned threads);

typedef enum { SIDE_SIZED, SIDE_THICK, SIDE_KNOT, SIDE_SLID, SIDE_MOVED, SIDE_TURNED, SIDE_BENT, SIDE_WHOLE, SIDE_APART } BesideKind;
/// One way to change a thing. SIZED: along the ways in `axes` (bits), by a share; THICK: a rod's stuff, by a share; KNOT: as wide at `knot` and less and less to the ones beside it, by a share;
/// SLID: what is at `at` (0 to 1 along it) moved along it, by a share of its length, its ends where they are; MOVED: along `way`, metres; TURNED: about `way`, radians; BENT: towards `way`, at its
/// middle or its loose end by a share of its length; WHOLE: everything along `way`, by a share, its rods as thick as they are; APART: things that stand by themselves, further from each other along `way`, by a share, each as large as it is. `price`: how much better it has to be than a plainer one.
typedef struct { uint32_t thing; BesideKind kind; uint8_t axes, knot; float at, price; V3 way; } BesideChange;
LIST(BesideChange, BesideChanges);
/// How much of an outline round a place, `r` pixels about, the picture has an edge of its own right at.
float differ_plain(const ApartGround *g, const PhotoEdge *e, V2 at, float r);
/// Flame, smoke: a part that has no edge anywhere.
bool differ_airy(const BodyOf *b, uint32_t part);
/// How many things that do not touch each other the model is.
size_t differ_lots(Mem *m, const BesideModel *o);
/// Each of them, as they stand in `k`, turned about its own middle, radians, as large on a picture as before.
Mesh differ_tipped(Mem *m, const BesideModel *o, Mesh k, V3 about, V3 back, float by);
/// Where each piece goes when a thing is changed: of itself, or with which place of the thing (`with` its piece). `rides` by piece: 0 it is of the thing, 1 it is carried by where it touches it, 2 it stays.
typedef struct { Flags rides; V3s carried; V3 pivot; uint32_t first; } BesideRide;
BesideRide differ_ride(Mem *m, const BesideModel *o, const BesideChange *c);
/// How far a place of a piece goes when the change is one; all but a turn go by as much more as the change is more.
V3 differ_goes(const BesideModel *o, const BesideChange *c, const BesideRide *r, uint32_t piece, V3 p, V3 way);
/// How far it goes when the change is `by`.
V3 differ_gone(const BesideModel *o, const BesideChange *c, const BesideRide *r, uint32_t piece, V3 p, V3 way, float by);
/// All the ways there are to change it that one of these cameras could see; `back`: the way to each camera.
BesideChanges differ_ways(Mem *m, const BesideModel *o, const V3 *back, size_t n);
/// A change said, `by` how much the model has to change to be right.
void differ_say(Mem *m, const BesideModel *o, const BesideChange *c, float by, const V3 *right, float side, BesideFault *out);
