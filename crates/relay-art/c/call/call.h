// What a recipe can call, in plain C: src/starlib.rs, src/star_physics.rs, src/star_solid.rs and the others of src/star_*.rs, and
// `eval` of src/lib.rs, which runs a recipe into what it said (recipe/recipe.h). No geometry is made here: a call reads what it is
// given, says in words what is wrong with it, and writes down the rest.
//
//   RRecipe said; CallWrong wrong;
//   if (!call_eval(&mem, "room.star", text, n, NULL, &said, &wrong)) .. wrong.at.line, wrong.message ..
//
// What is not here yet: a call whose C is still to come ends the recipe with CALL_LATER and its name. What a call asks of parts whose
// C is made elsewhere is handed in (`CallHelp`); one that is NULL ends the recipe the same way.
#pragma once
#include "recipe/recipe.h"

#define CALL_LATER "not in C yet: "
typedef struct { RSpan at; Text message; RTextOpt fix; } CallWrong;

/// An outline and the holes in it.
typedef struct { D2s outer; RD2sList holes; } CallRegion;
typedef struct { CallRegion *p; size_t n, cap; } CallRegions;

/// What a ready material may be told: `Look` of src/tex/mats.rs.
typedef struct { RTextOpt kind; RD3Opt color; double wear, dirt, age; RRealOpt moss; double damp; RRealOpt rough; double scale; uint32_t seed; RRealOpt rust; double heat; RRealOpt boards; Text weave, under; } CallLook;
extern const CallLook call_LOOK;                                     // when nothing is said

/// Worked out elsewhere, for the call that asks: each tells its mistake with star_fail and is false then.
typedef struct {
    bool (*render)(Star *s, const Json *ask);                       // render/ask.rs `Ask::read` of render/stand.rs `as_if`
    bool (*text)(Star *s, Text text, double size, Text font, double spacing, double align, double wide, CallRegions *out);   // model/text.rs `text`
    bool (*svg)(Star *s, Text d, RRealOpt size, RD2sList *out);     // `svg`
    bool (*regions)(Star *s, RD2sList loops, CallRegions *out);     // `regions`
    bool (*bounds)(Star *s, const RShape *of, D3 corners[2]);       // shapes.rs `shape_mesh`, and `bounds` of that
    bool (*paint)(Star *s, Text name, const CallLook *look, RLayers *out);      // tex/words.rs `paint`. False: there is none
    bool (*stuff)(Star *s, Text name, RStuff *out);                 // `stuff`. False: there is none
    void (*years)(Star *s, const CallLook *look, RLayers *out);     // tex/mats.rs `years`
    bool (*effect)(Star *s, const Json *ask, Text name);            // fx `FxAsk::read`
} CallHelp;

/// What a recipe has said by the time its last line ran; `call_eval` settles it (src/lib.rs, after the run).
typedef struct { Mem *m; Text file; RRecipe recipe; RStuffs stuffs; const CallHelp *help; } CallStore;

/// Runs a recipe's text and keeps what it said, not settled yet. False: `wrong` says why, and `said` holds what came before.
bool call_run(Mem *m, const StarRules *rules, const char *text, size_t n, const CallHelp *help, CallStore *said, CallWrong *wrong);

/// For who answers a call of CallHelp in the words of `{:?}`.
bool call_read(Star *s, const Way *w, Text from, void *out);
Text call_json_text(Mem *m, const Way *w, const void *of);          // as serde has it

// ---- the names there are (words.c): what a recipe may call, and what to write instead of what is not there
typedef struct { const char *name; const char *const *of; size_t n; } CallNames;
extern const CallNames call_SPACES[], call_KINDS[]; extern const size_t call_N_SPACES, call_N_KINDS;
extern const CallNames call_ALONE;
/// The words there are for things: every paint, fine tile, weave, mark of a tool, and what ornament is made of.
extern const CallNames call_PAINTS, call_GRAINS, call_WEAVES, call_MARKS, call_BANDS, call_FILLS, call_ROUNDS, call_FAMILIES;
extern const CallNames call_SORTS[]; extern const size_t call_N_SORTS;                   // the kinds a material has: mats::KINDS
extern const char *const call_COLORS[][2]; extern const size_t call_N_COLORS;            // render/material.rs
/// `words::instead` and `words::python`: a fix, and what to add to the message.
typedef struct { RTextOpt fix; Text there; } CallInstead;
CallInstead call_instead(Star *s, Text message);
RTextOpt call_python(Star *s, Text source, uint32_t line, uint32_t col);
