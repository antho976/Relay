// What a modeller reaches for past cutting and bevelling, and an asset made ready for a game. The C of src/model, finish.rs,
// hollows.rs, round.rs, and of src/gltf.rs and crates/relay-solid what reads a model somebody else made.
//
// A step (`Op`) is plain data its maker owns; a shape that is one is SHAPE_MODEL (solid/solid.h) with the Op as `other`. What cannot be
// made is answered with why (`Why`), in words for whoever wrote the recipe.
//
// Handed in, `ModelNeeds`: flat outlines cut, joined and grown (the Rust uses manifold's CrossSection over Clipper2), slices of a
// body, and OP_OTHER, what world, forge and vehicle make (world::grow, forge::make, tie, fasten, hat, vehicle::make: each larger than
// this whole part). Fields to strew by are asked of `Makers.sculpt`, as sculpting asks them.
#pragma once
#include "solid/solid.h"
#include "solid/sculpt.h"

// ---- lines, and what runs along them (curve.c). A line is a list of points.
D3s curve_clean(Mem *mem, D3s p);                               // no point on top of the one before
double curve_long(D3s p, bool closed);
D3s curve_even(Mem *mem, D3s p, size_t n, bool closed);         // in `n` equal steps: n + 1 points, or n when closed
D3s curve_spline(Mem *mem, D3s p, bool closed, size_t each);    // smooth through points, `each` steps between two
D3s curve_fair(Mem *mem, D3s p, bool closed, size_t each);      // the same with its bend running on, for what shines
D2s curve_eased(Mem *mem, D2s p, double sharp);                 // an outline's corners up to `sharp` degrees gone round in arcs
D3s curve_hang(Mem *mem, D3 a, D3 b, double slack, size_t n);
D3s curve_helix(Mem *mem, double r, double r2, double turns, double h, size_t each);
/// A place on a line: which way it goes, what is right and what is up there, how far along it is; at a corner which way it turns and
/// how much wider a section is that lies in the mitre.
typedef struct { D3 at, t, x, y; double run; D3 bend; double much; } Frame;
LIST(Frame, Frames);
D3 frame_put(const Frame *f, double x, double y);
/// Frames that turn no more than the line does. `up` (may be NULL): what is up all the way.
Frames curve_frames(Mem *mem, D3s p, bool closed, const D3 *up);
extern const char *const CURVE_SECTIONS[21];
/// A section by name, `w` across and `h` high, counter-clockwise; none for a name that is none.
D2s curve_section(Mem *mem, const char *name, double w, double h, size_t seg);

typedef struct {
    D3s path;
    Flats sections;                         // one for all of the way, or one for each point
    D2s scale;                              // across and up; one, or one each
    Reals twist;                            // degrees at each point
    bool closed, cap[2], has_up;
    D3 up;
} Sweep;
typedef enum { ROPE_LAID, ROPE_FLAT, ROPE_ROUND } RopeHow;
typedef struct { D3s path; double r; uint32_t strands; RopeHow how; double pitch; bool closed; uint32_t seg; bool bound; } Rope;
typedef enum { LINK_OVAL, LINK_ROUND, LINK_SQUARE, LINK_STUD } LinkHow;
typedef struct { D3s path; double wire, link[2]; LinkHow how; double turn; bool closed; uint32_t seg; } Chain;
typedef struct { double r, h, pitch, deep; uint32_t seg; bool inside; } Thread;
Why curve_sweep(Mem *mem, const Sweep *s, Mesh *out);
Why curve_rope(Mem *mem, const Rope *s, Mesh *out);
Why curve_chain(Mem *mem, const Chain *s, Mesh *out);
Why curve_thread(Mem *mem, const Thread *s, Mesh *out);

// ---- flat outlines: handed in
LIST(Flats, Regions);
typedef struct {
    void *of;
    /// Outlines joined, each once round, holes the other way round (CrossSection::new). The rest take what this gives.
    Flats (*clean)(void *of, Mem *mem, Flats loops);
    Flats (*grown)(void *of, Mem *mem, Flats a, double by, bool round, double miter);   // offset; below 0 shrunk; not `round`: mitred
    Flats (*plain)(void *of, Mem *mem, Flats a, double near);                           // simplify
    Flats (*less)(void *of, Mem *mem, Flats a, Flats b);
    Regions (*apart)(void *of, Mem *mem, Flats a);                                      // each outline with its holes
    /// Where planes z = at[i] go through a closed mesh.
    Why (*slices)(void *of, Mem *mem, const Mesh *m, const double *at, size_t n, Flats *out);
} Flatwork;

