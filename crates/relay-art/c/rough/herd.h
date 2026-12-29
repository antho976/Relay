// Beasts to begin from, as c/rough has them.
#pragma once
#include "rough/in.h"
#include "beast/work.h"

LIST(Row7, Row7s);
/// From `bulk` on a slider's usual where it is not c/beast's: 0 says it is.
typedef struct { const char *name, *base; float height, hang, lips, stop, bulk, muscle, legs, neck, muzzle, horns; } HerdKind;
/// What is not of the kind's own table: hanging lips, and ears that hang (from 0.5 on), set `low` on the head, as long and wide as those that stood there.
typedef struct { float lips, hang, low; bool eared; V3 ear; float long_, wide; } HerdHead;
const HerdKind *herd_of(const char *name);
BeastKind herd_kind(Mem *m, const HerdKind *of, const RoughAsk *a, HerdHead *head);
/// The stance, by the plan alone. False: this one does not take it.
bool herd_stand(const BeastPlan *p, RoughPose *b, const char *pose);
