// What lies over a body and what comes through it: src/rig's panel, cover, rings, look, poke, cross and pend in C, to the last bit.
//
// What goes in is read, what is told as changed is changed in place, what comes out lies in the `Mem` given. Calls that look at many poses
// keep a `Mem` of their own for each, so a long clip takes no more room than a short one. Layers of a mesh are asked for by their names
// (`worn`, `part`, `plate`, `swing`, `mat`, `named`); one that is not there counts as the Rust's `None`.
// Handed in, for it is of parts written elsewhere: what harness.rs knows of a thing hung over all else (`PendOf`).
#pragma once
#include "cloth/cut.h"
#include "dress/moves.h"

// ---- panel.c: a piece of cloth, leather or metal inside an outline drawn on a body, or a cord along a line
/// `skin`: the body it is drawn on; `worn`: what it lies on, the undermost first; `mat`, `trim`: the slots of its two materials.
bool over_panel(Mem *m, const RPanelRecipe *p, const Mesh *skin, const Mesh *const *worn, size_t many, uint32_t mat, uint32_t trim, unsigned threads, Mesh *out, const char **why);

// ---- cover.c: what a garment or a plate covers for good
#define OVER_CAME 0.008f                                     // cover::CAME
/// A mesh with which way it faces at each point, and the faces round each: the same for each that covers it.
typedef struct { const Mesh *m; V3s normal; Ids from, faces; Tris tris; } OverFaced;
OverFaced over_faced(Mem *m, const Mesh *mesh);
/// The faces (of those marked in `of`, one a face) that came out through the outer side of a garment they are worn under, well in from its edges.
Ids over_out(Mem *m, const Mesh *mesh, const Bvh *outer, V3s edges, Flags of, unsigned threads);
/// The faces a garment covers for good. `side`, one a face: 0 for what is not under it, else which way out is, 1 the way it faces, -1 behind the
/// inner side of another garment. `came`, one a face or none at all: how far one may have come out of it.
Ids over_under(Mem *m, const OverFaced *on, const Bvh *cloth, V3s edges, Floats came, Floats side, unsigned threads);
/// A plate as what it is strapped over knows it: its bone, how many garments were on before it, its outer side and its rim.
typedef struct { uint16_t bone; size_t after; Bvh outer, rim; } OverStrap;
LIST(OverStrap, OverStraps);
OverStrap over_strap(Mem *m, uint16_t bone, size_t after, Tri3s outer, V3s rim, unsigned threads);
/// Weights (`skin`, changed) for what lies under plates strapped over it, and which of it nobody sees again. `of`, one a point: how many garments
/// a plate must have been put on after to lie over it, NO_BONE for none.
Flags over_strapped(Mem *m, V3s at, Ats of, Hangs skin, const Figure *f, float k, OverStraps plates, unsigned threads);
/// The ways one looks out from a point past the cloth round it, of 26, a bit each (make::free); closed when no more than one is.
uint32_t over_free(const Bvh *cloth, V3 p, V3 out, float k);
static inline bool over_closed(const Bvh *cloth, V3 p, V3 out, float k) { return __builtin_popcount(over_free(cloth, p, out, k)) < 2; }

// ---- rings.c: the edge of mail
bool over_mail(const RGarment *c, size_t plates);            // whether it ends in rings (rings::wanted)
/// Rings along every hem of a sheet that lies `out` off a skin. False: none.
bool over_rings(Mem *m, const Mesh *mesh, float out, Mesh *rings);
void over_lit(Mem *m, Mesh *mesh);                           // its light told for each corner

