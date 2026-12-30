// What is too fine for a model's own pictures, put on any .glb: a small tile (stuff/grain.h has fifty; or the maker's own pictures) laid over a stuff, a part or
// where a mask says, at its true size, straight along the cloth or the body; and lines of stitches, each a thread of its own.
//
//   FineWish a = {0}; PUSH(m, a.lays, ((FineLay){.on = "Cloth", .tile = "cordura"}));
//   const char *why = weft_put(m, glb, n, &a, threads, &out, &told);
//
// The model's own UVs are left as they are: they are skewed and stretched, and a tile laid by them is too. The file gets a second set (flat.c), in metres, of which
// each piece of the first is laid flat anew, as true as it can lie, turned the way the cloth runs and set on to the piece beside it. A small picture says which tile
// lies where (stuff/grain.h), and the material's `extras.relay_grain` how: our own pictures and `ue_model` read that. Metres, Z up, the front to -Y, as probe has it.
#pragma once
#include "file/bytes.h"
#include "mesh/bvh.h"
#include "stuff/tile.h"
#include "tree/tree.h"

typedef enum { FINE_AUTO, FINE_UP, FINE_LONG, FINE_WAY } FineAlong;
/// The maker's own tile: PNGs, any of them none, and how large it is.
typedef struct { const uint8_t *p; size_t n; } FinePng;
typedef struct { FinePng normal, color, rough; float size[2]; } FineOwn;
/// `on`: a material's, a mesh's or a node's name, NULL for all. `at`: only the pieces nearest to these places; `box`: only what lies in it. A later one lies over an earlier.
/// `size`: how many times as large; `strong`: 1 as it is; `turn`: degrees, against the clock, on top of `along`. `mask`: white where it lies, on the model's own UVs.
typedef struct {
    const char *on, *tile;
    const FineOwn *own;             // in place of `tile`
    FineAlong along; V3 way;
    double turn, size, strong;
    V3s at;
    bool boxed; Box3 box;
    FinePng mask;
} FineLay;
LIST(FineLay, FineLays);
/// Stitches along a line of points, each `length` long and `gap` from the next, of a thread `wide` thick; metres. `loose`: it lies as it is given and not on the nearest surface.
typedef struct { V3s line; double length, gap, wide; float color[3]; bool loose; } FineSeam;
LIST(FineSeam, FineSeams);
/// `plain`: any viewer shows the relief: what wears one tile becomes a material of its own, whose normal picture is that tile (its own one is then seen by us alone).
typedef struct { FineLays lays; FineSeams seams; bool plain; } FineWish;
typedef struct { const char *tile; size_t pieces; double area, off; } FineLaid;      // off: how much of it is laid more than a fifth too large or too small
LIST(FineLaid, FineLaids);
LIST(const char *, FineSaid);
typedef struct { FineLaids laid; FineSaid said; size_t stitches, tris, draws, bytes; } FineTold;
/// NULL, or why not. `glb` has been through probe_plain.
const char *weft_put(Mem *m, const uint8_t *glb, size_t n, const FineWish *a, unsigned threads, Bytes *out, FineTold *told);

// ---- for its own files
/// A piece of a surface to be laid flat: its points, where its own UVs have them (v up), and its triangles.
typedef struct { V3s at; V2s uv; Tris tris; } FinePiece;
/// Laid flat in metres, seen from outside, `along` its way to the right. `off`: the share of its area that is more than a fifth too large or too small; `strip`: laid out as a band.
typedef struct { V2s at; double area, off; bool strip, none; } FineFlat;
FineFlat weft_flat(Mem *m, const FinePiece *p, FineAlong along, V3 way, double turn);
/// Stitches as triangles, each corner with its way and its place on the thread's picture.
typedef struct { V3s at, way; V2s uv; Ids corners; size_t n; } FineThreads;
void weft_threads(Mem *m, const FineSeam *s, const Bvh *on, V3s ways, FineThreads *out);
/// The thread's pictures: colour and normal.
bool weft_thread_png(Mem *m, Bytes *color, Bytes *normal, Wrong *w);
