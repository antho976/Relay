// Hair by its shape: lines side by side as a maker drew them, root first, and the hair that lies between them as one body: a fringe, one side of a head, a
// mane; with its last line on its first one a round tress, a tail. Where it goes is the maker's; what is done here is how strips lie on it so that they
// are seen as one mass: a closed body under them, strips bent over it right across, in layers, all lit as the body is, their ends in single hairs.
#pragma once
#include "groom/abc.h"
#include "mesh/mesh.h"

/// One of them: `lines` lines of `points` points from `first` on, the first of them the `nth` of all. ends: 1 runs out in fine tips, 0 is shut to its end, as what is tied or plaited.
/// lock: how wide the broad waves in it are, metres, below 0 by itself, 0 none. fly: single hairs that stand off it, 1 the usual. wide: a hair of it.
typedef struct { size_t first, nth, lines, points; float ends, lock, fly, wide; } GroomSwath;
LIST(GroomSwath, GroomSwaths);
/// at: all their points, metres, Z up; root, tip: a colour a line, linear.
typedef struct { GroomSwaths of; V3s at, root, tip; } GroomSwathed;
typedef struct { size_t tris, strands; uint32_t seed; float vary; bool hairs; unsigned threads; } GroomSwathWith;
/// The strips: uv and n by corner, pictures `side` wide and `high` high (color 4 a pixel, the others 3), the hairs where they are wanted: as of locks.h.
/// asks: how many triangles it wants, where those it may have leave corners in its bends or its body bare; else 0. crossed: the first whose lines change places, or run against
/// each other (backward), and where; its number or SIZE_MAX.
typedef struct {
    size_t many, side, high, asks, crossed; bool backward; V3 where;
    GroomBunch hairs;
    V3s at, n; V2s uv; Tris tris;
    Flags color, normal, orm;
} GroomSwathes;
void groom_swathes(Mem *m, const GroomSwathed *o, const Mesh *skin, const GroomSwathWith *with, GroomSwathes *out);
