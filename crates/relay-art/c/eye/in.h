// What the files of c/eye share: a body as it is seen from ten sides, with what is read at each pixel, and its loose pieces.
#pragma once
#include "eye/eye.h"
#include "ask/look.h"
#include "base/sort.h"
#include "review/cut.h"
#include "review/measure.h"
#include <float.h>

/// One side. Of each pixel: where it is, which way its face, its smooth surface and its relief look, and its colour (OKLab: light 0 to 1, and two ways).
/// `relief`: degrees its picture of the relief leans off the smooth surface. `stuff`: whether it is a surface to be judged: not glass, hair, a flame or a line round a drawing.
typedef struct { SeeCam cam; SeeSeen seen; V3s at, flat, way, lab; Floats relief; Flags stuff; size_t n; float turn, tilt; } GlanceView;
/// What hangs together by its points. `mid`, `lo`, `hi`; `px`: pixels it is seen by, from all sides; `area`; `mat`: its material; `dye`: its stuff for the eye, one material of much the same colour.
typedef struct { size_t tris; V3 mid, lo, hi; uint32_t px, mat, first, dye; double area; } GlancePiece;
LIST(GlancePiece, GlancePieces);
typedef struct {
    Mem *m;
    const BodyOf *b;
    const Mesh *s;
    unsigned threads;
    float size;                  // its longest side
    Linear line;
    const Ids *slot;
    const V2s *uv;
    const V3s *normal;
    const Rgbas *color;
    GlanceView view[GLANCE_VIEWS];
    size_t all;                  // pixels of it, from all sides
    Ids px;                      // of each triangle: pixels
    Mesh whole;                  // the same triangles in the same order, points in one place made one
    EdgeMap edges;               // of `whole`
    Ids piece;                   // of each triangle
    GlancePieces pieces;
    size_t dyes;                 // how many stuffs there are for the eye
    Bvh tree;                    // over its triangles as they stand
    Faults out;
    GlanceNumber *told;
    GlanceShown *shown;          // or NULL
    Mem *keep;                   // what lives as long as the answer
} Glance;

#define TELL(...) ask_say(e->m, __VA_ARGS__)
static inline V3 glance_middle(const Mesh *s, size_t t) { const Tri3 x = review_tri(s, t); return mul(add(add(x.p[0], x.p[1]), x.p[2]), 1.f / 3.f); }
static inline V3 glance_out(const Mesh *s, size_t t) { const Tri3 x = review_tri(s, t); return cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0])); }
static inline float glance_far(V3 a, V3 b) { return len(sub(a, b)); }
/// Degrees between two ways.
static inline float glance_turn(V3 a, V3 b) { return atan2f(len(cross(a, b)), dot(a, b)) * 57.29578f; }
const Material *glance_stuff(const Glance *e, size_t t);
bool glance_judged(const Material *a);                              // a surface, and not glass, hair or light
/// What is read at a point of a triangle: its colour, and which way its relief looks (`way`: the smooth surface's own there). False: it is not to be judged.
bool glance_read(const Glance *e, uint32_t t, V3 p, V3 *lab, V3 *smooth, V3 *way);
/// How much of `much` two and twenty is said with: 3.4 cm, 12 mm.
const char *glance_long(Mem *m, float metres);
static inline size_t or1(size_t n) { return n ? n : 1; }
const char *glance_part(const Glance *e, uint32_t tri);               // the name of the part a triangle is of
/// A finding: `is` of `most`, and how much of what is seen it is on (0 to 1); only told where `is` is over. `seen` from view `v`, at `at`, `near` metres round it.
void glance_found(Glance *e, GlanceKind kind, float is, float share, const char *part, const char *text, V3 at, float near, size_t v);
size_t glance_side(const Glance *e, uint32_t tri);               // the side a triangle is seen largest from
void glance_number(Glance *e, GlanceKind kind, float is, float most_, const char *what);     // what was measured, if it is more than what was before
size_t glance_kinds(Glance *e);          // bodies.c: of bodies, by their build

void glance_open(Mem *m, const BodyOf *b, unsigned threads, Glance *out);
void glance_form(Glance *e);          // form.c: blank, corners, sharp
void glance_bodies(Glance *e);        // bodies.c: enters, twins
void glance_eyes(Glance *e);          // orbs.c: painted eye
void glance_seats(Glance *e);         // seat.c: no seat
void glance_paint(Glance *e);         // paint.c: blotch, wear, form, dark, even
void glance_made(Glance *e);         // made.c: open, loose, fine, drawn
