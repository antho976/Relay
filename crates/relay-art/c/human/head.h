// The cage of a head (bust.h, skull.h) put on a body: carried to its place and size, its neck laid on the body's own, cut in as many
// triangles as it may have where they show most, and what the rest of the body has to know of it. The C of src/rig/human/{cast,lump,unfold}.rs
// and of the heads of brute.rs. A face, `RHumanFace` of recipe/said.def, is what paint and clothes ask where lids, lips and brows are;
// stuff/face.h answers for one.
#pragma once
#include "human/skull.h"
#include "recipe/recipe.h"
#include "stuff/face.h"

static inline V3 place_at(V3 at, float cm, V3 q) { return add(at, mul(q, cm)); }
static inline bool cast_caged(const HumanRecipe *h) { return strcmp(h->kind, "toon"); }        // a stylised one is blocked out of round shapes
BustHead cast_blocked(Mem *m, const HeadLore *l, const HumanRecipe *h, unsigned threads);      // the cage of this person's head, still in its centimetres
SkullMouth cast_mouth(Mem *m, const HeadLore *l, const HumanRecipe *h, SkelBones b, uint32_t tris);
V3 cast_place(const HumanRecipe *h, SkelBones b, float *cm);        // where a head's middle is on its body, and the length of its centimetre
RHumanFace cast_face(Mem *m, const HeadLore *l, const HumanRecipe *h, SkelBones b, unsigned threads);
float cast_parting(SkelBones b, const FleshField *body, float cm);  // how high up the neck head and body part, as a share of it

/// The left half of a head on its body. `cut`, here and below, is the plane the two part at: how far above it a place is.
typedef struct {
    V3s at, up;                 // the smooth surface's points and how each faces, in the model
    Floats is;                  // four numbers a point: 1, how much it is the neck's, how much the mouth's inside, and how far the jaw takes that
    const HeadLore *lore;
    const BustBase *base;       // its `still`: the same points on the usual head
    BustHead head;
    float cm;
    Mold far;
    Flags borne;                // by face of the cage: does something the recipe adds stand on it, whose rim wants a close skin
} HeadCast;
HeadCast cast_new(Mem *m, const HeadLore *l, const HumanRecipe *h, SkelBones b, const FleshField *body, PlaceNumber cut, const ChinHeavy *heavy, unsigned threads);
static inline float cast_off(const HeadCast *c, V3 p) { return mold_far(&c->far, p); }         // how far a place is from the head, below zero inside
void cast_sink(Mem *m, HeadCast *c, const FleshField *f, unsigned threads);
typedef struct { Tri t; bool wet; } HeadTri;                        // wet: the mouth's inside
LIST(HeadTri, HeadTris);
HeadTris cast_tris(Mem *m, const HeadCast *c, size_t want);
typedef struct { V3s c[2]; } HeadLids;
HeadLids cast_lids(Mem *m, const HeadCast *c);                      // the rims of the upper and the lower lid, from the inner corner
V3 cast_corner(const HeadCast *c);                                  // where the lids meet beside the nose
V3s cast_feels(Mem *m, const HeadCast *c, const char *name);        // how far each point moves in a shape, whole, on the left side
float cast_sided(const char *name, float x, float cm);              // how much of a shape a place has: all, or that of one side, both sharing the middle
const char *cast_whole(Mem *m, const char *name);                   // a shape's name without its side

/// What the head's skin does, asked at places near it: hair, brows and lashes go with it.
typedef struct { Bvh tree; Tris tris; const HeadCast *cast; HumanMoves moves; } HeadNear;
HeadNear beside_new(Mem *m, const HeadCast *c, Words names, unsigned threads);
const V3s *beside_of(const HeadNear *n, const char *name);          // the left half's movement in a shape, by the finest net's points; NULL
bool beside_within(const HeadNear *n, V3 on, float most, Carried *out);     // the points a place goes with and their shares
static inline bool beside_held(const HeadNear *n, V3 on, Carried *out) { return beside_within(n, on, 4.f * n->cast->cm, out); }
V3 beside_moved(const HeadNear *n, const char *name, const Carried *held, float x);            // `held` NULL: nothing

/// A head's own triangles, still apart from the body's. from: the finest net's point each of its points is.
typedef struct { Rind skin; Ids from; Flags wet; } HeadTop;
typedef enum { SIDE_BODY, SIDE_HEAD, SIDE_MOUTH } HeadSide;
HeadTop crown_new(Mem *m, const HeadCast *c, size_t want);
float crown_apart(Mem *m, const HeadTop *t, PlaceNumber cut);       // how far apart the points of its rim are
/// The body's half skin sewn to its rim, without the head itself. held: where its points are, which are to stay. NULL, or why not.
const char *crown_sew(Mem *m, const HeadTop *t, Rind *s, PlaceNumber cut, float near, Map3 *held);
/// The head's triangles put after the body's. of: for each point the finest net's it is, UINT32_MAX for none; is: for each triangle a HeadSide.
void crown_put(Mem *m, const HeadTop *t, Rind *s, Ids *of, Flags *is);

// ---- lump.c: what a recipe melts into such a head: a horn, a tusk, a snout
/// The left half of what stands out of a head, above `cut`.
Rind lump_out(Mem *m, const FleshField *f, PlaceNumber head, PlaceNumber cut, float cm, PlaceNumber size, unsigned threads);
Box3s lump_taken(Mem *m, const FleshField *f, PlaceNumber head, float cm);          // where a head's skin sinks into what is taken out of it
V3 lump_taken_on(Box3s taken, float cm, const FleshField *f, V3 p);

// ---- unfold.c
/// `by`, the movement of each point, evened out with its neighbours' round every face of `on` that it turns over, until none is.
void unfold_moves(V3s at, Tris tris, const uint8_t *on, V3s by);

// ---- snout.c: an ogre's, a troll's, an orc's head
void snout_pressed(const HeadLore *l, const HumanRecipe *h, BustHead *head);
bool snout_plane(const HumanRecipe *h, SkelBones b, float y, float out[2]);         // how steeply head and body part, and how high at `y`
bool snout_tusk(Mem *m, const HumanRecipe *h, const HeadCast *c, float cm, Rind *out);         // the left one
bool snout_socket(Mem *m, const HumanRecipe *h, const HeadCast *c, float cm, Rind *out);       // the gum it stands in, and the lip it has pushed aside
typedef struct { const char *is, *at; double much; } HideOwn;
const HideOwn *snout_hide(const char *kind, size_t *n);             // what its hide has on it unasked
bool snout_colours(const char *kind, D3 *skin, D3 *eyes);           // linear, where nobody says