// ---- copies, and what lies on flat faces (place.c)
typedef struct { uint32_t which; Xf xf; } Put;
LIST(Put, Puts);
typedef enum { SIDE_WAY, SIDE_SIDES, SIDE_ALL } SideIs;
typedef struct { SideIs is; V3 way; } FaceSide;
extern const char *const PLACE_SIDES[12];
bool place_side(const char *name, FaceSide *out);
typedef struct { bool is; D3 lo, hi; } In;                      // only what lies in this box
typedef struct { Xf xf; Flats region; double area; } Patch;     // a flat part of a body: where its plane is, and its outline there
LIST(Patch, Patches);
Patches place_patches(Mem *mem, const Mesh *m, const FaceSide *side, const In *in, const Flatwork *flat, unsigned threads);
Xf place_standing(V3 at, V3 n, float turn, float scale);
bool place_inside(Flats loops, double x, double y, double near);
Why place_copies(Mem *mem, const Mesh *of, size_t n, Puts at, unsigned threads, Mesh *out);
typedef struct {
    Maybe density, gap;                     // to a square metre; room between two
    bool has_n;
    uint32_t n;
    const struct Field *by;                 // where they lie, 0 to 1; NULL: everywhere
    uint64_t seed;
    double align, turn, lean, scale[2], sink, slope[2];
    bool overlap;
} Scatter;                                  // of `many`, on `on`
typedef struct { FaceSide side; double every, inset; bool fill, corners; In in; } Studs;            // of `of`, on `on`

// ---- bodies given another form (form.c)
typedef struct { uint32_t n[3]; V3s push; } Lattice;            // x first, then y, then z
typedef struct { D3s path; uint32_t axis; bool closed, has_up, fit; D3 up; } Follow;
typedef struct { bool has_way; V3 way; double off; } Wrap;      // of `of`, on `on`
typedef struct { FaceSide side; double inset, deep, bev; In in; } SetIn;
typedef struct { uint32_t axis; Reals at; Maybe every; double w, deep; } Grooves;
typedef struct { FaceSide side; double size, high, inset, share; uint64_t seed; In in; } Greeble;   // on `on`
typedef struct { double r, grow; Maybe cell; bool has_tris; uint32_t tris; } Fuse;                  // of `many`
D2s form_gear(Mem *mem, uint32_t n, double m, bool inside);
Flats form_holes(Mem *mem, const char *how, double w, double h, double cell, double wall, double rim);
/// Turned in more steps than it was: what melts should not show the sides it had.
Shape form_rounder(Mem *mem, const Shape *s);

// ---- meshes put in order (order.c)
typedef struct { double weld, loose; bool close; } Mend;
typedef struct { Maybe size, height; const char *pivot, *up; } Fit;
typedef struct { double band[2]; uint32_t along; } Trim;
Why order_halves(Mem *mem, const Mesh *m, uint32_t axis, bool above, unsigned threads, Mesh *out);
Why order_remesh(Mem *mem, const Mesh *m, float edge, float sharp, unsigned threads, Mesh *out);
Why order_mend(Mem *mem, const Mesh *m, const Mend *s, unsigned threads, Mesh *out);
Why order_fit(Mem *mem, Mesh *m, const Fit *s);
Why order_trim(Mem *mem, const Mesh *m, const Trim *s, unsigned threads, Mesh *out);
size_t order_chain(size_t tris, double share[4]);               // shares of the triangles sparser versions want; how many
double order_screen(size_t k);                                  // how much of the screen the k-th of them is for, from 1 on
Meshes order_convex(Mem *mem, const Mesh *m, size_t most, unsigned threads);
bool order_round(Mem *mem, const Mesh *m, const char *how, Mesh *out);                 // "box", "ball", "capsule"

