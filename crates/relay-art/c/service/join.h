// Between the calls and what draws and judges (c/ask, c/view, c/review): the same JSON in each one's own kind, and the recipes and models of a
// call handed to whoever asks for them.
#pragma once
#include "service/in.h"
#include "ask/call.h"

const Json *duty_json(Mem *m, const Tree *t);
Tree *duty_tree(Mem *m, const Doc *d);
Doc *duty_doc(Mem *m, const Tree *t);
/// An answer of theirs as the call's: NULL with `wrong` when it says no.
Tree *duty_answer(Duty *a, const Doc *d);

LIST(Made *, Mades);
/// Recipes are run and models made as for every other call: apart from this program, and kept from one call to the next.
typedef struct { Duty *a; AskMaker plain, maker; FilmBy film; AskTool tool; Mades runs; } DutyAsk;
DutyAsk *duty_ask(Duty *a);
