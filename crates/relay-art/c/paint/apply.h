// The way through of src/tex/mod.rs in C: a finished model laid out, read from its detailed one, painted, and the pictures as files. What was
// found out for one painting is kept for the next (`SheetKept`), in memory and on the disk.
//
// Handed in: the parts above (`Stuffs`), and what makes the detailed model or the whole paint when they are needed.
// Not here: the pictures inside a .glb (Maps::put), and waiting for memory another call is using (src/mem.rs).
#pragma once
#include "paint/paint.h"
#include "paint/shelf.h"

/// Told to be made only when it is needed: not for pictures that are kept. NULL, or why it could not be.
typedef struct { void *of; const char *(*make)(void *of, Mem *m, Mesh *mesh, Words *names); ShelfKey key; } SheetLater;
/// The detailed model: the parts that are the game's own come first, `own` of them, and `names` begin with the model's. With `later`,
/// whose `key` is of all it is made from, `mesh` and `names` are not looked at.
typedef struct { const Mesh *mesh; Words names; uint32_t own; const SheetLater *later; HighWays ways; } SheetHigh;
/// `real` makes the paint with all that is found on the mesh, when it is needed, if `t` has that by name alone; or NULL.
typedef struct { const Sheet *t; void *of; const char *(*real)(void *of, Mem *m, Sheet *out); } SheetPaint;

/// The last bakes, noise, paintings and detailed model, for the next call to start from. Calls side by side may share one: each takes what it
/// needs out of it and puts it back.
typedef struct SheetKept SheetKept;
/// `shelf`: the disk, or NULL. It lives as long.
SheetKept *sheet_kept_new(Shelf *shelf);
void sheet_kept_done(SheetKept *k);
/// Another model comes next: what was found of those painted so far goes, but for the little of small ones. All of it is on the disk but the patterns.
void sheet_kept_shed(SheetKept *k);

/// The surface under every pixel of one set's pictures: its place and way (of the detailed model), its part and its material among `names`; `mat` is -1
/// where there is none. And the light mesh's triangles with their places in the picture, v up.
typedef struct { const char *set; uint32_t side; V3s p, n; struct { int16_t *p; size_t n, cap; } part, mat; Words names; Tri3s tri; V2s uv; } SheetTexel;
LIST(SheetTexel, SheetTexelList);
/// Asked for, nothing is painted: `sheet_apply` fills it, by `m`, and says SHEET_TEXELS.
typedef struct { Mem *m; SheetTexelList of; } SheetTexels;
extern const char SHEET_TEXELS[];

/// What every call is given.
typedef struct { const Stuffs *stuffs; SheetKept *kept; const _Atomic bool *stop; unsigned threads; SheetTexels *texels; } SheetWith;
/// Lays the mesh out, bakes `high` (or NULL) onto it and paints it: its layers and `mats` are changed, `out` are the pictures. `shade`: how
/// far off a thing still darkens a place, in metres. NULL, or why not, and then nothing is changed.
const char *sheet_apply(Mem *m, const char *name, Mesh *mesh, Words *mats, const SheetHigh *high, SheetPaint paint, double shade, const SheetWith *with, Maps *out);
/// A repeating picture made; false when it was stopped.
bool sheet_tile(Mem *m, const TileAsk *t, const SheetWith *with, Maps *out);

/// With a size chosen for a model seen close: 1,000 pixels a metre for a block of stone, more for what is held.
Sheet sheet_sized(const Sheet *t, const Mesh *mesh);
/// The same on small pictures, for a draft that asked for it; false when it is as small as that.
bool sheet_small(Mem *m, const Sheet *t, Sheet *out);
/// The same on the smallest pictures that hold a pixel for each of a picture `shown` long with all of the mesh in it; false where that is no
/// smaller.
bool sheet_enough(Mem *m, const Sheet *t, const Mesh *mesh, Words names, Sheet *out);

/// A file to write beside a model: its name's end, and its bytes.
typedef struct { const char *end; Bytes b; } SheetFile;
LIST(SheetFile, SheetFiles);
/// The picture of the fine tiles as a file of its own (stuff/grain.h, `grain_file`); NULL to leave it out.
typedef bool (*SheetGrain)(Mem *m, const void *png, size_t n, float metres, float strength, Bytes *out, Wrong *w);
/// The files to write beside a model, green turned as asked; Godot reads only green up.
SheetFiles sheet_beside(Mem *m, const Maps *maps, bool godot, SheetGrain grain, unsigned threads);
