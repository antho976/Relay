// Things broken and dented as what they are of breaks: any closed mesh, whoever made it.
#pragma once
#include "solid/solid.h"
#include "crack/stuff.h"

/// Into about `n` pieces; of no stuff in particular into flat-sided ones that fit. `along`: how much longer they are each way; the way wood grows is where
/// that is most (all alike: along its longest side). `hit`: small there, long away from it. `size`: how thick the
/// plaster is, how high a course of bricks (0: as they are mostly).
typedef struct { CrackStuff of; size_t n; uint64_t seed; D3 along; const D3 *hit; double size; } Crack;
/// Each piece about its own middle, which is in `middles`; broken faces have `slot` in "mat" and lie flat on their picture,
/// in metres, wood's with the grain along u. Of plaster the wall it fell from is the first piece.
Why crack_pieces(Mem *mem, const Mesh *const *parts, size_t many, const Crack *how, uint32_t slot, unsigned threads, Meshes *out, V3s *middles);

/// Where it was hit (solid.h, `Dented`). Sheet and wood go in, keeping
/// their own faces and pictures; of the others a piece is gone, and what that shows is of the inside.
Why crack_dent(Mem *mem, const Mesh *m, const Dented *how, unsigned threads, Mesh *out);
