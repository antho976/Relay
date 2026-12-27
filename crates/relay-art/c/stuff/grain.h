// src/tex/grain.rs in C: the last millimetre. A library of fine tiles drawn by code, the same bytes always, and for each painted set
// one small picture (PIC_GRAIN) that says which of them lies where and which way its grain runs. A pixel of that is four bytes:
//   red    a tile's number (six bits), over them the two high bits of the size step
//   green  the number of the tile that lies over the first, and the step's two low bits
//   blue   the way the grain runs, 0 to 255 over half a turn, from u towards v (v goes down)
//   alpha  255 where only the first lies, 1 where only the other
// 0 is no tile. The step `s` is how much closer the pixels lie here than in the whole set, times how large the stuff was asked to be:
// 2 to the ((s - 8) / 4).
//
// Handed in: how wood runs on a face (`GrainWood`: planks.h has one).
#pragma once
#include "file/json.h"
#include "file/png.h"
#include "paint/paint.h"
#include "stuff/plot.h"

enum { GRAIN_TILES = 53, GRAIN_COPIES = 10 };
/// Said in every file that uses the tiles; one more when any of them is drawn otherwise.
#define GRAIN_LIBRARY 9u
/// A pixel wider than this, in metres, sees nothing of any tile.
#define GRAIN_LOST 0.006f

/// Which way a tile's grain is laid: along the part, as wood grows; along the piece it is cut from; it has none.
typedef enum { GRAIN_PART, GRAIN_PIECE, GRAIN_ANY } GrainRun;
/// `size`: millimetres of its picture, along the grain and across it.
typedef struct { const char *name; float size[2]; GrainRun run; void (*draw)(Plot *p); } GrainTile;
extern const GrainTile grain_tiles[GRAIN_TILES];
/// The number of a tile by its name, 0 for "none"; -1: there is no such tile.
int grain_number(const char *name);

/// A tile drawn, and each half as large down to one pixel. Red and green lean the surface (green up), blue is its tone and alpha
/// its roughness; 128 is nothing. `size`: metres along the grain and across.
typedef struct { float size[2]; const Rgba *copies[GRAIN_COPIES]; } GrainDrawn;
/// Those drawn so far. One for a program; asked by as many threads as like to.
typedef struct { pthread_mutex_t lock; Mem mem; GrainDrawn tiles[GRAIN_TILES]; } GrainShelf;
void grain_open(GrainShelf *s);
void grain_close(GrainShelf *s);
/// Draws those of `which` (a bit each, by number) that are not yet, side by side.
void grain_ready(GrainShelf *s, uint64_t which, unsigned threads);
/// One of them, drawn if it was not; NULL when there is none of that number.
const GrainDrawn *grain_drawn(GrainShelf *s, uint32_t number);
/// Drawn into `m`, whatever is there already.
GrainDrawn grain_draw(Mem *m, uint32_t number);
bool grain_png(Mem *m, const GrainDrawn *d, Bytes *out, Wrong *w);

// ---- as they lie on one set
/// What they add at a place: how far the surface leans, in the frame of its normal map (green up), what its colour is multiplied
/// by, and what goes on its roughness. Then the two that lie there, how much of the second, and how near it is seen.
typedef struct { float lean[2], tone, rough; uint8_t is[2]; float over, near; } GrainFine;
float grain_share(const GrainFine *f, uint8_t of);
typedef struct { size_t side; Rgbas px; float metres, strength; const GrainDrawn *tiles[64]; } GrainLaid;
/// From the set's picture; the tiles it names are drawn. False: it is no such picture.
bool grain_laid(Mem *m, GrainShelf *s, const void *png, size_t n, float metres, float strength, unsigned threads, GrainLaid *out);
/// The number of the tile that lies at a place; where that is one of `coats` (a bit each) what is under it; 0 for none.
uint8_t grain_number_at(const GrainLaid *l, V2 uv, uint64_t coats);
/// What is added at a place seen by a pixel `wide` metres across; false for nothing.
bool grain_at(const GrainLaid *l, V2 uv, float wide, GrainFine *out);
/// What has to be said beside the picture: {"metres", "strength", "library"}.
void grain_words(JsonOut *o, float metres, float strength);
/// The picture as a file of its own, with its words in it; one that is none is left as it is.
bool grain_file(Mem *m, const void *png, size_t n, float metres, float strength, Bytes *out, Wrong *w);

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

// ---- as files, for a game
/// All of them as one DDS, each with its smaller copies, one after another.
void grain_array(Mem *m, GrainShelf *s, unsigned threads, Bytes *out);
/// What is in it, as the list beside it says (indented); and the name of a tile's own picture.
void grain_list(Mem *m, Bytes *out);
void grain_png_name(size_t number, char to[64]);
