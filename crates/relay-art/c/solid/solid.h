// Solids: what a shape is as numbers, and the mesh it comes to. The C of src/shapes.rs, solid.rs, burst.rs and spill.rs; hulls are
// in hull.h, what cuts and joins bodies in body.h, sculpting in sculpt.h.
//
// How a mesh goes in and comes out: a `Shape` is plain data its maker owns (its memory is to outlast the call); `shape_mesh` makes a
// `Mesh` (mesh/mesh.h) of it in the caller's `Mem`, its lists its own. What cannot be made is answered with why, in words for whoever
// wrote the recipe (text of `mem`, or a constant); NULL is well, and only then is there a mesh.
//
// Layers a shape's mesh carries: "uv" (corner, V2, metres), "wear" and "inner" (face, F32: rubbed 0 to 1; 1 where a cut made it),
// "strip" (an ornament's), and points' marks, "mark:<name>" (point, F32). `solid_placed` turns "inner" into "mat", and adds
// "part" (face, U32) and "rand" (face, F32).
#pragma once
#include "solid/close.h"
#include "solid/rim.h"
#include "mesh/mesh.h"

typedef const char *Why;                    // NULL: nothing is wrong
LIST(D2s, Flats);                           // outlines on the flat
LIST(D3s, Rings);                           // loops in the room

typedef struct Shape Shape;
LIST(Shape, Shapes);
typedef struct Sculpt Sculpt;               // sculpt.h

typedef enum {
    // ---- made from nothing
    SHAPE_BOX, SHAPE_SHEET, SHAPE_LATHE, SHAPE_TUBE, SHAPE_LOFT, SHAPE_MESH,
    // ---- another shape, `of`, worked on
    SHAPE_MIX, SHAPE_MOVED, SHAPE_BEVEL, SHAPE_THICKEN, SHAPE_SMOOTH, SHAPE_FEWER, SHAPE_DENSE, SHAPE_WARP, SHAPE_ROUGH, SHAPE_STRUCK, SHAPE_BURST,
    SHAPE_SPILL,                            // on several: `spill.on`, not `of`
    SHAPE_SCULPT,
    SHAPE_FILE,                             // a model that was read: `Makers.file`
    // ---- made by a part of its own, which is handed in: `Makers`
    SHAPE_CLOTH, SHAPE_BODY, SHAPE_OPENWORK, SHAPE_MODEL,
    SHAPE_KINDS
} ShapeIs;
typedef enum { MIX_CUT, MIX_JOIN, MIX_KEEP } MixHow;
typedef enum { WARP_BEND, WARP_TWIST, WARP_TAPER } WarpHow;