// ---- letters and drawn outlines (text.c, font.c)
typedef struct { D2s outer; Flats holes; } Letter;
LIST(Letter, Letters);
extern const char *const LETTER_FONTS[3];
/// The bytes of the two fonts, serif and sans (assets/fonts): whoever starts the program reads them.
typedef struct { const uint8_t *p; size_t n; } FontFile;
typedef struct { FontFile serif, sans; } Fonts;
Letters letter_regions(Mem *mem, Flats loops, const Flatwork *flat);
/// A text's outlines (UTF-8), capitals `size` high; `align` 0 starts at x = 0, 0.5 is about it, 1 ends there.
Why letter_written(Mem *mem, const char *text, double size, const char *font, double spacing, double align, double wide, const Fonts *fonts, const Flatwork *flat, Letters *out);
void letter_middle(Letters *l, double size);
Why letter_svg(Mem *mem, const char *d, const Maybe *size, Flats *out);
Shape letter_slab(Mem *mem, Letters l, double t, double bev);     // `t` thick from z = 0 up, one solid
Shape letter_tubes(Mem *mem, Letters l, double r, double z);      // glass bent along the outlines

// ---- a step of a solid (work.c)
typedef enum {
    OP_COPIES, OP_SCATTER, OP_STUDS, OP_SWEEP, OP_ROPE, OP_CHAIN, OP_THREAD, OP_LATTICE, OP_FOLLOW, OP_WRAP, OP_PANEL, OP_GROOVES,
    OP_GREEBLE, OP_FUSE, OP_HALVES, OP_REMESH, OP_MEND, OP_FIT, OP_TRIM, OP_FLAT, OP_OTHER, OP_KINDS
} OpIs;
/// What another part makes: whatever it knows it by, the shapes it works on, and what is to be told of it.
typedef struct { const void *what; Shapes on; bool keeps_uv, levels, fine; uint8_t level; uint32_t usual; } OpOther;     // `fine`, `usual`: as `Makers` asks
typedef struct {
    OpIs is;
    const Shape *of, *on;                   // what it works on, and what it is laid on, where a kind says so
    Shapes many;                            // copies, scatter, fuse
    union {
        Puts copies; Scatter scatter; Studs studs; Sweep sweep; Rope rope; Chain chain; Thread thread; Lattice lattice; Follow follow; Wrap wrap;
        SetIn panel; Grooves grooves; Greeble greeble; Fuse fuse; Mend mend; Fit fit; Trim trim; OpOther other;
        struct { uint32_t axis; bool above; } halves;
        struct { double edge, sharp; } remesh;
    };
} Op;
typedef struct {
    const Flatwork *flat;
    void *of;
    Why (*other)(void *of, Mem *mem, const Op *op, const Makers *by, Mesh *out);
} ModelNeeds;
Shape model_shape(const Op *op);
Why model_work(Mem *mem, const Op *op, const ModelNeeds *needs, const Makers *by, Mesh *out);
/// A shape to be used many times or worked on: what is sculpted is thinned first, to `most` triangles (0: as the steps do).
Why model_thinned(Mem *mem, const Shape *s, const Makers *by, size_t most, Mesh *out);
void model_each(const Op *op, void (*f)(void *of, const Shape *s), void *of);
bool model_keeps_uv(const Shape *s);                            // when nothing is said of them; else they are laid by the side a face looks to
bool model_is_fine(const Shape *s);                             // for `Makers.fine` and `usual`, of a SHAPE_MODEL
uint32_t model_usual(const Shape *s);
bool model_own_sides(const Shape *s);                           // how many sides it has is its generator's choice
bool model_at_level(Mem *mem, const Shape *s, uint8_t level, Shape *out);     // its `level`th sparser version; false: it has none

