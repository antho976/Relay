// A sculpted body's skin, and the same body as numbers on a grid: what sculpting works on (net.c, grid.c), for whoever has no shape to ask for.
#pragma once
#include "mesh/mesh.h"

typedef const char *Why;                    // NULL: nothing is wrong

// ---- a body's skin as points and triangles (net.c)
#define MARK "mark:"
typedef struct { const char *name; Floats v; } NetMark;
LIST(NetMark, NetMarks);
typedef struct { V3s p; Tris tris; NetMarks marks; Ids from; } Net;      // `from`: none, or what each triangle was before it was thinned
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
/// How long its edges may stay when it is split: `edge`, or as much longer as it takes for no more faces to come of it than there is memory for. Thousands of faces as
/// long as the whole model, a building's walls and floors, would each come to thousands.
float net_split_fits(const Net *n, float edge);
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
void net_compact(Mem *mem, Net *n);                  // only the points a triangle has, in the order they are met
int net_halved(V3s p, Tri t, const uint32_t m[3], Tri out[4]);      // a triangle cut at the points `m` has on its edges (UINT32_MAX: none); how many it comes to
Mesh net_mesh(Mem *mem, const Net *n);
bool net_marked(const Mesh *m);                      // whether anything was sculpted or marked on it
/// Gives `to` the marks of the nearest places of `from`; none farther off than `near`, a share of its size.
void net_carry(Mem *mem, const Mesh *const *from, size_t n, Mesh *to, float near, unsigned threads);
V3 net_shares(V3 p, const Tri3 *of);                 // how much of a place on a triangle each corner has
void net_needs(Mem *mem, const Mesh *m, float off, unsigned threads, size_t out[6]);
/// Takes from `m`, which is `was` thinned, what `was` had not: edges that more than two faces share, and faces back to back. Two sheets that came to
/// share an edge or a point get their own. Whether there was any; a mesh with none is not touched. All triangles.
bool net_unpinched(Mem *mem, const Mesh *was, Mesh *m, unsigned threads);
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
