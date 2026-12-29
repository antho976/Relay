// What is printed, written or drawn on goods: labels, cartons, pages, money, maps, dials, cards. A design by name, a few words, inks and a seed
// give one flat picture, drawn at once in linear light, and whoever paints reads it by where a place is on the paper. No picture comes from a file, no
// name on them is anybody's.
#pragma once
#include "base/vec.h"
#include "base/safe.h"

typedef struct { float c[4]; } LithoDot;
LIST(LithoDot, LithoDots);
typedef struct { const char *p; size_t n; } LithoWord;             // borrowed
LIST(LithoWord, LithoWords);
/// The two fonts' files, serif and sans.
typedef struct { const uint8_t *p; size_t n; } LithoFont;
/// `size`: metres, across and up. `inks`: none for the design's own. `fold`: of a carton, how much of a front and a side the front is.
typedef struct { LithoWord kind; LithoWords words; D3s inks; D2 size; double fold; uint32_t seed; double age; const LithoFont *fonts; } LithoAsk;
/// Rows from the top; each dot red, green, blue and how much of it is covered. `less`: the same half as large, and so on.
typedef struct LithoPic { size_t w, h; LithoDots px; const struct LithoPic *less; } LithoPic;

/// The designs there are, one after another; NULL past the last.
const char *litho_name(size_t i);
bool litho_is(LithoWord t);
/// What was drawn for one call, each once: by what it says and about how large a dot of it has to be.
typedef struct Lithos Lithos;
Lithos *litho_open(Mem *m, const LithoFont *serif, const LithoFont *sans);
void litho_close(Lithos *p);
/// NULL: there is no such design. `said`: all that `a` holds, in words. `dot`: metres; what is drawn is as fine, or finer.
const LithoPic *litho_find(Lithos *p, const LithoAsk *a, const char *said, double dot);
/// The same drawn now, in `m`. `dot` 0: as fine as there is any use for.
const LithoPic *litho_made(Mem *m, const LithoAsk *a, double dot);
/// Its colour on the whole.
LithoDot litho_mean(const LithoPic *p);
/// At `u` across and `v` up, 0 to 1, over `foot` of its height; bare beyond its edges.
LithoDot litho_at(const LithoPic *p, float u, float v, float foot);
