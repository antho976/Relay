// A flat sheet cut to drawn outlines, its triangles even and with edges exactly along every line that was drawn on it.
#pragma once
#include "base/vec.h"

enum { SHEET_CLOSED = 1, SHEET_RIM = 2 };             // of a line: its end goes on to its beginning; it bounds the sheet (one within another is a hole)
typedef struct {
    D2s at; Ids first; Flags is;                      // the lines one behind another; where each begins, and the end of all; what each is
    double cell;                                      // how long an edge is at most, about
    double turn;                                      // by how much one edge along a bend turns from the last, radians
    size_t most;                                      // points, and no sheet that would have more
    D2 lo, hi; size_t across, up; const double *metric;       // how long a way is there: x x E + 2 x y F + y y G, at across * up places from lo to hi, row by row
} SheetAsk;
typedef struct { D2s at; Tris tris; Edges edges; Ids of; D2 where; } SheetCut;       // edges along lines, and which line each is of. The triangles run counter-clockwise. where: of two lines that lie over each other
/// NULL, or why not.
const char *delaunay_sheet(Mem *mem, const SheetAsk *ask, SheetCut *out);
