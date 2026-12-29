// Robots ready made: `f.robot("mech")` gives a figure its bones, its parts in their stuffs and its paint, and `clip.robot("walk")` moves it
// (docs/ART.md, "Robots"). src/mech in C. Every part hangs on one bone, as a machine's does; hoses bend.
//
//   RRobot r = {.kind = T("drone"), .height = .36, .tris = 49000, .number = T("07"), .legs = 8};
//   const MechBuilt *b = mech_built(m, &r, &needs);           // its bones and parts; kept by who asks, for every part asks for it
//   MechMoved c = mech_moved(m, &r, b, "walk", &ask, 30.);   // keys for each bone, frame by frame
#pragma once
#include "forge/forge.h"
#include "rig/rig.h"

typedef enum { MECH_ARMOR, MECH_TRIM, MECH_FRAME, MECH_STEEL, MECH_RUBBER, MECH_DARK, MECH_MARK, MECH_LENS, MECH_GLASS, MECH_GLOW, MECH_STUFFS } MechStuff;
extern const MechStuff mech_STUFFS[MECH_STUFFS];            // in the order a kit has them
const char *mech_stuff_name(MechStuff s);

typedef struct { const char *name; const char *also[2]; double height; uint32_t tris; } MechKind;
extern const MechKind mech_KINDS[4];
const MechKind *mech_kind(const char *name);                // NULL for none
uint32_t mech_least(const char *kind);                      // the fewest triangles a kind can be built with

/// `own`: it holds parts and no hose. `sink`: a light's, the way it is drawn in when it goes out, so far that what it is set into hides it.
typedef struct { const char *name, *parent; V3 at; bool own; V3 sink; } MechBone;
LIST(MechBone, MechBones);
/// All of one stuff on one bone (`bone` NULL for a hose, which has those nearest).
typedef struct { const char *bone; MechStuff stuff; V3s pts; Tris tris; Floats used; } MechPart;
LIST(MechPart, MechParts);
LIST(Mesh, MechMeshes);
typedef struct { V3 at; float r; } MechSoot;                // black from fire: a place and how far round it
LIST(MechSoot, MechSoots);
typedef struct { MechBones bones; MechParts parts; MechSoots soot; } MechBuilt;
/// Built as finely as its triangles allow.
const MechBuilt *mech_built(Mem *m, const RRobot *r, const ForgeNeeds *needs);
const char *mech_made_of(const RRobotPiece *p, const MechBuilt *b);         // the name of a piece's stuff
#define MECH_WHOLE (1u << 20)                               // from here on a piece is all there is of one stuff, whatever bone it is on
bool mech_make(Mem *m, uint32_t piece, const MechBuilt *b, unsigned threads, Mesh *out, const char **why);
const RRobot *mech_of(const RShape *s);                     // the robot a part of a figure is of, or NULL

// ---- hold.c: what follows of itself, whatever moved the rest: a ram's halves lie along the line between their ends, a hose hangs with its own length
void mech_rams(Mem *m, const Figure *f, Clip *c);
/// For a manifest: a box round what hangs on each bone that has much of it, in the bone's own axes.
typedef struct { const char *bone; V3 at, half; } MechBox;
LIST(MechBox, MechBoxes);
MechBoxes mech_boxes(Mem *m, const Figure *f);
void mech_collision(Mem *m, const Figure *f, JsonOut *o);    // the same for a manifest; null for a figure that neither robot() nor insect() made

// ---- moves.c
typedef struct { const char *name; const char *also[3]; } MechAct;
extern const MechAct mech_ACTS[4];
const char *mech_act(const char *word);                     // NULL for none
typedef struct { bool has_speed, has_seconds; double speed, seconds, much; bool travel; } MechAsk;
typedef struct { double t; bool turns, goes; D3 rot, at; } MechKey;
LIST(MechKey, MechKeys);
typedef struct { const char *bone; MechKeys keys; } MechTrack;
LIST(MechTrack, MechTracks);
typedef struct { const char *name; double at; bool lasts; double long_; const char *bone; } MechCue;
LIST(MechCue, MechCues);
typedef struct MechMoved { double seconds; bool looped; MechTracks keys; MechCues cues; } MechMoved;
/// Keys for what `frame` does to the bones in each of `n` + 1 frames: it is given all at rest, one turn and one way for each, against the bone it hangs on.
MechTracks mech_tracked(Mem *m, const MechBones *b, size_t n, double fps, void (*frame)(void *of, Mem *work, size_t i, Quat *r, V3 *t), void *of);
MechMoved mech_moved(Mem *m, const RRobot *r, const MechBuilt *b, const char *what, const MechAsk *ask, double fps);

// ---- paint.c
typedef struct { const char *name, *paint, *trim, *mark; } MechPaint;
extern const MechPaint mech_COATS[10];
extern const char *const mech_GLOWS[6][2];
typedef struct { D3 paint, trim, mark, glow; double wear, dirt; uint32_t seed; bool has_size; uint32_t size; } MechCoat;
RTexture mech_texture(Mem *m, const RRobot *r, const MechBuilt *b, const MechCoat *c, RSpan span);
RStuffs mech_stuffs(Mem *m, const MechCoat *c, RSpan span);  // what no picture says: glass that is dark, and light
const char *mech_glow(Mem *m, const MechCoat *c);           // what its lights are called: by their colour
const char *mech_plain(const char *name);                   // what each part of one is like when nothing paints it
extern const char mech_SPEC[];
