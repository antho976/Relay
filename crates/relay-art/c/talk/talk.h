// A face that acts: feelings that come and go, blinks by themselves, a mouth that says a text, and eyes that go first. src/rig/face.rs in C, to
// the last bit. All of it is face shapes over time and two eye bones, laid over whatever the body does.
//
// `talk_act` and `talk_lives` are what c/act and c/roam ask for as `ActHelp.face`, `PlayHelp.lives` and `MadeHelp.lives`. Their `of` is a
// `NearAsk` for a misspelt bone, or NULL. The clip's poses are changed in the very frames it has; its shapes, notes and what it did become
// lists of its own first, for another clip may have those too.
#pragma once
#include "motion/move.h"

bool talk_act(void *of, Mem *m, const Figure *f, Clip *c, const RFaceAct *a, const char **why);
/// What a performance does to a face that can: it blinks, its eyes lead, and it feels what is done to it. `did`: from and to of each play.
void talk_lives(void *of, Mem *m, const Figure *f, Clip *c, const RPlay *plays, size_t n, Jsons did, double begin);
double talk_seconds(Mem *m, Text said);                      // how long a text takes to say
const char *talk_sound(Mem *m, Text sound);                  // the mouth of a sound as the ARPAbet has it, or as one of ours; NULL: none
extern const char *const talk_FEELINGS[30];
Ats talk_shapes(Mem *m, const Figure *f, const char *name);  // a shape of the face by its name, or its two sides
/// Two eye bones found in what a figure's eyes are made of, each at the middle of its ball, and the eyes hung on them.
bool talk_eyes(Mem *m, Figure *f, const char *mat, const char **why);
