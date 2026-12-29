// What lines laid on a land come to: ways between knots, where they go over water, how high they lie. Kept with the land (world/course.h),
// for the ground is shaped by them once, and their own model, their bridges and the town along them ask for the same ones afterwards.
#pragma once
#include "base/vec.h"

typedef enum { ROAD_ASPHALT, ROAD_STREET, ROAD_COBBLE, ROAD_LANE, ROAD_GRAVEL, ROAD_TRACK, ROAD_PATH, ROAD_RAIL, ROAD_WALL, ROAD_FENCE, ROAD_BANK, ROAD_SQUARE, ROAD_KINDS } RoadIs;
typedef enum { ROAD_NO_BRIDGE, ROAD_STONE, ROAD_WOOD, ROAD_BEAM, ROAD_TRUSS, ROAD_BRIDGES } RoadBridge;

/// Metres of a way that go over water or a gap.
typedef struct { float from, to; } RoadSpan;
LIST(RoadSpan, RoadSpans);
/// A way from one knot to the next, or to where it ends (`knot` -1): a place each `step` metres, how high its middle lies there and how much
/// it rises to its left a metre. Its own surface goes from `cut[0]` metres on to `cut[1]` before its end: what is left out there is the knot's, or where
/// there is none, as of a railway that branches off another, lies under that one.
typedef struct {
    V2s p;
    Floats z, bank;
    float step, half, walk, plots, high;    // half its width; the pavement beside it, the ground laid out to build on; of a wall, a fence, a bank
    uint32_t is, bridge, seed, of;          // `of`: which line of the recipe it is a piece of
    int32_t knot[2];
    float cut[2];
    RoadSpans over;
} RoadWay;
LIST(RoadWay, RoadWays);
/// Where ways meet, or a square: its middle, how its ground leans, and the ways that begin or end there, each as `way * 2 + end`, in turn from
/// the east round to the left. `rim`: a square's outline, to the left round; `half` is
/// then how far the ground round it is laid out to build on.
typedef struct { V3 at; V2 lean; uint32_t is; float half; Ids arms; V2s rim; } RoadKnot;
LIST(RoadKnot, RoadKnots);
typedef struct { RoadWays ways; RoadKnots knots; } RoadNet;
