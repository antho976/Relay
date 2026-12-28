// `view` of what was made: a finished asset or one piece of what was burst, and a figure as it stands, each with what texture() painted on it.
// For ask/made.c and for service/pictures.c, which have them made each in its own way.
#pragma once
#include "built/built.h"
#include "make/figure.h"
#include "view/asset.h"

/// `name`: as it was asked for.
Doc *ask_view_built(Mem *m, const char *root, unsigned threads, const ViewAsk *a, const char *name, const Built *b);
/// `b`: with its clips or without, `unmade` those that were left out; `maps`: its pictures (groom_maps_drawn), NULL for none.
Doc *ask_view_body(Mem *m, const char *root, unsigned threads, const ViewAsk *a, const char *rel, const char *name, const FigAll *b, const Maps *maps, const FigNotes *unmade);
