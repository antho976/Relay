// A face that moves, on a head nobody here made: its own skin is what goes. From the mesh and a few points, named or found on it, come the 52 shapes
// faces are recorded in (human/spoken.h) and `tongueUp`, by those very names, so that speech, feelings and a recorded face play on it (c/talk), and
// Unreal and what else plays such a recording needs nothing more.
//
//   if (!mimic_make(m, lore, &ask, &figure, threads, &why)) ..              // `figure` gets its shapes, eye bones, and what a mouth has inside
//   RigFindings l = mimic_judge(m, &figure, threads);                       // of any figure with such shapes: lids that leave the eye open, skin in it, teeth in lips
//
// How. eyes.c: a lid is told by looking out from the middle of the ball: where skin lies over it and where none does. It closes by turning about that
// middle, so it stays on the ball, and as far as it takes to meet the other. mouth.c: the line between the lips is the valley between the corners; the skin
// is cut there if it is not open, and what is behind it made. warp.c: how each point of a real face goes is known from scans (human/speak.c): the
// head is laid on that face by its eyes, its lips and what stands out between them, and each point goes as the one it comes to lie on, drawn as wide
// as this head is there. shapes.c puts it together: a jaw turns whole about its hinge with the teeth in it, lips keep in front of the teeth and meet.
#pragma once
#include "rig/rig.h"

struct HeadLore;
/// A point of its face by name: mouth (its two corners), chin, hinge.
typedef struct { const char *name; V3s at; } MimicSaid;
LIST(MimicSaid, MimicSaids);
typedef struct { const char *shape; float by; } MimicMuch;
LIST(MimicMuch, MimicMuchs);
typedef struct {
    MimicSaids said; MimicMuchs much;        // much: how far a shape goes of what is usual; 0 leaves it out
    const char *ball;                        // the material of its eyes
    bool teeth;                              // put teeth, gums and a tongue in where the head has none
} MimicAsk;
extern const char *const mimic_POINTS[3];
/// What each shape does that it should not. bare: of the ball seen with the lids shut, in square metres; sunk: how far skin goes into it; through: how far teeth stand out of the lips.
typedef struct { const char *shape; float bare, sunk, through; V3 bare_at, sunk_at, through_at; bool under; } MimicLook;     // under: not of the lips, but under the jaw
LIST(MimicLook, MimicLooks);
MimicLooks mimic_looks(Mem *m, const Figure *f, unsigned threads);
RigFindings mimic_judge(Mem *m, const Figure *f, unsigned threads);
Clip mimic_clip(Mem *m, const Figure *f, Words only, Words *names);   // a frame at rest and one of each shape, whole; only: of those that begin so
bool mimic_make(Mem *m, const struct HeadLore *lore, const MimicAsk *ask, Figure *f, unsigned threads, const char **why);
