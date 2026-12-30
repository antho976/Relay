// What there is to know of any model file (.glb, .gltf), and where: all of its nodes, materials and pictures; holes, crumbs, thin walls, slots, pieces
// that push into each other, stray points; its UVs and pictures; and how far it is from another model.
//
//   ProbeFile f; const char *why = probe_read(&m, bytes, n, &f);          // or NULL
//   ProbeFinds l = {0}; ProbeForm s = probe_form(&m, &f, threads, &l);
//   probe_skin(&m, &f, &s, threads, &l);
//
// Metres, Z up, the front to -Y, as all else here has it: the file's (x, y, z) is (x, -z, y).
#pragma once
#include "file/bytes.h"
#include "mesh/bvh.h"
#include "mesh/mesh.h"
#include "tree/tree.h"

#define PROBE_NONE UINT32_MAX
/// What one node has of one stuff: its triangles run from `from` to `to`.
typedef struct { const char *name; uint32_t mat; size_t from, to; bool has_way, has_uv, has_color, has_tan; } ProbePart;
LIST(ProbePart, ProbeParts);
/// A picture as it lies in the file; `p` NULL: it is not in there, and `why`.
typedef struct { const uint8_t *p; size_t n; const char *why; } ProbeImage;
LIST(ProbeImage, ProbeImages);
LIST(Mesh, ProbeHulls);
LIST(const char *, ProbeSaid);
typedef enum { PROBE_COLOR, PROBE_ROUGH, PROBE_NORMAL, PROBE_DARK, PROBE_GLOW, PROBE_KINDS } ProbeKind;
/// Of a material: which picture, on which set of UVs, and what the file lays between them (KHR_texture_transform).
typedef struct { uint32_t image; unsigned set; double by[2], size[2], turn; } ProbeTex;
typedef struct { const char *name; ProbeTex tex[PROBE_KINDS]; float color[4], metal, rough, bump; bool clear, cut, both; } ProbeMat;      // clear: one sees through it; cut: by its alpha; both: seen from both sides
LIST(ProbeMat, ProbeMats);
/// Where a node stands and what it hangs on: PROBE_NONE where on nothing.
typedef struct { const char *name; uint32_t up; V3 at; } ProbeNode;
LIST(ProbeNode, ProbeNodes);
typedef struct {
    V3s at, way;                 // of each point; `way` its normal, nothing where the file has none
    V2s uv;                      // of each point, of the set its pictures lie on
    Rgbas color;                 // of each point, white where the file has none
    V3s tan;                     // the file's tangents, as long as 1 or, where the third way is turned over (w = -1), 2; nothing where it has none
    Tris tris;
    Ids part;                    // of each triangle
    ProbeParts parts;
    ProbeMats mats;
    ProbeImages images;
    ProbeHulls hulls;            // what is named UCX_ and the like: for a game to bump into, not seen
    ProbeNodes stands;           // each node of its scene
    Ids node;                    // of each part: which of those
    size_t nodes, clips, bones, lines;       // lines: how many surfaces of points or lines there are, which are not looked at
    ProbeSaid left;              // what of it is not looked at, in words (probe_plain)
    const char *name;            // of its first mesh that is seen; NULL: it has none
    bool ours;                   // this tool wrote it
    bool marked;                 // whoever looks at pictures sets it: what is found says its faces and edges too
} ProbeFile;
/// NULL, or why it cannot be read. It points into `file`.
const char *probe_read(Mem *m, const uint8_t *file, size_t n, ProbeFile *out);

// ---- what was found
/// One line of an answer. `check`: its short name; `worth`: how much of it there is, for the order; `at`: every place it is at, the worst first, for who asks for more.
typedef struct { V3 at; float much; uint32_t many, part; const char *also; } ProbeSpot;
LIST(ProbeSpot, ProbeSpots);
/// `faces`, `lines` (two points each): the faulty ones of all its places, of a file that is `marked`; `reach`: how far from a place its own lie, 0 where that is what `much` says.
typedef struct { Tri3s faces; V3s lines; float reach; } ProbeMarks;
typedef struct { const char *check; bool error; const char *message, *fix; ProbeSpots at; const char *unit; bool quiet; ProbeMarks marks; } ProbeFind;      // quiet: told only to who asks, for it is mostly right as it is
LIST(ProbeFind, ProbeFinds);

