// Questions about the parts of a body: the gap between two of them (`fit`), what it is made of (`parts`), what differs left and right
// (`sym`) and what a camera sees of a part (`see`). In and out are told by winding numbers. The C of src/review/measure.rs, for a body
// without bones: `sweep` and `sizes` are refused of it as the Rust refuses them, and its girth, light, marks and swept wait for a figure.
#pragma once
#include "review/see.h"
#include "mesh/bvh.h"
#include "mesh/winding.h"
#include "stuff/doc.h"

static inline double measure_near(float x, double by) { return round((double)x * by) / by; }       // rounded so that it is said short
static inline double measure_mm(float x) { return measure_near(x * 1e3f, 10.); }
static inline double measure_cm(float x) { return measure_near(x * 100.f, 10.); }
const char *measure_text(Mem *m, double x);                     // as the Rust's {} has it
Tri3s measure_tris(Mem *m, const Mesh *s, const Ids *some);
Box3 measure_box(const Mesh *s, const Ids *tris);

/// One side of a question, ready to be asked.
typedef struct { Bvh tree; Winding round; BodySpots points; Ids tris; } MeasureSide;
MeasureSide measure_side(Mem *m, const Mesh *s, Ids tris, size_t points, unsigned threads);
MeasureSide measure_parts(Mem *m, const BodyOf *b, const Mesh *s, const Ids *parts, size_t points, unsigned threads);
/// How one thing lies on another, in metres; `least` below nothing is inside it. `sunk`: the share of its surface that is. `tris`: of each
/// at the closest or deepest place.
typedef struct { float least, median, most, sunk; V3 at; uint32_t tris[2]; } MeasureGap;
bool measure_gap(Mem *m, const MeasureSide *a, const MeasureSide *b, unsigned threads, MeasureGap *out);

/// Answers a question. NULL and `why`: what is wrong with it; NULL and no `why`: it asks none of these.
Doc *measure_ask(Mem *m, Star *star, const BodyOf *b, const Json *q, unsigned threads, const char **why);
