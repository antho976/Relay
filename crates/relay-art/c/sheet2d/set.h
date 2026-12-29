// A set of pictures made: each asked of c/ask by itself, all in one light and frame, then put together with the files that say where each lies.
//
//   AskTool t = {.root = ".", .maker = &maker, .threads = 8, .set = deck_made};       // ask_render hands it whatever has set=
#pragma once
#include "ask/call.h"
#include "sheet2d/deck.h"

/// `said`: all of the ask. The answer as `render` gives one: {"ok": false, "error": ..} when it is refused.
Doc *deck_made(Mem *m, const AskTool *t, const char *rel, const char *name, const Doc *said, bool fresh);
