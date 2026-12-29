// What lies within the outline: the model as clay beside the photograph, by the photograph's own camera. How many of the photograph's lines (edges, creases,
// folds, eyes) the model has where they lie, on the whole and place by place; and the few places one has to look at close up, a head or a face first.
#pragma once
#include "photo/in.h"

/// The model in one grey, with its relief and without its paint: only what is form.
BodyOf photo_clay(Mem *m, const BodyOf *b);
/// One photograph's: a ground of its own size `w` by `h` (the subject about 400 pixels wide were it a square), `by` pixels of it a pixel of the stage's. `alike`: the lines both have, -1 to 1:
/// 0 for things that have nothing to do with each other, about .5 for a good likeness, never near 1; `is` false where the photograph shows no lines at all.
/// `much`: how much goes on round a pixel of the photograph; `like`: how alike the lines round it are; `side`: how wide a close-up is.
typedef struct { bool is; size_t w, h; float by, alike, side; Flags on, both; Floats much, like; } PhotoInner;
/// `clay`: photo_clay's.
PhotoInner photo_inner(Mem *m, const BodyOf *clay, const Mesh *s, const PhotoStage *g, unsigned threads);
/// A place to look at close up: which photograph's, its box in the stage's pixels (left, top, right, bottom), how alike the lines in it are, and its middle on the model.
typedef struct { size_t shot; float box[4], alike; V3 at; uint32_t tri; } PhotoClose;
LIST(PhotoClose, PhotoCloses);
typedef struct { const PhotoStage *stage; const PhotoInner *inner; } PhotoShown;
/// The first is where most is going on, high up rather than low down: a head, a face. Then where most of what is going on is not alike, each in another photograph
/// or at another place of the model. `most_`: how many.
PhotoCloses photo_closest(Mem *m, const PhotoShown *all, size_t n, size_t most_);
/// One of them as it is drawn: the photograph there, the model lit as that is (`lit`; in greys where the photograph is, `grey`), and the model as clay.
typedef struct { char letter; const char *head; PhotoStage stage; SeePhoto clay; bool lit, grey; } PhotoCell;
LIST(PhotoCell, PhotoCells);
/// Below what `over` shows: the first across the whole width, the others beside each other.
SeePaper photo_cells(Mem *m, const SeePaper *over, const PhotoCells *cells);
/// How large a cell's pictures are.
#define PHOTO_FIRST 400
#define PHOTO_NEXT 300
