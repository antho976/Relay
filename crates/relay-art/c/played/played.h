// A clip judged as an engine plays it: everything is read off the file as it was written, where each point of the skin is in each frame, and nothing
// off a recipe or a plan, so that it holds for anybody's model. Feet that slide or sink, a body with nothing under its weight, a loop that does not
// meet, a joint that jumps or goes further than one can, parts that go through each other that did not at rest, a hand that comes off what it holds, all
// joints that set out and stop in one frame. Only what one would see is told: each number a finding is told by was set on models known to be sound (c/cloud/82.md).
//
//   PlayedBody b = played_body(m, f, threads);                  // once a file: `f` from fig_read, clips and all
//   PlayedFaults l = played_clip(m, &b, &f->clips.p[i]);         // the worst first
//   ViewSheet s = played_strip(m, &b, &f->clips.p[i], &l.p[0]);  // that moment, near by
//
// A name of a bone is asked only for what a shape does not say: which way a knee bends, what is a hand; and of a clip's, whether it lies, sits, climbs or flies.
#pragma once
#include "judge/judge.h"
#include "view/view.h"
LIST(Ids, PlayedPoints);

/// `far`: how much of what is told, 1 being where it begins to be; what is worst comes first by it. `floor_`: how high the floor lies in that clip; `way`: how the ground goes by, a second. `bone`: where to look, NO_BONE for the whole.
typedef struct { RigFinding is; float from, to, at, far; size_t bone, other; float floor_; V3 way; } PlayedFault;
LIST(PlayedFault, PlayedFaults);

typedef struct {
    const Figure *f;
    unsigned threads;
    Pose rest;
    float high, unit;            // how tall it stands, in the file's own lengths; how many metres one of those is, as far as one can tell
    float low;                   // the lowest of it as it stands
    Words plain;                 // each bone in Unreal's words
    Ats main;                    // of each bone the one it is seen as a part of: a finger is the hand's
    Reals weight; V3s middle;    // of each bone's own piece: how much of the body, and its middle from the bone
    Ids own;                     // of each point the bone that holds most of it
    Ids some;                    // points all over it, those looked at in each frame
    Ats feet; PlayedPoints soles;     // what it stands on and points of those; none: it has no legs
    Floats thick;                // of each part how thick it is, as a rod of its own bulk and skin would be
    Flags thing;                 // of each bone: what hangs on it is no body but a thing, all of one piece, in a hand or by itself
    Flags sunk;                  // of each of `some`: it lies inside the skin as it stands, a leg in a boot
    bool person;                 // on two legs, with bones whose names say what they are
} PlayedBody;
PlayedBody played_body(Mem *m, const Figure *f, unsigned threads);
PlayedFaults played_clip(Mem *m, const PlayedBody *b, const Clip *c);
ViewSheet played_strip(Mem *m, const PlayedBody *b, const Clip *c, const PlayedFault *l);

/// All clips of a figure at once, and what an answer says of each. `filed`: it was read from a file; else it is one a recipe made, which is written and read
/// again as an engine has it, and what its recipe has a reason for is left out. `on`: what `is` was found on, for played_strip; NULL: nothing to look at.
typedef struct { const Clip *clip; PlayedFaults is; } PlayedTold;
typedef struct { PlayedTold *p; size_t n, cap; const PlayedBody *on; } PlayedTolds;
PlayedTolds played_told(Mem *m, const Figure *f, bool filed, unsigned threads);
/// These among the others of that clip: once for a kind, and of a recipe's as a warning; and of a file only what does not hang on what the clip was meant to be.
void played_with(Mem *m, RigFindings *all, const PlayedFaults *seen, bool filed);

// ---- between its files
LIST(V3s, PlayedRows);
/// A clip as it is looked at: where each bone is in each frame, and the points of `some` and of the feet, a row a frame.
typedef struct {
    Mem *m, *to;                 // `to`: whoever asked, where the words go
    const PlayedBody *b;
    const Clip *c;
    size_t n;                    // frames
    float fps;
    Poses g;
    V3s some;
    PlayedRows feet;
    V3 way; float round;         // how the ground goes by under one that walks on its spot, a second, and how it turns
    bool walks, airy, propped, thrown;       // its name says that it is off its feet; or that something else bears it; or that it falls, rolls or is struck
    float floor_;
    Floats up;                   // how high its weight is in each frame, 1 as it stands
    V3s mid;                     // and where
    PlayedFaults *out;
} Play;
void played_tell(const Play *p, const PlayedFault *l, const char *check, bool error, const char *fix, const char *how, ...) __attribute__((format(printf, 6, 7)));
const char *played_far(const Play *p, float d);           // a length in words: cm, or a share of its height when nobody knows what the file's lengths are
bool played_says(const char *name, const char *const *words, size_t n);          // whether a name has one of these words in it
#define SAYS(name, ...) played_says(name, (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))
static inline float played_s(const Play *p, size_t i) { return roundf((float)i / p->fps * 100.f) / 100.f; }
static inline const char *played_name(const Play *p, size_t j) { return j == NO_BONE ? "it" : AT(p->b->f->joints, j).name; }
/// The skin's faces and which way each of `some` looks, as they stand in a pose; the points are moved a little out along that.
void played_skin(Mem *m, const PlayedBody *b, V3s at, Tri3s *tris, V3s *just_off);
void played_ground(Play *p);     // ground.c: feet that slide, what sinks, what hangs in the air, what would fall
void played_joints(Play *p);     // joints.c: loops, jumps, how far a joint goes, all at once
void played_meets(Play *p);      // meets.c: parts through each other, a hand off what it holds
