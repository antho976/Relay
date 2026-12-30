// Clean meshes from any shape: a body with a million faces that lie as they fell (sculpted, scanned, cut out of solids, made by a program from a photo)
// comes back as one a game bends and lights well: four-sided faces in rows that follow the form, rows round what is round, finer where it bends, sharp edges
// and thin parts kept, both halves alike where they were, as many triangles as were asked for. What goes on it as a picture is baked by who asked.
//
// How: form.c takes the body as it is (halves that are alike, its creases, how round it is); weave.c lays an even net over it; field.c finds for each
// place of that net which way rows go there, and where in its row it lies; rows.c draws together what lies in one place of the rows, and pairs triangles to
// faces of four; settle.c lets the points glide to where the form is met best and brings the number to what was asked.
#pragma once
#include "file/bytes.h"
#include "model/model.h"
#include "solid/solid.h"

/// Rows go round `at`, as far out as `r`: an eye, a mouth, a knee, an opening.
typedef struct { V3 at; float r; } RetopoRing;
LIST(RetopoRing, RetopoRings);
typedef struct {
    size_t tris;                // how many triangles it is to have
    int halves;                 // below 0: looked for; else 1 across x, 2 across y, 4 across z, or some of them together; 0 none
    float sharp;                // an edge that turns by more degrees than this stays one; 0: 40
    float bend;                 // how much finer where it is round: 0 all alike, 1 as is usual
    RetopoRings rings;
    Floats much;                // for each point of the body how many times as many faces it gets there; none: all alike
    unsigned threads;
} RetopoAsk;
typedef struct {
    size_t tris, quads;         // triangles in all; faces of four among them, two triangles each
    size_t inner, odd;          // points inside the skin, and those of them where not four rows meet
    int halves;                 // as in RetopoAsk, what was found or asked
    float off, far;             // how far the body's skin is from it, in the mean and at the 99th of a hundred, metres
} RetopoTold;
/// The mesh, triangles only, a face's two side by side, with a layer "four" (face, U32): the number of the face each is of. `body`: triangles. Why not, or NULL.
const char *retopo_mesh(Mem *mem, const Mesh *body, const RetopoAsk *ask, Mesh *out, RetopoTold *told);
/// A part's clean mesh for the game with what a thinned one carries: marks, "uv", "inner", "wear", "soft", "four". `lies`: how `made` was moved since its
/// rows were asked for, or NULL.
Why retopo_low(Mem *mem, const Mesh *made, const ShapeRows *rows, const Xf *lies, size_t tris, unsigned threads, Mesh *out);
/// A mesh as an .obj with its faces of four, for another program: metres, Y up. A face's two triangles are found by how they lie in the list (quads.c);
/// how many of them there were, and how many triangles stayed by themselves.
Bytes retopo_obj(Mem *mem, const Mesh *m, const Names *mats, Named name, size_t *fours, size_t *threes);
/// A .glb so.
const char *retopo_glb_obj(Mem *mem, const void *glb, size_t n, const char *name, Bytes *out, size_t *fours, size_t *threes);
/// Whether two triangles, one after the other in a list, are read as one face of four.
bool retopo_pair(const uint32_t a[3], const uint32_t b[3]);