/// A box `size` long, centred on its origin, its edges rounded by `bev` in `seg` steps.
typedef struct { D3 size; double bev; uint32_t seg; } ShapeBox;
/// A flat outline in xy with holes, `t` thick from z = 0 up, its rims rounded by `bev`.
typedef struct { D2s outer; Flats holes; double t, bev; uint32_t seg; } ShapeSheet;
/// An (r, z) outline turned round z in `seg` steps. `rim`: which of its bands are worn.
typedef struct { D2s prof; uint32_t seg; Ids rim; bool inside; } ShapeLathe;
/// A round bar through `pts`, `radii` one a point (the first for those that have none).
typedef struct { D3s pts; Reals radii; uint32_t seg; bool cap, closed; } ShapeTube;
/// Skinned between loops of the same length. `wear`: which bands are worn.
typedef struct { Rings loops; bool cap[2]; Ids wear; } ShapeLoft;
/// Triangles as they are; `uvs` by point, or none at all.
typedef struct { V3s at; Tris tris; V2s uvs; bool has_uvs; } ShapeMesh;
typedef struct { MixHow how; Shapes with; } ShapeMix;
/// Edges sharper than `sharp` degrees rounded `r` wide; only those in the box `lo` to `hi` where `boxed`.
typedef struct { double r; uint32_t seg; double sharp; bool boxed; D3 lo, hi; } ShapeBevel;
typedef struct { uint32_t steps; double sharp; } ShapeSmooth;
/// To so many triangles (0: as few), no farther off than `error` (0: however far).
/// Not fewer of its own, but rows of faces laid anew over it (c/retopo): which halves are to be alike (0: looked for, 8: none, else 1 x, 2 y, 4 z added up), from
/// how many degrees an edge stays one, how much finer where it is round, and what rows go round: so many places, each with how far out.
typedef struct { uint8_t halves; double sharp, curve; D3s at; Reals r; } ShapeRows;
typedef struct { uint32_t tris; double error; const ShapeRows *rows; } ShapeFewer;
/// By degrees, degrees, or its size at the far end, along `axis`; from its own ends where not `has`.
typedef struct { WarpHow how; double amount; uint32_t axis; bool has_from, has_to; double from, to; } ShapeWarp;
typedef struct { double amount, size; uint64_t seed; } ShapeRough;
/// Blown open from within: how far its strips are bent out (degrees), how many, from what share of its height on. `piece`: 0 the
/// shell that stays, 1 the lid that flew, from 2 on a scrap of its side.
typedef struct { double open; uint32_t petals; double start; uint32_t seed, piece; } Torn;
/// Where it was hit, for crack/dent.c: as what it gives (a `CrackStuff`), the places, the way the blows went and wood grows (0: straight in, along its
/// length), how far out and how deep (0: as is usual).
typedef struct { int of; D3s at; D3 way, grain; double r, deep; uint64_t seed; } Dented;
/// Something wet: where it is let go, how many runs leave there, how wide, how long the longest, how wide its pools are.
typedef struct { D3 at; uint32_t runs; double wide, length, pool; uint32_t seed; } Spill;
typedef struct { Shapes on; Spill how; } ShapeSpill;
typedef struct { const char *path, *only; } ShapeFile;      // `only`: the faces of that material; NULL for all

struct Shape {
    ShapeIs is;
    uint32_t line;                         // of the recipe, for a mistake; 0: none
    const Shape *of;                        // always there from SHAPE_MIX to SHAPE_BURST and for SHAPE_SCULPT
    union {
        ShapeBox box;
        ShapeSheet sheet;
        ShapeLathe lathe;
        ShapeTube tube;
        ShapeLoft loft;
        ShapeMesh mesh;
        ShapeMix mix;
        Xf moved;
        ShapeBevel bevel;
        double thicken;                     // how thick: inward; outward below 0
        ShapeSmooth smooth;
        ShapeFewer fewer;
        double dense;                       // no edge longer than this
        ShapeWarp warp;
        ShapeRough rough;
        Torn burst;
        Dented struck;
        ShapeSpill spill;
        const Sculpt *sculpt;
        ShapeFile file;
        const void *other;                  // what the part that makes it knows it by
    };
};

/// What this part needs of those above it. Everything may be NULL where no shape asks for it; one that does is then answered so.
typedef struct Makers Makers;
struct Makers {
    void *of;                               // handed back to each of these
    unsigned threads;
    bool (*go_on)(void *of);                // false: nobody waits any more, and the answer is SOLID_LEFT
    /// Makes a SHAPE_CLOTH, SHAPE_BODY, SHAPE_OPENWORK or SHAPE_MODEL.
    Why (*make)(void *of, Mem *mem, const Shape *s, const Makers *by, Mesh *out);
    /// A SHAPE_MODEL whose skin is as fine as a sculpted one; and how many triangles it wants (0: it does not say).
    bool (*fine)(void *of, const Shape *s);
    uint32_t (*usual)(void *of, const Shape *s);
    /// A model that was read: its mesh, and the names of its materials ("mat" by face); NULL when it was not.
    const Mesh *(*file)(void *of, const char *path, const char *const **mats, size_t *n);
    const struct SculptNeeds *sculpt;       // sculpt.h
    /// A mesh laid in clean rows, `tris` of them.
    Why (*rows)(Mem *mem, const Mesh *m, const ShapeRows *rows, const Xf *lies, size_t tris, unsigned threads, Mesh *out);
    float look;                             // for a look alone: metres, no sculpted skin is finer, whatever it says; below 0 that share of its longest side; 0: as it is asked
    const SolidClose *close;                // with it: for a close look
    bool alone;                             // several shapes are made one after the other, by who asks: it holds a lock that their making may ask for
};
/// Never finer than all of it wants, whatever it was reckoned from.
static inline float solid_look(const Makers *by, float size) { return by->look < 0.f ? -by->look * size : mostf(by->look, size / 450.f); }
extern const char SOLID_LEFT[];             // compare the answer's address with it

