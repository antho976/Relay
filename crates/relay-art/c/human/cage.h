// A few hundred points joined by faces of three or four sides, and the smooth surface they stand for (Catmull and Clark's): the C of
// src/rig/human/cage.rs. Half of a thing with two like sides is held: points at x = 0 are in its middle, and there the surface goes on as
// if the other half were there. How the faces are cut is worked out once; points then go through it as often as a shape needs, `wide`
// numbers each: a place first, or 1 and 0, and what goes along with it.
#pragma once
#include "human/make.h"
#include "human/rind.h"

/// An edge: its ends, the first face it is of, and the second, UINT32_MAX for none.
typedef struct { uint32_t a, b, f, g; bool in_mid; } CageSide;
LIST(CageSide, CageSides);
typedef struct { Ids from, v; Flags mid; CageSides sides; Map3 of; } CageNet;         // face i: v[from[i]] up to v[from[i + 1]]
LIST(CageNet, CageNets);                                            // each finer than the one before
typedef struct { Tri t; uint32_t of; } CageTri;                     // with the face of the first net it is of
LIST(CageTri, CageTris);
/// How finely a face of the first net is cut.
typedef struct { size_t (*at)(const void *of, size_t face); const void *of; size_t all; } CageLevel;    // no `at`: `all` for each
typedef struct { Words names; V3s at; Ids from, v; } CageWritten;

static inline size_t cage_faces(const CageNet *n) { return n->from.n - 1; }
static inline const uint32_t *cage_face(const CageNet *n, size_t f, size_t *many) { uint32_t a = AT(n->from, f); *many = AT(n->from, f + 1) - a; return SPAN(n->v, a, *many); }
CageNets cage_nets(Mem *m, Ids from, Ids v, Flags mid, size_t levels);
Floats cage_smooth(Mem *m, const CageNets *n, const float *at, size_t wide);     // the smooth surface at the finest net's points; a coarser one's are its first
V3s cage_smooth3(Mem *m, const CageNets *n, V3s at);
V3s cage_through(Mem *m, const CageNets *n, V3s on, int rounds);    // points for the first net that make the smooth surface go through `on`
Ids cage_chain(Mem *m, const CageNets *n, Ids line);                // the finest net's points along a line of the first one's
/// For each net but the finest, how far flat faces of it miss the smooth surface in each face of the first: net after net.
Floats cage_misses(Mem *m, const CageNets *n, V3s at);
/// Triangles, a face of the first net cut as finely as `level` says (up to the finest), joined to coarser ones beside it without a gap.
CageTris cage_tris(Mem *m, const CageNets *n, V3s at, CageLevel level);
V3s cage_normals(Mem *m, V3s at, Tris tris);                        // how each point faces, those at x = 0 straight along the middle
/// A cage as it is written: `v name x y z`; `g` and rows of names, each joined to the next by faces; `f a b c ..` one face;
/// `z a b c / d e f g` two lines of points joined.
CageWritten cage_read(Mem *m, const char *text, size_t n);
