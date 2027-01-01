// The flat mesh every part works on: points, faces as runs of one list of corners, and named layers of values by point, face or
// corner. The C of crates/relay-mesh (mesh, tri, weld, edges, report), to the last bit.
//
// A mesh's lists are its own: what makes a mesh copies, so none shares memory with another and each may be changed.
// What comes from outside goes through `mesh_wrong` first; after it, no call here can meet a place that is not there.
#pragma once
#include "base/vec.h"

typedef enum { BY_POINT = 0, BY_FACE = 1, BY_CORNER = 2 } By;
typedef enum { OF_F32 = 0, OF_V2 = 1, OF_V3 = 2, OF_RGBA8 = 3, OF_U32 = 4 } Kind;
typedef struct { uint8_t c[4]; } Rgba;
LIST(Rgba, Rgbas);
/// A layer's values: which of the lists is meant is told by `kind`, the others are not to be touched.
typedef struct { uint32_t kind; union { Floats f32; V2s v2; V3s v3; Rgbas rgba; Ids u32; }; } Data;
typedef struct { const char *name; uint32_t by; Data data; } Layer;
LIST(Layer, Layers);

typedef struct {
    V3s at;
    Ids from;            // face f has the corners from[f] up to from[f + 1]: one more than there are faces, or none at all
    Ids corners;         // the point at each corner
    Layers layers;
} Mesh;

static inline size_t faces_of(const Mesh *m) { return m->from.n ? m->from.n - 1 : 0; }

/// What is wrong with a mesh from outside, in words; NULL when nothing is.
const char *mesh_wrong(const Mesh *m);
/// Of one that lay on the disk: whether its layers under the names we give them are of the kind, and by what, their readers take them for. A reader
/// asks for "uv" and takes two numbers a corner; were it a list of one, no length would tell. A name that is none of ours says nothing.
bool mesh_as_named(const Mesh *m);
/// Whether it is of triangles alone, with a way it faces at each corner where it has any: what is done with, and is read by threes from then on.
bool mesh_by_threes(const Mesh *m);
Mesh mesh_copy(Mem *mem, const Mesh *m);
/// The same mesh as it lies, with one of its layers or (NULL) none: what asks for its shape alone need not copy how it is painted.
Mesh mesh_bare(Mem *mem, const Mesh *m, const char *but);
Mesh mesh_of_tris(Mem *mem, V3s at, Tris tris);
Mesh mesh_of_faces(Mem *mem, V3s at, Ids from, Ids corners);

size_t data_len(const Data *d);
Data data_pick(Mem *mem, const Data *d, Ids which);     // the values at these places, in this order
/// The layers of `m`, each with the values its points, faces or corners at these places have.
Layers layers_pick(Mem *mem, const Mesh *m, Ids points, Ids faces, Ids corners);
/// The same of a mesh that lies in `its` and nobody asks for any more: each layer goes once it was picked from, and of points it goes over as it lies.
Layers layers_pick_last(Mem *mem, Mem *its, const Mesh *m, Ids faces, Ids corners);
size_t mesh_len(const Mesh *m, uint32_t by);
Layer *mesh_layer(const Mesh *m, const char *name);     // NULL when there is none
/// Sets a layer, in place of one of the same name; false when it has not one value for each of what it is by.
bool mesh_set(Mem *mem, Mesh *m, const char *name, uint32_t by, const Data *data);
/// The same with a list that is the mesh's from here on, already in `mem`: nothing is copied.
bool mesh_give(Mem *mem, Mesh *m, const char *name, uint32_t by, const Data *data);

size_t mesh_tris(const Mesh *m);                        // once each face is cut into its n - 2
void mesh_add(Mem *mem, Mesh *m, const Mesh *more);     // a layer one of them has not is zeroes there
void mesh_move(Mem *mem, Mesh *m, const Xf *by);        // faces are turned over when it mirrors
void mesh_flip(Mem *mem, Mesh *m);
V3 face_way(const Mesh *m, size_t f);                   // its normal, as long as the face is large
bool mesh_box(const Mesh *m, Box3 *out);                // false: it has no points
size_t mesh_bytes(const Mesh *m);
Mesh mesh_keep(Mem *mem, const Mesh *m, Flags keep);    // these faces only, and the points they use

// ---- weld.c
Mesh mesh_weld(Mem *mem, const Mesh *m, float dist, unsigned threads);
Mesh mesh_compact(Mem *mem, const Mesh *m);             // without the points no face uses

// ---- tri.c
/// A flat outline, then its holes, each from the place in `holes` on; no triangles when it cannot be cut.
Tris mesh_polygon(Mem *mem, D2s at, Ids holes);
double loop_area2(D2s at);                              // twice its area, above 0 when it runs counter-clockwise
Mesh mesh_triangulate(Mem *mem, const Mesh *m);
/// The same of a mesh whose lists are `its` and that nobody asks for any more: it goes list by list, and is empty after.
Mesh mesh_triangulate_last(Mem *mem, Mem *its, Mesh *m);

// ---- report.c
typedef enum { EDGE_OPEN = 0, EDGE_WHOLE = 1, EDGE_FLIPPED = 2, EDGE_CROWDED = 3, EDGE_NONE = 4 } EdgeKind;
typedef struct {
    Edges ends;                 // the lower point first
    Ids start, corners;         // edge e's corners: corners[start[e]] up to start[e + 1]
    Ids corner_face, corner_edge;
} EdgeMap;
EdgeMap edges_of(Mem *mem, const Mesh *m, unsigned threads);
EdgeKind edge_kind(const EdgeMap *e, const Mesh *m, size_t edge);
bool edge_twins(const EdgeMap *e, size_t edge, uint32_t out[2]);   // the faces of an edge that has two

typedef struct {
    size_t points, faces, tris, edges, open, crowded, flipped, flat, shells, inside_out;
    int64_t genus;              // told only when it is closed
    double volume, area;
    V3 lo, hi, leak;            // the middle of the first edge that is not as it should be, if `leaks`
    bool closed, leaks;
} Report;
Report mesh_report(const Mesh *m, unsigned threads);
Report mesh_report_with(const Mesh *m, const EdgeMap *e, unsigned threads);
/// Whether most of one loose piece of a mesh of triangles lies in what its other pieces shut in: the inner wall of something hollow, which looks inward and rightly, whether or not it
/// comes out somewhere. A plate that lies on others does not. `piece`: of each triangle.
bool mesh_shut_in(const Mesh *m, Ids piece, uint32_t which);