/// A shape as a mesh, in its own space.
Why shape_mesh(Mem *mem, const Shape *s, const Makers *by, Mesh *out);
/// Its points bent, twisted or tapered; nothing else of it is looked at.
Why solid_warped(Mem *mem, Mesh *m, const ShapeWarp *w);
/// Every file a shape reads, each once, added to `out`; what a cloth, a body or a model of it reads is asked of `more`.
typedef struct { const char **p; size_t n, cap; } Paths;
void shape_files(Mem *mem, const Shape *s, void (*more)(void *of, const Shape *s, Paths *out), void *of, Paths *out);

/// How a part of an asset lies in it and is unwrapped.
typedef struct { Xf xf; uint32_t grain; bool box_uv; double uvscale, wear_all; bool offset; double sharp; } Placing;       // `sharp`: its own, in degrees; 0 for the asset's
/// A part's mesh with what a part has, in its place. `slot`: its material's; `inner`: that of what a cut made.
void solid_placed(Mem *mem, Mesh *m, const Placing *p, const char *asset, uint32_t index, uint32_t slot, uint32_t inner);
double solid_random(const char *asset, uint32_t index, uint32_t which);
/// UVs in metres from the side each face looks to most, the grain along u.
void solid_box_uv(Mem *mem, Mesh *m, size_t grain, double uvscale, D2 off);

// ---- fewer triangles (thin.c)
/// About `tris` triangles, or as few as stay within `error` metres (0: no limit). Points kept are points there were.
Why solid_fewer(Mem *mem, const Mesh *m, size_t tris, float error, Mesh *out);
Why solid_fewer_far(Mem *mem, const Mesh *m, size_t tris, Mesh *out);       // of a prop, for its smaller versions: to the number, if a sculpted one's seams have to go for it
Why solid_fewer_over(Mem *mem, const Mesh *m, size_t tris, Mesh *out);      // over the seams of its picture, each triangle that lies across one laid on one side of it: of a picture in small pieces they are all that would be left
Why solid_fewer_sewn(Mem *mem, const Mesh *m, size_t tris, Mesh *out);
enum { MOST_POSES = 10 };
/// `poses`: where its points are in some of its poses, each as long as the mesh has points.
Why solid_fewer_posed(Mem *mem, const Mesh *m, size_t tris, const V3s *poses, size_t n, bool loose, Mesh *out);
/// No further than `error` metres, whether that reaches its number or not; 0 for as far as it takes. `loose`: 1 along its seams, 2 over them.
Why solid_fewer_within(Mem *mem, const Mesh *m, size_t tris, float error, const V3s *poses, size_t n, int loose, Mesh *out);
/// `finer`: a number a point, so many times the triangles there are left where it is as where it is 1; what counts is one against another.
Why solid_fewer_finer(Mem *mem, const Mesh *m, size_t tris, const Floats *finer, Mesh *out);
Why solid_fewer_flat(Mem *mem, const Mesh *m, size_t tris, Mesh *out);
Why solid_fewer_turned(Mem *mem, const Mesh *m, float error, Mesh *out);
// ---- sparse.c
/// How something is thinned to so many triangles.
typedef Why (*SolidThin)(void *of, Mem *mem, const Mesh *m, size_t tris, Mesh *out);
Why solid_thin_far(void *of, Mem *mem, const Mesh *m, size_t tris, Mesh *out);          // solid_fewer_far, as one of those
/// By `thin`; where that took a whole kind of small pieces, or a large form for their sake, each kind by itself (`fair`): of what is small and many some
/// are left out and the others grown. `kind`: of what each triangle is, or none.
Why solid_sparser(Mem *mem, const Mesh *m, size_t tris, SolidThin thin, void *of, Ids kind, bool *fair, Mesh *out);
/// What of `was` lies too far from all of `is` to be told as still there: of each kind the share, how much of the whole that kind is, and one place.
typedef struct { uint32_t kind; double share, of_all; V3 at; } SolidGone;
LIST(SolidGone, SolidGones);
SolidGones solid_gone(Mem *mem, const Mesh *was, const Mesh *is, Ids kind, unsigned threads);
#define SOLID_LOST .5                       // a kind with so much of it gone is lost
static inline bool solid_broken(const SolidGone *g) { return g->share > .75 && g->of_all > .05; }   // and here nobody would take it for the same thing
/// For a version whose number nobody asked for: `io`, `m` thinned to `tris`, stays as it is unless a kind is lost in it; then each kind gets a share of its
/// own, and as that will not do more triangles, to `most`. False: it is broken still.
bool solid_sound(Mem *mem, const Mesh *m, size_t tris, size_t most, SolidThin thin, void *of, Ids kind, unsigned threads, Mesh *io);
/// Of the places `was` had skin at, a twelfth of it across each, how many have little of it left, as a wall that is laths now, and where most went.
double solid_bare(const Mesh *was, const Mesh *is, V3 *at);
/// `which`: a byte a triangle once it is triangulated.
Why solid_fewer_of(Mem *mem, const Mesh *m, Flags which, float error, Mesh *out);

