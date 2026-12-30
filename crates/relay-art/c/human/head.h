// The cage of a head (bust.h, skull.h) put on a body: carried to its place and size, its neck laid on the body's own, cut in as many
// triangles as it may have where they show most, and what the rest of the body has to know of it. The C of src/rig/human/{cast,lump,unfold}.rs
// and of the heads of brute.rs. A face, `RHumanFace` of recipe/said.def, is what paint and clothes ask where lids, lips and brows are;
// stuff/face.h answers for one.
#pragma once
#include "human/make.h"
#include "human/skull.h"
#include "recipe/recipe.h"
#include "stuff/face.h"

static inline V3 place_at(V3 at, float cm, V3 q) { return add(at, mul(q, cm)); }
static inline bool cast_caged(const HumanRecipe *h) { return strcmp(h->kind, "toon"); }        // a stylised one is blocked out of round shapes
BustHead cast_blocked(Mem *m, const HeadLore *l, const HumanRecipe *h, unsigned threads);      // the cage of this person's head, still in its centimetres
SkullMouth cast_mouth(Mem *m, const HeadLore *l, const HumanRecipe *h, SkelBones b, uint32_t tris);
V3 cast_place(const HumanRecipe *h, SkelBones b, float *cm);        // where a head's middle is on its body, and the length of its centimetre
RHumanFace cast_face(Mem *m, const HeadLore *l, const HumanRecipe *h, SkelBones b, unsigned threads);
float cast_parting(SkelBones b, const FleshField *body, float cm, float *side);  // how high up the neck head and body part, as a share of it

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
    float deep;                 // how deep the skin folds where a face draws it together (speak.h), 0 on one that is not to be seen close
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

ChinHeavy cast_heavy(const HumanRecipe *h);                         // fat.c: what of its flesh such a head has in its own net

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

// ---- fat.c: weight past what a build's sliders give, laid on by place
HumanFats fat_said(Mem *m, const HumanRecipe *h);                   // all it is told of, each place once
Fleshes fat_lay(Mem *m, const HumanRecipe *h, SkelBones b, const RHumanFace *face, Fleshes pieces, unsigned threads);

// ---- uneven.c: the two sides of a face are not quite alike
typedef struct { V3 pull[15][3]; float lids[2]; V3 at; float cm; V3 eye; float ball; } Uneven;
bool uneven_new(const HumanRecipe *h, const RHumanFace *f, Uneven *out);
V3 uneven_on(const Uneven *u, V3 p);
V3 uneven_up(const Uneven *u, V3 p, V3 n);

