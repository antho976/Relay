// How the fine tiles lie on what is painted: the small picture of each painted set (PIC_GRAIN). What the tiles are, and what that picture says, is in tile.h.
//
// Handed in: how wood runs on a face (`GrainWood`: planks.h has one).
#pragma once
#include "paint/paint.h"
#include "stuff/tile.h"

// ---- painting it
/// How wood runs on a face, as `Stuffs.grain`: false where it is none.
typedef struct { const void *found; bool (*grain)(const void *found, uint32_t face, V3 at, V3 n, Grain *out); } GrainWood;
typedef struct { uint8_t by[3]; } GrainTurn;
LIST(GrainTurn, GrainTurns);
typedef struct { V2 a, b, c; } GrainCut;
LIST(GrainCut, GrainCuts);
/// How the grain lies on each piece of a layout. `turn`, by piece: along the part, along the piece, and as a machine would go over the
/// solid. `across`, by face: wood whose grain runs across the rest of its piece's. `close`, by piece: how much closer its pixels lie.
/// `end`, by face: how much the part's long way comes out there. `cuts`: where a smooth side was cut to be laid out.
typedef struct { GrainTurns turn; Flags across; Floats close, end; GrainCuts cuts; } GrainRuns;
/// `density`: the whole set's pixels a metre; `metres`: metres a pixel on each face.
GrainRuns grain_runs(Mem *m, const Mesh *mesh, const Layout *layout, Frames frames, GrainWood wood, float density, Floats metres);

/// What the coats leave at one looked-at pixel: up to two tiles, and how much of it is the first's.
typedef struct { uint8_t tile[2], much; } GrainMark;
LIST(GrainMark, GrainMarks);
typedef struct { uint8_t tile; float much; } GrainOf;
GrainMark grain_mark(const GrainOf *all, size_t n);
/// Which pixels are looked at: a quarter of them, four to a pixel of the small picture.
static inline bool grain_looked(size_t x) { return x % 4 % 2 == 1; }
/// The small picture of a set, four of its pixels to one: `marks` are of the looked-at pixels, half the side. `slot`: which material a
/// face wears; `large`: how large each was asked to be (1 for one that is not in it).
bool grain_compose(Mem *m, GrainMarks marks, Ids faces, size_t side, const GrainRuns *runs, Ids piece, Ids slot, Floats large, size_t margin, bool tile, unsigned threads, Bytes *out, Wrong *w);
