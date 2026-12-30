// What who makes figures (make/figure.c) and c/folk ask of each other: in no words of c/rig, which do not go with his.
#pragma once
#include "folk/folk.h"
#include "folk/far.h"
#include "fig/ask.h"

// ---- sheet.c
/// Where one came to lie: its UVs are multiplied by `by` and moved by `at`.
typedef struct { float by; V2 at; } FolkSpot;
LIST(FolkSpot, FolkSpots);
/// px, mean: pixels a metre on what is worn, and how light its colours are, as a texture's are told. white: a place that is plain white and flat, for what has its colours in its points.
typedef struct { Bytes png[3]; uint32_t side; FolkSpots spots; V2 white; float px, mean; } FolkSheet;

// ---- make.c
struct FolkMade;
/// What is made elsewhere: a whole figure as anybody asks for one (make/figure.c), a set of pictures as a figure has them, what heads are made of, and the
/// shelf. kept: the crowds that were made since, for as long as `m` is.
typedef struct {
    void *of; unsigned threads; Mem *m; struct FolkMade *kept;
    const struct HeadLore *(*lore)(void *of);
    bool (*piece)(void *of, Mem *m, const RFigureRecipe *r, bool still, FigAll *out, const char **why);      // still: without its clips
    void (*maps)(void *of, Mem *m, const char *material, const FolkSheet *sheet, size_t drawings, FigMaps *out);
    void (*looked)(void *of, Mem *m, const struct GuiseSheet *sheet, FigMaps *out);      // the one they share in a look (look/guise.h)
} FolkAsk;
/// The pictures of the crowd that a figure is one of; and the figure, with `many` sparser versions of it. False: `why`.
bool folk_maps(FolkAsk *ask, Mem *m, const RFigureRecipe *r, FigMaps *out, const char **why);
bool folk_person(FolkAsk *ask, Mem *m, const RFigureRecipe *r, struct Figure *out, struct Figure **lods, size_t *many, const char **why);
