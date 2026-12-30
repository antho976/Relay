// Figures in and out of files: src/rig/glb.rs (`.glb`, both ways), src/rig/fbx.rs (`.fbx`, read by ufbx) and what src/rig/mod.rs makes
// of what a file holds (`Raw`). glTF is Y up; a figure is Z up.
//
// What is read may be anything: a file cut short or full of nonsense is refused in words, or read as the Rust reads it. What a file of
// some thousand bytes can ask for is bounded: 50 million numbers in one place and 250 in all, those that no byte of it holds by how long it
// is, 18000 pictures of a clip and FIG_STANDS places of nodes in all of them.
#pragma once
#include "file/bytes.h"
#include "rig/rig.h"
#include "fig/maps.h"

/// The figure as a `.glb`: one skinned mesh, its bones, every clip; `maps` what it is painted with. The same figure
/// gives the same bytes. Without `skinned` only what a clip needs: the bones and their movement.
Bytes fig_write(Mem *m, const Figure *f, const FigMaps *maps, bool skinned);

/// A `.glb` or an `.fbx` as a figure. False: why not. What the figure says of its materials may point into `bytes`.
bool fig_read(Mem *m, const uint8_t *bytes, size_t n, const char *name, unsigned threads, Figure *out, const char **why);
/// For who judges it: without the line round one that is drawn (look("toon"), "M_Ink"). thin.c
Figure fig_unlined(Mem *m, const Figure *f);

// ---- what both readers fill in, all in the figure's space
typedef struct { const char *name; size_t parent; Xf world, bind; bool bound, joint; } RawNode;     // bind: where it was when a skin was made
LIST(RawNode, RawNodes);
typedef struct { size_t node; float by; } RawShare;
LIST(RawShare, RawShares);
LIST(RawShares, RawSkin);
typedef struct {
    size_t node;                    // what it hangs on when it has no skin
    V3s at;
    bool skinned; RawSkin skin;     // one a point
    Tris tris;
    Ids mat;
    V3s normal; V2s uv, uv2; Rgbas color;    // one a corner of `tris`, or none; `uv2`: where the fine tiles lie ("uv_fine")
    Morphs morphs;
} RawMesh;
LIST(RawMesh, RawMeshes);
LIST(Xf, RawXfs);
LIST(RawXfs, RawWorlds);
typedef struct { const char *name; Floats by; } RawMorph;
LIST(RawMorph, RawMorphs);
typedef struct { const char *name; float fps; RawWorlds worlds; RawMorphs morphs; } RawClip;     // worlds: every node, a frame
LIST(RawClip, RawClips);
typedef struct { RawNodes nodes; RawMeshes meshes; Words mats; RawClips clips; FileLook look; Words notes; } Raw;
/// Where every node is in every picture of all clips: a hundred bytes each. Two hundred clips of ten seconds with ninety bones are five million.
enum { FIG_STANDS = 10000000 };
#define FIG_LONG "its clips are longer than is read: %zu nodes over %zu frames; export fewer, or shorter ones"
/// Each node comes after its parent. `raw` is used up. What is wrong with it, or NULL.
const char *fig_of_raw(Mem *m, Raw *raw, const char *name, unsigned threads, Figure *out);
bool fig_glb(Mem *m, const uint8_t *bytes, size_t n, const char *name, unsigned threads, Figure *out, const char **why);
bool fig_fbx(Mem *m, const uint8_t *bytes, size_t n, const char *name, unsigned threads, Figure *out, const char **why);
