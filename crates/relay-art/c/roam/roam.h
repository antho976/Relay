// How a body gets about where it does not walk: down on a knee, onto a seat or the floor, on hands and knees, flat, and up again; and climbing,
// swimming and all that a move stands on by itself. The C of src/rig/go.rs, go/belly.rs and roam/, to the last bit.
//
// As in motion/move.h: whole poses, one a frame; what is made lies in the `Mem` given; calls that may fail answer false and tell why.
#pragma once
#include "moves/moves.h"
#include "act/act.h"

/// Hands that lie on thighs, on cloth or on something flat (lap.rs, which goes with what is worn): written elsewhere and handed in; NULL: none of it.
/// `arms`: those there are; `much`: how much of it each does, a frame.
typedef struct {
    void *of;
    void (*on_thighs)(void *of, Mem *m, const Figure *f, Pose rest, Poses frames, const size_t (*arms)[3], size_t many, const Floats much[2], bool fell, float fps);
    void (*flat)(void *of, Mem *m, const Figure *f, Pose rest, Poses frames, const size_t (*arms)[3], size_t many, const Floats much[2]);
    void (*calm)(void *of, Mem *m, Poses frames, const size_t (*arms)[3], size_t many, const Floats held[2], float most);
} LapAsk;
typedef struct { NearAsk near; StandAsk stand; LapAsk lap; unsigned threads; } RoamHelp;

// ---- go.c, belly.c
/// Adds the moves to the end of a clip, or fills one that is still empty (`fresh`). `first`: the pose it begins from.
bool go_moves(Mem *m, const Figure *f, Clip *c, const RGo *moves, size_t n, bool fresh, Pose first, const RoamHelp *help, const char **why);

// ---- roam.c and the rest: stairs, ladders, ledges, ropes, cliffs, walls, water and air
const char *roam_word(const RRoam *r);                                      // the call that says it
/// Puts a move into a clip: all of it (`fresh`), or on from where the clip has come to. `first`, `last`: how it stands before and after, or empty.
bool roam_go(Mem *m, const Figure *f, Clip *c, const RRoam *r, bool fresh, Pose first, Pose last, unsigned threads, const char **why);

// ---- made.c: a whole clip of a recipe (act.rs's `clip`)
/// What is written elsewhere and handed in; NULL: nothing is done there, and a clip of a file is refused. `take`: a clip of a file put on this
/// body, its feet and all; `lives`: as `PlayHelp` has it; `girth` and `harness`: what is worn put right (girth::clear, harness::drive).
typedef struct {
    ActHelp act; RoamHelp roam;
    void *of;
    bool (*take)(void *of, Mem *m, const Figure *f, const RActUse *use, const RClipRecipe *r, Clip *out, const char **why);
    void (*lives)(void *of, Mem *m, const Figure *f, Clip *c, const RPlay *plays, size_t n, Jsons did, double begin);
    void (*girth)(void *of, Mem *m, const Figure *f, Clip *c);
    void (*harness)(void *of, Mem *m, const Figure *f, Clip *c);
    double (*speaks)(Mem *m, Text said);                 // how long a text takes to say (talk_seconds); NULL: not known
} MadeHelp;
/// The clip a recipe tells of. `stage`: what its scenes put round it; `done`: those before it; `at`: which act it was that failed.
bool made_clip(Mem *m, const Figure *f, const RClipRecipe *r, const Stage *stage, Clips done, const MadeHelp *help, Clip *out, size_t *at, const char **why);

// ---- told.c: what an agent reads of it
extern const char moveset_ACTING[], moveset_MOVING[];

// ---- moveset.c: a whole set of clips for a character that a player moves (set.rs)
/// `name`: before each clip's name. `root`: the body goes on its own way in them, its root with it.
typedef struct { const char *name; double walk; RRealOpt run; uint32_t ways; bool starts, turns, jump, root; RTextOpt style, stance; uint64_t seed; } SetAsk;
void moveset_clips(Mem *m, const SetAsk *ask, RClipRecipes *clips, RBlendSamples *at);         // standing, walks and runs every way in step, starts, stops, turns, a jump; where each lies in a blend space
