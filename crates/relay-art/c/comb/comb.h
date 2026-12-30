// Combing by hand: hair, fur, wool, bristles, grass, moss and feathers on any mesh by the same few means. What is told is a way for them to lie
// (lines, partings, swirls), how long, how thick and how thick together by place, how they hang together, and what cuts them; what comes back is the
// hairs alone, as strands, as strips with a picture or as shells, and what each of the three costs.
//
//   CombAsk a = comb_usual(COMB_FUR); a.length = 0.03; ..
//   CombGround g; why = comb_ground(mem, &on, &a, by, &g);  Why why = comb_grown(mem, &a, &g, threads, &mesh, &cost);
//
// Nothing here knows a recipe: said.c reads the call, made.c hands on what it said. All luck is from a hair's own number: the same on any threads.
#pragma once
#include "file/bytes.h"
#include "mesh/bvh.h"
#include "mesh/mesh.h"

typedef const char *Why;                                        // NULL: nothing is wrong
LIST(V3s, CombLines);
LIST(Mesh, CombMeshes);

typedef enum { COMB_HAIR, COMB_FUR, COMB_WOOL, COMB_BRISTLE, COMB_GRASS, COMB_MOSS, COMB_FEATHER, COMB_SORTS } CombSort;
typedef enum { COMB_STRANDS, COMB_STRIPS, COMB_SHELLS, COMB_HOWS } CombHow;
extern const char *const comb_sorts[COMB_SORTS], *const comb_hows[COMB_HOWS];

/// Which picture they wear: hairs (round ones), blades, feathers; or the slices of a pile.
typedef enum { COMB_OF_HAIR, COMB_OF_BLADES, COMB_OF_FEATHERS, COMB_OF_SLICES, COMB_PICTURES } CombPicture;
/// What a picture hangs on, colours in linear light: `color` in the middle of a hair, at its root and at its tip; `many`: hairs beside each other on a
/// strip; `curl` how much they wave there; `clump` how far they run together to a point; 0 to 1.
typedef struct { CombPicture of; V3 color, root, tip; uint32_t many, seed; float curl, clump, wet, blunt; } CombDraw;

typedef struct { V3 at; float turn, reach; } CombSwirl;         // hair goes out from it at 0 degrees, round it at 90
LIST(CombSwirl, CombSwirls);

/// Metres, degrees and shares. What a field may say by place is in CombGround, which has it for each point.
typedef struct {
    CombSort sort;
    CombHow how;
    uint32_t n, tris, seed;                                     // n: hairs, 0 for `density`; tris: at most
    float density;                                              // hairs a square metre
    float length, wide, lock;                                   // the usual hair's, how thick one is, how wide a lock of them
    float lift, fall, stiff, uneven;                            // degrees off the skin at its root; how much its weight bends it; how little it follows the skin; how much one is shorter than the next
    float wave, curl, turns, frizz, clump, wet;                 // curl: how wide a curl goes, metres; turns: how often in a metre
    float cover;                                                // how many times over strips hide what is under them
    enum { COMB_ALL, COMB_FACING, COMB_SIDES } on; V3 side;     // only on faces that look this way, or on upright ones
    bool has_way; V3 way;                                       // where nothing nearer says how it lies
    CombLines lines, parts, into;
    CombSwirls swirls;
    float reach;                                                // how far a line's word goes; 0: as far as the next one
    uint32_t plait;                                             // of `into`: how many ropes are laid of it, 0 none
    float thick; bool has_tied; Floats tied;                    // how thick it is there, metres (0: as its hairs ask); the shares of its length at which it is bound
    CombMeshes cut, within;                                     // hair ends where it comes into the one and where it leaves the other
    uint8_t level;                                              // 0 near by, up to 3
} CombAsk;
CombAsk comb_usual(CombSort sort);
/// The same with every number one that can be worked with: none where it is none, no place farther off than 100 km. First of all, whoever asks.
CombAsk comb_counted(Mem *m, const CombAsk *a);

/// The skin it grows on, points close enough to show each field: for each how much grows there (0 to 1), how long (a share of `length`), and the shares by
/// which lift, curl and the second colour are said by place; and which way hair lies there, no longer than one. bare:
/// triangles on which none grows, whatever is said, empty for none.
typedef struct { V3s at, up, flow; Tris tris; Flags bare; Floats grows, length, lift, curl, mix; float size, cell; Bvh tree; } CombGround;
/// Points on a mesh with what is `up` there; the fields all 1, `mix` 0. `by_place`: something is said by place, so the points lie close.
Why comb_ground(Mem *m, const Mesh *on, const CombAsk *a, bool by_place, unsigned threads, CombGround *out);
/// Where one colour ends and the other begins between its points: the edges `mix` passes a half on, and those cut there, `t` of the way from `a` to `b`.
typedef struct { uint32_t a, b; float t; } CombEdge;
LIST(CombEdge, CombEdges);
CombEdges comb_borders(Mem *m, const CombGround *g);
void comb_bordered(Mem *m, CombGround *g, CombEdges at, unsigned threads);
/// Which way hair lies on it: the lines, then the way, then what the kind does by itself. Partings and swirls are asked of `comb_lies`.
void comb_combed(Mem *m, const CombAsk *a, CombGround *g, unsigned threads);

/// What it came to. how: as it was made, which from afar is not always as it was asked; fewer: `tris` was less than it wanted, so there are fewer and wider ones.
typedef struct { uint32_t hairs, locks, slices; float area, longest, wide; CombHow how; bool fewer; } CombCost;
Why comb_grown(Mem *m, const CombAsk *a, const CombGround *g, unsigned threads, Mesh *out, CombCost *cost);
CombPicture comb_picture(CombSort sort, CombHow how);
bool comb_tight(const CombAsk *a);

// ---- the picture, and where each thing lies on it
enum { COMB_SIDE = 1024, COMB_CARDS = 7, COMB_BLADE_TILES = 8, COMB_VANES = 4, COMB_SLICES = 16 };
/// From its left and top, how wide and how high, 0 to 1.
typedef struct { float c[4]; } CombTile;
CombTile comb_tile(CombPicture of, CombHow how, uint32_t k);
/// `x` 0 to 1 across, `v` 0 at the root to 1 at the tip.
V2 comb_on(CombTile t, float x, float v);
typedef struct { Bytes color, way, orm; } CombPictures;         // PNGs; orm empty where it has none
void comb_draw(Mem *m, const CombDraw *d, unsigned threads, CombPictures *out);
