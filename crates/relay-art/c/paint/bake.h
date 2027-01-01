// src/tex/bake.rs in C: what a picture has to know of the model before it is painted: which face each pixel is on, which way a
// detailed model faces there, and what rays find round it (shade, edges, corners).
#pragma once
#include "mesh/bvh.h"
#include "paint/uv.h"
#include "tex/field.h"

typedef struct { float c[4]; } V4;
LIST(V4, V4s);

/// A light mesh with its places in the picture, and what a normal map is read by.
typedef struct {
    const Mesh *mesh;
    const Layout *layout;
    V4s tangent;                             // by corner
    V3s out;                                 // each point's direction with all its faces in it
    const V3 *normal;                        // by corner; these four NULL where the mesh has none
    const uint32_t *part, *leaf, *mat;       // by face
} Model;
/// The mesh is of triangles, its layout as long as it is.
Model bake_model(Mem *m, const Mesh *mesh, const Layout *layout, V4s tangent);
V4s bake_tangents(Mem *m, const Mesh *mesh, V2s uv);

/// Which face each pixel of a square is on, `ring` pixels past its pieces' edges too, and how many pixels more than one lies on.
Ids bake_raster(Mem *m, const Layout *l, size_t side, size_t ring, unsigned threads, size_t *twice);

/// A place of the surface.
typedef struct { V3 p, n; V2 flat; uint32_t part, leaf, mat; } Spot;
/// The surface under the pixel at `x`, `y` of a square `side` wide, and the way out of it. `on`: never past its face's edge.
Spot bake_spot(const Model *m, uint32_t face, size_t side, float x, float y, bool on, V3 *out);
/// The points of the face under a pixel, and its share of each.
Round bake_points(const Model *m, uint32_t face, size_t side, float x, float y);
/// The three ways a normal map is read by at a pixel, as an engine has them: none made one long.
void bake_frame(const Model *m, uint32_t face, size_t side, float x, float y, V3 out[3]);
V3 bake_way_in(const V3 frame[3], V3 way);                    // a direction as the map holds it in that

/// A detailed model over the light one: the same parts with their bevels, and more laid on them.
typedef struct High High;
/// The ways a detailed model's corners face, where they are no layer of its mesh: `corner` those of its first faces, three each; `point` those of its last points,
/// one each, for all other faces. Neither: its "normal", if it has one.
typedef struct { V3s corner, point; } HighWays;
/// Parts from `own` on are laid over whatever they touch. `cage`: how far out of the light surface rays start; 0 or less to find it. Both
/// meshes are read where they are for as long as it lives. The trees rays need are ten times as large as the mesh: they are made when first
/// asked for, and stay until `bake_high_bare`, which is to be the end of it too.
High *bake_high(Mem *m, const Mesh *mesh, uint32_t own, const Mesh *low, float cage, unsigned threads);
void bake_high_ways(High *h, HighWays ways);
/// What light comes to it past, where that is more than its own mesh: another part that touches it is no detail of it, and still keeps the light off. Its "part" layer is numbered as the mesh's.
void bake_high_round(High *h, const Mesh *all);
void bake_high_bare(High *h);
const Mesh *bake_high_mesh(const High *h);
float bake_cage(const High *h);
bool bake_high_by_place(const High *h);                       // nobody said how far out rays start: each place has its own
uint32_t bake_high_mat(const High *h, uint32_t face);         // what one of its faces is of, UINT32_MAX where it does not say

/// What a pixel took from the detailed model: how far down its ray, which face (NONE: it found nothing, so the light surface stands
/// for itself), and the way that faces as the normal map holds it.
typedef struct { float t; uint32_t face; V2 n; } Under;
LIST(Under, Unders);
/// `ways`: a normal map is wanted; without, `n` is 0 and a pixel has one ray in place of five.
Unders bake_under(Mem *m, const Model *model, High *h, Ids faces, size_t side, bool ways, unsigned threads, float *missed);
/// The points of one of its faces, and the share of each at a place on it.
Round bake_high_points(const High *h, uint32_t face, V3 p);
/// A place of the light surface moved onto the detailed one its ray found.
Spot bake_moved(const High *h, Spot s, V3 out, const Under *u);


