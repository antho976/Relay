// Painting by hand: strokes drawn along lines, dabs that cover a surface, paint and water that run down it, each laid on the skin as it stands there and
// over those before it, with the ridges of its hairs. Where they lie is found once for a model (lay.c); what a pixel has of them is looked up by where it
// is (hair.c). And numbers or colours given at places with all between them, and how near the next part is (between.c).
#pragma once
#include "stuff/punch.h"

/// A place of a stroke, which way out, how far along it is from its beginning, and half its width there, in metres.
typedef struct { V3 p, n; float along, half; } BrushKnot;
LIST(BrushKnot, BrushKnots);
/// `n` places from `from` on; a stroke that falls through the air is several, which share `each`. `long_`: all of it; `tone`: which colour.
typedef struct { uint32_t from, n; float long_, each, tone; uint32_t luck; bool begins, ends; } BrushStroke;
LIST(BrushStroke, BrushStrokes);
typedef struct {
    BrushKnots knots;
    BrushStrokes all;
    // Of each knot: its stroke. And the pieces, by the knot each begins at, that reach into a cube of the room: `start` of the next cube ends it.
    Ids whose, start, which;
    V3 lo;
    float cell;
    size_t many[3];
    float hair, soft, load, much, uneven;
    bool runs;
} BrushLaid;

/// What is handed in: as for punched marks; `much` answers for `on`, `tone` for which colour (NULL: each its own).
typedef struct { PunchOn on; void (*tone)(void *of, const PunchSpot *at, size_t n, float *out); const uint32_t *part; size_t parts; const Frame *frames; size_t many; } BrushOn;
const BrushLaid *brush_laid(Mem *m, const RStrokes *of, const BrushOn *on, Words *notes);

/// What a place has of them: how much is covered, how thick that lies, and of the uppermost few which they are, how far a hair strays there, and how much each is seen.
enum { BRUSH_TOP = 6 };
typedef struct { float paint, thick, each, along, stray[BRUSH_TOP], seen[BRUSH_TOP]; uint32_t of[BRUSH_TOP]; } BrushHas;
void brush_has(const BrushLaid *l, const Batch *b, BrushHas *out);
/// Between a palette's colours, evenly spread from 0 to 1.
V3 brush_tone(const D3s *colours, float t);
/// What colour they have there together: each its own of the palette; or, with `at`, what lies between those places at its middle.
V3 brush_colour(const BrushLaid *l, const BrushHas *h, const D3s *colours, const D3s *at, double sharp);

/// Between what is said at some places: each place has its own there, and elsewhere the nearer count for more, `sharp` (1 to 8) how much more. `of`: for
/// `many` places `each` numbers, one after another.
void brush_between(const D3s *at, const double *of, size_t many, size_t each, double sharp, V3s p, float *out);

/// How near another part's surface is: 1 at it, 0 from `r` off.
typedef struct { Bvh tree; Box3 box; uint32_t part; } BrushPart;
LIST(BrushPart, BrushParts);
BrushParts brush_parts(Mem *m, const Mesh *body, unsigned threads);
void brush_joint(const BrushParts *all, float r, const Batch *b, Floats out);
