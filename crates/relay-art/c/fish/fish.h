// What lives in the sea, ready made: `f.fish("trout")` gives a figure its bones, its skin, fins that let light through and its paint, `clip.swim("cruise")`
// moves it, and `world.shoal("sardine")` is hundreds of them in one mesh that its material moves. No Rust has any of this.
// A fish is drawn along a line from its snout (0) to where its tail fin begins (1): how wide and high it is there, the mouth cut into that, fins as rays
// that stand on it. A ray is a disc, an octopus and a jellyfish are put together in soft.c. All of it is made in lengths of that line and brought to size.
//
//   RFish r = {.kind = T("trout"), .long_ = .5, .bulk = 1., ..};
//   const FishBuilt *b = fish_built(m, &r);                      // its bones, and a skin for each stuff with what holds it and where on a fish it is
//   MechMoved c = fish_moved(m, &r, b, "cruise", &ask, 30.);     // keys for each bone, frame by frame: a wave that runs along it
#pragma once
#include "mech/mech.h"
#include "rig/rig.h"

typedef enum { FISH_SKIN, FISH_FIN, FISH_EYE, FISH_MOUTH, FISH_TEETH, FISH_STUFFS } FishStuff;

/// Where on a fish a place is, for its paint: along it (0 snout, 1 tail), round it (0 belly, 1 back), out along a fin and across its rays, how far off the
/// middle of an eye, how near a lip or a sucker's rim. Each a layer `mark:sea.<name>`, 0 to 1.
typedef enum { SEA_ALONG, SEA_ROUND, SEA_OUT, SEA_RAY, SEA_EYE, SEA_LIP, SEA_MARKS } SeaMark;
extern const char *const fish_MARKS[SEA_MARKS];
/// Four layers by point that say what holds it: the bone's number, and under the point how much (0 to .999). Any maker of a part may say so (fig/body.c).
extern const char *const fish_HANGS[4];
LIST(Floats, FishMarks);
typedef struct { V3s at; Tris tris; Floats mark[SEA_MARKS]; Hangs hang; V2s uv; } FishPart;
typedef struct FishBuilt { MechBones bones; FishPart part[FISH_STUFFS]; float size, front; } FishBuilt;       // size: metres a length of its line has; front: how far its root is from the snout, in lengths

typedef enum { FISH_FINNED, FISH_DISC, FISH_ARMED, FISH_BELL } FishBuild;
typedef enum { WAVE_SIDE, WAVE_UP } FishWave;
typedef struct { float t, z, w, up, low, e; } FishNode;     // along; its middle's height; half as wide; to its back; to its belly; how square (2 an ellipse)
typedef enum { FIN_BACK, FIN_UNDER, FIN_TAIL, FIN_FLUKE, FIN_BREAST, FIN_BELLY } FinAt;
typedef struct { float s, lean, long_; } FinRay;            // across the root; degrees back from upright (of a tail: up from straight back); how long
/// from, to: its root along the body; `at`: how far round the body a pair stands, degrees up from its side; out: degrees a pair points back and down;
/// turn: degrees its root is turned from lying along the body (90: upright); thick: at its root; bow: degrees its rays bend back on the way;
/// many: rays that show, and scallop its rim; flesh: of the body's skin, thick as a wing.
typedef struct { FinAt is; float from, to, at, back, down, turn, thick, bow; int many; bool flesh; FinRay ray[6]; } FishFin;
typedef struct {
    const char *name, *also[3];
    double long_; uint32_t tris;
    FishBuild build; FishWave wave;
    const char *coat;                                       // its usual one
    FishNode node[14];
    float eye[4];                                           // along, degrees up from its side, how large, how far out of the skin
    float mouth[5];                                         // where its corner is; how high the line is at the corner, in its middle and in front; where the lower jaw begins
    float gill, slits;                                      // where the lid over its gills ends; slits: a shark's, how far apart the five are; 0 for neither
    float neck; int spine;                                  // where the head turns; how many bones the back has from there to the tail
    float wave_[3];                                         // how far the wave swings at the snout, in the middle and at the tail, in lengths
    float waves, stride;                                    // how many waves are along it; how far a beat takes it, in lengths
    int teeth; float tooth;                                 // in a row of one jaw; how long
    FishFin fin[9];
} FishKind;
extern const FishKind fish_KINDS[];
extern const size_t fish_MANY;
const char *fish_stuff_name(const FishKind *k, FishStuff s);  // a jellyfish's bell is of another stuff than fins are
const FishKind *fish_kind(Text name);                       // NULL for none
RFish fish_usual(const FishKind *k);

/// Built as finely as its triangles allow.
const FishBuilt *fish_built(Mem *m, const RFish *r);
/// One stuff of it as a mesh with its marks and what holds it. `piece`: a FishStuff.
bool fish_make(Mem *m, const RFishPiece *p, const FishBuilt *b, unsigned threads, Mesh *out, const char **why);
bool fish_has(const FishKind *k, FishStuff s);
const RFish *fish_of(const RShape *s);                      // the fish a part is of, or NULL

// ---- moves.c
extern const MechAct fish_ACTS[];
extern const size_t fish_ACTED;
const char *fish_act(Text word);                                                     // by its own name; NULL for none
const char *fish_does(const FishKind *k, size_t i);                                  // the i-th of them, or NULL where this kind does not do that
/// turn: degrees a second in cruise and fast, and all it turns in the rest.
MechMoved fish_moved(Mem *m, const RFish *r, const FishBuilt *b, const char *what, const MechAsk *ask, double turn, double fps);

// ---- coat.c
bool fish_coated(Text coat);                                                        // whether there are such colours: by a name, or "#rrggbb"
size_t fish_coats(void);
const char *fish_coat(size_t i);
RTextMats fish_mats(Mem *m, const RFish *r);                                         // the paint of each of its stuffs
RTexture fish_texture(Mem *m, const RFish *r, uint32_t size, RSpan span);            // size 0: the usual
RStuffs fish_stuffs(Mem *m, const RFish *r, RSpan span);                             // what no picture says: a wet film, and light through its fins

// ---- shoal.c
bool shoal_make(Mem *m, const RFishPiece *p, unsigned threads, Mesh *out, const char **why);
RTextMats shoal_mats(Mem *m, const RFishPiece *p);                                   // the paint of all of it, called "Shoal"
RStuffs shoal_stuffs(Mem *m, const RFishPiece *p, RSpan span);
RSwims shoal_swims(const RFishPiece *p);                                             // the numbers its material moves it by
V3 shoal_point(const RSwims *w, V3 p, float place, float which, float own, float wing, double t);     // and where a point is then, for a test and a picture of it