// ---- mien.c: src/rig/human/head.rs, the head of a stylised person, and what every head has beside its skin
RHumanFace mien_pieces(BodyMake *m, const HumanRecipe *h, SkelBones b);             // what such a head's skin is grown on, and where its parts are
/// What a point is to the shapes of the face, by what was cut and added. lip: 1 under the line between the lips, -1 over it, told by which
/// side of the cut it is; lid: for a point on a lid's rim or a lash the place on the lid it goes with; inside: how far down the jaw takes a
/// place inside the mouth, 0 to 1.
typedef struct { int8_t lip; bool has_lid, has_inside; V3 lid; float inside; } MienMark;
LIST(MienMark, MienMarks);
typedef struct { MienMarks at; Flags wet; } MienCut;                // wet, by triangle: painted as the inside of the mouth
/// The half head's skin cut open at the eye and the mouth, the lids given their edge and the mouth its inside.
MienCut mien_open(Mem *m, Rind *s, const RHumanFace *f, unsigned threads);
/// The rim of an eye's opening turned in to the ball, and a little way on behind the lid.
void mien_lids(Mem *m, Rind *s, MienMarks *marks, Edges rims, V3 eye, V3 ahead, float ball);
/// A ball for the left eye, its pole ahead so that iris and pupil lie in rings; its hidden back is left out. `fine`, here and below: 0 in the
/// smallest figure, 1 where triangles are plenty.
/// The left eye: what is painted, on a picture of its own (`uv`), and the clear skin before it. `close`: rounder.
typedef struct { Rind ball, clear; V2s uv, clear_uv; } MienEye;
MienEye mien_eye(Mem *m, const RHumanFace *f, float fine, bool close);
/// The bare ball of a body that only bears what is laid on it (`plain_eyes`).
Rind mien_eye_plain(Mem *m, const RHumanFace *f, float fine);
/// How many triangles the head gives up for one eye. What an eye has beyond that comes on top: the head, and the hair and cloth on it, are the same whatever its eyes are made of.
size_t mien_eye_paid(const RHumanFace *f, float fine);
Rind mien_ball(Mem *m, V3 at, float big);
/// A strip along a line, its cross cut a lens so wide and thick at each point, closed at both ends.
Rind mien_lens(Mem *m, V3s line, V3s up, V3s out, Floats wide, Floats thick);
typedef struct { Rind brow, lash; V3s with; } MienHairs;           // with: the lid's place each point of the lashes goes with
MienHairs mien_brow_and_lash(Mem *m, const RHumanFace *f, const FleshField *field, float masc, V3s rim);
/// The left halves of both rows of teeth and of the tongue. maw: a great mouth's, whose lower teeth stand up out of the lip.
typedef struct { Rind upper, lower, tongue; } MienTeeth;
MienTeeth mien_teeth(Mem *m, const RHumanFace *f, float fine, bool maw);
Rind mien_gum(Mem *m, const RHumanFace *f, float fine, bool low);   // of a great mouth, over the upper teeth or under the lower
extern const char *const mien_SHAPES[13];
/// How far a point moves in one of the ready shapes.
V3 mien_moved(const RHumanFace *f, const char *name, V3 p, const MienMark *mark);

// ---- tress.c: hair as locks (src/rig/human/hair.rs)
extern const char *const tress_STYLES[10];
typedef struct { Rind skin; bool face; } Tress;                     // face: it goes with the face as the skin does, as a beard does
LIST(Tress, Tresses);
/// `scalp`: the skin of the head it grows on, both halves.
Tresses tress_grow(Mem *m, const HumanHair *x, const RHumanFace *f, const FleshField *field, const Rind *scalp, unsigned threads);
Rind tress_lock(Mem *m, V3s line, V3s out, float wide, float thick, bool blunt);        // a lock along a line, drawn to a point
/// How much of a hair's point goes with each of four bones, from the head's down, by how far down it hangs.
void tress_hang(V3 p, const V3 bones[4], float out[4]);

// ---- whole.c: src/rig/human/mod.rs, a body made whole
/// Only the bodies' own part of the making: that the last few are kept is the caller's (its key: `h` and `more` told as text).
bool whole_make_of(Mem *m, const HeadLore *l, const HumanRecipe *h, HumanMores more, StandKept *kept, unsigned threads, Human *out, const char **why);      // kept: may be NULL (kept.h)
bool whole_make(Mem *m, const HeadLore *l, const HumanRecipe *h, HumanMores more, unsigned threads, Human *out, const char **why);
RHumanFace whole_face(Mem *m, const HeadLore *l, const HumanRecipe *h, SkelBones b, unsigned threads);  // where the parts of a face are, without making the body
/// The left half of somebody's skin by points that everybody has in the same order, whoever they are: what is laid on one can be carried to another
/// (folk/like.c). skin: the body's, of which `under` says which are below the head's rim; head: with `is` four numbers a point, as in HeadCast. Of a
/// usual build alone. uneven: how the two sides differ once they are laid out, if `odd`.
typedef struct { SkelBones bones; V3s skin; Quads faces; Flags under; V3s head; Floats is; HeadTris tris; RHumanFace face; float cm; bool odd; Uneven uneven; } WholeLike;
bool whole_like(Mem *m, const HeadLore *l, const HumanRecipe *h, unsigned threads, WholeLike *out, const char **why);
uint32_t whole_fringe(uint32_t tris);                               // triangles for the strips its brows are in a game, and as many for its lashes
