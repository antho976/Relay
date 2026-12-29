// What an F_ABOVE of c/stuff points at. For coats.c, which makes them, and answers.c.
#pragma once
#include "stuff/coats.h"
#include "stuff/sewn.h"

typedef struct { What what; const StuffKit *kit; const RHumanFace *of; RFaceIs is; } FaceAsk;
typedef struct { What what; const StuffKit *kit; const RHumanFace *of; float much, length; uint32_t seed; } HairsAsk;
typedef struct { What what; const StuffKit *kit; const RUnder *of; } UnderAsk;
typedef struct { What what; const StuffKit *kit; const RVisage *of; } VisageAsk;
typedef struct { What what; const StuffKit *kit; const RHideMarks *of; uint32_t is; } HideAsk;
/// `beast`: which one it is, in words.
typedef struct { What what; const StuffKit *kit; const RBeast *of; uint32_t is; const char *beast; } PeltAsk;
/// `bird`: which one it is and how it is marked, in words.
typedef struct { What what; const StuffKit *kit; const RFieldPlume *of; const char *bird; } PlumeAsk;
/// `set`: the ornament alone, in words; `along`: where it is one along a line.
typedef struct { What what; const StuffKit *kit; const ROrnSet *of; GildIs is; const char *set; const PaintWay *along; } OrnAsk;
/// `number` -1: there is no such scan. `is`: for a field; a colour has `tint`.
typedef struct { What what; const StuffKit *kit; int number; double scale; ScanIs is; ScanTint tint; } ScanAsk;
/// `path`: the file. `flat`, `swap`, `glow`: for a colour; `is`, `to`: for a field. Over `by` a colour is no longer like another.
typedef struct { What what; const StuffKit *kit; const char *path; RAdoptIs is; RD3Opt to; float by, flat; RAdoptSwaps swap; bool glow, color; } AdoptedAsk;
