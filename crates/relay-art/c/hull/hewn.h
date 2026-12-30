// A first rough shape from pictures of a thing (`solid.pictures`): its outline in each is cut from all others, what lies between two of them is rounded
// as their outlines allow, and of one picture alone it is puffed up from its outline. Two steps:
//   seen.c   reads pictures while a recipe runs: outlines, where each camera stood, which two tell the form, what no picture tells. What comes of it is
//            an RHewn, which holds all there is to know: the pictures are not read again.
//   made.c   the body of an RHewn, closed, in some tenths of a second.
// Metres, Z up; the front looks to -Y; it stands on z = 0 with its middle over the origin, unless its cameras are given.
#pragma once
#include "recipe/recipe.h"
#include "solid/net.h"

/// One picture as it is asked: a file's bytes; `says`: what the agent says of it (turn, tilt, lens, box, polygon), or NULL. `has`: the camera is known: `eye`, as RHewnView has it, but for its loops; `lo` to `hi` are the places of the thing that were named on it then, both the same where there are none.
typedef struct { const char *name, *path; const void *file; size_t n; const Json *says; bool has; RHewnView eye; D3 lo, hi; } HewnPic;
LIST(HewnPic, HewnPics);
/// `size`: how wide (x), long (y) and high (z) it is, 0 where that is not said. `mirror`: 1 its left is its right, 0 it is not, -1 look. `round`: 0 cut square to 1 oval, below 0: as the pictures have
/// it. `deep`: how deep it is where one picture does not tell, 0 for as deep as thick. `fine`: metres between points, 0 as suits it.
typedef struct { HewnPics pics; double size[3]; int mirror; double round, deep, fine; } HewnAsk;
LIST(const char *, HewnNotes);
/// `size`: what came of it. `litres`: about how much is in it. `notes`: what was found, what is guessed and what does not fit, in plain words, a line each.
typedef struct { double size[3], litres; HewnNotes notes; } HewnSaid;
enum { HEWN_MOST = 12 };                    // pictures
bool hewn_seen(Mem *m, const HewnAsk *a, unsigned threads, RHewn *out, HewnSaid *said, const char **why);
Why hewn_made(Mem *m, const RHewn *h, unsigned threads, Mesh *out);
/// Whether one from outside can be made at all: `why` says what is wrong with it.
Why hewn_wrong(const RHewn *h);