// ---- look.c: what a camera sees of a dressed body in a pose
enum { LOOK_SIDES = 10 };
/// The clothes of a figure, ready to be looked at in any pose. By face: `of` the garment whose outer side it is, `rim` whether it is by an
/// edge of it, `under` the garment that covers it at rest (0 for none, of both), `own` of the body itself or an outer side.
typedef struct { Tris tris; Ids of, under; Flags rim, own, swings; float k; } LookWorn;
/// One patch of what came through, from one side: how far, how much of it one sees, its faces, and the one furthest through.
typedef struct { uint32_t garment; float deep, area; SeenFaces faces; uint32_t worst; } LookPatch;
LIST(LookPatch, LookPatches);
typedef struct { LookPatches through; SeenFaces shown, behind; } LookSight;
typedef struct { V3 right, up, way; } LookSide;
LookSide seem_side(size_t i);                                // from which sides one looks: 0 to LOOK_SIDES - 1
bool seem_worn(Mem *m, const Figure *f, LookWorn *out, unsigned threads);         // false: it wears nothing
/// What one sees of it from a side with its points at `at`; `peel`: also what is before its cover with more that came through before it.
LookSight seem_from(Mem *m, const LookWorn *w, V3s at, const LookSide *side, bool peel);
Edges seem_ends(Mem *m, V3s at, Tris own, float k, unsigned threads);             // where a garment ends
Tris seem_beside(Mem *m, const LookWorn *w);                 // the faces beside each, UINT32_MAX for none
size_t seem_first(const LookWorn *w, uint32_t garment);      // the first face of a garment, or NO_BONE
static inline bool seem_swings(const LookWorn *w, uint32_t garment) { return AT(w->swings, garment); }
TearLook seem_asked(const LookWorn *w);                      // for tear_of; NULL: it wears nothing

// ---- poke.c: what comes through what as a dressed body moves
/// One garment, or plate, that something came through in a clip: the worst, millimetres, the most of it seen at once, square centimetres,
/// where it is then, and how much of it is by the edge of a plate.
typedef struct { const char *garment, *through; float mm, cm2, time; const char *bone; V3 at; float edge; } Poke;
LIST(Poke, Pokes);
Pokes poke_all(Mem *m, const Figure *f, const Clip *c, unsigned threads);         // poke::pokes, worst first
Ids poke_buried(Mem *m, const Figure *f, const Clip *clips, size_t many, unsigned threads);
Ats poke_stops(Mem *m, size_t frames);
/// How much came through in a pose, square metres: of each garment the most of it that is seen from one side. By steps, for who looks for more:
/// begun, each side as it was seen, how much.
float poke_bare(Mem *m, const Figure *f, const LookWorn *w, const LookSide *sides, size_t many, V3s at);
typedef struct { const LookWorn *w; Ids worn, swing; float k; Floats most_, here; } PokeBare;
PokeBare poke_begun(Mem *m, const Figure *f, const LookWorn *w);
void poke_side(PokeBare *b, const LookSight *seen);
float poke_much(const PokeBare *b);

// ---- cross.c: what a cloth hung from a line of places goes through
bool cross_shawl(RTexts along, double long_);
typedef struct { size_t part; const RHang *hang; } CrossHung;
/// What is wrong with each cloth of a figure that was hung; false: nothing.
bool cross_hung(Mem *m, const Figure *f, const CrossHung *hung, size_t many, ClothSaid *out, unsigned threads);

// ---- pend.c: what hangs from a belt swings
/// Of a thing hung over all else (harness::Hung::over): its bone, the one it hangs from, along which it hangs, places on its inner side.
typedef struct { size_t joint, base; V3 along; V3s inner; } PendOf;
LIST(PendOf, PendOfs);
typedef struct { size_t joint; Pose at; } PendBone;          // where its bone is, a frame
LIST(PendBone, PendBones);
LIST(PendBones, PendSwung);                                  // by clip, by thing
PendSwung pend_swung(Mem *m, const Figure *f, PendOfs hung, unsigned threads);
void pend_onto(const PendSwung *s, Clips clips);             // the very frames the clips have

// ---- advice.c: what to write instead, by how the thing was put on that a finding is about
/// armor(), helmet(), plate(); wear() and panel(); cloth.* that goes as the skin does; such cloth round both legs; on bones of its own.
typedef enum { ON_PLATE, ON_SKIN, ON_CLOTH, ON_SKIRT, ON_SWINGS, ON_OTHER } AdviceHow;
LIST(AdviceHow, AdviceHows);
AdviceHows advice_hows(Mem *m, const Figure *f);             // by the `part` layer; empty for a figure without
AdviceHow advice_how(Mem *m, const Figure *f, const char *name);
const char *advice_room(Mem *m, AdviceHow h, const char *name);
const char *advice_torn(Mem *m, AdviceHow h, bool twisted);
const char *advice_skin(Mem *m, bool twisted, const char *more);

