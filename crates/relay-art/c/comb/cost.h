// What combed hair costs in each of the ways it can be made (cost.c).
#pragma once
#include "call/call.h"
#include "comb/made.h"
#include "make/make.h"

/// What each combing of an asset or a figure costs, as strands, as strips and as shells, and as it is, near and farther off (cost.c).
typedef struct { CombHow how; Why why; size_t tris; CombCost of; } CombWay;                // why: this one is refused, and why
typedef struct { const char *mat; const RCombed *is; CombWay as, ways[COMB_HOWS], far[3]; bool alone; } CombTold;     // alone: braids and tails are strips, whatever is asked
LIST(CombTold, CombTolds);
/// NULL and none: nothing of that name has combed hair.
Why comb_costs(Mem *m, MakeTool *t, const char *root, const RRecipe *r, const CallStore *said, const char *name, CombTolds *out);
