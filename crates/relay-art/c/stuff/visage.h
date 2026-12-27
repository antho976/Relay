// The numbers of src/tex/visage.rs in C: paint for a face made from the cage, whose mesh carries where each of its points is on the usual
// head, so what is said once lies right on every face; and hairs drawn one by one. Its coats are made by c/stuff/looks.h.
#pragma once
#include "stuff/said.h"
#include "stuff/growth.h"
#include "tex/field.h"

/// The marks such a head's mesh has: its place on the usual head in centimetres, then what `Lip`, `Lid` and `Ear` are.
enum { VISAGE_MARKS = 6 };
extern const char *const visage_marks[VISAGE_MARKS];

typedef struct VisageStrokes VisageStrokes;
/// Hairs and moles, drawn before many threads ask for them. The Rust keeps the last 12 sets; here whoever paints keeps what it had drawn.
const VisageStrokes *visage_strokes(Mem *m, const RDrawn *d, const GrowthGround *g);
size_t visage_drawn(const VisageStrokes *s);                              // how many
float visage_stroke_at(const VisageStrokes *s, V3 q, float px);           // `px`: centimetres a pixel

/// `marks`: the numbers of each point by `visage_marks`, one empty where the mesh has none: then all is 0. `strokes` for VISAGE_DRAWN. `px`: metres.
void visage_run(const RVisage *v, const GrowthGround *g, const VisageStrokes *strokes, const Floats marks[VISAGE_MARKS], Rounds of, float px, Floats out);
