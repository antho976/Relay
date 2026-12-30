// `match` for a thing seen on photographs: each photograph's camera found and kept under a name, then in one answer where the model's outline is off
// and how to move it, where its colour is, and one picture of photograph, model and both over each other. What has bones to pose, and two pictures
// without a model, stay c/review's (match.h); its looks are kept beside those.
#pragma once
#include "photo/find.h"
#include "review/match.h"
#include "recipe/recipe.h"

/// A camera kept by its name: `eye` as it is on a picture `wide` times as wide as high; `photo`: the picture it is of; `said`: the agent said which side that shows; `held`: found by points without a model, so no model moves it.
typedef struct { const char *name, *photo, *hash; PhotoCam cam; Eye eye; float wide; bool said, held; } PhotoKept;
/// Where they are kept, in the worktree.
#define PHOTO_CAMERAS ".relay-art/cameras.json"
/// Where a recipe finds the photographs whose cameras were found by points, and the points: in the worktree's top folder, for git (call/clay.c reads it).
#define PHOTO_POINTS "art.photos.json"
/// The camera of a name. False: `why`, with the names there are.
bool photo_named(Mem *m, const char *root, const char *name, PhotoKept *out, const char **why);
/// A request in which a camera is `"photo:<name>"`, with that camera as a picture takes one, and the photograph's shape where no `size` is said; `req`
/// itself when it has none. NULL: `why`.
const Json *photo_stood(Mem *m, const char *root, const Json *req, const char **why);
/// The camera of a photograph `wide` by `high` of its own pixels whose places a clay of the asset is written in (solid.clay(seen="right", unit, at)): of several the one most of
/// whose places lie on it. False: none is. `unit`: metres a pixel; `on`: how many of its places are on the photograph, of how many `all`.
/// `made`: it is one of the pictures the asset was made from (solid.pictures), whose camera is in its recipe; nothing is counted then.
typedef struct { Eye eye; double unit; size_t on, all; bool made; } PhotoClay;
/// `path`: which photograph it is, NULL: any. `toward`: only those that look at it from about there; NULL: from anywhere.
bool photo_by_clay(const RAssetRecipe *a, const char *path, double wide, double high, const V3 *toward, PhotoClay *out);
/// The whole call. NULL: this is one for match_call, asked the same.
Doc *photo_call(Mem *m, Star *s, const char *root, const Json *req, const MatchMaker *k, unsigned threads);
/// Two versions of one thing beside each photograph it was matched with (`match` keeps which, and their cameras), both by that same camera: metres between the outlines,
/// and how alike what lies within them is, -1 to 1 (`in` false: the photograph shows no lines). beside.c
typedef struct { const char *name; float off[2], inside[2], side; bool in; } PhotoBeside;
LIST(PhotoBeside, PhotoBesides);
/// `name`: of the thing; `only`: one photograph's path, or NULL; `a`: its recipe now, whose clay may say the camera of `only`, or NULL. False: `why`; nothing to say is no fault but where `only` is said.
bool photo_beside(Mem *m, const char *root, const char *name, const char *only, const RAssetRecipe *a, const BodyOf *const of[2], unsigned threads, PhotoBesides *out, const char **why);
