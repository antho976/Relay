// The shapes faces are recorded in: the 52 of Apple's ARKit, which Unreal's Live Link Face and most of what records a face write by these very
// names, so that a take made elsewhere plays on a head made here. On a head made from the scans they are the scans' own (assets/scan/face.bin,
// by make_face.py), made to suit whose head it is: lids slide over the ball, lips meet, and skin that is drawn together folds. On the others
// (a toon, an orc, an ogre, a troll) they are put together out of the few shapes such a head has. After them one more, `tongueUp`, which no
// recording has and speech needs.
#pragma once
#include "human/skull.h"

enum { SPEAK_SHAPES = 53, SPEAK_RECORDED = 52 };
extern const char *const speak_NAMES[SPEAK_SHAPES];                 // in the order of a Live Link Face file
int speak_shape(const char *name);                                  // which one a name is, -1 for none
int speak_twin(int shape);                                          // the same of the other side; itself for one of both
const char *speak_across(const char *name);                         // the name of what the right half does as the left one does `name`
bool speak_close(const HumanRecipe *h);                             // whether somebody's face is made to be seen close: it has these shapes

/// How each point of a scanned head goes, on its left half, before lids and lips are seen to.
V3s speak_scanned(Mem *m, const Scan *s, int shape);
/// The lips of one whose jaw is open meet when `mouthClose` is as much as `jawOpen`: `by` is changed until they do as they do at rest.
void speak_meet(const Scan *s, V3s on, V3s open, V3s by);
/// The lips of a face at rest lie on each other all along.
void speak_seal(const Scan *s, V3s on);
/// How far a point of the skin goes where a shape folds it, along the way it faces: `q` on the usual head, old 0 to 1 and over.
float speak_fold(int shape, V3 q, V3 up, float deep);
#define SPEAK_JAW 0.4422f                                           /* how far a scanned one does, as make_face.py's shapes have it */
float speak_deep(const HumanRecipe *h);                             // how deep the folds of somebody's face are
/// A shape out of those a head has that is not made from the scans: up to four of them, each with how much and on which side.
typedef struct { const char *name; float by; char side; } SpeakPart;
const SpeakPart *speak_made(int shape);                             // four, those of no name last; NULL where it is not made so
V3 speak_aside(int shape, float jaw);                               // and how far what goes with the jaw goes besides, in centimetres
/// Teeth, gums and tongue: how far a place goes, in the head's centimetres. down: how much it is the jaw's. usual: where that point of the tongue
/// is on the usual head, or NULL for what is none. jaw: how far that turns when it is wide open.
V3 speak_inside(int shape, V3 q, float down, const V3 *usual, float jaw, V3 hinge);
/// How much a point of the scan's lower mouth is its tongue; and one by itself on the usual head, its left half.
float speak_tongue(V3 usual);
Rind speak_own_tongue(Mem *m, uint32_t rows, uint32_t round);
/// The line of water along the lower lid, the left eye's.
Rind speak_tear(Mem *m, V3s low, V3 mid, float cm, float fine);
