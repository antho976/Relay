// The `render` call: a recipe's `render(..)` by its name, or a picture asked for on the spot, of a recipe's assets or of files; its pictures
// written and what is said of them. The same picture asked for again is not drawn again. The C of src/render/calls.rs and early.rs.
//
//   AskMaker maker = ask_maker(tool);
//   AskTool t = {.root = ".", .maker = &maker, .threads = 8};
//   Doc *answer = ask_render(&m, &t, request);                    // {"ok": false, "error": ..} when it is refused
//
// What a figure is in it is c/shown's.
#pragma once
#include "ask/draw.h"
#include "ask/made.h"
#include "view/film.h"

typedef struct AskTool AskTool;
struct AskTool {
    const char *root;             // the folder: nothing outside it is read or written
    const AskMaker *maker;
    const FilmBy *film;           // what starts ffmpeg; NULL: a film is a PNG that moves
    struct Shelf *kept;           // where a sheet of smoke lies for who asks for it again (paint/shelf.h); NULL: nowhere
    unsigned threads;
    Stop stop;
    /// Who makes a set of pictures (`set=`): `said` is all of the ask, `name` what the recipe calls it, or NULL. NULL: nobody does (sheet2d/set.h).
    Doc *(*set)(Mem *m, const AskTool *t, const char *rel, const char *name, const Doc *said, bool fresh);
    /// Or NULL. `bare`, of the file `file->of`, with the hairs that lie beside that file, moving as it does. NULL: none do, or `why` not. `key`: another one when they are others; all nought
    /// where none lie there.
    const DrawModel *(*hairs)(Mem *m, const AskTool *t, const ThingAsk *file, const DrawModel *bare, uint8_t key[32], const char **why);
    const DrawMeasure *measure;   // or NULL
};
Doc *ask_render(Mem *m, const AskTool *t, const Json *req);

// early.c: a name that is not there is said at once, not after all that is in the picture was built and painted.
bool ask_early(Mem *m, Star *s, const RRecipe *r, const char *rel, const ThingAsk *const *things, size_t n, const Ask *ask, const char **why);

// ---- for the calls beside this one
/// A picture as an agent is shown it: no larger than needed, over grey where nothing is.
Bytes ask_shown(Mem *m, const Print *p, size_t most, unsigned threads, size_t size[2]);
/// The same part of a picture from elsewhere as `part` is of this one, as large, and beside it what was drawn.
bool ask_paired(Mem *m, const void *with, size_t n, const float part[4], const Print *p, unsigned threads, Print *out, const char **why);
/// Pictures side by side in rows, no larger in all than one is shown.
bool ask_together(Mem *m, const Bytes *all, size_t n, unsigned threads, Bytes *png, size_t size[2], const char **why);
/// `render`: a recipe's effect by its name.
bool ask_effect(Mem *m, Star *s, const RRecipe *r, const char *rel, const char *name, FxAsk *out, const char **why);
/// Whether a build may be asked for a name; `out`: the asset that makes it, or NULL for what is no asset.
bool ask_known(Mem *m, Star *s, const RRecipe *of, const char *name, const RAssetRecipe **out, const char **why);
Doc *ask_number32(Mem *m, float x);

/// Things of a recipe that was run, as a picture has them: a mesh, and what it is made of with its tiles, covers and water laid on it. A figure
/// comes with `clip` alone, or NULL and it only stands; its hair is the strips a game has. `bodies`: what its figures are made with (AskMaker), of who asks. All of `m`.
typedef struct AskThings AskThings;
AskThings *ask_things(Mem *m, const AskTool *t, const RRecipe *of, void *bodies);
bool ask_thing(AskThings *a, const char *name, const char *clip, const DrawModel **model, Materials *mats, const char **why);
const SceneTables *ask_tables(const AskThings *a);

// ---- sheet.c: the calls beside it
/// `effect`: a sheet of frames of smoke, fire or a blast, and what goes with it (c/effect). src/effect/mod.rs, `op_effect`.
Doc *ask_smoke(Mem *m, const AskTool *t, const Json *req);
/// The effect of a recipe that a call names (`name` NULL: the one there is), if it is one: `*is`. False: the answer is `*no`.
bool ask_named(Mem *m, const AskTool *t, Star *s, const char *rel, const char *name, bool *is, FxAsk *out, Doc **no);
/// Moments of its loop, or a film of one, and what it costs a game. src/fx/look.rs.
Doc *ask_look(Mem *m, const AskTool *t, const char *rel, const FxAsk *a, const Json *req, bool film);
/// `view`: one asset, tile or effect of a recipe, quickly. For who has c/make alone: `maker` is ask_maker's.
Doc *ask_viewing(Mem *m, const AskTool *t, const Json *req);