// ---- a whole asset brought to one number (spare.c)
#define SPARE_WAYS "ways"                   // a normal a corner had before its part was thinned (none: it is found anew); finish_asset takes it
/// `mesh`: triangles, "normal" by corner. `much`: how much finer than the rest it stays. `loose_uv`: its picture is laid anew afterwards.
typedef struct { const Mesh *mesh; float much; bool held, loose_uv; } SparePart;
typedef struct { float off; size_t tight; } SpareTold;                      // the farthest a point went off, metres; how many went nearer to the next skin than they should
/// Triangles are taken where they show least till `most` are left of all parts, which is what it answers, or more where no more can go. `out`: of each part the
/// mesh, without faces where nothing went. The same whatever `threads` is.
size_t solid_spare(Mem *to, const SparePart *parts, size_t n, size_t most, unsigned threads, Mesh *out, SpareTold *told);

/// Three octaves of smooth noise, about -1 to 1.
double solid_noise(D3 p, uint64_t seed);
/// A corner's UV at `p` on a triangle, going on past its edges as it goes in it.
V2 solid_mix(V3 p, const Tri3 *on, const V2 uv[3]);
/// Each point's way: its faces', the larger counting more.
V3s solid_normals(Mem *mem, const Mesh *m);
/// The meshes as one.
Mesh solid_joined(Mem *mem, const Mesh *const *of, size_t n);
/// The triangles of a mesh with the layers a solid carries and no other.
Mesh solid_plain(Mem *mem, const Mesh *m, unsigned threads);

/// A mesh broken in `n`, each piece about its own middle, which is in `middles`; broken faces have `slot` in "mat".
typedef struct { Mesh *p; size_t n, cap; } Meshes;
Why solid_shatter(Mem *mem, const Mesh *const *parts, size_t many, size_t n, uint64_t seed, D3 along, const D3 *hit, uint32_t slot, unsigned threads, Meshes *out, V3s *middles);

/// What each face of a broken body is of, as `inner` has it: 1 what the break left, which takes `slot` and lies on its picture in metres; else less its own material.
void solid_piece_said(Mem *mem, Mesh *m, uint32_t part, float rand, uint32_t slot);

Why solid_burst(Mem *mem, const Mesh *m, const Torn *how, unsigned threads, Mesh *out);
Why solid_spill(Mem *mem, const Mesh *on, const Spill *how, unsigned threads, Mesh *out);
