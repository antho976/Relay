// What the files of the match share: the faults of the outline, and what is within it.
#pragma once
#include "review/apart.h"
#include "review/match.h"
#include "ask/look.h"

/// One thing that is not as the reference has it. `key`: what it is of, so that the next look knows it again.
typedef struct { const char *key; float weight; const char *text; V2 at; } MatchFault;
LIST(MatchFault, MatchFaults);
MatchFaults match_faults(Mem *m, const ApartGround *g, const ApartKnown *k, const BodyOf *b, V3 right, float metre);
MatchFaults match_only(Mem *m, const ApartGround *g, const ApartKnown *k, const char *const names[5]);     // of two pictures
/// The four parts of a score, each 0 to 1: shape, colour, detail, light.
typedef struct { float of[4]; BodyNames colour, detail, light; Doc *zones; } MatchInside;
/// Region by region: colours, fineness, and the light over all.
MatchInside match_inside(Mem *m, const ApartGround *g, const Ids *region, const BodyNames *names);
Doc *match_scores(Mem *m, const float of[4]);                 // as an answer says them, with the one of all
/// The largest first; those that are alike stay as they are.
#define MATCH_SORT(list, key) do { __auto_type l_ = &(list); for (size_t i_ = 1; i_ < l_->n; i_++) { __auto_type x_ = l_->p[i_]; size_t j_ = i_; for (; j_ && rank(x_.key) > rank(l_->p[j_ - 1].key); j_--) l_->p[j_] = l_->p[j_ - 1]; l_->p[j_] = x_; } } while (0)
