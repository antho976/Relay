// src/tex/planks.rs in C: how a carpenter would have made each thing of wood: which way its grain runs, whether its ends are sawn
// across, and of how many boards a wide one is.
#pragma once
#include "mesh/mesh.h"
#include "tex/field.h"

#define PLANK_WHOLE 1e6            // how wide a board is, said for "of one piece"

/// A bent middle: its places, how far along each is, and what the bend goes round.
typedef struct { V3s at; Floats far; V3 round; } PlankBend;
/// One piece of wood, or one thing joined of them.
typedef struct {
    V3 mid, axes[3];               // its three ways, the longest first
    float size[3];                 // how far it goes along each
    bool cut;                      // a board, a beam or a trunk, whose rings show at both ends; if not, each side is of boards along that side
    bool flat, bends;              // it has flat sides, which boards can be joined to; its middle is bent, and the grain goes along `bend`
    Floats grooves[2];             // cut into it across its second and third way, where its maker had one board end
    PlankBend bend;
    uint32_t seed;
} Plank;
LIST(Plank, PlankList);
/// Every piece of a mesh, and which of them each face is of; UINT32_MAX for none.
typedef struct { Ids of; PlankList all; } Planks;

/// `is`: which faces are wood. What hangs together is one piece.
Planks planks_of(Mem *m, const Mesh *mesh, Flags is);
const Plank *plank_get(const Planks *p, uint32_t face);
/// Its three ways where it is at `p`.
void plank_axes(const Plank *w, V3 p, V3 out[3]);
/// Which of its ways its grain runs along on a side that faces so: the first or the second.
int plank_along(const Plank *w, V3 n);
/// How far the grain comes out of a face there: 0 to 1.
float plank_end(const Plank *w, V3 p, V3 n);
/// Where a place is in its board, boards being `wide` wide.
Board plank_at(const Plank *w, V3 p, V3 n, double wide);
