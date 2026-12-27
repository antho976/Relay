// What makes the things of a picture, for whoever asks for one: a recipe run, an asset of it as its .glb, a tile painted. By c/make here;
// whoever has another way hands in that.
#pragma once
#include "file/bytes.h"
#include "make/make.h"
#include "recipe/recipe.h"

/// `line` 0: it is about no line of the recipe.
typedef struct { uint32_t line, col; const char *message, *fix; } AskWrong;
/// A tile's pictures as files: colour, normal, roughness, light; empty where it has none. `grain`: the picture of its fine tiles.
typedef struct { Bytes maps[4], grain; float strength; } AskTile;
typedef struct {
    void *of;
    void *shelf;                                 // a GrainShelf
    bool (*recipe)(void *of, Mem *m, const char *rel, const char *text, size_t n, const RRecipe **out, AskWrong *wrong);
    /// `name`: it, or one of its pieces. `quick`: painted no larger than this; 0 for as it is asked. The pictures are in the file.
    bool (*asset)(void *of, Mem *m, const RAssetRecipe *a, const char *name, uint32_t quick, Bytes *glb, AskWrong *wrong);
    bool (*tile)(void *of, Mem *m, const RTile *t, uint32_t most, AskTile *out);             // `most`: 0, or how large at most
} AskMaker;
AskMaker ask_maker(MakeTool *t);
