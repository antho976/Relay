// What the files that make a set share among themselves (set.c, moves.c, tiles.c, map.c).
#pragma once
#include "sheet2d/set.h"
#include "view/folder.h"

/// All of one set. What one picture needs on its way lives in a `Mem` of that step.
typedef struct {
    Mem *m;
    const AskTool *t;
    const char *rel, *name, *out;        // out: the .png of all of them
    const Json *said;                    // the ask without what is of the set alone
    const DeckAsk *a;
    bool fresh, relief, normals;         // relief: every picture with its shape; normals: that was asked for
    size_t size[2];                      // of one picture; 0: not said
    DeckTold told;
    DeckCells cells;
    DeckCels cels;                       // of pixel art, a cell each
    Notes findings, notes;
    size_t drawn;
    Doc *no;                             // why there is none
} DeckJob;
/// A thing of `of`: as c/ask takes it, and what it is called here.
/// `part`: of a doll, what of its figure this is: the body with nothing on, with all of it, or with one layer, which then lies on that body.
typedef enum { DOLL_NOT, DOLL_BODY, DOLL_ALL, DOLL_LAYER } DollPart;
typedef struct { const Json *is; const DeckOne *own; const char *name; bool figure; DollPart part; } DeckThing;
LIST(DeckThing, DeckThings);

bool deck_set_failed(DeckJob *j, const char *why);
DeckThings deck_set_things(DeckJob *j);
/// A recipe that was run; NULL for a file, or one that does not run, of which the first picture tells why.
const RRecipe *deck_set_recipe(DeckJob *j, const char *rel);
bool deck_set_said(const DeckJob *j, const char *k);
/// The ask of one picture: what was said for all, and this thing (NULL: none).
Doc *deck_set_ask(DeckJob *j, Mem *m, const DeckThing *of);
Doc *deck_set_thing(Mem *m, const DeckThing *of);                              // as an object, to be added to
const Json *deck_set_written(Mem *m, const Doc *d);
/// doll.c: of each figure its body, all of it and each of its layers, in this order; empty: it failed.
DeckThings deck_set_worn(DeckJob *j, const DeckThings *figures);
/// Of a layer's every pixel: 0 it is not there, 1 it is, 2 it is what is seen there of all that is worn, 3 it is far behind that.
LIST(uint8_t, DollSeen);
LIST(DollSeen, DollSeens);
/// Which layer lies on which, by what is seen where two of them are: `over`: n times n, how often the one is seen and not the other.
typedef struct { DeckNames names; Floats over; size_t seen; } DollOrder;
DollOrder deck_doll_order(Mem *m, const DeckThings *all);
/// `from`: the first of those of this figure.
void deck_doll_counts(DollOrder *o, const DollSeens *on, size_t from);
/// Where the layer `x`, though it goes over another, is far behind it: the back of a trouser's hem about a boot. That is not to be laid on it.
Flags deck_doll_inside(Mem *m, const DollSeens *on, size_t x);
/// Puts the clips told in the order they lie in, from the body up, and tells it.
void deck_doll_ordered(DeckJob *j, const DollOrder *o);
void deck_set_num(Mem *m, Doc *d, const char *k, double x);
void deck_set_nums(Mem *m, Doc *d, const char *k, const float *x, size_t n);
/// Light from the left above, the same from wherever a tile or a sprite is looked at, so that they go together.
void deck_set_sun(DeckJob *j, Mem *m, Doc *ask, float turn);
/// The camera of a flat view whose `pivot` (pixels of a picture `size`) is the world's origin.
void deck_set_flat(Mem *m, Doc *ask, float turn, float tilt, const size_t size[2], const float pivot[2], float metre);

/// What would be in a picture, of each of its moments; it goes with `m`.
/// `marks`: each thing there is, where it was put and how far it reaches; what is there many times is one.
typedef struct { const char *name; V3 at, lo, hi; size_t many; } DeckMark;
LIST(DeckMark, DeckMarks);
typedef struct { V3s points; size_t moments; DrawClips clips; bool body; DeckMarks marks; } DeckSeen;
bool deck_set_seen(DeckJob *j, Mem *m, Doc *ask, DeckSeen *out);
/// One picture asked for and read again: `by` times as large as it is wanted. `depth`: metres from its nearest to its farthest.
typedef struct { Print pic, normal, depth; float deep; const Json *answer; } DeckDrawn;
bool deck_set_drawn(DeckJob *j, Mem *m, Doc *ask, size_t by, const char *called, const char *shown, DeckDrawn *out);
/// A finished cell put to the set. `d`: `by` times as large, its lines not drawn yet.
void deck_set_cell(DeckJob *j, Mem *m, DeckDrawn *d, size_t by, const DeckOne *own, const char *name, const char *clip, uint32_t frame, const float pivot[2]);
size_t deck_set_by(const DeckJob *j, size_t long_);
void deck_set_note(DeckJob *j, Notes *l, const char *what);
/// ground.c: of each pair of grounds the fourteen tiles between them. `ones`: every ground with where in the cells it begins, `parts` by `parts` of them.
typedef struct { const char *of, *name; uint32_t parts; size_t first; } DeckGround;
LIST(DeckGround, DeckGrounds);
bool deck_set_blends(DeckJob *j, const DeckGrounds *ones, const float step[2][2], const long at[2]);
/// Whether the middle of a pixel is on the ground of a cell, `at` past its picture's corner.
bool deck_set_on(const DeckJob *j, long x, long y);
Print deck_set_part(Mem *m, const Print *p, size_t x, size_t y, size_t w, size_t h);

bool deck_set_moves(DeckJob *j);              // moves.c
bool deck_set_tiles(DeckJob *j);              // tiles.c
bool deck_set_map(DeckJob *j);                 // map.c
