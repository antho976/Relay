// Sculpting: src/sculpt in C. What takes away or puts on is done on a grid of distances (grid.c), what only moves the skin at its
// points (net.c); each leaves marks for the paint to read.
#pragma once
#include "solid/solid.h"
#include "solid/net.h"

struct Field;                               // tex/field.h
typedef struct { const char *name; const struct Field *by; } StepMark;
LIST(StepMark, StepMarks);
typedef enum { STEP_PUSH, STEP_MARK, STEP_WORN, STEP_CHIPS, STEP_SNAP, STEP_DRIPS, STEP_TOOLED, STEP_PITS, STEP_CRACKS, STEP_DENTS, STEP_WEATHER } StepIs;
typedef enum { WEATHER_STONE, WEATHER_WOOD, WEATHER_METAL, WEATHER_CLAY } WeatherOf;      // whatever is none of the others is stone
/// A number a recipe may leave out: then it goes by the size of the body.
typedef struct { bool has; double x; } Maybe;
/// One thing sculpted. What a kind does not name is not read.
typedef struct {
    StepIs is;
    uint32_t seed;
    const struct Field *by;                 // push, mark
    StepMarks marks;                        // push: written where it was
    const char *name;                       // mark
    Maybe r, size, deep, wide, rough;       // worn, drips: r; chips, pits, cracks, dents: size; tooled, pits, cracks, dents: deep; tooled: wide; snap: rough
    double uneven, share, length, pool, age, scale;
    bool has_n, has_grain;                  // chips, drips; snap, cracks, weather
    uint32_t n, grain;
    D3 at, way;                             // snap
    WeatherOf what;
} Step;
LIST(Step, Steps);
struct Sculpt { Maybe fine; uint32_t share; Steps steps; };        // of `Shape.of`; `share`: how many parts of the asset are sculpted

// ---- what a stuff's skin is like (touch.c): how far each point goes in or out, by where it is and which way it faces
typedef enum {
    TOUCH_LUMPS,                            // uneven: nothing is flat that was made by hand
    TOUCH_TOOLED,                           // strokes of a chisel, slanting over each flat side
    TOUCH_PITS,
    TOUCH_EATEN,                            // away in patches, their floors uneven: rust
    TOUCH_DENTS,
    TOUCH_CRACKS,                           // `grain`: along that axis (below 0: none); `ends`: more of them towards these two, where `ended`
    TOUCH_GRAIN,                            // wood's, along `grain`: what is hard in it stands out as it wears
    TOUCH_NICKS,                            // bites out of sharp edges, and the edges a little blunt (`soft`)
    TOUCH_RAW                               // rougher where it is broken
} TouchIs;
/// What a kind does not name is not read; `size` is how wide a stroke is too.
typedef struct { TouchIs is; float size, deep, share, soft; int32_t grain; bool ended; float ends[2]; uint32_t seed; } Touch;
LIST(Touch, Touches);
/// How far each point goes the way it faces, and first which way and how far with its edge (none: no point does); and its marks.
typedef struct { Floats out, low, edge; V3s back; } Moves;
Moves sculpt_moves(Mem *mem, const Net *n, V3s ways, Touches of, Sharps sharp, float cell, unsigned threads);

// ---- the whole of it (sculpt.c)
/// What it needs of the paint: fields worked out at a net's points, `out[k]` as long as it has points (src/sculpt/mod.rs, `numbers`).
struct SculptNeeds { void *of; Why (*numbers)(void *of, Mem *mem, const Net *n, V3s normals, const struct Field *const *fields, size_t many, float cell, unsigned threads, Floats *out); };
Why sculpt_run(Mem *mem, const Sculpt *s, const Mesh *of, const Makers *by, Mesh *out);
bool sculpt_is_fine(const Shape *s, const Makers *by);
const ShapeRows *sculpt_rows(const Shape *s, Xf *lies);     // what its rows are to be, or NULL; how it was moved after they were asked for
bool sculpt_said(const Shape *s);                     // whether `fewer()` says how many triangles it has
/// The same shape, every sculpting in it told how many others there are in its asset.
Shape sculpt_shared(Mem *mem, const Shape *s, uint32_t by);
/// The fine body a shape is made of, with how many triangles are asked of it (0: as many as suit it); false: it has none.
bool sculpt_fine(Mem *mem, const Shape *s, const Makers *by, Shape *out, uint32_t *tris);
