// src/tex/leafage.rs in C: pictures of leaves, drawn hair by hair, in the two colours their material says.
#pragma once
#include "file/png.h"
#include "tex/vec.h"

typedef enum { LEAF_SPRUCE, LEAF_PINE, LEAF_BROAD, LEAF_IVY, LEAF_FERN, LEAF_FALLEN } Leafage;
/// What a broad tree's leaves are like in outline.
typedef enum { LEAF_WHOLE, LEAF_LOBED, LEAF_LONG } LeafEdge;
/// Where a picture lies in the whole, from its left and top: how far over and down, how wide and how high, 0 to 1.
typedef struct { float c[4]; } LeafTile;
extern const LeafTile leaf_shoots[4], leaf_boughs[2], leaf_tufts[4], leaf_sprigs[3][3];
#define LEAF_SHOOT 0.375           // how high a shoot is for its length, and a whole bough
#define LEAF_BOUGH 0.75
/// Where the `k`th fallen leaf lies, from its stalk at the left.
LeafTile leaf_fell_at(size_t k);
/// Where `t` along a picture and `s`, -1 to 1 across it, lies as a UV that counts up.
V2 leaf_on(LeafTile tile, double t, double s);
/// Whether its edges are in its picture; else the mesh has them.
static inline bool leaf_cut(Leafage of) { return of < LEAF_IVY; }
/// What a material is called that has to be its own beside another of the same name.
const char *leaf_word(Leafage of);
/// Its colours with where it is not, and which way its surface looks: two PNGs. A quarter of a second of work: the Rust keeps the last
/// twelve by what was asked, and here whoever asks does.
void leaf_pictures(Mem *m, Leafage of, D3 color, D3 other, Bytes out[2]);
