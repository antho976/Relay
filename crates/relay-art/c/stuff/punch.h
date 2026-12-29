// Many small marks on a surface: punched rings and scales, chisel cuts, pits, stamped outlines, each laid on the skin as it stands there, thousands at once.
// Where they lie is found once for a model; what a pixel has of them is looked up by where it is.
#pragma once
#include "stuff/said.h"
#include "paint/paint.h"

/// One: its place, the way it points, across it and out; half as long and wide as it is; how deep, 0 to 1; its own number.
typedef struct { V3 at, u, v, n; float a, b, deep, each; } PunchMark;
LIST(PunchMark, PunchMarks);
LIST(V2s, PunchLoops);
typedef struct {
    PunchMarks all;
    // Those of a cube of the room: `start` of the next one ends it.
    Ids start, which;
    V3 lo;
    float cell, reach;                      // `reach`: how far from its middle any has something
    size_t many[3];
    RPunchShape shape;
    PunchLoops loops;
    float wide, gap, soft;
} PunchLaid;

/// What is handed in to lay them. `much`: what `on` is at some places of the body; `uses`: which of its faces wear them, none for all.
typedef struct { V3 p, n; uint32_t tri; float w[3]; } PunchSpot;
LIST(PunchSpot, PunchSpots);
typedef struct {
    const Painting *p;
    const Laid *line;                       // NULL for none
    Flags uses;
    void *of;
    void (*much)(void *of, const PunchSpot *at, size_t n, float *out);        // NULL for none
} PunchOn;
/// `notes`: what an agent is to be told of them.
const PunchLaid *punch_laid(Mem *m, const RPunches *of, const PunchOn *on, Words *notes);
void punch_run(const PunchLaid *l, RPunchIs is, const Batch *b, Floats out);
/// What an outline drawn on a photograph shows: 1 within it, 0 on what that lens does not see. `tree`: NULL where nothing stands before anything.
void punch_seen(const RFieldSeen *of, const Bvh *tree, const Batch *b, Floats out);
