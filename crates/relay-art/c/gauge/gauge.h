// What there is to know of any model file (.glb, .gltf), and where: all of its nodes, materials and pictures; holes, crumbs, thin walls, slots, pieces
// that push into each other, stray points; its UVs and pictures; and how far it is from another model.
//
//   GaugeFile f; const char *why = gauge_read(&m, bytes, n, &f);          // or NULL
//   GaugeFinds l = {0}; GaugeForm s = gauge_form(&m, &f, threads, &l);
//   gauge_skin(&m, &f, &s, threads, &l);
//
// Metres, Z up, the front to -Y, as all else here has it: the file's (x, y, z) is (x, -z, y).
#pragma once
#include "file/bytes.h"
#include "mesh/bvh.h"
#include "mesh/mesh.h"
#include "tree/tree.h"

#define GAUGE_NONE UINT32_MAX
/// What one node has of one stuff: its triangles run from `from` to `to`.
typedef struct { const char *name; uint32_t mat; size_t from, to; bool has_way, has_uv, has_color, has_tan; } GaugePart;
LIST(GaugePart, GaugeParts);
/// A picture as it lies in the file; `p` NULL: it is not in there, and `why`.
typedef struct { const uint8_t *p; size_t n; const char *why; } GaugeImage;
LIST(GaugeImage, GaugeImages);
LIST(Mesh, GaugeHulls);
typedef enum { GAUGE_COLOR, GAUGE_ROUGH, GAUGE_NORMAL, GAUGE_DARK, GAUGE_GLOW, GAUGE_KINDS } GaugeKind;
/// Of a material: which picture, on which set of UVs, and what the file lays between them (KHR_texture_transform).
typedef struct { uint32_t image; unsigned set; double by[2], size[2], turn; } GaugeTex;
typedef struct { const char *name; GaugeTex tex[GAUGE_KINDS]; float color[4], metal, rough, bump; bool clear, cut, both; } GaugeMat;      // clear: one sees through it; cut: by its alpha; both: seen from both sides
LIST(GaugeMat, GaugeMats);
typedef struct {
    V3s at, way;                 // of each point; `way` its normal, nothing where the file has none
    V2s uv;                      // of each point, of the set its pictures lie on
    V3s tan;                     // the file's tangents, as long as 1 or, where the third way is turned over (w = -1), 2; nothing where it has none
    Tris tris;
    Ids part;                    // of each triangle
    GaugeParts parts;
    GaugeMats mats;
    GaugeImages images;
    GaugeHulls hulls;            // what is named UCX_ and the like: for a game to bump into, not seen
    size_t nodes, clips, bones, lines;       // lines: how many surfaces of points or lines there are, which are not looked at
    bool ours;                   // this tool wrote it
} GaugeFile;
/// NULL, or why it cannot be read. It points into `file`.
const char *gauge_read(Mem *m, const uint8_t *file, size_t n, GaugeFile *out);

// ---- what was found
/// One line of an answer. `check`: its short name; `worth`: how much of it there is, for the order; `at`: every place it is at, the worst first, for who asks for more.
typedef struct { V3 at; float much; uint32_t many, part; const char *also; } GaugeSpot;
LIST(GaugeSpot, GaugeSpots);
typedef struct { const char *check; bool error; const char *message, *fix; GaugeSpots at; const char *unit; bool quiet; } GaugeFind;      // quiet: told only to who asks, for it is mostly right as it is
LIST(GaugeFind, GaugeFinds);

/// The points that lie together made one, and what hangs together by them.
typedef struct { uint32_t part; size_t tris, open; double area, volume; V3 lo, hi, mid; int64_t holes; bool closed, sheet; } GaugePiece;
LIST(GaugePiece, GaugePieces);
typedef struct {
    Mesh mesh;                   // of triangles, those of no area left out
    EdgeMap edges;               // of `mesh`
    Ids tri, piece;              // of each of its triangles: which of the file's it is, and its piece
    GaugePieces pieces;
    Bvh tree;                    // over the triangles of `mesh`
    V3 lo, hi;
    float big;                   // its longest side
    double area;
    size_t groups, open, sheets; // of pieces that touch; edges with one face; pieces that are sheets
    double under;                // metres of rim that lie on the ground
} GaugeForm;
/// Only its points made one, its edges and its box: what `gauge_beside` needs of the other.
GaugeForm gauge_shape(Mem *m, const GaugeFile *f, unsigned threads);
GaugeForm gauge_form(Mem *m, const GaugeFile *f, unsigned threads, GaugeFinds *out);
/// Of a stuff: what its UVs and pictures are, for who asks for all of it.
/// `bends`, `shade`: what was measured of the normal picture's way round and of light in the colour, for the tests.
typedef struct { const char *name; size_t tris, charts, wide, high; double area, seams, used, twice, texel[3], stretched; float worst; bool uv, tiles; const char *maps; double bends[2], shade[2]; } GaugeSkin;     // texel: pixels a metre, of 5, 50 and 95 in 100 of the surface
LIST(GaugeSkin, GaugeSkins);
GaugeSkins gauge_skin(Mem *m, const GaugeFile *f, const GaugeForm *s, unsigned threads, GaugeFinds *out);
/// How far two models are apart, both ways, as they stand.
typedef struct { double mean, middle, most95, worst; GaugeSpots at; } GaugeApart;
typedef struct { GaugeApart mine, other; double both; V3 lo, hi; } GaugeBeside;       // mine: from this one to the other; lo, hi: the other's box
GaugeBeside gauge_beside(Mem *m, const GaugeForm *mine, const GaugeForm *other, unsigned threads);

// ---- for its own files
const char *gauge_at(Mem *m, V3 p);                              // (0.12, -0.3, 1.5)
const char *gauge_mm(Mem *m, double metres);                     // 0.4 mm, 3.2 cm, 1.5 m
/// Places that lie near each other as one, the most first; `reach`: how near.
GaugeSpots gauge_grouped(Mem *m, const GaugeSpots *l, float reach);
/// The first few places in words: `(..) on lid, (..) on hinge; 5 more`. `each`: says how much there is at each.
const char *gauge_where(Mem *m, const GaugeFile *f, const GaugeSpots *l, size_t most_, const char *(*each)(Mem *m, const GaugeSpot *s));
/// The nearest triangle to a point of those `lets` says yes to.
typedef bool (*GaugeLets)(const void *of, uint32_t tri);
bool gauge_near(const Bvh *b, V3 p, float far, GaugeLets lets, const void *of, Near *out);
