// Insects, spiders and crabs ready made: `f.insect("beetle")` gives a figure its bones, its plates and its paint, and `clip.insect("walk")` moves
// it. A body of plates: each hangs on one bone and slides under the next, legs bend at hinges and nowhere else.
//
//   RInsect r = insect_usual(insect_kind("ant")); r.long_ = .6;
//   const InsectBuilt *b = insect_built(m, &r);                     // its bones and parts; kept by who asks, for every part asks for it
//   InsectMoved c = insect_moved(m, &r, b, "walk", &ask, 30.);      // keys for each bone, frame by frame
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"
#include "rig/rig.h"

/// Shell: its plates. Limb: legs, feelers. Under: its softer underside. Fuzz: skin that hair stands on. Wing: thin and seen through, or covered with
/// scales. Claw: jaws, claws, stings. Joint: what is seen between plates.
typedef enum { INSECT_SHELL, INSECT_CASE, INSECT_LIMB, INSECT_UNDER, INSECT_FUZZ, INSECT_WING, INSECT_CLAW, INSECT_JOINT, INSECT_EYE, INSECT_BRISTLE, INSECT_STUFFS } InsectStuff;
const char *insect_stuff_name(InsectStuff s);

enum { INSECT_KINDS = 14, INSECT_ACTS = 10, INSECT_LEG = 5 };
typedef enum { IS_ANT, IS_BEETLE, IS_BEE, IS_WASP, IS_FLY, IS_MOTH, IS_BUTTERFLY, IS_DRAGONFLY, IS_MANTIS, IS_LOCUST, IS_SPIDER, IS_TARANTULA, IS_SCORPION, IS_CRAB } InsectIs;
/// long_: metres from its brow to its end, as a foe in a game. legs: pairs it walks on. flies: it has wings that carry it.
typedef struct {
    InsectIs is; const char *name, *also[4]; double long_; uint32_t tris; int legs; bool flies, arms;
    const char *color, *second, *limbs, *eyes, *pattern; double shine, hair;
} InsectKind;
extern const InsectKind insect_KINDS[INSECT_KINDS];
const InsectKind *insect_kind(const char *name);            // NULL for none
/// A name that is a kind with some of it said otherwise: 0 and NULL are as the kind has it; hair below 0 is none.
enum { INSECT_LOOKS = 13 };
typedef struct { const char *name; InsectIs is; const char *color, *second, *limbs, *pattern; double long_, legs, thick, head, jaws, claws, horn, spikes, hair, metal, shine; } InsectLook;
extern const InsectLook insect_LOOKS[INSECT_LOOKS];
const InsectLook *insect_look(const char *name);            // NULL for none
const InsectKind *insect_of_kind(const RInsect *r);
RInsect insect_usual(const InsectKind *k);
enum { INSECT_LEAST = 4000, INSECT_MOST = 200000 };         // triangles

typedef struct { const char *name, *parent; V3 at; } InsectBone;
LIST(InsectBone, InsectBones);
/// All of one stuff on one bone. along: 0 to 1 from its front to its end, or a wing's root to its tip; across: from the ridge of its back to under its
/// belly, or from a wing's front edge to its hind one; ring: which of several plates it is, 0 to 1. The paint goes by them.
/// ways: of hair, which way it is lit from: with the skin under it. A hair has the along and across of its root (2 more across on a leg), and ring 0 to 1 up it.
typedef struct { const char *bone; InsectStuff stuff; V3s pts; Tris tris; Floats along, across, ring; V3s ways; } InsectPart;
LIST(InsectPart, InsectParts);
LIST(InsectPart *, InsectPartsOn);

