// How letters are written for what is forged: c/model's letters, as `ForgeNeeds.written` asks for them.
#pragma once
#include "model/model.h"

typedef struct { const Fonts *fonts; const Flatwork *flat; } ForgeWriter;
/// `of` is a ForgeWriter; `out` a list of c/model's Letter, which is as a ForgeLetter is.
const char *forge_written(void *of, Mem *m, const char *text, double size, const char *font, double spacing, double align, double wide, void *out);
