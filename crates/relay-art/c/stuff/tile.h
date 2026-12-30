// src/tex/grain.rs in C: the last millimetre. A library of fine tiles drawn by code, the same bytes always, and for each painted set
// one small picture (PIC_GRAIN) that says which of them lies where and which way its grain runs. A pixel of that is four bytes:
//   red    a tile's number (six bits), over them the two high bits of the size step
//   green  the number of the tile that lies over the first, and the step's two low bits
//   blue   the way the grain runs, 0 to 255 over half a turn, from u towards v (v goes down)
//   alpha  255 where only the first lies, 1 where only the other
// 0 is no tile. The step `s` is how much closer the pixels lie here than in the whole set, times how large the stuff was asked to be:
// 2 to the ((s - 8) / 4).
#pragma once
#include "file/json.h"
#include "file/png.h"
#include "mesh/mesh.h"
#include "stuff/plot.h"

enum { GRAIN_TILES = 57, GRAIN_COPIES = 10, GRAIN_OWN = 62, GRAIN_OWNS = 2 };       // from number GRAIN_OWN on: a file's own (GrainLaid.own)
/// Said in every file that uses the tiles; one more when any of them is drawn otherwise. One that names none past GRAIN_FIRST says GRAIN_OLDER: those are as they were.
#define GRAIN_LIBRARY 10u
#define GRAIN_OLDER 9u
#define GRAIN_FIRST 53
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
/// its roughness; 128 is nothing. `size`: metres along the grain and across. `lost`: how much of its leaning each copy no longer has: the mean square, both ways together.
typedef struct { float size[2]; const Rgba *copies[GRAIN_COPIES]; float lost[GRAIN_COPIES]; } GrainDrawn;
/// Those drawn so far. One for a program; asked by as many threads as like to.
typedef struct { pthread_mutex_t lock; Mem mem; GrainDrawn tiles[GRAIN_TILES]; } GrainShelf;
void grain_open(GrainShelf *s);
void grain_close(GrainShelf *s);
/// Draws those of `which` (a bit each, by number) that are not yet, side by side.
void grain_ready(GrainShelf *s, uint64_t which, unsigned threads);
/// One of them, drawn if it was not; NULL when there is none of that number.
const GrainDrawn *grain_drawn(GrainShelf *s, uint32_t number);
/// A picture of somebody's own as a tile: PLOT x PLOT pixels as the first copy has them, so many metres along and across. `px` stays in use.
GrainDrawn grain_given(Mem *m, const Rgba *px, const float size[2]);
/// The same out of a PNG of PLOT x PLOT with four bytes a pixel; false: it is none.
bool grain_read(Mem *m, const void *png, size_t n, const float size[2], GrainDrawn *out);
/// Drawn into `m`, whatever is there already.
GrainDrawn grain_draw(Mem *m, uint32_t number);
bool grain_png(Mem *m, const GrainDrawn *d, Bytes *out, Wrong *w);

// ---- as they lie on one set
/// What they add at a place: how far the surface leans, in the frame of its normal map (green up), what its colour is multiplied
/// by, and what goes on its roughness. Then the two that lie there, how much of the second, and how near it is seen.
/// `spread`: the mean square of the leaning that is too fine to be seen from here, for the roughness to have (only of a set that `rests`).
typedef struct { float lean[2], tone, rough; uint8_t is[2]; float over, near, spread; } GrainFine;
float grain_share(const GrainFine *f, uint8_t of);
/// `second`: the tiles lie by a second set of UVs, which is in metres and straight along the cloth, and not by the set's own (`metres`: of the tile to one of it); their leaning is then in the frame
/// of that one. `rests`: what is too fine to be seen goes to the roughness, and a smaller copy is
/// looked at from twice as far: many rays go through a pixel. `own`: the file's own tiles, GRAIN_OWN and on.
typedef struct { size_t side; Rgbas px; float metres, strength; const GrainDrawn *tiles[64]; bool second, rests; GrainDrawn own[GRAIN_OWNS]; } GrainLaid;
/// From the set's picture; the tiles it names are drawn. False: it is no such picture.
bool grain_laid(Mem *m, GrainShelf *s, const void *png, size_t n, float metres, float strength, unsigned threads, GrainLaid *out);
/// The number of the tile that lies at a place; where that is one of `coats` (a bit each) what is under it; 0 for none.
/// A tile of the file's own, drawn (grain_given), 0 or 1; `l` stays where it is from then on.
void grain_owned(GrainLaid *l, int which, GrainDrawn d);
uint8_t grain_number_at(const GrainLaid *l, V2 uv, uint64_t coats);
/// What is added at a place seen by a pixel `wide` metres across; false for nothing. `by`: where it is on the second set (v down as `uv`), or NULL.
bool grain_at(const GrainLaid *l, V2 uv, const V2 *by, float wide, GrainFine *out);
/// The library a set asks for, by the tiles its picture names.
uint32_t grain_library_of(const void *png, size_t n);
/// What has to be said beside the picture: {"metres", "strength", "library"}.
void grain_words(JsonOut *o, float metres, float strength, uint32_t library);
/// The picture as a file of its own, with its words in it; one that is none is left as it is.
bool grain_file(Mem *m, const void *png, size_t n, float metres, float strength, Bytes *out, Wrong *w);

// ---- as files, for a game
/// All of them as one DDS, each with its smaller copies, one after another.
void grain_array(Mem *m, GrainShelf *s, unsigned threads, Bytes *out);
/// What is in it, as the list beside it says (indented); and the name of a tile's own picture.
void grain_list(Mem *m, GrainShelf *shelf, Bytes *out);
void grain_png_name(size_t number, char to[64]);