// ---- triangles being put together, each corner with its UV (skin.c)
#define WIND_LAYER "mark:wind"
typedef struct {
    V3s p;
    Tris tris;
    V2s uv;
    Floats wear, wind, softs;               // a triangle; a point, where wind moves any; a triangle
    bool soft, hard;                        // of what is put in now: round however few its sides; each side flat
} Skin;
uint32_t skin_point(Mem *mem, Skin *k, V3 p);
uint32_t skin_blown(Mem *mem, Skin *k, V3 p, float wind);
void skin_tri(Mem *mem, Skin *k, const uint32_t v[3], const V2 uv[3]);
void skin_quad(Mem *mem, Skin *k, const uint32_t v[4], const V2 uv[4]);
/// Loops of equal length joined one to the next; a loop of one point is a tip. `us` along, `vs` round, one more than there are points.
void skin_rings(Mem *mem, Skin *k, const V3s *rings, size_t n, Floats us, Floats vs, bool closed);
void skin_cap(Mem *mem, Skin *k, V3s ring, D2s flat, bool end);
void skin_copy(Mem *mem, Skin *k, const Skin *of, V3 (*at)(void *to, V3 p), void *to);      // `at` NULL: where they are
Mesh skin_mesh(Mem *mem, Skin *k);                               // points on each other made one
/// Triangles of no width given one by turning the line they share with the next.
Mesh skin_unslivered(Mem *mem, const Mesh *m);
/// The same numbers from the same seed.
typedef struct { uint64_t at; } Rolls;
Rolls rolls_new(uint64_t seed, uint64_t k);
double rolls_next(Rolls *r);
double rolls_from(Rolls *r, double a, double b);
double rolls_about(Rolls *r, double a, double by);
size_t rolls_below(Rolls *r, size_t n);
size_t rolls_pick(Rolls *r, Reals sums);                         // each as likely as its share of the running sums

// ---- an asset finished (finish.c, hollow.c, mend.c)
typedef enum { COLLIDE_HULL, COLLIDE_BOXES, COLLIDE_MESH, COLLIDE_BOX, COLLIDE_BALL, COLLIDE_CAPSULE, COLLIDE_CONVEX, COLLIDE_NO } Collide;
typedef struct { Collide collide; uint32_t pieces; double ao, sharp; } Done;       // `pieces` of COLLIDE_CONVEX, at most
typedef struct { D3 size; Xf xf; } HullBox;
typedef struct { Mesh mesh; Meshes collision; Why note; } Finished;                // `note`: what could not be made; NULL
/// How shut in places were, kept from one asset to the next: a place whose surroundings are the same is not asked again. The answers
/// are the same without (NULL). May be used from several threads at once.
typedef struct Hollows Hollows;
Hollows *hollow_open(Mem *mem);                                  // `hollow_close` before its `mem` is
void hollow_close(Hollows *h);
/// Triangles with corner "normal", "uv" and "color" (R wear, G dirt, B the part's number, A wind), face "mat" and "part".
Finished finish_asset(Mem *mem, const char *name, const Mesh *m, const Done *done, const HullBox *boxes, size_t n, Hollows *kept, unsigned threads);
/// The share of 14 short rays from each of some places, `n` its way out, that something stops, by nearness.
Floats finish_rays(Mem *mem, V3s from, Tris tris, V3s at, V3s n, float reach, unsigned threads);

// ---- tangent.c
typedef struct { float c[4]; } Tangent;                                             // its way, then 1 or -1: which way round the picture lies
LIST(Tangent, Tangents);
/// A tangent for each corner, by MikkTSpace, for UVs (one a corner) with v up. (1, 0, 0, 1) where there is none; everywhere for a mesh
/// not all of triangles, or with a point that is no number.
Tangents finish_tangents(Mem *mem, const Mesh *m, V2s uv);

// ---- import.c: meshes made elsewhere
typedef struct { const char *p; size_t n; } Named;                                  // a name in a file: it may hold any byte
LIST(Named, Names);
/// A .glb's first mesh that is no collision (Z up, its layers "normal", "uv", "color" and "mat"), those that are (`UCX_`), the
/// materials in the order of "mat", and those of them that have a picture or a look of their own. Names live as long as `file` and `mem`.
typedef struct { Mesh mesh; Meshes collision; Names mats, worn; Named name; } Imported;
Why import_glb(Mem *mem, const void *file, size_t n, Named name, Imported *out);
/// An .stl's corners, three a triangle, turned Y up, and the way each faces, 32767 long. The faces round a point are added up in the file's
/// order; the Rust does it in whatever order its unstable sort leaves them, so where more than 20 corners meet a last step may differ.
typedef struct { int16_t c[3]; } Facing;
LIST(Facing, Facings);
Why import_stl(Mem *mem, const void *file, size_t n, V3s *at, Facings *facing);