// ---- proof.c: what of a bake is not as it should be, by part and place
/// The detailed model at a place: false where none is found. `up`: how far over the light one, below 0 under it; `free_`: 1 where no hard edge had the ray lean.
bool bake_reached(const High *h, const Spot *s, V3 out, Spot *there, float *up, float *free_);
void bake_high_grown(High *h, unsigned threads);             // asked before those three and `bake_reached`
bool bake_slit(const High *h, V3 p, V3 n, float gap);        // whether another side of it stands over the place, nearer than that
bool bake_hidden(const High *h, V3 p, V3 n);                 // whether other sides of it stand all round the place, as round the back of an eye in its head
bool bake_beside(const High *h, V3 p, float reach);          // whether what was laid over it is as near as that, whichever way it lies
float bake_off(const High *h, V3 p, V3 out, float reach);    // how far off, straight out of it or in, that lies which looks the same way; 0 where there is none in reach
uint32_t bake_near(const High *h, V3 p, V3 n, float reach, V3 *at);  // the face of it nearest to the place that looks no other way, seen from there; UINT32_MAX for none in reach
bool bake_high_laid(const High *h, uint32_t part);           // all of this part's detail is in what was laid over it
float bake_high_share(const High *h, uint32_t part);         // how much of this part rays found something of it over
size_t bake_high_own(const High *h);
bool bake_buried(const High *h, V3 p, V3 n);                 // whether a place of the light mesh, its face looking along `n`, lies within another piece of it
const Bvh *bake_high_keen(const High *h);                    // the hard edges of those parts
/// One line of it.
typedef struct { const char *check, *message, *fix; } BakeFlaw;
LIST(BakeFlaw, BakeFlaws);
/// `names`: of the light mesh's materials. `kept`: its places in the picture are the maker's own. `picture`: a normal map there is already, of `side` squared, x up the tangent, y up, z out,
/// NULL for the one that is baked from `high`. `door`: what mends it is said in the words of relay_art.py. `filled`: what else was read of the
/// heavy mesh has its neighbours' numbers where nothing was found.
typedef struct { const Model *model; High *high; Ids faces; size_t side; const char *const *names; size_t n; bool kept; const Rgba *picture; float bump; const char *const *parts; bool door, filled; } BakeProof;
/// A finished picture of `side` squared, 8 bits each of `deep` numbers.
typedef struct { const char *is; const uint8_t *p; size_t deep; } BakePicture;
LIST(BakePicture, BakePictures);
/// Pieces of the UVs too near each other, where that shows: `these` differ over the line between them, or, where there are none, the ways the detailed model faces. Without `these`
/// it is part of `bake_proved`, but for a `door`, which asks when its pictures are done.
BakeFlaws bake_crowded(Mem *m, const BakeProof *p, BakePictures these, unsigned threads);
/// The worst first, none where all is well. Only of parts whose detail is laid over them whole.
BakeFlaws bake_proved(Mem *m, const BakeProof *p, unsigned threads);
/// Where the UVs lie on one another, so that a place of the thing has the picture of another; nothing where that is little or meant. `faces`: bake_raster's; `parts`: names, or NULL.
BakeFlaws bake_overlaid(Mem *m, const Model *model, Ids faces, size_t side, const char *const *parts);

/// Works out every field that asks for rays (F_AO .. F_BESIDE), on a square `side` wide.
Probes bake_probes(Mem *m, const Model *model, High *h, Fields wanted, size_t side, unsigned threads);
/// The same for the last who asks `h` anything: its trees go as soon as they have been (bake_high_bare), before those for the rays that go out are made.
Probes bake_probes_last(Mem *m, const Model *model, High *h, Fields wanted, size_t side, unsigned threads);
/// What the rays round some places of a mesh meet, for each place a number for each field, before `bake_told`: each place turns its own way,
/// so neighbours are to be averaged first.
Floats bake_asked(Mem *m, const Mesh *mesh, Fields wanted, V3s p, V3s n, unsigned threads);
float bake_told(FieldIs is, float got);
