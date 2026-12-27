// Sculpting: src/sculpt in C. What takes away or puts on is done on a grid of distances (grid.c), what only moves the skin at its
// points (net.c); each leaves marks for the paint to read.
#pragma once
#include "solid/solid.h"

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

// ---- a body's skin as points and triangles (net.c)
#define MARK "mark:"
typedef struct { const char *name; Floats v; } NetMark;
LIST(NetMark, NetMarks);
typedef struct { V3s p; Tris tris; NetMarks marks; } Net;
typedef struct { V3 ends[2], n[2]; } Sharp;
LIST(Sharp, Sharps);
typedef struct { Ids start, corners; } Around;      // the corners round each point

Net net_of(Mem *mem, const Mesh *m, unsigned threads);
Net net_bare(Mem *mem, const Mesh *m);
NetMarks net_marks_of(Mem *mem, const Mesh *m);
bool net_closed(const Net *n, unsigned threads, V3 *where);
Box3 net_box(const Net *n);
float net_area(const Net *n, unsigned threads);
float net_volume(const Net *n, unsigned threads);
Around net_round(Mem *mem, const Net *n);
V3s net_normals(Mem *mem, const Net *n, const Around *a, unsigned threads);
Sharps net_sharp(Mem *mem, const Net *n, float degrees, unsigned threads);
void net_split(Mem *mem, Net *n, float edge, unsigned threads);
Floats *net_mark(const Net *n, const char *name);    // NULL: none
void net_write(Mem *mem, Net *n, const char *name, Floats v, bool over);
bool net_steep(const Net *n, Floats h);
void net_held(const Net *n, V3s normals, Floats h, unsigned threads);
void net_push(Mem *mem, Net *n, V3s normals, const Around *a, Floats h, unsigned threads);
void net_soften(Mem *mem, Net *n, const char *mark, size_t times, unsigned threads);
void net_eased(Mem *mem, Net *n, size_t times, unsigned threads);
size_t net_pieces(const Net *n);
void net_drop_crumbs(Mem *mem, Net *n, size_t least);
void net_drop_hollows(Mem *mem, Net *n, float share);
Mesh net_mesh(Mem *mem, const Net *n);
bool net_marked(const Mesh *m);                      // whether anything was sculpted or marked on it
/// Gives `to` the marks of the nearest places of `from`; none farther off than `near`, a share of its size.
void net_carry(Mem *mem, const Mesh *const *from, size_t n, Mesh *to, float near, unsigned threads);
V3 net_shares(V3 p, const Tri3 *of);                 // how much of a place on a triangle each corner has
void net_needs(Mem *mem, const Mesh *m, float off, unsigned threads, size_t out[6]);
/// A sculpted body for the game, `most` triangles at most; `exact`: as many as that.
Mesh net_thin(Mem *mem, const Mesh *m, size_t most, bool exact, unsigned threads);

// ---- a body as numbers on a grid: how far each place is from its skin, below 0 inside (grid.c)
typedef struct { const char *name; Flags v; } GridMark;
LIST(GridMark, GridMarks);
typedef struct { size_t n[3]; V3 lo; float cell; Floats d; GridMarks marks; } Grid;
/// A piece broken off: past a plane that bends up out of the body as it goes on.
typedef struct { V3 at, n, along; float deep, wide[2], far, rough, splinter; uint32_t seed; } Bite;
LIST(Bite, Bites);
typedef struct { V3 at; float r; } Drop;
LIST(Drop, Drops);
LIST(Drops, Runs);
typedef struct { V2 at; float r; } Land;
LIST(Land, Lands);
typedef struct { float z, high, wide; Lands falls; uint32_t seed; } Pool;

float grid_cell_for(V3 lo, V3 hi, V3 pad, float cell);
float grid_smoothstep(float a, float b, float x);
float grid_melt(float a, float b, float k);           // two bodies run together over about `k`
Why grid_of(Mem *mem, const Net *n, float cell, V3 pad, float band, unsigned threads, Grid *out);
Grid grid_filled(const size_t n[3], V3 lo, float cell, Floats d);
Why grid_laid(Mem *mem, const Net *n, float cell, V3 lo, const size_t many[3], float band, unsigned threads, Grid *out);
Why grid_pushed(Mem *mem, const Net *n, Floats h, float cell, unsigned threads, Grid *out);
float grid_value(const Grid *g, V3 p);
void grid_worn(Mem *mem, Grid *g, float r, float uneven, uint32_t seed, unsigned threads);
void grid_broken(Mem *mem, Grid *g, Bites bites, unsigned threads);
void grid_run_over(Mem *mem, Grid *g, Runs runs, const Pool *pool, unsigned threads);
Net grid_net(Mem *mem, Grid *g, bool whole, unsigned threads);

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
bool sculpt_said(const Shape *s);                     // whether `fewer()` says how many triangles it has
/// The same shape, every sculpting in it told how many others there are in its asset.
Shape sculpt_shared(Mem *mem, const Shape *s, uint32_t by);
/// The fine body a shape is made of, with how many triangles are asked of it (0: as many as suit it); false: it has none.
bool sculpt_fine(Mem *mem, const Shape *s, const Makers *by, Shape *out, uint32_t *tris);