// ---- broken.c: what is broken to the eye in a posed body
// `f` is the figure without its hair (Figure::unhaired), as for the C of src/physics; where that makes a difference it is said.
enum { BROKEN_VIEWS = 10 };
typedef enum { BROKEN_THROUGH, BROKEN_DRAWN, BROKEN_FOLDED, BROKEN_BACK, BROKEN_CROSSED, BROKEN_OPEN, BROKEN_LOOSE, BROKEN_END, BROKEN_LIMB } BrokenKind;
typedef struct { uint32_t v[2][2]; } BrokenSeam;
LIST(BrokenSeam, BrokenSeams);
typedef struct { uint32_t piece; Ids points; float long_; } BrokenLock;
LIST(BrokenLock, BrokenLocks);
/// What stays the same of a body in all its poses: by face its part, its layer (garments by their number to `garments`, plates after them), the
/// layer over it at rest, what it is like flat, the piece it is of; by piece whether its back is seen as it is and whether anything of it is;
/// by joint whether it is of the left (1), the right (2) or of neither side.
typedef struct {
    const Figure *f; float k, px; Tris tris; Ids part, layer, over, piece; V3s flat; Edges level; Flags leafy, inside, hem, thin, shown, sides, backed; BrokenSeams seams;
    uint32_t garments; AdviceHows hows; BrokenLocks locks;
} BrokenWhole;
BrokenWhole broken_whole(Mem *m, const Figure *f, unsigned threads);
/// Whether a material is cloth of one thickness, drawn on both sides (a crowd's); and of how things are coloured only that, for who judges a body without its colours.
bool broken_thin(const Json *material);
FileLook broken_look(Mem *m, const FileLook *of);
Floats broken_drawn(Mem *m, const BrokenWhole *w, V3s at);   // how many times as long as at rest each face is
Flags broken_folded(Mem *m, const BrokenWhole *w, V3s at);   // 1 a blade with one beside it, 2 stands up from it
Flags broken_marks(Mem *m, const BrokenWhole *w, V3s at, Floats drawn);
/// One picture: at each pixel the face there from 1, twice, and one more where its back is seen; and how far off it is.
typedef struct { size_t w, h; float px; Ids id; Floats z; } BrokenPicture;
BrokenPicture broken_picture(Mem *m, Tris tris, V3s at, size_t view, float px);
/// One thing seen: square centimetres of it, the face in its middle, from where (BROKEN_VIEWS: measured, not seen), in how many poses.
typedef struct { BrokenKind kind; float cm2; size_t face; uint32_t layer; size_t view, frame, often; float times; } BrokenSpot;
LIST(BrokenSpot, BrokenSpots);
BrokenSpots broken_seen(Mem *m, const BrokenWhole *w, V3s at, size_t frame, unsigned threads);
BrokenSpots broken_still(Mem *m, const BrokenWhole *w, unsigned threads);
Ats broken_times(Mem *m, const Figure *f, const Clip *c);
BrokenSpots broken_check(Mem *m, const BrokenWhole *w, const Clip *c, unsigned threads);        // `c` NULL: as it stands
const char *broken_name(const BrokenWhole *w, size_t face);
RigFinding broken_finding(Mem *m, const BrokenWhole *w, const BrokenSpot *s, const Clip *c, size_t poses);
/// What is broken in a body as it stands, and in each of its clips (`moving`, as many as those).
LIST(RigFindings, RigFindingsList);
RigFindings broken_all(Mem *m, const Figure *f, RigFindingsList *moving, unsigned threads);
RigFindings broken_one(Mem *m, const Figure *f, const Clip *c, unsigned threads);
Words broken_posed(Mem *m, const Figure *f, const Clip *c, float time, unsigned threads);       // what a picture's answer says of one pose
void broken_with(Mem *m, RigFindings *own, RigFindings found);                                  // put with what else was found
void broken_sort(Mem *m, RigFindings *found);                // accept::sort: what fails first, then what a viewer sees first
