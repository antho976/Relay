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
typedef struct { const char *name; uint32_t mat; size_t from, to; bool has_way, has_uv, has_color, has_tan; size_t points, nan_way, nan_uv; } ProbePart;      // nan_: how many of its points have a normal or a UV that is no number
LIST(ProbePart, ProbeParts);
/// Where a node stands and what it hangs on: PROBE_NONE where on nothing.
typedef struct { const char *name; uint32_t up; V3 at; } ProbeNode;
LIST(ProbeNode, ProbeNodes);
/// A picture as it lies in the file; `p` NULL: it is not in there, and `why`.
typedef struct { const uint8_t *p; size_t n; const char *why; } ProbeImage;
LIST(ProbeImage, ProbeImages);
LIST(Mesh, ProbeHulls);
LIST(const char *, ProbeSaid);
/// Numbers of the file's own at its points, those a maker says hair by (groom/own.h): `each` a point; `has`: whether its surface has them. A way is turned as the file is.
typedef struct { const char *name; size_t each; Floats of; Flags has; } ProbeMark;
LIST(ProbeMark, ProbeMarkeds);
struct DyedNumbers;
typedef void (*ProbeHears)(const char *stuff, const struct DyedNumbers *n);       // what was measured of a stuff's pictures (skin_of/), for setting a bound
typedef enum { PROBE_COLOR, PROBE_ROUGH, PROBE_NORMAL, PROBE_DARK, PROBE_GLOW, PROBE_KINDS } ProbeKind;
/// Of a material: which picture, on which set of UVs, and what the file lays between them (KHR_texture_transform).
typedef struct { uint32_t image; unsigned set; double by[2], size[2], turn; } ProbeTex;
typedef struct { const char *name; ProbeTex tex[PROBE_KINDS]; float color[4], metal, rough, bump; bool clear, cut, both, unlit, glows, plain_said, layered;
                 float glow[3]; bool blend, metal_said, bare_light; } ProbeMat;      // clear: one sees through it; cut: by its alpha; both: seen from both sides; unlit: shown as it is painted; glows: it shines by itself; plain_said: the file has a metallicFactor or a roughnessFactor; layered: a coat, a sheen or a thin film lies over its colour
// blend: laid over what is behind it (alphaMode BLEND); metal_said: how much of a metal it is, or how rough, is said somewhere; bare_light: drawn with no light on it
LIST(ProbeMat, ProbeMats);
/// A version for far off (MSFT_lod, or a node named .._LOD1 beside what it stands for): seen only from there, so none of the parts.
typedef struct { const char *name; uint32_t of; Mesh mesh; } ProbeFar;     // of: its node's place among those that have one: all of one level together
LIST(ProbeFar, ProbeFars);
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
    ProbeMarkeds marks;
    ProbeFars fars;
    ProbeHulls hulls;            // what is named UCX_ and the like: for a game to bump into, not seen
    size_t nodes, clips, bones, lines;       // lines: how many surfaces of points or lines there are, which are not looked at
    ProbeSaid left;              // what of it is not looked at, in words (probe_plain)
    ProbeNodes stands;           // each node of its scene
    Ids node;                    // of each part: which of those
    const char *name;            // of its first mesh that is seen; NULL: it has none
    bool ours;                   // this tool wrote it
    bool marked;                 // whoever looks at pictures sets it: what is found says its faces and edges too
    ProbeHears hears;            // NULL but for skin_of/test_measure.c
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