/// The points that lie together made one, and what hangs together by them.
typedef struct { uint32_t part; size_t tris, open; double area, volume; V3 lo, hi, mid; int64_t holes; bool closed, sheet; } ProbePiece;
LIST(ProbePiece, ProbePieces);
typedef struct {
    Mesh mesh;                   // of triangles, those of no area left out
    EdgeMap edges;               // of `mesh`
    Ids tri, piece;              // of each of its triangles: which of the file's it is, and its piece
    ProbePieces pieces;
    Bvh tree;                    // over the triangles of `mesh`
    V3 lo, hi;
    float big;                   // its longest side
    double area;
    size_t groups, open, sheets; // of pieces that touch; edges with one face; pieces that are sheets
    double under;                // metres of rim that lie on the ground
} ProbeForm;
/// Only its points made one, its edges and its box: what `probe_beside` needs of the other.
ProbeForm probe_shape(Mem *m, const ProbeFile *f, unsigned threads);
void probe_pieces(Mem *m, const ProbeFile *f, ProbeForm *o);        // of a shape: which hang together, as probe_form has them
ProbeForm probe_form(Mem *m, const ProbeFile *f, unsigned threads, ProbeFinds *out);
/// Of a stuff: what its UVs and pictures are, for who asks for all of it.
/// `bends`, `shade`: what was measured of the normal picture's way round and of light in the colour, for the tests.
typedef struct { const char *name; size_t tris, charts, wide, high; double area, seams, used, twice, texel[3], stretched; float worst; bool uv, tiles; const char *maps; double bends[2], shade[2]; } ProbeSkin;     // texel: pixels a metre, of 5, 50 and 95 in 100 of the surface
LIST(ProbeSkin, ProbeSkins);
ProbeSkins probe_skin(Mem *m, const ProbeFile *f, const ProbeForm *s, unsigned threads, ProbeFinds *out);
/// How far two models are apart, both ways, as they stand.
typedef struct { double mean, middle, most95, worst; ProbeSpots at; } ProbeApart;
typedef struct { ProbeApart mine, other; double both; V3 lo, hi; } ProbeBeside;       // mine: from this one to the other; lo, hi: the other's box
ProbeBeside probe_beside(Mem *m, const ProbeForm *mine, const ProbeForm *other, unsigned threads);

// ---- turned.c
/// What a node and all that hangs on it meet when it is turned about a way through `at`, from where it stands to `to` degrees, left or right as the sign says.
/// What it is in already as it stands, such as its hinge, is left out. `from`, `till`: of each thing it meets the last degree it is free of it and the first it is not.
typedef struct { uint32_t mine, other; float from, till; V3 at; } ProbeMeets;       // parts of the file; at: where, as it stands then
LIST(ProbeMeets, ProbeMeetings);
typedef struct { ProbeMeetings met; size_t tris; float apart; } ProbeTurned;           // tris: how many go round; apart: how far the farthest of its points goes in one step, in metres
ProbeTurned probe_turned(Mem *m, const ProbeFile *f, const ProbeForm *s, uint32_t node, V3 at, V3 way, float to, unsigned threads);
bool probe_hangs(const ProbeFile *f, uint32_t node, uint32_t on);

// ---- for its own files
const char *probe_at(Mem *m, V3 p);                              // (0.12, -0.3, 1.5)
const char *probe_mm(Mem *m, double metres);                     // 0.4 mm, 3.2 cm, 1.5 m
/// Places that lie near each other as one, the most first; `reach`: how near.
ProbeSpots probe_grouped(Mem *m, const ProbeSpots *l, float reach);
/// The first few places in words: `(..) on lid, (..) on hinge; 5 more`. `each`: says how much there is at each.
const char *probe_where(Mem *m, const ProbeFile *f, const ProbeSpots *l, size_t most_, const char *(*each)(Mem *m, const ProbeSpot *s));
/// The nearest triangle to a point of those `lets` says yes to.
typedef bool (*ProbeLets)(const void *of, uint32_t tri);
bool probe_near(const Bvh *b, V3 p, float far, ProbeLets lets, const void *of, Near *out);
