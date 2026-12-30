// What makes the things of a picture, for whoever asks for one: a recipe run, an asset of it as its .glb, a tile painted. By c/make here;
// whoever has another way hands in that.
#pragma once
#include "file/bytes.h"
#include "fig/ask.h"
#include "level/level.h"
#include "make/make.h"
#include "recipe/recipe.h"
#include "stuff/doc.h"

/// `line` 0: it is about no line of the recipe.
typedef struct { uint32_t line, col; const char *message, *fix; } AskWrong;
/// A tile's pictures as files: colour, normal, roughness, light; empty where it has none. `grain`: the picture of its fine tiles.
typedef struct { Bytes maps[4], grain; float strength; } AskTile;
/// A figure of a recipe for a picture. `small`: for a quick look; `shown`: 0, or all of it is seen so many pixels large.
typedef struct { const char *name; bool small; uint32_t shown; FigWant want; } AskBody;
/// As it was made (its words are c/rig's), what it is painted with, the clips left out of it, and whether its cloth fell as a coarser sheet.
/// `asked`: the size its paint is said to have; 0: it has none.
typedef struct { struct Figure *is; FigMaps maps; FigNotes unmade; bool draft; uint32_t asked; } AskFigure;
typedef struct {
    void *of;
    void *shelf;                                 // a GrainShelf
    bool (*recipe)(void *of, Mem *m, const char *rel, const char *text, size_t n, const RRecipe **out, AskWrong *wrong);
    /// `files`: what its recipe reads, in `root`. `name`: it, or one of its pieces. `quick`: painted no larger than this; 0 for as it is asked. The pictures are in the file.
    /// `own`: NULL, or where its finished mesh goes, whose layer "part" has the recipe's own number of each face's part.
    bool (*asset)(void *of, Mem *m, const char *root, const RRecipe *r, const RAssetRecipe *a, const char *name, uint32_t quick, Bytes *glb, Mesh *own, AskWrong *wrong);
    bool (*tile)(void *of, Mem *m, const RTile *t, uint32_t most, AskTile *out);             // `most`: 0, or how large at most
    /// The level of a recipe that has a place or lets things fall, and the finished mesh of an asset of one (`out` NULL: it finishes none of that
    /// name). `root`: where the files it reads are. `keep`: NULL at first; what was built for one is at hand for the next, until `over`.
    bool (*level)(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, LevelAll *out, AskWrong *wrong);
    bool (*mesh)(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, Text name, const Mesh **out, AskWrong *wrong);
    void (*over)(void *keep);
    /// `keep`: NULL at first; what a recipe's figures are made with, of which they have parts, until `dressed`.
    bool (*figure)(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, const AskBody *ask, AskFigure *out, AskWrong *wrong);
    void (*dressed)(void *keep);
    void (*rest)(void *of);                 // or NULL: all is made, and what was held on to for the next goes
} AskMaker;
_Static_assert(sizeof(AskMaker) == 11 * sizeof(void *), "tests/c_level.rs, c_call.rs and c_review.rs have a copy of AskMaker: `struct Maker`, as many pointers");
AskMaker ask_maker(MakeTool *t);

// The `view` call's own part (c/view/asset.h), whose names of c/paint others here have too: what is asked for, read (NULL, or why not); and what
// has that name in the recipe made, drawn, written and told of. `text`: the recipe.
const char *ask_viewed(Mem *m, const Json *req, void **asked);
Doc *ask_view_made(Mem *m, const char *root, MakeTool *t, const void *asked, const char *rel, Text text, const char *name);
