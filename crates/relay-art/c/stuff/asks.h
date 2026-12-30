// What an F_ABOVE of c/stuff points at. For coats.c, which makes them, and answers.c.
#pragma once
#include "stuff/coats.h"
#include "stuff/sewn.h"
#include "serpent/line.h"

typedef struct { What what; const StuffKit *kit; const RHumanFace *of; RFaceIs is; } FaceAsk;
typedef struct { What what; const StuffKit *kit; const RHumanFace *of; float much, length; uint32_t seed; } HairsAsk;
typedef struct { What what; const StuffKit *kit; const RUnder *of; } UnderAsk;
typedef struct { What what; RFieldScales of; } ScalesAsk;
typedef struct { What what; const StuffKit *kit; const RVisage *of; } VisageAsk;
typedef struct { What what; const StuffKit *kit; const RHideMarks *of; uint32_t is; } HideAsk;
/// `beast`: which one it is, in words.
typedef struct { What what; const StuffKit *kit; const RBeast *of; uint32_t is; const char *beast; } PeltAsk;
/// `whose`: what all of them are, in words: what asks of the same ones shares what was found out.
typedef struct { What what; const SerpentLore *lore; const char *whose; RSerpentIs is; Text drawn; } SerpentAsk;
/// `bird`: which one it is and how it is marked, in words.
typedef struct { What what; const StuffKit *kit; const RFieldPlume *of; const char *bird; } PlumeAsk;
/// `set`: the ornament alone, in words; `along`: where it is one along a line.
typedef struct { What what; const StuffKit *kit; const ROrnSet *of; GildIs is; const char *set; const PaintWay *along; } OrnAsk;
/// `number` -1: there is no such scan. `is`: for a field; a colour has `tint`.
/// `set`: the marks alone, in words; `along`: the lines they lie by; `on`: where they are, which is the field's own `of` too. NULL for none.
typedef struct { What what; const RPunches *of; RPunchIs is; const char *set; const PaintWay *along; const Field *on; } PunchAsk;
typedef struct { What what; const RFieldSeen *of; } SeenAsk;
/// `file`: NULL where it could not be read, and `why`.
typedef struct { What what; const ROwnPaint *of; ROwnIs is; const struct OwnFile *file; const char *why; } OwnAsk;
typedef struct { What what; const StuffKit *kit; int number; double scale; ScanIs is; ScanTint tint; } ScanAsk;
/// `path`: the file. `flat`, `swap`, `glow`: for a colour; `is`, `to`: for a field. Over `by` a colour is no longer like another.
typedef struct { What what; const StuffKit *kit; const char *path; RAdoptIs is; RD3Opt to; float by, flat; RAdoptSwaps swap; bool glow, color; RAdoptLaidOpt laid; } AdoptedAsk;
typedef struct { What what; const StuffKit *kit; const RPrint *of; bool color; } PrintAsk;
typedef struct { What what; const RGlobes *of; RGlobeIs is; } GlobeAsk;
/// `set`: the strokes alone, in words; `paint`: for a colour, NULL for a field.
typedef struct { What what; const RStrokes *of; RStrokesIs is; const char *set; const PaintWay *along; const Field *on, *tone; const RPaintStrokes *paint; } StrokesAsk;
/// `each`: one number a place, or a colour's three.
typedef struct { What what; const D3s *at; const double *of; size_t many, each; double sharp; } BetweenAsk;
typedef struct { What what; double r; } JointAsk;
