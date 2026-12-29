// A figure in a picture: what is drawn is what its file has, and its bones, its hair and what its clip has round it answer c/ask as DrawBody
// asks. The C of src/render/filed.rs, of what src/render/around.rs has a clip for, and of the poses in src/render/draw.rs.
//
//   ShownFigure f; if (!shown_figure(m, made, &maps, name, threads, &f, &why)) ..;       // Given.model = f.model, Given.combed = f.combed
//
// A figure's words (c/rig) and a picture's (c/render) are not to stand together, so whoever draws sees a figure as a pointer.
#pragma once
#include "ask/draw.h"
#include "ask/look.h"
#include "fig/maps.h"
#include "recipe/recipe.h"

struct Figure;
/// `whole`: with the strips a game has for its hair; `combed`: with the hair itself, or NULL. `hairy`: it has such strips. `look`: what its
/// materials are of. `grips`: what a build says of joints and hands that hold nothing. `made`: as it was made, for what is wrong with it. `folds`: it was made in a clip and wears something,
/// which is given its shapes for deep poses by all the clips there are.
typedef struct { DrawModel *whole, *combed; bool hairy; Look look; Notes grips; const struct Figure *made; bool folds; } ShownFigure;
/// Of a recipe's figure. All lies in `m` or where the figure lies.
bool shown_figure(Mem *m, const struct Figure *made, const FigMaps *maps, const char *name, unsigned threads, ShownFigure *out, const char **why);
/// without.c: a figure that wears less, by the names of what it has on; NULL: it has none of one. Made of `shown_whole`, the recipe with its
/// skin whole, or there are holes where that was.
const struct Figure *shown_without(Mem *m, const struct Figure *f, const Notes *names, const char **why);
const RRecipe *shown_whole(Mem *m, const RRecipe *r, const char *name);
/// Of a file, .glb or .fbx; `bytes` stay as long as it.
bool shown_file(Mem *m, const uint8_t *bytes, size_t n, const char *name, unsigned threads, ShownFigure *out, const char **why);
/// A bone of a thing that c/ask read by itself: what it is called, which it hangs on (SIZE_MAX: none), and where it is.
typedef struct { const char *name; size_t up; V3 at; float turn[4]; V3 size; } ShownBone;
LIST(ShownBone, ShownBones);
/// A place on one of them as a recipe says one: `SM_Jug+0,0,.1`, `SM_Jug:.5@90`. `which`: the one it goes with. False: why there is none.
bool shown_spot(Mem *m, const ShownBones *bones, const Mesh *mesh, Text name, uint32_t which, V3 *out, const char **why);
/// What stands round one in its clip, as things beside it: plain and grey, where the picture has none there already. `there`: the boxes of
/// those (around_box). The materials are made ready by who asked.
Givens shown_round(Mem *m, const Given *g, int clip, const Box3s *there, unsigned threads);

/// What is broken in it as it stands at a second of a clip (-1: none).
Notes shown_broken(Mem *m, const DrawModel *a, int clip, float time, unsigned threads);
/// What keeps a clip from being exported, as `build` says it.
Notes shown_faults(Mem *m, const struct Figure *made, const char *clip, unsigned threads);