/// Where somebody who goes round it looks at a face from the side a game does not draw: which triangle of `mesh`, from which view, where. seen.c
typedef struct { uint32_t tri, view; V3 at; } ProbeWrong;
LIST(ProbeWrong, ProbeWrongs);
typedef struct { V3 from; float cell; size_t shown; } ProbeView;        // `cell`: how wide what one ray stands for is, metres; `shown`: how many of them met anything
LIST(ProbeView, ProbeViews);
typedef struct { ProbeViews views; ProbeWrongs wrong; Ids looks; size_t shown; } ProbeSeen;     // `looks`: how many rays each triangle of `mesh` was seen by as it should be; `shown`: all that met anything
/// The points that lie together made one, and what hangs together by them.
typedef struct { uint32_t part; size_t tris, open; double area, volume; V3 lo, hi, mid; int64_t holes; bool closed, sheet; } ProbePiece;
LIST(ProbePiece, ProbePieces);
/// What a back that one sees is: of a surface with a hole, of an open sheet, of a piece all inside out, of one whose neighbours look opposite ways, or of an inner wall.
typedef enum { PROBE_HOLE, PROBE_SHEET, PROBE_INSIDE, PROBE_TURNED, PROBE_THROUGH, PROBE_BACKS } ProbeBack;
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
    size_t aloft;                // how many pieces hang in the air; `gap`: of the furthest off where it is, and how far from the nearest thing
    ProbeSpot gap;
    ProbeSpot gapes;             // the widest hole that one looks in through and that is as open as it is long, `much` round; none of it where a plank only ends at another
    ProbeSeen seen;
    float back[PROBE_BACKS];     // of all one sees from one side the share that is backs a game does not draw, from where that is most
    float turned;                // of `back[PROBE_INSIDE]` what is of closed pieces, of which there is no doubt
} ProbeForm;
ProbeSeen probe_seen(Mem *m, const ProbeFile *f, const ProbeForm *o, unsigned threads);
/// Only its points made one, its edges and its box: what `probe_beside` needs of the other.
ProbeForm probe_shape(Mem *m, const ProbeFile *f, unsigned threads);
void probe_pieces(Mem *m, const ProbeFile *f, ProbeForm *o);        // of a shape: which hang together, as probe_form has them
ProbeForm probe_form(Mem *m, const ProbeFile *f, unsigned threads, ProbeFinds *out);
/// How the faces of one part lie to the file's own normals, in shares of its area: `turned`: more than 120 degrees off, `leaning`: between 90 and that, `none`: a normal that is nothing or no number.
/// `twins`: turned, but the same face lies there the right way round too, as where both sides of a leaf are made. `meant`: a stuff drawn from both sides whose normals are bent
/// (taken from the skin under a hair, from a ball round a tree), so that some look away from them; `out`: which way the turned ones look by their corners, 1 outward, -1 inward, 0 no telling.
typedef struct { double area, turned, leaning, none, twins, out; size_t faces, many; bool meant; ProbeSpots at; } ProbeWay;
/// Of each part; and of each triangle whether it looks the other way than its normals and was not meant to.
typedef struct { ProbeWay *p; size_t n, cap; Flags wrong; } ProbeWays;
ProbeWays probe_ways(Mem *m, const ProbeFile *f);
/// The part of probe_form that costs little: its pieces, what is seen of it, its edges, and its faces by themselves.
ProbeForm probe_sides(Mem *m, const ProbeFile *f, unsigned threads, ProbeFinds *out);
/// Feet that do not stand where the others do: `at`: each, its `much` metres off and its `part` a triangle of it. `level`: 0: they do not reach the ground; else it is one that goes
/// under what so many others stand on. Nothing where that may be meant: a foot raised by more than 3 % of its height, one unlike the others, more in the air than on the ground.
typedef struct { ProbeSpots at; size_t level; } ProbeFeet;
ProbeFeet probe_feet(Mem *m, const Mesh *s, V3 lo, V3 hi, const Bvh *tree);      // points in one place made one; `tree` over its triangles
void probe_out(Mem *m, const ProbeFile *f, const ProbeForm *o, unsigned threads, ProbeFinds *out);       // what lies under a piece and comes out through it (out.c)
/// Of a stuff: what its UVs and pictures are, for who asks for all of it.
/// `bends`, `shade`: what was measured of the normal picture's way round, and how much its colour goes with its occlusion, for the tests.
typedef struct { const char *name; size_t tris, charts, wide, high; double area, seams, used, twice, texel[3], stretched; float worst; bool uv, tiles; const char *maps; double bends[2], shade; } ProbeSkin;     // texel: pixels a metre, of 5, 50 and 95 in 100 of the surface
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
