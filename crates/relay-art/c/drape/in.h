// What the files of this part share among themselves.
#pragma once
#include "cloth/in.h"
#include "drape/drape.h"

#define drape_why(m, ...) rig_words(m, __VA_ARGS__)
/// Adds what is wrong, the worst first when all are in: `size` is told in the same measure for all, a share of what makes a model useless.
#define FAULT(m, list, i, p, much, ...) PUSH(m, list, ((DrapeFault){drape_why(m, __VA_ARGS__), (uint32_t)(i), p, much}))
enum { DRAPE_MOST = 4000000 };                         // points of one cloth, or of one body

// ---- seen.c: what went wrong where one sees it
/// Where something stands out through the cloth: of which body (SIZE_MAX: the cloth itself), at which of its points, how high over the cloth and how wide, metres.
typedef struct { size_t body; uint32_t point; D3 at; double high, wide; } DrapeOut;
LIST(DrapeOut, DrapeOuts);
/// Which of these places of the cloth are seen from anywhere, from either side; `sunk`: they are inside a body, and it is its skin over them that is looked at.
Flags drape_in_sight(Mem *m, const Mesh *bodies, size_t many, D3s now, Tris tris, V3s at, bool sunk, unsigned threads);
/// Where bodies come through the cloth that lies on them, the highest first.
DrapeOuts drape_out_of(Mem *m, const Mesh *bodies, size_t many, D3s now, Tris tris, unsigned threads);
/// Where the cloth is seen to go through itself, of its crossings `cut` (apart_through); `edges`: apart_edges.
DrapeOuts drape_crossed(Mem *m, const Mesh *bodies, size_t many, D3s now, Tris tris, Edges edges, const Pierced *cut, size_t cuts, unsigned threads);
