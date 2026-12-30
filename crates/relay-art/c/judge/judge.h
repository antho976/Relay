// What is wrong with a rig and with a clip before a game finds out, and what a figure's recipe is by its shape alone. The C of
// src/rig/check.rs, names.rs, motion.rs (its measuring) and what act.rs does besides making one clip (`soon`, `take`).
//
//   JudgeMotion o = judge_clip(m, f, &clip, near, threads);       // f without its hair (Figure::unhaired), as src/rig/calls.rs hands it in
//   RigFindings l = judge_figure(m, f, cloth, threads);
//
// Handed in: `NearAsk`, which knows a misspelt name; what a cloth's fall said (`cloth`), which c/cloth has; who reads files (`JudgeFiles`).
#pragma once
#include "motion/move.h"

// ---- check.c
RigFindings judge_figure(Mem *m, const Figure *f, RigFindings cloth, unsigned threads);
float judge_near_bone(const Figure *f, Pose g, size_t j, V3 p);     // how far a point is from a bone, a bone being the lines to those that hang on it

// ---- stands.c: for check.c and clip.c
bool judge_is_leg(const char *name);
void judge_stands(Mem *m, const Figure *f, Pose g, float tall, RigFindings *out);

// ---- clip.c
/// `planted`: when it stands, seconds from and to. `slide_cm`: the worst it slid in one stand.
typedef struct { const char *bone; V2s planted; float slide_cm; } JudgeFoot;
LIST(JudgeFoot, JudgeFeet);
typedef struct { const char *name; float much; } JudgeBusy;
LIST(JudgeBusy, JudgeBusys);
typedef struct {
    const char *clip;
    float seconds, fps;
    bool looped, ok;
    JudgeFeet feet;
    V3 travel;                   // how far the root goes
    bool has_speed, has_goes, has_rate, has_turns, has_went;
    float ground_speed;          // of a clip walked on the spot: how fast the game must move it for its feet to hold
    V3 goes;                     // of one that goes up, down or along on the spot: the metres the game moves it each time round
    float turn_rate;             // and how fast it must turn it, degrees a second to its left
    float root_turns, root_went; // how far the root turns, degrees to its left, and how far it goes along its own way (root_goes)
    Jsons did;
    JudgeBusys busiest;          // degrees a second on average
    Words still;
    RigFindings findings;
} JudgeMotion;
JudgeMotion judge_clip(Mem *m, const Figure *f, const Clip *c, NearAsk near, unsigned threads);
/// Where bones are at given times, and the gaps asked for: `[{"a": bone, "b": bone, "from", "to", "within"}]`, NULL for none.
bool judge_track(Mem *m, const Figure *f, const Clip *c, Words bones, Floats times, const Json *gaps, NearAsk near, Json *out, const char **why);
size_t judge_other_side(Mem *m, const Figure *f, size_t j);

// ---- bought.c: of what this tool did not make itself
bool judge_ours(const uint8_t *file, size_t n);                      // whether it says that this tool wrote it
/// Which of what was found of a clip (`c`), or of the figure as it stands (NULL), is worth telling to who has it from somebody else: the rest is `quiet`.
void judge_bought(const Figure *f, const Clip *c, RigFindings *l);

// ---- taken.c
/// `MadeHelp.of` of c/roam: its first is what `talk_act` and `talk_lives` ask for. `figure`: a file's by its path; NULL: it was not read.
typedef struct { NearAsk near; void *of; const Figure *(*figure)(void *of, Text path); } JudgeFiles;
bool judge_take(void *files, Mem *m, const Figure *f, const RActUse *use, const RClipRecipe *r, Clip *out, const char **why);       // `MadeHelp.take`
bool judge_need(Mem *m, const Figure *f, const char *clip, const Clip **out, const char **why);        // the clip named, or the only one
Figure judge_turned(Mem *m, const Figure *f, float degrees, float scale);                 // turned about the way up, all of it, and as large
/// Which clips have a length their moves may not fit in, or a seat to be there: tried on the body alone (`bare`) before all it wears is made.
/// False: none is to be tried.
bool judge_bare(Mem *m, const RFigureRecipe *r, RFigureRecipe *bare, Ats *clips);
/// Whether what a clip failed by on that body is said at once; anything else is said when all is made.
bool judge_soon(const char *why);

// ---- names.c: a recipe by its shape alone, stand-ins for the names of materials that move no point
typedef struct { const char *stands, *name; } JudgeName;
LIST(JudgeName, JudgeNames);
/// `plates`: rings::wanted, whose cloth has its rings settled while it has its name. `files`: what those that were read are made of.
RFigureRecipe judge_without(Mem *m, const RFigureRecipe *r, const Words *files, size_t n, Words beside, JudgeNames *out);
RecipeKey judge_names_key(Mem *m, const JudgeNames *n);
Ats judge_names_one(Mem *m, const JudgeNames *n, const Figure *f);           // of each material the first of the same name; empty: they all differ
Figure judge_names_merge(Mem *m, const Figure *f, Ats first);
void judge_names_onto(Mem *m, const JudgeNames *n, Figure *f);               // puts them where they belong, in lists of its own
Figure judge_names_told(Mem *m, const JudgeNames *n, const Figure *f, Ats first);        // as it is painted; what was under it all keeps its stand-ins
