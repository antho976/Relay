// What lies within an outline, held against a model seen by a camera: which way the lines run there (edges, creases, openings, borders of colour),
// place by place, never how light or what colour it is. A thing seen from behind has nearly the mirrored outline it has from the front; within,
// it has other lines.
#pragma once
#include "review/see.h"
#include "review/cut.h"

/// A photograph's side of it: the part of the picture its subject is in (`box`, in shares of it), made small; at each pixel how strongly and which way it changes.
/// `near`: where anything there is could tell on what is compared, a few pixels about. `tells`: how much there is within that could tell anything, 0 to 1: next to nothing of a pipe, nearly all of a head.
typedef struct { size_t w, h; float box[4]; Flags on, near; V3s runs; float tells; } PhotoWithin;
PhotoWithin photo_within(Mem *m, const CutOf *cut, const Rgbas *px, unsigned threads);
/// How alike the lines are, -1 to 1: about .1 for two things that have nothing to do with each other, .4 and more for the same thing seen from the same side.
/// `s`: the model as it stands; `eye`: of the whole picture.
float photo_alike(const PhotoWithin *p, const BodyOf *b, const Mesh *s, const Eye *eye, unsigned threads);
