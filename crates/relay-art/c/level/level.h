// A recipe's whole level: its place laid, then what is let go of come to rest on it; and the files a game engine gets of places, lands and
// effects. The C of src/engine.rs (`level`), of src/render/stand.rs, and of what src/service.rs writes of these in an export.
//
//   LevelNeeds n = {.of = me, .built = mine, .world = &world, .threads = 8, .kept = &kept};
//   if (!level_of(&m, &recipe, &n, &level, &wrong)) .. wrong.at, wrong.message, wrong.fix ..
//   level_scene(&m, "maps/vale.star", &recipe, &level, low, &shines, had, 8, &files, &json);
//
// Handed in: the assets as they were built. c/make's own way to them is made.h.
#pragma once
#include "decal/lie.h"
#include "paint/shelf.h"
#include "place/out.h"
#include "render/eye.h"
#include "stuff/doc.h"

// ---- level.c
/// A piece of what shatters, about its own middle, and where that was.
typedef struct { Mesh mesh; RTexts mats; V3 at; } LevelPiece;
LIST(LevelPiece, LevelPieces);
/// An asset as it was finished: three corners a face, the names its layer "mat" counts in.
typedef struct { Mesh mesh; RTexts mats; LevelPieces pieces; } LevelBuilt;
LIST(const LevelBuilt *, LevelBuilts);
typedef PlaceWrong LevelWrong;

/// The last levels, for whoever asks again; any number of threads may.
enum { LEVEL_KEPT = 8 };
typedef struct LevelAll LevelAll;
typedef struct { pthread_mutex_t lock; uint64_t asked; struct { Mem mem; uint8_t key[32]; const LevelAll *is; uint64_t when; } had[LEVEL_KEPT]; } LevelKept;
void level_keep(LevelKept *k);
void level_forget(LevelKept *k);

typedef struct {
    void *of;
    /// An asset of the recipe that has a done(). NULL and `wrong`: it could not be built. What it points to lives as long as the call.
    const LevelBuilt *(*built)(void *of, const RAssetRecipe *a, LevelWrong *wrong);
    /// What stays the same only when an asset is made of the same; asked where `kept` is, before anything is built.
    void (*key)(void *of, const RAssetRecipe *a, uint8_t out[32]);
    const WorldNeeds *world;
    unsigned threads;
    LevelKept *kept;                        // may be NULL
    Shelf *shelf;                           // of those that took long, where `kept` is, for whatever process asks next; may be NULL
} LevelNeeds;
/// `placed`: everything in it where it stands or lies. `of`: what the place came to, but for its `placed`, which are in the first; its
/// `said` goes on with what each fall came to.
/// `marks`: what `put()` threw on all that, each sheet's.
struct LevelAll { RPlaceds placed; PlaceLaid of; DecalLots marks; };
/// Of a recipe that has neither a place nor falls nor marks: what it puts, as it is.
static inline bool level_plain(const RRecipe *r) { return !r->place && !r->falls.n && !r->marks.n; }
bool level_of(Mem *m, const RRecipe *r, const LevelNeeds *needs, LevelAll *out, LevelWrong *wrong);
/// A place's sky as it was asked for; false when it has none.
bool level_sky(Mem *m, const RPlace *p, SkyAsk *out);

/// One thing of a recipe's scene: which of what was made, where, and what put it there, or NULL.
typedef struct { size_t which; Xf put; const RPlaced *by; } LevelItem;
LIST(LevelItem, LevelItems);
/// `scene` of src/service.rs: what is placed, or everything there is at the origin where nothing is. `made`: the names of all that a build
/// made, pieces too.
LevelItems level_items(Mem *m, const Text *made, size_t n, const LevelAll *l);

// ---- stand.c: where a picture of a place is seen from when it is not the place's own eye
/// How high the ground is there, the highest of it; false: there is none.
bool level_floor(const Mesh *land, D2 p, double *out);
/// Whether a camera of an ask, an object, says where it stands.
bool level_stands(const Doc *camera);
/// Those of several cameras that say nothing of it stand where the place's own eye does.
void level_own_eye(Mem *m, Doc *said, const RPlaceEye *e);
/// `from` and `to` that are places on the map: `up` over the ground there, and on it.
void level_on_ground(Mem *m, Doc *said, const Mesh *land, double up);
/// What a camera looks at by a name: a place, or the box of an asset. `at` said: a place.
typedef struct { bool is, named; V3 at; bool boxed; V3 lo, hi; Text name; MaybeF near; } LevelOn;
/// The camera of a picture of a place worked out, and lifted out of the ground; false: it is one that takes in all of it. `v` is changed,
/// `on` as well: it is no more when `v` says where it stands. `note`: what was changed, or NULL.
bool level_settle(Mem *m, View *v, LevelOn *on, const LevelAll *l, const Mesh *land, const uint32_t size[2], RPlaceEye *eye, const char **note);
/// The recipe with what is strewn by distance counted from those eyes; false when that changes nothing.
bool level_seen_from(Mem *m, const RRecipe *r, const RPlaceEyes *eyes, RRecipe *out);
double level_ahead(const RPlaceEye *e);

// ---- out.c: files, and what is said of them, as an export's manifest has it
typedef struct { const char *name; Bytes b; } LevelFile;
LIST(LevelFile, LevelFiles);
/// How strongly each material of a .glb shines (gltf::glows).
PlaceGlows level_glows(Mem *m, const Bytes *glb);
float level_low(const Mesh *land);                              // its lowest point
/// `placed`: a list of where each thing stands.
void level_placed(JsonOut *to, const RPlaceds *placed);
const char *level_scene_name(Mem *m, const char *recipe);       // `maps/old_mill.star` is OldMill
/// `scenes`: its entry. `shines`: stead_lamps of every asset there is; `had`: this entry as it was, if the picture of its sky is still there, or NULL.
void level_scene(Mem *m, const char *recipe, const RRecipe *r, const LevelAll *l, float low, const PlaceShines *shines, const Json *had, unsigned threads, LevelFiles *files, JsonOut *to);
/// `landscapes`: one entry of it, and its files. NULL, or why not.
const char *level_land(Mem *m, const RTextLand *l, const WorldNeeds *world, LevelFiles *files, JsonOut *to);
/// Something the recipe made, for what burns on it. `slot`: which of `mats` each face is of.
typedef struct { Text name; const Mesh *mesh; RTexts mats; Ids slot; } LevelThing;
LIST(LevelThing, LevelThings);
/// The same with what the recipe calls its parts, whatever it was painted to: as service.rs hands them.
LevelThing level_thing(Mem *m, const RAssetRecipe *a, const LevelBuilt *b);
/// `effects`: one entry of it, and its pictures. NULL, or why not.
const char *level_effect(Mem *m, const REffectRecipe *e, const LevelThings *on, unsigned threads, LevelFiles *files, JsonOut *to);