/// A leg: it turns about the upright where it leaves the body, and from there on bends in one upright plane, as on hinges.
typedef struct {
    int pair; bool right, walks;
    const char *coxa, *limb[INSECT_LEG], *foot;             // the bones, `n` of them between coxa and foot
    size_t n;
    V3 hip, knee, ankle, tip;                               // at rest: where the coxa turns, where the first of the limb does, where the foot does, what it stands on
    float long_[INSECT_LEG], bend[INSECT_LEG], way[INSECT_LEG];     // each of the limb: its length, how far it turns down from the one before (radians), its slope at rest
} InsectLeg;
LIST(InsectLeg, InsectLegs);
/// A wing, or a wing's case: `open` turns it from how it lies at rest to how it is held in flight. `beat`: degrees it goes up and down then; `late`:
/// how much later than the first pair, a share of a beat. span: the way it points when open.
typedef struct { const char *bone; bool right, casing; V3 at, span; Quat open; float beat, late; } InsectWing;
LIST(InsectWing, InsectWings);

typedef struct {
    InsectBones bones; InsectParts parts; InsectLegs legs; InsectWings wings;
    float scale, high;                                      // metres: what one is of its length; how high its body is over the ground
    V3s spots; Floats spot_r;                               // where its paint has eyes, on wings or a back: a place and how large
    size_t plates, tail;                                    // bones abdomen_1 .., and tail_1 ..
} InsectBuilt;
/// Built as finely as its triangles allow.
const InsectBuilt *insect_built(Mem *m, const RInsect *r);
size_t insect_faces(const InsectBuilt *b);
bool insect_make(Mem *m, uint32_t piece, const InsectBuilt *b, unsigned threads, Mesh *out, const char **why);
#define INSECT_WHOLE (1u << 20)                             // from here on a piece is all there is of one stuff, whatever bone it is on
const RInsect *insect_of(const RShape *s);                  // the one a part of a figure is of, or NULL

/// How a limb that turns down by `bend` from each part to the next reaches from its root to `to` (out, up): the slope of each part. All its joints
/// share in it alike. False: it is too far or too near, and is held as near to it as it comes.
bool insect_reach(const float *long_, const float *bend, size_t n, V2 to, float *way);

// ---- moves.c
typedef struct { const char *name; const char *also[4]; } InsectAct;
extern const InsectAct insect_ACTS[INSECT_ACTS];
const char *insect_act(const char *word);                   // NULL for none
bool insect_aloft(const char *act);                         // whether it is one done in the air
const char *insect_cannot(const InsectKind *k, const char *act);        // why one of this kind does not do that, or NULL
/// way: degrees its walk goes to its left from ahead; turn: degrees a second to its left; slope: degrees the ground rises ahead.
typedef struct { bool has_speed, has_seconds, has_way; double speed, seconds, much, way, turn, slope, side; bool travel; } InsectAsk;
typedef struct { double t; bool turns, goes; D3 rot, at; } InsectKey;
LIST(InsectKey, InsectKeys);
typedef struct { const char *bone; InsectKeys keys; } InsectTrack;
LIST(InsectTrack, InsectTracks);
typedef struct { const char *name; double at; const char *bone; } InsectCue;
LIST(InsectCue, InsectCues);
typedef struct { double seconds; bool looped; InsectTracks keys; InsectCues cues; } InsectMoved;
InsectMoved insect_moved(Mem *m, const RInsect *r, const InsectBuilt *b, const char *what, const InsectAsk *ask, double fps);

void insect_borne(Mem *m, const Figure *f, Clip *c);           // for the checks: when nothing is to stand

// ---- paint.c
extern const char *const insect_PATTERNS[8];
/// pattern: one of those. metal: how much its colour turns with the light, as a jewel beetle's.
typedef struct { D3 color, second, limbs, eyes; const char *pattern; double shine, metal, wear, dirt; bool has_glow; D3 glow; uint32_t seed, size; } InsectCoat;
RTexture insect_texture(Mem *m, const RInsect *r, const InsectBuilt *b, const InsectCoat *c, RSpan span);
RStuffs insect_stuffs(Mem *m, const RInsect *r, const InsectBuilt *b, RSpan span);
bool insect_clear(const InsectKind *k);                     // whether its wings are seen through
const char *insect_plain(const char *name);                 // what each part of one is like when nothing paints it
